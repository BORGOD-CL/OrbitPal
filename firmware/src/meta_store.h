#pragma once
#include <stdint.h>
struct Meta {
    char owner[24];
    char serial[24];
    char fw[16];
    bool present;
    uint8_t team_count;
    char team[12][24];
};
const Meta& metaGet();  // 无 meta 时默认 BSI / BSI-2027-000 / 0.6.0
void metaSet(const char* owner, const char* serial, const char* fw);
void metaSetTeam(const char (*team)[24], uint8_t n);