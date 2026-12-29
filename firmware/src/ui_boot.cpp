#include "watch_profile.h"
// V3 开机身份序列：黑底 → duck 淡入 → 「BSI × QODER 2027」鸭黄 24 → 编号+花名白 16 → 首次 4s，之后 1.8s
#include <lvgl.h>
#include <cstdio>
#include "ui_boot.h"
#include "assets_pack.h"
#include "meta_store.h"
#include "ui_coach.h"

LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_16)

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static lv_obj_t* duck;
static lv_obj_t* title;
static lv_obj_t* sub;
static uint32_t startMs = 0;

static void opaCb(void* v, int32_t val) {
    lv_obj_set_style_opa((lv_obj_t*)v, (lv_opa_t)val, 0);
}

static void fadeIn(lv_obj_t* o, uint32_t delay) {
    lv_obj_set_style_opa(o, LV_OPA_TRANSP, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, opaCb);
    lv_anim_set_values(&a, 0, 255);
    lv_anim_set_time(&a, 600);
    lv_anim_set_delay(&a, delay);
    lv_anim_start(&a);
}

void bootInit() {
    dialScr = lv_screen_active();
    scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, 466, 466);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICKABLE);

    static lv_image_dsc_t duckDsc;
    const PackEntry* de = assetsFind("Orbit0");
    duck = lv_image_create(scr);
    if (de && assetsPersistent(de)) {
        assetsFrameDscPtr(de, 0, assetsPersistent(de), &duckDsc);
        lv_image_set_src(duck, &duckDsc);
    } else {
        lv_obj_add_flag(duck, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_size(duck, 96, 96);
    lv_image_set_scale(duck, 95);
    lv_obj_align(duck, LV_ALIGN_CENTER, 0, -60);

    title = lv_label_create(scr);
    lv_label_set_text(title, "BSI × " WATCH_TITLE " 2027");
    lv_obj_set_style_text_font(title, &font_cjk_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFD966), 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, 40);

    sub = lv_label_create(scr);
    lv_obj_set_style_text_font(sub, &font_cjk_16, 0);
    lv_obj_set_style_text_color(sub, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, 80);
}

void bootShow() {
    const Meta& m = metaGet();
    char b[64];
    snprintf(b, sizeof(b), "%s · %s", m.serial, m.owner);
    lv_label_set_text(sub, b);
    fadeIn(duck, 0);
    fadeIn(title, coachCompleted() ? 100 : 400);
    fadeIn(sub, coachCompleted() ? 250 : 900);
    startMs = lv_tick_get();
    lv_screen_load(scr);
}

void bootHide() { lv_screen_load(dialScr); }
bool bootActive() { return lv_screen_active() == scr; }

void bootTick() {
    if (lv_tick_get() - startMs >= (coachCompleted() ? 1800u : 4000u)) { bootHide(); coachShowOnce(); }
}