// SPDX-License-Identifier: GPL-3.0-or-later
// Native admission for the dedicated Windows stack. Never index PlayerResource.
int TR_NativeGate()
{
    if (!TR251_Ready()) return 6;
    char mode[64];
    TR_GetMode(mode, sizeof(mode));
    if (MaxClients > 255 || MaxClients > MAXPLAYERS || !IsDedicatedServer() || !StrEqual(mode, "tankrun", false)
        || GetCommandLineParamInt("-tr_native_slots") != MaxClients
        || !TR_HasNative("L4D2_SpawnTank") || !TR_HasNative("L4D_GetServerOS") || L4D_GetServerOS() != 0) return 1;
    if (FindCommandLineParam("-tr_tick_only") || FindCommandLineParam("-tickrate") || FindCommandLineParam("-tr_engine32")
        || FindCommandLineParam("-tr_engine31")) return 2;
    if (FindConVar("sv_setmax") != null || FindCommandLineParam("-xpm_tickrate")
        || FindConVar("nff_enable") != null) return 3;
    int target = GetCommandLineParamInt("-tr_tick", 100);
    if (target != 30 && target != 100 && target != 128) return 2;
    float step = GetTickInterval();
    if (!(step > 0.0 && FloatAbs(1.0 / step - float(target)) <= 0.5)) return 5;
    int table = FindStringTable("userinfo");
    if (table < 0 || GetStringTableMaxStrings(table) < MaxClients
        || GetStringTableNumStrings(table) < MaxClients) return 4;
    return 0;
}

int g_BatchRequested, g_BatchSent, g_BatchBudget, g_BatchOwner, g_BatchWait;
int g_BatchId, g_BatchFirstTick, g_BatchAccepted, g_BatchWaitUid;

void TR_LogDifficulty(int client, bool toFile)
{
    char actual[48] = "unknown";
    ConVar difficulty = FindConVar("z_difficulty");
    if (difficulty != null) difficulty.GetString(actual, sizeof(actual));
    if (toFile) TR_Audit("native_map epoch=%d difficulty=%s", g_NativeMapEpoch, actual);
    else ReplyToCommand(client, "[TankNative] difficulty=%s log_events=%d debug=%d trace_events=%d",
        actual, g_cvLogEvents.BoolValue, g_cvDebug.BoolValue, TR_Tracing());
}

void TR_ReportNativeGate(int client)
{
    TR_LogDifficulty(client, false);
    ReplyToCommand(client, "[TankNative] roster=%d solo_requested=%d solo_active=%d nominal_target=%d",
        TR_NativeRosterReady(), TR_SoloRequested(), TR_SoloFull(), GetCommandLineParamInt("-tr_tick", 100));
    ReplyToCommand(client, "[TankNative] player_hurt peer=%d survivor=%d counter=%d batch_id=%d budget=%d",
        g_PeerHurt, g_SurvivorHurt, g_CounterHurt, g_BatchId, g_BatchBudget);
    ReplyToCommand(client, "[TankNative] infected_guard=%d blocked=%d rocks=%d goal=%d limit=%d live=%d free=%d auto=%d active_request=%d accepted=%d confirmed=%d",
        g_cvInfectedGuard.BoolValue, g_InfectedBlocked, g_InfectedRockBlocked, g_cvAutoLimit.IntValue,
        TR_FrontEffectiveLimit(), TR_FrontTankCount(), TR_FreeNativeSlots(), g_bAutoRunning, g_BatchRequested, g_BatchAccepted, g_BatchSent);
    ReplyToCommand(client, "[TankNative] gate=%d slots=%d/%d reserved=%d batch_size=%d tick=%.3f",
        TR_NativeGate(), GetClientCount(false), MaxClients, TR_ReservedTankSlots(), TR_BatchSize(), GetTickInterval() > 0.0 ? 1.0 / GetTickInterval() : 0.0);
}

int g_ExitSerial;

int TR_SoloRequested()
{
    // Some 7260 builds return the argument index despite the bool declaration.
    return view_as<int>(FindCommandLineParam("-tr_solo_full")) != 0 ? 1 : 0;
}

// Explicit one-person cold profile only. A spectator, second human,
// connecting client or active seat transition restores the reserve.
bool TR_SoloFull()
{
    if (MaxClients <= 32 || !FindCommandLineParam("-tr_solo_full")
        || TR_NativeGate() || !g_bHumanLeftStart || HS_HandoffInProgress()
        || !TR_LeadEligible(GetClientFromSerial(g_ExitSerial))) return false;
    int leaders;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!IsClientConnected(i)) continue;
        if (!TR_ClientIdentity(i)) return false;
        if (TR_LeadEligible(i)) leaders++;
        else if (!IsFakeClient(i) || GetClientTeam(i) != 3) return false;
    }
    return leaders == 1;
}

bool TR_ClientIdentity(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client) || IsClientInKickQueue(client)) return false;
    int uid = GetClientUserId(client);
    int serial = GetClientSerial(client);
    return uid > 0 && serial != -1 && serial != 0 && GetClientOfUserId(uid) == client && GetClientFromSerial(serial) == client;
}

bool TR_LeadEligible(int client)
{
    if (!TR_IsSurvivor(client) || !TR_ClientIdentity(client)) return false;
#if defined TR_LAB_244
    return IsFakeClient(client) && FindCommandLineParam("-tr244_lab");
#else
    return !IsFakeClient(client);
#endif
}

bool TR_HasLeader()
{
#if defined TR_LAB_244
    for (int i = 1; i <= MaxClients; i++)
        if (IsClientConnected(i) && !IsFakeClient(i)) return false;
#endif
    for (int i = 1; i <= MaxClients; i++)
        if (TR_LeadEligible(i)) return true;
    return false;
}

int TR_BatchSize()
{
    // Raw server cfg edits also need validation. Never trust a prefix conversion.
    char raw[64];
    float n;
    g_cvBatch.GetString(raw, sizeof(raw));
    if (strlen(raw) >= sizeof(raw)-1 || !TR_Number(raw, n, true) || n < 1.0
        || RoundToNearest(n) != g_cvBatch.IntValue) return 0;
    return g_cvBatch.IntValue;
}

// Only the search itself may report a transient miss, before any native call.
bool g_LeadSearchEmpty;
int g_BatchMisses, g_BatchConsecutive, g_BatchRetries, g_BatchExit;
float g_BatchStarted, g_BatchRetryAt;
int g_BatchMissFree, g_BatchMissRoom, g_BatchMissGoal;
int g_BatchLastTick = -1;
bool g_BatchAuto;
bool g_ForwardSeen;
int g_PostSlot, g_PostSerial, g_PostUid;

public void L4D_OnSpawnTank_Post(int client, const float pos[3], const float ang[3])
{
    if (!g_bFrontSpawnOwned || !g_ForwardSeen || !TR_ClientIdentity(client) || !IsFakeClient(client)) return;
    if (g_PostSlot)
    {
        g_PostSlot = -1;
        return;
    }
    g_PostSlot = client;
    g_PostSerial = GetClientSerial(client);
    g_PostUid = GetClientUserId(client);
}
int g_BatchSeen[MAXPLAYERS + 1];

void TR_EndBatch(const char[] reason)
{
    if (!g_BatchRequested) return;
    TR_Log("native_batch id=%d auto=%d requested=%d accepted=%d confirmed=%d budget=%d start_tick=%d end_tick=%d stop=%s elapsed=%.3f retries=%d misses=%d miss_free=%d miss_room=%d miss_goal=%d",
        g_BatchId, g_BatchAuto, g_BatchRequested, g_BatchAccepted, g_BatchSent,
        g_BatchBudget, g_BatchFirstTick, GetGameTickCount(), reason,
        GetGameTime() - g_BatchStarted, g_BatchRetries, g_BatchMisses,
        g_BatchMissFree, g_BatchMissRoom, g_BatchMissGoal);
    g_BatchRetryAt = 0.0;
    g_BatchExit = 0;
    g_BatchRequested = 0;
    g_BatchWait = 0;
    g_BatchWaitUid = 0;
    g_BatchOwner = 0;
}

void TR_BatchDisconnect(int client)
{
    int serial = GetClientSerial(client);
    if (serial == g_ExitSerial)
    {
        g_bHumanLeftStart = false;
        g_ExitSerial = 0;
        g_bFrontPhaseOpen = false;
        g_bFrontReplacement = false;
    }
    if (serial == g_PendingSerial)
    {
        g_PendingTankUid = 0;
        g_PendingSerial = 0;
    }
    if (serial == g_BatchOwner || serial == g_BatchWait || !g_bHumanLeftStart) TR_EndBatch("disconnect");
}

int TR_BatchStop(char[] message, int len, const char[] reason)
{
    Format(message, len, "批次 %d/%d，停止原因 %s", g_BatchSent, g_BatchRequested, reason);
    TR_EndBatch(reason);
    return 0;
}

void TR_BatchConfirm(int tank)
{
    g_BatchSent++;
    TR_Audit("native_confirm id=%d ordinal=%d tick=%d slot=%d uid=%d serial=%d hp=%d",
        g_BatchId, g_BatchSent, GetGameTickCount(), tank, GetClientUserId(tank), GetClientSerial(tank), GetClientHealth(tank));
}

// No timers or outstanding callbacks. Count retries only when another search runs.
int TR_BatchMiss(char[] message, int len, int free, int room)
{
    g_BatchMissFree = free;
    g_BatchMissRoom = room;
    g_BatchMissGoal = g_cvAutoLimit.IntValue;
    g_BatchMisses++;
    g_BatchConsecutive++;
    if (g_BatchConsecutive >= 8) return TR_BatchStop(message, len, "site-streak");
    if (g_BatchRetries >= 32) return TR_BatchStop(message, len, "site-limit");
    g_BatchRetryAt = GetGameTime() + 0.08;
    Format(message, len, "批次 #%d 已确认 %d/%d，暂无安全落点，稍后在本批重试", g_BatchId, g_BatchSent, g_BatchRequested);
    return 0;
}

// A delayed confirmation consumes this tick too. Never catch up after a stall.
int TR_BatchStep(char[] message, int len)
{
    if (!g_BatchRequested || g_BatchLastTick == GetGameTickCount()) return 0;
    g_BatchLastTick = GetGameTickCount();
    if (g_BatchWait)
    {
        if (!TR251_Ready()) return TR_BatchStop(message, len, "gate");
        int bot = GetClientFromSerial(g_BatchWait);
        if (TR_ClientIdentity(bot) && GetClientUserId(bot) == g_BatchWaitUid && TR_IsAiTank(bot))
        {
            g_BatchWait = 0;
            TR_BatchConfirm(bot);
            if (g_BatchSent >= g_BatchBudget)
                return TR_BatchStop(message, len, g_BatchSent == g_BatchRequested ? "complete" : "slots/goal");
            return 0;
        }
        else if (bot > 0 && IsClientConnected(bot) && GetClientUserId(bot) == g_BatchWaitUid
            && GetGameTime() < g_PendingTankDeadline) return 0;
        else return TR_BatchStop(message, len, "unconfirmed");
    }
    int owner = g_BatchOwner ? GetClientFromSerial(g_BatchOwner) : 0;
    if (g_BatchOwner && (!TR_ClientIdentity(owner) || !TR_CanEdit(owner)))
        return TR_BatchStop(message, len, "owner");
    if (!g_bSessionReady || !TR_ManagedCapacityActive() || !TR_IsMapRunning() || g_bRoundEnded
        || !TR_HumanHasLeftStart() || g_bFrontReplacement || (g_BatchAuto && (!g_bAutoRunning || !g_bFrontPhaseOpen)))
        return TR_BatchStop(message, len, "phase/leader");
    if (g_BatchExit && g_BatchExit != g_ExitSerial) return TR_BatchStop(message, len, "leader");
    if (TR_NativeGate() || g_TCSpawning || g_bFrontSpawnOwned || TR_NativePending())
        return TR_BatchStop(message, len, "gate/busy");
    int free = TR_FreeNativeSlots();
    if (!free) return TR_BatchStop(message, len, "slots");
    int room = TR_FrontEffectiveLimit() - TR_FrontTankCount();
    if (room <= 0) return TR_BatchStop(message, len, "goal");
    if (room < g_BatchBudget - g_BatchSent) return TR_BatchStop(message, len, "capacity-shrank");
    float now = GetGameTime();
    if (now < g_BatchStarted || now - g_BatchStarted >= 10.0)
        return TR_BatchStop(message, len, "deadline");
    if (now < g_BatchRetryAt) return 0;
    if (!TR_AdmitTank(false)) return TR_BatchStop(message, len, "edicts");
    if (!TR_VScriptReadFrontPhase()) return TR_BatchStop(message, len, "script");
    float pos[3], ang[3];
    char site[192];
    if (!g_BatchRequested) return 0;
    if (g_BatchConsecutive) g_BatchRetries++;
    if (!TR_FindLeadTankSpawn(pos, ang, site, sizeof(site)))
    {
        if (g_LeadSearchEmpty) return TR_BatchMiss(message, len, free, room);
        return TR_BatchStop(message, len, site);
    }
    int tank = TR_SpawnFrontAt(pos, ang, owner, message, len, g_BatchAuto);
    if (!g_BatchRequested) return 0; // synchronous reset/disconnect
    if (tank == -1) return TR_BatchMiss(message, len, free, room); // pre-submit recheck only
    if (tank <= 0)
    {
        TR_EndBatch(message);
        return 0;
    }
    if (!TR_ClientIdentity(tank) || !IsFakeClient(tank))
        return TR_BatchStop(message, len, "identity");
    int serial = GetClientSerial(tank);
    if (g_BatchSeen[tank] == serial) return TR_BatchStop(message, len, "duplicate");
    g_BatchSeen[tank] = serial;
    g_BatchConsecutive = 0;
    g_BatchRetryAt = 0.0;
    g_BatchAccepted++;
    if (!TR_IsAiTank(tank))
    {
        g_BatchWait = serial;
        g_BatchWaitUid = GetClientUserId(tank);
    }
    else TR_BatchConfirm(tank);
    Format(message, len, "原生批次：已确认 %d/%d，本批最多 %d，等待确认 %d", g_BatchSent, g_BatchRequested, g_BatchBudget, g_BatchWait != 0);
    if (g_BatchSent >= g_BatchBudget)
        TR_EndBatch(g_BatchSent == g_BatchRequested ? "complete" : "slots/goal");
    return tank;
}

int TR_StartBatch(int requester, bool automatic, char[] message, int len, int once = 0)
{
    int requested = once > 0 ? once : TR_BatchSize();
    if (requested <= 0 || !TR251_Ready() || g_BatchRequested || g_bFrontReplacement || TR_NativePending()
        || g_bFrontSpawnOwned || g_TCSpawning || GetGameTickCount() == g_BatchLastTick)
    {
        Format(message, len, "native_batch requested=%d confirmed=0 stop=invalid/busy", requested);
        TR_Log("%s", message);
        return 0;
    }
    g_BatchId = g_BatchId >= 2147483647 ? 1 : g_BatchId + 1;
    g_BatchAccepted = 0;
    g_BatchFirstTick = GetGameTickCount();
    g_BatchStarted = GetGameTime();
    g_BatchRetryAt = 0.0;
    g_BatchConsecutive = g_BatchRetries = g_BatchMisses = 0;
    g_BatchMissFree = g_BatchMissRoom = g_BatchMissGoal = -1;
    g_BatchAuto = automatic;
    g_BatchOwner = requester ? GetClientSerial(requester) : 0;
    // An existing living AI returned by a provider is never a new birth.
    for (int i = 1; i <= MaxClients; i++)
        g_BatchSeen[i] = TR_IsAiTank(i) ? GetClientSerial(i) : 0;
    g_BatchRequested = requested;
    g_BatchSent = 0;
    // Establish the exit before computing the first manual solo budget.
    if (MaxClients > 32 && !automatic && g_bSessionReady && !g_bRoundEnded && TR_IsMapRunning())
        TR_HumanHasLeftStart();
    g_BatchExit = g_ExitSerial;
    g_BatchBudget = TR_FrontEffectiveLimit() - TR_FrontTankCount();
    if (g_BatchBudget > requested) g_BatchBudget = requested;
    if (g_BatchBudget <= 0)
    {
        g_BatchBudget = 0;
        return TR_BatchStop(message, len, TR_NativeGate() ? "gate" : "slots/goal");
    }
    return TR_BatchStep(message, len);
}
