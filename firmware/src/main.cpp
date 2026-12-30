#include <esp_bt.h>
#include "voice.h"
#include "battery_sleep.h"
#include "offline_policy.h"
#include <WiFi.h>
#include "clock_guard.h"
#include "watch_i18n.h"
#include <esp_system.h>
LV_FONT_DECLARE(font_cjk_16)
#include <Arduino.h>
#include "debug_io.h"
#include "watch_profile.h"
#include <sys/time.h>
#include <cstring>
#ifdef QW_DEBUG
#include "tusb.h"
#endif
#include "display.h"
#include "usb_transport.h"
#include "wifi_transport.h"
#include "ble_transport.h"
#include "ui_dial.h"
#include "ui_standby.h"
#include "ui_themewall.h"
#include "theme.h"
#include "assets_pack.h"
#include "ui_settings.h"
#include "settings_store.h"
#include "power_policy.h"
#include "power_axp.h"
#include "ui_boot.h"
#include "meta_store.h"
#include "ui_newyear.h"
#include "ui_coach.h"
#include "newyear_window.h"

static UsbTransport usb;
static WifiTransport wifi;
static BleTransport ble;
static Frame last;
static uint32_t lastFrameMs = 0;
static uint32_t lastTickMs = 0;
static int tapCount = 0;
static uint32_t standbyEnterMs = 0;
static bool sleeping = false;
static bool everFrame = false;
static bool lastLinkDown = false;
static uint32_t physDownSince = 0;
static bool bootPrev = false;
static uint32_t bootMs = 0, keyMs = 0;

// R2：BOOT/PWR 短按=回主页（任何页面）；PWR 长按 4s 硬件关机由 AXP OFFLEVEL 承担
static void goHome() {
    sleeping = false;
    displaySetSleep(false);
    displaySetBrightness(settingsGet().brightness);
    if (standbyActive()) standbyHide();
    if (themeWallActive()) themeWallHide();
    if (settingsActive()) settingsHide();
    if (coachActive()) coachHide();
    if (newyearPreviewActive()) newyearExitToDial();
    else if (newyearScreenActive()) { newyearSuppress(); newyearHide(); }  // 物理键优先于新年页
    dialApplyTheme(themeCurrent());
    tapCount = 0;
}
static lv_obj_t* dialScreen = nullptr;

static bool swiped=false,manualIdle=false;
static void gestureCb(lv_event_t*) {
    if(swiped || sleeping || voiceBusy() || lv_screen_active()!=dialScreen)return;
    auto d=lv_indev_get_gesture_dir(lv_indev_active());
    swiped=true;tapCount=0;
    if(d==LV_DIR_TOP || (dialPage()==7 && d==LV_DIR_BOTTOM)){
        lv_indev_wait_release(lv_indev_active());dialMessages();return;
    }
    if(d==LV_DIR_BOTTOM){lv_indev_wait_release(lv_indev_active());settingsShow();return;}
    if(d==LV_DIR_LEFT||d==LV_DIR_RIGHT)dialSwipe(d==LV_DIR_LEFT?-1:1,0);
}
static QState shown = ST_OFFLINE;
static uint8_t shownSessCount = 0xFF;
static uint8_t shownSessStates[8] = {0};

// 解析 "2026-12-28T16:00:00+08:00" → epoch 秒（含时区偏移）
static bool syncTime(const char* iso) {
    int Y, M, D, h, m, s, oh, om;
    char sign;
    if (sscanf(iso, "%d-%d-%dT%d:%d:%d%c%d:%d",
               &Y, &M, &D, &h, &m, &s, &sign, &oh, &om) != 9) return false;
    if(Y<2024 || Y>2099 || M<1 || M>12 || D<1 || D>31 || h<0 || h>23 || m<0 || m>59 || s<0 || s>59 ||
       (sign!='+' && sign!='-') || oh<0 || oh>14 || om<0 || om>59)return false;
    struct tm t = {};
    t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D;
    t.tm_hour = h; t.tm_min = m; t.tm_sec = s;
    // 链接用的 newlib 变体无 timegm：临时 TZ=UTC0 让 mktime 按 UTC 解释 tm
    setenv("TZ", "UTC0", 1);
    tzset();
    time_t utc = mktime(&t);
    setenv("TZ", "CST-8", 1);
    tzset();
    if(t.tm_mday!=D || t.tm_mon!=M-1)return false;
    int off = (oh * 3600 + om * 60) * (sign == '-' ? -1 : 1);
    struct timeval tv = { .tv_sec = utc - off, .tv_usec = 0 };
    settimeofday(&tv, nullptr);
    clockHostSync();
    newyearMarkSynced();
    return true;
}

#include "chime.h"
static bool requestPreview(int index){
    static uint32_t lastPreview=0;
    if(sleeping || voiceBusy() || (lastPreview && millis()-lastPreview<1200))return false;
    lastPreview=millis();
    return previewCue(static_cast<Cue>(index));
}
#include "pref_protocol.h"
void setup() {
    Serial.setRxBufferSize(2048);
    Serial.begin(115200);
    Serial.setTxTimeoutMs(35);
    pinMode(0, INPUT_PULLUP);  // BOOT 键 GPIO0（R2 短按回主页）
    wifi.begin();
    ble.begin();
    settingsSetWifiPortalCb([]() { wifi.startPortal(); });
    delay(2000);
    if (!assetsPackInit()) DBG_PRINTLN("assets pack init failed (placeholders)");
    setenv("TZ", "CST-8", 1);  // 中国标准时间，无夏令时
    tzset();
    displayInit();
    powerInit();
    clockService();
    themeNvsInstall();
    themeInit();
    settingsNvsInstall();
    settingsLoad();
    displaySetBrightness(settingsGet().brightness);
    dialInit();
    standbyInit();
    dialBindIdle([](){
        if(swiped||sleeping||voiceBusy()||standbyActive())return;
        tapCount=0;manualIdle=true;standbyEnterMs=millis();standbyShow();
    });
    themeWallInit();
    settingsInit();
    settingsSetLink("OFFLINE");
    newyearInit();
    coachInit();
    dialScreen = lv_screen_active();
    lv_obj_add_event_cb(dialScreen, gestureCb, LV_EVENT_GESTURE, nullptr);
    voiceInit();
    bootInit();
    bootShow();
}

static int battery=-1;
static bool plugged=false;
static void pollPower(){
    static uint32_t last=0,hideAt=0;
    static uint8_t warned=0;
    static lv_obj_t* alert=nullptr;
    if(alert && hideAt && (int32_t)(millis()-hideAt)>=0){lv_obj_add_flag(alert,LV_OBJ_FLAG_HIDDEN);hideAt=0;}
    if(last && millis()-last<5000)return;
    last=millis();battery=powerBattPercent();plugged=powerPlugged();
    dialBattery(battery,plugged,powerCharging());
    if(plugged||battery>=24){warned=0;if(alert)lv_obj_add_flag(alert,LV_OBJ_FLAG_HIDDEN);return;}
    if(battery<0||sleeping||voiceBusy())return;
    int level=battery<=10?2:battery<=20?1:0;
    if(level<=warned)return;
    warned=level;
    if(!alert){
        alert=lv_label_create(lv_layer_top());lv_obj_align(alert,LV_ALIGN_CENTER,0,-128);
        lv_obj_set_style_text_font(alert,&font_cjk_16,0);
        lv_obj_set_style_bg_color(alert,lv_color_hex(0x301b14),0);
        lv_obj_set_style_bg_opa(alert,255,0);lv_obj_set_style_radius(alert,16,0);
        lv_obj_set_style_pad_all(alert,10,0);
    }
    lv_obj_set_style_text_color(alert,lv_color_hex(level==2?0xff7965:0xffcd68),0);
    lv_label_set_text_fmt(alert,trWatch("Low battery  %d%%","电量低  %d%%"),battery);
    lv_obj_remove_flag(alert,LV_OBJ_FLAG_HIDDEN);hideAt=millis()+5500;
}
void loop() {
    if (bootActive()) {
        bootTick();
        lv_timer_handler();
        delay(2);
        return;
    }
    // M3 选路：USB > WiFi > BLE（谁有帧服务谁）
    if(sleeping)displayPollWake();
    ble.tick();
    if(!voiceBusy())pollPower();
    Frame f;
    LinkType got = LINK_NONE;
    // CDC can retain DTR after a battery-powered unplug. Sample VBUS
    // on the main loop only. A new valid USB frame always wins this tick.
    static uint32_t checkedAt=0;
    bool lost=false;
    if(usbPriority().active() && millis()-checkedAt>=500){
        checkedAt=millis();
        lost=powerOnline() && !powerPlugged();
    }
    usbPriority().tick(millis(),tud_cdc_connected(),lost,voiceBusy());
    if (usb.poll(f)) { usbPriority().accept(millis()); got = LINK_USB; }
    else if (!voiceRecording() && (!dbgOn() || !everFrame || millis()-lastFrameMs>15000) && wifi.poll(f)) got = LINK_WIFI;
    else if (ble.poll(f)) got = LINK_BLE;
    static LinkType source=LINK_NONE;
    static uint32_t testWake=0;
    if (got != LINK_NONE) {
        source=got;
        dialSetLink(got == LINK_USB ? "USB" : got == LINK_WIFI ? "WiFi" : "BLE");
        if (got == LINK_BLE) {
            ble.notifyAck(f.frame_id);
            f.has_meta=false;f.team_count=0;f.wx7[0]=0;
        }
#ifdef QW_DEBUG
        DBG_PRINT("[dbg] frame ok state=%d id=%u\n", (int)f.state, f.frame_id);
#endif
        bool newBridge=!everFrame || f.frame_id<=last.frame_id || got!=LINK_USB || !last.tasks.present;
        bool moreDone=f.today_done>last.today_done;
        last = f;
        lastFrameMs = millis();
        everFrame = true;
        const time_t priorClock=time(nullptr);
        if (f.generated_at[0]) syncTime(f.generated_at);
        if(got==LINK_USB && f.gift[0])Serial.printf("GIFT ok=%d\n",calendarGift(f.gift));
        int applied=0;
        if(got==LINK_USB && f.pref[0]){
            applied=!voiceBusy() && (!strncmp(f.pref,"pair=",5)?ble.configure(f.pref+5):applyPreference(f.pref))?1:-1;
            if(applied==1 && strncmp(f.pref,"preview=",8)){
                if(!sleeping)displaySetBrightness(settingsGet().brightness);
                settingsExternal();
            }
        }
        if(f.wx7[0])calendarWeather(f.wx7);
        if((got==LINK_USB || (got==LINK_BLE && strcmp(f.voice,"loopcheck") && strcmp(f.voice,"native"))) && f.voice[0] && (!sleeping || !strcmp(f.voice,"ready")))voiceHost(f.voice);
        if(!voiceBusy() && got==LINK_USB && f.test_view[0]){
            const char *v=f.test_view;
            testWake=millis();
            if(!strcmp(v,"home")) goHome();
            else if(!strcmp(v,"sounds"))settingsSounds();
            else if(!strcmp(v,"editclock"))settingsEditClock();
            else if(!strcmp(v,"screenoff")){sleeping=true;displaySetSleep(true);displaySetBrightness(0);testWake=millis()-400;}
            else if(!strcmp(v,"messages") && lv_screen_active()==dialScreen)dialMessages();
            else if(!strcmp(v,"next") && (lv_screen_active()==dialScreen || newyearScreenActive()))dialSwipe(-1,0);
            else if(!strcmp(v,"tap") && newyearScreenActive())calendarTap(160);
            else if(!strcmp(v,"weather") && newyearScreenActive())calendarTap(340);
            else if(!strcmp(v,"idle") && lv_screen_active()==dialScreen) {standbyEnterMs=millis();standbyShow();}
            else if(!strcmp(v,"settings") && lv_screen_active()==dialScreen)settingsShow();
        }
        if(got==LINK_USB && Serial.availableForWrite()>0) {
            Serial.printf("BSI %s id=%u s=%d wx=%d fpsTotal=%u tp=%d pm=%d heap=%u ps=%u up=%u lang=%d page=%d party=%d bat=%d vbus=%d rtc=%d reset=%d wait=%d off=%d anim=%d epoch=%lld saved=%lld asleep=%d eco=%d naps=%u secs=%u errs=%u mv=%d chg=%d rec=%d busy=%d fw=1.1-RC1 clock=%s city=%d profile=" WATCH_NAME "Watch-USB bt_on=%d before=%lld\n",
                WATCH_KEY,(unsigned)f.frame_id,(int)f.state,calendarSavedDay(),displayFrames(),touchReady(),powerOnline(),
                (unsigned)ESP.getFreeHeap(),(unsigned)ESP.getFreePsram(),(unsigned)millis(),settingsGet().chinese,
                standbyActive()?4:settingsActive()?5:coachActive()?6:dialPage(),calendarCelebrating(),battery,plugged,clockProbe(),esp_reset_reason(),settingsGet().standby_wait_s,settingsGet().screen_off_s,settingsGet().standby_anim,(long long)time(nullptr),(long long)savedClock(),sleeping,settingsGet().eco,napCount(),napSeconds(),napErrors(),(int)powerBattVoltageMv(),powerCharging(),voiceRecording(),voiceBusy(),clockLabel(),calendarCity(),esp_bt_controller_get_status()==ESP_BT_CONTROLLER_STATUS_ENABLED,(long long)priorClock);
            const auto& p=settingsGet();
            Serial.printf("PREFS %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %s\n",
                (unsigned)f.frame_id,applied,p.chinese,p.brightness,p.usbAlways,p.batteryAlways,
                p.standby_wait_s,p.standby_anim,p.screen_off_s,p.breath,p.eco,p.volume,p.alerts,
                p.quietNight,themeCurrent(),calendarCity(),calendarCity()==3?calendarPlace():"-");
        DBG_PRINT("DISPLAY usb=%d battery=%d keep=%d volume=%d alerts=%d quiet=%d\n",
            settingsGet().usbAlways,settingsGet().batteryAlways,keepDisplayOn(settingsGet(),plugged,battery),
            settingsGet().volume,settingsGet().alerts,settingsGet().quietNight);
        }
        DBG_PRINT("TASKS count=%u pin=%u unread=%u\n",f.tasks.count,dialPinned(),dialUnread());
        if (f.has_meta) metaSet(f.meta_owner, f.meta_serial, f.meta_fw);
        metaSetTeam(f.team, f.team_count);
        dialSetCron(f.cron_fail);
        dialTasks(f.tasks,newBridge,moreDone);
        dialSetDone(f.today_done);
        bool sessChanged = f.session_count != shownSessCount ||
                           memcmp(f.session_states, shownSessStates, f.session_count) != 0;
        if (f.state != shown || sessChanged) {
            shown = f.state;
            shownSessCount = f.session_count;
            memcpy(shownSessStates, f.session_states, f.session_count);
            dialSetSessions(f.session_count, f.session_states);
            dialSetState(shown);


        }
    }
    uint32_t now = millis();
    static bool held=false;
    static uint32_t downAt=0;
    static bool manualSleep=false;
    if(now-bootMs>=25){
        bootMs=now;
        bool b=digitalRead(0)==LOW;
        if(b && !bootPrev){
            downAt=now;held=false;testWake=now;manualSleep=false;
            if(sleeping || standbyActive())goHome();
        }
        if(b && !held && now-downAt>=450){
            held=true;testWake=now;
            if(!voiceBusy()){goHome();voiceStart();}
        }
        if(!b && bootPrev && !held && now-downAt>=35){goHome();testWake=now;}
        bootPrev=b;
    }
    bool cancel=false;
    if(now-keyMs>=70){
        keyMs=now;
        if(powerKeyShortPressed()){
            if(voiceBusy()){cancel=true;testWake=now;}
            else if(sleeping||standbyActive()){manualSleep=false;goHome();testWake=now;}
            else{manualSleep=true;sleeping=true;displaySetSleep(true);displaySetBrightness(0);}
        }
    }
    if(manualSleep&&displayRawTouchMs() && now-displayRawTouchMs()<120){manualSleep=false;goHome();testWake=now;}
    voiceTick(bootPrev,cancel);
    if(voiceBusy()){testWake=millis();tapCount=0;lv_timer_handler();delay(2);return;}
    wifi.processPortal();
    // Non-USB frames remain live independently of the CDC port.
    bool linkDown=everFrame && source==LINK_USB && !dbgOn() && now-lastFrameMs>5000;
    bool stale=everFrame && now-lastFrameMs>15000;
    static bool lastStale=false;
    if(linkDown!=lastLinkDown){dialSetLinkGray(linkDown);lastLinkDown=linkDown;}
    if(stale!=lastStale){dialSetLinkOfflineOnly(stale);lastStale=stale;}
    QState effective=linkDown||stale?ST_OFFLINE:shown;
    static QState previousState=ST_OFFLINE;
    static LinkType previousLink=LINK_NONE;
    if(previousState!=effective||source!=previousLink){
        if(previousState!=effective)standbySetState(effective);
        settingsSetLink(dialLinkText());
        previousState=effective;previousLink=source;
    }
    // 手势：三击 600ms 内开设置页；长按 1s 主题墙别名；swipe=长 press 不计 tap；
    // 墙/设置/待机页内点选不计 tap（互斥）
    uint32_t touchMs = displayLastTouchMs();
    static uint32_t pressStart = 0, firstTapMs = 0;
    static bool prevPr = false, longFired = false;
    bool pr = displayTouchPressed();
    bool onDial = lv_screen_active()==dialScreen && !sleeping;  // 已开设置/墙/待机不叠 tap
    if (pr && !prevPr) { pressStart = now; longFired = !onDial; }
    if (!pr && prevPr && onDial && !swiped && !longFired && now - pressStart < 250) {
        if(dialPage()==1)tapCount=0;
        else if (dialUndoActive()) tapCount=0;  // Only the undo label handles reversal.
        else {
            if (now - firstTapMs > 600) { tapCount = 1; firstTapMs = now; }
            else tapCount++;
            if (tapCount >= 3) { tapCount = 0; settingsShow(); }
        }
    }
    if (pr && !swiped && !longFired && now - pressStart >= 1000 && onDial && dialPage()!=1) {
        longFired = true;
        tapCount = 0;
        themeWallShowFrom(0);  // 入口栈：P0 长按进→返回回 P0
    }
    if(!pr)swiped=false;
    prevPr = pr;
    // 电源策略：待机动画关 → 等待期满直接息屏；息屏中触摸唤醒
    const bool always=keepDisplayOn(settingsGet(),plugged,battery);
    static bool wasAlways=false;
    if(wasAlways && !always && !sleeping)testWake=now;
    wasAlways=always;
    if(always && !manualSleep && !sleeping && !standbyActive() && !newyearPreviewActive()
       && lv_screen_active()!=dialScreen && min(now-displayRawTouchMs(),now-testWake)>=uint32_t(settingsGet().standby_wait_s)*1000){
        goHome();testWake=now;
    }
    if(!standbyActive())manualIdle=false;
    PolicyAction act = manualIdle && always ? POL_NONE : policyNext(settingsGet(), standbyActive(), sleeping,
                                  newyearPreviewActive() ? 0 : min(now - displayRawTouchMs(), now - testWake),
                                  standbyActive() ? now - standbyEnterMs : 0,always,manualSleep);
    if (act == POL_STANDBY) { if(newyearScreenActive()){newyearExitToDial();dialHome();} standbyEnterMs = now; standbyShow(); }
    else if (act == POL_SLEEP) { if(standbyActive())standbyHide();sleeping = true; displaySetSleep(true); displaySetBrightness(0); }
    else if (act == POL_WAKE) { if(standbyActive())standbyHide();sleeping = false; displaySetSleep(false); displaySetBrightness(settingsGet().brightness); }
    if (standbyActive() && (int32_t)(touchMs-standbyEnterMs)>0){
        if(lv_indev_get_next(nullptr))lv_indev_wait_release(lv_indev_get_next(nullptr));
        standbyHide();tapCount=0;testWake=now;
    }
    if (now - lastTickMs >= 1000) {
        lastTickMs = now;
        clockService();
        if(!sleeping){
            if(settingsActive())settingsRefreshValues();
            if(standbyActive())standbyTick();else dialTick();
            if(newyearScreenActive())newyearTick();
        }
    }
    static uint32_t darkAt=0;
    if(!sleeping)darkAt=0;
    else if(!darkAt)darkAt=millis();
    else if(millis()-darkAt>3000){
        darkAt=millis();
        IdleConditions gate{settingsGet().eco,sleeping,battery>=0,powerPlugged(),dbgOn(),voiceBusy(),wifi.portalActive(),ble.connected()||WiFi.status()==WL_CONNECTED};
        if(gate.mayNap()){
            if(batteryNap(ble,wifi)){manualSleep=false;goHome();testWake=millis();dialTick();}
            darkAt=millis();
        }
    }
    if(!sleeping)lv_timer_handler();
    delay(sleeping?25:2);
}
