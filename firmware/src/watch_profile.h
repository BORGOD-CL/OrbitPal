#pragma once
#include "settings_store.h"
#ifdef WATCH_CODEX
#define WATCH_NAME "Codex"
#define WATCH_TITLE "CODEX"
#define WATCH_KEY "codex"
#else
#define WATCH_NAME "Qoder"
#define WATCH_TITLE "QODER"
#define WATCH_KEY "qoder"
#endif
inline const char* watchStatus(int state){
    static const char *labels[]={"Idle","Running","Review","Error","Offline"};
    static const char *zh[]={"空闲","运行中","等待确认","出错","已离线"};
    return (settingsGet().chinese?zh:labels)[state>=0 && state<4?state:4];
}
inline unsigned watchColor(int state){
    static const unsigned colors[]={0x73e6bc,0x76bdff,0xffc65b,0xff776c,0xa5afbf};
    return colors[state>=0 && state<4?state:4];
}
