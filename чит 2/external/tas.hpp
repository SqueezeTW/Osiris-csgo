#pragma once

#include "engine.hpp"
#include "client.hpp"
#include <fstream>
#include <filesystem>
#include <atomic>

namespace fs = std::filesystem;

// ─── один фрейм записи ───────────────────────────────────────────────────────
struct tas_frame_t
{
    // Взгляд
    float pitch = 0.f;
    float yaw   = 0.f;

    // Кнопки (Source: 5 = +pressed, 4 = -released)
    int force_jump  = 4;
    int force_duck  = 4;
    int force_fwd   = 4;
    int force_back  = 4;
    int force_left  = 4;
    int force_right = 4;
    int force_atk   = 4;

    // Позиция — для информации / дебага
    float origin_x = 0.f;
    float origin_y = 0.f;
    float origin_z = 0.f;

    // Скорость
    float vel_x = 0.f;
    float vel_y = 0.f;
    float vel_z = 0.f;
};

// ─── бинд с поддержкой модификаторов ─────────────────────────────────────────
struct tas_bind_t
{
    int  key      = 0;   // основная клавиша (VK_*)
    bool ctrl     = false;
    bool shift    = false;
    bool alt      = false;

    bool is_pressed() const
    {
        if (!key) return false;
        if (ctrl  && !(GetAsyncKeyState(VK_CONTROL) & 0x8000)) return false;
        if (shift && !(GetAsyncKeyState(VK_SHIFT)   & 0x8000)) return false;
        if (alt   && !(GetAsyncKeyState(VK_MENU)    & 0x8000)) return false;
        return (GetAsyncKeyState(key) & 0x8000) != 0;
    }

    std::string to_string() const
    {
        if (!key) return "none";
        std::string s;
        if (ctrl)  s += "Ctrl+";
        if (shift) s += "Shift+";
        if (alt)   s += "Alt+";
        char buf[32];
        if (key >= 0x41 && key <= 0x5A)
            snprintf(buf, sizeof(buf), "%c", key);
        else
            snprintf(buf, sizeof(buf), "0x%02X", key);
        return s + buf;
    }
};

// ─── запись (один сохранённый TAS-ран) ───────────────────────────────────────
struct tas_recording_t
{
    std::string              name;
    tas_bind_t               bind;
    std::vector<tas_frame_t> frames;

    bool save(const fs::path& dir) const;
    bool load(const fs::path& path);
};

// ─── состояние TAS-системы ───────────────────────────────────────────────────
enum class tas_state_t { idle, recording, playing };

class c_tas
{
public:
    // Папка сохранений
    static inline fs::path save_dir{ L"C:\\Users\\Squeeze\\Desktop\\\u0440\u0435\u044c\u0434" };

    // Список загруженных записей
    std::vector<tas_recording_t> recordings;

    // Текущее состояние
    std::atomic<tas_state_t> state{ tas_state_t::idle };

    // Запись в процессе
    tas_recording_t          active_rec;

    // Воспроизведение
    std::size_t              play_frame  = 0;
    int                      play_index  = -1; // индекс в recordings

    // UI: биндинг
    int  binding_row   = -1;  // строка у которой сейчас слушаем клавишу
    bool waiting_key   = false;
    bool waiting_ctrl  = false;
    bool waiting_shift = false;
    bool waiting_alt   = false;

    void run();          // поток
    void start_record(const std::string& name);
    void stop_record();
    void play(int index);
    void stop_play();
    void load_all();

private:
    int  last_tick = -1;

    void capture_frame();
    void apply_frame(const tas_frame_t& f);
    void tick_binds(); // проверяем бинды всех записей
};

inline auto g_tas = std::make_unique<c_tas>();
