// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstring>
// Never supplies native capacity. Only a one-shot check that the startup flags,
// both observers and both empty userinfo containers have converged.
namespace listen15 {
struct Cold {
    bool activeThread,lan,originalLimits,mainLoaded,vspLoaded,engineStable,paired,
         distinct,playerMgr,localApis,offline,noMap,commandLocal;
    int svCount,clCount,svUser,clUser;
    int global;
    bool eligible() const {
        return activeThread && lan && originalLimits && mainLoaded && vspLoaded &&
               engineStable && paired && distinct && playerMgr && localApis && offline && noMap &&
               commandLocal && svCount==0 && clCount==0 && svUser==0 && clUser==0 && global==0;
    }
};
struct Rendezvous {
    unsigned queries=0;
    bool failed=false;
    bool consumed=false;
    bool mapStarted=false;
    bool stock(int a,int b,int c){
        if(consumed||mapStarted||failed||++queries>12||a!=18||b!=18||c!=18)failed=true;
        return !failed;
    }
    bool observe(const Cold& c){
        bool ok=queries>0 && !mapStarted && !consumed && !failed && c.eligible();
        consumed=true;
        if(!ok)failed=true;
        return ok;
    }
    void invalidate(){mapStarted=true;failed=true;}
};
}

#include "checked/capacity.hpp"
namespace listen20 {
// Snapshot of SDK-owned identities. No client entity or memory access.
struct Bindings {
    const void *engineImage,*serverImage,*engine,*game,*local,*playerManager,*serverTable,*clientTable,
        *clientApi,*entityList,*registry,*clientFactoryOwner;
    bool complete()const{
        return engineImage && serverImage && engineImage!=serverImage && engine && game && local && playerManager &&
          serverTable && clientTable && serverTable!=clientTable && clientApi && entityList && clientApi!=entityList &&
          registry && clientFactoryOwner && clientFactoryOwner!=engineImage && clientFactoryOwner!=serverImage;
    }
    bool same(const Bindings& y)const{
        return complete()&&y.complete()&&engineImage==y.engineImage&&serverImage==y.serverImage&&
          engine==y.engine&&game==y.game&&local==y.local&&playerManager==y.playerManager&&
          serverTable==y.serverTable&&clientTable==y.clientTable&&clientApi==y.clientApi&&
          entityList==y.entityList&&registry==y.registry&&clientFactoryOwner==y.clientFactoryOwner;
    }
};
struct Entry {
    enum class State {Initial,Waiting,Observed,Stopped};
    State state=State::Initial;
    Bindings saved{};
    tr263::Profile profile{};
    bool preflight(bool armed,bool isolated,const listen15::Cold& c,const Bindings& ids,
                   tr::Limits stock,float interval,unsigned query) {
        if(state!=State::Initial || !armed || !isolated || query!=1 || !c.eligible() || !ids.complete() ||
            !profile.start(stock,interval)){
            state=State::Stopped;return false;
        }
        saved=ids;
        state=State::Waiting;
        return true;
    }
    bool confirm(const listen15::Cold& c,const Bindings& ids,float interval,unsigned count){
        if(state!=State::Waiting || count!=1 || !c.eligible() || !saved.same(ids) ||
                !std::isfinite(interval)||std::abs(interval-profile.step)>1e-6f){
            state=State::Stopped;return false;
        }
        state=State::Observed;
        return true;
    }
    // Missing backend always fails. An ordinary set of interfaces never counts as native support.
    bool backend(tr263::NativeCapacity* implementation,const Bindings& live)const{
        return (state==State::Waiting||state==State::Observed) && saved.same(live) &&
          tr263::admitted(implementation,live.engineImage,live.clientApi,live.serverImage);
    }
    void stop(){state=State::Stopped;saved={};}
};
}
