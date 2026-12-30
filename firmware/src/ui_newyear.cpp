#include "watch_i18n.h"
#include "clock_guard.h"
#include "holidays.h"
// Calendar, one-week weather cache and team celebration.
#include <lvgl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <time.h>
#include "ui_newyear.h"
#include "newyear_window.h"
#include "settings_store.h"
#include "meta_store.h"
#include "ui_settings.h"

LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_16)
LV_FONT_DECLARE(font_clock_80)

static lv_obj_t* scr;
static lv_obj_t* dialScr;
static lv_obj_t* dLabel;
static lv_obj_t* cdLabel;
static lv_obj_t* fwObj;
static lv_obj_t *credits,*wish;

static bool celebrating=false;
static uint32_t tickCount = 0;
static bool preview = false;
static uint32_t showMs = 0;

struct P { float x, y, vx, vy; int life; uint32_t col; };
static P ps[64];
static int pn = 0;
static const uint32_t COLS[5] = {0xFFD966, 0xF87825, 0xFFFFFF, 0x62deff, 0xff96ae};  // 鸭黄/嘴橙/白

static void spawn(float cx, float cy) {
    int n = 15;
    for (int i = 0; i < n && pn < 64; i++) {
        float a = (i*24+rand()%10)*3.14159f/180.f;
        float sp = 1.9f + (rand() % 26) / 10.f;
        ps[pn].x = cx;
        ps[pn].y = cy;
        ps[pn].vx = cosf(a) * sp;
        ps[pn].vy = sinf(a) * sp - 1.2f;
        ps[pn].life = 30 + rand() % 16;
        ps[pn].col = COLS[(tickCount/10 + i%2)%5];
        pn++;
    }
}

static void particleCb(lv_timer_t*) {
    if (lv_screen_active() != scr) return;
    if(!calendarCelebrating())return;
    tickCount++;
    if(tickCount%10==0)spawn(85+rand()%296,90+rand()%220);
    for (int i = 0; i < pn; i++) {
        ps[i].vy += 0.075f;  // 重力回落
        ps[i].x += ps[i].vx;
        ps[i].y += ps[i].vy;
        if (--ps[i].life <= 0) {
            ps[i] = ps[pn - 1];
            pn--;
            i--;
        }
    }
    lv_obj_invalidate(fwObj);
}

static void fwDrawCb(lv_event_t* e) {
    lv_layer_t* layer = lv_event_get_layer(e);
    for (int i = 0; i < pn; i++) {
        lv_draw_rect_dsc_t d;
        lv_draw_rect_dsc_init(&d);
        d.bg_color = lv_color_hex(ps[i].col);
        d.bg_opa = ps[i].life > 10 ? LV_OPA_COVER : (lv_opa_t)(ps[i].life * 25);
        if(ps[i].life>10) {
            for(int k=1;k<=2;k++){
                int x=(int)(ps[i].x-k*ps[i].vx*1.35f),y=(int)(ps[i].y-k*ps[i].vy*1.35f);
                lv_area_t tail={x,y,x+2,y+2};d.bg_opa=k==1?130:55;
                lv_draw_rect(layer,&d,&tail);
            }
            d.bg_opa=255;
        }
        d.radius = 2;
        lv_area_t a = {(int32_t)ps[i].x, (int32_t)ps[i].y,
                       (int32_t)ps[i].x + 3, (int32_t)ps[i].y + 3};
        lv_draw_rect(layer, &d, &a);
    }
}

#include "ui_dial.h"
#include "week.h"
#ifdef ARDUINO
#include <Preferences.h>
#endif
// One local gift per board. First byte chooses a default city, followed by
// zero or eight three-byte Han characters. A local override survives updates.
static char gift[26]{};
static int cityOverride=-1;
static char place[34]={},placeName[15]={};
const char* calendarPlace(){return place;}
static bool loadPlace(const char* value,bool persist);

int calendarCity(){return cityOverride>=0?cityOverride:gift[0]=='B'?2:gift[0]=='H'?1:0;}
const char* calendarCityLabel(){
    if(calendarCity()==3)return placeName;
    return calendarCity()==2?trWatch("Beijing","北京"):calendarCity()==1?trWatch("Hangzhou","杭州"):trWatch("Mac / Auto","跟随电脑");
}
static bool saveOption(const char* key,const char* value){
#ifdef ARDUINO
    Preferences prefs;
    if(!prefs.begin("watchwx",false))return false;
    bool ok=prefs.putString(key,value)>0 && prefs.getString(key,"")==value;
    prefs.end();return ok;
#else
    return true;
#endif
}
static bool loadPlace(const char* value,bool persist){
    char name[15],extra;
    int lat,lon;
    if(strlen(value)>=sizeof place || sscanf(value,"%14[A-Za-z0-9-],%4d,%5d%c",name,&lat,&lon,&extra)!=3 ||
       lat<300||lat>5400||lon<7300||lon>13600)return false;
    char canonical[34];
    snprintf(canonical,sizeof canonical,"%s,%d,%d",name,lat,lon);
    if(strcmp(canonical,value))return false;
    if(persist && strcmp(place,value) && !saveOption("place",value))return false;
    strcpy(place,value);strcpy(placeName,name);
    return true;
}
bool calendarSetPlace(const char* value){
    return loadPlace(value,true)&&calendarSelectCity(3);
}
bool calendarSelectCity(int city){
    if(city<0||city>(place[0]?3:2))return false;
    const char value[]={char('0'+city),0};
    if(cityOverride!=city&&!saveOption("override",value))return false;
    cityOverride=city;
    return true;
}
static bool validGift(const char* p){
    if(!p || (*p!='B'&&*p!='H'))return false;
    if(!p[1])return true;
    if(strlen(p)!=25)return false;
    for(int i=1;i<25;i+=3){
        const auto* b=(const unsigned char*)p+i;
        if((b[0]&240)!=224||(b[1]&192)!=128||(b[2]&192)!=128)return false;
        unsigned cp=((b[0]&15)<<12)|((b[1]&63)<<6)|(b[2]&63);
        if(cp<0x4e00||cp>0x9fa5)return false;
    }
    return true;
}
bool calendarGift(const char* p){
    if(!validGift(p))return false;
    if(strcmp(p,gift)&&!saveOption("gift",p))return false;
    strcpy(gift,p);return true;
}
static Week week;
static bool matchesCity(const char* name){
    if(calendarCity()==3)return !strcmp(name,placeName);
    return !calendarCity() || !strcmp(name,calendarCity()==2?"Beijing":"Hangzhou");
}
static char saved[160]{};
static bool persisted=false;
int calendarSavedDay(){return persisted&&matchesCity(week.city)?week.first:0;}
static int offset=0, dayIndex=-1;
static bool datedCache=false;
static lv_obj_t *normal,*head,*hint,*weather,*rangeLab,*stamp,*band,*brand,*edge;
static bool pending=false, moved=false;
static uint32_t firstTap=0;

void calendarWeather(const char* packet){
    if(!packet||!*packet||strlen(packet)>=sizeof(saved))return;
    if(!strcmp(packet,saved)&&persisted)return;
    Week tmp;
    if(!tmp.decode(packet)||!matchesCity(tmp.city)||tmp.first<week.first)return;
    if(tmp.first!=week.first || strcmp(tmp.city,week.city))offset=0;
    week=tmp;strcpy(saved,packet);
#ifdef ARDUINO
    Preferences prefs;
    persisted=false;
    if(prefs.begin("watchwx",false)){
        persisted=prefs.putString("week",saved)>0 && prefs.getString("week","")==saved;
        prefs.end();
    }
#else
    persisted=true;
#endif
    if(newyearScreenActive())newyearTick();
}
static void visible(lv_obj_t* o,bool on){
    if(on)lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
}
static void setParty(bool on){
    celebrating=on;pending=false;
    visible(normal,!on);visible(fwObj,on);visible(band,on);visible(brand,on);
    visible(wish,false);
    if(!on)lv_anim_delete(credits,nullptr);
}
bool calendarCelebrating(){return celebrating;}
static void roll(void* obj,int32_t y){lv_obj_set_y((lv_obj_t*)obj,y);}
static void startCrossing(){
    if(celebrating)return;
    setParty(true);pn=0;tickCount=0;spawn(138,132);spawn(325,256);
    const auto &m=metaGet();
    char list[340]="";
    size_t used=0;
    for(int i=0;i<m.team_count&&i<12;i++)
        used+=snprintf(list+used,sizeof(list)-used,"%s%.23s",i?"\n":"",m.team[i]);
    lv_label_set_text(credits,list);
    lv_obj_set_y(credits,234);lv_obj_update_layout(scr);
    lv_anim_t a;lv_anim_init(&a);
    lv_anim_set_var(&a,credits);lv_anim_set_exec_cb(&a,roll);
    lv_anim_set_values(&a,234,-lv_obj_get_height(credits)-6);
    lv_anim_set_duration(&a,3600+430*m.team_count);
    if(gift[1]){
        char lines[26];snprintf(lines,sizeof lines,"%.12s\n%.12s",gift+1,gift+13);
        lv_label_set_text(wish,lines);visible(wish,true);
        lv_anim_set_delay(&a,3000);
        lv_anim_set_start_cb(&a,[](lv_anim_t*){visible(wish,false);});
    }
    lv_anim_set_completed_cb(&a,[](lv_anim_t*){celebrating=false;visible(normal,true);visible(fwObj,false);visible(band,false);visible(brand,false);});
    lv_anim_start(&a);
}
void calendarTap(int y){
    if(celebrating||moved||lv_tick_get()-showMs<250)return;
    if(preview&&y<105){newyearPreviewEnd();return;}
    if(y>=268){
        pending=false;
        if(dayIndex>=0){offset=(offset+1)%(7-dayIndex);newyearTick();}
        return;
    }
    if(time(nullptr)<1704067200){
        newyearExitToDial();dialHome();settingsEditClock();return;
    }
    if(pending&&lv_tick_get()-firstTap<=380){startCrossing();return;}
    pending=true;firstTap=lv_tick_get();
}
static lv_obj_t* textAt(lv_obj_t* parent,const lv_font_t* font,int y,unsigned color){
    auto o=lv_label_create(parent);lv_label_set_text(o,"");
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_obj_align(o,LV_ALIGN_CENTER,0,y);return o;
}
static lv_obj_t* box(lv_obj_t* parent,int w,int h){
    auto o=lv_obj_create(parent);lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(o,w,h);lv_obj_center(o);return o;
}
void newyearInit(){
    dialScr=lv_screen_active();scr=lv_obj_create(nullptr);
    lv_obj_remove_style_all(scr);lv_obj_set_size(scr,466,466);
    lv_obj_set_style_bg_color(scr,lv_color_hex(0),0);lv_obj_set_style_bg_opa(scr,255,0);
    lv_obj_remove_flag(scr,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(scr,LV_OBJ_FLAG_CLICKABLE);
    edge=box(scr,440,440);lv_obj_set_style_radius(edge,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_border_color(edge,lv_color_hex(0xffcf70),0);lv_obj_set_style_border_width(edge,2,0);
    normal=box(scr,466,466);
    head=textAt(normal,&font_cjk_16,-155,0xffd174);
    dLabel=textAt(normal,&font_cjk_24,-111,0xfff2d9);
    cdLabel=textAt(normal,&lv_font_montserrat_48,-53,0xffffff);
    hint=textAt(normal,&font_cjk_16,0,0xaeb8c6);
    auto line=box(normal,266,1);lv_obj_set_y(line,30);
    lv_obj_set_style_bg_color(line,lv_color_hex(0x344046),0);lv_obj_set_style_bg_opa(line,255,0);
    weather=textAt(normal,&font_cjk_24,63,0x94d9ff);
    rangeLab=textAt(normal,&font_cjk_24,103,0xffffff);
    stamp=textAt(normal,&font_cjk_16,141,0xaab6c2);
    for(int i=0;i<4;i++){
        auto dot=box(normal,i==3?20:6,6);lv_obj_set_pos(dot,(i-1)*24-12,178);
        lv_obj_set_style_radius(dot,4,0);lv_obj_set_style_bg_color(dot,lv_color_hex(i==3?0xffd675:0x505660),0);
        lv_obj_set_style_bg_opa(dot,255,0);
    }
    fwObj=box(scr,466,466);lv_obj_add_event_cb(fwObj,fwDrawCb,LV_EVENT_DRAW_MAIN,nullptr);
    band=box(scr,260,234);lv_obj_set_y(band,15);
    lv_obj_set_style_bg_color(band,lv_color_hex(0),0);lv_obj_set_style_bg_opa(band,125,0);
    credits=lv_label_create(band);lv_obj_set_width(credits,260);
    lv_obj_set_style_text_font(credits,&font_cjk_24,0);lv_obj_set_style_text_line_space(credits,12,0);
    lv_obj_set_style_text_color(credits,lv_color_hex(0xfff3dc),0);lv_obj_set_style_text_align(credits,LV_TEXT_ALIGN_CENTER,0);
    wish=textAt(band,&font_cjk_16,0,0xffebbf);
    lv_obj_set_style_text_letter_space(wish,4,0);
    lv_obj_set_style_text_line_space(wish,10,0);
    lv_obj_set_style_transform_scale(wish,512,0);
    lv_obj_set_style_transform_pivot_x(wish,LV_PCT(50),0);
    lv_obj_set_style_transform_pivot_y(wish,LV_PCT(50),0);
    brand=textAt(scr,&lv_font_montserrat_24,-144,0xffd174);lv_label_set_text(brand,"BSI   /   2027");
    setParty(false);
    lv_obj_add_event_cb(scr,[](lv_event_t*){moved=false;},LV_EVENT_PRESSED,nullptr);
    lv_obj_add_event_cb(scr,[](lv_event_t*){
        moved=true;pending=false;
        auto d=lv_indev_get_gesture_dir(lv_indev_active());
        if(preview){newyearPreviewEnd();return;}
        if(d==LV_DIR_LEFT||d==LV_DIR_RIGHT)dialSwipe(d==LV_DIR_LEFT?-1:1,0);
    },LV_EVENT_GESTURE,nullptr);
    lv_obj_add_event_cb(scr,[](lv_event_t*){
        lv_point_t p;lv_indev_get_point(lv_indev_active(),&p);calendarTap(p.y);
    },LV_EVENT_SHORT_CLICKED,nullptr);
    lv_timer_create(particleCb,50,nullptr);
#ifdef ARDUINO
    Preferences prefs;
    if(prefs.begin("watchwx",true)){
        auto value=prefs.getString("gift","");
        if(validGift(value.c_str()))strcpy(gift,value.c_str());
        auto choice=prefs.getString("override","");
        bool custom=loadPlace(prefs.getString("place","").c_str(),false);
        cityOverride=choice=="3"&&custom?3:choice=="2"?2:choice=="1"?1:choice=="0"?0:-1;
        auto packet=prefs.getString("week","");
        if(packet.length()<sizeof(saved)&&week.decode(packet.c_str())){strcpy(saved,packet.c_str());persisted=true;}
        prefs.end();
    }
#endif
}
void newyearPreviewStart(){preview=true;newyearShow();}
bool newyearPreviewActive(){return preview;}
void newyearPreviewEnd(){preview=false;newyearHide();settingsShow();}
bool newyearActive(){return settingsGet().newyear;}
bool newyearScreenActive(){return scr&&lv_screen_active()==scr;}
void newyearShow(){
    showMs=lv_tick_get();offset=0;pending=false;moved=false;setParty(false);
    lv_screen_load(scr);newyearTick();
}
void newyearHide(){setParty(false);lv_screen_load(dialScr);}
void newyearExitToDial(){preview=false;newyearHide();}
static const char* sky(int id){
    if(id==0)return trWatch("Clear","晴");
    if(id<=3)return trWatch("Cloudy","多云");
    if(id<50)return trWatch("Fog","雾");
    if(id>=95)return trWatch("Thunder","雷雨");
    if((id>=71&&id<80)||id==85||id==86)return trWatch("Snow","雪");
    return trWatch("Rain","雨");
}
void newyearTick(){
    time_t now=time(nullptr);struct tm t;localtime_r(&now,&t);
    bool known=now>=1704067200;
    int year=t.tm_year+1900;
    long left=(long)(newyearTargetEpoch()-now);
    bool counter=known&&left>0&&settingsGet().newyear;
    char buf[96];
    if(!known){
        lv_label_set_text(head,"BSI");lv_label_set_text(dLabel,trWatch("Sync clock","等待校时"));
        lv_label_set_text(cdLabel,"--:--");lv_label_set_text(hint,trWatch("Tap to set time or connect Mac","点按校时或连接电脑"));
    }else if(counter){
        lv_label_set_text(head,trWatch("NEW YEAR   /   2027","2027 新年倒计时"));
        snprintf(buf,sizeof buf,trWatch("%ld days","还剩 %ld 天"),left/86400);if(left/86400==1&&!settingsGet().chinese)strcpy(buf,"1 day");lv_label_set_text(dLabel,buf);
        snprintf(buf,sizeof buf,"%02ld:%02ld:%02ld",left/3600%24,left/60%60,left%60);lv_label_set_text(cdLabel,buf);
        lv_label_set_text(hint,trWatch("Double tap to celebrate","双击倒计时放烟花"));
    }else{
        snprintf(buf,sizeof buf,trWatch("%d    /    DAY %03d","%d 年    第 %d 天"),year,t.tm_yday+1);lv_label_set_text(head,buf);
        static const char* weekdays[]={"星期日","星期一","星期二","星期三","星期四","星期五","星期六"};
        strftime(buf,sizeof buf,"%A",&t);lv_label_set_text(dLabel,trWatch(buf,weekdays[t.tm_wday]));
        snprintf(buf,sizeof buf,"%02d / %02d",t.tm_mon+1,t.tm_mday);lv_label_set_text(cdLabel,buf);
        int leap=year%4==0&&(year%100!=0||year%400==0);
        snprintf(buf,sizeof buf,trWatch("%d of %d days elapsed","全年 %d 天，已过 %d 天"),settingsGet().chinese?365+leap:t.tm_yday,settingsGet().chinese?t.tm_yday:365+leap);
        if(year==2027){
            snprintf(buf,sizeof buf,trWatch("2027  /  Day %d  /  %d elapsed","2027 第%d天  /  已过%d天"),t.tm_yday+1,t.tm_yday);
            lv_label_set_text(head,buf);
        }
        static const char* weekdaysEN[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
        if(year==2027){
            int day=t.tm_yday+1;
            const auto *h=nextBreak(day);
            if(h){
                const char* name=trWatch(h->en,h->zh);
                if(day>=h->first)snprintf(buf,sizeof buf,trWatch("%s  %d/%d","%s假期  %d/%d"),name,day-h->first+1,h->last-h->first+1);
                else snprintf(buf,sizeof buf,trWatch("%s  D-%d","距%s假期 %d 天"),name,h->first-day);
                lv_label_set_text(dLabel,buf);
            }
            if(makeupDay(day))snprintf(buf,sizeof buf,"%s",trWatch("Make-up workday","今日调休上班"));
            else if(day<=3)snprintf(buf,sizeof buf,trWatch("Spring Festival in %d days","距春节假期 %d 天"),36-day);
            else if(h&&day<h->first)snprintf(buf,sizeof buf,trWatch(h->first==h->last?"%s   /   %d day off":"%s   /   %d days off","%s  /  放假 %d 天"),trWatch(weekdaysEN[t.tm_wday],weekdays[t.tm_wday]),h->last-h->first+1);
            else if(!h)snprintf(buf,sizeof buf,trWatch("2028   /   D-%d","距 2028 年 %d 天"),366-day);
            else if(h)snprintf(buf,sizeof buf,trWatch("%s   /   Holiday","%s  /  假期中"),trWatch(weekdaysEN[t.tm_wday],weekdays[t.tm_wday]));
        }
        lv_label_set_text(hint,buf);
    }
    if(preview)lv_label_set_text(head,trWatch("< Settings","< 设置"));
    if(!known && savedClock()){
        time_t last=savedClock();struct tm old;localtime_r(&last,&old);
        strftime(buf,sizeof buf,trWatch("Saved %m/%d  %H:%M","上次记录 %m/%d  %H:%M"),&old);
        lv_label_set_text(head,buf);
    }
    if(!matchesCity(week.city)){
        dayIndex=-1;offset=0;
        lv_label_set_text(weather,calendarCityLabel());
        lv_label_set_text(rangeLab,trWatch("Awaiting forecast","等待天气更新"));
        lv_label_set_text(stamp,trWatch("Sync with Mac","连接电脑同步"));return;
    }
    // Undated boot: show the saved range by absolute date, never as today's weather.
    bool archive=!known && week.first>0;
    if(archive!=datedCache){datedCache=archive;offset=0;}
    int idx=known?week.index(now):(archive?0:-1);
    if(idx!=dayIndex){offset=0;dayIndex=idx;}
    if(idx<0){
        lv_label_set_text(weather,trWatch("Weather","天气"));
        lv_label_set_text(rangeLab,!known?trWatch("Sync clock","等待校时"):week.first?trWatch("Forecast expired","预报已过期"):trWatch("No forecast","暂无预报"));
        lv_label_set_text(stamp,trWatch("Sync with Mac","连接电脑同步"));return;
    }
    int j=idx+offset;
    auto d=week.days[j];time_t date=(time_t)(week.first+j)*86400;struct tm dt;localtime_r(&date,&dt);
    const char* city=!strcmp(week.city,"Beijing")?trWatch("Beijing","北京"):!strcmp(week.city,"Hangzhou")?trWatch("Hangzhou","杭州"):week.city;
    if(archive)snprintf(buf,sizeof buf,"%s  %04d/%02d/%02d",city,dt.tm_year+1900,dt.tm_mon+1,dt.tm_mday);
    else snprintf(buf,sizeof buf,"%s   %02d/%02d",city,dt.tm_mon+1,dt.tm_mday);
    lv_label_set_text(weather,buf);
    snprintf(buf,sizeof buf,"%s    %d ~ %d °C",sky(d.code),d.lo,d.hi);lv_label_set_text(rangeLab,buf);
    if(archive)snprintf(buf,sizeof buf,trWatch("Cache only · %d / 7  >","仅缓存 · 待校时  %d / 7  >"),offset+1);
    else snprintf(buf,sizeof buf,trWatch("Saved   %d / %d    >","已缓存   %d / %d    >"),offset+1,7-idx);
    lv_label_set_text(stamp,buf);
}
