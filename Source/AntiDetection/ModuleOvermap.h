#pragma once
#include <Windows.h>
#include <string>

// Module Overmapping - замена легитимного модуля кодом чита
// Обходит детектирование Unbacked Memory
class ModuleOvermap {
public:
    // Перезаписывает легитимный неиспользуемый модуль кодом чита
    static bool OvermapModule(const wchar_t* targetModule, void* cheatCode, size_t cheatSize);
    
    // Найти неиспользуемый модуль для замены
    static std::wstring FindUnusedModule();
    
    // Проверить, использует ли игра этот модуль
    static bool IsModuleUsed(const wchar_t* moduleName);
    
private:
    // Загрузить легитимный модуль
    static HMODULE LoadLegitModule(const wchar_t* modulePath);
    
    // Заменить код модуля нашим кодом
    static bool ReplaceModuleCode(HMODULE hModule, void* newCode, size_t newSize);
};
