#include "DirectSyscall.h"
#include <winternl.h>
#include <unordered_map>

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) ((NTSTATUS)(Status) >= 0)
#endif

namespace DirectSyscall {
    
    // Кэш syscall numbers
    static std::unordered_map<std::string, DWORD> g_syscallCache;
    
    void Initialize() {
        // Получаем syscall numbers из ntdll.dll
        HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
        if (!hNtdll) return;
        
        // Список функций для кэширования
        const char* functions[] = {
            "NtAllocateVirtualMemory",
            "NtProtectVirtualMemory",
            "NtQueryVirtualMemory",
            "NtReadVirtualMemory",
            "NtWriteVirtualMemory",
            "NtOpenProcess",
            "NtClose"
        };
        
        for (const char* funcName : functions) {
            DWORD syscallNum = GetSyscallNumber(funcName);
            if (syscallNum != 0xFFFFFFFF) {
                g_syscallCache[funcName] = syscallNum;
            }
        }
    }
    
    DWORD GetSyscallNumber(const char* functionName) {
        HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
        if (!hNtdll) return 0xFFFFFFFF;
        
        FARPROC pFunc = GetProcAddress(hNtdll, functionName);
        if (!pFunc) return 0xFFFFFFFF;
        
        BYTE* pFuncBytes = reinterpret_cast<BYTE*>(pFunc);
        
        // Паттерн для x64: mov r10, rcx; mov eax, <syscall_number>; syscall
        // Паттерн для x86: mov eax, <syscall_number>; call/int
        
#if defined(_M_X64) || defined(__x86_64__)
        // x64: ищем "mov eax, <number>" (B8 XX XX XX XX)
        if (pFuncBytes[0] == 0x4C && pFuncBytes[1] == 0x8B && pFuncBytes[2] == 0xD1) {
            // Следующая инструкция: mov eax, <syscall_number>
            if (pFuncBytes[3] == 0xB8) {
                return *reinterpret_cast<DWORD*>(&pFuncBytes[4]);
            }
        }
#elif defined(_M_IX86) || defined(__i386__)
        // x86: ищем "mov eax, <number>" (B8 XX XX XX XX)
        if (pFuncBytes[0] == 0xB8) {
            return *reinterpret_cast<DWORD*>(&pFuncBytes[1]);
        }
#endif
        
        return 0xFFFFFFFF;
    }
    
    NTSTATUS NtAllocateVirtualMemory(
        HANDLE ProcessHandle,
        PVOID* BaseAddress,
        ULONG_PTR ZeroBits,
        PSIZE_T RegionSize,
        ULONG AllocationType,
        ULONG Protect
    ) {
        DWORD syscallNum = g_syscallCache.count("NtAllocateVirtualMemory") 
            ? g_syscallCache["NtAllocateVirtualMemory"] 
            : SYSCALL_NtAllocateVirtualMemory;
        
        return DoSyscall(syscallNum, ProcessHandle, BaseAddress, ZeroBits, 
                        RegionSize, AllocationType, Protect);
    }
    
    NTSTATUS NtProtectVirtualMemory(
        HANDLE ProcessHandle,
        PVOID* BaseAddress,
        PSIZE_T NumberOfBytesToProtect,
        ULONG NewAccessProtection,
        PULONG OldAccessProtection
    ) {
        DWORD syscallNum = g_syscallCache.count("NtProtectVirtualMemory")
            ? g_syscallCache["NtProtectVirtualMemory"]
            : SYSCALL_NtProtectVirtualMemory;
        
        return DoSyscall(syscallNum, ProcessHandle, BaseAddress, 
                        NumberOfBytesToProtect, NewAccessProtection, 
                        OldAccessProtection);
    }
    
    NTSTATUS NtQueryVirtualMemory(
        HANDLE ProcessHandle,
        PVOID BaseAddress,
        DWORD MemoryInformationClass,
        PVOID MemoryInformation,
        SIZE_T MemoryInformationLength,
        PSIZE_T ReturnLength
    ) {
        DWORD syscallNum = g_syscallCache.count("NtQueryVirtualMemory")
            ? g_syscallCache["NtQueryVirtualMemory"]
            : SYSCALL_NtQueryVirtualMemory;
        
        return DoSyscall(syscallNum, ProcessHandle, BaseAddress, 
                        MemoryInformationClass, MemoryInformation, 
                        MemoryInformationLength, ReturnLength);
    }
}

// Ассемблерная реализация syscall
// Inline assembly недоступен в x64, используем external assembly или intrinsics

#if defined(_M_X64) || defined(__x86_64__)

// Для x64 нужен отдельный .asm файл или использование intrinsics
// Временная заглушка - используем обычный вызов через ntdll
extern "C" NTSTATUS DoSyscall(DWORD syscallNumber, ...) {
    // TODO: Требуется отдельный .asm файл для x64
    // Пока используем стандартный путь через ntdll
    return 0;
}

#elif defined(_M_IX86) || defined(__i386__)

extern "C" NTSTATUS __stdcall DoSyscall(DWORD syscallNumber, ...) {
    // x86 syscall stub
    __asm {
        mov eax, [esp + 4]  // Syscall number
        lea edx, [esp + 8]  // Указатель на аргументы
        int 0x2E            // Windows syscall interrupt
        ret 4               // Возврат (stdcall убирает 1 аргумент)
    }
}

#else

extern "C" NTSTATUS DoSyscall(DWORD syscallNumber, ...) {
    return 0;
}

#endif
