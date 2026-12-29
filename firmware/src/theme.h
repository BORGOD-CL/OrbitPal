#pragma once
#include <stdint.h>
#include "theme_store.h"

struct Theme {
    const char* name;
    uint32_t accent;
    const char* avatar_name;  // assets.bin 头像 entry 名（V6b 分区资产）
};

void themeNvsInstall();  // Arduino 侧注入 Preferences backend（theme_nvs.cpp）
void themeInit();        // 注册默认 Orbit0主题 + 读持久化选择
int themeCount();
const Theme* themeGet(int i);
int themeCurrent();
void themeSetCurrent(int i);