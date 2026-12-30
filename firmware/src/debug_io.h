#pragma once
// R3：CDC 无宿主时 Serial 写可死等阻塞主循环（真机拔 USB 全卡死根因）。
// 所有固件 Serial 打印一律经此守卫；周期打印在 release 移除。
#ifdef ARDUINO
#include <Arduino.h>
#include <tusb.h>
#include "usb_priority.h"
static inline bool dbgOn() { return usbPriority().active() && tud_cdc_connected(); }
#define DBG_PRINT(...) do { if (dbgOn()) Serial.printf(__VA_ARGS__); } while (0)
#define DBG_PRINTLN(s) do { if (dbgOn()) Serial.println(s); } while (0)
#else
#define DBG_PRINT(...) do {} while (0)
#define DBG_PRINTLN(s) do {} while (0)
#endif