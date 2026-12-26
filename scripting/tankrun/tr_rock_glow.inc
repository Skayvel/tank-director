// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run v2.3.2 真实本体可透视仇恨描边层（Real-Entity Rock Target Glow）
//   - 开关：tankrun_rock_target_glow（默认 0，仅 Tank Run 合作）
//   - 完全弃用动作脱节的 prop_dynamic 外套代理（全程创建代理实体数恒为 0），
//     直接在真实 Tank 本体实体（原版 AI Tank CTerrorPlayer 与容量补位 Tank CDynamicProp）上驱动原版 DT_GlowProperty
//     （m_iGlowType=3 / m_glowColorOverride / m_nGlowRange=0 / m_nGlowRangeMin=0 / m_bFlashing），
//     100% 共享主场景同帧骨骼、多层动画 AnimOverlay、pose parameters 与 IK，实现零延迟像素级贴合与全图穿墙常亮。
//   - 配色与转锁警示（单人/多人清晰统一，绝不触碰任何生还者实体的默认友方透视轮廓）：
//       * 初始投石锁定态：高饱和警示鲜红 RGB(255, 36, 36)，可透视稳态常亮（m_bFlashing = 0）；
//       * 同次投石中途转锁态（物理接触抢仇恨 / 目标切换）：亮琥珀橙金 RGB(255, 185, 20) + 高频脉动闪烁（m_bFlashing = 1）。
//   - 零延迟状态机与单次快照精确恢复：
//       * 原版路径：ThrowRockHelper Pre 同 tick 观测交接消除起手 4~5 ticks 空白；可选 TankAttack::OnContact Post
//         当微秒捕获物理接触转锁；离手、打断、硬直、脱离投石序列、死亡、接管、换队、开关关闭、回合结束或卸载时
//         仍持有末次写入时恢复该实体的原始快照，检测到外部接管则让权。
//       * 补位路径：TC_ATTACK_ROCK 当 tick 激活全图可透视描边，OnGameFrame 每 tick 实时复核生命/致死状态与目标有效性，
//         离手、取消、死亡或移除时当帧恢复。
//   - 全图可透视常亮轮廓（无 LOS 视线遮挡熄灭、无远近距离裁剪）：
//       * 固定驱动 m_iGlowType = 3、m_nGlowRange = 0（无最大距离衰减裁剪）、m_nGlowRangeMin = 0（零近距盲区），
//         隔墙、隔门、隔车及远近距离全程稳定穿墙常亮。

#if defined _tankrun_rock_glow_included
 #endinput
#endif
#define _tankrun_rock_glow_included

#define TR_GLOW_MAX_REPLICAS                TR_REPLICA_SLOTS

// 打包 RGB (L4D2 m_glowColorOverride = R + G*256 + B*65536)
#define TR_GLOW_RGB(%1,%2,%3)               ((%1) | ((%2) << 8) | ((%3) << 16))
#define TR_GLOW_COLOR_LOCK                  TR_GLOW_RGB(255, 36, 36)     // 初始投石锁定：稳态警示鲜红
#define TR_GLOW_COLOR_SWITCH                TR_GLOW_RGB(255, 185, 20)    // 中途目标转锁：闪烁亮琥珀金

#define TR_GLOW_NATIVE_TARGET_EXPECTED_OFF  0x34
#define TR_GLOW_NATIVE_READ_REL_EXPECTED    0xD8
#define TR_GLOW_CONTACT_WRITE_REL_EXPECTED  0xC5
#define TR_GLOW_NATIVE_OBS_TTL              0.60
#define TR_GLOW_RECENT_HELPER_TTL           0.12
#define TR_GLOW_TYPE_CONSTANT               3
#define TR_GLOW_RANGE_UNLIMITED             0
#define TR_GLOW_RANGE_MIN_NONE              0

enum struct TR_GlowSnapshot
{
    bool captured;
    bool yielded;
    int  entRef;
    int  origType;
    int  origColor;
    int  origRange;
    int  origRangeMin;
    int  origFlashing;
    int  lastType;
    int  lastColor;
    int  lastRange;
    int  lastRangeMin;
    int  lastFlashing;
}

enum struct TR_GlowTankState
{
    int  subjectRef;        // 绑定的真实 Tank 本体 EntRef
    int  targetUid;         // 当前确认锁定的生还者 userid（0=未锁定）
    int  initialTargetUid;  // 本次投石代次首次锁定的生还者 userid（用于识别中途转锁）
    int  throwGen;          // 绑定的投石代次（0=无有效锁定）
    bool switchedTarget;    // 本次投石期间是否发生过中途目标转锁
    bool sawThrowSeq;       // 原版 Tank 是否已进入投石序列 48..51（用于帧级检测脱离序列打断）
}

TR_GlowTankState g_GlowNativeTank[MAXPLAYERS + 1];
TR_GlowTankState g_GlowReplicaTank[TR_GLOW_MAX_REPLICAS];
TR_GlowSnapshot  g_GlowSnapNative[MAXPLAYERS + 1];
TR_GlowSnapshot  g_GlowSnapReplica[TR_GLOW_MAX_REPLICAS];

int g_iGlowNextThrowGen;

// 诊断兼容计数器：完全弃用跟模代理后，在用/峰值代理数恒为 0
int g_iGlowLiveProxies = 0;
int g_iGlowPeakProxies = 0;
int g_iGlowOverflowCount = 0;

// 原版 AI Tank 真实投石目标只读观测状态（TankAttack::ThrowRockHelper +0x34 & 可选 TankAttack::OnContact +0x34）
DynamicDetour g_hGlowThrowHelperDetour;
DynamicDetour g_hGlowAttackContactDetour;
bool g_bGlowNativeTargetReady;
bool g_bGlowContactHookReady;
bool g_bGlowPendingOsRetry;
int  g_iGlowNativeTargetOffset = -1;
char g_sGlowNativeStatus[160] = "未初始化";

// 当前活跃投石代次与对应 Tank userid
int   g_iGlowActiveThrowGen[MAXPLAYERS + 1];
int   g_iGlowActiveThrowTankUid[MAXPLAYERS + 1];

// 仅属于当前投石代次的已验证观测
int   g_iGlowObservedThrowGen[MAXPLAYERS + 1];
int   g_iGlowObservedTankUid[MAXPLAYERS + 1];
int   g_iGlowObservedRawHandle[MAXPLAYERS + 1];
int   g_iGlowObservedTargetUid[MAXPLAYERS + 1];
float g_fGlowObservedTime[MAXPLAYERS + 1];

// 同帧/紧邻帧 NextBot 决策窗口缓存（消除阶段 2 ThrowRockHelper 早于阶段 5 CThrow 激活造成的 4~5 ticks 起手空白）
int   g_iGlowRecentTankUid[MAXPLAYERS + 1];
int   g_iGlowRecentRawHandle[MAXPLAYERS + 1];
int   g_iGlowRecentTargetUid[MAXPLAYERS + 1];
float g_fGlowRecentTime[MAXPLAYERS + 1];

// 同步调用栈交接槽（仅在 ThrowRockHelper Pre..Post 执行期间有效，供 tr_bait_rock.inc 等同步读取）
int   g_iGlowInHelperTank;
int   g_iGlowInHelperTankUid;
int   g_iGlowInHelperRaw = -1;
int   g_iGlowInHelperTargetUid;

int   g_iStatGlowNativeReads;
int   g_iStatGlowNativeLockHits;
int   g_iStatGlowSwitchHits;

int TR_Glow_AllocThrowGen()
{
    return ++g_iGlowNextThrowGen;
}

// 原版真实投石目标路径是否已通过严格平台+构建+入口字节校验并启用
stock bool TR_Glow_IsNativeTargetPathEnabled()
{
    return g_bGlowNativeTargetReady;
}

bool TR_RockGlowEnabled()
{
    return TR_IsTankRunCoop() && !g_bRoundEnded && !g_bMapEnding && g_cvRockEnabled.BoolValue
        && g_cvRockTargetGlow != null && g_cvRockTargetGlow.BoolValue;
}

bool TR_Glow_VerifyCodeBytes(Address baseAddr, int relOffset, const int[] expected, int count, int &mismatchOff, int &expectedByte, int &actualByte)
{
    for (int i = 0; i < count; i++)
    {
        int actual = LoadFromAddress(baseAddr + view_as<Address>(relOffset + i), NumberType_Int8) & 0xFF;
        if (actual != expected[i])
        {
            mismatchOff = relOffset + i;
            expectedByte = expected[i];
            actualByte = actual;
            return false;
        }
    }
    return true;
}

// 精确解析 Source 引擎 32 位 CBaseHandle（任意在场玩家）：
//   bits  0..11 (0xFFF)  = entIndex
//   bits 12..31 (>>> 12) = serialNumber
// 并通过 SourceMod EntRefToEntIndex((1<<31)|(serial<<12)|entIndex) 核对引擎实况序列号表，
// 确保 0xFFFFFFFF、失效或已复用槽位绝不误判。
int TR_Glow_DecodePlayerHandle(int rawHandle, int &outEntIdx, int &outSerial)
{
    outEntIdx = -1;
    outSerial = 0;
    if (rawHandle == -1 || rawHandle == 0)
    {
        return 0;
    }

    int entIdx = rawHandle & 0xFFF;
    int serial = (rawHandle >>> 12) & 0xFFFFF;
    outEntIdx = entIdx;
    outSerial = serial;

    if (entIdx < 1 || entIdx > MaxClients)
    {
        return 0;
    }
    // SourceMod EntRef 使用 bit31=1、bits12..30 为 19 位 serial；超出范围保守拒绝，绝不猜测
    if (serial <= 0 || serial > 0x7FFFF)
    {
        return 0;
    }

    int smEntRef = (1 << 31) | (serial << 12) | entIdx;
    int resolved = EntRefToEntIndex(smEntRef);
    if (resolved != entIdx)
    {
        return 0;
    }
    if (!IsClientInGame(entIdx))
    {
        return 0;
    }
    return entIdx;
}

int TR_Glow_DecodeSurvivorHandle(int rawHandle, int &outEntIdx, int &outSerial)
{
    int entIdx = TR_Glow_DecodePlayerHandle(rawHandle, outEntIdx, outSerial);
    if (entIdx <= 0 || GetClientTeam(entIdx) != 2 || !IsPlayerAlive(entIdx))
    {
        return 0;
    }
    return entIdx;
}

// ---------------------------------------------------------------- 真实 Tank 本体发光属性快照与安全读写
// 硬性安全门：仅允许读写存活 AI Tank（team==3, zombieClass==8）或有效补位 Tank 实体，100% 绝不触碰任何生还者（team==2）
bool TR_Glow_CanDriveSubject(int entity, bool isReplica)
{
    if (!TR_IsMapRunning() || entity <= 0 || !IsValidEntity(entity))
    {
        return false;
    }
    if (!isReplica)
    {
        if (entity < 1 || entity > MaxClients || !TR_IsAiTank(entity))
        {
            return false;
        }
        if (GetClientTeam(entity) != 3)
        {
            return false;
        }
    }
    else
    {
        if (entity <= MaxClients)
        {
            return false;
        }
        if (HasEntProp(entity, Prop_Data, "m_takedamage") && GetEntProp(entity, Prop_Data, "m_takedamage", 1) == 0)
        {
            return false;
        }
        if (HasEntProp(entity, Prop_Data, "m_iHealth") && GetEntProp(entity, Prop_Data, "m_iHealth") <= 0)
        {
            return false;
        }
    }
    return HasEntProp(entity, Prop_Send, "m_iGlowType")
        && HasEntProp(entity, Prop_Send, "m_glowColorOverride")
        && HasEntProp(entity, Prop_Send, "m_nGlowRange")
        && HasEntProp(entity, Prop_Send, "m_nGlowRangeMin");
}

// 恢复快照时的实体校验：允许对刚死亡但仍处于 team==3 的 Tank 尸体归零恢复，但若槽位已变为生还者（team==2）则严禁触碰
bool TR_Glow_CanRestoreSubject(int entity, bool isReplica)
{
    if (entity <= 0 || !IsValidEntity(entity))
    {
        return false;
    }
    if (!isReplica)
    {
        if (entity < 1 || entity > MaxClients || !IsClientInGame(entity))
        {
            return false;
        }
        if (GetClientTeam(entity) != 3)
        {
            return false;
        }
    }
    else if (entity <= MaxClients)
    {
        return false;
    }
    return HasEntProp(entity, Prop_Send, "m_iGlowType")
        && HasEntProp(entity, Prop_Send, "m_glowColorOverride")
        && HasEntProp(entity, Prop_Send, "m_nGlowRange")
        && HasEntProp(entity, Prop_Send, "m_nGlowRangeMin");
}

void TR_Glow_EnsureSnapshot(TR_GlowSnapshot snap, int entity)
{
    int ref = EntIndexToEntRef(entity);
    if (snap.captured && snap.entRef == ref)
    {
        return;
    }
    snap.origType = GetEntProp(entity, Prop_Send, "m_iGlowType");
    snap.origColor = GetEntProp(entity, Prop_Send, "m_glowColorOverride");
    snap.origRange = GetEntProp(entity, Prop_Send, "m_nGlowRange");
    snap.origRangeMin = HasEntProp(entity, Prop_Send, "m_nGlowRangeMin") ? GetEntProp(entity, Prop_Send, "m_nGlowRangeMin") : 0;
    snap.origFlashing = HasEntProp(entity, Prop_Send, "m_bFlashing") ? GetEntProp(entity, Prop_Send, "m_bFlashing") : 0;

    snap.lastType = snap.origType;
    snap.lastColor = snap.origColor;
    snap.lastRange = snap.origRange;
    snap.lastRangeMin = snap.origRangeMin;
    snap.lastFlashing = snap.origFlashing;
    snap.yielded = false;
    snap.entRef = ref;
    snap.captured = true;
}

bool TR_Glow_MatchesLast(TR_GlowSnapshot snap, int entity)
{
    return GetEntProp(entity, Prop_Send, "m_iGlowType") == snap.lastType
        && GetEntProp(entity, Prop_Send, "m_glowColorOverride") == snap.lastColor
        && GetEntProp(entity, Prop_Send, "m_nGlowRange") == snap.lastRange
        && (!HasEntProp(entity, Prop_Send, "m_nGlowRangeMin") || GetEntProp(entity, Prop_Send, "m_nGlowRangeMin") == snap.lastRangeMin)
        && (!HasEntProp(entity, Prop_Send, "m_bFlashing") || GetEntProp(entity, Prop_Send, "m_bFlashing") == snap.lastFlashing);
}

// Restore each property at most once. A change to one field must neither
// authorize overwriting that field nor strand the rest of our tint.
void TR_Glow_RestoreField(int entity, const char[] prop, int last, int original)
{
    if (last != original && HasEntProp(entity, Prop_Send, prop) && GetEntProp(entity, Prop_Send, prop) == last)
        SetEntProp(entity, Prop_Send, prop, original);
}

void TR_Glow_Yield(TR_GlowSnapshot snap, int entity)
{
    if (snap.yielded) return;
    snap.yielded = true;
    TR_Glow_RestoreField(entity, "m_iGlowType", snap.lastType, snap.origType);
    TR_Glow_RestoreField(entity, "m_glowColorOverride", snap.lastColor, snap.origColor);
    TR_Glow_RestoreField(entity, "m_nGlowRange", snap.lastRange, snap.origRange);
    TR_Glow_RestoreField(entity, "m_nGlowRangeMin", snap.lastRangeMin, snap.origRangeMin);
    if (HasEntProp(entity, Prop_Send, "m_bFlashing"))
        TR_Glow_RestoreField(entity, "m_bFlashing", snap.lastFlashing, snap.origFlashing);
}

void TR_Glow_ApplyProps(TR_GlowSnapshot snap, int entity, int glowType, int color, int range, int rangeMin, int flashing)
{
    TR_Glow_EnsureSnapshot(snap, entity);
    if (snap.yielded) return;
    if (!TR_Glow_MatchesLast(snap, entity))
    {
        TR_Glow_Yield(snap, entity);
        return;
    }
    if (snap.lastType != glowType)
    {
        SetEntProp(entity, Prop_Send, "m_iGlowType", glowType);
        snap.lastType = glowType;
    }
    if (snap.lastColor != color)
    {
        SetEntProp(entity, Prop_Send, "m_glowColorOverride", color);
        snap.lastColor = color;
    }
    if (snap.lastRange != range)
    {
        SetEntProp(entity, Prop_Send, "m_nGlowRange", range);
        snap.lastRange = range;
    }
    if (snap.lastRangeMin != rangeMin && HasEntProp(entity, Prop_Send, "m_nGlowRangeMin"))
    {
        SetEntProp(entity, Prop_Send, "m_nGlowRangeMin", rangeMin);
        snap.lastRangeMin = rangeMin;
    }
    if (HasEntProp(entity, Prop_Send, "m_bFlashing")
        && snap.lastFlashing != flashing)
    {
        SetEntProp(entity, Prop_Send, "m_bFlashing", flashing);
        snap.lastFlashing = flashing;
    }
}

void TR_Glow_RestoreSnapshot(TR_GlowSnapshot snap, bool isReplica)
{
    if (snap.captured && snap.entRef != 0 && snap.entRef != INVALID_ENT_REFERENCE)
    {
        int ent = EntRefToEntIndex(snap.entRef);
        if (ent != INVALID_ENT_REFERENCE && TR_Glow_CanRestoreSubject(ent, isReplica))
            TR_Glow_Yield(snap, ent);
    }
    TR_GlowSnapshot empty;
    snap = empty;
}

// ---------------------------------------------------------------- 原版 ThrowRockHelper + OnContact 只读观测
void TR_Glow_ClearNativeObservation(int tank, bool clearRecent = true)
{
    if (tank < 1 || tank > MaxClients)
    {
        return;
    }
    g_iGlowObservedThrowGen[tank] = 0;
    g_iGlowObservedTankUid[tank] = 0;
    g_iGlowObservedRawHandle[tank] = -1;
    g_iGlowObservedTargetUid[tank] = 0;
    g_fGlowObservedTime[tank] = 0.0;
    if (clearRecent)
    {
        g_iGlowRecentTankUid[tank] = 0;
        g_iGlowRecentRawHandle[tank] = -1;
        g_iGlowRecentTargetUid[tank] = 0;
        g_fGlowRecentTime[tank] = 0.0;
    }
    if (g_iGlowInHelperTank == tank)
    {
        g_iGlowInHelperTank = 0;
        g_iGlowInHelperTankUid = 0;
        g_iGlowInHelperRaw = -1;
        g_iGlowInHelperTargetUid = 0;
    }
}

void TR_Glow_InstallNativeTargetDetour()
{
    g_bGlowNativeTargetReady = false;
    g_bGlowContactHookReady = false;
    g_bGlowPendingOsRetry = false;
    g_iGlowNativeTargetOffset = -1;

    // 1) 严格限定 Windows 平台（结合已有 L4D_GetServerOS 守卫；0=Windows, 1=Linux）
    if (GetFeatureStatus(FeatureType_Native, "L4D_GetServerOS") != FeatureStatus_Available)
    {
        g_bGlowPendingOsRetry = true;
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（L4D_GetServerOS 不可用，无法验证 Windows 平台）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }
    int serverOs = L4D_GetServerOS();
    if (serverOs != 0)
    {
        Format(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（非 Windows 平台 os=%d）", serverOs);
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    // 2) 校验 DHooks 扩展可用
    if (GetFeatureStatus(FeatureType_Native, "DynamicDetour.DynamicDetour") != FeatureStatus_Available)
    {
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（DHooks DynamicDetour 不可用）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    // 3) 加载独立 gamedata/tankrun_rocktarget.txt
    char gdPath[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, gdPath, sizeof(gdPath), "gamedata/tankrun_rocktarget.txt");
    if (!FileExists(gdPath))
    {
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（缺少 gamedata/tankrun_rocktarget.txt）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    GameData gd = LoadGameConfigFile("tankrun_rocktarget");
    if (gd == null)
    {
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（gamedata/tankrun_rocktarget.txt 加载或解析失败）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    Address fnAddr = gd.GetMemSig("TankRun::TankAttack::ThrowRockHelper");
    Address fnContactAddr = gd.GetMemSig("TankRun::TankAttack::OnContact");
    int targetOff = gd.GetOffset("TankAttack::m_hTarget");
    int readRel = gd.GetOffset("TankAttack::ThrowRockHelper_ReadTargetRel");
    delete gd;

    if (fnAddr == Address_Null)
    {
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（ThrowRockHelper 签名未匹配当前 server.dll）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }
    if (targetOff != TR_GLOW_NATIVE_TARGET_EXPECTED_OFF || readRel != TR_GLOW_NATIVE_READ_REL_EXPECTED)
    {
        Format(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus),
            "关闭（gamedata 偏移校验失败 targetOff=%d readRel=%d）", targetOff, readRel);
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    // 4) 安装 ThrowRockHelper detour 前执行只读入口与关键特征指令字节校验
    static const int sigEntry[]      = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x3C };
    static const int sigPrologue[]   = { 0x83, 0x78, 0x30, 0x00, 0x57, 0x8B, 0xF9, 0x89, 0x7D, 0xFC };
    static const int sigAbility[]    = { 0x8B, 0x5D, 0x08, 0x8B, 0x83, 0xD0, 0x30, 0x00, 0x00, 0x83, 0xF8, 0xFF };
    static const int sigIsActive[]   = { 0x8B, 0x06, 0x8B, 0x90, 0x50, 0x03, 0x00, 0x00, 0x8B, 0xCE, 0xFF, 0xD2 };
    int sigReadTarget[8]             = { 0x8B, 0xF7, 0x83, 0xC6, 0x34, 0x8B, 0xCE, 0xE8 };
    sigReadTarget[4] = targetOff & 0xFF;

    int badOff = 0, expB = 0, actB = 0;
    bool bytesOk = TR_Glow_VerifyCodeBytes(fnAddr, 0x00, sigEntry, sizeof(sigEntry), badOff, expB, actB)
        && TR_Glow_VerifyCodeBytes(fnAddr, 0x0B, sigPrologue, sizeof(sigPrologue), badOff, expB, actB)
        && TR_Glow_VerifyCodeBytes(fnAddr, 0x60, sigAbility, sizeof(sigAbility), badOff, expB, actB)
        && TR_Glow_VerifyCodeBytes(fnAddr, 0xC4, sigIsActive, sizeof(sigIsActive), badOff, expB, actB)
        && TR_Glow_VerifyCodeBytes(fnAddr, readRel, sigReadTarget, sizeof(sigReadTarget), badOff, expB, actB);

    if (!bytesOk)
    {
        Format(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus),
            "关闭（入口/指令字节校验不符 +0x%02X 期望=0x%02X 实际=0x%02X）", badOff, expB, actB);
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    // 5) 安装只读 DHooks Pre+Post detour：__thiscall void TankAttack::ThrowRockHelper(TankAttack* this, Tank* tank)
    g_hGlowThrowHelperDetour = new DynamicDetour(fnAddr, CallConv_THISCALL, ReturnType_Void, ThisPointer_Address);
    if (g_hGlowThrowHelperDetour == null)
    {
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（DynamicDetour 创建失败）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }
    g_hGlowThrowHelperDetour.AddParam(HookParamType_CBaseEntity);
    if (!g_hGlowThrowHelperDetour.Enable(Hook_Pre, TR_Glow_DetourThrowRockHelperPre)
        || !g_hGlowThrowHelperDetour.Enable(Hook_Post, TR_Glow_DetourThrowRockHelperPost))
    {
        g_hGlowThrowHelperDetour.Disable(Hook_Pre, TR_Glow_DetourThrowRockHelperPre);
        g_hGlowThrowHelperDetour.Disable(Hook_Post, TR_Glow_DetourThrowRockHelperPost);
        delete g_hGlowThrowHelperDetour;
        g_hGlowThrowHelperDetour = null;
        strcopy(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus), "关闭（DynamicDetour 启用失败）");
        TR_Log("仇恨提示原版路径降级关闭：%s", g_sGlowNativeStatus);
        return;
    }

    // 6) 可选安装 TankAttack::OnContact Post detour：当微秒捕获物理接触抢仇恨写 [TankAttack + 0x34]
    if (fnContactAddr != Address_Null)
    {
        static const int sigContactEntry[] = { 0x55, 0x8B, 0xEC, 0x53, 0x57, 0x8B, 0x7D, 0x10, 0x8B, 0xD9 };
        int sigContactWrite[3]             = { 0x89, 0x4B, 0x34 };
        sigContactWrite[2] = targetOff & 0xFF;
        int cBad = 0, cExp = 0, cAct = 0;
        if (TR_Glow_VerifyCodeBytes(fnContactAddr, 0x00, sigContactEntry, sizeof(sigContactEntry), cBad, cExp, cAct)
            && TR_Glow_VerifyCodeBytes(fnContactAddr, TR_GLOW_CONTACT_WRITE_REL_EXPECTED, sigContactWrite, sizeof(sigContactWrite), cBad, cExp, cAct))
        {
            g_hGlowAttackContactDetour = new DynamicDetour(fnContactAddr, CallConv_THISCALL, ReturnType_Int, ThisPointer_Address);
            if (g_hGlowAttackContactDetour != null)
            {
                g_hGlowAttackContactDetour.AddParam(HookParamType_Int);
                g_hGlowAttackContactDetour.AddParam(HookParamType_CBaseEntity);
                g_hGlowAttackContactDetour.AddParam(HookParamType_CBaseEntity);
                g_hGlowAttackContactDetour.AddParam(HookParamType_Int);
                if (g_hGlowAttackContactDetour.Enable(Hook_Post, TR_Glow_DetourAttackContactPost))
                {
                    g_bGlowContactHookReady = true;
                }
                else
                {
                    delete g_hGlowAttackContactDetour;
                    g_hGlowAttackContactDetour = null;
                }
            }
        }
    }

    g_iGlowNativeTargetOffset = targetOff;
    g_bGlowNativeTargetReady = true;
    Format(g_sGlowNativeStatus, sizeof(g_sGlowNativeStatus),
        "已启用（ThrowRockHelper%s，m_hTarget=+0x%02X 字节校验通过）",
        g_bGlowContactHookReady ? "+OnContact" : "", targetOff);
    TR_Log("仇恨提示原版路径：%s", g_sGlowNativeStatus);
}

void TR_Glow_UninstallNativeTargetDetour()
{
    g_bGlowNativeTargetReady = false;
    g_bGlowContactHookReady = false;
    g_iGlowNativeTargetOffset = -1;
    g_iGlowInHelperTank = 0;
    g_iGlowInHelperTankUid = 0;
    g_iGlowInHelperRaw = -1;
    g_iGlowInHelperTargetUid = 0;
    if (g_hGlowAttackContactDetour != null)
    {
        g_hGlowAttackContactDetour.Disable(Hook_Post, TR_Glow_DetourAttackContactPost);
        delete g_hGlowAttackContactDetour;
        g_hGlowAttackContactDetour = null;
    }
    if (g_hGlowThrowHelperDetour != null)
    {
        g_hGlowThrowHelperDetour.Disable(Hook_Pre, TR_Glow_DetourThrowRockHelperPre);
        g_hGlowThrowHelperDetour.Disable(Hook_Post, TR_Glow_DetourThrowRockHelperPost);
        delete g_hGlowThrowHelperDetour;
        g_hGlowThrowHelperDetour = null;
    }
}

void TR_Glow_RecordTargetObservation(int tank, int rawHandle, const char[] sourceTag)
{
    int entIdx = -1, serial = 0;
    int surv = TR_Glow_DecodeSurvivorHandle(rawHandle, entIdx, serial);
    int uid = (surv > 0) ? GetClientUserId(surv) : 0;
    int tankUid = GetClientUserId(tank);
    float now = GetGameTime();
    TR_PairObserve(tank, surv, now);
    if (!TR_RockGlowEnabled() && !TR_BaitRockEnabled()) return;
    g_iStatGlowNativeReads++;

    // 骗饼观测与仇恨描边开关完全解耦：只要只读路径就绪即实时投喂当前观测（含失效清零）
    TR_BaitRockObserve(tank, surv);

    // 写入同帧/短窗决策缓存（即使 CThrow 在本 tick 阶段 5 才激活，也能在 BeginNativeThrow 当 tick 零延迟命中）
    g_iGlowRecentTankUid[tank] = tankUid;
    g_iGlowRecentRawHandle[tank] = rawHandle;
    g_iGlowRecentTargetUid[tank] = uid;
    g_fGlowRecentTime[tank] = now;

    if (g_iGlowActiveThrowGen[tank] > 0 && g_iGlowActiveThrowTankUid[tank] == tankUid
        && TR_Glow_IsNativeRockLockActive(tank))
    {
        int prevUid = g_iGlowObservedTargetUid[tank];
        int prevRaw = g_iGlowObservedRawHandle[tank];
        g_iGlowObservedThrowGen[tank] = g_iGlowActiveThrowGen[tank];
        g_iGlowObservedTankUid[tank] = tankUid;
        g_iGlowObservedRawHandle[tank] = rawHandle;
        g_iGlowObservedTargetUid[tank] = uid;
        g_fGlowObservedTime[tank] = now;

        if (TR_RockGlowEnabled())
        {
            if (prevUid != uid || g_GlowNativeTank[tank].targetUid != uid)
            {
                g_iStatGlowNativeLockHits++;
                TR_TraceEvent("仇恨描边原版观测（%s）：Tank#%d gen=%d raw=0x%08X (idx=%d ser=%d) -> surv=#%d uid=%d (prevRaw=0x%08X prevUid=%d)",
                    sourceTag, tank, g_iGlowActiveThrowGen[tank], rawHandle, entIdx, serial, surv, uid, prevRaw, prevUid);
            }
            TR_Glow_UpdateNativeTank(tank);
        }
    }
    else if (g_GlowNativeTank[tank].targetUid != 0 || g_iGlowActiveThrowGen[tank] != 0)
    {
        TR_Glow_EndNativeThrow(tank);
    }
}

public MRESReturn TR_Glow_DetourThrowRockHelperPre(Address pTankAttack, DHookParam hParams)
{
    if (!g_bGlowNativeTargetReady || pTankAttack == Address_Null || g_iGlowNativeTargetOffset != TR_GLOW_NATIVE_TARGET_EXPECTED_OFF)
    {
        return MRES_Ignored;
    }
    if (!TR_FeatureEnabled() || g_bRoundEnded)
    {
        return MRES_Ignored;
    }
    if (!TR_RockGlowEnabled() && !TR_BaitRockEnabled() && !TR_PairEnabled())
    {
        return MRES_Ignored;
    }

    int tank = hParams.Get(1);
    if (tank < 1 || tank > MaxClients || !TR_IsAiTank(tank))
    {
        return MRES_Ignored;
    }

    int rawHandle = LoadFromAddress(pTankAttack + view_as<Address>(g_iGlowNativeTargetOffset), NumberType_Int32);
    int entIdx = -1, serial = 0;
    int surv = TR_Glow_DecodeSurvivorHandle(rawHandle, entIdx, serial);
    int uid = (surv > 0) ? GetClientUserId(surv) : 0;
    int tankUid = GetClientUserId(tank);

    if (!TR_RockGlowEnabled() && !TR_BaitRockEnabled())
    {
        TR_PairObserve(tank, surv, GetGameTime());
        return MRES_Ignored;
    }
    // 记录同步调用栈上下文（供 Pre..Post 内调用方读取）
    g_iGlowInHelperTank = tank;
    g_iGlowInHelperTankUid = tankUid;
    g_iGlowInHelperRaw = rawHandle;
    g_iGlowInHelperTargetUid = uid;

    TR_Glow_RecordTargetObservation(tank, rawHandle, "ThrowRockHelper");
    return MRES_Ignored;
}

public MRESReturn TR_Glow_DetourThrowRockHelperPost(Address pTankAttack, DHookParam hParams)
{
    #pragma unused pTankAttack, hParams
    g_iGlowInHelperTank = 0;
    g_iGlowInHelperTankUid = 0;
    g_iGlowInHelperRaw = -1;
    g_iGlowInHelperTargetUid = 0;
    return MRES_Ignored;
}

public MRESReturn TR_Glow_DetourAttackContactPost(Address pTankAttack, DHookReturn hReturn, DHookParam hParams)
{
    #pragma unused hReturn
    if (!g_bGlowNativeTargetReady || pTankAttack == Address_Null || g_iGlowNativeTargetOffset != TR_GLOW_NATIVE_TARGET_EXPECTED_OFF)
    {
        return MRES_Ignored;
    }
    if (!TR_FeatureEnabled() || g_bRoundEnded)
    {
        return MRES_Ignored;
    }
    if (!TR_RockGlowEnabled() && !TR_BaitRockEnabled() && !TR_PairEnabled())
    {
        return MRES_Ignored;
    }
    if (hParams.IsNull(2) || hParams.IsNull(3))
    {
        return MRES_Ignored;
    }

    int tank = hParams.Get(2);
    int other = hParams.Get(3);
    if (tank < 1 || tank > MaxClients || !TR_IsAiTank(tank))
    {
        return MRES_Ignored;
    }
    // 仅在接触对象为在场生还者时读取接触后 [TankAttack + 0x34]，当帧捕获物理碰撞转锁
    if (other < 1 || other > MaxClients || !TR_IsSurvivor(other))
    {
        return MRES_Ignored;
    }

    int rawHandle = LoadFromAddress(pTankAttack + view_as<Address>(g_iGlowNativeTargetOffset), NumberType_Int32);
    TR_Glow_RecordTargetObservation(tank, rawHandle, "OnContact");
    return MRES_Ignored;
}

bool TR_Glow_IsNativeRockLockActive(int tank)
{
    if (tank < 1 || tank > MaxClients || !TR_IsAiTank(tank))
    {
        return false;
    }
    if (g_iGlowActiveThrowGen[tank] <= 0 || g_iGlowActiveThrowTankUid[tank] != GetClientUserId(tank))
    {
        return false;
    }
    if (TR_IsTankStaggering(tank))
    {
        return false;
    }
    // 帧级动作序列校验：一旦进入原版投石序列 48..51 后中途脱离该序列（如切拳、攀爬、落地打断），当帧立即终止锁定
    if (HasEntProp(tank, Prop_Send, "m_nSequence"))
    {
        int seq = GetEntProp(tank, Prop_Send, "m_nSequence");
        if (seq >= 48 && seq <= 51)
        {
            g_GlowNativeTank[tank].sawThrowSeq = true;
        }
        else if (g_GlowNativeTank[tank].sawThrowSeq)
        {
            return false;
        }
    }

    float now = GetGameTime();
    if (g_fTankPendingActivation[tank] > 0.0 && (now - g_fTankPendingActivation[tank]) <= TR_ROCK_WINDUP_LIMIT)
    {
        return true;
    }
    if (g_RockMotion[tank].windupUntil > now)
    {
        return true;
    }
    return false;
}

int TR_Glow_GetVerifiedNativeRockTarget(int tank)
{
    if (!g_bGlowNativeTargetReady || tank < 1 || tank > MaxClients || !TR_IsAiTank(tank))
    {
        return 0;
    }
    int activeGen = g_iGlowActiveThrowGen[tank];
    int tankUid = GetClientUserId(tank);
    if (activeGen <= 0 || tankUid <= 0 || g_iGlowActiveThrowTankUid[tank] != tankUid)
    {
        return 0;
    }
    if (g_iGlowObservedThrowGen[tank] != activeGen || g_iGlowObservedTankUid[tank] != tankUid)
    {
        return 0;
    }
    int uid = g_iGlowObservedTargetUid[tank];
    if (uid <= 0)
    {
        return 0;
    }
    if ((GetGameTime() - g_fGlowObservedTime[tank]) > TR_GLOW_NATIVE_OBS_TTL)
    {
        return 0;
    }
    int surv = GetClientOfUserId(uid);
    if (!TR_IsSurvivor(surv))
    {
        return 0;
    }
    return uid;
}

// 开始一次新的原版投石代次：采纳同 tick/紧邻 AI 决策周期的已校验目标，实现起手 0-tick 当帧点亮本体描边
void TR_Glow_BeginNativeThrow(int tank)
{
    if (tank < 1 || tank > MaxClients || !TR_IsAiTank(tank))
    {
        return;
    }
    int tankUid = GetClientUserId(tank);
    float now = GetGameTime();

    bool hasInitialObs = false;
    int initRaw = -1;
    int initTargetUid = 0;

    if (g_iGlowInHelperTank == tank && g_iGlowInHelperTankUid == tankUid && g_iGlowInHelperTargetUid > 0)
    {
        hasInitialObs = true;
        initRaw = g_iGlowInHelperRaw;
        initTargetUid = g_iGlowInHelperTargetUid;
    }
    else if (g_iGlowRecentTankUid[tank] == tankUid && g_iGlowRecentTargetUid[tank] > 0
        && g_fGlowRecentTime[tank] > 0.0 && (now - g_fGlowRecentTime[tank]) <= TR_GLOW_RECENT_HELPER_TTL)
    {
        int surv = GetClientOfUserId(g_iGlowRecentTargetUid[tank]);
        if (TR_IsSurvivor(surv))
        {
            hasInitialObs = true;
            initRaw = g_iGlowRecentRawHandle[tank];
            initTargetUid = g_iGlowRecentTargetUid[tank];
        }
    }

    TR_Glow_ClearTankState(g_GlowNativeTank[tank], g_GlowSnapNative[tank], false);
    TR_Glow_ClearNativeObservation(tank, false);

    int newGen = TR_Glow_AllocThrowGen();
    g_iGlowActiveThrowGen[tank] = newGen;
    g_iGlowActiveThrowTankUid[tank] = tankUid;

    if (HasEntProp(tank, Prop_Send, "m_nSequence"))
    {
        int seq = GetEntProp(tank, Prop_Send, "m_nSequence");
        g_GlowNativeTank[tank].sawThrowSeq = (seq >= 48 && seq <= 51);
    }

    if (hasInitialObs)
    {
        g_iGlowObservedThrowGen[tank] = newGen;
        g_iGlowObservedTankUid[tank] = tankUid;
        g_iGlowObservedRawHandle[tank] = initRaw;
        g_iGlowObservedTargetUid[tank] = initTargetUid;
        g_fGlowObservedTime[tank] = now;
        // 若骗饼模块在同帧稍早调用 TR_BaitRockNativeWindup 时未在同步栈内，补喂同 tick 已验证初始目标
        int initSurv = GetClientOfUserId(initTargetUid);
        if (TR_IsSurvivor(initSurv))
        {
            TR_BaitRockObserve(tank, initSurv);
        }
        if (TR_RockGlowEnabled())
        {
            g_iStatGlowNativeLockHits++;
            TR_TraceEvent("仇恨描边起手当帧锁定：Tank#%d gen=%d raw=0x%08X -> uid=%d",
                tank, newGen, initRaw, initTargetUid);
        }
    }

    TR_Glow_UpdateNativeTank(tank);
}

// 结束当前原版投石代次：当帧立即精确恢复 Tank 本体原有发光属性快照并清空全部观测
void TR_Glow_EndNativeThrow(int tank)
{
    if (tank < 1 || tank > MaxClients)
    {
        return;
    }
    g_iGlowActiveThrowGen[tank] = 0;
    g_iGlowActiveThrowTankUid[tank] = 0;
    TR_Glow_ClearNativeObservation(tank, true);
    TR_Glow_ClearTankState(g_GlowNativeTank[tank], g_GlowSnapNative[tank], false);
}

// ---------------------------------------------------------------- 单只 Tank 本体锁定与发光驱动（通用原版/补位）
void TR_Glow_ClearTankState(TR_GlowTankState state, TR_GlowSnapshot snap, bool isReplica)
{
    TR_Glow_RestoreSnapshot(snap, isReplica);
    TR_GlowTankState empty;
    state = empty;
}

void TR_Glow_SetTankLockState(TR_GlowTankState state, TR_GlowSnapshot snap, int subjectEnt, int newTargetUid, int throwGen, bool isReplica)
{
    if (!TR_RockGlowEnabled() || throwGen <= 0 || !TR_Glow_CanDriveSubject(subjectEnt, isReplica))
    {
        newTargetUid = 0;
    }

    if (newTargetUid > 0)
    {
        int targetSurv = GetClientOfUserId(newTargetUid);
        if (!TR_IsSurvivor(targetSurv))
        {
            newTargetUid = 0;
        }
    }

    if (newTargetUid == 0)
    {
        if (state.targetUid != 0 || state.throwGen != 0 || snap.captured)
        {
            TR_Glow_ClearTankState(state, snap, isReplica);
        }
        return;
    }

    int curRef = EntIndexToEntRef(subjectEnt);
    if (state.subjectRef != 0 && state.subjectRef != curRef)
    {
        // 槽位底层实体发生变化：先恢复旧实体快照，再绑定新实体
        TR_Glow_RestoreSnapshot(snap, isReplica);
        state.targetUid = 0;
        state.initialTargetUid = 0;
        state.throwGen = 0;
        state.switchedTarget = false;
    }

    if (state.throwGen != throwGen)
    {
        state.throwGen = throwGen;
        state.initialTargetUid = newTargetUid;
        state.targetUid = newTargetUid;
        state.switchedTarget = false;
    }
    else if (state.targetUid != newTargetUid)
    {
        if (state.initialTargetUid <= 0)
        {
            state.initialTargetUid = newTargetUid;
        }
        else if (state.targetUid > 0)
        {
            state.switchedTarget = true;
            g_iStatGlowSwitchHits++;
            TR_TraceEvent("仇恨描边中途转锁：TankEnt#%d gen=%d prevUid=%d -> newUid=%d",
                subjectEnt, throwGen, state.targetUid, newTargetUid);
        }
        state.targetUid = newTargetUid;
    }
    state.subjectRef = curRef;

    // 先确保已抓拍真实 Tank 本体原始发光快照（单次锁保护，绝不覆盖）
    TR_Glow_EnsureSnapshot(snap, subjectEnt);

    if (snap.origType || snap.origColor || snap.origFlashing)
    {
        snap.yielded = true;
        return;
    }

    // 请求常亮与无限距离。客户端仍取决于网络可见性和渲染支持。
    int color = state.switchedTarget ? TR_GLOW_COLOR_SWITCH : TR_GLOW_COLOR_LOCK;
    int flashing = state.switchedTarget ? 1 : 0;
    TR_Glow_ApplyProps(snap, subjectEnt, TR_GLOW_TYPE_CONSTANT, color, TR_GLOW_RANGE_UNLIMITED, TR_GLOW_RANGE_MIN_NONE, flashing);
}

// ---------------------------------------------------------------- 对外更新与全生命周期清理入口
void TR_Glow_UpdateNativeTank(int tank)
{
    if (tank < 1 || tank > MaxClients)
    {
        return;
    }
    if (!TR_RockGlowEnabled() || !TR_Glow_IsNativeTargetPathEnabled() || !TR_Glow_IsNativeRockLockActive(tank))
    {
        TR_Glow_SetTankLockState(g_GlowNativeTank[tank], g_GlowSnapNative[tank], tank, 0, 0, false);
        return;
    }
    int targetUid = TR_Glow_GetVerifiedNativeRockTarget(tank);
    TR_Glow_SetTankLockState(g_GlowNativeTank[tank], g_GlowSnapNative[tank], tank, targetUid, g_iGlowActiveThrowGen[tank], false);
}

void TR_Glow_UpdateReplicaTank(int slot, int replicaEnt, bool rockLocked, int attackTargetUid, int throwGen = 0)
{
    if (slot < 0 || slot >= TR_GLOW_MAX_REPLICAS)
    {
        return;
    }
    if (!TR_RockGlowEnabled() || !rockLocked || !TR_Glow_CanDriveSubject(replicaEnt, true) || attackTargetUid <= 0)
    {
        TR_Glow_ClearTankState(g_GlowReplicaTank[slot], g_GlowSnapReplica[slot], true);
        return;
    }
    int gen = throwGen;
    if (gen <= 0)
    {
        gen = (g_GlowReplicaTank[slot].throwGen > 0) ? g_GlowReplicaTank[slot].throwGen : TR_Glow_AllocThrowGen();
    }
    TR_Glow_SetTankLockState(g_GlowReplicaTank[slot], g_GlowSnapReplica[slot], replicaEnt, attackTargetUid, gen, true);
}

void TR_Glow_ClearReplicaTank(int slot)
{
    if (slot < 0 || slot >= TR_GLOW_MAX_REPLICAS)
    {
        return;
    }
    TR_Glow_ClearTankState(g_GlowReplicaTank[slot], g_GlowSnapReplica[slot], true);
}

void TR_Glow_OnEntityDestroyed(int entity)
{
    if (entity <= MaxClients)
    {
        return;
    }
    int ref = EntIndexToEntRef(entity);
    for (int slot = 0; slot < TR_GLOW_MAX_REPLICAS; slot++)
    {
        if (g_GlowReplicaTank[slot].subjectRef == ref || g_GlowSnapReplica[slot].entRef == ref)
        {
            TR_GlowSnapshot emptySnap;
            g_GlowSnapReplica[slot] = emptySnap;
            TR_GlowTankState emptyState;
            g_GlowReplicaTank[slot] = emptyState;
        }
    }
}

void TR_Glow_OnClientGoneOrDead(int client)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    TR_PairClientGone(client);
    TR_Glow_EndNativeThrow(client);

    int uid = IsClientConnected(client) ? GetClientUserId(client) : 0;
    if (uid > 0)
    {
        for (int t = 1; t <= MaxClients; t++)
        {
            if (g_GlowNativeTank[t].targetUid == uid || g_iGlowObservedTargetUid[t] == uid || g_iGlowRecentTargetUid[t] == uid)
            {
                TR_Glow_ClearTankState(g_GlowNativeTank[t], g_GlowSnapNative[t], false);
                TR_Glow_ClearNativeObservation(t, true);
                if (g_iGlowActiveThrowGen[t] > 0 && TR_Glow_IsNativeRockLockActive(t))
                {
                    g_iGlowActiveThrowGen[t] = TR_Glow_AllocThrowGen();
                }
                else
                {
                    g_iGlowActiveThrowGen[t] = 0;
                    g_iGlowActiveThrowTankUid[t] = 0;
                }
            }
        }
        for (int s = 0; s < TR_GLOW_MAX_REPLICAS; s++)
        {
            if (g_GlowReplicaTank[s].targetUid == uid)
            {
                TR_Glow_ClearReplicaTank(s);
            }
        }
    }
}

void TR_Glow_ClearAll()
{
    g_iGlowInHelperTank = 0;
    g_iGlowInHelperTankUid = 0;
    g_iGlowInHelperRaw = -1;
    g_iGlowInHelperTargetUid = 0;

    for (int t = 1; t <= MAXPLAYERS; t++)
    {
        TR_Glow_ClearTankState(g_GlowNativeTank[t], g_GlowSnapNative[t], false);
        g_iGlowActiveThrowGen[t] = 0;
        g_iGlowActiveThrowTankUid[t] = 0;
        g_iGlowObservedThrowGen[t] = 0;
        g_iGlowObservedTankUid[t] = 0;
        g_iGlowObservedRawHandle[t] = -1;
        g_iGlowObservedTargetUid[t] = 0;
        g_fGlowObservedTime[t] = 0.0;
        g_iGlowRecentTankUid[t] = 0;
        g_iGlowRecentRawHandle[t] = -1;
        g_iGlowRecentTargetUid[t] = 0;
        g_fGlowRecentTime[t] = 0.0;
    }
    for (int s = 0; s < TR_GLOW_MAX_REPLICAS; s++)
    {
        TR_Glow_ClearTankState(g_GlowReplicaTank[s], g_GlowSnapReplica[s], true);
    }
    g_iGlowLiveProxies = 0;
}

void TR_Glow_OnConVarChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    #pragma unused oldValue, newValue
    // A cosmetic toggle must not reset shared observations used by bait checks.
    if (convar != g_cvRockTargetGlow && convar != g_cvRockEnabled && !TR_RockGlowEnabled())
    {
        TR_Glow_ClearAll();
    }
    else
    {
        TR_Glow_SyncAllNativeTanks();
    }
}

void TR_Glow_OnPluginStart()
{
    TR_Glow_ClearAll();
    TR_Glow_InstallNativeTargetDetour();
    g_cvRockEnabled.AddChangeHook(TR_Glow_OnConVarChanged);
    if (g_cvRockTargetGlow != null)
    {
        g_cvRockTargetGlow.AddChangeHook(TR_Glow_OnConVarChanged);
    }
    if (g_cvEnabled != null)
    {
        g_cvEnabled.AddChangeHook(TR_Glow_OnConVarChanged);
    }
    ConVar mpMode = FindConVar("mp_gamemode");
    if (mpMode != null)
    {
        mpMode.AddChangeHook(TR_Glow_OnConVarChanged);
    }
}

void TR_Glow_OnAllPluginsLoaded()
{
    if (!g_bGlowNativeTargetReady && g_bGlowPendingOsRetry
        && GetFeatureStatus(FeatureType_Native, "L4D_GetServerOS") == FeatureStatus_Available)
    {
        TR_Glow_InstallNativeTargetDetour();
    }
}

void TR_Glow_OnPluginEnd()
{
    TR_Glow_UninstallNativeTargetDetour();
    TR_Glow_ClearAll();
}

// 返回当前处于本体描边锁定中的活跃 Tank 数量（供 tr_status.inc 诊断展示复用）
int TR_Glow_CountActiveGroups()
{
    int count = 0;
    for (int t = 1; t <= MaxClients; t++)
    {
        if (g_GlowNativeTank[t].targetUid != 0 && g_GlowSnapNative[t].captured && !g_GlowSnapNative[t].yielded)
        {
            count++;
        }
    }
    for (int s = 0; s < TR_GLOW_MAX_REPLICAS; s++)
    {
        if (g_GlowReplicaTank[s].targetUid != 0 && g_GlowSnapReplica[s].captured && !g_GlowSnapReplica[s].yielded)
        {
            count++;
        }
    }
    return count;
}

void TR_Glow_ClearSubjects()
{
    for (int t = 1; t <= MaxClients; t++)
    {
        if (g_GlowSnapNative[t].captured || g_GlowNativeTank[t].targetUid != 0)
        {
            TR_Glow_ClearTankState(g_GlowNativeTank[t], g_GlowSnapNative[t], false);
        }
    }
    for (int s = 0; s < TR_GLOW_MAX_REPLICAS; s++)
    {
        if (g_GlowSnapReplica[s].captured || g_GlowReplicaTank[s].targetUid != 0)
        {
            TR_Glow_ClearReplicaTank(s);
        }
    }
}

public void OnPluginPauseChange(bool pause)
{
    if (!pause) return;
    TR_PairClear();
    TR_Glow_ClearSubjects();
}

// 由 OnGameFrame 每 tick 实时调用：极轻量维护全部原版 AI Tank 与容量补位 Tank 的投石序列脱离兜底、目标有效性与本体可透视常亮属性重同步
void TR_Glow_SyncAllNativeTanks()
{
    if (!TR_RockGlowEnabled())
    {
        TR_Glow_ClearSubjects();
        return;
    }

    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_GlowNativeTank[i].targetUid != 0 || g_iGlowActiveThrowGen[i] != 0 || g_GlowSnapNative[i].captured || TR_IsAiTank(i))
        {
            if (g_iGlowActiveThrowGen[i] != 0 && !TR_Glow_IsNativeRockLockActive(i))
            {
                TR_Glow_EndNativeThrow(i);
            }
            else
            {
                TR_Glow_UpdateNativeTank(i);
            }
        }
    }

    for (int s = 0; s < TR_GLOW_MAX_REPLICAS; s++)
    {
        if (g_GlowReplicaTank[s].targetUid != 0 || g_GlowSnapReplica[s].captured)
        {
            int ent = EntRefToEntIndex(g_GlowReplicaTank[s].subjectRef);
            if (ent == INVALID_ENT_REFERENCE || !TR_Glow_CanDriveSubject(ent, true))
            {
                TR_Glow_ClearReplicaTank(s);
            }
            else
            {
                TR_Glow_SetTankLockState(g_GlowReplicaTank[s], g_GlowSnapReplica[s], ent,
                    g_GlowReplicaTank[s].targetUid, g_GlowReplicaTank[s].throwGen, true);
            }
        }
    }
}
