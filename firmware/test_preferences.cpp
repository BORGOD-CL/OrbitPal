#include "src/settings_store.h"
#include <cassert>
#include <cstdio>
bool requestPreview(int i){return i==3;}
static int theme=0,city=0;
int themeCount(){return 8;}
int themeCurrent(){return theme;}
void themeSetCurrent(int i){theme=i;}
void themeWallRefresh(){}
void dialApplyTheme(int){}
void goHome(){}
bool standbyActive(){return false;}
bool sleeping=false;
bool calendarSelectCity(int i){city=i;return true;}
bool calendarSetPlace(const char*){return false;}
#include "src/pref_protocol.h"
int main(){
    assert(applyPreference("preview=3") && !applyPreference("preview=4"));
    assert(applyPreference("bright=1") && settingsGet().brightness==1);
    assert(!applyPreference("bright=101") && !applyPreference("bright=0"));
    assert(!applyPreference("wait=31") && applyPreference("wait=120"));
    assert(!applyPreference("lang=1;eco=0") && !applyPreference("gift=1"));
    assert(!applyPreference("newyear=0") && settingsGet().newyear);
    assert(applyPreference("release=1") && settingsGet().alerts==15);
    assert(applyPreference("review=0") && settingsGet().alerts==13);
    assert(!applyPreference("theme=8") && applyPreference("theme=7") && theme==7);
    assert(!applyPreference("city=3") && applyPreference("city=2") && city==2);
    settingsStoreBackend(nullptr,[](const char*,int){return 0;});
    assert(!applyPreference("bright=90") && settingsGet().brightness==1);
    puts("PASS USB settings bounds, isolation, storage failure");
}
