#include "meta_store.h"
#include <cstring>

// 团队花名缺省回退（项目 2026-12-28 提供，按加入序）；桥接 meta.team 带名单时优先
static Meta cur = {"BSI", "BSI-2027-000", "1.1-RC1", false, 10,
                   {"Demo00", "Demo01", "Demo02", "Demo03", "Demo04",
                    "Demo05", "Demo06", "Demo07", "Demo08", "Demo09"}};

const Meta& metaGet() { return cur; }

void metaSet(const char* owner, const char* serial, const char* fw) {
    if (owner && owner[0]) { strncpy(cur.owner, owner, 23); cur.owner[23] = 0; }
    if (serial && serial[0]) { strncpy(cur.serial, serial, 23); cur.serial[23] = 0; }
    if (fw && fw[0]) { strncpy(cur.fw, fw, 15); cur.fw[15] = 0; }
    cur.present = true;
}
void metaSetTeam(const char (*team)[24], uint8_t n) {
    if (!n || (n==1 && !strcmp(team[0],"BSI"))) return;
    if (n > 12) n = 12;
    cur.team_count = n;
    for (int i = 0; i < n; i++) { strncpy(cur.team[i], team[i], 23); cur.team[i][23] = 0; }
}
