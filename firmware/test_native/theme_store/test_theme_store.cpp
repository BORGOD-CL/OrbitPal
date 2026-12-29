#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include "theme_store.h"

static char path[64];

static int fRead(char* buf, int cap) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    int n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}

static int fWrite(const char* buf, int len) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    fwrite(buf, 1, len, f);
    fclose(f);
    return len;
}

// PIO native 将全部测试源链为单 program：本文件提供函数入口，由 frame_parse suite 的 main 调用
int run_theme_store_tests() {
    snprintf(path, sizeof(path), "/tmp/qw_theme_test_%d.txt", (int)getpid());
    remove(path);
    themeStoreBackend(fRead, fWrite);
    assert(themeStoreLoad() == 0);   // 空存储 → 默认主题
    themeStoreSave(3);
    assert(themeStoreLoad() == 3);
    themeStoreBackend(fRead, fWrite);  // 模拟重启后重新注入 backend
    assert(themeStoreLoad() == 3);   // 持久化保持
    { FILE* f = fopen(path, "w"); fputs("99", f); fclose(f); }
    assert(themeStoreLoad() == 9);   // 钳到注册表上限 10
    { FILE* f = fopen(path, "w"); fputs("-2", f); fclose(f); }
    assert(themeStoreLoad() == 0);
    { FILE* f = fopen(path, "w"); fputs("garbage", f); fclose(f); }
    assert(themeStoreLoad() == 0);
    remove(path);
    printf("ALL PASS\n");
    return 0;
}