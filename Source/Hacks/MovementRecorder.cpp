#include "MovementRecorder.h"
#include <CSGO/UserCmd.h>
#include "../InputUtil.h"
#include <fstream>
#include <ctime>
#include <map>

static bool recordKeyPressed = false;
static bool isRecording = false;
static std::vector<MovementRecorder::RecordedFrame> currentRecording;
static std::map<size_t, size_t> playbackFrameIndex; // per recording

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
    recordKeyPressed = config.movementRecorderRecordKey.isDown();
}

void MovementRecorder::run(Config& config, csgo::UserCmd* cmd) noexcept
{
    // Handle recording toggle
    static bool wasRecordKeyPressed = false;
    if (recordKeyPressed && !wasRecordKeyPressed) {
        // Start/stop recording
        isRecording = !isRecording;
        if (isRecording) {
            currentRecording.clear();
            mrLog("Recording STARTED");
        } else {
            if (!currentRecording.empty()) {
                // Save recording
                Config::MovementRecording newRec;
                newRec.name = "Recording_" + std::to_string(config.movementRecordings.size() + 1);
                
                // Serialize frames
                for (const auto& frame : currentRecording) {
                    std::vector<int> serialized;
                    serialized.push_back(frame.buttons);
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.forwardmove));
                    serialized.push_back(*reinterpret_cast<const int*>(&frame.sidemove));
                    serialized.push_back(frame.mousedx);
                    serialized.push_back(frame.mousedy);
                    newRec.frames.push_back(serialized);
                }
                
                config.movementRecordings.push_back(newRec);
                mrLog(("Recording SAVED: " + newRec.name + " (" + std::to_string(currentRecording.size()) + " frames)").c_str());
            }
            currentRecording.clear();
        }
    }
    wasRecordKeyPressed = recordKeyPressed;

    // Record current frame
    if (isRecording) {
        RecordedFrame frame;
        frame.buttons = cmd->buttons;
        frame.forwardmove = cmd->forwardmove;
        frame.sidemove = cmd->sidemove;
        frame.mousedx = cmd->mousedx;
        frame.mousedy = cmd->mousedy;
        currentRecording.push_back(frame);
    }

    // Playback
    for (size_t i = 0; i < config.movementRecordings.size(); ++i) {
        auto& rec = config.movementRecordings[i];
        if (rec.playbackKey.isDown()) {
            if (playbackFrameIndex.find(i) == playbackFrameIndex.end()) {
                playbackFrameIndex[i] = 0;
                mrLog(("Playback STARTED: " + rec.name).c_str());
            }

            size_t& frameIndex = playbackFrameIndex[i];
            
            if (frameIndex < rec.frames.size()) {
                const auto& serialized = rec.frames[frameIndex];
                if (serialized.size() >= 5) {
                    cmd->buttons = serialized[0];
                    cmd->forwardmove = *reinterpret_cast<const float*>(&serialized[1]);
                    cmd->sidemove = *reinterpret_cast<const float*>(&serialized[2]);
                    cmd->mousedx = static_cast<short>(serialized[3]);
                    cmd->mousedy = static_cast<short>(serialized[4]);
                }
                frameIndex++;
            } else {
                frameIndex = 0; // Loop
            }

            return; // Only one playback at a time
        } else {
            playbackFrameIndex.erase(i); // Reset when key released
        }
    }
}
