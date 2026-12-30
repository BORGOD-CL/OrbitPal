#include "watch_profile.h"
#include <lvgl.h>
LV_FONT_DECLARE(font_cjk_24)
#include <time.h>
#include <cstdio>
#include <cstdlib>
#include "ui_standby.h"
#include "assets_pack.h"
#include "settings_store.h"
#include "ui_orbit.h"
#include "ui_dial.h"
#include "theme.h"
#include <cstring>

// 每状态 3 个 GIF 随机循环（V6b）：进待机随机选 + 每 20s 轮换
static const char* STATE_GIFS[4][3] = {
    {"摸鱼中", "累了鸭", "下班了"},      // ST_IDLE
    {"在做了", "重拳出击", "牛"},        // ST_RUNNING
    {"疑惑", "收到", "有事托梦"},        // ST_AWAITING
    {"在修了", "心好累", "啊"},          // ST_ERROR
};

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static lv_obj_t* arc;
static lv_obj_t* anim;
static lv_obj_t* ph;
static lv_obj_t* clockLab;
static QState cur = ST_OFFLINE;
static int curSel = 0;
static bool okPending = false;
static uint32_t lastRotMs = 0;

static lv_image_dsc_t curDsc[8];
static const void* curPtrs[8];

static lv_obj_t *statusLabel,*avatar;
#ifdef WATCH_CODEX
static lv_obj_t *halo;
static void spin(void *obj,int32_t degrees){
    lv_arc_set_rotation((lv_obj_t*)obj,degrees);
    lv_obj_set_style_arc_opa((lv_obj_t*)obj,255-abs(180-degrees)*2/3,LV_PART_INDICATOR);
}
static void setHalo(bool enabled){
    lv_anim_delete(halo,spin);
    if(!enabled){lv_obj_add_flag(halo,LV_OBJ_FLAG_HIDDEN);return;}
    lv_obj_remove_flag(halo,LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_arc_color(halo,lv_color_hex(watchColor(cur)),LV_PART_INDICATOR);
    spin(halo,0);
    if(!settingsGet().breath || !settingsGet().standby_anim)return;
    lv_anim_t a;lv_anim_init(&a);lv_anim_set_var(&a,halo);
    lv_anim_set_exec_cb(&a,spin);lv_anim_set_values(&a,0,360);
    lv_anim_set_duration(&a,cur==ST_RUNNING?2400:4800);
    lv_anim_set_repeat_count(&a,LV_ANIM_REPEAT_INFINITE);lv_anim_start(&a);
}
#endif
static uint32_t stateColor(QState s){return watchColor(s);}

static void breathCb(void* var, int32_t v) {
    lv_obj_set_style_arc_opa((lv_obj_t*)var, (lv_opa_t)v, LV_PART_INDICATOR);
}

static void breathStop() {
    lv_anim_delete(arc, breathCb);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
}

static void breathStart() {
    lv_anim_delete(arc, breathCb);
    if (!settingsGet().breath) {
        lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
        return;
    }
    lv_anim_t an;
    lv_anim_init(&an);
    lv_anim_set_var(&an, arc);
    lv_anim_set_exec_cb(&an, breathCb);
    lv_anim_set_values(&an, LV_OPA_COVER, 110);
    lv_anim_set_time(&an, 600);
    lv_anim_set_playback_time(&an, 600);
    lv_anim_set_repeat_count(&an, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&an, lv_anim_path_ease_in_out);
    lv_anim_start(&an);
}

static void setFrames(const void** p, int n, uint32_t repeat) {
    lv_animimg_set_src(anim, p, n);
    lv_animimg_set_duration(anim, cur==ST_IDLE || cur==ST_OFFLINE ? 1800 : 1120);  // R4 放慢 30%（800→1040），OK 一遍同比例
    lv_animimg_set_repeat_count(anim, repeat);
    lv_animimg_start(anim);
}

// Fix3 审计：GIF 2 槽原地覆盖后所有 dsc 持有处必须重建——
// ① loadGif 常规/轮换 ② OK 一遍(loadGif("OK",1)) ③ readyCb 回落 loadGif ④ standbySetState 切换
// 四处均经 loadGif 在 assetsPersistent 返回后重建 curDsc/curPtrs，禁旧 dsc 读新内容
static void loadGif(const char* name, uint32_t repeat) {
    const PackEntry* e = assetsFind(name);
    const uint8_t* pb = e ? assetsPersistent(e) : nullptr;
    if (!e || !pb) {  // 守卫：缺资产/读失败 → 占位块，不传野指针
        assetsPlaceholderSet(ph, name);
        lv_obj_remove_flag(ph, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(anim, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(ph, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(anim, LV_OBJ_FLAG_HIDDEN);
    int n = e->frames > 8 ? 8 : e->frames;
    for (int k = 0; k < n; k++) {
        assetsFrameDscPtr(e, k, pb, &curDsc[k]);
        curPtrs[k] = &curDsc[k];
    }
    setFrames(curPtrs, n, repeat);
}

static void readyCb(lv_event_t*) {
    if (okPending) {
        okPending = false;
        loadGif(STATE_GIFS[ST_IDLE][curSel], LV_ANIM_REPEAT_INFINITE);
    }
}

void standbyInit() {
    dialScr = lv_screen_active();
    srand((unsigned)lv_tick_get());
    scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, 466, 466);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICKABLE);

    arc = lv_arc_create(scr);
    lv_obj_set_size(arc, 438, 438);
    lv_obj_center(arc);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_value(arc, 100);
    lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x1A1A1A), LV_PART_MAIN);

    lv_obj_add_event_cb(scr,orbitTicks,LV_EVENT_DRAW_MAIN,nullptr);
#ifdef WATCH_CODEX
    halo=lv_arc_create(scr);lv_obj_set_size(halo,242,242);lv_obj_center(halo);
    lv_obj_remove_flag(halo,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_style(halo,nullptr,LV_PART_KNOB);
    lv_arc_set_bg_angles(halo,0,360);lv_arc_set_angles(halo,0,92);
    lv_obj_set_style_arc_width(halo,2,0);lv_obj_set_style_arc_color(halo,lv_color_hex(0x193238),0);
    lv_obj_set_style_arc_width(halo,5,LV_PART_INDICATOR);setHalo(false);
#endif
    avatar=lv_image_create(scr);lv_obj_center(avatar);lv_image_set_scale(avatar,340);
    lv_obj_add_flag(avatar,LV_OBJ_FLAG_HIDDEN);
    anim = lv_animimg_create(scr);
    lv_obj_set_size(anim, 256, 256);
    lv_obj_align(anim, LV_ALIGN_CENTER,0,-3);
    lv_obj_add_event_cb(anim, readyCb, LV_EVENT_READY, nullptr);

    ph = assetsPlaceholderCreate(scr, 256);
    lv_obj_align(ph, LV_ALIGN_CENTER, 0, -10);

    clockLab = lv_label_create(scr);
    lv_obj_set_style_text_font(clockLab, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(clockLab, lv_color_hex(0xf0f6ff), 0);
    lv_obj_align(clockLab, LV_ALIGN_CENTER, 0, -151);

    lastRotMs = lv_tick_get();
    statusLabel=lv_label_create(scr);
    lv_obj_set_style_text_font(statusLabel,&lv_font_montserrat_24,0);
    lv_obj_align(statusLabel,LV_ALIGN_CENTER,0,151);
    standbySetState(ST_OFFLINE);
    standbyTick();
}

void standbySetState(QState s) {
    QState prev = cur;
    cur = s;
    if(!standbyActive())return;
    lv_anim_delete(anim,nullptr);
    lv_obj_set_style_text_font(statusLabel,settingsGet().chinese?&font_cjk_24:&lv_font_montserrat_24,0);
    lv_label_set_text(statusLabel,watchStatus(s));
    orbitCapsule(statusLabel,watchColor(s));
    if (s == ST_AWAITING) {
        lv_obj_set_style_arc_color(arc, lv_color_hex(stateColor(s)), LV_PART_INDICATOR);
        breathStart();
    } else {
        breathStop();
        lv_obj_set_style_arc_color(arc, lv_color_hex(stateColor(s)), LV_PART_INDICATOR);
    }
#ifdef WATCH_CODEX
    setHalo(themeCurrent()==8);
#endif
    if(themeCurrent()>0 && dialPortrait()){
        okPending=false;
        lv_obj_add_flag(anim,LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ph,LV_OBJ_FLAG_HIDDEN);
        lv_image_set_src(avatar,dialPortrait());
        lv_image_set_scale(avatar,themeCurrent()==8?256:340);
        lv_obj_remove_flag(avatar,LV_OBJ_FLAG_HIDDEN);
        orbitMove(avatar,themeCurrent()!=8 && settingsGet().breath?6:0,s==ST_RUNNING?850:1600,true);
        return;
    }
    lv_obj_add_flag(avatar,LV_OBJ_FLAG_HIDDEN);
    // 完成瞬间（running/awaiting → idle）播 OK 一遍再回落
    if ((prev == ST_RUNNING || prev == ST_AWAITING) && s == ST_IDLE) {
        okPending = true;
        lastRotMs=lv_tick_get();loadGif("OK", 1);
        return;
    }
    okPending = false;
    int idx = (s == ST_OFFLINE) ? ST_IDLE : (int)s;
    curSel = rand() % 3;
    loadGif(STATE_GIFS[idx][curSel], LV_ANIM_REPEAT_INFINITE);
    lastRotMs = lv_tick_get();
}

void standbyTick() {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    char buf[16];
    strftime(buf, sizeof(buf), "%H:%M", &t);
    const char* clock=t.tm_year<120?WATCH_TITLE:buf;
    if(strcmp(clock,lv_label_get_text(clockLab)))lv_label_set_text(clockLab,clock);
    if(okPending && lv_tick_get()-lastRotMs>1200)readyCb(nullptr);
    // 每 20s 轮换同状态另一个 GIF
    if (standbyActive() && !themeCurrent() && !okPending && cur != ST_OFFLINE && lv_tick_get() - lastRotMs >= 20000) {
        lastRotMs = lv_tick_get();
        int idx = (int)cur;
        int next = rand() % 3;
        if (next == curSel) next = (next + 1) % 3;
        curSel = next;
        loadGif(STATE_GIFS[idx][curSel], LV_ANIM_REPEAT_INFINITE);
    }
}

void standbyShow() {
    lv_screen_load(scr);lastRotMs=lv_tick_get();standbySetState(cur);standbyTick();
}
void standbyHide() {
#ifdef WATCH_CODEX
    setHalo(false);
#endif
    okPending=false;breathStop();lv_anim_delete(anim,nullptr);
    orbitMove(avatar,0,0,false);lv_screen_load(dialScr);dialTick();
}
bool standbyActive() { return lv_screen_active() == scr; }
