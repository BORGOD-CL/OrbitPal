#pragma once
#include "frame_parse.h"
enum LinkType { LINK_NONE, LINK_USB, LINK_WIFI, LINK_BLE };
class Transport {
public:
    virtual LinkType type() = 0;
    virtual bool poll(Frame& out) = 0;  // 有新帧返回 true
};