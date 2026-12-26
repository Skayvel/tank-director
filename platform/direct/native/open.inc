// SPDX-License-Identifier: GPL-3.0-only
// Optional game features are bound only for this single, empty local Listen session.
// The static upstream code is used only via this verified, fixed-size game build.
bool startLab(const Identity& check,const versions26::Readiness& versions,const MODULEINFO& clientInfo){
    if(closing||!island()||!enabled()||id||!vetoId||!check.verified||!versions.accepted()||
        !entry.saved.same(check.ids)||!check.cold.eligible()||!phase.consumed||phase.failed||
        early.client->IsConnected()||early.client->IsInGame()||globals->maxClients!=0||
        !early.info||early.info->GetGlobalVars()!=globals||early.sv->GetNumTables()||early.cl->GetNumTables()||
        !s_bound.engine||!s_bound.server||s_bound.tables!=early.sv||early.server->IsMapValid(host27::course)<=0||
        TR251_Preflight(s_bound))return finish("local-readiness");
    ColdServer game;
    if(!game.bound()||game.active()||game.capacity()!=18||game.minimum()!=18||game.upper()!=18||
        game.connected()||game.count()||!startup.observe(entry.profile.stock))return finish("stock");
    if(!coop.install())return finish("table-subscription");
    if(!record("event=prepare game=1 officialMap=1 cold=1 creator=server"))return finish("log");
    if(TR251_EngineStart(s_bound))return finish("game-initialization");
    if(!record("event=provider game=1 table=shared-owner"))return finish("log");
    // Only the six original, release-pinned compatibility entries may participate.
    // No module resolution, configuration, output or threading from the standalone tool.
    static_assert(sizeof(local27::g_patches)/sizeof(local27::g_patches[0])==6);
    unsigned seen=0;
    for(auto& mode:local27::g_patches){
        const auto& want=versions26::build26770943[seen];
        if(strcmp(mode.module,want.client?"client.dll":"engine.dll")||mode.rva!=want.start||
            mode.nbytes!=want.length||memcmp(mode.expect,want.original,want.length))return finish("unknown-client-build");
        auto owner=want.client?clientInfo.lpBaseOfDll:s_bound.engine;
        const auto extent=want.client?clientInfo.SizeOfImage:s_bound.engineSize;
        if(!want.known(static_cast<const uint8_t*>(owner),extent))return finish("incompatible-client");
        ++seen;
    }
    unsigned completed=0;
    for(auto& mode:local27::g_patches){
        const auto& want=versions26::build26770943[completed];
        auto owner=static_cast<uint8_t*>(want.client?clientInfo.lpBaseOfDll:s_bound.engine);
        if(!local27::apply_patch(mode,owner)||memcmp(owner+want.start,mode.repl,want.length))
            return finish("client-initialization");
        ++completed;
    }
    if(!record("event=client-ready options=%u original=%u thread=main",completed,seen))return finish("log");
    if(!enabled()||!island()||early.client->IsConnected()||early.client->IsInGame()||globals->maxClients||
       early.sv->GetNumTables()||early.cl->GetNumTables()||phase.mapStarted)return finish("late");
    const char* why=startup.allocate(game,host27::Goal);
    if(why){record("event=refused stage=startup reason=%s",why);return finish("capacity");}
    const bool permit=run.arm({versions.accepted(),!game.connected()&&!game.count()&&!game.active(),
        startup.matches(game,host27::Goal),completed==6,island()&&enabled(),coop.attached,int(seen),
        game.capacity(),game.minimum(),game.upper(),game.count()});
    if(!record("event=before-map server=%d client=%d global=%d pool=%d used=%d allowed=%d",
        game.capacity(),early.client->GetMaxClients(),globals->maxClients,game.count(),game.connected(),int(permit))||
        !permit)return finish("before-map");
    if(!record("event=select profile=direct slots=255 autoMap=0"))return finish("log");
    early.server->ServerCommand("echo [TankRun255] Ready - choose a local Tank Run map\n");
    return true;
}
