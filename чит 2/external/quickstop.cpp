#include "pch.hpp"
#include "quickstop.hpp"

void c_quickstop::run()
{
	while (var::b_is_running)
	{
		if (!config.misc.b_enable_quickstop)
		{
			timer::sleep(1);
			continue;
		}

		if (var::cs::h_wnd != GetForegroundWindow())
		{
			timer::sleep(1);
			continue;
		}

		if (!g_engine->in_game() || g_client->in_menu())
		{
			timer::sleep(1);
			continue;
		}

		const auto move_type = g_local.move_type();
		if (move_type == sdk::structs::e_move_type::MOVETYPE_LADDER  ||
		    move_type == sdk::structs::e_move_type::MOVETYPE_NOCLIP  ||
		    move_type == sdk::structs::e_move_type::MOVETYPE_OBSERVER)
		{
			timer::sleep(1);
			continue;
		}

		const auto vel  = g_local.get_velocity();
		const float vx  = vel.x; // >0 = вправо, <0 = влево
		const float vy  = vel.y; // >0 = вперёд, <0 = назад

		const bool key_a = LI_FN(GetAsyncKeyState).cached()(0x41) & 0x8000; // A (влево)
		const bool key_d = LI_FN(GetAsyncKeyState).cached()(0x44) & 0x8000; // D (вправо)
		const bool key_w = LI_FN(GetAsyncKeyState).cached()(0x57) & 0x8000; // W (вперёд)
		const bool key_s = LI_FN(GetAsyncKeyState).cached()(0x53) & 0x8000; // S (назад)

		// ── Горизонталь ────────────────────────────────────────────────────
		// Игрок отпустил A, но ещё движется влево → жмём D на 25 мс
		if (!key_a && !key_d && vx < -10.f)
		{
			g_client->force_right(5);
			timer::sleep(25);
			g_client->force_right(4);
		}
		// Игрок отпустил D, но ещё движется вправо → жмём A на 25 мс
		else if (!key_d && !key_a && vx > 10.f)
		{
			g_client->force_left(5);
			timer::sleep(25);
			g_client->force_left(4);
		}

		// ── Вертикаль ──────────────────────────────────────────────────────
		// Игрок отпустил W, но ещё движется вперёд → жмём S на 25 мс
		if (!key_w && !key_s && vy > 10.f)
		{
			g_client->force_backward(5);
			timer::sleep(25);
			g_client->force_backward(4);
		}
		// Игрок отпустил S, но ещё движется назад → жмём W на 25 мс
		else if (!key_s && !key_w && vy < -10.f)
		{
			g_client->force_forward(5);
			timer::sleep(25);
			g_client->force_forward(4);
		}

		timer::sleep(1);
	}
}
