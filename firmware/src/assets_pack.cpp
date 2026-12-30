// 定义单元：先带 QW_ASSETS_IMPL 包含 manifest（pragma once 保证后续不重复）
#define QW_ASSETS_IMPL
#include "assets_manifest.h"
#include "assets_pack.h"
#include <cstring>
#include <cstdio>
#ifdef WATCH_CODEX
#include "codex_mark.h"
static const PackEntry mark={"codex160",1,0,1,160,160};
#endif

#ifdef ARDUINO
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <Arduino.h>
#include "debug_io.h"
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

LV_FONT_DECLARE(font_cjk_24)

static const uint8_t* base = nullptr;  // sim：整文件 mmap

#ifdef ARDUINO
static const esp_partition_t* part = nullptr;
// load-once 常驻缓存（紧急回归裁定）：会话期内不释放任何拷贝，dsc 指向稳定内存。
// 预算：8 avatar260≈1.08MB + 8 avatar160≈0.41MB + GIF 2 槽 2MB + fullBuf 0.43MB ≈ 3.9MB ≤ 8MB
static const PackEntry* permE[20];
static uint8_t* permP[20];
static int permN = 0;
static const PackEntry* gifE[2];
static uint8_t* gifP[2];   // 一次性分配，轮换时原地 esp_partition_read 覆盖，不 free
static int gifNext = 0;

const uint8_t* assetsPersistent(const PackEntry* e) {
#ifdef WATCH_CODEX
    if(e==&mark)return codexPixels();
#endif
    if (!e || !part) return nullptr;
    if (e->kind == 1) {  // avatar：常驻表，不驱逐
        for (int i = 0; i < permN; i++)
            if (permE[i] == e) return permP[i];
        if (permN >= 20) return nullptr;
        size_t len = (size_t)e->w * e->h * 2;
        uint8_t* buf = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
        if (!buf) {
            DBG_PRINT("FATAL: persistent avatar alloc failed %s\n", e->name);
            return nullptr;
        }
        if (esp_partition_read(part, e->offset, buf, len) != ESP_OK) {
            heap_caps_free(buf);  // 仅释放本次失败的新分配
            DBG_PRINT("FATAL: persistent avatar read failed %s\n", e->name);
            return nullptr;
        }
        permE[permN] = e;
        permP[permN] = buf;
        permN++;
        return buf;
    }
    // GIF：2 槽（当前+OK），命中直接返回；未命中轮转槽原地覆盖读，指针会话期稳定
    for (int i = 0; i < 2; i++)
        if (gifE[i] == e) return gifP[i];
    int slot = gifNext;
    gifNext = (gifNext + 1) % 2;
    size_t len = (size_t)e->frames * e->w * e->h * 2;
    if (!gifP[slot]) {
        gifP[slot] = (uint8_t*)heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
        if (!gifP[slot]) {
            DBG_PRINT("FATAL: persistent gif alloc failed %s\n", e->name);
            return nullptr;
        }
    }
    if (esp_partition_read(part, e->offset, gifP[slot], len) != ESP_OK) {
        DBG_PRINT("FATAL: persistent gif read failed %s\n", e->name);
        gifE[slot] = nullptr;
        return nullptr;
    }
    gifE[slot] = e;
    return gifP[slot];
}
#else
const uint8_t* assetsPersistent(const PackEntry* e) {
#ifdef WATCH_CODEX
    if(e==&mark)return codexPixels();
#endif
    return base ? base + e->offset : nullptr;  // sim 整文件 mmap 天然持久
}
#endif

static bool packFits(uint64_t capacity) {
    for (int i = 0; i < PACK_COUNT; ++i) {
        const PackEntry& e = PACK_ENTRIES[i];
        uint64_t bytes = uint64_t(e.w) * e.h * e.frames * 2;
        if (!bytes || e.offset + bytes > capacity) return false;
    }
    return true;
}

bool assetsPackInit() {
    if (base) return true;
#ifdef ARDUINO
    part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                    (esp_partition_subtype_t)0x40, "assets");
    if (!part || !packFits(part->size)) {
        part = nullptr;
        DBG_PRINTLN("FATAL: assets partition missing or too small");
        return false;
    }
    DBG_PRINT("assets staging: part=%u B psram_free=%u B (LRU 3 slots)\n",
                  (unsigned)part->size,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return true;  // staging 按资产按需进行
#else
    int fd = open("data/assets/packed/assets.bin", O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "FATAL: assets.bin open failed\n");
        return false;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size <= 0 || !packFits(st.st_size)) {
        fprintf(stderr, "FATAL: incomplete assets pack\n");
        close(fd);
        return false;
    }
    void* p = mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (p == MAP_FAILED) {
        fprintf(stderr, "FATAL: assets.bin mmap failed\n");
        return false;
    }
    base = (const uint8_t*)p;
    return true;
#endif
}

const PackEntry* assetsFind(const char* name) {
#ifdef WATCH_CODEX
    if(!strcmp(name,mark.name))return &mark;
#endif
    for (int i = 0; i < PACK_COUNT; i++)
        if (strcmp(PACK_ENTRIES[i].name, name) == 0) return &PACK_ENTRIES[i];
    return nullptr;
}

const uint8_t* assetsData(const PackEntry* e) {
    return assetsPersistent(e);  // load-once：瞬态/常驻统一稳定拷贝
}

void assetsFrameDscPtr(const PackEntry* e, int k, const uint8_t* base, lv_image_dsc_t* out) {
    memset(out, 0, sizeof(*out));
    if (!base) return;
    out->header.magic = LV_IMAGE_HEADER_MAGIC;
    out->header.cf = LV_COLOR_FORMAT_RGB565;
    out->header.w = e->w;
    out->header.h = e->h;
    out->data_size = (uint32_t)e->w * e->h * 2;
    out->data = base + (size_t)k * e->w * e->h * 2;
}

void assetsFrameDsc(const PackEntry* e, int k, lv_image_dsc_t* out) {
    assetsFrameDscPtr(e, k, assetsData(e), out);
}


// 映射失败/缺资产时的 UI 占位：纯色圆角块+名字，绝不传野指针给 LVGL
lv_obj_t* assetsPlaceholderCreate(lv_obj_t* parent, int16_t size) {
    lv_obj_t* ph = lv_obj_create(parent);
    lv_obj_set_size(ph, size, size);
    lv_obj_set_style_radius(ph, 24, 0);
    lv_obj_set_style_bg_color(ph, lv_color_hex(0x141414), 0);
    lv_obj_set_style_bg_opa(ph, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(ph, 0, 0);
    lv_obj_remove_flag(ph, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* l = lv_label_create(ph);
    lv_obj_set_style_text_font(l, &font_cjk_24, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xAAAAAA), 0);
    lv_obj_center(l);
    lv_obj_add_flag(ph, LV_OBJ_FLAG_HIDDEN);
    return ph;
}

void assetsPlaceholderSet(lv_obj_t* ph, const char* name) {
    lv_obj_t* l = lv_obj_get_child(ph, 0);
    lv_label_set_text(l, name ? name : "?");
}