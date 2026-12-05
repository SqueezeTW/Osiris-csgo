#include "pch.hpp"
#include "sdk.hpp"

namespace
{
	// Find the target process's main visible top-level window by PID, without
	// ever naming the game's window class (a known runtime marker anticheats
	// watch for). EnumWindows lists only top-level windows; we stop at the first
	// visible one owned by our already-resolved game PID.
	struct handle_data
	{
		unsigned long process_id;
		HWND window_handle;
	};

	BOOL CALLBACK enum_windows_callback(HWND handle, LPARAM l_param)
	{
		auto& data = *reinterpret_cast<handle_data*>(l_param);

		unsigned long process_id = 0;
		GetWindowThreadProcessId(handle, &process_id);

		// Skip windows of other processes and invisible ones (helper/message
		// windows that are not the game's render window).
		if (data.process_id != process_id || !(GetWindowLongW(handle, GWL_STYLE) & WS_VISIBLE))
			return TRUE; // keep enumerating

		data.window_handle = handle;
		return FALSE; // found it, stop
	}

	HWND get_process_window(unsigned long target_pid)
	{
		handle_data data{};
		data.process_id    = target_pid;
		data.window_handle = nullptr;

		EnumWindows(enum_windows_callback, reinterpret_cast<LPARAM>(&data));

		return data.window_handle;
	}
}

bool c_basesdk::run()
{
	// Wait for CS:GO to open
	std::cout << xorstr("Waiting for CS:GO to open...\n");
	do {
		proc = process::get_by_name(var::cs::str_process);
		timer::sleep(250);
	} while (!proc.is_running());

	// Attach memory to process (PID resolved by name, no FindWindowW)
	std::cout << xorstr("Attaching to process\n");
	g_memory->attach(xorstr(L"csgo.exe"));

	// Check for outdated offsets
	if (!sdk::base->check_for_version_mismatch()) {
		std::cout << xorstr("Cheat is outdated! exiting.\n");
		timer::sleep(3000);

		return false;
	}

	// Close cheat when CS:GO closes thread
	std::thread([&] {
		while ( proc.is_running() )
			timer::sleep( 1000 );
		std::exit( EXIT_SUCCESS ); 
	}).detach();

	// Wait for vstdlib.dll to load
	std::cout << xorstr("Waiting for vstdlib.dll to load...\n");
	do {
		g_memory->get_module(xorstr(L"vstdlib.dll"), vstdlib);
		timer::sleep(250);
	} while (get_vstdlib_image().base <= 0x0);

	std::cout << xorstr("vstdlib.dll -> ") << std::hex << get_vstdlib_image().base << std::endl;

	// Wait for engine.dll to load
	std::cout << xorstr("Waiting for engine.dll to load...\n");
	do {
		g_memory->get_module(xorstr(L"engine.dll"), engine);
		timer::sleep(250);
	} while (get_engine_image().base <= 0x0);

	std::cout << xorstr("engine.dll -> ") << std::hex << get_engine_image().base << std::endl;

	// Wait for client.dll to load
	std::cout << xorstr("Waiting for client.dll to load...\n");
	do {
		g_memory->get_module(xorstr(L"client.dll"), client);
		timer::sleep(250);
	} while (get_client_image().base <= 0x0);

	std::cout << xorstr("client.dll -> ") << std::hex << get_client_image().base << std::endl;

	// Get the window — resolved by PID via EnumWindows, so no window-class
	// name is referenced anywhere, even encrypted.
	std::cout << xorstr("Waiting for window handle...\n");
	do {
		var::cs::h_wnd = get_process_window(static_cast<unsigned long>(g_memory->get_pid()));
		timer::sleep(100);
	} while (!var::cs::h_wnd);

	return true;
}

bool c_basesdk::check_for_version_mismatch() const
{
	wchar_t filename[MAX_PATH] = {};
	if (!GetModuleFileNameEx(g_memory->get_handle(), NULL, filename, MAX_PATH))
		return false;

	const std::wstring name = filename;
	const auto path = name.substr(0, name.find_last_of(xorstr(L"/\\"))) + xorstr(L"\\csgo\\steam.inf");

	std::ifstream in(path);
	std::string line = {};
	if (in.good())
		std::getline(in, line);

	const auto csgo_version = string::split(line, "=")[1];

	if (sdk::current_game_version != csgo_version)
		return false;

	return true;
}

c_basesdk::~c_basesdk()
{
	g_memory->unload();
}