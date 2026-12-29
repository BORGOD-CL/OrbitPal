#pragma once
// WiFi 启动决策（纯逻辑，native 可测）：begin 绝不开阻塞门户
struct WifiBootDecision {
    bool attempt_connect;  // 有已存凭据才非阻塞连接
    bool start_portal;     // 仅用户按需请求
};
WifiBootDecision wifiBootDecide(bool has_saved, bool portal_requested);
