#pragma once
#include <cstring>
#include <cstdlib>

// Only accept a single canonical setting. No arbitrary storage keys.
template<typename T>
static bool setField(Settings s,T Settings::*member,int value){
    if(s.*member!=value){s.*member=value;settingsSet(s);}
    return settingsGet().*member==value;
}
static bool applyPreference(const char* command){
    if(!strncmp(command,"place=",6))return calendarSetPlace(command+6);
    char key[16]={},digits[4]={},extra;
    if(sscanf(command,"%15[a-z]=%3[0-9]%c",key,digits,&extra)!=2 ||
       (digits[0]=='0' && digits[1]))return false;
    int v=atoi(digits);
    if(!strcmp(key,"preview"))return v<=3 && requestPreview(v);
    if(!strcmp(key,"city"))return v<=2&&calendarSelectCity(v);
    if(!strcmp(key,"theme")){
        if(v>=themeCount())return false;
        if(v!=themeCurrent()){
            themeSetCurrent(v);
            themeWallRefresh();
            dialApplyTheme(v);
            if(standbyActive()&&!sleeping)goHome();
        }
        return themeCurrent()==v;
    }
    Settings s=settingsGet();
    if(!strcmp(key,"bright"))return v>=1&&v<=100&&setField(s,&Settings::brightness,v);
    if(!strcmp(key,"wait"))return (v==30||v==60||v==120)&&setField(s,&Settings::standby_wait_s,v);
    if(!strcmp(key,"off"))return (v==60||v==300||v==600)&&setField(s,&Settings::screen_off_s,v);
    if(!strcmp(key,"volume"))return v<=2&&setField(s,&Settings::volume,v);
    if(v>1)return false;
    if(!strcmp(key,"lang"))return setField(s,&Settings::chinese,v);
    if(!strcmp(key,"anim"))return setField(s,&Settings::standby_anim,v);
    if(!strcmp(key,"breath"))return setField(s,&Settings::breath,v);
    if(!strcmp(key,"eco"))return setField(s,&Settings::eco,v);
    if(!strcmp(key,"usb"))return setField(s,&Settings::usbAlways,v);
    if(!strcmp(key,"battery"))return setField(s,&Settings::batteryAlways,v);
    if(!strcmp(key,"quiet"))return setField(s,&Settings::quietNight,v);
    const char* cues[]={"done","review","fail","release"};
    for(int i=0;i<4;i++)if(!strcmp(key,cues[i]))
        return setField(s,&Settings::alerts,(s.alerts&~(1<<i))|(v<<i));
    return false;
}
