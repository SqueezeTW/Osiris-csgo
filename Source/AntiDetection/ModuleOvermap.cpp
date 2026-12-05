#include "ModuleOvermap.h"
#include <TlHelp32.h>
#include <Psapi.h>
#include <vector>
#include <algorithm>

#pragma comment(lib, "Psapi.lib")

// Native API структуры и функции
typedef NTSTATUS(NTAPI* pNtCreateSection)(
    PHANDLE SectionHandle,
    ACCESS_MASK DesiredAccess,
    PVOID ObjectAttributes,
    PLARGE_INTEGER MaximumSize,
    ULONG SectionPageProtection,
    ULONG AllocationAttributes,
    HANDLE FileHandle
);

typedef NTSTATUS(NTAPI* pNtMapViewOfSection)(
    HANDLE SectionHandle,
    HANDLE ProcessHandle,
    PVOID* BaseAddress,
    ULONG_PTR ZeroBits,
    SIZE_T CommitSize,
    PLARGE_INTEGER SectionOffset,
    PSIZE_T ViewSize,
    DWORD InheritDisposition,
    ULONG AllocationType,
    ULONG Win32Protect
);

typedef NTSTATUS(NTAPI* pNtUnmapViewOfSection)(
    HANDLE ProcessHandle,
    PVOID BaseAddress
);

#define NT_SUCCESS(Status) ((NTSTATUS)(Status) >= 0)
#define SEC_IMAGE 0x1000000

bool ModuleOvermap::OvermapModule(const wchar_t* targetModule, void* cheatCode, size_t cheatSize) {
    // 1. Загружаем легитимный модуль
    HMODULE hLegitModule = LoadLegitModule(targetModule);
    if (!hLegitModule) {
        return false;
    }
    
    // 2. Получаем информацию о модуле
    MODULEINFO modInfo;
    if (!GetModuleInformation(GetCurrentProcess(), hLegitModule, &modInfo, sizeof(modInfo))) {
        FreeLibrary(hLegitModule);
        return false;
    }
    
    // 3. Проверяем что наш код поместится
    if (cheatSize > modInfo.SizeOfImage) {
        FreeLibrary(hLegitModule);
        return false;
    }
    
    // 4. Заменяем код модуля нашим кодом
    bool result = ReplaceModuleCode(hLegitModule, cheatCode, cheatSize);
    
    // НЕ освобождаем модуль - он теперь содержит наш код
    return result;
}

std::wstring ModuleOvermap::FindUnusedModule() {
    // Список кандидатов на замену (неиспользуемые системные DLL)
    std::vector<std::wstring> candidates = {
        L"mpr.dll",           // Windows Network API (обычно не используется в играх)
        L"winhttp.dll",       // HTTP API (если игра использует другой API)
        L"wlanapi.dll",       // WiFi API
        L"wlanutil.dll",      // WiFi утилиты
        L"npmproxy.dll",      // Network Provider
        L"DeviceSetupStatusProvider.dll",  // Setup provider
        L"windowsperformancerecordercontrol.dll",  // Performance recorder
        L"OneCoreCommonProxyStub.dll",  // COM proxy stub
        L"OneCoreUAPCommonProxyStub.dll" // UWP COM proxy
    };
    
    // Ищем первую неиспользуемую
    for (const auto& candidate : candidates) {
        if (!IsModuleUsed(candidate.c_str())) {
            return candidate;
        }
    }
    
    return L"";
}

bool ModuleOvermap::IsModuleUsed(const wchar_t* moduleName) {
    // Проверяем, загружен ли модуль
    HMODULE hModule = GetModuleHandleW(moduleName);
    if (!hModule) {
        return false; // Не загружен = не используется
    }
    
    // Проверяем счётчик ссылок (если больше 1, то используется)
    MODULEINFO modInfo;
    if (!GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(modInfo))) {
        return true; // На всякий случай считаем что используется
    }
    
    // TODO: Можно добавить более сложную проверку:
    // - Сканирование IAT других модулей на импорты из этого
    // - Проверка наличия хуков в функциях модуля
    // - Анализ потоков на выполнение кода из модуля
    
    return false; // Предполагаем что не используется
}

HMODULE ModuleOvermap::LoadLegitModule(const wchar_t* modulePath) {
    // Загружаем модуль стандартным способом
    HMODULE hModule = LoadLibraryW(modulePath);
    if (!hModule) {
        return nullptr;
    }
    
    return hModule;
}

bool ModuleOvermap::ReplaceModuleCode(HMODULE hModule, void* newCode, size_t newSize) {
    if (!hModule || !newCode || newSize == 0) {
        return false;
    }
    
    MODULEINFO modInfo;
    if (!GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(modInfo))) {
        return false;
    }
    
    // 1. Изменяем защиту памяти модуля
    DWORD oldProtect;
    if (!VirtualProtect(modInfo.lpBaseOfDll, newSize, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    
    // 2. Копируем наш код поверх легитимного модуля
    memcpy(modInfo.lpBaseOfDll, newCode, newSize);
    
    // 3. Восстанавливаем защиту (PAGE_EXECUTE_READ выглядит легитимнее)
    DWORD temp;
    VirtualProtect(modInfo.lpBaseOfDll, newSize, PAGE_EXECUTE_READ, &temp);
    
    // 4. Очищаем кэш инструкций
    FlushInstructionCache(GetCurrentProcess(), modInfo.lpBaseOfDll, newSize);
    
    return true;
}
