#include <initializer_list>
#include "src/frame_parse.h"
#include "src/watch_profile.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include "src/voice_guard.h"
int main(){
    assert(!nativeLinkLost(false,false,true,3499,3499));
    assert(nativeLinkLost(false,false,true,3500,3500));
    assert(!nativeLinkLost(false,true,true,3500,3500));
    assert(!nativeLinkLost(true,true,true,16000,7999));
    assert(nativeLinkLost(true,true,true,16000,8000));
    assert(nativeLinkLost(true,true,false,500,500));
    for(const char *key: {"codex","qoder"}){
        for(int i=0;i<4;i++){
            const char *states[]={"idle","running","awaiting","error"};
            char frame[300];
            snprintf(frame,sizeof frame,R"({"frame_id":723,"%s":{"state":"%s","active_sessions":[{"state":"running"}],"today_done":7}})",key,states[i]);
            auto f=parseFrame(frame);
            assert(f.valid==!strcmp(WATCH_KEY,key));
            if(f.valid)assert(f.state==i&&f.frame_id==723&&f.today_done==7&&f.session_count==1);
        }
    }
    TaskList list;
    assert(parseTasks(R"("1,R,50,API;2,W,150,;3,C,359999,Demo_12")",list));
    assert(list.count==3 && list.items[1].seconds==150 && list.index(2)==1);
    for(auto bad: {R"("1,R,50,A;1,R,30,B")",R"("0,D,1,")",R"("1,X,2,")",
                   R"("2,R,360000,A")",R"("1,R,5,1234567890123")",R"("1,R,5,A;")",R"("1,R,5,A)"}){
        assert(!parseTasks(bad,list));
        assert(list.count==3);
    }
#ifdef WATCH_CODEX
    auto c=parseFrame(R"({"tasks":"2,R,7,Test","codex":{"state":"running"}})");
    assert(c.valid && c.tasks.present && c.tasks.items[0].id==2);
#endif
    puts(WATCH_TITLE " OK");
}
