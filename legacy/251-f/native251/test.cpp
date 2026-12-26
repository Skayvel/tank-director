// SPDX-License-Identifier: GPL-3.0-or-later
#include "limits_policy.h"
#include "serial251.h"
#include "fixture251.h"
int main() {
    for (int n=-1;n<=512;++n) {
        auto out=tr::Propose({1,18,8},n);
        bool accept=n>=33&&n<=255;
        if (tr::Matches(n,n)!=accept || tr::Matches(n,n-1)) return 7;
        if (out.maximum!=(18)||out.initial!=(8)) return 1;
        if (tr::HumanTarget(4,n,n,n,true)!=(accept?n:4)) return 2;
        if (tr::HumanTarget(4,n-1,n,n,true)!=4 || tr::HumanTarget(4,n,n,n,false)!=4) return 3;
    }
    if (tr::Propose({1,64,8},255).maximum!=64) return 4;
    if (tr::Decimal(L"255")!=255 || tr::Decimal(L"256")!=-1 || tr::Decimal(L"099")!=-1
        || tr::Decimal(L"18x")!=-1 || tr::Decimal(L"999999999999999")!=-1) return 5;
    for(unsigned i=1;i<=255;++i){
        unsigned count=0xfffffe;
        unsigned prev=0;
        for(int k=0;k<4;k++) {
            unsigned value=(TR251_NextSerial(i,count)<<8)|i;
            if(value==~0u || (value&255)!=i || prev==value)return 6;
            prev=value;
        }
    }
    puts("PASS player serial identity 1..255, rollover without invalid sentinel");
    return runStages();
}
