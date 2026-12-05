# 🚀 NetworkHelper Manual Map Injector v2.0

## ✨ Что изменилось:

### 🐛 Исправлено:
- ✅ **Краш при инжекте** - DllMain теперь вызывается в отдельном потоке
- ✅ **TLS Callbacks отключены** - они вызывали краш в некоторых случаях
- ✅ **Проверка архитектуры** - автоматически проверяет x86/x64
- ✅ **Timeout на инициализацию** - не зависает при проблемах
- ✅ **Детальное логирование** - видно на каком этапе произошла ошибка

### 🔒 Добавлено:
- ✅ Проверка прав администратора
- ✅ Проверка валидности PE файла
- ✅ Проверка размера файла
- ✅ Обработка ошибок импорта
- ✅ Пошаговый вывод процесса инжекции

## 📖 Как использовать:

### Способ 1: Быстрый (рекомендуется)
```batch
# Запустите от администратора:
safe_inject.bat
```

### Способ 2: Ручной
```batch
# 1. Скомпилируйте проект
rebuild_all.bat

# 2. Запустите CS:GO
# 3. Подождите 15 секунд после загрузки меню

# 4. Запустите инжектор от администратора:
Debug\NetworkHelperInjector.exe
```

## 🔧 Техническая информация:

### Метод инжекции: Manual Mapping
- ✅ Не использует LoadLibrary
- ✅ Не создаёт записи в PEB
- ✅ Минимальные следы в памяти
- ✅ Обходит базовые проверки античита

### Этапы инжекции:
1. **Открытие процесса** - получаем HANDLE с PROCESS_ALL_ACCESS
2. **Чтение DLL** - загружаем файл в память
3. **Парсинг PE** - проверяем заголовки и секции
4. **Выделение памяти** - VirtualAllocEx в целевом процессе
5. **Копирование заголовков** - WriteProcessMemory (headers)
6. **Копирование секций** - WriteProcessMemory (все секции)
7. **Подготовка данных** - создаём MANUAL_MAPPING_DATA
8. **Shellcode** - копируем код для relocation/imports
9. **CreateRemoteThread** - запускаем shellcode
10. **Relocation** - исправляем адреса в памяти
11. **Import resolution** - загружаем зависимости
12. **DllMain** - вызываем в отдельном потоке

### Почему не крашит:
- **Отдельный поток для DllMain** - не блокирует loader lock
- **Отключены TLS callbacks** - они часто крашили
- **Timeout 5 секунд** - не зависает если что-то пошло не так
- **Проверка hDll** - пропускаем модули которые не загрузились

## ⚠️ Если краш всё равно происходит:

### 1. Проверьте timing
```batch
# Инжектите ПОЗЖЕ:
# - После загрузки главного меню (15 сек)
# - После полной загрузки сервера
# - НЕ во время загрузки карты
```

### 2. Проверьте архитектуру
```batch
# DLL ДОЛЖНА быть x86 (32-bit)!
# Проверьте в CMake:
# set(CMAKE_GENERATOR_PLATFORM Win32)
```

### 3. Проверьте античит
```batch
# Если игра на античите (SMAC/SourceMod):
# - Античит может детектить инжекцию
# - Попробуйте сначала на локальном сервере
# - Или запустите с -insecure для теста
```

### 4. Отключите проблемные модули
В `Source/NetworkHelper.cpp` закомментируйте:
```cpp
// VEHHook и VACBypass могут крашить
// CvarSpoof::Initialize();
// SafeInit::Initialize();
```

## 📊 Логи инжектора:

### Успешная инжекция:
```
[*] Starting injection process...
[+] Process opened successfully
[*] Reading DLL file...
[+] DLL loaded (XXXXX bytes)
[*] Parsing PE headers...
[+] PE headers validated
[*] Allocating memory in target process...
[+] Memory allocated at: 0xXXXXXXXX
[*] Writing PE headers...
[*] Writing sections...
    [*] Writing section: .text
    [*] Writing section: .data
    [*] Writing section: .rdata
[+] All sections written successfully
[*] Creating remote thread...
[+] Remote thread created
[*] Waiting for initialization...
[+] Initialization completed

========================================
[+] Manual mapping SUCCESSFUL!
[+] DLL injected into process
[*] Wait 3-5 seconds, then press INSERT in game
========================================
```

### Ошибка: Access Denied
```
[-] Failed to open process. Error: 5
[!] Try running as Administrator!
```
**Решение**: Запустите от администратора

### Ошибка: Invalid DOS signature
```
[-] Invalid DOS signature (not a valid PE file)
```
**Решение**: Пересоберите DLL

### Ошибка: DLL must be x86
```
[-] DLL must be compiled for x86 (32-bit), not x64!
```
**Решение**: В CMake выберите Win32 платформу

## 🎯 Сравнение с Extreme Injector:

| Параметр | NetworkHelperInjector | Extreme Injector |
|----------|----------------|------------------|
| Краш при инжекте | ✅ Исправлено | ❌ Часто крашит |
| Работает без -insecure | ⚠️ Средний риск | ❌ Не работает |
| Детальные логи | ✅ Да | ❌ Нет |
| Оптимизация для NetworkHelper | ✅ Да | ❌ Нет |
| Manual Mapping | ✅ Да | ⚠️ Не всегда |

## 🛡️ Безопасность:

### VAC Risk: 🟡 Средний
- Manual Mapping снижает риск
- Но 100% гарантии нет
- **Используйте альт-аккаунт!**

### Рекомендации:
1. ✅ Тестируйте с `-insecure` сначала
2. ✅ Используйте альтернативный аккаунт
3. ✅ Играйте легитимно (низкий FOV)
4. ❌ Не афишируйте читы
5. ❌ Не играйте на Valve серверах

---

*Developed by NetworkHelper Team | Use at your own risk*
