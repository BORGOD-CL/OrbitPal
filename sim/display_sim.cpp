// sim 侧 display stub：SDL 驱动替代真机 GFX；亮度仅记录供验收
#include <stdint.h>
#include "display.h"

static uint8_t curPct = 80;
void displayInit() {}
void displaySetBrightness(uint8_t pct) { curPct = pct; }
uint32_t displayLastTouchMs() { return 0; }
bool displayTouchPressed() { return false; }
