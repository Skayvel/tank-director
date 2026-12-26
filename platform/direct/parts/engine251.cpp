// SPDX-License-Identifier: GPL-3.0-only
// The original version-locked provider is selected at build time. All six
// lookups and the movement callback use this same, prevalidated identity.
#include "identity251.h"
#include <cstring>
static TRBinding s_bound{};
static void *TR251_Selected(const char *name) {
    if(!strcmp(name,"server.dll"))return s_bound.server;
    if(!strcmp(name,"engine.dll"))return s_bound.engine;
    return nullptr;
}
extern "C" __declspec(dllexport) void *TR251_GameImage(const char *name) {
    return name ? TR251_Selected(name) : nullptr;
}
#include "capacity251.inc"
#include "validation251.inc"


#include "cold251.inc"

const char *TR251_Preflight(const TRBinding& b) {
    if(!b.tables || !b.engine || !b.server || !b.game || !b.clients || !b.sv)return "binding.missing";
    if(!layout::valid(static_cast<uint8_t *>(b.engine),b.engineSize,reinterpret_cast<uintptr_t>(b.engine)))return "engine.layout";
    if(g_createST_slot || g_qcache || g_gbc_tramp || g_server_base) return "provider.active";
    if(strstr(GetCommandLineA(),"-xpm_"))return "legacy.option";
    return TR251_Validate(static_cast<const uint8_t*>(b.engine),b.engineSize,
                          static_cast<const uint8_t*>(b.server),b.serverSize,
                          static_cast<uint32_t>(reinterpret_cast<uintptr_t>(b.server)));
}
const char *TR251_EngineStart(const TRBinding& b) {
    if(auto why=TR251_Preflight(b))return why;
    s_bound=b;
    auto tables=static_cast<void ***>(b.tables);
    g_server_base=static_cast<uint8_t *>(b.server);
    for (const auto &patch : g_patches) {
        // Preserve the native duplicate-key loop and all sound diagnostics.
        if (!strcmp(patch.module,"engine.dll") || strstr(patch.desc,"silence")) continue;
        if (!apply_patch(patch)) return patch.desc;
    }
    for (const auto &redirect : g_redirects)
        if (!apply_redirect(redirect)) return "server.redirect";
    if (!apply_allowtakedamage_guard()) return "server.damage";
    if (!apply_movement_cache_guard()) return "server.movement";
    if (!apply_querycache_size() || !g_qcache || !g_qc_heads || !g_qc_mixed) return "server.cache";
    if (!apply_bonecache_lock()) return "server.bone";
    g_createST_slot=&(*tables)[1];
    hook_vslot(g_createST_slot,reinterpret_cast<void *>(&CheckedTable),
               reinterpret_cast<void **>(&g_createST_org));
    return g_createST_org && *g_createST_slot==reinterpret_cast<void *>(&CheckedTable)
           ? nullptr : "engine.string-table";
}
