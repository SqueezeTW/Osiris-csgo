#pragma once
#include <Windows.h>
#include <Psapi.h>
#include "APIHash.h"

// Module Stomping - перезапись неиспользуемого легитимного модуля
// Память будет иметь тип MEM_IMAGE вместо MEM_PRIVATE
namespace ModuleStomp {

    typedef BOOL(WINAPI* pEnumProcessModules)(HANDLE, HMODULE*, DWORD, LPDWORD);
    typedef BOOL(WINAPI* pGetModuleInformation)(HANDLE, HMODULE, LPMODULEINFO, DWORD);
    typedef DWORD(WINAPI* pGetModuleBaseNameA)(HANDLE, HMODULE, LPSTR, DWORD);

    struct StompContext {
        pEnumProcessModules EnumProcessModules;
        pGetModuleInformation GetModuleInformation;
        pGetModuleBaseNameA GetModuleBaseNameA;
    };

    inline bool InitStompAPI(StompContext& ctx) {
        using namespace APIHash;
        
        HMODULE hPsapi = GetModuleByHash(hash("psapi.dll"));
        if (!hPsapi) {
            // Загружаем psapi.dll если не загружен
            auto LoadLib = GetFunc<HMODULE(WINAPI*)(LPCSTR)>(Hashes::kernel32_dll, Hashes::LoadLibraryA);
            if (LoadLib) {
                char psapi[] = {'p','s','a','p','i','.','d','l','l',0};
                hPsapi = LoadLib(psapi);
            }
        }
        if (!hPsapi) return false;

        constexpr DWORD EnumProcessModules_hash = hash("EnumProcessModules");
        constexpr DWORD GetModuleInformation_hash = hash("GetModuleInformation");
        constexpr DWORD GetModuleBaseNameA_hash = hash("GetModuleBaseNameA");

        ctx.EnumProcessModules = reinterpret_cast<pEnumProcessModules>(
            APIHash::GetProcByHash(hPsapi, EnumProcessModules_hash));
        ctx.GetModuleInformation = reinterpret_cast<pGetModuleInformation>(
            APIHash::GetProcByHash(hPsapi, GetModuleInformation_hash));
        ctx.GetModuleBaseNameA = reinterpret_cast<pGetModuleBaseNameA>(
            APIHash::GetProcByHash(hPsapi, GetModuleBaseNameA_hash));

        return (ctx.EnumProcessModules && ctx.GetModuleInformation && ctx.GetModuleBaseNameA);
    }

    // Поиск подходящего модуля для stomping
    // Критерии: небольшой размер, редко используется
    inline HMODULE FindStompTarget(HANDLE hProcess, const StompContext& ctx, DWORD requiredSize) {
        HMODULE modules[1024];
        DWORD needed;

        if (!ctx.EnumProcessModules(hProcess, modules, sizeof(modules), &needed))
            return nullptr;

        DWORD moduleCount = needed / sizeof(HMODULE);

        // Ищем подходящий модуль
        for (DWORD i = 0; i < moduleCount; i++) {
            MODULEINFO modInfo;
            if (ctx.GetModuleInformation(hProcess, modules[i], &modInfo, sizeof(modInfo))) {
                
                // Пропускаем основной модуль и системные DLL
                char moduleName[MAX_PATH];
                if (ctx.GetModuleBaseNameA(hProcess, modules[i], moduleName, sizeof(moduleName))) {
                    
                    // Список кандидатов на stomping (редко используемые DLL)
                    const char* targets[] = {
                        "d3d9.dll",      // DirectX (если игра на Vulkan/OpenGL)
                        "winmm.dll",     // Multimedia (часто загружена но не используется)
                        "version.dll",   // Version info (загружается но редко вызывается)
                        "profapi.dll",   // Profile API
                        "dwmapi.dll"     // Desktop Window Manager
                    };

                    for (auto target : targets) {
                        // Сравнение без учёта регистра
                        bool match = true;
                        for (int j = 0; target[j] && moduleName[j]; j++) {
                            char c1 = moduleName[j];
                            char c2 = target[j];
                            if (c1 >= 'A' && c1 <= 'Z') c1 += 32;
                            if (c2 >= 'A' && c2 <= 'Z') c2 += 32;
                            if (c1 != c2) {
                                match = false;
                                break;
                            }
                        }

                        if (match && modInfo.SizeOfImage >= requiredSize) {
                            return modules[i];
                        }
                    }
                }
            }
        }

        return nullptr;
    }

    // Stomp модуля нашим кодом
    inline bool StompModule(HANDLE hProcess, HMODULE hTargetModule, 
                           const BYTE* dllBuffer, SIZE_T dllSize,
                           LPVOID& outBase) {
        using namespace APIHash;

        auto WriteProc = GetFunc<BOOL(WINAPI*)(HANDLE, LPVOID, LPCVOID, SIZE_T, SIZE_T*)>(
            Hashes::kernel32_dll, Hashes::WriteProcessMemory);
        auto VirtProtect = GetFunc<BOOL(WINAPI*)(HANDLE, LPVOID, SIZE_T, DWORD, PDWORD)>(
            Hashes::kernel32_dll, Hashes::VirtualProtectEx);

        if (!WriteProc || !VirtProtect) return false;

        // Меняем защиту на RW
        DWORD oldProtect;
        if (!VirtProtect(hProcess, hTargetModule, dllSize, PAGE_READWRITE, &oldProtect))
            return false;

        // Записываем наши заголовки
        PIMAGE_DOS_HEADER pDos = reinterpret_cast<PIMAGE_DOS_HEADER>(dllBuffer);
        PIMAGE_NT_HEADERS pNt = reinterpret_cast<PIMAGE_NT_HEADERS>(dllBuffer + pDos->e_lfanew);

        WriteProc(hProcess, hTargetModule, dllBuffer, pNt->OptionalHeader.SizeOfHeaders, nullptr);

        // Записываем секции
        PIMAGE_SECTION_HEADER pSection = IMAGE_FIRST_SECTION(pNt);
        for (WORD i = 0; i < pNt->FileHeader.NumberOfSections; i++, pSection++) {
            if (pSection->SizeOfRawData) {
                WriteProc(hProcess,
                         reinterpret_cast<BYTE*>(hTargetModule) + pSection->VirtualAddress,
                         dllBuffer + pSection->PointerToRawData,
                         pSection->SizeOfRawData,
                         nullptr);
            }
        }

        // Восстанавливаем правильные права для секций
        pSection = IMAGE_FIRST_SECTION(pNt);
        for (WORD i = 0; i < pNt->FileHeader.NumberOfSections; i++, pSection++) {
            DWORD protection = PAGE_READONLY;
            
            if (pSection->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
                protection = PAGE_EXECUTE_READ;
            } else if (pSection->Characteristics & IMAGE_SCN_MEM_WRITE) {
                protection = PAGE_READWRITE;
            }

            VirtProtect(hProcess,
                       reinterpret_cast<BYTE*>(hTargetModule) + pSection->VirtualAddress,
                       pSection->Misc.VirtualSize,
                       protection,
                       &oldProtect);
        }

        outBase = hTargetModule;
        return true;
    }
}
