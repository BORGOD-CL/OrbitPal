#include "theme_store.h"
#include <cstdio>
#include <cstdlib>

static ThemeReadFn rd = nullptr;
static ThemeWriteFn wr = nullptr;

void themeStoreBackend(ThemeReadFn r, ThemeWriteFn w) {
    rd = r;
    wr = w;
}

int themeStoreLoad() {
    if (!rd) return 0;
    char buf[16] = {0};
    int n = rd(buf, sizeof(buf));
    if (n <= 0) return 0;
    int v = atoi(buf);
    if (v < 0) return 0;
    if (v > 9) return 9;
    return v;
}

void themeStoreSave(int idx) {
    if (!wr) return;
    char buf[16];
    int n = snprintf(buf, sizeof(buf), "%d", idx);
    wr(buf, n);
}