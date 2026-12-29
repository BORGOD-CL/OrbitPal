#include "theme.h"

static const Theme* reg[10];
static int count = 0;
static int cur = 0;

void themeInit() {
    count = 0;
    static const Theme themes[] = {
        {"Orbit0",   0xFFD966, "Orbit0"},
        {"Orbit1",  0xFFD966, "Orbit1"},     // 主色近白回退鸭黄
        {"Orbit2",  0xFFD966, "Orbit2"},   // 主色过暗回退
        {"Orbit3",    0xFFD966, "Orbit3"},         // 主色过暗回退
        {"Orbit4",  0x91C5A3, "Orbit4"},
        {"Orbit5",  0xF5DFB9, "Orbit5"},
        {"Orbit6",  0xFFD966, "Orbit6"},  // 主色近白回退
        {"Orbit7",   0x20587F, "Orbit7"},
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