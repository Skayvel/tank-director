// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors
//
// Tank Run 综合控制中心 - 流程节奏层（开场过场跳过 + 合作团灭快进）
//
// 模块二（跳过开场过场动画）：
//   实体 I/O 动作参考 SilverShot 的 "[L4D & L4D2] First Map - Skip Intro Cutscenes"
//   (l4d_skip_intro.sp v1.14, GPL-3.0-or-later)，在遵循原版视角实体完成链路的前提下，
//   原创重写为带 Tank Run 作用域门禁、终局/非首关保护与 L4D_OnFinishIntro 状态收敛的实现。
//
// 模块三（缩短合作团灭结束演出/等待）：
//   a93ec916a8f26fbea85688c321d2ba8dd346d435fab09a0b926dd950c2e1ea12，基址 0x10000000
//   基于对原版 server.dll CDirector::EndScenario (VA 0x10268f95) 与
//   CDirector::UpdateScenarioState (VA 0x10271bf0) 的静态实证：
//   - 原版合作全灭时发送 7.0s 黑屏淡出 (FFADE_OUT|FFADE_STAYOUT|FFADE_PURGE) 并启动
//     CDirector::m_RestartTimer (7.0s)，到期后自动调用原版 CDirector::Restart()。
//   - director_report_screen_delay 在本构建 server.dll 中未被任何游戏逻辑消费，不予采用。
//   - 本模块仅在权威 mission_lost 事件触发、确认合作全灭、且 m_RestartTimer 双重自校验
//     命中原版 7.0s 窗口后，同步缩短 m_RestartTimer 与客户端 Fade 淡出时长；
//     写前拒绝保留原生流程。写后异常单独报告，不重写，不强制换图。

#if defined _tankrun_flow_included
 #endinput
#endif
#define _tankrun_flow_included

#define TR_FFADE_IN       0x0001
#define TR_FFADE_OUT      0x0002
#define TR_FFADE_STAYOUT  0x0008
#define TR_FFADE_PURGE    0x0010
#define TR_FADE_SCALE     512.0

#define TR_WIPE_TIMER_OFFSET   616
#define TR_WIPE_VANILLA_DELAY  7.0
#define TR_WIPE_MIN_DELAY      0.5
#define TR_WIPE_MAX_DELAY      7.0

#define TR_INTRO_RETRY_COUNT   5
float g_fIntroRetryOffsets[TR_INTRO_RETRY_COUNT] = { 0.3, 1.0, 2.5, 4.5, 6.5 };

// 模块二状态
Handle g_hIntroTimers[TR_INTRO_RETRY_COUNT];
bool g_bIntroSkipArmed;
bool g_bIntroFinished;
bool g_bIntroFaded;
bool g_bIntroTriggeredThisRound;
bool g_bIntroOutputWired[2];
float g_fIntroDetectedAt;
float g_fIntroLastElapsed = -1.0;
int g_iStatIntroSkipped;

// 模块三状态
int g_iOffDirectorRestartTimer = -1;
bool g_bWipeGamedataLoaded;
bool g_bWipeColdStartRequired;
char g_sWipeColdReason[128];
bool g_bWipeMapTransition;
bool g_bWipeFinaleLeaving;
bool g_bWipeFastPending;
float g_fWipeTriggeredAt;
float g_fWipeLastElapsed = -1.0;
float g_fFlowSuppressWipeUntil = 0.0;
int g_iStatWipeAccelerated;
int g_iStatWipeFallbacks;
char g_sWipeLastResult[128];
// 准入只在本次调用有效。全局量仅供诊断，绝不缓存 Director。
char g_sWipeGate[128] = "未探测";
int g_iWipeSlotChecks, g_iWipeReads, g_iWipeWrites;

void TR_FlowSuppressWipe(float seconds)
{
    float until = GetGameTime() + seconds;
    if (until > g_fFlowSuppressWipeUntil)
    {
        g_fFlowSuppressWipeUntil = until;
    }
}

// 仅保存聚合信息。重复通知只增加次数，保留首次写入的证据。
int g_iWipeRound, g_iWipeEvents, g_iWipeRoundEvents;
int g_iWipeEventRound, g_iWipeEventId, g_iWipeDuplicates;
int g_iWipeHumans, g_iWipeStandingBots, g_iWipeStandingHumans;
int g_iWipeEventReads, g_iWipeEventWrites, g_iWipeEventScope;
char g_sWipeEventMode[64];
float g_fWipeEventDelay, g_fWipeEventRemaining = -1.0;
bool g_bWipeEventAfk, g_bWipeEventTransition, g_bWipeEventLeaving;
int g_iWipeEventEscape = -1;
bool g_bWipeWriteAttempted, g_bWipeTiming;
int g_iWipeShortened; // -1 已尝试但无法确认，0 未写，1 双值确认
int g_iWipeFade; // 0 未请求，-1 未能开始，1 已提交消息（无客户端回执）
char g_sWipeReadback[48] = "未写";

void TR_WipeCountSurvivors()
{
    g_iWipeHumans = g_iWipeStandingBots = g_iWipeStandingHumans = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!IsClientInGame(i) || GetClientTeam(i) != 2) continue;
        bool bot = IsFakeClient(i);
        if (!bot && !IsClientInKickQueue(i)) g_iWipeHumans++;
        if (!IsPlayerAlive(i) || GetEntProp(i, Prop_Send, "m_isIncapacitated") != 0
            || GetEntProp(i, Prop_Send, "m_isHangingFromLedge") != 0) continue;
        if (bot) g_iWipeStandingBots++;
        else g_iWipeStandingHumans++;
    }
}

// ---------------------------------------------------------------- 工具：模式与淡入淡出
bool TR_FlowIsCoopMode()
{
    if (g_bV23MapStarted && GetFeatureStatus(FeatureType_Native, "L4D2_IsGenericCooperativeMode") == FeatureStatus_Available)
    {
        return L4D2_IsGenericCooperativeMode();
    }
    char mode[64];
    TR_GetMode(mode, sizeof(mode));
    if (StrContains(mode, "versus", false) != -1
        || StrContains(mode, "scavenge", false) != -1
        || StrContains(mode, "survival", false) != -1)
    {
        return false;
    }
    return true;
}

bool TR_FlowScopeEnabled(ConVar cvScope)
{
    if (!TR_FeatureEnabled() || cvScope == null)
    {
        return false;
    }
    int scope = cvScope.IntValue;
    if (scope <= 0)
    {
        return false;
    }
    if (!TR_FlowIsCoopMode())
    {
        return false;
    }
    if (scope == 1)
    {
        return TR_IsTankRunMode();
    }
    return true;
}

bool TR_FlowIsIntroAllowed()
{
    return TR_FlowScopeEnabled(g_cvSkipIntro);
}

bool TR_FlowIsFastWipeAllowed()
{
    return g_bV23MapStarted && TR_HasNative("L4D2_IsGenericCooperativeMode")
        && TR_FlowScopeEnabled(g_cvFastWipe);
}

int TR_SecondsToFadeUnits(float seconds)
{
    if (seconds <= 0.0)
    {
        return 0;
    }
    int units = RoundToZero(seconds * TR_FADE_SCALE);
    if (units < 0)
    {
        return 0;
    }
    if (units > 65535)
    {
        return 65535;
    }
    return units;
}

bool TR_SendFadeToHumans(float duration, float hold, int flags, int r, int g, int b, int a)
{
    int targets[MAXPLAYERS + 1];
    int count = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && !IsFakeClient(i))
        {
            targets[count++] = i;
        }
    }
    if (count <= 0)
    {
        return false;
    }
    Handle msg = StartMessage("Fade", targets, count, USERMSG_RELIABLE | USERMSG_BLOCKHOOKS);
    if (msg == null)
    {
        return false;
    }
    BfWrite bf = UserMessageToBfWrite(msg);
    bf.WriteShort(TR_SecondsToFadeUnits(duration));
    bf.WriteShort(TR_SecondsToFadeUnits(hold));
    bf.WriteShort(flags);
    bf.WriteByte(r);
    bf.WriteByte(g);
    bf.WriteByte(b);
    bf.WriteByte(a);
    EndMessage();
    return true;
}

bool TR_FlowIsFinaleMap()
{
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsMissionFinalMap") == FeatureStatus_Available)
    {
        if (L4D_IsMissionFinalMap(true))
        {
            return true;
        }
    }
    return FindEntityByClassname(-1, "trigger_finale") != INVALID_ENT_REFERENCE
        || FindEntityByClassname(-1, "finale_trigger") != INVALID_ENT_REFERENCE;
}

bool TR_FlowIsFinaleEscaping()
{
    if (g_bWipeFinaleLeaving)
    {
        return true;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsFinaleEscapeInProgress") == FeatureStatus_Available)
    {
        return L4D_IsFinaleEscapeInProgress();
    }
    return false;
}

// ---------------------------------------------------------------- 生命周期
void TR_FlowOnPluginStart()
{
    strcopy(g_sWipeLastResult, sizeof(g_sWipeLastResult), "尚未触发");
    TR_WipeRefresh();
    TR_Log("团灭快进准入：%s", g_sWipeGate);
    HookEvent("gameinstructor_nodraw", Event_FlowIntroNoDraw, EventHookMode_PostNoCopy);
    HookEvent("round_start_post_nav", Event_FlowRoundPostNav, EventHookMode_PostNoCopy);
    HookEvent("mission_lost", Event_FlowMissionLost, EventHookMode_PostNoCopy);
    HookEvent("map_transition", Event_FlowMapTransition, EventHookMode_PostNoCopy);
    HookEvent("finale_vehicle_leaving", Event_FlowFinaleLeaving, EventHookMode_PostNoCopy);
}

bool TR_HasNative(const char[] name)
{
    return GetFeatureStatus(FeatureType_Native, name) == FeatureStatus_Available;
}

bool TR_WipeReject(const char[] reason)
{
    g_iOffDirectorRestartTimer = -1;
    g_bWipeGamedataLoaded = false;
    strcopy(g_sWipeGate, sizeof(g_sWipeGate), reason);
    return false;
}

// SM 的 custom 或 master.games 可以绕过原文件中的 CRC 分支。
// 用整份数据的 FNV-1a 识别旧版或误编辑（允许 LF/CRLF），不是 DLL 身份证明。
bool TR_WipeDataMatches(const char[] path)
{
    File f = OpenFile(path, "rb");
    if (f == null) return false;
    char data[2048];
    int size = f.Size();
    bool ok = (size == 1907 || size == 1970) && f.ReadString(data, sizeof(data), size) == size;
    delete f;
    if (!ok) return false;

    int hash = 0x811C9DC5;
    for (int i = 0; i < size; i++)
    {
        hash = (hash ^ data[i]) * 16777619;
    }
    return size == 1907 ? hash == 0x06516396 : hash == 0xAECFB14B;
}

bool TR_WipeColdReject(const char[] reason)
{
    g_bWipeColdStartRequired = true;
    strcopy(g_sWipeColdReason, sizeof(g_sWipeColdReason), reason);
    return TR_WipeReject(reason);
}

// SM 没有原生函数提供者的身份认证接口。只支持受信冷启的指定插件及其配套数据。
bool TR_WipeUnavailable(char[] reason, const char[] message)
{
    strcopy(reason, 128, message);
    return false;
}

bool TR_WipeDependencies(char[] reason)
{
    if (!LibraryExists("left4dhooks")) return TR_WipeUnavailable(reason, "缺 Left4DHooks 库");
    Handle provider = FindPluginByFile("left4dhooks.smx");
    char version[32];
    if (provider == null || GetPluginStatus(provider) != Plugin_Running
        || !GetPluginInfo(provider, PlInfo_Version, version, sizeof(version)) || !StrEqual(version, "1.175"))
        return TR_WipeUnavailable(reason, "需运行中的标准 Left4DHooks 1.175");
    if (!TR_HasNative("L4D_GetServerOS")) return TR_WipeUnavailable(reason, "缺 L4D_GetServerOS");
    if (!TR_HasNative("L4D_GetPointer")) return TR_WipeUnavailable(reason, "缺 L4D_GetPointer");
    if (!TR_HasNative("L4D2_IsGenericCooperativeMode")) return TR_WipeUnavailable(reason, "缺合作模式判断");
    if (!TR_HasNative("L4D_IsFinaleEscapeInProgress")) return TR_WipeUnavailable(reason, "缺终局逃脱判断");
    if (L4D_GetServerOS() != 0) return TR_WipeUnavailable(reason, "非 Windows");
    return true;
}

bool TR_WipeCheckFiles(const char[] name, bool checkContent, char[] reason)
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/custom/%s.txt", name);
    if (FileExists(path)) return TR_WipeUnavailable(reason, "拒绝 custom 覆盖，移除后冷启");
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s/master.games.txt", name);
    if (FileExists(path)) return TR_WipeUnavailable(reason, "拒绝 master.games 覆盖，移除后冷启");
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", name);
    if (!FileExists(path)) return TR_WipeUnavailable(reason, checkContent ? "缺 tankrun_wipe.txt" : "缺 left4dhooks.l4d2.txt");
    if (checkContent && !TR_WipeDataMatches(path)) return TR_WipeUnavailable(reason, "团灭数据旧或不可读，换同版文件后冷启");
    return true;
}

bool TR_WipeProbe(Address &director)
{
    director = Address_Null;
    TR_WipeReject("探测未完成");
    if (g_bWipeColdStartRequired) return TR_WipeReject(g_sWipeColdReason);
    if (g_cvFastWipe == null || g_cvFastWipe.IntValue <= 0 || !TR_FeatureEnabled())
        return TR_WipeReject("开关关闭");
    char reason[128];
    if (!TR_WipeDependencies(reason)) return TR_WipeReject(reason);
    if (!TR_WipeCheckFiles("tankrun_wipe", true, reason)
        || !TR_WipeCheckFiles("left4dhooks.l4d2", false, reason)) return TR_WipeColdReject(reason);

    GameData gd = LoadGameConfigFile("tankrun_wipe");
    if (gd == null) return TR_WipeColdReject("团灭数据解析失败");
    bool ok = TR_WipeVerifyLayout(gd, director);
    delete gd;
    if (!ok) return false;
    g_iOffDirectorRestartTimer = TR_WIPE_TIMER_OFFSET;
    g_bWipeGamedataLoaded = true;
    strcopy(g_sWipeGate, sizeof(g_sWipeGate), "Win32 CRC=A1D0A2B2 布局匹配，待事件校验");
    return true;
}

bool TR_WipeVerifyLayout(GameData gd, Address &director)
{
    // SM 1.12 只有命中此平台的 server CRC 才解析下面的偏移、签名和地址。
    if (gd.GetOffset("TankRun::WipeABI") != 32) return TR_WipeReject("非 Windows x86 或位宽未知");
    int offset = gd.GetOffset("CDirector::m_RestartTimer");
    if (offset < 0) return TR_WipeReject("server CRC 未准入或偏移缺失，保留原生等待");
    if (offset != TR_WIPE_TIMER_OFFSET) return TR_WipeReject("计时器偏移不符");
    Address start = gd.GetMemSig("TankRun::WipeStart");
    Address update = gd.GetMemSig("TankRun::WipeUpdate");
    Address escape = gd.GetMemSig("TankRun::WipeEscape");
    if (start == Address_Null || update == Address_Null || view_as<int>(update - start) != 0x8BAA
        || escape == Address_Null || view_as<int>(start - escape) != 0xCA38)
        return TR_WipeReject("计时器或逃脱代码布局不符");

    GameData hooks = LoadGameConfigFile("left4dhooks.l4d2");
    if (hooks == null) return TR_WipeColdReject("Left4DHooks 数据解析失败");
    Address target = hooks.GetMemSig("CDirector::IsFinaleEscapeInProgress");
    Address coop = hooks.GetMemSig("CTerrorGameRules::IsGenericCooperativeMode");
    delete hooks;
    if (coop == Address_Null || view_as<int>(coop - start) != 0x70C68)
        return TR_WipeColdReject("Left4DHooks 合作签名不符");
    if (target != escape) return TR_WipeColdReject("Left4DHooks 逃脱签名不符");
    if (!g_bV23MapStarted || !TR_IsMapRunning()) return TR_WipeReject("等待地图就绪");
    Address ptr = L4D_GetPointer(POINTER_DIRECTOR);
    int base = view_as<int>(ptr);
    if ((base & 3) != 0 || (base >>> 16) == 0 || (base >>> 16) == 0xFFFF)
        return TR_WipeReject("Director 为空或地址异常");
    // 在调用依赖的逃脱 SDKCall 前，由已核准代码独立定位模块全局，仅读一个槽。
    // 此处不通过 ptr 读任何字段，且不能证明 Director 对象生命周期或页权限。
    g_iWipeSlotChecks++;
    if (gd.GetAddress("TankRun::WipeDirector") != ptr) return TR_WipeReject("Director 与模块全局不符");
    director = ptr;
    return true;
}

bool TR_WipeStillReady(Address director)
{
    char reason[128];
    if (!TR_WipeDependencies(reason)) return TR_WipeReject(reason);
    if (g_bWipeColdStartRequired || !g_bWipeGamedataLoaded || !g_bV23MapStarted || !TR_IsMapRunning()
        || L4D_GetPointer(POINTER_DIRECTOR) != director)
        return TR_WipeReject("地图或 Director 已变动");
    return true;
}

bool TR_WipeRefresh()
{
    Address ignored;
    return TR_WipeProbe(ignored);
}

void TR_FlowStopIntroTimers()
{
    for (int i = 0; i < TR_INTRO_RETRY_COUNT; i++)
    {
        if (g_hIntroTimers[i] != null)
        {
            KillTimer(g_hIntroTimers[i]);
            g_hIntroTimers[i] = null;
        }
    }
    g_bIntroSkipArmed = false;
}

void TR_FlowResetIntroState()
{
    TR_FlowStopIntroTimers();
    g_bIntroFinished = false;
    g_bIntroFaded = false;
    g_bIntroTriggeredThisRound = false;
    g_bIntroOutputWired[0] = false;
    g_bIntroOutputWired[1] = false;
    g_fIntroDetectedAt = 0.0;
}

void TR_WipeCancelWait()
{
    g_bWipeFastPending = false;
    g_bWipeTiming = false;
    g_fWipeTriggeredAt = 0.0;
}

void TR_WipeNewRound()
{
    TR_WipeCancelWait();
    g_bWipeWriteAttempted = false;
    g_iWipeRoundEvents = 0;
    g_bWipeMapTransition = false;
    g_bWipeFinaleLeaving = false;
}

void TR_FlowOnMapStart()
{
    TR_FlowResetIntroState();
    g_iWipeRound++; // 首次 round_start 之前也有独立的地图代次
    TR_WipeNewRound();
    g_fFlowSuppressWipeUntil = 0.0;
    TR_WipeRefresh();
    TR_Log("团灭快进地图准入：%s", g_sWipeGate);
}

void TR_FlowOnMapEnd()
{
    TR_FlowResetIntroState();
    g_bWipeMapTransition = true;
    TR_WipeCancelWait();
    TR_WipeReject("地图结束");
}

void TR_FlowOnPluginEnd()
{
    TR_FlowStopIntroTimers();
}

bool TR_WipeFinite(float value)
{
    return (view_as<int>(value) & 0x7F800000) != 0x7F800000;
}

void TR_FlowOnRoundStart()
{
    if (g_bWipeTiming)
    {
        float elapsed = GetGameTime() - g_fWipeTriggeredAt;
        if (TR_WipeFinite(elapsed) && elapsed > 0.0)
        {
            g_fWipeLastElapsed = elapsed;
            TR_Log("团灭事件 #%d 至 round_start %.3f 秒，%s", g_iWipeEventId, elapsed, g_sWipeLastResult);
        }
    }
    bool clearFade = g_bWipeFastPending && g_iWipeFade == 1;
    g_iWipeRound++;
    TR_WipeNewRound();
    if (clearFade) TR_SendFadeToHumans(0.30, 0.0, TR_FFADE_IN | TR_FFADE_PURGE, 0, 0, 0, 255);
    TR_FlowResetIntroState();
}

void TR_FlowOnRoundEnd()
{
    TR_FlowStopIntroTimers();
}

public void Event_FlowMapTransition(Event event, const char[] name, bool dontBroadcast)
{
    g_bWipeMapTransition = true;
    TR_WipeCancelWait();
    TR_FlowStopIntroTimers();
}

public void Event_FlowFinaleLeaving(Event event, const char[] name, bool dontBroadcast)
{
    g_bWipeFinaleLeaving = true;
    TR_WipeCancelWait();
    TR_FlowStopIntroTimers();
}

// ---------------------------------------------------------------- 模块二：跳过开场过场动画
bool TR_FlowIsCurrentlyInIntro()
{
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsInIntro") == FeatureStatus_Available)
    {
        return L4D_IsInIntro() != 0;
    }
    return false;
}

bool TR_FlowIsFirstCampaignMap()
{
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsFirstMapInScenario") == FeatureStatus_Available)
    {
        return L4D_IsFirstMapInScenario();
    }
    return false;
}

bool TR_FlowHasIntroCamera()
{
    return FindEntityByClassname(-1, "point_viewcontrol_survivor") != INVALID_ENT_REFERENCE
        || FindEntityByClassname(-1, "point_viewcontrol_multiplayer") != INVALID_ENT_REFERENCE;
}

void TR_FlowArmIntroSkip(const char[] source)
{
    if (g_bIntroSkipArmed || g_bIntroFinished || g_bWipeMapTransition || g_bRoundEnded)
    {
        return;
    }
    if (!TR_IsMapRunning() || !TR_FlowIsIntroAllowed())
    {
        return;
    }
    if (TR_FlowIsFinaleMap() || TR_FlowIsFinaleEscaping())
    {
        return;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D_HasAnySurvivorLeftSafeArea") == FeatureStatus_Available
        && L4D_HasAnySurvivorLeftSafeArea())
    {
        return;
    }
    bool firstMap = TR_FlowIsFirstCampaignMap();
    bool inIntro = TR_FlowIsCurrentlyInIntro();
    if (!firstMap && !inIntro)
    {
        return;
    }
    if (!TR_FlowHasIntroCamera() && !inIntro)
    {
        return;
    }

    g_bIntroSkipArmed = true;
    g_fIntroDetectedAt = GetGameTime();
    TR_Log("开场跳过：检测到开场过场（来源=%s firstMap=%d inIntro=%d），安排受控跳过",
        source, firstMap ? 1 : 0, inIntro ? 1 : 0);

    for (int i = 0; i < TR_INTRO_RETRY_COUNT; i++)
    {
        g_hIntroTimers[i] = CreateTimer(g_fIntroRetryOffsets[i], Timer_FlowSkipIntro, i, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public void Event_FlowIntroNoDraw(Event event, const char[] name, bool dontBroadcast)
{
    TR_FlowArmIntroSkip("gameinstructor_nodraw");
}

public void Event_FlowRoundPostNav(Event event, const char[] name, bool dontBroadcast)
{
    if (TR_FlowIsCurrentlyInIntro())
    {
        TR_FlowArmIntroSkip("round_start_post_nav");
    }
}

public void L4D_OnFinishIntro()
{
    if (!g_bIntroFinished)
    {
        g_bIntroFinished = true;
        if (g_bIntroTriggeredThisRound && g_fIntroDetectedAt > 0.0)
        {
            g_fIntroLastElapsed = GetGameTime() - g_fIntroDetectedAt;
            TR_Log("开场跳过完成：L4D_OnFinishIntro 已确认，耗时 %.2f 秒", g_fIntroLastElapsed);
        }
    }
    TR_FlowStopIntroTimers();
}

public Action Timer_FlowSkipIntro(Handle timer, any slot)
{
    if (slot >= 0 && slot < TR_INTRO_RETRY_COUNT && g_hIntroTimers[slot] == timer)
    {
        g_hIntroTimers[slot] = null;
    }
    if (g_bIntroFinished || g_bWipeMapTransition || g_bRoundEnded || !TR_IsMapRunning() || !TR_FlowIsIntroAllowed())
    {
        TR_FlowStopIntroTimers();
        return Plugin_Stop;
    }
    if (TR_FlowIsFinaleMap() || TR_FlowIsFinaleEscaping())
    {
        TR_FlowStopIntroTimers();
        return Plugin_Stop;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D_HasAnySurvivorLeftSafeArea") == FeatureStatus_Available
        && L4D_HasAnySurvivorLeftSafeArea())
    {
        g_bIntroFinished = true;
        TR_FlowStopIntroTimers();
        return Plugin_Stop;
    }

    bool hasIntroNative = GetFeatureStatus(FeatureType_Native, "L4D_IsInIntro") == FeatureStatus_Available;
    bool inIntro = hasIntroNative ? (L4D_IsInIntro() != 0) : false;
    if (hasIntroNative && !inIntro && g_bIntroTriggeredThisRound)
    {
        g_bIntroFinished = true;
        TR_FlowStopIntroTimers();
        return Plugin_Stop;
    }

    int director = FindEntityByClassname(-1, "info_director");
    if (director == INVALID_ENT_REFERENCE)
    {
        // 无可靠 info_director 时保持安全回退。
        return Plugin_Stop;
    }

    char directorName[64];
    GetEntPropString(director, Prop_Data, "m_iName", directorName, sizeof(directorName));

    int touchedCameras = 0;
    bool firedViaCamera = false;
    char outputBuf[160];
    for (int kind = 0; kind < 2; kind++)
    {
        int kindCount = 0;
        int cam = INVALID_ENT_REFERENCE;
        while ((cam = FindEntityByClassname(cam, kind == 0 ? "point_viewcontrol_survivor" : "point_viewcontrol_multiplayer")) != INVALID_ENT_REFERENCE)
        {
            touchedCameras++;
            kindCount++;
            if (directorName[0] != '\0')
            {
                if (!g_bIntroOutputWired[kind])
                {
                    Format(outputBuf, sizeof(outputBuf), "OnUser1 %s:ReleaseSurvivorPositions::0:-1", directorName);
                    SetVariantString(outputBuf);
                    AcceptEntityInput(cam, "AddOutput");

                    Format(outputBuf, sizeof(outputBuf), "OnUser1 %s:FinishIntro::0:-1", directorName);
                    SetVariantString(outputBuf);
                    AcceptEntityInput(cam, "AddOutput");
                }
                AcceptEntityInput(cam, "FireUser1");
                firedViaCamera = true;
            }
            // 不 Kill 镜头实体，通过 StartMovement 推进原版镜头完成并保留地图 I/O（开门/传送/初始化）。
            SetVariantString("!self");
            AcceptEntityInput(cam, "StartMovement");
        }
        if (kindCount > 0)
        {
            g_bIntroOutputWired[kind] = true;
        }
    }

    if (touchedCameras == 0 && !inIntro)
    {
        // 本关卡无可靠开场镜头且引擎未处于开场态，安全回退不做任何事。
        return Plugin_Stop;
    }

    // 仅当未能通过已命名 info_director 的相机 OnUser1 链路触发时，再直接向 info_director 触发收尾输入，避免同帧重复触发。
    if (!firedViaCamera)
    {
        AcceptEntityInput(director, "ReleaseSurvivorPositions");
        AcceptEntityInput(director, "FinishIntro");
    }

    if (!g_bIntroTriggeredThisRound)
    {
        g_bIntroTriggeredThisRound = true;
        g_iStatIntroSkipped++;
        TR_LogEvent("开场过场已跳过：相机实体=%d inIntro=%d 地图=%s", touchedCameras, inIntro ? 1 : 0, g_sMap);
    }

    if (!g_bIntroFaded)
    {
        g_bIntroFaded = true;
        TR_SendFadeToHumans(0.45, 0.0, TR_FFADE_IN | TR_FFADE_PURGE, 0, 0, 0, 255);
    }

    if (hasIntroNative && L4D_IsInIntro() == 0)
    {
        g_bIntroFinished = true;
        TR_FlowStopIntroTimers();
    }
    return Plugin_Stop;
}

// ---------------------------------------------------------------- 模块三：缩短合作团灭结束演出与等待
bool TR_WipeDelayValid(float delay)
{
    return TR_WipeFinite(delay) && delay >= TR_WIPE_MIN_DELAY && delay < TR_WIPE_VANILLA_DELAY - 0.05;
}

void TR_WipeResult(const char[] reason)
{
    strcopy(g_sWipeLastResult, sizeof(g_sWipeLastResult), reason);
}

void TR_WipeEvaluate()
{
    if (!TR_IsMapRunning()) { TR_WipeResult("地图未就绪"); return; }
    if (!TR_FeatureEnabled()) { TR_WipeResult("总开关关闭"); return; }
    if (g_iWipeEventScope <= 0) { TR_WipeResult("团灭开关关闭"); return; }
    if (g_iWipeEventScope > 2) { TR_WipeResult("团灭范围无效"); return; }
    if (g_iWipeEventScope == 1 && !TR_IsTankRunMode()) { TR_WipeResult("仅限 Tank Run"); return; }
    if (g_bWipeEventTransition) { TR_WipeResult("过图中"); return; }
    if (g_bWipeEventLeaving) { TR_WipeResult("终局载具离开"); return; }
    if (!g_bWipeTiming) { TR_WipeResult("事件时钟异常"); return; }
    if (g_bWipeEventAfk) { TR_WipeResult("挂机转旁观保护期"); return; }
    if (g_iWipeHumans == 0) { TR_WipeResult("队2无真人"); return; }
    if (g_iWipeStandingHumans > 0) { TR_WipeResult("真人仍站立"); return; }
    if (g_iWipeStandingBots > 0) { TR_WipeResult("Bot 仍站立"); return; }
    float target = g_fWipeEventDelay;
    if (!TR_WipeDelayValid(target)) { TR_WipeResult("目标时间无效或接近原版"); return; }

    Address director;
    bool ready = TR_WipeProbe(director);
    if (ready)
    {
        bool coop = TR_FlowIsFastWipeAllowed();
        ready = TR_WipeStillReady(director);
        if (ready)
        {
            if (!coop) { TR_WipeResult("非合作模式"); return; }
            g_iWipeEventEscape = L4D_IsFinaleEscapeInProgress() ? 1 : 0;
            if (g_iWipeEventEscape == 1) { TR_WipeResult("终局逃脱中"); return; }
        }
    }
    if (!ready || !TR_WipeStillReady(director))
    {
        g_iStatWipeFallbacks++;
        Format(g_sWipeLastResult, sizeof(g_sWipeLastResult), "未读计时器（%s）", g_sWipeGate);
        return;
    }

    Address durationAddr = director + view_as<Address>(TR_WIPE_TIMER_OFFSET + 4);
    Address timestampAddr = director + view_as<Address>(TR_WIPE_TIMER_OFFSET + 8);
    float now = GetGameTime();
    if (!TR_WipeFinite(now) || now < g_fWipeTriggeredAt) { TR_WipeResult("读前时钟异常"); return; }
    float duration = view_as<float>(LoadFromAddress(durationAddr, NumberType_Int32));
    g_iWipeReads++;
    g_iWipeEventReads++;
    float timestamp = view_as<float>(LoadFromAddress(timestampAddr, NumberType_Int32));
    g_iWipeReads++;
    g_iWipeEventReads++;
    float remaining = timestamp - now;
    if (!TR_WipeFinite(duration) || !TR_WipeFinite(remaining)
        || !(FloatAbs(duration - TR_WIPE_VANILLA_DELAY) <= 0.25 && remaining >= 5.5 && remaining <= 7.5))
    {
        g_iStatWipeFallbacks++;
        TR_WipeResult("计时器数值校验失败，未写");
        if (TR_WipeFinite(duration) && TR_WipeFinite(remaining))
            TR_Log("团灭计时器校验失败，时长 %.3f 秒，剩余 %.3f 秒", duration, remaining);
        return;
    }
    g_fWipeEventRemaining = remaining;
    // 时间戳也要严格提前，避免单精度舍入吞掉缩短量。
    float deadline = now + target;
    if (!(target < remaining && deadline > now && deadline < timestamp))
    {
        TR_WipeResult("目标未早于实际截止，未写");
        return;
    }

    // 两次存储不原子。首写前即锁定本回合，不因读回失败补写或盲目回滚。
    g_bWipeWriteAttempted = true;
    g_iWipeShortened = -1;
    TR_WipeResult("已尝试写入，结果未知");
    strcopy(g_sWipeReadback, sizeof(g_sWipeReadback), "未完成");
    StoreToAddress(durationAddr, view_as<int>(target), NumberType_Int32, false);
    g_iWipeWrites++;
    g_iWipeEventWrites++;
    StoreToAddress(timestampAddr, view_as<int>(deadline), NumberType_Int32, false);
    g_iWipeWrites++;
    g_iWipeEventWrites++;
    int durationBits = LoadFromAddress(durationAddr, NumberType_Int32);
    g_iWipeReads++;
    g_iWipeEventReads++;
    int deadlineBits = LoadFromAddress(timestampAddr, NumberType_Int32);
    g_iWipeReads++;
    g_iWipeEventReads++;
    bool durationOk = durationBits == view_as<int>(target);
    bool deadlineOk = deadlineBits == view_as<int>(deadline);
    if (!durationOk || !deadlineOk)
    {
        strcopy(g_sWipeReadback, sizeof(g_sWipeReadback), durationOk ? "仅时长匹配" : (deadlineOk ? "仅截止匹配" : "两项不符"));
        TR_WipeResult("读回异常，可能部分写入，本轮停止");
        return;
    }
    strcopy(g_sWipeReadback, sizeof(g_sWipeReadback), "两项匹配");
    g_iWipeShortened = 1;
    g_bWipeFastPending = true;
    g_iStatWipeAccelerated++;
    TR_WipeResult("计时器已缩短，重开耗时另计");
    g_iWipeFade = -1;
    if (TR_SendFadeToHumans(target * 0.85, 0.50, TR_FFADE_OUT | TR_FFADE_STAYOUT | TR_FFADE_PURGE, 0, 0, 0, 255))
        g_iWipeFade = 1;
}

public void Event_FlowMissionLost(Event event, const char[] name, bool dontBroadcast)
{
    g_iWipeEvents++;
    g_iWipeRoundEvents++;
    if (g_bWipeWriteAttempted)
    {
        g_iWipeDuplicates++;
        return;
    }

    g_iWipeEventId = g_iWipeEvents;
    g_iWipeEventRound = g_iWipeRound;
    g_iWipeDuplicates = 0;
    float at = GetGameTime();
    TR_GetMode(g_sWipeEventMode, sizeof(g_sWipeEventMode));
    g_iWipeEventScope = g_cvFastWipe != null ? g_cvFastWipe.IntValue : 0;
    g_fWipeEventDelay = g_cvWipeDelay != null ? g_cvWipeDelay.FloatValue : -1.0;
    if (!TR_WipeFinite(g_fWipeEventDelay)) g_fWipeEventDelay = -1.0;
    g_fWipeLastElapsed = -1.0;
    g_fWipeEventRemaining = -1.0;
    g_iWipeFade = 0;
    g_iWipeEventEscape = -1;
    g_iWipeShortened = 0;
    strcopy(g_sWipeReadback, sizeof(g_sWipeReadback), "未写");
    g_bWipeEventTransition = g_bWipeMapTransition;
    g_bWipeEventLeaving = g_bWipeFinaleLeaving;
    g_bWipeEventAfk = at < g_fFlowSuppressWipeUntil;
    g_bWipeTiming = TR_WipeFinite(at) && at >= 0.0 && !g_bWipeEventTransition && !g_bWipeEventLeaving && TR_IsMapRunning();
    g_fWipeTriggeredAt = g_bWipeTiming ? at : 0.0;
    g_iWipeEventReads = g_iWipeEventWrites = 0;
    TR_WipeResult("事件核查未完成");
    TR_WipeCountSurvivors();
    TR_WipeEvaluate();
    TR_Log("团灭 #%d 回合 %d：%s，读写 %d/%d，%s，淡出 %d", g_iWipeEventId, g_iWipeEventRound,
        g_sWipeLastResult, g_iWipeEventReads, g_iWipeEventWrites, g_sWipeReadback, g_iWipeFade);
}
