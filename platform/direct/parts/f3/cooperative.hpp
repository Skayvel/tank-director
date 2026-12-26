// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstring>
#include <cstdio>
#include "networkstringtabledefs.h"
#include "sourcehook.h"
#include "startup251.h"
SH_DECL_HOOK5(INetworkStringTableContainer,CreateStringTable,SH_NOATTRIB,0,
    INetworkStringTable*,const char*,int,int,int,int);
namespace tr263 {
// This object owns the sole server-side creation subscription. Never hook the client container.
struct TableOwner {
    virtual bool beforeUserInfo(int)=0;
    virtual bool created(INetworkStringTable*)=0;
    virtual void error(const char*)=0;
};
class Creation {
    INetworkStringTableContainer *server=nullptr;
    TableOwner *owner=nullptr;
    int subscription=0,post=0;
    bool pending=false;
    int expectedBytes=0,expectedBits=0,expectedFlags=0;
    bool used=false;
    INetworkStringTable* intercept(const char* name,int n,int bytes,int bits,int flags){
        if(!name||std::strcmp(name,"userinfo")!=0)
            RETURN_META_VALUE(MRES_IGNORED,nullptr);
        if(used||!server||!owner||META_IFACEPTR(INetworkStringTableContainer)!=server||META_RESULT_STATUS>=MRES_OVERRIDE||(n!=32&&n!=256)||!owner->beforeUserInfo(n)){
            if(owner)owner->error(used?"duplicate":n!=32?"unexpected-request":"not-ready");
            RETURN_META_VALUE(MRES_IGNORED,nullptr);
        }
        used=true;
        pending=true;
        expectedBytes=bytes;expectedBits=bits;expectedFlags=flags;
        // Already expanded requests flow unchanged. The recall keeps all remaining
        // pre and post callbacks and the original return object in the same chain.
        if(n==256)RETURN_META_VALUE(MRES_IGNORED,nullptr);
        RETURN_META_VALUE_NEWPARAMS(MRES_HANDLED,static_cast<INetworkStringTable*>(nullptr),
           &INetworkStringTableContainer::CreateStringTable,(name,256,bytes,bits,flags));
    }
    INetworkStringTable* inspect(const char* name,int n,int bytes,int bits,int flags){
        if(!pending||!name||std::strcmp(name,"userinfo")!=0)
            RETURN_META_VALUE(MRES_IGNORED,nullptr);
        pending=false;
        if(META_RESULT_STATUS>=MRES_OVERRIDE||META_IFACEPTR(INetworkStringTableContainer)!=server||
           n!=256||bytes!=expectedBytes||bits!=expectedBits||flags!=expectedFlags){
            owner->error("conflicting-create");
            RETURN_META_VALUE(MRES_IGNORED,nullptr);
        }
        INetworkStringTable* table=META_RESULT_ORIG_RET(INetworkStringTable*);
        if(!table||!table->GetTableName()||std::strcmp(table->GetTableName(),"userinfo")||
            table->GetMaxStrings()!=256||table->GetEntryBits()!=8||table->GetNumStrings()!=0||
            server->FindTable("userinfo")!=table||table->GetTableId()<0||table->GetTableId()>=server->GetNumTables()||server->GetTable(table->GetTableId())!=table)
            owner->error("engine-create-contract");
        else if(!owner->created(table))owner->error("owner-declined-table");
        RETURN_META_VALUE(MRES_IGNORED,nullptr);
    }
public:
    Creation()=default;
    Creation(const Creation&)=delete;
    Creation& operator=(const Creation&)=delete;
    bool install(INetworkStringTableContainer* sv,INetworkStringTableContainer* cl,TableOwner& sink){
        if(subscription||post||!sv||!cl||sv==cl||!g_SHPtr||sv->FindTable("userinfo")||cl->FindTable("userinfo"))return false;
        owner=&sink;server=sv;used=pending=false;
        post=SH_ADD_HOOK(INetworkStringTableContainer,CreateStringTable,sv,SH_MEMBER(this,&Creation::inspect),true);
        if(!post){owner=nullptr;server=nullptr;return false;}
        subscription=SH_ADD_HOOK(INetworkStringTableContainer,CreateStringTable,sv,
            SH_MEMBER(this,&Creation::intercept),false);
        if(!subscription)detach();
        return subscription!=0;
    }
    bool detach(){
        if(subscription&&!SH_REMOVE_HOOK_ID(subscription))return false;
        subscription=0;
        if(post&&!SH_REMOVE_HOOK_ID(post))return false;
        post=0;server=nullptr;owner=nullptr;used=pending=false;return true;
    }
    bool releaseEndedMap(){
        if(!owner||!server||!subscription||!post||pending||!used)return false;
        used=false;
        expectedBytes=expectedBits=expectedFlags=0;
        return true;
    }
    bool hit()const{return used;}
};
}
