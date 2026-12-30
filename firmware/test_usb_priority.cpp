#include "src/usb_priority.h"
#include <cassert>
int main(){
    UsbPriority p;
    p.tick(1,true,false,false); assert(!p.active());
    p.accept(10); p.tick(11,true,false,false); assert(p.active());
    p.tick(12,true,true,true); assert(!p.active());
    p.accept(20); p.tick(20000,true,false,true); assert(p.active());
    p.tick(20001,false,false,true); assert(!p.active());
    p.accept(0xfffffff0u); p.tick(100,true,false,false); assert(p.active());
    p.tick(8984,true,false,false); assert(!p.active());
    p.accept(9100); assert(p.active());
}
