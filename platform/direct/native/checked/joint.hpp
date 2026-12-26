// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include "startup251.h"
namespace listen263 {
enum class Stage { Fresh, Prepared, Allocated, CreatingMap, Table, Activated, Live, Refused, Restored, Stop };
enum class Part:unsigned { Shared, Server, Client };
enum class Reason { None, Phase, Identity, Limits, Late, MissingShared, MissingServer,
    MissingClient, Apply, Allocation, Readback, Undo, Table, Activation, Client, Progress, Stale };
struct Parts {
    // One owner per component. Shared engine compatibility belongs to neither endpoint.
    virtual int requested()const=0;
    virtual bool available(Part)=0;
    virtual bool acquire(Part)=0;
    virtual bool verify(Part)=0;
    virtual bool release(Part)=0;
};
struct Server {
    virtual bool bound() const=0;
    virtual bool active() const=0;
    virtual int connected() const=0;
    virtual int count() const=0;
    virtual int capacity() const=0;
    virtual int minimum() const=0;
    virtual int upper() const=0;
    virtual void setUpper(int)=0;
    virtual void set(int)=0;
};
struct UserTable {
    virtual int GetMaxStrings()const=0;
    virtual int GetNumStrings()const=0;
    virtual int GetEntryBits()const=0;
    virtual const char *GetString(int)const=0;
    virtual int FindStringIndex(const char*)=0;
    virtual int AddString(bool,const char*,int,const void*)=0;
    virtual bool populated(int)const=0;
};
struct Link {
    virtual bool connected()const=0;
    virtual bool live()const=0;
    virtual int local()const=0;
    virtual int limit()const=0;
    virtual int resolve(int uid)const=0;
    virtual float stamp()const=0;
};
struct Host {
    bool files, listen, singleOwner, clientApi, tableApi, sm255, noMap;
};
struct Activation {
    int argument, globals, manager, compiled, edicts;
};
struct Id {
    int slot, uid, reverseUid, reverseSerial;
    uint32_t serial;
    bool human, loopback;
};
struct Session {
    Server& server;
    Parts& parts;
    Stage stage=Stage::Fresh;
    Reason reason=Reason::None;
    tr::Startup startup{};
    unsigned touched=0;
    UserTable* sv=nullptr;
    int tick=-1;
    float stamp=-1.0f;
    int advances=0;
    uint32_t serials[256]{};
    int ids[256]{};
    Session(Server& s,Parts& p):server(s),parts(p){}
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    bool prepare(Host,tr::Limits);
    bool retained=false;
    int cap()const{return retained?18:255;}
    bool ready()const;
    bool retainStock();
    bool allocate();
    bool beginMap();
    bool onCreate(UserTable&);
    bool activate(Activation,UserTable&);
    bool sample(Link&,UserTable&,int,Id);
    bool occupant(Link&,UserTable&,Id);
    bool leave(int,uint32_t);
    bool shutdownMap();
    bool rollback();
    bool stop(Reason);
    bool cold18() const;
    bool committed() const;
    bool checkParts() const;
    bool undoParts();
    bool resetCold();
    static bool complete(UserTable&);
};
}
