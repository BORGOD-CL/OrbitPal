#include "ui_newyear.h"
#include "clock_guard.h"
#include "ui_settings.h"
#include <lvgl.h>
#include <time.h>
#include <cstdio>
#include <initializer_list>
#include <cstring>
#include "ui_dial.h"
#include "ui_orbit.h"
#include "theme.h"
#include "watch_i18n.h"
LV_FONT_DECLARE(font_cjk_24)
LV_FONT_DECLARE(font_cjk_36)
#include "assets_pack.h"
#include "watch_profile.h"
LV_FONT_DECLARE(font_clock_80)
LV_FONT_DECLARE(font_cjk_16)
namespace {
void (*openIdle)()=nullptr;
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
bool reading=false;
unsigned unread=0,focusId=0,firstTask=0;
TaskList tasks;
uint32_t synced=0,toastAt=0;
char toast[96]={};
lv_obj_t *taskPanel,*taskTitle,*taskHint,*taskButton,*taskRows[3],*names[3],*times[3],*tags[3],*badge;
void render();
const char* taskName(char c){
    switch(c){
    case 'D':return trWatch("Done","完成");
    case 'W':return trWatch("Review","待确认");
    case 'F':return trWatch("Failed","失败");
    case 'C':return trWatch("Stopped","已取消");
    default:return trWatch("Running","运行中");
    }
}
unsigned taskColor(char c){
    switch(c){
    case 'D':return 0x73e6bc;
    case 'W':return 0xffd675;
    case 'F':return 0xff7965;
    case 'C':return muted;
    default:return 0x76bdff;
    }
}
void taskLabel(const TaskRow& r,char* buf,size_t cap){
    if(r.alias[0])snprintf(buf,cap,"%s",r.alias);
    else snprintf(buf,cap,trWatch("Session %02u","会话 %02u"),r.id);
}
unsigned duration(const TaskRow& r){
    return r.seconds+((r.code=='R'||r.code=='W')?(lv_tick_get()-synced)/1000:0);
}
void drawTasks(){
    bool show=page==1 && actual()!=ST_OFFLINE && tasks.count;
    hide(taskPanel,!show);
    hide(info,page==0||show);
    if(!show)return;
    if(firstTask>=tasks.count)firstTask=0;
    char b[80];
    snprintf(b,sizeof b,trWatch("TASKS    /    %u live","任务    /    活跃 %u"),active);
    put(taskTitle,b);
    unsigned visible=tasks.count-firstTask;
    for(unsigned i=0;i<3;i++){
        hide(taskRows[i],firstTask+i>=tasks.count);
        if(firstTask+i>=tasks.count)continue;
        const auto& r=tasks.items[firstTask+i];
        const bool solo=visible==1;
        auto card=taskRows[i];
        lv_obj_set_height(card,solo?182:67);
        lv_obj_align(card,LV_ALIGN_CENTER,0,solo?0:visible==2?int(i)*84-42:int(i)*74-75);
        lv_obj_set_style_text_font(times[i],solo?&lv_font_montserrat_48:&lv_font_montserrat_24,0);
        lv_obj_set_style_text_font(names[i],solo && !r.alias[0]?&font_cjk_24:&font_cjk_16,0);
        lv_obj_align(names[i],solo?LV_ALIGN_CENTER:LV_ALIGN_LEFT_MID,solo?0:18,solo?-55:-12);
        lv_obj_align(tags[i],solo?LV_ALIGN_CENTER:LV_ALIGN_LEFT_MID,solo?0:18,solo?55:12);
        lv_obj_align(times[i],solo?LV_ALIGN_CENTER:LV_ALIGN_RIGHT_MID,solo?0:-16,0);
        bool pinned=r.id==focusId;
        lv_obj_set_style_bg_color(taskRows[i],lv_color_hex(pinned?0x263446:0x101923),0);
        taskLabel(r,b,sizeof b);
        put(names[i],b);
        lv_obj_set_style_text_color(names[i],lv_color_hex(pinned?0xffd675:0xffffff),0);
        put(tags[i],taskName(r.code));
        lv_obj_set_style_text_color(tags[i],lv_color_hex(taskColor(r.code)),0);
        unsigned t=duration(r);
        snprintf(b,sizeof b,"%02u:%02u:%02u",t/3600,t/60%60,t%60);
        put(times[i],b);
    }
    if(tasks.count>3)snprintf(b,sizeof b,trWatch("More   %u / %u  >","更多   %u / %u  >"),firstTask/3+1,(tasks.count+2)/3);
    else snprintf(b,sizeof b,"%s",focusId?trWatch("Tap again to unpin","再次点击取消关注"):trWatch("Tap to pin","点击关注"));
    put(taskHint,b);
}
void taskTap(lv_event_t* e){
    unsigned i=(uintptr_t)lv_event_get_user_data(e);
    if(i==3){if(tasks.count>3)firstTask=firstTask+3<tasks.count?firstTask+3:0;}
    else if(firstTask+i<tasks.count){
        unsigned id=tasks.items[firstTask+i].id;
        focusId=focusId==id?0:id;
        toast[0]=0;
    }
    render();
}
void makeTaskPanel(lv_obj_t* root){
    taskPanel=layer(root,466);
    taskTitle=label(taskPanel,&font_cjk_24,-141,0x88caff);
    for(unsigned i=0;i<3;i++){
        auto card=taskRows[i]=layer(taskPanel,1);
        lv_obj_set_size(card,324,67);
        lv_obj_align(card,LV_ALIGN_CENTER,0,int(i)*74-75);
        lv_obj_set_style_radius(card,18,0);
        lv_obj_set_style_bg_opa(card,255,0);
        lv_obj_add_flag(card,lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_GESTURE_BUBBLE));
        lv_obj_add_event_cb(card,taskTap,LV_EVENT_SHORT_CLICKED,(void*)(uintptr_t)i);
        names[i]=label(card,&font_cjk_16,0);
        lv_obj_align(names[i],LV_ALIGN_LEFT_MID,18,-12);
        tags[i]=label(card,&font_cjk_16,0);
        lv_obj_align(tags[i],LV_ALIGN_LEFT_MID,18,12);
        times[i]=label(card,&lv_font_montserrat_24,0,0xd9e6f5);
        lv_obj_align(times[i],LV_ALIGN_RIGHT_MID,-16,0);
    }
    taskButton=layer(taskPanel,1);
    lv_obj_set_size(taskButton,235,48);
    lv_obj_align(taskButton,LV_ALIGN_CENTER,0,139);
    lv_obj_add_flag(taskButton,lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_GESTURE_BUBBLE));
    lv_obj_add_event_cb(taskButton,taskTap,LV_EVENT_SHORT_CLICKED,(void*)3);
    taskHint=label(taskButton,&font_cjk_16,0,0xffd675);
    badge=label(face,&lv_font_montserrat_16,-129,0xffd675);
    lv_obj_align(badge,LV_ALIGN_CENTER,99,-105);
    hide(badge,true);
}
void statusDuration(){
    if(page!=1 || actual()!=ST_RUNNING)return;
    unsigned elapsed=(lv_tick_get()-since)/1000;
    char message[64];
    snprintf(message,sizeof message,trWatch("In state   %02u:%02u:%02u","状态持续   %02u:%02u:%02u"),elapsed/3600,elapsed/60%60,elapsed%60);
    put(more,message);
}
lv_obj_t *inbox,*rows[4];
struct Notice { int state; char stamp[8]; char detail[56]; };
Notice recent[4]{};
int used=0;
void refreshInbox(){
    for(int i=0;i<4;i++){
        char line[96]={};
        if(i<used)snprintf(line,sizeof line,"%s    /    %s",recent[i].stamp,recent[i].detail[0]?recent[i].detail:recent[i].state==5?trWatch("Completed","已完成"):watchStatus(recent[i].state));
        else if(i==0)snprintf(line,sizeof line,"%s",trWatch("No updates yet","暂无消息"));
        lv_obj_set_style_text_font(rows[i],strlen(line)>26?&font_cjk_16:&font_cjk_24,0);
        put(rows[i],line);
    }
}
void notice(int v,const char* text=nullptr){
    for(int i=3;i>0;i--)recent[i]=recent[i-1];
    time_t now=time(nullptr); struct tm t;localtime_r(&now,&t);
    snprintf(recent[0].detail,sizeof recent[0].detail,"%s",text?text:"");
    if(!reading && unread<4)++unread;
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
    if(old!=s){if(!page && !reading && lv_screen_active()==lv_obj_get_screen(face) && settingsGet().breath)orbitMove(portrait,s==ST_AWAITING?9:5,240,false);if(!tasks.present && old!=ST_OFFLINE)notice(s);since=lv_tick_get();old=s;}
    unsigned c=watchColor(s);
    lv_obj_set_style_border_color(rim,lv_color_hex(c),0);
    lv_obj_set_style_border_width(rim,s==ST_AWAITING||s==ST_ERROR?5:2,0);
    lv_obj_set_style_border_opa(rim,offline?110:220,0);
    orbitCapsule(stateLine,c);
    hide(face,page!=0);drawTasks();
    hide(badge,!unread);
    if(unread)lv_label_set_text_fmt(badge,"+%u",unread);
    char b[72];
    snprintf(b,sizeof b,"%s  /  %s",WATCH_TITLE,watchStatus(s));put(stateLine,b);
    lv_obj_set_style_text_font(detail,&font_cjk_16,0);
    if(canUndo)lv_obj_add_flag(detail,LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_remove_flag(detail,LV_OBJ_FLAG_CLICKABLE);
    if(canUndo){
        put(detail,trWatch("Tap here to undo","单击撤销"));
    }
    else if(offline)put(detail,trWatch("Waiting for Mac","等待连接"));
    else if(toast[0] && lv_tick_get()-toastAt<5000)put(detail,toast);
    else if(focusId && tasks.index(focusId)>=0){
        const auto& row=tasks.items[tasks.index(focusId)];
        char name[28];taskLabel(row,name,sizeof name);
        unsigned elapsed=duration(row);
        snprintf(b,sizeof b,"%s   /   %s    %02u:%02u",name,taskName(row.code),elapsed/60,elapsed%60);
        put(detail,b);
    }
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
    else snprintf(s,sizeof s,"%s%d%%",charging?"USB +":plugged?"USB ":"",pct);
    put(cell,s);
    lv_obj_set_style_text_color(cell,lv_color_hex(pct<0?muted:charging?0x73e6bc:pct<=10?0xff6058:pct<=20?0xffcd68:muted),0);
}
void dialBindIdle(void (*fn)()){openIdle=fn;}
const void* dialPortrait(){return lv_image_get_src(portrait);}
void dialInit(){
    auto root=lv_screen_active();
    lv_obj_remove_flag(root,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(root,lv_color_hex(0),0);
    rim=layer(root,440);lv_obj_set_style_radius(rim,LV_RADIUS_CIRCLE,0);
    face=layer(root,466);lv_obj_add_event_cb(face,orbitTicks,LV_EVENT_DRAW_MAIN,nullptr);info=layer(root,466);
    cell=label(face,&lv_font_montserrat_16,-184,muted);
    portrait=lv_image_create(face);lv_obj_align(portrait,LV_ALIGN_CENTER,0,-105);
    lv_image_set_scale(portrait,198);
    lv_obj_add_flag(portrait,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_flag(portrait,LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_remove_flag(portrait,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(portrait,[](lv_event_t*){
        if(openIdle && !dialPage()){canUndo=false;render();openIdle();}
    },LV_EVENT_SHORT_CLICKED,nullptr);
    digits=label(face,&font_clock_80,5);
    calendar=label(face,&lv_font_montserrat_16,61,muted);
    lv_obj_set_ext_click_area(digits,8);
    lv_obj_add_event_cb(digits,[](lv_event_t*){
        if(time(nullptr)<1704067200 && !dialPage())settingsEditClock();
    },LV_EVENT_SHORT_CLICKED,nullptr);
    stateLine=label(face,&lv_font_montserrat_24,109);
    detail=label(face,&lv_font_montserrat_16,151,muted);
    lv_obj_set_ext_click_area(detail,10);
    lv_obj_add_event_cb(detail,[](lv_event_t*){
        if(!dialPage() && dialUndoActive())dialUndoApply();
    },LV_EVENT_SHORT_CLICKED,nullptr);
    for(int i=0;i<4;i++){
        dots[i]=layer(root,6);lv_obj_align(dots[i],LV_ALIGN_CENTER,(i-1)*24-12,178);
        lv_obj_set_style_radius(dots[i],4,0);lv_obj_set_style_bg_opa(dots[i],255,0);
    }
    heading=label(info,&lv_font_montserrat_16,-120,muted);
    value=label(info,&lv_font_montserrat_48,-35);
    caption=label(info,&lv_font_montserrat_24,35);
    more=label(info,&lv_font_montserrat_16,114,muted);
    makeTaskPanel(root);
    inbox=layer(root,466);
    lv_obj_set_style_bg_opa(inbox,LV_OPA_COVER,0);lv_obj_set_style_bg_color(inbox,lv_color_hex(0x060b12),0);
    label(inbox,&font_cjk_24,-142,0xffcd68);
    for(int i=0;i<4;i++)rows[i]=label(inbox,&font_cjk_24,-78+50*i,i?muted:0x73e6bc);
    label(inbox,&font_cjk_16,142,muted);
    hide(inbox,true);
    showRole(themeCurrent());updateDots();render();dialTick();
}
void dialTasks(const TaskList& list,bool reset,bool completed){
    if(!list.present && !tasks.present)return;
    if(reset || !list.present){focusId=firstTask=0;toast[0]=0;}
    bool notifiedDone=false;
    if(!reset && tasks.present && list.present){
        for(int i=int(list.count)-1;i>=0;i--){
            const auto& r=list.items[i];
            int old=tasks.index(r.id);
            bool quick=completed && r.code=='D' && (old<0 || (tasks.items[old].code=='D' && tasks.items[old].seconds!=r.seconds));
            if(!quick && ((old<0 && r.code!='R' && r.code!='W') || (old>=0 && tasks.items[old].code==r.code)))continue;
            char name[28],event[56];snprintf(name,sizeof name,trWatch("Session %02u","会话 %02u"),r.id);
            snprintf(event,sizeof event,"%s  %s",name,taskName(r.code));
            notice(0,event);
            if(r.code=='D')notifiedDone=true;
            if(r.code=='D' || r.code=='F' || r.code=='W'){
                snprintf(toast,sizeof toast,"%s",event);toastAt=lv_tick_get();
            }
        }
    }
    if(!reset && list.present && completed && !notifiedDone){
        notice(5);
        snprintf(toast,sizeof toast,"%s",trWatch("Task completed","任务已完成"));toastAt=lv_tick_get();
    }
    tasks=list;synced=lv_tick_get();
    if(tasks.index(focusId)<0)focusId=0;
    render();
}
void dialMessages(){
    reading=!reading;hide(inbox,!reading);
    if(reading){
        unread=0;hide(badge,true);
        put(lv_obj_get_child(inbox,0),trWatch("MESSAGES","消息中心"));
        put(lv_obj_get_child(inbox,5),trWatch("Swipe down to return","下滑返回"));
        refreshInbox();
    }
}
unsigned dialPinned(){return focusId;}
unsigned dialUnread(){return unread;}
int dialPage(){return reading?7:page;}
void dialHome(){if(reading)dialMessages();if(newyearScreenActive())newyearExitToDial();page=0;updateDots();render();}
void dialSwipe(int x,int){
    if(lv_indev_active())lv_indev_wait_release(lv_indev_active());
    if(reading){dialMessages();return;}if(!x)return;
    orbitMove(portrait,0,0,false);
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
void dialSetDone(uint16_t n){if(done!=n){if(n>done && state!=ST_OFFLINE && !tasks.present)notice(5);done=n;render();}}
void dialApplyTheme(int i){showRole(i);dialHome();}
void dialRefreshState(){render();dialTick();}
void dialShowUndo(int prev){previous=prev;undoAt=lv_tick_get();canUndo=true;render();}
bool dialUndoActive(){return canUndo&&lv_tick_get()-undoAt<2000;}
void dialUndoApply(){canUndo=false;themeSetCurrent(previous);dialApplyTheme(previous);}
void dialTick(){
    if(toast[0] && lv_tick_get()-toastAt>=5000){toast[0]=0;render();}
    if(page==1 && tasks.count)drawTasks();
    else if(page==0 && focusId)render();
    else statusDuration();
    if(canUndo&&!dialUndoActive()){canUndo=false;render();}
    time_t now=time(nullptr);struct tm t;localtime_r(&now,&t);char b[48];
    static bool clockUnknown=false;
    if(clockUnknown!=(now<1704067200)){
        clockUnknown=now<1704067200;
        lv_obj_set_style_text_color(digits,lv_color_hex(clockUnknown?0xffcf70:0xffffff),0);
        if(clockUnknown)lv_obj_add_flag(digits,LV_OBJ_FLAG_CLICKABLE);
        else lv_obj_remove_flag(digits,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_text_font(digits,clockUnknown?&font_cjk_24:&font_clock_80,0);
    }
    if(clockUnknown){
        put(digits,trWatch("Tap to set time","点按设置时间"));
        time_t last=savedClock();
        if(last){struct tm old;localtime_r(&last,&old);strftime(b,sizeof b,trWatch("Saved %m/%d  %H:%M","上次记录 %m/%d  %H:%M"),&old);put(calendar,b);}
        else put(calendar,trWatch("SYNC TIME","等待校时"));return;}
    strftime(b,sizeof b,"%H:%M",&t);put(digits,b);
    strftime(b,sizeof b,trWatch("%a   /   %d %b","%m / %d"),&t);put(calendar,b);
}
