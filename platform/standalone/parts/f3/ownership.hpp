// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "identity251.h"
struct Face {
    bool supplied=false,stable=false,canonical=false,readable=false;
    const char *object="none",*storage="none",*create="none",*find="none",*get="none",*count="none";
    bool identity=false,reader=false,writer=false;
    void assess(bool objectOrigin,bool storageOrigin,bool methods,bool creator){
        // An interface can be heap-allocated. Require exact factory agreement and verified
        // implementation of every used method. Never install a hook on an unowned vtable.
        identity=supplied&&stable&&canonical&&readable&&objectOrigin&&storageOrigin;
        reader=identity&&methods;
        writer=reader&&creator;
    }
};
struct Audit {
    Face server,client;
    void* clientContainer=nullptr;
    void* localEngine=nullptr;
    bool engineExport=false,gameExport=false,connectedOwner=false,inGameOwner=false;
    bool gameFactory=false,engineFactory=false,engineOwner=false,clientOwner=false,
        gameOwner=false,playersOwner=false,distinct=false;
    const char* gameSource="none";const char* engineSource="none";
    bool common()const{return gameFactory&&engineFactory&&engineOwner&&clientOwner&&gameOwner&&playersOwner;}
    bool readers()const{return common()&&distinct&&server.reader&&client.reader;}
    bool creator()const{return readers()&&server.writer;}
};
const char* InspectListen(const char*,TRFactory,TRFactory,TRBinding&,Audit&);
template<class Log>
void reportFaces(const Audit& a,Log emit){
    emit("event=exports game=%d engine=%d connectedImpl=%d inGameImpl=%d",a.gameExport,a.engineExport,a.connectedOwner,a.inGameOwner);
    emit("event=factories game=%s engine=%s gameMatch=%d engineMatch=%d serverGame=%d gameClients=%d engineServer=%d engineClient=%d distinct=%d",
         a.gameSource,a.engineSource,a.gameFactory,a.engineFactory,a.gameOwner,a.playersOwner,a.engineOwner,a.clientOwner,a.distinct);
    auto one=[emit](const Face& f,const char* role){
        emit("event=container role=%s exists=%d stable=%d canonical=%d readable=%d object=%s storage=%s create=%s find=%s get=%s count=%s identity=%d readEligible=%d ownedCreator=%d",
          role,f.supplied,f.stable,f.canonical,f.readable,f.object,f.storage,f.create,f.find,f.get,f.count,f.identity,f.reader,f.writer);
    };
    one(a.server,"server");one(a.client,"client");
}
