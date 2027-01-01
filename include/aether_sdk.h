#pragma once
#include <array>
#include <memory>
#include <string>
#include <opencv2/core.hpp>

namespace aether {

struct TrackingFrame {
    bool faceOk = false;
    float headX = 0.0f;
    float headY = 0.0f;
    float headZ = 0.65f;
    int handCount = 0;
    float hand1[21][3]{};
    float hand2[21][3]{};
};

struct VoiceEvent {
    bool triggered = false;
    std::string command;
    double latencyMs = 0.0;
};

class ISensorProvider {
public:
    virtual ~ISensorProvider() = default;
    virtual bool Initialize() = 0;
    virtual TrackingFrame ProcessFrame(const cv::Mat& bgrFrame) = 0;
    virtual VoiceEvent PollVoice() = 0;
    virtual const char* BackendName() const = 0;
    virtual void Shutdown() = 0;
};

std::unique_ptr<ISensorProvider> CreateSensorProvider();

} // namespace aether
