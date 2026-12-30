#pragma once
#include <stddef.h>
#include "transport.h"

// BLE NimBLE 外设：RX write 分片重组 / TX notify 心跳；广播 QoderWatch-<chipid后4>
class BleTransport : public Transport {
public:
    LinkType type() override { return LINK_BLE; }
    bool poll(Frame& out) override;
    void begin();
    bool configure(const char*);
    void tick();
    bool send(const uint8_t*,size_t);
    bool connected();
    bool pause();
    void resume();
    void notifyAck(uint32_t frame_id);
    static BleTransport* instance();
    void onWrite(const uint8_t* data, size_t len);
private:
    char line_[2048];
    size_t len_ = 0;
    uint16_t cur_fid_ = 0;
    uint8_t got_mask_ = 0;
    uint8_t total_ = 0;
    bool have_ = false;
    char pending_[2048];
    size_t pendingLen_=0;
};