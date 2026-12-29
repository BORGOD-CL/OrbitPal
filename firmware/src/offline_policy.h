#pragma once
#include <stdint.h>
struct IdleConditions {
    bool enabled, dark, battery, external, usb, voice, portal, connected;
    bool mayNap()const{return enabled && dark && battery && !external && !usb && !voice && !portal && !connected;}
};
struct ClockAnchor {
    uint64_t wall,rtc,seal;
    void set(uint64_t w,uint64_t r){wall=w;rtc=r;seal=w^r^0xb5128351daLL;}
    uint64_t restore(uint64_t r,bool warm)const{
        if(!warm || wall<1704067200000000ULL || wall>=4102444800000000ULL ||
           seal!=(wall^rtc^0xb5128351daLL) || r<rtc || r-rtc>86400000000ULL)return 0;
        return wall+(r-rtc);
    }
};
