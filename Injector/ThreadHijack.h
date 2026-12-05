#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include "APIHash.h"

// Thread Context Hijacking - перехват существующего потока
// НЕ создаём новый поток - используем легитимный поток игры
namespace ThreadHijack {

    // Typedef для функций
    typedef HANDLE(WINAPI* pCreateToolhelp32Snapshot)(DWORD, DWORD);
    typedef BOOL(WINAPI* pThread32First)(HANDLE, LPTHREADENTRY32);
    typedef BOOL(WINAPI* pThread32Next)(HANDLE, LPTHREADENTRY32);
    typedef HANDLE(WINAPI* pOpenThread)(DWORD, BOOL, DWORD);
    typedef DWORD(WINAPI* pSuspendThread)(HANDLE);
    typedef DWORD(WINAPI* pResumeThread)(HANDLE);
    typedef BOOL(WINAPI* pGetThreadContext)(HANDLE, LPCONTEXT);
    typedef BOOL(WINAPI* pSetThreadContext)(HANDLE, const CONTEXT*);

    struct HijackContext {
        pCreateToolhelp32Snapshot CreateToolhelp32Snapshot;
        pThread32First Thread32First;
        pThread32Next Thread32Next;
        pOpenThread OpenThread;
        pSuspendThread SuspendThread;
        pResumeThread ResumeThread;
        pGetThreadContext GetThreadContext;
        pSetThreadContext SetThreadContext;
    };

    // Инициализация функций через хеши
    inline bool InitHijackAPI(HijackContext& ctx) {
        using namespace APIHash;
        
        HMODULE hKernel32 = GetModuleByHash(Hashes::kernel32_dll);
        if (!hKernel32) return false;

        // Хеши для функций работы с потоками
        constexpr DWORD CreateToolhelp32Snapshot_hash = hash("CreateToolhelp32Snapshot");
        constexpr DWORD Thread32First_hash = hash("Thread32First");
        constexpr DWORD Thread32Next_hash = hash("Thread32Next");
        constexpr DWORD OpenThread_hash = hash("OpenThread");
        constexpr DWORD SuspendThread_hash = hash("SuspendThread");
        constexpr DWORD ResumeThread_hash = hash("ResumeThread");
        constexpr DWORD GetThreadContext_hash = hash("GetThreadContext");
        constexpr DWORD SetThreadContext_hash = hash("SetThreadContext");

        ctx.CreateToolhelp32Snapshot = GetFunc<pCreateToolhelp32Snapshot>(Hashes::kernel32_dll, CreateToolhelp32Snapshot_hash);
        ctx.Thread32First = GetFunc<pThread32First>(Hashes::kernel32_dll, Thread32First_hash);
        ctx.Thread32Next = GetFunc<pThread32Next>(Hashes::kernel32_dll, Thread32Next_hash);
        ctx.OpenThread = GetFunc<pOpenThread>(Hashes::kernel32_dll, OpenThread_hash);
        ctx.SuspendThread = GetFunc<pSuspendThread>(Hashes::kernel32_dll, SuspendThread_hash);
        ctx.ResumeThread = GetFunc<pResumeThread>(Hashes::kernel32_dll, ResumeThread_hash);
        ctx.GetThreadContext = GetFunc<pGetThreadContext>(Hashes::kernel32_dll, GetThreadContext_hash);
        ctx.SetThreadContext = GetFunc<pSetThreadContext>(Hashes::kernel32_dll, SetThreadContext_hash);

        return (ctx.CreateToolhelp32Snapshot && ctx.Thread32First && ctx.Thread32Next &&
                ctx.OpenThread && ctx.SuspendThread && ctx.ResumeThread &&
                ctx.GetThreadContext && ctx.SetThreadContext);
    }

    // Поиск подходящего потока для hijack
    inline DWORD FindTargetThread(DWORD processId, const HijackContext& ctx) {
        HANDLE hSnapshot = ctx.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) return 0;

        THREADENTRY32 te32 = { sizeof(THREADENTRY32) };
        DWORD targetThreadId = 0;

        if (ctx.Thread32First(hSnapshot, &te32)) {
            do {
                // Ищем поток целевого процесса
                if (te32.th32OwnerProcessID == processId) {
                    // Пропускаем первый поток (обычно главный)
                    // Берём любой другой рабочий поток
                    if (targetThreadId == 0) {
                        targetThreadId = te32.th32ThreadID;
                    } else {
                        // Нашли второй поток - используем его
                        targetThreadId = te32.th32ThreadID;
                        break;
                    }
                }
            } while (ctx.Thread32Next(hSnapshot, &te32));
        }

        CloseHandle(hSnapshot);
        return targetThreadId;
    }

    // Hijack потока и выполнение shellcode
    inline bool ExecuteViaHijack(DWORD processId, LPVOID shellcodeAddr, LPVOID paramAddr, const HijackContext& ctx) {
        // Находим поток для hijack
        DWORD threadId = FindTargetThread(processId, ctx);
        if (!threadId) return false;

        // Открываем поток с правами на изменение контекста
        HANDLE hThread = ctx.OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, 
                                        FALSE, threadId);
        if (!hThread) return false;

        // Приостанавливаем поток
        if (ctx.SuspendThread(hThread) == (DWORD)-1) {
            CloseHandle(hThread);
            return false;
        }

        // Получаем контекст потока
        CONTEXT context = {};
        context.ContextFlags = CONTEXT_FULL;
        
        if (!ctx.GetThreadContext(hThread, &context)) {
            ctx.ResumeThread(hThread);
            CloseHandle(hThread);
            return false;
        }

        // Сохраняем оригинальный RIP/EIP
        DWORD_PTR originalIP;
        
#ifdef _WIN64
        originalIP = context.Rip;
        context.Rip = reinterpret_cast<DWORD64>(shellcodeAddr);
        context.Rcx = reinterpret_cast<DWORD64>(paramAddr);  // Первый параметр в RCX (x64 calling convention)
#else
        originalIP = context.Eip;
        context.Eip = reinterpret_cast<DWORD>(shellcodeAddr);
        
        // Для x86 нужно положить параметр на стек
        context.Esp -= sizeof(DWORD);
        // Параметр будет записан через WriteProcessMemory
#endif

        // Устанавливаем новый контекст
        if (!ctx.SetThreadContext(hThread, &context)) {
            ctx.ResumeThread(hThread);
            CloseHandle(hThread);
            return false;
        }

        // Возобновляем поток - он выполнит наш shellcode
        ctx.ResumeThread(hThread);
        CloseHandle(hThread);
        
        return true;
    }
}
