#pragma once
#include <stdint.h>

struct Settings {
    bool standby_anim = true;
    bool newyear = true;
    bool breath = true;
    bool chinese = false;
    bool eco = true;
    bool voice = false;      // V7 前灰显
    uint8_t volume = 2; // 0 muted, 1 soft, 2 standard
    uint8_t alerts = 7;
    bool quietNight = true;
    bool usbAlways = true;
    bool batteryAlways = false;
    uint8_t brightness = 80; // pct 0-100
    uint8_t standby_wait_s = 60;
    uint16_t screen_off_s = 300;
};

typedef int (*SettingsReadFn)(char* buf, int cap);
typedef int (*SettingsWriteFn)(const char* buf, int len);
void settingsNvsInstall();  // Arduino Preferences backend（settings_nvs.cpp）
void settingsStoreBackend(SettingsReadFn r, SettingsWriteFn w);
void settingsLoad();
const Settings& settingsGet();
void settingsSet(const Settings& s);  // 更新 + 持久化