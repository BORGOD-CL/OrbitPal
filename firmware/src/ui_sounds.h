#pragma once
#include "sound_policy.h"
#ifdef ARDUINO
#include "chime.h"
#endif

namespace SoundPage {
static lv_obj_t *screen,*summary,*title,*levels[3],*names[4],*plays[4],*toggles[5],*quiet,*back;
static const char* volumeName(int n){
    return n==0?trWatch("Mute","静音"):n==1?trWatch("Soft","轻声"):trWatch("Standard","标准");
}
static void refreshSummary(){
    if(summary)lv_label_set_text(summary,volumeName(settingsGet().volume));
}
static void refresh(){
    auto& s=settingsGet();
    refreshSummary();
    lv_label_set_text(title,trWatch("Sounds","声音设置"));
    const char* text[]={trWatch("Completed","任务完成"),trWatch("Needs review","等待确认"),trWatch("Failed","任务失败"),trWatch("Mic released","录音结束")};
    for(int i=0;i<3;i++){
        lv_label_set_text(lv_obj_get_child(levels[i],0),volumeName(i));
        lv_obj_set_style_bg_color(levels[i],lv_color_hex(i==s.volume?0xffd675:0x202835),0);
        lv_obj_set_style_text_color(lv_obj_get_child(levels[i],0),lv_color_hex(i==s.volume?0x151515:0xe0eaff),0);
    }
    for(int i=0;i<4;i++){
        lv_label_set_text(names[i],text[i]);
        lv_label_set_text(lv_obj_get_child(plays[i],0),trWatch("Test","试听"));
        lv_obj_set_style_opa(plays[i],s.volume?255:75,0);
    }
    for(int i=0;i<5;i++){
        bool on=i==4?s.quietNight:bool(s.alerts&(1<<i));
        if(on)lv_obj_add_state(toggles[i],LV_STATE_CHECKED);
        else lv_obj_remove_state(toggles[i],LV_STATE_CHECKED);
    }
    lv_label_set_text(quiet,trWatch("Quiet  22:00 - 08:00","夜间静音  22:00 - 08:00"));
    lv_label_set_text(lv_obj_get_child(back,0),trWatch("Back","返回"));
}
static void select(lv_event_t* e){
    int i=(intptr_t)lv_event_get_user_data(e);
    Settings s=settingsGet();
    if(i<3)s.volume=i;
    else if(i<8){
        bool on=lv_obj_has_state((lv_obj_t*)lv_event_get_target(e),LV_STATE_CHECKED);
        if(i==7)s.quietNight=on;
        else if(on)s.alerts|=1<<(i-3);
        else s.alerts&=~(1<<(i-3));
    }else if(i<12){
#ifdef ARDUINO
        if(!s.volume)lv_label_set_text(title,trWatch("Mute","静音"));
        else if(!previewCue(Cue(i-8)))lv_label_set_text(title,trWatch("Audio busy","声音忙"));
        else lv_label_set_text(title,trWatch("Sounds","声音设置"));
#endif
        return;
    }else{settingsShow();return;}
    settingsSet(s);refresh();
}
static lv_obj_t* label(int x,int y,const lv_font_t* font=&font_cjk_16){
    auto l=lv_label_create(screen);lv_label_set_text(l,"");
    lv_obj_set_style_text_font(l,font,0);lv_obj_set_style_text_color(l,lv_color_hex(0xe5ecf4),0);
    lv_obj_align(l,LV_ALIGN_CENTER,x,y);return l;
}
static lv_obj_t* key(int x,int y,int w,int i){
    auto b=lv_button_create(screen);lv_obj_set_size(b,w,44);
    lv_obj_align(b,LV_ALIGN_CENTER,x,y);lv_obj_set_style_radius(b,17,0);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x202835),0);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x415571),LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(b,0,0);lv_obj_set_style_shadow_width(b,0,0);
    auto l=lv_label_create(b);lv_label_set_text(l,"");lv_obj_center(l);
    lv_obj_set_style_text_font(l,&font_cjk_16,0);
    lv_obj_add_event_cb(b,select,LV_EVENT_CLICKED,(void*)(intptr_t)i);return b;
}
static void show(){
    if(!screen){
        screen=lv_obj_create(nullptr);lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(screen,lv_color_hex(0x030609),0);
        title=label(0,-179,&font_cjk_24);
        for(int i=0;i<3;i++){
            levels[i]=key((i-1)*111,-124,105,i);
        }
        for(int i=0;i<4;i++){
            names[i]=label(-93,-75+48*i);
            plays[i]=key(34,-75+48*i,75,8+i);
            lv_obj_set_style_text_color(lv_obj_get_child(plays[i],0),lv_color_hex(0x88d2ff),0);
        }
        quiet=label(-43,117);
        for(int i=0;i<5;i++){
            auto sw=toggles[i]=lv_switch_create(screen);
            lv_obj_set_size(sw,62,36);lv_obj_align(sw,LV_ALIGN_CENTER,119,-75+48*i);
            lv_obj_set_style_bg_color(sw,lv_color_hex(0x239b80),uint32_t(LV_PART_INDICATOR)|uint32_t(LV_STATE_CHECKED));
            lv_obj_add_event_cb(sw,select,LV_EVENT_VALUE_CHANGED,(void*)(intptr_t)(3+i));
        }
        back=key(0,170,154,12);
        lv_obj_add_event_cb(screen,[](lv_event_t*){
            if(lv_indev_get_gesture_dir(lv_indev_active())==LV_DIR_TOP){
                lv_indev_wait_release(lv_indev_active());settingsShow();
            }
        },LV_EVENT_GESTURE,nullptr);
    }
    refresh();lv_screen_load(screen);
}
}
