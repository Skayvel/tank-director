// SPDX-License-Identifier: GPL-3.0-or-later

// Local compatibility adapter for the exact engine selected by TR251_Bind.
// IServer provides readers only. Use the engine's own SetMaxClients operation
// once before Host_NewGame. Never assign maxClients, globals, or client vectors.
#include <iserver.h>
#include <icvar.h>
#include <networkstringtabledefs.h>
#include "startup251.h"
#include "layout251.h"
#include <cstdlib>
static tr::Startup startup;
static bool tableReady;
static INetworkStringTable *userTable;
struct ColdServer {
    uint8_t *base=static_cast<uint8_t *>(s_bound.engine);
    uint8_t *object=base+layout::server;
    IServer *api=reinterpret_cast<IServer *>(object);
    bool bound() const {
        return layout::valid(base,s_bound.engineSize,reinterpret_cast<uintptr_t>(base)) &&
               *reinterpret_cast<uint8_t **>(object)==base+layout::vtable;
    }
    int capacity() const { return api->GetMaxClients(); }
    int minimum() const { return *reinterpret_cast<int *>(object+layout::lower); }
    int upper() const { return *reinterpret_cast<int *>(object+layout::upper); }
    int connected() const { return api->GetNumClients(); }
    int count() const { return api->GetClientCount(); }
    bool active() const { return api->IsActive() || api->IsLoading(); }
    void setUpper(int value) { *reinterpret_cast<int *>(object+layout::upper)=value; }
    void set(int value) {
        using Setter=void (__thiscall *)(void *,int);
        auto setter=reinterpret_cast<Setter>(base+layout::setter);
        setter(object,value);
    }
};
bool TR251_Stock(int lo,int hi,int def) { return startup.observe({lo,hi,def}); }
bool TR251_Matches(int globals,bool requireTable) {
    ColdServer sv;
    return startup.matches(sv,globals) && (!requireTable || (tableReady && userTable &&
           static_cast<INetworkStringTableContainer *>(s_bound.tables)->FindTable("userinfo")==userTable &&
           userTable->GetMaxStrings()==256 && userTable->GetNumStrings()==256));
}
static int target;
static void AllocateCold(const CCommand &args) {
    if (startup.committed) {
        Msg("[TR251d] stage=allocate rejected=already-committed unchanged=1\n");
        return;
    }
    ColdServer sv;
    auto why=args.ArgC()==1 && !tableReady ? startup.allocate(sv,target) : "arguments-or-late";
    if (why) {
        Msg("[TR251d] stage=allocate rejected=%s requested=%d discard=124\n",why,target);
        std::_Exit(124);
    }
    Msg("[TR251d] stage=allocate stock=18 physical=%d allocated=%d connected=%d awaiting=map\n",
        sv.capacity(),sv.count(),sv.connected());
}
static ICvar *registry;
static const char commandName[]="tr251_allocate";
ConCommandBase *TR251_Command(TRFactory ef,int profile) {
    registry=static_cast<ICvar *>(ef(CVAR_INTERFACE_VERSION,nullptr));
    if (!registry || registry->FindCommandBase(commandName)) return nullptr;
    target=profile;
    static ConCommand cmd(commandName,AllocateCold,"Tank Run managed cold start only",FCVAR_GAMEDLL|FCVAR_DONTRECORD);
    return &cmd;
}
bool TR251_Registered(ConCommandBase *cmd) {
    return registry && registry->FindCommandBase(commandName)==cmd;
}
static void *__fastcall CheckedTable(void *self,void *,const char *name,int maximum,int size,int bits,int flags) {
    if (!name || strcmp(name,"userinfo")) return g_createST_org(self,name,maximum,size,bits,flags);
    tableReady=false;
    userTable=nullptr;
    ColdServer sv;
    if (!startup.matches(sv,target) || (maximum!=32 && maximum!=256)) {
        Msg("[TR251d] stage=userinfo rejected=capacity-or-source maximum=%d discard=123\n",maximum);
        std::_Exit(123);
    }
    userTable=static_cast<INetworkStringTable *>(g_createST_org(self,name,256,size,bits,flags));
    if (!tr::fill(userTable)) {
        Msg("[TR251d] stage=userinfo rejected=index-or-size discard=123\n");
        std::_Exit(123);
    }
    tableReady=true;
    Msg("[TR251d] stage=userinfo verified=256 first=0 last=255 physical=%d\n",sv.capacity());
    return userTable;
}
void TR251_ResetTable(){tableReady=false; userTable=nullptr;}
