// UAC1 microphone on the native USB port alongside Arduino's CDC interface.
#include <Arduino.h>
#include "esp32-hal-tinyusb.h"
#include "tusb.h"
#include "device/usbd_pvt.h"
#include <atomic>
namespace {
uint8_t controlIf,streamIf,ep;
constexpr unsigned total=99;
tusb_desc_endpoint_t endpoint;
alignas(4) uint8_t packet[32];
std::atomic<bool> active{false};
std::atomic<unsigned> cursor{0},limit{0};
std::atomic<int16_t*> source{nullptr};
uint16_t descriptors(uint8_t* out,uint8_t* itf){
    controlIf=(*itf)++;streamIf=(*itf)++;
    ep=0x80|tinyusb_get_free_in_endpoint();
    uint8_t label=tinyusb_add_string_descriptor("BSI Watch Mic");
    uint8_t d[]={
        8,11,controlIf,2,1,1,0,label,
        9,4,controlIf,0,0,1,1,0,label,
        9,36,1,0,1,30,0,1,streamIf,
        12,36,2,1,1,2,0,1,0,0,0,0,
        9,36,3,2,1,1,0,1,0,
        9,4,streamIf,0,0,1,2,0,label,
        9,4,streamIf,1,1,1,2,0,label,
        7,36,1,2,1,1,0,
        11,36,2,1,1,2,16,1,0x80,0x3e,0,
        9,5,ep,0x0d,32,0,1,0,0,
        7,37,1,0,0,0,0
    };
    static_assert(sizeof(d)==total);
    memcpy(out,d,total);memcpy(&endpoint,d+total-16,7);return total;
}
struct RegisterMic{RegisterMic(){tinyusb_enable_interface(USB_INTERFACE_CUSTOM,total,descriptors);}} registration;
void reset(uint8_t){active=false;}
uint16_t openMic(uint8_t port,const tusb_desc_interface_t* itf,uint16_t len){
    if(itf->bInterfaceClass!=1||itf->bInterfaceNumber!=controlIf||len<total-8)return 0;
    return usbd_edpt_iso_alloc(port,ep,32)?total-8:0;
}
portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
bool sendPacket(uint8_t port){
    memset(packet,0,32);
    portENTER_CRITICAL(&lock);
    auto p=source.load();unsigned pos=cursor.load(),end=limit.load();
    if(p && pos+16<=end){memcpy(packet,p+pos,32);cursor=pos+16;}
    portEXIT_CRITICAL(&lock);
    return usbd_edpt_xfer(port,ep,packet,32);
}
bool control(uint8_t port,uint8_t stage,const tusb_control_request_t* req){
    if(stage!=CONTROL_STAGE_SETUP)return true;
    if(req->bmRequestType_bit.type!=TUSB_REQ_TYPE_STANDARD)return false;
    static uint8_t alt;
    if(req->bRequest==TUSB_REQ_GET_INTERFACE){
        alt=req->wIndex==streamIf&&active;return tud_control_xfer(port,req,&alt,1);
    }
    if(req->bRequest!=TUSB_REQ_SET_INTERFACE||req->wIndex!=streamIf||req->wValue>1)return false;
    if(active.exchange(false))usbd_edpt_close(port,ep);
    if(req->wValue){
        if(!usbd_edpt_iso_activate(port,&endpoint))return false;
        active=true;if(!sendPacket(port)){active=false;return false;}
    }
    return tud_control_status(port,req);
}
bool complete(uint8_t port,uint8_t addr,xfer_result_t,uint32_t){
    return !active||addr!=ep||sendPacket(port);
}
}
extern "C" const usbd_class_driver_t* usbd_app_driver_get_cb(uint8_t* n){
    static const usbd_class_driver_t cls={"Watch Mic",[](){},nullptr,reset,openMic,control,complete,nullptr};
    *n=1;return &cls;
}
bool watchStreaming(){return active;}
void watchStreamStart(int16_t* p){
    portENTER_CRITICAL(&lock);source=p;cursor=0;limit=0;portEXIT_CRITICAL(&lock);
}
void watchStreamPublish(unsigned n){if(n>=1024)limit=n;}
unsigned watchStreamPosition(){return cursor;}
