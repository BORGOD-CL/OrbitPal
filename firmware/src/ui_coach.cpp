#include "watch_i18n.h"
// 手势教练页：圆屏无物理键，手势是唯一通道，不可发现=死路（项目 真机卡死教训）
#include <lvgl.h>
#ifdef ARDUINO
#include <Preferences.h>
#endif
#include "ui_coach.h"
#include "ui_settings.h"
#include "ui_dial.h"
#include "theme.h"

LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_16)

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static int entry = 0;
static bool shownOnce = false;
static bool completed = false;
bool coachCompleted() { return completed; }

static void completeGuide() {
    if (completed) return;
    completed = true;
#ifdef ARDUINO
    Preferences guide;
    if (guide.begin("qwguide", false)) {
        guide.putBool("seen1", true);
        guide.end();
    }
#endif
}
static uint32_t showMs = 0;

static void dot(lv_obj_t* parent, int x, int y, int d, uint32_t col) {
    lv_obj_t* o = lv_obj_create(parent);
    lv_obj_set_size(o, d, d);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(col), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
}

static void tapCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 400) return;  // 转场免疫窗：长按/三击的释放不派 click
    completeGuide();
    if (entry == 1) settingsShow();
    else { lv_screen_load(dialScr); dialApplyTheme(themeCurrent()); }
}

void coachInit() {
#ifdef ARDUINO
    Preferences guide;
    if (guide.begin("qwguide", true)) {
        completed = guide.getBool("seen1", false);
        guide.end();
    }
#endif
    dialScr = lv_screen_active();
    scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, 466, 466);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, tapCb, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* title = lv_label_create(scr);
    WatchText::bind(title, "手势速查");
    lv_obj_set_style_text_font(title, &font_cjk_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    auto hint=lv_label_create(scr);WatchText::bind(hint, "今日  /  主页  /  任务  /  日历");lv_obj_set_style_text_font(hint,&font_cjk_16,0);lv_obj_set_style_text_color(hint,lv_color_hex(0xffda76),0);lv_obj_align(hint,LV_ALIGN_TOP_MID,0,83);
    const char* texts[] = {"下滑或三击 = 设置", "长按 1 秒 = 主题墙", "按住 BOOT 说话", "BOOT 主页 · PWR 息屏"};
    for (int i = 0; i < 4; i++) {
        int y = 118 + i * 70;
        lv_obj_t* icon = lv_obj_create(scr);
        lv_obj_set_size(icon, 44, 44);
        lv_obj_set_pos(icon, 100, y);
        lv_obj_set_style_bg_opa(icon, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(icon, 0, 0);
        lv_obj_set_style_pad_all(icon, 0, 0);
        lv_obj_remove_flag(icon, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(icon, LV_OBJ_FLAG_SCROLLABLE);
        if (i == 0) {
            dot(icon, 2, 18, 8, 0xFFD966);
            dot(icon, 18, 18, 8, 0xFFD966);
            dot(icon, 34, 18, 8, 0xFFD966);
        } else if (i == 1) {
            dot(icon, 16, 16, 12, 0xFFD966);
            lv_obj_t* ring = lv_arc_create(icon);
            lv_obj_set_size(ring, 40, 40);
            lv_obj_center(ring);
            lv_arc_set_bg_angles(ring, 0, 360);
            lv_arc_set_value(ring, 75);
            lv_obj_remove_style(ring, nullptr, LV_PART_KNOB);
            lv_obj_remove_flag(ring, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_arc_width(ring, 3, LV_PART_MAIN);
            lv_obj_set_style_arc_width(ring, 3, LV_PART_INDICATOR);
            lv_obj_set_style_arc_color(ring, lv_color_hex(0x333333), LV_PART_MAIN);
            lv_obj_set_style_arc_color(ring, lv_color_hex(0xFFD966), LV_PART_INDICATOR);
        } else if (i == 2) {
            dot(icon, 16, 16, 12, 0xFFFFFF);
        } else {
            dot(icon, 10, 16, 10, 0x2ECC71);
            dot(icon, 26, 16, 10, 0x2ECC71);
        }
        lv_obj_t* l = lv_label_create(scr);
        WatchText::bind(l, texts[i]);
        lv_obj_set_style_text_font(l, &font_cjk_16, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_pos(l, 160, y + 12);
    }

    lv_obj_t* foot = lv_label_create(scr);
    WatchText::bind(foot, "触摸任意处继续");
    lv_obj_set_style_text_font(foot, &font_cjk_16, 0);
    lv_obj_set_style_text_color(foot, lv_color_hex(0x666666), 0);
    lv_obj_align(foot, LV_ALIGN_BOTTOM_MID, 0, -24);
}

void coachShow(int from) {
    showMs = lv_tick_get();
    entry = from;
    lv_screen_load(scr);
}

void coachShowOnce() {
    if (!completed && !shownOnce) {
        shownOnce = true;
        coachShow(0);
    }
}

bool coachActive() { return lv_screen_active() == scr; }

void coachHide() { lv_screen_load(dialScr); dialApplyTheme(themeCurrent()); }