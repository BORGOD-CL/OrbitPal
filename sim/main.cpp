// Qoder Watch P0 表盘 PC 模拟器：复用固件真实 ui_dial.cpp / frame_parse.cpp，
// SDL 窗口 466×466，五种状态各截一张 PNG 到 data/screenshots/。
#include <lvgl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include "ui_dial.h"
#include "ui_voice.h"
#include "ui_standby.h"
#include "ui_themewall.h"
#include "theme.h"
#include "assets_pack.h"
#include "ui_settings.h"
#include "ui_boot.h"
#include "ui_newyear.h"
#include "ui_coach.h"
#include "display.h"
#include "settings_store.h"
#include "power_policy.h"
#include "frame_parse.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// 固定 mock 时间 2026-12-28T16:00:00+08:00（周一）= epoch 1798444800，保证截图可复现。
// 链接期覆盖 libc 的 time()：静态链入的 LVGL/固件代码对 time 的引用都绑定到这里。
static time_t simNow = 1798444800;
extern "C" time_t time(time_t* out) {
    if (out) *out = simNow;
    return simNow;
}

static void refresh(int frames) {
    for (int i = 0; i < frames; i++) {
        lv_tick_inc(16);
        lv_timer_handler();
    }
}

// sim 内存 backend（持久化跨重启由 native 文件 backend 单测覆盖）
static char simSetStore[64];
static int simSetRead(char* b, int cap) {
    strncpy(b, simSetStore, cap - 1);
    b[cap - 1] = 0;
    return (int)strlen(b);
}
static int simSetWrite(const char* b, int len) {
    memcpy(simSetStore, b, len);
    simSetStore[len] = 0;
    return len;
}
static char simStore[16];
static int simRead(char* b, int cap) {
    strncpy(b, simStore, cap - 1);
    b[cap - 1] = 0;
    return (int)strlen(b);
}
static int simWrite(const char* b, int len) {
    memcpy(simStore, b, len);
    simStore[len] = 0;
    return len;
}

static void shoot(const char* prefix, const char* state) {
    char path[128];
    snprintf(path, sizeof(path), "data/screenshots/%s%s.png", prefix, state);
    lv_draw_buf_t* snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
    if (!snap) {
        fprintf(stderr, "snapshot failed for %s\n", state);
        exit(1);
    }
    uint32_t w = snap->header.w, h = snap->header.h;
    // LVGL9 的 RGB888 内存为 BGR 字节序，stb 按 RGB 写 → 逐像素交换 R/B
    for (uint32_t y = 0; y < h; y++) {
        uint8_t* row = snap->data + y * snap->header.stride;
        for (uint32_t x = 0; x < w; x++) {
            uint8_t t = row[x * 3];
            row[x * 3] = row[x * 3 + 2];
            row[x * 3 + 2] = t;
        }
    }
    int ok = stbi_write_png(path, w, h, 3, snap->data, snap->header.stride);
    lv_draw_buf_destroy(snap);
    if (!ok) {
        fprintf(stderr, "png write failed: %s\n", path);
        exit(1);
    }
    printf("saved %s (%ux%u)\n", path, w, h);
}

int main(int argc, char** argv) {
    setenv("TZ", "CST-8", 1);
    tzset();
    if (!assetsPackInit()) { fprintf(stderr, "assets pack init failed\n"); return 2; }

    lv_init();
    lv_display_t* disp = lv_sdl_window_create(466, 466);
    lv_sdl_window_set_title(disp, "Qoder Watch P0 Sim");
    // SDL 驱动会注册 SDL_GetTicks 为 tick 源（实时钟）→ sim 快循环下 anim 冻帧；
    // 收回手动 tick 源保证确定性快进
    lv_tick_set_cb(nullptr);
    if(argc>1 && std::string(argv[1])=="duo")themeInit();
#ifdef WATCH_CODEX
    bool preview=argc>1 && std::string(argv[1])=="codex-idle";
    if(preview){themeInit();themeSetCurrent(8);}
#endif
    dialInit();
    refresh(10);
#ifdef WATCH_CODEX
    if(preview){
        if(!dialPortrait() || themeCurrent()!=8)return 7;
        dialSetState(ST_IDLE);refresh(4);shoot("codex_","home");
        standbyInit();standbyShow();standbySetState(ST_IDLE);
        for(int i=0;i<100;i++){
            char n[12];snprintf(n,sizeof n,"%03d",i);
            refresh(3);shoot("orbit_",n);
        }
        standbyHide();themeSetCurrent(0);dialApplyTheme(0);
        return themeCurrent()==0?0:8;
    }
#endif

    if(argc>1 && std::string(argv[1])=="duo"){
        VoicePanel panel{};panel.init();standbyInit();themeWallInit();settingsInit();newyearInit();coachInit();bootInit();
        static int delta=0,step=0;
        auto pointer=lv_indev_create();
        lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t *d){
            d->point.x=233+delta*(step-4)*23; d->point.y=233;
            d->state=step<9?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
            if(step<9)step++;
        });
        step=9;
        lv_obj_add_event_cb(lv_screen_active(),[](lv_event_t*){
            auto dir=lv_indev_get_gesture_dir(lv_indev_active());
            if(dir==LV_DIR_LEFT||dir==LV_DIR_RIGHT)dialSwipe(dir==LV_DIR_LEFT?-1:1,0);
        },LV_EVENT_GESTURE,nullptr);
        auto swipe=[](int dir,int expected){
            delta=dir;step=0;refresh(55);fprintf(stderr,"dir %d page %d expected %d\n",dir,dialPage(),expected);
            if(dialPage()!=expected){fprintf(stderr,"swipe failed %d -> %d\n",dialPage(),expected);exit(2);}
        };
        for(int lang=0;lang<2;lang++){
            auto prefix=lang?"zh_":"en_";
            if(lang)settingsToggleLanguage();
            settingsShow();refresh(30);shoot(prefix,"settings");settingsSounds();refresh(10);shoot(prefix,"sounds");settingsShow();settingsScrollTo(300);refresh(8);shoot(prefix,"power");settingsScrollTo(1080);refresh(10);shoot(prefix,"about");settingsEditClock();refresh(8);shoot(prefix,"clock");settingsShow();settingsScrollTo(0);refresh(24);
            auto pointer=lv_indev_create();
            lv_indev_set_type(pointer,LV_INDEV_TYPE_POINTER);
            static int y;
            lv_indev_set_read_cb(pointer,[](lv_indev_t*,lv_indev_data_t* data){
                data->point.x=233;data->point.y=abs(y);
                data->state=y>0?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
            });
            for(int v:{436,415,380,335,290,-290}){y=v;refresh(3);}
            if(settingsActive()){fprintf(stderr,"up gesture failed\n");exit(2);}
            settingsShow();refresh(32);
            for(int v:{400,-400}){y=v;refresh(3);}
            if(settingsActive()){fprintf(stderr,"tap failed\n");exit(2);}
            lv_indev_delete(pointer);
            puts("settings swipe and tap passed");
            static int tx=0,ty=0;static bool pressed=false;
            auto tester=lv_indev_create();
            lv_indev_set_type(tester,LV_INDEV_TYPE_POINTER);
            lv_indev_set_read_cb(tester,[](lv_indev_t*,lv_indev_data_t* data){
                data->point.x=tx;data->point.y=ty;
                data->state=pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
            });
            auto click=[](int x,int y){tx=x;ty=y;pressed=true;refresh(5);pressed=false;refresh(12);};
            settingsShow();settingsScrollTo(0);refresh(35);
            click(346,244);click(346,304);
            if(settingsGet().usbAlways || !settingsGet().batteryAlways){fprintf(stderr,"Display toggles failed\n");exit(2);}
            click(346,244);click(346,304);
            click(140,244);click(140,304);
            if(settingsGet().usbAlways || !settingsGet().batteryAlways)exit(9);
            click(140,244);click(140,304);
            if(!settingsGet().usbAlways || settingsGet().batteryAlways)exit(10);
            click(233,184);refresh(12);
            click(122,109);
            if(settingsGet().volume!=0){fprintf(stderr,"Mute failed\n");exit(2);}
            click(233,109);
            if(settingsGet().volume!=1){fprintf(stderr,"Soft failed\n");exit(2);}
            click(344,109);
            for(int i=0;i<5;i++)click(352,158+i*48);
            if(settingsGet().alerts!=8 || settingsGet().quietNight){fprintf(stderr,"Alert switches failed\n");exit(2);}
            for(int i=0;i<5;i++)click(352,158+i*48);
            if(settingsGet().volume!=2 || settingsGet().alerts!=7 || !settingsGet().quietNight){fprintf(stderr,"Sound restore failed\n");exit(2);}
            click(233,403);refresh(20);click(233,400);
            if(settingsActive()){fprintf(stderr,"Return from sounds failed\n");exit(2);}
            lv_indev_delete(tester);
            puts("Display, sound and return taps passed");
            coachShow(0);refresh(30);shoot(prefix,"guide");coachHide();
            dialApplyTheme(0);dialSetState(ST_OFFLINE);refresh(24);shoot(prefix,"offline");
            uint8_t sessions[]={QS_RUNNING,QS_RUNNING};
            dialSetSessions(2,sessions);dialSetDone(7);dialSetState(ST_RUNNING);
            dialBattery(78,true,true);refresh(20);shoot(prefix,"home");dialBattery(12,false,false);refresh(5);shoot(prefix,"low");
            TaskList demo{};
            if(!parseTasks(R"("3,W,431,整理测试报告;2,R,125,Desktop;1,D,67,Docs;4,F,51,Build")",demo))exit(2);
            dialTasks(demo,true);dialSetState(ST_AWAITING);
            swipe(-1,1);shoot(prefix,"tasks");
            auto tp=lv_indev_create();lv_indev_set_type(tp,LV_INDEV_TYPE_POINTER);
            lv_indev_set_read_cb(tp,[](lv_indev_t*,lv_indev_data_t* d){
                d->point.x=tx;d->point.y=ty;d->state=pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
            });
            click(220,233);if(dialPinned()!=2)exit(3);shoot(prefix,"pinned");
            click(230,374);shoot(prefix,"more_tasks");click(230,374);
            swipe(1,0);refresh(10);shoot(prefix,"focus");
            demo.items[1].code='D';dialTasks(demo);refresh(12);shoot(prefix,"finished");
            if(!dialUnread())exit(4);
            dialMessages();refresh(12);if(dialUnread())exit(5);shoot(prefix,"inbox");dialMessages();
            dialBindIdle(standbyShow);
            themeWallSelect(3);refresh(4);click(233,128);
            if(!standbyActive() || themeCurrent()!=3 || dialUndoActive())exit(11);
            standbyHide();refresh(10);
            themeWallSelect(0);refresh(4);click(233,233);
            if(themeCurrent()!=0 || !dialUndoActive())exit(12);
            click(233,384);if(themeCurrent()!=3)exit(13);
            themeSetCurrent(0);dialApplyTheme(0);
            puts("Quick idle and explicit undo passed");
            lv_indev_delete(tp);
            dialTasks(TaskList{},true);dialSetState(ST_RUNNING);

            swipe(1,2);shoot(prefix,"today");swipe(-1,0);
            for(int state=0;state<5;state++){
                dialSetState((QState)state);
                dialSetSessions(state==ST_RUNNING?2:0,sessions);
                for(int i=0;i<8;i++){
                    dialApplyTheme(i);refresh(18);
                    char key[24];snprintf(key,sizeof key,"s%dr%d",state,i);shoot(prefix,key);
                }
                dialSwipe(-1,0);refresh(24);
                char key[24];snprintf(key,sizeof key,"s%dtasks",state);shoot(prefix,key);
                dialSwipe(1,0);dialSwipe(1,0);refresh(24);snprintf(key,sizeof key,"s%dtoday",state);shoot(prefix,key);
                dialHome();
            }
            dialApplyTheme(0);standbySetState(ST_IDLE);standbyShow();
            for(int i=0;i<8;i++){
                refresh(14);char key[20];snprintf(key,sizeof key,"idle%d",i);shoot(prefix,key);
            }
            standbyHide();
            themeSetCurrent(3);dialApplyTheme(3);standbySetState(ST_RUNNING);standbyShow();
            refresh(30);shoot(prefix,"agent_idle");standbyHide();themeSetCurrent(0);dialApplyTheme(0);
            lv_obj_set_parent(panel.panel,lv_screen_active());
            panel.show(VoicePanel::Recording,"",trWatch("PWR cancels","按电源键取消"));
            static int levels[]={0,100,300,3200,4900,2200,120,0,60,200,6600,14000,2300,550,1600,0,0,320,2100,6300,9400,2800,400,0,0,90,1700,4400,9700,1100,900,240,0};
            for(int frame=0;frame<33;frame++){
                for(int j=0;j<640;j++)panel.meter.feed((j%2?1:-1)*levels[frame]);
                panel.update(1000+frame*40,96000+frame*640);
            }
            shoot(prefix,"voice");
            panel.show(VoicePanel::Working,trWatch("Transcribing","正在转写"),"Mac");
            panel.update(3300,0);shoot(prefix,"transcribe");
            panel.show(VoicePanel::Success,trWatch("Draft ready","已填入草稿"),trWatch("Review on Mac","在电脑确认"));
            shoot(prefix,"draft");lv_obj_add_flag(panel.panel,LV_OBJ_FLAG_HIDDEN);
            simNow=1798444800;
            calendarWeather("Demo,20815,0,3,12,2,4,10,61,6,11,3,2,8,0,1,9,71,-3,1,45,0,4");
            simNow=0;dialTick();refresh(12);shoot(prefix,"cold");
            swipe(-1,1);swipe(-1,3);
            newyearTick();refresh(22);shoot(prefix,"cold_cache");
            calendarTap(325);refresh(4);shoot(prefix,"cold_second");
            simNow=1798444800;dialTick();newyearTick();
            for(int i=0;i<7;i++){
                char key[24];snprintf(key,sizeof key,"week%d",i);refresh(4);shoot(prefix,key);
                calendarTap(325);
            }
            for(int i=10;i>=1;i--){
                simNow=1798732800-i;newyearTick();refresh(4);char key[24];snprintf(key,sizeof key,"eve%d",i);shoot(prefix,key);
            }
            simNow=1798732800;newyearTick();refresh(6);shoot(prefix,"jan1");
            simNow+=86400;newyearTick();refresh(6);shoot(prefix,"jan2");
            simNow+=86400;newyearTick();refresh(6);shoot(prefix,"last");
            simNow+=86400;newyearTick();refresh(6);shoot(prefix,"expired");
            for(int day:{4,31,36,44,45,92,121,159,258,269,274,282,365}){
                simNow=1798732800+(day-1)*86400;newyearTick();refresh(5);
                char name[32];snprintf(name,sizeof name,"cn%d",day);shoot(prefix,name);
            }
            simNow=1798444800;newyearTick();refresh(6);
            if(calendarGift("B12345678")||calendarGift("X"))exit(16);
            if(!calendarGift("B春风得意万事如意"))exit(17);
            if(!lang && (calendarCity()!=2 || calendarSavedDay()!=0))exit(18);
            if(!calendarSelectCity(1)||calendarCity()!=1)exit(19);
            if(!calendarSelectCity(0)||calendarCity()!=0)exit(20);
            calendarTap(170);refresh(9);calendarTap(170);
            if(!calendarCelebrating())exit(3);
            for(int i=0;i<122;i++){
                refresh(6);char key[24];snprintf(key,sizeof key,"party%d",i);
                if(i==14)shoot(prefix,"wish");
                if(!lang && i>=32 && i<112){snprintf(key,sizeof key,"party%d",i-32);shoot(prefix,key);}
            }
            refresh(40);if(calendarCelebrating())exit(4);
            swipe(-1,2);swipe(-1,0);
        }
        int order[]={1,3,2,0};for(int i=0;i<32;i++)swipe(-1,order[i%4]);
        puts("48 simulated swipes passed");
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "disconnect") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        settingsInit();
        // 喂带徽章帧 → 停喂 15s+ → 主循环同款离线判定；徽章应保持最后值
        const char* fr = R"({"schema": 1, "frame_id": 90, "generated_at": "2026-12-28T16:00:00+08:00", "qoder": {"state": "running", "today_done": 29}, "cron": {"today": {"ok": 3, "fail": 2}}})";
        Frame f = parseFrame(fr);
        dialSetSessions(f.session_count, f.session_states);
        dialSetState(f.state);
        dialSetCron(f.cron_fail);
        dialSetDone(f.today_done);
        refresh(10);
        shoot("v5_", "online_before");
        refresh(940);  // ~15s 停喂
        dialSetLinkGray(true);  // 物理断开 >5s：灰环+OFFLINE，徽章保持
        settingsSetLink("OFFLINE");
        dialTick();
        refresh(5);
        if (!strstr(dialLinkText(), "离线") && !strstr(dialLinkText(), "OFFLINE")) {
            fprintf(stderr, "capsule text not offline: %s\n", dialLinkText());
            return 1;
        }
        shoot("v5_", "disconnect");
        settingsShow();
        refresh(5);
        shoot("v5_", "disconnect_settings");
        printf("DISCONNECT SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "offlineunits") {
        dialSetLinkGray(true);
        dialSetOfflineSeconds(30);
        dialTick(); refresh(3);
        shoot("v11_", "off_sec");
        dialSetOfflineSeconds(300);
        dialTick(); refresh(3);
        shoot("v11_", "off_min");
        dialSetOfflineSeconds(7200);
        dialTick(); refresh(3);
        shoot("v11_", "off_hour");
        printf("OFFLINE UNITS SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "scrolltap") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeWallInit();
        themeWallShow();
        refresh(30);  // 过免疫窗
        themeWallScrollAnim(150);  // 惯性中
        refresh(2);
        themeWallTap();            // 滚动中 tap：应忽略
        if (themeCurrent() != 0) { fprintf(stderr, "scroll-tap misselect\n"); return 1; }
        refresh(60);               // 惯性结束
        // sim 程序化 scroll 不触发 indev snap：按 snap 语义显式 settle 到最近格心
        themeWallScrollTo(themeWallCenterIndex() * 300);
        refresh(10);
        shoot("v10_", "wall_center");  // 居中格确认帧（tap 前）
        themeWallTap();            // settled tap：选居中格
        int expect = themeWallCenterIndex();
        if (themeCurrent() != expect) { fprintf(stderr, "settled tap wrong\n"); return 1; }
        refresh(5);
        shoot("v10_", "center_confirm");
        for (int k = 0; k < 10; k++) {
            themeWallShow();
            refresh(30);
            themeWallScrollTo(k % 8);
            refresh(5);
            themeWallTap();
            if (themeCurrent() != k % 8) { fprintf(stderr, "stress %d wrong\n", k); return 1; }
            refresh(5);
        }
        shoot("v10_", "stress_end");
        printf("SCROLLTAP OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "holdlast") {
        const char* f1 = R"({"schema": 1, "frame_id": 91, "generated_at": "2026-12-28T16:00:00+08:00", "qoder": {"state": "running", "today_done": 29}, "cron": {"today": {"ok": 3, "fail": 2}}})";
        Frame a = parseFrame(f1);
        dialSetSessions(a.session_count, a.session_states);
        dialSetState(a.state);
        dialSetCron(a.cron_fail);
        dialSetDone(a.today_done);
        refresh(10);
        refresh(1250);  // 20s 推送间隙：环色/徽章应保持
        dialTick();
        refresh(5);
        shoot("v9_", "hold_gap");  // USB 在连桥接静默：保持绿
        dialSetLinkGray(true);   // 物理断开 >5s
        dialTick();
        refresh(5);
        shoot("v9_", "hold_gray");
        const char* f2 = R"({"schema": 1, "frame_id": 92, "generated_at": "2026-12-28T16:00:20+08:00", "qoder": {"state": "awaiting", "today_done": 30}, "cron": {"today": {"ok": 3, "fail": 0}}})";
        Frame b = parseFrame(f2);
        dialSetLinkGray(false);
        dialSetSessions(b.session_count, b.session_states);
        dialSetState(b.state);
        dialSetCron(b.cron_fail);
        dialSetDone(b.today_done);
        refresh(10);
        shoot("v9_", "hold_update");
        printf("HOLDLAST SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "switchstress") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeWallInit();
        for (int k = 0; k < 10; k++) {
            themeWallSelect(k % 8);  // 应用+回 P0（含撤销 toast）
            refresh(5);
            char nm[8];
            snprintf(nm, sizeof(nm), "sw_%02d", k);
            shoot("v8_", nm);
        }
        printf("SWITCH STRESS SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "settingsabout") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        settingsInit();
        settingsShow();
        refresh(5);
        shoot("r1_", "settings_top");
        settingsScrollTo(260);
        refresh(5);
        shoot("r1_", "settings_mid");
        settingsScrollBottom();
        refresh(5);
        shoot("r1_", "settings_about");
        printf("SETTINGS ABOUT SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "standbyspeed") {
        standbyInit();
        standbyShow();
        standbySetState(ST_RUNNING);
        uint32_t lastChange = 0;
        std::string prevHash;
        for (int step = 0; step < 160; step++) {
            refresh(1);  // 16ms
            lv_draw_buf_t* snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
            char hb[32];
            snprintf(hb, sizeof(hb), "%u", (unsigned)lv_tick_get());
            std::string h((const char*)snap->data + (200 * 466 + 200) * 2, 64);  // 中心 GIF 区指纹
            lv_draw_buf_destroy(snap);
            if (h != prevHash) {
                if (lastChange) printf("[frame] delta=%ums\n", (unsigned)(lv_tick_get() - lastChange));
                lastChange = lv_tick_get();
                prevHash = h;
            }
        }
        printf("STANDBY SPEED LOG OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "sensitivity") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeWallInit();
        themeWallShowFrom(0);
        themeWallSimClick(2);  // 长按释放即刻 click：应被免疫窗吞掉
        if (themeCurrent() != 0) { fprintf(stderr, "immunity window broken\n"); return 1; }
        refresh(30);  // >400ms
        themeWallSimClick(2);
        if (themeCurrent() != 2) { fprintf(stderr, "click after window broken\n"); return 1; }
        refresh(5);
        shoot("v7_", "sensitivity_after");
        printf("SENSITIVITY OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "coach") {
        coachInit();
        coachShow(0);
        refresh(5);
        shoot("v7_", "coach");
        printf("COACH SHOT OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "gestures") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        settingsInit();
        themeWallInit();
        settingsShow(); refresh(5); shoot("g_", "1_settings");
        themeWallShow(); refresh(5); shoot("g_", "2_wall");
        themeWallSelect(3); refresh(5); shoot("g_", "3_p0_after_select");
        themeWallShow(); refresh(5);
        themeWallBack(); refresh(5); shoot("g_", "4_settings_from_wall");
        settingsHide(); refresh(5); shoot("g_", "5_p0_from_settings");
        themeWallShowFrom(0); refresh(5);
        themeWallBack(); refresh(5); shoot("g_", "6_p0_from_wall_longpress");
        themeWallShowFrom(1); refresh(5);
        themeWallSelect(2); refresh(5); shoot("g_", "7_undo_toast");
        printf("GESTURE PATH SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "wallcells") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeWallInit();
        themeWallShow();
        for (int i = 0; i < 8; i++) {
            themeWallScrollTo(i);
            refresh(5);
            char nm[8];
            snprintf(nm, sizeof(nm), "cell_%d", i);
            shoot("wall_", nm);
        }
        printf("WALL CELLS SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "newyearpreview") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        settingsInit();
        newyearInit();
        simNow = 1798732790;  // 窗口前：实时倒计时
        newyearPreviewStart();
        refresh(20);
        shoot("v4_", "preview_countdown");
        simNow = 1798732802;  // 窗口后：跨夜回看循环
        newyearTick();
        refresh(30);
        shoot("v4_", "preview_replay");
        refresh(130);  // ~2.1s 后仍在 3s 烟花窗内
        newyearTick();
        shoot("v4_", "preview_replay2");
        printf("PREVIEW SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "newyear") {
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        Settings s = settingsGet();
        s.newyear = true;
        settingsSet(s);
        simNow = 1798732790;  // 2026-12-31 23:59:50 +08（距跨夜 10s）
        newyearInit();
        newyearShow();
        refresh(20);
        shoot("v4_", "countdown");
        simNow = 1798732802;  // 跨夜 +2s：全屏烟花+credits
        newyearTick();
        refresh(30);
        shoot("v4_", "crossing");
        for (int k = 0; k < 4; k++) {
            simNow += 1;
            newyearTick();
            refresh(10);
            char nm[8];
            snprintf(nm, sizeof(nm), "seq_%d", k);
            shoot("v4_", nm);
        }
        printf("NEWYEAR SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "boot") {
        bootInit();
        bootShow();
        refresh(44); bootTick();   // ~0.7s duck 淡入
        shoot("v3_", "boot_1");
        refresh(50); bootTick();   // ~1.5s 标题
        shoot("v3_", "boot_2");
        refresh(56); bootTick();   // ~2.4s 编号+花名
        shoot("v3_", "boot_3");
        refresh(10); bootTick();   // >2.5s 进 P0
        shoot("v3_", "boot_p0");
        printf("BOOT SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "settings") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        settingsInit();
        settingsShow();
        refresh(10);
        shoot("v6d_", "settings");
        printf("SETTINGS SHOT OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "effects") {
        settingsStoreBackend(simSetRead, simSetWrite);
        settingsLoad();
        Settings s = settingsGet();
        s.breath = false;
        settingsSet(s);
        dialSetState(ST_AWAITING);
        refresh(10);
        shoot("v6d_", "await_steady");
        s.breath = true;
        settingsSet(s);
        dialSetState(ST_AWAITING);
        refresh(19);  // ~304ms 呼吸中段，与常亮对照
        shoot("v6d_", "await_breath_mid");
        s.standby_anim = false;
        settingsSet(s);
        PolicyAction a = policyNext(s, false, false, 61000, 0);
        if (a != POL_SLEEP) { fprintf(stderr, "policy standby-off broken\n"); return 1; }
        displaySetBrightness(0);
        refresh(2);
        shoot("v6d_", "sleep");
        printf("EFFECTS SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "themedial") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeSetCurrent(1);  // Orbit1
        dialApplyTheme(1);
        refresh(10);
        shoot("v6c_", "dial_Orbit1");
        themeSetCurrent(0);
        dialApplyTheme(0);
        refresh(10);
        shoot("v6c_", "dial_Orbit0");
        printf("THEMEDIAL SHOTS OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "themewall") {
        themeStoreBackend(simRead, simWrite);
        themeInit();
        themeWallInit();
        themeWallShow();
        refresh(10);
        shoot("themewall_", "default");
        printf("THEMEWALL SHOT OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "animstrip") {
        standbyInit();
        standbyShow();
        standbySetState(ST_RUNNING);
        for (int k = 0; k < 16; k++) {
            refresh(5);  // 80ms 步进，覆盖 800ms 周期两圈
            char nm[8];
            snprintf(nm, sizeof(nm), "%02d", k);
            shoot("animstrip_", nm);
        }
        printf("ANIMSTRIP 16 OK\n");
        return 0;
    }

    if (argc > 1 && std::string(argv[1]) == "standby") {
        standbyInit();
        standbyShow();
        const QState sts[] = {ST_RUNNING, ST_AWAITING, ST_IDLE, ST_ERROR};
        const char* nm[] = {"running", "awaiting", "idle", "error"};
        for (int i = 0; i < 4; i++) {
            standbySetState(sts[i]);
            refresh(10);
            shoot("standby_", nm[i]);
        }
        printf("ALL 4 STANDBY SCREENSHOTS OK\n");
        return 0;
    }

    // 四种在线状态走真实 parseFrame 链路（含 active_sessions 数组）；
    // offline 与固件 main.cpp 的离线判定一致，由 dialSetState(ST_OFFLINE) 直接设置。
    // single/empty 为分段环退化镜头（单会话整环 / 零会话聚合环）。
    const char* SESS3 =
        "\"active_sessions\": [{\"title\": \"示例任务\", \"state\": \"running\"}, "
        "{\"title\": \"amoled-watch 固件开发\", \"state\": \"running\"}, "
        "{\"title\": \"示例同步\", \"state\": \"running\"}]";
    char json[1024];
    struct Case { const char* name; QState expect; uint32_t fid; int sess; int cronfail; int done; };
    const Case cases[] = {
        {"running", ST_RUNNING, 11, 3, 0, 29},
        {"awaiting", ST_AWAITING, 12, 3, 0, 29},
        {"idle", ST_IDLE, 13, 3, 0, 29},
        {"error", ST_ERROR, 14, 3, 0, 29},
        {"offline", ST_OFFLINE, 0, 0, 0, 0},
        {"single", ST_RUNNING, 15, 1, 0, 29},
        {"empty", ST_IDLE, 16, 0, 0, 0},
        {"cronbadge", ST_RUNNING, 17, 3, 2, 29},
    };
    const char* stateName[] = {"idle", "running", "awaiting", "error"};

    for (const Case& c : cases) {
        if (c.name == std::string("offline")) {
            dialSetSessions(0, nullptr);
            dialSetState(ST_OFFLINE);  // 离线不清徽章（断链固化语义）
        } else {
            const char* sess = c.sess == 3 ? SESS3 :
                c.sess == 1 ? "\"active_sessions\": [{\"title\": \"only\", \"state\": \"running\"}]" :
                              "\"active_sessions\": []";
            snprintf(json, sizeof(json),
                     "{\"schema\": 1, \"frame_id\": %u, \"generated_at\": \"2026-12-28T16:00:00+08:00\", "
                     "\"qoder\": {\"state\": \"%s\", %s, \"today_done\": %d}, \"cron\": {\"today\": {\"ok\": 3, \"fail\": %d}}}",
                     (unsigned)c.fid, stateName[c.expect], sess, c.done, c.cronfail);
            Frame f = parseFrame(json);
            if (!f.valid || f.state != c.expect || f.frame_id != c.fid ||
                f.session_count != c.sess || f.cron_fail != c.cronfail ||
                strcmp(f.generated_at, "2026-12-28T16:00:00+08:00") != 0) {
                fprintf(stderr, "parseFrame chain broken for %s\n", c.name);
                return 1;
            }
            dialSetSessions(f.session_count, f.session_states);
            dialSetState(f.state);
            dialSetCron(f.cron_fail);
            dialSetDone(f.today_done);
        }
        refresh(10);
        shoot("p0v1_", c.name);
    }

    printf("ALL 8 SCREENSHOTS OK\n");
    return 0;
}