// SPDX-License-Identifier: GPL-3.0-only
// F6: adapted from the project's F5 sdk_read.cpp. Read-only and synchronous.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "f5.hpp"
#include "readiness.hpp"
#include <cstdio>
#include <cstring>
#include "endpoint_link_sm.hpp"
#include <bitset>
#include "eiface.h"
#include "iserver.h"
#include "game/server/iplayerinfo.h"
#include "networkstringtabledefs.h"
#include "cdll_int.h"
#include "IPlayerHelpers.h"
#include "extensions/ISDKTools.h"

static_assert(sizeof(void*)==4 && sizeof(player_info_t)==144 && SM_MAXPLAYERS==255);
static_assert(SMINTERFACE_PLAYERMANAGER_VERSION==22 && SMINTERFACE_SDKTOOLS_VERSION==2);
namespace f6 {
using namespace f5;
namespace ep=endpoint_links;
namespace sdk=ep::sdk;
namespace sm=sdk::sm22;
static_assert(!sdk::detail::IsCompleteType<IClientNetworkable>::value);
static_assert(!sdk::detail::IsCompleteType<IClientEntity>::value);
static_assert(!Report::canIssue && !Report::canAdmit);
struct Window {
    Token epoch,sequence;
    bool simulating,activated;
    bool operator==(const Window&) const=default;
};
// Borrow during a single main-thread callback after both sides have activated.
// Never retain an SDK pointer in Book. The owner must invalidate on all transitions.
struct Diagnostic {
    int step=0, index=-1, a=0, b=0, c=0, reserved=0;
    bool bad(int reason,int i=-1,int x=0,int y=0,int z=0){
        if(!step){step=reason;index=i;a=x;b=y;c=z;}
        return false;
    }
};
template<class ES=IVEngineServer,class EC=IVEngineClient,class Tools=SourceMod::ISDKTools,
         class DLL=IServerGameDLL,class Tables=INetworkStringTableContainer>
struct View {
    using Server=ES;
    using Client=EC;
    SourceMod::IPlayerManager& pm;
    Tools& tools;
    IPlayerInfoManager& info;
    ES& engine;
    DLL& game;
    EC& local;
    Tables &sv,&cl;
    edict_t* edicts;
    int count,activation;
    IClientEntityList* entities;
    const Window& window;
    Diagnostic* diagnostic=nullptr;
};
template<class Container,class TableType> bool readTable(Container& owner,TableType* t,Table& out,int capacity,Diagnostic& diag,int side){
    if(!t||!t->GetTableName()||std::strcmp(t->GetTableName(),"userinfo"))return diag.bad(10,-1,side);
    int id=t->GetTableId();
    if(id<0||id>=owner.GetNumTables()||owner.GetTable(id)!=t)return diag.bad(11,-1,side);
    out.max=t->GetMaxStrings();out.n=t->GetNumStrings();out.bits=t->GetEntryBits();
    if(!out.shape(capacity))return diag.bad(12,side,out.max,out.n,out.bits);
    for(int k=0;k<out.n;k++){
        char expected[8];sprintf_s(expected,"%d",k);
        const char* actual=t->GetString(k);
        if(!actual||std::strcmp(expected,actual))return diag.bad(13,k,side);
        int length=0;
        const void* payload=t->GetStringUserData(k,&length);
        if((payload&&length<=0)||(!payload&&length!=0))return diag.bad(14,k,side,int(payload!=nullptr),length);
        out.entry[k]={k,t->FindStringIndex(expected),length};
    }
    return true;
}
using Occupants=std::bitset<ceiling+1>;
template<class V> bool read(const V& v,Observation& o,Occupants* retiring=nullptr,int* tail=nullptr){
    if(tail)*tail=0;
    if(retiring)retiring->reset();
    Diagnostic tmp;Diagnostic& diag=v.diagnostic?*v.diagnostic:tmp;
    diag.reserved=0;
    if(!v.edicts||v.count<=v.activation||v.count>entityLimit||v.activation<1||
       v.activation>ceiling||v.pm.GetInterfaceVersion()!=22||v.tools.GetInterfaceVersion()!=2||
       !v.pm.IsServerActivated()||v.engine.IsDedicatedServer()||!v.local.IsConnected()||!v.local.IsInGame())return diag.bad(1);
    auto g=v.info.GetGlobalVars();
    auto s=v.tools.GetIServer();
    if(!g||!s||g->bMapLoadFailed||g->pEdicts!=v.edicts||g->maxEntities<v.count||g->maxEntities>entityLimit||
       !s->IsActive()||s->IsDedicated())return diag.bad(2);
    o.limits={v.activation,g->maxClients,s->GetMaxClients(),v.pm.GetMaxClients(),v.local.GetMaxClients()};
    if(!o.limits.equal())return diag.bad(3); // no indexed access before agreement
    o.local=v.local.GetLocalPlayer();o.smPlayers=v.pm.GetNumPlayers();
    if(!f12::validStep(g->interval_per_tick)||!f12::validStep(v.game.GetTickInterval())||
       !f12::validStep(s->GetTickInterval()))return diag.bad(31);
    o.time={g->tickcount,v.local.GetLastTimeStamp()};
    o.counts={s->GetNumClients(),s->GetClientCount(),s->GetNumFakeClients(),0,v.count};
    auto a=v.sv.FindTable("userinfo");auto b=v.cl.FindTable("userinfo");
    if(&v.sv==&v.cl||a==b)return diag.bad(4);
    if(!readTable(v.sv,a,o.sv,v.activation,diag,1)||!readTable(v.cl,b,o.cl,v.activation,diag,2))return false;
    o.distinctTables=true;
    for(int j=v.activation+1;j<v.count;j++)if(v.edicts[j].IsFree())++o.counts.free;
    for(int i=1;i<=v.activation;i++){
        auto sm=v.pm.GetGamePlayer(i);
        auto e=v.edicts+i;
        if(!sm)return diag.bad(20,i);
        auto& r=o.rows[i];
        if(!sm->IsConnected()){
            // A reserved player edict is possible before connection. Both key payloads
            // must be empty and we still reconcile the engine and SM counts below.
            if(!e->IsFree())++diag.reserved;
            if(o.sv.entry[i-1].bytes||o.cl.entry[i-1].bytes){
                if(!tail||*tail||i==1||e->IsFree()||o.sv.entry[i-1].bytes!=0||o.cl.entry[i-1].bytes!=144)
                    return diag.bad(21,i,int(e->IsFree()),o.sv.entry[i-1].bytes,o.cl.entry[i-1].bytes);
                *tail=i; // raw entries retained, never eligible as a matched observation
            }
            r.state=Row::empty;continue;
        }
        const bool queued=sm->IsInKickQueue();
        // The public kick queue can precede disconnection by a frame. A partial
        // or unknown identity still fails. Never submit a queued player to the
        // client entity list as a valid occupant.
        if(!sm->IsInGame()||sm->GetIndex()!=i||e->IsFree()||
           (queued&&(!retiring||i==1||!sm->IsFakeClient())))
            return diag.bad(22,i,int(sm->IsInGame()),int(queued),int(e->IsFree()));
        if(queued)retiring->set(i);
        if(sm->GetEdict()!=e||v.pm.GetGamePlayer(e)!=sm)return diag.bad(23,i,int(sm->GetEdict()==e));
        if(o.sv.entry[i-1].bytes!=144||o.cl.entry[i-1].bytes!=144)
            return diag.bad(24,i,o.sv.entry[i-1].bytes,o.cl.entry[i-1].bytes);
        // Never probe a client slot only because its table key exists.
        player_info_t local{};
        if(!v.local.GetPlayerInfo(i,&local))return diag.bad(25,i);
        auto p=v.info.GetPlayerInfo(e);
        if(!p||!p->IsConnected())return diag.bad(26,i);
        r.state=Row::present;r.uid=p->GetUserID();r.smUID=sm->GetUserId();
        r.engineUID=v.engine.GetPlayerUserId(e);r.clientUID=local.userID;
        r.bot=p->IsFakeClient();r.smBot=sm->IsFakeClient();r.clientBot=local.fakeplayer;
        r.serial=sm->GetSerial();r.edictIndex=sm->GetIndex();r.entitySerial=e->m_NetworkSerialNumber;
        if(!ep::isValidNetworkSerial10(r.entitySerial)||r.uid<=0||r.serial==~0u||r.uid!=r.smUID||r.uid!=r.engineUID||r.uid!=r.clientUID)return diag.bad(27,i,r.entitySerial,r.uid,r.clientUID);
        r.reverseSM=v.pm.GetClientOfUserId(r.uid);r.reverseClient=v.local.GetPlayerForUserID(r.uid);
        r.reverseSerial=v.pm.GetClientFromSerial(r.serial);
    }
    o.liveListen=true;
    return v.tools.GetIServer()==s&&g->tickcount==o.time.tick&&
           v.sv.FindTable("userinfo")==a&&v.cl.FindTable("userinfo")==b;
}

// No persistent "success" accessor. A returned value describes one completed frame only.
enum class Outcome { unknown, matched, mismatch };
enum class Why { ok, thread, inactive, time, source, roster, drift, replacement, alias,
                 generation, endpoint, duplicate, interrupted, departing, clientTail };
static_assert(int(Why::departing)==13);
inline constexpr bool maySample(int attempts,int gaps) noexcept{
    // A final deferred observation needs a chance to close even at the cap.
    // Only an outstanding gap may extend the 240-attempt window.
    return attempts>=0&&gaps>=0&&gaps<12&&
           (attempts<240||(attempts<251&&gaps>0));
}
struct Identity {
    int uid=0,slot=0,network=-1;
    unsigned smSerial=~0u;
    Token generation=0;
    bool bot=false;
};
struct Result {
    Outcome outcome=Outcome::unknown;
    Why why=Why::inactive;
    int suspect=0;
    ep::Reason detail=ep::Reason::None;
    Window window{};
    int tick=-1,serverCount=-1;
    Report roster{};
    std::array<Identity,ceiling+1> person{};
};
struct History {
    ep::SlotHistoryAnchor last{},previous{};
    std::bitset<ep::kNetworkSerialCount> retired{};
    void retire(){
        if(last.valid){
            retired.set(last.networkSerial);
            previous=last;
            last={};
        }
    }
};
// All opaque results die before observe returns. A changed context suppresses further calls.
template<class Check>
struct GuardedList {
    sdk::ClientEntityList003Adapter adapter;
    const Check& current;
    mutable const void* indexToken=nullptr;
    mutable bool interrupted=false;
    bool ready()const noexcept {
        if(!interrupted&&!current())interrupted=true;
        return !interrupted;
    }
    bool isAvailable()const noexcept{return ready()&&adapter.isAvailable();}
    const void* networkableByIndexOpaque(int i)const noexcept{
        if(!ready())return nullptr;
        auto* token=adapter.networkableByIndexOpaque(i);
        if(!indexToken)indexToken=token;
        return ready()?token:nullptr;
    }
    const void* networkableByHandleOpaque(int i,int serial)const noexcept{
        if(!ready())return nullptr;
        auto* token=adapter.networkableByHandleOpaque(i,serial);
        return ready()?token:nullptr;
    }
};
template<class Reader,class Check>
struct GuardedReader {
    const Reader& sdkReader;
    const GuardedList<Check>& guard;
    bool readContext(ep::FrameContext& c)const noexcept{
        return guard.ready()&&sdkReader.readContext(c)&&guard.ready();
    }
    bool readPlayer(int i,ep::ConfirmedPlayerIdentity& id)const noexcept{
        return guard.ready()&&sdkReader.readPlayer(i,id)&&guard.ready();
    }
    ep::ClientPlayerCheck checkClientPlayerIdentity(int i,int uid,bool bot)const noexcept{
        return guard.ready()?sdkReader.checkClientPlayerIdentity(i,uid,bot):ep::ClientPlayerCheck::Unavailable;
    }
};
class Session {
    const DWORD thread;
    Book book;
    Token map=0,sequence=0;
    int bound=0,serverCount=-1,frame=-1;
    bool busy=false,interrupted=false;
    std::array<History,ceiling+1> history{};
    Occupants confirmed{}; // Set only after successful end-to-end identity reads.
    bool owner() const { return thread && thread==GetCurrentThreadId(); }
    struct Link {
        Session& session;
        sm::BorrowedSm22View smView;
        static bool main(void* p) noexcept {
            auto& self=static_cast<Link*>(p)->session;
            return self.owner()&&self.busy&&!self.interrupted;
        }
        static bool generation(void* p,int slot,int uid,unsigned serial,Token& value) noexcept {
            value=0;
            if(!main(p))return false;
            const auto& ledger=static_cast<Link*>(p)->session.book;
            auto h=ledger.find(uid);Row r;
            if(h.index!=slot||!ledger.get(h,r)||r.uid!=uid||r.serial!=serial)return false;
            value=h.generation;return value!=0;
        }
        static bool meta(void* p,int i,sdk::HostPlayerMeta& out) noexcept {
            out={};
            auto& link=*static_cast<Link*>(p);
            return main(p)&&sm::readSm22HostPlayerMeta(&link.smView,i,out);
        }
    };
    f5::Clock lastClean{};
    Result stop(Why why,int i=0,ep::Reason reason=ep::Reason::None,Outcome verdict=Outcome::unknown){
        // Lost continuity. Do not keep an old receipt or permit a retry in the same epoch.
        book.end();bound=0;
        return {verdict,why,i,reason};
    }
public:
    // Main-thread ID is supplied by the owner, never inferred at sampling time.
    explicit Session(DWORD mainThread):thread(mainThread){}
    bool begin(Token epoch,int cap){
        if(!owner())return false;
        if(busy){interrupt();return false;}
        bound=0;
        if(!book.begin(epoch,cap))return false;
        lastClean={};map=epoch;bound=cap;sequence=0;serverCount=frame=-1;
        confirmed.reset();
        for(auto& h:history)h={};
        return true;
    }
    void interrupt(){
        if(!owner())return;
        interrupted=true;book.end();bound=0;
    }
    // Connection events retire the affected slot even when every ID is later reused.
    void transition(int i){
        if(!owner())return;
        if(busy||key(i,bound)<0){interrupt();return;}
        confirmed.reset(i);
        history[i].retire();
    }
    template<class V> Result observe(const V& v,Plan plan={}){
        if(!owner())return {Outcome::unknown,Why::thread}; // no SDK access, no shared writes
        if(busy){interrupt();return {Outcome::unknown,Why::interrupted};}
        busy=true;interrupted=false;
        struct Cleanup {bool& x;~Cleanup(){x=false;}} cleanup{busy};
        const Window w=v.window;
        if(!bound||!v.entities||!w.simulating||!w.activated||w.epoch!=map||
           v.activation!=bound||!v.edicts||v.count<=bound||v.count>entityLimit)
            return stop(Why::inactive);
        if(w.sequence<=sequence)return stop(Why::time);
        sequence=w.sequence;
        auto g=v.info.GetGlobalVars();
        if(!g||g->bMapLoadFailed||g->framecount<=frame||g->serverCount<0||
           (serverCount>=0&&g->serverCount!=serverCount))return stop(Why::time);
        serverCount=g->serverCount;frame=g->framecount;
        const int tick=g->tickcount;
        const auto list=v.entities;
        const auto edicts=v.edicts;
        const auto depth=v.count;
        if(v.tools.GetInterfaceVersion()!=2)return stop(Why::source);
        const auto server=v.tools.GetIServer();
        const auto a=v.sv.FindTable("userinfo"),b=v.cl.FindTable("userinfo");
        if(!a||!b||a==b||!server)return stop(Why::source);
        const auto aid=a->GetTableId(),bid=b->GetTableId();
        auto stable=[&]{
            return !interrupted&&owner()&&v.window==w&&v.activation==bound&&
                v.entities==list&&v.edicts==edicts&&v.count==depth&&
                v.info.GetGlobalVars()==g&&g->pEdicts==edicts&&!g->bMapLoadFailed&&
                g->serverCount==serverCount&&g->framecount==frame&&g->tickcount==tick&&
                v.tools.GetIServer()==server&&v.sv.FindTable("userinfo")==a&&
                v.cl.FindTable("userinfo")==b&&a->GetTableId()==aid&&b->GetTableId()==bid;
        };
        Observation first{},again{};
        Occupants pendingKick,againKick;
        int delayed=0,delayedAgain=0;
        if(!stable()||!read(v,first,&pendingKick,&delayed)||!stable()||
           !read(v,again,&againKick,&delayedAgain)||!stable()||pendingKick!=againKick)return stop(Why::source);
// SPDX-License-Identifier: GPL-3.0-only
        // Never reconcile or certify an incomplete roster. At local start a
        // reserved, disconnected slot can still have a single client-side
        // record. The host must independently match our preceding full read.
        if(delayed || delayedAgain){
            const auto& host=first.rows[1];
            const auto previous=book.find(host.uid);
            Row verified;
            bool consistent=delayed==delayedAgain && delayed>1 && delayed<=bound
                && bound==255 && first==again && !pendingKick.any()
                && first.counts.valid(bound) && first.counts.pooled>=2
                && first.counts.used==1 && first.counts.bots==0 && first.smPlayers==1
                && first.local==1 && first.liveListen && first.distinctTables
                && first.sv.n==256 && first.cl.n==256 && host.state==Row::present
                && !host.bot && !host.smBot && !host.clientBot && previous.index==1
                && history[1].last.valid && previous.generation==history[1].last.generation
                && book.get(previous,verified) && verified==host
                && first.time.follows(lastClean);
            for(int k=0;consistent && k<256;k++){
                const auto& svRow=first.sv.entry[k];
                const auto& clRow=first.cl.entry[k];
                consistent=svRow.name==k&&svRow.reverse==k&&clRow.name==k&&clRow.reverse==k
                    && svRow.bytes==(k==0?144:0) && clRow.bytes==(k==0 || k==delayed-1?144:0)
                    && (k==0||k>=bound||first.rows[k+1].state==Row::empty);
            }
            if(!consistent || !stable())return stop(Why::source);
            if(v.diagnostic)v.diagnostic->bad(21,delayed,0,0,144);
            confirmed.reset(delayed);
            history[delayed].retire();
            return {Outcome::unknown,Why::clientTail,delayed};
        }

        Result staged;
        staged.roster=book.reconcile(map,first,again,plan);
        if(staged.roster.error!=Error::none){
            if(v.diagnostic)v.diagnostic->bad(31,staged.roster.badIndex,int(staged.roster.error),
                                              first.counts.used,first.counts.bots);
            return stop(Why::roster,staged.roster.badIndex);
        }
        if(pendingKick.any()){
            int firstPending=0;
            for(int i=1;i<=bound;++i){
                if(!pendingKick.test(i))continue;
                const Row& r=first.rows[i];
                const auto& prior=history[i].last;
                auto handle=book.find(r.uid);
                if(i==1||!confirmed.test(i)||!r.bot||!r.smBot||!r.clientBot||
                   !prior.valid||prior.mapEpoch!=map||prior.slot!=i||prior.uid!=r.uid||
                   prior.smSerial!=r.serial||prior.networkSerial!=r.entitySerial||
                   handle.index!=i||prior.generation!=handle.generation)
                    return stop(Why::source,i);
                if(!firstPending)firstPending=i;
            }
            if(!firstPending||!stable())return stop(Why::drift);
            if(v.diagnostic)v.diagnostic->bad(29,firstPending,1,1,0);
            // Neither a positive proof nor a terminal failure. The callback
            // clears every streak and requires a new, full paired snapshot.
            return {Outcome::unknown,Why::departing,firstPending};
        }
        Link link{*this,{&v.pm,edicts,depth,bound,&Link::generation,nullptr}};
        link.smView.userData=&link;
        sdk::BasicBorrowedSdkView<typename V::Server,typename V::Client> borrowed{
            &v.info,&v.engine,&v.local,edicts,depth,bound,map,w.sequence,w.simulating,w.activated,
            &Link::meta,&Link::main,&link};
        const ep::FrameContext expected{map,w.sequence,tick,serverCount,bound,1,true,true,true,true,true};
        // Keep no client pointer outside the current synchronous comparison.
        std::array<const void*,ceiling+1> seen{};
        Why pending=Why::ok;int suspect=0;
        for(int i=1;i<=bound;i++){
            auto& h=history[i];const auto& r=first.rows[i];
            if(r.state==Row::empty){confirmed.reset(i);h.retire();continue;}
            auto handle=book.find(r.uid);Row copy;
            if(handle.index!=i||!book.get(handle,copy)||copy!=r)return stop(Why::generation,i);
            ep::ConfirmedPlayerIdentity id{i,r.uid,r.serial,handle.generation,r.entitySerial,true,false,r.bot};
            if(h.last.valid&&h.last.generation!=handle.generation){confirmed.reset(i);h.retire();}
            bool replacing=!h.last.valid&&h.previous.valid;
            h.last=ep::SlotHistoryAnchor::fromConfirmed(map,id);
            if(!h.last.valid)return stop(Why::generation,i);
            if(h.retired.test(id.networkSerial)){
                pending=Why::alias;suspect=i;continue;
            }
            if(replacing){
                if(pending==Why::ok){pending=Why::replacement;suspect=i;}
                continue; // defer one full observation after every new occupant
            }
            if(!stable())return stop(Why::drift,i);
            sdk::BasicSdkStateReader<typename V::Server,typename V::Client> state(borrowed);
            GuardedList<decltype(stable)> guard{sdk::ClientEntityList003Adapter(list),stable};
            GuardedReader<decltype(state),decltype(stable)> reader{state,guard};
            auto check=ep::verifyPlayerClientEntityLink(id,expected,reader,guard,
                                                         h.previous.valid?&h.previous:nullptr);
            if(!guard.ready())return stop(Why::drift,i);
            const void* before=guard.indexToken;
            if(!check.verified()||!check.proof.clientIdentityCrossChecked||
               !check.proof.prePostIdentityMatched||!check.proof.prePostContextMatched||
               !check.proof.wrongSerialProbeNull||!check.proof.sameOpaqueNonNullPointer||
               (h.previous.valid&&!check.proof.previousSerialProbeNull))
                return stop(Why::endpoint,i,check.reason,check.verdict==ep::Verdict::Mismatch?
                            Outcome::mismatch:Outcome::unknown);
            if(!before)return stop(Why::drift,i);
            for(int j=1;j<i;j++)if(seen[j]==before)return stop(Why::duplicate,i);
            seen[i]=before;
            staged.person[i]={r.uid,i,r.entitySerial,r.serial,handle.generation,r.bot};
        }
        Observation after{};
        if(!stable()||!read(v,after)||after!=first||!stable())return stop(Why::drift);
        if(pending!=Why::ok)return {Outcome::unknown,pending,suspect};
        for(int i=1;i<=bound;++i)confirmed.set(i,staged.person[i].bot&&staged.person[i].uid>0);
        lastClean=first.time;
        staged.window=w;staged.tick=tick;staged.serverCount=serverCount;
        staged.outcome=Outcome::matched;staged.why=Why::ok;
        return staged;
    }
};
// The extension owns registration and detaches the listener on unload.
class Events final:public SourceMod::IClientListener {
    Session& s;
public:
    explicit Events(Session& session):s(session){}
    void OnClientConnected(int i) override{s.transition(i);}
    void OnClientPutInServer(int i) override{s.transition(i);}
    void OnClientDisconnecting(int i) override{s.transition(i);}
    void OnClientDisconnected(int i) override{s.transition(i);}
    void OnMaxPlayersChanged(int) override{s.interrupt();}
};
} // namespace f6
