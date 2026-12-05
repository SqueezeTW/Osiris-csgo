#pragma once

#include "archivex.hpp"

#include <shlobj.h>
#include <fstream>
#include <filesystem>
#include <imgui.h>

class c_config
{
private:
	std::filesystem::path path;
	std::vector<std::string> configs;

public:
	void run(std::string name);
	void load(size_t id);
	void save(size_t id) const;
	void add(std::string name);
	void remove(size_t id);
	void rename(size_t item, std::string new_name);
	void reset();

	constexpr auto& get_configs() { return configs; };
	constexpr auto& get_path() { return path; };

	struct
	{
		// Aimbot
		bool b_aim_enable = false;
		float f_aim_smooth = 15.f;
		float f_aim_fov = 10.f;

		// Triggerbot
		bool b_trigger_enable = false;
	} aimbot;

	struct
	{
		// Glow
		bool b_glow_enable = false;
		bool b_glow_health_based = false;
		bool b_glow_visible_only = false;

		ImVec4 f_glow_color = {0.f, 0.f, 255.f, 1.f};

		// Skin changer
		bool b_sc_enable = false;
		bool b_sc_set_paint_kit = false;
		int i_sc_selected_model_index = 0;
	} visuals;

	struct
	{
		// Bhop
		bool b_enable_bhop = false;

		// Quick stop (counter-strafe)
		bool b_enable_quickstop = false;

		// EJ
		bool b_enable_ej = false;
		int i_ej_key = VK_XBUTTON1;
		int i_ej_mode = keybind_state_t::hold;

		// Jumpbug
		bool b_enable_jumpbug = false;
		int i_jb_key  = VK_XBUTTON1;
		int i_jb_mode = keybind_state_t::hold;

		// Triggerbot key
		int i_trigger_key = VK_XBUTTON2;
		int i_trigger_mode = keybind_state_t::hold;

		// Radar
		bool b_radar_enable = false;

		// Antiflash
		bool b_antiflash_enable = false;
		float f_antiflash_amount = 100.f; // 100% = полностью убрать вспышку
	} misc;
};

inline auto config = c_config();