// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace host28 {
struct Ticket {
    int tick=-1,uid=-1;
    unsigned serial=0;
    bool valid(int now,int slot,int id,unsigned gen,int byId,int bySerial,bool human,bool local)const{
        if(slot<1||slot>255||now<0||id<1||id>65535||!gen||gen==~0u||
            int(gen&255u)!=slot||byId!=slot||bySerial!=slot||now<=tick)return false;
        if(human!=(slot==1)||local!=human)return false;
        return !serial||(serial==gen&&uid==id);
    }
    void release(unsigned gen){if(gen&&gen==serial)*this=Ticket{};}
};
struct Admission {
    int actual,argument,global,manager,compiled,edicts,maximum;
    bool owner,created,hasMap,island,originalTables;
    bool ok()const{
        return actual==255&&argument==255&&global==255&&manager==255&&compiled==255&&
            edicts>255&&edicts<=maximum&&maximum<=2048&&owner&&created&&hasMap&&island&&originalTables;
    }
};
}
