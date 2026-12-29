#pragma once
#include <lvgl.h>
#include "assets_manifest.h"

bool assetsPackInit();  // device: 分区查找+按需 mmap；sim: 文件 mmap（零 RAM 拷贝）
const PackEntry* assetsFind(const char* name);
const uint8_t* assetsData(const PackEntry* e);  // nullptr = 映射失败，调用方须守卫
void assetsFrameDsc(const PackEntry* e, int k, lv_image_dsc_t* out);
void assetsFrameDscPtr(const PackEntry* e, int k, const uint8_t* base, lv_image_dsc_t* out);
// 长生命周期 dsc 专用：独立持久 PSRAM 拷贝（avatar 常驻表 / GIF 2 槽），
// 不走 LRU staging——槽复用会使常驻 dsc 悬垂致名字/头像错位（真机 Bug3）
const uint8_t* assetsPersistent(const PackEntry* e);
lv_obj_t* assetsPlaceholderCreate(lv_obj_t* parent, int16_t size);
void assetsPlaceholderSet(lv_obj_t* ph, const char* name);