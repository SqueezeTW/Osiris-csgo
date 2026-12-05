#pragma once
#include <Windows.h>

// Call Stack Spoofing - подмена адреса возврата в стеке
// Античит видит что вызов пришёл из легитимного модуля, а не из чита
class StackSpoof {
public:
    // Вызвать функцию со спуфингом стека
    template<typename Ret, typename... Args>
    static Ret CallWithSpoofedStack(Ret(__fastcall* func)(Args...), Args... args);
    
    // Получить легитимный адрес для подмены (из ntdll.dll или engine.dll)
    static void* GetLegitReturnAddress();
    
    // Найти подходящий gadget для возврата
    static void* FindRetGadget(const char* moduleName);
    
private:
    // Сохранённый легитимный адрес возврата
    static void* s_legitReturnAddress;
    
    // Ассемблерная обёртка для подмены стека
    static void* __fastcall SpoofStackAsm(void* func, void* legitReturn, ...);
};

// Макрос для удобного вызова со спуфингом
#define CALL_SPOOFED(func, ...) StackSpoof::CallWithSpoofedStack(func, ##__VA_ARGS__)
