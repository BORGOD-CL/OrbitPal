#include <cassert>
#include <cstring>
#include <cstdio>
#include "frame_parse.h"

int run_theme_store_tests();
int run_settings_tests();
int run_policy_tests();
int run_newyear_tests();
int run_wifi_policy_tests();

int main() {
    run_theme_store_tests();
    run_settings_tests();
    run_policy_tests();
    run_newyear_tests();
    run_wifi_policy_tests();
    const char* line =
        "{\"schema\":1,\"frame_id\":42,\"generated_at\":\"2026-12-28T16:00:00+08:00\","
        "\"qoder\":{\"state\":\"awaiting\"},\"cron\":{\"today\":{\"ok\":1,\"fail\":0}}}";
    Frame f = parseFrame(line);
    assert(f.valid);
    assert(f.state == ST_AWAITING);
    assert(f.frame_id == 42);
    assert(strcmp(f.generated_at, "2026-12-28T16:00:00+08:00") == 0);

    Frame g = parseFrame("{\"qoder\":{\"state\":\"running\"}}");
    assert(g.valid && g.state == ST_RUNNING);

    Frame h = parseFrame("not json");
    assert(!h.valid);

    Frame k = parseFrame("{\"qoder\":{}}");
    assert(!k.valid);  // 缺 state 视为无效帧

    // 多会话：active_sessions 数组解析（state 顺序保留，title 跳过）
    Frame m = parseFrame(
        "{\"qoder\":{\"state\":\"running\",\"active_sessions\":["
        "{\"title\":\"a\",\"state\":\"running\"},"
        "{\"title\":\"b\",\"state\":\"quiet\"},"
        "{\"title\":\"c\",\"state\":\"running\"}]}}");
    assert(m.valid && m.session_count == 3);
    assert(m.session_states[0] == QS_RUNNING);
    assert(m.session_states[1] == QS_QUIET);
    assert(m.session_states[2] == QS_RUNNING);

    // title 含方括号与转义引号不得破坏数组边界扫描
    Frame n = parseFrame(
        "{\"qoder\":{\"state\":\"idle\",\"active_sessions\":["
        "{\"title\":\"fix [bug] \\\"x\\\" ]\",\"state\":\"quiet\"}]}}");
    assert(n.valid && n.session_count == 1 && n.session_states[0] == QS_QUIET);

    Frame e = parseFrame("{\"qoder\":{\"state\":\"idle\",\"active_sessions\":[]}}");
    assert(e.valid && e.session_count == 0);

    Frame o = parseFrame("{\"qoder\":{\"state\":\"idle\"}}");
    assert(o.valid && o.session_count == 0);

    // 超 8 截断
    char big[2048] = "{\"qoder\":{\"state\":\"running\",\"active_sessions\":[";
    for (int i = 0; i < 10; i++)
        strcat(big, "{\"title\":\"s\",\"state\":\"running\"},");
    strcat(big, "{\"title\":\"s\",\"state\":\"running\"}]}}");
    Frame p = parseFrame(big);
    assert(p.valid && p.session_count == 8);

    // 桥接 json.dumps 默认带空格分隔符，解析必须容忍（真机 OFFLINE 事故回归）
    Frame sp = parseFrame(
        "{\"schema\": 1, \"frame_id\": 42, \"generated_at\": \"2026-12-28T16:00:00+08:00\", "
        "\"qoder\": {\"state\": \"awaiting\"}, \"cron\": {\"today\": {\"ok\": 1, \"fail\": 0}}}");
    assert(sp.valid);
    assert(sp.state == ST_AWAITING);
    assert(sp.frame_id == 42);
    assert(strcmp(sp.generated_at, "2026-12-28T16:00:00+08:00") == 0);

    Frame sp2 = parseFrame(
        "{\"qoder\": {\"state\": \"running\", \"active_sessions\": ["
        "{\"title\": \"a\", \"state\": \"running\"}]}}");
    assert(sp2.valid && sp2.session_count == 1 && sp2.session_states[0] == QS_RUNNING);

    // cron.today.fail → cron_fail；"fail" 精确键不撞 "failed" 数组（空格/紧凑两式）
    Frame c1 = parseFrame(
        "{\"qoder\": {\"state\": \"running\"}, \"cron\": {\"today\": {\"ok\": 3, \"fail\": 2}, \"failed\": [\"x\"]}}");
    assert(c1.valid && c1.cron_fail == 2);
    Frame c2 = parseFrame(
        "{\"qoder\":{\"state\":\"idle\"},\"cron\":{\"today\":{\"ok\":3,\"fail\":0},\"failed\":[\"a\",\"b\"]}}");
    assert(c2.valid && c2.cron_fail == 0);
    Frame c3 = parseFrame("{\"qoder\":{\"state\":\"idle\"},\"cron\":{\"failed\":[\"a\"]}}");
    assert(c3.valid && c3.cron_fail == 0);
    // title 内含 "fail" 字样不得误提（自 cron 段起搜）
    Frame c4 = parseFrame(
        "{\"qoder\": {\"state\": \"running\", \"active_sessions\": [{\"title\": \"fix \\\"fail\\\" bug\", \"state\": \"running\"}]}, "
        "\"cron\": {\"today\": {\"ok\": 1, \"fail\": 0}}}");
    assert(c4.valid && c4.cron_fail == 0 && c4.session_count == 1);

    // V3 meta 段：owner/serial/fw_version + team 花名数组
    Frame m1 = parseFrame(
        "{\"qoder\": {\"state\": \"idle\"}, "
        "\"meta\": {\"owner\": \"BSI\", \"serial\": \"DEMO-001\", \"fw_version\": \"0.6.0\", "
        "\"team\": [\"BSI\", \"Orbit3\"]}}");
    assert(m1.valid && m1.has_meta);
    assert(strcmp(m1.meta_owner, "BSI") == 0);
    assert(strcmp(m1.meta_serial, "DEMO-001") == 0);
    assert(strcmp(m1.meta_fw, "0.6.0") == 0);
    assert(m1.team_count == 2);
    assert(strcmp(m1.team[1], "Orbit3") == 0);
    Frame m2 = parseFrame("{\"qoder\": {\"state\": \"idle\"}}");
    assert(m2.valid && !m2.has_meta && m2.team_count == 0);

    // today_done：今日累计完成会话数（缺省 0）
    Frame d1 = parseFrame("{\"qoder\": {\"state\": \"running\", \"today_done\": 29}}");
    assert(d1.valid && d1.today_done == 29);
    Frame d2 = parseFrame("{\"qoder\": {\"state\": \"idle\"}}");
    assert(d2.valid && d2.today_done == 0);

    printf("ALL PASS\n");
    return 0;
}