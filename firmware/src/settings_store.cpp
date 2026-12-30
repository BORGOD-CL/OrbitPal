#include "settings_store.h"
#include <cstdio>
#include <cstring>

static SettingsReadFn rd = nullptr;
static SettingsWriteFn wr = nullptr;
static Settings cur;

void settingsStoreBackend(SettingsReadFn r, SettingsWriteFn w) {
    rd = r;
    wr = w;
}

static uint8_t clampWait(int v) {
    return (v == 30 || v == 60 || v == 120) ? (uint8_t)v : 60;
}

static uint16_t clampOff(int v) {
    return (v == 60 || v == 300 || v == 600) ? (uint16_t)v : 300;
}

void settingsLoad() {
    cur = Settings();
    if (!rd) return;
    char buf[64] = {0};
    int n = rd(buf, sizeof(buf));
    if (n <= 0) return;
    int a, b, c, d, br, wt, off, lang=0, eco=1,volume=2,alerts=7,night=1,usb=1,bat=0;
    if (sscanf(buf, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &a, &b, &c, &d, &br, &wt, &off, &lang, &eco, &volume, &alerts, &night, &usb, &bat) < 7) return;
    cur.usbAlways=usb==1;
    cur.batteryAlways=bat==1;
    cur.volume=volume>=0 && volume<=2 ? volume : 0;
    cur.alerts=alerts>=0 && alerts<=15 ? alerts : 0;
    cur.quietNight=night!=0;
    cur.chinese=lang==1;cur.eco=eco==1;
    cur.standby_anim = a != 0;
    cur.newyear = b != 0;
    cur.breath = c != 0;
    cur.voice = d != 0;
    cur.brightness = br < 1 ? 1 : (br > 100 ? 100 : (uint8_t)br);
    cur.standby_wait_s = clampWait(wt);
    cur.screen_off_s = clampOff(off);
}

const Settings& settingsGet() { return cur; }

void settingsSet(const Settings& s) {
    auto previous=cur;
    cur = s;
    if(cur.volume>2)cur.volume=0;
    if(cur.alerts>15)cur.alerts=0;
    cur.brightness = s.brightness < 1 ? 1 : (s.brightness > 100 ? 100 : s.brightness);
    cur.standby_wait_s = clampWait(s.standby_wait_s);
    cur.screen_off_s = clampOff(s.screen_off_s);
    if (!wr) return;
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%d,%d,%d,%d,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d",
                     cur.standby_anim, cur.newyear, cur.breath, cur.voice,
                     cur.brightness, cur.standby_wait_s, cur.screen_off_s, cur.chinese,cur.eco,cur.volume,cur.alerts,cur.quietNight,cur.usbAlways,cur.batteryAlways);
    if(wr(buf,n)!=n)cur=previous;
}