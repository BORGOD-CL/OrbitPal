#include <cassert>
#include <cstdio>
#include <cstring>
#include "src/offline_policy.h"
#include "src/settings_store.h"
static char cfg[64]="1,1,1,0,80,60,300,1";
static int readCfg(char* dst,int n){return snprintf(dst,n,"%s",cfg);}
static int writeCfg(const char* src,int n){memcpy(cfg,src,n);cfg[n]=0;return n;}
int main(){
    for(unsigned x=0;x<256;x++){
        IdleConditions gate{bool(x&1),bool(x&2),bool(x&4),bool(x&8),bool(x&16),bool(x&32),bool(x&64),bool(x&128)};
        assert(gate.mayNap()==(x==7));
    }
    assert(!refreshAnchor(899999,0)&&refreshAnchor(900000,0));
    assert(refreshAnchor(uint32_t(0xfffffff0u+900000u),0xfffffff0u));
    ClockAnchor t{};
    constexpr uint64_t now=1798545205000000ULL;
    t.set(now,5000000);
    assert(t.restore(7000000,true)==now+2000000);
    assert(!t.restore(7000000,false)&&!t.restore(4900000,true)&&!t.restore(90000000000ULL,true));
    t.wall++;assert(!t.restore(8000000,true));
    settingsStoreBackend(readCfg,writeCfg);settingsLoad();
    assert(settingsGet().chinese&&settingsGet().eco);
    auto s=settingsGet();s.eco=false;settingsSet(s);settingsLoad();
    assert(!settingsGet().eco&&settingsGet().chinese);
    puts("PASS 256 sleep gates, RTC anchor safety and settings migration");
}
