#pragma once
#include <Windows.h>

// Thread Hijacking - перехват легитимного потока игры вместо создания своего
class ThreadHijack {
public:
    // Упрощённый тип - обычная функция без параметров
    using InitFunction = void(*)();
    
    // Захватить легитимный поток и выполнить функцию инициализации
    static bool HijackThread(InitFunction initFunc);
    
    // Найти подходящий поток для захвата
    static DWORD FindSuitableThread();
    
    // Проверить, безопасно ли захватывать этот поток
    static bool IsThreadSafe(DWORD threadId);
    
private:
    // Выполнить код в контексте чужого потока
    static bool ExecuteInThread(HANDLE hThread, void* codeAddress);
    
    // Shellcode для вызова нашей функции
    static void __stdcall HijackShellcode(void* pFuncPtr);
};
