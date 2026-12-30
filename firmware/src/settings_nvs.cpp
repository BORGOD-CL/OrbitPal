// Arduino-only：Preferences(NVS) 设置 backend。sim/native 不编译本文件。
#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include "settings_store.h"

static Preferences prefs;

static int nvsRead(char* buf, int cap) {
    prefs.begin("qwset", true);
    String s = prefs.getString("cfg", "");
    prefs.end();
    strncpy(buf, s.c_str(), cap - 1);
    buf[cap - 1] = 0;
    return (int)strlen(buf);
}

static int nvsWrite(const char* buf, int len) {
    if(!prefs.begin("qwset", false))return 0;
    bool ok=prefs.putString("cfg", buf)>0 && prefs.getString("cfg","")==buf;
    prefs.end();
    return ok?len:0;
}

void settingsNvsInstall() { settingsStoreBackend(nvsRead, nvsWrite); }
