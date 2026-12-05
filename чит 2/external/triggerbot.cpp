#include "pch.hpp"
#include "triggerbot.hpp"

void c_triggerbot::run()
{
    bool was_shooting = false;

    while (var::b_is_running)
    {
        // ── фича выключена ────────────────────────────────────────────────
        if (!config.aimbot.b_trigger_enable) {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── клавиша не нажата ─────────────────────────────────────────────
        if (!var::binds::hold_triggerbot_key.get()) {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── окно не активно ───────────────────────────────────────────────
        if (var::cs::h_wnd != GetForegroundWindow()) {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── в меню или не в игре ──────────────────────────────────────────
        if (g_client->in_menu() || !g_engine->in_game()) {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── читаем crosshair_id ───────────────────────────────────────────
        const auto crosshair_id = g_local.crosshair_id();
        if (crosshair_id <= 0 || crosshair_id > 64) {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── получаем сущность ─────────────────────────────────────────────
        const c_entity entity(g_memory->read<std::uintptr_t>(
            sdk::base->get_client_image().base
            + sdk::offsets::dwEntityList
            + ((crosshair_id - 1) * 0x10)));

        if (!entity.get_entity()
            || !entity.is_enemy()
            || !entity.is_alive())
        {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── оружие ────────────────────────────────────────────────────────
        const auto weapon = g_local.get_weapon();
        if (!weapon.get_weapon_address()) {
            timer::sleep(1);
            continue;
        }

        if (g_memory->read<bool>(weapon.get_weapon_address() + sdk::netvars::m_bInReload)
            || g_memory->read<std::int32_t>(weapon.get_weapon_address() + sdk::netvars::m_iClip1) == 0)
        {
            if (was_shooting) { g_client->force_attack(4); was_shooting = false; }
            timer::sleep(1);
            continue;
        }

        // ── стреляем ──────────────────────────────────────────────────────
        g_client->force_attack(5);
        was_shooting = true;
        timer::sleep(1);
    }
}
