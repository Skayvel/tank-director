// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "snapshot.hpp"
#include <cstdio>
namespace tr263 {
struct Roster: Snapshot {
    enum Fault:unsigned {Shape=1,Clock=2,Tables=4,Host=8,Presence=16,Keys=32,Payload=64,
         User=128,Fake=256,Reverse=512,Duplicate=1024,Generation=2048};
    unsigned flags=0;
    int first=0,both=0,empty=0,unusedData=0,identity=0,rawSame=0,rawDifferent=0;
    bool shared=false;
    void fail(unsigned bit,int i=0){flags|=bit;if(!first&&i)first=i;}
    template<class Table,class Container> static bool holder(Container* c,Table* t){
        if(!c||!t||!t->GetTableName()||strcmp(t->GetTableName(),"userinfo"))return false;
        const int id=t->GetTableId();
        return id>=0&&id<c->GetNumTables()&&c->GetTable(id)==t&&c->FindTable("userinfo")==t;
    }
    template<class Table,class Container,class Client,class Server>
    bool refresh(Table* sv,Table* cl,Container* sc,Container* cc,Client* client,Server& server,
                 int cap,int tick,float stamp,int human){
        flags=0;first=both=empty=unusedData=identity=rawSame=rawDifferent=0;
        shared=sv&&sv==cl;
        if(!sv||!cl||!client||cap<1||cap>255||client->GetMaxClients()!=cap||
            sv->GetMaxStrings()!=256||cl->GetMaxStrings()!=256||
            sv->GetEntryBits()!=8||cl->GetEntryBits()!=8||
            sv->GetNumStrings()!=cl->GetNumStrings()||sv->GetNumStrings()<cap||
            sv->GetNumStrings()>256)fail(Shape);
        if(!std::isfinite(stamp)||stamp<0||tick<0||stamp<=timestamp||tick<=lastTick)fail(Clock);
        if(!sc||!cc||sc==cc||!holder(sc,sv)||!holder(cc,cl))fail(Tables);
        if(!client||client->GetLocalPlayer()!=1||human<=0)fail(Host);
        if(flags)return false;
        unsigned gen=next;int high=0;
        Person temp[256]{};
        for(int i=1;i<=cap;i++){
            int uid=0;bool fake=false;
            const bool inServer=server.read(i,uid,fake);
            player_info_t native{};
            const bool inClient=client->GetPlayerInfo(i,&native);
            int a=-1,b=-1;
            const auto x=sv->GetStringUserData(i-1,&a);
            const auto y=cl->GetStringUserData(i-1,&b);
            if(!inServer&&!inClient){++empty;if(x||y)++unusedData;continue;}
            if(inServer!=inClient){fail(Presence,i);continue;}
            ++both;
            auto k=sv->GetString(i-1),l=cl->GetString(i-1);
            if(!k||!l||strcmp(k,l)||sv->FindStringIndex(k)!=i-1||cl->FindStringIndex(l)!=i-1)
                fail(Keys,i);
            if(!x||!y||a!=sizeof(player_info_t)||b!=sizeof(player_info_t))fail(Payload,i);
            else{
                // Opaque network payload. Compare byte equality only. Never decode, retain or log it.
                if(!std::memcmp(x,y,sizeof(player_info_t)))++rawSame;else ++rawDifferent;
            }
            if(uid<=0||uid!=native.userID){fail(User,i);continue;}
            if(fake!=native.fakeplayer)fail(Fake,i);
            if(client->GetPlayerForUserID(uid)!=i)fail(Reverse,i);
            for(int j=1;j<i;j++)if(temp[j].uid==uid)fail(Duplicate,i);
            ++identity;
            if(people[i].uid==uid&&people[i].fake==fake)temp[i]=people[i];
            else if(!gen)fail(Generation,i);
            else temp[i]={uid,gen++,fake};
            high=i;
        }
        if(temp[1].uid!=human||temp[1].fake)fail(Host,1);
        if(flags||identity!=both)return false;
        std::memcpy(people,temp,sizeof temp);next=gen;highest=high;active=identity;lastTick=tick;timestamp=stamp;
        return true;
    }
};
}