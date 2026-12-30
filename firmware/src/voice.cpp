// ES7210 register settings derived from Espressif esp-adf esp_codec_dev ES7210 (Apache-2.0).
// USB push to talk. Audio can leave the board only after a physical BOOT hold.
#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s_std.h>
#include <esp_heap_caps.h>
#include <mbedtls/base64.h>
#include "voice.h"
#include <esp_timer.h>
#include <esp_system.h>
#include "voice_guard.h"
#include "chime.h"
#include "pin_config.h"
#include "debug_io.h"
#include "watch_i18n.h"
#include "watch_profile.h"
LV_FONT_DECLARE(font_cjk_24)
bool watchStreaming();
void watchStreamStart(int16_t*);
void watchStreamPublish(unsigned);
unsigned watchStreamPosition();
namespace {
static bool live=false,nativeRequested=false;
static uint32_t nativeAt=0;
#ifdef WATCH_CODEX
// Independent of LVGL and loopTask. Arm only for a physical BOOT recording.
static esp_timer_handle_t recGuard=nullptr;
static void stalledRecording(void*){esp_restart();}
#endif
constexpr unsigned rate=16000,limit=rate*20;
static i2s_chan_handle_t rx=nullptr;
static int16_t* pcm=nullptr;
static unsigned samples=0,skip=0;
static bool ready=false,on=false;
static uint32_t lastHost=0,started=0,until=0;
static lv_obj_t *panel,*title,*detail,*bar;
static int peak=0;
static lv_obj_t *wave[25];
static int heights[25];
static int16_t stereo[640];
static bool reg(uint8_t addr,uint8_t val){
    Wire.beginTransmission(0x40);Wire.write(addr);Wire.write(val);return Wire.endTransmission()==0;
}
static void stopMic(){
    if(rx){
        i2s_channel_disable(rx);i2s_del_channel(rx);rx=nullptr;
        reg(0x4b,255);reg(0x4c,255);reg(0x40,0xc0);reg(1,0x7f);reg(6,7);
    }
}
static bool beginMic(){
    i2s_chan_config_t cfg=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    cfg.dma_desc_num=12;cfg.dma_frame_num=256;
    if(i2s_new_channel(&cfg,nullptr,&rx)!=ESP_OK)return false;
    i2s_std_config_t fmt={};
    fmt.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(rate);
    fmt.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
    fmt.gpio_cfg.mclk=(gpio_num_t)PIN_ES7210_MCLK;
    fmt.gpio_cfg.bclk=(gpio_num_t)PIN_ES7210_BCLK;
    fmt.gpio_cfg.ws=(gpio_num_t)PIN_ES7210_LRCK;
    fmt.gpio_cfg.din=(gpio_num_t)PIN_ES7210_DIN;
    fmt.gpio_cfg.dout=I2S_GPIO_UNUSED;
    if(i2s_channel_init_std_mode(rx,&fmt)!=ESP_OK||i2s_channel_enable(rx)!=ESP_OK){stopMic();return false;}
    const uint8_t setup[][2]={{0,255},{0,0x41},{1,0x3f},{9,0x30},{10,0x30},{0x23,0x2a},{0x22,10},{0x20,10},{0x21,0x2a},
        {8,0x10},{0x40,0x43},{0x41,0x70},{0x42,0x70},{7,0x20},{2,0xc1},{4,1},{5,0},{0x11,0x60},{0x12,0},
        {1,0x34},{6,0},{0x47,8},{0x48,8},{0x49,255},{0x4a,255},{0x4b,0},{0x4c,255},{0x43,0x1c},{0x44,0x1c},{0,0x71},{0,0x41}};
    for(auto &pair:setup){
        uint8_t val=pair[1];
        if(pair[0]==8){
            Wire.beginTransmission(0x40);Wire.write((uint8_t)8);
            if(Wire.endTransmission(false)!=0 || Wire.requestFrom((uint8_t)0x40,(uint8_t)1)!=1){stopMic();return false;}
            val=Wire.read()&0xfe; // Preserve channel mode. Clearing the whole register loses 14/16 frames.
        }
        if(!reg(pair[0],val)){stopMic();return false;}
    }
    skip=rate/12;peak=0;samples=0;started=millis();return true;
}
static void show(const char* t,const char* sub,uint32_t ms){
    for(int i=0;i<25;i++){heights[i]=4;lv_obj_set_height(wave[i],4);if(on)lv_obj_remove_flag(wave[i],LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(wave[i],LV_OBJ_FLAG_HIDDEN);}
    lv_obj_set_style_border_color(panel,lv_color_hex(on?(live?0x69d9ff:0x73e6bc):0xffcd68),0);
    lv_label_set_text(title,t);lv_label_set_text(detail,sub);
    lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);
    lv_bar_set_value(bar,0,LV_ANIM_OFF);
    until=millis()+ms;
}
static void clearAudio(){
    if(pcm){memset(pcm,0,samples*2);free(pcm);pcm=nullptr;}
    memset(stereo,0,sizeof(stereo));samples=0;
}
static bool upload(){
    if(!dbgOn()||!Serial.printf("\nPTT %u\n",samples))return false;
    unsigned char out[520];out[0]=64;
    for(unsigned pos=0;pos<samples;pos+=192){
        size_t n=0;
        if(mbedtls_base64_encode(out+1,sizeof(out)-2,&n,(const unsigned char*)(pcm+pos),2*min(192u,samples-pos)))return false;
        out[n+1]=10;if(!dbgOn()||Serial.write(out,n+2)!=n+2)return false;
        if(pos%3072==0)delay(1);
    }
    return Serial.println("PTT_END")>0;
}
}
void voiceInit(){
#ifdef WATCH_CODEX
    esp_timer_create_args_t cfg={};
    cfg.callback=stalledRecording;
    cfg.name="recGuard";
    if(esp_timer_create(&cfg,&recGuard)!=ESP_OK)recGuard=nullptr;
#endif
    pinMode(PA,OUTPUT);digitalWrite(PA,LOW);
    panel=lv_obj_create(lv_layer_top());
    lv_obj_set_size(panel,410,410);lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel,lv_color_hex(0x10161a),0);
    lv_obj_set_style_radius(panel,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_border_color(panel,lv_color_hex(0xffcd68),0);
    lv_obj_remove_flag(panel,LV_OBJ_FLAG_SCROLLABLE);
    auto name=lv_label_create(panel);lv_label_set_text(name,WATCH_TITLE "   /   MIC");
    lv_obj_set_style_text_font(name,&lv_font_montserrat_16,0);
    lv_obj_set_style_text_color(name,lv_color_hex(0xffcd68),0);lv_obj_align(name,LV_ALIGN_CENTER,0,-105);
    title=lv_label_create(panel);detail=lv_label_create(panel);
    for(auto o:{title,detail}){lv_obj_set_style_text_font(o,&font_cjk_24,0);lv_obj_set_style_text_color(o,lv_color_hex(0xffffff),0);}
    lv_obj_align(title,LV_ALIGN_CENTER,0,-65);lv_obj_align(detail,LV_ALIGN_CENTER,0,99);
    for(int i=0;i<25;i++){
        auto w=wave[i]=lv_obj_create(panel);lv_obj_remove_style_all(w);
        lv_obj_set_size(w,6,4);lv_obj_align(w,LV_ALIGN_CENTER,(i-12)*11,0);
        lv_obj_set_style_radius(w,3,0);lv_obj_set_style_bg_opa(w,255,0);
        lv_obj_set_style_bg_color(w,lv_color_hex(i<18?0x64dfc0:0xffcd68),0);
    }
    bar=lv_bar_create(panel);lv_obj_set_size(bar,245,5);lv_obj_align(bar,LV_ALIGN_CENTER,0,55);
    lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
}
bool voiceBusy(){return on||!lv_obj_has_flag(panel,LV_OBJ_FLAG_HIDDEN);}
bool voiceRecording(){return on;}
bool previewCue(Cue cue){
    // Preview runs synchronously; LV_EVENT_CLICKED already represents one release.
    if(voiceBusy() || watchStreaming() || !settingsGet().volume)return false;
    return playChime(true,cue);
}
void voiceHost(const char* action){
    if(!strcmp(action,"ready")){ready=true;lastHost=millis();}
    if(on && !live && !nativeRequested && !strcmp(action,"native")){
        nativeRequested=true;nativeAt=lastHost=millis();
        DBG_PRINTLN("NATIVE_ACK");
    }
    if(on)return;
    if(!strncmp(action,"mutecheck",9) && strlen(action)==10 && action[9]>='0' && action[9]<='3'){
        if(!voiceBusy() && !watchStreaming()){
            bool ok=playChime(false,Cue(action[9]-'0'));
            DBG_PRINT("SPEAKER ok=%d audible=0\n",ok);
        }
        return;
    }
    if(!strcmp(action,"ding") || !strcmp(action,"review") || !strcmp(action,"failed") || !strcmp(action,"spkcheck")){
        Cue cue=!strcmp(action,"review")?Cue::Review:!strcmp(action,"failed")?Cue::Failure:Cue::Done;
        bool audible=strcmp(action,"spkcheck")!=0;
        time_t now=time(nullptr);struct tm tm={};
        int hour=now>=1704067200 && localtime_r(&now,&tm)?tm.tm_hour:-1;
        if(audible && !soundAllowed(settingsGet(),cue,hour,false,voiceBusy() || watchStreaming())){
            DBG_PRINTLN("SPEAKER suppressed");
            return;
        }
        static uint32_t last[3]={};
        auto& stamp=last[unsigned(cue)];
        if(!voiceBusy() && !watchStreaming() && (!stamp || millis()-stamp>5000)){
            stamp=millis();
            bool ok=playChime(audible,cue);
            DBG_PRINT("SPEAKER ok=%d audible=%d\n",ok,audible);
        }
        return;
    }
    if(!strcmp(action,"manual"))show("Check Codex","Stop dictation on Mac",3500);
    if(!strcmp(action,"inserted"))show(trWatch("Draft ready","已填入草稿"),trWatch("Review on Mac","在电脑确认"),1800);
    if(!strcmp(action,"copied"))show(trWatch("Copied","已复制"),trWatch("Paste on Mac","在电脑粘贴"),2200);
    if(!strcmp(action,"quiet"))show(trWatch("Too quiet","音量太低"),trWatch("Move closer","请靠近麦克风"),3400);
    if(!strcmp(action,"packet"))show(trWatch("USB interrupted","传输中断"),trWatch("Retry via USB","请重试"),3400);
    if(!strcmp(action,"engine"))show(trWatch("ASR error","转写错误"),trWatch("Check Mac","检查电脑"),3400);
    if(!strcmp(action,"short"))show(trWatch("Partial speech","识别不完整"),trWatch("Hold and retry","按住再试"),3400);
    if(!strcmp(action,"empty"))show(trWatch("No speech","未识别到语音"),trWatch("Hold BOOT to retry","长按 BOOT 重试"),1800);
    if(!strcmp(action,"loopcheck")&&!voiceBusy()){
        pcm=(int16_t*)heap_caps_malloc(2*limit,MALLOC_CAP_SPIRAM);
        if(pcm){samples=limit;for(unsigned i=0;i<samples;i++)pcm[i]=(int16_t)i;upload();clearAudio();}
    }
    if(!strcmp(action,"miccheck")){
        // One local signal-level probe only. Never buffer or transmit microphone content.
        show(trWatch("Mic check","麦克风测试"),"0.4 s",1000);lv_timer_handler();
        bool ok=beginMic();unsigned frames=0,peaks[2]={};uint32_t start=millis();
        while(ok&&millis()-start<400){
            size_t n=0;if(i2s_channel_read(rx,stereo,sizeof(stereo),&n,40)!=ESP_OK)continue;
            if(millis()-start>220)for(unsigned i=0;i<n/2;i++)peaks[i%2]=max(peaks[i%2],(unsigned)abs((int)stereo[i]));
            frames+=n/4;
        }
        stopMic();clearAudio();DBG_PRINT("MIC_CHECK ok=%d frames=%u left=%u right=%u\n",ok,frames,peaks[0],peaks[1]);
    }
}
void voiceStart(){
    nativeRequested=false;
    live=watchStreaming();
    if(!live && (!ready || millis()-lastHost>12000 || !dbgOn())){
        show(trWatch("Voice unavailable","语音未连接"),trWatch("Start Mac bridge","启动电脑桥接"),1800);return;
    }
    pcm=(int16_t*)heap_caps_malloc(2*limit,MALLOC_CAP_SPIRAM);
    if(!pcm||!beginMic()){clearAudio();show("Mic error","ES7210",1800);return;}
#ifdef WATCH_CODEX
    if(!recGuard || esp_timer_start_once(recGuard,30000000ULL)!=ESP_OK){
        stopMic();clearAudio();show("Mic error","Timer",1800);return;
    }
#endif
    on=true;show(trWatch("Listening","正在聆听"),trWatch("PWR cancels","按电源键取消"),21000);
    if(live){watchStreamStart(pcm);lv_label_set_text(detail,"USB MIC   /   LIVE");}
    else {DBG_PRINTLN("NATIVE_CAP");DBG_PRINTLN("PTT_BEGIN");}
}
void voiceTick(bool held,bool cancel){
    if(!on){
        if(voiceBusy() && (cancel || (int32_t)(millis()-until)>=0))lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
        return;
    }
    // Drain queued DMA frames before releasing the codec. Debounce short BOOT dropouts.
    static uint32_t released=0;
    if(held)released=0;
    else if(!released)released=millis();
    size_t n=0;
    for(int tries=0;tries<14;tries++){
        i2s_channel_read(rx,stereo,sizeof(stereo),&n,1);
        if(!n)break;
        for(size_t i=0;i+1<n/2&&samples<limit;i+=2){
            if(skip){skip--;continue;}
            int v=stereo[i];pcm[samples++]=v;peak=max(peak,abs(v));
        }
    }
    if(nativeRequested && nativeLinkLost(live,watchStreaming(),dbgOn(),millis()-nativeAt,millis()-lastHost))
        cancel=true;
    if(nativeRequested && !live && held && !cancel && watchStreaming()){
        live=true;
        samples=0;
        watchStreamStart(pcm);
        lv_label_set_text(detail,"USB MIC   /   LIVE");
        DBG_PRINTLN("NATIVE_LIVE");
    }
    if(live)watchStreamPublish(samples);
    if(cancel||(live?!watchStreaming():!dbgOn())||(!held && millis()-released>=150)||samples>=limit||millis()-started>=20500){
        released=0;
        DBG_PRINT("MIC_TIMING ms=%u samples=%u\n",(unsigned)(millis()-started),samples);
        stopMic();on=false;
#ifdef WATCH_CODEX
        esp_timer_stop(recGuard);
#endif
        if(live){
            uint32_t t=millis();
            while(!cancel && watchStreaming() && samples>=1024 && watchStreamPosition()+16<=samples && millis()-t<200)delay(1);
            if(nativeRequested){
                if(cancel || !watchStreaming())DBG_PRINTLN("NATIVE_CANCEL");
                else DBG_PRINTLN("NATIVE_END");
            }
            watchStreamStart(nullptr);live=false;show("USB MIC",cancel?"Cancelled":"Stopped",900);
        }else if(nativeRequested){
            DBG_PRINTLN("NATIVE_CANCEL");
            show("USB MIC","Not connected",1800);
        }else if(cancel||!dbgOn()||samples<rate/4){
            DBG_PRINTLN("PTT_CANCEL");
            show(trWatch("Cancelled","已取消"),"",950);
        }else{
            show(trWatch("Transcribing","正在转写"),"Mac",25000);lv_timer_handler();
            if(!upload())show("USB error","Retry",3000);
            else if(!held && !watchStreaming()){
                time_t now=time(nullptr);struct tm tm={};
                int hour=now>=1704067200 && localtime_r(&now,&tm)?tm.tm_hour:-1;
                if(soundAllowed(settingsGet(),Cue::Recorded,hour,false,false))
                    playChime(true,Cue::Recorded);
            }
        }
        clearAudio();return;
    }
    static uint32_t last=0;
    if(millis()-last>72){
        last=millis();char line[64];snprintf(line,sizeof line,"%s   %02u / 20",trWatch("REC","录音"),samples/rate);
        lv_label_set_text(title,line);lv_bar_set_value(bar,100*samples/limit,LV_ANIM_OFF);
        if(samples>rate*17)lv_obj_set_style_border_color(panel,lv_color_hex(0xff875a),0);
        for(int i=0;i<25;i++){
            heights[i]=i==24?4+min(68,(int)(sqrtf(max(0,peak-85))*1.55f)):heights[i+1];
            lv_obj_set_height(wave[i],heights[i]);
        }
        peak=0;
    }
}
