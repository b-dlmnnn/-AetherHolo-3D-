#include "aether_sdk.h"
#include <cstring>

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
public:
    bool Initialize() override { return true; }
    TrackingFrame ProcessFrame(const cv::Mat&) override { return TrackingFrame{}; }
    VoiceEvent PollVoice() override { return VoiceEvent{}; }
    const char* BackendName() const override { return "CrossPlatform-ONNX-OpenCV"; }
    void Shutdown() override {}
};

std::unique_ptr<ISensorProvider> CreateSensorProvider() {
    return std::make_unique<CrossPlatformSensorProvider>();
}

} // namespace aether

#endif
