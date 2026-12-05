#pragma once
#include <Windows.h>
#include <winternl.h>
#include <TlHelp32.h>
#include <string>

// КРИТИЧЕСКИ ВАЖНО: Для x86 используем только HIGHLOW!
#ifdef _WIN64
    #define RELOC_FLAG(RelInfo) ((RelInfo >> 12) == IMAGE_REL_BASED_DIR64)
#else
    #define RELOC_FLAG(RelInfo) ((RelInfo >> 12) == IMAGE_REL_BASED_HIGHLOW)
#endif

class ManualMap {
public:
    static bool Inject(DWORD processId, const std::string& dllPath);
    static DWORD GetProcessIdByName(const std::string& processName);
    
private:
    struct MANUAL_MAPPING_DATA {
        using f_LoadLibraryA = HINSTANCE(WINAPI*)(const char* lpLibFilename);
        using f_GetProcAddress = FARPROC(WINAPI*)(HINSTANCE hModule, const char* lpProcName);
        
        LPVOID imageBase;
        
        // Смещения от imageBase
        DWORD ntHeadersOffset;
        DWORD baseRelocationOffset;
        DWORD importDescriptorOffset;
        
        // Указатели на функции kernel32 для разрешения импортов
        f_LoadLibraryA fnLoadLibraryA;
        f_GetProcAddress fnGetProcAddress;
        
        // Флаги отладки
        DWORD debugStage;
        BOOL isInitialized;
    };
    
    // Shellcode
    #pragma runtime_checks("", off)
    #pragma optimize("", off)
    __declspec(noinline) static void __stdcall Shellcode(MANUAL_MAPPING_DATA* pData);
    #pragma optimize("", on)
    #pragma runtime_checks("", restore)
    
    __declspec(noinline) static void ShellcodeEnd();
};
