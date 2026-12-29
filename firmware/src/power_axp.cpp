// AXP2101 正式初始化（board-dev-norms §1.2 官方 Arduino 序列）。
// 失败打印但不死循环：PMU 不在位时 UI 降级运行（OTP 默认已开 DC1）。
#include <Arduino.h>
#include "debug_io.h"
#include <Wire.h>
#include <XPowersLib.h>
#include "pins.h"
#include "power_axp.h"

static XPowersAXP2101 power;
static bool online = false;

bool powerInit() {
    online = power.begin(Wire, AXP2101_SLAVE_ADDRESS, QW_I2C_SDA, QW_I2C_SCL);
    if (!online) {
        DBG_PRINTLN("PMU not online (continue, OTP defaults)");
        return false;
    }
    power.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    // Preserve the existing charging configuration.
    power.clearIrqStatus();
    power.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);
    power.setPowerKeyPressOffTime(XPOWERS_POWEROFF_4S);
    power.enableTemperatureMeasure();
    power.enableBattDetection();
    power.enableVbusVoltageMeasure();
    power.enableBattVoltageMeasure();
    power.enableSystemVoltageMeasure();
    return true;
}

bool powerPlugged(){return online && power.isVbusIn();}
bool powerCharging(){return online && power.isCharging();}
bool powerOnline() { return online; }

uint16_t powerBattVoltageMv() {
    return online ? power.getBattVoltage() : 0;
}

int8_t powerBattPercent() {
    if (!online) return -1;
    int p = power.getBatteryPercent();
    return (p < 0 || p > 100) ? -1 : (int8_t)p;
}
bool powerKeyShortPressed() {
    if (!online) return false;
    uint64_t s = power.getIrqStatus();
    if (s & XPOWERS_AXP2101_PKEY_SHORT_IRQ) {
        power.clearIrqStatus();
        return true;
    }
    return false;
}
