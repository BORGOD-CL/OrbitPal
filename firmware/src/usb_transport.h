#pragma once
#include "transport.h"
class UsbTransport : public Transport {
public:
    LinkType type() override { return LINK_USB; }
    bool poll(Frame& out) override;
private:
    char line_[4096];
    size_t len_ = 0;
    bool overflow_ = false;
};