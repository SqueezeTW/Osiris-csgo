#include "ExternalWindow.h"
#include "../imgui/imgui.h"
#include "../imgui/imgui_impl_win32.h"
#include "../imgui/imgui_impl_dx9.h"
#include "../GlobalContext.h"
#include "../InputUtil.h"
#include <cstring>

#pragma comment(lib, "d3d9.lib")

// Для WndProc
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

ExternalWindow::~ExternalWindow()
{
    stop();
}

void ExternalWindow::start()
{
    if (running) return;
    
    running = true;
    shouldClose = false;
    windowThread = std::thread(&ExternalWindow::windowThreadFunc, this);
}

void ExternalWindow::stop()
{
    shouldClose = true;
    
    if (windowThread.joinable()) {
        windowThread.join();
    }
    
    running = false;
}

void ExternalWindow::windowThreadFunc()
{
    // Создаем окно
    if (!createWindow()) {
        running = false;
        return;
    }
    
    // Инициализируем DirectX
    if (!initDirectX()) {
        cleanup();
        running = false;
        return;
    }
    
    // Инициализируем ImGui (как в чит 2 - простой и чистый подход)
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    (void)io;
    
    // Стиль
    ImGui::StyleColorsDark();
    
    // Инициализируем ImGui для Win32 и DX9
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init(d3dDevice);
    
    // НЕ показываем окно по умолчанию - только по INSERT
    // ShowWindow(hwnd, SW_SHOWDEFAULT);
    // UpdateWindow(hwnd);
    
    // Основной цикл (рендерим ТОЛЬКО когда окно видимо)
    MSG msg = {};
    bool menuVisible = false;
    bool lastInsertState = false;
    
    while (!shouldClose) {
        // Проверка INSERT для показа/скрытия меню
        bool currentInsertState = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (currentInsertState && !lastInsertState) {
            menuVisible = !menuVisible;
            if (menuVisible) {
                ShowWindow(hwnd, SW_SHOW);
                SetForegroundWindow(hwnd);
                UpdateWindow(hwnd);
            } else {
                ShowWindow(hwnd, SW_HIDE);
            }
        }
        lastInsertState = currentInsertState;
        
        // Обработка всех сообщений в очереди
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            
            if (msg.message == WM_QUIT || msg.message == WM_CLOSE) {
                shouldClose = true;
            }
        }
        
        if (shouldClose) break;
        
        if (menuVisible) {
            // Рендерим только если меню видимо
            render();
            // 60 FPS для активного меню
            Sleep(16);
            
            // Проверяем uninject после рендера
            if (g_GlobalContext && g_GlobalContext->features.has_value() && g_GlobalContext->features->misc.unhook) {
                g_GlobalContext->features->misc.unhook = false;
                shouldClose = true;
                // Вызываем uninstall хуков из DLL-потока (CreateThread, т.к. нельзя из GUI-потока)
                if (g_GlobalContext->hooks.has_value()) {
                    CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
                        Sleep(100); // Даём GUI-потоку закрыться
                        if (g_GlobalContext && g_GlobalContext->features.has_value() && g_GlobalContext->hooks.has_value())
                            g_GlobalContext->hooks->uninstall(
                                g_GlobalContext->features->misc,
                                g_GlobalContext->features->glow,
                                g_GlobalContext->features->visuals,
                                g_GlobalContext->features->inventoryChanger);
                        return 0;
                    }, nullptr, 0, nullptr);
                }
            }
        } else {
            // Если меню скрыто - почти не используем CPU
            // Просто ждем сообщения или проверяем INSERT раз в 50ms
            Sleep(50);
        }
    }
    
    // Очистка
    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    
    cleanup();
    running = false;
}

bool ExternalWindow::createWindow()
{
    // Регистрируем класс окна
    wc = { sizeof(WNDCLASSEXW), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), 
           nullptr, nullptr, nullptr, nullptr, L"OsirisExternalGUI", nullptr };
    
    RegisterClassExW(&wc);
    
    // Создаем обычное popup окно (как в чит 2)
    hwnd = CreateWindowExW(
        0,  // Без extended styles
        wc.lpszClassName,
        L"Osiris",
        WS_POPUP,
        100, 100, 600, 400,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    
    if (!hwnd) return false;
    
    return true;
}

bool ExternalWindow::initDirectX()
{
    d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) return false;
    
    ZeroMemory(&d3dpp, sizeof(d3dpp));
    d3dpp.Windowed = TRUE;
    d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    d3dpp.BackBufferFormat = D3DFMT_UNKNOWN;
    d3dpp.EnableAutoDepthStencil = TRUE;
    d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
    // ВАЖНО: используем IMMEDIATE вместо vsync для меньшей нагрузки
    d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    
    if (d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING, &d3dpp, &d3dDevice) < 0) {
        return false;
    }
    
    return true;
}

void ExternalWindow::render()
{
    // Начало нового фрейма ImGui (как в чит 2)
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    
    // Рендерим главное меню
    renderMainMenu();
    
    // Завершение фрейма
    ImGui::EndFrame();
    
    // Рендерим в DirectX (точно как в чит 2)
    d3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
    d3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    d3dDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    
    // Очищаем экран
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
    D3DCOLOR clear_col_dx = D3DCOLOR_RGBA(
        (int)(clear_color.x * clear_color.w * 255.0f), 
        (int)(clear_color.y * clear_color.w * 255.0f), 
        (int)(clear_color.z * clear_color.w * 255.0f), 
        (int)(clear_color.w * 255.0f)
    );
    d3dDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear_col_dx, 1.0f, 0);
    
    if (d3dDevice->BeginScene() >= 0) {
        ImGui::Render();
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
        d3dDevice->EndScene();
    }
    
    HRESULT result = d3dDevice->Present(nullptr, nullptr, nullptr, nullptr);
    
    // Обработка потери устройства
    if (result == D3DERR_DEVICELOST && d3dDevice->TestCooperativeLevel() == D3DERR_DEVICENOTRESET) {
        ImGui_ImplDX9_InvalidateDeviceObjects();
        d3dDevice->Reset(&d3dpp);
        ImGui_ImplDX9_CreateDeviceObjects();
    }
}

void ExternalWindow::renderMainMenu()
{
    // Главное окно меню (как в чит 2 - на весь размер)
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(600, 400), ImGuiCond_Once);
    
    bool runningLocal = running;
    
    if (ImGui::Begin("Osiris External", &runningLocal, 
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse))
    {
        if (!runningLocal) {
            shouldClose = true;
        }
        
        ImGui::Text("OSIRIS EXTERNAL GUI");
        ImGui::Separator();
    
    // Вкладки
    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Aimbot")) {
            renderAimbotTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Triggerbot")) {
            renderTriggerbotTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Movement Recorder")) {
            renderMovementRecorderTab();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Visuals")) {
            renderVisualsTab();
            ImGui::EndTabItem();
        }
        
        if (ImGui::BeginTabItem("Misc")) {
            renderMiscTab();
            ImGui::EndTabItem();
        }
        
        if (ImGui::BeginTabItem("Config")) {
            renderConfigTab();
            ImGui::EndTabItem();
        }
        
        if (ImGui::BeginTabItem("About")) {
            ImGui::Text("Osiris External Menu");
            ImGui::Text("Version: 1.0");
            ImGui::Separator();
            ImGui::Text("This is an external configuration window");
            ImGui::Text("Running outside of CS:GO / CS2");
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "All features are LIVE!");
            ImGui::EndTabItem();
        }
        
        ImGui::EndTabBar();
    }
    
    }  // Закрываем if (ImGui::Begin(...))
    ImGui::End();
}

void ExternalWindow::renderAimbotTab()
{
    ImGui::Text("AIMBOT SETTINGS");
    ImGui::Separator();
    
    if (!g_GlobalContext || !g_GlobalContext->config.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }
    
    auto& config = g_GlobalContext->config.value();
    auto& aimbot = config.aimbot[0]; // Weapon index 0 (default)
    
    ImGui::Checkbox("Enable Aimbot", &aimbot.enabled);
    ImGui::Checkbox("Silent Aim", &aimbot.silent);
    ImGui::Checkbox("Friendly Fire", &aimbot.friendlyFire);
    ImGui::Checkbox("Visible Only", &aimbot.visibleOnly);
    ImGui::Checkbox("Scoped Only", &aimbot.scopedOnly);
    ImGui::Checkbox("Ignore Flash", &aimbot.ignoreFlash);
    ImGui::Checkbox("Ignore Smoke", &aimbot.ignoreSmoke);
    ImGui::Checkbox("Auto Shot", &aimbot.autoShot);
    ImGui::Checkbox("Auto Scope", &aimbot.autoScope);
    ImGui::Checkbox("Aimlock", &aimbot.aimlock);
    ImGui::Checkbox("Killshot", &aimbot.killshot);
    ImGui::Checkbox("Between Shots", &aimbot.betweenShots);
    
    ImGui::Separator();
    ImGui::SliderFloat("FOV", &aimbot.fov, 0.0f, 180.0f, "%.1f");
    ImGui::SliderFloat("Smooth", &aimbot.smooth, 1.0f, 50.0f, "%.1f");
    ImGui::SliderInt("Min Damage", &aimbot.minDamage, 1, 100);
    ImGui::SliderFloat("Max Aim Inaccuracy", &aimbot.maxAimInaccuracy, 0.0f, 1.0f, "%.3f");
    ImGui::SliderFloat("Max Shot Inaccuracy", &aimbot.maxShotInaccuracy, 0.0f, 1.0f, "%.3f");
    
    ImGui::Separator();
    ImGui::Text("Bone Target:");
    const char* bones[] = { "Nearest", "Best Damage", "Head", "Neck", "Sternum", "Chest", "Stomach", "Pelvis" };
    ImGui::Combo("##bone", &aimbot.bone, bones, IM_ARRAYSIZE(bones));
    
    ImGui::Separator();
    ImGui::Checkbox("Aimbot On Key", &config.aimbotOnKey);
    if (config.aimbotOnKey) {
        ImGui::SameLine();
        // ImGui::Text("Key: %s", config.aimbotKey.toString());  // REMOVED
        ImGui::Text("Key: [REMOVED]");
    }
    
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "Settings applied in real-time!");
}

void ExternalWindow::renderTriggerbotTab()
{
    ImGui::Text("TRIGGERBOT SETTINGS");
    ImGui::Separator();

    if (!g_GlobalContext || !g_GlobalContext->config.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }

    auto& config = g_GlobalContext->config.value();

    // --- Hold key bind ---
    ImGui::Text("Hold Key:");
    ImGui::SameLine();
    {
        static KeyBind* currentBinding = nullptr;
        KeyBind& kb = config.triggerbotHoldKey;
        const bool isBinding = (currentBinding == &kb);

        if (isBinding) {
            ImGui::Button("[ Press key... ]", ImVec2(130, 0));
            if (kb.setToPressedKey())
                currentBinding = nullptr;
        } else {
            const char* label = kb.isSet() ? kb.toString() : "[ None - always on ]";
            if (ImGui::Button(label, ImVec2(130, 0)))
                currentBinding = &kb;
        }
        ImGui::SameLine();
        if (ImGui::Button("X##tbkey", ImVec2(20, 0)))
            kb = KeyBind{};
    }

    ImGui::Separator();

    // --- Per-weapon selector (same style as aimbot) ---
    static int currentCategory = 0;
    static int currentWeapon = 0;

    ImGui::PushItemWidth(110.0f);
    if (ImGui::Combo("##tbcat", &currentCategory, "All\0Pistols\0Heavy\0SMG\0Rifles\0"))
        currentWeapon = 0;
    ImGui::PopItemWidth();
    ImGui::SameLine();

    switch (currentCategory) {
    case 0: currentWeapon = 0; break;
    case 1: {
        static int p = 0;
        ImGui::PushItemWidth(150.0f);
        static constexpr const char* pistols[] = { "All","Glock-18","P2000","USP-S","Dual Berettas","P250","Tec-9","Five-Seven","CZ-75","Desert Eagle","Revolver" };
        ImGui::Combo("##tbp", &p, pistols, IM_ARRAYSIZE(pistols));
        ImGui::PopItemWidth();
        currentWeapon = p ? p : 35;
        break;
    }
    case 2: {
        static int h = 0;
        ImGui::PushItemWidth(150.0f);
        static constexpr const char* heavies[] = { "All","Nova","XM1014","Sawed-off","MAG-7","M249","Negev" };
        ImGui::Combo("##tbh", &h, heavies, IM_ARRAYSIZE(heavies));
        ImGui::PopItemWidth();
        currentWeapon = h ? h + 10 : 36;
        break;
    }
    case 3: {
        static int s = 0;
        ImGui::PushItemWidth(150.0f);
        static constexpr const char* smgs[] = { "All","Mac-10","MP9","MP7","MP5-SD","UMP-45","P90","PP-Bizon" };
        ImGui::Combo("##tbs", &s, smgs, IM_ARRAYSIZE(smgs));
        ImGui::PopItemWidth();
        currentWeapon = s ? s + 16 : 37;
        break;
    }
    case 4: {
        static int r = 0;
        ImGui::PushItemWidth(150.0f);
        static constexpr const char* rifles[] = { "All","Galil AR","Famas","AK-47","M4A4","M4A1-S","SSG-08","SG-553","AUG","AWP","G3SG1","SCAR-20" };
        ImGui::Combo("##tbr", &r, rifles, IM_ARRAYSIZE(rifles));
        ImGui::PopItemWidth();
        currentWeapon = r ? r + 23 : 38;
        break;
    }
    }

    ImGui::SameLine();
    auto& cfg = config.triggerbot[currentWeapon];
    ImGui::Checkbox("Enabled", &cfg.enabled);

    ImGui::Separator();

    ImGui::Columns(2, nullptr, false);
    ImGui::SetColumnOffset(1, 180.0f);

    ImGui::Checkbox("Friendly Fire", &cfg.friendlyFire);
    ImGui::Checkbox("Scoped Only",   &cfg.scopedOnly);
    ImGui::Checkbox("Ignore Flash",  &cfg.ignoreFlash);
    ImGui::Checkbox("Ignore Smoke",  &cfg.ignoreSmoke);
    ImGui::Checkbox("Killshot",      &cfg.killshot);

    ImGui::NextColumn();

    ImGui::PushItemWidth(160.0f);
    ImGui::SliderInt("Shot Delay (ms)", &cfg.shotDelay, 0, 500);
    ImGui::SliderInt("Min Damage",      &cfg.minDamage, 1, 100);
    ImGui::SliderFloat("Burst Time",    &cfg.burstTime, 0.0f, 0.5f, "%.3f s");

    static constexpr const char* hitgroups[] = { "All","Head","Chest","Stomach","Left Arm","Right Arm","Left Leg","Right Leg" };
    ImGui::Combo("Hitgroup", &cfg.hitgroup, hitgroups, IM_ARRAYSIZE(hitgroups));
    ImGui::PopItemWidth();

    ImGui::Columns(1);
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "Settings applied in real-time!");
}

void ExternalWindow::renderVisualsTab()
{
    ImGui::Text("VISUALS SETTINGS");
    ImGui::Separator();
    
    if (!g_GlobalContext || !g_GlobalContext->config.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }
    
    auto& config = g_GlobalContext->config.value();
    
    if (ImGui::CollapsingHeader("ESP Players")) {
        auto& enemies = config.streamProofESP.enemies["All"];
        auto& allies = config.streamProofESP.allies["All"];
        
        ImGui::Text("Enemies:");
        ImGui::Checkbox("Enabled##enemies", &enemies.enabled);
        ImGui::Checkbox("Box##enemies", &enemies.box.enabled);
        ImGui::Checkbox("Name##enemies", &enemies.name.enabled);
        ImGui::Checkbox("Health Bar##enemies", &enemies.healthBar.enabled);
        ImGui::Checkbox("Weapon##enemies", &enemies.weapon.enabled);
        
        bool skeletonEnabled = enemies.skeleton.asColorToggle().enabled;
        if (ImGui::Checkbox("Skeleton##enemies", &skeletonEnabled))
            enemies.skeleton.asColorToggle().enabled = skeletonEnabled;
        
        ImGui::Checkbox("Head Box##enemies", &enemies.headBox.enabled);
        
        ImGui::Separator();
        
        ImGui::Text("Allies:");
        ImGui::Checkbox("Enabled##allies", &allies.enabled);
        ImGui::Checkbox("Box##allies", &allies.box.enabled);
        ImGui::Checkbox("Name##allies", &allies.name.enabled);
        ImGui::Checkbox("Health Bar##allies", &allies.healthBar.enabled);
    }
    
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "Settings applied in real-time!");
}

void ExternalWindow::renderMiscTab()
{
    ImGui::Text("MISC SETTINGS");
    ImGui::Separator();
    
    if (!g_GlobalContext || !g_GlobalContext->config.has_value() || !g_GlobalContext->features.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }
    
    auto& config = g_GlobalContext->config.value();
    auto& features = g_GlobalContext->features.value();
    auto& misc = features.misc;
    
    // Helper lambda for keybind button
    auto drawKeyBindButton = [](const char* id, KeyBind& keyBind) {
        ImGui::SameLine();
        ImGui::PushID(id);
        static KeyBind* currentBinding = nullptr;
        const bool isBinding = (currentBinding == &keyBind);
        
        if (isBinding) {
            if (ImGui::Button("[ Press key... ]", ImVec2(110, 0))) {}
            if (keyBind.setToPressedKey()) {
                currentBinding = nullptr;
            }
        } else {
            const char* buttonText = keyBind.isSet() ? keyBind.toString() : "[ None ]";
            if (ImGui::Button(buttonText, ImVec2(110, 0))) {
                currentBinding = &keyBind;
            }
        }
        
        ImGui::SameLine();
        if (ImGui::Button("X", ImVec2(20, 0))) {
            keyBind = KeyBind{};
        }
        
        ImGui::PopID();
    };
    
    ImGui::Checkbox("Bunny Hop", &misc.getBunnyHop());
    drawKeyBindButton("bunnyHopKey", misc.getBunnyHopKey());
    
    ImGui::Checkbox("Auto Strafe", &misc.getAutoStrafe());
    drawKeyBindButton("autoStrafeKey", misc.getAutoStrafeKey());
    
    ImGui::Checkbox("Anti AFK Kick", &misc.getAntiAfkKick());
    
    ImGui::Checkbox("Auto Pistol", &misc.getAutoPistol());
    drawKeyBindButton("autoPistolKey", misc.getAutoPistolKey());
    
    ImGui::Checkbox("Auto Reload", &misc.getAutoReload());
    drawKeyBindButton("autoReloadKey", misc.getAutoReloadKey());
    
    ImGui::Checkbox("Radar Hack", &misc.getRadarHack());
    drawKeyBindButton("radarHackKey", misc.getRadarHackKey());
    
    ImGui::Checkbox("Reveal Ranks", &misc.getRevealRanks());
    drawKeyBindButton("revealRanksKey", misc.getRevealRanksKey());
    
    ImGui::Checkbox("Moonwalk", &misc.getMoonwalk());
    drawKeyBindButton("moonwalkKey", misc.getMoonwalkKey());
    
    ImGui::Checkbox("Edge Jump", &misc.getEdgeJump());
    drawKeyBindButton("edgeJumpKey", misc.getEdgeJumpKey());
    
    ImGui::Checkbox("Slowwalk", &misc.getSlowwalk());
    drawKeyBindButton("slowwalkKey", misc.getSlowwalkKey());
    
    ImGui::Checkbox("Fast Plant", &misc.getFastPlant());
    drawKeyBindButton("fastPlantKey", misc.getFastPlantKey());
    
    ImGui::Checkbox("Fast Stop", &misc.getFastStop());
    drawKeyBindButton("fastStopKey", misc.getFastStopKey());
    
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "Settings applied in real-time!");
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Hold keybind to activate feature");
    
    ImGui::Separator();
    ImGui::Separator();
    
    // UNINJECT BUTTON
    ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "DANGER ZONE");
    ImGui::Separator();
    
    if (ImGui::Button("UNINJECT DLL", ImVec2(200, 40))) {
        ImGui::OpenPopup("Confirm Uninject");
    }
    
    // Confirmation popup
    if (ImGui::BeginPopupModal("Confirm Uninject", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Are you sure you want to uninject?");
        ImGui::Text("This will unload all hooks and exit the DLL.");
        ImGui::Separator();
        
        if (ImGui::Button("YES, UNINJECT", ImVec2(120, 0))) {
            misc.unhook = true;
            ImGui::CloseCurrentPopup();
            shouldClose = true; // Close external GUI window too
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("CANCEL", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }
        
        ImGui::EndPopup();
    }
}

void ExternalWindow::renderConfigTab()
{
    ImGui::Text("CONFIG MANAGEMENT");
    ImGui::Separator();
    
    if (!g_GlobalContext || !g_GlobalContext->config.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }
    
    auto& config = g_GlobalContext->config.value();
    
    ImGui::Text("Available Configs:");
    ImGui::Separator();
    
    const auto& configs = config.getConfigs();
    static int selectedConfig = 0;
    
    for (size_t i = 0; i < configs.size(); ++i) {
        std::string configName;
        for (char8_t c : configs[i]) {
            configName += static_cast<char>(c);
        }
        
        bool isSelected = (selectedConfig == static_cast<int>(i));
        if (ImGui::Selectable(configName.c_str(), isSelected)) {
            selectedConfig = static_cast<int>(i);
        }
    }
    
    ImGui::Separator();
    
    if (!configs.empty()) {
        if (ImGui::Button("Load Selected Config")) {
            if (g_GlobalContext->memory.has_value() && g_GlobalContext->interfaces.has_value()) {
                config.load(g_GlobalContext->getOtherInterfaces(), *g_GlobalContext->memory, selectedConfig, false);
            }
        }
        
        ImGui::SameLine();
        
        if (ImGui::Button("Save to Selected Config")) {
            if (g_GlobalContext->memory.has_value() && g_GlobalContext->interfaces.has_value()) {
                config.save(g_GlobalContext->getOtherInterfaces(), *g_GlobalContext->memory, selectedConfig);
            }
        }
    }
    
    ImGui::Separator();
    ImGui::TextWrapped("Note: Config files are stored in Documents\\Osiris\\configs\\");
}

void ExternalWindow::cleanup()
{
    if (d3dDevice) {
        d3dDevice->Release();
        d3dDevice = nullptr;
    }
    
    if (d3d) {
        d3d->Release();
        d3d = nullptr;
    }
    
    if (hwnd) {
        DestroyWindow(hwnd);
        hwnd = nullptr;
    }
    
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

LRESULT CALLBACK ExternalWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;
    
    switch (msg) {
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) {
                // Handle resize if needed
            }
            return 0;
            
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU)
                return 0;
            break;
            
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void ExternalWindow::renderMovementRecorderTab()
{
    ImGui::Text("MOVEMENT RECORDER (TAS)");
    ImGui::Separator();
    
    if (!g_GlobalContext || !g_GlobalContext->config.has_value()) {
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Config not initialized!");
        return;
    }
    
    auto& config = g_GlobalContext->config.value();
    
    // Record key bind
    ImGui::Text("Record Key:");
    ImGui::SameLine();
    {
        static KeyBind* currentBinding = nullptr;
        KeyBind& kb = config.movementRecorderRecordKey;
        const bool isBinding = (currentBinding == &kb);
        
        if (isBinding) {
            ImGui::Button("[ Press key... ]", ImVec2(130, 0));
            if (kb.setToPressedKey()) {
                currentBinding = nullptr;
            }
        } else {
            std::string label = kb.toString();
            if (label.empty()) label = "None";
            if (ImGui::Button(label.c_str(), ImVec2(130, 0))) {
                currentBinding = &kb;
            }
        }
    }
    
    ImGui::SameLine();
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Press to start/stop recording");
    
    ImGui::Separator();
    ImGui::Text("Recordings:");
    ImGui::Separator();
    
    // List recordings
    auto& recordings = config.movementRecordings;
    
    static int toDelete = -1;
    
    for (size_t i = 0; i < recordings.size(); ++i) {
        auto& rec = recordings[i];
        
        ImGui::PushID(static_cast<int>(i));
        
        // Name field (editable)
        char nameBuf[128];
        strncpy_s(nameBuf, rec.name.c_str(), sizeof(nameBuf) - 1);
        nameBuf[sizeof(nameBuf) - 1] = '\0';
        
        ImGui::SetNextItemWidth(200);
        if (ImGui::InputText("##name", nameBuf, sizeof(nameBuf))) {
            rec.name = nameBuf;
        }
        
        ImGui::SameLine();
        
        // Bind button
        static KeyBind* currentBinding = nullptr;
        KeyBind& kb = rec.playbackKey;
        const bool isBinding = (currentBinding == &kb);
        
        if (isBinding) {
            ImGui::Button("[ Press key... ]", ImVec2(100, 0));
            if (kb.setToPressedKey()) {
                currentBinding = nullptr;
            }
        } else {
            std::string label = kb.toString();
            if (label.empty()) label = "Bind";
            if (ImGui::Button(label.c_str(), ImVec2(100, 0))) {
                currentBinding = &kb;
            }
        }
        
        ImGui::SameLine();
        
        // Delete button
        if (ImGui::Button("X", ImVec2(30, 0))) {
            toDelete = static_cast<int>(i);
        }
        
        ImGui::SameLine();
        ImGui::Text("(%zu frames)", rec.frames.size());
        
        ImGui::PopID();
    }
    
    // Delete after iteration
    if (toDelete >= 0 && toDelete < static_cast<int>(recordings.size())) {
        recordings.erase(recordings.begin() + toDelete);
        toDelete = -1;
    }
    
    if (recordings.empty()) {
        ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "No recordings yet. Press Record key in-game.");
    }
    
    ImGui::Separator();
    ImGui::TextWrapped("How to use: Bind a record key, press it in-game to start recording your movement. Press again to stop and save. Each recording can be played back with its own bind key.");
}
