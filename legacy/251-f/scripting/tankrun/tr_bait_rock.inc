// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Original-target rule. A real hit from this exact stone on its frozen
// target wins, including zero damage knockdown and same-touch detonation.
// No in-flight verdict. A miss requires detonation AND physical disappearance
// followed by a callback grace window. Loss of identity is a cancellation.

#if defined _tankrun_bait_rock_included
 #endinput
#endif
#define _tankrun_bait_rock_included

#define TR_BAIT_ROCK_MAX_EDGE_DIST          64.0
#define TR_BAIT_ROCK_DESTROY_GRACE_TICKS    2

#define TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK  2
#define TR_BAIT_ROCK_KNOCKDOWN_MAX_DIST     192.0

#define TR_BAIT_ROCK_EARLY_HIT_MAX          32
#define TR_BAIT_ROCK_EARLY_HIT_TTL          0.50
#define TR_BAIT_ROCK_EARLY_DET_MAX          8
#define TR_BAIT_ROCK_STACK_MAX              8

#define TR_BAIT_ROCK_DEFER_KICK_MAX         2048
#define TR_BAIT_ROCK_DEFER_KICK_TTL         5.0

enum struct TR_RockIntent
{
    int generation;
    int tankLife;
    int targetUid;
    int targetLife;
    int preRockRef;
    int throwerUid;
    float observedAt;
    int releaseTick;
    float releaseTime;
    float releaseEngineTime;
    float distance;
    bool earlyTarget;
    bool disputed;
    bool targetWasIncap;
}

enum struct TR_EarlyRockHit
{
    bool active;
    int rockRef;
    int throwerUid;
    int replicaSlot;
    int victimUid;
    int hitTick;
    float engineTime;
    char source[32];
}

enum struct TR_EarlyRockDetonate
{
    bool active;
    int rockRef;
    int tankClient;
    int detonateTick;
    float engineTime;
}

enum struct TR_BaitRock
{
    int rockRef;
    int throwGen;
    int roundGen;
    int tankId;       // 原版：userid；补位：replica EntRef
    int replicaSlot;  // -1 表示原版 AI Tank
    int tankLife;
    int targetUid;
    int targetLife;
    bool targetWasIncap;
    int releaseTick;
    float releaseTime;
    float releaseEngineTime;
    float minReleaseStamp;
    float expires;
    bool hitTarget;
    int hitVictimUid;
    int detonateTick;
    bool destroyed;
    int preTouchTick;
    int tankEpoch;
    int tankSerial;
    int terminalTick;
    int requestedAt;
    int tries;
    bool disputed;
    bool hitOther;
    bool hasLastPos;
    float lastRockPos[3];
    float initKnockStamp[MAXPLAYERS + 1];
}

enum struct TR_DeferredTankKick
{
    int userid;
    int rockRef;
    float expireTime;
}

ArrayList g_BaitRocks;
float g_fBaitRockLastFrameGameTime;
TR_RockIntent g_NativeRockIntent[MAXPLAYERS + 1];
TR_RockIntent g_ReplicaRockIntent[TR_BAIT_REPLICA_SLOTS];
int g_iBaitRockPunchBlockLogGen[MAXPLAYERS + 1];
int g_RockRoundGen;
int g_RockThrowGen;

// 0-tick 早到命中与引爆环形缓冲 + Pre 释放上下文快照
TR_EarlyRockHit g_EarlyRockHits[TR_BAIT_ROCK_EARLY_HIT_MAX];
int g_iEarlyRockHitCursor;
TR_EarlyRockDetonate g_EarlyRockDetonates[TR_BAIT_ROCK_EARLY_DET_MAX];
int g_iEarlyRockDetCursor;

// Native release frames and replica launch frames have disjoint indices.
#define TR_RELEASE_DEPTH 16
TR_RockIntent g_ReleaseIntent[TR_RELEASE_DEPTH * 2];
float g_ReleaseKnock[TR_RELEASE_DEPTH * 2][MAXPLAYERS + 1];

// BounceTouch 与 OnTakeDamage 同步调用栈上下文（支持嵌套，防多石并发串台）
int g_iBounceStackDepth;
int g_iBounceStackRockRef[TR_BAIT_ROCK_STACK_MAX];
int g_iBounceStackOther[TR_BAIT_ROCK_STACK_MAX];
bool g_bBounceStackDetonated[TR_BAIT_ROCK_STACK_MAX];
float g_fBounceStackPreKnock[TR_BAIT_ROCK_STACK_MAX];
int g_iBounceStackGunOperator[TR_BAIT_ROCK_STACK_MAX];
float g_fBouncePropPreKnock[MAXPLAYERS + 1];

int g_BaitDamageDepth;
int g_BaitDamageRef[TR_BAIT_ROCK_STACK_MAX];
int g_BaitDamageIndex[TR_BAIT_ROCK_STACK_MAX];
int g_BaitDamageVictim[TR_BAIT_ROCK_STACK_MAX];
int g_BaitDamageTick[TR_BAIT_ROCK_STACK_MAX];

// 记录最近一次在 BounceTouch 同步栈内明确由某颗特定 rockRef 造成的击飞时间戳，防远端无关石在帧轮询串台
int g_iLastClaimedKnockRockRef[MAXPLAYERS + 1];
float g_fLastClaimedKnockStamp[MAXPLAYERS + 1];

TR_DeferredTankKick g_DeferredTankKicks[TR_BAIT_ROCK_DEFER_KICK_MAX];
int g_iDeferredTankKickCount;

int g_iStatBaitRockCandidatesNative;
int g_iStatBaitRockCandidatesReplica;
int g_iStatBaitRockSlaysNative;
int g_iStatBaitRockSlaysReplica;
int g_iStatBaitRockBlockedHit;
int g_iStatBaitRockCancelled;
int g_iStatBaitRockUnknown;
int g_iStatBaitRockTimeout;
int g_iStatBaitRockDeleted;
int g_iStatBaitRockNoEnd;
int g_iStatBaitRockOther;
int g_iStatBaitRockVerdicts;
int g_iStatBaitRockRequests;
int g_iStatBaitRockUnconfirmed;
int g_iStatBaitRockRejected;
int g_iStatBaitRockInvalid;
int g_BaitRequest[MAXPLAYERS + 1];
int g_BaitRemovedRef[TR_BAIT_REPLICA_SLOTS];
int g_BaitRemovedTick[TR_BAIT_REPLICA_SLOTS];
bool g_BaitSettling;
int g_BaitSettlementTick;
int g_iStatBaitRockSlayDetonate;
int g_iStatBaitRockDeferredKicks;
int g_iStatBaitRockPunchBlocked;
int g_iStatBaitRockEarlyHits;

bool TR_BaitRockEnabled()
{
    return g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue
        && !g_bRoundEnded && !g_bMapEnding && TR_IsTankRunCoop();
}

// 离手入队资格：要求原锁定目标在离手瞬间为存活真人生还者
bool TR_BaitRockHuman(int client)
{
    return TR_IsSurvivor(client) && !IsFakeClient(client);
}

bool TR_BaitRockIsSurvivorTeamClient(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && GetClientTeam(client) == 2;
}

bool TR_BaitRockIsProtectedVictim(const TR_BaitRock shot, int victim)
{
    return TR_BaitRockIsSurvivorTeamClient(victim)
        && GetClientUserId(victim) == shot.targetUid && g_RockClientLife[victim] == shot.targetLife;
}

bool TR_BaitRockIsTankRockEntity(int entity)
{
    if (entity <= MaxClients || !IsValidEntity(entity))
    {
        return false;
    }
    char cls[24];
    return GetEntityClassname(entity, cls, sizeof(cls)) && StrEqual(cls, "tank_rock");
}

bool TR_BaitRockTargetIncap(int client)
{
    if (!TR_IsSurvivor(client))
    {
        return true;
    }
    if (HasEntProp(client, Prop_Send, "m_isIncapacitated") && GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0)
    {
        return true;
    }
    if (HasEntProp(client, Prop_Send, "m_isHangingFromLedge") && GetEntProp(client, Prop_Send, "m_isHangingFromLedge") != 0)
    {
        return true;
    }
    return false;
}

bool TR_BaitRockTargetValid(int target, int expectedLife, bool startedIncap)
{
    if (!TR_BaitRockHuman(target) || g_RockClientLife[target] != expectedLife)
    {
        return false;
    }
    if (!startedIncap && TR_BaitRockTargetIncap(target))
    {
        return false;
    }
    return true;
}

int TR_BaitRockPendingCount()
{
    return g_BaitRocks != null ? g_BaitRocks.Length : 0;
}

int TR_BaitRockDeferredKickCount()
{
    return g_iDeferredTankKickCount;
}

int TR_BaitRockEarlyHitCount()
{
    return g_iStatBaitRockEarlyHits;
}

void TR_BaitRockGetStats(int &candNative, int &candReplica, int &slayNative, int &slayReplica, int &blockedHit, int &cancelled)
{
    candNative = g_iStatBaitRockCandidatesNative;
    candReplica = g_iStatBaitRockCandidatesReplica;
    slayNative = g_iStatBaitRockSlaysNative;
    slayReplica = g_iStatBaitRockSlaysReplica;
    blockedHit = g_iStatBaitRockBlockedHit;
    cancelled = g_iStatBaitRockCancelled;
}

void TR_BaitRockGetFastStats(int &slayEnv, int &slayOver, int &slayDet, int &deferTotal, int &punchBlocked)
{
    slayEnv = 0;
    slayOver = 0;
    slayDet = g_iStatBaitRockSlayDetonate;
    deferTotal = g_iStatBaitRockDeferredKicks;
    punchBlocked = g_iStatBaitRockPunchBlocked;
}

float TR_BaitRockReadKnockdownStamp(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return 0.0;
    }
    if (HasEntProp(client, Prop_Send, "m_knockdownTimer"))
    {
        // L4D2 CTerrorPlayer::m_knockdownTimer is an IntervalTimer (1 float element: m_timestamp).
        int count = GetEntPropArraySize(client, Prop_Send, "m_knockdownTimer");
        if (count >= 1)
        {
            return GetEntPropFloat(client, Prop_Send, "m_knockdownTimer", 0);
        }
    }
    return 0.0;
}

void TR_BaitRockSnapshotAllKnockdowns(float outStamps[MAXPLAYERS + 1])
{
    outStamps[0] = 0.0;
    for (int c = 1; c <= MAXPLAYERS; c++)
    {
        if (c <= MaxClients && IsClientInGame(c))
        {
            outStamps[c] = TR_BaitRockReadKnockdownStamp(c);
        }
        else
        {
            outStamps[c] = 0.0;
        }
    }
}

// ---------------------------------------------------------------- 0-tick 早到缓冲与同步调用栈辅助
void TR_BaitRockClearEarlyBuffers()
{
    TR_EarlyRockHit emptyHit;
    for (int i = 0; i < TR_BAIT_ROCK_EARLY_HIT_MAX; i++)
    {
        g_EarlyRockHits[i] = emptyHit;
    }
    g_iEarlyRockHitCursor = 0;

    TR_EarlyRockDetonate emptyDet;
    for (int i = 0; i < TR_BAIT_ROCK_EARLY_DET_MAX; i++)
    {
        g_EarlyRockDetonates[i] = emptyDet;
    }
    g_iEarlyRockDetCursor = 0;

    g_iBounceStackDepth = 0;
    g_BaitDamageDepth = 0;

    for (int i = 1; i <= MAXPLAYERS; i++)
    {
        g_iLastClaimedKnockRockRef[i] = 0;
        g_fLastClaimedKnockStamp[i] = 0.0;
    }
}

void TR_BaitRockRecordEarlyHit(int rockRef, int throwerUid, int replicaSlot, int victimUid, const char[] source)
{
    if (victimUid <= 0)
    {
        return;
    }
    if (!rockRef || rockRef == INVALID_ENT_REFERENCE) return;
    // Pin target hits in their own release frame, independently of ring
    // pressure, another victim in the same stack or a delayed motion sample.
    if (TR_ReleaseInProgress(rockRef))
    {
        for (int d = 0; d < sizeof(g_ReleaseIntent); d++)
            if (g_ReleaseIntent[d].preRockRef == rockRef && g_ReleaseIntent[d].targetUid == victimUid)
                g_ReleaseIntent[d].earlyTarget = true;
    }
    float engNow = GetEngineTime();
    int tick = GetGameTickCount();

    // 同帧同石头同受害者去重刷新
    for (int i = 0; i < TR_BAIT_ROCK_EARLY_HIT_MAX; i++)
    {
        if (!g_EarlyRockHits[i].active)
        {
            continue;
        }
        if ((engNow - g_EarlyRockHits[i].engineTime) > TR_BAIT_ROCK_EARLY_HIT_TTL)
        {
            g_EarlyRockHits[i].active = false;
            continue;
        }
        if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE
            && g_EarlyRockHits[i].rockRef == rockRef
            && g_EarlyRockHits[i].victimUid == victimUid)
        {
            g_EarlyRockHits[i].hitTick = tick;
            g_EarlyRockHits[i].engineTime = engNow;
            if (throwerUid > 0) g_EarlyRockHits[i].throwerUid = throwerUid;
            if (replicaSlot >= 0) g_EarlyRockHits[i].replicaSlot = replicaSlot;
            return;
        }
    }

    int idx = g_iEarlyRockHitCursor;
    g_iEarlyRockHitCursor = (g_iEarlyRockHitCursor + 1) % TR_BAIT_ROCK_EARLY_HIT_MAX;
    g_EarlyRockHits[idx].active = true;
    g_EarlyRockHits[idx].rockRef = rockRef;
    g_EarlyRockHits[idx].throwerUid = throwerUid;
    g_EarlyRockHits[idx].replicaSlot = replicaSlot;
    g_EarlyRockHits[idx].victimUid = victimUid;
    g_EarlyRockHits[idx].hitTick = tick;
    g_EarlyRockHits[idx].engineTime = engNow;
    strcopy(g_EarlyRockHits[idx].source, sizeof(g_EarlyRockHits[].source), source);
}

bool TR_BaitRockCheckEarlyHit(int rockRef, int targetUid)
{
    float now = GetEngineTime();
    for (int i = 0; i < TR_BAIT_ROCK_EARLY_HIT_MAX; i++)
    {
        if (g_EarlyRockHits[i].active && g_EarlyRockHits[i].rockRef == rockRef
            && g_EarlyRockHits[i].victimUid == targetUid
            && now - g_EarlyRockHits[i].engineTime <= TR_BAIT_ROCK_EARLY_HIT_TTL)
            return true;
    }
    return false;
}

void TR_BaitRockRecordEarlyDetonate(int rockRef, int tankClient)
{
    if (rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        return;
    }
    int idx = g_iEarlyRockDetCursor;
    g_iEarlyRockDetCursor = (g_iEarlyRockDetCursor + 1) % TR_BAIT_ROCK_EARLY_DET_MAX;
    g_EarlyRockDetonates[idx].active = true;
    g_EarlyRockDetonates[idx].rockRef = rockRef;
    g_EarlyRockDetonates[idx].tankClient = tankClient;
    g_EarlyRockDetonates[idx].detonateTick = GetGameTickCount();
    g_EarlyRockDetonates[idx].engineTime = GetEngineTime();
}

bool TR_BaitRockConsumeEarlyDetonate(int rockRef, int &outDetTick)
{
    outDetTick = 0;
    if (rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        return false;
    }
    float engNow = GetEngineTime();
    for (int i = 0; i < TR_BAIT_ROCK_EARLY_DET_MAX; i++)
    {
        if (!g_EarlyRockDetonates[i].active)
        {
            continue;
        }
        if ((engNow - g_EarlyRockDetonates[i].engineTime) > TR_BAIT_ROCK_EARLY_HIT_TTL)
        {
            g_EarlyRockDetonates[i].active = false;
            continue;
        }
        if (g_EarlyRockDetonates[i].rockRef == rockRef)
        {
            outDetTick = g_EarlyRockDetonates[i].detonateTick;
            g_EarlyRockDetonates[i].active = false;
            return true;
        }
    }
    return false;
}

int TR_BaitRockPeekActiveDamageRockRef(int victim)
{
    int d = g_BaitDamageDepth - 1;
    if (d >= 0 && d < TR_BAIT_ROCK_STACK_MAX && g_BaitDamageVictim[d] == victim
        && g_BaitDamageTick[d] == GetGameTickCount()) return g_BaitDamageRef[d];
    return INVALID_ENT_REFERENCE;
}

int TR_BaitRockPeekActiveBounceRockRef()
{
    if (g_iBounceStackDepth <= 0)
    {
        return INVALID_ENT_REFERENCE;
    }
    int top = g_iBounceStackDepth - 1;
    if (top >= TR_BAIT_ROCK_STACK_MAX) return INVALID_ENT_REFERENCE;
    return g_iBounceStackRockRef[top];
}

// ---------------------------------------------------------------- 延迟快踢登记表（保护提前处死原版 AI Tank 的在飞原石伤害）
#include "tr_retirement.inc"

// ---------------------------------------------------------------- 状态重置与生命周期事件
void TR_BaitRockReset()
{
    g_RockRoundGen++;
    g_fBaitRockLastFrameGameTime = 0.0;
    if (g_BaitRocks != null)
    {
        g_BaitRocks.Clear();
    }
    TR_BaitRockClearEarlyBuffers();
    TR_RockIntent empty;
    for (int i = 1; i <= MAXPLAYERS; i++)
    {
        g_BaitRequest[i] = 0;
        g_NativeRockIntent[i] = empty;
        g_iBaitRockPunchBlockLogGen[i] = 0;
    }
    for (int i = 0; i < sizeof(g_ReleaseIntent); i++) g_ReleaseIntent[i] = empty;
    for (int i = 0; i < sizeof(g_ReplicaRockIntent); i++)
    {
        g_BaitRemovedRef[i] = 0;
        g_ReplicaRockIntent[i] = empty;
    }
}

public void TR_BaitRockSetting(ConVar convar, const char[] oldValue, const char[] newValue)
{
    #pragma unused convar, oldValue, newValue
    TR_BaitRockReset();
}

void TR_BaitRockStart()
{
    g_BaitRocks = new ArrayList(sizeof(TR_BaitRock));
    if (g_cvBaitRockSlay != null) g_cvBaitRockSlay.AddChangeHook(TR_BaitRockSetting);
    if (g_cvEnabled != null) g_cvEnabled.AddChangeHook(TR_BaitRockSetting);
    if (g_cvRockEnabled != null) g_cvRockEnabled.AddChangeHook(TR_BaitRockSetting);
    ConVar mode = FindConVar("mp_gamemode");
    if (mode != null) mode.AddChangeHook(TR_BaitRockSetting);
    HookEvent("player_spawn", TR_BaitRockLifeEvent, EventHookMode_Post);
    HookEvent("player_team", TR_BaitRockLifeEvent, EventHookMode_Post);
    HookEvent("player_hurt", TR_BaitRockHurtEvent, EventHookMode_Post);
    HookEvent("player_incapacitated", TR_BaitRockIncapEvent, EventHookMode_Post);
    HookEvent("player_ledge_grab", TR_BaitRockLedgeEvent, EventHookMode_Post);
    HookEvent("player_death", TR_BaitRockDeathPreEvent, EventHookMode_Pre);
}

void TR_BaitRockNewLife(int client, bool death = false)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    int uid = IsClientConnected(client) ? GetClientUserId(client) : 0;
    if (!death) TR_CancelRetirement(client);
    int pending = g_BaitRequest[client];
    g_BaitRequest[client] = 0;
    g_ForceRetirement[client] = false;
    if (uid > 0 && g_BaitRocks != null)
    {
        for (int i = g_BaitRocks.Length - 1; i >= 0; i--)
        {
            TR_BaitRock shot;
            g_BaitRocks.GetArray(i, shot);
            bool matchTank = (shot.replicaSlot < 0 && shot.tankId == uid);
            bool matchTarget = (shot.targetUid == uid);
            if (!matchTank && !matchTarget)
            {
                continue;
            }
            if (matchTank && pending == shot.throwGen && !shot.hitTarget && death && TR_BaitRockObservedDead(shot, client))
            {
                TR_BaitRockConfirmed(false);
            }
            else if (shot.hitTarget)
            {
                g_iStatBaitRockBlockedHit++;
                TR_TraceEvent("骗饼不处死（已命中生还者后离场/死亡）：slot=%d throw=%d rockRef=%d targetUid=%d hitUid=%d",
                    shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid, shot.hitVictimUid);
            }
            else
            {
                g_iStatBaitRockCancelled++;
                g_iStatBaitRockInvalid++;
                TR_TraceEvent("骗饼状态清理（身份/生命变更）：slot=%d throw=%d rockRef=%d matchTank=%d matchTarget=%d",
                    shot.replicaSlot, shot.throwGen, shot.rockRef, matchTank ? 1 : 0, matchTarget ? 1 : 0);
            }
            TR_BaitRockForgetRequest(shot);
            g_BaitRocks.Erase(i);
        }
    }
    g_RockClientLife[client]++;
    g_iBaitRockPunchBlockLogGen[client] = 0;
    g_iLastClaimedKnockRockRef[client] = 0;
    g_fLastClaimedKnockStamp[client] = 0.0;
    TR_RockIntent empty;
    g_NativeRockIntent[client] = empty;
}

void TR_BaitRockOnClientDisconnect(int client)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    int uid = IsClientConnected(client) ? GetClientUserId(client) : 0;
    if (uid > 0)
    {
        TR_BaitRockClearDeferredKickForUser(uid);
    }
    TR_BaitRockNewLife(client);
}

void TR_BaitRockOnSurvivorIncap(int client)
{
    if (client < 1 || client > MaxClients || !IsClientConnected(client) || g_BaitRocks == null)
    {
        return;
    }
    int uid = GetClientUserId(client);
    if (uid <= 0)
    {
        return;
    }
    for (int i = g_BaitRocks.Length - 1; i >= 0; i--)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.targetUid != uid || shot.targetWasIncap)
        {
            continue;
        }
        if (shot.hitTarget)
        {
            g_iStatBaitRockBlockedHit++;
            TR_TraceEvent("骗饼不处死（受击致倒地/挂边）：slot=%d throw=%d rockRef=%d targetUid=%d hitUid=%d",
                shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid, shot.hitVictimUid);
        }
        else
        {
            g_iStatBaitRockCancelled++;
            g_iStatBaitRockInvalid++;
            TR_TraceEvent("骗饼状态清理（原目标中途被他因打倒/挂边）：slot=%d throw=%d rockRef=%d targetUid=%d",
                shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid);
        }
        TR_BaitRockForgetRequest(shot);
        g_BaitRocks.Erase(i);
    }
}

public void TR_BaitRockLifeEvent(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    TR_BaitRockNewLife(GetClientOfUserId(event.GetInt("userid")));
}

public void TR_BaitRockHurtEvent(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    int victim = GetClientOfUserId(event.GetInt("userid"));
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    TR_BaitRockOnGameEventHit(victim, attacker, weapon, "player_hurt");
}

public void TR_BaitRockIncapEvent(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    int victim = GetClientOfUserId(event.GetInt("userid"));
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    TR_BaitRockOnGameEventHit(victim, attacker, weapon, "player_incapacitated");
    TR_BaitRockOnSurvivorIncap(victim);
}

public void TR_BaitRockLedgeEvent(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    TR_BaitRockOnSurvivorIncap(GetClientOfUserId(event.GetInt("userid")));
}

public Action TR_BaitRockDeathPreEvent(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    int victim = GetClientOfUserId(event.GetInt("userid"));
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    if (attacker > 0 && attacker != victim) TR_BaitRockOtherCause(victim);
    TR_BaitRockOnGameEventHit(victim, attacker, weapon, "player_death_pre");
    return Plugin_Continue;
}

void TR_BaitRockOnReplicaRemoved(int slot)
{
    if (slot < 0 || slot >= TR_BAIT_REPLICA_SLOTS)
    {
        return;
    }
    TR_RockIntent empty;
    g_ReplicaRockIntent[slot] = empty;
    if (g_BaitRocks == null)
    {
        return;
    }
    for (int i = g_BaitRocks.Length - 1; i >= 0; i--)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.replicaSlot == slot)
        {
            if (shot.hitTarget)
            {
                g_iStatBaitRockBlockedHit++;
            }
            else
            {
                g_iStatBaitRockCancelled++;
            }
            g_BaitRocks.Erase(i);
        }
    }
}

// ---------------------------------------------------------------- 起手观测、Pre 提前建档与正式离手入队
void TR_BaitRockNativeWindup(int tank)
{
    if (tank < 1 || tank > MaxClients)
    {
        return;
    }
    TR_RockIntent intent;
    if (TR_BaitRockEnabled() && g_bGlowNativeTargetReady && TR_IsAiTank(tank))
    {
        if (g_iTankLifeGen[tank] <= 0)
        {
            TR_Bait_OnNativeTankTracked(tank);
        }
        if (g_iTankLifeGen[tank] > 0)
        {
            intent.generation = ++g_RockThrowGen;
            intent.tankLife = g_iTankLifeGen[tank];
            intent.preRockRef = INVALID_ENT_REFERENCE;
            int tankUid = GetClientUserId(tank);
            if (g_iGlowInHelperTank == tank && g_iGlowInHelperTankUid == tankUid && g_iGlowInHelperTargetUid > 0)
            {
                int surv = GetClientOfUserId(g_iGlowInHelperTargetUid);
                if (surv > 0 && TR_IsSurvivor(surv))
                {
                    intent.observedAt = GetEngineTime();
                    intent.targetUid = g_iGlowInHelperTargetUid;
                    intent.targetLife = g_RockClientLife[surv];
                }
            }
        }
    }
    g_NativeRockIntent[tank] = intent;
}

void TR_BaitRockObserve(int tank, int survivor)
{
    if (tank < 1 || tank > MaxClients || !g_NativeRockIntent[tank].generation)
    {
        return;
    }
    g_NativeRockIntent[tank].observedAt = GetEngineTime();
    if (survivor > 0 && survivor <= MaxClients && TR_IsSurvivor(survivor))
    {
        g_NativeRockIntent[tank].targetUid = GetClientUserId(survivor);
        g_NativeRockIntent[tank].targetLife = g_RockClientLife[survivor];
    }
    else
    {
        g_NativeRockIntent[tank].targetUid = 0;
        g_NativeRockIntent[tank].targetLife = 0;
    }
}

void TR_BaitRockCancelWindup(int tank)
{
    if (tank < 1 || tank > MaxClients)
    {
        return;
    }
    TR_RockIntent empty;
    g_NativeRockIntent[tank] = empty;
}

void TR_BaitRockReplicaWindup(int slot, int targetUid)
{
    if (slot < 0 || slot >= TR_BAIT_REPLICA_SLOTS)
    {
        return;
    }
    TR_RockIntent intent;
    int target = targetUid > 0 ? GetClientOfUserId(targetUid) : 0;
    if (TR_BaitRockEnabled() && TR_BaitRockHuman(target) && g_TCActorBirths[slot] > 0)
    {
        intent.generation = ++g_RockThrowGen;
        intent.tankLife = g_TCActorBirths[slot];
        intent.targetUid = targetUid;
        intent.targetLife = g_RockClientLife[target];
        intent.preRockRef = INVALID_ENT_REFERENCE;
        intent.observedAt = GetEngineTime();
    }
    g_ReplicaRockIntent[slot] = intent;
}

void TR_BaitRockCancelReplicaWindup(int slot)
{
    if (slot < 0 || slot >= TR_BAIT_REPLICA_SLOTS)
    {
        return;
    }
    TR_RockIntent empty;
    g_ReplicaRockIntent[slot] = empty;
}

void TR_SnapshotRelease(int index, int slot, int tank, int ref)
{
    if (slot < 0) g_ReleaseIntent[index] = g_NativeRockIntent[tank];
    else g_ReleaseIntent[index] = g_ReplicaRockIntent[slot];
    g_ReleaseIntent[index].preRockRef = ref;
    TR_BaitRockSnapshotAllKnockdowns(g_ReleaseKnock[index]);

    // Motion can be proven two ticks later. Only this Pre (replica: launch)
    // supplies eligibility. Keep the generation even on rejection so that a
    // newer throw cannot be consumed by this frame.
    if (!g_ReleaseIntent[index].generation) return;
    g_ReleaseIntent[index].throwerUid = slot < 0 ? GetClientUserId(tank) : 0;
    g_ReleaseIntent[index].distance = -1.0;
    int target = GetClientOfUserId(g_ReleaseIntent[index].targetUid);
    if (!TR_BaitRockHuman(target) || g_RockClientLife[target] != g_ReleaseIntent[index].targetLife) return;
    g_ReleaseIntent[index].releaseTick = GetGameTickCount();
    g_ReleaseIntent[index].releaseTime = GetGameTime();
    g_ReleaseIntent[index].releaseEngineTime = GetEngineTime();
    g_ReleaseIntent[index].targetWasIncap = TR_BaitRockTargetIncap(target);
    if (slot < 0)
    {
        g_ReleaseIntent[index].distance = TR_GetClientAABBEdgeDistance(tank, target);
    }
    else
    {
        int actor = EntRefToEntIndex(g_TCEntityRefs[slot]);
        if (actor > MaxClients && IsValidEntity(actor))
            g_ReleaseIntent[index].distance = TR_GetReplicaSurvivorEdgeDistance(actor, target);
    }
}

int TR_BaitRockGetThrower(int rock)
{
    if (rock <= MaxClients || !IsValidEntity(rock))
    {
        return -1;
    }
    if (HasEntProp(rock, Prop_Send, "m_hThrower"))
    {
        return GetEntPropEnt(rock, Prop_Send, "m_hThrower");
    }
    if (HasEntProp(rock, Prop_Data, "m_hThrower"))
    {
        return GetEntPropEnt(rock, Prop_Data, "m_hThrower");
    }
    return -1;
}

bool TR_BaitRockReadKinematics(int rock, float pos[3], float vel[3])
{
    if (rock <= MaxClients || !IsValidEntity(rock))
    {
        return false;
    }
    if (HasEntProp(rock, Prop_Data, "m_vecAbsOrigin"))
    {
        GetEntPropVector(rock, Prop_Data, "m_vecAbsOrigin", pos);
    }
    else if (HasEntProp(rock, Prop_Send, "m_vecOrigin"))
    {
        GetEntPropVector(rock, Prop_Send, "m_vecOrigin", pos);
    }
    else
    {
        return false;
    }

    if (HasEntProp(rock, Prop_Data, "m_vecAbsVelocity"))
    {
        GetEntPropVector(rock, Prop_Data, "m_vecAbsVelocity", vel);
        return true;
    }
    if (HasEntProp(rock, Prop_Data, "m_vecVelocity"))
    {
        GetEntPropVector(rock, Prop_Data, "m_vecVelocity", vel);
        return true;
    }
    if (HasEntProp(rock, Prop_Send, "m_vecVelocity[0]"))
    {
        vel[0] = GetEntPropFloat(rock, Prop_Send, "m_vecVelocity[0]");
        vel[1] = GetEntPropFloat(rock, Prop_Send, "m_vecVelocity[1]");
        vel[2] = GetEntPropFloat(rock, Prop_Send, "m_vecVelocity[2]");
        return true;
    }
    return false;
}

int TR_BaitRockFind(int rock)
{
    if (g_BaitRocks == null || !g_BaitRocks.Length || rock <= MaxClients || !IsValidEntity(rock))
    {
        return -1;
    }
    return g_BaitRocks.FindValue(EntIndexToEntRef(rock), TR_BaitRock::rockRef);
}

int TR_BaitRockFindByRef(int rockRef)
{
    if (g_BaitRocks == null || !g_BaitRocks.Length || rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        return -1;
    }
    return g_BaitRocks.FindValue(rockRef, TR_BaitRock::rockRef);
}

void TR_BaitRockMarkHit(int row, int victim, const char[] source)
{
    if (row < 0 || g_BaitRocks == null || row >= g_BaitRocks.Length)
    {
        return;
    }
    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    if (!TR_BaitRockIsProtectedVictim(shot, victim))
    {
        if (!shot.hitOther && TR_BaitRockIsSurvivorTeamClient(victim))
        {
            shot.hitOther = true;
            g_iStatBaitRockOther++;
            g_BaitRocks.SetArray(row, shot);
        }
        return;
    }
    if (!shot.hitTarget)
    {
        int victimUid = GetClientUserId(victim);
        shot.hitTarget = true;
        shot.hitVictimUid = victimUid;
        g_BaitRocks.SetArray(row, shot);
        TR_TraceEvent("骗饼命中否决生效（%s，微秒级解锁禁拳）：slot=%d throw=%d rockRef=%d targetUid=%d hitVictim=#%d hitUid=%d",
            source, shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid, victim, victimUid);
    }
}

// 统一记录石头命中：先写入 0-tick 早到环形缓冲，再对已在 g_BaitRocks 内的候选立即置 hitTarget = true
void TR_BaitRockRecordHitByRef(int rockRef, int throwerUid, int replicaSlot, int victim, const char[] source)
{
    if (victim < 1 || victim > MaxClients || !IsClientInGame(victim))
    {
        return;
    }
    int victimUid = GetClientUserId(victim);
    if (TR_BaitRockIsSurvivorTeamClient(victim))
    {
        TR_BaitRockRecordEarlyHit(rockRef, throwerUid, replicaSlot, victimUid, source);
    }

    int row = TR_BaitRockFindByRef(rockRef);
    if (row >= 0)
    {
        TR_BaitRockMarkHit(row, victim, source);
        return;
    }
    if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE)
    {
        // rockRef 明确已知但不在 g_BaitRocks 候选表中（非候选石）：严禁坠入模糊回退污染其他候选石
        return;
    }

    TR_BaitRockUnknownHit(throwerUid, victim);
}

// A weapon-only notification has no projectile identity. Never turn a
// victim, attacker or array order into a positive hit for a different shot.
// Ignore a duplicate of a referenced callback. Otherwise abstain on plausible
// target windows (also during Pre..Post), not on another target's shot.
void TR_BaitRockUnknownHit(int uid, int victim)
{
    if (!TR_BaitRockIsSurvivorTeamClient(victim) || g_BaitRocks == null) return;
    int tick = GetGameTickCount();
    int targetUid = GetClientUserId(victim);
    for (int j = 0; j < TR_BAIT_ROCK_EARLY_HIT_MAX; j++)
        if (g_EarlyRockHits[j].active && g_EarlyRockHits[j].victimUid == targetUid
            && g_EarlyRockHits[j].hitTick == tick
            && (!uid || g_EarlyRockHits[j].throwerUid == uid)) return;
    for (int d = 0; d < sizeof(g_ReleaseIntent); d++)
    {
        if (g_ReleaseIntent[d].targetUid != targetUid || !TR_ReleaseInProgress(g_ReleaseIntent[d].preRockRef)) continue;
        if (!uid || (d < TR_RELEASE_DEPTH && g_ReleaseIntent[d].throwerUid == uid))
            g_ReleaseIntent[d].disputed = true;
    }
    for (int i = 0; i < g_BaitRocks.Length; i++)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.targetUid != targetUid || shot.hitTarget) continue;
        if (uid > 0 && (shot.replicaSlot >= 0 || shot.tankId != uid)) continue;
        g_BaitRocks.Set(i, true, TR_BaitRock::disputed);
    }
}

// 通道 4：在接触/引爆/0-tick 活跃窗口内监测原目标的 m_knockdownReason == 2 与 m_knockdownTimer 刷新
bool TR_BaitRockPollKnockdownForRow(int row)
{
    if (row < 0 || g_BaitRocks == null || row >= g_BaitRocks.Length)
    {
        return false;
    }
    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    if (shot.hitTarget || shot.disputed)
    {
        return shot.hitTarget;
    }

    int curTick = GetGameTickCount();
    bool recentTouch = (shot.preTouchTick > 0 && (curTick - shot.preTouchTick) <= 2);
    if (!(recentTouch || shot.detonateTick > 0 || curTick <= shot.releaseTick + 1))
    {
        return false;
    }

    int c = GetClientOfUserId(shot.targetUid);
    if (TR_BaitRockIsProtectedVictim(shot, c))
    {
        if (!HasEntProp(c, Prop_Send, "m_knockdownReason")
            || GetEntProp(c, Prop_Send, "m_knockdownReason") != TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK)
        {
            return false;
        }
        float curStamp = TR_BaitRockReadKnockdownStamp(c);
        if (!(curStamp > shot.initKnockStamp[c] + 0.001 && curStamp >= shot.minReleaseStamp))
        {
            return false;
        }
        // 若本次击飞已在 BounceTouch 同步栈内明确由另一颗不同 rockRef 认领，则绝不串台免死本候选
        if (g_iLastClaimedKnockRockRef[c] != 0
            && g_iLastClaimedKnockRockRef[c] != INVALID_ENT_REFERENCE
            && g_iLastClaimedKnockRockRef[c] != shot.rockRef
            && FloatAbs(curStamp - g_fLastClaimedKnockStamp[c]) <= 0.001)
        {
            return false;
        }
        if (!recentTouch && shot.hasLastPos)
        {
            float sPos[3], sMins[3], sMaxs[3], sCenter[3];
            GetClientAbsOrigin(c, sPos);
            GetClientMins(c, sMins);
            GetClientMaxs(c, sMaxs);
            sCenter[0] = sPos[0] + 0.5 * (sMins[0] + sMaxs[0]);
            sCenter[1] = sPos[1] + 0.5 * (sMins[1] + sMaxs[1]);
            sCenter[2] = sPos[2] + 0.5 * (sMins[2] + sMaxs[2]);
            if (GetVectorDistance(sCenter, shot.lastRockPos) > TR_BAIT_ROCK_KNOCKDOWN_MAX_DIST)
            {
                return false;
            }
        }
        // A refreshed timer alone does not identify the rock. An exact
        // BounceTouch claim is authoritative. Otherwise abstain, never
        // transfer a knockdown to a different throw by proximity alone.
        if (g_iLastClaimedKnockRockRef[c] == shot.rockRef
            && FloatAbs(curStamp - g_fLastClaimedKnockStamp[c]) <= 0.001)
        {
            TR_BaitRockMarkHit(row, c, "通道4·击飞状态实证");
            return true;
        }
        g_BaitRocks.Set(row, true, TR_BaitRock::disputed);
        return false;
    }
    return false;
}

void TR_BaitRockReleased(int slot, int tank, int rock, const float releasePos[3], int index, bool ended = false)
{
    if (!TR_BaitRockEnabled() || g_BaitRocks == null || !TR_BaitRockIsTankRockEntity(rock)) return;
    int rockRef = EntIndexToEntRef(rock);
    if (g_BaitRocks.FindValue(rockRef, TR_BaitRock::rockRef) >= 0) return;
    TR_RockIntent intent;
    intent = g_ReleaseIntent[index];
    if (!intent.generation || intent.preRockRef != rockRef) return;
    if (slot < 0)
    {
        if (tank < 1 || tank > MaxClients || g_NativeRockIntent[tank].generation != intent.generation) return;
        TR_BaitRockCancelWindup(tank);
    }
    else
    {
        if (slot >= TR_BAIT_REPLICA_SLOTS || g_ReplicaRockIntent[slot].generation != intent.generation) return;
        TR_BaitRockCancelReplicaWindup(slot);
    }

    int target = intent.targetUid > 0 ? GetClientOfUserId(intent.targetUid) : 0;
    if (!TR_BaitRockHuman(target) || g_RockClientLife[target] != intent.targetLife)
    {
        // A lethal hit can advance the victim's life inside Release itself.
        // Preserve the positive evidence without creating a stale candidate.
        if (intent.earlyTarget) g_iStatBaitRockEarlyHits++;
        else g_iStatBaitRockInvalid++;
        return;
    }

    float distance = intent.distance;
    int throwerUid = 0;
    if (slot < 0)
    {
        if (!g_bGlowNativeTargetReady || !TR_IsAiTank(tank)
            || g_iTankLifeGen[tank] != intent.tankLife
            || g_fTankPendingActivation[tank] <= 0.0
            || (intent.releaseTime - g_fTankPendingActivation[tank]) > TR_ROCK_WINDUP_LIMIT
            || intent.observedAt <= 0.0
            || intent.releaseEngineTime < intent.observedAt
            || (intent.releaseEngineTime - intent.observedAt) > TR_GLOW_NATIVE_OBS_TTL
            || TR_BaitRockGetThrower(rock) != tank)
        {
            g_iStatBaitRockRejected++;
            return;
        }
        throwerUid = GetClientUserId(tank);
    }
    else
    {
        if (tank <= MaxClients || !IsValidEntity(tank)
            || g_TCActorBirths[slot] != intent.tankLife
            || g_TCEntityRefs[slot] != EntIndexToEntRef(tank)
            || g_TCCombat[slot].attackTargetUid != intent.targetUid
            || TC_CombatHealth(slot) <= 0)
        {
            return;
        }
    }

    if (!(distance >= 0.0 && distance <= TR_BAIT_ROCK_MAX_EDGE_DIST))
    {
        g_iStatBaitRockRejected++;
        TR_TraceEvent("骗饼离手超距排除：slot=%d tank=%d targetUid=%d edge=%.2fu (> %.1fu)",
            slot, tank, intent.targetUid, distance, TR_BAIT_ROCK_MAX_EDGE_DIST);
        return;
    }

    int tick = intent.releaseTick;
    float gameNow = intent.releaseTime;
    // 采用 OnGameFrame 纯净服务器 curtime 消除 AI Tank m_nTickBase 超前偏置，且严禁混用跨图不归零的 GetGameTickCount()
    float baseGameNow = (g_fBaitRockLastFrameGameTime > 0.0 && g_fBaitRockLastFrameGameTime < gameNow)
        ? g_fBaitRockLastFrameGameTime : (gameNow - 0.12);
    float minStamp = baseGameNow - (TR_TickInterval() * 2.0);
    if (minStamp < 0.0) minStamp = 0.0;

    TR_BaitRock shot;
    shot.rockRef = rockRef;
    shot.throwGen = intent.generation;
    shot.roundGen = g_RockRoundGen;
    shot.tankId = slot < 0 ? throwerUid : EntIndexToEntRef(tank);
    shot.replicaSlot = slot;
    shot.tankLife = intent.tankLife;
    shot.tankEpoch = slot < 0 ? g_RockClientLife[tank] : 0;
    shot.tankSerial = slot < 0 ? GetClientSerial(tank) : 0;
    shot.disputed = intent.disputed;
    shot.targetUid = intent.targetUid;
    shot.targetLife = intent.targetLife;
    shot.targetWasIncap = intent.targetWasIncap;
    shot.releaseTick = tick;
    shot.releaseTime = gameNow;
    shot.releaseEngineTime = intent.releaseEngineTime;
    shot.minReleaseStamp = minStamp;
    shot.expires = shot.releaseEngineTime + TR_ROCK_SETTLE_MAX_AGE;
    // The forward carries the requested origin, which may have been changed.
    // Never turn a request into a sampled segment or a knockdown location.
    #pragma unused releasePos
    float actual[3], velocity[3];
    shot.hasLastPos = TR_BaitRockReadKinematics(rock, actual, velocity);
    shot.lastRockPos[0] = actual[0];
    shot.lastRockPos[1] = actual[1];
    shot.lastRockPos[2] = actual[2];

    for (int c = 0; c <= MAXPLAYERS; c++)
        shot.initKnockStamp[c] = g_ReleaseKnock[index][c];

    // 检出 OnRelease Pre..Post 期间可能提前触发的 0-tick 早到引爆与早到命中
    int earlyDetTick = 0;
    if (TR_BaitRockConsumeEarlyDetonate(rockRef, earlyDetTick))
    {
        shot.detonateTick = earlyDetTick;
    }
    else if (ended)
    {
        // The exact release frame outlives the bounded early-event ring.
        shot.detonateTick = tick;
    }

    if (intent.earlyTarget || TR_BaitRockCheckEarlyHit(rockRef, shot.targetUid))
    {
        shot.hitTarget = true;
        shot.hitVictimUid = shot.targetUid;
        g_iStatBaitRockEarlyHits++;
    }

    int newRow = g_BaitRocks.PushArray(shot);
    if (slot < 0) g_iStatBaitRockCandidatesNative++;
    else g_iStatBaitRockCandidatesReplica++;

    if (!shot.hitTarget) TR_BaitRockPollKnockdownForRow(newRow);
}

// ---------------------------------------------------------------- 待决窗口期禁拳查询（命中瞬间微秒级解锁）
bool TR_BaitRockIsPunchLocked(int tankClient)
{
    if (!TR_BaitRockEnabled() || g_BaitRocks == null || !g_BaitRocks.Length)
    {
        return false;
    }
    if (tankClient < 1 || tankClient > MaxClients || !TR_IsAiTank(tankClient))
    {
        return false;
    }
    int uid = GetClientUserId(tankClient);
    int life = g_iTankLifeGen[tankClient];
    if (uid <= 0 || life <= 0)
    {
        return false;
    }
    float engNow = GetEngineTime();
    for (int i = 0; i < g_BaitRocks.Length; i++)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.replicaSlot >= 0 || shot.roundGen != g_RockRoundGen
            || shot.tankId != uid || shot.tankLife != life || shot.hitTarget)
        {
            continue;
        }
        if (!(engNow < shot.expires))
        {
            continue;
        }
        int target = shot.targetUid > 0 ? GetClientOfUserId(shot.targetUid) : 0;
        if (!TR_BaitRockTargetValid(target, shot.targetLife, shot.targetWasIncap))
        {
            continue;
        }
        int rockEnt = EntRefToEntIndex(shot.rockRef);
        bool rockAlive = (rockEnt != INVALID_ENT_REFERENCE && IsValidEntity(rockEnt));
        if (!rockAlive && shot.detonateTick == 0)
        {
            continue;
        }
        return true;
    }
    return false;
}

bool TR_BaitRockIsReplicaPunchLocked(int replicaSlot)
{
    if (!TR_BaitRockEnabled() || g_BaitRocks == null || !g_BaitRocks.Length)
    {
        return false;
    }
    if (replicaSlot < 0 || replicaSlot >= TR_BAIT_REPLICA_SLOTS)
    {
        return false;
    }
    int entRef = g_TCEntityRefs[replicaSlot];
    int life = g_TCActorBirths[replicaSlot];
    if (entRef == 0 || life <= 0 || TC_CombatHealth(replicaSlot) <= 0)
    {
        return false;
    }
    int ent = EntRefToEntIndex(entRef);
    if (ent <= MaxClients || !IsValidEntity(ent))
    {
        return false;
    }
    float engNow = GetEngineTime();
    for (int i = 0; i < g_BaitRocks.Length; i++)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.replicaSlot != replicaSlot || shot.roundGen != g_RockRoundGen
            || shot.tankId != entRef || shot.tankLife != life || shot.hitTarget)
        {
            continue;
        }
        if (!(engNow < shot.expires))
        {
            continue;
        }
        int target = shot.targetUid > 0 ? GetClientOfUserId(shot.targetUid) : 0;
        if (!TR_BaitRockTargetValid(target, shot.targetLife, shot.targetWasIncap))
        {
            continue;
        }
        int rockEnt = EntRefToEntIndex(shot.rockRef);
        bool rockAlive = (rockEnt != INVALID_ENT_REFERENCE && IsValidEntity(rockEnt));
        if (!rockAlive && shot.detonateTick == 0)
        {
            continue;
        }
        return true;
    }
    return false;
}

void TR_BaitRockNotePunchBlocked(int tankClient, const char[] source)
{
    if (tankClient < 1 || tankClient > MaxClients || g_BaitRocks == null)
    {
        return;
    }
    int uid = GetClientUserId(tankClient);
    int curThrowGen = 0;
    for (int i = 0; i < g_BaitRocks.Length; i++)
    {
        if (g_BaitRocks.Get(i, TR_BaitRock::replicaSlot) < 0
            && g_BaitRocks.Get(i, TR_BaitRock::tankId) == uid
            && !g_BaitRocks.Get(i, TR_BaitRock::hitTarget))
        {
            curThrowGen = g_BaitRocks.Get(i, TR_BaitRock::throwGen);
            break;
        }
    }
    if (curThrowGen > 0 && g_iBaitRockPunchBlockLogGen[tankClient] != curThrowGen)
    {
        g_iBaitRockPunchBlockLogGen[tankClient] = curThrowGen;
        g_iStatBaitRockPunchBlocked++;
        TR_TraceEvent("骗饼待决禁拳拦截：Tank#%d userid=%d throw=%d 入口=%s",
            tankClient, uid, curThrowGen, source);
    }
}

// ---------------------------------------------------------------- 多通道 OR 命中否决入口
int TR_BaitRockResolveDamageRock(int inflictor, int weapon)
{
    if (TR_BaitRockIsTankRockEntity(inflictor))
    {
        return inflictor;
    }
    if (TR_BaitRockIsTankRockEntity(weapon))
    {
        return weapon;
    }
    return 0;
}

// Pre and Alive are proposals. Keep exact context for synchronous events
// and a Post whose inflictor has disappeared, without claiming a hit yet.
void TR_BaitRockOnTakeDamagePre(int victim, int inflictor, int weapon)
{
    int d = g_BaitDamageDepth++;
    if (d >= TR_BAIT_ROCK_STACK_MAX) return;
    int rock = TR_BaitRockResolveDamageRock(inflictor, weapon);
    g_BaitDamageVictim[d] = victim;
    g_BaitDamageTick[d] = GetGameTickCount();
    g_BaitDamageIndex[d] = rock;
    g_BaitDamageRef[d] = rock > MaxClients ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;
}

void TR_BaitRockOnTakeDamageAlive(int victim, int inflictor, int weapon)
{
    int d = g_BaitDamageDepth - 1;
    if (d < 0 || d >= TR_BAIT_ROCK_STACK_MAX || g_BaitDamageVictim[d] != victim) return;
    int rock = TR_BaitRockResolveDamageRock(inflictor, weapon);
    if (rock <= MaxClients) return;
    g_BaitDamageIndex[d] = rock;
    g_BaitDamageRef[d] = EntIndexToEntRef(rock);
}

void TR_BaitRockOnTakeDamagePost(int victim, int inflictor, int weapon, float damage)
{
    int d = g_BaitDamageDepth - 1;
    int saved = TR_BaitRockPeekActiveDamageRockRef(victim);
    if (g_BaitDamageDepth > 0) g_BaitDamageDepth--;
    if (damage <= 0.0 || !TR_BaitRockIsSurvivorTeamClient(victim)) return;
    int rock = TR_BaitRockResolveDamageRock(inflictor, weapon);
    int ref = rock > MaxClients ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;
    if (saved != INVALID_ENT_REFERENCE && (g_BaitDamageIndex[d] == inflictor || g_BaitDamageIndex[d] == weapon))
    {
        // A recycled edict cannot own the preceding damage call.
        if (ref != INVALID_ENT_REFERENCE && ref != saved) rock = 0;
        ref = saved;
    }
    if (ref == INVALID_ENT_REFERENCE) return;
    int thrower = TR_BaitRockGetThrower(rock);
    int uid = (thrower >= 1 && thrower <= MaxClients && IsClientInGame(thrower)) ? GetClientUserId(thrower) : 0;
    TR_BaitRockRecordHitByRef(ref, uid, TR_ActiveReplicaSlot(), victim, "OnTakeDamagePost");
}

// 通道 3：player_hurt / player_incapacitated / player_death 游戏事件（weapon == "tank_rock"）
void TR_BaitRockOnGameEventHit(int victim, int attacker, const char[] weapon, const char[] eventName)
{
    if (!TR_BaitRockIsSurvivorTeamClient(victim))
    {
        return;
    }
    if (!StrEqual(weapon, "tank_rock", false))
    {
        return;
    }

    int rockRef = TR_BaitRockPeekActiveDamageRockRef(victim);
    if (rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        rockRef = TR_BaitRockPeekActiveBounceRockRef();
    }

    int attackerUid = (attacker >= 1 && attacker <= MaxClients && IsClientConnected(attacker))
        ? GetClientUserId(attacker) : 0;
    char tag[48];
    Format(tag, sizeof(tag), "通道3·%s", eventName);
    TR_BaitRockRecordHitByRef(rockRef, attackerUid, TR_ActiveReplicaSlot(), victim, tag);
}

int TR_BaitRockFindMountedGunOperator(int gunEnt)
{
    if (gunEnt <= MaxClients || !IsValidEntity(gunEnt))
    {
        return 0;
    }
    char cls[40];
    if (!GetEntityClassname(gunEnt, cls, sizeof(cls)))
    {
        return 0;
    }
    if (!StrEqual(cls, "prop_minigun") && !StrEqual(cls, "prop_mounted_machine_gun") && !StrEqual(cls, "prop_minigun_l4d1"))
    {
        return 0;
    }
    if (HasEntProp(gunEnt, Prop_Send, "m_owner"))
    {
        int owner = GetEntPropEnt(gunEnt, Prop_Send, "m_owner");
        if (TR_BaitRockIsSurvivorTeamClient(owner))
        {
            return owner;
        }
    }
    if (HasEntProp(gunEnt, Prop_Send, "m_hOwnerEntity"))
    {
        int owner = GetEntPropEnt(gunEnt, Prop_Send, "m_hOwnerEntity");
        if (TR_BaitRockIsSurvivorTeamClient(owner))
        {
            return owner;
        }
    }
    float gPos[3];
    if (HasEntProp(gunEnt, Prop_Data, "m_vecAbsOrigin"))
    {
        GetEntPropVector(gunEnt, Prop_Data, "m_vecAbsOrigin", gPos);
    }
    else if (HasEntProp(gunEnt, Prop_Send, "m_vecOrigin"))
    {
        GetEntPropVector(gunEnt, Prop_Send, "m_vecOrigin", gPos);
    }
    for (int c = 1; c <= MaxClients; c++)
    {
        if (!TR_BaitRockIsSurvivorTeamClient(c))
        {
            continue;
        }
        if (HasEntProp(c, Prop_Send, "m_hUseEntity") && GetEntPropEnt(c, Prop_Send, "m_hUseEntity") == gunEnt)
        {
            return c;
        }
        bool usingGun = (HasEntProp(c, Prop_Send, "m_usingMountedGun") && GetEntProp(c, Prop_Send, "m_usingMountedGun") > 0)
            || (HasEntProp(c, Prop_Send, "m_usingMountedWeapon") && GetEntProp(c, Prop_Send, "m_usingMountedWeapon") > 0);
        if (usingGun)
        {
            float cPos[3];
            GetClientAbsOrigin(c, cPos);
            if (GetVectorDistance(cPos, gPos) <= 96.0)
            {
                return c;
            }
        }
    }
    return 0;
}

// 通道 1：CTankRock::BounceTouch Pre / Post / PostHandled
// 经 server.dll (0x10368400) 与 Left4DHooks 源码实证：
//   - 安全屋防穿门拦截在 +0x2D3 直接 ret 4 返回，既不触发 OnKnockdown(2) 也不调用 CTankRock::Detonate()；
//   - 真实命中生还者（含真人与生还者 Bot、god 1 无敌、固定机枪重定向及补位 worldspawn=0 石头命中倒地/站立生还者）
//     必在栈内触发 OnKnockdown(2)（m_knockdownReason==2 刷新时间戳）或同步调用 CTankRock::Detonate()。
public Action L4D_TankRock_BounceTouch(int tank, int rock, int other)
{
    #pragma unused tank
    int rockRef = (rock > MaxClients && IsValidEntity(rock)) ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;
    float preKnock = (other >= 1 && other <= MaxClients && IsClientInGame(other))
        ? TR_BaitRockReadKnockdownStamp(other) : 0.0;
    int preGunOp = (other > MaxClients) ? TR_BaitRockFindMountedGunOperator(other) : 0;

    if (g_iBounceStackDepth == 0 && other > MaxClients)
    {
        // 若碰撞对象为固定机枪等道具，预存全场生还者击飞时间戳以捕获引擎内部机枪手重定向击飞
        TR_BaitRockSnapshotAllKnockdowns(g_fBouncePropPreKnock);
    }
    if (g_iBounceStackDepth < TR_BAIT_ROCK_STACK_MAX)
    {
        g_iBounceStackRockRef[g_iBounceStackDepth] = rockRef;
        g_iBounceStackOther[g_iBounceStackDepth] = other;
        g_bBounceStackDetonated[g_iBounceStackDepth] = false;
        g_fBounceStackPreKnock[g_iBounceStackDepth] = preKnock;
        g_iBounceStackGunOperator[g_iBounceStackDepth] = preGunOp;
    }
    g_iBounceStackDepth++;

    if (rockRef != INVALID_ENT_REFERENCE && other >= 1 && other <= MaxClients && IsClientInGame(other))
    {
        int row = TR_BaitRockFindByRef(rockRef);
        if (row >= 0)
        {
            TR_BaitRock shot;
            g_BaitRocks.GetArray(row, shot);
            if (TR_BaitRockIsProtectedVictim(shot, other))
            {
                shot.preTouchTick = GetGameTickCount();
                g_BaitRocks.SetArray(row, shot);
            }
        }
    }
    return Plugin_Continue;
}

int TR_BaitRockPopTouch(int other, bool &detonated, float &preKnock, int &gunOp)
{
    if (g_iBounceStackDepth <= 0) return INVALID_ENT_REFERENCE;
    int d = --g_iBounceStackDepth;
    if (d >= TR_BAIT_ROCK_STACK_MAX || g_iBounceStackOther[d] != other) return INVALID_ENT_REFERENCE;
    // Read the Pre reference even when the entity index has been recycled.
    detonated = g_bBounceStackDetonated[d];
    preKnock = g_fBounceStackPreKnock[d];
    gunOp = g_iBounceStackGunOperator[d];
    return g_iBounceStackRockRef[d];
}

public void L4D_TankRock_BounceTouch_Post(int tank, int rock, int other)
{
    bool detonatedInTouch;
    float preKnock;
    int preGunOp;
    int rockRef = TR_BaitRockPopTouch(other, detonatedInTouch, preKnock, preGunOp);
    if (!rockRef || rockRef == INVALID_ENT_REFERENCE) return;
    if (EntRefToEntIndex(rockRef) == rock) TR_ReleaseImpact(tank, rock, false);

    int throwerUid = (tank >= 1 && tank <= MaxClients && IsClientConnected(tank)) ? GetClientUserId(tank) : 0;

    // 1) 直接接触生还者（真人或生还者 Bot）：栈内触发石头击飞或通过防穿门门控在生还者身上引爆碎裂
    if (other >= 1 && other <= MaxClients && IsClientInGame(other))
    {
        if (TR_BaitRockIsSurvivorTeamClient(other))
        {
            float postKnock = TR_BaitRockReadKnockdownStamp(other);
            int reason = HasEntProp(other, Prop_Send, "m_knockdownReason")
                ? GetEntProp(other, Prop_Send, "m_knockdownReason") : 0;
            bool knocked = (postKnock > preKnock + 0.001 && reason == TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK);
            if (knocked)
            {
                g_iLastClaimedKnockRockRef[other] = rockRef;
                g_fLastClaimedKnockStamp[other] = postKnock;
            }
            if (knocked || detonatedInTouch)
            {
                TR_BaitRockRecordHitByRef(rockRef, throwerUid, TR_ActiveReplicaSlot(), other,
                    knocked ? "通道1·BounceTouch击飞实证" : "通道1·BounceTouch生还者引爆实证");
            }
        }
        return;
    }

    // 2) 接触固定机枪等实体并在栈内重定向击飞或引爆命中了操控机枪的生还者
    if (other > MaxClients)
    {
        bool matchedRedirect = false;
        if (g_iBounceStackDepth == 0)
        {
            for (int c = 1; c <= MaxClients; c++)
            {
                if (!TR_BaitRockIsSurvivorTeamClient(c))
                {
                    continue;
                }
                float postKnock = TR_BaitRockReadKnockdownStamp(c);
                int reason = HasEntProp(c, Prop_Send, "m_knockdownReason")
                    ? GetEntProp(c, Prop_Send, "m_knockdownReason") : 0;
                if (postKnock > g_fBouncePropPreKnock[c] + 0.001 && reason == TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK)
                {
                    g_iLastClaimedKnockRockRef[c] = rockRef;
                    g_fLastClaimedKnockStamp[c] = postKnock;
                    TR_BaitRockRecordHitByRef(rockRef, throwerUid, TR_ActiveReplicaSlot(), c,
                        "通道1·BounceTouch重定向击飞实证");
                    matchedRedirect = true;
                }
            }
        }
        if (!matchedRedirect && detonatedInTouch)
        {
            int gunOp = TR_BaitRockIsSurvivorTeamClient(preGunOp) ? preGunOp : TR_BaitRockFindMountedGunOperator(other);
            if (TR_BaitRockIsSurvivorTeamClient(gunOp))
            {
                TR_BaitRockRecordHitByRef(rockRef, throwerUid, TR_ActiveReplicaSlot(), gunOp,
                    "通道1·BounceTouch机枪手引爆实证");
            }
        }
    }
}

public void L4D_TankRock_BounceTouch_PostHandled(int tank, int rock, int other)
{
    #pragma unused rock
    bool detonatedInTouch;
    float preKnock;
    int gunOp;
    int rockRef = TR_BaitRockPopTouch(other, detonatedInTouch, preKnock, gunOp);
    if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE && TR_BaitRockIsSurvivorTeamClient(other))
    {
        float postKnock = TR_BaitRockReadKnockdownStamp(other);
        int reason = HasEntProp(other, Prop_Send, "m_knockdownReason")
            ? GetEntProp(other, Prop_Send, "m_knockdownReason") : 0;
        bool knocked = (postKnock > preKnock + 0.001 && reason == TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK);
        if (knocked)
        {
            g_iLastClaimedKnockRockRef[other] = rockRef;
            g_fLastClaimedKnockStamp[other] = postKnock;
        }
        if (knocked || detonatedInTouch)
        {
            int throwerUid = (tank >= 1 && tank <= MaxClients && IsClientConnected(tank)) ? GetClientUserId(tank) : 0;
            TR_BaitRockRecordHitByRef(rockRef, throwerUid, TR_ActiveReplicaSlot(), other,
                knocked ? "通道1·BounceTouch_PostHandled击飞实证" : "通道1·BounceTouch_PostHandled引爆实证");
        }
    }
}

void TR_BaitRockDetonate(int tank, int rock)
{
    TR_BaitRockOnRockFinished(rock, "OnDetonate");
    if (rock <= MaxClients)
    {
        return;
    }
    int rockRef = IsValidEntity(rock) ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;

    // 若正处于 BounceTouch 同步调用栈内，标记该层接触已真实触发 CTankRock::Detonate()
    for (int d = g_iBounceStackDepth - 1; d >= 0; d--)
    {
        if (d < TR_BAIT_ROCK_STACK_MAX && rockRef != INVALID_ENT_REFERENCE && g_iBounceStackRockRef[d] == rockRef)
        {
            g_bBounceStackDetonated[d] = true;
            break;
        }
    }

    int row = TR_BaitRockFindByRef(rockRef);
    if (row < 0)
    {
        // 若在 OnRelease Pre..Post 同栈内发生 0-tick 提前引爆，记入早到引爆缓冲供入队时同步
        if (rockRef != INVALID_ENT_REFERENCE && TR_ReleaseInProgress(rockRef))
        {
            int thrower = TR_BaitRockGetThrower(rock);
            for (int d = 0; d < sizeof(g_ReleaseIntent); d++)
            {
                if (g_ReleaseIntent[d].preRockRef != rockRef) continue;
                int uid = g_ReleaseIntent[d].throwerUid;
                int source = uid ? GetClientOfUserId(uid) : 0;
                if ((uid && (source <= 0 || (tank != source && thrower != source)))
                    || (tank > 0 && tank != source) || (thrower > 0 && thrower != source))
                    g_ReleaseIntent[d].disputed = true;
            }
            TR_BaitRockRecordEarlyDetonate(rockRef, tank);
        }
        return;
    }

    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    int owner = TR_BaitRockGetThrower(rock);
    int expected = shot.replicaSlot < 0 ? GetClientOfUserId(shot.tankId) : 0;
    if ((shot.replicaSlot < 0 && (expected <= 0 || (tank != expected && owner != expected)
            || (tank > 0 && tank != expected) || (owner > 0 && owner != expected)))
        || (shot.replicaSlot >= 0 && (tank > 0 || owner > 0)))
    {
        shot.disputed = true;
    }

    float rPos[3], rVel[3];
    if (TR_BaitRockReadKinematics(rock, rPos, rVel))
    {
        shot.hasLastPos = true;
        shot.lastRockPos[0] = rPos[0];
        shot.lastRockPos[1] = rPos[1];
        shot.lastRockPos[2] = rPos[2];
    }
    if (shot.detonateTick == 0)
    {
        shot.detonateTick = GetGameTickCount();
    }
    g_BaitRocks.SetArray(row, shot);
}

void TR_BaitRockDestroyed(int rock)
{
    TR_BaitRockOnRockFinished(rock, "OnEntityDestroyed");
    int row = TR_BaitRockFind(rock);
    if (row < 0)
    {
        return;
    }
    int detTick = g_BaitRocks.Get(row, TR_BaitRock::detonateTick);
    if (detTick > 0 || g_BaitRocks.Get(row, TR_BaitRock::hitTarget))
    {
        if (!g_BaitRocks.Get(row, TR_BaitRock::destroyed))
            g_BaitRocks.Set(row, GetGameTickCount(), TR_BaitRock::terminalTick);
        g_BaitRocks.Set(row, true, TR_BaitRock::destroyed);
    }
    else
    {
        g_iStatBaitRockDeleted++;
        // 无正常 OnDetonate 的异常删除：一律仅清理状态，严禁当作骗饼成功自动处死。
        g_iStatBaitRockCancelled++;
        TR_TraceEvent("骗饼取消（无 OnDetonate 异常删除）：slot=%d throw=%d rockRef=%d",
            g_BaitRocks.Get(row, TR_BaitRock::replicaSlot),
            g_BaitRocks.Get(row, TR_BaitRock::throwGen),
            g_BaitRocks.Get(row, TR_BaitRock::rockRef));
        g_BaitRocks.Erase(row);
    }
}

bool TR_BaitRockWaiting(int tankId, int slot)
{
    if (g_BaitRocks == null)
    {
        return false;
    }
    for (int i = 0; i < g_BaitRocks.Length; i++)
    {
        if (g_BaitRocks.Get(i, TR_BaitRock::tankId) == tankId
            && g_BaitRocks.Get(i, TR_BaitRock::replicaSlot) == slot)
        {
            return true;
        }
    }
    return false;
}

// Another explicit kill path or credited attacker supersedes our request.
// Do not report its death as a bait result or retry it on the next tick.
void TR_BaitRockOtherCause(int client)
{
    if (client > 0 && client <= MaxClients) g_BaitRequest[client] = 0;
}

void TR_BaitRockForgetRequest(const TR_BaitRock shot)
{
    if (!shot.tries || shot.replicaSlot >= 0) return;
    int client = GetClientOfUserId(shot.tankId);
    if (client > 0 && g_BaitRequest[client] == shot.throwGen) g_BaitRequest[client] = 0;
}

void TR_BaitRockConfirmed(bool replica)
{
    if (replica) g_iStatBaitRockSlaysReplica++;
    else g_iStatBaitRockSlaysNative++;
    g_iStatBaitRockSlayDetonate++;
}

bool TR_BaitRockSameBot(const TR_BaitRock shot, int client)
{
    return client > 0 && client <= MaxClients && IsClientInGame(client)
        && shot.roundGen == g_RockRoundGen && GetClientFromSerial(shot.tankSerial) == client
        && GetClientUserId(client) == shot.tankId && IsFakeClient(client)
        && GetClientTeam(client) == 3 && GetEntProp(client, Prop_Send, "m_zombieClass") == 8
        && g_RockClientLife[client] == shot.tankEpoch && g_iTankLifeGen[client] == shot.tankLife;
}

bool TR_BaitRockObservedDead(const TR_BaitRock shot, int client)
{
    return shot.tries > 0 && !shot.disputed && !shot.hitTarget && TR_BaitRockSameBot(shot, client) && !IsPlayerAlive(client);
}

bool TR_BaitRockValidOwner(const TR_BaitRock shot, int tank)
{
    int slot = shot.replicaSlot;
    if (slot < 0)
        return TR_BaitRockSameBot(shot, tank) && TR_CanNativeTankReleaseSlot(tank)
            && (!HasEntProp(tank, Prop_Send, "m_isIncapacitated") || !GetEntProp(tank, Prop_Send, "m_isIncapacitated"));
    return slot < TR_BAIT_REPLICA_SLOTS && tank > MaxClients && IsValidEntity(tank)
        && g_TCEntityRefs[slot] == shot.tankId && g_TCActorBirths[slot] == shot.tankLife
        && TC_CombatHealth(slot) > 0;
}

bool TR_BaitRockMayFinishKill(int tank, int generation)
{
    if (!TR_BaitRockEnabled() || g_BaitRequest[tank] != generation) return false;
    int row = g_BaitRocks.FindValue(generation, TR_BaitRock::throwGen);
    if (row < 0) return false;
    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    return !shot.hitTarget && !shot.disputed && TR_BaitRockValidOwner(shot, tank)
        && TR_BaitRockTargetValid(GetClientOfUserId(shot.targetUid), shot.targetLife, shot.targetWasIncap);
}

// Removal may be deferred. Never issue an input against a recycled slot.
void TR_BaitRockObserveRemoval(int slot, int tick)
{
    int ref = g_BaitRemovedRef[slot];
    if (!ref) return;
    if (EntRefToEntIndex(ref) == INVALID_ENT_REFERENCE && g_TCEntityRefs[slot] != ref)
    {
        TR_BaitRockConfirmed(true);
        g_BaitRemovedRef[slot] = 0;
    }
    else if (tick > g_BaitRemovedTick[slot] + TR_BAIT_ROCK_DESTROY_GRACE_TICKS)
    {
        g_iStatBaitRockUnconfirmed++;
        g_BaitRemovedRef[slot] = 0;
    }
}

void TR_BaitRockCancelRow(int row, const TR_BaitRock shot)
{
    TR_BaitRockForgetRequest(shot);
    if (shot.hitTarget) g_iStatBaitRockBlockedHit++;
    else g_iStatBaitRockCancelled++;
    g_BaitRocks.Erase(row);
}

void TR_BaitRockSettle(int row, int tick)
{
    TR_BaitRockPollKnockdownForRow(row);
    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    int slot = shot.replicaSlot;
    int tank = slot < 0 ? GetClientOfUserId(shot.tankId) : EntRefToEntIndex(shot.tankId);
    if (shot.hitTarget)
    {
        TR_BaitRockCancelRow(row, shot);
        return;
    }
    if (slot < 0 && tank > 0 && g_BaitRequest[tank] == shot.throwGen && TR_BaitRockObservedDead(shot, tank))
    {
        TR_BaitRockConfirmed(false);
        TR_BaitRockForgetRequest(shot);
        g_BaitRocks.Erase(row);
        return;
    }

    int rock = EntRefToEntIndex(shot.rockRef);
    bool live = rock > MaxClients && IsValidEntity(rock);
    int target = GetClientOfUserId(shot.targetUid);
    if (shot.roundGen != g_RockRoundGen || !TR_BaitRockValidOwner(shot, tank)
        || !TR_BaitRockTargetValid(target, shot.targetLife, shot.targetWasIncap))
    {
        g_iStatBaitRockInvalid++;
    }
    else if (slot < 0 && shot.tries && g_BaitRequest[tank] != shot.throwGen) g_iStatBaitRockInvalid++;
    else if (!(GetEngineTime() < shot.expires)) g_iStatBaitRockTimeout++;
    else if (!shot.detonateTick)
    {
        if (live)
        {
            int owner = TR_BaitRockGetThrower(rock);
            if (slot < 0 ? owner == tank : owner <= 0) return;
            g_iStatBaitRockUnknown++;
        }
        else g_iStatBaitRockDeleted++;
    }
    else if (live)
    {
        if (tick <= shot.detonateTick + TR_BAIT_ROCK_DESTROY_GRACE_TICKS) return;
        g_iStatBaitRockNoEnd++;
    }
    else
    {
        // Some OnEntityDestroyed callbacks no longer expose a valid handle.
        // Start the same grace period at the first observed disappearance.
        if (!shot.terminalTick)
        {
            g_BaitRocks.Set(row, tick, TR_BaitRock::terminalTick);
            return;
        }
        if (tick <= shot.terminalTick + TR_BAIT_ROCK_DESTROY_GRACE_TICKS) return;
        if (shot.disputed) g_iStatBaitRockUnknown++;
        else if (slot >= 0)
        {
            if (g_BaitRemovedRef[slot]) return;
            g_iStatBaitRockVerdicts++;
            g_iStatBaitRockRequests++;
            g_BaitRocks.Erase(row);
            g_BaitRemovedRef[slot] = shot.tankId;
            g_BaitRemovedTick[slot] = tick;
            TC_RemoveReplica(slot);
            TR_BaitRockObserveRemoval(slot, tick);
            return;
        }
        else if (g_BaitRequest[tank] && g_BaitRequest[tank] != shot.throwGen)
        {
            // Another miss of this same life already owns a bounded request.
            g_iStatBaitRockInvalid++;
        }
        else
        {
            if (shot.tries && tick < shot.requestedAt + 2) return;
            if (shot.tries < 2)
            {
                if (!shot.tries) g_iStatBaitRockVerdicts++;
                shot.tries++;
                shot.requestedAt = tick;
                g_BaitRocks.SetArray(row, shot);
                g_BaitRequest[tank] = shot.throwGen;
                g_iStatBaitRockRequests++;
                // Death may synchronously erase this and other rows. Only
                // actual death of the original bot can confirm the request.
                bool returned = TR_KillTank(tank, "骗饼处死", true, shot.throwGen);
                if (g_BaitRequest[tank] != shot.throwGen) return;
                if (returned && TR_BaitRockObservedDead(shot, tank))
                {
                    TR_BaitRockConfirmed(false);
                    TR_BaitRockForgetRequest(shot);
                    int current = TR_BaitRockFindByRef(shot.rockRef);
                    if (current >= 0 && g_BaitRocks.Get(current, TR_BaitRock::throwGen) == shot.throwGen)
                        g_BaitRocks.Erase(current);
                }
                return;
            }
            g_iStatBaitRockUnconfirmed++;
        }
    }
    TR_BaitRockCancelRow(row, shot);
}

void TR_BaitRockFrame()
{
    // A native error can unwind the calling frame. Never latch the guard
    // beyond its tick. Normal synchronous callbacks cannot run a second pass.
    if (g_BaitSettling && g_BaitSettlementTick == GetGameTickCount()) return;
    g_BaitSettlementTick = GetGameTickCount();
    g_BaitSettling = true;
    TR_ReleasePoll();
    g_iBounceStackDepth = 0;
    g_BaitDamageDepth = 0;
    if (TR_IsMapRunning() && !g_bMapEnding) g_fBaitRockLastFrameGameTime = GetGameTime();
    TR_BaitRockPollDeferredKicks();

    int tick = GetGameTickCount();
    for (int slot = 0; slot < TR_BAIT_REPLICA_SLOTS; slot++)
        if (g_BaitRemovedRef[slot]) TR_BaitRockObserveRemoval(slot, tick);

    if (TR_BaitRockPendingCount() && !TR_BaitRockEnabled()) TR_BaitRockReset();
    int generation = g_RockRoundGen;
    // No detached verdict list or 64-entry cap. A callback can mark, clear
    // or replace any remaining row. Re-read it immediately before execution.
    for (int i = TR_BaitRockPendingCount() - 1; i >= 0 && generation == g_RockRoundGen; i--)
    {
        if (i >= g_BaitRocks.Length) continue;
        TR_BaitRockSettle(i, tick);
    }
    g_BaitSettling = false;
}

void TR_BaitRockReport(int client, File file)
{
    if (file == null)
    {
        TR_Reply(client, "骗饼判罚 %d | 执行请求 %d | 复核未确认 %d | 波及旁人 %d",
            g_iStatBaitRockVerdicts, g_iStatBaitRockRequests, g_iStatBaitRockUnconfirmed, g_iStatBaitRockOther);
        TR_Reply(client, "资格拒绝 %d | 失效 %d | 归因不明 %d | 超时 %d | 异常删除 %d | 引爆未销毁 %d",
            g_iStatBaitRockRejected, g_iStatBaitRockInvalid, g_iStatBaitRockUnknown,
            g_iStatBaitRockTimeout, g_iStatBaitRockDeleted, g_iStatBaitRockNoEnd);
        return;
    }
    file.WriteLine("bait_rock_verdicts=%d bait_rock_requests=%d bait_rock_unconfirmed=%d bait_rock_other=%d",
        g_iStatBaitRockVerdicts, g_iStatBaitRockRequests, g_iStatBaitRockUnconfirmed, g_iStatBaitRockOther);
    file.WriteLine("bait_rock_rejected=%d bait_rock_invalid=%d bait_rock_unknown=%d bait_rock_timeout=%d bait_rock_deleted=%d bait_rock_no_end=%d",
        g_iStatBaitRockRejected, g_iStatBaitRockInvalid, g_iStatBaitRockUnknown,
        g_iStatBaitRockTimeout, g_iStatBaitRockDeleted, g_iStatBaitRockNoEnd);
}
