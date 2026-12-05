#pragma once
#include <Windows.h>
#include <winternl.h>

// Direct Syscalls - обход user-mode хуков на LoadLibraryA/GetProcAddress
// Вызываем ntdll напрямую, минуя kernel32.dll
namespace DirectSyscall {

    // Структуры для LdrLoadDll (аналог LoadLibraryA на уровне ntdll)
    typedef NTSTATUS(NTAPI* pLdrLoadDll)(
        PWCHAR PathToFile,
        ULONG Flags,
        PUNICODE_STRING ModuleFileName,
        PHANDLE ModuleHandle
    );

    typedef NTSTATUS(NTAPI* pLdrGetProcedureAddress)(
        HMODULE ModuleHandle,
        PANSI_STRING FunctionName,
        WORD Ordinal,
        PVOID* FunctionAddress
    );

    struct SyscallContext {
        pLdrLoadDll LdrLoadDll;
        pLdrGetProcedureAddress LdrGetProcedureAddress;
    };

    // Инициализация через прямое обращение к ntdll
    inline bool InitSyscallAPI(SyscallContext& ctx) {
        // Получаем ntdll через PEB (без вызова GetModuleHandle)
#ifdef _WIN64
        PPEB peb = reinterpret_cast<PPEB>(__readgsqword(0x60));
#else
        PPEB peb = reinterpret_cast<PPEB>(__readfsdword(0x30));
#endif

        PLIST_ENTRY moduleList = &peb->Ldr->InMemoryOrderModuleList;
        PLIST_ENTRY current = moduleList->Flink;

        HMODULE hNtdll = nullptr;

        // Ищем ntdll.dll
        while (current != moduleList) {
            PLDR_DATA_TABLE_ENTRY entry = CONTAINING_RECORD(current, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
            
            if (entry->BaseDllName.Buffer) {
                wchar_t* name = entry->BaseDllName.Buffer;
                
                // Проверяем "ntdll.dll"
                bool isNtdll = true;
                wchar_t ntdll[] = L"ntdll.dll";
                for (int i = 0; ntdll[i]; i++) {
                    wchar_t c1 = name[i];
                    wchar_t c2 = ntdll[i];
                    if (c1 >= L'A' && c1 <= L'Z') c1 += 32;
                    if (c2 >= L'A' && c2 <= L'Z') c2 += 32;
                    if (c1 != c2) {
                        isNtdll = false;
                        break;
                    }
                }

                if (isNtdll) {
                    hNtdll = reinterpret_cast<HMODULE>(entry->DllBase);
                    break;
                }
            }
            current = current->Flink;
        }

        if (!hNtdll) return false;

        // Парсим экспорты ntdll вручную
        PIMAGE_DOS_HEADER dosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(hNtdll);
        PIMAGE_NT_HEADERS ntHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(
            reinterpret_cast<BYTE*>(hNtdll) + dosHeader->e_lfanew);

        DWORD exportDirRVA = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
        PIMAGE_EXPORT_DIRECTORY exportDir = reinterpret_cast<PIMAGE_EXPORT_DIRECTORY>(
            reinterpret_cast<BYTE*>(hNtdll) + exportDirRVA);

        DWORD* nameRVAs = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(hNtdll) + exportDir->AddressOfNames);
        WORD* ordinals = reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(hNtdll) + exportDir->AddressOfNameOrdinals);
        DWORD* functionRVAs = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(hNtdll) + exportDir->AddressOfFunctions);

        // Ищем LdrLoadDll и LdrGetProcedureAddress
        for (DWORD i = 0; i < exportDir->NumberOfNames; i++) {
            const char* funcName = reinterpret_cast<const char*>(reinterpret_cast<BYTE*>(hNtdll) + nameRVAs[i]);
            
            // Сравнение строк
            const char* ldrLoad = "LdrLoadDll";
            const char* ldrGetProc = "LdrGetProcedureAddress";
            
            bool matchLoad = true, matchGetProc = true;
            for (int j = 0; ldrLoad[j]; j++) {
                if (funcName[j] != ldrLoad[j]) {
                    matchLoad = false;
                    break;
                }
            }
            for (int j = 0; ldrGetProc[j]; j++) {
                if (funcName[j] != ldrGetProc[j]) {
                    matchGetProc = false;
                    break;
                }
            }

            if (matchLoad) {
                ctx.LdrLoadDll = reinterpret_cast<pLdrLoadDll>(
                    reinterpret_cast<BYTE*>(hNtdll) + functionRVAs[ordinals[i]]);
            }
            if (matchGetProc) {
                ctx.LdrGetProcedureAddress = reinterpret_cast<pLdrGetProcedureAddress>(
                    reinterpret_cast<BYTE*>(hNtdll) + functionRVAs[ordinals[i]]);
            }

            if (ctx.LdrLoadDll && ctx.LdrGetProcedureAddress)
                break;
        }

        return (ctx.LdrLoadDll && ctx.LdrGetProcedureAddress);
    }

    // Обёртка для загрузки модуля (аналог LoadLibraryA)
    inline HMODULE LoadModule(const char* moduleName, const SyscallContext& ctx) {
        // Конвертируем ASCII в UNICODE
        wchar_t wModuleName[MAX_PATH];
        int len = 0;
        while (moduleName[len] && len < MAX_PATH - 1) {
            wModuleName[len] = static_cast<wchar_t>(moduleName[len]);
            len++;
        }
        wModuleName[len] = 0;

        UNICODE_STRING uModuleName;
        uModuleName.Buffer = wModuleName;
        uModuleName.Length = static_cast<USHORT>(len * sizeof(wchar_t));
        uModuleName.MaximumLength = static_cast<USHORT>((len + 1) * sizeof(wchar_t));

        HANDLE hModule = nullptr;
        NTSTATUS status = ctx.LdrLoadDll(nullptr, 0, &uModuleName, &hModule);

        return (NT_SUCCESS(status)) ? reinterpret_cast<HMODULE>(hModule) : nullptr;
    }

    // Обёртка для получения адреса функции (аналог GetProcAddress)
    inline FARPROC GetProcAddr(HMODULE hModule, const char* funcName, const SyscallContext& ctx) {
        ANSI_STRING aFuncName;
        aFuncName.Buffer = const_cast<char*>(funcName);
        aFuncName.Length = 0;
        while (funcName[aFuncName.Length]) aFuncName.Length++;
        aFuncName.MaximumLength = aFuncName.Length + 1;

        PVOID funcAddr = nullptr;
        NTSTATUS status = ctx.LdrGetProcedureAddress(hModule, &aFuncName, 0, &funcAddr);

        return (NT_SUCCESS(status)) ? reinterpret_cast<FARPROC>(funcAddr) : nullptr;
    }
}
