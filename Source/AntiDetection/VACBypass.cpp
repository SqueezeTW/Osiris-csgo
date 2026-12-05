#include "VACBypass.h"
#include <winternl.h>
#include <TlHelp32.h>
#include <Psapi.h>

#pragma comment(lib, "ntdll.lib")
#pragma comment(lib, "Psapi.lib")

// Определяем недостающие макросы и структуры
#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

#ifndef CONTAINING_RECORD
#define CONTAINING_RECORD(address, type, field) \
    ((type *)((PCHAR)(address) - (ULONG_PTR)(&((type *)0)->field)))
#endif

std::vector<MEMORY_BASIC_INFORMATION> VACBypass::suspiciousRegions;

void VACBypass::Initialize() {
    ErasePEHeaders();
    HideModule(nullptr); // Скрываем текущий модуль
    ProtectMemoryRegions();
    
    // Дополнительная защита: затираем Import Address Table
    EraseImportTable();
    
    // Защита от скриншотов VAC
    DisableVACScreenshots();
}

void VACBypass::ErasePEHeaders() {
    // Получаем базовый адрес текущего модуля
    HMODULE hModule = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&ErasePEHeaders), &hModule);
    
    if (!hModule)
        return;

    PIMAGE_DOS_HEADER pDosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(hModule);
    PIMAGE_NT_HEADERS pNtHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<BYTE*>(hModule) + pDosHeader->e_lfanew);
    
    // Получаем размер заголовков
    DWORD headerSize = pNtHeaders->OptionalHeader.SizeOfHeaders;
    
    // Изменяем защиту памяти
    DWORD oldProtect;
    if (VirtualProtect(hModule, headerSize, PAGE_READWRITE, &oldProtect)) {
        // Затираем заголовки нулями
        SecureZeroMemory(hModule, headerSize);
        
        // Восстанавливаем защиту
        VirtualProtect(hModule, headerSize, oldProtect, &oldProtect);
    }
}

void VACBypass::HideModule(HMODULE hModule) {
    if (!hModule) {
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(&HideModule), &hModule);
    }
    
    if (!hModule)
        return;

    UnlinkModuleFromPEB(hModule);
}

void VACBypass::UnlinkModuleFromPEB(HMODULE hModule) {
    // Получаем PEB
#if defined(_M_X64) || defined(__x86_64__)
    PPEB pPeb = reinterpret_cast<PPEB>(__readgsqword(0x60));
#else
    PPEB pPeb = reinterpret_cast<PPEB>(__readfsdword(0x30));
#endif
    
    if (!pPeb)
        return;

    // Получаем загрузчик данных
    PPEB_LDR_DATA pLdr = pPeb->Ldr;
    
    if (!pLdr)
        return;

    // Ищем наш модуль в списках
    PLIST_ENTRY pListHead = &pLdr->InMemoryOrderModuleList;
    PLIST_ENTRY pListEntry = pListHead->Flink;
    
    while (pListEntry != pListHead) {
        PLDR_DATA_TABLE_ENTRY pEntry = CONTAINING_RECORD(pListEntry, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
        
        if (pEntry->DllBase == hModule) {
            // Отвязываем из InLoadOrderModuleList
            if (pEntry->InLoadOrderLinks.Flink && pEntry->InLoadOrderLinks.Blink) {
                pEntry->InLoadOrderLinks.Flink->Blink = pEntry->InLoadOrderLinks.Blink;
                pEntry->InLoadOrderLinks.Blink->Flink = pEntry->InLoadOrderLinks.Flink;
            }
            
            // Отвязываем из InMemoryOrderModuleList
            if (pEntry->InMemoryOrderLinks.Flink && pEntry->InMemoryOrderLinks.Blink) {
                pEntry->InMemoryOrderLinks.Flink->Blink = pEntry->InMemoryOrderLinks.Blink;
                pEntry->InMemoryOrderLinks.Blink->Flink = pEntry->InMemoryOrderLinks.Flink;
            }
            
            // Отвязываем из InInitializationOrderModuleList
            if (pEntry->InInitializationOrderLinks.Flink && pEntry->InInitializationOrderLinks.Blink) {
                pEntry->InInitializationOrderLinks.Flink->Blink = pEntry->InInitializationOrderLinks.Blink;
                pEntry->InInitializationOrderLinks.Blink->Flink = pEntry->InInitializationOrderLinks.Flink;
            }
            
            break;
        }
        
        pListEntry = pListEntry->Flink;
    }
}

void VACBypass::ProtectMemoryRegions() {
    // Получаем базовый адрес модуля
    HMODULE hModule = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&ProtectMemoryRegions), &hModule);
    
    if (!hModule)
        return;

    MEMORY_BASIC_INFORMATION mbi;
    BYTE* address = reinterpret_cast<BYTE*>(hModule);
    
    // Проходим по всем регионам памяти модуля
    while (VirtualQuery(address, &mbi, sizeof(mbi))) {
        // Если регион принадлежит нашему модулю
        if (mbi.AllocationBase == hModule) {
            // Изменяем защиту на PAGE_EXECUTE_READ (менее подозрительно для VAC)
            if (mbi.Protect == PAGE_EXECUTE_READWRITE) {
                DWORD oldProtect;
                VirtualProtect(mbi.BaseAddress, mbi.RegionSize, PAGE_EXECUTE_READ, &oldProtect);
            }
        }
        
        address += mbi.RegionSize;
        
        // Если вышли за пределы модуля
        if (mbi.AllocationBase != hModule)
            break;
    }
}

bool VACBypass::IsDebuggerPresent() {
    // Проверка через PEB
#if defined(_M_X64) || defined(__x86_64__)
    PPEB pPeb = reinterpret_cast<PPEB>(__readgsqword(0x60));
#else
    PPEB pPeb = reinterpret_cast<PPEB>(__readfsdword(0x30));
#endif
    
    if (pPeb && pPeb->BeingDebugged)
        return true;
    
    // Проверка через NtQueryInformationProcess
    typedef NTSTATUS(WINAPI* pNtQueryInformationProcess)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG, PULONG);
    
    HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
    if (!hNtdll)
        return false;
    
    auto NtQueryInformationProcess = reinterpret_cast<pNtQueryInformationProcess>(GetProcAddress(hNtdll, "NtQueryInformationProcess"));
    if (!NtQueryInformationProcess)
        return false;
    
    DWORD debugPort = 0;
    NTSTATUS status = NtQueryInformationProcess(GetCurrentProcess(), ProcessDebugPort, &debugPort, sizeof(debugPort), nullptr);
    
    if (NT_SUCCESS(status) && debugPort != 0)
        return true;
    
    return false;
}


void VACBypass::EraseImportTable() {
    // Получаем базовый адрес текущего модуля
    HMODULE hModule = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&EraseImportTable), &hModule);
    
    if (!hModule)
        return;

    PIMAGE_DOS_HEADER pDosHeader = reinterpret_cast<PIMAGE_DOS_HEADER>(hModule);
    PIMAGE_NT_HEADERS pNtHeaders = reinterpret_cast<PIMAGE_NT_HEADERS>(reinterpret_cast<BYTE*>(hModule) + pDosHeader->e_lfanew);
    
    // Получаем Import Directory
    DWORD importDirRVA = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    DWORD importDirSize = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].Size;
    
    if (importDirRVA == 0 || importDirSize == 0)
        return;
    
    PIMAGE_IMPORT_DESCRIPTOR pImportDescriptor = reinterpret_cast<PIMAGE_IMPORT_DESCRIPTOR>(
        reinterpret_cast<BYTE*>(hModule) + importDirRVA);
    
    // Изменяем защиту памяти
    DWORD oldProtect;
    if (VirtualProtect(pImportDescriptor, importDirSize, PAGE_READWRITE, &oldProtect)) {
        // Затираем Import Table
        SecureZeroMemory(pImportDescriptor, importDirSize);
        
        // Восстанавливаем защиту
        VirtualProtect(pImportDescriptor, importDirSize, oldProtect, &oldProtect);
    }
}

void VACBypass::DisableVACScreenshots() {
    // VAC может делать скриншоты через DirectX/GDI
    // Хукаем функции создания скриншотов и возвращаем пустой результат
    
    HMODULE hUser32 = GetModuleHandleA("user32.dll");
    if (!hUser32)
        return;
    
    // TODO: Хук на BitBlt, GetDC и другие функции скриншотов
    // Можно использовать VEH хуки для этого
}
