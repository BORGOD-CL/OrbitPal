#include <Arduino.h>
#include "debug_io.h"
#include "esp_heap_caps.h"
#include <Wire.h>
#include <Arduino_GFX_Library.h>
#include <touch/TouchDrvCST92xx.h>
#include "pins.h"
#include "display.h"

static Arduino_DataBus* bus = new Arduino_ESP32QSPI(
    QW_LCD_CS, QW_LCD_SCLK, QW_LCD_D0, QW_LCD_D1, QW_LCD_D2, QW_LCD_D3);
static Arduino_CO5300* gfx = new Arduino_CO5300(bus, QW_LCD_RST, 0, 466, 466, 6, 0, 0, 0);
static TouchDrvCST92xx touch;

static uint8_t* fullBuf = nullptr;  // 466*466*2 PSRAM 整帧缓冲（FULL 渲染）
static lv_display_t* disp;
static lv_indev_t* indev;
static uint32_t lastTouchMs = 0;
static bool touchPressed = false;
static bool sleeping = false, panelOff=false;
static unsigned frames=0;
unsigned displayFrames(){return frames;}
bool touchReady(){return indev!=nullptr;}
static uint32_t rawTouchMs = 0;

uint32_t displayLastTouchMs() { return lastTouchMs; }
bool displayTouchPressed() { return touchPressed; }
void displayPanelNap(){
    if(sleeping && !panelOff){gfx->displayOff();panelOff=true;}
}
void displaySetSleep(bool s) {
    sleeping=s;
    if(!s && panelOff){gfx->displayOn();panelOff=false;}
    if(!s && disp)lv_obj_invalidate(lv_screen_active());
}
uint32_t displayRawTouchMs() { return rawTouchMs; }

static void flushCb(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
    if(sleeping){lv_display_flush_ready(d);return;}
    gfx->draw16bitRGBBitmap(a->x1,a->y1,(uint16_t*)px,lv_area_get_width(a),lv_area_get_height(a));
    if(lv_display_flush_is_last(d))++frames;lv_display_flush_ready(d);
}

static void touchReadCb(lv_indev_t*, lv_indev_data_t* data) {
    int16_t x, y;
    if (touch.getPoint(&x, &y, 1) > 0) {
        rawTouchMs = millis();
        if (sleeping) {  // 息屏首触只唤醒：不向 LVGL 报 press，避免误 click
            touchPressed = false;
            data->state = LV_INDEV_STATE_RELEASED;
            return;
        }
        lastTouchMs = millis();
        touchPressed = true;
        data->point.x = x;
        data->point.y = y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        touchPressed = false;
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void displayPollWake(){
    if(!sleeping)return;
    int16_t x,y;
    if(touchReady() && touch.getPoint(&x,&y,1)>0)rawTouchMs=millis();
}

void displayInit() {
    // 冷上电面板稳定延时（norms §4.3：官方 ESP-IDF SLPOUT 后 600ms，Arduino 库仅 120ms）
    delay(600);
    if (!gfx->begin(80000000)) {  // QSPI 80MHz：FULL 整帧 flush 减半耗时（swipe 卡顿优化）
        delay(600);
        if (!gfx->begin(80000000)) {
            DBG_PRINTLN("FATAL: gfx begin failed twice (UI degraded, no hang)");
        }
    }
    delay(600);  // SLPOUT settle 补足（库内 120ms 不足，冷启黑屏根因候选）
    gfx->fillScreen(RGB565_BLACK);
    gfx->setBrightness(200);

    lv_init();
    lv_tick_set_cb(millis);  // LVGL9 需注册 tick 源（v8 的 LV_TICK_CUSTOM 已移除）
    disp = lv_display_create(466, 466);
    fullBuf = (uint8_t*)heap_caps_malloc(466 * 466 * 2, MALLOC_CAP_SPIRAM);
    if (!fullBuf) {
        DBG_PRINTLN("FATAL: PSRAM full buf alloc failed");
        while (true) delay(1000);
    }
    lv_display_set_buffers(disp, fullBuf, nullptr, 466 * 466 * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
    // Round both axes to pairs before LVGL renders for CO5300.
    lv_display_add_event_cb(disp,[](lv_event_t* e){
        auto a=(lv_area_t*)lv_event_get_param(e);
        a->x1 &= ~1; a->y1 &= ~1; a->x2 |= 1; a->y2 |= 1;
    },LV_EVENT_INVALIDATE_AREA,nullptr);
    lv_display_set_flush_cb(disp, flushCb);

    Wire.begin(QW_I2C_SDA, QW_I2C_SCL);
    touch.setPins(QW_TP_RST, QW_TP_INT);
    if (touch.begin(Wire, 0x5A, QW_I2C_SDA, QW_I2C_SCL)) {
        touch.setMaxCoordinates(466, 466);
        touch.setMirrorXY(true, true);  // 与官方例程方向一致，真机验证
        indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, touchReadCb);
    } else {
        DBG_PRINTLN("touch init FAILED (continue without touch)");
    }
}

void displaySetBrightness(uint8_t pct) { gfx->setBrightness(pct * 255 / 100); }