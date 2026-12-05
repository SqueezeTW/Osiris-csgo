#pragma once
#include <Windows.h>

// Direct Syscalls - прямые системные вызовы в обход ntdll хуков античита
namespace DirectSyscall {
    
    // Syscall numbers для Windows 10
    constexpr DWORD SYSCALL_NtAllocateVirtualMemory = 0x18;
    constexpr DWORD SYSCALL_NtProtectVirtualMemory = 0x50;
    constexpr DWORD SYSCALL_NtQueryVirtualMemory = 0x23;
    constexpr DWORD SYSCALL_NtReadVirtualMemory = 0x3F;
    constexpr DWORD SYSCALL_NtWriteVirtualMemory = 0x3A;
    constexpr DWORD SYSCALL_NtOpenProcess = 0x26;
    constexpr DWORD SYSCALL_NtClose = 0x0F;
    
    // Выполнить syscall напрямую
    template<typename... Args>
    NTSTATUS ExecuteSyscall(DWORD syscallNumber, Args... args);
    
    // Обёртки для часто используемых функций
    
    NTSTATUS NtAllocateVirtualMemory(
        HANDLE ProcessHandle,
        PVOID* BaseAddress,
        ULONG_PTR ZeroBits,
        PSIZE_T RegionSize,
        ULONG AllocationType,
        ULONG Protect
    );
    
    NTSTATUS NtProtectVirtualMemory(
        HANDLE ProcessHandle,
        PVOID* BaseAddress,
        PSIZE_T NumberOfBytesToProtect,
        ULONG NewAccessProtection,
        PULONG OldAccessProtection
    );
    
    NTSTATUS NtQueryVirtualMemory(
        HANDLE ProcessHandle,
        PVOID BaseAddress,
        DWORD MemoryInformationClass,
        PVOID MemoryInformation,
        SIZE_T MemoryInformationLength,
        PSIZE_T ReturnLength
    );
    
    // Получить номер syscall из ntdll.dll
    DWORD GetSyscallNumber(const char* functionName);
    
    // Инициализация (получение syscall numbers)
    void Initialize();
    
} // namespace DirectSyscall

// Ассемблерная функция для выполнения syscall
extern "C" NTSTATUS DoSyscall(DWORD syscallNumber, ...);
