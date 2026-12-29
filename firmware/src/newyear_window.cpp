#include "newyear_window.h"

static bool syncedFlag = false;
static bool suppressFlag = false;

void newyearMarkSynced() { syncedFlag = true; }
bool newyearSynced() { return syncedFlag; }
void newyearSuppress() { suppressFlag = true; }
bool newyearSuppressed() { return suppressFlag; }
void newyearClearSuppress() { suppressFlag = false; }

bool newyearWindow(const struct tm& t, bool synced) {
    if (!synced) return false;  // epoch0/未同步绝不进（1970-01-01 误触发根因）
    // 年份边界双门：仅 2026-12-31 20:00 ~ 2027-01-02 24:00
    return (t.tm_year == 126 && t.tm_mon == 11 && t.tm_mday == 31 && t.tm_hour >= 20) ||
           (t.tm_year == 127 && t.tm_mon == 0 && t.tm_mday <= 2);
}

time_t newyearTargetEpoch() {
    struct tm tt = {};
    tt.tm_year = 127;  // 2027
    tt.tm_mon = 0;
    tt.tm_mday = 1;
    return mktime(&tt);
}