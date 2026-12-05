#include "pch.hpp"
#include "tas.hpp"

// ─── сериализация фрейма (бинарный формат) ────────────────────────────────────
// Магия для проверки целостности файла
static constexpr uint32_t TAS_MAGIC   = 0x54415321; // "TAS!"
static constexpr uint32_t TAS_VERSION = 1;

bool tas_recording_t::save(const fs::path& dir) const
{
    if (frames.empty()) return false;

    // Создаём папку если не существует
    std::error_code ec;
    fs::create_directories(dir, ec);

    const fs::path file = dir / (name + ".tas");
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) return false;

    // Заголовок
    uint32_t magic   = TAS_MAGIC;
    uint32_t version = TAS_VERSION;
    uint32_t count   = static_cast<uint32_t>(frames.size());
    f.write(reinterpret_cast<const char*>(&magic),   sizeof(magic));
    f.write(reinterpret_cast<const char*>(&version), sizeof(version));
    f.write(reinterpret_cast<const char*>(&count),   sizeof(count));

    // Фреймы
    f.write(reinterpret_cast<const char*>(frames.data()),
            static_cast<std::streamsize>(frames.size() * sizeof(tas_frame_t)));

    return f.good();
}

bool tas_recording_t::load(const fs::path& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;

    uint32_t magic = 0, version = 0, count = 0;
    f.read(reinterpret_cast<char*>(&magic),   sizeof(magic));
    f.read(reinterpret_cast<char*>(&version), sizeof(version));
    f.read(reinterpret_cast<char*>(&count),   sizeof(count));

    if (magic != TAS_MAGIC || version != TAS_VERSION || count == 0)
        return false;

    frames.resize(count);
    f.read(reinterpret_cast<char*>(frames.data()),
           static_cast<std::streamsize>(count * sizeof(tas_frame_t)));

    name = path.stem().string();
    return f.good();
}

// ─── загрузка всех .tas файлов из папки ──────────────────────────────────────
void c_tas::load_all()
{
    recordings.clear();

    std::error_code ec;
    if (!fs::exists(save_dir, ec)) return;

    for (const auto& entry : fs::directory_iterator(save_dir, ec))
    {
        if (entry.path().extension() != ".tas") continue;

        tas_recording_t rec;
        if (rec.load(entry.path()))
            recordings.push_back(std::move(rec));
    }
}

// ─── захват одного фрейма ─────────────────────────────────────────────────────
void c_tas::capture_frame()
{
    tas_frame_t fr;

    // Взгляд
    const auto ang = g_engine->get_view_angles();
    fr.pitch = ang.x;
    fr.yaw   = ang.y;

    // Позиция и скорость
    const auto org = g_local.origin();
    const auto vel = g_local.get_velocity();
    fr.origin_x = org.x; fr.origin_y = org.y; fr.origin_z = org.z;
    fr.vel_x    = vel.x; fr.vel_y    = vel.y; fr.vel_z    = vel.z;

    // Опрашиваем force_jump несколько раз за тик и берём максимум.
    // Bhop выставляет +jump(5) и тут же снимает -jump(4) в том же тике.
    // Если хоть раз было 5 — значит прыжок был, записываем 5.
    int peak_jump = 4;
    int peak_duck = 4;
    for (int sample = 0; sample < 8; ++sample)
    {
        if (g_client->get_force_jump() == 5) peak_jump = 5;
        if (g_client->get_force_duck() == 5) peak_duck = 5;
        Sleep(1);
    }

    fr.force_jump  = peak_jump;
    fr.force_duck  = peak_duck;
    fr.force_fwd   = g_client->get_force_forward();
    fr.force_back  = g_client->get_force_backward();
    fr.force_left  = g_client->get_force_left();
    fr.force_right = g_client->get_force_right();
    fr.force_atk   = g_client->get_force_attack();

    active_rec.frames.push_back(fr);
}

// ─── применение фрейма при воспроизведении ────────────────────────────────────
void c_tas::apply_frame(const tas_frame_t& f)
{
    // Взгляд
    g_engine->set_view_angles({ f.pitch, f.yaw, 0.f });

    // Кнопки
    g_client->force_jump (f.force_jump);
    g_client->force_duck (f.force_duck);
    g_client->force_forward (f.force_fwd);
    g_client->force_backward(f.force_back);
    g_client->force_left (f.force_left);
    g_client->force_right(f.force_right);
    g_client->force_attack(f.force_atk);
}

// ─── публичные управляющие функции ───────────────────────────────────────────
void c_tas::start_record(const std::string& name)
{
    if (state != tas_state_t::idle) return;
    active_rec       = {};
    active_rec.name  = name.empty() ? "recording" : name;
    state            = tas_state_t::recording;
}

void c_tas::stop_record()
{
    if (state != tas_state_t::recording) return;
    state = tas_state_t::idle;
    // Сохраняем и добавляем в список
    if (active_rec.save(save_dir))
        recordings.push_back(active_rec);
    active_rec = {};
}

void c_tas::play(int index)
{
    if (index < 0 || index >= static_cast<int>(recordings.size())) return;
    if (state != tas_state_t::idle) return;
    play_index  = index;
    play_frame  = 0;
    state       = tas_state_t::playing;
}

void c_tas::stop_play()
{
    state      = tas_state_t::idle;
    play_frame = 0;
    play_index = -1;
}

// ─── проверка бинда каждой записи ────────────────────────────────────────────
void c_tas::tick_binds()
{
    if (state != tas_state_t::idle) return;

    for (int i = 0; i < static_cast<int>(recordings.size()); ++i)
    {
        if (recordings[i].bind.is_pressed())
        {
            play(i);
            return;
        }
    }
}

// ─── главный поток TAS ───────────────────────────────────────────────────────
void c_tas::run()
{
    load_all();

    while (var::b_is_running)
    {
        if (!g_engine->in_game()) {
            timer::sleep(50);
            continue;
        }

        if (!(var::cs::h_wnd == GetForegroundWindow())) {
            timer::sleep(10);
            continue;
        }

        const auto cur_state = state.load();

        // ── ВОСПРОИЗВЕДЕНИЕ ───────────────────────────────────────────────
        // Спамим apply_frame в плотном цикле пока iTickCount не сменится.
        // Это гарантирует что force-флаги окажутся в памяти ДО того как
        // движок прочитает их в своём тике — минимальный рассинхрон.
        if (cur_state == tas_state_t::playing)
        {
            if (play_index < 0
                || play_index >= static_cast<int>(recordings.size())
                || play_frame >= recordings[play_index].frames.size())
            {
                stop_play();
                continue;
            }

            const auto& frame = recordings[play_index].frames[play_frame];

            // Спамим текущий фрейм пока тик не сменится
            const int tick_before = g_engine->get_globalvars().iTickCount;
            while (var::b_is_running)
            {
                apply_frame(frame);

                const int tick_now = g_engine->get_globalvars().iTickCount;
                if (tick_now != tick_before)
                {
                    last_tick = tick_now;
                    break;
                }
                // Без sleep — максимальная частота записи в память
            }

            ++play_frame;
            continue;
        }

        // ── ЗАПИСЬ / IDLE — тик-синхронизация ────────────────────────────
        const auto gv = g_engine->get_globalvars();
        if (gv.iTickCount == last_tick) {
            timer::sleep(gv.flIntervalPerTick * 0.5f);
            continue;
        }
        last_tick = gv.iTickCount;

        if (cur_state == tas_state_t::recording)
        {
            capture_frame();
        }
        else
        {
            tick_binds();
        }
    }
}
