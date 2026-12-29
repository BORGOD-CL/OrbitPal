#pragma once
void voiceInit();
void voiceHost(const char* action);
void voiceStart();
void voiceTick(bool held, bool cancel);
bool voiceBusy();
bool voiceRecording();
