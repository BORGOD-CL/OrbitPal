#include "week.h"
#include "frame_parse.h"
#include "meta_store.h"
#include <cassert>
#include <cstdio>
int main(){
const char* raw=R"({"frame_id":1,"qoder":{"state":"idle"},"wx7":"Demo,20819,0,-2,4,1,1,12,2,0,9,45,1,10,71,-3,1,61,3,9,2,1,5"})";
auto f=parseFrame(raw); Week w;assert(f.valid&&w.decode(f.wx7));assert(!w.decode("Demo,20822,1,2,3"));
for(int i=-1;i<=7;i++)assert(w.index(1798732800+i*86400)==(i>=0&&i<7?i:-1));
Week rebooted;assert(rebooted.decode(f.wx7)&&rebooted.index(1798732800+604799)==6);
assert(rebooted.days[4].lo==-3);
char fallback[1][24]={"BSI"};metaSetTeam(fallback,1);metaSetTeam(nullptr,0);
assert(metaGet().team_count==10);puts("7 dates, midnight, expiry, reload, invalid update, team fallback OK");
}
