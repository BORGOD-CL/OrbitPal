#pragma once
#include "settings_store.h"
#include <cmath>

enum class Cue : uint8_t { Done=0, Review=1, Failure=2, Recorded=3 };

inline bool soundAllowed(const Settings& s,Cue cue,int hour,bool screenOff,bool busy){
    return !screenOff && !busy && s.volume>0 && s.volume<=2 &&
        (s.alerts & (1u<<unsigned(cue))) && (!s.quietNight || (hour>=8 && hour<22));
}
// 16 kHz mono; durations and gaps are multiples of 128 samples.
// Same ES8311 gain for both audible levels. Soft matches v0.14.0 Standard.
constexpr int cuePeak(int level){return level==1?2400:level==2?3120:0;}
struct Motif {
    int hz[3];
    int length, gap, count;
    int samples() const {return length*count+gap*(count-1);}
    int16_t sample(int t,int level=2) const {
        if(t<0 || t>=samples())return 0;
        const int i=t/(length+gap),j=t%(length+gap);
        if(j>=length)return 0;
        const float gain=fminf(1.f,fminf(j/140.f,(length-1-j)/300.f));
        return int16_t(cuePeak(level)*gain*sinf(6.2831853f*j*hz[i]/16000));
    }
};
inline Motif motif(Cue cue){
    switch(cue){
    case Cue::Review:return {{880,880,0},1920,3584,2};
    case Cue::Failure:return {{880,659,494},1792,1792,3};
    case Cue::Recorded:return {{1047,0,0},2560,0,1};
    default:return {{659,988,0},2048,2048,2};
    }
}
