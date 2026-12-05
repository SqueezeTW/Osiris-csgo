#include "pch.hpp"
#include "menu.hpp"
#include "tas.hpp"

void c_menu::on_paint() {
	static int x = 0, y = 0;

	ImGui::SetNextWindowSize({ (float)ctx::menu_width, (float)ctx::menu_height }, ImGuiCond_Once);
	ImGui::SetNextWindowPos({ 0, 0 }, ImGuiCond_Once);

	if (!var::b_is_running)
		std::exit(0);

	if (ImGui::Begin("external", &var::b_is_running, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove))
	{
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			get_mouse_offset(x, y, ctx::hWnd);

		if (y >= 0 && y <= (ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.y * 4) && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			set_position(x, y, ctx::menu_width, ctx::menu_height, ctx::hWnd);

		if (ImGui::BeginTabBar("##var::external::tabs"))
		{
			if (ImGui::BeginTabItem("visuals")) {
				ImGui::Text("visuals");
				ImGui::Separator();
				ImGui::Checkbox("enable##sc", &config.visuals.b_sc_enable);
				ImGui::Checkbox("set paint kit", &config.visuals.b_sc_set_paint_kit);

				static char paint_kit_buf[32];
				ImGui::InputText("paint kit", paint_kit_buf, IM_ARRAYSIZE(paint_kit_buf));

				var::skins::str_paint_kit = paint_kit_buf;

				ImGui::Combo("model", &config.visuals.i_sc_selected_model_index, var::skins::models.data(), (std::int32_t)var::skins::models.size());

				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("misc")) {
				// bhop
				ImGui::Text("bhop");
				ImGui::Separator();
				ImGui::Checkbox("enable##misc", &config.misc.b_enable_bhop);

				// quick stop
				ImGui::Text("quick stop");
				ImGui::Separator();
				ImGui::Checkbox("enable##quickstop", &config.misc.b_enable_quickstop);

				// triggerbot
				ImGui::Text("triggerbot");
				ImGui::Separator();
				ImGui::Checkbox("enable##triggerbot", &config.aimbot.b_trigger_enable);
				{
					static const char* modes[] = { "always", "hold", "toggle" };
					ImGui::Combo("mode##trigger", &config.misc.i_trigger_mode, modes, IM_ARRAYSIZE(modes));

					static bool waiting_trigger = false;
					char trigger_label[32];
					if (waiting_trigger)
						snprintf(trigger_label, sizeof(trigger_label), "press key...");
					else
						snprintf(trigger_label, sizeof(trigger_label), "key: 0x%02X", config.misc.i_trigger_key);

					if (ImGui::Button(trigger_label, ImVec2(120, 22)))
						waiting_trigger = true;

					if (waiting_trigger) {
						for (int k = 1; k < 256; k++) {
							if (GetAsyncKeyState(k) & 0x8000) {
								config.misc.i_trigger_key = k;
								waiting_trigger = false;
								break;
							}
						}
					}

					var::binds::hold_triggerbot_key.i_key  = config.misc.i_trigger_key;
					var::binds::hold_triggerbot_key.i_mode = config.misc.i_trigger_mode;
				}

				// edge jump
				ImGui::Text("edge jump");
				ImGui::Separator();
				ImGui::Checkbox("enable##edgejump", &config.misc.b_enable_ej);
				{
					static const char* modes[] = { "always", "hold", "toggle" };
					ImGui::Combo("mode##ej", &config.misc.i_ej_mode, modes, IM_ARRAYSIZE(modes));

					static bool waiting_ej = false;
					char ej_label[32];
					if (waiting_ej)
						snprintf(ej_label, sizeof(ej_label), "press key...");
					else
						snprintf(ej_label, sizeof(ej_label), "key: 0x%02X", config.misc.i_ej_key);

					if (ImGui::Button(ej_label, ImVec2(120, 22)))
						waiting_ej = true;

					if (waiting_ej) {
						for (int k = 1; k < 256; k++) {
							if (GetAsyncKeyState(k) & 0x8000) {
								config.misc.i_ej_key  = k;
								waiting_ej = false;
								break;
							}
						}
					}

					var::binds::hold_edgejump_key.i_key  = config.misc.i_ej_key;
					var::binds::hold_edgejump_key.i_mode = config.misc.i_ej_mode;
				}

				// jump bug
				ImGui::Text("jump bug");
				ImGui::Separator();
				ImGui::Checkbox("enable##jumpbug", &config.misc.b_enable_jumpbug);
				{
					static const char* modes[] = { "always", "hold", "toggle" };
					ImGui::Combo("mode##jb", &config.misc.i_jb_mode, modes, IM_ARRAYSIZE(modes));

					static bool waiting_jb = false;
					char jb_label[32];
					if (waiting_jb)
						snprintf(jb_label, sizeof(jb_label), "press key...");
					else
						snprintf(jb_label, sizeof(jb_label), "key: 0x%02X", config.misc.i_jb_key);

					if (ImGui::Button(jb_label, ImVec2(120, 22)))
						waiting_jb = true;

					if (waiting_jb) {
						for (int k = 1; k < 256; k++) {
							if (GetAsyncKeyState(k) & 0x8000) {
								config.misc.i_jb_key  = k;
								waiting_jb = false;
								break;
							}
						}
					}

					var::binds::hold_jumpbug_key.i_key  = config.misc.i_jb_key;
					var::binds::hold_jumpbug_key.i_mode = config.misc.i_jb_mode;
				}

				ImGui::Spacing();

				// radar hack
				ImGui::Text("radar hack");
				ImGui::Separator();
				ImGui::Checkbox("enable##radar", &config.misc.b_radar_enable);

				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("tas")) {
				ImGui::Text("TAS - Tool Assisted Sequence");
				ImGui::Separator();

				const auto tas_state = g_tas->state.load();
				if (tas_state == tas_state_t::recording) {
					ImGui::TextColored({1.f,0.2f,0.2f,1.f}, "[REC]  frames: %d",
						(int)g_tas->active_rec.frames.size());
				} else if (tas_state == tas_state_t::playing) {
					ImGui::TextColored({0.2f,1.f,0.2f,1.f}, "[PLAY]  %d / %d",
						(int)g_tas->play_frame,
						g_tas->play_index >= 0
							? (int)g_tas->recordings[g_tas->play_index].frames.size()
							: 0);
				} else {
					ImGui::TextColored({0.6f,0.6f,0.6f,1.f}, "[IDLE]");
				}

				ImGui::Spacing();

				static char rec_name[64] = "run_1";
				ImGui::SetNextItemWidth(160.f);
				ImGui::InputText("##recname", rec_name, IM_ARRAYSIZE(rec_name));
				ImGui::SameLine();

				if (tas_state == tas_state_t::recording) {
					if (ImGui::Button("STOP + SAVE", ImVec2(110, 22)))
						g_tas->stop_record();
				} else {
					ImGui::BeginDisabled(tas_state != tas_state_t::idle);
					if (ImGui::Button("REC", ImVec2(60, 22)))
						g_tas->start_record(rec_name);
					ImGui::EndDisabled();
				}

				ImGui::SameLine();
				ImGui::BeginDisabled(tas_state != tas_state_t::playing);
				if (ImGui::Button("STOP", ImVec2(60, 22)))
					g_tas->stop_play();
				ImGui::EndDisabled();

				ImGui::Spacing();
				ImGui::Separator();
				ImGui::Spacing();

				if (ImGui::BeginTable("##tas_table", 3,
					ImGuiTableFlags_Borders |
					ImGuiTableFlags_RowBg   |
					ImGuiTableFlags_SizingStretchProp))
				{
					ImGui::TableSetupColumn("Name",  ImGuiTableColumnFlags_WidthStretch);
					ImGui::TableSetupColumn("Bind",  ImGuiTableColumnFlags_WidthFixed, 110.f);
					ImGui::TableSetupColumn("##act", ImGuiTableColumnFlags_WidthFixed,  60.f);
					ImGui::TableHeadersRow();

					for (int i = 0; i < (int)g_tas->recordings.size(); ++i)
					{
						auto& rec = g_tas->recordings[i];
						ImGui::TableNextRow();

						// Название
						ImGui::TableSetColumnIndex(0);
						ImGui::TextUnformatted(rec.name.c_str());

						// Бинд — одна кнопка, открывает попап захвата комбо
						ImGui::TableSetColumnIndex(1);
						{
							// Метка кнопки: текущий бинд или "press combo..."
							std::string bind_label;
							if (g_tas->binding_row == i && g_tas->waiting_key)
								bind_label = "press combo...";
							else
								bind_label = rec.bind.to_string();

							// Уникальный ID для кнопки и попапа
							char btn_id[32], popup_id[32];
							snprintf(btn_id,   sizeof(btn_id),   "%s##b%d", bind_label.c_str(), i);
							snprintf(popup_id, sizeof(popup_id), "##bindpopup%d", i);

							if (ImGui::Button(btn_id, ImVec2(106.f, 20.f)))
							{
								g_tas->binding_row    = i;
								g_tas->waiting_key    = true;
								g_tas->waiting_ctrl   = false;
								g_tas->waiting_shift  = false;
								g_tas->waiting_alt    = false;
								ImGui::OpenPopup(popup_id);
							}

							// Попап захвата комбинации
							if (ImGui::BeginPopup(popup_id))
							{
								ImGui::Text("Hold modifier + press key");
								ImGui::Separator();

								bool ctrl_now  = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
								bool shift_now = (GetAsyncKeyState(VK_SHIFT)   & 0x8000) != 0;
								bool alt_now   = (GetAsyncKeyState(VK_MENU)    & 0x8000) != 0;

								// Показываем какие модификаторы зажаты
								std::string combo_preview;
								if (ctrl_now)  combo_preview += "Ctrl+";
								if (shift_now) combo_preview += "Shift+";
								if (alt_now)   combo_preview += "Alt+";
								if (combo_preview.empty())
									combo_preview = "...";
								ImGui::Text("%s", combo_preview.c_str());

								// Ищем основную клавишу (не модификатор)
								for (int k = 0x08; k < 0xFE; ++k)
								{
									if (k == VK_CONTROL  || k == VK_LCONTROL || k == VK_RCONTROL ||
										k == VK_SHIFT    || k == VK_LSHIFT   || k == VK_RSHIFT   ||
										k == VK_MENU     || k == VK_LMENU   || k == VK_RMENU)
										continue;

									if (GetAsyncKeyState(k) & 0x8000)
									{
										rec.bind.key   = k;
										rec.bind.ctrl  = ctrl_now;
										rec.bind.shift = shift_now;
										rec.bind.alt   = alt_now;

										g_tas->binding_row = -1;
										g_tas->waiting_key = false;
										ImGui::CloseCurrentPopup();
										break;
									}
								}

								// Отмена по Escape
								if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
								{
									g_tas->binding_row = -1;
									g_tas->waiting_key = false;
									ImGui::CloseCurrentPopup();
								}

								ImGui::EndPopup();
							}
						}

						// Play / Delete
						ImGui::TableSetColumnIndex(2);
						{
							char play_id[16]; snprintf(play_id, sizeof(play_id), "> ##p%d", i);
							ImGui::BeginDisabled(tas_state != tas_state_t::idle);
							if (ImGui::SmallButton(play_id))
								g_tas->play(i);
							ImGui::EndDisabled();

							ImGui::SameLine();

							char del_id[16]; snprintf(del_id, sizeof(del_id), "X##d%d", i);
							if (ImGui::SmallButton(del_id))
							{
								std::error_code ec;
								fs::remove(c_tas::save_dir / (rec.name + ".tas"), ec);
								g_tas->recordings.erase(g_tas->recordings.begin() + i);
								--i;
							}
						}
					}
					ImGui::EndTable();
				}

				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("config")) {
				ImGui::Text("Config settings");
				ImGui::Separator();

				if (ImGui::Button("Open config folder"))
				{
					if (PIDLIST_ABSOLUTE pidl; SUCCEEDED(SHParseDisplayName(config.get_path().wstring().data(), 0, &pidl, 0, 0)))
					{
						ITEMIDLIST id_null = { 0 };
						LPCITEMIDLIST pidl_null[1] = { &id_null };
						SHOpenFolderAndSelectItems(pidl, 1, pidl_null, 0);
						ILFree(pidl);
					}
				}

				constexpr auto& config_items = config.get_configs();
				static auto current_config = -1;

				if ((size_t)(current_config) >= config_items.size())
					current_config = -1;

				static char buffer[32];

				ImGui::Text("Configs");
				{
					std::vector<const char*> items_cstr;
					items_cstr.reserve(config_items.size());
					for (const auto& s : config_items)
						items_cstr.push_back(s.c_str());
					if (ImGui::ListBox("##var::external::config_list", &current_config, items_cstr.data(), (int)items_cstr.size(), 5) && current_config != -1)
						strcpy_s(buffer, config_items[current_config].c_str());
				}

					if (ImGui::InputText("##var::external::config_name", buffer, IM_ARRAYSIZE(buffer), ImGuiInputTextFlags_EnterReturnsTrue))
					{
						if (current_config != -1)
							config.rename(current_config, buffer);
					}

					if (ImGui::Button("Create", ImVec2(60, 25)))
						config.add(buffer);

					ImGui::SameLine();

					if (ImGui::Button("Reset", ImVec2(60, 25)))
						config.reset();

					ImGui::SameLine();

					if (current_config > -1)
					{
						if (ImGui::Button("Save", ImVec2(60, 25)))
							config.save(current_config);

						ImGui::SameLine();

						if (ImGui::Button("Load", ImVec2(60, 25)))
							config.load(current_config);

						ImGui::SameLine();

						if (ImGui::Button("Delete", ImVec2(60, 25)))
							config.remove(current_config);
					}

					ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("debug")) {

				ImGui::Text("debug");
				ImGui::Separator();
				static bool show_advanced_debug{ false };
				ImGui::Checkbox("Show advanced debug info", &show_advanced_debug);

				if (show_advanced_debug)
				{
					ImGui::Text("Information");
					ImGui::Separator();

					ImGui::Text("Application average: %.1f ms (%.1f fps)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
				}

				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
		ImGui::End();
	}
}

void c_menu::set_position(int x, int y, int cx, int cy, HWND hwnd)
{
	POINT point; GetCursorPos(&point);

	auto flags = SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE;
	if (x != 0 && y != 0)
	{
		x = point.x - x;
		y = point.y - y;
		flags &= ~SWP_NOMOVE;
	}

	if (cx != 0 && cy != 0)
		flags &= ~SWP_NOSIZE;

	SetWindowPos(hwnd, nullptr, x, y, cx, cy, flags);
}

void c_menu::get_mouse_offset(int& x, int& y, HWND hwnd)
{
	POINT point; RECT rect;

	GetCursorPos(&point);
	GetWindowRect(hwnd, &rect);

	x = point.x - rect.left;
	y = point.y - rect.top;
}

bool c_menu::setup() {
	// Create application window
	ImGui_ImplWin32_EnableDpiAwareness();
	ctx::wc = {
		sizeof(ctx::wc),
		CS_CLASSDC,
		wnd_proc,
		0L, 0L,
		GetModuleHandle(NULL),
		NULL, NULL,
		NULL, NULL,
		L"Class",
		NULL
	};

	RegisterClassEx(&ctx::wc);
	ctx::hWnd = CreateWindow(
		ctx::wc.lpszClassName, L"",
		WS_POPUP,
		100, 100,
		ctx::menu_width, ctx::menu_height,
		NULL, NULL, 
		ctx::wc.hInstance,
		NULL
	);

	// Initialize Direct3D
	if (!create_device_d3d(ctx::hWnd))
	{
		cleanup_device_d3d();
		UnregisterClass(ctx::wc.lpszClassName, ctx::wc.hInstance);
		return false;
	}

	ShowWindow(ctx::hWnd, SW_SHOWDEFAULT);
	UpdateWindow(ctx::hWnd);

	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO(); (void)io;

	// Setup Dear ImGui style
	ImGui::StyleColorsDark();

	ImGui_ImplWin32_Init(ctx::hWnd);
	ImGui_ImplDX9_Init(dx::d3d_device);

	return true;
}

void c_menu::render() 
{
	// Our state
	ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

	// Main loop
	bool done = false;
	while (!done)
	{
		MSG msg;
		while (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			if (msg.message == WM_QUIT)
				done = true;
		}

		if (done)
			break;

		// Start the Dear ImGui frame
		ImGui_ImplDX9_NewFrame();
		ImGui_ImplWin32_NewFrame();

		ImGui::NewFrame();
		on_paint();
		ImGui::EndFrame();

		dx::d3d_device->SetRenderState(D3DRS_ZENABLE, FALSE);
		dx::d3d_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		dx::d3d_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		
		D3DCOLOR clear_col_dx = D3DCOLOR_RGBA((int)(clear_color.x * clear_color.w * 255.0f), (int)(clear_color.y * clear_color.w * 255.0f), (int)(clear_color.z * clear_color.w * 255.0f), (int)(clear_color.w * 255.0f));
		dx::d3d_device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear_col_dx, 1.0f, 0);
		
		if (dx::d3d_device->BeginScene() >= 0)
		{
			ImGui::Render();
			ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
			dx::d3d_device->EndScene();
		}

		HRESULT result = dx::d3d_device->Present(NULL, NULL, NULL, NULL);
		if (result == D3DERR_DEVICELOST && dx::d3d_device->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
			reset_device();
	}

	this->destroy();
}

void c_menu::destroy() {
	// Destroy
	ImGui_ImplDX9_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	cleanup_device_d3d();
	DestroyWindow(ctx::hWnd);
	UnregisterClass(ctx::wc.lpszClassName, ctx::wc.hInstance);
}

bool c_menu::create_device_d3d(HWND hWnd)
{
	if ((dx::d3d = Direct3DCreate9(D3D_SDK_VERSION)) == NULL)
		return false;

	// Create the D3DDevice
	ZeroMemory(&dx::d3d_param, sizeof(dx::d3d_param));
	dx::d3d_param.Windowed = TRUE;
	dx::d3d_param.SwapEffect = D3DSWAPEFFECT_DISCARD;
	dx::d3d_param.BackBufferFormat = D3DFMT_UNKNOWN; // Need to use an explicit format with alpha if needing per-pixel alpha composition.
	dx::d3d_param.EnableAutoDepthStencil = TRUE;
	dx::d3d_param.AutoDepthStencilFormat = D3DFMT_D16;
	dx::d3d_param.PresentationInterval = D3DPRESENT_INTERVAL_ONE;           // Present with vsync
	// g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;   // Present without vsync, maximum unthrottled framerate
	if (dx::d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &dx::d3d_param, &dx::d3d_device) < 0)
		return false;

	return true;
}

void c_menu::cleanup_device_d3d()
{
	if (dx::d3d_device) {
		dx::d3d_device->Release();
		dx::d3d_device = NULL;
	}

	if (dx::d3d) {
		dx::d3d->Release();
		dx::d3d = NULL;
	}
}

void c_menu::reset_device()
{
	ImGui_ImplDX9_InvalidateDeviceObjects();

	HRESULT hr = dx::d3d_device->Reset(&dx::d3d_param);
	if (hr == D3DERR_INVALIDCALL)
		IM_ASSERT(0);

	ImGui_ImplDX9_CreateDeviceObjects();
}

LRESULT WINAPI c_menu::wnd_proc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
		return true;

	switch (msg)
	{
		case WM_SIZE:
			if (dx::d3d_device != NULL && wParam != SIZE_MINIMIZED)
			{
				dx::d3d_param.BackBufferWidth = LOWORD(lParam);
				dx::d3d_param.BackBufferHeight = HIWORD(lParam);
				reset_device();
			}
			return 0;

		case WM_SYSCOMMAND:
			if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
				return 0;
			break;

		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
	}
	return DefWindowProc(hWnd, msg, wParam, lParam);
}
