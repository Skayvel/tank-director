// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "limits_policy.h"
#include "serial251.h"
#include <cmath>
#include <cstdint>
#include <cstring>
namespace tr263 {
constexpr int goal=255;
struct Width {
    int connected,team,health,alive;
    bool covers(int n)const{
        return n>=1&&n<=goal&&connected>n&&team>n&&health>n&&alive>n;
    }
};
struct Coverage {
    int found=0;
    bool complete=true;
    void add(Width item,int n){++found;complete=complete&&item.covers(n);}
    bool supports()const{return found>0&&complete;}
};
// No implementation is supplied by stock L4D2 or L4N 2.51. No command-line switches,
// script natives, version strings or equal table lengths can assert these properties.
struct NativeCapacity {
    virtual int engineAdmission(const void* engine,const void* client)=0;
    virtual int initializedPlayerSlots(const void* client)=0;
    virtual int sharedStateSlots(const void* engine,const void* server)=0;
    virtual int safeAllocationCeiling(const void* server)=0;
};
inline bool admitted(NativeCapacity* n,const void* engine,const void* client,const void* server){
    if(!n||!engine||!client||!server)return false;
    return n->engineAdmission(engine,client)==goal&&n->initializedPlayerSlots(client)>=goal&&
           n->sharedStateSlots(engine,server)>=goal&&n->safeAllocationCeiling(server)>=goal;
}
struct Profile {
    tr::Limits stock{};
    float step=0;
    bool observed=false,valid=false;
    bool start(tr::Limits raw,float interval){
        if(observed)return false;
        observed=true;
        stock=tr::Propose(raw,goal);
        step=interval;
        valid=tr::Supported(stock)&&stock.minimum==18&&stock.maximum==18&&stock.initial==18&&
              std::isfinite(step)&&step>0&&std::abs(1.0f/step-30.f)<0.5f;
        return valid;
    }
    bool agrees(int actual,int global,int manager,float frame,bool committed)const{
        return valid&&committed&&tr::Matches(goal,actual)&&global==actual&&manager==actual&&
               std::isfinite(frame)&&frame>0&&std::abs(1.0f/frame-30.f)<0.5f&&std::abs(step-frame)<1e-6f;
    }
};
// Slot i and key i-1 have different bounds. Apply only to live server identities.
// Every entry is invalidated by a departure for its own generation or a map end.
struct PlayerState {
    unsigned serial=0;
    int uid=0,team=0,health=0,tick=-1;
    bool alive=false;
};
struct ResourceStore {
    PlayerState data[goal+1]{};
    bool put(int i,PlayerState s,int active){
        if(active!=goal||i<1||i>active||s.uid<1||s.uid>65535||s.tick<0||!s.serial||
           s.serial==~0u||int(s.serial&255)!=i)return false;
        const auto& old=data[i];
        if(old.serial&&(old.serial!=s.serial||old.uid!=s.uid||s.tick<=old.tick))return false;
        for(int j=1;j<=active;++j)if(j!=i&&data[j].uid==s.uid)return false;
        data[i]=s;return true;
    }
    void clear(int i,unsigned serial){if(i>0&&i<=goal&&data[i].serial==serial)data[i]={};}
    void reset(){for(auto& s:data)s={};}
};
}
