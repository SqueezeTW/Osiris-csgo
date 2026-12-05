#include "VEHHook.h"
#include <iostream>

void* VEHHook::g_vehHandle = nullptr;
std::unordered_map<void*, VEHHook::HookData> VEHHook::g_hooks;
std::mutex VEHHook::g_hooksMutex;
bool VEHHook::g_initialized = false;

bool VEHHook::Initialize() {
    if (g_initialized)
        return true;
    
    // Регистрируем VEH обработчик с наивысшим приоритетом
    g_vehHandle = AddVectoredExceptionHandler(1, VectoredHandler);
    
    if (!g_vehHandle)
        return false;
    
    g_initialized = true;
    return true;
}

void VEHHook::Shutdown() {
    if (!g_initialized)
        return;
    
    // Удаляем все хуки
    std::lock_guard<std::mutex> lock(g_hooksMutex);
    
    for (auto& [address, hookData] : g_hooks) {
        if (hookData.oldProtection != 0) {
            DWORD temp;
            VirtualProtect(hookData.targetAddress, 1, hookData.oldProtection, &temp);
        }
    }
    
    g_hooks.clear();
    
    // Удаляем VEH обработчик
    if (g_vehHandle) {
        RemoveVectoredExceptionHandler(g_vehHandle);
        g_vehHandle = nullptr;
    }
    
    g_initialized = false;
}

bool VEHHook::AddHook(void* targetFunction, HookCallback callback) {
    if (!g_initialized || !targetFunction || !callback)
        return false;
    
    std::lock_guard<std::mutex> lock(g_hooksMutex);
    
    // Проверяем, не захучен ли уже
    if (g_hooks.find(targetFunction) != g_hooks.end())
        return false;
    
    // Получаем адрес страницы памяти
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(targetFunction, &mbi, sizeof(mbi)))
        return false;
    
    // Сохраняем старую защиту
    DWORD oldProtection = mbi.Protect;
    
    // Устанавливаем PAGE_GUARD на страницу
    DWORD newProtection = mbi.Protect | PAGE_GUARD;
    DWORD temp;
    
    if (!VirtualProtect(mbi.BaseAddress, mbi.RegionSize, newProtection, &temp))
        return false;
    
    // Сохраняем информацию о хуке
    HookData hookData;
    hookData.targetAddress = targetFunction;
    hookData.callback = callback;
    hookData.oldProtection = oldProtection;
    hookData.enabled = true;
    hookData.insideHook = false;
    
    g_hooks[targetFunction] = hookData;
    
    return true;
}

bool VEHHook::RemoveHook(void* targetFunction) {
    if (!g_initialized || !targetFunction)
        return false;
    
    std::lock_guard<std::mutex> lock(g_hooksMutex);
    
    auto it = g_hooks.find(targetFunction);
    if (it == g_hooks.end())
        return false;
    
    // Восстанавливаем старую защиту
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(it->second.targetAddress, &mbi, sizeof(mbi))) {
        DWORD temp;
        VirtualProtect(mbi.BaseAddress, mbi.RegionSize, it->second.oldProtection, &temp);
    }
    
    g_hooks.erase(it);
    return true;
}

void VEHHook::EnableHook(void* targetFunction, bool enable) {
    std::lock_guard<std::mutex> lock(g_hooksMutex);
    
    auto it = g_hooks.find(targetFunction);
    if (it != g_hooks.end()) {
        it->second.enabled = enable;
    }
}

LONG CALLBACK VEHHook::VectoredHandler(EXCEPTION_POINTERS* exceptionInfo) {
    // Проверяем тип исключения - нас интересует только GUARD_PAGE
    if (exceptionInfo->ExceptionRecord->ExceptionCode != STATUS_GUARD_PAGE_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    
    void* exceptionAddress = exceptionInfo->ExceptionRecord->ExceptionAddress;
    
    std::lock_guard<std::mutex> lock(g_hooksMutex);
    
    // Ищем хук для этого адреса
    for (auto& [address, hookData] : g_hooks) {
        // Проверяем, находится ли исключение в нашей захукованной функции
        MEMORY_BASIC_INFORMATION mbi;
        VirtualQuery(hookData.targetAddress, &mbi, sizeof(mbi));
        
        if (exceptionAddress >= mbi.BaseAddress && 
            exceptionAddress < static_cast<BYTE*>(mbi.BaseAddress) + mbi.RegionSize) {
            
            // Проверяем, включен ли хук и не внутри ли мы уже хука (защита от рекурсии)
            if (!hookData.enabled || hookData.insideHook) {
                // Восстанавливаем PAGE_GUARD для следующего вызова
                DWORD temp;
                VirtualProtect(mbi.BaseAddress, mbi.RegionSize, mbi.Protect | PAGE_GUARD, &temp);
                return EXCEPTION_CONTINUE_EXECUTION;
            }
            
            // Отмечаем что мы внутри хука
            hookData.insideHook = true;
            
            // Вызываем callback чита
            void* returnAddress = reinterpret_cast<void*>(exceptionInfo->ContextRecord->Rsp);
#if defined(_M_X64) || defined(__x86_64__)
            void* newReturnAddress = hookData.callback(returnAddress, reinterpret_cast<void*>(exceptionInfo->ContextRecord->Rsp));
            
            // Если callback вернул новый адрес возврата, перенаправляем выполнение
            if (newReturnAddress) {
                exceptionInfo->ContextRecord->Rip = reinterpret_cast<DWORD64>(newReturnAddress);
            }
#elif defined(_M_IX86) || defined(__i386__)
            void* newReturnAddress = hookData.callback(returnAddress, reinterpret_cast<void*>(exceptionInfo->ContextRecord->Esp));
            
            if (newReturnAddress) {
                exceptionInfo->ContextRecord->Eip = reinterpret_cast<DWORD>(newReturnAddress);
            }
#endif
            
            // Снимаем флаг
            hookData.insideHook = false;
            
            // Восстанавливаем PAGE_GUARD для следующего вызова
            DWORD temp;
            VirtualProtect(mbi.BaseAddress, mbi.RegionSize, mbi.Protect | PAGE_GUARD, &temp);
            
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    
    // Это не наше исключение
    return EXCEPTION_CONTINUE_SEARCH;
}
