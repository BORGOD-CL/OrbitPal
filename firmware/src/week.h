#pragma once
#include <ctime>
#include <cstring>
#include <cstdlib>
#include <cstdint>
struct Daily { int code,lo,hi; };
struct Week {
    char city[16]{};
    int first=0;
    Daily days[7]{};
    bool decode(const char *s){
        if(!s)return false;
        size_t n=strcspn(s,",");
        if(!n||n>14||s[n]!=',')return false;
        Week next;
        memcpy(next.city,s,n);s+=n+1;
        auto num=[&](int& dest,bool last=false){
            char* end;
            long x=strtol(s,&end,10);
            if(end==s||x< -100||x>60000||*end!=(last?'\0':','))return false;
            dest=(int)x;s=end+(last?0:1);return true;
        };
        if(!num(next.first)||next.first<19000)return false;
        for(int i=0;i<7;i++){
            auto &d=next.days[i];
            if(!num(d.code)||!num(d.lo)||!num(d.hi,i==6)||d.code<0||d.code>99||d.lo>d.hi||d.hi>80)return false;
        }
        *this=next;return true;
    }
    int index(time_t now) const {
        int i=(int)((now+8*3600)/86400)-first;
        return first&&i>=0&&i<7?i:-1;
    }
};
