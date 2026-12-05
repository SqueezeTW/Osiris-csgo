#include "ClientModeHooks.h"
#include "../GlobalContext.h"
#include "../Hacks/Aimbot.h"
#include "../Hacks/Backtrack.h"
#include "../Hacks/EnginePrediction.h"
#include "../Hacks/Misc.h"
#include "../Hacks/Triggerbot.h"
#include "../Hacks/MovementRecorder.h"
#include <Interfaces/EngineInterfaces.h>
#include <CSGO/LocalPlayer.h>
#include <CSGO/UserCmd.h>
#include <CSGO/ViewSetup.h>
#include <CSGO/ClientMode.h>
#include <Interfaces/ClientInterfaces.h>
#include <RetSpoof/RetSpoofGadgets.h>

bool FASTCALL_CONV ClientModeHooks::createMove(FASTCALL_THIS(csgo::ClientMode* thisptr), float inputSampleTime, csgo::UserCmd* cmd) noexcept
{
    if (!g_GlobalContext || !g_GlobalContext->hooks.has_value())
        return true;

    decltype(auto) invoker = g_GlobalContext->hooks->clientModeHooks.getOriginalCreateMove();
    const bool result = invoker(thisptr, inputSampleTime, cmd);

    if (!cmd || !cmd->commandNumber)
        return result;

    if (!g_GlobalContext->features.has_value() || !g_GlobalContext->config.has_value())
        return result;

    auto& features = *g_GlobalContext->features;
    auto& config = *g_GlobalContext->config;

    static auto previousViewAngles{ cmd->viewangles };
    const auto currentViewAngles{ cmd->viewangles };

    g_GlobalContext->memory->globalVars->serverTime(cmd);

    // Опрос биндов (toggle) - один раз за тик, до применения фич
    features.misc.updateInput();

    features.misc.nadePredict();
    features.misc.antiAfkKick(cmd);
    features.misc.fastStop(cmd);
    features.misc.prepareRevolver(cmd);
    features.misc.runReportbot();
    features.misc.bunnyHop(cmd);
    features.misc.autoStrafe(cmd);
    features.misc.removeCrouchCooldown(cmd);
    features.misc.autoPistol(cmd);
    features.misc.autoReload(cmd);
    features.misc.updateClanTag();
    features.misc.fakeBan();
    features.misc.stealNames();
    features.misc.revealRanks(cmd);
    features.misc.quickReload(cmd);
    features.misc.fixTabletSignal();
    features.misc.slowwalk(cmd);

    EnginePrediction::run(ClientInterfaces{ retSpoofGadgets->client, *g_GlobalContext->clientInterfaces }, *g_GlobalContext->memory, cmd);

    features.aimbot.updateInput(config);

    features.aimbot.run(features.misc, g_GlobalContext->getEngineInterfaces(), ClientInterfaces{ retSpoofGadgets->client, *g_GlobalContext->clientInterfaces }, g_GlobalContext->getOtherInterfaces(), config, *g_GlobalContext->memory, cmd);
    Triggerbot::updateInput(config);
    Triggerbot::run(g_GlobalContext->getEngineInterfaces().engineTrace(), g_GlobalContext->getOtherInterfaces(), *g_GlobalContext->memory, config, cmd);
    MovementRecorder::updateInput(config);
    features.backtrack.run(ClientInterfaces{ retSpoofGadgets->client, *g_GlobalContext->clientInterfaces }, g_GlobalContext->getEngineInterfaces(), g_GlobalContext->getOtherInterfaces(), *g_GlobalContext->memory, cmd);
    features.misc.edgejump(cmd);
    features.misc.moonwalk(cmd);
    features.misc.fastPlant(cmd);

    auto viewAnglesDelta{ cmd->viewangles - previousViewAngles };
    viewAnglesDelta.normalize();
    viewAnglesDelta.x = std::clamp(viewAnglesDelta.x, -features.misc.maxAngleDelta(), features.misc.maxAngleDelta());
    viewAnglesDelta.y = std::clamp(viewAnglesDelta.y, -features.misc.maxAngleDelta(), features.misc.maxAngleDelta());

    cmd->viewangles = previousViewAngles + viewAnglesDelta;
    cmd->viewangles.normalize();
    features.misc.fixMovement(cmd, currentViewAngles.y);

    cmd->viewangles.x = std::clamp(cmd->viewangles.x, -89.0f, 89.0f);
    cmd->viewangles.y = std::clamp(cmd->viewangles.y, -180.0f, 180.0f);
    cmd->viewangles.z = 0.0f;
    cmd->forwardmove = std::clamp(cmd->forwardmove, -450.0f, 450.0f);
    cmd->sidemove = std::clamp(cmd->sidemove, -450.0f, 450.0f);

    // Run movement recorder AFTER angle processing so playback angles
    // bypass the delta-clamp and go directly into the final cmd.
    // Recording also captures the final processed angles here.
    MovementRecorder::run(config, cmd);

    previousViewAngles = cmd->viewangles;

    cmd->viewanglesBackup = cmd->viewangles;
    cmd->buttonsBackup = cmd->buttons;

    return false;
}

