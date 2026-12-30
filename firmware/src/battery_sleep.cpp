#include <Arduino.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <esp_bt.h>
#include <tusb.h>
#include "battery_sleep.h"
#include "clock_guard.h"
#include "offline_policy.h"
#include "power_axp.h"
#include "display.h"
#include "pins.h"

static unsigned count=0,errors=0;
static uint64_t totalUs=0;
unsigned napCount(){return count;}
unsigned napSeconds(){return totalUs/1000000;}
unsigned napErrors(){return errors;}
bool batteryNap(BleTransport& bt,WifiTransport& net){
    // Called only on battery with a dark screen. Timer handles PMU's latched
    // short-key event and reattachment even without a wired PMU interrupt.
    if(powerPlugged() || !powerOnline() || net.portalActive() ||
       WiFi.status()==WL_CONNECTED || bt.connected() || digitalRead(0)==LOW)return false;
    if(!bt.pause())return false;
    displayPanelNap();
    bool restoreWiFi=WiFi.getMode()!=WIFI_OFF;
    bool radioOk=!restoreWiFi || WiFi.mode(WIFI_OFF);
    bool wake=false;
    if(radioOk && esp_bt_controller_get_status()!=ESP_BT_CONTROLLER_STATUS_ENABLED){
        gpio_num_t touch=(gpio_num_t)QW_TP_INT;
        bool keyOk=gpio_wakeup_enable(GPIO_NUM_0,GPIO_INTR_LOW_LEVEL)==ESP_OK;
        bool touchOk=touchReady() && gpio_get_level(touch)==1 &&
                     gpio_wakeup_enable(touch,GPIO_INTR_LOW_LEVEL)==ESP_OK;
        if(keyOk && esp_sleep_enable_gpio_wakeup()==ESP_OK){
            clockCheckpoint();
            uint32_t snapshotMs=millis();
            while(!powerPlugged() && powerOnline() && !tud_cdc_connected()){
                if(powerKeyShortPressed() || digitalRead(0)==LOW || (touchOk && !gpio_get_level(touch))){wake=true;break;}
                if(esp_sleep_enable_timer_wakeup(touchOk?800000:120000)!=ESP_OK){errors++;break;}
                int64_t before=esp_timer_get_time();
                esp_err_t result=esp_light_sleep_start();
                if(result!=ESP_OK){errors++;break;}
                totalUs+=esp_timer_get_time()-before;count++;
                esp_sleep_wakeup_cause_t cause=esp_sleep_get_wakeup_cause();
                if(cause==ESP_SLEEP_WAKEUP_GPIO){wake=true;break;}
                if(refreshAnchor(millis(),snapshotMs)){
                    clockCheckpoint();snapshotMs=millis();
                }
                displayPollWake();
                if(displayRawTouchMs() && millis()-displayRawTouchMs()<100){wake=true;break;}
                delay(1);
            }
            esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
            esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
        }else errors++;
        if(keyOk)gpio_wakeup_disable(GPIO_NUM_0);
        if(touchOk)gpio_wakeup_disable(touch);
    }else errors++;
    if(restoreWiFi && net.configured()){WiFi.mode(WIFI_STA);WiFi.begin();}
    bt.resume();
    return wake||powerPlugged();
}
