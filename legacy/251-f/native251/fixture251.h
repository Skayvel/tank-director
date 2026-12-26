// SPDX-License-Identifier: GPL-3.0-or-later
// Only the two storage objects are fakes. Reuse production policy and pre-fill.
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include "startup251.h"
#define CHECK(x) do { if(!(x)){printf("FAIL line %d\n",__LINE__);return 1;} } while(0)
struct Server {
    bool ready=true,running=false,fail=false;
    int min=18,max=18,real=18,clients=0,allocated=0,writes=0;
    bool bound(){return ready;}
    bool active(){return running;}
    int connected(){return clients;}
    int count(){return allocated;}
    int capacity(){return real;}
    int upper(){return max;}
    int minimum(){return min;}
    void setUpper(int n){writes++;max=n;}
    void set(int n){real=fail && n>18?32:n<min?min:n>max?max:n;}
};
struct Table {
    int max=256,bits=8,broken=-1;
    std::vector<std::string> keys;
    int GetNumStrings(){return int(keys.size());}
    int GetMaxStrings(){return max;}
    int GetEntryBits(){return bits;}
    const char *GetString(int i){return keys.at(i).c_str();}
    int FindStringIndex(const char *s) {
        for(int i=0;i<GetNumStrings();++i) if(keys[i]==s)return i;
        return -1;
    }
    int AddString(bool,const char *s,int,void *) {
        int j=FindStringIndex(s);
        if(j>=0)return j;
        if(GetNumStrings()==max || GetNumStrings()==broken)return -1;
        keys.emplace_back(s);
        return GetNumStrings()-1;
    }
};
enum Result {Rejected,Above32,Accepted};
Result stock(tr::Limits a){
    if(a.minimum<1 || a.initial<1 || a.maximum<a.minimum || a.maximum<a.initial)return Rejected;
    return a.maximum>32?Above32:Accepted;
}
int runStages(){
    CHECK(stock({18,255,255})==Above32 && stock({18,32,255})==Rejected);
    CHECK(stock({18,33,18})==Above32 && stock({18,32,32})==Accepted);
    CHECK(stock({0,32,1})==Rejected && stock({1,32,0})==Rejected);
    puts("MODEL c: 18/255/255 enters maximum>32 before stored bounds. default alone rejected.");
    for (int total=-1;total<=512;++total){
        Server sv;
        tr::Startup g;
        auto a=tr::Propose({18,18,18},total);
        CHECK(stock(a)==Accepted && g.observe(a) && !g.matches(sv,total));
        sv.set(total);
        CHECK(sv.real==18);
        auto error=g.allocate(sv,total);
        if (total<33 || total>255) {CHECK(error && !sv.writes && sv.real==18);continue;}
        CHECK(!error && sv.real==total && sv.writes==1 && g.matches(sv,total) && !g.matches(sv,18));
        CHECK(g.allocate(sv,total) && sv.writes==1);
        for(int i=1;i<=total;++i) {
            sv.clients=sv.allocated=i;
            CHECK(g.matches(sv,total));
        }
        sv.clients=0;
        CHECK(g.matches(sv,total));
        sv.allocated++;
        CHECK(!g.matches(sv,total));
        sv.allocated=total-1;sv.clients=total;
        CHECK(!g.matches(sv,total));
        sv.clients=0;sv.real=18;
        CHECK(!g.matches(sv,total));
    }
    puts("MODEL d: stock=18 -> native clamp=18 -> cold commit=33..255 -> lazy slots 0..total -> map agreement; 256, overflow, drift, retry denied.");
    for(int i=0;i<10;i++){
        Server sv;
        tr::Startup g;
        if(i!=0)g.observe({18,18,18});
        switch(i){
          case 1:g.observe({18,32,18});break;
          case 2:sv.ready=false;break;
          case 3:sv.running=true;break;
          case 4:sv.clients=1;break;
          case 5:sv.allocated=1;break;
          case 6:sv.max=32;break;
          case 7:sv.min=1;break;
          case 8:sv.real=17;break;
          case 9:sv.fail=true;break;
        }
        CHECK(g.allocate(sv,255) && !g.matches(sv,255));
        CHECK(i==9 ? sv.writes==2 && sv.real==18 && sv.max==18 : !sv.writes);
    }
    puts("MODEL d: wrong phase, handshake, owner, active, connected, storage, range, physical and readback fault rejected; rollback=18.");
    Table table;
    CHECK(tr::fill(&table));
    for(int i=0;i<32;i++)CHECK(table.AddString(true,std::to_string(i).c_str(),-1,nullptr)==i);
    CHECK(table.GetNumStrings()==256 && table.FindStringIndex("254")==254 && table.FindStringIndex("255")==255);
    CHECK(!tr::fill(&table));
    Table bad;
    bad.max=32;CHECK(!tr::fill(&bad));
    bad.max=256;bad.broken=254;CHECK(!tr::fill(&bad));
    Table wrong;wrong.bits=7;CHECK(!tr::fill(&wrong));
    puts("MODEL d: 256 userinfo keys read back, stock duplicate loop stable, client 255 -> key 254, invalid size, bits and failed insertion rejected.");
    return 0;
}
