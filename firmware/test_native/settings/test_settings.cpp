#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include "settings_store.h"
#include "power_policy.h"
#include "sound_policy.h"

static char path[64];

static int fRead(char* buf, int cap) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    int n = (int)fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}

static int fWrite(const char* buf, int len) {
    FILE* f = fopen(path, "w");
    if (!f) return 0;
    fwrite(buf, 1, len, f);
    fclose(f);
    return len;
}

int run_settings_tests() {
    snprintf(path, sizeof(path), "/tmp/qw_settings_test_%d.txt", (int)getpid());
    remove(path);
    settingsStoreBackend(fRead, fWrite);
    settingsLoad();
    Settings d = settingsGet();
    assert(d.standby_anim && d.newyear && d.breath && !d.voice);
    assert(d.standby_wait_s == 60 && d.screen_off_s == 300);
    assert(!d.chinese); d.chinese=true;
    d.standby_anim = false;
    d.brightness = 40;
    d.standby_wait_s = 120;
    settingsSet(d);
    settingsStoreBackend(fRead, fWrite);  // 模拟重启
    settingsLoad();
    Settings r = settingsGet();
    assert(!r.standby_anim && r.chinese);
    assert(r.brightness == 40 && r.standby_wait_s == 120);
    // 非法值钳制
    { FILE* f = fopen(path, "w"); fputs("1,1,1,0,250,999,9999", f); fclose(f); }
    settingsLoad();
    Settings c = settingsGet();
    assert(!c.chinese);
    assert(c.volume==2 && c.alerts==7 && c.quietNight && c.usbAlways && !c.batteryAlways);
    Settings alt=c;
    alt.volume=1;alt.alerts=5;alt.quietNight=false;alt.usbAlways=false;alt.batteryAlways=true;
    settingsSet(alt);settingsLoad();
    auto persisted=settingsGet();
    assert(persisted.volume==1 && persisted.alerts==5 && !persisted.quietNight);
    assert(!persisted.usbAlways && persisted.batteryAlways);
    assert(keepDisplayOn(c,true,-1) && !keepDisplayOn(c,false,100));
    assert(!keepDisplayOn(alt,true,90) && keepDisplayOn(alt,false,21));
    assert(!keepDisplayOn(alt,false,20) && !keepDisplayOn(alt,false,-1));
    assert(policyNext(c,false,false,3600000,0,true)==POL_NONE);
    assert(policyNext(c,true,false,3600000,3500000,true)==POL_WAKE);
    assert(policyNext(c,false,true,3600000,0,true)==POL_WAKE);
    assert(policyNext(c,false,true,0,0,true,true)==POL_NONE);
    for(int h=-1;h<24;h++)for(int i=0;i<3;++i){
        assert(soundAllowed(c,Cue(i),h,false,false)==(h>=8&&h<22));
        assert(!soundAllowed(c,Cue(i),h,true,false));
        assert(!soundAllowed(c,Cue(i),h,false,true));
        assert(soundAllowed(alt,Cue(i),h,false,false)==(i!=1));
    }
    alt.volume=0;
    assert(!soundAllowed(alt,Cue::Done,12,false,false));
    auto done=motif(Cue::Done),ask=motif(Cue::Review),fail=motif(Cue::Failure);
    assert(done.hz[0]<done.hz[1] && done.gap>=1920);
    assert(ask.hz[0]==ask.hz[1] && ask.gap>=3200);
    assert(fail.gap>=1600 && fail.count==3 && fail.hz[0]>fail.hz[1] && fail.hz[1]>fail.hz[2]);
    assert(!soundAllowed(c,Cue::Recorded,12,false,false));
    assert(motif(Cue::Recorded).length>=2400);
    assert(cuePeak(1)==2400 && cuePeak(2)*10==cuePeak(1)*13);
    for(auto m:{done,ask,fail,motif(Cue::Recorded)}){
        assert(m.samples()%128==0 && m.sample(-1)==0 && m.sample(m.samples())==0);
        int pulses=0;
        for(int j=0;j<m.samples();j++){
            assert(m.sample(j,0)==0);
            assert(abs(m.sample(j,1))<=2400 && abs(m.sample(j))<=3120);
            if(j%(m.length+m.gap)>=m.length)assert(m.sample(j)==0);
            if(j%128==0){
                int peak=0;
                for(int k=0;k<128;k++)if(abs(m.sample(j+k))>peak)peak=abs(m.sample(j+k));
                if(peak>400)pulses++;
            }
        }
        assert(pulses==m.length*m.count/128);
    }
    puts("PASS volume, quiet hours, display gates, NVS migration");
    assert(c.brightness <= 100 && c.standby_wait_s == 60 && c.screen_off_s == 300);
    { FILE* f = fopen(path, "w"); fputs("1,1,1,0,0,60,300", f); fclose(f); }
    settingsLoad();
    assert(settingsGet().brightness == 1);  // AMOLED 夜间下限 1
    remove(path);
    printf("ALL PASS\n");
    return 0;
}

int run_policy_tests() {
    Settings s = settingsGet();
    s.standby_anim = true;
    s.standby_wait_s = 60;
    s.screen_off_s = 300;
    // 未到等待时间 → NONE
    assert(policyNext(s, false, false, 10000, 0) == POL_NONE);
    // 到等待时间 + 动画开 → STANDBY
    assert(policyNext(s, false, false, 60000, 0) == POL_STANDBY);
    // 动画关 → 直接 SLEEP
    s.standby_anim = false;
    assert(policyNext(s, false, false, 60000, 0) == POL_SLEEP);
    s.standby_anim = true;
    // 待机中超过息屏超时 → SLEEP
    assert(policyNext(s, true, false, 0, 300000) == POL_SLEEP);
    assert(policyNext(s, true, false, 0, 100000) == POL_NONE);
    // 息屏中触摸 → WAKE
    assert(policyNext(s, false, true, 50, 0) == POL_WAKE);
    assert(policyNext(s, false, true, 5000, 0) == POL_NONE);
    printf("ALL PASS\n");
    return 0;
}