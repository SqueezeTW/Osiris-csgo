#pragma once

#include <vector>
#include "../Config.h"
#include <CSGO/UserCmd.h>

namespace csgo { struct UserCmd; }

namespace MovementRecorder
{
    struct RecordedFrame {
        int buttons;
        float forwardmove;
        float sidemove;
        float viewangleX;  // pitch
        float viewangleY;  // yaw
    };

    void updateInput(Config& config) noexcept;
    void run(Config& config, csgo::UserCmd* cmd) noexcept;
}
