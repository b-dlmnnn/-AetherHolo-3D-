#pragma once
#include <string>

void InitVoiceCommands();
std::string PollVoiceCommand(double& outLatencyMs);
void ShutdownVoiceCommands();
