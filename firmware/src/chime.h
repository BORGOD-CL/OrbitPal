#pragma once
#include "sound_policy.h"
// Must run on the main loop, only when capture is idle.
bool playChime(bool audible,Cue cue=Cue::Done);
bool previewCue(Cue cue);
