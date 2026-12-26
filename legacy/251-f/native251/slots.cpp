// SPDX-License-Identifier: GPL-3.0-or-later
// L4D2 Win32 dedicated lab. MM:S 1.12, SourceHook. Use without L4DToolZ.
// Operates on the public game-DLL negotiation, not on allocated player slots.
#define META_NO_HL2SDK
#ifdef TR_CLANG_GNU_LINK
// The MinGW linker decorates x86 exports once. Keep the loader's public name.
# define SMM_API extern "C"
# pragma comment(linker, "/export:CreateInterface")
#endif
#ifndef TR_CLANG_GNU_LINK
#include <string.h>
#include <cstdlib>
#include <type_traits>
#define TR_SAME(A,B) std::is_same_v<A,B>
#else
#define TR_SAME(A,B) __is_same(A,B)
#endif
#include <memory.h>
#include <ISmmPlugin.h>
#include <globalvars_base.h>
#include "limits_policy.h"
#include "identity251.h"
#if !defined(_WIN32) || !defined(_M_IX86)
#error This build is for L4D2 / Windows x86 only.
#endif

// The API prefixes have the order and signatures in hl2sdk/l4d2/public/eiface.h.
// Only these declared contracts are used, with the exact interface versions.
struct GameClients003 {
    virtual void GetPlayerLimits(int &, int &, int &) const = 0;
};
struct Engine022 {
    virtual void ChangeLevel(const char *, const char *) = 0;
    virtual int IsMapValid(const char *) = 0;
    virtual bool IsDedicatedServer() = 0;
};
static_assert(sizeof(void *)==4 && sizeof(int)==4 && sizeof(wchar_t)==2, "Win32");
extern "C" {
__declspec(dllimport) wchar_t *__stdcall GetCommandLineW();
__declspec(dllimport) wchar_t **__stdcall CommandLineToArgvW(const wchar_t *, int *);
__declspec(dllimport) void *__stdcall LocalFree(void *);
}

static bool EqualWord(const wchar_t *a, const wchar_t *b) {
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
static int humanRequest=-1;
extern "C" __declspec(dllimport) void *__stdcall GetModuleHandleW(const wchar_t *);
static bool word(const wchar_t *p,const wchar_t *q) {
    while (*p && *q) {
        auto c=*p++;
        if (c>=L'A' && c<=L'Z') c+=L'a'-L'A';
        if (c!=*q++) return false;
    }
    return *p==*q;
}
static int request() {
    int n=0;
    auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if (!args) return 0;
    int selected=0; bool managed=false,allocate=false,map=false;
    for (int i=1;i<n;++i) {
        auto a=args[i];
        if (word(a,L"+tr251_allocate")) {
            if (allocate || map) {selected=0;break;}
            allocate=true;
        }
        if (word(a,L"+map")) { if (!allocate || map) {selected=0;break;} map=true; }
        if (word(a,L"-tr251_managed")) { if (managed) {selected=0;break;} managed=true; }
        if (word(a,L"-tr_native_slots")) {
            if (humanRequest!=-1 || ++i>=n || !tr::Total(humanRequest=tr::Decimal(args[i]))) {
                selected=0; break;
            }
        }
        if (word(a,L"-tr_tick")) {
            if (selected || ++i>=n) { selected=0; break; }
            selected=word(args[i],L"100")?100:word(args[i],L"128")?128:word(args[i],L"30")?30:0;
            if (!selected) break;
        }
        if (word(a,L"-xpm_moveopt") || word(a,L"-xpm_qchains") || word(a,L"-xpm_querycache")
            || word(a,L"-xpm_qcmix") || word(a,L"-xpm_bonelock") || word(a,L"-tr_humans") || word(a,L"-maxplayers") || word(a,L"+maxplayers") || word(a,L"-tickrate") || word(a,L"-xpm_tickrate") || word(a,L"+sv_tickrate")
            || word(a,L"-tr_tick_only") || word(a,L"+sv_setmax") || word(a,L"+sv_maxplayers")
            || word(a,L"-tr_engine31") || word(a,L"-tr_engine32")) {
            selected=0; break;
        }
    }
    LocalFree(args);
    return managed && map && allocate?selected:0;
}

PLUGIN_GLOBALVARS();
// Official SourceHook manual declaration. In the versioned public SDK contract
// GetPlayerLimits is the first method of ServerGameClients003 (no base class).
// Local callback type only: the pinned SourceHook declaration generates
// exactly one virtual function, Func. Tell the SDK its position directly,
// independent of the chosen compiler's member-pointer representation. This
// specialization cannot match an engine method or another plugin's handler.
struct __single_inheritance SH_MFHCls(TRGetLimits);
using LocalCallback=void (SH_MFHCls(TRGetLimits)::*)(int &,int &,int &);
namespace SourceHook {
    template<> inline void GetFuncInfo<LocalCallback>(LocalCallback, MemFuncInfo &info) {
        info=MemFuncInfo{true,0,0,0};
    }
}
SH_DECL_MANUALHOOK3_void(TRGetLimits, 0, 0, 0, int &, int &, int &);

using TRManager=SH_MFHCls(TRGetLimits);
static_assert(sizeof(LocalCallback)==sizeof(void *),"Single-inheritance Win32 callback");
static_assert(sizeof(TRManager)==sizeof(void *),"Expected one public virtual method");
static_assert(TR_SAME(decltype(&TRManager::Func),LocalCallback),"Unexpected signature");
struct LocalDescription final: public SourceHook::IHookManagerInfo {
    bool good=false;
    void SetInfo(int version,int off,int idx,SourceHook::ProtoInfo *proto,void *callback) override {
        good=version==SH_HOOKMAN_VERSION && off==0 && idx==0 && callback && proto
            && proto->numOfParams==3 && proto->retPassInfo.size==0 && proto->paramsPassInfo;
    }
};
static bool CheckLocalRegistration() {
    if (!g_SHPtr || g_SHPtr->GetIfaceVersion()!=SH_IFACE_VERSION
        || g_SHPtr->GetImplVersion()<SH_IMPL_VERSION || !TRManager::ms_MFI.isVirtual) return false;
    SourceHook::MemFuncInfo self{false,-1,-1,-1};
    SourceHook::GetFuncInfo(&TRManager::Func,self);
    if (!self.isVirtual || self.thisptroffs!=0 || self.vtblindex!=0 || self.vtbloffs!=0) return false;
    LocalDescription check;
    return TRManager::HookManPubFunc(false,&check)==0 && check.good;
}
static int profile;
static unsigned calls;
static bool negotiated;
static bool observeOnly,levelReady;
#if defined(TR_OFFLINE_ONLY)
static int simulatedPhysical;
static int Physical() { return simulatedPhysical; }
#else
static int Physical() {
    if (!g_SMAPI) return 0;
    // GetCGlobals exposes a CGlobalVars. It derives directly from
    // CGlobalVarsBase in the pinned public/edict.h; we need only the base.
    auto base=static_cast<const CGlobalVarsBase *>(static_cast<const void *>(g_SMAPI->GetCGlobals()));
    return base ? base->maxClients : 0;
}
#endif
#include "human_limit.h"
static void AfterLimits(int &lo, int &hi, int &def) {
    const tr::Limits in{lo,hi,def};
    const auto out=tr::Propose(in,observeOnly?0:profile);
    ++calls;
    if (g_SMAPI && calls<=8)
        g_SMAPI->ConPrintf("[TRLimits] query=%u original=%d/%d/%d answer=%d/%d/%d profile=%d\n",
            calls,lo,hi,def,out.minimum,out.maximum,out.initial,profile);
    negotiated = !observeOnly && tr::Total(profile) && tr::Supported(in) && TR251_Stock(lo,hi,def);
    if (!negotiated) {
        g_SMAPI->ConPrintf("[TR251d] stage=stock rejected=unexpected-answer discard=124\n");
        std::_Exit(124);
    }
    RETURN_META(MRES_IGNORED);
}
// This compiler adapter only describes our own single-method local delegate.
// The index of the public game method is verified from the SDK at build time.
struct __single_inheritance SH_MFHCls(TRInterval);
using Callback=float (SH_MFHCls(TRInterval)::*)();
namespace SourceHook {
    template<> inline void GetFuncInfo<Callback>(Callback,MemFuncInfo &info) {
        info=MemFuncInfo{true,0,0,0};
    }
}
SH_DECL_MANUALHOOK0(TRInterval, TR_TICK_METHOD, 0, 0, float);
using Manager=SH_MFHCls(TRInterval);
static_assert(sizeof(Manager)==sizeof(void *) && sizeof(Callback)==sizeof(void *));
static_assert(TR_SAME(decltype(&Manager::Func),Callback));
struct Description final : SourceHook::IHookManagerInfo {
    bool good=false;
    void SetInfo(int version,int off,int idx,SourceHook::ProtoInfo *proto,void *callback) override {
        good=version==SH_HOOKMAN_VERSION && !off && idx==TR_TICK_METHOD && callback &&
            proto && !proto->numOfParams && proto->retPassInfo.size==sizeof(float);
    }
};
static bool compatible() {
    if (!g_SHPtr || g_SHPtr->GetIfaceVersion()!=SH_IFACE_VERSION
        || g_SHPtr->GetImplVersion()<SH_IMPL_VERSION || !Manager::ms_MFI.isVirtual) return false;
    Description description;
    return !Manager::HookManPubFunc(false,&description) && description.good;
}
static int hz;
static unsigned queries, replies;
static bool rejected;
static float interval() {
    float original=META_RESULT_ORIG_RET(float);
    ++queries;
    if (META_RESULT_STATUS>=MRES_OVERRIDE || !(original>0.0332f && original<0.0335f))
        rejected=true;
    if (rejected || (hz!=100 && hz!=128)) RETURN_META_VALUE(MRES_IGNORED,original);
    ++replies;
    RETURN_META_VALUE(MRES_OVERRIDE,1.0f/float(hz));
}

// The exported state is read by the matching SM logic native. Never advertise
// negotiated limits before the server has supplied physical globals.
#if defined(TR_CLANG_GNU_LINK)
#pragma comment(linker, "/export:TR251_Query")
extern "C"
#else
extern "C" __declspec(dllexport)
#endif
int TR251_Query() {
    return levelReady && !observeOnly && negotiated && !rejected && queries && (hz==30 || replies)
        && Physical()==profile && TR251_Matches(profile,true) ? profile : 0;
}

class TRLimits final: public ISmmPlugin, public IMetamodListener {
    int hook=0,humansHook=0,clockHook=0;
    unsigned maps=0;
    bool active=false;
    bool Fail(char *error, size_t length, const char *why) {
        if (error && length) g_SMAPI->Format(error,length,"%s",why);
        return false;
    }
public:
    bool Load(PluginId id, ISmmAPI *ismm, char *error, size_t length, bool late) override {
        PLUGIN_SAVEVARS();
        if (!g_SHPtr || g_SMAPI->GetSourceEngineBuild()!=SOURCE_ENGINE_LEFT4DEAD2)
            return Fail(error,length,"Requires L4D2, MM:S 1.12 and SourceHook");
        if (late) return Fail(error,length,"Use a cold GameBin start, no hot loading");
        humanRequest=-1;
        hz=request();
        profile=humanRequest;
        if (!tr::Total(profile) || !hz || !compatible() || GetModuleHandleW(L"l4dtoolz.dll")
            || GetModuleHandleW(L"left255dead.dll") || GetModuleHandleW(L"tr_clock.dll")
            || GetModuleHandleW(L"tr_engine_limits.dll") || GetModuleHandleW(L"tickrate_enabler.dll"))
            return Fail(error,length,"TR251: conflicting provider or invalid profile");
        TRBinding bound{};
        const auto ef=ismm->GetEngineFactory(false);
        const auto gf=ismm->GetServerFactory(false);
        if(auto why=TR251_Bind(ismm->GetBaseDir(),ef,gf,bound)) {
            g_SMAPI->ConPrintf("[TR251d] stage=DLLInit_Pre/identity rejected=%s changes=none\n",why);
            std::_Exit(125);
        }
        auto engine=static_cast<Engine022 *>(bound.sv);
        if (!engine->IsDedicatedServer()) return Fail(error,length,"Only dedicated VEngineServer022");
        auto clients=static_cast<GameClients003 *>(bound.clients);
        auto game=bound.game;
        g_SMAPI->ConPrintf("[TR251d] stage=DLLInit_Pre/identity game=left4dead2/bin/server.dll stub=excluded engine=bin/engine.dll sha=ok game_forward=%d engine_forward=%d\n",
            int(bound.gameForward),int(bound.engineForward));
        if(auto why=TR251_Preflight(bound)) {
            g_SMAPI->ConPrintf("[TR251d] stage=before-hooks rejected=%s changes=none\n",why);
            std::_Exit(125);
        }
        queries=replies=0; rejected=false;
        observeOnly=negotiated=false;
        maps=calls=humanCalls=changes=0;
        if (!tr::Matches(profile,humanRequest))
            return Fail(error,length,"One matching native slot profile required");
        if (!CheckHumanRegistration()) return Fail(error,length,"Human callback contract mismatch");
        if (!CheckLocalRegistration()) return Fail(error,length,"Local callback contract mismatch");
        g_SMAPI->ConPrintf("[TRLimits] API=%d:%d selfcheck=ok\n",
            g_SHPtr->GetIfaceVersion(),g_SHPtr->GetImplVersion());
        hook=SH_ADD_MANUALHOOK(TRGetLimits, clients, SH_STATIC(AfterLimits), true);
        if (!hook) return Fail(error,length,"Cannot subscribe to the GetPlayerLimits post hook");
        {
            humansHook=SH_ADD_MANUALHOOK(TRHumans, clients, SH_STATIC(AfterHumans), true);
            if (!humansHook) {
                SH_REMOVE_HOOK_ID(hook); hook=0;
                return Fail(error,length,"Cannot subscribe to game human count");
            }
        }
        clockHook=SH_ADD_MANUALHOOK(TRInterval,game,SH_STATIC(interval),true);
        if (!clockHook) {Unload(nullptr,0);return Fail(error,length,"TR251: interval subscription failed");}
        // The upstream table/capacity changes have process lifetime. Never
        // continue with only part of the engine contract or a dangling hook.
        auto cmd=TR251_Command(ef,profile);
        if (!cmd || !g_SMAPI->RegisterConCommandBase(this,cmd) || !TR251_Registered(cmd)) {
            g_SMAPI->ConPrintf("[TR251d] stage=register rejected=command discard=125\n");
            std::_Exit(125);
        }
        if (auto why=TR251_EngineStart(bound)) {
            g_SMAPI->ConPrintf("[TR251] Capacity initialization failed. stage=apply reason=%s discard=125\n",why);
            std::_Exit(125);
        }
        active=true;
        g_SMAPI->ConPrintf("[TR251d] stage=apply storage=prepared awaiting=stock-and-allocate\n");
        g_SMAPI->AddListener(this,this);
        g_SMAPI->ConPrintf("[TRLimits] loaded version=%s profile=%d late=%d hook=%d (0 observes)\n",
                           GetVersion(),profile,static_cast<int>(late),hook);
        return true;
    }
    bool Unload(char *error, size_t length) override {
        if (active) return Fail(error,length,"TR251: process lifetime, stop the isolated server to unload");
        negotiated=false;
        observeOnly=true;
        if (clockHook) { SH_REMOVE_HOOK_ID(clockHook); clockHook=0; }
        if (humansHook) { SH_REMOVE_HOOK_ID(humansHook); humansHook=0; }
        if (hook) { SH_REMOVE_HOOK_ID(hook); hook=0; }
        return true;
    }
    void OnLevelShutdown() override { levelReady=false; TR251_ResetTable(); }
    void OnLevelInit(const char *,const char *,const char *,const char *,bool,bool) override {
        const int actual=Physical();
        auto globals=static_cast<const CGlobalVarsBase *>(static_cast<const void *>(g_SMAPI->GetCGlobals()));
        float step=globals?globals->interval_per_tick:0.0f;
        float nominal=step>0.0f?1.0f/step:0.0f;
        if (observeOnly || !negotiated || rejected || !queries || (hz!=30 && !replies) || actual!=profile || !TR251_Matches(actual,false) || !(nominal>hz-0.5f && nominal<hz+0.5f)) {
            if (!observeOnly)
                g_SMAPI->ConPrintf("[TR251d] stage=level rejected=capacity-or-tick requested=%d physical=%d calls=%u negotiated=%d hz=%d nominal=%.3f queries=%u replies=%u rejected=%d discard=126\n",profile,actual,calls,int(negotiated),hz,nominal,queries,replies,int(rejected));
            observeOnly=true;
            negotiated=false;
            if (active) std::_Exit(126);
        }
        g_SMAPI->ConPrintf("[TRLimits] map=%u queries=%u profile=%d physical=%d negotiated=%d humans_arg=%d\n",
            ++maps,calls,profile,actual,int(negotiated),humanRequest);
        levelReady=true;
        humanCalls=changes=0;
    }
    const char *GetAuthor() override { return "Tank Run"; }
    const char *GetName() override { return "Tank Run Slots 251"; }
    const char *GetDescription() override { return "Dedicated player limit negotiation lab"; }
    const char *GetURL() override { return ""; }
    const char *GetLicense() override { return "GPL v3+"; }
    const char *GetVersion() override { return "0.5.1-d"; }
    const char *GetDate() override { return "2026-12-24"; }
    const char *GetLogTag() override { return "TRLimits"; }
};
static TRLimits plugin;
PLUGIN_EXPOSE(TRLimits,plugin)
