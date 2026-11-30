// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run v2.3.3 骗饼极速处死层（Bait-Rock Fast-Slay — 物理不可逆越界/碎裂双判据 + 全通道 OR 命中否决 + 0-tick 防倒挂）
// 精确规则：
//   - 仅限 Tank Run 合作模式生效，默认关闭（tankrun_bait_rock_slay = 0）
//   - 覆盖原版 AI Tank（复用 ThrowRockHelper +0x34 / OnContact 只读兼容守卫，与描边开关完全解耦）
//     与容量补位 Tank（读取已提交 attackTargetUid 与实际发射石头 EntRef）
//   - 原版构建/目标读取不可靠时仅关闭原版路径并清晰说明，绝不猜测最近玩家、准星或 ChooseVictim
//   - 确认本次石头真实离手时锁定候选：仅当原锁定者是存活真人生还者且离手瞬间 3D 碰撞体边缘距在 0.0..64.0u 内
//   - 彻底废除前向弹道包络猜测（旧判据 A），仅允许以下两路 100% 物理不可逆未命中判据触发骗饼处死（幂等仅处死一次）：
//     * 判据 1（真实完全越界且背离远离 · 脱离 ProximityThink 捕获球 · 连续 3 ticks 稳定确认）：
//       1) 已真实飞行 >= 2 ticks（tick >= releaseTick + 2）且无待决接触（preTouchTick == 0）；
//       2) 相对与绝对速度严格远离态：rel = R - C_s, relVel = V_r - V_s，满足 rel·relVel > 0、rel_2D·relVel_2D > 0、
//          rel·V_r > 0 且 rel_2D·V_r2D > 0；当前点与本帧位移线段 [prevPos, R] 完全脱离引擎 ProximityThink 邻近捕获球
//          （Dist(R, C_s) > effProxRadius + 12.0，线段距 > effProxRadius + 4.0，合作默认 effProxRadius = 75.0u）；
//          且按石头满膨胀最大半宽 16.0u 计算与生还者真实 AABB 的 3D 边缘净距 >= 24.0u；
//       3) 沿水平单位向量 dir2D（speed2D > 380.0 u/s 且 speed2D > survChaseSpeed + 60.0），
//          石头满膨胀后沿完全越过生还者 AABB 最前沿外加 24.0u 裕量：
//          proj = (R_2D - P_2D)·dir2D > survHalfProj + 16.0*(|dirX| + |dirY|) + 24.0；
//       4) 连续 3 个服务器 ticks（overshootTicks >= 3）稳定满足上述全部条件，且全程未命中任何生还者（真人与 Bot）。
//     * 判据 2（真实 OnDetonate 销毁确认未命中兜底）：
//       石头在越界前撞地/撞墙/撞碎触发 OnDetonate，待次帧及实体销毁确认窗口内全部接触、伤害、事件与击飞属性结算完毕，
//       确认从未命中原锁定目标或任何在场生还者（真人与生还者 Bot）后再执行处死。
//   - 全通道 OR 命中否决（Hit Veto，覆盖全体 team==2 生还者）+ Pre 阶段提前建档 + 0-tick 早到命中缓冲：
//     * L4D_TankRock_OnRelease Pre（及补位 L4D_TankRockPrj 发射前）提前锚定 rockRef 并抓拍全场击飞计时器快照；
//     * g_EarlyRockHits[32] 环形缓冲保留近期 <= 0.50s 命中记录，即使同帧早于 TR_BaitRockReleased 入队亦立即检出置 hitTarget=true；
//     * 通道 1（CTankRock::BounceTouch Pre/Post/PostHandled 击飞实证、机枪手重定向与生还者同栈引爆实证，严辨安全屋防穿门假碰）、
//       通道 2（SDKHook_OnTakeDamage Pre / Alive / Post）、
//       通道 3（player_hurt / player_incapacitated / player_death 且 weapon == "tank_rock"）、
//       通道 4（接触/引爆/0-tick 活跃窗口监测 m_knockdownReason == 2 且 m_knockdownTimer 刷新）
//       任一命中原锁定目标或任何一名在场生还者（含生还者 Bot），立即置 hitTarget = true，绝不处死该 Tank 并当微秒解锁禁拳。

#if defined _tankrun_bait_rock_included
 #endinput
#endif
#define _tankrun_bait_rock_included

#define TR_BAIT_ROCK_MAX_EDGE_DIST          64.0
#define TR_BAIT_ROCK_DESTROY_GRACE_TICKS    2

#define TR_BAIT_ROCK_MAX_HALF_WIDTH         16.0
#define TR_BAIT_ROCK_OVERSHOOT_MIN_TICKS    2
#define TR_BAIT_ROCK_OVERSHOOT_MIN_SPD2D    380.0
#define TR_BAIT_ROCK_OVERSHOOT_CHASE_GAP    60.0
#define TR_BAIT_ROCK_OVERSHOOT_MIN_EDGE3D   24.0
#define TR_BAIT_ROCK_OVERSHOOT_MARGIN       24.0
#define TR_BAIT_ROCK_OVERSHOOT_TICKS_REQ    3

#define TR_BAIT_ROCK_DEFAULT_PROX_RADIUS    100.0
#define TR_BAIT_ROCK_COOP_PROX_SCALE        0.75
#define TR_BAIT_ROCK_PROX_MARGIN            12.0
#define TR_BAIT_ROCK_SEG_PROX_MARGIN        4.0

#define TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK  2
#define TR_BAIT_ROCK_KNOCKDOWN_MAX_DIST     192.0

#define TR_BAIT_ROCK_EARLY_HIT_MAX          32
#define TR_BAIT_ROCK_EARLY_HIT_TTL          0.50
#define TR_BAIT_ROCK_EARLY_DET_MAX          8
#define TR_BAIT_ROCK_STACK_MAX              8

#define TR_BAIT_ROCK_DEFER_KICK_MAX         64
#define TR_BAIT_ROCK_DEFER_KICK_TTL         5.0

#define TR_BAIT_ROCK_SLAY_NONE              0
#define TR_BAIT_ROCK_SLAY_ENVELOPE          1   // 兼容保留编号（v2.3.3 已彻底废除前向预测，恒为 0）
#define TR_BAIT_ROCK_SLAY_OVERSHOOT         2   // 判据 1：真实完全越界且背离远离连续 3 ticks
#define TR_BAIT_ROCK_SLAY_DETONATE          3   // 判据 2：真实 OnDetonate 销毁确认未命中兜底

enum struct TR_RockIntent
{
    int generation;
    int tankLife;
    int targetUid;
    int targetLife;
    int preRockRef;
    float observedAt;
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
    int overshootTicks;
    int lastEvalTick;
    bool hasLastPos;
    float lastRockPos[3];
    float initKnockStamp[MAXPLAYERS + 1];
}

enum struct TR_DeferredTankKick
{
    bool active;
    int userid;
    int rockRef;
    float expireTime;
}

ArrayList g_BaitRocks;
ConVar g_cvBaitRockRadius;
float g_fBaitRockLastFrameGameTime;
TR_RockIntent g_NativeRockIntent[MAXPLAYERS + 1];
TR_RockIntent g_ReplicaRockIntent[TR_BAIT_REPLICA_SLOTS];
int g_RockClientLife[MAXPLAYERS + 1];
int g_iBaitRockPunchBlockLogGen[MAXPLAYERS + 1];
int g_RockRoundGen;
int g_RockThrowGen;

// 0-tick 早到命中与引爆环形缓冲 + Pre 释放上下文快照
TR_EarlyRockHit g_EarlyRockHits[TR_BAIT_ROCK_EARLY_HIT_MAX];
int g_iEarlyRockHitCursor;
TR_EarlyRockDetonate g_EarlyRockDetonates[TR_BAIT_ROCK_EARLY_DET_MAX];
int g_iEarlyRockDetCursor;

int g_iActiveReplicaLaunchSlot = -1;
int g_iPreReleaseRockRef = INVALID_ENT_REFERENCE;
bool g_bPreReleaseKnockCaptured;
float g_fPreReleaseKnockStamp[MAXPLAYERS + 1];

// BounceTouch 与 OnTakeDamage 同步调用栈上下文（支持嵌套，防多石并发串台）
int g_iBounceStackDepth;
int g_iBounceStackRockRef[TR_BAIT_ROCK_STACK_MAX];
int g_iBounceStackOther[TR_BAIT_ROCK_STACK_MAX];
bool g_bBounceStackDetonated[TR_BAIT_ROCK_STACK_MAX];
float g_fBounceStackPreKnock[TR_BAIT_ROCK_STACK_MAX];
int g_iBounceStackGunOperator[TR_BAIT_ROCK_STACK_MAX];
float g_fBouncePropPreKnock[MAXPLAYERS + 1];

int g_iActiveDamageRockRef = INVALID_ENT_REFERENCE;
int g_iActiveDamageVictim;
int g_iActiveDamageTick;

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
int g_iStatBaitRockSlayEnvelope;
int g_iStatBaitRockSlayOvershoot;
int g_iStatBaitRockSlayDetonate;
int g_iStatBaitRockDeferredKicks;
int g_iStatBaitRockPunchBlocked;
int g_iStatBaitRockEarlyHits;

bool TR_BaitRockEnabled()
{
    return g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue
        && !g_bRoundEnded && !g_bMapEnding && TR_IsTankRunCoop();
}

float TR_BaitRockEffectiveProxRadius()
{
    float raw = (g_cvBaitRockRadius != null && g_cvBaitRockRadius.FloatValue > 0.0)
        ? g_cvBaitRockRadius.FloatValue : TR_BAIT_ROCK_DEFAULT_PROX_RADIUS;
    return TR_IsTankRunCoop() ? (raw * TR_BAIT_ROCK_COOP_PROX_SCALE) : raw;
}

float TR_PointToSegmentDist3D(const float pt[3], const float segA[3], const float segB[3])
{
    float abX = segB[0] - segA[0];
    float abY = segB[1] - segA[1];
    float abZ = segB[2] - segA[2];
    float abLenSq = abX * abX + abY * abY + abZ * abZ;
    if (abLenSq <= 0.000001)
    {
        return GetVectorDistance(pt, segB);
    }
    float apX = pt[0] - segA[0];
    float apY = pt[1] - segA[1];
    float apZ = pt[2] - segA[2];
    float t = (apX * abX + apY * abY + apZ * abZ) / abLenSq;
    if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
    float closePt[3];
    closePt[0] = segA[0] + t * abX;
    closePt[1] = segA[1] + t * abY;
    closePt[2] = segA[2] + t * abZ;
    return GetVectorDistance(pt, closePt);
}

// 离手入队资格：要求原锁定目标在离手瞬间为存活真人生还者
bool TR_BaitRockHuman(int client)
{
    return TR_IsSurvivor(client) && !IsFakeClient(client);
}

// 命中否决（Hit Veto）保护范围：全体生还者阵营成员（含真人与生还者 Bot，不要求受击后仍存活，覆盖死门秒杀或击倒瞬间）
bool TR_BaitRockIsSurvivorTeamClient(int client)
{
    return client >= 1 && client <= MaxClients && IsClientInGame(client) && GetClientTeam(client) == 2;
}

bool TR_BaitRockIsProtectedVictim(const TR_BaitRock shot, int victim)
{
    if (victim < 1 || victim > MaxClients || !IsClientInGame(victim))
    {
        return false;
    }
    if (TR_BaitRockIsSurvivorTeamClient(victim))
    {
        return true;
    }
    int uid = GetClientUserId(victim);
    return uid > 0 && uid == shot.targetUid;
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
    slayEnv = g_iStatBaitRockSlayEnvelope;
    slayOver = g_iStatBaitRockSlayOvershoot;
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

    g_iActiveReplicaLaunchSlot = -1;
    g_iPreReleaseRockRef = INVALID_ENT_REFERENCE;
    g_bPreReleaseKnockCaptured = false;
    g_iBounceStackDepth = 0;
    g_iActiveDamageRockRef = INVALID_ENT_REFERENCE;
    g_iActiveDamageVictim = 0;
    g_iActiveDamageTick = 0;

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
    if ((rockRef == 0 || rockRef == INVALID_ENT_REFERENCE) && throwerUid <= 0 && replicaSlot < 0)
    {
        return;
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

bool TR_BaitRockCheckEarlyHit(int rockRef, int throwerUid, int replicaSlot, int releaseTick, int &outVictimUid, char[] outSource, int sourceLen)
{
    outVictimUid = 0;
    if (sourceLen > 0) outSource[0] = '\0';
    float engNow = GetEngineTime();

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
        bool matched = false;
        if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE && g_EarlyRockHits[i].rockRef == rockRef)
        {
            matched = true;
        }
        else if ((g_EarlyRockHits[i].rockRef == 0 || g_EarlyRockHits[i].rockRef == INVALID_ENT_REFERENCE)
            && g_EarlyRockHits[i].hitTick == releaseTick)
        {
            if (replicaSlot < 0 && throwerUid > 0 && g_EarlyRockHits[i].throwerUid == throwerUid)
            {
                matched = true;
            }
            else if (replicaSlot >= 0 && g_EarlyRockHits[i].replicaSlot == replicaSlot)
            {
                matched = true;
            }
        }

        if (!matched)
        {
            continue;
        }
        int victim = GetClientOfUserId(g_EarlyRockHits[i].victimUid);
        // 允许受害者在 0-tick 已被死门秒杀（此时仍属于生还者阵营 team == 2，含真人与 Bot）
        if (TR_BaitRockIsSurvivorTeamClient(victim))
        {
            outVictimUid = g_EarlyRockHits[i].victimUid;
            if (sourceLen > 0)
            {
                strcopy(outSource, sourceLen, g_EarlyRockHits[i].source);
            }
            return true;
        }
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
    if (victim >= 1 && g_iActiveDamageVictim == victim && g_iActiveDamageTick == GetGameTickCount())
    {
        return g_iActiveDamageRockRef;
    }
    return INVALID_ENT_REFERENCE;
}

int TR_BaitRockPeekActiveBounceRockRef()
{
    if (g_iBounceStackDepth <= 0)
    {
        return INVALID_ENT_REFERENCE;
    }
    int top = g_iBounceStackDepth - 1;
    if (top >= TR_BAIT_ROCK_STACK_MAX) top = TR_BAIT_ROCK_STACK_MAX - 1;
    return g_iBounceStackRockRef[top];
}

// ---------------------------------------------------------------- 延迟快踢登记表（保护提前处死原版 AI Tank 的在飞原石伤害）
void TR_BaitRockClearAllDeferredKicks()
{
    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        g_DeferredTankKicks[i].active = false;
        g_DeferredTankKicks[i].userid = 0;
        g_DeferredTankKicks[i].rockRef = 0;
        g_DeferredTankKicks[i].expireTime = 0.0;
    }
    g_iDeferredTankKickCount = 0;
}

void TR_BaitRockClearDeferredKickForUser(int userid)
{
    if (userid <= 0 || g_iDeferredTankKickCount <= 0)
    {
        return;
    }
    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (g_DeferredTankKicks[i].active && g_DeferredTankKicks[i].userid == userid)
        {
            g_DeferredTankKicks[i].active = false;
            g_DeferredTankKicks[i].userid = 0;
            g_DeferredTankKicks[i].rockRef = 0;
            g_DeferredTankKicks[i].expireTime = 0.0;
            if (g_iDeferredTankKickCount > 0)
            {
                g_iDeferredTankKickCount--;
            }
        }
    }
}

void TR_BaitRockFlushAllDeferredKicksImmediate()
{
    if (g_iDeferredTankKickCount <= 0)
    {
        return;
    }
    int uids[MAXPLAYERS + 1];
    int uidCount = 0;
    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (!g_DeferredTankKicks[i].active)
        {
            continue;
        }
        int uid = g_DeferredTankKicks[i].userid;
        bool seen = false;
        for (int k = 0; k < uidCount; k++)
        {
            if (uids[k] == uid)
            {
                seen = true;
                break;
            }
        }
        if (!seen && uid > 0 && uidCount < sizeof(uids))
        {
            uids[uidCount++] = uid;
        }
    }
    TR_BaitRockClearAllDeferredKicks();
    if (!TR_IsMapRunning())
    {
        return;
    }
    for (int k = 0; k < uidCount; k++)
    {
        int client = GetClientOfUserId(uids[k]);
        if (client > 0 && IsClientInGame(client) && IsFakeClient(client) && !IsPlayerAlive(client)
            && GetClientTeam(client) == 3 && GetEntProp(client, Prop_Send, "m_zombieClass") == 8
            && !IsClientInKickQueue(client))
        {
            KickClient(client, "Tank Run: flushing deferred AI Tank slot on unload");
        }
    }
}

bool TR_BaitRockHasDeferredKick(int userid)
{
    if (userid <= 0 || g_iDeferredTankKickCount <= 0)
    {
        return false;
    }
    float now = GetGameTime();
    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (!g_DeferredTankKicks[i].active || g_DeferredTankKicks[i].userid != userid)
        {
            continue;
        }
        if (now >= g_DeferredTankKicks[i].expireTime)
        {
            continue;
        }
        int rockEnt = EntRefToEntIndex(g_DeferredTankKicks[i].rockRef);
        if (rockEnt > MaxClients && IsValidEntity(rockEnt))
        {
            return true;
        }
    }
    return false;
}

bool TR_BaitRockHasAnyDeferredKickSlot()
{
    if (g_iDeferredTankKickCount <= 0)
    {
        return false;
    }
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && IsFakeClient(i) && !IsPlayerAlive(i)
            && GetClientTeam(i) == 3 && GetEntProp(i, Prop_Send, "m_zombieClass") == 8
            && !IsClientInKickQueue(i) && TR_BaitRockHasDeferredKick(GetClientUserId(i)))
        {
            return true;
        }
    }
    return false;
}

void TR_BaitRockAddDeferredKick(int userid, int rockRef, float expireTime)
{
    if (userid <= 0 || rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        return;
    }
    int rockEnt = EntRefToEntIndex(rockRef);
    if (rockEnt <= MaxClients || !IsValidEntity(rockEnt))
    {
        return;
    }

    int freeSlot = -1;
    int staleSlot = -1;
    int oldestSlot = 0;
    float now = GetGameTime();

    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (!g_DeferredTankKicks[i].active)
        {
            if (freeSlot < 0)
            {
                freeSlot = i;
            }
            continue;
        }
        if (g_DeferredTankKicks[i].userid == userid && g_DeferredTankKicks[i].rockRef == rockRef)
        {
            if (expireTime > g_DeferredTankKicks[i].expireTime)
            {
                g_DeferredTankKicks[i].expireTime = expireTime;
            }
            return;
        }
        int ent = EntRefToEntIndex(g_DeferredTankKicks[i].rockRef);
        if (staleSlot < 0 && (now >= g_DeferredTankKicks[i].expireTime || ent <= MaxClients || !IsValidEntity(ent)))
        {
            staleSlot = i;
        }
        if (g_DeferredTankKicks[i].expireTime < g_DeferredTankKicks[oldestSlot].expireTime)
        {
            oldestSlot = i;
        }
    }

    int chosenSlot = freeSlot >= 0 ? freeSlot : (staleSlot >= 0 ? staleSlot : oldestSlot);
    int oldUid = g_DeferredTankKicks[chosenSlot].active ? g_DeferredTankKicks[chosenSlot].userid : 0;
    if (!g_DeferredTankKicks[chosenSlot].active)
    {
        g_iDeferredTankKickCount++;
    }
    g_DeferredTankKicks[chosenSlot].active = true;
    g_DeferredTankKicks[chosenSlot].userid = userid;
    g_DeferredTankKicks[chosenSlot].rockRef = rockRef;
    g_DeferredTankKicks[chosenSlot].expireTime = expireTime;
    g_iStatBaitRockDeferredKicks++;

    if (oldUid > 0 && !TR_BaitRockHasDeferredKick(oldUid))
    {
        RequestFrame(TR_KickRetiredTankFrame, oldUid);
    }
}

void TR_BaitRockOnRockFinished(int rock, const char[] source)
{
    if (g_iDeferredTankKickCount <= 0 || rock <= MaxClients)
    {
        return;
    }
    int ref = EntIndexToEntRef(rock);
    int releaseUids[MAXPLAYERS + 1];
    int releaseCount = 0;

    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (!g_DeferredTankKicks[i].active || g_DeferredTankKicks[i].rockRef != ref)
        {
            continue;
        }
        int uid = g_DeferredTankKicks[i].userid;
        g_DeferredTankKicks[i].active = false;
        g_DeferredTankKicks[i].userid = 0;
        g_DeferredTankKicks[i].rockRef = 0;
        g_DeferredTankKicks[i].expireTime = 0.0;
        if (g_iDeferredTankKickCount > 0)
        {
            g_iDeferredTankKickCount--;
        }

        bool seen = false;
        for (int k = 0; k < releaseCount; k++)
        {
            if (releaseUids[k] == uid)
            {
                seen = true;
                break;
            }
        }
        if (!seen && uid > 0 && releaseCount < sizeof(releaseUids))
        {
            releaseUids[releaseCount++] = uid;
        }
    }

    for (int k = 0; k < releaseCount; k++)
    {
        int uid = releaseUids[k];
        if (!TR_BaitRockHasDeferredKick(uid))
        {
            TR_BaitRockClearDeferredKickForUser(uid);
            int client = GetClientOfUserId(uid);
            if (client > 0 && IsClientInGame(client) && IsFakeClient(client) && !IsPlayerAlive(client))
            {
                TR_LogEvent("骗饼延迟快踢到期释放（%s）：Tank#%d userid=%d rockRef=%d", source, client, uid, ref);
                RequestFrame(TR_KickRetiredTankFrame, uid);
            }
        }
    }
}

void TR_BaitRockPollDeferredKicks()
{
    if (g_iDeferredTankKickCount <= 0)
    {
        return;
    }
    float now = GetGameTime();
    int releaseUids[MAXPLAYERS + 1];
    bool releaseTimedOut[MAXPLAYERS + 1];
    int releaseCount = 0;

    for (int i = 0; i < TR_BAIT_ROCK_DEFER_KICK_MAX; i++)
    {
        if (!g_DeferredTankKicks[i].active)
        {
            continue;
        }
        int uid = g_DeferredTankKicks[i].userid;
        int client = uid > 0 ? GetClientOfUserId(uid) : 0;
        if (client <= 0 || !IsClientConnected(client) || IsPlayerAlive(client))
        {
            g_DeferredTankKicks[i].active = false;
            g_DeferredTankKicks[i].userid = 0;
            g_DeferredTankKicks[i].rockRef = 0;
            g_DeferredTankKicks[i].expireTime = 0.0;
            if (g_iDeferredTankKickCount > 0)
            {
                g_iDeferredTankKickCount--;
            }
            continue;
        }

        bool timedOut = (now >= g_DeferredTankKicks[i].expireTime);
        int rockEnt = EntRefToEntIndex(g_DeferredTankKicks[i].rockRef);
        bool rockGone = (rockEnt <= MaxClients || !IsValidEntity(rockEnt));
        if (!timedOut && !rockGone)
        {
            continue;
        }

        g_DeferredTankKicks[i].active = false;
        g_DeferredTankKicks[i].userid = 0;
        g_DeferredTankKicks[i].rockRef = 0;
        g_DeferredTankKicks[i].expireTime = 0.0;
        if (g_iDeferredTankKickCount > 0)
        {
            g_iDeferredTankKickCount--;
        }

        bool seen = false;
        for (int k = 0; k < releaseCount; k++)
        {
            if (releaseUids[k] == uid)
            {
                if (timedOut)
                {
                    releaseTimedOut[k] = true;
                }
                seen = true;
                break;
            }
        }
        if (!seen && releaseCount < sizeof(releaseUids))
        {
            releaseUids[releaseCount] = uid;
            releaseTimedOut[releaseCount] = timedOut;
            releaseCount++;
        }
    }

    for (int k = 0; k < releaseCount; k++)
    {
        int uid = releaseUids[k];
        if (!TR_BaitRockHasDeferredKick(uid))
        {
            TR_BaitRockClearDeferredKickForUser(uid);
            int client = GetClientOfUserId(uid);
            if (client > 0 && IsClientInGame(client) && IsFakeClient(client) && !IsPlayerAlive(client))
            {
                TR_LogEvent("骗饼延迟快踢轮询释放（%s）：Tank#%d userid=%d",
                    releaseTimedOut[k] ? "5.0s超时兜底" : "原石已销毁", client, uid);
                RequestFrame(TR_KickRetiredTankFrame, uid);
            }
        }
    }
}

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
        g_NativeRockIntent[i] = empty;
        g_iBaitRockPunchBlockLogGen[i] = 0;
    }
    for (int i = 0; i < sizeof(g_ReplicaRockIntent); i++)
    {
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
    g_cvBaitRockRadius = FindConVar("z_tank_rock_radius");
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

void TR_BaitRockNewLife(int client)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    int uid = IsClientConnected(client) ? GetClientUserId(client) : 0;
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
            if (shot.hitTarget)
            {
                g_iStatBaitRockBlockedHit++;
                TR_LogEvent("骗饼不处死（已命中生还者后离场/死亡）：slot=%d throw=%d rockRef=%d targetUid=%d hitUid=%d",
                    shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid, shot.hitVictimUid);
            }
            else
            {
                g_iStatBaitRockCancelled++;
                TR_LogEvent("骗饼状态清理（身份/生命变更）：slot=%d throw=%d rockRef=%d matchTank=%d matchTarget=%d",
                    shot.replicaSlot, shot.throwGen, shot.rockRef, matchTank ? 1 : 0, matchTarget ? 1 : 0);
            }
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
            TR_LogEvent("骗饼不处死（受击致倒地/挂边）：slot=%d throw=%d rockRef=%d targetUid=%d hitUid=%d",
                shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid, shot.hitVictimUid);
        }
        else
        {
            g_iStatBaitRockCancelled++;
            TR_LogEvent("骗饼状态清理（原目标中途被他因打倒/挂边）：slot=%d throw=%d rockRef=%d targetUid=%d",
                shot.replicaSlot, shot.throwGen, shot.rockRef, shot.targetUid);
        }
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
    if (g_iActiveReplicaLaunchSlot == slot)
    {
        g_iActiveReplicaLaunchSlot = -1;
    }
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

void TR_BaitRockBeginReplicaLaunch(int slot)
{
    if (slot < 0 || slot >= TR_BAIT_REPLICA_SLOTS)
    {
        return;
    }
    g_iActiveReplicaLaunchSlot = slot;
    g_iPreReleaseRockRef = INVALID_ENT_REFERENCE;
    TR_BaitRockSnapshotAllKnockdowns(g_fPreReleaseKnockStamp);
    g_bPreReleaseKnockCaptured = true;
}

void TR_BaitRockEndReplicaLaunch(int slot)
{
    if (g_iActiveReplicaLaunchSlot == slot)
    {
        g_iActiveReplicaLaunchSlot = -1;
    }
    g_iPreReleaseRockRef = INVALID_ENT_REFERENCE;
    g_bPreReleaseKnockCaptured = false;
}

// L4D_TankRock_OnRelease Pre 提前锚定 rockRef 并抓拍释放前干净的 m_knockdownTimer 快照（兼容原版与补位 L4D_TankRockPrj）
void TR_BaitRockOnReleasePre(int tank, int rock, const float vecPos[3])
{
    #pragma unused vecPos
    if (rock <= MaxClients || !IsValidEntity(rock))
    {
        return;
    }
    int rockRef = EntIndexToEntRef(rock);
    g_iPreReleaseRockRef = rockRef;
    if (!g_bPreReleaseKnockCaptured)
    {
        TR_BaitRockSnapshotAllKnockdowns(g_fPreReleaseKnockStamp);
        g_bPreReleaseKnockCaptured = true;
    }

    if (tank >= 1 && tank <= MaxClients && g_NativeRockIntent[tank].generation > 0)
    {
        g_NativeRockIntent[tank].preRockRef = rockRef;
    }
    else if (tank <= 0 && g_iActiveReplicaLaunchSlot >= 0 && g_iActiveReplicaLaunchSlot < TR_BAIT_REPLICA_SLOTS
        && g_ReplicaRockIntent[g_iActiveReplicaLaunchSlot].generation > 0)
    {
        g_ReplicaRockIntent[g_iActiveReplicaLaunchSlot].preRockRef = rockRef;
    }
}

void TR_BaitRockOnReleasePostCleanup(int rock)
{
    #pragma unused rock
    if (g_iActiveReplicaLaunchSlot < 0)
    {
        g_iPreReleaseRockRef = INVALID_ENT_REFERENCE;
        g_bPreReleaseKnockCaptured = false;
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
        return;
    }
    if (!shot.hitTarget)
    {
        int victimUid = GetClientUserId(victim);
        shot.hitTarget = true;
        shot.hitVictimUid = victimUid;
        shot.overshootTicks = 0;
        g_BaitRocks.SetArray(row, shot);
        TR_LogEvent("骗饼命中否决生效（%s，微秒级解锁禁拳）：slot=%d throw=%d rockRef=%d targetUid=%d hitVictim=#%d hitUid=%d",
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

    // 若事件确无直接 rockRef（如异步游戏事件且无同步栈上下文），仅在活跃结算窗口内按投掷者/补位槽位匹配候选
    if (g_BaitRocks == null || !g_BaitRocks.Length)
    {
        return;
    }
    int curTick = GetGameTickCount();
    for (int i = g_BaitRocks.Length - 1; i >= 0; i--)
    {
        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);
        if (shot.hitTarget)
        {
            continue;
        }
        bool inActiveSettleWindow = (shot.preTouchTick >= curTick - 1
            || shot.detonateTick >= curTick - 1
            || shot.releaseTick >= curTick - 1);
        if (!inActiveSettleWindow)
        {
            continue;
        }
        if (replicaSlot < 0 && throwerUid > 0 && shot.replicaSlot < 0 && shot.tankId == throwerUid)
        {
            TR_BaitRockMarkHit(i, victim, source);
            return;
        }
        if (throwerUid <= 0 && shot.replicaSlot >= 0
            && (replicaSlot < 0 || replicaSlot == shot.replicaSlot))
        {
            TR_BaitRockMarkHit(i, victim, source);
            return;
        }
    }
}

// 通道 4：在接触/引爆/0-tick 活跃窗口内监测全体生还者的 m_knockdownReason == 2 与 m_knockdownTimer 刷新
bool TR_BaitRockPollKnockdownForRow(int row)
{
    if (row < 0 || g_BaitRocks == null || row >= g_BaitRocks.Length)
    {
        return false;
    }
    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    if (shot.hitTarget)
    {
        return true;
    }

    int curTick = GetGameTickCount();
    bool recentTouch = (shot.preTouchTick > 0 && (curTick - shot.preTouchTick) <= 2);
    if (!(recentTouch || shot.detonateTick > 0 || curTick <= shot.releaseTick + 1))
    {
        return false;
    }

    for (int c = 1; c <= MaxClients; c++)
    {
        if (!TR_BaitRockIsProtectedVictim(shot, c))
        {
            continue;
        }
        if (!HasEntProp(c, Prop_Send, "m_knockdownReason")
            || GetEntProp(c, Prop_Send, "m_knockdownReason") != TR_BAIT_ROCK_KNOCKDOWN_REASON_ROCK)
        {
            continue;
        }
        float curStamp = TR_BaitRockReadKnockdownStamp(c);
        if (!(curStamp > shot.initKnockStamp[c] + 0.001 && curStamp >= shot.minReleaseStamp))
        {
            continue;
        }
        // 若本次击飞已在 BounceTouch 同步栈内明确由另一颗不同 rockRef 认领，则绝不串台免死本候选
        if (g_iLastClaimedKnockRockRef[c] != 0
            && g_iLastClaimedKnockRockRef[c] != INVALID_ENT_REFERENCE
            && g_iLastClaimedKnockRockRef[c] != shot.rockRef
            && FloatAbs(curStamp - g_fLastClaimedKnockStamp[c]) <= 0.001)
        {
            continue;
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
                continue;
            }
        }
        TR_BaitRockMarkHit(row, c, "通道4·击飞状态实证");
        return true;
    }
    return false;
}

void TR_BaitRockReleased(int slot, int tank, int rock, const float releasePos[3])
{
    TR_RockIntent intent;
    TR_RockIntent empty;
    if (slot < 0)
    {
        if (tank < 1 || tank > MaxClients)
        {
            return;
        }
        intent = g_NativeRockIntent[tank];
        g_NativeRockIntent[tank] = empty;
    }
    else
    {
        if (slot >= TR_BAIT_REPLICA_SLOTS)
        {
            return;
        }
        intent = g_ReplicaRockIntent[slot];
        g_ReplicaRockIntent[slot] = empty;
    }

    if (!intent.generation || !TR_BaitRockEnabled() || g_BaitRocks == null)
    {
        return;
    }
    if (!TR_BaitRockIsTankRockEntity(rock))
    {
        return;
    }

    int target = intent.targetUid > 0 ? GetClientOfUserId(intent.targetUid) : 0;
    if (!TR_BaitRockHuman(target) || g_RockClientLife[target] != intent.targetLife)
    {
        return;
    }

    float distance = -1.0;
    int throwerUid = 0;
    if (slot < 0)
    {
        if (!g_bGlowNativeTargetReady || !TR_IsAiTank(tank)
            || g_iTankLifeGen[tank] != intent.tankLife
            || g_fTankPendingActivation[tank] <= 0.0
            || (GetGameTime() - g_fTankPendingActivation[tank]) > TR_ROCK_WINDUP_LIMIT
            || intent.observedAt <= 0.0
            || (GetEngineTime() - intent.observedAt) > TR_GLOW_NATIVE_OBS_TTL
            || TR_BaitRockGetThrower(rock) != tank)
        {
            return;
        }
        throwerUid = GetClientUserId(tank);
        distance = TR_GetClientAABBEdgeDistance(tank, target);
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
        distance = TR_GetReplicaSurvivorEdgeDistance(tank, target);
    }

    if (!(distance >= 0.0 && distance <= TR_BAIT_ROCK_MAX_EDGE_DIST))
    {
        TR_LogEvent("骗饼离手超距排除：slot=%d tank=%d targetUid=%d edge=%.2fu (> %.1fu)",
            slot, tank, intent.targetUid, distance, TR_BAIT_ROCK_MAX_EDGE_DIST);
        return;
    }

    int rockRef = EntIndexToEntRef(rock);
    if (g_BaitRocks.FindValue(rockRef, TR_BaitRock::rockRef) >= 0)
    {
        return;
    }

    int tick = GetGameTickCount();
    float gameNow = GetGameTime();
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
    shot.targetUid = intent.targetUid;
    shot.targetLife = intent.targetLife;
    shot.targetWasIncap = TR_BaitRockTargetIncap(target);
    shot.releaseTick = tick;
    shot.releaseTime = gameNow;
    shot.releaseEngineTime = GetEngineTime();
    shot.minReleaseStamp = minStamp;
    shot.expires = shot.releaseEngineTime + TR_ROCK_SETTLE_MAX_AGE;
    shot.hasLastPos = true;
    shot.lastRockPos[0] = releasePos[0];
    shot.lastRockPos[1] = releasePos[1];
    shot.lastRockPos[2] = releasePos[2];

    if (g_bPreReleaseKnockCaptured && (g_iPreReleaseRockRef == rockRef || intent.preRockRef == rockRef))
    {
        for (int c = 0; c <= MAXPLAYERS; c++)
        {
            shot.initKnockStamp[c] = g_fPreReleaseKnockStamp[c];
        }
    }
    else
    {
        TR_BaitRockSnapshotAllKnockdowns(shot.initKnockStamp);
    }

    // 检出 OnRelease Pre..Post 期间可能提前触发的 0-tick 早到引爆与早到命中
    int earlyDetTick = 0;
    if (TR_BaitRockConsumeEarlyDetonate(rockRef, earlyDetTick))
    {
        shot.detonateTick = earlyDetTick;
    }

    int earlyVictimUid = 0;
    char earlySrc[32];
    if (TR_BaitRockCheckEarlyHit(rockRef, throwerUid, slot, tick, earlyVictimUid, earlySrc, sizeof(earlySrc)))
    {
        shot.hitTarget = true;
        shot.hitVictimUid = earlyVictimUid;
        g_iStatBaitRockEarlyHits++;
    }

    int newRow = g_BaitRocks.PushArray(shot);
    if (slot < 0) g_iStatBaitRockCandidatesNative++;
    else g_iStatBaitRockCandidatesReplica++;

    TR_LogEvent("骗饼离手锁定：slot=%d tank=%d life=%d throw=%d rockRef=%d targetUid=%d targetLife=%d edge=%.2fu incap=%d earlyHit=%d",
        slot, tank, shot.tankLife, shot.throwGen, shot.rockRef, shot.targetUid, shot.targetLife,
        distance, shot.targetWasIncap ? 1 : 0, shot.hitTarget ? 1 : 0);

    if (shot.hitTarget)
    {
        TR_LogEvent("骗饼命中否决生效（0-tick早到缓冲检出·%s，零锁拳）：slot=%d throw=%d rockRef=%d hitUid=%d",
            earlySrc, slot, shot.throwGen, shot.rockRef, shot.hitVictimUid);
    }
    else
    {
        TR_BaitRockPollKnockdownForRow(newRow);
    }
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
        TR_LogEvent("骗饼待决禁拳拦截：Tank#%d userid=%d throw=%d 入口=%s",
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
    int bounceRef = TR_BaitRockPeekActiveBounceRockRef();
    if (bounceRef != 0 && bounceRef != INVALID_ENT_REFERENCE)
    {
        int bounceEnt = EntRefToEntIndex(bounceRef);
        if (TR_BaitRockIsTankRockEntity(bounceEnt))
        {
            return bounceEnt;
        }
    }
    return 0;
}

// 通道 2：SDKHook_OnTakeDamage Pre / Alive / Post
void TR_BaitRockHandleTakeDamageCommon(int victim, int rockEnt, const char[] source)
{
    if (victim < 1 || victim > MaxClients || !IsClientInGame(victim) || rockEnt <= MaxClients)
    {
        return;
    }
    int rockRef = EntIndexToEntRef(rockEnt);
    int thrower = TR_BaitRockGetThrower(rockEnt);
    int throwerUid = (thrower >= 1 && thrower <= MaxClients && IsClientInGame(thrower)) ? GetClientUserId(thrower) : 0;
    TR_BaitRockRecordHitByRef(rockRef, throwerUid, g_iActiveReplicaLaunchSlot, victim, source);
}

void TR_BaitRockOnTakeDamagePre(int victim, int inflictor, int weapon)
{
    int rockEnt = TR_BaitRockResolveDamageRock(inflictor, weapon);
    if (rockEnt > MaxClients)
    {
        g_iActiveDamageRockRef = EntIndexToEntRef(rockEnt);
        g_iActiveDamageVictim = victim;
        g_iActiveDamageTick = GetGameTickCount();
        TR_BaitRockHandleTakeDamageCommon(victim, rockEnt, "通道2·OnTakeDamage_Pre");
    }
}

void TR_BaitRockOnTakeDamageAlive(int victim, int inflictor, int weapon)
{
    int rockEnt = TR_BaitRockResolveDamageRock(inflictor, weapon);
    if (rockEnt > MaxClients)
    {
        g_iActiveDamageRockRef = EntIndexToEntRef(rockEnt);
        g_iActiveDamageVictim = victim;
        g_iActiveDamageTick = GetGameTickCount();
        TR_BaitRockHandleTakeDamageCommon(victim, rockEnt, "通道2·OnTakeDamageAlive");
    }
}

void TR_BaitRockOnTakeDamagePost(int victim, int inflictor, int weapon)
{
    int rockEnt = TR_BaitRockResolveDamageRock(inflictor, weapon);
    if (rockEnt > MaxClients)
    {
        TR_BaitRockHandleTakeDamageCommon(victim, rockEnt, "通道2·OnTakeDamagePost");
    }
    if (g_iActiveDamageVictim == victim)
    {
        g_iActiveDamageRockRef = INVALID_ENT_REFERENCE;
        g_iActiveDamageVictim = 0;
        g_iActiveDamageTick = 0;
    }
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
    if ((rockRef == 0 || rockRef == INVALID_ENT_REFERENCE) && g_iPreReleaseRockRef != INVALID_ENT_REFERENCE)
    {
        rockRef = g_iPreReleaseRockRef;
    }

    int attackerUid = (attacker >= 1 && attacker <= MaxClients && IsClientConnected(attacker))
        ? GetClientUserId(attacker) : 0;
    char tag[48];
    Format(tag, sizeof(tag), "通道3·%s", eventName);
    TR_BaitRockRecordHitByRef(rockRef, attackerUid, g_iActiveReplicaLaunchSlot, victim, tag);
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
                shot.overshootTicks = 0;
                g_BaitRocks.SetArray(row, shot);
            }
        }
    }
    return Plugin_Continue;
}

public void L4D_TankRock_BounceTouch_Post(int tank, int rock, int other)
{
    int rockRef = (rock > MaxClients && IsValidEntity(rock)) ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;
    bool detonatedInTouch = false;
    float preKnock = 0.0;
    int preGunOp = 0;

    if (g_iBounceStackDepth > 0)
    {
        g_iBounceStackDepth--;
        if (g_iBounceStackDepth < TR_BAIT_ROCK_STACK_MAX)
        {
            if (rockRef == INVALID_ENT_REFERENCE)
            {
                rockRef = g_iBounceStackRockRef[g_iBounceStackDepth];
            }
            detonatedInTouch = g_bBounceStackDetonated[g_iBounceStackDepth];
            preKnock = g_fBounceStackPreKnock[g_iBounceStackDepth];
            preGunOp = g_iBounceStackGunOperator[g_iBounceStackDepth];
            g_iBounceStackRockRef[g_iBounceStackDepth] = INVALID_ENT_REFERENCE;
            g_iBounceStackOther[g_iBounceStackDepth] = -1;
            g_bBounceStackDetonated[g_iBounceStackDepth] = false;
            g_fBounceStackPreKnock[g_iBounceStackDepth] = 0.0;
            g_iBounceStackGunOperator[g_iBounceStackDepth] = 0;
        }
    }

    if (rockRef == 0 || rockRef == INVALID_ENT_REFERENCE)
    {
        return;
    }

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
                TR_BaitRockRecordHitByRef(rockRef, throwerUid, g_iActiveReplicaLaunchSlot, other,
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
                    TR_BaitRockRecordHitByRef(rockRef, throwerUid, g_iActiveReplicaLaunchSlot, c,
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
                TR_BaitRockRecordHitByRef(rockRef, throwerUid, g_iActiveReplicaLaunchSlot, gunOp,
                    "通道1·BounceTouch机枪手引爆实证");
            }
        }
    }
}

public void L4D_TankRock_BounceTouch_PostHandled(int tank, int rock, int other)
{
    int rockRef = (rock > MaxClients && IsValidEntity(rock)) ? EntIndexToEntRef(rock) : INVALID_ENT_REFERENCE;
    bool detonatedInTouch = false;
    float preKnock = 0.0;
    if (g_iBounceStackDepth > 0)
    {
        g_iBounceStackDepth--;
        if (g_iBounceStackDepth < TR_BAIT_ROCK_STACK_MAX)
        {
            if (rockRef == INVALID_ENT_REFERENCE)
            {
                rockRef = g_iBounceStackRockRef[g_iBounceStackDepth];
            }
            detonatedInTouch = g_bBounceStackDetonated[g_iBounceStackDepth];
            preKnock = g_fBounceStackPreKnock[g_iBounceStackDepth];
            g_iBounceStackRockRef[g_iBounceStackDepth] = INVALID_ENT_REFERENCE;
            g_iBounceStackOther[g_iBounceStackDepth] = -1;
            g_bBounceStackDetonated[g_iBounceStackDepth] = false;
            g_fBounceStackPreKnock[g_iBounceStackDepth] = 0.0;
            g_iBounceStackGunOperator[g_iBounceStackDepth] = 0;
        }
    }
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
            TR_BaitRockRecordHitByRef(rockRef, throwerUid, g_iActiveReplicaLaunchSlot, other,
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
        if (rockRef != INVALID_ENT_REFERENCE && rockRef == g_iPreReleaseRockRef)
        {
            TR_BaitRockRecordEarlyDetonate(rockRef, tank);
        }
        return;
    }

    TR_BaitRock shot;
    g_BaitRocks.GetArray(row, shot);
    if ((shot.replicaSlot < 0 && tank >= 1 && GetClientOfUserId(shot.tankId) != tank)
        || (shot.replicaSlot >= 0 && tank >= 1))
    {
        g_iStatBaitRockCancelled++;
        TR_LogEvent("骗饼取消（OnDetonate 归属不匹配）：slot=%d expectedId=%d actualTank=%d rockRef=%d",
            shot.replicaSlot, shot.tankId, tank, shot.rockRef);
        g_BaitRocks.Erase(row);
        return;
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
    shot.overshootTicks = 0;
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
        g_BaitRocks.Set(row, true, TR_BaitRock::destroyed);
    }
    else
    {
        // 无正常 OnDetonate 的异常删除：一律仅清理状态，严禁当作骗饼成功自动处死。
        g_iStatBaitRockCancelled++;
        TR_LogEvent("骗饼取消（无 OnDetonate 异常删除）：slot=%d throw=%d rockRef=%d",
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

// ---------------------------------------------------------------- 判据 1：相对速度远离 + 脱离 ProximityThink 捕获球 + 满膨胀盒净距 + 完全越界
bool TR_BaitRockHasSeparatedSurvivor(const float rPos[3], const float rVel[3],
    bool hadPrev, const float prevPos[3], float effProxRadius,
    float speed2D, float dirX, float dirY, int survivor, bool checkChaseSpeed)
{
    static const float rockMaxMins[3] = { -16.0, -16.0, -16.0 };
    static const float rockMaxMaxs[3] = {  16.0,  16.0,  16.0 };

    float sPos[3], sMins[3], sMaxs[3], sCenter[3];
    GetClientAbsOrigin(survivor, sPos);
    GetClientMins(survivor, sMins);
    GetClientMaxs(survivor, sMaxs);

    // 躯干中心 C_s 精确对齐引擎 CTerrorPlayer::WorldSpaceCenter()
    sCenter[0] = sPos[0] + 0.5 * (sMins[0] + sMaxs[0]);
    sCenter[1] = sPos[1] + 0.5 * (sMins[1] + sMaxs[1]);
    sCenter[2] = sPos[2] + 0.5 * (sMins[2] + sMaxs[2]);

    float sVel[3];
    if (HasEntProp(survivor, Prop_Data, "m_vecAbsVelocity"))
    {
        GetEntPropVector(survivor, Prop_Data, "m_vecAbsVelocity", sVel);
    }
    else if (HasEntProp(survivor, Prop_Data, "m_vecVelocity"))
    {
        GetEntPropVector(survivor, Prop_Data, "m_vecVelocity", sVel);
    }

    float relX = rPos[0] - sCenter[0];
    float relY = rPos[1] - sCenter[1];
    float relZ = rPos[2] - sCenter[2];

    float relVelX = rVel[0] - sVel[0];
    float relVelY = rVel[1] - sVel[1];
    float relVelZ = rVel[2] - sVel[2];

    // 严格远离态：相对速度 3D/2D 点积与绝对速度 3D/2D 点积同时 > 0
    float dotAbs3D = relX * rVel[0] + relY * rVel[1] + relZ * rVel[2];
    float dotAbs2D = relX * rVel[0] + relY * rVel[1];
    float dotRel3D = relX * relVelX + relY * relVelY + relZ * relVelZ;
    float dotRel2D = relX * relVelX + relY * relVelY;
    if (!(dotAbs3D > 0.0 && dotAbs2D > 0.0 && dotRel3D > 0.0 && dotRel2D > 0.0))
    {
        return false;
    }

    // 当前点与本帧位移线段 [prevPos, rPos] 完全脱离引擎 CTankRock::ProximityThink 邻近引爆捕获球
    if (!(GetVectorDistance(rPos, sCenter) > (effProxRadius + TR_BAIT_ROCK_PROX_MARGIN)))
    {
        return false;
    }
    if (hadPrev && !(TR_PointToSegmentDist3D(sCenter, prevPos, rPos) > (effProxRadius + TR_BAIT_ROCK_SEG_PROX_MARGIN)))
    {
        return false;
    }

    // 保守按石头满膨胀最大半宽 16.0u 计算与生还者真实 AABB 的 3D 边缘净距 >= 24.0u
    float edge3D = TR_ComputeAABBEdgeDistance(rPos, rockMaxMins, rockMaxMaxs, sPos, sMins, sMaxs);
    if (edge3D < TR_BAIT_ROCK_OVERSHOOT_MIN_EDGE3D)
    {
        return false;
    }

    if (checkChaseSpeed)
    {
        float survChaseSpeed = sVel[0] * dirX + sVel[1] * dirY;
        if (!(speed2D > survChaseSpeed + TR_BAIT_ROCK_OVERSHOOT_CHASE_GAP))
        {
            return false;
        }
    }

    // 沿水平飞行单位向量 dir2D，满膨胀后沿完全越过生还者 AABB 最前沿外加 24.0u 安全裕量
    float halfX = 0.5 * (sMaxs[0] - sMins[0]);
    float halfY = 0.5 * (sMaxs[1] - sMins[1]);
    float survHalfProj = halfX * FloatAbs(dirX) + halfY * FloatAbs(dirY);
    float rockMaxHalfProj = TR_BAIT_ROCK_MAX_HALF_WIDTH * (FloatAbs(dirX) + FloatAbs(dirY));
    float proj = relX * dirX + relY * dirY;
    if (!(proj > (survHalfProj + rockMaxHalfProj + TR_BAIT_ROCK_OVERSHOOT_MARGIN)))
    {
        return false;
    }

    return true;
}

bool TR_BaitRockCheckOvershoot(const TR_BaitRock shot, int tick, int target,
    const float rPos[3], const float rVel[3], bool hadPrev, const float prevPos[3], float &outSpeed2D)
{
    outSpeed2D = SquareRoot(rVel[0] * rVel[0] + rVel[1] * rVel[1]);
    if (tick < (shot.releaseTick + TR_BAIT_ROCK_OVERSHOOT_MIN_TICKS) || shot.preTouchTick != 0)
    {
        return false;
    }
    if (!(outSpeed2D > TR_BAIT_ROCK_OVERSHOOT_MIN_SPD2D))
    {
        return false;
    }

    float effProxRadius = TR_BaitRockEffectiveProxRadius();
    float safeSphereRad = effProxRadius + TR_BAIT_ROCK_PROX_MARGIN;
    float dirX = rVel[0] / outSpeed2D;
    float dirY = rVel[1] / outSpeed2D;
    if (!TR_BaitRockHasSeparatedSurvivor(rPos, rVel, hadPrev, prevPos, effProxRadius, outSpeed2D, dirX, dirY, target, true))
    {
        return false;
    }

    // 多人同场近身保护：遍历所有其他存活生还者（真人与 Bot），若仍在 ProximityThink 安全球或 64u 边缘距内且未完全分离，暂缓越界处死
    static const float rockMaxMins[3] = { -16.0, -16.0, -16.0 };
    static const float rockMaxMaxs[3] = {  16.0,  16.0,  16.0 };
    for (int c = 1; c <= MaxClients; c++)
    {
        if (c == target || !TR_IsSurvivor(c))
        {
            continue;
        }
        float oPos[3], oMins[3], oMaxs[3], oCenter[3];
        GetClientAbsOrigin(c, oPos);
        GetClientMins(c, oMins);
        GetClientMaxs(c, oMaxs);
        oCenter[0] = oPos[0] + 0.5 * (oMins[0] + oMaxs[0]);
        oCenter[1] = oPos[1] + 0.5 * (oMins[1] + oMaxs[1]);
        oCenter[2] = oPos[2] + 0.5 * (oMins[2] + oMaxs[2]);
        float nearEdge = TR_ComputeAABBEdgeDistance(rPos, rockMaxMins, rockMaxMaxs, oPos, oMins, oMaxs);
        if ((GetVectorDistance(rPos, oCenter) <= safeSphereRad || nearEdge < TR_BAIT_ROCK_MAX_EDGE_DIST)
            && !TR_BaitRockHasSeparatedSurvivor(rPos, rVel, hadPrev, prevPos, effProxRadius, outSpeed2D, dirX, dirY, c, true))
        {
            return false;
        }
    }

    return true;
}

void TR_BaitRockReasonTag(int reason, char[] buffer, int maxlen)
{
    switch (reason)
    {
        case TR_BAIT_ROCK_SLAY_OVERSHOOT: strcopy(buffer, maxlen, "判据1·完全越界背离3tick");
        default:                          strcopy(buffer, maxlen, "判据2·OnDetonate碎裂确认");
    }
}

void TR_BaitRockRecordReasonStat(int reason)
{
    switch (reason)
    {
        case TR_BAIT_ROCK_SLAY_OVERSHOOT: g_iStatBaitRockSlayOvershoot++;
        default:                          g_iStatBaitRockSlayDetonate++;
    }
}

void TR_BaitRockFrame()
{
    g_iBounceStackDepth = 0;
    g_iActiveDamageRockRef = INVALID_ENT_REFERENCE;
    g_iActiveDamageVictim = 0;
    g_iActiveDamageTick = 0;
    if (TR_IsMapRunning() && !g_bMapEnding)
    {
        g_fBaitRockLastFrameGameTime = GetGameTime();
    }

    // 无论当前是否有活跃骗饼候选或开关是否刚切换，每帧优先轮询并回收延迟快踢死亡 AI Tank 槽位。
    TR_BaitRockPollDeferredKicks();

    if (g_BaitRocks == null || !g_BaitRocks.Length)
    {
        return;
    }
    if (!TR_BaitRockEnabled())
    {
        TR_BaitRockReset();
        return;
    }

    int tick = GetGameTickCount();
    float engNow = GetEngineTime();
    float gameNow = g_fBaitRockLastFrameGameTime > 0.0 ? g_fBaitRockLastFrameGameTime : GetGameTime();

    // 先完成状态表结算与移除，再执行处死，防止处死回调（player_death -> NewLife）在遍历途中修改数组索引。
    int slaySlot[64];
    int slayTankId[64];
    int slayTankLife[64];
    int slayThrowGen[64];
    int slayRockRef[64];
    int slayTargetUid[64];
    int slayReason[64];
    bool slayInFlight[64];
    int slayCount = 0;

    for (int i = g_BaitRocks.Length - 1; i >= 0; i--)
    {
        // 每帧先执行通道 4 击飞状态轮询复核（覆盖飞行中与 OnDetonate 结算窗口期）
        TR_BaitRockPollKnockdownForRow(i);

        TR_BaitRock shot;
        g_BaitRocks.GetArray(i, shot);

        int slot = shot.replicaSlot;
        int target = shot.targetUid > 0 ? GetClientOfUserId(shot.targetUid) : 0;
        int tank = slot < 0 ? GetClientOfUserId(shot.tankId) : EntRefToEntIndex(shot.tankId);

        // 命中否决已触发：立即结案免死并移出待决表，绝不处死该 Tank
        if (shot.hitTarget)
        {
            g_BaitRocks.Erase(i);
            g_iStatBaitRockBlockedHit++;
            TR_LogEvent("骗饼不处死（已命中生还者结案）：slot=%d throw=%d rockRef=%d targetUid=%d hitUid=%d",
                slot, shot.throwGen, shot.rockRef, shot.targetUid, shot.hitVictimUid);
            continue;
        }

        bool expired = !(engNow < shot.expires);
        bool valid = shot.roundGen == g_RockRoundGen && !expired
            && TR_BaitRockTargetValid(target, shot.targetLife, shot.targetWasIncap);
        if (slot < 0)
        {
            valid = valid && TR_IsAiTank(tank) && g_iTankLifeGen[tank] == shot.tankLife;
        }
        else
        {
            valid = valid && slot >= 0 && slot < TR_BAIT_REPLICA_SLOTS
                && tank > MaxClients && g_TCEntityRefs[slot] == shot.tankId
                && g_TCActorBirths[slot] == shot.tankLife && TC_CombatHealth(slot) > 0;
        }

        int rockEnt = EntRefToEntIndex(shot.rockRef);
        bool rockAlive = (rockEnt != INVALID_ENT_REFERENCE && IsValidEntity(rockEnt));

        if (!valid)
        {
            g_BaitRocks.Erase(i);
            g_iStatBaitRockCancelled++;
            TR_LogEvent("骗饼清理（状态失效/超时/中途倒地）：slot=%d throw=%d rockRef=%d expired=%d detonate=%d",
                slot, shot.throwGen, shot.rockRef, expired ? 1 : 0, shot.detonateTick);
            continue;
        }

        // 路径 1：在飞实时越界裁决路径（尚未收到 OnDetonate）
        if (shot.detonateTick == 0)
        {
            if (!rockAlive)
            {
                // 实体已消失但从未收到 OnDetonate：异常删除兜底，安全取消不处死。
                g_BaitRocks.Erase(i);
                g_iStatBaitRockCancelled++;
                TR_LogEvent("骗饼取消（实体消失无 OnDetonate）：slot=%d throw=%d rockRef=%d",
                    slot, shot.throwGen, shot.rockRef);
                continue;
            }

            bool dirty = false;
            // 若曾发生未引爆的擦边假碰（如安全屋防穿门拦截），保留接触当帧及次帧结算窗口后恢复无待决接触，越界计数从 0 重算
            if (shot.preTouchTick > 0 && tick > shot.preTouchTick + 1)
            {
                shot.preTouchTick = 0;
                shot.overshootTicks = 0;
                dirty = true;
            }

            bool hadPrev = shot.hasLastPos;
            float prevPos[3];
            prevPos[0] = shot.lastRockPos[0];
            prevPos[1] = shot.lastRockPos[1];
            prevPos[2] = shot.lastRockPos[2];

            float rPos[3], rVel[3];
            bool hasKinematics = TR_BaitRockReadKinematics(rockEnt, rPos, rVel);

            if (tick > shot.lastEvalTick)
            {
                shot.lastEvalTick = tick;
                dirty = true;

                float speed2D = 0.0;
                if (hasKinematics && TR_BaitRockCheckOvershoot(shot, tick, target, rPos, rVel, hadPrev, prevPos, speed2D))
                {
                    shot.overshootTicks++;
                    if (shot.overshootTicks >= TR_BAIT_ROCK_OVERSHOOT_TICKS_REQ)
                    {
                        float flySec = engNow - shot.releaseEngineTime;
                        if (flySec < 0.0) flySec = 0.0;
                        g_BaitRocks.Erase(i);
                        TR_LogEvent("骗饼判据1越界确认：slot=%d throw=%d rockRef=%d fly=%.3fs flyTicks=%d spd2D=%.1f overTicks=%d",
                            slot, shot.throwGen, shot.rockRef, flySec, tick - shot.releaseTick, speed2D, shot.overshootTicks);
                        if (slayCount < sizeof(slaySlot))
                        {
                            slaySlot[slayCount] = slot;
                            slayTankId[slayCount] = shot.tankId;
                            slayTankLife[slayCount] = shot.tankLife;
                            slayThrowGen[slayCount] = shot.throwGen;
                            slayRockRef[slayCount] = shot.rockRef;
                            slayTargetUid[slayCount] = shot.targetUid;
                            slayReason[slayCount] = TR_BAIT_ROCK_SLAY_OVERSHOOT;
                            slayInFlight[slayCount] = true;
                            slayCount++;
                        }
                        continue;
                    }
                }
                else
                {
                    shot.overshootTicks = 0;
                }
            }

            if (hasKinematics)
            {
                shot.hasLastPos = true;
                shot.lastRockPos[0] = rPos[0];
                shot.lastRockPos[1] = rPos[1];
                shot.lastRockPos[2] = rPos[2];
                dirty = true;
            }

            if (dirty)
            {
                g_BaitRocks.SetArray(i, shot);
            }
            continue;
        }

        // 路径 2（判据 2）：已收到 OnDetonate，等待次帧及实体销毁确认窗口，确保全部接触/伤害/事件/击飞结算完毕
        if (tick <= shot.detonateTick)
        {
            continue;
        }
        if (!shot.destroyed && rockAlive && (tick - shot.detonateTick) <= TR_BAIT_ROCK_DESTROY_GRACE_TICKS)
        {
            continue;
        }

        // 销毁结案前最后复核一次通道 4 击飞与早到命中缓冲
        int lateEarlyUid = 0;
        char lateEarlySrc[32];
        bool lateEarlyHit = TR_BaitRockCheckEarlyHit(shot.rockRef, slot < 0 ? shot.tankId : 0, slot, shot.releaseTick,
            lateEarlyUid, lateEarlySrc, sizeof(lateEarlySrc));
        if (lateEarlyHit || TR_BaitRockPollKnockdownForRow(i))
        {
            g_BaitRocks.Erase(i);
            g_iStatBaitRockBlockedHit++;
            TR_LogEvent("骗饼不处死（OnDetonate 终审复核命中）：slot=%d throw=%d rockRef=%d targetUid=%d early=%d",
                slot, shot.throwGen, shot.rockRef, shot.targetUid, lateEarlyHit ? 1 : 0);
            continue;
        }

        g_BaitRocks.Erase(i);
        bool confirmedDestroyed = shot.destroyed || !rockAlive;
        TR_LogEvent("骗饼结算（判据2·OnDetonate）：slot=%d throw=%d rockRef=%d detonate=%d destroyed=%d rockAlive=%d hit=%d",
            slot, shot.throwGen, shot.rockRef, shot.detonateTick, shot.destroyed ? 1 : 0, rockAlive ? 1 : 0, shot.hitTarget ? 1 : 0);

        if (!confirmedDestroyed)
        {
            g_iStatBaitRockCancelled++;
            TR_LogEvent("骗饼取消（OnDetonate 后实体仍存活，归因不明）：slot=%d throw=%d rockRef=%d",
                slot, shot.throwGen, shot.rockRef);
            continue;
        }

        if (slayCount < sizeof(slaySlot))
        {
            slaySlot[slayCount] = slot;
            slayTankId[slayCount] = shot.tankId;
            slayTankLife[slayCount] = shot.tankLife;
            slayThrowGen[slayCount] = shot.throwGen;
            slayRockRef[slayCount] = shot.rockRef;
            slayTargetUid[slayCount] = shot.targetUid;
            slayReason[slayCount] = TR_BAIT_ROCK_SLAY_DETONATE;
            slayInFlight[slayCount] = false;
            slayCount++;
        }
    }

    for (int k = 0; k < slayCount; k++)
    {
        int slot = slaySlot[k];
        char reasonText[48];
        TR_BaitRockReasonTag(slayReason[k], reasonText, sizeof(reasonText));

        if (slot < 0)
        {
            int uid = slayTankId[k];
            int tank = GetClientOfUserId(uid);
            if (!TR_IsAiTank(tank) || g_iTankLifeGen[tank] != slayTankLife[k])
            {
                continue;
            }

            // 处死前登记该原版 AI Tank 全部仍在飞的关联原石，待原石 OnDetonate/销毁或 5.0s 超时后再快踢释放槽位
            float deferExpire = gameNow + TR_BAIT_ROCK_DEFER_KICK_TTL;
            for (int m = k; m < slayCount; m++)
            {
                if (slaySlot[m] < 0 && slayTankId[m] == uid && slayInFlight[m])
                {
                    TR_BaitRockAddDeferredKick(uid, slayRockRef[m], deferExpire);
                }
            }
            for (int r = 0; r < g_BaitRocks.Length; r++)
            {
                if (g_BaitRocks.Get(r, TR_BaitRock::replicaSlot) < 0
                    && g_BaitRocks.Get(r, TR_BaitRock::tankId) == uid
                    && g_BaitRocks.Get(r, TR_BaitRock::detonateTick) == 0)
                {
                    TR_BaitRockAddDeferredKick(uid, g_BaitRocks.Get(r, TR_BaitRock::rockRef), deferExpire);
                }
            }
            int lastRef = g_iTankRockLastRef[tank];
            if (lastRef != 0 && lastRef != INVALID_ENT_REFERENCE && (slayInFlight[k] || lastRef != slayRockRef[k]))
            {
                int lastEnt = EntRefToEntIndex(lastRef);
                if (lastEnt > MaxClients && IsValidEntity(lastEnt) && TR_BaitRockGetThrower(lastEnt) == tank)
                {
                    TR_BaitRockAddDeferredKick(uid, lastRef, deferExpire);
                }
            }

            bool deferKick = TR_BaitRockHasDeferredKick(uid);
            g_iStatBaitRockSlaysNative++;
            TR_BaitRockRecordReasonStat(slayReason[k]);
            TR_Log("骗饼处死生效（原版·%s）：Tank#%d userid=%d life=%d throw=%d rockRef=%d targetUid=%d deferKick=%d",
                reasonText, tank, uid, slayTankLife[k], slayThrowGen[k], slayRockRef[k], slayTargetUid[k], deferKick ? 1 : 0);
            if (!TR_KillTank(tank, "骗饼处死", !deferKick) && deferKick)
            {
                TR_BaitRockClearDeferredKickForUser(uid);
            }
        }
        else
        {
            int ent = EntRefToEntIndex(slayTankId[k]);
            if (slot < 0 || slot >= TR_BAIT_REPLICA_SLOTS
                || ent <= MaxClients || !IsValidEntity(ent)
                || g_TCEntityRefs[slot] != slayTankId[k]
                || g_TCActorBirths[slot] != slayTankLife[k]
                || TC_CombatHealth(slot) <= 0)
            {
                continue;
            }
            // 容量补位 Tank 发射的石头以 worldspawn(0) 创建，立即移除补位实体后原石伤害仍 100% 保留。
            g_iStatBaitRockSlaysReplica++;
            TR_BaitRockRecordReasonStat(slayReason[k]);
            TR_Log("骗饼处死生效（补位·%s）：slot=%d ent=%d life=%d throw=%d rockRef=%d targetUid=%d",
                reasonText, slot, ent, slayTankLife[k], slayThrowGen[k], slayRockRef[k], slayTargetUid[k]);
            TC_RemoveReplica(slot);
        }
    }
}
