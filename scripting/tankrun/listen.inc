// SPDX-License-Identifier: GPL-3.0-or-later
#if !defined TR_STANDARD
#if MAXPLAYERS != 255
#error personal 255 needs SM 255
#endif
native int TR263_CurrentCapacity();
#endif

// Retire only bots confirmed in this round. Player serial and userid must
// still agree and an outstanding projectile always wins over cleanup.
bool g_TR263Lost;
int g_TR263Issued[MAXPLAYERS + 1], g_TR263Uid[MAXPLAYERS + 1];
int g_TR263Round;
void TR263_TrackIssued(int tank)
{
    g_TR263Issued[tank] = GetClientSerial(tank);
    g_TR263Uid[tank] = GetClientUserId(tank);
}
void TR263_Forget(int slot)
{
    g_TR263Issued[slot] = 0;
    g_TR263Uid[slot] = 0;
}
void TR263_NextRound()
{
    g_TR263Round++;
    for (int slot = 1; slot <= MaxClients; slot++)
        TR263_Forget(slot);
}
public Action TR263_RetireWave(Handle timer, any round)
{
    if (round != g_TR263Round || !g_bRoundEnded || g_bMapEnding || !g_TR263Lost || !TR251_Ready())
        return Plugin_Stop;
    int queued, protectedCount;
#if defined TR_STANDARD
    int firstSlot = 1;
#else
    int firstSlot = 2;
#endif
    for (int slot = firstSlot; slot <= MaxClients; slot++)
    {
        int serial = g_TR263Issued[slot];
        int uid = g_TR263Uid[slot];
        if (!serial || uid <= 0 || GetClientFromSerial(serial) != slot || GetClientOfUserId(uid) != slot
            || !IsClientInGame(slot) || !IsFakeClient(slot) || GetClientTeam(slot) != 3
            || GetEntProp(slot, Prop_Send, "m_zombieClass") != 8 || IsClientInKickQueue(slot))
            continue;
        int rock = -1;
        while ((rock = FindEntityByClassname(rock, "tank_rock")) != -1)
        {
            if (TR_BaitRockGetThrower(rock) == slot)
                break;
        }
        if (rock != -1 || TR_BaitRockHasDeferredKick(uid))
        {
            protectedCount++;
            continue;
        }
        TR263_Forget(slot);
        KickClient(slot, "Tank Run: wave ended");
        queued++;
    }
    TR_Audit("wave_retire tick=%d queued=%d protected=%d", GetGameTickCount(), queued, protectedCount);
    return Plugin_Stop;
}
void TR263_RoundState(bool lost)
{
    if (!lost)
    {
        TR263_NextRound();
        g_TR263Lost = false;
        return;
    }
    if (g_TR263Lost || g_bMapEnding || !TR251_Ready())
        return;
    g_TR263Lost = true;
    TR_Audit("wave_end tick=%d epoch=%d", GetGameTickCount(), g_TR263Round);
    CreateTimer(0.75, TR263_RetireWave, g_TR263Round, TIMER_FLAG_NO_MAPCHANGE);
}

bool g_TR251Active;
int g_TR251Actual;

#if defined TR_STANDARD
bool TR_LocalProfile()
{
    return GetEngineVersion() == Engine_Left4Dead2 && !FindCommandLineParam("-tr263_f12")
        && !FindCommandLineParam("-tr263_f3") && !FindCommandLineParam("-tr251_managed")
        && !FindCommandLineParam("-tr_native_slots");
}

bool TR251_Sync()
{
    if (TR_LocalProfile() && MaxClients >= 0 && MaxClients <= 32 && MaxClients <= MAXPLAYERS) return true;
    SetFailState("Tank Run Standard requires ordinary slots (1..32)");
    return false;
}

bool TR251_Activate()
{
    g_TR251Active = false;
    if (!TR251_Sync() || MaxClients < 1) return false;
    g_TR251Actual = MaxClients;
    g_SettingsRead = false;
    g_TR251Active = true;
    return true;
}

bool TR251_Ready()
{
    return g_TR251Active && g_TR251Actual == MaxClients && MaxClients > 0 && MaxClients <= 32;
}
#else
bool TR_LocalProfile()
{
    return FindCommandLineParam("-tr263_f3") && FindCommandLineParam("-tr263_f12")
        && FindCommandLineParam("-insecure") && !IsDedicatedServer() && GetEngineVersion() == Engine_Left4Dead2
        && !FindCommandLineParam("-tr251_managed") && !FindCommandLineParam("-tr_native_slots")
        && !FindCommandLineParam("-tr_tick") && !FindCommandLineParam("-tr244_lab")
        && !FindCommandLineParam("-tr_solo_full");
}

bool TR251_Sync()
{
    if (!TR_LocalProfile() || (MaxClients != 0 && MaxClients != 255) || MaxClients > MAXPLAYERS)
    {
        SetFailState("TR251f Listen requires personal 255 capacity, got %d", MaxClients);
        return false;
    }
    return true;
}

bool TR251_Activate()
{
    g_TR251Active = false;
    if (!TR251_Sync()) return false;
    int table = FindStringTable("userinfo");
    float dt = GetTickInterval();
    if (MaxClients != 255 || TR263_CurrentCapacity() != MaxClients || table < 0
        || GetStringTableNumStrings(table) != 256 || GetStringTableMaxStrings(table) != 256
        || !(dt > 0.0 && dt <= 0.1))
    {
        SetFailState("TR263 personal 255 capacity, userinfo or tick disagreement");
        return false;
    }
    g_TR251Actual = MaxClients;
    g_SettingsRead = false;
    g_TR251Active = true;
    return true;
}

bool TR251_Ready()
{
    if (!g_TR251Active || TR263_CurrentCapacity() != MaxClients) return false;
    float dt = GetTickInterval();
    return dt > 0.0 && dt <= 0.1 && g_TR251Actual == MaxClients && !IsDedicatedServer();
}

#endif

bool TR_LocalHost(int client)
{
#if defined TR_STANDARD
    // 专服由调用处复核对应的 SourceMod 管理权限。客户端身份仍需有效。
    if (IsDedicatedServer())
        return TR251_Ready() && TR_ClientIdentity(client) && !IsFakeClient(client);
#endif
    // SM assumes slot one for listen command access. Additionally verify
    // endpoint and current slot/serial/userid, including on menu callbacks.
    if (!TR251_Ready() || client != 1 || !TR_ClientIdentity(client) || IsFakeClient(client))
        return false;
    char addr[64];
    return GetClientIP(client, addr, sizeof(addr), true)
        && (StrEqual(addr, "127.0.0.1") || StrEqual(addr, "loopback", false));
}
