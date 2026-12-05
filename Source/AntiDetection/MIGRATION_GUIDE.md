# Migration Guide: Переход на VEH Hooks

## Зачем мигрировать?

Текущие хуки в NetworkHelper (VMT hooks через `HookType`) модифицируют vtable, что легко детектируется:
- ❌ Серверы проверяют контрольные суммы vtable
- ❌ Античиты сканируют изменённые указатели
- ❌ VAC детектирует нестандартные адреса в vtable

VEH хуки решают все эти проблемы.

---

## Пример миграции: CreateMove

### ❌ Старый код (VMT Hook):
```cpp
// В ClientModeHooks.h
class ClientModeHooks : public RefCountedHook<ClientModeHooks> {
    HookType hookImpl;
    bool (THISCALL_CONV* originalCreateMove)(...);
    
    void install() {
        originalCreateMove = hookImpl.hook(24, &createMove);
    }
    
    static bool FASTCALL_CONV createMove(...) {
        // Вызываем оригинал
        auto result = originalCreateMove(...);
        // Наш код
        return result;
    }
};
```

### ✅ Новый код (VEH Hook):
```cpp
// В ClientModeHooks.h
class ClientModeHooks : public RefCountedHook<ClientModeHooks> {
    void* originalCreateMoveAddress;
    
    void install() {
        // Получаем адрес функции из vtable (НЕ модифицируя её!)
        auto vtable = *reinterpret_cast<void***>(clientMode);
        originalCreateMoveAddress = vtable[24];
        
        // Устанавливаем VEH хук
        VEHHook::AddHook(originalCreateMoveAddress, [this](void* ret, void* stack) {
            return reinterpret_cast<void*>(&createMoveHandler);
        });
    }
    
    static bool FASTCALL_CONV createMoveHandler(...) {
        // Наш код - оригинал НЕ вызываем, т.к. VEH перенаправил выполнение
        // После возврата игра продолжит выполнение оригинальной функции
        return true;
    }
};
```

---

## Стратегия миграции

### Этап 1: Подготовка (не ломаем текущий код)
```cpp
// Добавляем VEH хуки параллельно со старыми
void Hooks::install() {
    // Инициализируем VEH систему
    VEHHook::Initialize();
    
    // Старые хуки (пока оставляем)
    clientModeHooks.install();
    
    // Новые VEH хуки (тестируем)
    installVEHHooks();
}
```

### Этап 2: Тестирование
1. Запустить игру с обоими типами хуков
2. Убедиться что VEH хуки работают
3. Постепенно отключать старые хуки

### Этап 3: Полная миграция
```cpp
void Hooks::install() {
    VEHHook::Initialize();
    
    #ifdef USE_VEH_HOOKS
        installVEHHooks();  // Только VEH
    #else
        clientModeHooks.install();  // Старые хуки
    #endif
}
```

---

## Хуки для миграции в NetworkHelper

### Приоритет 1 (Критичные - мигрировать первыми):
1. **ClientModeHooks::createMove**
   - Проверяется серверами чаще всего
   - Критичен для aimbot/misc

2. **ViewRenderHooks::renderView**
   - Используется для визуалов
   - Часто проверяется античитами

3. **ModelRenderHooks::drawModelExecute**
   - Chams/Glow
   - Очень подозрителен

### Приоритет 2 (Важные):
4. **ClientHooks::frameStageNotify**
   - Используется для resolvers
   
5. **EngineHooks::isConnected**
   - Сетевые манипуляции

### Приоритет 3 (Опциональные):
6. Остальные хуки (меньше проверяются серверами)

---

## Частые ошибки при миграции

### ❌ Ошибка 1: Вызов оригинала в VEH хуке
```cpp
// НЕПРАВИЛЬНО!
VEHHook::AddHook(func, [](void* ret, void* stack) {
    originalFunc();  // ❌ Вызовет исключение снова = рекурсия
    return nullptr;
});
```

**Решение:** VEH хук перехватывает ВХОД в функцию. После возврата игра продолжит выполнение оригинала.

### ❌ Ошибка 2: Не восстановление PAGE_GUARD
```cpp
// VEH хук автоматически восстанавливает PAGE_GUARD
// Но если вы вручную меняете защиту - восстановите её!
```

### ❌ Ошибка 3: Рекурсия
```cpp
// VEH хук вызывает функцию, которая снова триггерит хук
VEHHook::AddHook(func, [](void* ret, void* stack) {
    func();  // ❌ Рекурсия!
    return nullptr;
});
```

**Решение:** Используйте флаг `insideHook` (уже реализовано в VEHHook.cpp)

---

## Проверка работоспособности

### Тест 1: Хук срабатывает
```cpp
VEHHook::AddHook(CreateMove, [](void* ret, void* stack) {
    OutputDebugStringA("CreateMove hooked via VEH!\n");
    return nullptr;
});
```

### Тест 2: Vtable не изменена
```cpp
// Читаем vtable после установки VEH хука
auto vtable = *reinterpret_cast<void***>(clientMode);
void* createMovePtr = vtable[24];

// Проверяем что адрес оригинальный (не JMP, не наш код)
MEMORY_BASIC_INFORMATION mbi;
VirtualQuery(createMovePtr, &mbi, sizeof(mbi));

// Должен быть в client.dll, не в нашей DLL
if (mbi.AllocationBase == GetModuleHandle("client.dll")) {
    // ✅ Успех - vtable не модифицирована
}
```

### Тест 3: Серверная проверка
```cpp
// Подключитесь к серверу с античитом
// Если не кикнуло в течение 5 минут - VEH хуки работают!
```

---

## Откат в случае проблем

```cpp
// Отключаем VEH хуки
VEHHook::Shutdown();

// Возвращаем старые хуки
clientModeHooks.install();
```

---

## Performance Comparison

| Тип хука | Overhead | Детектируемость | Сложность |
|----------|----------|-----------------|-----------|
| VMT Hook | ~5ns | Высокая ❌ | Низкая ✅ |
| VEH Hook | ~50ns | Низкая ✅ | Средняя ⚠️ |

**Вывод:** VEH хуки медленнее на ~45ns, но для CreateMove (вызывается ~64 раза в секунду) это всего ~3µs overhead - незаметно.

---

## Готовый пример миграции

```cpp
// === Файл: VEHClientModeHooks.h ===
#pragma once
#include "../AntiDetection/VEHHook.h"

class VEHClientModeHooks {
public:
    static void Install(csgo::ClientMode* clientMode);
    static void Uninstall();
    
private:
    static void* CreateMoveHandler(void* returnAddr, void* stackPtr);
    
    static void* s_createMoveAddress;
    static csgo::ClientMode* s_clientMode;
};

// === Файл: VEHClientModeHooks.cpp ===
#include "VEHClientModeHooks.h"
#include "../GlobalContext.h"

void* VEHClientModeHooks::s_createMoveAddress = nullptr;
csgo::ClientMode* VEHClientModeHooks::s_clientMode = nullptr;

void VEHClientModeHooks::Install(csgo::ClientMode* clientMode) {
    s_clientMode = clientMode;
    
    // Получаем адрес CreateMove из vtable (не модифицируя её)
    auto vtable = *reinterpret_cast<void***>(clientMode);
    s_createMoveAddress = vtable[WIN32_LINUX(24, 25)];
    
    // Устанавливаем VEH хук
    VEHHook::AddHook(s_createMoveAddress, CreateMoveHandler);
}

void VEHClientModeHooks::Uninstall() {
    if (s_createMoveAddress) {
        VEHHook::RemoveHook(s_createMoveAddress);
        s_createMoveAddress = nullptr;
    }
}

void* VEHClientModeHooks::CreateMoveHandler(void* returnAddr, void* stackPtr) {
    // Получаем аргументы из стека
#if defined(_M_X64)
    // x64 calling convention: rcx, rdx, r8, r9, then stack
    auto cmd = reinterpret_cast<csgo::UserCmd*>(/* извлечь из регистров */);
#else
    // x86 calling convention: все в стеке
    auto cmd = *reinterpret_cast<csgo::UserCmd**>(static_cast<BYTE*>(stackPtr) + 8);
#endif
    
    // Наш код чита
    if (cmd && cmd->commandNumber) {
        globalContext->features->misc.bunnyHop(cmd);
        globalContext->features->misc.autoStrafe(cmd);
        // ... другие функции
    }
    
    // Возвращаем nullptr = продолжить выполнение оригинальной функции
    return nullptr;
}
```

---

## Поддержка

Если миграция не получается:
1. Проверьте порядок инициализации (VEHHook::Initialize первым!)
2. Убедитесь что правильно извлекаете адрес из vtable
3. Проверьте что не вызываете оригинал внутри VEH хука
4. Используйте OutputDebugString для отладки
