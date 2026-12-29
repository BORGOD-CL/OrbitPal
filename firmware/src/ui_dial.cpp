#include "ui_newyear.h"
#include "clock_guard.h"
#include <lvgl.h>
#include <time.h>
#include <cstdio>
#include <initializer_list>
#include <cstring>
#include "ui_dial.h"
#include "theme.h"
#include "watch_i18n.h"
LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_36)
#include "assets_pack.h"
#include "watch_profile.h"
LV_FONT_DECLARE(font_clock_80)
LV_FONT_DECLARE(font_cjk_16)
namespace {
lv_obj_t *face,*portrait,*digits,*calendar,*stateLine,*detail,*rim,*dots[4],*info,*heading,*value,*caption,*more;
lv_image_dsc_t bitmap[8]{};
unsigned page=0, active=0, done=0, failed=0;
int previous=0;
bool down=false, stale=false, canUndo=false;
uint32_t undoAt=0, since=0;
QState state=ST_OFFLINE;
char linkName[12]="USB";
const unsigned muted=0xa4afbf;
void hide(lv_obj_t* o,bool hidden){
    if(hidden) lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);
}
lv_obj_t* layer(lv_obj_t* parent,int size){
    auto o=lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE); lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(o,size,size); lv_obj_center(o);return o;
}
lv_obj_t* label(lv_obj_t* parent,const lv_font_t* font,int y,unsigned color=0xffffff){
    auto o=lv_label_create(parent);
    lv_label_set_text(o,"");
    lv_obj_set_style_text_font(o,font,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_obj_align(o,LV_ALIGN_CENTER,0,y);return o;
}
void put(lv_obj_t* o,const char* text){
    if(strcmp(lv_label_get_text(o),text))lv_label_set_text(o,text);
}
QState actual(){return down||stale?ST_OFFLINE:state;}
void statusDuration(){
    if(page!=1 || actual()!=ST_RUNNING)return;
    unsigned elapsed=(lv_tick_get()-since)/1000;
    char message[64];
    snprintf(message,sizeof message,trWatch("In state   %02u:%02u:%02u","状态持续   %02u:%02u:%02u"),elapsed/3600,elapsed/60%60,elapsed%60);
    put(more,message);
}
lv_obj_t *inbox,*rows[4];
struct Notice { int state; char stamp[8]; };
Notice recent[4]{};
int used=0;
void refreshInbox(){
    for(int i=0;i<4;i++){
        char line[96]={};
        if(i<used)snprintf(line,sizeof line,"%s    /    %s",recent[i].stamp,recent[i].state==5?trWatch("Completed","已完成"):watchStatus(recent[i].state));
        else if(i==0)snprintf(line,sizeof line,"%s",trWatch("No updates yet","暂无消息"));
        put(rows[i],line);
    }
}
void notice(int v){
    for(int i=3;i>0;i--)recent[i]=recent[i-1];
    time_t now=time(nullptr); struct tm t;localtime_r(&now,&t);
    recent[0].state=v;strftime(recent[0].stamp,8,t.tm_year<120?"--:--":"%H:%M",&t);
    if(used<4)used++;
    if(inbox)refreshInbox();
}
void render(){
    QState s=actual();
    const bool zh=settingsGet().chinese;
    lv_obj_set_style_text_font(stateLine,zh?&font_cjk_24:&lv_font_montserrat_24,0);
    lv_obj_set_style_text_font(value,page==2&&s!=ST_OFFLINE?&font_clock_80:(page==1&&zh?&font_cjk_36:&lv_font_montserrat_48),0);
    lv_obj_set_style_text_font(caption,zh?&font_cjk_24:&lv_font_montserrat_24,0);
    for(auto o:{heading,detail,more,calendar})lv_obj_set_style_text_font(o,zh?&font_cjk_16:&lv_font_montserrat_16,0);
    bool offline=s==ST_OFFLINE;
    static QState old=ST_OFFLINE;
    if(old!=s){if(s!=ST_IDLE || old!=ST_OFFLINE)notice(s);since=lv_tick_get();old=s;}
    unsigned c=watchColor(s);
    lv_obj_set_style_border_color(rim,lv_color_hex(c),0);
    lv_obj_set_style_border_width(rim,s==ST_AWAITING||s==ST_ERROR?7:3,0);
    lv_obj_set_style_border_opa(rim,offline?110:220,0);
    lv_obj_set_style_text_color(stateLine,lv_color_hex(c),0);
    hide(face,page!=0);hide(info,page==0);
    char b[72];
    snprintf(b,sizeof b,"%s   /   %s",WATCH_TITLE,watchStatus(s));put(stateLine,b);
    if(canUndo)put(detail,trWatch("Tap to undo","单击撤销"));
    else if(offline)put(detail,trWatch("Waiting for Mac","等待连接"));
    else{
        snprintf(b,sizeof b,trWatch("%s    /    %u done","%s    /    已完成 %u"),linkName,done);put(detail,b);
    }
    if(!page)return;
    char count[16];
    snprintf(count,sizeof count,"%u",done);
    put(heading,page==1?trWatch(WATCH_TITLE "    /    TASKS",WATCH_TITLE "    /    任务"):trWatch("TODAY","今日概览"));
    put(value,page==1?watchStatus(s):(offline?"--":count));
    lv_obj_set_style_text_color(value,lv_color_hex(page==1?c:offline?muted:0x73e6bc),0);
    if(offline){put(caption,trWatch("No live data","暂无数据"));put(more,trWatch("Waiting for Mac","等待连接"));}
    else if(page==2){
        put(caption,trWatch("Completed","已完成"));
        snprintf(b,sizeof b,trWatch("Active %u   /   Scheduled fails %u","运行中 %u    /    定时失败 %u"),active,failed);
        put(more,b);
    }else{
        snprintf(b,sizeof b,trWatch("%u active","活跃会话 %u"),active);put(caption,b);
        if(s==ST_RUNNING)statusDuration();
        else put(more,s==ST_AWAITING?trWatch("Check " WATCH_NAME,"请在电脑确认"):s==ST_ERROR?trWatch("Check logs","查看日志"):linkName);
    }
}
void showRole(int idx){
    auto t=themeGet(idx);
    if(!t||idx>=8)return;

    auto &bm=bitmap[idx];
    if(!bm.data){
        char name[48];snprintf(name,sizeof name,"%s160",t->avatar_name);
        auto e=assetsFind(name);
        auto p=e?assetsPersistent(e):nullptr;
        if(p)assetsFrameDscPtr(e,0,p,&bm);
    }
    hide(portrait,!bm.data);
    if(bm.data)lv_image_set_src(portrait,&bm);
 }
void updateDots(){
    for(int i=0;i<4;i++){
        bool selected=i==(page==2?0:page==1?2:page==3?3:1);
        lv_obj_set_width(dots[i],selected?20:6);
        lv_obj_set_style_bg_color(dots[i],lv_color_hex(selected?0xffd675:0x505660),0);
    }
}
}
static lv_obj_t *cell;
void dialBattery(int pct,bool plugged,bool charging){
    if(!cell)return;
    char s[32];
    if(pct<0)snprintf(s,sizeof s,"%s",plugged?"USB":"--%");
    else snprintf(s,sizeof s,"%s%d%%",charging?"+ ":plugged?"USB ":"",pct);
    put(cell,s);
    lv_obj_set_style_text_color(cell,lv_color_hex(pct<0?muted:charging?0x73e6bc:pct<=10?0xff6058:pct<=20?0xffcd68:muted),0);
}
void dialInit(){
    auto root=lv_screen_active();
    lv_obj_remove_flag(root,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(root,lv_color_hex(0),0);
    rim=layer(root,440);lv_obj_set_style_radius(rim,LV_RADIUS_CIRCLE,0);
    face=layer(root,466);info=layer(root,466);
    cell=label(face,&lv_font_montserrat_16,-201,muted);
    portrait=lv_image_create(face);lv_obj_align(portrait,LV_ALIGN_CENTER,0,-122);
    lv_image_set_scale(portrait,216);
    digits=label(face,&font_clock_80,2);
    calendar=label(face,&lv_font_montserrat_16,62,muted);
    stateLine=label(face,&lv_font_montserrat_24,110);
    detail=label(face,&lv_font_montserrat_16,145,muted);
    for(int i=0;i<4;i++){
        dots[i]=layer(root,6);lv_obj_align(dots[i],LV_ALIGN_CENTER,(i-1)*24-12,178);
        lv_obj_set_style_radius(dots[i],4,0);lv_obj_set_style_bg_opa(dots[i],255,0);
    }
    heading=label(info,&lv_font_montserrat_16,-120,muted);
    value=label(info,&lv_font_montserrat_48,-35);
    caption=label(info,&lv_font_montserrat_24,35);
    more=label(info,&lv_font_montserrat_16,114,muted);
    inbox=layer(root,466);
    lv_obj_set_style_bg_opa(inbox,LV_OPA_COVER,0);lv_obj_set_style_bg_color(inbox,lv_color_hex(0x060b12),0);
    label(inbox,&font_cjk_24,-142,0xffcd68);
    for(int i=0;i<4;i++)rows[i]=label(inbox,&font_cjk_24,-78+50*i,i?muted:0x73e6bc);
    label(inbox,&font_cjk_16,142,muted);
    hide(inbox,true);
    showRole(themeCurrent());updateDots();render();dialTick();
}
bool reading=false;
void dialMessages(){
    reading=!reading;hide(inbox,!reading);
    if(reading){
        put(lv_obj_get_child(inbox,0),trWatch("MESSAGES","消息中心"));
        put(lv_obj_get_child(inbox,5),trWatch("Swipe down to return","下滑返回"));
        refreshInbox();
    }
}
int dialPage(){return reading?7:page;}
void dialHome(){if(reading)dialMessages();if(newyearScreenActive())newyearExitToDial();page=0;updateDots();render();}
void dialSwipe(int x,int){
    if(lv_indev_active())lv_indev_wait_release(lv_indev_active());
    if(reading){dialMessages();return;}if(!x)return;
    canUndo=false;
    const int next[]={1,3,0,2},prev[]={2,0,3,1};
    page=x<0?next[page]:prev[page];
    if(page==3){newyearShow();return;}
    if(newyearScreenActive())newyearHide();
    updateDots();render();
    // Commit the new page in one refresh.
}
void dialSetSessions(uint8_t n,const uint8_t* states){
    active=0;for(int i=0;i<n;i++)if(states[i]==QS_RUNNING)active++;
    render();
}
void dialSetState(QState s){state=s;render();}
void dialSetCron(uint8_t n){if(n!=failed){failed=n;render();}}
void dialSetLinkGray(bool v){down=v;render();}
void dialSetLinkOfflineOnly(bool v){stale=v;render();}
void dialSetOfflineSeconds(uint32_t){}
void dialSetLink(const char* s){if(strcmp(linkName,s)){snprintf(linkName,sizeof linkName,"%s",s);render();}}
const char* dialLinkText(){return actual()==ST_OFFLINE?"OFFLINE":linkName;}
void dialSetDone(uint16_t n){if(done!=n){if(n>done && state!=ST_OFFLINE)notice(5);done=n;render();}}
void dialApplyTheme(int i){showRole(i);dialHome();}
void dialRefreshState(){render();dialTick();}
void dialShowUndo(int prev){previous=prev;undoAt=lv_tick_get();canUndo=true;render();}
bool dialUndoActive(){return canUndo&&lv_tick_get()-undoAt<2000;}
void dialUndoApply(){canUndo=false;themeSetCurrent(previous);dialApplyTheme(previous);}
void dialTick(){
    statusDuration();
    if(canUndo&&!dialUndoActive()){canUndo=false;render();}
    time_t now=time(nullptr);struct tm t;localtime_r(&now,&t);char b[48];
    static bool clockUnknown=false;
    if(clockUnknown!=(t.tm_year<120)){
        clockUnknown=t.tm_year<120;
        lv_obj_set_style_text_font(digits,clockUnknown?&lv_font_montserrat_48:&font_clock_80,0);
    }
    if(t.tm_year<120){put(digits,"--:--");time_t last=savedClock();
        if(last){struct tm old;localtime_r(&last,&old);strftime(b,sizeof b,trWatch("Saved %m/%d  %H:%M","上次记录 %m/%d  %H:%M"),&old);put(calendar,b);}
        else put(calendar,trWatch("SYNC TIME","等待校时"));return;}
    strftime(b,sizeof b,"%H:%M",&t);put(digits,b);
    strftime(b,sizeof b,trWatch("%a   /   %d %b","%m / %d"),&t);put(calendar,b);
}
