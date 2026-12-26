// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstring>
#include "maps.hpp"
#include <cmath>
namespace host27 {
constexpr int Goal=255;
constexpr const char* course="c2m2_fairgrounds";
struct Inputs {
    bool matching,empty,serverFeatures,clientFeatures,localOnly,tableCreator;
    int originals,serverLimit,minimum,maximum,clients;
    bool ok()const{
        return matching&&empty&&serverFeatures&&clientFeatures&&localOnly&&tableCreator&&
               originals==6&&serverLimit==Goal&&minimum==18&&maximum==Goal&&clients==0;
    }
};
struct Session {
    bool armed=false,level=false,seen=false,started=false,stopped=false;
    bool creating=false,created=false;
    int user=-1,last=-1,first=-1,samples=0;
    bool arm(Inputs x){
        if(armed||stopped||!x.ok())return stop();
        return armed=true;
    }
    bool current()const{return armed&&!stopped;}
    int mapNumber=0;
    bool map(const char* name,bool observer,int capacity){
        bool& done=observer?seen:level;
        const int choose=tr305::known(name);
        if(!current()||done||capacity!=Goal||!choose||(mapNumber&&choose!=mapNumber))return stop();
        mapNumber=choose;
        return done=true;
    }
    bool request(int expected,int capacity){
        if(!current()||creating||created||started||capacity!=Goal||(expected!=32&&expected!=256))
            return stop();
        return creating=true;
    }
    bool confirm(bool good){
        if(!current()||!creating||created||!good)return stop();
        creating=false;return created=true;
    }
    bool activate(int actual,int global,int cap,int edicts,int ceiling){
        if(!current()||!seen||!level||!created||started||actual!=Goal||global!=Goal||cap!=Goal||
           edicts<=Goal||ceiling<edicts||ceiling>2048)return stop();
        return started=true;
    }
    bool sample(int uid,int tick,double clock,int client,int host,int manager,
                bool online,int local,bool both,bool identity){
        if(!current()||!started||uid<=0||(samples&&uid!=user)||tick<0||tick<=last||
           !std::isfinite(clock)||clock<0||
           client!=Goal||host!=Goal||manager!=Goal||!online||local!=1||!both||!identity)return stop();
        if(!samples)first=tick;
        user=uid;last=tick;++samples;
        return true;
    }
    bool done()const{return current()&&started&&samples>=12&&last-first>=330;}
    bool stop(){stopped=true;return false;}
    bool retired=false;
    bool canRetire(bool endedVsp,bool endedSm,bool launcherExit)const{
        return endedVsp&&endedSm&&!launcherExit&&!retired&&armed&&level&&seen&&started&&
               created&&!creating&&mapNumber!=0;
    }
    void retire(){
        retired=true;
        stopped=true;
    }
    bool nextMap(bool local,bool subscribed,int physical){
        if(!retired||!armed||!local||!subscribed||physical!=Goal)return false;
        *this=Session{};
        armed=true;
        return true;
    }
};
}
