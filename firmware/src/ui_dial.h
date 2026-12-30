#pragma once
#include "frame_parse.h"
void dialInit();
void dialBattery(int pct,bool plugged,bool charging);
void dialMessages();
void dialTasks(const TaskList& list,bool reset=false,bool completed=false);
unsigned dialPinned();
unsigned dialUnread();
void dialSetSessions(uint8_t count, const uint8_t* states);
void dialSetState(QState s);
void dialSetCron(uint8_t fail);
void dialSetLinkGray(bool gray);
void dialSetOfflineSeconds(uint32_t sec);
void dialSetLink(const char* name);
void dialSetLinkOfflineOnly(bool stale);  // 桥接静默：只改胶囊文字不灰环
const char* dialLinkText();  // USB/WiFi/BLE 链路名  // sim 三单位验收用  // 物理断开>5s 才灰环+OFFLINE 文字；徽章/pill 保持
void dialSetDone(uint16_t done);
void dialApplyTheme(int idx);
void dialRefreshState();
void dialShowUndo(int prevIdx);
bool dialUndoActive();
void dialUndoApply();
void dialTick();  // 每秒调用：更新时钟
void dialSwipe(int x, int y);
void dialHome();

int dialPage();

void dialBindIdle(void (*fn)());
const void* dialPortrait();
