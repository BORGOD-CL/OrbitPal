// Arduino-only：Preferences(NVS) backend。sim/native 不编译本文件。
#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include "theme.h"

static Preferences prefs;

static int nvsRead(char* buf, int cap) {
    prefs.begin("qwtheme", true);
    #ifdef WATCH_CODEX
    String s = prefs.getString("idx", "8");
#else
    String s = prefs.getString("idx", "0");
#endif
    prefs.end();
    strncpy(buf, s.c_str(), cap - 1);
    buf[cap - 1] = 0;
    return (int)strlen(buf);
}

static int nvsWrite(const char* buf, int len) {
    prefs.begin("qwtheme", false);
    prefs.putString("idx", buf);
    prefs.end();
    return len;
}

void themeNvsInstall() { themeStoreBackend(nvsRead, nvsWrite); }