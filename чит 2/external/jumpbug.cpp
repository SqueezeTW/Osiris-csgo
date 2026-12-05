#include "pch.hpp"
#include "jumpbug.hpp"
#include "tas.hpp"

// ─── механика Jump Bug в Source Engine ───────────────────────────────────────
//
// Правильная последовательность:
//
//   ФАЗА ПОЛЁТА (fall_speed < CRITICAL_VELOCITY):
//     Персонаж должен лететь В ПРИСЕДЕ — форсируем +duck.
//     Хитбокс "поджат" вверх, земля ещё далеко.
//
//   КРИТИЧЕСКАЯ ЗОНА (fall_speed >= CRITICAL_VELOCITY):
//     Скорость разогналась — значит мы уже близко к земле.
//     Спам-комбинация на каждой итерации:
//       1. force_duck(4)  — отпускаем присед: хитбокс МГНОВЕННО расширяется вниз
//       2. force_jump(4)  — убеждаемся что jump не зажат
//       [пауза 1 мс]
//       3. force_jump(5)  — нажимаем +jump
//       [пауза 1 мс]
//       4. force_jump(4)  — снимаем jump
//       5. force_duck(5)  — снова садимся: готовим следующую итерацию
//
//     Один из N спам-циклов попадёт в нужный тик — движок зафиксирует
//     касание земли хитбоксом стоя и выполнит прыжок вместо fall damage.
//
//   FATAL_VELOCITY убран — JB работает при любой скорости падения
//   (Source Engine cap ~3500 у/с, JB отменяет урон полностью).
//
// ─────────────────────────────────────────────────────────────────────────────

// Порог входа в критическую зону (у/с).
// При скорости ниже — персонаж ещё в воздухе, форсируем +duck.
// При скорости выше — начинаем спам-комбинацию.
static constexpr float CRITICAL_VELOCITY = 400.f;

// Задержка между шагами внутри комбинации (мс).
static constexpr int COMBO_DELAY_MS = 1;

void c_jumpbug::run()
{
    while (var::b_is_running)
    {
        // ── фича выключена ────────────────────────────────────────────────
        if (!config.misc.b_enable_jumpbug) {
            timer::sleep(1);
            continue;
        }

        // При воспроизведении TAS — не вмешиваемся
        if (g_tas->state.load() == tas_state_t::playing) {
            timer::sleep(1);
            continue;
        }

        // ── клавиша не зажата ─────────────────────────────────────────────
        if (!var::binds::hold_jumpbug_key.get()) {
            // Если отпустили клавишу — снимаем форсированный duck
            if (in_flight_duck) {
                g_client->force_duck(4);
                in_flight_duck = false;
            }
            timer::sleep(1);
            continue;
        }

        // ── окно не активно ───────────────────────────────────────────────
        if (!(var::cs::h_wnd == GetForegroundWindow())) {
            timer::sleep(1);
            continue;
        }

        // ── не в игре ─────────────────────────────────────────────────────
        if (g_client->in_menu() || !g_engine->in_game()) {
            timer::sleep(1);
            continue;
        }

        const auto flags     = g_local.get_flags();
        const bool on_ground = (flags & sdk::structs::e_flags::FL_ONGROUND) != 0;
        const auto vel       = g_local.get_velocity();

        // ── приземлились — сбрасываем всё состояние ──────────────────────
        if (on_ground) {
            if (in_flight_duck) {
                g_client->force_duck(4);
                in_flight_duck = false;
            }
            in_critical_zone = false;
            timer::sleep(1);
            continue;
        }

        // ── поднимаемся или в апогее — не наш момент ─────────────────────
        if (vel.z >= 0.f) {
            in_flight_duck   = false;
            in_critical_zone = false;
            timer::sleep(1);
            continue;
        }

        // Падаем вниз: vel.z < 0
        const float fall_speed = -vel.z; // положительное, у/с

        // ── ФАЗА ПОЛЁТА: форсируем +duck пока далеко от земли ────────────
        if (fall_speed < CRITICAL_VELOCITY) {
            in_critical_zone = false;

            // Принудительно садим персонажа — хитбокс поджат
            g_client->force_duck(5); // +duck
            in_flight_duck = true;

            timer::sleep(1);
            continue;
        }

        // ── КРИТИЧЕСКАЯ ЗОНА: скорость >= 400 у/с — спам-комбинация ──────
        in_critical_zone = true;

        // Шаг 1: -duck → хитбокс МГНОВЕННО расширяется вниз
        //        -jump → убеждаемся что не зажат
        g_client->force_duck(4); // -duck
        g_client->force_jump(4); // -jump
        in_flight_duck = false;

        timer::sleep(COMBO_DELAY_MS);

        // Шаг 2: +jump → если этот тик frame-perfect, движок выполнит
        //        прыжок вместо начисления fall damage
        g_client->force_jump(5); // +jump

        timer::sleep(COMBO_DELAY_MS);

        // Шаг 3: снимаем jump, снова садимся для следующей итерации
        g_client->force_jump(4); // -jump
        g_client->force_duck(5); // +duck (снова поджимаем хитбокс)
        in_flight_duck = true;

        // Без sleep — максимальная частота спама
    }
}
