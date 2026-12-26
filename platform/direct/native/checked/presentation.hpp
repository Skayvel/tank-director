// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include "endpoint_link_sdk.hpp"
#include "capacity.hpp"
#include "roster4.hpp"
namespace tr263 {
// VClient016 is an identity check only. Never call 015 methods through this pointer.
struct ClientApis {
    void *base=nullptr;
    IClientEntityList *list=nullptr;
    template<class Factory> bool resolve(Factory factory){
        if(!factory||base||list)return false;
        auto stable=[factory](const char* key)->void*{
            int a=-1,b=-1;
            auto p=factory(key,&a);
            auto q=factory(key,&b);
            return p&&p==q&&a==0&&b==0?p:nullptr;
        };
        void* v=stable("VClient016");
        if(!v)return false;
        auto e=static_cast<IClientEntityList*>(stable(VCLIENTENTITYLIST_INTERFACE_VERSION));
        if(!e||v==e)return false;
        base=v;list=e;return true;
    }
    explicit operator bool()const{return base&&list;}
};
}
namespace listen263 {
template<class Client> bool received(Client* client,const Id& id,int max){
    if(!client||max<1||max>255||id.slot<1||id.slot>max||id.uid<1||
       !client->IsConnected()||!client->IsInGame()||client->GetMaxClients()!=max||
       client->GetPlayerForUserID(id.uid)!=id.slot)return false;
    player_info_t info{};
    return client->GetPlayerInfo(id.slot,&info)&&info.userID==id.uid&&info.fakeplayer!=id.human;
}
}

