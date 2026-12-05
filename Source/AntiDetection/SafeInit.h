#pragma once
#include <functional>
#include <vector>

// Безопасная инициализация - чит не инициализируется до полного подключения
class SafeInit {
public:
    enum class InitStage {
        WAITING,           // Ожидание запуска игры
        GAME_STARTED,      // Игра запущена, но не в сервере
        CONNECTING,        // Подключение к серверу
        CONNECTED,         // Полностью подключен (SIGNONSTATE_FULL)
        INITIALIZED        // Чит полностью инициализирован
    };
    
    static void Initialize();
    static void Update();
    static void Shutdown();
    
    // Получить текущий этап инициализации
    static InitStage GetCurrentStage();
    
    // Проверить, безопасно ли использовать сетевые функции
    static bool IsSafeToUseNetwork();
    
    // Проверить, безопасно ли устанавливать хуки
    static bool IsSafeToHook();
    
    // Добавить callback для выполнения после безопасной инициализации
    static void AddInitCallback(std::function<void()> callback);
    
private:
    static void CheckGameState();
    static bool IsInGame();
    static int GetSignonState();
    
    static InitStage g_currentStage;
    static std::vector<std::function<void()>> g_callbacks;
    static bool g_initialized;
};
