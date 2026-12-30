#ifdef ARDUINO
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include "clock_guard.h"
#include "offline_policy.h"
#include <soc/esp32s3/rtc.h>
#include <esp_system.h>
#include <esp_sntp.h>
static RTC_NOINIT_ATTR ClockAnchor anchor;
static uint32_t hostMs=0;
static volatile uint32_t networkMs=0;
static void checkpoint(){
    struct timeval tv;gettimeofday(&tv,nullptr);
    if(tv.tv_sec>=1704067200)anchor.set((uint64_t)tv.tv_sec*1000000+tv.tv_usec,esp_rtc_get_time_us());
}
void clockCheckpoint(){checkpoint();}
void clockHostSync(){hostMs=millis();checkpoint();}
bool clockManual(time_t value){
    if(value<1704067200 || value>=4102444800LL || (hostMs && millis()-hostMs<15000))return false;
    timeval tv={};tv.tv_sec=value;
    if(settimeofday(&tv,nullptr))return false;
    checkpoint();return true;
}
const char* clockLabel(){
    if(time(nullptr)<1704067200)return "--";
    if(hostMs && millis()-hostMs<15000)return "Mac";
    if(networkMs && millis()-networkMs<60000)return "NTP";
    return "RTC";
}
static time_t saved=0;
static int devices=0;
time_t savedClock(){return saved;}
int clockProbe(){return devices;}
void clockService(){
    static bool init=false,ntp=false;
    if(!init){
        init=true;
        esp_reset_reason_t reason=esp_reset_reason();
        bool warm=reason==ESP_RST_SW||reason==ESP_RST_DEEPSLEEP||reason==ESP_RST_PANIC||reason==ESP_RST_TASK_WDT||reason==ESP_RST_INT_WDT;
        uint64_t value=anchor.restore(esp_rtc_get_time_us(),warm);
        if(value && time(nullptr)<1704067200){
            timeval tv={};tv.tv_sec=value/1000000;tv.tv_usec=value%1000000;settimeofday(&tv,nullptr);
        }
        if(!warm)anchor={};
        Preferences p;
        if(p.begin("watch-clock",true)){saved=p.getLong64("last",0);p.end();}
        for(uint8_t a:{0x51,0x68,0x32,0x52}){
            Wire.beginTransmission(a);
            if(Wire.endTransmission()==0)devices=a;
        }
    }
    time_t now=time(nullptr);
    if(!ntp && (!hostMs || millis()-hostMs>15000) && WiFi.status()==WL_CONNECTED){
            sntp_set_time_sync_notification_cb([](struct timeval*){networkMs=millis();});
            configTzTime("CST-8","ntp.aliyun.com","time.cloudflare.com");ntp=true;
    }
    if(now<1704067200)return;
    checkpoint();
    // Snapshot, never substitute a stale value for an accurate clock after power loss.
    static uint32_t attempted=0;
    if((!saved||now-saved>=3600||saved-now>120)&&(!attempted||millis()-attempted>=60000)){
        attempted=millis();
        Preferences p;
        if(p.begin("watch-clock",false)){
            if(p.putLong64("last",now))saved=now;
            p.end();
        }
    }
}
#endif
