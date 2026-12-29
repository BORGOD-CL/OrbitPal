#include "wifi_boot_policy.h"

WifiBootDecision wifiBootDecide(bool has_saved, bool portal_requested) {
    WifiBootDecision d;
    d.attempt_connect = has_saved;          // 无凭据不连不门户 → begin 零阻塞
    d.start_portal = portal_requested;      // 门户仅设置页按需
    return d;
}
