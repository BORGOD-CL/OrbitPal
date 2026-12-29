#include "power_policy.h"

PolicyAction policyNext(const Settings& s, bool standbyActive, bool sleeping,
                        uint32_t msSinceTouch, uint32_t msInStandby,bool always,bool manual) {
    if(manual)return POL_NONE;
    if(always)return sleeping||standbyActive ? POL_WAKE:POL_NONE;
    if (sleeping)
        return msSinceTouch < 200 ? POL_WAKE : POL_NONE;
    if (!standbyActive && msSinceTouch >= (uint32_t)s.standby_wait_s * 1000)
        return s.standby_anim ? POL_STANDBY : POL_SLEEP;
    if (standbyActive && msInStandby >= (uint32_t)s.screen_off_s * 1000)
        return POL_SLEEP;
    return POL_NONE;
}