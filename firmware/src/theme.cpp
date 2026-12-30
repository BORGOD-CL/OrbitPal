#include "theme.h"

static const Theme* reg[10];
static int count = 0;
static int cur = 0;

void themeInit() {
    count = 0;
    static const Theme themes[] = {
        {"Q达鸭",   0xFFD966, "qdaya"},
        {"大富翁",  0xFFD966, "dafuweng"},     // 主色近白回退鸭黄
        {"蔡小包",  0xFFD966, "caixiaobao"},   // 主色过暗回退
        {"娜美",    0xFFD966, "nami"},         // 主色过暗回退
        {"BSI-曦",  0x91C5A3, "bsi-xi"},
        {"预小助",  0xF5DFB9, "yuxiaozhu"},
        {"章小鱼",  0xFFD966, "zhangxiaoyu"},  // 主色近白回退
        {"flops",   0x20587F, "flops"},
#ifdef WATCH_CODEX
        {"Codex",   0x6FEFD0, "codex"},
#endif
    };
    for (unsigned i = 0; i < sizeof(themes) / sizeof(themes[0]); i++)
        reg[count++] = &themes[i];
    cur = themeStoreLoad();
    if (cur >= count) cur = 0;
}

int themeCount() { return count; }

const Theme* themeGet(int i) {
    return (i >= 0 && i < count) ? reg[i] : nullptr;
}

int themeCurrent() { return cur; }

void themeSetCurrent(int i) {
    if (i < 0 || i >= count) return;
    cur = i;
    themeStoreSave(i);
}