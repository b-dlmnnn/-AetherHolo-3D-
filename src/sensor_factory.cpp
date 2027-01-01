#include "aether_sdk.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
#include <opencv2/imgproc.hpp>

#if defined(__APPLE__)
#include "voice_cmd.h"

struct VisionOutput {
    bool faceOk;
    float headX, headY, headZ;
    int handCount;
    float hand1[21][3];
    float hand2[21][3];
};

extern "C" void ProcessFrameAppleVision(const cv::Mat& bgrFrame, VisionOutput* out);

namespace aether {

class AppleNativeSensorProvider : public ISensorProvider {
public:
    bool Initialize() override {
        InitVoiceCommands();
        return true;
    }

    TrackingFrame ProcessFrame(const cv::Mat& bgrFrame) override {
        VisionOutput raw{};
        ProcessFrameAppleVision(bgrFrame, &raw);

        TrackingFrame frame;
        frame.faceOk = raw.faceOk;
        frame.headX = raw.headX;
        frame.headY = raw.headY;
        frame.headZ = raw.headZ;
        frame.handCount = raw.handCount;
        std::memcpy(frame.hand1, raw.hand1, sizeof(frame.hand1));
        std::memcpy(frame.hand2, raw.hand2, sizeof(frame.hand2));
        return frame;
    }

    VoiceEvent PollVoice() override {
        VoiceEvent ev;
        double latency = 0.0;
        std::string cmd = PollVoiceCommand(latency);
        if (!cmd.empty()) {
            ev.triggered = true;
            ev.command = std::move(cmd);
            ev.latencyMs = latency;
        }
        return ev;
    }

    const char* BackendName() const override {
        return "macOS-AppleVision-Speech";
    }

    void Shutdown() override {
        ShutdownVoiceCommands();
    }
};

std::unique_ptr<ISensorProvider> CreateSensorProvider() {
    return std::make_unique<AppleNativeSensorProvider>();
}

} // namespace aether

#else

namespace aether {

class CrossPlatformSensorProvider : public ISensorProvider {
private:
    std::atomic<bool> running_{false};
    std::thread voiceThread_;
    std::mutex voiceMutex_;
    std::string pendingCmd_;
    std::chrono::steady_clock::time_point triggerTime_;

    static std::string NormalizeCommand(const std::string& raw) {
        std::string lower = raw;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if (lower.find("brain") != std::string::npos) return "Show brain";
        if (lower.find("heart") != std::string::npos) return "Show heart";
        if (lower.find("reset") != std::string::npos) return "Reset view";
        if (lower.find("hud") != std::string::npos || lower.find("hide") != std::string::npos) return "Toggle HUD";
        return "";
    }

public:
    bool Initialize() override {
        running_ = true;
        voiceThread_ = std::thread([this]() {
            std::string line;
            while (running_ && std::getline(std::cin, line)) {
                std::string cmd = NormalizeCommand(line);
                if (!cmd.empty()) {
                    std::lock_guard<std::mutex> lock(voiceMutex_);
                    pendingCmd_ = std::move(cmd);
                    triggerTime_ = std::chrono::steady_clock::now();
                }
            }
        });
        voiceThread_.detach();
        return true;
    }

    TrackingFrame ProcessFrame(const cv::Mat& bgrFrame) override {
        TrackingFrame frame;
        if (bgrFrame.empty()) return frame;

        cv::Mat small, ycrcb, skinMask;
        cv::resize(bgrFrame, small, cv::Size(320, 240));
        cv::cvtColor(small, ycrcb, cv::COLOR_BGR2YCrCb);
        cv::inRange(ycrcb, cv::Scalar(40, 133, 77), cv::Scalar(240, 173, 127), skinMask);

        cv::erode(skinMask, skinMask, cv::Mat(), cv::Point(-1, -1), 1);
        cv::dilate(skinMask, skinMask, cv::Mat(), cv::Point(-1, -1), 2);

        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(skinMask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

        std::sort(contours.begin(), contours.end(), [](const auto& a, const auto& b) {
            return cv::contourArea(a) > cv::contourArea(b);
        });

        bool hasHead = false;
        int detectedHands = 0;

        for (const auto& c : contours) {
            double area = cv::contourArea(c);
            if (area < 900.0) continue;

            cv::Rect box = cv::boundingRect(c);
            float cx = (box.x + box.width * 0.5f) / static_cast<float>(small.cols);
            float cy = (box.y + box.height * 0.5f) / static_cast<float>(small.rows);
            float normX = (0.5f - cx) * 0.65f;
            float normY = (0.5f - cy) * 0.45f;

            if (!hasHead && area > 2800.0) {
                hasHead = true;
                frame.faceOk = true;
                frame.headX = normX;
                frame.headY = normY;
                float sizeRatio = std::clamp(static_cast<float>(box.width) / 110.0f, 0.5f, 1.8f);
                frame.headZ = std::clamp(0.65f / sizeRatio, 0.35f, 1.10f);
            } else if (detectedHands < 2) {
                float(*targetHand)[3] = (detectedHands == 0) ? frame.hand1 : frame.hand2;
                float spread = std::clamp(static_cast<float>(box.width) / 90.0f, 0.04f, 0.25f);

                for (int j = 0; j < 21; ++j) {
                    targetHand[j][0] = normX;
                    targetHand[j][1] = normY;
                    targetHand[j][2] = 0.0f;
                }
                targetHand[4][0] = normX - spread * 0.5f;
                targetHand[8][0] = normX + spread * 0.5f;
                detectedHands++;
            }
        }

        frame.handCount = detectedHands;
        return frame;
    }

    VoiceEvent PollVoice() override {
        std::lock_guard<std::mutex> lock(voiceMutex_);
        if (pendingCmd_.empty()) return VoiceEvent{};
        VoiceEvent ev;
        ev.triggered = true;
        ev.command = std::move(pendingCmd_);
        auto now = std::chrono::steady_clock::now();
        ev.latencyMs = std::chrono::duration<double, std::milli>(now - triggerTime_).count();
        pendingCmd_.clear();
        return ev;
    }

    const char* BackendName() const override {
        return "CrossPlatform-OpenCV-VoiceStream";
    }

    void Shutdown() override {
        running_ = false;
    }
};

std::unique_ptr<ISensorProvider> CreateSensorProvider() {
    return std::make_unique<CrossPlatformSensorProvider>();
}

} // namespace aether

#endif
