#include "ThreadHijack.h"
#include <TlHelp32.h>
#include <vector>
#include <new>

bool ThreadHijack::HijackThread(InitFunction initFunc) {
    // 1. Находим подходящий поток
    DWORD targetThreadId = FindSuitableThread();
    if (targetThreadId == 0) {
        return false;
    }
    
    // 2. Открываем поток
    HANDLE hThread = OpenThread(THREAD_ALL_ACCESS, FALSE, targetThreadId);
    if (!hThread) {
        return false;
    }
    
    // 3. Приостанавливаем поток
    if (SuspendThread(hThread) == (DWORD)-1) {
        CloseHandle(hThread);
        return false;
    }
    
    // 4. Получаем контекст потока
    CONTEXT ctx;
    ctx.ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(hThread, &ctx)) {
        ResumeThread(hThread);
        CloseHandle(hThread);
        return false;
    }
    
    // 5. Сохраняем указатель на функцию для передачи в shellcode
    void* funcPtr = reinterpret_cast<void*>(initFunc);
    
    // 6. Выделяем память для shellcode
    const SIZE_T shellcodeSize = 256; // Достаточно для простого shellcode
    void* pShellcode = VirtualAlloc(nullptr, shellcodeSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!pShellcode) {
        ResumeThread(hThread);
        CloseHandle(hThread);
        return false;
    }
    
    // Простой shellcode для x64: вызвать callback и вернуться
#if defined(_M_X64) || defined(__x86_64__)
    BYTE shellcode[] = {
        0x48, 0x83, 0xEC, 0x28,        // sub rsp, 0x28 (shadow space)
        0x48, 0xB9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rcx, <funcPtr>
        0xFF, 0xD1,                     // call rcx
        0x48, 0x83, 0xC4, 0x28,        // add rsp, 0x28
        0xC3                            // ret
    };
    
    // Вставляем адрес функции в shellcode
    *reinterpret_cast<void**>(&shellcode[6]) = funcPtr;
    
    memcpy(pShellcode, shellcode, sizeof(shellcode));
#elif defined(_M_IX86) || defined(__i386__)
    BYTE shellcode[] = {
        0xB8, 0x00, 0x00, 0x00, 0x00,  // mov eax, <funcPtr>
        0xFF, 0xD0,                     // call eax
        0xC3                            // ret
    };
    
    *reinterpret_cast<void**>(&shellcode[1]) = funcPtr;
    memcpy(pShellcode, shellcode, sizeof(shellcode));
#endif
    
    // 7. Модифицируем контекст потока
#if defined(_M_X64) || defined(__x86_64__)
    // x64: сохраняем старый RIP в стеке
    ctx.Rsp -= 8;
    DWORD64 oldRip = ctx.Rip;
    WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(ctx.Rsp), &oldRip, 8, nullptr);
    
    // Устанавливаем новый RIP на наш shellcode
    ctx.Rip = reinterpret_cast<DWORD64>(pShellcode);
#elif defined(_M_IX86) || defined(__i386__)
    // x86: сохраняем старый EIP в стеке
    ctx.Esp -= 4;
    DWORD oldEip = ctx.Eip;
    WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(ctx.Esp), &oldEip, 4, nullptr);
    
    // Устанавливаем новый EIP на наш shellcode
    ctx.Eip = reinterpret_cast<DWORD>(pShellcode);
#endif
    
    // 8. Применяем изменённый контекст
    if (!SetThreadContext(hThread, &ctx)) {
        VirtualFree(pShellcode, 0, MEM_RELEASE);
        VirtualFree(pInitFunc, 0, MEM_RELEASE);
        ResumeThread(hThread);
        CloseHandle(hThread);
        return false;
    }
    
    // 9. Возобновляем выполнение потока
    ResumeThread(hThread);
    CloseHandle(hThread);
    
    return true;
}

DWORD ThreadHijack::FindSuitableThread() {
    DWORD currentProcessId = GetCurrentProcessId();
    DWORD currentThreadId = GetCurrentThreadId();
    
    // Создаём снимок всех потоков
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    
    THREADENTRY32 te32;
    te32.dwSize = sizeof(THREADENTRY32);
    
    std::vector<DWORD> candidates;
    
    // Перебираем все потоки
    if (Thread32First(hSnapshot, &te32)) {
        do {
            // Ищем потоки нашего процесса (кроме текущего)
            if (te32.th32OwnerProcessID == currentProcessId && 
                te32.th32ThreadID != currentThreadId) {
                
                // Проверяем безопасность захвата
                if (IsThreadSafe(te32.th32ThreadID)) {
                    candidates.push_back(te32.th32ThreadID);
                }
            }
        } while (Thread32Next(hSnapshot, &te32));
    }
    
    CloseHandle(hSnapshot);
    
    // Возвращаем первый подходящий поток
    return candidates.empty() ? 0 : candidates[0];
}

bool ThreadHijack::IsThreadSafe(DWORD threadId) {
    // Открываем поток для проверки
    HANDLE hThread = OpenThread(THREAD_QUERY_INFORMATION, FALSE, threadId);
    if (!hThread) {
        return false;
    }
    
    // Проверяем, не критичный ли это поток
    BOOL isCritical = FALSE;
    
    // TODO: Добавить более сложные проверки:
    // - Не главный поток (GUI)
    // - Не поток рендеринга (критичен для FPS)
    // - Желательно поток с низким приоритетом
    
    CloseHandle(hThread);
    return true;
}

void __stdcall ThreadHijack::HijackShellcode(void* pFuncPtr) {
    // Вызываем функцию инициализации
    if (pFuncPtr) {
        auto funcPtr = reinterpret_cast<void(*)()>(pFuncPtr);
        funcPtr();
    }
    
    // Возвращаемся к оригинальному коду потока
    // (адрес возврата был сохранён в стеке при модификации контекста)
}
