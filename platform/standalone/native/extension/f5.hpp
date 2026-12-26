// SPDX-License-Identifier: GPL-3.0-only
// F12 derived from F5. Side-effect free roster comparison.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <atomic>

namespace f5 {
constexpr int ceiling=255, strings=256, entityLimit=2048;
using Token=std::uint64_t;
constexpr int key(int slot,int cap) {
    return cap>=1 && cap<=ceiling && slot>=1 && slot<=cap ? slot-1 : -1;
}
constexpr int slot(int index,int cap) {
    return cap>=1 && cap<=ceiling && index>=0 && index<cap ? index+1 : -1;
}
enum class Error { none, inactive, changed, capacity, clock, table, data,
                   identity, duplicate, counts, host, serial, exhausted };
struct Limits {
    int activation=0, global=0, server=0, manager=0, client=0;
    bool equal() const {
        return activation>=1 && activation<=ceiling && global==activation &&
            server==activation && manager==activation && client==activation;
    }
    bool operator==(const Limits&)const=default;
};
inline bool step(double a,double b){
    return std::isfinite(a)&&std::isfinite(b)&&a>0&&b>0&&
           std::abs(a-b)<=std::max(a,b)*1e-5;
}
struct Clock {
    int tick=-1;
    double stamp=-1,interval=0;
    bool follows(Clock last)const{
        return tick>last.tick && stamp>=0 && std::isfinite(stamp) && stamp>last.stamp &&
               step(interval,interval) && (last.tick<0||step(interval,last.interval));
    }
    bool operator==(const Clock&)const=default;
};
struct Counts {
    int used=-1,pooled=-1,bots=-1,free=-1,edicts=-1;
    bool valid(int cap)const {
        return cap>=1&&cap<=ceiling&&used>=1&&used<=pooled&&pooled<=cap&&bots>=0&&
               bots<used&&edicts>cap&&edicts<=entityLimit&&free>=0&&free<=edicts-cap-1;
    }
    bool operator==(const Counts&)const=default;
};
struct Plan {
    int reserved=-1,actors=-1,goalRoom=-1; // exclude handoffs, include all rock owners
};
struct Estimate {
    int unreserved=-1,rockCost=-1,firstCost=-1,additional=-1; // -1 = unknown
};
// Same conservative estimate as F4 pool.hpp and TR251_MenuEstimate.
// The 256 here is the edict safety margin, independent of table size.
inline Estimate estimate(int cap,Counts c,Plan p){
    if(!c.valid(cap)||p.reserved<0||p.reserved>cap||p.actors<0||p.actors>entityLimit||
       p.goalRoom<0||p.goalRoom>ceiling)return {};
    constexpr int safety=256,native=6,perRockOwner=2;
    int room=std::max(0,cap-c.used-p.reserved);
    int rocks=(p.actors+1)*perRockOwner;
    int need=safety+rocks+native;
    int bound=c.free<need?0:1+(c.free-need)/(native+perRockOwner);
    return {room,rocks,need,std::min({room,bound,p.goalRoom})};
}
// Independent aggregate evidence path. Does not synthesize individual rows.
struct Summary {
    Limits limits;
    Clock time;
    int count=0,high=0,empty=0,identity=0,svPayload=0,clPayload=0;
    int svValid=0,clValid=0,svOutside=-1,clOutside=-1;
    bool consistent(Clock prev)const {
        return limits.equal()&&time.follows(prev)&&count>=1&&count<=high&&high<=limits.activation&&
            empty==limits.activation-count&&identity==count&&svPayload==count&&clPayload==count&&
            svValid==strings&&clValid==strings&&!svOutside&&!clOutside;
    }
};
struct Entry {
    int name=-1,reverse=-1,bytes=-1; // canonical decimal key, round trip, opaque length
    bool operator==(const Entry&)const=default;
};
struct Table {
    int max=0,n=0,bits=0;
    std::array<Entry,strings> entry{};
    bool shape(int capacity) const {
        // A 32-record table and a seeded 256-record table can both appear
        // on an 18-slot host. Neither is an admission or occupancy signal.
        const bool width=(max==32&&bits==5)||(max==strings&&bits==8);
        return width&&n>=capacity&&n<=max&&capacity>=1&&capacity<=ceiling;
    }
    bool operator==(const Table&)const=default;
};
struct Row {
    enum Presence { unknown,empty,present } state=unknown;
    int uid=0,smUID=0,engineUID=0,clientUID=0;
    int reverseSM=0,reverseClient=0,reverseSerial=0,edictIndex=0,entitySerial=0;
    unsigned serial=~0u;
    bool bot=false,smBot=false,clientBot=false;
    bool operator==(const Row&)const=default;
};
struct Observation {
    Limits limits;
    Clock time;
    Counts counts;
    int smPlayers=-1,local=0;
    double gameStep=0,serverStep=0;
    bool liveListen=false,distinctTables=false;
    Table sv,cl;
    std::array<Row,ceiling+1> rows{};
    bool operator==(const Observation&)const=default;
};
struct Handle {
    int index=0;
    Token generation=0,owner=0;
    bool operator==(const Handle&) const=default;
};
struct Report {
    Error error=Error::inactive;
    int badIndex=-1,active=0,high=0;
    Estimate budget;
    // No supported provider or authoritative client-init observation in this project.
    static constexpr bool canIssue=false, canAdmit=false;
};
class Book {
    struct Stored {Row row{};Token generation=0;};
    std::array<Stored,ceiling+1> saved{};
    // Handles from a different observer, including a replacement at the same address, never match.
    static Token domain(){
        static std::atomic<Token> counter{1};
        auto current=counter.load();
        while(current&&!counter.compare_exchange_weak(current,current+1)){}
        return current;
    }
    const Token owner=domain();
    Token map=0,next=1;
    int watermark=-1;
    int cap=0,hostUID=0;
    Clock last{};
    bool live=false,valid=false;
    Report state{};
    Report reject(Error e,int n=-1){
        valid=false; saved={}; state={}; state.error=e; state.badIndex=n;
        return state;
    }
public:
    Book()=default;
    Book(const Book&)=delete;
    Book& operator=(const Book&)=delete;
    // A monotonically increasing local map epoch, not a map name or a tick.
    void end(){live=false; cap=hostUID=0; last={}; watermark=-1;reject(Error::inactive);}
    bool begin(Token epoch,int activation){
        end();
        if(!owner||!epoch||epoch<=map||activation<1||activation>ceiling)return false;
        map=epoch;cap=activation;live=true;return true;
    }
    void changed(){reject(Error::changed);} // connection, disconnect, kick, lost sample
    void capacityChanged(){end();}
    Handle find(int uid)const{
        if(valid&&uid>0)for(int i=1;i<=cap;i++)
            if(saved[i].row.uid==uid)return {i,saved[i].generation,owner};
        return {};
    }
    bool get(Handle h,Row& out)const{
        out={};
        if(!valid||h.owner!=owner||key(h.index,cap)<0||!h.generation||saved[h.index].generation!=h.generation)
            return false;
        out=saved[h.index].row;
        return true;
    }
    Report status()const{return state;}
    Report reconcile(Token epoch,const Observation& a,const Observation& b,Plan plan){
        if(!live||map!=epoch||!a.liveListen)return reject(Error::inactive);
        bool fresh=a.time.tick>watermark;
        watermark=std::max({watermark,a.time.tick,b.time.tick});
        if(!(a==b))return reject(Error::changed);
        if(!a.limits.equal()||a.limits.activation!=cap){
            end(); return reject(Error::capacity);
        }
        if(!fresh||!a.time.follows(last)||!step(a.gameStep,a.time.interval)||!step(a.serverStep,a.time.interval))
            return reject(Error::clock);
        if(!a.counts.valid(cap)||a.smPlayers!=a.counts.used)return reject(Error::counts);
        if(a.local!=1)return reject(Error::host);
        if(!a.distinctTables||!a.sv.shape(cap)||!a.cl.shape(cap)||
            a.sv.max!=a.cl.max||a.sv.n!=a.cl.n||a.sv.bits!=a.cl.bits)return reject(Error::table);
        if(a.rows[0]!=Row{})return reject(Error::identity,0);
        int used=0,bots=0,high=0;
        std::array<Stored,ceiling+1> stage{};
        Token g=next;
        for(int k=0;k<strings;k++){
            const auto& s=a.sv.entry[k];const auto& c=a.cl.entry[k];
            if(k>=a.sv.n){
                if(s!=Entry{}||c!=Entry{})return reject(Error::table,k);
                if(k<ceiling&&a.rows[k+1]!=Row{})return reject(Error::identity,k+1);
                continue;
            }
            if(s.name!=k||c.name!=k||s.reverse!=k||c.reverse!=k)return reject(Error::table,k);
            int i=slot(k,cap);
            if(i<0){
                if(s.bytes||c.bytes)return reject(Error::data,k);
                if(k<ceiling&&a.rows[k+1]!=Row{})return reject(Error::identity,k+1);
                continue;
            }
            const Row& r=a.rows[i];
            if(r.state==Row::empty){
                Row empty;empty.state=Row::empty;
                if(r!=empty||s.bytes||c.bytes)return reject(Error::data,k);
                continue;
            }
            if(r.state!=Row::present||r.uid<=0||r.uid!=r.smUID||r.uid!=r.engineUID||
               r.uid!=r.clientUID||r.bot!=r.smBot||r.bot!=r.clientBot||r.edictIndex!=i||
               r.reverseSM!=i||r.reverseClient!=i)return reject(Error::identity,i);
            if(r.serial==~0u||(r.serial&255u)!=unsigned(i)||r.reverseSerial!=i)
                return reject(Error::serial,i);
            if(s.bytes!=144||c.bytes!=144)return reject(Error::data,k);
            for(int j=1;j<i;j++)if(stage[j].row.uid==r.uid)return reject(Error::duplicate,i);
            Token id=valid&&saved[i].row==r?saved[i].generation:g++;
            if(!id)return reject(Error::exhausted);
            stage[i]={r,id};++used;bots+=r.bot;high=i;
        }
        const auto& host=stage[1].row;
        if(!host.uid||host.bot||(hostUID&&hostUID!=host.uid))return reject(Error::host,1);
        if(used!=a.counts.used||bots!=a.counts.bots)return reject(Error::counts);
        saved=stage;next=g;hostUID=host.uid;last=a.time;valid=true;
        state={Error::none,-1,used,high,estimate(cap,a.counts,plan)};
        return state;
    }
};
} // namespace f5
