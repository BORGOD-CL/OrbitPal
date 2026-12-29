#pragma once
#include <lvgl.h>
void displayInit();
unsigned displayFrames();
bool touchReady();
void displaySetBrightness(uint8_t pct);
uint32_t displayLastTouchMs();
bool displayTouchPressed();
void displaySetSleep(bool s);   // 息屏：触摸只唤醒不派 click（首触丢弃）
uint32_t displayRawTouchMs();   // 原始触摸时刻（息屏期间也更新，供唤醒判定）
void displayPollWake();

void displayPanelNap();
