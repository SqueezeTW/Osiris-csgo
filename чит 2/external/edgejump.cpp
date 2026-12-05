#include "pch.hpp"
#include "edgejump.hpp"

void c_edgejump::run() {
	float last_z = 0.f;
	bool  jumped = false;

	while (var::b_is_running)
	{
		if (!config.misc.b_enable_ej) {
			timer::sleep(1);
			continue;
		}

		if (!var::binds::hold_edgejump_key.get()) {
			jumped = false;
			timer::sleep(1);
			continue;
		}

		if (!g_engine->in_game()) {
			jumped = false;
			timer::sleep(1);
			continue;
		}

		if (!(var::cs::h_wnd == GetForegroundWindow())) {
			timer::sleep(1);
			continue;
		}

		const auto flags     = g_local.get_flags();
		const bool on_ground = (flags & sdk::structs::e_flags::FL_ONGROUND) != 0;
		const float cur_z    = g_local.origin().z;

		if (on_ground)
		{
			// Reset jump allowance when we land
			jumped = false;

			// Detect Z dropping while still on_ground — that's the edge moment
			if (last_z > 0.f && cur_z < last_z - 0.03f && !jumped)
			{
				g_client->force_jump(5); // +jump
				timer::sleep(10);
				g_client->force_jump(4); // -jump
				jumped = true;
			}
		}

		last_z = cur_z;
		timer::sleep(1);
	}
}
