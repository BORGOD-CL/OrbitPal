#pragma once
#include <cstdint>
#include "task_list.h"

enum QState { ST_IDLE, ST_RUNNING, ST_AWAITING, ST_ERROR, ST_OFFLINE };
enum QSessionState { QS_RUNNING, QS_QUIET };

struct Frame {
    TaskList tasks;
    bool valid = false;
    QState state = ST_IDLE;
    uint32_t frame_id = 0;
    char generated_at[32] = {0};
    char voice[16]{};
    char test_view[16]{};
    char pref[48]={};
    char gift[27]={};
    char wx7[160]={};
    uint8_t session_count = 0;
    uint8_t session_states[8] = {0};
    uint8_t cron_fail = 0;
    uint16_t today_done = 0;
    bool has_meta = false;
    char meta_owner[24] = {0};
    char meta_serial[24] = {0};
    char meta_fw[16] = {0};
    uint8_t team_count = 0;
    char team[12][24] = {{0}};
};

Frame parseFrame(const char* line);