#include <Arduino.h>
#include <driver/i2s_std.h>
#include "pin_config.h"
#include "es8311.h"
#include "chime.h"
#include "debug_io.h"
#include <Wire.h>

static int regValue(uint8_t reg){
    Wire.beginTransmission(ES8311_ADDRESS_0);
    Wire.write(reg);
    if(Wire.endTransmission(false)!=0 || Wire.requestFrom((uint8_t)ES8311_ADDRESS_0,(uint8_t)1)!=1)return -1;
    return Wire.read();
}

bool playChime(bool audible,Cue cue) {
    const int level=settingsGet().volume;
    if(audible && !level)return false;
    pinMode(PA,OUTPUT);
    digitalWrite(PA,LOW);
    int id1=regValue(0xfd),id2=regValue(0xfe);
    DBG_PRINT("DAC id=%02x%02x\n",id1,id2);
    if(id1!=0x83 || id2!=0x11)return false;
    i2s_chan_handle_t tx=nullptr;
    i2s_chan_config_t cfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    cfg.dma_desc_num=3;
    cfg.dma_frame_num=128;
    cfg.auto_clear=true;
    if(i2s_new_channel(&cfg,&tx,nullptr)!=ESP_OK)return false;
    i2s_std_config_t fmt={};
    fmt.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);
    fmt.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
    fmt.gpio_cfg.mclk=(gpio_num_t)PIN_ES7210_MCLK;
    fmt.gpio_cfg.bclk=(gpio_num_t)PIN_ES7210_BCLK;
    fmt.gpio_cfg.ws=(gpio_num_t)PIN_ES7210_LRCK;
    fmt.gpio_cfg.dout=(gpio_num_t)PIN_ES8311_DOUT;
    fmt.gpio_cfg.din=I2S_GPIO_UNUSED;
    bool enabled=i2s_channel_init_std_mode(tx,&fmt)==ESP_OK && i2s_channel_enable(tx)==ESP_OK;
    auto dev=enabled?es8311_create(0,ES8311_ADDRESS_0):nullptr;
    es8311_clock_config_t clock={};
    clock.mclk_from_mclk_pin=true;
    clock.mclk_frequency=4096000;
    clock.sample_frequency=16000;
    bool ok=dev && es8311_init(dev,&clock,ES8311_RESOLUTION_16,ES8311_RESOLUTION_16)==ESP_OK
        && es8311_voice_mute(dev,true)==ESP_OK
        && es8311_voice_volume_set(dev,70,nullptr)==ESP_OK;
    const int volume=regValue(0x32);
    ok=ok && volume==178;
    DBG_PRINT("DAC volume=%d mute=%d\n",volume,regValue(0x31));
    int16_t buf[256]={};
    const auto pattern=motif(cue);
    constexpr int lead=16,tail=6; // 128 ms for PA settling and 48 ms for DMA drain.
    const int blocks=lead+pattern.samples()/128+tail;
    const uint32_t startMs=millis();
    for(int block=0;ok && block<blocks;++block){
        if(block==1 && audible){
            ok=es8311_voice_mute(dev,false)==ESP_OK;
            if(!ok)break;
            digitalWrite(PA,HIGH);
            int mute=regValue(0x31);
            if(mute<0 || (mute&0x60)){ok=false;break;}
            DBG_PRINT("DAC enabled mute=%d\n",mute);
        }
        for(int i=0;i<128;i++){
            const int t=(block-lead)*128+i;
            const int16_t v=audible?pattern.sample(t,level):0;
            buf[2*i]=buf[2*i+1]=v;
        }
        size_t written=0;
        ok=i2s_channel_write(tx,buf,sizeof buf,&written,40)==ESP_OK && written==sizeof buf;
    }
    digitalWrite(PA,LOW);
    DBG_PRINT("CUE index=%u peak=%d expected_ms=%d write_ms=%u\n",
              unsigned(cue),audible?cuePeak(level):0,blocks*8,unsigned(millis()-startMs));
    if(dev){
        es8311_voice_mute(dev,true);
        es8311_delete(dev);
    }
    if(enabled)i2s_channel_disable(tx);
    i2s_del_channel(tx);
    return ok;
}
