#pragma once
#include <stdint.h>
#include <atomic>

// Only the main loop updates the lease. NimBLE callbacks only read it.
class UsbPriority {
    std::atomic<bool> held{false};
    uint32_t last=0;
public:
    bool active() const { return held.load(); }
    void accept(uint32_t now) { last=now; held=true; }
    void tick(uint32_t now,bool cdc,bool powerLost,bool busy){
        if(!cdc || powerLost || (!busy && uint32_t(now-last)>=9000u)) held=false;
    }
};
inline UsbPriority& usbPriority(){static UsbPriority link;return link;}
