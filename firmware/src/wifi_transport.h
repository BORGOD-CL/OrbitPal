#pragma once
#include "transport.h"

// WiFi HTTP：GET qoder-watch.local:18787/api/state + X-Token；5s 轮询退避 5→10→30；
// WiFiManager captive portal 首配（含 token 自定义参数）
class WifiTransport : public Transport {
public:
    LinkType type() override { return LINK_WIFI; }
    bool poll(Frame& out) override;
    void begin();
    void startPortal();      // 设置页按需触发（非阻塞门户）
    void processPortal();    // 主循环驱动 wm.process()
    bool portalActive();
    bool configured();
private:
    bool configured_ = false;
    bool portal_ = false;
    bool mdns_ = false;
    uint32_t next_ms_ = 0;
    uint32_t backoff_ = 5000;
    uint8_t fails_ = 0;
    char line_[4096];
};