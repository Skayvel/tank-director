// SPDX-License-Identifier: GPL-3.0-or-later
// Only an observed death can authorize a kick. A ticket is bound to the
// post-death epoch and invalidated on spawn, transfer, round or map change.
enum struct TR_Retirement
{
    int uid;
    int serial;
    int life;
    int afterTick;
    bool forced;
}

TR_Retirement g_Retiring[MAXPLAYERS + 1];
int g_KickSerial[MAXPLAYERS + 1];

void TR_CancelRetirement(int client)
{
    g_ForceRetirement[client] = false;
    if (g_Retiring[client].uid)
    {
        TR_BaitRockClearDeferredKickForUser(g_Retiring[client].uid);
        g_Retiring[client].uid = 0;
        g_RetiringCount--;
    }
}

void TR_BaitRockClearAllDeferredKicks()
{
    for (int i = 1; i <= MAXPLAYERS; i++)
    {
        g_Retiring[i].uid = 0;
        g_ForceRetirement[i] = false;
        g_KickSerial[i] = 0;
    }
    g_KickDisconnects = g_KicksRequested = g_RetiringCount = g_iDeferredTankKickCount = 0;
}

// Dense set. Removing one projectile never queues an owner-wide action.
void TR_RemovePin(int i)
{
    int tail = --g_iDeferredTankKickCount;
    if (i != tail) g_DeferredTankKicks[i] = g_DeferredTankKicks[tail];
}

void TR_BaitRockClearDeferredKickForUser(int userid)
{
    for (int i = g_iDeferredTankKickCount - 1; i >= 0; i--)
        if (g_DeferredTankKicks[i].userid == userid) TR_RemovePin(i);
}

bool TR_BaitRockHasDeferredKick(int userid)
{
    for (int i = 0; i < g_iDeferredTankKickCount; i++)
        if (g_DeferredTankKicks[i].userid == userid) return true;
    return false;
}

void TR_BaitRockAddDeferredKick(int userid, int rockRef, float expireTime)
{
    if (userid <= 0 || rockRef == 0 || rockRef == INVALID_ENT_REFERENCE) return;
    int rock = EntRefToEntIndex(rockRef);
    if (rock <= MaxClients || !IsValidEntity(rock)) return;
    for (int i = 0; i < g_iDeferredTankKickCount; i++)
        if (g_DeferredTankKicks[i].rockRef == rockRef && g_DeferredTankKicks[i].userid == userid) return;
    if (g_iDeferredTankKickCount == sizeof(g_DeferredTankKicks))
    {
        // Do not evict a live pin. Leave the owner to the engine.
        int client = GetClientOfUserId(userid);
        if (client > 0) TR_CancelRetirement(client);
        LogError("Tank retirement table full userid=%d", userid);
        return;
    }
    int i = g_iDeferredTankKickCount++;
    g_DeferredTankKicks[i].userid = userid;
    g_DeferredTankKicks[i].rockRef = rockRef;
    g_DeferredTankKicks[i].expireTime = expireTime;
    g_iStatBaitRockDeferredKicks++;
}

void TR_BaitRockOnRockFinished(int rock, const char[] source)
{
    if (!g_iDeferredTankKickCount || rock <= MaxClients || !IsValidEntity(rock)) return;
    int ref = EntIndexToEntRef(rock);
    for (int i = g_iDeferredTankKickCount - 1; i >= 0; i--)
    {
        if (g_DeferredTankKicks[i].rockRef != ref) continue;
        int uid = g_DeferredTankKicks[i].userid;
        TR_RemovePin(i);
        int client = GetClientOfUserId(uid);
        if (client && g_Retiring[client].uid == uid) g_Retiring[client].afterTick = GetGameTickCount();
        TR_LogEvent("原石释放 %s userid=%d rockRef=%d", source, uid, ref);
    }
}

void TR_ObserveTankDeath(int client)
{
    int uid = GetClientUserId(client);
    if (g_TCConflict || uid <= 0 || g_Retiring[client].uid || g_bRoundEnded || g_bMapEnding || !TR_FeatureEnabled()) return;
    if (!g_ForceRetirement[client] && !TR_FastSlotReclaimActive()
        && !(TR_ManagedCapacityActive() && !TC_ManagedMode())) return;

    g_Retiring[client].uid = uid;
    g_Retiring[client].serial = GetClientSerial(client);
    g_Retiring[client].life = g_RockClientLife[client] + 1; // death advances life immediately below in caller
    g_Retiring[client].afterTick = GetGameTickCount();
    g_Retiring[client].forced = g_ForceRetirement[client];
    g_RetiringCount++;

    float deadline = GetGameTime() + TR_BAIT_ROCK_DEFER_KICK_TTL;
    TR_GuardedRocks(client, deadline);
    // Script-created projectiles can lack a Release Post. Only pin the exact
    // current handle. This scan does not create a throw, target or penalty.
    int rock = -1;
    while ((rock = FindEntityByClassname(rock, "tank_rock")) != -1)
        if (TR_BaitRockGetThrower(rock) == client)
            TR_BaitRockAddDeferredKick(uid, EntIndexToEntRef(rock), deadline);
}

void TR_BaitRockPollDeferredKicks()
{
    if ((!g_RetiringCount && !g_iDeferredTankKickCount) || g_bMapEnding || g_bRoundEnded) return;
    float now = GetGameTime();
    int tick = GetGameTickCount();
    for (int i = g_iDeferredTankKickCount - 1; i >= 0; i--)
    {
        int ref = g_DeferredTankKicks[i].rockRef;
        if (GetClientOfUserId(g_DeferredTankKicks[i].userid) > 0
            && now < g_DeferredTankKicks[i].expireTime && EntRefToEntIndex(ref) > MaxClients) continue;
        TR_LogEvent("原石轮询释放 userid=%d ref=%d timeout=%d", g_DeferredTankKicks[i].userid,
            ref, now >= g_DeferredTankKicks[i].expireTime);
        TR_RemovePin(i);
    }
    for (int i = 1; i <= MaxClients && g_RetiringCount; i++)
    {
        int uid = g_Retiring[i].uid;
        if (!uid || tick <= g_Retiring[i].afterTick) continue;
        if (g_Retiring[i].life != g_RockClientLife[i] || GetClientOfUserId(uid) != i
            || GetClientFromSerial(g_Retiring[i].serial) != i || !IsClientInGame(i)
            || !IsFakeClient(i) || IsPlayerAlive(i) || GetClientTeam(i) != 3
            || GetEntProp(i, Prop_Send, "m_zombieClass") != 8 || IsClientInKickQueue(i) || !TR_FeatureEnabled())
        {
            TR_CancelRetirement(i);
            continue;
        }
        if (TR_BaitRockHasDeferredKick(uid)) continue;
        if (!g_Retiring[i].forced && !TR_FastSlotReclaimActive()
            && (!TR_ManagedCapacityActive() || !g_bSessionReady || TC_ManagedMode() || TR_FreeNativeSlots() > 0))
        {
            TR_CancelRetirement(i);
            continue;
        }
        g_KickSerial[i] = g_Retiring[i].serial;
        TR_CancelRetirement(i);
        g_KicksRequested++;
        TR_LogEvent("死亡 AI 请求退场 userid=%d serial=%d tick=%d", uid, g_KickSerial[i], tick);
        KickClient(i, "Tank Run: retired AI Tank");
    }
}
