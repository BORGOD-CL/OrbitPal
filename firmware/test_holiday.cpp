#include <cassert>
#include <cstdio>
#include "src/holidays.h"
int main(){
    const int month[]={31,28,31,30,31,30,31,31,30,31,30,31};
    int n=0,off=0,work=0;
    for(int m=1;m<=12;m++)for(int d=1;d<=month[m-1];d++){
        int k=m*100+d; n++;
        bool expected=(k>=101&&k<=103)||(k>=205&&k<=213)||(k>=403&&k<=405)||(k>=501&&k<=505)||k==609||k==915||(k>=1001&&k<=1007);
        auto h=nextBreak(n);
        assert(expected==bool(h&&h->first<=n));
        assert(makeupDay(n)==(k==131||k==214||k==508||k==926||k==1009));
        if(expected)off++;
        if(makeupDay(n))work++;
        if(k==104)assert(h->first-n==32);
        if(k>1007)assert(!h);
    }
    assert(n==365&&off==29&&work==5);
    puts("2027: 365 dates, 29 days off, 5 makeup days passed");
}
