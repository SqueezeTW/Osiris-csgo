#include "pch.hpp"
#include "radar.hpp"
#include <random>

void c_radar::run()
{
    // ── Anti-detection: randomized timing ─────────────────────────────────
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> delay_dist(800, 1500);      // 0.8-1.5s между циклами
    std::uniform_int_distribution<> player_delay(1, 5);         // 1-5ms между игроками
    std::uniform_int_distribution<> skip_chance(1, 100);        // вероятность пропустить цикл

    while (var::b_is_running)
    {
        // ── фича выключена ────────────────────────────────────────────────
        if (!config.misc.b_radar_enable) {
            timer::sleep(500);
            continue;
        }

        // ── в меню или не в игре ──────────────────────────────────────────
        if (g_client->in_menu() || !g_engine->in_game()) {
            timer::sleep(500);
            continue;
        }

        // ── anti-detection: иногда пропускаем цикл ────────────────────────
        if (skip_chance(gen) <= 15) {  // 15% шанс пропустить
            timer::sleep(delay_dist(gen));
            continue;
        }

        // ── обрабатываем всех игроков ─────────────────────────────────────
        for (int i = 1; i <= 64; ++i)
        {
            const c_entity entity(g_memory->read<std::uintptr_t>(
                sdk::base->get_client_image().base
                + sdk::offsets::dwEntityList
                + ((i - 1) * 0x10)));

            if (!entity.get_entity())
                continue;

            if (entity.is_localplayer())
                continue;

            if (!entity.is_alive())
                continue;

            // ── читаем текущее значение сначала ───────────────────────────
            const auto current_spotted = g_memory->read<bool>(
                entity.get_entity() + sdk::netvars::m_bSpotted);

            // ── пишем только если нужно (меньше suspicious writes) ────────
            if (!current_spotted) {
                g_memory->write<bool>(entity.get_entity() + sdk::netvars::m_bSpotted, true);
            }

            // ── anti-detection: небольшая задержка между игроками ─────────
            if (i % 5 == 0) {  // каждые 5 игроков
                timer::sleep(player_delay(gen));
            }
        }

        // ── anti-detection: рандомная задержка между циклами ──────────────
        timer::sleep(delay_dist(gen));
    }
}
