#pragma once

#include <Windows.h>
#include <d3d9.h>
#include <thread>
#include <atomic>

// Forward declarations
class Config;

class ExternalWindow {
public:
    ExternalWindow() = default;
    ~ExternalWindow();

    // Запуск внешнего окна в отдельном потоке
    void start();
    
    // Остановка внешнего окна
    void stop();
    
    // Проверка работает ли окно
    bool isRunning() const { return running; }

private:
    // Поток для окна
    std::thread windowThread;
    std::atomic<bool> running{ false };
    std::atomic<bool> shouldClose{ false };

    // Handles
    HWND hwnd = nullptr;
    WNDCLASSEXW wc = {};
    
    // DirectX
    LPDIRECT3D9 d3d = nullptr;
    LPDIRECT3DDEVICE9 d3dDevice = nullptr;
    D3DPRESENT_PARAMETERS d3dpp = {};

    // Функция потока окна
    void windowThreadFunc();
    
    // Создание окна
    bool createWindow();
    
    // Инициализация DirectX
    bool initDirectX();
    
    // Рендеринг GUI
    void render();
    
    // Очистка ресурсов
    void cleanup();
    
    // Рендеринг различных вкладок
    void renderMainMenu();
    void renderAimbotTab();
    void renderTriggerbotTab();
    void renderMovementRecorderTab();
    void renderVisualsTab();
    void renderMiscTab();
    void renderConfigTab();
    
    // Window procedure
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

// Глобальный указатель для доступа из разных мест
inline ExternalWindow* g_ExternalWindow = nullptr;
