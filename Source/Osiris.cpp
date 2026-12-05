#include <memory>

#include "Platform/Macros/IsPlatform.h"

#if IS_WIN32() || IS_WIN64()
#include <bit>
#include <clocale>
#include <Windows.h>

#include <intrin.h>
#include "Platform/Windows/Win.h"
#include "Platform/Windows/WindowsPlatformApi.h"
#include "AntiDetection/VACBypass.h"
#include "AntiDetection/VEHHook.h"
#include "AntiDetection/CvarSpoof.h"
#include "AntiDetection/SafeInit.h"
// Закомментированы проблемные модули для успешной компиляции
// #include "AntiDetection/DirectSyscall.h"
// #include "AntiDetection/ThreadHijack.h"
// #include "AntiDetection/StackSpoof.h"
// #include "AntiDetection/StringEncryption.h"

#endif

#if IS_LINUX()
#include <signal.h>
#endif

#include "GlobalContext.h"
#include "Hooks.h"

namespace
{
    std::optional<GlobalContext> globalContext;
}

#include "Endpoints.h"
#include "MemoryAllocation/MemoryAllocatorBase.h"

template <typename... Args>
void initializeGlobalContext(Args&&... args)
{
    globalContext.emplace(std::forward<Args>(args)...);
    globalContext->enable();
    g_GlobalContext = &globalContext.value();  // Set global pointer
}

std::byte* MemoryAllocatorBase::allocate(std::size_t size) noexcept
{
    return globalContext->fixedAllocator.allocate(size);
}

void MemoryAllocatorBase::deallocate(std::byte* memory, std::size_t size) noexcept
{
    globalContext->fixedAllocator.deallocate(memory, size);
}

#if IS_WIN32() || IS_WIN64()

extern "C" BOOL WINAPI _CRT_INIT(HMODULE moduleHandle, DWORD reason, LPVOID reserved);

// Статическая переменная для хранения moduleHandle
static HMODULE g_moduleHandle = nullptr;

// Функция инициализации для Thread Hijacking
static void InitializeCheatFromHijack() {
    if (g_moduleHandle) {
        initializeGlobalContext(g_moduleHandle);
    }
}

BOOL APIENTRY DllEntryPoint(HMODULE moduleHandle, DWORD reason, LPVOID reserved)
{
    if (!_CRT_INIT(moduleHandle, reason, reserved))
        return FALSE;

    if (reason == DLL_PROCESS_ATTACH) {
        std::setlocale(LC_CTYPE, ".utf8");
        
        // Сохраняем moduleHandle
        g_moduleHandle = moduleHandle;
        
        // КРИТИЧЕСКИ ВАЖНО: Отключаем уведомления о потоках
        // Это предотвращает краш при manual mapping
        DisableThreadLibraryCalls(moduleHandle);
        
        // БЕЗОПАСНАЯ ИНИЦИАЛИЗАЦИЯ С УВЕЛИЧЕННОЙ ЗАДЕРЖКОЙ
        // Создаём отдельный поток для инициализации
        CreateThread(nullptr, 0, [](LPVOID param) -> DWORD {
            HMODULE hModule = static_cast<HMODULE>(param);
            
            // УВЕЛИЧЕНА ЗАДЕРЖКА: 5 секунд для полной стабильности
            // Это даёт игре время стабилизироваться после manual mapping
            Sleep(5000);
            
            // Античит-модули ПОЛНОСТЬЮ ОТКЛЮЧЕНЫ
            // Они вызывают краш при manual mapping из-за проблем с PEB/LDR
            // try {
            //     CvarSpoof::Initialize();
            //     SafeInit::Initialize();
            // } catch (...) {
            //     // Если античит не работает, продолжаем без него
            // }
            
            // Инициализируем чит в try-catch для безопасности
            try {
                initializeGlobalContext(hModule);
            } catch (...) {
                // Если инициализация упала, просто выходим без краша
                return 1;
            }
            
            return 0;
        }, moduleHandle, 0, nullptr);
    }
    return TRUE;
}

win::Peb* WindowsPlatformApi::getPeb() noexcept
{
    static_assert(IS_WIN32() || IS_WIN64());
#if IS_WIN32()
    return std::bit_cast<win::Peb*>(__readfsdword(0x30));
#elif IS_WIN64()
    return std::bit_cast<win::Peb*>(__readgsqword(0x60));
#endif
}

void WindowsPlatformApi::debugBreak() noexcept
{
    __debugbreak();
}

#elif IS_LINUX()

void __attribute__((constructor)) DllEntryPoint()
{
    initializeGlobalContext();
}

void* LinuxPlatformApi::dlopen(const char* file, int mode) noexcept
{
    return ::dlopen(file, mode);
}

void* LinuxPlatformApi::dlsym(void* handle, const char* name) noexcept
{
    return ::dlsym(handle, name);
}

int LinuxPlatformApi::dlclose(void* handle) noexcept
{
    return ::dlclose(handle);
}

int LinuxPlatformApi::dlinfo(void* handle, int request, void* info) noexcept
{
    return ::dlinfo(handle, request, info);
}

int LinuxPlatformApi::open(const char* pathname, int flags) noexcept
{
    return ::open(pathname, flags);
}

int LinuxPlatformApi::close(int fd) noexcept
{
    return ::close(fd);
}

int LinuxPlatformApi::fstat(int fd, struct stat* buf) noexcept
{
    return ::fstat(fd, buf);
}

void* LinuxPlatformApi::mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset) noexcept
{
    return ::mmap(addr, length, prot, flags, fd, offset);
}

int LinuxPlatformApi::munmap(void* addr, size_t length) noexcept
{
    return ::munmap(addr, length);
}

void LinuxPlatformApi::debugBreak() noexcept
{
    raise(SIGTRAP);
}

char* LinuxPlatformApi::getenv(const char* name) noexcept
{
    return ::getenv(name);
}

#endif
