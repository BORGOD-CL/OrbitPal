#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include "settings_store.h"
#include "power_policy.h"

static char path[64];

static int fRead(char* buf, int cap) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    int n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}

static int fWrite(const char* buf, int len) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    fwrite(buf, 1, len, f);
    fclose(f);
    return len;
}

int run_settings_tests() {
    snprintf(path, sizeof(path), "/tmp/qw_settings_test_%d.txt", (int)getpid());
    remove(path);
    settingsStoreBackend(fRead, fWrite);
    settingsLoad();
    Settings d = settingsGet();
    assert(d.standby_anim && d.newyear && d.breath && !d.voice);
    assert(d.standby_wait_s == 60 && d.screen_off_s == 300);
    assert(!d.chinese); d.chinese=true;
    d.standby_anim = false;
    d.brightness = 40;
    d.standby_wait_s = 120;
    settingsSet(d);
    settingsStoreBackend(fRead, fWrite);  // 模拟重启
    settingsLoad();
    Settings r = settingsGet();
    assert(!r.standby_anim && r.chinese);
    assert(r.brightness == 40 && r.standby_wait_s == 120);
    // 非法值钳制
    { FILE* f = fopen(path, "w"); fputs("1,1,1,0,250,999,9999", f); fclose(f); }
    settingsLoad();
    Settings c = settingsGet();
    assert(!c.chinese);
    assert(c.brightness <= 100 && c.standby_wait_s == 60 && c.screen_off_s == 300);
    { FILE* f = fopen(path, "w"); fputs("1,1,1,0,0,60,300", f); fclose(f); }
    settingsLoad();
    assert(settingsGet().brightness == 1);  // AMOLED 夜间下限 1
    remove(path);
    printf("ALL PASS\n");
    return 0;
}

int run_policy_tests() {
    Settings s = settingsGet();
    s.standby_anim = true;
    s.standby_wait_s = 60;
    s.screen_off_s = 300;
    // 未到等待时间 → NONE
    assert(policyNext(s, false, false, 10000, 0) == POL_NONE);
    // 到等待时间 + 动画开 → STANDBY
    assert(policyNext(s, false, false, 60000, 0) == POL_STANDBY);
    // 动画关 → 直接 SLEEP
    s.standby_anim = false;
    assert(policyNext(s, false, false, 60000, 0) == POL_SLEEP);
    s.standby_anim = true;
    // 待机中超过息屏超时 → SLEEP
    assert(policyNext(s, true, false, 0, 300000) == POL_SLEEP);
    assert(policyNext(s, true, false, 0, 100000) == POL_NONE);
    // 息屏中触摸 → WAKE
    assert(policyNext(s, false, true, 50, 0) == POL_WAKE);
    assert(policyNext(s, false, true, 5000, 0) == POL_NONE);
    printf("ALL PASS\n");
    return 0;
}