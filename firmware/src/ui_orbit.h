#pragma once
#include <lvgl.h>
#include "watch_profile.h"

// Subtle hour indexes. Keep the central dial free for the clock and portrait.
inline void orbitTicks(lv_event_t* e){
    auto layer=lv_event_get_layer(e);
    lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);
    d.round_start=d.round_end=true;
    for(int i=0;i<60;i++){
        int a=i*6;
        bool major=i%5==0;
        int radius=major?202:207;
        auto x=lv_trigo_sin(a),y=lv_trigo_sin(a+90);
        d.p1.x=233+x*radius/32768;d.p1.y=233-y*radius/32768;
        d.p2.x=233+x*210/32768;d.p2.y=233-y*210/32768;
        d.width=major?3:2;
        d.color=lv_color_hex(major?0x657488:0x253443);
        lv_draw_line(layer,&d);
    }
}
inline void orbitCapsule(lv_obj_t* text,unsigned c){
    lv_obj_set_style_text_color(text,lv_color_hex(c),0);
    lv_obj_set_style_bg_color(text,lv_color_hex(c),0);
    lv_obj_set_style_bg_opa(text,32,0);
    lv_obj_set_style_pad_hor(text,18,0);
    lv_obj_set_style_pad_ver(text,5,0);
    lv_obj_set_style_radius(text,26,0);
}
inline void orbitLift(void* o,int32_t offset){
    lv_obj_set_style_translate_y((lv_obj_t*)o,offset,0);
}
inline void orbitMove(lv_obj_t* obj,int amount,unsigned period,bool loop){
    lv_anim_delete(obj,orbitLift);orbitLift(obj,0);
    if(!amount)return;
    lv_anim_t a;lv_anim_init(&a);lv_anim_set_var(&a,obj);
    lv_anim_set_exec_cb(&a,orbitLift);lv_anim_set_values(&a,0,-amount);
    lv_anim_set_duration(&a,period);lv_anim_set_playback_duration(&a,period);
    lv_anim_set_path_cb(&a,lv_anim_path_ease_in_out);
    if(loop)lv_anim_set_repeat_count(&a,LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}
