#pragma once
#include "settings_store.h"
#include <cmath>

enum class Cue : uint8_t { Done=0, Review=1, Failure=2, Recorded=3 };

inline bool soundAllowed(const Settings& s,Cue cue,int hour,bool screenOff,bool busy){
    return !screenOff && !busy && s.volume>0 && s.volume<=2 &&
        (s.alerts & (1u<<unsigned(cue))) && (!s.quietNight || (hour>=8 && hour<22));
}
// 16 kHz mono; durations and gaps are multiples of 128 samples.
struct Motif {
    int hz[3];
    int length, gap, count;
    int samples() const {return length*count+gap*(count-1);}
    int16_t sample(int t) const {
        if(t<0 || t>=samples())return 0;
        const int i=t/(length+gap),j=t%(length+gap);
        if(j>=length)return 0;
        const float gain=fminf(1.f,fminf(j/140.f,(length-1-j)/300.f));
        return int16_t(2400*gain*sinf(6.2831853f*j*hz[i]/16000));
    }
};
inline Motif motif(Cue cue){
    switch(cue){
    case Cue::Review:return {{784,784,0},1024,1920,2};
    case Cue::Failure:return {{660,523,392},1152,384,3};
    case Cue::Recorded:return {{988,0,0},768,0,1};
    default:return {{660,880,0},1280,0,2};
    }
}
