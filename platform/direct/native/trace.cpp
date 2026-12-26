// SPDX-License-Identifier: GPL-3.0-only
// F48. Stock limits callback. Cooperative lab load. Exactly one isolated map.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#define META_NO_HL2SDK
#include "ISmmPlugin.h"
PLUGIN_GLOBALVARS();
#include "eiface.h"
#include "cdll_int.h"
#include "networkstringtabledefs.h"
#include "game/server/iplayerinfo.h"
#include "icvar.h"
#include "engine/iserverplugin.h"
#include "profile.hpp"
#include "gamepath.hpp"
#include "admit.hpp"
#include "logpath.hpp"
#include "maps.hpp"
#include "iserver.h"
#include "identity251.h"
#include "ownership.hpp"
#include "layout251.h"
#include "chain3.hpp"
#include "cooperative.hpp"
#include "session.hpp"
#include "coord255.h"
#include "tickets.hpp"
#include "versions.hpp"
#include "validation251.inc"
#include <psapi.h>
#include "readiness.hpp"
#include "tier1/convar.h"
#include "checked/joint.hpp"
#include "checked/presentation.hpp"
static_assert(!endpoint_links::sdk::detail::IsCompleteType<IClientNetworkable>::value);
static_assert(!endpoint_links::sdk::detail::IsCompleteType<IClientEntity>::value);
SH_DECL_HOOK6(IServerGameDLL,LevelInit,SH_NOATTRIB,0,bool,const char*,const char*,const char*,const char*,bool,bool);
SH_DECL_HOOK3_void(IServerGameClients,GetPlayerLimits,const,0,int&,int&,int&);
static_assert(sizeof(void*)==4);
namespace local27 {
#include "local_game.inc"
}
extern "C" IMAGE_DOS_HEADER __ImageBase;
ISmmAPI* g_SMAPI=nullptr;
ISmmPlugin* g_PLAPI=nullptr;
PluginId g_PLID{};
SourceHook::ISourceHook* g_SHPtr=nullptr;
namespace {
const tr301::GameFile path(LR"(left4dead2\addons\tankrun_js\tr263_trace\bin\tr263_trace.dll)");
const tr305::RunLog report(LR"(left4dead2\addons\tankrun_js\tr263_trace\bin\direct-native)");
bool enabled(){
    wchar_t application[MAX_PATH]{},mod[MAX_PATH]{},loader[MAX_PATH]{};
    DWORD a=GetModuleFileNameW(nullptr,application,MAX_PATH);
    DWORD b=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),mod,MAX_PATH);
    auto h=GetModuleHandleW(tr301::GameFile(LR"(left4dead2\addons\tankrun_js\metamod\bin\server.dll)"));
    if(!h||!a||a>=MAX_PATH||!b||b>=MAX_PATH||_wcsicmp(mod,path))return false;
    DWORD c=GetModuleFileNameW(h,loader,MAX_PATH);
    if(!c||c>=MAX_PATH)return false;
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool ok=tr305::approved()&&trace14::isolated(application,loader,argc,argv);
    if(argv)LocalFree(argv);
    return ok;
}
static unsigned seq=0,queries=0;
static DWORD thread=0;
bool record(const char* fmt,...){
    if(!thread)thread=GetCurrentThreadId();
    if(GetCurrentThreadId()!=thread)return false;
    char text[384]{};
    int n=snprintf(text,sizeof(text),"pid=%lu tid=%lu seq=%u ",GetCurrentProcessId(),thread,seq+1);
    if(n<=0||n>=int(sizeof(text)-4))return false;
    va_list args;va_start(args,fmt);
    int w=vsnprintf(text+n,sizeof(text)-n,fmt,args);va_end(args);
    if(w<0||n+w>=int(sizeof(text)-3))return false;
    n+=w;text[n++]='\r';text[n++]='\n';
    auto f=CreateFileW(report,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,seq?OPEN_EXISTING:CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    BY_HANDLE_FILE_INFORMATION attrs{};
    bool ok=GetFileInformationByHandle(f,&attrs)&&attrs.nNumberOfLinks==1&&
        !(attrs.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
        WriteFile(f,text,DWORD(n),&written,nullptr)&&written==unsigned(n);
    CloseHandle(f);
    if(ok)++seq;
    return ok;
}
template<class T>T* get(CreateInterfaceFn f,const char* name) {
    if(!f)return nullptr;
    int rc1=-1,rc2=-1;
    void* x=f(name,&rc1);
    void* y=f(name,&rc2);
    return x&&x==y&&rc1==IFACE_OK&&rc2==IFACE_OK?static_cast<T*>(x):nullptr;
}
template<class P> bool contract(P p,int index){
    SourceHook::MemFuncInfo m{false,-1,-1,-1};
    SourceHook::GetFuncInfo(p,m);
    return m.isVirtual&&m.thisptroffs==0&&m.vtbloffs==0&&m.vtblindex==index;
}
struct Faces {
    IVEngineServer* server=nullptr;
    IVEngineClient* client=nullptr;
    INetworkStringTableContainer* sv=nullptr;
    INetworkStringTableContainer* cl=nullptr;
    IServerGameClients* players=nullptr;
    IPlayerInfoManager* info=nullptr;
    ICvar* cvars=nullptr;
    void read(CreateInterfaceFn ef,CreateInterfaceFn gf){
        server=get<IVEngineServer>(ef,INTERFACEVERSION_VENGINESERVER);
        client=get<IVEngineClient>(ef,VENGINE_CLIENT_INTERFACE_VERSION);
        sv=get<INetworkStringTableContainer>(ef,INTERFACENAME_NETWORKSTRINGTABLESERVER);
        cl=get<INetworkStringTableContainer>(ef,INTERFACENAME_NETWORKSTRINGTABLECLIENT);
        players=get<IServerGameClients>(gf,INTERFACEVERSION_SERVERGAMECLIENTS);
        info=get<IPlayerInfoManager>(gf,INTERFACEVERSION_PLAYERINFOMANAGER);
        cvars=get<ICvar>(ef,CVAR_INTERFACE_VERSION);
    }
    bool valid()const{return server&&!server->IsDedicatedServer()&&players;}
    bool tables()const{return sv&&cl&&sv!=cl;}
    int lan()const{
        auto* v=cvars?cvars->FindVar("sv_lan"):nullptr;
        return v?v->GetInt():-1;
    }
};
static Faces early{},lateFaces{};
static CGlobalVars* globals=nullptr;
static bool mms=false,vsp=false;
static int id=0,vetoId=0;
bool ready(const char* eventName){
    const bool both=mms&&vsp;
    const auto& f=mms?early:lateFaces;
    bool tableMatch=both&&early.tables()&&early.sv==lateFaces.sv&&early.cl==lateFaces.cl;
    bool engineMatch=both&&early.server==lateFaces.server&&early.client&&early.client==lateFaces.client;
    return record("event=%s mm=%d vsp=%d global=%d sv=%d cl=%d separate=%d client=%d info=%d lan=%d pair=%d engines=%d queries=%u",
       eventName,int(mms),int(vsp),globals?globals->maxClients:-1,int(f.sv!=nullptr),int(f.cl!=nullptr),int(f.tables()),
       int(f.client!=nullptr),int(f.info!=nullptr),f.lan(),int(tableMatch),int(engineMatch),queries);
}
listen15::Rendezvous phase{};
constexpr const char* request="tr263_dual_sample";
ConCommand* checkpoint=nullptr;
bool aligned(const Faces& x,const Faces& y){
    return x.server && x.server==y.server && x.client && x.client==y.client &&
           x.players && x.players==y.players;
}
listen20::Entry entry{};
IServerGameDLL* app=nullptr;
struct Identity {
    listen20::Bindings ids{};
    listen15::Cold cold{};
    float interval=0;
    bool verified=false;
};
HMODULE exactImage(const wchar_t* path){
    auto h=GetModuleHandleW(path);
    wchar_t full[MAX_PATH]{};
    DWORD n=h?GetModuleFileNameW(h,full,MAX_PATH):0;
    return n&&n<MAX_PATH&&!_wcsicmp(full,path)?h:nullptr;
}
CreateInterfaceFn published(HMODULE module){
    if(!module)return nullptr;
    auto fn=GetProcAddress(module,"CreateInterface");
    HMODULE owner=nullptr;
    if(!fn||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
           reinterpret_cast<LPCWSTR>(fn),&owner)||owner!=module)return nullptr;
    return reinterpret_cast<CreateInterfaceFn>(fn);
}
Identity inspectSdk(bool first){
    Identity out{};
    if(!thread||thread!=GetCurrentThreadId()||!mms||!vsp||!vetoId||!app||!globals||
       !checkpoint||!early.cvars||!early.valid()||phase.failed||phase.mapStarted||!enabled())return out;
    Faces live;
    auto ef=g_SMAPI->GetEngineFactory(false),gf=g_SMAPI->GetServerFactory(false);
    live.read(ef,gf);
    const bool local=live.cvars&&live.cvars==early.cvars&&lateFaces.cvars==early.cvars&&
        live.cvars->FindCommandBase(request)==checkpoint&&live.cvars->FindCommand(request)==checkpoint&&
        checkpoint->GetFlags()==0;
    const bool matching=aligned(early,lateFaces)&&aligned(early,live)&&app==get<IServerGameDLL>(gf,INTERFACEVERSION_SERVERGAMEDLL);
    const bool pair=early.sv==lateFaces.sv&&early.cl==lateFaces.cl&&live.sv==early.sv&&live.cl==early.cl;
    const bool distinct=early.tables()&&live.tables()&&lateFaces.tables();
    const bool player=live.info&&live.info==early.info&&live.info==lateFaces.info;
    const bool offline=matching&&!live.client->IsConnected()&&!live.client->IsInGame();
    if(!local||!matching||!pair||!distinct||!player||!offline||globals->maxClients!=0)return out;
    int sc=live.sv->GetNumTables(),cc=live.cl->GetNumTables();
    if(sc||cc)return out;
    int sa=int(live.sv->FindTable("userinfo")!=nullptr),ca=int(live.cl->FindTable("userinfo")!=nullptr);
    if(sa||ca)return out;
    auto engine=exactImage(tr301::GameFile(LR"(bin\engine.dll)"));
    auto server=exactImage(tr301::GameFile(LR"(left4dead2\bin\server.dll)"));
    auto client=exactImage(tr301::GameFile(LR"(left4dead2\bin\client.dll)"));
    tr263::ClientApis apis;
    bool bound=apis.resolve(published(client));
    int before=live.lan();
    // Bring forward the same explicit +sv_lan 1 already required by the exact isolated profile.
    // Only local, disconnected, empty-table startup. Never set it to zero or override restrictions.
    if(first&&before==0&&bound&&engine&&server){
        ConVar* flag=live.cvars->FindVar("sv_lan");
        if(flag&&!flag->IsFlagSet(FCVAR_CHEAT|FCVAR_DEVELOPMENTONLY|FCVAR_PROTECTED|FCVAR_REPLICATED))
            flag->SetValue(1);
    }
    const int after=live.lan();
    out.interval=app->GetTickInterval();
    out.ids={engine,server,live.server,app,live.client,live.info,live.sv,live.cl,apis.base,apis.list,live.cvars,client};
    out.cold={true,after==1,phase.queries==1,mms,vsp,matching,pair,distinct,player,live.client!=nullptr,
        offline,!phase.mapStarted,local,sc,cc,sa,ca,globals->maxClients};
    out.verified=record("event=interfaces first=%d engine=%d server=%d client=%d base=%d list=%d lanBefore=%d lanAfter=%d pair=%d offline=%d global=%d svTables=%d clTables=%d interval=%.8f",
      int(first),int(engine!=nullptr),int(server!=nullptr),int(client!=nullptr),
      int(apis.base!=nullptr),int(apis.list!=nullptr),before,after,int(pair),int(offline),globals->maxClients,sc,cc,out.interval);
    return out;
}

TRBinding s_bound{};
#include "owner.inc"
#include "open.inc"
bool dualRead(const Identity& current){
    if(!current.verified||!enabled()||!thread||thread!=GetCurrentThreadId()||!early.client||
        phase.failed||!phase.consumed||phase.mapStarted||queries!=1||!vetoId||!vsp||!mms||
        !entry.saved.same(current.ids)||!current.cold.eligible()||s_bound.engine)return false;
    if(!id||!vetoId||id==vetoId||!g_SHPtr)return false;
    auto ef=g_SMAPI->GetEngineFactory(false),gf=g_SMAPI->GetServerFactory(false);
    TRBinding sampled{};
    Audit prior{};
    auto priorReason=InspectListen(g_SMAPI->GetBaseDir(),ef,gf,sampled,prior);
    if(!record("event=observing status=%s game=%d client=%d engine=%d players=%d factory=%d api=%d veto=1",
          priorReason?priorReason:"known",int(prior.gameOwner),int(prior.clientOwner),
          int(prior.engineOwner),int(prior.playersOwner),int(prior.gameFactory),int(prior.engineFactory)))return false;
    // Our observer has finished. Remove only our own query callback. Keep the independent map veto.
    if(priorReason&&strcmp(priorReason,"core-interface-owner-or-factory"))return false;
    if(!SH_REMOVE_HOOK_ID(id))return false;
    id=0;
    if(!vetoId||!record("event=observer-detached veto=1"))return false;
    Audit auth{};
    auto reason=InspectListen(g_SMAPI->GetBaseDir(),ef,gf,s_bound,auth);
    if(!record("event=restored-methods status=%s game=%d client=%d engine=%d players=%d factory=%d api=%d veto=1",
          reason?reason:"known",int(auth.gameOwner),int(auth.clientOwner),int(auth.engineOwner),
          int(auth.playersOwner),int(auth.gameFactory),int(auth.engineFactory)))return false;
    const bool bound=!reason&&auth.readers()&&auth.engineExport&&auth.gameExport&&
        auth.connectedOwner&&auth.inGameOwner&&auth.localEngine==early.client&&
        auth.clientContainer==early.cl&&s_bound.game==app&&s_bound.engine==current.ids.engineImage&&
        s_bound.server==current.ids.serverImage&&s_bound.tables==early.sv&&s_bound.sv==early.server&&
        s_bound.clients==early.players;
    if(!record("event=pair verified=%d status=%s readers=%d ready=%d",
        int(bound),reason?reason:"known",int(auth.readers()),int(auth.common()))||!bound)return false;
    if(!enabled()||early.lan()!=1||early.server->IsDedicatedServer()||
        early.client->IsConnected()||early.client->IsInGame()||early.sv->GetNumTables()||
        early.cl->GetNumTables()||globals->maxClients!=0||!checkpoint||
        early.cvars->FindCommand(request)!=checkpoint||checkpoint->GetFlags())return false;
    auto client=exactImage(tr301::GameFile(LR"(left4dead2\bin\client.dll)"));
    MODULEINFO in{};
    if(!client||client!=current.ids.clientFactoryOwner||
       !GetModuleInformation(GetCurrentProcess(),client,&in,sizeof(in))||in.lpBaseOfDll!=client)return false;
    versions26::Readiness r;
    r.table=tr263::prove(s_bound,auth,record);
    const auto e=static_cast<const uint8_t*>(s_bound.engine);
    const auto s=static_cast<const uint8_t*>(s_bound.server);
    const auto c=static_cast<const uint8_t*>(in.lpBaseOfDll);
    r.layout=layout::valid(e,s_bound.engineSize,reinterpret_cast<uintptr_t>(e));
    const char* mismatch=TR251_Validate(e,s_bound.engineSize,s,s_bound.serverSize,reinterpret_cast<uintptr_t>(s));
    r.native=mismatch==nullptr;
    if(!record("event=server version=%d layout=%d chain=%d",int(r.native),int(r.layout),int(r.table)))return false;
    if(!r.native){
        unsigned why=0;
        for(unsigned j=0;j<sizeof(requiredPatches)/sizeof(requiredPatches[0]);++j)
            if(!strcmp(mismatch,requiredPatches[j].desc))why=j+1;
        if(!record("event=compatibility-failed versionRule=%u",why))return false;
    }
    unsigned k=0;
    for(const auto& rule:versions26::build26770943){
        bool ok=rule.client?rule.known(c,in.SizeOfImage):rule.known(e,s_bound.engineSize);
        if(ok)++(rule.client?r.client:r.engine);
        if(!record("event=version n=%u side=%s original=%d",++k,rule.client?"client":"engine",int(ok)))return false;
    }
    const bool stillCold=enabled()&&early.lan()==1&&!early.server->IsDedicatedServer()&&
       !early.client->IsConnected()&&!early.client->IsInGame()&&!phase.mapStarted&&
       globals->maxClients==0&&!early.sv->GetNumTables()&&!early.cl->GetNumTables();
    return record("event=compatibility compatible=%d engine=%d client=%d empty=%d noMap=1 admission=0",
        int(r.accepted()),r.engine,r.client,int(stillCold))&&stillCold&&startLab(current,r,in);
}
void inspectLater(const CCommand& args){
    if(!thread || thread!=GetCurrentThreadId())return;
    if(phase.consumed||phase.failed||phase.mapStarted || !mms||!vsp||!globals||!checkpoint||
       args.ArgC()!=1||strcmp(args.Arg(0),request)||!early.cvars||!early.valid()){
        phase.invalidate();record("event=reject reason=callback");return;
    }
    auto check=inspectSdk(false);
    const bool ready=check.verified && phase.observe(check.cold);
    const bool stable=ready && entry.confirm(check.cold,check.ids,check.interval,queries);
    if(!record("event=deferred ready=%d stable=%d offers=0 nativeClaim=0",int(ready),int(stable))||
       !stable||!dualRead(check)){
        phase.invalidate();if(!closing){record("event=reject reason=dual-read");finish("dual-read");}
    }
}
bool registerCheck(){
    if(checkpoint||!early.cvars||early.cvars->FindCommandBase(request))return false;
    static ConCommand command(request,inspectLater,"TR263 F48 isolated single-map capacity trial");
    if(command.GetFlags()!=0)return false;
    early.cvars->RegisterConCommand(&command);
    if(early.cvars->FindCommandBase(request)!=&command||early.cvars->FindCommand(request)!=&command){
        if(early.cvars->FindCommandBase(request)==&command)early.cvars->UnregisterConCommand(&command);
        return false;
    }
    checkpoint=&command;
    return true;
}
void unregisterCheck(){
    if(checkpoint&&early.cvars&&early.cvars->FindCommandBase(request)==checkpoint){
        early.cvars->UnregisterConCommand(checkpoint);
        record("event=unregister removed=%d",int(early.cvars->FindCommandBase(request)==nullptr));
    }
    checkpoint=nullptr;
}

struct Early final:ISmmPlugin {
    bool Load(PluginId id,ISmmAPI* ismm,char*,size_t,bool late)override{
        if(!ismm||late||mms||!enabled())return false;
        PLUGIN_SAVEVARS();
        if(!g_SHPtr || ismm->GetSourceEngineBuild()!=SOURCE_ENGINE_LEFT4DEAD2 ||
           g_SHPtr->GetIfaceVersion()!=SH_IFACE_VERSION || g_SHPtr->GetImplVersion()<SH_IMPL_VERSION ||
           !contract(&IServerGameDLL::LevelInit,2)||
           !contract(&SH_FHCls(IServerGameDLL,LevelInit,0)::Func,0)||
           !contract(&IServerGameClients::GetPlayerLimits,0)||
           !contract(&SH_FHCls(IServerGameClients,GetPlayerLimits,0)::Func,0))return false;
        globals=ismm->GetCGlobals();
        early.read(ismm->GetEngineFactory(false),ismm->GetServerFactory(false));
        if(!globals||!early.valid()||globals->maxClients!=0)return false;
        mms=true;
        if(!ready("mm-load")){mms=false;return false;}
        auto* game=get<IServerGameDLL>(ismm->GetServerFactory(false),INTERFACEVERSION_SERVERGAMEDLL);
        if(!game){mms=false;return false;}
        app=game;
        vetoId=SH_ADD_HOOK(IServerGameDLL,LevelInit,game,SH_MEMBER(this,&Early::noMap),false);
        if(!vetoId){mms=false;return false;}
        ::id=SH_ADD_HOOK(IServerGameClients,GetPlayerLimits,early.players,SH_MEMBER(this,&Early::limits),true);
        if(!::id){SH_REMOVE_HOOK_ID(vetoId);vetoId=0;record("event=refused");mms=false;return false;}
        if(!registerCheck()){
            SH_REMOVE_HOOK_ID(::id);::id=0;SH_REMOVE_HOOK_ID(vetoId);vetoId=0;record("event=refused-command");mms=false;return false;
        }
        if(!joint.publish(*g_SMAPI,*this)){
            unregisterCheck();
            SH_REMOVE_HOOK_ID(::id);::id=0;SH_REMOVE_HOOK_ID(vetoId);vetoId=0;mms=false;
            return false;
        }
        record("event=register flags=0");
        return true;
    }
    bool noMap(const char* name,const char* entitiesText,const char* oldLevel,const char* landmark,bool load,bool background){
        const int value=limit();
        const bool ok=!load&&!background&&nextIfRetired(value)&&!closing&&enabled()&&island()&&run.map(name,false,value);
        if(ok)record("event=selection map=%s",name);
        record("event=game-map accepted=%d server=%d global=%d",int(ok),value,globals?globals->maxClients:-1);
        if(!ok){
            phase.invalidate();entry.stop();finish("forbidden-map");
            RETURN_META_VALUE(MRES_SUPERCEDE,false);
        }
        phase.mapStarted=true;
        RETURN_META_VALUE(MRES_IGNORED,true);
    }
    void limits(int& lo,int& hi,int& def){
        if(mms&&thread==GetCurrentThreadId()&&queries<12){
            ++queries;
            const bool stock=!phase.consumed && phase.stock(lo,hi,def);
            if(!record("event=query n=%u min=%d max=%d def=%d global=%d vsp=%d lan=%d",
                queries,lo,hi,def,globals->maxClients,int(vsp),early.lan()))entry.stop();
            if(stock&&queries==1){
                auto check=inspectSdk(true);
                bool synced=check.verified && entry.preflight(vetoId!=0,enabled(),check.cold,check.ids,
                     {lo,hi,def},check.interval,queries);
                // This observation never requests a playable profile. Never synthesize positive answers.
                bool claimed=entry.backend(nullptr,check.ids);
                if(!record("event=gate ready=%d owner=%d mapVeto=1 proposal=0 original=%d",int(synced),int(claimed),hi))
                    entry.stop();
            }
        }
        RETURN_META(MRES_IGNORED);
    }
    void AllPluginsLoaded()override{if(mms)ready("mm-all");}
    bool Unload(char*,size_t)override{
        deactivateEnd();
        joint.registered=false;
        bool freed=coop.detach();record("event=release table=%d",int(freed));
        if(!freed)return false;
        if(id){SH_REMOVE_HOOK_ID(id);id=0;}
        if(vetoId){SH_REMOVE_HOOK_ID(vetoId);vetoId=0;}
        entry.stop();app=nullptr;unregisterCheck();
        record("event=mm-end queries=%u vsp=%d",queries,int(vsp));mms=false;globals=nullptr;return true;
    }
    const char* GetAuthor()override{return "Tank Run";}
    const char* GetName()override{return "Tank Run Personal 255";}
    const char* GetVersion()override{return "1.0.3";}
    const char* GetLicense()override{return "GPL v3";}
    const char* GetURL()override{return "";}
    const char* GetDescription()override{return "Listen joint local build check";}
    const char* GetDate()override{return "2026-12-25";}
    const char* GetLogTag()override{return "TR263F48";}
};
struct Observer final:IServerPluginCallbacks {
    bool Load(CreateInterfaceFn ef,CreateInterfaceFn gf)override{
        if(vsp||!enabled())return false;
        lateFaces.read(ef,gf);
        if(!lateFaces.valid())return false;
        vsp=true;
        if(!ready("vsp-load")){vsp=false;return false;}
        return true;
    }
    void Unload()override{record("event=vsp-end queries=%u mm=%d",queries,int(mms));vsp=false;}
    void Pause()override{phase.invalidate();vsp=false;record("event=pause");}
    void UnPause()override{vsp=true;record("event=unpause");}
    const char* GetPluginDescription()override{return "Tank Run Direct local maps";}
    void LevelInit(const char* name)override{
        const int physical=limit();
        bool allowed=nextIfRetired(physical)&&!closing&&run.map(name,true,physical);
        record("event=level physical=%d global=%d accepted=%d",physical,globals?globals->maxClients:-1,int(allowed));
        if(!allowed)finish("unexpected-level");
    }
    void ServerActivate(edict_t* edicts,int count,int maximum)override{activated(edicts,count,maximum);}
    void GameFrame(bool sim)override{frame27(sim);}
    void LevelShutdown()override{
        bool passed=run.done();
        record("event=shutdown completed=%d slotsClaimed=0",int(passed));
        entities=nullptr;
        if(!run.started||run.retired)return;
        vspClosed=true;
        if(!closing)finish("session-ended");
        retireIfClosed();
    }
    void ClientActive(edict_t* item)override{hostActive(item);}
    void ClientDisconnect(edict_t*)override{}
    void ClientPutInServer(edict_t*,const char*) override {}
    void SetCommandClient(int) override {}
    void ClientSettingsChanged(edict_t*) override {}
    PLUGIN_RESULT ClientConnect(bool*,edict_t*,const char*,const char*,char*,int) override {return PLUGIN_CONTINUE;}
    PLUGIN_RESULT ClientCommand(edict_t*,const CCommand&) override {return PLUGIN_CONTINUE;}
    PLUGIN_RESULT NetworkIDValidated(const char*,const char*) override {return PLUGIN_CONTINUE;}
    void OnQueryCvarValueFinished(QueryCvarCookie_t,edict_t*,EQueryCvarValueStatus,const char*,const char*) override {}
};
Early mm;
Observer observer;
}
SMM_API void *PL_EXPOSURE(const char* name,int* code){
    void* result=nullptr;
    if(name&&!strcmp(name,METAMOD_PLAPI_NAME)) result=static_cast<ISmmPlugin*>(&mm);
    if(name&&!strcmp(name,INTERFACEVERSION_ISERVERPLUGINCALLBACKS)) result=static_cast<IServerPluginCallbacks*>(&observer);
    if(code)*code=result?0:1;
    return result;
}
