#include "SafeInit.h"
#include <Windows.h>
#include <thread>
#include <chrono>

SafeInit::InitStage SafeInit::g_currentStage = InitStage::WAITING;
std::vector<std::function<void()>> SafeInit::g_callbacks;
bool SafeInit::g_initialized = false;

void SafeInit::Initialize() {
    if (g_initialized)
        return;
    
    g_currentStage = InitStage::WAITING;
    g_initialized = true;
}

void SafeInit::Update() {
    if (!g_initialized)
        return;
    
    CheckGameState();
}

void SafeInit::Shutdown() {
    if (!g_initialized)
        return;
    
    g_callbacks.clear();
    g_currentStage = InitStage::WAITING;
    g_initialized = false;
}

SafeInit::InitStage SafeInit::GetCurrentStage() {
    return g_currentStage;
}

bool SafeInit::IsSafeToUseNetwork() {
    // Сетевые функции безопасны только после полного подключения
    return g_currentStage == InitStage::CONNECTED || g_currentStage == InitStage::INITIALIZED;
}

bool SafeInit::IsSafeToHook() {
    // Хуки можно ставить когда игра запущена, но до подключения к серверу
    return g_currentStage >= InitStage::GAME_STARTED;
}

void SafeInit::AddInitCallback(std::function<void()> callback) {
    if (!callback)
        return;
    
    if (g_currentStage == InitStage::INITIALIZED) {
        // Если уже инициализированы, выполняем сразу
        callback();
    } else {
        // Иначе добавляем в очередь
        g_callbacks.push_back(callback);
    }
}

void SafeInit::CheckGameState() {
    InitStage oldStage = g_currentStage;
    
    switch (g_currentStage) {
        case InitStage::WAITING:
            // Проверяем, запущена ли игра
            if (IsInGame()) {
                g_currentStage = InitStage::GAME_STARTED;
            }
            break;
            
        case InitStage::GAME_STARTED:
            // Проверяем SignonState
            {
                int signonState = GetSignonState();
                if (signonState > 0 && signonState < 6) { // SIGNONSTATE_NEW to SIGNONSTATE_CHANGELEVEL
                    g_currentStage = InitStage::CONNECTING;
                }
            }
            break;
            
        case InitStage::CONNECTING:
            // Проверяем полное подключение (SIGNONSTATE_FULL = 6)
            {
                int signonState = GetSignonState();
                if (signonState == 6) {
                    g_currentStage = InitStage::CONNECTED;
                    
                    // Даём серверу время на полную инициализацию
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    
                    g_currentStage = InitStage::INITIALIZED;
                    
                    // Выполняем все отложенные callbacks
                    for (auto& callback : g_callbacks) {
                        callback();
                    }
                    g_callbacks.clear();
                }
            }
            break;
            
        case InitStage::CONNECTED:
        case InitStage::INITIALIZED:
            // Проверяем дисконнект
            if (!IsInGame()) {
                g_currentStage = InitStage::GAME_STARTED;
            }
            break;
    }
}

bool SafeInit::IsInGame() {
    // Простая проверка - если есть активное окно игры, считаем что в игре
    // TODO: Интегрировать с IVEngineClient когда будет доступен
    return true; // Временная заглушка
}

int SafeInit::GetSignonState() {
    // TODO: Интегрировать с IVEngineClient::GetSignonState()
    // Пока возвращаем 6 (SIGNONSTATE_FULL) чтобы чит работал сразу
    // В будущем нужно получать реальное значение из engine
    return 6; // Временная заглушка - считаем что всегда готовы
}
