#import <Foundation/Foundation.h>
#import <Speech/Speech.h>
#import <AVFoundation/AVFoundation.h>
#include "voice_cmd.h"
#include <chrono>
#include <mutex>

static SFSpeechRecognizer* gSpeechRec = nil;
static SFSpeechAudioBufferRecognitionRequest* gReq = nil;
static SFSpeechRecognitionTask* gTask = nil;
static AVAudioEngine* gAudioEngine = nil;
static std::mutex gCmdMutex;
static std::string gPendingCmd;
static std::chrono::steady_clock::time_point gTriggerTime;
static size_t gLastProcessedLen = 0;
static bool gIsRunning = false;

void StartRecognitionTask();

void RestartRecognitionTask() {
    if (!gIsRunning) return;
    if (gTask) { [gTask cancel]; gTask = nil; }
    if (gReq) { [gReq endAudio]; gReq = nil; }
    gLastProcessedLen = 0;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (gIsRunning) StartRecognitionTask();
    });
}

bool ContainsAny(const std::string& text, const std::vector<std::string>& keys) {
    for (const auto& k : keys) {
        if (text.find(k) != std::string::npos) return true;
    }
    return false;
}

void StartRecognitionTask() {
    if (!gSpeechRec || !gSpeechRec.isAvailable) return;
    gReq = [[SFSpeechAudioBufferRecognitionRequest alloc] init];
    gReq.shouldReportPartialResults = YES;
    gReq.taskHint = SFSpeechRecognitionTaskHintConfirmation;
    gReq.contextualStrings = @[@"heart", @"brain", @"reset", @"hud"];
    if (@available(macOS 10.15, *)) {
        if (gSpeechRec.supportsOnDeviceRecognition) {
            gReq.requiresOnDeviceRecognition = YES;
        }
    }

    gTask = [gSpeechRec recognitionTaskWithRequest:gReq resultHandler:^(SFSpeechRecognitionResult *result, NSError *error) {
        if (result) {
            NSString* text = [[result.bestTranscription formattedString] lowercaseString];
            std::string str = [text UTF8String];
            if (str.length() < gLastProcessedLen) gLastProcessedLen = 0;

            if (str.length() > gLastProcessedLen) {
                std::string recent = str.substr(gLastProcessedLen);
                std::string matched = "";

                if (ContainsAny(recent, {"brain", "rain", "train", "bryan", "bring", "pain"})) {
                    matched = "Show brain";
                } else if (ContainsAny(recent, {"heart", "hard", "art", "hurt"})) {
                    matched = "Show heart";
                } else if (ContainsAny(recent, {"reset", "zero", "back"})) {
                    matched = "Reset view";
                } else if (ContainsAny(recent, {"hud", "hide", "clean"})) {
                    matched = "Toggle HUD";
                }

                if (!matched.empty()) {
                    std::lock_guard<std::mutex> lock(gCmdMutex);
                    gPendingCmd = matched;
                    gTriggerTime = std::chrono::steady_clock::now();
                    gLastProcessedLen = str.length();
                }
            }
            if (result.isFinal) {
                RestartRecognitionTask();
            }
        } else if (error != nil) {
            RestartRecognitionTask();
        }
    }];
}

void StartSpeechEngine() {
    gAudioEngine = [[AVAudioEngine alloc] init];
    gSpeechRec = [[SFSpeechRecognizer alloc] initWithLocale:[NSLocale localeWithLocaleIdentifier:@"en-US"]];
    if (!gSpeechRec || !gSpeechRec.isAvailable) return;

    AVAudioInputNode* inputNode = [gAudioEngine inputNode];
    AVAudioFormat* format = [inputNode outputFormatForBus:0];
    [inputNode removeTapOnBus:0];
    [inputNode installTapOnBus:0 bufferSize:256 format:format block:^(AVAudioPCMBuffer *buffer, AVAudioTime *when) {
        if (gReq) [gReq appendAudioPCMBuffer:buffer];
    }];

    [gAudioEngine prepare];
    NSError* err = nil;
    if (![gAudioEngine startAndReturnError:&err]) return;

    gIsRunning = true;
    StartRecognitionTask();
}

void InitVoiceCommands() {
    @autoreleasepool {
        [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus status) {
            if (status == SFSpeechRecognizerAuthorizationStatusAuthorized) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    StartSpeechEngine();
                });
            }
        }];
    }
}

std::string PollVoiceCommand(double& outLatencyMs) {
    std::lock_guard<std::mutex> lock(gCmdMutex);
    if (gPendingCmd.empty()) return "";
    auto now = std::chrono::steady_clock::now();
    outLatencyMs = std::chrono::duration<double, std::milli>(now - gTriggerTime).count();
    std::string res = gPendingCmd;
    gPendingCmd.clear();
    return res;
}

void ShutdownVoiceCommands() {
    @autoreleasepool {
        gIsRunning = false;
        if (gTask) { [gTask cancel]; gTask = nil; }
        if (gReq) { [gReq endAudio]; gReq = nil; }
        if (gAudioEngine) { [gAudioEngine stop]; [[gAudioEngine inputNode] removeTapOnBus:0]; gAudioEngine = nil; }
    }
}
