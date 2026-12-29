#include <cassert>
#include <cstdio>
#include "wifi_boot_policy.h"

int run_wifi_policy_tests() {
    // 首 boot 无凭据：不连接、不开门户 → begin 零阻塞进主循环
    WifiBootDecision d = wifiBootDecide(false, false);
    assert(!d.attempt_connect && !d.start_portal);
    // 有凭据：非阻塞连接，绝不进门户
    d = wifiBootDecide(true, false);
    assert(d.attempt_connect && !d.start_portal);
    // 门户仅用户按需
    d = wifiBootDecide(false, true);
    assert(!d.attempt_connect && d.start_portal);
    printf("ALL PASS\n");
    return 0;
}
