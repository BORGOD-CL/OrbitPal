#pragma once
// 主题选择持久化纯逻辑：backend 可注入（Arduino NVS / native 文件 / sim 内存）
typedef int (*ThemeReadFn)(char* buf, int cap);
typedef int (*ThemeWriteFn)(const char* buf, int len);
void themeStoreBackend(ThemeReadFn r, ThemeWriteFn w);
int themeStoreLoad();          // 无 backend/空/非法 → 0；钳制 0..9
void themeStoreSave(int idx);