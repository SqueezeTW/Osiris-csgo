#pragma once
#include <Windows.h>
#include <cstdint>
#include <memory>

// VMT Hooking - не изменяет секцию .text игры
// Подменяет указатели в таблице виртуальных функций
class VMTHook {
public:
    VMTHook() : classBase(nullptr), vtableOriginal(nullptr), vtableHooked(nullptr), vmtSize(0) {}
    
    ~VMTHook() {
        if (vtableHooked) {
            delete[] vtableHooked;
        }
    }

    bool Initialize(void* classInstance) {
        if (!classInstance) return false;
        
        classBase = reinterpret_cast<uintptr_t**>(classInstance);
        vtableOriginal = *classBase;
        
        // Подсчитываем размер VMT
        vmtSize = 0;
        while (isValidCodePtr(vtableOriginal[vmtSize])) {
            vmtSize++;
        }
        
        if (vmtSize == 0) return false;
        
        // Создаем копию VMT
        vtableHooked = new uintptr_t[vmtSize + 1];
        vtableHooked[0] = vtableOriginal[-1]; // RTTI
        
        for (size_t i = 0; i < vmtSize; i++) {
            vtableHooked[i + 1] = vtableOriginal[i];
        }
        
        // Меняем права доступа
        DWORD oldProtect;
        VirtualProtect(classBase, sizeof(uintptr_t), PAGE_READWRITE, &oldProtect);
        
        // Подменяем указатель на VMT
        *classBase = &vtableHooked[1];
        
        VirtualProtect(classBase, sizeof(uintptr_t), oldProtect, &oldProtect);
        
        return true;
    }

    template<typename Fn>
    bool Hook(size_t index, Fn hookFunction) {
        if (!vtableHooked || index >= vmtSize) return false;
        
        DWORD oldProtect;
        VirtualProtect(&vtableHooked[index + 1], sizeof(uintptr_t), PAGE_READWRITE, &oldProtect);
        vtableHooked[index + 1] = reinterpret_cast<uintptr_t>(hookFunction);
        VirtualProtect(&vtableHooked[index + 1], sizeof(uintptr_t), oldProtect, &oldProtect);
        
        return true;
    }

    template<typename Fn>
    Fn GetOriginal(size_t index) {
        if (!vtableOriginal || index >= vmtSize) return nullptr;
        return reinterpret_cast<Fn>(vtableOriginal[index]);
    }

    void Unhook() {
        if (classBase && vtableOriginal) {
            DWORD oldProtect;
            VirtualProtect(classBase, sizeof(uintptr_t), PAGE_READWRITE, &oldProtect);
            *classBase = vtableOriginal;
            VirtualProtect(classBase, sizeof(uintptr_t), oldProtect, &oldProtect);
        }
    }

private:
    bool isValidCodePtr(uintptr_t ptr) {
        if (!ptr) return false;
        
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(reinterpret_cast<LPCVOID>(ptr), &mbi, sizeof(mbi)) == 0)
            return false;
        
        if (!(mbi.Protect & PAGE_EXECUTE_READ) && 
            !(mbi.Protect & PAGE_EXECUTE_READWRITE) &&
            !(mbi.Protect & PAGE_EXECUTE))
            return false;
        
        return (mbi.State == MEM_COMMIT);
    }

    uintptr_t** classBase;
    uintptr_t* vtableOriginal;
    uintptr_t* vtableHooked;
    size_t vmtSize;
};
