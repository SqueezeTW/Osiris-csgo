#include "StackSpoof.h"
#include <Psapi.h>
#include <vector>
#include <algorithm>

#pragma comment(lib, "Psapi.lib")

void* StackSpoof::s_legitReturnAddress = nullptr;

void* StackSpoof::GetLegitReturnAddress() {
    if (s_legitReturnAddress) {
        return s_legitReturnAddress;
    }
    
    // Пробуем разные модули по приоритету
    std::vector<const char*> modules = {
        "ntdll.dll",      // Системная DLL - наименее подозрительна
        "kernel32.dll",   // Базовая системная DLL
        "engine.dll",     // Source Engine DLL
        "client.dll"      // Client DLL
    };
    
    for (const char* moduleName : modules) {
        void* gadget = FindRetGadget(moduleName);
        if (gadget) {
            s_legitReturnAddress = gadget;
            return gadget;
        }
    }
    
    return nullptr;
}

void* StackSpoof::FindRetGadget(const char* moduleName) {
    HMODULE hModule = GetModuleHandleA(moduleName);
    if (!hModule) {
        return nullptr;
    }
    
    // Получаем информацию о модуле
    MODULEINFO modInfo;
    if (!GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(modInfo))) {
        return nullptr;
    }
    
    // Ищем простой RET gadget (0xC3)
    // Желательно в коде, который редко выполняется
    BYTE* pModuleBase = static_cast<BYTE*>(modInfo.lpBaseOfDll);
    SIZE_T moduleSize = modInfo.SizeOfImage;
    
    // Сканируем последнюю четверть модуля (там обычно редко используемый код)
    BYTE* scanStart = pModuleBase + (moduleSize * 3 / 4);
    BYTE* scanEnd = pModuleBase + moduleSize;
    
    for (BYTE* p = scanStart; p < scanEnd - 1; p++) {
        // Ищем паттерн: RET (0xC3) или RET n (0xC2)
        if (*p == 0xC3 || *p == 0xC2) {
            // Проверяем что память исполняемая
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQuery(p, &mbi, sizeof(mbi))) {
                if (mbi.Protect == PAGE_EXECUTE_READ || 
                    mbi.Protect == PAGE_EXECUTE_READWRITE) {
                    return p;
                }
            }
        }
    }
    
    return nullptr;
}

// Шаблонная реализация CallWithSpoofedStack
template<typename Ret, typename... Args>
Ret StackSpoof::CallWithSpoofedStack(Ret(__fastcall* func)(Args...), Args... args) {
    void* legitReturn = GetLegitReturnAddress();
    if (!legitReturn) {
        // Если не нашли легитимный адрес, вызываем без спуфинга
        return func(args...);
    }
    
    // TODO: Требуется ассемблерная реализация или использование ROP
    // Inline assembly недоступен в x64 режиме MSVC
    // Временно вызываем без спуфинга
    return func(args...);
}

// Явные инстанциации для часто используемых типов
template bool StackSpoof::CallWithSpoofedStack<bool>(bool(__fastcall*)(void*), void*);
template void* StackSpoof::CallWithSpoofedStack<void*>(void*(__fastcall*)(void*), void*);
template int StackSpoof::CallWithSpoofedStack<int>(int(__fastcall*)(void*), void*);
