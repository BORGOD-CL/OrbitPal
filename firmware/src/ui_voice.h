#pragma once
#include "voice_meter.h"
#include "watch_i18n.h"
#include "watch_profile.h"
#include <cstdio>
LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_16)

struct VoicePanel {
    lv_obj_t *panel,*title,*detail,*heading,*bar,*wave[VoiceMeter::bars];
    VoiceMeter meter;
    enum Mode {Recording,Working,Success,Warning} mode=Warning;
    uint32_t last=0;
    int lastSecond=-1;
    lv_obj_t* label(int y,const lv_font_t* font){
        auto l=lv_label_create(panel);lv_label_set_text(l,"");
        lv_obj_set_style_text_font(l,font,0);lv_obj_align(l,LV_ALIGN_CENTER,0,y);return l;
    }
    void init(){
        panel=lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(panel);
        lv_obj_set_size(panel,466,466);lv_obj_center(panel);
        lv_obj_set_style_bg_color(panel,lv_color_hex(0x060e15),0);
        lv_obj_set_style_bg_opa(panel,255,0);
        lv_obj_remove_flag(panel,LV_OBJ_FLAG_SCROLLABLE);
        heading=label(-146,&lv_font_montserrat_16);
        title=label(-83,&lv_font_montserrat_48);
        detail=label(128,&font_cjk_16);
        for(int i=0;i<VoiceMeter::bars;i++){
            auto w=wave[i]=lv_obj_create(panel);lv_obj_remove_style_all(w);
            lv_obj_remove_flag(w,LV_OBJ_FLAG_CLICKABLE);lv_obj_remove_flag(w,LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_size(w,6,4);lv_obj_align(w,LV_ALIGN_CENTER,(i-16)*10,9);
            lv_obj_set_style_radius(w,4,0);lv_obj_set_style_bg_opa(w,255,0);
        }
        bar=lv_bar_create(panel);lv_obj_set_size(bar,256,5);lv_obj_align(bar,LV_ALIGN_CENTER,0,92);
        lv_obj_set_style_bg_color(bar,lv_color_hex(0x223544),0);
        lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
    }
    void show(Mode next,const char* text,const char* sub){
        mode=next;last=0;lastSecond=-1;
        if(mode==Recording)meter=VoiceMeter{};
        unsigned c=mode==Warning?0xffba71:mode==Working?0x88bcff:0x67ebc2;
        lv_obj_set_style_text_color(heading,lv_color_hex(c),0);
        lv_obj_set_style_text_letter_space(heading,2,0);
        lv_label_set_text(heading,mode==Recording?"REC   /   20 s":WATCH_TITLE "   /   MIC");
        lv_obj_set_style_text_font(title,mode==Recording?&lv_font_montserrat_48:&font_cjk_24,0);
        lv_obj_set_style_text_color(title,lv_color_hex(0xf3f8ff),0);
        lv_obj_set_style_text_color(detail,lv_color_hex(0xc6d3e2),0);
        lv_label_set_text(title,mode==Recording?"00:00":text);lv_label_set_text(detail,sub);
        lv_obj_set_style_bg_color(bar,lv_color_hex(c),LV_PART_INDICATOR);
        lv_bar_set_value(bar,0,LV_ANIM_OFF);
        if(mode==Recording)lv_obj_remove_flag(bar,LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(bar,LV_OBJ_FLAG_HIDDEN);
        for(int i=0;i<VoiceMeter::bars;i++){
            auto w=wave[i];lv_obj_set_height(w,4);
            lv_obj_set_style_bg_color(w,lv_color_hex(c),0);
            if(mode==Recording||mode==Working)lv_obj_remove_flag(w,LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(w,LV_OBJ_FLAG_HIDDEN);
        }
        bool result=mode==Success||mode==Warning;
        lv_obj_align(title,LV_ALIGN_CENTER,0,result?-12:-83);
        lv_obj_align(detail,LV_ALIGN_CENTER,0,result?36:128);
        lv_obj_align(heading,LV_ALIGN_CENTER,0,result?-84:-146);
        lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);
    }
    void update(uint32_t now,unsigned samples){
        if(mode==Working){
            if(now-last<84)return;
            last=now;
            for(int i=0;i<VoiceMeter::bars;i++){
                int d=(i+33-int(now/84%33))%33;
                lv_obj_set_height(wave[i],d<7?6+9*(3-abs(d-3)):4);
            }
            return;
        }
        if(mode!=Recording||!meter.ready||now-last<38)return;
        last=now;meter.ready=false;
        int seconds=samples/16000;
        if(lastSecond!=seconds){
            lastSecond=seconds;char s[16];snprintf(s,sizeof s,"00:%02d",seconds);lv_label_set_text(title,s);
            if(seconds>=17){
                lv_obj_set_style_text_color(title,lv_color_hex(0xffb468),0);
                lv_obj_set_style_bg_color(bar,lv_color_hex(0xffb468),LV_PART_INDICATOR);
            }
        }
        lv_bar_set_value(bar,samples/3200,LV_ANIM_OFF);
        for(int i=0;i<VoiceMeter::bars;i++){
            unsigned level=meter.at(i);
            lv_obj_set_height(wave[i],4+level);
            lv_obj_set_style_bg_color(wave[i],lv_color_hex(level==100?0xff886b:level<3?0x436374:0x67ebc2),0);
            lv_obj_set_style_bg_opa(wave[i],110+i*4,0);
        }
    }
};
