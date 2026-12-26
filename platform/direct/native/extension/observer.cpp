// SPDX-License-Identifier: GPL-3.0-only
#include "joint.hpp"
#include "readiness.hpp"
#include "coord255.h"
#include "smsdk_ext.h"
#include "icvar.h"
#include <shellapi.h>
#include <cstdarg>
#include <optional>
static_assert(!endpoint_links::sdk::detail::IsCompleteType<IClientNetworkable>::value);
static_assert(!endpoint_links::sdk::detail::IsCompleteType<IClientEntity>::value);
extern "C" IMAGE_DOS_HEADER __ImageBase;
#include "gamepath.hpp"
#include "admit.hpp"
#include "raw.hpp"
#include "logpath.hpp"
#include "maps.hpp"
namespace {
using namespace SourceMod;

const tr301::GameFile exe(LR"(left4dead2.exe)");
const tr301::GameFile ext(LR"(left4dead2\addons\tankrun_js\sourcemod\extensions\tr263_f12.ext.dll)");
const tr301::GameFile client(LR"(left4dead2\bin\client.dll)");
const tr305::RunLog audit(LR"(left4dead2\addons\tankrun_js\sourcemod\logs\direct-sm)");
bool location(HMODULE h,const wchar_t* expected){
    wchar_t path[MAX_PATH]{};
    auto n=GetModuleFileNameW(h,path,MAX_PATH);
    return n&&n<MAX_PATH&&!_wcsicmp(path,expected);
}
bool options(){
    int n=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&n);
    const bool ok=tr305::requested(n,argv)&&tr305::approved();
    if(argv)LocalFree(argv);
    return ok;
}
template<class T> T* query(CreateInterfaceFn factory,const char* name){
    if(!factory)return nullptr;
    int x=-1,y=-1;
    auto a=factory(name,&x),b=factory(name,&y);
    return a&&a==b&&x==IFACE_OK&&y==IFACE_OK?static_cast<T*>(a):nullptr;
}
IClientEntityList* entities(){
    // Public CreateInterface from the already resident, exact local client only.
    const auto h=GetModuleHandleW(client);
    if(!h||!location(h,client))return nullptr;
    auto factory=reinterpret_cast<CreateInterfaceFn>(GetProcAddress(h,"CreateInterface"));
    auto id=query<void>(factory,"VClient016"); // identity only
    auto list=endpoint_links::sdk::queryStableEntityList003(factory);
    return id&&list&&id!=list?list:nullptr;
}
void frame(bool);
cell_t currentCapacityNative(IPluginContext*,const cell_t*);
const sp_nativeinfo_t body263[]={
    {"TR263_CurrentCapacity",currentCapacityNative},
    {nullptr,nullptr}
};
class Observer final:public SDKExtension {
    HANDLE output=INVALID_HANDLE_VALUE;
    DWORD thread=0;
    CreateInterfaceFn ef=nullptr,gf=nullptr;
    IServerGameClients* clients=nullptr;
    IServerGameDLL* game=nullptr;
    IPlayerInfoManager* info=nullptr;
    IVEngineServer* sv=nullptr;
    IVEngineClient* local=nullptr;
    INetworkStringTableContainer *st=nullptr,*ct=nullptr;
    ISDKTools* tools=nullptr;
    ICvar* reg=nullptr;
    ISmmAPI* meta=nullptr;
    PluginId sourceId=0;
    void* sourceIdentity=nullptr;
    // Never publish a replacement owner. Observe only the same F3 owner
    // already required by the matching SourceMod core during activation.
    bool ownerPresent(bool start){
        if(!meta||!here())return false;
        int result=META_IFACE_FAILED;
        PluginId id=0;
        void* ptr=meta->MetaFactory(tr263::agreementName,&result,&id);
        if(result!=META_IFACE_OK||!ptr||id<=0)return false;
        if(start&&!sourceIdentity){sourceIdentity=ptr;sourceId=id;}
        return sourceIdentity==ptr&&sourceId==id;
    }
    edict_t* base=nullptr;
    int count=0,frames=0,samples=0,lastTick=-1;
    int attempts=0,streak=0,peak=0,longest=0,gaps=0;
    bool subscribed=false,hook=false,used=false,ended=false,down=false,complete=false;
    f12::Readiness clock;
    std::optional<f6::Session> session;
    std::optional<f6::Events> events;
    std::array<f12::Record,256> runs{};
    f5::Token mapCycle=0;
    bool failedBefore=false;
    bool renew(){
        if(!here()||!used||!ended||base||count||hook||subscribed||sourceIdentity||sourceId||
           output==INVALID_HANDLE_VALUE||!tools||!meta)return false;
        events.reset();session.reset();
        clock=f12::Readiness{};
        for(auto& r:runs)r=f12::Record{};
        frames=samples=attempts=streak=peak=longest=gaps=0;
        lastTick=published=-1;
        used=ended=down=complete=endedByPlayer=false;
        return true;
    }
    bool here()const{return thread&&GetCurrentThreadId()==thread;}
    bool log(const char* fmt,...){
        if(output==INVALID_HANDLE_VALUE)return false;
        char text[768]{},line[960]{};
        va_list args;va_start(args,fmt);int k=vsprintf_s(text,fmt,args);va_end(args);
        FILETIME time;GetSystemTimeAsFileTime(&time);
        ULARGE_INTEGER u{};u.LowPart=time.dwLowDateTime;u.HighPart=time.dwHighDateTime;
        int n=sprintf_s(line,"utc100ns=%llu pid=%lu tid=%lu %s\r\n",u.QuadPart,GetCurrentProcessId(),GetCurrentThreadId(),text);
        DWORD wrote=0;
        // An identity is a partial row. Flush once at its sample boundary;
        // missing final records cause verification to fail after a crash.
        const bool row=k>0&&!strncmp(text,"event=identity ",15);
        bool ok=k>0&&n>0&&WriteFile(output,line,n,&wrote,nullptr)&&wrote==DWORD(n)&&
            (row||FlushFileBuffers(output));
        if(!ok)down=true;
        return ok;
    }
    void close(){if(output!=INVALID_HANDLE_VALUE){CloseHandle(output);output=INVALID_HANDLE_VALUE;}}
    void stop(const char* reason){
        if(!down)log("event=stop reason=%s sim=%d samples=%d",reason,frames,samples);
        down=true;
        if(session&&here())session->interrupt();
    }
    void remove(){
        if(hook&&g_pSM){g_pSM->RemoveGameFrameHook(frame);hook=false;}
        if(subscribed&&playerhelpers){playerhelpers->RemoveClientListener(&*events);subscribed=false;}
        if(session)session->interrupt();
        base=nullptr;count=0;sourceIdentity=nullptr;sourceId=0;
    }
    bool context(){
        if(!here()||!clients||!game||!sv||!reg||sv->IsDedicatedServer()||!gamehelpers)return false;
        auto map=gamehelpers->GetCurrentMap();
        auto lan=reg->FindVar("sv_lan"),mode=reg->FindVar("mp_gamemode");
        if(!tr305::known(map)||!lan||lan->GetInt()!=1||
            !mode||!mode->GetString()||_stricmp(mode->GetString(),"tankrun"))return false;
        // Calling GetPlayerLimits would trigger the host negotiation hook.
        return true;
    }
public:
    bool SDK_OnMetamodLoad(ISmmAPI* api,char* error,size_t len,bool) override{
        if(!api||!location(nullptr,exe)||!location(reinterpret_cast<HMODULE>(&__ImageBase),ext)||!options()){
            if(error&&len)snprintf(error,len,"F12: isolated path or launch conditions");
            return false;
        }
        output=CreateFileW(audit,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(output==INVALID_HANDLE_VALUE){
            if(error&&len)snprintf(error,len,"F12: new log required");return false;
        }
        thread=GetCurrentThreadId();
        meta=api; ef=api->GetEngineFactory(false);gf=api->GetServerFactory(false);
        if(!log("event=attach version=F12d once=1")||!ef||!gf){
            stop("factory");close();return false;
        }
        return true;
    }
    bool SDK_OnLoad(char* error,size_t len,bool late) override{
        auto fail=[&](const char* reason){
            if(error&&len)snprintf(error,len,"F12: %s",reason);
            stop(reason);close();return false;
        };
        if(!here()||late||!g_pSM||!playerhelpers||!gamehelpers||playerhelpers->GetInterfaceVersion()!=22)
            return fail("SM22-or-late");
        sv=query<IVEngineServer>(ef,INTERFACEVERSION_VENGINESERVER);
        local=query<IVEngineClient>(ef,VENGINE_CLIENT_INTERFACE_VERSION);
        st=query<INetworkStringTableContainer>(ef,INTERFACENAME_NETWORKSTRINGTABLESERVER);
        ct=query<INetworkStringTableContainer>(ef,INTERFACENAME_NETWORKSTRINGTABLECLIENT);
        info=query<IPlayerInfoManager>(gf,INTERFACEVERSION_PLAYERINFOMANAGER);
        clients=query<IServerGameClients>(gf,INTERFACEVERSION_SERVERGAMECLIENTS);
        game=query<IServerGameDLL>(gf,INTERFACEVERSION_SERVERGAMEDLL);
        reg=query<ICvar>(ef,CVAR_INTERFACE_VERSION);
        if(!sv||!local||!st||!ct||st==ct||!info||!clients||!game||!reg||sv->IsDedicatedServer())
            return fail("public-interfaces");
        if(!g_pShareSys||!myself)return fail("native-system");
        g_pShareSys->AddDependency(myself,"sdktools.ext",true,true);
        g_pShareSys->AddNatives(myself,body263);
        return log("event=load smAPI=22 engine=1 local=1 tables=2");
    }
    void OnCoreMapStart(edict_t* list,int depth,int max) override{
        if(used&&!renew()){stop("map-without-end");return;}
        if(down||!here()){stop("map-or-thread");return;}
        ++mapCycle;
        if(!log("event=map-start cycle=%llu",static_cast<unsigned long long>(mapCycle)))return;
        used=true;
        if(!context()){stop("map-lan-mode");return;}
        auto g=info->GetGlobalVars();
        if(!g||!SM_GET_LATE_IFACE(SDKTOOLS,tools)||!tools||tools->GetInterfaceVersion()!=2){
            stop("globals-or-tools");return;
        }
        const f12::Start start{max,g->maxClients,playerhelpers->GetMaxClients(),SM_MAXPLAYERS,
            depth,g->maxEntities,g->serverCount,g->interval_per_tick,list&&g->pEdicts==list,
            !sv->IsDedicatedServer(),playerhelpers->IsServerActivated()};
        if(!log("event=start arg=%d global=%d manager=%d compiled=%d depth=%d maxEdicts=%d counter=%d interval=%.9g",
            max,start.globals,start.manager,start.compiled,depth,start.maxEntities,start.counter,start.interval))return;
        if(!clock.open(start)||start.activation!=255){stop("activation");return;}
        if(!ownerPresent(true)){stop("no-capacity-owner");return;}
        base=list;count=depth;
        session.emplace(thread);events.emplace(*session);
        if(!session->begin(mapCycle,max)){stop("session");return;}
        playerhelpers->AddClientListener(&*events);subscribed=true;
        g_pSM->AddGameFrameHook(frame);hook=true;
        log("event=armed map=%s mode=tankrun api=22 tools=2 observe=1 sameOwner=1",gamehelpers->GetCurrentMap());
    }
    void timing(const char* at){
        auto g=info?info->GetGlobalVars():nullptr;
        auto v=tools?tools->GetIServer():nullptr;
        if(!g||!v||!game||!here())return;
        log("event=timing stage=%s sim=%d tick=%d global=%.9g rule=%.9g server=%.9g active=%d slot=%d",
            at,frames,g->tickcount,g->interval_per_tick,game->GetTickInterval(),v->GetTickInterval(),
            int(v->IsActive()),playerhelpers->GetMaxClients());
    }
    bool timingOK(CGlobalVars* g,IServer* server){
        return !down && g->maxClients==255 && f12::validStep(g->interval_per_tick)
            && f12::validStep(game->GetTickInterval()) && f12::validStep(server->GetTickInterval());
    }
    int currentCapacity(){
        if(!here()||ended||!hook||!base||!tools||!info||!st||!ct||!local||!playerhelpers||
           !playerhelpers->IsServerActivated()||!context()||!ownerPresent(false))return 0;
        auto g=info->GetGlobalVars();
        auto server=tools->GetIServer();
        const int cap=clock.cap();
        if(!g||!server||cap!=255||server->IsDedicated()||g->pEdicts!=base||g->bMapLoadFailed||
           g->maxEntities<count||count<=cap||g->maxClients!=cap||server->GetMaxClients()!=cap||
           playerhelpers->GetMaxClients()!=cap||!timingOK(g,server))return 0;
        auto a=st->FindTable("userinfo");
        if(!a||a->GetMaxStrings()!=256||a->GetNumStrings()!=256)return 0;
        if(local->IsInGame()){
            auto b=ct->FindTable("userinfo");
            if(!local->IsConnected()||local->GetLocalPlayer()!=1||local->GetMaxClients()!=cap||
               !b||b==a||b->GetMaxStrings()!=256||b->GetNumStrings()!=256)return 0;
        }
        return cap;
    }
    int published=-1;
    int publishCapacity(){
        int current=currentCapacity();
        if(here()&&published!=current){
            published=current;
            if(info&&tools)timing("capacity");
            log("event=capacity value=%d active=%d live=%d",current,int(hook),int(local&&local->IsInGame()));
        }
        return current;
    }
    bool endedByPlayer=false;
    bool acknowledgedExit(){
        if(!here()||!meta||!sourceIdentity||sourceId<=0||!complete||gaps)return false;
        int result=META_IFACE_FAILED;
        PluginId id=0;
        void *ptr=meta->MetaFactory("TR263_Personal_End_1",&result,&id);
        return result==META_IFACE_OK&&ptr==sourceIdentity&&id==sourceId;
    }
    void observe(bool sim){
        if(down||endedByPlayer||!hook||!sim)return;
        if(!here()){stop("thread");return;}
        ++frames;
        if(frames==1||frames==100)timing("frame");
        if(!session||!tools||!info||!base||!context()||!ownerPresent(false)){stop("frame-context");return;}
        auto g=info->GetGlobalVars();
        auto server=tools->GetIServer();
        if(!g||!server||!server->IsActive()||server->IsDedicated()||g->pEdicts!=base||
            g->bMapLoadFailed||g->maxEntities<count||!playerhelpers->IsServerActivated()||
            !timingOK(g,server)){
            stop("frame-owner");return;
        }
        const int tick=g->tickcount,cap=clock.cap();
        const bool connected=local->IsConnected();
        const bool inGame=connected&&local->IsInGame();
        const int slot=inGame?local->GetLocalPlayer():0;
        const int clMax=inGame?local->GetMaxClients():0;
        const bool entity=slot==1&&clMax==cap&&g->maxClients==cap&&
            playerhelpers->GetMaxClients()==cap&&server->GetMaxClients()==cap&&!base[1].IsFree();
        auto p=entity?playerhelpers->GetGamePlayer(1):nullptr;
        const bool host=p&&p->IsConnected()&&p->IsInGame()&&!p->IsFakeClient()&&p->GetEdict()==base+1;
        const f12::Frame f{g->maxClients,playerhelpers->GetMaxClients(),server->GetMaxClients(),
            g->serverCount,tick,slot,clMax,g->interval_per_tick,server->GetTickInterval(),
            !g->bMapLoadFailed,connected,inGame,entity,host};
        // End requests can disconnect the local player one simulation
        // callback before the map actually ends. Preserve unexpected drops
        // as failures; only accept a confirmed user request for this owner.
        if(!connected && !inGame && !host && slot==0 && clMax==0 &&
           f.global==255 && f.engine==255 && f.manager==255 &&
           g->serverCount==clock.epoch() && tick>lastTick && acknowledgedExit()){
            endedByPlayer=true;
            log("event=manual-end tick=%d sameOwner=1 connected=0 samples=%d",tick,samples);
            return;
        }
        const auto action=clock.check(f);
        if(action==f12::Action::stop||action==f12::Action::ready||
            (action==f12::Action::wait&&(frames==1||frames%120==0))){
            if(!log("event=state sim=%d tick=%d epoch=%d action=%d error=%d wait=%d arg=%d global=%d engine=%d sm=%d client=%d connected=%d inGame=%d local=%d host=%d",
                    frames,tick,f.counter,int(action),int(clock.error()),clock.waits(),cap,f.global,f.engine,
                    f.manager,f.client,int(connected),int(inGame),slot,int(host)))return;
        }
        if(action==f12::Action::stop){stop("runtime");return;}
        if(action!=f12::Action::sample)return;
        // Bounded receipt collection. Never time-limit the player or the capacity service.
        if(!f6::maySample(attempts,gaps))return;
        ++attempts;
        auto a=st->FindTable("userinfo"),b=ct->FindTable("userinfo");
        if(!a||!b||a==b){stop("separate-userinfo");return;}
        if(!log("event=inspect sim=%d tick=%d arg=%d global=%d engine=%d sm=%d client=%d pool=%d used=%d svMax=%d clMax=%d svN=%d clN=%d svBits=%d clBits=%d",
            frames,tick,cap,f.global,f.engine,f.manager,f.client,server->GetClientCount(),server->GetNumClients(),
            a->GetMaxStrings(),b->GetMaxStrings(),a->GetNumStrings(),b->GetNumStrings(),
            a->GetEntryBits(),b->GetEntryBits()))return;
        f6::Window window{mapCycle,static_cast<f5::Token>(frames),true,true};
        auto api=entities();
        if(!api){stop("list003");return;}
        f6::Diagnostic diag;
        f6::View<> view{*playerhelpers,*tools,*info,*sv,*game,*local,*st,*ct,base,count,cap,api,window,&diag};
        const auto r=session->observe(view);
        if(r.outcome!=f6::Outcome::matched){
            // A joining/leaving player can make one tick inconclusive. Never
            // retain proof across it, and never turn an incomplete read green.
            runs={};streak=0;
            log("event=check stage=%d index=%d a=%d b=%d c=%d",diag.step,diag.index,diag.a,diag.b,diag.c);
            log("event=unconfirmed tick=%d why=%d detail=%d slot=%d",tick,int(r.why),int(r.detail),r.suspect);
            if(r.why!=f6::Why::replacement&&r.why!=f6::Why::alias&&r.why!=f6::Why::departing&&r.why!=f6::Why::clientTail)
                stop("lost-context");
            else if(++gaps>=12)stop("incomplete");
            return;
        }
        if(r.tick!=tick||g->tickcount!=tick||r.serverCount!=clock.epoch()||r.window!=window||
            r.person[1].uid<=0||r.person[1].bot){stop("same-frame");return;}
        int bots=0,atTop=0;
        for(int i=1;i<=cap;++i){
            const auto& id=r.person[i];
            auto& run=runs[i];
            if(id.uid<=0){run={};continue;}
            if(id.slot!=i||(i>1&&!id.bot)||!run.add(i,id.uid,id.network,id.smSerial,id.generation,tick)){
                stop("identity");return;
            }
            bots+=id.bot;
            if(i==cap)atTop=run.run;
            if(!log("event=identity tick=%d slot=%d key=%d uid=%d bot=%d sm=%u gen=%llu net=%d sequence=%d",
                tick,i,i-1,id.uid,int(id.bot),id.smSerial,id.generation,id.network,run.run))return;
        }
        if(!ownerPresent(false)||g->tickcount!=tick||g->serverCount!=clock.epoch()||r.roster.active!=bots+1||
           !f12::validStep(g->interval_per_tick)){stop("drift");return;}
        gaps=0;
        streak=lastTick>=0&&tick-lastTick==15?streak+1:1;
        lastTick=tick;
        if(streak>=12)complete=true;
        ++samples;
        if(atTop>longest)longest=atTop;
        if(r.roster.high>peak)peak=r.roster.high;
        log("event=sample tick=%d n=%d reserved=%d total=%d active=%d bots=%d high=%d streak=%d topRun=%d interval=%.9g timestamp=%.9g",
            tick,samples,diag.reserved,cap,r.roster.active,bots,r.roster.high,streak,atTop,f.step,double(local->GetLastTimeStamp()));
    }
    void OnCoreMapEnd() override{
        if(!used||ended)return;
        if(!complete||gaps)log("event=incomplete samples=%d gaps=%d",samples,gaps);
        failedBefore=failedBefore||down;
        remove();clock.close();ended=true;
        log("event=end samples=%d gaps=%d total=%d high=%d topRun=%d complete=%d listener=%d hook=%d",
             samples,gaps,clock.cap(),peak,longest,int(complete&&!gaps&&!down),int(subscribed),int(hook));
    }
    void SDK_OnPauseChange(bool paused) override{if(paused)stop("pause");}
    void NotifyInterfaceDrop(SMInterface* item)override{
        if(item&&item==tools){
            tools=nullptr;
            if(ended&&!hook&&!subscribed&&!base)log("event=dependency released=1 ended=1");
            else stop("dependency");
        }
    }
    void SDK_OnUnload()override{
        if(!ended)stop("early-unload");
        remove();
        log("event=unload end=%d failed=%d",int(ended),int(failedBefore||down||!complete||gaps!=0));close();
    }
    bool SDK_OnMetamodUnload(char*,size_t)override{meta=nullptr;close();return true;}
};
Observer observer;
cell_t currentCapacityNative(IPluginContext* plugin,const cell_t* args){
    return plugin&&args&&!args[0]?observer.publishCapacity():0;
}
void frame(bool sim){observer.observe(sim);}
}
SMEXT_LINK(&observer)
