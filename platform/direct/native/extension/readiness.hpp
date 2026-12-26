// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
// No methods for configuring an engine, allocating slots or creating entities.
// The live measurement starts only after the first local client enters play.
namespace f12 {
inline bool supportedProfile(int n) {return n==18||n==32||n==255;}
inline bool validStep(double s) {return std::isfinite(s)&&s>0.0&&s<=1.0&&s>=1.0/1000.0;}
struct Start {
    int activation,globals,manager,compiled,depth,maxEntities,counter;
    double interval;
    bool edicts,listen,activated;
    bool valid()const{
        return supportedProfile(activation)&&globals==activation&&manager==activation&&
            compiled>=activation&&compiled<=255&&depth>activation&&depth<=maxEntities&&maxEntities<=2048&&
            counter>=0&&counter<2147483647&&validStep(interval)&&edicts&&listen&&activated;
    }
};
struct Frame {
    int global,manager,engine,counter,tick,local,client;
    double step,serverStep;
    bool clean,connected,inGame,entity,host;
};
enum class Reason {none=0, start, transition, timeout, context, host, client, clock, ended};
enum class Phase {cold=0, joining, ready, stopped, closed};
enum class Action {wait, ready, sample, skip, stop};
class Readiness {
    Phase phase=Phase::cold;
    Reason fault=Reason::none;
    int capacity=0,counter=-1,waiting=0,tick=-1,previous=-1;
    int opening=-1;
    double joinSeconds=0;
    Action refuse(Reason r){
        if(fault==Reason::none)fault=r;
        phase=Phase::stopped;
        return Action::stop;
    }
public:
    bool open(const Start& s){
        if(phase!=Phase::cold||!s.valid()){refuse(Reason::start);return false;}
        phase=Phase::joining;
        opening=s.counter;capacity=s.activation;
        return true;
    }
    Action check(const Frame& f){
        if(phase!=Phase::joining&&phase!=Phase::ready)return refuse(Reason::ended);
        // The first sim can already have advanced once since activation.
        // Pin its value until map end. A second activation gets a new clock.
        if(f.counter<=0||f.counter<opening||f.counter>opening+1||
           (counter!=-1&&f.counter!=counter))return refuse(Reason::transition);
        counter=f.counter;
        if(!f.clean||f.global!=capacity||f.manager!=capacity||f.engine!=capacity)
            return refuse(Reason::context);
        if(f.tick<0||f.tick<tick||!validStep(f.step)||!validStep(f.serverStep))
            return refuse(Reason::clock);
        tick=f.tick;
        if(f.inGame&&(!f.connected||f.local>1))return refuse(Reason::host);
        if(f.connected&&f.inGame&&f.local==1&&f.client!=capacity)return refuse(Reason::client);
        if(!f.connected||!f.inGame||f.local!=1||!f.entity||!f.host){
            if(phase==Phase::ready)return refuse(Reason::host);
            ++waiting;
            joinSeconds+=f.step;
            if(joinSeconds>=60.0-1e-8)return refuse(Reason::timeout);
            return Action::wait;
        }
        if(phase==Phase::joining){
            phase=Phase::ready;previous=tick;
            return Action::ready;
        }
        if(tick-previous<15)return Action::skip;
        previous=tick;
        return Action::sample;
    }
    void close(){phase=Phase::closed;}
    Reason error()const{return fault;}
    int waits()const{return waiting;}
    int cap()const{return capacity;}
    int epoch()const{return counter;}
    Phase status()const{return phase;}
};
// These are independent observations. Do not conflate an advertised total,
// a physical client slot and a successful per-slot identity comparison.
struct Record {
    int slot=0,uid=0,net=-1,tick=-1;
    unsigned serial=~0u;
    std::uint64_t generation=0;
    int run=0;
    bool add(int s,int u,int n,unsigned sm,std::uint64_t gen,int t){
        if(s<1||s>255||u<=0||n<0||n>1023||sm==~0u||(sm&255u)!=unsigned(s)||!gen||t<0||t<=tick)
            return false;
        run=slot==s&&uid==u&&net==n&&serial==sm&&generation==gen&&t-tick==15?run+1:1;
        slot=s;uid=u;net=n;serial=sm;generation=gen;tick=t;
        return true;
    }
};
}
