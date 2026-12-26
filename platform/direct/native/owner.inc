// SPDX-License-Identifier: GPL-3.0-only
// Included inside the private Metamod implementation, after the host identity checks.
#include "cold_port.inc"
host27::Session run;
tr::Startup startup;
bool closing=false;
bool endingByLauncher=false;
bool finish(const char* reason){
    const bool ok=run.done();
    if(!closing){
        closing=true;
        const bool expectedExit=(endingByLauncher && !strcmp(reason,"launcher-exit")) ||
                                (!endingByLauncher && !strcmp(reason,"session-ended"));
        record("event=finish reason=%s verified=%d observations=%d",reason,int(ok && expectedExit),run.samples);
        if(early.server&&thread==GetCurrentThreadId()){
            if(endingByLauncher)early.server->ServerCommand("disconnect\nquit\n");
            else if(strcmp(reason,"session-ended"))early.server->ServerCommand("disconnect\necho [TankRun255] Local session stopped - restart the game\n");
        }
    }
    if(!ok&&strcmp(reason,"session-ended"))run.stop();
    return false;
}
bool island(){
    return mms&&vsp&&globals&&thread&&thread==GetCurrentThreadId()&&early.client&&
        early.server&&!early.server->IsDedicatedServer()&&early.lan()==1&&
        early.cvars&&early.sv&&early.cl&&early.sv!=early.cl;
}
int limit(){
    if(!s_bound.engine||!startup.committed||!island())return -1;
    ColdServer s;
    return s.bound()?s.capacity():-1;
}
bool table256(INetworkStringTable* table,bool validateKeys){
    if(!table||table->GetMaxStrings()!=256||table->GetNumStrings()!=256||table->GetEntryBits()!=8)return false;
    if(validateKeys){
        for(int i=0;i<256;++i){
            const char* data=table->GetString(i);
            char key[8];sprintf_s(key,"%d",i);
            if(!data||strcmp(data,key)||table->FindStringIndex(key)!=i)return false;
        }
    }
    return true;
}
bool vspClosed=false;
unsigned mapCycle=1;
void retireIfClosed();
bool nextIfRetired(int);
struct Coexist final:tr263::TableOwner {
    tr263::Creation connection;
    INetworkStringTable* table=nullptr;
    bool attached=false;
    bool install(){
        if(attached||!island()||!enabled()||phase.mapStarted||early.sv->GetNumTables()||early.cl->GetNumTables())
            return false;
        attached=connection.install(early.sv,early.cl,*this);
        return attached;
    }
    bool beforeUserInfo(int expected)override{
        int actual=limit();
        bool ok=attached&&nextIfRetired(actual)&&run.request(expected,actual);
        record("event=request expected=%d physical=%d global=%d accepted=%d",expected,actual,globals?globals->maxClients:-1,int(ok));
        return ok;
    }
    bool created(INetworkStringTable* fresh)override{
        bool ok=fresh&&!table&&island()&&tr::fill(fresh)&&table256(fresh,true);
        if(!run.confirm(ok))return false;
        table=fresh;
        return record("event=created reserved=%d keys=%d bits=%d",fresh->GetMaxStrings(),fresh->GetNumStrings(),fresh->GetEntryBits());
    }
    void error(const char* why)override{
        record("event=table-rejected reason=%s",why);
        run.stop();
        finish("table");
    }
    bool detach(){
        table=nullptr;
        if(!attached)return true;
        if(!connection.detach())return false;
        attached=false;
        return true;
    }
} coop;
#include "agreement.inc"
edict_t* entities=nullptr;
unsigned frames=0;
unsigned firstFrame=0;
int observedHost=-1;
void activated(edict_t* list,int count,int maximum){
    const int value=limit();
    const int shared=globals?globals->maxClients:-1;
    const int maxEntities=globals?globals->maxEntities:-1;
    const bool info=island()&&coop.table&&coop.table==early.sv->FindTable("userinfo")&&table256(coop.table,true);
    if(joint.activated&&!joint.matches(list,maximum,count)){finish("sm-conflict");return;}
    const bool ok=!closing&&list&&info&&run.activate(value,shared,maximum,count,maxEntities);
    record("event=activation actual=%d global=%d argument=%d count=%d maxEntities=%d sameTable=%d valid=%d",
         value,shared,maximum,count,maxEntities,int(info),int(ok));
    if(!ok){finish("activation");return;}
    entities=list;
}
void hostActive(edict_t* item){
    if(closing||!island()||!item||!entities||!run.started)return;
    if(item==entities+1){
        auto host=early.info->GetPlayerInfo(item);
        int who=early.server->GetPlayerUserId(item);
        bool ok=host&&host->IsConnected()&&!host->IsFakeClient()&&who>0&&host->GetUserID()==who;
        if(ok)observedHost=who;
        record("event=active slot=1 real=%d uid=%d",int(ok),who);
    }
}
// An explicit "end room" from this user's launcher is the only external control.
// The optional event carries no payload. All game calls stay on the engine thread.
static HANDLE requestEnd=nullptr;
static void deactivateEnd(){
    if(requestEnd){CloseHandle(requestEnd);requestEnd=nullptr;}
}
static void enableEnd(){
    if(requestEnd)return;
    wchar_t name[96]={};
    if(swprintf_s(name,L"Local\\TankRun.Personal255.F48.End.%lu",static_cast<unsigned long>(GetCurrentProcessId()))<=0)return;
    SetLastError(0);
    HANDLE h=CreateEventW(nullptr,FALSE,FALSE,name);
    if(h&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(h);h=nullptr;}
    requestEnd=h;
    record("event=control available=%d",requestEnd?1:0);
}

// End callbacks can arrive in either order. Never touch the table
// object or an edict after shutdown. Do not repeat the cold 255 setup.
void retireIfClosed(){
    if(!run.canRetire(vspClosed,joint.activated&&joint.ended,endingByLauncher))return;
    if(thread!=GetCurrentThreadId()||!closing||!coop.attached||!coop.connection.releaseEndedMap()){
        record("event=retire-failed cycle=%u",mapCycle);return;
    }
    deactivateEnd();
    coop.table=nullptr;
    entities=nullptr;
    observedHost=-1;
    frames=firstFrame=0;
    joint.clearMap();
    run.retire();
    record("event=retired cycle=%u table=0 edicts=0",mapCycle);
}
bool nextIfRetired(int physical){
    if(!run.retired)return true;
    if(!run.nextMap(thread==GetCurrentThreadId()&&enabled()&&island()&&startup.committed&&
                    !entities&&!coop.table&&!endingByLauncher&&vspClosed&&closing,
                    joint.registered&&!joint.activated&&coop.attached&&!coop.connection.hit(),physical))
        return false;
    ++mapCycle;
    closing=vspClosed=false;
    return record("event=next-map cycle=%u physical=%d",mapCycle,physical);
}
void frame27(bool sim){
    if(requestEnd && !closing && run.done() && thread==GetCurrentThreadId() &&
       WaitForSingleObject(requestEnd,0)==WAIT_OBJECT_0){
        endingByLauncher=true;
        finish("launcher-exit");
        return;
    }
    if(!run.started||closing||!run.current()||!sim)return;
    if(!island()||!entities){finish("interface");return;}
    const unsigned f=++frames;
    if(!run.samples&&f>2700){finish("no-stable-host");return;}
    if(f!=1&&f%30!=0)return;
    if(run.done()&&f%900!=0)return;
    auto cl=early.client;
    auto sv=early.server;
    const bool connected=cl->IsConnected();
    const bool live=cl->IsInGame();
    const int physical=limit();
    const int shared=globals->maxClients;
    const int reported=cl->GetMaxClients();
    const int local=connected&&live?cl->GetLocalPlayer():-1;
    const int tick=globals->tickcount;
    auto st=early.sv->FindTable("userinfo");
    auto ct=early.cl->FindTable("userinfo");
    const bool both=st&&st==coop.table&&ct&&ct!=st&&table256(st,!run.samples)&&table256(ct,!run.samples);
    record("event=frame n=%u tick=%d server=%d global=%d client=%d connected=%d live=%d local=%d tables=%d",
         f,tick,physical,shared,reported,int(connected),int(live),local,int(both));
    if(!connected||!live||local!=1||!both||observedHost<=0){
        if(run.samples||physical!=255||shared!=255)finish("session-changed");
        return;
    }
    if(physical!=255||shared!=255||reported!=255){finish("client-limit");return;}
    auto item=entities+1;
    auto host=early.info->GetPlayerInfo(item);
    player_info_t same{};
    int uid=sv->GetPlayerUserId(item);
    int sl=-1,clen=-1;
    bool identity=host&&host->IsConnected()&&!host->IsFakeClient()&&uid>0&&host->GetUserID()==uid&&
        uid==observedHost&&cl->GetPlayerForUserID(uid)==1&&cl->GetPlayerInfo(1,&same)&&
        !same.fakeplayer&&same.userID==uid&&st->GetStringUserData(0,&sl)&&ct->GetStringUserData(0,&clen)&&
        sl==sizeof(player_info_t)&&clen==sl&&host->GetUserID()==uid&&sv->GetPlayerUserId(item)==uid;
    const double clock=cl->GetLastTimeStamp();
    auto mode=early.cvars->FindVar("mp_gamemode");
    bool activatedMode=mode&&mode->GetString()&&!strcmp(mode->GetString(),"tankrun");
    bool ok=run.sample(uid,tick,clock,reported,physical,shared,true,local,both,identity&&activatedMode);
    record("event=host samples=%d uid=%d key=0 svBytes=%d clBytes=%d same=%d mode=%d time=%.6f step=%.8f accepted=%d",
        run.samples,uid,sl,clen,int(identity),int(activatedMode),clock,globals->interval_per_tick,int(ok));
    if(!ok){finish("host-correlation");return;}
    if(run.samples==12){
        if(!joint.matches(entities,shared,joint.depth)||joint.hostTicks<10){
            run.stop();finish("sm-incomplete");return;
        }
        enableEnd();
        record("event=playing total=%d uid=%d tick=%d interval=%.9g host=%d",shared,uid,tick,globals->interval_per_tick,local);
    }
}
