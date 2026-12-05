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
        short mousedx;
        short mousedy;
    };

    void updateInput(Config& config) noexcept;
    void run(Config& config, csgo::UserCmd* cmd) noexcept;
}
