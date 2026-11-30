// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run 综合控制中心 - 投石 / 拳击 / 目标策略层（M04 / M05 / M06 / M07 / M08）
// 投石由原版能力执行，以 CTankRock::OnRelease_Post 和真实实体确认离手。

#if defined _tankrun_rock_included
 #endinput
#endif
#define _tankrun_rock_included

#define TR_ACT_HULK_THROW          761
#define TR_ACT_TANK_OVERHEAD_THROW 762
#define TR_FIRST_ROCK_TERRAIN_GRACE 6.0
#define TR_FIRST_ROCK_EXIT_CLAW_GRACE 1.75
#define TR_ROCK_SETTLE_MAX_AGE 15.0
#define TR_QUICK_ROCK_FACE_DOT_MIN 0.90
#define TR_QUICK_ROCK_ALLOW_RANGE_GRACE 0.45
#define TR_QUICK_ROCK_TURN_RATE 420.0
#define TR_QUICK_ROCK_AIM_RATE 360.0

DynamicDetour g_hFirstRockClawGate;
ConVar g_cvAiAbilities;
ConVar g_cvTankThrowAllowRange;
ConVar g_cvTankThrowLoftRate;
ConVar g_cvTankThrowMaxLoft;
ConVar g_cvTankThrowForce;
ConVar g_cvTankThrowLeadFactor;

int g_iStatThrowActivate = 0;
int g_iStatThrowGateBlocked = 0;
int g_iStatDelayedBlocked = 0;
int g_iStatThrowStaggerCancel = 0;
int g_iStatQuickFirstRock = 0;
int g_iStatChooseVictim = 0;

int g_iTankRockLastRef[MAXPLAYERS + 1];
float g_fTankRockReleaseClock[MAXPLAYERS + 1];
int g_iTankRockThrowActivity[MAXPLAYERS + 1];
bool g_bQuickFirstRockThrow[MAXPLAYERS + 1];
bool g_bQuickRockViewInit[MAXPLAYERS + 1];
float g_fQuickRockView[MAXPLAYERS + 1][3];
float g_fTankQuickInjectedAt[MAXPLAYERS + 1];
int g_iTankQuickTargetUid[MAXPLAYERS + 1];
float g_fTankQuickAlignUntil[MAXPLAYERS + 1];
float g_fTankQuickAllowBandSince[MAXPLAYERS + 1];

void TR_ClearQuickFirstRockThrow(int tank)
{
    if (tank < 1 || tank > MaxClients) return;
    g_bQuickFirstRockThrow[tank] = false;
    g_bQuickRockViewInit[tank] = false;
    g_fTankQuickInjectedAt[tank] = 0.0;
}

void TR_ClearQuickFirstRockState(int tank)
{
    if (tank < 1 || tank > MaxClients) return;
    g_bQuickFirstRockThrow[tank] = false;
    g_bQuickRockViewInit[tank] = false;
    g_fTankQuickInjectedAt[tank] = 0.0;
    g_iTankQuickTargetUid[tank] = 0;
    g_fTankQuickAlignUntil[tank] = 0.0;
    g_fTankQuickAllowBandSince[tank] = 0.0;
}

void TR_InstallFirstRockClawGate()
{
    g_cvAiAbilities = FindConVar("z_allow_ai_to_use_abilities");
    g_cvTankThrowAllowRange = FindConVar("tank_throw_allow_range");
    g_cvTankThrowLoftRate = FindConVar("tank_throw_loft_rate");
    g_cvTankThrowMaxLoft = FindConVar("tank_throw_max_loft_angle");
    g_cvTankThrowForce = FindConVar("z_tank_throw_force");
    g_cvTankThrowLeadFactor = FindConVar("tank_throw_lead_time_factor");

    bool enabled;
    if (GetFeatureStatus(FeatureType_Native, "DynamicDetour.DynamicDetour") == FeatureStatus_Available)
    {
        GameData data = new GameData("tankrun_firstrock");
        if (data != null)
        {
            Address primary = data.GetMemSig("TankRun::CTankClaw::PrimaryAttack");
            delete data;
            if (primary != Address_Null)
            {
                g_hFirstRockClawGate = new DynamicDetour(primary, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity);
                enabled = g_hFirstRockClawGate != null && g_hFirstRockClawGate.Enable(Hook_Pre, TR_DetourFirstRockClaw);
                if (!enabled) delete g_hFirstRockClawGate;
            }
        }
    }
    TR_Log("严格首石拳击入口：%s", enabled ? "已启用原生 CTankClaw::PrimaryAttack 拦截" : "签名或扩展不可用，使用输入、动画和命中保护");
}

void TR_ResetRockTelemetry(int tank)
{
    TR_ClearRockMotion(tank);
    g_iTankRockLastRef[tank] = INVALID_ENT_REFERENCE;
    g_fTankRockReleaseClock[tank] = 0.0;
    g_iTankRockThrowActivity[tank] = 0;
}

// ---------------------------------------------------------------- 工具
int TR_SafeOwner(int entity)
{
    if (entity <= MaxClients || !IsValidEntity(entity)) return 0;
    if (HasEntProp(entity, Prop_Send, "m_hOwnerEntity")) return GetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity");
    if (HasEntProp(entity, Prop_Data, "m_hOwnerEntity")) return GetEntPropEnt(entity, Prop_Data, "m_hOwnerEntity");
    return 0;
}

int TR_TankFromThrowAbility(int ability)
{
    if (ability <= 0 || !IsValidEntity(ability))
    {
        return 0;
    }
    int owner = TR_SafeOwner(ability);
    if (owner > 0 && owner <= MaxClients && TR_IsTankClient(owner))
    {
        return owner;
    }
    // Concurrent Tanks can choose the same animation. Match the ability entity itself.
    for (int i = 1; i <= MaxClients; i++)
    {
        if (TR_IsTankClient(i) && HasEntProp(i, Prop_Send, "m_customAbility")
            && GetEntPropEnt(i, Prop_Send, "m_customAbility") == ability) return i;
    }
    return 0;
}

bool TR_IsTankStaggering(int tank)
{
    if (!TR_IsTankClient(tank)) return false;
    if (HasEntProp(tank, Prop_Send, "m_staggerTimer"))
    {
        return GetEntPropFloat(tank, Prop_Send, "m_staggerTimer", 1) > GetGameTime();
    }
    return false;
}

float TR_GetTankStamina(int tank)
{
    if (!TR_IsTankClient(tank)) return -1.0;
    if (HasEntProp(tank, Prop_Send, "m_flStamina"))
        return GetEntPropFloat(tank, Prop_Send, "m_flStamina");
    if (HasEntProp(tank, Prop_Data, "m_flStamina"))
        return GetEntPropFloat(tank, Prop_Data, "m_flStamina");
    return -1.0;
}

float TR_GetThrowAbilityCooldownRemaining(int tank, float now)
{
    if (!TR_IsTankClient(tank) || !HasEntProp(tank, Prop_Send, "m_customAbility")) return 0.0;
    int ability = GetEntPropEnt(tank, Prop_Send, "m_customAbility");
    if (ability <= MaxClients || !IsValidEntity(ability)) return 0.0;
    if (HasEntProp(ability, Prop_Send, "m_nextActivationTimer"))
    {
        float readyAt = GetEntPropFloat(ability, Prop_Send, "m_nextActivationTimer", 1);
        return readyAt > now ? (readyAt - now) : 0.0;
    }
    return 0.0;
}

bool TR_IsTankThrowPending(int tank)
{
    return g_fTankPendingActivation[tank] > 0.0 || g_RockMotion[tank].windupUntil > 0.0
        || g_RockMotion[tank].activating || g_RockMotion[tank].animationRequested;
}

bool TR_HasNativeRockInFlight(int tank)
{
    if (tank < 1 || tank > MaxClients || !TR_IsTankClient(tank))
    {
        return false;
    }
    if (TR_IsTankThrowPending(tank) || TR_BaitRockWaiting(GetClientUserId(tank), -1))
    {
        return true;
    }
    int rockRef = g_iTankRockLastRef[tank];
    if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE)
    {
        int rockEnt = EntRefToEntIndex(rockRef);
        float elapsed = GetEngineTime() - g_fTankRockReleaseClock[tank];
        if (rockEnt > MaxClients && IsValidEntity(rockEnt) && elapsed >= 0.0 && elapsed <= TR_ROCK_SETTLE_MAX_AGE)
        {
            char cls[24];
            if (GetEntityClassname(rockEnt, cls, sizeof(cls)) && StrEqual(cls, "tank_rock"))
            {
                return true;
            }
        }
        g_iTankRockLastRef[tank] = INVALID_ENT_REFERENCE;
    }
    return false;
}

// 满员轮换投石/石头结算保护接口（原版路径）。
// 依赖说明：精确的引擎原生投石中断与石头结算临界判定待 ULTRA REA 研究结论接入后替换内部实现；
// 当前保守守卫覆盖：(1) 投石激活/起手/硬直恢复阶段；(2) 该 Tank 已离手且仍在飞行的 tank_rock 实体未 Detonate/销毁期间（设 15s 安全上界防死锁）。
bool TR_IsNativeTankRockProtected(int tank, char[] reason = "", int reasonLen = 0)
{
    if (tank < 1 || tank > MaxClients || !TR_IsTankClient(tank))
    {
        return false;
    }
    float now = GetGameTime();
    if (TR_IsTankThrowPending(tank) || TR_InRockPhase(tank, now))
    {
        if (reasonLen > 0) strcopy(reason, reasonLen, "原版投石起手/恢复保护");
        return true;
    }
    if (TR_BaitRockWaiting(GetClientUserId(tank), -1))
    {
        if (reasonLen > 0) strcopy(reason, reasonLen, "原石等待当帧命中结算");
        return true;
    }
    int rockRef = g_iTankRockLastRef[tank];
    if (rockRef != 0 && rockRef != INVALID_ENT_REFERENCE)
    {
        int rockEnt = EntRefToEntIndex(rockRef);
        float elapsed = GetEngineTime() - g_fTankRockReleaseClock[tank];
        if (rockEnt > MaxClients && IsValidEntity(rockEnt) && elapsed >= 0.0 && elapsed <= TR_ROCK_SETTLE_MAX_AGE)
        {
            char cls[24];
            if (GetEntityClassname(rockEnt, cls, sizeof(cls)) && StrEqual(cls, "tank_rock"))
            {
                if (reasonLen > 0) strcopy(reason, reasonLen, "原版石头飞行待结算保护");
                return true;
            }
        }
        g_iTankRockLastRef[tank] = INVALID_ENT_REFERENCE;
    }
    return false;
}

void TR_Rock_OnEntityDestroyed(int entity)
{
    if (entity <= MaxClients)
    {
        return;
    }
    int ref = EntIndexToEntRef(entity);
    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_iTankRockLastRef[i] == ref)
        {
            g_iTankRockLastRef[i] = INVALID_ENT_REFERENCE;
        }
    }
}

void TR_OnRockCancelled(int tank, const char[] reason)
{
    if (tank <= 0 || tank > MaxClients) return;
    float now = GetGameTime();
    TR_BaitRockCancelWindup(tank);
    bool hadPending = TR_IsTankThrowPending(tank);
    if (!hadPending)
    {
        // 方案1b：尚未起手扔饼前遭遇硬直不消耗首石资格，继续保持锁拳等待落地后扔饼。
        return;
    }
    g_iStatThrowStaggerCancel++;
    TR_EndRockWindup(tank, now, reason, false);
    if (!g_bTankFirstRockDone[tank])
    {
        // 方案1b：已触发 CThrow 起手后遭硬直打断，原生已进入长冷却（Tank Run 为 999999s），视为首石消耗并解锁近战防木桩。
        TR_CloseRockWindow(tank, false, reason, true);
        TR_Log("首石起手遭硬直打断（方案1b）：Tank#%d userid=%d，解锁近战防冷却木桩", tank, GetClientUserId(tank));
    }
    if (g_cvRockCancelClearStamina != null && g_cvRockCancelClearStamina.BoolValue
        && TR_IsAiTank(tank))
    {
        if (HasEntProp(tank, Prop_Send, "m_flStamina"))
            SetEntPropFloat(tank, Prop_Send, "m_flStamina", 0.0);
        else if (HasEntProp(tank, Prop_Data, "m_flStamina"))
            SetEntPropFloat(tank, Prop_Data, "m_flStamina", 0.0);
    }
    TR_LogEvent("投石被硬直/异常取消：Tank#%d 原因=%s stamina=%.1f", tank, reason, TR_GetTankStamina(tank));
}

public void L4D2_OnStagger_Post(int client, int source)
{
    if (!TR_FeatureEnabled() || !TR_IsAiTank(client)) return;
    if (TR_IsTankThrowPending(client))
    {
        TR_OnRockCancelled(client, "硬直打断投石");
    }
}

void TR_FormatRockSummary(char[] buffer, int maxlen)
{
    Format(buffer, maxlen,
        "投石激活：%d 次\n被总开关/间隔拦截：%d / %d 次\n激活后无释放/硬直中断：%d / %d 次\n首石请求/极速触发：%d / %d 次\n真实释放：%d 次\n首石成功/超时：%d / %d\n拳击挥击：%d 次，命中：%d 次",
        g_iStatThrowActivate, g_iStatThrowGateBlocked, g_iStatDelayedBlocked,
        g_iStatActivationNoRelease, g_iStatThrowStaggerCancel, g_iStatOverrides, g_iStatQuickFirstRock, g_iStatReleases,
        g_iStatFirstRockSuccess, g_iStatFirstRockTimeout, g_iStatSwings, g_iStatHits);
}

// ---------------------------------------------------------------- 首石窗口
void TR_StartRockWindow(int tank, const char[] reason)
{
    if (!TR_IsAiTank(tank) || !TR_FeatureEnabled())
    {
        return;
    }
    if (!TR_FirstRockEnabled() || g_bTankStrategyOff[tank] || g_bTankFirstRockDone[tank] || g_bTankRockWindow[tank])
    {
        return;
    }
    g_bTankRockWindow[tank] = true;
    float now = GetGameTime();
    float timeout = g_cvFirstRockTimeout.FloatValue;
    if (timeout > 0.0)
    {
        g_fTankRockDeadline[tank] = now + timeout;
        g_fTankRockHardDeadline[tank] = g_fTankRockDeadline[tank] + TR_FIRST_ROCK_TERRAIN_GRACE;
        g_fTankRockAbsoluteDeadline[tank] = now + timeout + TR_FIRST_ROCK_TERRAIN_GRACE * 2.0;
    }
    else
    {
        g_fTankRockDeadline[tank] = 0.0;
        g_fTankRockHardDeadline[tank] = 0.0;
        g_fTankRockAbsoluteDeadline[tank] = 0.0;
    }
    g_fTankRockPausedAt[tank] = 0.0;
    g_iTankRockAttempts[tank] = 0;

    char diff[32];
    TR_GetDifficulty(diff, sizeof(diff));
    float spawnAge = g_fTankSpawnTime[tank] > 0.0 ? now - g_fTankSpawnTime[tank] : 99.0;
    if ((StrEqual(diff, "Easy", false) || StrEqual(diff, "Normal", false)) && spawnAge < 10.0)
    {
        TR_LogEvent("首石窗口提示：当前难度=%s 且出生仅 %.1f 秒，引擎开局 10 秒禁投门可能延迟原版起手（近距极速首石可绕过，Tank#%d）",
            diff, spawnAge, tank);
    }
    if (timeout > 0.0)
    {
        TR_LogEvent("首石窗口开启 客户端#%d（%s）超时 %.1f 秒 绝对上限 %.1f 秒", tank, reason,
            timeout, g_fTankRockAbsoluteDeadline[tank] - now);
    }
    else
    {
        TR_LogEvent("首石窗口开启 客户端#%d（%s）超时=禁用（方案1b）", tank, reason);
    }
}

void TR_CloseRockWindow(int tank, bool success, const char[] reason, bool markDone = true)
{
    bool wasOpen = g_bTankRockWindow[tank];
    bool wasPending = !g_bTankFirstRockDone[tank];
    if (markDone)
    {
        g_bTankFirstRockDone[tank] = true;
    }
    g_bTankRockWindow[tank] = false;
    g_fTankRockDeadline[tank] = 0.0;
    g_fTankRockHardDeadline[tank] = 0.0;
    g_fTankRockAbsoluteDeadline[tank] = 0.0;
    g_fTankRockPausedAt[tank] = 0.0;
    g_fTankTraversalPunchUntil[tank] = 0.0;
    g_fTankPendingActivation[tank] = 0.0;
    g_bTankQuickPulseOff[tank] = false;
    g_iTankCachedQuickTarget[tank] = 0;
    TR_ClearQuickFirstRockState(tank);
    if (success && (wasOpen || wasPending))
    {
        g_iStatFirstRockSuccess++;
    }
    if (wasOpen || wasPending)
    {
        TR_LogEvent("首石状态结束 客户端#%d 成功=%s（%s）", tank, success ? "是" : "否", reason);
    }
}

bool TR_FirstRockEnabled()
{
    return TR_FeatureEnabled() && !g_bRoundEnded && g_cvFirstRock.BoolValue && g_cvRockEnabled.BoolValue
        && g_cvRockTypes.IntValue != 0
        && (g_cvAiAbilities == null || g_cvAiAbilities.BoolValue);
}

void TR_NoteFirstRockClimb(int tank, float now)
{
    if (TR_FirstRockEnabled() && !g_bTankFirstRockDone[tank] && !g_bTankStrategyOff[tank])
        g_fTankTraversalPunchUntil[tank] = now + TR_FIRST_ROCK_EXIT_CLAW_GRACE;
}

bool TR_HasSurvivorInClawDanger(int tank, float radius = 130.0)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (TR_IsSurvivor(i) && TR_ClawWithinRange(tank, i, radius))
        {
            return true;
        }
    }
    return false;
}

bool TR_FirstRockPending(int tank, float now)
{
    if (!TR_FirstRockEnabled() || !TR_IsAiTank(tank)) return false;
    if (!g_bTankTracked[tank] || g_iTankUserId[tank] != GetClientUserId(tank)) TR_TrackTank(tank, "首个拳击检查");
    TR_UpdateFirstRockWindow(tank, now);
    if (g_bTankStrategyOff[tank] || g_bTankFirstRockDone[tank]) return false;
    return true;
}

bool TR_FirstRockClawGuard(int tank, float now, bool forSurvivorHit = false)
{
    if (!TR_FirstRockPending(tank, now)) return false;
    if (forSurvivorHit) return true;
    if (g_cvFirstRockAllowProps != null && g_cvFirstRockAllowProps.BoolValue
        && !TR_HasSurvivorInClawDanger(tank, 130.0))
    {
        return false;
    }
    return true;
}

MRESReturn TR_DetourFirstRockClaw(int claw)
{
    if (!TR_FeatureEnabled() || !TR_IsClawDamageEntity(claw) || !HasEntProp(claw, Prop_Data, "m_hOwner")) return MRES_Ignored;
    int tank = GetEntPropEnt(claw, Prop_Data, "m_hOwner");
    if (!TR_IsAiTank(tank)) return MRES_Ignored;
    if (TR_BaitRockIsPunchLocked(tank))
    {
        TR_BaitRockNotePunchBlocked(tank, "CTankClaw::PrimaryAttack");
        TR_Bait_CancelPendingOnPunchLock(tank);
        return MRES_Supercede;
    }
    if (TR_ShouldBlockClaw(tank, GetGameTime())) return MRES_Supercede;
    if (!TR_FirstRockEnabled()) return MRES_Ignored;
    if (!g_bTankTracked[tank] || g_iTankUserId[tank] != GetClientUserId(tank)) TR_TrackTank(tank, "首个原生拳击请求");
    if (!g_bTankFirstContact[tank]) TR_UpdateFirstContact(tank, true);
    if (!TR_FirstRockClawGuard(tank, GetGameTime(), false)) return MRES_Ignored;
    TR_LogBlockedFirstRockClaw(tank, "武器入口");
    return MRES_Supercede;
}

void TR_LogBlockedFirstRockClaw(int tank, const char[] source)
{
    if (g_bTankTraversalPunchLogged[tank]) return;
    g_bTankTraversalPunchLogged[tank] = true;
    TR_Log("严格首石禁拳：Tank#%d userid=%d 入口=%s", tank, GetClientUserId(tank), source);
}

bool TR_IsClawDamageEntity(int entity)
{
    if (entity <= MaxClients || !IsValidEntity(entity)) return false;
    char classname[32];
    return GetEntityClassname(entity, classname, sizeof(classname))
        && (StrEqual(classname, "weapon_tank_claw") || StrEqual(classname, "tank_claw"));
}

bool TR_IsTankClimbOrJumpActivity(int tank)
{
    if (GetFeatureStatus(FeatureType_Native, "PlayerAnimState.FromPlayer") == FeatureStatus_Available
        && GetFeatureStatus(FeatureType_Native, "PlayerAnimState.GetMainActivity") == FeatureStatus_Available)
    {
        PlayerAnimState anim = PlayerAnimState.FromPlayer(tank);
        if (view_as<Address>(anim) != Address_Null)
        {
            switch (anim.GetMainActivity())
            {
                // Same-build Tank locomotion climbing exclusions, plus jump activities.
                case 658, 659, 660, 661, 662, 663, 664, 665, 710, 711, 719, 720, 722, 724, 729, 731, 734, 736: return true;
            }
        }
    }
    return false;
}

bool TR_RockTraversalBusy(int tank, float now)
{
    if (now < g_fTankRockTraverseUntil[tank] || GetEntityMoveType(tank) == MOVETYPE_LADDER
        || (GetEntityFlags(tank) & FL_ONGROUND) == 0) return true;
    if (HasEntProp(tank, Prop_Send, "m_hGroundEntity") && GetEntPropEnt(tank, Prop_Send, "m_hGroundEntity") < 0) return true;
    return TR_IsTankClimbOrJumpActivity(tank);
}

public Action L4D_OnDoAnimationEvent(int client, int &event, int &variantParam)
{
    if (!TR_AttackControlsActive(client)) return Plugin_Continue;
    if (event == view_as<int>(PLAYERANIMEVENT_ROCK_THROW) && g_cvRockEnabled.BoolValue && g_cvRockTypes.IntValue != 0)
    {
        if (!g_RockMotion[client].activating) TR_BeginRockActivation(client);
        g_RockMotion[client].animationRequested = true;
        g_iTankRockThrowActivity[client] = 0;
    }
    if (event == view_as<int>(PLAYERANIMEVENT_HAND_ATTACK) || event == view_as<int>(PLAYERANIMEVENT_HAND_LOW_ATTACK))
    {
        if (TR_BaitRockIsPunchLocked(client))
        {
            TR_BaitRockNotePunchBlocked(client, "出拳动画");
            TR_Bait_CancelPendingOnPunchLock(client);
            return Plugin_Handled;
        }
        if (TR_FirstRockClawGuard(client, GetGameTime()))
        {
            TR_LogBlockedFirstRockClaw(client, "出拳动画");
            return Plugin_Handled;
        }
        if (TR_ShouldBlockClaw(client, GetGameTime())) return Plugin_Handled;
    }
    return Plugin_Continue;
}

public void L4D_OnDoAnimationEvent_Post(int client, int event, int variantParam)
{
    if (!TR_FeatureEnabled() || !TR_IsAiTank(client)) return;
    PlayerAnimEvent_t activityEvent = view_as<PlayerAnimEvent_t>(event);
    if (activityEvent == PLAYERANIMEVENT_ROCK_THROW)
    {
        // CThrow emits this only after passing its initial eligibility gates.
        float now = GetGameTime();
        g_fTankPendingActivation[client] = now;
        float quickDt = GetEngineTime() - g_fTankQuickInjectedAt[client];
        if (g_fTankQuickInjectedAt[client] > 0.0 && quickDt >= 0.0 && quickDt <= 0.25)
        {
            g_bQuickFirstRockThrow[client] = true;
        }
        TR_BaitRockNativeWindup(client);
        if (g_RockMotion[client].animationRequested)
        {
            TR_ConfirmRockWindup(client, now);
            if (g_RockMotion[client].locked)
            {
                float curEye[3], initDesired[3];
                GetClientEyeAngles(client, curEye);
                if (TR_GetControlledRockView(client, now, curEye, initDesired))
                {
                    TeleportEntity(client, NULL_VECTOR, initDesired, NULL_VECTOR);
                    float cleanRot[3];
                    cleanRot[0] = 0.0;
                    cleanRot[1] = initDesired[1];
                    cleanRot[2] = 0.0;
                    SetEntPropVector(client, Prop_Send, "m_angRotation", cleanRot);
                }
            }
        }
        TR_Glow_BeginNativeThrow(client);
        return;
    }
    if (activityEvent == PLAYERANIMEVENT_HAND_ATTACK || activityEvent == PLAYERANIMEVENT_HAND_LOW_ATTACK)
    {
        if (g_fTankPendingActivation[client] > 0.0 || g_RockMotion[client].windupUntil > 0.0)
        {
            TR_EndRockWindup(client, GetGameTime(), "切换为拳击动画");
        }
        TR_Bait_BeginNativeSwing(client, activityEvent == PLAYERANIMEVENT_HAND_LOW_ATTACK,
            activityEvent == PLAYERANIMEVENT_HAND_LOW_ATTACK ? "HAND_LOW_ATTACK" : "HAND_ATTACK");
        return;
    }
    if (activityEvent == PLAYERANIMEVENT_JUMP || activityEvent == PLAYERANIMEVENT_TANK_CLIMB || activityEvent == PLAYERANIMEVENT_LAND)
    {
        if ((activityEvent == PLAYERANIMEVENT_JUMP || activityEvent == PLAYERANIMEVENT_TANK_CLIMB)
            && (g_fTankPendingActivation[client] > 0.0 || g_RockMotion[client].windupUntil > 0.0))
        {
            TR_EndRockWindup(client, GetGameTime(), "投石被攀跳中断");
        }
        if (!TR_FirstRockEnabled()) return;
        if (!g_bTankTracked[client] || g_iTankUserId[client] != GetClientUserId(client))
            TR_TrackTank(client, "首个攀跳事件");
        float now = GetGameTime();
        g_fTankRockTraverseUntil[client] = now + 0.20;
        TR_NoteFirstRockClimb(client, now);
    }
}

public void L4D_OnDoAnimationEvent_PostHandled(int client, int event, int variantParam)
{
    if (!TR_AttackControlsActive(client) || event != view_as<int>(PLAYERANIMEVENT_ROCK_THROW)) return;
    g_RockMotion[client].animationRequested = false;
    g_RockMotion[client].activating = false;
    g_fTankPendingActivation[client] = 0.0;
    TR_BaitRockCancelWindup(client);
    TR_Glow_EndNativeThrow(client);
}

void TR_UpdateFirstRockWindow(int tank, float now)
{
    if (g_bTankFirstRockDone[tank]) return;
    if (!TR_IsTankClient(tank))
    {
        TR_CloseRockWindow(tank, false, "Tank 失效或已死亡", true);
        return;
    }
    if (!TR_FirstRockEnabled() || g_bTankStrategyOff[tank])
    {
        if (g_bTankRockWindow[tank])
            TR_CloseRockWindow(tank, false, "开关或该 Tank 策略关闭", false);
        return;
    }
    if (TR_IsTankThrowPending(tank) && TR_IsTankStaggering(tank))
    {
        TR_OnRockCancelled(tank, "首石起手期硬直打断");
        return;
    }
    if (!g_bTankRockWindow[tank]) return;

    // 方案1b：默认 tankrun_firstrock_timeout = 0.0 彻底关闭时间超时触发，绝不因贴脸跟随而自动放开出拳。
    float timeout = g_cvFirstRockTimeout.FloatValue;
    if (timeout <= 0.0) return;

    if (g_fTankRockAbsoluteDeadline[tank] <= 0.0)
    {
        g_fTankRockDeadline[tank] = now + timeout;
        g_fTankRockHardDeadline[tank] = g_fTankRockDeadline[tank] + TR_FIRST_ROCK_TERRAIN_GRACE;
        g_fTankRockAbsoluteDeadline[tank] = now + timeout + TR_FIRST_ROCK_TERRAIN_GRACE * 2.0;
    }
    if (now >= g_fTankRockAbsoluteDeadline[tank])
    {
        TR_Log("严格首石触及绝对上限：Tank#%d userid=%d 请求次数=%d，恢复近战", tank, GetClientUserId(tank), g_iTankRockAttempts[tank]);
        TR_CloseRockWindow(tank, false, "触及不可延期绝对上限", true);
        g_iStatFirstRockTimeout++;
        return;
    }
    float pending = g_fTankPendingActivation[tank];
    if (pending > 0.0 && now - pending <= TR_ROCK_WINDUP_LIMIT) return;

    if (TR_RockTraversalBusy(tank, now))
    {
        if (g_fTankRockPausedAt[tank] == 0.0)
        {
            g_fTankRockPausedAt[tank] = now;
            TR_LogEvent("首石等待落地：Tank#%d userid=%d", tank, GetClientUserId(tank));
        }
        return;
    }
    if (g_fTankRockPausedAt[tank] > 0.0)
    {
        g_fTankRockDeadline[tank] += now - g_fTankRockPausedAt[tank];
        g_fTankRockPausedAt[tank] = 0.0;
        // A long climb must still leave an opportunity to aim and throw on stable ground,
        // while staying bounded by the non-extendable absolute deadline.
        float landingDeadline = now + timeout;
        if (g_fTankRockDeadline[tank] < landingDeadline) g_fTankRockDeadline[tank] = landingDeadline;
        if (g_fTankRockHardDeadline[tank] < landingDeadline) g_fTankRockHardDeadline[tank] = landingDeadline;
        if (g_fTankRockAbsoluteDeadline[tank] > 0.0)
        {
            if (g_fTankRockDeadline[tank] > g_fTankRockAbsoluteDeadline[tank])
                g_fTankRockDeadline[tank] = g_fTankRockAbsoluteDeadline[tank];
            if (g_fTankRockHardDeadline[tank] > g_fTankRockAbsoluteDeadline[tank])
                g_fTankRockHardDeadline[tank] = g_fTankRockAbsoluteDeadline[tank];
        }
        TR_LogEvent("首石落地恢复：Tank#%d userid=%d", tank, GetClientUserId(tank));
    }
    if (now >= g_fTankRockHardDeadline[tank] || now >= g_fTankRockDeadline[tank])
    {
        TR_Log("严格首石超时：Tank#%d userid=%d 请求次数=%d，恢复近战", tank, GetClientUserId(tank), g_iTankRockAttempts[tank]);
        TR_CloseRockWindow(tank, false, "等待至上限仍未确认原生离手", true);
        g_iStatFirstRockTimeout++;
        return;
    }
    if (g_iTankRockAttempts[tank] >= g_cvFirstRockAttempts.IntValue)
        TR_CloseRockWindow(tank, false, "原版投石尝试已用尽", true);
}

void TR_UpdateRockWindows()
{
    float now = GetGameTime();
    for (int i = 1; i <= MaxClients; i++)
    {
        // 投石激活后长时间没有真实释放：记录可观测的失败信息；若原生能力已进入长冷却则按方案1b解锁防木桩。
        if (g_fTankPendingActivation[i] > 0.0 && now - g_fTankPendingActivation[i] > TR_ROCK_WINDUP_LIMIT)
        {
            TR_BaitRockCancelWindup(i);
            g_fTankPendingActivation[i] = 0.0;
            g_RockMotion[i].windupUntil = 0.0;
            TR_Glow_EndNativeThrow(i);
            g_iStatActivationNoRelease++;
            TR_LogEvent("投石可观测失败：Tank#%d 激活后 %.2f 秒内没有离手后回调", i, TR_ROCK_WINDUP_LIMIT);
            if (TR_IsAiTank(i) && !g_bTankFirstRockDone[i] && TR_GetThrowAbilityCooldownRemaining(i, now) > 5.0)
            {
                TR_Log("首石激活无离手且能力进入长冷却（方案1b）：Tank#%d userid=%d，解锁近战防木桩", i, GetClientUserId(i));
                TR_CloseRockWindow(i, false, "激活未离手且原生冷却已锁定", true);
            }
        }

        if (!TR_IsTankClient(i))
        {
            g_bTankRockWindow[i] = false;
            continue;
        }
        if (g_bTankRockWindow[i] || (TR_FirstRockEnabled() && TR_IsAiTank(i) && !g_bTankFirstRockDone[i]))
        {
            TR_UpdateFirstRockWindow(i, now);
        }
    }
}

int TR_FindNearestQuickThrowTarget(int tank, float &bestDist)
{
    float tankPos[3];
    GetClientAbsOrigin(tank, tankPos);
    int best = 0;
    bestDist = 999999.0;
    for (int pass = 0; pass < 2; pass++)
    {
        bool skipIncap = (pass == 0);
        for (int i = 1; i <= MaxClients; i++)
        {
            if (!TR_IsSurvivor(i)) continue;
            if (skipIncap && TR_IsSurvivorIncapOrPinned(i)) continue;
            float pos[3];
            GetClientAbsOrigin(i, pos);
            float dist = GetVectorDistance(tankPos, pos);
            if (dist < bestDist)
            {
                bestDist = dist;
                best = i;
            }
        }
        if (best > 0) return best;
    }
    return 0;
}

bool TR_TryQuickFirstRock(int tank, float now, bool triedPunch, int &buttons, float angles[3])
{
    if (g_cvFirstRockQuickThrow == null || !g_cvFirstRockQuickThrow.BoolValue) return false;
    if (!TR_FirstRockPending(tank, now)) return false;
    if (TR_IsTankThrowPending(tank)) return false;

    // 底层 CThrow::ActivateAbility (0x10367b60 -> 0x10148e80) 硬要求脚踩实地面；不加 0.20s 延迟，落地首帧即就绪。
    if ((GetEntityFlags(tank) & FL_ONGROUND) == 0 || GetEntityMoveType(tank) == MOVETYPE_LADDER) return false;
    if (HasEntProp(tank, Prop_Send, "m_hGroundEntity") && GetEntPropEnt(tank, Prop_Send, "m_hGroundEntity") < 0) return false;
    if (TR_IsTankStaggering(tank) || TR_IsTankClimbOrJumpActivity(tank)) return false;
    if (TR_GetThrowAbilityCooldownRemaining(tank, now) > 0.0) return false;

    int target = 0;
    float dist = 999999.0;
    float quickRange = g_cvFirstRockQuickRange != null ? g_cvFirstRockQuickRange.FloatValue : 280.0;

    if (!triedPunch && now < g_fTankNextQuickLoS[tank])
    {
        int cached = g_iTankCachedQuickTarget[tank];
        if (cached > 0 && cached <= MaxClients && TR_IsSurvivor(cached))
        {
            float tPos[3], sPos[3];
            GetClientAbsOrigin(tank, tPos);
            GetClientAbsOrigin(cached, sPos);
            dist = GetVectorDistance(tPos, sPos);
            if (quickRange > 0.0 && dist <= quickRange) target = cached;
        }
    }
    else
    {
        g_fTankNextQuickLoS[tank] = now + 0.10;
        g_iTankCachedQuickTarget[tank] = 0;
        int cand = TR_FindNearestQuickThrowTarget(tank, dist);
        if (cand > 0)
        {
            bool inRange = (quickRange > 0.0 && dist <= quickRange);
            float punchMaxRange = quickRange > 320.0 ? quickRange : 320.0;
            bool punchNear = triedPunch && dist <= punchMaxRange;
            if (punchNear || inRange)
            {
                float start[3], end[3];
                GetClientEyePosition(tank, start);
                GetClientEyePosition(cand, end);
                if (TR_HasLineOfSight(tank, cand, start, end))
                {
                    target = cand;
                    g_iTankCachedQuickTarget[tank] = cand;
                }
            }
        }
    }

    if (target <= 0)
    {
        g_fTankQuickAllowBandSince[tank] = 0.0;
        g_fTankQuickAlignUntil[tank] = 0.0;
        return false;
    }

    // 1) 不抢截原生可投距离（>= tank_throw_allow_range）：非紧急禁拳态优先让位原生 ThrowRockAimHelper 分支 A+B
    float allowRange = g_cvTankThrowAllowRange != null ? g_cvTankThrowAllowRange.FloatValue : 250.0;
    if (allowRange < 50.0) allowRange = 250.0;
    if (!triedPunch && dist >= allowRange)
    {
        if (g_fTankQuickAllowBandSince[tank] <= 0.0)
            g_fTankQuickAllowBandSince[tank] = now;
        if ((now - g_fTankQuickAllowBandSince[tank]) < TR_QUICK_ROCK_ALLOW_RANGE_GRACE)
            return false;
    }
    else
    {
        g_fTankQuickAllowBandSince[tank] = 0.0;
    }

    // 2) 面向夹角门禁（FOV dot >= 0.90，即偏角 <= ~25.8°）：未对准前由 SDKHook_PostThink Pre 平滑转向，严禁背身/大侧身强按 IN_ATTACK2
    float tankPos[3], targetPos[3], curEye[3], flatAng[3], tankFwd[3], toTargetFlat[3];
    GetClientAbsOrigin(tank, tankPos);
    GetClientAbsOrigin(target, targetPos);
    GetClientEyeAngles(tank, curEye);
    flatAng[0] = 0.0;
    flatAng[1] = curEye[1];
    flatAng[2] = 0.0;
    GetAngleVectors(flatAng, tankFwd, NULL_VECTOR, NULL_VECTOR);
    tankFwd[2] = 0.0;
    NormalizeVector(tankFwd, tankFwd);
    MakeVectorFromPoints(tankPos, targetPos, toTargetFlat);
    toTargetFlat[2] = 0.0;
    float flatDist = NormalizeVector(toTargetFlat, toTargetFlat);

    g_iTankQuickTargetUid[tank] = GetClientUserId(target);
    if (flatDist > 1.0 && GetVectorDotProduct(tankFwd, toTargetFlat) < TR_QUICK_ROCK_FACE_DOT_MIN)
    {
        buttons &= ~(IN_ATTACK | IN_ATTACK2);
        g_bTankQuickPulseOff[tank] = false;
        g_fTankQuickAlignUntil[tank] = now + 0.15;
        return true;
    }
    g_fTankQuickAlignUntil[tank] = 0.0;

    // 3) 已对准目标：计算原生等价抛射预瞄角并按 1-tick 交替脉冲注入 IN_ATTACK2
    float aimAng[3];
    if (TR_ComputeNativeEquivalentRockAim(tank, target, aimAng))
    {
        angles[0] = aimAng[0];
        angles[1] = aimAng[1];
    }

    buttons &= ~IN_ATTACK;
    if (!g_bTankQuickPulseOff[tank])
    {
        buttons |= IN_ATTACK2;
        g_bTankQuickPulseOff[tank] = true;
        g_fTankQuickInjectedAt[tank] = GetEngineTime();
    }
    else
    {
        buttons &= ~IN_ATTACK2;
        g_bTankQuickPulseOff[tank] = false;
    }

    if (!g_bTankFirstContact[tank])
    {
        g_bTankFirstContact[tank] = true;
        g_fTankFirstContactTime[tank] = now;
    }
    if (!g_bTankRockWindow[tank])
    {
        TR_StartRockWindow(tank, triedPunch ? "近距禁拳极速触发" : "近距落地极速触发");
    }
    if (now >= g_fTankNextQuickThrowLog[tank])
    {
        g_fTankNextQuickThrowLog[tank] = now + 1.0;
        g_iStatQuickFirstRock++;
        TR_LogEvent("极速首石触发：Tank#%d userid=%d 目标=#%d 距离=%.0f（%s）",
            tank, GetClientUserId(tank), target, dist, triedPunch ? "试图出拳被锁" : "刷新/落地近距");
    }
    return true;
}

int TR_ResolveQuickRockAimTarget(int tank)
{
    if (g_iTankQuickTargetUid[tank] > 0)
    {
        int cached = GetClientOfUserId(g_iTankQuickTargetUid[tank]);
        if (TR_IsSurvivor(cached)) return cached;
    }
    int chosen = g_iTankChosenTarget[tank];
    if (chosen > 0 && chosen <= MaxClients && TR_IsSurvivor(chosen)) return chosen;
    float dummyDist;
    return TR_FindNearestQuickThrowTarget(tank, dummyDist);
}

bool TR_ComputeNativeEquivalentRockAim(int tank, int target, float outAngles[3])
{
    if (!TR_IsTankClient(tank) || !TR_IsSurvivor(target)) return false;

    float tankEye[3], targetOrigin[3], mins[3], maxs[3], targetCenter[3];
    GetClientEyePosition(tank, tankEye);
    GetClientAbsOrigin(target, targetOrigin);
    GetClientMins(target, mins);
    GetClientMaxs(target, maxs);
    for (int axis = 0; axis < 3; axis++)
    {
        targetCenter[axis] = targetOrigin[axis] + 0.5 * (mins[axis] + maxs[axis]);
    }

    float dist = GetVectorDistance(tankEye, targetCenter);
    float loftRate = g_cvTankThrowLoftRate != null ? g_cvTankThrowLoftRate.FloatValue : 0.01;
    float maxLoft = g_cvTankThrowMaxLoft != null ? g_cvTankThrowMaxLoft.FloatValue : 30.0;
    float force = g_cvTankThrowForce != null ? g_cvTankThrowForce.FloatValue : 800.0;
    float leadFactor = g_cvTankThrowLeadFactor != null ? g_cvTankThrowLeadFactor.FloatValue : 0.5;
    if (force < 100.0) force = 800.0;

    float loftDeg = dist * loftRate;
    if (loftDeg < 0.0) loftDeg = 0.0;
    if (loftDeg > maxLoft) loftDeg = maxLoft;

    float dxLead = 0.0, dyLead = 0.0;
    char diff[32];
    TR_GetDifficulty(diff, sizeof(diff));
    if (!StrEqual(diff, "Easy", false) && HasEntProp(target, Prop_Data, "m_vecVelocity"))
    {
        float vel[3];
        GetEntPropVector(target, Prop_Data, "m_vecVelocity", vel);
        float leadTime = (dist / force) + leadFactor;
        if (leadTime < 0.0) leadTime = 0.0;
        dxLead = vel[0] * leadTime;
        dyLead = vel[1] * leadTime;
        // 近距（包括 <= 64u 冲脸骗饼）保护：限制水平预测位移不超过当前距离的 65%，绝不将瞄准点推到 Tank 身后
        float leadLen = SquareRoot(dxLead * dxLead + dyLead * dyLead);
        float maxLead = dist * 0.65;
        if (leadLen > maxLead && leadLen > 0.001)
        {
            float ratio = maxLead / leadLen;
            dxLead *= ratio;
            dyLead *= ratio;
        }
    }

    float aimPos[3], aimVec[3];
    aimPos[0] = targetCenter[0] + dxLead;
    aimPos[1] = targetCenter[1] + dyLead;
    aimPos[2] = targetCenter[2] + Tangent(DegToRad(loftDeg)) * dist;

    MakeVectorFromPoints(tankEye, aimPos, aimVec);
    GetVectorAngles(aimVec, outAngles);
    outAngles[0] = TR_ViewDelta(outAngles[0], 0.0);
    if (outAngles[0] < -89.0) outAngles[0] = -89.0;
    if (outAngles[0] > 89.0) outAngles[0] = 89.0;
    outAngles[1] = TR_ViewDelta(outAngles[1], 0.0);
    outAngles[2] = 0.0;
    return true;
}

void TR_UpdateQuickFirstRockAimPre(int tank, float now, const float current[3])
{
    if (g_RockMotion[tank].locked)
    {
        g_bQuickRockViewInit[tank] = false;
        return;
    }

    bool inQuickWindup = g_bQuickFirstRockThrow[tank] && TR_IsTankThrowPending(tank);
    bool inPreAlign = !inQuickWindup && now <= g_fTankQuickAlignUntil[tank] && TR_FirstRockPending(tank, now);
    if (!inQuickWindup && !inPreAlign)
    {
        g_bQuickRockViewInit[tank] = false;
        return;
    }

    int target = TR_ResolveQuickRockAimTarget(tank);
    if (target <= 0) return;

    float goal[3];
    if (!TR_ComputeNativeEquivalentRockAim(tank, target, goal)) return;

    if (!g_bQuickRockViewInit[tank])
    {
        g_fQuickRockView[tank][0] = TR_ViewDelta(current[0], 0.0);
        g_fQuickRockView[tank][1] = TR_ViewDelta(current[1], 0.0);
        g_fQuickRockView[tank][2] = 0.0;
        g_bQuickRockViewInit[tank] = true;
    }

    float rate = inQuickWindup ? TR_QUICK_ROCK_AIM_RATE : TR_QUICK_ROCK_TURN_RATE;
    float maxStep = rate * GetTickInterval();
    for (int axis = 0; axis < 2; axis++)
    {
        float delta = TR_ViewDelta(goal[axis], g_fQuickRockView[tank][axis]);
        if (delta > maxStep) delta = maxStep;
        else if (delta < -maxStep) delta = -maxStep;
        g_fQuickRockView[tank][axis] = TR_ViewDelta(g_fQuickRockView[tank][axis] + delta, 0.0);
    }

    if (FloatAbs(TR_ViewDelta(g_fQuickRockView[tank][0], current[0])) >= 0.05
        || FloatAbs(TR_ViewDelta(g_fQuickRockView[tank][1], current[1])) >= 0.05)
    {
        TeleportEntity(tank, NULL_VECTOR, g_fQuickRockView[tank], NULL_VECTOR);
    }
}

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float move[3], float angles[3],
    int &weapon, int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2])
{
    HS_OnPlayerRunCmd(client, buttons, impulse, angles);
    if (!TR_AttackControlsActive(client)) return Plugin_Continue;
    TR_EnsureRockPostThinkHook(client);
    float now = GetGameTime();
    bool changed = TR_ControlRockCmd(client, now, move, angles);
    if (g_bQuickFirstRockThrow[client] && TR_IsTankThrowPending(client))
    {
        // 等效原生 Locomotion->Stop("Throwing rock")：防止极速首石前摇期间继续前冲滑入近身回拉区
        if (move[0] != 0.0 || move[1] != 0.0)
        {
            move[0] = 0.0;
            move[1] = 0.0;
            changed = true;
        }
    }
    if (TR_FirstRockEnabled())
    {
        if (!g_bTankTracked[client] || g_iTankUserId[client] != GetClientUserId(client)) TR_TrackTank(client, "首个 Tank 输入帧");
        if (!g_bTankFirstContact[client]) TR_UpdateFirstContact(client, true);
    }
    bool baitRockPunchLocked = TR_BaitRockIsPunchLocked(client);
    if (baitRockPunchLocked)
    {
        TR_Bait_CancelPendingOnPunchLock(client);
    }
    bool triedPunchBlocked = false;
    if ((buttons & IN_ATTACK) != 0)
    {
        bool firstRockBlocked = TR_FirstRockClawGuard(client, now, false);
        if (baitRockPunchLocked || firstRockBlocked || TR_ClawPolicyBlocks(client, now))
        {
            // 仅剥离主攻击 IN_ATTACK（完整保留 IN_ATTACK2 投石输入）
            buttons &= ~IN_ATTACK;
            changed = true;
            if (baitRockPunchLocked)
            {
                TR_BaitRockNotePunchBlocked(client, "OnPlayerRunCmd");
            }
            else if (firstRockBlocked)
            {
                triedPunchBlocked = true;
                TR_LogBlockedFirstRockClaw(client, "主攻击输入");
            }
        }
    }
    if (TR_TryQuickFirstRock(client, now, triedPunchBlocked, buttons, angles))
    {
        changed = true;
    }
    return changed ? Plugin_Changed : Plugin_Continue;
}

// 首次接敌检测（周期扫描调用，避免每帧 trace）
void TR_UpdateFirstContact(int tank, bool earlyCommand = false)
{
    if (!TR_IsAiTank(tank) || g_bTankFirstContact[tank])
    {
        return;
    }
    float interval = g_cvTargetScan.FloatValue;
    if (earlyCommand && interval > 0.12) interval = 0.12;
    if (interval < 0.1)
    {
        interval = 0.1;
    }
    float now = GetGameTime();
    if (now - g_fTankLastContactScan[tank] < interval)
    {
        return;
    }
    g_fTankLastContactScan[tank] = now;

    int survivor = TR_FindVisibleSurvivor(tank);
    if (survivor <= 0)
    {
        return;
    }
    g_bTankFirstContact[tank] = true;
    g_fTankFirstContactTime[tank] = now;
    TR_LogEvent("首次接敌 客户端#%d → 幸存者#%d", tank, survivor);
    TR_StartRockWindow(tank, "首次接敌");
}

// ---------------------------------------------------------------- 目标策略
bool TR_IsSurvivorIncapOrPinned(int client)
{
    if (!TR_IsSurvivor(client)) return true;
    if (HasEntProp(client, Prop_Send, "m_isIncapacitated") && GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_isHangingFromLedge") && GetEntProp(client, Prop_Send, "m_isHangingFromLedge") != 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_tongueOwner") && GetEntPropEnt(client, Prop_Send, "m_tongueOwner") > 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_pounceAttacker") && GetEntPropEnt(client, Prop_Send, "m_pounceAttacker") > 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_jockeyAttacker") && GetEntPropEnt(client, Prop_Send, "m_jockeyAttacker") > 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_pummelAttacker") && GetEntPropEnt(client, Prop_Send, "m_pummelAttacker") > 0)
        return true;
    if (HasEntProp(client, Prop_Send, "m_carryAttacker") && GetEntPropEnt(client, Prop_Send, "m_carryAttacker") > 0)
        return true;
    return false;
}

float TR_GetSurvivorEffectiveHealth(int client)
{
    float hp = float(GetClientHealth(client));
    float temp = 0.0;
    if (GetFeatureStatus(FeatureType_Native, "L4D_GetTempHealth") == FeatureStatus_Available)
    {
        temp = L4D_GetTempHealth(client);
    }
    else if (HasEntProp(client, Prop_Send, "m_healthBuffer") && HasEntProp(client, Prop_Send, "m_healthBufferTime"))
    {
        ConVar decay = FindConVar("pain_pills_decay_rate");
        float rate = decay != null ? decay.FloatValue : 0.27;
        float buf = GetEntPropFloat(client, Prop_Send, "m_healthBuffer");
        float elapsed = GetGameTime() - GetEntPropFloat(client, Prop_Send, "m_healthBufferTime");
        temp = buf - elapsed * rate;
    }
    if (temp > 0.0) hp += temp;
    return hp;
}

int TR_FindMountedGunSurvivor()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!TR_IsSurvivor(i)) continue;
        if (HasEntProp(i, Prop_Send, "m_usingMountedGun") && GetEntProp(i, Prop_Send, "m_usingMountedGun") > 0)
            return i;
        if (HasEntProp(i, Prop_Send, "m_usingMountedWeapon") && GetEntProp(i, Prop_Send, "m_usingMountedWeapon") > 0)
            return i;
    }
    return 0;
}

bool TR_IsSurvivorBiled(int client)
{
    if (!TR_IsSurvivor(client)) return false;
    if (HasEntProp(client, Prop_Send, "m_itTimer"))
    {
        return GetEntPropFloat(client, Prop_Send, "m_itTimer", 1) > GetGameTime();
    }
    return false;
}

int TR_SelectStrategyTarget(int tank, int curTarget = 0)
{
    TR_TargetMode mode = view_as<TR_TargetMode>(g_cvTargetMode.IntValue);
    if (mode == TRT_NATIVE)
    {
        return 0;
    }
    if (mode == TRT_FIXED)
    {
        int fixed = g_cvTargetFixed.IntValue;
        if (fixed > 0 && fixed <= MaxClients && TR_IsSurvivor(fixed))
        {
            return fixed;
        }
        return 0;
    }

    float tankPos[3];
    GetClientAbsOrigin(tank, tankPos);
    bool wantSkipIncap = g_cvTargetSkipIncap != null && g_cvTargetSkipIncap.BoolValue;
    int best = 0;
    float bestValue = 0.0;
    bool usedSkipIncap = false;

    for (int pass = 0; pass < 2; pass++)
    {
        bool skipIncap = (pass == 0) && wantSkipIncap;
        if (pass == 1 && !wantSkipIncap) break;
        best = 0;
        bestValue = 0.0;
        for (int i = 1; i <= MaxClients; i++)
        {
            if (!TR_IsSurvivor(i))
            {
                continue;
            }
            if (skipIncap && TR_IsSurvivorIncapOrPinned(i))
            {
                continue;
            }
            float val = 0.0;
            if (mode == TRT_NEAREST || mode == TRT_FARTHEST)
            {
                float target[3];
                GetClientAbsOrigin(i, target);
                val = GetVectorDistance(tankPos, target);
            }
            else if (mode == TRT_LOWHP)
            {
                val = TR_GetSurvivorEffectiveHealth(i);
            }

            if (best == 0)
            {
                best = i;
                bestValue = val;
                continue;
            }
            bool better = false;
            switch (mode)
            {
                case TRT_NEAREST:  better = val < bestValue;
                case TRT_FARTHEST: better = val > bestValue;
                case TRT_LOWHP:    better = val < bestValue;
            }
            if (better)
            {
                best = i;
                bestValue = val;
            }
        }
        if (best > 0)
        {
            usedSkipIncap = skipIncap;
            break;
        }
    }

    if (best > 0 && (mode == TRT_NEAREST || mode == TRT_FARTHEST)
        && curTarget > 0 && curTarget <= MaxClients && curTarget != best
        && TR_IsSurvivor(curTarget)
        && (!usedSkipIncap || !TR_IsSurvivorIncapOrPinned(curTarget)))
    {
        float hyst = g_cvTargetHysteresis != null ? g_cvTargetHysteresis.FloatValue : 0.0;
        if (hyst > 0.0)
        {
            float curPos[3];
            GetClientAbsOrigin(curTarget, curPos);
            float curDist = GetVectorDistance(tankPos, curPos);
            if (mode == TRT_NEAREST && (curDist - bestValue) < hyst) return curTarget;
            if (mode == TRT_FARTHEST && (bestValue - curDist) < hyst) return curTarget;
        }
    }
    return best;
}

public Action L4D2_OnChooseVictim(int specialInfected, int &curTarget)
{
    if (specialInfected <= 0 || specialInfected > MaxClients || !TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }
    if (!TR_IsTankClient(specialInfected))
    {
        return Plugin_Continue;
    }
    if (!TR_IsAiTank(specialInfected))
    {
        return Plugin_Continue;
    }

    g_iStatChooseVictim++;
    int previousTarget = curTarget;
    g_iTankChosenTarget[specialInfected] = curTarget;
    float now = GetGameTime();
    g_fTankChosenTime[specialInfected] = now;
    bool logDecision = now >= g_fTankNextVictimTrace[specialInfected];
    if (logDecision)
    {
        g_fTankNextVictimTrace[specialInfected] = now + 1.0;
        TR_LogEvent("目标选择 forward：Tank#%d 当前目标=%d 策略=%d 机枪手=%d 目标胆汁=%d",
            specialInfected, curTarget, g_cvTargetMode.IntValue,
            TR_FindMountedGunSurvivor(), TR_IsSurvivorBiled(curTarget) ? 1 : 0);
    }

    int desired = TR_SelectStrategyTarget(specialInfected, curTarget);
    if (desired <= 0 || desired == curTarget)
    {
        return Plugin_Continue;
    }
    curTarget = desired;
    g_iTankChosenTarget[specialInfected] = desired;
    if (logDecision)
    {
        TR_LogEvent("目标策略覆盖：Tank#%d 目标 %d → %d（插件策略）", specialInfected, previousTarget, desired);
    }
    return Plugin_Changed;
}

// ---------------------------------------------------------------- 投石激活门
public Action L4D_OnCThrowActivate(int ability)
{
    if (!TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }
    int tank = TR_TankFromThrowAbility(ability);
    g_iStatThrowActivate++;

    if (!g_cvRockEnabled.BoolValue || (TR_AttackControlsActive(tank) && g_cvRockTypes.IntValue == 0))
    {
        g_iStatThrowGateBlocked++;
        if (tank > 0)
        {
            g_iTankBlockedCount[tank]++;
        }
        TR_LogEvent("投石被拦截：%s（ability=%d tank=%d）", g_cvRockEnabled.BoolValue ? "未选投石动作" : "总开关关闭", ability, tank);
        return Plugin_Handled;
    }

    if (tank > 0)
    {
        float minDelay = g_cvRockMinDelay.FloatValue;
        if (minDelay > 0.0 && g_fTankLastRelease[tank] > 0.0)
        {
            float since = GetGameTime() - g_fTankLastRelease[tank];
            if (since < minDelay)
            {
                g_iStatDelayedBlocked++;
                g_iTankBlockedCount[tank]++;
                TR_LogEvent("投石被拦截：插件最小间隔（Tank#%d 距上次 %.1f 秒 < %.1f 秒）",
                    tank, since, minDelay);
                return Plugin_Handled;
            }
        }
        float now = GetGameTime();
        g_fTankLastThrowAttempt[tank] = now;
        float quickDt = GetEngineTime() - g_fTankQuickInjectedAt[tank];
        if (g_fTankQuickInjectedAt[tank] > 0.0 && quickDt >= 0.0 && quickDt <= 0.25)
        {
            g_bQuickFirstRockThrow[tank] = true;
        }
        if (TR_FirstRockEnabled() && TR_IsAiTank(tank))
        {
            if (!g_bTankTracked[tank] || g_iTankUserId[tank] != GetClientUserId(tank)) TR_TrackTank(tank, "首次投石检查");
            if (!g_bTankFirstContact[tank]) TR_UpdateFirstContact(tank, true);
            TR_UpdateFirstRockWindow(tank, now);
            if (g_bTankRockWindow[tank])
            {
                g_iTankRockAttempts[tank]++;
                g_iTankOverrides[tank]++;
                g_iStatOverrides++;
                TR_LogEvent("首石原版激活尝试：Tank#%d userid=%d ability=%d 次数=%d",
                    tank, GetClientUserId(tank), ability, g_iTankRockAttempts[tank]);
            }
        }
    }

    if (TR_AttackControlsActive(tank) && !g_RockMotion[tank].locked && !TR_InRockPhase(tank, GetGameTime()))
        TR_BeginRockActivation(tank);
    TR_LogEvent("投石激活：ability=%d tank=%d", ability, tank);
    return Plugin_Continue;
}

public void L4D_OnCThrowActivate_Post(int ability)
{
    if (!TR_FeatureEnabled()) return;
    int tank = TR_TankFromThrowAbility(ability);
    if (!TR_IsAiTank(tank)) return;
    g_RockMotion[tank].activating = false;
    float now = GetGameTime();
    if (g_fTankPendingActivation[tank] > 0.0 && now - g_fTankPendingActivation[tank] <= GetTickInterval())
    {
        TR_Glow_UpdateNativeTank(tank);
        TR_LogEvent("投石能力发出原版动画请求：Tank#%d userid=%d ability=%d", tank, GetClientUserId(tank), ability);
    }
    else
    {
        TR_LogEvent("投石能力后回调未观察到原版动画请求：Tank#%d userid=%d ability=%d", tank, GetClientUserId(tank), ability);
    }
}

public void L4D_OnCThrowActivate_PostHandled(int ability)
{
    if (!TR_FeatureEnabled()) return;
    int tank = TR_TankFromThrowAbility(ability);
    if (TR_IsAiTank(tank)) g_RockMotion[tank].activating = false;
}

// ---------------------------------------------------------------- 投石动作与释放
public Action L4D2_OnSelectTankAttackPre(int client, int &sequence)
{
    if (client <= 0 || client > MaxClients || !TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }
    if (!TR_IsTankClient(client))
    {
        return Plugin_Continue;
    }

    Action result = Plugin_Continue;
    if (TR_AttackControlsActive(client) && (sequence == TR_ACT_HULK_THROW || sequence == TR_ACT_TANK_OVERHEAD_THROW))
        result = TR_SelectRockActivity(client, sequence);
    g_iTankLastActivity[client] = sequence;
    g_fTankLastActivityTime[client] = GetGameTime();

    if (sequence == TR_ACT_HULK_THROW || sequence == TR_ACT_TANK_OVERHEAD_THROW)
    {
        g_iTankRockThrowActivity[client] = sequence;
    }
    if ((sequence == TR_ACT_HULK_THROW || sequence == TR_ACT_TANK_OVERHEAD_THROW)
        && g_fTankLastActivityTime[client] >= g_fTankNextThrowTrace[client])
    {
        g_fTankNextThrowTrace[client] = g_fTankLastActivityTime[client] + 1.0;
        TR_LogEvent("动作选择：Tank#%d 选择投石动作 %d", client, sequence);
    }
    return result;
}

void TR_LogNativeRockReleasePose(int tank, int rock, const float origin[3])
{
    if (!TR_IsTankClient(tank)) return;
    int sequence = HasEntProp(tank, Prop_Send, "m_nSequence") ? GetEntProp(tank, Prop_Send, "m_nSequence") : -1;
    float cycle = HasEntProp(tank, Prop_Send, "m_flCycle") ? GetEntPropFloat(tank, Prop_Send, "m_flCycle") : -1.0;
    float hand[3], angles[3];
    int attachment = LookupEntityAttachment(tank, "debris");
    float handOffset = attachment > 0 && GetEntityAttachment(tank, attachment, hand, angles)
        ? GetVectorDistance(origin, hand) : -1.0;
    TR_LogEvent("原版投石帧：Tank=%d userid=%d rock=%d activity=%d seq=%d cycle=%.3f 离手点与附件距离=%.1f",
        tank, GetClientUserId(tank), rock, g_iTankRockThrowActivity[tank], sequence, cycle, handOffset);
}

public Action L4D_TankRock_OnRelease(int tank, int rock, float vecPos[3], float vecAng[3],
    float vecVel[3], float vecRot[3])
{
    if (!TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }

    TR_BaitRockOnReleasePre(tank, rock, vecPos);

    int who = 0;
    float dist = TR_NearestSurvivorDistance(vecPos, who);
    float speed = SquareRoot(vecVel[0] * vecVel[0] + vecVel[1] * vecVel[1] + vecVel[2] * vecVel[2]);
    TR_LogEvent("投石释放前：Tank=%d rock=%d pos=(%.1f, %.1f, %.1f) 速度=%.0f 原版向量=(%.1f,%.1f,%.1f) 最近幸存者=%d 距离=%.0f",
        tank, rock, vecPos[0], vecPos[1], vecPos[2], speed, vecVel[0], vecVel[1], vecVel[2], who, dist);

    TR_LogNativeRockReleasePose(tank, rock, vecPos);
    if (!TR_IsAiTank(tank)) return Plugin_Continue;
    bool directionChanged = TR_AttackControlsActive(tank) && TR_ApplyRockReleaseDirection(tank, vecVel);
    float scale = g_cvRockForceScale.FloatValue;
    if (scale > 0.0 && FloatAbs(scale - 1.0) > 0.001)
    {
        ScaleVector(vecVel, scale);
        TR_LogEvent("投石力度倍率：%.2f（新速度约 %.0f）", scale, GetVectorLength(vecVel));
        return Plugin_Changed;
    }
    return directionChanged ? Plugin_Changed : Plugin_Continue;
}

public void L4D_TankRock_OnRelease_Post(int tank, int rock, const float vecPos[3],
    const float vecAng[3], const float vecVel[3], const float vecRot[3])
{
    if (!TR_FeatureEnabled())
    {
        return;
    }
    char classname[32], model[PLATFORM_MAX_PATH];
    bool liveRock = rock > MaxClients && IsValidEntity(rock)
        && GetEntityClassname(rock, classname, sizeof(classname)) && StrEqual(classname, "tank_rock");
    if (TR_IsTankClient(tank))
    {
        if (liveRock && GetVectorLength(vecVel) > 0.0) TR_BaitRockReleased(-1, tank, rock, vecPos);
        TR_BaitRockCancelWindup(tank);
        g_fTankPendingActivation[tank] = 0.0;
        TR_Glow_EndNativeThrow(tank);
        if (TR_AttackControlsActive(tank))
        {
            TR_EndRockWindup(tank, GetGameTime(), liveRock ? "真实离手" : "释放未确认", liveRock);
        }
        if (liveRock)
        {
            g_iTankReleaseCount[tank]++;
            g_fTankLastRelease[tank] = GetGameTime();
            g_iTankRockLastRef[tank] = EntIndexToEntRef(rock);
            g_fTankRockReleaseClock[tank] = GetEngineTime();
            if (g_bTankRockWindow[tank] || !g_bTankFirstRockDone[tank])
            {
                TR_Log("严格首石离手：Tank#%d userid=%d rock=%d，解除禁拳", tank, GetClientUserId(tank), rock);
                TR_CloseRockWindow(tank, true, "原生离手并确认石头实体", true);
            }
        }
    }
    TR_BaitRockOnReleasePostCleanup(rock);
    if (!liveRock)
    {
        TR_Log("投石释放后未确认石头实体：Tank=%d rock=%d class=%s", tank, rock, classname);
        return;
    }
    g_iStatReleases++;
    if (HasEntProp(rock, Prop_Data, "m_ModelName")) GetEntPropString(rock, Prop_Data, "m_ModelName", model, sizeof(model));
    float speed = SquareRoot(vecVel[0] * vecVel[0] + vecVel[1] * vecVel[1] + vecVel[2] * vecVel[2]);
    TR_LogEvent("投石释放后：Tank=%d rock=%d 最终速度=%.0f 向量=(%.1f,%.1f,%.1f) entref=%d model=%s",
        tank, rock, speed, vecVel[0], vecVel[1], vecVel[2], EntIndexToEntRef(rock), model);
}

public void L4D_TankRock_OnDetonate(int tank, int rock)
{
    TR_BaitRockDetonate(tank, rock);
    TC_CombatOnRockDetonate(rock);
    if (!TR_FeatureEnabled())
    {
        return;
    }
    if (tank > 0 && tank <= MaxClients && rock > MaxClients && IsValidEntity(rock)
        && EntIndexToEntRef(rock) == g_iTankRockLastRef[tank])
    {
        float elapsed = GetEngineTime() - g_fTankRockReleaseClock[tank];
        if (elapsed >= 0.0 && elapsed <= 0.10)
            TR_Log("投石离手后立即碰撞：Tank=%d rock=%d entref=%d 耗时=%.3f 秒",
                tank, rock, g_iTankRockLastRef[tank], elapsed);
        g_iTankRockLastRef[tank] = INVALID_ENT_REFERENCE;
    }
    TR_LogEvent("投石爆炸/落地：Tank=%d rock=%d", tank, rock);
}

// ---------------------------------------------------------------- 拳击事件
public void L4D_TankClaw_DoSwing_Pre(int tank, int claw)
{
    if (!TR_FeatureEnabled() || tank <= 0 || tank > MaxClients)
    {
        return;
    }
    if (TR_BaitRockIsPunchLocked(tank))
    {
        TR_BaitRockNotePunchBlocked(tank, "DoSwing_Pre");
        TR_Bait_CancelPendingOnPunchLock(tank);
        return;
    }
    g_iStatSwings++;
    if (TR_IsTankClient(tank))
    {
        g_iTankSwingCount[tank]++;
        g_fTankLastSwing[tank] = GetGameTime();
        TR_Bait_OnNativeSwingPre(tank, false);
    }
    TR_LogEvent("拳击挥击开始：Tank#%d claw=%d 动作=%d", tank, claw, g_iTankLastActivity[tank]);
}

public void L4D_TankClaw_DoSwing_Post(int tank, int claw)
{
    if (!TR_FeatureEnabled())
    {
        return;
    }
    TR_Bait_OnNativeSwingPost(tank, false);
    TR_LogEvent("拳击挥击结束：Tank#%d claw=%d", tank, claw);
}

public void L4D_TankClaw_GroundPound_Pre(int tank, int claw)
{
    if (!TR_FeatureEnabled() || tank <= 0 || tank > MaxClients)
    {
        return;
    }
    if (TR_BaitRockIsPunchLocked(tank))
    {
        TR_BaitRockNotePunchBlocked(tank, "GroundPound_Pre");
        TR_Bait_CancelPendingOnPunchLock(tank);
        return;
    }
    g_iStatSwings++;
    if (TR_IsTankClient(tank))
    {
        g_iTankSwingCount[tank]++;
        g_fTankLastSwing[tank] = GetGameTime();
        TR_Bait_OnNativeSwingPre(tank, true);
    }
    TR_LogEvent("砸地拳开始：Tank#%d claw=%d 动作=%d", tank, claw, g_iTankLastActivity[tank]);
}

public Action L4D_TankClaw_OnPlayerHit_Pre(int tank, int claw, int player)
{
    if (!TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }
    if (TR_IsSurvivor(player) && TR_BaitRockIsPunchLocked(tank))
    {
        TR_BaitRockNotePunchBlocked(tank, "OnPlayerHit_Pre");
        TR_Bait_CancelPendingOnPunchLock(tank);
        return Plugin_Handled;
    }
    if (TR_IsSurvivor(player) && TR_FirstRockClawGuard(tank, GetGameTime(), true))
    {
        TR_LogBlockedFirstRockClaw(tank, "拳击击退");
        return Plugin_Handled;
    }
    if (TR_IsSurvivor(player) && TR_ClawPolicyBlocks(tank, GetGameTime(), player)) return Plugin_Handled;
    g_iStatHits++;
    if (tank > 0 && tank <= MaxClients)
    {
        g_iTankHitCount[tank]++;
    }
    TR_LogEvent("拳击命中：Tank#%d → 玩家#%d", tank, player);

    if (g_cvClawBlock.BoolValue)
    {
        TR_LogEvent("拳击命中判定被阻挡（仅阻挡击退，不修改伤害）Tank#%d 玩家#%d", tank, player);
        return Plugin_Handled;
    }
    return Plugin_Continue;
}

public void L4D_TankClaw_OnPlayerHit_Post(int tank, int claw, int player)
{
    if (!TR_FeatureEnabled())
    {
        return;
    }
    TR_Bait_OnNativePlayerHit(tank, player);
    TR_LogEvent("拳击命中后：Tank#%d 玩家#%d", tank, player);
}

// ---------------------------------------------------------------- 统计
void TR_ResetRockStats()
{
    g_iStatThrowActivate = 0;
    g_iStatThrowGateBlocked = 0;
    g_iStatDelayedBlocked = 0;
    g_iStatThrowStaggerCancel = 0;
    g_iStatQuickFirstRock = 0;
    g_iStatReleases = 0;
    g_iStatSwings = 0;
    g_iStatHits = 0;
    g_iStatOverrides = 0;
    g_iStatFirstRockSuccess = 0;
    g_iStatFirstRockTimeout = 0;
    g_iStatChooseVictim = 0;
}
