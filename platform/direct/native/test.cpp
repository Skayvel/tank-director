// SPDX-License-Identifier: GPL-3.0-only
#include "readiness.hpp"
#include "versions.hpp"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#define CHECK(expr) do{if(!(expr)){std::fprintf(stderr,"failed %d\n",__LINE__);std::exit(1);}}while(0)
using namespace listen15;
#include "session.hpp"
static void session27(){
    using namespace host27;
    Inputs inputs{true,true,true,true,true,true,6,255,18,255,0};
    Session a;
    for(int k=0;k<11;++k){
        Session x;auto q=inputs;
        switch(k){
        case 0:q.matching=false;break;case 1:q.empty=false;break;
        case 2:q.serverFeatures=false;break;case 3:q.clientFeatures=false;break;
        case 4:q.localOnly=false;break;case 5:q.tableCreator=false;break;
        case 6:q.originals=5;break;case 7:q.serverLimit=18;break;
        case 8:q.minimum=1;break;case 9:q.maximum=32;break;case 10:q.clients=1;break;}
        CHECK(!x.arm(q)&&x.stopped&&!x.arm(inputs));
    }
    CHECK(a.arm(inputs));
    {auto x=a;CHECK(!x.map("random",true,255));}
    {auto x=a;CHECK(!x.map(course,false,32));}
    {auto x=a;CHECK(!x.arm(inputs));}
    {auto x=a;CHECK(!x.confirm(true));}
    {auto x=a;CHECK(!x.request(64,255));}
    {auto x=a;CHECK(x.map("c2m1_highway",false,255));CHECK(!x.map(course,true,255));}
    {auto x=a;CHECK(x.map("c2m1_highway",true,255));CHECK(x.map("c2m1_highway",false,255));}
    {auto x=a;CHECK(!x.map("../c2m1_highway",false,255));}
    CHECK(a.map(course,true,255));CHECK(a.map(course,false,255));
    {auto x=a;CHECK(!x.map(course,false,255));}
    CHECK(a.request(32,255));
    {auto x=a;CHECK(!x.request(256,255));}
    {auto x=a;CHECK(!x.confirm(false));}
    CHECK(a.confirm(true));
    for(int n=0;n<=256;++n)if(n!=Goal){
        auto x=a;CHECK(!x.activate(n,255,255,1943,2048));x=a;
        CHECK(!x.activate(255,n,255,1943,2048));x=a;
        CHECK(!x.activate(255,255,n,1943,2048));
    }
    {auto x=a;CHECK(!x.activate(255,255,255,1943,1942));}
    CHECK(a.activate(255,255,255,1943,2048));
    for(int n=0;n<12;++n){
        CHECK(!a.done());
        int tick=500+30*n; double clk=12.+n;
        CHECK(a.sample(4,tick,clk,255,255,255,true,1,true,true));
        for(int k=0;k<10;++k){
            auto x=a;
            CHECK(!x.sample(k==0?5:4,k==1?tick:tick+1,k==2?-1.:clk+1,
                k==3?18:255,k==4?32:255,k==5?256:255,k!=6,k==7?2:1,k!=8,k!=9));
            CHECK(x.stopped&&!x.done());
        }
    }
    CHECK(a.done());
    printf("PASS F48 one-map session, 768 activation and 120 live counterexamples\n");
}

#include "tickets.hpp"
static void testTickets(){
    using namespace host28;
    Admission b{255,255,255,255,255,1943,2048,true,true,true,true,true};
    CHECK(b.ok());
    for(int k=0;k<=256;++k){
        if(k==255)continue;
        auto a=b;a.actual=k;CHECK(!a.ok());a=b;a.argument=k;CHECK(!a.ok());
        a=b;a.global=k;CHECK(!a.ok());a=b;a.manager=k;CHECK(!a.ok());a=b;a.compiled=k;CHECK(!a.ok());
    }
    for(int k=1;k<=255;++k){
        Ticket t;unsigned s=unsigned(0x200+k);
        CHECK(t.valid(10,k,17,s,k,k,k==1,k==1));
        t={10,17,s};
        CHECK(t.valid(11,k,17,s,k,k,k==1,k==1));
        CHECK(!t.valid(10,k,17,s,k,k,k==1,k==1));
        CHECK(!t.valid(11,k,19,s,k,k,k==1,k==1));
        CHECK(!t.valid(11,k,17,s+256,k,k,k==1,k==1));
        CHECK(!t.valid(11,k,17,s,0,k,k==1,k==1));
        CHECK(!t.valid(11,k,17,s,k,0,k==1,k==1));
        CHECK(!t.valid(11,k,17,s,k,k,k!=1,k==1));
        t.release(s+256);CHECK(t.serial==s);
        t.release(s);CHECK(!t.serial);
        CHECK(t.valid(12,k,19,s+256,k,k,k==1,k==1));
    }
    CHECK(!Ticket{}.valid(1,255,5,~0u,255,255,false,false));
    printf("PASS SM agreement, 1280 limit mismatches, 255 slot generations\n");
}

// SPDX-License-Identifier: GPL-3.0-only
static void testMapCycles(){
    using namespace host27;
    Session s;
    Inputs inputs{true,true,true,true,true,true,6,255,18,255,0};
    CHECK(s.arm(inputs));
    for(int i=0;i<64;++i){
        const char* name=(i%4==3)?"c2m2_fairgrounds":"c2m1_highway";
        CHECK(!s.canRetire(true,true,false));
        CHECK(s.samples==0&&s.user==-1&&s.first==-1&&!s.retired&&!s.created&&!s.mapNumber);
        CHECK(s.current()&&s.request(i%2?256:32,255)&&s.confirm(true));
        {auto x=s;CHECK(!x.request(32,255));}
        CHECK(s.map(name,i%2==1,255)&&s.map(name,i%2!=1,255));
        CHECK(!s.canRetire(true,true,false));
        CHECK(s.activate(255,255,255,1352,2048));
        int samples=i%3==2?3:17;
        for(int j=0;j<samples;++j)
            CHECK(s.sample(2+i,341+30*j,3.4+.3*j,255,255,255,true,1,true,true));
        CHECK(s.done()==(samples==17));
        CHECK(!s.nextMap(true,true,255));
        for(int flags=0;flags<8;++flags)
            CHECK(s.canRetire(flags&1,flags&2,flags&4)==(flags==3));
        s.retire();
        CHECK(!s.current()&&!s.canRetire(true,true,false));
        CHECK(!s.nextMap(false,true,255));
        CHECK(!s.nextMap(true,false,255));
        CHECK(!s.nextMap(true,true,18));
        CHECK(s.nextMap(true,true,255));
        CHECK(!s.nextMap(true,true,255));
    }
    std::puts("PASS 64 Direct map lifetimes, same and different maps, short exits, live duplicate and partial end veto");
}

int main(){
    testTickets();
    session27();
    testMapCycles();
    unsigned cases=0;
    for(const auto& x:versions26::build26770943){
        versions26::FixedVersion t{x.client,1,x.length,{}};
        unsigned char buf[10]={};
        CHECK(!x.known(nullptr,0));CHECK(!x.known(buf,sizeof(buf)));
        CHECK(t.known(buf,1+x.length));CHECK(!t.known(buf,x.length));
        for(unsigned k=0;k<x.length;++k){buf[k+1]=1;CHECK(!t.known(buf,sizeof(buf)));buf[k+1]=0;}
        t.start=~0u;CHECK(!t.known(buf,sizeof(buf)));t.start=0;
        t.length=0;CHECK(!t.known(buf,sizeof(buf)));
        t.length=9;CHECK(!t.known(buf,sizeof(buf)));++cases;
    }
    for(int i=0;i<4;++i)for(int j=0;j<6;++j)for(int mask=0;mask<8;++mask){
        versions26::Readiness r{i,j,(mask&1)!=0,(mask&2)!=0,(mask&4)!=0};
        CHECK(r.accepted()==(i==2&&j==4&&mask==7));
        ++cases;
    }
    printf("PASS F48 fixed versions and combined readiness %u\n",cases);
    Cold valid{true,true,true,true,true,true,true,true,true,true,true,true,true,0,0,0,0,0};
    Rendezvous a;CHECK(!a.observe(valid));CHECK(!a.stock(18,18,18));
    Rendezvous b;CHECK(b.stock(18,18,18));CHECK(b.observe(valid));CHECK(!b.observe(valid));
    Rendezvous c;CHECK(!c.stock(18,255,255));CHECK(!c.observe(valid));
    Rendezvous d;CHECK(d.stock(18,18,18));d.invalidate();CHECK(!d.observe(valid));
    Rendezvous initial32;CHECK(!initial32.stock(18,32,32));CHECK(!initial32.observe(valid));
    Rendezvous f;for(int i=0;i<12;++i)CHECK(f.stock(18,18,18));CHECK(!f.stock(18,18,18));
    int negatives=0;
    for(auto prop:{&Cold::activeThread,&Cold::lan,&Cold::originalLimits,&Cold::mainLoaded,
        &Cold::vspLoaded,&Cold::engineStable,&Cold::paired,&Cold::distinct,&Cold::playerMgr,
        &Cold::localApis,&Cold::offline,&Cold::noMap,&Cold::commandLocal}){
        auto x=valid;x.*prop=false;Rendezvous r;CHECK(r.stock(18,18,18));CHECK(!r.observe(x));
        CHECK(!r.observe(valid));++negatives;
    }
    for(auto prop:{&Cold::svCount,&Cold::clCount,&Cold::svUser,&Cold::clUser,&Cold::global}){
        for(int n:{-1,1,18,32,255,256}){
            auto x=valid;x.*prop=n;Rendezvous r;CHECK(r.stock(18,18,18));CHECK(!r.observe(x));++negatives;
        }
    }
    using B=listen20::Bindings;using E=listen20::Entry;
    int keys[13]{};
    B ids{keys,keys+1,keys+2,keys+3,keys+4,keys+5,keys+6,keys+7,keys+8,keys+9,keys+10,keys+11};
    constexpr float dt=1.f/30;
    for(float start:{.01f,dt,1.f/64,1.f/128}){
        for(float next:{.01f,dt,1.f/128}){
            E state;
            CHECK(state.preflight(true,true,valid,ids,{18,18,18},start,1));
            CHECK(state.confirm(valid,ids,next,1));
            CHECK(state.profile.agrees(255,255,255,next,true));
            CHECK(!state.profile.agrees(255,254,255,next,true));
        }
        E fail;
        CHECK(fail.preflight(true,true,valid,ids,{18,18,18},start,1));
        CHECK(!fail.confirm(valid,ids,0,1));
    }
    E e;
    CHECK(!e.backend(nullptr,ids));
    CHECK(e.preflight(true,true,valid,ids,{18,18,18},dt,1));
    CHECK(!e.backend(nullptr,ids));
    CHECK(e.confirm(valid,ids,dt,1));
    CHECK(!e.backend(nullptr,ids));
    CHECK(!e.confirm(valid,ids,dt,1));
    for(auto key:{&B::engineImage,&B::serverImage,&B::engine,&B::game,&B::local,&B::playerManager,
        &B::serverTable,&B::clientTable,&B::clientApi,&B::entityList,&B::registry,&B::clientFactoryOwner}){
        B x=ids;x.*key=nullptr;E a,b;
        CHECK(!a.preflight(true,true,valid,x,{18,18,18},dt,1));
        CHECK(b.preflight(true,true,valid,ids,{18,18,18},dt,1));
        x.*key=keys+12;
        CHECK(!b.confirm(valid,x,dt,1));
    }
    for(int bad=0;bad<13;bad++){
        E t;B x=ids;
        if(bad==7)x.serverImage=x.engineImage;
        if(bad==8)x.serverTable=x.clientTable;
        if(bad==9)x.entityList=x.clientApi;
        if(bad==10)x.clientFactoryOwner=x.serverImage;
        auto c=valid;
        if(bad==11)c.lan=false;
        if(bad==12)c.svCount=1;
        CHECK(!t.preflight(bad!=0,bad!=1,c,x,{bad==2?17:18,bad==3?255:18,bad==4?32:18},
                    bad==5?0.f:dt,bad==6?2:1));
        CHECK(!t.confirm(valid,ids,dt,1));
    }
    E t;CHECK(t.preflight(true,true,valid,ids,{18,18,18},dt,1));t.stop();
    CHECK(!t.confirm(valid,ids,dt,1));
    std::printf("PASS %d cold negatives and 12 identity pairs; lost or changed owner refused\n",negatives);
}
