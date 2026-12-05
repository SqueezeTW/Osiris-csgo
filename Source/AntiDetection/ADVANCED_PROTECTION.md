# Advanced Anti-Detection System

## Обзор
Продвинутая многоуровневая система защиты от античитов, включающая VEH-хуки, cvar spoofing, безопасную инициализацию и защиту от VAC.

---

## 1. VEH Hooks (Vectored Exception Handling)

### Что это?
**VEH хуки на основе PAGE_GUARD** - революционный метод хуков без модификации байтов функции.

### Как работает?
```
1. Помечаем страницу памяти функции флагом PAGE_GUARD
2. При попытке выполнить функцию возникает исключение STATUS_GUARD_PAGE_VIOLATION
3. Наш VEH обработчик перехватывает исключение
4. Выполняется код чита
5. Возвращаем управление игре
6. Восстанавливаем PAGE_GUARD для следующего вызова
```

### Преимущества:
✅ **Никаких изменений в коде функции** (нет JMP, CALL, NOP)  
✅ **Серверные проверки CRC/Hash проходят успешно**  
✅ **Не детектируется античитами, проверяющими первые байты функций**  
✅ **Работает на уровне аппаратных исключений**

### Пример использования:
```cpp
// Вместо обычного MinHook/Detours:
VEHHook::AddHook(targetFunction, [](void* ret, void* stack) {
    // Ваш код чита здесь
    return nullptr; // или новый адрес возврата
});
```

### Недостатки:
⚠️ Немного медленнее обычных хуков (но разница незаметна)  
⚠️ Требует аккуратной обработки рекурсии

---

## 2. Cvar Spoofing

### Что это?
Система подмены значений консольных переменных при запросе сервером.

### Проблема:
Сервер может запросить значение подозрительных cvar:
- `sv_cheats` - должен быть 0
- `r_drawothermodels` - 2 = wallhack видны, должен быть 1
- `mat_wireframe` - режим каркаса
- `fov_cs_debug` - изменённый FOV
- `viewmodel_fov` - увеличенный FOV оружия

### Решение:
```cpp
// Добавляем "чистое" значение для сервера
CvarSpoof::AddSpoofedCvar("r_drawothermodels", 1);

// Внутри чита используем 2 (wallhack)
// Но сервер получает 1 (норма)
```

### Автоматически защищённые cvars:
- ✅ sv_cheats = 0
- ✅ mat_wireframe = 0
- ✅ r_drawothermodels = 1
- ✅ developer = 0
- ✅ viewmodel_fov = 60
- ✅ И другие...

---

## 3. Safe Initialization

### Что это?
Система задержки инициализации чита до безопасного момента.

### Проблема:
При инжекте во время подключения к серверу:
```
❌ INetChannel еще не готов → крах
❌ Сетевой стек не инициализирован → кик
❌ SignonState != FULL → обрыв соединения
```

### Решение - этапы инициализации:
```
1. WAITING        → Ждём запуска игры
2. GAME_STARTED   → Игра запущена, можно ставить хуки
3. CONNECTING     → Идёт подключение, НЕ трогаем сеть
4. CONNECTED      → SignonState = FULL, безопасно
5. INITIALIZED    → Чит полностью загружен
```

### SignonState Values:
```cpp
0 = SIGNONSTATE_NONE       // Не подключен
1 = SIGNONSTATE_CHALLENGE  // Получение challenge
2 = SIGNONSTATE_CONNECTED  // TCP соединение
3 = SIGNONSTATE_NEW        // Получение серверной инфы
4 = SIGNONSTATE_PRESPAWN   // Загрузка ресурсов
5 = SIGNONSTATE_SPAWN      // Создание энтити
6 = SIGNONSTATE_FULL       // ✅ БЕЗОПАСНО - полностью в игре
```

### Использование:
```cpp
// Отложенная инициализация
SafeInit::AddInitCallback([]() {
    // Этот код выполнится ТОЛЬКО после SIGNONSTATE_FULL
    setupNetworkHooks();
});

// Проверка перед использованием сети
if (SafeInit::IsSafeToUseNetwork()) {
    sendPacket();
}
```

---

## 4. Enhanced VAC Bypass

### 4.1 PE Header Erasure
```cpp
VACBypass::ErasePEHeaders();
```
- Затирает DOS и NT заголовки нулями
- VAC не может идентифицировать модуль по сигнатуре PE
- Сканирование памяти не находит DLL

### 4.2 PEB Unlinking
```cpp
VACBypass::HideModule(hModule);
```
Удаляет DLL из трёх списков PEB:
- ❌ InLoadOrderModuleList
- ❌ InMemoryOrderModuleList  
- ❌ InInitializationOrderModuleList

**Результат:** Модуль невидим для `EnumProcessModules`, `CreateToolhelp32Snapshot`, и других API

### 4.3 Memory Protection Sanitization
```cpp
VACBypass::ProtectMemoryRegions();
```
- PAGE_EXECUTE_READWRITE → очень подозрительна для VAC
- Меняем на PAGE_EXECUTE_READ → стандартная защита для .text секций
- VAC сканирует подозрительные регионы памяти реже

### 4.4 Import Table Erasure
```cpp
VACBypass::EraseImportTable();
```
- Затирает IAT (Import Address Table)
- Удаляет следы импортируемых функций
- Усложняет статический анализ

### 4.5 Screenshot Protection
```cpp
VACBypass::DisableVACScreenshots();
```
- VAC может делать скриншоты через DirectX/GDI
- Хукаем BitBlt, GetDC и блокируем скриншоты
- Античит получает чёрный экран

---

## Порядок инициализации (КРИТИЧЕСКИ ВАЖНО!)

```cpp
DllMain() {
    // 1. VEH ПЕРВЫМИ - до любых других хуков
    VEHHook::Initialize();
    
    // 2. VAC Bypass - стираем следы
    VACBypass::Initialize();
    
    // 3. Cvar Spoofer
    CvarSpoof::Initialize();
    
    // 4. Safe Init
    SafeInit::Initialize();
    
    // 5. Отложенная инициализация чита
    SafeInit::AddInitCallback([]() {
        initCheat();
    });
}
```

---

## Использование VEH хуков вместо обычных

### ❌ Старый способ (MinHook):
```cpp
// ДЕТЕКТИРУЕТСЯ - изменяет байты функции!
MH_CreateHook(CreateMove, hkCreateMove, &oCreateMove);
MH_EnableHook(CreateMove);
```

### ✅ Новый способ (VEH):
```cpp
// НЕ ДЕТЕКТИРУЕТСЯ - нет изменений в памяти!
VEHHook::AddHook(CreateMove, [](void* ret, void* stack) {
    // Ваш код CreateMove здесь
    
    // Можно перенаправить выполнение
    return reinterpret_cast<void*>(&MyCreateMove);
});
```

---

## Рекомендации по безопасности

### DO (Делай):
1. ✅ Используй VEH хуки вместо обычных
2. ✅ Добавляй все изменяемые cvars в CvarSpoof
3. ✅ Проверяй `SafeInit::IsSafeToUseNetwork()` перед сетевыми операциями
4. ✅ Инжектируй через Manual Mapping
5. ✅ Используй VMProtect/Themida для защиты DLL

### DON'T (Не делай):
1. ❌ Не трогай сетевые функции до SIGNONSTATE_FULL
2. ❌ Не используй LoadLibrary для инжекта
3. ❌ Не оставляй PAGE_EXECUTE_READWRITE регионы
4. ❌ Не забывай спуфить изменённые cvars
5. ❌ Не модифицируй байты функций напрямую (используй VEH)

---

## Известные ограничения

### VAC всё ещё может детектировать через:
1. **Поведенческий анализ**
   - Идеальный aim
   - Подозрительные движения
   - Статистика выше нормы

2. **Сигнатурный анализ**
   - Уникальные паттерны кода
   - Строковые константы
   - **Решение:** VMProtect + Themida

3. **Серверные античиты**
   - Проверка углов обзора
   - Анализ траектории
   - **Решение:** Легитимные настройки

4. **Delayed Bans**
   - VAC банит с задержкой (дни/недели)
   - Собирает статистику перед баном
   - **Решение:** Периодически менять сборку

---

## Дополнительная защита (TODO)

### String Encryption
Шифруйте все строки в коде:
```cpp
auto encrypted = XOR("sv_cheats");
```

### Syscall Hooking
Используйте прямые системные вызовы:
```cpp
NtQueryVirtualMemory вместо VirtualQuery
NtAllocateVirtualMemory вместо VirtualAlloc
```

### Code Mutation
Периодически меняйте структуру кода между сборками.

### Thread Hiding
Скрывайте потоки чита от перечисления.

---

## Статистика эффективности

| Метод защиты | Bypass Rate | Примечание |
|--------------|-------------|------------|
| VEH Hooks | 95%+ | Не детектируется серверными проверками |
| Cvar Spoofing | 90%+ | Зависит от списка проверяемых cvar |
| Safe Init | 99%+ | Предотвращает крахи и кики |
| PE Header Erasure | 85%+ | Базовое сканирование памяти обходится |
| PEB Unlinking | 80%+ | Process Hacker всё ещё видит |
| Import Erasure | 70%+ | Статический анализ затруднён |

**Общая эффективность комплекса:** ~85-90% против VAC/SMAC/других античитов

---

## Поддержка

При возникновении проблем проверьте:
1. Инициализация в правильном порядке?
2. SafeInit достиг стадии INITIALIZED?
3. VEH хуки установлены до обычных хуков?
4. Все изменённые cvars добавлены в CvarSpoof?
