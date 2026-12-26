// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
namespace tr263 {
// Gameplay-side mirror only. Persist ephemeral slot identities, not names or network IDs.
struct Person {int uid=0;unsigned generation=0;bool fake=false;};
struct Snapshot {
    Person people[256]{};
    float timestamp=-1;
    int lastTick=-1;
    unsigned next=1;
    int active=0,highest=0;
    void clear(){for(auto& p:people)p={};timestamp=-1;lastTick=-1;active=highest=0;}
    template<class Table,class Client>
    bool update(Table* sv,Table* cl,Client* client,int cap,int tick,float stamp){
        if(!sv||!cl||!client||cap<1||cap>255||client->GetMaxClients()!=cap||
            sv==cl||sv->GetMaxStrings()!=256||cl->GetMaxStrings()!=256||
            sv->GetEntryBits()!=8||cl->GetEntryBits()!=8||
            sv->GetNumStrings()!=cl->GetNumStrings()||sv->GetNumStrings()<cap||
            sv->GetNumStrings()>256||!std::isfinite(stamp)||stamp<0||tick<0||
            tick<=lastTick||stamp<=timestamp)return false;
        Person temp[256]{};int total=0,high=0;
        unsigned generation=next;
        for(int i=1;i<=cap;i++){
            int a=-1,b=-1;
            auto va=sv->GetStringUserData(i-1,&a);
            auto vb=cl->GetStringUserData(i-1,&b);
            if(!va&&!vb)continue;
            if(!va||!vb||a!=sizeof(player_info_t)||b!=sizeof(player_info_t))return false;
            player_info_t x{},y{};
            std::memcpy(&x,va,sizeof x);std::memcpy(&y,vb,sizeof y);
            if(x.userID<=0||x.userID!=y.userID||x.fakeplayer!=y.fakeplayer||
                client->GetPlayerForUserID(x.userID)!=i)return false;
            for(int j=1;j<i;j++)if(temp[j].uid==x.userID)return false;
            if(people[i].uid==x.userID&&people[i].fake==x.fakeplayer)temp[i]=people[i];
            else {if(!generation)return false;temp[i]={x.userID,generation++,x.fakeplayer};}
            ++total;high=i;
        }
        int me=client->GetLocalPlayer();
        if(me!=1||!temp[1].uid||temp[1].fake)return false;
        std::memcpy(people,temp,sizeof temp);next=generation;
        timestamp=stamp;lastTick=tick;active=total;highest=high;
        return true;
    }
};
}
