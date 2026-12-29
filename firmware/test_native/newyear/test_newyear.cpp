#include <cassert>
#include <cstdio>
#include <ctime>
#include <cstring>
#include "newyear_window.h"
#include "meta_store.h"

static struct tm mk(int mon, int day, int hour, int min = 0, int sec = 0, int year = 126) {
    struct tm t = {};
    t.tm_year = year;
    t.tm_mon = mon; t.tm_mday = day; t.tm_hour = hour; t.tm_min = min; t.tm_sec = sec;
    return t;
}

int run_newyear_tests() {
    assert(!newyearWindow(mk(11, 31, 19, 59), true));
    assert(newyearWindow(mk(11, 31, 20, 0), true));
    assert(newyearWindow(mk(0, 1, 12, 0, 0, 127), true));
    assert(newyearWindow(mk(0, 2, 23, 59, 0, 127), true));
    assert(!newyearWindow(mk(0, 3, 0, 0, 0, 127), true));
    assert(!newyearWindow(mk(11, 30, 23, 0), true));
    // Fix2 双门：epoch0(1970-01-01) 与未同步绝不进；边界年外不进
    assert(!newyearWindow(mk(0, 1, 12, 0, 0, 70), true));
    assert(!newyearWindow(mk(11, 31, 21, 0), false));
    assert(!newyearWindow(mk(0, 1, 12, 0, 0, 127), false));
    assert(!newyearWindow(mk(11, 31, 21, 0, 0, 125), true));
    assert(!newyearSynced());
    newyearMarkSynced();
    assert(newyearSynced());
    assert(!newyearSuppressed());
    newyearSuppress();
    assert(newyearSuppressed());
    newyearClearSuppress();
    assert(!newyearSuppressed());
    struct tm eve = mk(11, 31, 23, 59, 50);
    time_t target = newyearTargetEpoch();
    assert(target - mktime(&eve) == 10);
    // 缺省花名回退名单（加入序）
    const Meta& m = metaGet();
    assert(m.team_count == 10);
    assert(strcmp(m.team[0], "Demo00") == 0);
    assert(strcmp(m.team[9], "Demo09") == 0);
    printf("ALL PASS\n");
    return 0;
}
