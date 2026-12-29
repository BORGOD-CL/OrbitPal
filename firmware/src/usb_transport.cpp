#include <Arduino.h>
#include "usb_transport.h"

bool UsbTransport::poll(Frame& out) {

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') {
            if(overflow_){overflow_=false;len_=0;continue;}
            line_[len_] = 0;
            Frame f = parseFrame(line_);
            len_ = 0;
            if (f.valid) { out = f; return true; }
        } else if (overflow_){ continue; } else if (len_ < sizeof(line_) - 1) {
            line_[len_++] = c;
        } else {
            overflow_=true; len_=0;
        }
    }
    return false;
}