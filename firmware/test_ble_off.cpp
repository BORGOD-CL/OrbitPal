#include "src/ble_transport.h"
#include <cassert>
int main(){
    BleTransport bt;
    Frame frame;
    bt.begin();
    for(int i=0;i<3;i++){
        assert(!bt.connected() && !bt.instance());
        bt.onWrite(nullptr,0);
        assert(!bt.poll(frame));
        assert(bt.pause());
        bt.resume();
    }
    assert(!bt.connected() && !bt.instance());
}
