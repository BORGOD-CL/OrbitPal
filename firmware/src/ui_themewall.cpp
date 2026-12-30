#include "watch_i18n.h"
#include <lvgl.h>
#include <cstdio>
#include <cmath>
#include "ui_themewall.h"
#include "theme.h"
#include "assets_pack.h"
#include "ui_dial.h"
#include "ui_settings.h"

LV_FONT_DECLARE(font_cjk_16)
LV_FONT_DECLARE(font_cjk_24)

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static lv_obj_t* cells[10];
static lv_obj_t* names[10];
static lv_obj_t* phs[10];
static lv_obj_t* cont;
static int wallEntry = 1;
static uint32_t showMs = 0;
static bool scrolling = false;
static int cellCount = 0;

static void refreshSel() {
    for (int i = 0; i < cellCount; i++) {
        const Theme* t = themeGet(i);
        lv_obj_set_style_text_color(names[i],
            lv_color_hex(i == themeCurrent() ? t->accent : 0xFFFFFF), 0);
    }
}

// Fix1 轮播标准范式：swipe=浏览、tap=确认当前居中格（点按命中格≠居中格致随机错选）
static void wallTapCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 400) return;  // 转场免疫窗
    if (scrolling) return;                    // 惯性未 settle 不确认
    themeWallSelect(themeWallCenterIndex());
}

static void scrollBeginCb(lv_event_t*) { scrolling = true; }
static void scrollEndCb(lv_event_t*) { scrolling = false; }

static void backCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 400) return;  // 转场免疫窗：长按/三击的释放不派 click
    themeWallBack();
}

void themeWallInit() {
    dialScr = lv_screen_active();
    scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, 466, 466);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* back = lv_label_create(scr);
    WatchText::bind(back, "返回");
    lv_obj_set_style_text_font(back, &font_cjk_16, 0);
    lv_obj_set_style_text_color(back, lv_color_hex(0xAAAAAA), 0);
    lv_obj_align(back, LV_ALIGN_TOP_MID, -110, 50);  // 圆屏安全区（原 20,20 在圆外不可触）
    lv_obj_set_ext_click_area(back, 12);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, backCb, LV_EVENT_CLICKED, nullptr);

    // B 轮播：横向 scroll + 中心 snap，与翻页手势同范式
    cont = lv_obj_create(scr);
    lv_obj_set_size(cont, 466, 330);
    lv_obj_align(cont, LV_ALIGN_CENTER, 0, -6);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_ROW);
    // 单格居中；多格 START + 滚动到当前主题格中心（snap 范式）
    lv_obj_set_flex_align(cont,
        themeCount() == 1 ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START,
        LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(cont, LV_DIR_HOR);
    lv_obj_set_scroll_snap_x(cont, LV_SCROLL_SNAP_CENTER);
    lv_obj_add_event_cb(cont, scrollBeginCb, LV_EVENT_SCROLL_BEGIN, nullptr);
    lv_obj_add_event_cb(cont, scrollEndCb, LV_EVENT_SCROLL_END, nullptr);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_OFF);
    // 首尾格可居中：左右留 (466-300)/2 padding
    lv_obj_set_style_pad_left(cont, 83, 0);
    lv_obj_set_style_pad_right(cont, 83, 0);

    cellCount = themeCount();
    for (int i = 0; i < cellCount; i++) {
        const Theme* t = themeGet(i);
        lv_obj_t* cell = lv_obj_create(cont);
        cells[i] = cell;
        lv_obj_set_size(cell, 300, 330);
        lv_obj_set_style_bg_opa(cell, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(cell, 0, 0);
        lv_obj_set_style_pad_all(cell, 0, 0);
        lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(cell, wallTapCb, LV_EVENT_CLICKED, nullptr);

        static lv_image_dsc_t avDsc[10];
        char n160[32];
        snprintf(n160, sizeof(n160), "%s160", t->avatar_name);
        const PackEntry* ae = assetsFind(n160);
        bool pre = true;
        if (!ae) { ae = assetsFind(t->avatar_name); pre = false; }
        lv_obj_t* av = lv_image_create(cell);
        phs[i] = assetsPlaceholderCreate(cell, 160);
        lv_obj_align(phs[i], LV_ALIGN_TOP_MID, 0, 6);
        if (ae && assetsPersistent(ae)) {
            assetsFrameDscPtr(ae, 0, assetsPersistent(ae), &avDsc[i]);
            lv_image_set_src(av, &avDsc[i]);
            if (!pre) lv_image_set_scale(av, 157);
            lv_obj_add_flag(phs[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(av, LV_OBJ_FLAG_HIDDEN);
            assetsPlaceholderSet(phs[i], t->name);
            lv_obj_remove_flag(phs[i], LV_OBJ_FLAG_HIDDEN);
        }
        lv_obj_set_size(av, 160, 160);
        lv_obj_align(av, LV_ALIGN_TOP_MID, 0, 6);

        names[i] = lv_label_create(cell);
        lv_label_set_text(names[i], t->name);
        lv_obj_set_style_text_font(names[i], &font_cjk_24, 0);
        lv_obj_align(names[i], LV_ALIGN_CENTER, 0, 62);

        lv_obj_t* dot = lv_obj_create(cell);
        lv_obj_set_size(dot, 12, 12);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(t->accent), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_align(dot, LV_ALIGN_CENTER, 0, 96);
    }
    refreshSel();
    if (cellCount > 1)
        lv_obj_scroll_to_x(cont, themeCurrent() * 300, LV_ANIM_OFF);

    lv_obj_t* hintL = lv_label_create(scr);
    lv_label_set_text(hintL, LV_SYMBOL_LEFT);
    lv_obj_set_style_text_color(hintL, lv_color_hex(0x666666), 0);
    lv_obj_align(hintL, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_t* hintR = lv_label_create(scr);
    lv_label_set_text(hintR, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(hintR, lv_color_hex(0x666666), 0);
    lv_obj_align(hintR, LV_ALIGN_RIGHT_MID, -8, 0);

    lv_obj_t* footer = lv_label_create(scr);
    WatchText::bind(footer, "7 位数字同事已入驻");
    lv_obj_set_style_text_font(footer, &font_cjk_16, 0);
    lv_obj_set_style_text_color(footer, lv_color_hex(0x666666), 0);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -24);
}

void themeWallShow() { showMs = lv_tick_get(); lv_screen_load(scr); }
void themeWallHide() { lv_screen_load(dialScr); dialApplyTheme(themeCurrent()); }

void themeWallSelect(int i) {
    int prev = themeCurrent();
    themeSetCurrent(i);   // 应用+NVS
    refreshSel();
    themeWallHide();      // 自动回 P0（Bug2 规格）
    if (i != prev) dialShowUndo(prev);  // 2s 单击撤销窗
}

void themeWallShowFrom(int from) { wallEntry = from; themeWallShow(); }

void themeWallBack() {  // 返回栈记入口：设置进的→设置；P0 长按进的→P0
    if (wallEntry == 1) settingsShow();
    else themeWallHide();
}

void themeWallSimClick(int i) {  // sim 敏感度验收：走与真机 click 同守卫路径
    if (lv_tick_get() - showMs < 400) return;
    themeWallSelect(i);
}

int themeWallCenterIndex() {
    // pad_left83 + cell300 + snap center 推导：scroll_x = i*300 时第 i 格居中
    int idx = (int)lroundf(lv_obj_get_scroll_x(cont) / 300.0f);
    if (idx < 0) idx = 0;
    if (idx >= themeCount()) idx = themeCount() - 1;
    return idx;
}

void themeWallTap() { wallTapCb(nullptr); }

void themeWallScrollAnim(int x) { lv_obj_scroll_to_x(cont, x, LV_ANIM_ON); }

bool themeWallScrolling() { return scrolling; }

void themeWallScrollTo(int i) {
    lv_obj_scroll_to_x(cont, i * 300, LV_ANIM_OFF);
}
bool themeWallActive() { return lv_screen_active() == scr; }
void themeWallRefresh(){refreshSel();}
