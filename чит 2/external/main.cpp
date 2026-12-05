#include "pch.hpp"

// menu
#include "menu.hpp"

// features
#include "bhop.hpp"
#include "edgejump.hpp"
#include "jumpbug.hpp"
#include "radar.hpp"
#include "skinchanger.hpp"
#include "triggerbot.hpp"
#include "tas.hpp"

// cache
#include "on_entity.hpp"
#include "on_world.hpp"

int main(int argc, const char *argv[]) {
	std::atexit([]{ var::b_is_running = false; });

	// Run SDK
	if (!sdk::base->run())
		return EXIT_FAILURE;

	// Run config system
	config.run("external");

	// Run update threads
	std::thread(on_world_cache).detach();
	std::thread(on_entity_cache).detach();

	// Run cheat threads
	std::thread(&c_bhop::run,       g_bhop.get()).detach();
	std::thread(&c_quickstop::run,  g_quickstop.get()).detach();
	std::thread(&c_edgejump::run,   g_edgejump.get()).detach();
	std::thread(&c_jumpbug::run,    g_jumpbug.get()).detach();
	std::thread(&c_radar::run,      g_radar.get()).detach();
	std::thread(&c_skinchanger::run,g_skinchanger.get()).detach();
	std::thread(&c_triggerbot::run, g_triggerbot.get()).detach();
	std::thread(&c_tas::run,        g_tas.get()).detach();

	// Wait until stop signal
	if (!g_menu->setup())
	{
		g_menu->destroy();
		return EXIT_FAILURE;
	}

	// Render loop
	g_menu->render();

	var::b_is_running = false;

	return EXIT_SUCCESS;
}
