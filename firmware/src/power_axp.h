#pragma once
#include <stdint.h>
bool powerPlugged();
bool powerCharging();

bool powerInit();             // AXP2101 官方序列（norms §1.2），失败打印不死循环
bool powerOnline();
uint16_t powerBattVoltageMv();  // 0 = 不可读
int8_t powerBattPercent();
bool powerKeyShortPressed();  // PWR 短按 IRQ 读取+清除（R2 回主页）      // -1 = 无电池/不支持，供后续电量 UI