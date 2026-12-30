#pragma once
#include <cmath>
#include <cstdint>

// Non-overlapping 40 ms windows at 16 kHz. Remove DC before logarithmic
// compression. This history contains display levels, never audio samples.
struct VoiceMeter {
    static constexpr int bars=33;
    uint8_t history[bars]{};
    unsigned next=0, n=0, clips=0;
    int32_t sum=0;
    int64_t squares=0;
    float envelope=0;
    bool ready=false;
    uint8_t outgoing=0;
    // Interpolate one window behind capture, using sample time to avoid drift.
    unsigned interpolated(unsigned i) const {
        unsigned from=i?at(i-1):outgoing;
        return (from*(640-n)+at(i)*n+320)/640;
    }
    void feed(int16_t x){
        sum+=x;squares+=int32_t(x)*int32_t(x);
        if(x>=32100 || x<=-32100)++clips;
        if(++n<640)return;
        const float mean=float(sum)/n;
        const float variance=float(squares)/n-mean*mean;
        const float db=variance>0?10.f*log10f(variance):-1.f;
        float level=(db-34.f)*1.95f;
        if(level<0)level=0;
        if(level>98)level=98;
        envelope+=(level-envelope)*(level>envelope?.82f:.35f);
        outgoing=history[next];
        history[next]=clips>=4?100:uint8_t(envelope+0.5f);
        next=(next+1)%bars;ready=true;
        n=clips=0;sum=0;squares=0;
    }
    unsigned at(unsigned i) const{return history[(next+i)%bars];}
};
