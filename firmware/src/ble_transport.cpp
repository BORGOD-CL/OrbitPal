#include "ble_transport.h"

// v1.0 defaults to USB. Neither boot nor wake may initialize the BLE stack.
#if !defined(ORBITPAL_EXPERIMENTAL_BLE) || !ORBITPAL_EXPERIMENTAL_BLE
BleTransport* BleTransport::instance(){return nullptr;}
bool BleTransport::connected(){return false;}
bool BleTransport::pause(){return true;}
void BleTransport::resume(){}
void BleTransport::begin(){}
void BleTransport::onWrite(const uint8_t*,size_t){}
bool BleTransport::poll(Frame&){return false;}
void BleTransport::notifyAck(uint32_t){}
#else
#include "watch_profile.h"
#include <Arduino.h>
#include <NimBLEDevice.h>

#include "frame_parse.h"

// 自定义 128-bit 服务/特征（spec §4.4）
#define QW_SVC_UUID  "7b1f0001-8c2d-4e6a-9f3b-2a5c8d0e1f01"
#define QW_RX_UUID   "7b1f0002-8c2d-4e6a-9f3b-2a5c8d0e1f01"
#define QW_TX_UUID   "7b1f0003-8c2d-4e6a-9f3b-2a5c8d0e1f01"

static NimBLECharacteristic* txChr = nullptr;
static BleTransport* inst = nullptr;
static portMUX_TYPE frameLock=portMUX_INITIALIZER_UNLOCKED;

BleTransport* BleTransport::instance() { return inst; }

class RxCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* chr) override {
        std::string v = chr->getValue();
        if (inst) inst->onWrite((const uint8_t*)v.data(), v.size());
    }
};

bool BleTransport::connected(){
    return NimBLEDevice::getInitialized() && NimBLEDevice::getServer() && NimBLEDevice::getServer()->getConnectedCount();
}
bool BleTransport::pause(){
    if(connected())return false;
    if(!NimBLEDevice::getInitialized())return true;
    NimBLEDevice::getAdvertising()->stop();
    if(connected())return false;
    NimBLEDevice::deinit(true);
    if(NimBLEDevice::getInitialized()){NimBLEDevice::getAdvertising()->start();return false;}
    txChr=nullptr;return true;
}
void BleTransport::resume(){if(!NimBLEDevice::getInitialized())begin();}
void BleTransport::begin() {
    inst = this;
    uint64_t chip = ESP.getEfuseMac();
    char name[24];
    snprintf(name, sizeof(name), WATCH_NAME "Watch-%04X", (unsigned)(chip & 0xFFFF));
    NimBLEDevice::init(name);
    NimBLEDevice::setMTU(247);
    NimBLEServer* srv = NimBLEDevice::createServer();
    NimBLEService* svc = srv->createService(QW_SVC_UUID);
    NimBLECharacteristic* rx = svc->createCharacteristic(
        QW_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    static RxCallbacks callbacks;
    rx->setCallbacks(&callbacks);
    txChr = svc->createCharacteristic(QW_TX_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    svc->start();
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(QW_SVC_UUID);
    adv->setName(name);
    adv->start();
}

// 分片头 [frame_id u16][idx u8][total u8] + payload
void BleTransport::onWrite(const uint8_t* d, size_t n) {
    if (n < 4) return;
    uint16_t fid = (uint16_t)(d[0] | (d[1] << 8));
    uint8_t idx = d[2], total = d[3];
    if (total == 0 || idx >= total || total > 8) return;
    if (fid != cur_fid_) {
        cur_fid_ = fid;
        got_mask_ = 0;
        len_ = 0;
        total_ = total;
    }
    if(idx==0){got_mask_=0;len_=0;total_=total;}
    if(total!=total_ || got_mask_ != ((1u<<idx)-1))return;
    size_t payload = n - 4;
    if (len_ + payload >= sizeof(line_)) { len_ = 0; got_mask_ = 0; return; }
    memcpy(line_ + len_, d + 4, payload);
    len_ += payload;
    got_mask_ |= (1 << idx);
    if (got_mask_ == (uint8_t)((1 << total_) - 1)) {
        line_[len_] = 0;
        Frame f = parseFrame(line_);
        if (f.valid) { portENTER_CRITICAL(&frameLock); pending_ = f; have_ = true; portEXIT_CRITICAL(&frameLock); }
        len_ = 0;
        got_mask_ = 0;
    }
}

bool BleTransport::poll(Frame& out) {
    portENTER_CRITICAL(&frameLock);
    bool ready=have_;
    if(ready){out=pending_;have_=false;}
    portEXIT_CRITICAL(&frameLock);
    return ready;
}

void BleTransport::notifyAck(uint32_t frame_id) {
    if (!txChr || !NimBLEDevice::getServer()->getConnectedCount()) return;
    char b[24];
    int n = snprintf(b, sizeof(b), "{\"ack\":%u}\n", (unsigned)frame_id);
    txChr->setValue((uint8_t*)b, n);
    txChr->notify();
}
#endif
