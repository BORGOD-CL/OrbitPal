#include <initializer_list>
#include "src/frame_parse.h"
#include "src/watch_profile.h"
#include <cassert>
#include <cstring>
#include <cstdio>
int main(){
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
    puts(WATCH_TITLE " OK");
}
