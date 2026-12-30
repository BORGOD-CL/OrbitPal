#include "ble_transport.h"

// Native smoke tests have no radio. Hardware waits for USB opt-in.
#ifndef ARDUINO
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
#include <Preferences.h>
#include <lvgl.h>
#include <tusb.h>
#include <atomic>
#include "frame_parse.h"

#define QW_SVC_UUID "7b1f0001-8c2d-4e6a-9f3b-2a5c8d0e1f01"
#define QW_RX_UUID  "7b1f0002-8c2d-4e6a-9f3b-2a5c8d0e1f01"
#define QW_TX_UUID  "7b1f0003-8c2d-4e6a-9f3b-2a5c8d0e1f01"

static NimBLECharacteristic* txChr=nullptr;
static BleTransport* inst=nullptr;
static portMUX_TYPE frameLock=portMUX_INITIALIZER_UNLOCKED;
static std::atomic<int> peer{-1};
static std::atomic<bool> allowed{false};
static uint32_t deadline=0;
static char name[16];
static lv_obj_t *prompt=nullptr;
static bool enabled=false;
BleTransport* BleTransport::instance(){return inst;}

class Peer final: public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* server,ble_gap_conn_desc* d) override {
        if(server->getConnectedCount()!=1 || (!allowed && !NimBLEDevice::isBonded(NimBLEAddress(d->peer_id_addr)))){
            server->disconnect(d->conn_handle);return;
        }
        server->updateConnParams(d->conn_handle,12,12,0,400);
        NimBLEDevice::startSecurity(d->conn_handle);
    }
    void onAuthenticationComplete(ble_gap_conn_desc* d) override {
        if(!d->sec_state.encrypted || !d->sec_state.authenticated || !d->sec_state.bonded ||
            (!allowed && !NimBLEDevice::isBonded(NimBLEAddress(d->peer_id_addr)))){
            NimBLEDevice::getServer()->disconnect(d->conn_handle);return;
        }
        NimBLEDevice::getServer()->setDataLen(d->conn_handle,251);
        allowed=false;
        peer=d->conn_handle;
    }
    void onDisconnect(NimBLEServer*,ble_gap_conn_desc* d) override {
        if(peer==d->conn_handle)peer=-1;
    }
};
class RxCallbacks final: public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c,ble_gap_conn_desc* d) override {
        if(peer!=d->conn_handle || tud_cdc_connected())return;
        auto value=c->getValue();
        inst->onWrite((const uint8_t*)value.data(),value.size());
    }
};
bool BleTransport::connected(){return peer>=0;}
bool BleTransport::pause(){return !enabled;}
void BleTransport::resume(){}
void BleTransport::begin(){
    inst=this;
    Preferences p;
    if(!p.begin("orbitble",true))return;
    String id=p.getString("id","");
    p.end();
    if(id.length()!=8)return;
    snprintf(name,sizeof name,"OP-%s",id.c_str());
    NimBLEDevice::init(name);
    NimBLEDevice::setSecurityAuth(true,true,true);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    NimBLEDevice::setMTU(247);
    static Peer callbacks;
    auto server=NimBLEDevice::createServer();
    server->setCallbacks(&callbacks,false);
    auto svc=server->createService(QW_SVC_UUID);
    auto rx=svc->createCharacteristic(QW_RX_UUID,NIMBLE_PROPERTY::WRITE|NIMBLE_PROPERTY::WRITE_AUTHEN|NIMBLE_PROPERTY::WRITE_ENC);
    static RxCallbacks receiver;
    rx->setCallbacks(&receiver);
    txChr=svc->createCharacteristic(QW_TX_UUID,NIMBLE_PROPERTY::NOTIFY|NIMBLE_PROPERTY::READ_ENC|NIMBLE_PROPERTY::READ_AUTHEN);
    svc->start();
    auto adv=NimBLEDevice::getAdvertising();
    adv->addServiceUUID(QW_SVC_UUID);
    adv->setScanResponse(true);
    adv->setName(name);
    enabled=true;
    if(NimBLEDevice::getNumBonds())adv->start();
}
bool BleTransport::configure(const char* code){
    if(!tud_cdc_connected())return false;
    bool off=!strcmp(code,"off");
    if(!off && (strlen(code)!=8 || strspn(code,"0123456789abcdef")!=8))return false;
    Preferences p;
    if(!p.begin("orbitble",false))return false;
    String value=off?"":code;
    p.putString("id",value);
    bool ok=p.getString("id","?")==value;p.end();
    if(!ok)return false;
    if(enabled){
        NimBLEDevice::getAdvertising()->stop();
        if(NimBLEDevice::getServer()->getConnectedCount())return false;
        NimBLEDevice::deleteAllBonds(); NimBLEDevice::deinit(true);
        enabled=false;peer=-1;txChr=nullptr;
    }
    if(prompt)lv_obj_add_flag(prompt,LV_OBJ_FLAG_HIDDEN);
    deadline=0;allowed=false;
    if(off)return true;
    begin();
    if(!enabled)return false;
    unsigned pin=100000+esp_random()%900000;
    NimBLEDevice::setSecurityPasskey(pin);
    if(!prompt){
        prompt=lv_label_create(lv_layer_top());
        lv_obj_set_style_text_font(prompt,&lv_font_montserrat_24,0);
        lv_obj_set_style_text_color(prompt,lv_color_hex(0x74ffcf),0);
        lv_obj_set_style_bg_color(prompt,lv_color_hex(0x061820),0);
        lv_obj_set_style_bg_opa(prompt,255,0);
        lv_obj_set_style_pad_all(prompt,18,0);
        lv_obj_set_style_radius(prompt,18,0);
    }
    lv_label_set_text_fmt(prompt,"%s   /   %06u",name,pin);
    lv_obj_center(prompt);lv_obj_remove_flag(prompt,LV_OBJ_FLAG_HIDDEN);
    allowed=true;deadline=millis()+120000;
    return NimBLEDevice::getAdvertising()->start();
}
void BleTransport::tick(){
    if(!enabled)return;
    if(deadline && (connected() || (int32_t)(millis()-deadline)>=0)){
        deadline=0;allowed=false;
        if(prompt)lv_obj_add_flag(prompt,LV_OBJ_FLAG_HIDDEN);
        if(!connected())NimBLEDevice::getAdvertising()->stop();
    }
}
bool BleTransport::send(const uint8_t* data,size_t len){
    int id=peer;
    if(id<0 || !txChr || tud_cdc_connected())return false;
    auto server=NimBLEDevice::getServer();
    int mtu=server->getPeerMTU(id);
    if(mtu<23)return false;
    uint32_t start=millis();
    while(len){
        if(peer!=id || tud_cdc_connected() || millis()-start>2000)return false;
        // Reserve buffers for incoming heartbeat writes, responses and security.
        if(os_msys_num_free()<=5){delay(2);continue;}
        size_t n=min(len,(size_t)mtu-3);
        auto mb=ble_hs_mbuf_from_flat(data,n);
        if(!mb){delay(4);continue;}
        int rc=ble_gatts_notify_custom(id,txChr->getHandle(),mb);
        if(rc){delay(4);continue;}
        data+=n;len-=n;
    }
    return true;
}
void BleTransport::notifyAck(uint32_t id){
    char line[72];
    int n=snprintf(line,sizeof line,"BSI " WATCH_KEY " id=%u ble=1\n",id);
    send((const uint8_t*)line,n);
}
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
        // Keep the JSON parser and its large Frame off the NimBLE host stack.
        portENTER_CRITICAL(&frameLock);
        memcpy(pending_,line_,len_+1);
        pendingLen_=len_;
        have_=true;
        portEXIT_CRITICAL(&frameLock);
        len_ = 0;
        got_mask_ = 0;
    }
}

bool BleTransport::poll(Frame& out) {
    static char message[sizeof(pending_)];
    bool eligible=peer>=0 && !tud_cdc_connected();
    portENTER_CRITICAL(&frameLock);
    bool ready=have_ && eligible;
    if(ready)memcpy(message,pending_,pendingLen_+1);
    have_=false;
    portEXIT_CRITICAL(&frameLock);
    if(!ready)return false;
    out=parseFrame(message);
    return out.valid;
}
#endif
