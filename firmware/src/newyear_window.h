#pragma once
#include <time.h>

// 新年限定窗口：本地 12-31 20:00 ~ 1-2 24:00（纯逻辑，native 可测）
bool newyearWindow(const struct tm& t, bool synced);  // 双门：时间已同步 + 年份边界
void newyearMarkSynced();
bool newyearSynced();
void newyearSuppress();      // 物理键回主页优先于新年页（含真实窗口期）
bool newyearSuppressed();
void newyearClearSuppress();
time_t newyearTargetEpoch();  // 2027-01-01 00:00 本地