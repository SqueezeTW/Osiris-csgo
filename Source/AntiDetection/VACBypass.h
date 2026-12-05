#pragma once
#include <Windows.h>
#include <vector>
#include <string>

class VACBypass {
public:
    static void Initialize();
    
    // Очистка PE заголовков
    static void ErasePEHeaders();
    
    // Скрытие модуля из PEB
    static void HideModule(HMODULE hModule);
    
    // Обход сканирования памяти
    static void ProtectMemoryRegions();
    
    // Очистка Import Table
    static void EraseImportTable();
    
    // Отключение VAC скриншотов
    static void DisableVACScreenshots();
    
    // Антидебаг
    static bool IsDebuggerPresent();
    
private:
    static void UnlinkModuleFromPEB(HMODULE hModule);
    static std::vector<MEMORY_BASIC_INFORMATION> suspiciousRegions;
};
