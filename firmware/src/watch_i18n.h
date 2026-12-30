#pragma once
#include <lvgl.h>
#include <cstring>
#include "settings_store.h"
inline const char* trWatch(const char* en,const char* zh){return settingsGet().chinese?zh:en;}
namespace WatchText {
struct Copy { const char* zh;const char* en; };
struct Bound { lv_obj_t* label; const Copy* copy; };
// Bound labels live for the lifetime of the watch screens.
inline Bound* labels(){ static Bound table[64]{}; return table; }
inline void refresh(){
    for(int i=0;i<64 && labels()[i].label;i++){
        const auto& b=labels()[i];
        lv_label_set_text(b.label,trWatch(b.copy->en,b.copy->zh));
    }
}
inline void bind(lv_obj_t* label,const char* zh){
    static const Copy dict[]={
        {"点按或上滑返回主页","Tap or swipe up: Home"},{"← 主页","← Home"},
        {"设置","Settings"},{"离线校时","Set clock"},{"点击设置","Edit"},{"电池省电","Battery saver"},{"时钟来源","Clock source"},{"累计浅睡","Light sleep"},{"电池状态","Battery"},
        {"皮肤","Character"},{"声音","Sounds"},{"USB 常亮","USB always on"},{"电池常亮 >20%","Stay on: battery >20%"},
        {"待机动画","Idle animation"},
        {"新年模式","Countdown"},
        {"状态动画","Status animation"},
        {"语音输入","Voice input"},
        {"新年预览","Calendar"},
        {"点击预演","Preview"},
        {"WiFi 配网","Wi-Fi"},
        {"按需门户","Setup"},
        {"手势速查","Gestures"},
        {"查看","Guide"},
        {"亮度","Brightness"},
        {"待机等待","Idle after"},
        {"待机时长","Time in idle"},
        {"链路状态","Connection"},
        {"固件版本","Firmware"},
        {"序列号","Serial"},
        {"主人","Owner"},
        {"桥接状态","Bridge"},
        {"BOOT 短按主页 · 长按说话 · PWR 取消录音","BOOT: home / hold to talk. PWR: cancel."},
        {"上滑消息 下滑设置","Up: inbox / Down: settings"},
        {"长按 1 秒 = 主题墙","Hold 1s: characters"},
        {"按住 BOOT 说话","Hold BOOT to speak"},
        {"BOOT 主页 · PWR 息屏","BOOT home · PWR sleep"},
        {"触摸任意处继续","Tap to continue"},
        {"返回","Back"},
        {"7 位数字同事已入驻","7 teammates + Q"},
        {"2027 新年倒计时","New Year 2027"},
        {"语言","Language"},
        {"今日  /  主页  /  任务  /  日历","TODAY   /   HOME   /   TASKS   /   DATE"},
    };
    for(auto& item:dict)if(!strcmp(item.zh,zh)){
        for(int i=0;i<64;i++)if(!labels()[i].label){
            labels()[i]={label,&item};
            break;
        }
        lv_label_set_text(label,trWatch(item.en,item.zh));return;
    }
    lv_label_set_text(label,zh);
}
}
