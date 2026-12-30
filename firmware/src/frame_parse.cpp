#include "watch_profile.h"
#include "frame_parse.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>

// 定位 "key" 后的值起点：跳过空白与冒号（容忍 json.dumps 默认带空格分隔符）。
static const char* keyVal(const char* s, const char* key) {
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(s, pat);
    if (!p) return nullptr;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != ':') return nullptr;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

// 在 [start,end) 范围内找 "key":"value"，拷贝到 out。找不到返回 false。
static bool extractStr(const char* s, size_t start, size_t end,
                       const char* key, char* out, size_t outLen) {
    const char* p = keyVal(s + start, key);
    if (!p || (size_t)(p - s) >= end || *p != '"') return false;
    p++;
    size_t i = 0;
    while (p + i < s + end && p[i] && p[i] != '"' && i < outLen - 1) {
        out[i] = p[i];
        i++;
    }
    out[i] = 0;
    return true;
}

// 字符串感知的括号配平：返回 open 处 '[' 对应的 ']' 下标，失配返回 0。
// title 内可能含 []{} 与转义引号，裸 strstr 找 ']' 会切错边界。
static size_t arrayEnd(const char* s, size_t open) {
    bool in_str = false, esc = false;
    int depth = 0;
    for (size_t i = open; s[i]; i++) {
        char c = s[i];
        if (in_str) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') in_str = false;
        } else {
            if (c == '"') in_str = true;
            else if (c == '[' || c == '{') depth++;
            else if (c == ']' || c == '}') {
                depth--;
                if (depth == 0) return i;
            }
        }
    }
    return 0;
}

Frame parseFrame(const char* line) {
    Frame f;
    if (!line) return f;
    size_t len = strlen(line);
    const char* q = strstr(line, "\"" WATCH_KEY "\"");
    if (!q) return f;
    size_t qpos = (size_t)(q - line);
    char state[16] = {0};
    if (!extractStr(line, qpos, len, "state", state, sizeof(state))) return f;
    if      (strcmp(state, "running")  == 0) f.state = ST_RUNNING;
    else if (strcmp(state, "awaiting") == 0) f.state = ST_AWAITING;
    else if (strcmp(state, "error")    == 0) f.state = ST_ERROR;
    else if (strcmp(state, "idle")     == 0) f.state = ST_IDLE;
    else return f;
    const char* fid = keyVal(line, "frame_id");
    if (fid) f.frame_id = (uint32_t)strtoul(fid, nullptr, 10);
    extractStr(line, 0, len, "generated_at", f.generated_at, sizeof(f.generated_at));
    if(extractStr(line,0,len,"pref",f.pref,sizeof f.pref) && strlen(f.pref)>=sizeof(f.pref)-1)f.pref[0]=0;
    extractStr(line,0,len,"gift",f.gift,sizeof(f.gift));
    extractStr(line,0,len,"wx7",f.wx7,sizeof(f.wx7));
    const char* as = keyVal(line, "active_sessions");
    if (as && *as == '[') {
        size_t open = (size_t)(as - line);
        size_t end = arrayEnd(line, open);
        if (end) {
            size_t pos = open + 1;
            while (f.session_count < 8) {
                const char* q2 = keyVal(line + pos, "state");
                if (!q2 || (size_t)(q2 - line) >= end || *q2 != '"') break;
                q2++;
                char sv[12] = {0};
                size_t i = 0;
                while (q2[i] && q2[i] != '"' && i < sizeof(sv) - 1) { sv[i] = q2[i]; i++; }
                if (strcmp(sv, "running") == 0) f.session_states[f.session_count++] = QS_RUNNING;
                else if (strcmp(sv, "quiet") == 0) f.session_states[f.session_count++] = QS_QUIET;
                pos = (size_t)(q2 - line) + i;
            }
        }
    }
    // cron 失败数：自 cron 段起搜 "fail" 精确键（不撞 "failed"，也不撞会话 title 内的字样）
    const char* cr = strstr(line, "\"cron\"");
    if (cr) {
        const char* fv = keyVal(cr, "fail");
        if (fv) {
            unsigned long v = strtoul(fv, nullptr, 10);
            f.cron_fail = v > 255 ? 255 : (uint8_t)v;
        }
    }
    const char* td = keyVal(line, "today_done");
    if (td) f.today_done = (uint16_t)strtoul(td, nullptr, 10);
    // V3 meta 段（自 meta 起搜，防 title 撞键）+ team 花名数组
    const char* mp = strstr(line, "\"meta\"");
    if (mp) {
        f.has_meta = true;
        size_t mpos = (size_t)(mp - line);
        extractStr(line, mpos, len, "owner", f.meta_owner, sizeof(f.meta_owner));
        extractStr(line, mpos, len, "serial", f.meta_serial, sizeof(f.meta_serial));
        extractStr(line, mpos, len, "fw_version", f.meta_fw, sizeof(f.meta_fw));
        const char* ta = keyVal(mp, "team");
        if (ta && *ta == '[') {
            size_t open = (size_t)(ta - line);
            size_t end = arrayEnd(line, open);
            if (end) {
                size_t pos = open + 1;
                while (f.team_count < 12) {
                    const char* q1 = strchr(line + pos, '"');
                    if (!q1 || (size_t)(q1 - line) >= end) break;
                    const char* st = q1 + 1;
                    const char* q2 = st;
                    while (*q2 && *q2 != '"') {
                        if (*q2 == '\\' && q2[1]) q2++;
                        q2++;
                    }
                    size_t n = (size_t)(q2 - st);
                    if (n > 23) n = 23;
                    memcpy(f.team[f.team_count], st, n);
                    f.team[f.team_count][n] = 0;
                    f.team_count++;
                    pos = (size_t)(q2 - line) + 1;
                }
            }
        }
    }
    extractStr(line,0,len,"test_view",f.test_view,sizeof(f.test_view));
    extractStr(line,0,len,"ptt",f.voice,sizeof(f.voice));
    parseTasks(keyVal(line,"tasks"),f.tasks);
    f.valid = true;
    return f;
}