// SPDX-License-Identifier: GPL-3.0-only
#include "fixture.hpp"
#include "readiness.hpp"
#include <memory>
#include <thread>
#include <utility>
namespace {
using namespace SourceMod;
using namespace f6;
// The actual SM22 abstract types are used here. Unexpected calls fail the model.
#define UNUSED_METHOD(signature) signature override {std::abort();}
struct Player final:IGamePlayer {
    int index=0,uid=0;unsigned serial=0;
    edict_t* e=nullptr;
    bool bot=false,kick=false;
    edict_t* GetEdict()override{return e;}
    bool IsConnected()override{return uid!=0;}
    bool IsInGame()override{return IsConnected();}
    bool IsFakeClient()override{return bot;}
    int GetUserId()override{return uid;}
    unsigned GetSerial()override{return serial;}
    int GetIndex()const override{return index;}
    bool IsInKickQueue()override{return kick;}
    UNUSED_METHOD(const char* GetName())
    UNUSED_METHOD(const char* GetIPAddress())
    UNUSED_METHOD(const char* GetAuthString(bool))
    UNUSED_METHOD(AdminId GetAdminId())
    UNUSED_METHOD(void SetAdminId(AdminId,bool))
    UNUSED_METHOD(unsigned GetLanguageId())
    UNUSED_METHOD(IPlayerInfo* GetPlayerInfo())
    UNUSED_METHOD(bool RunAdminCacheChecks())
    UNUSED_METHOD(void NotifyPostAdminChecks())
    UNUSED_METHOD(bool IsAuthorized())
    UNUSED_METHOD(void Kick(const char*))
    UNUSED_METHOD(void MarkAsBeingKicked())
    UNUSED_METHOD(void SetLanguageId(unsigned))
    UNUSED_METHOD(bool IsSourceTV()const)
    UNUSED_METHOD(bool IsReplay()const)
    UNUSED_METHOD(unsigned GetSteamAccountID(bool))
    UNUSED_METHOD(void PrintToConsole(const char*))
    UNUSED_METHOD(void ClearAdmin())
    UNUSED_METHOD(uint64_t GetSteamId64(bool))
    UNUSED_METHOD(const char* GetSteam2Id(bool))
    UNUSED_METHOD(const char* GetSteam3Id(bool))
    UNUSED_METHOD(unsigned GetOriginalLanguageId())
};
struct Manager final:IPlayerManager {
    std::array<Player,256> p{};
    int limit=255,used=0,missing=0,serialChecks=0,reverseError=0;
    bool active=true;
    bool IsServerActivated()override{return active;}
    int GetMaxClients()override{return limit;}
    int GetNumPlayers()override{return used;}
    IGamePlayer* GetGamePlayer(int i)override{
        CHECK(i>0&&i<=limit);
        return i==missing?nullptr:&p[i];
    }
    IGamePlayer* GetGamePlayer(edict_t* e)override{
        for(auto& x:p)if(x.e==e)return &x;
        return nullptr;
    }
    int GetClientOfUserId(int uid)override{
        for(auto& x:p)if(x.uid==uid)return x.index==reverseError?0:x.index;
        return 0;
    }
    int GetClientFromSerial(unsigned n)override{
        ++serialChecks;
        auto& x=p[n&255u];return x.serial==n?x.index:0;
    }
    UNUSED_METHOD(void AddClientListener(IClientListener*))
    UNUSED_METHOD(void RemoveClientListener(IClientListener*))
    UNUSED_METHOD(unsigned GetReplyTo())
    UNUSED_METHOD(unsigned SetReplyTo(unsigned))
    UNUSED_METHOD(int FilterCommandTarget(IGamePlayer*,IGamePlayer*,int))
    UNUSED_METHOD(void RegisterCommandTargetProcessor(ICommandTargetProcessor*))
    UNUSED_METHOD(void UnregisterCommandTargetProcessor(ICommandTargetProcessor*))
    UNUSED_METHOD(void ProcessCommandTarget(cmd_target_info_t*))
    UNUSED_METHOD(void ClearAdminId(AdminId))
    UNUSED_METHOD(void RecheckAnyAdmins())
};
#undef UNUSED_METHOD
struct TestClient:HarnessEngineClient {
    float stamp=0.5f;
    float GetLastTimeStamp(){return stamp;}
};
struct Server {
    int cap=255,used=0,bots=0;
    bool active=true;
    bool IsActive(){return active;}
    bool IsDedicated(){return false;}
    int GetMaxClients(){return cap;}
    int GetNumClients(){return used;}
    int extra=0; int GetClientCount(){return used+extra;}
    int GetNumFakeClients(){return bots;}
    float interval=0.01f;float GetTickInterval(){return interval;}
};
struct Tools {
    Server s;
    bool missing=false;
    int calls=0;
    int GetInterfaceVersion(){return 2;}
    Server* GetIServer(){++calls;return missing?nullptr:&s;}
};
struct Game {float interval=0.01f;float GetTickInterval(){return interval;}};
struct UserInfo {
    int used[256]{},n=256,bad=-1,width=256,bits=8,lastRead=-1;
    char name[12]{};
    const char* GetTableName(){return "userinfo";}
    int GetTableId(){return 0;}
    int GetNumStrings(){return n;}
    int GetMaxStrings(){return width;}
    int GetEntryBits(){return bits;}
    const char* GetString(int i){sprintf_s(name,"%d",i);return name;}
    int FindStringIndex(const char* text){int i=std::atoi(text);return i==bad?-1:i;}
    const void* GetStringUserData(int i,int* length){
        CHECK(i>=0&&i<n&&i<width&&i<256);lastRead=i;
        *length=used[i];return *length?&used[i]:nullptr;
    }
};
struct Container {
    UserInfo table,spare;
    UserInfo* ptr=&table;
    UserInfo* FindTable(const char* name){return std::strcmp(name,"userinfo")?nullptr:ptr;}
    UserInfo* GetTable(int i){return i?nullptr:ptr;}
    int GetNumTables(){return 1;}
};
struct Rig {
    using Input=f6::View<HarnessEngineServer,TestClient,Tools,Game,Container>;
    SdkHarness h;
    TestClient client;
    Manager pm;
    Game game;
    Tools tools;
    Container sv,cl;
    Window w{1,1,true,true};
    Session session{GetCurrentThreadId()};
    Events events{session};
    CGlobalVars& g=h.infoMgr.globals;
    Input view{pm,tools,h.infoMgr,h.engSv,game,client,sv,cl,h.edicts.data(),1706,255,&h.clList,w};
    Rig(){
        g.framecount=15;g.interval_per_tick=0.01f;
        CHECK(session.begin(w.epoch,255));
        put(1,100,0,false);put(255,800,1023,true);
    }
    void put(int i,int uid,int serial,bool bot){
        CHECK(i>0&&i<=255&&!pm.p[i].uid);
        auto& p=pm.p[i];
        h.addPlayer(i,uid,serial,bot);
        client.infos[i]=h.engCl.infos[i];client.present[i]=true;
        p.uid=uid;p.bot=bot;p.index=i;p.serial=nextSmSerial(i,h.smCounter);p.e=&h.edicts[i];
        ++pm.used;++tools.s.used;tools.s.bots+=bot;
        sv.table.used[i-1]=cl.table.used[i-1]=144;
    }
    void remove(int i){
        CHECK(i>0&&i<=255&&pm.p[i].uid);
        --pm.used;--tools.s.used;tools.s.bots-=pm.p[i].bot;
        pm.p[i]={};client.present[i]=false;client.infos[i]={};
        h.edicts[i].SetFree();h.infoMgr.infos[i].connected=false;
        h.engSv.engineUids[i]=0;h.clList.clearEntity(i);
        sv.table.used[i-1]=cl.table.used[i-1]=0;
    }
    void step(){++g.framecount;++w.sequence;++g.tickcount;client.stamp+=0.01f;}
    void nextMap(){
        ++w.epoch;++g.serverCount;g.framecount=g.tickcount=1;w.sequence=1;client.stamp=0.01f;
        CHECK(session.begin(w.epoch,255));
    }
    Result run(){
        h.clList.resetQueryStep();
        auto result=session.observe(view,{1,2,255});
        CHECK(!h.clList.forbiddenCalls);
        return result;
    }
};
void clear(const Result& r){
    CHECK(r.outcome!=Outcome::matched&&r.roster.active==0&&!r.window.epoch);
    for(auto& id:r.person)CHECK(!id.uid&&!id.generation&&!id.slot&&id.network==-1);
}
void positive(){
    auto owned=std::make_unique<Rig>();auto& x=*owned;
    for(int n:{32,33,64,65,128,129,254})x.put(n,200+n,n,n%2!=0);
    auto a=x.run();
    CHECK(a.outcome==Outcome::matched&&a.roster.active==9&&a.roster.high==255);
    CHECK(a.person[1].uid==100&&!a.person[1].bot&&a.person[1].network==0);
    CHECK(a.person[255].uid==800&&a.person[255].bot&&a.person[255].network==1023);
    CHECK(a.person[255].smSerial==x.pm.p[255].serial&&a.person[255].generation>0);
    CHECK(a.person[255].generation==9&&a.person[32].generation==2);
    CHECK(!a.person[2].uid&&x.h.clList.handleCallCount==18&&x.pm.serialChecks==45);
    x.step();auto b=x.run();
    CHECK(b.outcome==Outcome::matched&&b.person[255].generation==a.person[255].generation);
    x.step();x.remove(255);auto empty=x.run();
    CHECK(empty.outcome==Outcome::matched&&!empty.person[255].uid&&empty.roster.high==254);
    x.step();x.put(255,900,0,false);auto transition=x.run();clear(transition);
    CHECK(transition.why==Why::replacement);
    x.step();auto next=x.run();
    CHECK(next.outcome==Outcome::matched&&next.person[255].uid==900&&!next.person[255].bot);
    CHECK(next.person[255].generation!=a.person[255].generation);
    x.step();x.remove(255);x.put(255,901,1023,true);
    auto alias=x.run();clear(alias);CHECK(alias.why==Why::alias);
    x.step();clear(x.run());
    x.nextMap();auto fresh=x.run();
    CHECK(fresh.outcome==Outcome::matched&&fresh.person[255].generation!=a.person[255].generation);
    std::puts("MODEL sparse 255, host and bots, 0/1023, empty, reuse, multi-generation alias and new epoch PASS");
}
void cycle(){
    auto owned=std::make_unique<Rig>();auto& x=*owned;
    CHECK(x.run().outcome==Outcome::matched);
    // Logical 1023 + 1024 reuses the first network serial; only model data is reduced.
    for(int k=1;k<=1024;k++){
        x.step();x.remove(255);x.put(255,2000+k,(1023+k)%1024,true);
        auto r=x.run();clear(r);
        CHECK(r.why==(k<1024?Why::replacement:Why::alias)&&r.suspect==255);
    }
    x.step();auto still=x.run();clear(still);CHECK(still.why==Why::alias);
    x.nextMap();CHECK(x.run().outcome==Outcome::matched);
    std::puts("MODEL complete 1024-generation cycle, colliding serial remains unknown until new epoch PASS");
}
void previousProbe(){
    auto owned=std::make_unique<Rig>();auto& x=*owned;
    CHECK(x.run().outcome==Outcome::matched);
    x.step();x.remove(255);x.put(255,900,25,true);clear(x.run());
    x.step();x.h.clList.stale=1023;
    auto result=x.run();clear(result);
    CHECK(result.detail==Reason::PreviousSerialStillActive);
    std::puts("MODEL prior serial still resolves: no receipt PASS");
}
void lifecycle(){
    auto owned=std::make_unique<Rig>();auto& x=*owned;
    auto old=x.run();CHECK(old.outcome==Outcome::matched);
    x.step();x.remove(255);x.put(33,800,9,true);
    auto moved=x.run();CHECK(moved.outcome==Outcome::matched&&moved.person[33].uid==800);
    CHECK(!moved.person[255].uid&&moved.person[33].generation!=old.person[255].generation);
    x.step();x.events.OnClientDisconnecting(33);x.remove(33);x.events.OnClientDisconnected(33);
    x.events.OnClientConnected(33);x.put(33,800,9,true);x.events.OnClientPutInServer(33);
    // Force even the SM serial to be identical, as after a wrap.
    x.pm.p[33].serial=moved.person[33].smSerial;
    auto reused=x.run();clear(reused);CHECK(reused.why==Why::alias);
    x.nextMap();CHECK(x.run().outcome==Outcome::matched);
    x.step();x.remove(33);x.put(33,801,10,true);
    auto changed=x.run();clear(changed);CHECK(changed.why==Why::replacement);
    x.step();auto current=x.run();CHECK(current.outcome==Outcome::matched&&current.person[33].uid==801);
    x.step();x.events.OnMaxPlayersChanged(64);clear(x.run());
    x.nextMap();CHECK(x.run().outcome==Outcome::matched);
    x.step();x.remove(33);x.put(33,900,10,true);
    auto same=x.run();clear(same);CHECK(same.why==Why::alias);
    std::puts("MODEL UID moves, reconnect with repeated serials, occupant change and capacity invalidation PASS");
}
template<class Change> void denied(Change change){
    auto r=std::make_unique<Rig>();auto& x=*r;
    CHECK(x.run().outcome==Outcome::matched);
    x.step();change(x);
    auto failure=x.run();clear(failure);
    x.step();clear(x.run()); // no previous positive receipt after a failed sample
}
void reserved(){
    auto r=std::make_unique<Rig>();auto& x=*r;
    f6::Diagnostic diag;x.view.diagnostic=&diag;
    for(int i=2;i<255;++i)x.h.edicts[i].ClearFree();
    auto a=x.run();
    CHECK(a.outcome==Outcome::matched&&a.roster.active==2&&diag.reserved==253);
    CHECK(a.person[2].uid==0&&a.person[254].uid==0&&a.person[255].uid==800);
    denied([](Rig& x){x.h.edicts[2].ClearFree();x.sv.table.used[1]=144;});
    denied([](Rig& x){x.h.edicts[2].ClearFree();x.cl.table.used[1]=144;});
    denied([](Rig& x){x.h.edicts[2].ClearFree();x.tools.s.used++;});
    denied([](Rig& x){x.h.edicts[255].SetFree();});
    std::puts("MODEL reserved edicts require no connection and no payload, counts agree PASS");
}
void failures(){
    denied([](Rig& x){x.h.edicts[255].m_NetworkSerialNumber=-1;});
    denied([](Rig& x){x.h.edicts[255].m_NetworkSerialNumber=1024;});
    denied([](Rig& x){x.h.edicts[255].m_NetworkSerialNumber=2047;});
    denied([](Rig& x){x.pm.p[255].serial=~0u;});
    denied([](Rig& x){x.pm.p[255].kick=true;});
    denied([](Rig& x){x.pm.missing=255;});
    denied([](Rig& x){x.pm.reverseError=255;});
    denied([](Rig& x){x.pm.p[255].uid=100;});
    denied([](Rig& x){x.client.infos[255].fakeplayer=false;});
    denied([](Rig& x){x.client.present[255]=false;});
    denied([](Rig& x){x.pm.active=false;});
    denied([](Rig& x){x.tools.missing=true;});
    denied([](Rig& x){x.g.maxClients=18;});
    denied([](Rig& x){x.client.maxClients=33;});
    denied([](Rig& x){x.pm.limit=254;});
    denied([](Rig& x){x.tools.s.cap=64;});
    denied([](Rig& x){x.view.activation=18;});
    denied([](Rig& x){x.cl.table.used[254]=0;});
    denied([](Rig& x){x.cl.table.used[255]=144;});
    denied([](Rig& x){x.sv.table.bad=254;});
    denied([](Rig& x){x.cl.ptr=&x.sv.table;});
    denied([](Rig& x){x.cl.ptr=nullptr;});
    denied([](Rig& x){x.h.engSv.dedicated=true;});
    denied([](Rig& x){x.client.inGame=false;});
    denied([](Rig& x){x.view.entities=nullptr;});
    denied([](Rig& x){x.h.clList.clearEntity(255);});
    denied([](Rig& x){x.h.clList.ignoreSerial=true;});
    denied([](Rig& x){x.h.clList.driftSecondIndex=true;});
    denied([](Rig& x){x.h.clList.entries[255].ptrByHandle=x.h.clList.opaqueToken(255,true);});
    denied([](Rig& x){auto& e=x.h.clList.entries[255];e.ptrByHandle=e.ptrByIndex=x.h.clList.opaqueToken(1);});
    denied([](Rig& x){x.w.simulating=false;});
    denied([](Rig& x){--x.w.sequence;});
    denied([](Rig& x){--x.g.tickcount;});
    denied([](Rig& x){--x.g.framecount;});
    denied([](Rig& x){x.client.stamp=-1.f;});
    denied([](Rig& x){++x.g.serverCount;});
    std::puts("MODEL serial domain, five limits, missing identities, malformed tables, pointer mismatch, clock and thread context denied PASS");
}
template<class Change> void during(Change change){
    denied([&](Rig& x){x.h.clList.onFirstIndexCall=[&x,change](){change(x);};});
}
void torn(){
    during([](Rig& x){++x.g.tickcount;});
    during([](Rig& x){++x.g.framecount;});
    during([](Rig& x){++x.g.serverCount;});
    during([](Rig& x){++x.w.sequence;});
    during([](Rig& x){++x.w.epoch;});
    during([](Rig& x){x.client.stamp+=1;});
    during([](Rig& x){x.w.activated=false;});
    during([](Rig& x){x.g.bMapLoadFailed=true;});
    during([](Rig& x){x.pm.p[1].serial+=256;});
    during([](Rig& x){x.events.OnClientDisconnected(255);});
    during([](Rig& x){x.cl.table.used[254]=0;});
    during([](Rig& x){x.cl.spare=x.cl.table;x.cl.ptr=&x.cl.spare;});
    during([](Rig& x){x.tools.s.bots=0;});
    during([](Rig& x){x.remove(255);});
    auto owned=std::make_unique<Rig>();auto& x=*owned;
    auto good=x.run();CHECK(good.outcome==Outcome::matched);
    const int calls=x.tools.calls;const int indices=x.h.clList.indexCallCount;
    Result blocked;
    std::thread other([&]{blocked=x.session.observe(x.view);});other.join();
    clear(blocked);CHECK(blocked.why==Why::thread&&x.tools.calls==calls&&indices==x.h.clList.indexCallCount);
    x.step();CHECK(x.run().outcome==Outcome::matched);
    std::puts("MODEL in-query changes, table replacement and off-thread preflight (zero SDK calls) denied PASS");
}
void coldstart(){
    using f12::Reason;
    using f12::Start;
    using f12::Frame;
    using f12::Action;
    using f12::Readiness;
    for(int cap:{18,32,255}){
        for(double dt:{1.0/30,1.0/100,1.0/128}){
            Start s{cap,cap,cap,255,1720,2048,0,dt,true,true,true};
            Readiness clock;
            CHECK(clock.open(s));
            Frame f{cap,cap,cap,1,31,0,0,dt,dt,true,false,false,false,false};
            for(int w=0;w<122;w++){++f.tick;CHECK(clock.check(f)==Action::wait);}
            CHECK(clock.waits()==122);
            f.local=1;f.client=cap;
            f.connected=f.inGame=f.entity=true;
            CHECK(clock.check(f)==Action::wait);
            f.host=true;
            CHECK(clock.check(f)==Action::ready);
            for(int i=1;i<=30;++i){
                ++f.tick;CHECK(clock.check(f)==(i%15?Action::skip:Action::sample));
            }
            auto mutate=[&](Frame copy,Reason r){
                auto isolated=clock;
                CHECK(isolated.check(copy)==Action::stop&&isolated.error()==r);
                CHECK(isolated.check(f)==Action::stop);
            };
            {auto bad=f;bad.counter++;mutate(bad,Reason::transition);}
            {auto bad=f;bad.host=false;mutate(bad,Reason::host);}
            {auto bad=f;bad.local=2;mutate(bad,Reason::host);}
            {auto bad=f;bad.client--;mutate(bad,Reason::client);}
            {auto bad=f;bad.manager--;mutate(bad,Reason::context);}
            {auto bad=f;bad.engine--;mutate(bad,Reason::context);}
            {auto bad=f;bad.global--;mutate(bad,Reason::context);}
            {auto bad=f;bad.tick--;mutate(bad,Reason::clock);}
            {auto bad=f;bad.step=0;mutate(bad,Reason::clock);}
            {auto bad=f;bad.serverStep=0;mutate(bad,Reason::clock);}
            {auto bad=f;bad.clean=false;mutate(bad,Reason::context);}
            clock.close();CHECK(clock.check(f)==Action::stop);
            s.counter=1;
            Readiness timeout;CHECK(timeout.open(s));f.connected=f.inGame=false;
            for(int i=1;i<int(std::ceil(60.0/dt));i++)CHECK(timeout.check(f)==Action::wait);
            CHECK(timeout.check(f)==Action::stop&&timeout.error()==Reason::timeout);
            s.compiled=cap-1;CHECK(!Readiness().open(s));
            s.compiled=255;s.listen=false;CHECK(!Readiness().open(s));
        }
    }
    for(int n:{0,17,19,31,33,64,128,254,256})
        CHECK(!Readiness().open({n,n,n,255,1900,2048,0,1./30,true,true,true}));
    std::puts("MODEL deferred join, first epoch, admission checks, clocks, timeout and live invalidation PASS");
}
void widths(){
    for(int cap:{18,32,255}){
        for(int width:{32,256}){
            auto owned=std::make_unique<Rig>();
            auto& x=*owned;
            x.remove(255);
            x.pm.limit=x.tools.s.cap=x.client.maxClients=x.g.maxClients=x.view.activation=cap;
            x.w.epoch++;
            x.g.serverCount++;
            CHECK(x.session.begin(x.w.epoch,cap));
            x.put(cap,802,93,true);
            for(auto t:{&x.sv.table,&x.cl.table}){
                t->n=t->width=width;
                t->bits=width==32?5:8;
            }
            const auto r=x.run();
            if(cap>width){clear(r);CHECK(r.why==Why::source);continue;}
            CHECK(r.outcome==Outcome::matched&&r.roster.high==cap&&r.roster.active==2);
            CHECK(r.person[cap].uid==802&&r.person[cap].bot);
            x.step(); x.cl.table.n=cap-1;clear(x.run());
        }
    }
    {auto owned=std::make_unique<Rig>();auto& x=*owned;
        x.sv.table.n=x.cl.table.n=255;
        auto result=x.run();
        CHECK(result.outcome==Outcome::matched&&result.roster.high==255&&x.cl.table.lastRead==254);
    }
    denied([](Rig& x){x.sv.table.n=255;});
    denied([](Rig& x){x.cl.table.n=257;});
    denied([](Rig& x){x.sv.table.bits=5;});
    denied([](Rig& x){x.cl.table.bits=9;});
    denied([](Rig& x){x.sv.table.width=512;});
    denied([](Rig& x){x.sv.table.used[255]=1;});
    denied([](Rig& x){x.pm.p[255].serial=~0u;});
    std::puts("MODEL actual table sizes, reserved key, live slots 18, 32, 255 and undersized tables PASS");
}
void generationRuns(){
    f12::Record r;
    for(int i=0;i<13;++i)CHECK(r.add(19,21,204,4883,1,1410+i*15));
    CHECK(r.run==13&&r.tick==1590);
    CHECK(!r.add(19,21,204,4883,1,1590));
    CHECK(r.add(19,21,204,4883,2,1605)&&r.run==1);
    CHECK(r.add(19,21,204,4883,2,1635)&&r.run==1);
    CHECK(r.add(19,22,205,5139,3,1650)&&r.run==1);
    CHECK(r.add(255,1000,0,511,4,1665)&&r.run==1);
    CHECK(!r.add(255,1000,0,~0u,4,1680));
    CHECK(!r.add(256,1000,0,512,4,1680));
    CHECK(!r.add(255,1000,1024,511,4,1680));
    std::puts("MODEL slot identity run reset on generation, tick gap and replacement PASS");
}
}
void retiringBots(){
    auto owner=std::make_unique<Rig>();auto& x=*owner;
    Diagnostic diag;
    x.view.diagnostic=&diag;
    x.put(2,102,9,true);x.put(3,103,10,true);
    auto before=x.run();CHECK(before.outcome==Outcome::matched&&before.roster.active==4);
    x.step();x.pm.p[2].kick=x.pm.p[3].kick=true;
    auto transient=x.run();clear(transient);
    CHECK(transient.why==Why::departing&&transient.suspect==2);
    CHECK(diag.step==29&&diag.index==2&&diag.a==1&&diag.b==1&&diag.c==0);
    x.step();diag={};auto outstanding=x.run();clear(outstanding);
    CHECK(outstanding.why==Why::departing);
    x.step();diag={};
    for(int i:{2,3}){x.events.OnClientDisconnecting(i);x.remove(i);}
    auto after=x.run();
    CHECK(after.outcome==Outcome::matched&&after.roster.active==2&&after.person[1].uid==100);
    CHECK(after.person[2].uid==0&&after.person[3].uid==0&&diag.step==0);
    x.step();x.put(2,201,11,true);
    auto reuse=x.run();clear(reuse);CHECK(reuse.why==Why::replacement);
    x.step();auto fresh=x.run();
    CHECK(fresh.outcome==Outcome::matched&&fresh.person[2].uid==201&&
          fresh.person[2].generation!=before.person[2].generation);
    auto reject=[](auto mutation,bool fresh=true){
        auto r=std::make_unique<Rig>();auto& y=*r;
        if(fresh){CHECK(y.run().outcome==Outcome::matched);y.step();}
        y.pm.p[255].kick=true;mutation(y);
        auto z=y.run();clear(z);CHECK(z.why!=Why::departing);
        y.step();y.pm.p[255].kick=false;
        auto lost=y.run();clear(lost);CHECK(lost.why==Why::inactive);
    };
    reject([](Rig&){},false);
    reject([](Rig& y){y.pm.p[1].kick=true;});
    reject([](Rig& y){y.pm.p[255].bot=false;});
    reject([](Rig& y){y.pm.p[255].serial+=256;});
    reject([](Rig& y){++y.pm.p[255].uid;});
    reject([](Rig& y){y.h.edicts[255].m_NetworkSerialNumber=11;});
    reject([](Rig& y){y.pm.p[255].index=2;});
    reject([](Rig& y){y.events.OnClientDisconnecting(255);});
    reject([](Rig& y){y.pm.p[255].e=&y.h.edicts[1];});
    reject([](Rig& y){y.cl.table.used[254]=0;});
    reject([](Rig& y){y.client.present[255]=false;});
    reject([](Rig& y){y.pm.limit=32;});
    reject([](Rig& y){y.h.edicts[255].SetFree();});
    reject([](Rig& y){y.remove(255);y.put(255,850,11,true);y.pm.p[255].kick=true;});
    CHECK(maySample(0,0)&&maySample(239,0)&&!maySample(240,0)&&maySample(240,1));
    CHECK(maySample(250,11)&&!maySample(251,11)&&!maySample(250,12)&&!maySample(240,12));
    CHECK(!maySample(241,0)&&!maySample(-1,0)&&!maySample(0,-1));
    std::puts("MODEL F49Q kick queue, empty callback, replacement, 14 fault cases and bounded tail PASS");
}
// SPDX-License-Identifier: GPL-3.0-only
void localClocks(){
    Rig x;
    for(int map=0;map<12;++map){
        if(map)x.nextMap();
        f12::Readiness ready;
        CHECK(ready.open({255,255,255,255,1353,2048,0,0.00999999978,true,true,true}));
        f12::Frame f{255,255,255,1,102,0,0,.01,.01,true,false,false,false,false};
        CHECK(ready.check(f)==f12::Action::wait);
        f.local=1;f.client=255;f.connected=f.inGame=f.host=f.entity=true;
        f.tick=313;CHECK(ready.check(f)==f12::Action::ready);
        for(int i=0;i<240;++i){
            f.tick+=15;
            if(i)x.step();
            x.g.tickcount=f.tick;
            f.step=x.g.interval_per_tick=(map<2||i%2)?0.00999999978f:1.f/30;
            f.serverStep=x.tools.s.interval=(map<2||i%3)?0.00999999978f:1.f/64;
            x.game.interval=map<2?0.0333333351f:1.f/90;
            x.client.stamp=f.tick*x.g.interval_per_tick;
            CHECK(ready.check(f)==f12::Action::sample);
            CHECK(x.run().outcome==Outcome::matched);
        }
        ready.close();
    }
    denied([](Rig& x){x.g.interval_per_tick=0;});
    denied([](Rig& x){x.game.interval=-1;});
    denied([](Rig& x){x.tools.s.interval=2;});
    std::puts("PASS independent readings and real host/table checks on 12 maps x 240 samples");
}
void clientTailCases(){
    auto setup=[](Rig& x){
        x.remove(255);
        x.tools.s.extra=1;
        x.g.tickcount=327;
        for(int n=0;n<7;n++){
            if(n){x.step();x.g.tickcount+=14;}
            CHECK(x.run().outcome==Outcome::matched);
        }
        x.step();x.g.tickcount+=14;
        CHECK(x.g.tickcount==432);
        x.h.edicts[2].ClearFree();
        x.cl.table.used[1]=144;
    };
    {
        auto owned=std::make_unique<Rig>();auto& x=*owned;
        setup(x);
        f6::Diagnostic diag;x.view.diagnostic=&diag;
        auto a=x.run();clear(a);
        CHECK(diag.step==21&&diag.index==2&&diag.a==0&&diag.b==0&&diag.c==144);
#if defined(REPLAY_BEFORE)
        CHECK(a.why==Why::source);
        x.step();x.cl.table.used[1]=0;clear(x.run());
        std::puts("PASS before: 7 matched, tick 432 stage 21 source, no recovery after payload clears");
#else
        CHECK(a.why==Why::clientTail&&a.suspect==2);
        x.step();x.g.tickcount+=14;x.cl.table.used[1]=0;
        auto b=x.run();CHECK(b.outcome==Outcome::matched&&b.person[1].uid==100&&!b.person[2].uid);
        CHECK(b.tick==447&&b.roster.active==1);
        x.step();x.put(2,202,54,true);
        auto c=x.run();CHECK(c.outcome==Outcome::matched&&c.person[2].uid==202);
        x.nextMap();CHECK(x.run().outcome==Outcome::matched);
#endif
    }
#ifndef REPLAY_BEFORE
    auto reject=[&](auto damage){
        auto owned=std::make_unique<Rig>();auto& x=*owned;
        setup(x);damage(x);
        auto r=x.run();clear(r);CHECK(r.why!=Why::clientTail);
        x.step();x.cl.table.used[1]=0;clear(x.run());
    };
    reject([](Rig& x){x.h.edicts[2].SetFree();});
    reject([](Rig& x){x.tools.s.extra=0;});
    reject([](Rig& x){x.pm.used++;});
    reject([](Rig& x){x.pm.p[1].uid++;});
    reject([](Rig& x){x.events.OnClientDisconnected(1);});
    reject([](Rig& x){x.sv.table.used[1]=144;});
    reject([](Rig& x){x.sv.table.used[1]=144;x.cl.table.used[1]=0;});
    reject([](Rig& x){x.cl.table.used[1]=143;});
    reject([](Rig& x){x.cl.table.used[1]=145;});
    reject([](Rig& x){x.cl.table.used[0]=0;});
    reject([](Rig& x){x.cl.table.used[255]=144;});
    reject([](Rig& x){x.cl.table.bad=1;});
    reject([](Rig& x){x.h.edicts[3].ClearFree();x.cl.table.used[2]=144;});
    reject([](Rig& x){x.tools.s.bots++;});
    reject([](Rig& x){x.pm.limit=18;});
    reject([](Rig& x){x.game.interval=0;});
    reject([](Rig& x){x.g.tickcount=417;});
    reject([](Rig& x){x.g.serverCount++;});
    reject([](Rig& x){x.put(3,333,54,true);});
    {
        auto owned=std::make_unique<Rig>();auto& x=*owned;
        setup(x);
        for(int i=0;i<11;++i){auto z=x.run();clear(z);CHECK(z.why==Why::clientTail);x.step();}
        x.cl.table.used[1]=0;
        CHECK(x.run().outcome==Outcome::matched);
        CHECK(!f6::maySample(101,12));
    }
    {
        auto owned=std::make_unique<Rig>();auto& x=*owned;
        x.remove(255);x.tools.s.extra=1;x.h.edicts[2].ClearFree();x.cl.table.used[1]=144;
        auto cold=x.run();clear(cold);CHECK(cold.why!=Why::clientTail);
    }
    std::puts("PASS after: tick 432 inconclusive, 447 full host, new slot and new map; 20 negatives; no partial results");
#endif
}

int main(){
    clientTailCases();
    localClocks();
    retiringBots();
    coldstart();widths();reserved();generationRuns();positive();cycle();previousProbe();lifecycle();failures();torn();
    std::puts("PASS joint F5 Book + SM22 + public VClientEntityList003 model; no runtime or 255 admission claim");
}
