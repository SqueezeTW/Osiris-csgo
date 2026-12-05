#pragma once

#include "engine.hpp"
#include "client.hpp"

class c_jumpbug
{
private:
    // Состояние автомата
    bool in_critical_zone = false; // спам-комбинация активна
    bool in_flight_duck   = false; // форсируем +duck в фазе полёта

public:
    c_jumpbug() = default;
    ~c_jumpbug() = default;

    void run();
};

inline auto g_jumpbug = std::make_unique<c_jumpbug>();
