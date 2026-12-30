#include "watch_i18n.h"
#include "watch_profile.h"
#include <lvgl.h>
#include <cstdio>
#include <ctime>
#include "clock_guard.h"
#include "ui_settings.h"
#include "ui_dial.h"
#include "ui_themewall.h"
#include "settings_store.h"
#include "theme.h"
#include "meta_store.h"
#include "ui_newyear.h"
#include "ui_coach.h"
#include "display.h"
#ifdef ARDUINO
#include <WiFi.h>
#include "clock_guard.h"
#include "battery_sleep.h"
#include "power_axp.h"
#endif

LV_FONT_DECLARE(font_cjk_16)
LV_FONT_DECLARE(font_cjk_24)
#include "ui_sounds.h"
void settingsSounds(){SoundPage::show();}

static const char* FW_VERSION = "1.1-RC1";
static const char* DEVICE_SERIAL = "BSI-2027-000";  // V3 meta 到位后由桥接/配置覆盖
static const char* OWNER = "BSI";

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static lv_obj_t* skinVal;
static lv_obj_t* waitVal;
static lv_obj_t* offVal;
static lv_obj_t* linkVal;
static lv_obj_t* bridgeVal;
static lv_obj_t *switchList[6],*lightSlider;
static lv_obj_t* langVal;
static lv_obj_t *clockVal,*napVal,*batVal;
static lv_obj_t* fwVal;
static lv_obj_t* serialVal;
static lv_obj_t *cityName,*cityVal;
static lv_obj_t* ownerVal;
static uint32_t showMs = 0;
static lv_obj_t* cont;
static void (*wifiPortalCb)() = nullptr;

static void backCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    settingsHide();
}

static lv_obj_t* row(lv_obj_t* cont, const char* text, bool weak) {
    lv_obj_t* r = lv_obj_create(cont);
    lv_obj_set_size(r, 320, 52);
    lv_obj_set_style_radius(r, 12, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x141414), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_pad_left(r, 16, 0);
    lv_obj_set_style_pad_right(r, 16, 0);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x1E1E1E), LV_STATE_PRESSED);  // 按压反馈
    lv_obj_t* l = lv_label_create(r);
    WatchText::bind(l, text);
    lv_obj_set_style_text_font(l, &font_cjk_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(weak ? 0x999999 : 0xD0D4D8), 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
    return r;
}

static lv_obj_t* rowValue(lv_obj_t* r, const char* v) {
    lv_obj_t* l = lv_label_create(r);
    WatchText::bind(l, v);
    lv_obj_set_style_text_font(l, &font_cjk_16, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(l, LV_ALIGN_RIGHT_MID, 0, 0);
    return l;
}

static void switchCb(lv_event_t* e) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗：长按/三击的释放不派 click
    int field = (int)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    Settings s = settingsGet();
    if (field == 0) s.standby_anim = on;
    else if (field == 1) s.newyear = on;
    else if(field==3)s.eco=on;
    else if(field==4)s.usbAlways=on;
    else if(field==5)s.batteryAlways=on;
    else if (field == 2) {
        s.breath = on;
    }
    settingsSet(s);
    if(field==2) dialRefreshState();
    if(field==0) settingsRefreshValues();
}

// A tap on the label should behave like a tap on the switch.
static void switchRow(lv_event_t* e) {
    if(lv_tick_get()-showMs<140 || lv_event_get_target(e)!=lv_event_get_current_target(e))return;
    auto sw=static_cast<lv_obj_t*>(lv_event_get_user_data(e));
    if(lv_obj_has_state(sw,LV_STATE_CHECKED))lv_obj_remove_state(sw,LV_STATE_CHECKED);
    else lv_obj_add_state(sw,LV_STATE_CHECKED);
    lv_obj_send_event(sw,LV_EVENT_VALUE_CHANGED,nullptr);
}

static void sliderCb(lv_event_t* e) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗：长按/三击的释放不派 click
    lv_obj_t* sl = (lv_obj_t*)lv_event_get_target(e);
    int v = (int)lv_slider_get_value(sl);
    displaySetBrightness((uint8_t)v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) {
        Settings s = settingsGet();
        s.brightness = (uint8_t)v;
        settingsSet(s);
    }
}

static void skinCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    themeWallShowFrom(1);
}

static void nyPreviewCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    newyearPreviewStart();
}

static void wifiRowCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 400) return;
    if (wifiPortalCb) wifiPortalCb();
}

static void coachCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    coachShow(1);
}

static void waitCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    Settings s = settingsGet();
    s.standby_wait_s = s.standby_wait_s == 30 ? 60 : (s.standby_wait_s == 60 ? 120 : 30);
    settingsSet(s);
    settingsRefreshValues();
}

static void offCb(lv_event_t*) {
    if (lv_tick_get() - showMs < 140) return;  // 转场免疫窗
    Settings s = settingsGet();
    if(!s.standby_anim)return;
    s.screen_off_s = s.screen_off_s == 60 ? 300 : (s.screen_off_s == 300 ? 600 : 60);
    settingsSet(s);
    settingsRefreshValues();
}

void settingsToggleLanguage(){
    Settings s=settingsGet();
    s.chinese=!s.chinese;
    settingsSet(s);
    WatchText::refresh();SoundPage::refreshSummary();
    lv_label_set_text(langVal,trWatch("English","中文"));
    settingsRefreshValues();
    dialRefreshState();
    settingsSetLink(dialLinkText());
}
static void languageClick(lv_event_t*){
    if(lv_tick_get()-showMs>400)settingsToggleLanguage();
}
static lv_obj_t *editor,*fields[5],*manualTip,*saveBtn,*cancelBtn;
static int vals[5];
static int daysIn(int year,int month){
    static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return days[month-1]+(month==2&&year%4==0);
}
static void renderTime(){
    for(int i=0;i<5;i++)lv_label_set_text_fmt(fields[i],i?"%02d":"%04d",vals[i]);
}
static void adjustTime(lv_event_t* e){
    int step=(intptr_t)lv_event_get_user_data(e),i=(step<0?-step:step)-1;
    int low[]={2024,1,1,0,0},high[]={2099,12,daysIn(vals[0],vals[1]),23,59};
    vals[i]+=step<0?-1:1;
    if(vals[i]>high[i])vals[i]=low[i];
    if(vals[i]<low[i])vals[i]=high[i];
    int maxDay=daysIn(vals[0],vals[1]);
    if(vals[2]>maxDay)vals[2]=maxDay;
    renderTime();
}
static lv_obj_t* clockButton(int x,int y,int w,const char* text,lv_event_cb_t cb,int step){
    auto b=lv_obj_create(editor);lv_obj_remove_style_all(b);
    lv_obj_set_size(b,w,50);lv_obj_align(b,LV_ALIGN_CENTER,x,y);
    lv_obj_remove_flag(b,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(b,18,0);lv_obj_set_style_bg_opa(b,255,0);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x202731),0);
    lv_obj_set_style_bg_color(b,lv_color_hex(0x34404d),LV_STATE_PRESSED);
    auto l=lv_label_create(b);lv_label_set_text(l,text);lv_obj_center(l);
    lv_obj_set_style_text_font(l,&font_cjk_24,0);
    lv_obj_set_style_text_color(l,lv_color_hex(0xffd675),0);
    lv_obj_add_event_cb(b,cb,LV_EVENT_SHORT_CLICKED,(void*)(intptr_t)step);
    if(step)lv_obj_add_event_cb(b,cb,LV_EVENT_LONG_PRESSED_REPEAT,(void*)(intptr_t)step);
    return l;
}
static void applyTime(lv_event_t*){
    struct tm t={};t.tm_year=vals[0]-1900;t.tm_mon=vals[1]-1;t.tm_mday=vals[2];
    t.tm_hour=vals[3];t.tm_min=vals[4];time_t v=mktime(&t);
#ifdef ARDUINO
    if(!clockManual(v)){lv_label_set_text(manualTip,trWatch("Mac sync active","电脑校时中"));return;}
#else
    (void)v;
#endif
    dialTick();settingsShow();
}
void settingsEditClock(){
    if(!editor){
        editor=lv_obj_create(nullptr);lv_obj_remove_style_all(editor);
        lv_obj_set_size(editor,466,466);lv_obj_set_style_bg_opa(editor,255,0);
        lv_obj_set_style_bg_color(editor,lv_color_hex(0x05090e),0);
        lv_obj_remove_flag(editor,LV_OBJ_FLAG_SCROLLABLE);
        manualTip=lv_label_create(editor);lv_obj_set_style_text_font(manualTip,&font_cjk_16,0);
        lv_obj_set_style_text_color(manualTip,lv_color_hex(0x91dacb),0);
        lv_obj_align(manualTip,LV_ALIGN_CENTER,0,-145);
        int xs[]={-146,-69,-7,77,139};
        for(int i=0;i<5;i++){
            fields[i]=lv_label_create(editor);lv_obj_set_style_text_font(fields[i],&lv_font_montserrat_24,0);
            lv_obj_set_style_text_color(fields[i],lv_color_hex(0xffffff),0);
            lv_obj_align(fields[i],LV_ALIGN_CENTER,xs[i],-10);
            clockButton(xs[i],-75,i?54:76,"+",adjustTime,i+1);
            clockButton(xs[i],55,i?54:76,"-",adjustTime,-1-i);
        }
        auto colon=lv_label_create(editor);lv_label_set_text(colon,":");
        lv_obj_set_style_text_color(colon,lv_color_hex(0xffffff),0);lv_obj_align(colon,LV_ALIGN_CENTER,108,-10);
        cancelBtn=clockButton(-64,135,116,"",[](lv_event_t*){settingsShow();},0);
        saveBtn=clockButton(64,135,116,"",applyTime,0);
    }
    time_t now=time(nullptr);
    if(now<1704067200)now=savedClock();
    if(now<1704067200)now=1798732800;
    struct tm t;localtime_r(&now,&t);
    vals[0]=t.tm_year+1900;vals[1]=t.tm_mon+1;vals[2]=t.tm_mday;vals[3]=t.tm_hour;vals[4]=t.tm_min;
    lv_label_set_text(manualTip,trWatch("YYYY  MM  DD    /    UTC+8","年  月  日    /    北京时间"));
    lv_label_set_text(saveBtn,trWatch("Save","保存"));lv_label_set_text(cancelBtn,trWatch("Cancel","取消"));
    renderTime();lv_screen_load(editor);
}
void settingsInit() {
    dialScr = lv_screen_active();
    scr = lv_obj_create(nullptr);
    lv_obj_set_size(scr, 466, 466);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_remove_flag(scr,LV_OBJ_FLAG_SCROLLABLE);
    // Keep the bottom gesture separate from the vertical settings list.
    auto back=lv_obj_create(scr);
    lv_obj_remove_style_all(back);
    lv_obj_set_size(back,320,128);
    lv_obj_align(back,LV_ALIGN_BOTTOM_MID,0,0);
    lv_obj_remove_flag(back,LV_OBJ_FLAG_SCROLLABLE);lv_obj_remove_flag(back,LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_flag(back,LV_OBJ_FLAG_CLICKABLE);
    auto pill=lv_label_create(back);
    WatchText::bind(pill,"点按或上滑返回主页");
    lv_obj_set_style_text_font(pill,&font_cjk_16,0);
    lv_obj_set_style_text_color(pill,lv_color_hex(0xffd675),0);
    lv_obj_set_style_bg_color(pill,lv_color_hex(0x242321),0);
    lv_obj_set_style_bg_opa(pill,255,0);
    lv_obj_set_style_radius(pill,26,0);
    lv_obj_set_style_pad_hor(pill,20,0);
    lv_obj_set_style_pad_ver(pill,12,0);
    lv_obj_align(pill,LV_ALIGN_TOP_MID,0,31);
    auto grip=lv_obj_create(back);
    lv_obj_remove_style_all(grip);
    lv_obj_remove_flag(grip,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(grip,72,5);lv_obj_align(grip,LV_ALIGN_BOTTOM_MID,0,-20);
    lv_obj_set_style_bg_color(grip,lv_color_hex(0xaaaaaa),0);
    lv_obj_set_style_bg_opa(grip,255,0);lv_obj_set_style_radius(grip,3,0);
    lv_obj_add_event_cb(back,backCb,LV_EVENT_CLICKED,nullptr);
    lv_obj_add_event_cb(back,[](lv_event_t* e){
        auto in=lv_indev_active();
        if(in && lv_indev_get_gesture_dir(in)==LV_DIR_TOP){
            lv_event_stop_bubbling(e);lv_indev_wait_release(in);backCb(e);
        }
    },LV_EVENT_GESTURE,nullptr);

    lv_obj_t* title = lv_label_create(scr);
    WatchText::bind(title, "设置");
    lv_obj_set_style_text_font(title, &font_cjk_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 30);

    cont = lv_obj_create(scr);
    lv_obj_set_size(cont, 466, 258);
    lv_obj_align(cont, LV_ALIGN_BOTTOM_MID, 0, -128);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 12, 0);
    lv_obj_set_style_pad_row(cont, 8, 0);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_bottom(cont, 6, 0);
    lv_obj_set_style_pad_top(cont, 18, 0);
    lv_obj_set_scroll_dir(cont, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(cont, LV_SCROLLBAR_MODE_OFF);

    const Settings& s = settingsGet();

    lv_obj_t* r=row(cont,"语言",false);
    langVal=rowValue(r,trWatch("English","中文"));
    lv_obj_set_style_text_color(langVal,lv_color_hex(0xffd675),0);
    lv_obj_add_event_cb(r,languageClick,LV_EVENT_CLICKED,nullptr);
    r=row(cont,"声音",false);
    SoundPage::summary=rowValue(r,"");
    lv_obj_add_event_cb(r,[](lv_event_t*){settingsSounds();},LV_EVENT_CLICKED,nullptr);
    for(int i=0;i<2;i++){
        auto line=row(cont,i?"电池常亮 >20%":"USB 常亮",false);
        auto sw=switchList[4+i]=lv_switch_create(line);
        lv_obj_set_size(sw,60,34);
        lv_obj_set_style_bg_color(sw,lv_color_hex(0x229c84),uint32_t(LV_PART_INDICATOR)|uint32_t(LV_STATE_CHECKED));
        lv_obj_align(sw,LV_ALIGN_RIGHT_MID,0,0);
        if(i?s.batteryAlways:s.usbAlways)lv_obj_add_state(sw,LV_STATE_CHECKED);
        lv_obj_add_event_cb(line,switchRow,LV_EVENT_CLICKED,sw);
        lv_obj_add_event_cb(sw,switchCb,LV_EVENT_VALUE_CHANGED,(void*)(intptr_t)(4+i));
    }
    r = row(cont, "皮肤", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, skinCb, LV_EVENT_CLICKED, nullptr);
    skinVal = rowValue(r, themeGet(themeCurrent())->name);



    const char* swNames[] = {"待机动画", "新年模式", "状态动画", "电池省电"};
    for (int i = 0; i < 4; i++) {
        r = row(cont, swNames[i], false);
        lv_obj_t* sw = switchList[i]=lv_switch_create(r);
        lv_obj_set_style_bg_color(sw,lv_color_hex(0x229c84),uint32_t(LV_PART_INDICATOR)|uint32_t(LV_STATE_CHECKED));
        lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
        bool on = i == 0 ? s.standby_anim : i == 1 ? s.newyear : i == 2 ? s.breath : s.eco;
        if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
        lv_obj_add_event_cb(r,switchRow,LV_EVENT_CLICKED,sw);
        lv_obj_add_event_cb(sw, switchCb, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)i);
    }

    auto cityRow=row(cont,"",false);
    cityName=lv_obj_get_child(cityRow,0);
    cityVal=rowValue(cityRow,"");
    lv_obj_set_style_text_color(cityVal,lv_color_hex(0xffd675),0);
    lv_obj_add_event_cb(cityRow,[](lv_event_t*){
        if(lv_tick_get()-showMs<180)return;
        int next=(calendarCity()+1)%(calendarPlace()[0]?4:3);
        if(!calendarSelectCity(next))lv_label_set_text(cityVal,trWatch("Retry","请重试"));
        else lv_label_set_text(cityVal,calendarCityLabel());
    },LV_EVENT_CLICKED,nullptr);
    batVal=rowValue(row(cont,"电池状态",false),"");
    clockVal=rowValue(row(cont,"时钟来源",false),"");
    r=row(cont,"离线校时",false);rowValue(r,"点击设置");
    lv_obj_add_event_cb(r,[](lv_event_t*){if(lv_tick_get()-showMs>180)settingsEditClock();},LV_EVENT_CLICKED,nullptr);
    napVal=rowValue(row(cont,"累计浅睡",false),"");
    r = row(cont, "新年预览", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, nyPreviewCb, LV_EVENT_CLICKED, nullptr);
    rowValue(r, "点击预演");

    r = row(cont, "WiFi 配网", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, wifiRowCb, LV_EVENT_CLICKED, nullptr);
    rowValue(r, "按需门户");

    r = row(cont, "手势速查", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, coachCb, LV_EVENT_CLICKED, nullptr);
    rowValue(r, "查看");

    r = row(cont, "亮度", false);
    lv_obj_t* sl = lightSlider=lv_slider_create(r);
    lv_obj_set_width(sl, 160);
    lv_slider_set_range(sl, 1, 100);  // AMOLED 夜间下限 1
    lv_slider_set_value(sl, s.brightness, LV_ANIM_OFF);
    lv_obj_align(sl, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_event_cb(sl, sliderCb, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(sl, sliderCb, LV_EVENT_RELEASED, nullptr);

    r = row(cont, "待机等待", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, waitCb, LV_EVENT_CLICKED, nullptr);
    waitVal = rowValue(r, "60s");

    r = row(cont, "待机时长", false);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, offCb, LV_EVENT_CLICKED, nullptr);
    offVal = rowValue(r, "300s");

    r = row(cont, "链路状态", false);
    linkVal = rowValue(r, "OFFLINE");

    r = row(cont, "固件版本", true);
    fwVal = rowValue(r, "");
    r = row(cont, "序列号", true);
    serialVal = rowValue(r, "");
    r = row(cont, "主人", true);
    ownerVal = rowValue(r, "");
    r = row(cont, "MAC", true);
#ifdef ARDUINO
    rowValue(r, WiFi.macAddress().c_str());
#else
    rowValue(r, "SIM-000000");
#endif
    r = row(cont, "桥接状态", true);
    bridgeVal = rowValue(r, "OFFLINE");

    lv_obj_t* hint = lv_label_create(cont);
    WatchText::bind(hint, "BOOT 短按主页 · 长按说话 · PWR 取消录音");
    lv_obj_set_style_text_font(hint, &font_cjk_16, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(0xaaaaaa), 0);
    lv_obj_set_width(hint, 310);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);

    settingsRefreshValues();
}

void settingsExternal(){
    auto& s=settingsGet();
    bool on[]={s.standby_anim,s.newyear,s.breath,s.eco,s.usbAlways,s.batteryAlways};
    for(int i=0;i<6;i++)lv_obj_set_state(switchList[i],LV_STATE_CHECKED,on[i]);
    lv_slider_set_value(lightSlider,s.brightness,LV_ANIM_OFF);
    WatchText::refresh();
    if(SoundPage::screen)SoundPage::refresh();
    lv_label_set_text(langVal,trWatch("English","中文"));
    settingsRefreshValues();
    dialRefreshState();
}
void settingsRefreshValues() {
    const Settings& s = settingsGet();
    char b[16];
    snprintf(b, sizeof(b), "%us", (unsigned)s.standby_wait_s);
    lv_label_set_text(waitVal, b);
    snprintf(b, sizeof(b), "%us", (unsigned)s.screen_off_s);
    lv_label_set_text(offVal,s.standby_anim?b:"--");
    lv_label_set_text(skinVal, themeGet(themeCurrent())->name);
    const Meta& m = metaGet();
    lv_label_set_text(fwVal, WATCH_NAME " 1.1-RC1");SoundPage::refreshSummary();
#ifdef ARDUINO
    int pct=powerBattPercent();
    if(pct>=0)lv_label_set_text_fmt(batVal,"%d%%  %dmV",pct,(int)powerBattVoltageMv());
    else lv_label_set_text(batVal,"--");
    lv_label_set_text(clockVal,clockLabel());
    unsigned secs=napSeconds();
    lv_label_set_text_fmt(napVal,"%uh %um %us",secs/3600,secs/60%60,secs%60);
#else
    lv_label_set_text(batVal,"78%  4010mV");lv_label_set_text(clockVal,"RTC");lv_label_set_text(napVal,"1h 08m 03s");
#endif
    lv_label_set_text(serialVal, m.serial);
    lv_label_set_text(ownerVal, m.owner);
    lv_label_set_text(cityName,trWatch("Weather city","天气城市"));
    lv_label_set_text(cityVal,calendarCityLabel());
    settingsSetLink(dialLinkText());
}

void settingsSetWifiPortalCb(void (*cb)()) { wifiPortalCb = cb; }

void settingsScrollBottom() { lv_obj_scroll_to_y(cont, LV_COORD_MAX, LV_ANIM_OFF); }

void settingsScrollTo(int y) { lv_obj_scroll_to_y(cont, y, LV_ANIM_OFF); }

void settingsSetLink(const char* link) {
    if(!strcmp(link,"OFFLINE"))link=trWatch("Offline","已离线");
    lv_label_set_text(linkVal, link);
    lv_label_set_text(bridgeVal, link);
}

void settingsShow() { showMs = lv_tick_get(); settingsRefreshValues(); lv_screen_load(scr); }
void settingsHide() {
    lv_screen_load(dialScr);
    settingsRefreshValues();
    dialApplyTheme(themeCurrent());
}
bool settingsActive() { return lv_screen_active() == scr || lv_screen_active()==SoundPage::screen || (editor && lv_screen_active()==editor); }