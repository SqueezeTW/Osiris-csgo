#pragma once
#include <Windows.h>
#include <unordered_map>
#include <mutex>

// VEH Hook на основе Page Guard - не модифицирует байты функции
class VEHHook {
public:
    // Простой function pointer вместо std::function (избегаем __vectorcall)
    using HookCallback = void*(__cdecl *)(void* returnAddress, void* stackPointer);
    
    static bool Initialize();
    static void Shutdown();
    
    // Добавить хук на функцию
    static bool AddHook(void* targetFunction, HookCallback callback);
    
    // Удалить хук
    static bool RemoveHook(void* targetFunction);
    
    // Включить/выключить хук
    static void EnableHook(void* targetFunction, bool enable);
    
private:
    struct HookData {
        void* targetAddress;
        HookCallback callback;
        DWORD oldProtection;
        bool enabled;
        bool insideHook; // Для предотвращения рекурсии
    };
    
    static LONG CALLBACK VectoredHandler(EXCEPTION_POINTERS* exceptionInfo);
    static void* g_vehHandle;
    static std::unordered_map<void*, HookData> g_hooks;
    static std::mutex g_hooksMutex;
    static bool g_initialized;
};
