#pragma once
#include <Windows.h>
#include <winternl.h>
#include <cstdint>

// Динамический поиск функций по хеш-суммам для обхода статического анализа
namespace DynamicAPI {
    
    // Compile-time hash function (FNV-1a)
    constexpr uint32_t hash(const char* str, uint32_t hash = 0x811c9dc5) {
        return (*str == 0) ? hash : hash((str + 1), (hash ^ static_cast<uint32_t>(*str)) * 0x01000193);
    }

    // Runtime hash function
    inline uint32_t hashRuntime(const char* str) {
        uint32_t hash = 0x811c9dc5;
        while (*str) {
            hash = (hash ^ static_cast<uint32_t>(*str++)) * 0x01000193;
        }
        return hash;
    }

    inline HMODULE GetModuleHandleByHash(uint32_t moduleHash) {
        PPEB peb = reinterpret_cast<PPEB>(__readgsqword(0x60));
        PLIST_ENTRY moduleList = &peb->Ldr->InMemoryOrderModuleList;
        PLIST_ENTRY current = moduleList->Flink;

        while (current != moduleList) {
            PLDR_DATA_TABLE_ENTRY entry = CONTAINING_RECORD(current, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
            
            if (entry->BaseDllName.Buffer) {
                char moduleName[256] = { 0 };
                WideCharToMultiByte(CP_ACP, 0, entry->BaseDllName.Buffer, -1, moduleName, sizeof(moduleName), NULL, NULL);
                
                // Lowercase
                for (int i = 0; moduleName[i]; i++) {
                    if (moduleName[i] >= 'A' && moduleName[i] <= 'Z')
                        moduleName[i] += 32;
                }
                
                if (hashRuntime(moduleName) == moduleHash) {
                    return reinterpret_cast<HMODULE>(entry->DllBase);
                }
            }
            current = current->Flink;
        }
        return nullptr;
    }

    inline FARPROC GetProcAddressByHash(HMODULE hModule, uint32_t functionHash) {
        if (!hModule) return nullptr;

        PIMAGE_DOS_HEADER dosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(hModule);
        if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;

        PIMAGE_NT_HEADERS ntHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(
            reinterpret_cast<BYTE*>(hModule) + dosHeader->e_lfanew);
        if (ntHeaders->Signature != IMAGE_NT_SIGNATURE) return nullptr;

        PIMAGE_EXPORT_DIRECTORY exportDir = reinterpret_cast<PIMAGE_EXPORT_DIRECTORY>(
            reinterpret_cast<BYTE*>(hModule) + 
            ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);

        DWORD* nameRVAs = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(hModule) + exportDir->AddressOfNames);
        WORD* ordinals = reinterpret_cast<WORD*>(reinterpret_cast<BYTE*>(hModule) + exportDir->AddressOfNameOrdinals);
        DWORD* functionRVAs = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(hModule) + exportDir->AddressOfFunctions);

        for (DWORD i = 0; i < exportDir->NumberOfNames; i++) {
            const char* functionName = reinterpret_cast<const char*>(reinterpret_cast<BYTE*>(hModule) + nameRVAs[i]);
            
            if (hashRuntime(functionName) == functionHash) {
                return reinterpret_cast<FARPROC>(reinterpret_cast<BYTE*>(hModule) + functionRVAs[ordinals[i]]);
            }
        }
        return nullptr;
    }

    // Wrapper для удобного вызова
    template<typename T>
    inline T GetFunction(const char* moduleName, const char* functionName) {
        uint32_t moduleHash = hashRuntime(moduleName);
        uint32_t functionHash = hashRuntime(functionName);
        
        HMODULE hModule = GetModuleHandleByHash(moduleHash);
        if (!hModule) return nullptr;
        
        return reinterpret_cast<T>(GetProcAddressByHash(hModule, functionHash));
    }

    // Предопределенные хеши для часто используемых функций
    namespace Hashes {
        constexpr uint32_t kernel32_dll = hash("kernel32.dll");
        constexpr uint32_t ntdll_dll = hash("ntdll.dll");
        constexpr uint32_t user32_dll = hash("user32.dll");
        
        constexpr uint32_t VirtualAlloc = hash("VirtualAlloc");
        constexpr uint32_t VirtualProtect = hash("VirtualProtect");
        constexpr uint32_t LoadLibraryA = hash("LoadLibraryA");
        constexpr uint32_t GetProcAddress = hash("GetProcAddress");
        constexpr uint32_t CreateThread = hash("CreateThread");
        constexpr uint32_t OpenProcess = hash("OpenProcess");
        constexpr uint32_t WriteProcessMemory = hash("WriteProcessMemory");
        constexpr uint32_t ReadProcessMemory = hash("ReadProcessMemory");
        constexpr uint32_t VirtualAllocEx = hash("VirtualAllocEx");
        constexpr uint32_t CreateRemoteThread = hash("CreateRemoteThread");
    }
}

// Макросы для удобного использования
#define DYNAMIC_CALL(module, function) DynamicAPI::GetFunction<decltype(&function)>(module, #function)
#define HASH_MODULE(name) DynamicAPI::hash(name)
#define HASH_FUNCTION(name) DynamicAPI::hash(name)
