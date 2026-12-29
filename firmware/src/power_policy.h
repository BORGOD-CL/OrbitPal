#pragma once
#include "settings_store.h"

inline bool keepDisplayOn(const Settings& s,bool external,int battery){
    return external ? s.usbAlways : (s.batteryAlways && battery>20 && battery<=100);
}

enum PolicyAction { POL_NONE, POL_STANDBY, POL_SLEEP, POL_WAKE };

// 纯决策：main 与 sim 共用，native 单测覆盖
PolicyAction policyNext(const Settings& s, bool standbyActive, bool sleeping,
                        uint32_t msSinceTouch, uint32_t msInStandby,bool always=false,bool manual=false);