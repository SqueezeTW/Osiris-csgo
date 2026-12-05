#include "MovementRecorder.h"
#include <CSGO/UserCmd.h>
#include "../InputUtil.h"
#include <fstream>
#include <ctime>
#include <map>

static bool isRecording = false;
static std::vector<MovementRecorder::RecordedFrame> currentRecording;

// Per-recording playback state (index into frames)
static std::map<size_t, size_t> playbackFrameIndex;
// Which recording is currently playing (-1 = none)
static size_t activeRecording = SIZE_MAX;
// Per-recording "was key down last tick" to detect edges
static std::map<size_t, bool> playbackWasDown;

static void mrLog(const char* msg) {
    std::ofstream f("C:\\Users\\Squeeze\\Desktop\\movement_recorder_log.txt", std::ios::app);
    if (f.is_open()) {
        time_t now = time(0);
        char buf[32];
        strftime(buf, sizeof(buf), "%H:%M:%S", localtime(&now));
        f << "[" << buf << "] " << msg << "\n";
        f.close();
    }
}

void MovementRecorder::updateInput(Config& config) noexcept
{
    // Edge-detect using isDown() + local state so we don't consume wasPressed
    // that setToPressedKey() relies on in the GUI bind dialog
    static bool recKeyWasDown = false;
    const bool recKeyDown = config.movementRecorderRecordKey.isDown();
    const bool recKeyPressed = recKeyDown && !recKeyWasDown;
    recKeyWasDown = recKeyDown;

    // Record key: toggle recording on/off
    if (recKeyPressed) {
        if (!isRecording) {
            isRecording = true;
            currentRecording.clear();
            mrLog("Recording STARTED");
        } else {
            isRecording = false;
            if (!currentRecording.empty()) {
                Config::MovementRecording newRec;
                newRec.name = "Recording_" + std::to_string(config.movementRecordings.size() + 1);

                for (const auto& frame : currentRecording) {
                    std::vector<int> serialized;
                    serialized.push_back(frame.buttons);
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.forwardmove));
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.sidemove));
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.viewangleX));
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.viewangleY));
                    newRec.frames.push_back(serialized);
                }

                config.movementRecordings.push_back(newRec);

                char buf[256];
                sprintf_s(buf, "Recording SAVED: %s (%zu frames = %.1f sec)",
                    newRec.name.c_str(), currentRecording.size(), currentRecording.size() / 128.0f);
                mrLog(buf);
            }
            currentRecording.clear();
        }
    }

    // Playback key edge-detect per recording
    for (size_t i = 0; i < config.movementRecordings.size(); ++i) {
        auto& rec = config.movementRecordings[i];

        const bool down = rec.playbackKey.isDown();
        const bool wasDown = playbackWasDown.count(i) ? playbackWasDown[i] : false;
        const bool pressed = down && !wasDown;
        playbackWasDown[i] = down;

        if (!pressed)
            continue;

        if (activeRecording == i) {
            // Stop this recording's playback
            activeRecording = SIZE_MAX;
            playbackFrameIndex.erase(i);
            mrLog("Playback STOPPED");
        } else if (activeRecording == SIZE_MAX) {
            // Start playback
            activeRecording = i;
            playbackFrameIndex[i] = 0;
            char buf[256];
            sprintf_s(buf, "Playback STARTED: %s (%zu frames)",
                rec.name.c_str(), rec.frames.size());
            mrLog(buf);
        }
    }
}

void MovementRecorder::run(Config& config, csgo::UserCmd* cmd) noexcept
{
    if (!cmd)
        return;

    // Record current tick
    if (isRecording) {
        RecordedFrame frame;
        frame.buttons     = cmd->buttons;
        frame.forwardmove = cmd->forwardmove;
        frame.sidemove    = cmd->sidemove;
        frame.viewangleX  = cmd->viewangles.x;
        frame.viewangleY  = cmd->viewangles.y;
        currentRecording.push_back(frame);

        if (currentRecording.size() % 128 == 0) {
            char buf[128];
            sprintf_s(buf, "Recording... %zu frames", currentRecording.size());
            mrLog(buf);
        }
    }

    // Playback: inject recorded frame into cmd
    if (activeRecording != SIZE_MAX && activeRecording < config.movementRecordings.size()) {
        auto& rec = config.movementRecordings[activeRecording];
        auto it = playbackFrameIndex.find(activeRecording);
        if (it == playbackFrameIndex.end())
            return;

        size_t& idx = it->second;

        if (idx >= rec.frames.size()) {
            idx = 0;  // loop
            mrLog("Playback LOOP");
        }

        const auto& s = rec.frames[idx];
        if (s.size() >= 5) {
            cmd->buttons      = s[0];
            cmd->forwardmove  = *reinterpret_cast<const float*>(&s[1]);
            cmd->sidemove     = *reinterpret_cast<const float*>(&s[2]);
            cmd->viewangles.x = *reinterpret_cast<const float*>(&s[3]);
            cmd->viewangles.y = *reinterpret_cast<const float*>(&s[4]);
        }
        ++idx;
    }
}
