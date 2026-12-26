// SPDX-License-Identifier: GPL-3.0-only
// Added to the actual map owner, never to a replacement factory. The SM22
// core supplies its own manager, build count, UID lookup and serial lookup.
struct Joint final:IMetamodListener,tr263::Agreement{
    bool registered=false,activated=false,ended=false;
    edict_t* base=nullptr;
    int depth=0,manager=0,hostTicks=0,highest=0;
    host28::Ticket tickets[256]{};
    bool publish(ISmmAPI& api,ISmmPlugin& plugin){
        if(registered||!enabled())return false;
        int status=META_IFACE_FAILED;
        if(api.MetaFactory(tr263::agreementName,&status,nullptr)||status==META_IFACE_OK)return false;
        api.AddListener(&plugin,this);registered=true;
        return true;
    }
    void* OnMetamodQuery(const char* key,int* status)override{
        // Read-only acknowledgement. The observing extension must match both
        // the existing owner and its plugin id, on the same game thread.
        const bool known=key&&(!strcmp(key,tr263::agreementName)||
             (closing&&endingByLauncher&&run.done()&&!strcmp(key,"TR263_Personal_End_1")));
        bool ok=registered&&known&&
            GetCurrentThreadId()==thread&&(run.current()||(activated&&closing&&!run.retired))&&!ended&&startup.committed&&coop.attached;
        if(status)*status=ok?META_IFACE_OK:META_IFACE_FAILED;
        return ok?static_cast<tr263::Agreement*>(this):nullptr;
    }
    bool activate(void* list,int arg,int global,int managed,int built,int n)override{
        const bool local=island();
        host28::Admission proof{limit(),arg,global,managed,built,n,globals?globals->maxEntities:-1,
            registered&&run.current()&&startup.committed&&!activated&&!ended&&list&&
              globals&&globals->pEdicts==list&&globals->maxClients==global,
            run.created&&coop.attached,run.level,local,
            local&&coop.table&&early.sv->FindTable("userinfo")==coop.table&&table256(coop.table,true)};
        if(!record("event=sm-activation actual=%d global=%d argument=%d manager=%d compiled=%d edicts=%d owner=%d table=%d gameMap=%d validated=%d",
            proof.actual,global,arg,managed,built,n,int(proof.owner),int(proof.originalTables),int(proof.hasMap),int(proof.ok()))||
            !proof.ok())return false;
        base=static_cast<edict_t*>(list);depth=n;manager=managed;
        return activated=true;
    }
    bool observe(int tick,int slot,int uid,unsigned serial,int byUid,int bySerial,bool human,bool local)override{
        if(!island()||!run.current()||!activated||ended||!base||slot<1||slot>manager||slot>=depth||
           globals->pEdicts!=base||globals->maxClients!=manager||globals->tickcount!=tick||
           !tickets[slot].valid(tick,slot,uid,serial,byUid,bySerial,human,local)){
            record("event=sm-disagree tick=%d slot=%d uid=%d serial=%u byuid=%d byserial=%d human=%d local=%d",
                tick,slot,uid,serial,byUid,bySerial,int(human),int(local));return false;
        }
        auto ent=base+slot;
        auto player=early.info->GetPlayerInfo(ent);
        if(ent->IsFree()||!player||!player->IsConnected()||player->GetUserID()!=uid||
           player->IsFakeClient()==human||early.server->GetPlayerUserId(ent)!=uid)return false;
        tickets[slot]={tick,uid,serial};
        if(slot>highest)highest=slot;
        if(slot==1)++hostTicks;
        if(hostTicks<=126 && (slot==1||slot>=19))
            return record("event=sm-slot tick=%d slot=%d uid=%d serial=%u human=%d local=%d hp=%d team=%d living=%d",
                 tick,slot,uid,serial,int(human),int(local),player->GetHealth(),player->GetTeamIndex(),int(!player->IsDead()));
        return true;
    }
    void departed(int slot,unsigned serial)override{
        if(slot<1||slot>manager||thread!=GetCurrentThreadId())return;
        tickets[slot].release(serial);
    }
    void endMap()override{
        if(activated&&!ended){
            ended=true;
            record("event=sm-end manager=%d highest=%d hostTicks=%d",manager,highest,hostTicks);
            base=nullptr;
            retireIfClosed();
        }
    }
    void clearMap(){
        base=nullptr;depth=manager=hostTicks=highest=0;
        activated=false;ended=false;
        for(auto& t:tickets)t=host28::Ticket{};
    }
    bool matches(edict_t* p,int arg,int count)const{
        return !ended&&activated&&p==base&&manager==arg&&count==depth;
    }
} joint;
