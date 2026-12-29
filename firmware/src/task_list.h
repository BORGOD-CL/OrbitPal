#pragma once
#include <cstdint>
#include <cstring>

struct TaskRow {
    unsigned id=0,seconds=0;
    char code=0;
    char alias[13]{};
};
struct TaskList {
    TaskRow items[8]{};
    unsigned count=0;
    bool present=false;
    int index(unsigned id) const {
        for(unsigned i=0;i<count;++i)if(items[i].id==id)return i;
        return -1;
    }
};

inline bool parseTasks(const char* p,TaskList& out){
    if(!p || *p!='"')return false;
    ++p;
    TaskList list{};
    auto number=[&](unsigned& n,unsigned max){
        if(*p<'0'||*p>'9')return false;
        while(*p>='0'&&*p<='9'){
            n=n*10+unsigned(*p++-'0');
            if(n>max)return false;
        }
        return *p++==',';
    };
    while(*p!='"'){
        if(list.count>=8)return false;
        auto& row=list.items[list.count];
        if(!number(row.id,99999)||!row.id||list.index(row.id)>=0)return false;
        if(!*p||!strchr("RWDFC",*p))return false;
        row.code=*p++;
        if(*p++!=','||!number(row.seconds,359999))return false;
        unsigned n=0;
        while(*p!=';'&&*p!='"'){
            char c=*p++;
            if(n>=12||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c==' '))return false;
            row.alias[n++]=c;
        }
        ++list.count;
        if(*p==';' && *++p=='"')return false;
    }
    list.present=true;
    out=list;
    return true;
}
