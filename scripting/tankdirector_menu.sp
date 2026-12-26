// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

#pragma semicolon 1
#pragma newdecls required
#pragma dynamic 8192 // Fixed 32 KiB stack/heap budget across spcomp processes.

// Tank Run 综合控制中心（Tank Run Control Center）
// 统一入口：复用原有 !tank 菜单与命令，扩展为 M01–M11 控制模块。
// 主要使用公开接口。禁拳可另装同构建的原生武器入口钩子。

#if !defined TR_DIRECT && !defined TR_STANDALONE
 #define TR_STANDARD
#endif
#if defined TR_DIRECT && defined TR_STANDALONE
 #error Select only one profile
#endif
#include "tankrun/tr_version.inc"
#include "tankrun/tr_core.inc"
#include "tankrun/tr_tank.inc"
#include "tankrun/tr_lead_spawn.inc"
#undef REQUIRE_EXTENSIONS
#include <dhooks>
#define REQUIRE_EXTENSIONS
#include "tankrun/tr_attacks.inc"
#include "tankrun/tr_rock.inc"
#include "tankrun/tr_profiles.inc"
#include "tankrun/tr_flow.inc"
#include "tankrun/tr_v23_rules.inc"
#include "tankrun/tr_bait_punch.inc"
#include "tankrun/tr_rock_glow.inc"
#define TR_EMBEDDED_HUMAN_SEATS
#include "tankrun_human_seats.sp"
#undef TR_EMBEDDED_HUMAN_SEATS
#include "tankrun/tr_status.inc"
#include "tankrun/tr306.inc"
#include "tankrun/tr_menu.inc"
#include "tankrun/tr_diag.inc"
#define TR_EMBEDDED_CAPACITY
#include "tankrun_capacity.sp"
#undef TR_EMBEDDED_CAPACITY
#include "tankrun/tr_bait_rock.inc"
#include "tankrun/tr_rock_pair.inc"
#include "tankrun/tr_rock_marks.inc"

public Plugin myinfo =
{
#if defined TR_LAB_244
    name = "LAB ONLY 244 - Tank Run bot validation",
#else
 #if defined TR_DIRECT
    name = "Tank Run Direct 255",
 #elseif defined TR_STANDALONE
    name = "Tank Run Standalone 255",
 #else
    name = "Tank Run Standard",
 #endif
#endif
    author = "Tank Run Project",
    description = "AI Tank control center with Chinese in-game menus (M01-M11)",
    version = TR_VERSION,
    url = ""
};

Handle g_hScanTimer = null;
Handle g_hProbeTimer = null;
bool g_bLateLoad = false;

#include "tankrun/listen.inc"

int TR49_RoundId()
{
    return g_TR263Round;
}

public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlen)
{
    if (!TR_LocalProfile())
    {
        strcopy(error, maxlen, "Tank Run: profile mismatch");
        return APLRes_Failure;
    }
    if (LibraryExists("tankrun_human_seats_embedded"))
    {
        strcopy(error, maxlen, "Existing control center. Remove duplicates and cold restart.");
        return APLRes_Failure;
    }
    g_bLateLoad = late;
    MarkNativeAsOptional("L4D2_IsGenericCooperativeMode");
    MarkNativeAsOptional("L4D_IsFirstMapInScenario");
    MarkNativeAsOptional("L4D_IsMissionFinalMap");
    MarkNativeAsOptional("L4D_IsFinaleEscapeInProgress");
    MarkNativeAsOptional("L4D_IsInIntro");
    MarkNativeAsOptional("L4D_GetPointer");
    MarkNativeAsOptional("L4D_GetServerOS");
    MarkNativeAsOptional("L4D2_GetScriptValueInt");
    return APLRes_Success;
}

bool TR251_HasMap()
{
    return g_TR251Active;
}

public void OnAllPluginsLoaded()
{
    TC_CheckConflict();
    HS_CheckPluginConflict();
    TR_V23Rules_OnAllPluginsLoaded();
    TR_Bait_OnAllPluginsLoaded();
    TR_Glow_OnAllPluginsLoaded();
}

public void OnLibraryAdded(const char[] name)
{
    TC_CheckConflict();
    HS_CheckPluginConflict();
}

public void OnLibraryRemoved(const char[] name)
{
    if (StrEqual(name, "left4dhooks"))
    {
        TR_WipeColdReject("Left4DHooks 已撤销，恢复后冷启");
        HS_Suspend();
        TC_Suspend();
        g_bFrontReplacement = false;
        TR_BaitRockClearAllDeferredKicks();
    }
    TC_CheckConflict();
    HS_CheckPluginConflict();
}

// ---------------------------------------------------------------- 生命周期
public void OnPluginStart()
{
    if (!TR251_Sync()) return;
    if (GetEngineVersion() != Engine_Left4Dead2)
    {
        SetFailState("Tank Run 综合控制中心仅支持 Left 4 Dead 2");
        return;
    }

    if (LibraryExists("tankrun_human_seats_embedded") || !TR_HasNative("L4D_GetServerOS")
        || !TR_HasNative("L4D2_SpawnTank"))
    {
        SetFailState("TR251e stage=start duplicate control center or missing Left4DHooks natives");
        return;
    }
    RegPluginLibrary("tankrun_human_seats_embedded");
    PrintToServer("[TankRun] main stage=start synced=%d", MaxClients);
    BuildPath(Path_SM, g_sLogPath, sizeof(g_sLogPath), "logs/tankrun_control.log");
    BuildPath(Path_SM, g_sSettingsPath, sizeof(g_sSettingsPath), "configs/tankrun_control_settings.cfg");
    BuildPath(Path_SM, g_sOriginalsPath, sizeof(g_sOriginalsPath), "configs/tankrun_control_originals.cfg");
    strcopy(g_sPresetDir, sizeof(g_sPresetDir), "configs");

    TR_CreateConVars();
    HS_OnPluginStart();
    TR_FlowOnPluginStart();
    TR_V23Rules_OnPluginStart();
    TR_Bait_OnPluginStart();
    TR_Glow_OnPluginStart();
    TR_BaitRockStart();
    TC_CreateSwitch();
    TR_RegisterParams();
    TR_BindConVars();
    TR_InitSession();
    TR_InitOwners();
    TR_Originals(0);
    TR_RegisterCommands();
    TR_HookEvents();
    TR_InstallFirstRockClawGate();
    TR_PairStart();
    TC_OnPluginStart();
    g_cvPlayerLimit.AddChangeHook(HS_OnSeatPlanChanged);
    g_HS_Enabled.AddChangeHook(HS_OnSeatPlanChanged);
    g_TCEnabled.AddChangeHook(HS_OnSeatPlanChanged);
    g_cvEnabled.AddChangeHook(HS_OnSeatPlanChanged);
    ConVar admission = FindConVar("sv_maxplayers");
    if (admission != null) admission.AddChangeHook(HS_OnSeatPlanChanged);
    if (g_bLateLoad && TR_IsMapRunning())
    {
        HS_StartMap();
    }

    if (TR_IsMapRunning())
    {
        if (g_bLateLoad) TR_PairMapStart();
        TR_PrecacheSpawnSound();
    }
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i))
        {
            TR_AttachDamage(i);
            SDKHook(i, SDKHook_PostThinkPost, TR_PostThinkRockView);
            TR_ClearRockMotion(i);
            TR_ClearSpawnSoundClient(i);
        }
    }
    TR_MarkExistingTanksSpawnSoundDone();

    TR_CheckMissingConVars();
    TR_Log("插件已加载 v%s：注册参数 %d 项，日志 %s", TR_VERSION, g_iParamCount, g_sLogPath);

    // 普通依赖探测：只读原生/扩展状态，不创建实体，可在无地图时安全执行。
    TR_ProbeLibraries();
    if (g_sVStatus[0] == '\0')
    {
        strcopy(g_sVStatus, sizeof(g_sVStatus), "尚未探测（等待地图运行/OnConfigsExecuted）");
    }
    TR_LogLibraries();

    // 运行态探测（会创建 logic_script）一律推迟：冷启动交给 OnMapStart/OnConfigsExecuted，
    // 热加载时由 TR_ScheduleRuntimeProbe 在实体系统就绪后延迟 2 秒执行。
    TR_EnsureScanTimer();
    TR_EnsureAutoTimer();
    TR_ScheduleRuntimeProbe("插件加载");
}

void TR_LogLibraries()
{
    TR_Log("依赖探测（静态）：Left4DHooks=%s SDKHooks=%s 地图运行=%s",
        g_bLeft4D ? "可用" : "不可用",
        g_bSdkHooks ? "可用" : "不可用",
        TR_IsMapRunning() ? "是" : "否");
}

// 扫描定时器唯一入口：已存在时不重复创建，地图未就绪时不启动。
void TR_EnsureScanTimer()
{
    if (g_hScanTimer != null || !TR_IsMapRunning())
    {
        return;
    }
    g_hScanTimer = CreateTimer(0.25, Timer_Scan, 0, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

// 运行态探测排队：同一时间只允许一个延迟探测；地图未就绪则直接跳过，
// 等 OnMapStart / OnConfigsExecuted 再次安排。
void TR_ScheduleRuntimeProbe(const char[] reason)
{
    if (g_hProbeTimer != null)
    {
        return;
    }
    if (!TR_IsMapRunning())
    {
        TR_Log("运行态探测推迟：地图/实体系统未就绪（%s）", reason);
        return;
    }
    g_hProbeTimer = CreateTimer(2.0, Timer_RuntimeProbe, 0, TIMER_FLAG_NO_MAPCHANGE);
    TR_Log("已安排运行态探测（%s）：2 秒后执行，不创建提前实体", reason);
}

void TR_HookEvents()
{
    HookEvent("player_spawn", TR_MenuSpawn, EventHookMode_Post);
    HookEvent("tank_spawn", Event_TankSpawn, EventHookMode_Post);
    HookEvent("player_death", Event_PlayerDeath, EventHookMode_Post);
    HookEvent("round_start", Event_RoundStart, EventHookMode_Post);
    HookEvent("round_end", Event_RoundEnd, EventHookMode_Post);
    HookEvent("mission_lost", Event_RoundEnd, EventHookMode_Post);
    HookEvent("map_transition", Event_RoundEnd, EventHookMode_Post);
    HookEvent("finale_vehicle_leaving", Event_RoundEnd, EventHookMode_Post);
    HookEvent("player_hurt", Event_PlayerHurt, EventHookMode_Post);
    HookEventEx("player_team", Event_PlayerTeam, EventHookMode_Post);
    HookEventEx("player_bot_replace", Event_PlayerBotReplace, EventHookMode_Post);
    HookEventEx("bot_player_replace", Event_BotPlayerReplace, EventHookMode_Post);
}

void TR_CheckMissingConVars()
{
    char missing[512];
    missing[0] = '\0';
    int count = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_ENGINE && g_ParamCVar[i] == null)
        {
            count++;
            if (strlen(missing) < 380)
            {
                StrCat(missing, sizeof(missing), g_sParamName[i]);
                StrCat(missing, sizeof(missing), " ");
            }
        }
    }
    if (count > 0)
    {
        TR_Log("以下 %d 个引擎 ConVar 在本构建未注册，菜单中标记为不可用：%s", count, missing);
        PrintToServer("%s Notice: %d engine params missing in this build (see %s)", TR_TAG, count, g_sLogPath);
    }
}

public void OnPluginEnd()
{
    TR306_CloseMap();
    TR_EndBatch("unload");
    TR_ExpireMenus();
    if (g_hFirstRockClawGate != null)
    {
        g_hFirstRockClawGate.Disable(Hook_Pre, TR_DetourFirstRockClaw);
        delete g_hFirstRockClawGate;
    }
    TR_StopTimers();
    TR_RestoreScriptThink();
    TR_ClearLeadSpawnNavCache();
    TR_V23Rules_OnPluginEnd();
    TR_BaitRockClearAllDeferredKicks();
    TR_BaitRockReset();
    TR_Bait_OnPluginEnd();
    TR_PairResetRound();
    TR_Glow_OnPluginEnd();
    TR_FlowOnPluginEnd();
    HS_OnPluginEnd();
    TC_OnPluginEnd();
    TR_Log("插件已卸载（自动生成定时器、脚本接管、v2.3 规则与代理、席位与流程模块已恢复）");
}

public void OnMapStart()
{
    if (!TR251_Activate()) return;
    PrintToServer("[TankRun] main stage=map actual=%d", MaxClients);
    g_NativeMapEpoch++;
    g_InfectedBlocked = g_InfectedRockBlocked = 0;
    g_PeerHurt = g_SurvivorHurt = g_CounterHurt = 0;
    for (int i = 1; i <= MaxClients; i++)
        if (IsClientInGame(i)) TR_AttachDamage(i);
    TR_ExpireMenus();
    g_bMapEnding = false;
    g_bRoundEnded = false;
    g_bSessionReady = false;
    g_bVValid = false;
    g_bVProbed = false;
    g_bScriptThinkDisabled = false;
    GetCurrentMap(g_sMap, sizeof(g_sMap));
    TR_GetMode(g_sMode, sizeof(g_sMode));
    TR_ResetAllTanks("地图开始");
    TR_ResetRockStats();
    TR_PairMapStart();
    TR_StopTimers();
    TR_PrecacheSpawnSound();
    TR_MarkExistingTanksSpawnSoundDone();
    TR_V23Rules_OnMapStart();
    TR_BaitRockClearAllDeferredKicks();
    TR_BaitRockReset();
    TR_Bait_ResetAll();
    TR_PairResetRound();
    TR_Glow_ClearAll();
    TR_FlowOnMapStart();
    HS_OnMapStart();
    TC_OnMapStart();
    TR_ProbeLibraries();
    TR_EnsureScanTimer();
    TR_EnsureAutoTimer();
    TR_ScheduleRuntimeProbe("地图开始");
    TR_Log("地图开始：%s（模式 %s）", g_sMap, g_sMode);
    TR_LogEvent("地图开始：%s", g_sMap);
}

public void OnMapEnd()
{
    TR306_CloseMap();
    g_TR251Active = false;
    TR_EndBatch("map-end");
    TR_ExpireMenus();
    TR263_RoundState(false);
    g_bMapEnding = true;
    g_PairBeam = 0;
    g_bSessionReady = false;
    g_bSpawnSoundPrecached = false;
    TR_StopTimers();
    TR_ClearLeadSpawnNavCache();
    TR_V23Rules_OnMapEnd();
    TR_BaitRockClearAllDeferredKicks();
    TR_BaitRockReset();
    TR_Bait_ResetAll();
    TR_PairResetRound();
    TR_Glow_ClearAll();
    TR_FlowOnMapEnd();
    HS_OnMapEnd();
    TC_OnMapEnd();
    TR_ResetAllTanks("地图结束");
    TR_LogEvent("地图结束");
}

public void OnConfigsExecuted()
{
#if defined TR_DIRECT
    // Recheck the actual local session and userinfo on every map.
    int tr305Table = FindStringTable("userinfo");
    if (!TR_LocalProfile() || tr305Table < 0 || GetStringTableNumStrings(tr305Table) != 256
        || GetStringTableMaxStrings(tr305Table) != 256)
    {
        SetFailState("TR251e stage=config invalid local profile or userinfo");
        return;
    }
#endif
    if (!TR251_Ready())
    {
        SetFailState("TR251e stage=config capacity unavailable");
        return;
    }
    g_bMapEnding = false;
    TR_GetMode(g_sMode, sizeof(g_sMode));
    GetCurrentMap(g_sMap, sizeof(g_sMap));
    TR_ProbeLibraries();
    TR_ApplySessionConVars();
    TR251_LoadSettings();
    HS_OnConfigsExecuted();
    TR306_OpenMap();
    TR_ReportNativeGate(0);
    TR_LogDifficulty(0, true);
    g_bSessionReady = true;
    TR_V23Rules_OnRuntimeReady("配置执行");
    TR_EnsureScanTimer();
    TR_EnsureAutoTimer();
    TR_ScheduleRuntimeProbe("配置执行");
}

void TR_StopTimers()
{
    if (g_hProbeTimer != null)
    {
        KillTimer(g_hProbeTimer);
        g_hProbeTimer = null;
    }
    if (g_hScanTimer != null)
    {
        KillTimer(g_hScanTimer);
        g_hScanTimer = null;
    }
    TR_ClearAllSpawnSounds();
    g_bAutoRunning = false;
    g_bFrontReplacement = false;
}

public void TR_OnPluginConfigChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (convar == g_cvEnabled) TR_ExpireMenus();
    if (convar == g_cvAiOnly) TR_ExpireMenus(false);
    if (convar == g_cvAutoLimit && !g_bRestoringSession) g_SettingsGeneration++;
    if (convar == g_cvEnabled && !convar.BoolValue)
    {
        TR_ClearAllSpawnSounds(false);
    }
    if ((convar == g_cvEnabled || convar == g_cvRockEnabled) && !convar.BoolValue)
    {
        for (int i = 1; i <= MaxClients; i++) TR_ClearRockMotion(i);
    }
    if (convar == g_cvAutoDouble && !g_bRestoringSession && !g_FirstEdit
        && (StrEqual(newValue, "0") || StrEqual(newValue, "1")))
        g_cvBatch.SetInt(convar.BoolValue ? 2 : 1);
    if (!g_bSessionReady || g_bRestoringSession) return;
    if (convar == g_cvFirstRock) TR_FirstExternal(oldValue, newValue);
    for (int i = 0; i < TR_SESSION_EXTRA; i++)
    {
        if (g_ExtraConfig[i] == convar)
        {
            float flag;
            if (TR_Number(newValue, flag, true) && (flag == 0.0 || flag == 1.0)
                && convar.IntValue == RoundToNearest(flag))
                g_ExtraSession[i].SetString(flag == 1.0 ? "1" : "0");
            else TR_Log("无效的会话开关值，保留上次记录");
            if (convar == g_cvEnabled)
            {
                if (g_cvEnabled.BoolValue) TR_ScheduleRuntimeProbe("重新启用功能");
                else TR_RestoreScriptThink();
                TR_EnsureAutoTimer();
            }
            return;
        }
    }
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] != TRK_PLUGIN || g_ParamCVar[i] != convar) continue;
        float value, parsed;
        if (TR_Number(newValue, parsed, g_bParamInt[i]) && TR_ValidValue(i, parsed)
            && TR_ParamRead(i, value) && TR_ValidValue(i, value)
            && (!g_bParamInt[i] || parsed == value))
            TR_RememberParam(i, value);
        else TR_Log("会话忽略无效参数 %s，保留上次记录", g_sParamName[i]);
        break;
    }
    if (convar == g_cvAutoInterval) g_fAutoSpawnNext = GetGameTime() + g_cvAutoInterval.FloatValue;
    if (convar == g_cvAutoSpawn)
    {
        TR_EnsureAutoTimer();
    }
}

public void OnClientPutInServer(int client)
{
    TR_CancelRetirement(client);
    g_KickSerial[client] = 0;
    TR_MenuNewLife(client);
    TR_AttachDamage(client);
    SDKHook(client, SDKHook_PostThinkPost, TR_PostThinkRockView);
    TR_Bait_EnsureClientDamageHooks(client);
    TR_V23Rules_OnClientPutInServer(client);
    TR_ClearRockMotion(client);
    TR_ClearSpawnSoundClient(client);
    if (!IsFakeClient(client))
    {
        TR_LogEvent("玩家进入服务器 #%d", client);
    }
}

public void OnClientPostAdminCheck(int client)
{
    TR_MenuNewLife(client);
    HS_OnClientPostAdminCheck(client);
}

public void OnClientDisconnect(int client)
{
    TR263_Forget(client);
    TR_BatchDisconnect(client);
    if (g_KickSerial[client] && g_KickSerial[client] == GetClientSerial(client))
    {
        g_KickDisconnects++;
        TR_LogEvent("死亡 AI 断开 userid=%d serial=%d", GetClientUserId(client), g_KickSerial[client]);
    }
    g_KickSerial[client] = 0;
    TR_MenuNewLife(client);
    HS_OnClientDisconnect(client);
    TR_V23Rules_OnClientDisconnect(client);
    TR_ClearSpawnSoundSuppressUid(GetClientUserId(client));
    TR_Glow_OnClientGoneOrDead(client);
    TR_BaitRockOnClientDisconnect(client);
    TR_Bait_ResetNativeTank(client);
    TR_ResetTank(client, "玩家断开连接");
    TR_ClearSpawnSoundClient(client);
}

// ---------------------------------------------------------------- 周期扫描
public Action Timer_Scan(Handle timer)
{
    TC_CheckConflict();
    TR_BaitRockPollDeferredKicks();
    if (!TR_FeatureEnabled())
    {
        return Plugin_Continue;
    }
    TR_SyncTanks();
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!g_bTankTracked[i] || !TR_IsAiTank(i))
        {
            continue;
        }
        TR_UpdateFirstContact(i);
    }
    TR_UpdateRockWindows();
    int liveAi = TR_CountTanks(true);
    if (liveAi > g_iPeakLiveAiTanks) g_iPeakLiveAiTanks = liveAi;
    TR_PollFrontPhase();
    TR_PruneInputs();
    return Plugin_Continue;
}

public Action Timer_RuntimeProbe(Handle timer)
{
    g_hProbeTimer = null;
    // 换图/退出过程中可能已不在地图内，直接结束，绝不在无地图时创建实体。
    if (!TR_IsMapRunning())
    {
        TR_Log("运行态探测取消：地图/实体系统已不可用");
        return Plugin_Continue;
    }
    // 地图确认就绪后再兜底确保定时器存在（冷启动时 OnMapStart 可能早于实体系统就绪）。
    TR_ApplySessionConVars();
    g_bSessionReady = true;
    TR_EnsureScanTimer();
    if (TR_ProbeRuntime()) TR_ApplySessionScript();
    TR_V23Rules_OnRuntimeReady("运行态探测");
    TR_EnsureAutoTimer();
    // Keep the health of ongoing fights during round transitions and hot reloads.
    bool playerOnline = false;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientConnected(i) && !IsFakeClient(i))
        {
            playerOnline = true;
            break;
        }
    }
    if (!playerOnline) TR_ApplyHealthToAll("运行态探测后应用");
    TR_ApplySpeedToAll();
    return Plugin_Continue;
}

public Action Timer_ApplyHealthLate(Handle timer, any userid)
{
    int client = GetClientOfUserId(userid);
    if (client <= 0 || !TR_IsAiTank(client))
    {
        return Plugin_Continue;
    }
    TR_ApplyHealthPolicy(client, "生成后延迟应用");
    return Plugin_Continue;
}

// ---------------------------------------------------------------- 事件
void TR_HandleTankSpawnEvent(int client, const char[] reason)
{
    if (!TR_IsTankClient(client))
    {
        return;
    }
    int userid = GetClientUserId(client);
    if (!IsFakeClient(client) && g_cvAiOnly.BoolValue)
    {
        TR_ConsumeSpawnSoundSuppressed(userid);
        TR_LogEvent("玩家控制的 Tank 生成 #%d：按配置不介入", client);
        return;
    }
    bool isNewBirth = TR_TrackTank(client, reason, true);
    bool suppressed = isNewBirth && TR_ConsumeSpawnSoundSuppressed(userid);
    if (isNewBirth && !suppressed && TR_FeatureEnabled())
    {
        TR_NotifyTankSpawnSound();
    }
    if (TR_IsAiTank(client))
    {
        int liveAi = TR_CountTanks(true);
        if (liveAi > g_iPeakLiveAiTanks) g_iPeakLiveAiTanks = liveAi;
        TR_LogEvent("Tank 出生：userid=%d 当前存活 AI Tank=%d", userid, liveAi);
        CreateTimer(0.2, Timer_ApplyHealthLate, userid, TIMER_FLAG_NO_MAPCHANGE);
    }
}

public void Event_PlayerTeam(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    int client = GetClientOfUserId(event.GetInt("userid"));
    int oldTeam = event.GetInt("oldteam");
    int newTeam = event.GetInt("team");
    if (client > 0 && client <= MaxClients && oldTeam != newTeam)
    {
        TR_MenuNewLife(client);
        if (oldTeam == 2 || oldTeam == 3)
        {
            TR_Glow_OnClientGoneOrDead(client);
        }
        if (oldTeam == 3 && newTeam != 3)
        {
            TR_Bait_ResetNativeTank(client);
        }
    }
}

public void Event_PlayerBotReplace(Event event, const char[] name, bool dontBroadcast)
{
    int playerUid = event.GetInt("player");
    int botUid = event.GetInt("bot");
    int player = GetClientOfUserId(playerUid);
    int bot = GetClientOfUserId(botUid);
    TR_MenuNewLife(player);
    TR_BaitRockNewLife(player);
    TR_MenuNewLife(bot);
    TR_BaitRockNewLife(bot);
    if (TR_IsTankClientOrTracked(player, playerUid) || TR_IsTankClientOrTracked(bot, botUid))
    {
        TR_SuppressTankTakeoverSound(botUid);
        if (player > 0) TR_Glow_EndNativeThrow(player);
        if (bot > 0) TR_Glow_EndNativeThrow(bot);
    }
    else if (player > 0 && player <= MaxClients)
    {
        TR_Glow_OnClientGoneOrDead(player);
    }
}

public void Event_BotPlayerReplace(Event event, const char[] name, bool dontBroadcast)
{
    int botUid = event.GetInt("bot");
    int playerUid = event.GetInt("player");
    int bot = GetClientOfUserId(botUid);
    int player = GetClientOfUserId(playerUid);
    TR_MenuNewLife(player);
    TR_BaitRockNewLife(player);
    TR_MenuNewLife(bot);
    TR_BaitRockNewLife(bot);
    if (TR_IsTankClientOrTracked(bot, botUid) || TR_IsTankClientOrTracked(player, playerUid))
    {
        TR_SuppressTankTakeoverSound(playerUid);
        if (bot > 0) TR_Glow_EndNativeThrow(bot);
        if (player > 0) TR_Glow_EndNativeThrow(player);
    }
    else if (bot > 0 && bot <= MaxClients)
    {
        TR_Glow_OnClientGoneOrDead(bot);
    }
}

public void L4D_OnReplaceTank(int tank, int newtank)
{
    TR_MenuNewLife(tank);
    TR_BaitRockNewLife(tank);
    TR_MenuNewLife(newtank);
    TR_BaitRockNewLife(newtank);
    if (tank > 0 && tank <= MaxClients)
    {
        TR_Glow_EndNativeThrow(tank);
    }
    if (newtank > 0 && newtank <= MaxClients && IsClientInGame(newtank))
    {
        TR_SuppressTankTakeoverSound(GetClientUserId(newtank));
        TR_Glow_EndNativeThrow(newtank);
    }
}

public void TR_FrameVerifyTankSpawn(DataPack pack)
{
    pack.Reset();
    int userid = pack.ReadCell();
    int sessionGen = pack.ReadCell();
    int serial = pack.ReadCell();
    int life = pack.ReadCell();
    delete pack;

    if (sessionGen != g_iSpawnSoundSessionGen || g_bMapEnding || g_bRoundEnded)
    {
        return;
    }
    int client = GetClientOfUserId(userid);
    if (client <= 0 || GetClientFromSerial(serial) != client || g_RockClientLife[client] != life
        || !TR_IsTankClient(client))
    {
        return;
    }
    TR_HandleTankSpawnEvent(client, "tank_spawn 延迟复核");
}

public void Event_TankSpawn(Event event, const char[] name, bool dontBroadcast)
{
    int userid = event.GetInt("userid");
    int client = GetClientOfUserId(userid);
    if (client <= 0 || !IsClientInGame(client))
    {
        return;
    }
    TR_MenuNewLife(client);
    TR_CancelRetirement(client);
    if (!TR_IsTankClient(client))
    {
        DataPack pack = new DataPack();
        pack.WriteCell(userid);
        pack.WriteCell(g_iSpawnSoundSessionGen);
        pack.WriteCell(GetClientSerial(client));
        pack.WriteCell(g_RockClientLife[client]);
        RequestFrame(TR_FrameVerifyTankSpawn, pack);
        return;
    }
    TR_HandleTankSpawnEvent(client, "tank_spawn 事件");
}

public void Event_PlayerDeath(Event event, const char[] name, bool dontBroadcast)
{
    int userid = event.GetInt("userid");
    TR_ClearSpawnSoundSuppressUid(userid);
    int client = GetClientOfUserId(userid);
    if (client <= 0 || !IsClientInGame(client))
    {
        return;
    }
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    if (GetClientTeam(client) == 2)
    {
        TR_BaitRockOnGameEventHit(client, attacker, weapon, "player_death");
        TR_Bait_OnSurvivorDeath(client, attacker, weapon);
    }
    TR_Glow_OnClientGoneOrDead(client);
    TR_MenuNewLife(client);
    if (GetClientTeam(client) == 3 && IsFakeClient(client) && GetEntProp(client, Prop_Send, "m_zombieClass") == 8)
        TR_ObserveTankDeath(client);
    TR_BaitRockNewLife(client, true);
    if (GetClientTeam(client) != 3)
    {
        return;
    }
    if (GetEntProp(client, Prop_Send, "m_zombieClass") != 8)
    {
        return;
    }
    TR_LogEvent("Tank 死亡：#%d 投石 %d 次 拳击 %d 次 命中 %d 次", client,
        g_iTankReleaseCount[client], g_iTankSwingCount[client], g_iTankHitCount[client]);
    TR_ResetTank(client, "player_death");
}

public void Event_RoundStart(Event event, const char[] name, bool dontBroadcast)
{
    TR_ExpireMenus();
    TR263_RoundState(false);
    g_bRoundEnded = false;
    g_iPeakLiveAiTanks = 0;
    TR_ClearAllSpawnSounds();
    TR_ResetFrontCycle();
    TR_BaitRockClearAllDeferredKicks();
    TR_BaitRockReset();
    TR_Bait_ResetAll();
    TR_PairResetRound();
    TR_Glow_ClearAll();
    TR_FlowOnRoundStart();
    TR_Audit("event=f49_reset map=%d epoch=%d tick=%d lost=%d left=%d serial=%d phase=%d replace=%d request=%d wait=%d pending=%d accepted=%d confirmed=%d inputs=%d live=%d",
        g_NativeMapEpoch, g_TR263Round, GetGameTickCount(), g_TR263Lost, g_bHumanLeftStart,
        g_ExitSerial, g_bFrontPhaseOpen, g_bFrontReplacement, g_BatchRequested, g_BatchWait,
        g_PendingSerial, g_BatchAccepted, g_BatchSent, g_PendingCount, g_cvAutoLimit.IntValue);
    TR_LogEvent("回合开始");
    g_bVProbed = false;
    TR_V23Rules_OnRuntimeReady("回合开始");
    TR_ScheduleRuntimeProbe("回合开始");
}

public void Event_RoundEnd(Event event, const char[] name, bool dontBroadcast)
{
    TR_ExpireMenus();
    g_bRoundEnded = true;
    if (StrEqual(name, "mission_lost"))
        TR263_RoundState(true);
    TR_EndBatch("round_end");
    g_bFrontReplacement = false;
    TR_ClearAllSpawnSounds();
    TR_BaitRockClearAllDeferredKicks();
    TR_BaitRockReset();
    TR_Bait_ResetAll();
    TR_PairResetRound();
    TR_Glow_ClearAll();
    TR_FlowOnRoundEnd();
    TR_LogEvent("回合结束：清理首石窗口与待判定投石状态");
    for (int i = 1; i <= MaxClients; i++)
    {
        TR_ResetRockTelemetry(i);
        g_bTankRockWindow[i] = false;
        g_bTankFirstRockDone[i] = false;
        g_bTankQuickPulseOff[i] = false;
        g_fTankNextQuickThrowLog[i] = 0.0;
        g_fTankNextQuickLoS[i] = 0.0;
        g_iTankCachedQuickTarget[i] = 0;
        g_fTankRockDeadline[i] = 0.0;
        g_fTankRockHardDeadline[i] = 0.0;
        g_fTankRockAbsoluteDeadline[i] = 0.0;
        g_fTankPendingActivation[i] = 0.0;
        g_iTankRockAttempts[i] = 0;
    }
}

public void Event_PlayerHurt(Event event, const char[] name, bool dontBroadcast)
{
    int attacker = GetClientOfUserId(event.GetInt("attacker"));
    char weapon[64];
    event.GetString("weapon", weapon, sizeof(weapon));
    int victim = GetClientOfUserId(event.GetInt("userid"));
    int damage = event.GetInt("dmg_health");
    if (TR251_Ready() && damage > 0 && attacker != victim && TR_ClientIdentity(attacker) && TR_ClientIdentity(victim))
    {
        int src = GetClientTeam(attacker), dst = GetClientTeam(victim);
        if (src == 3 && dst == 3) g_PeerHurt++;
        if (src == 3 && dst == 2) g_SurvivorHurt++;
        if (src == 2 && dst == 3) g_CounterHurt++;
        if (src == 2 && dst == 3)
            TR_Audit("native_counter tick=%d src_uid=%d dst_uid=%d damage=%d remaining=%d",
                GetGameTickCount(), GetClientUserId(attacker), GetClientUserId(victim), damage, event.GetInt("health"));
    }
    bool isTankRock = StrEqual(weapon, "tank_rock", false);
    bool isLiveAiTank = (attacker > 0 && TR_IsAiTank(attacker));
    bool isRetiredTankRock = isTankRock && (attacker == 0
        || (attacker > 0 && attacker <= MaxClients && IsClientInGame(attacker)
            && GetClientTeam(attacker) == 3 && GetEntProp(attacker, Prop_Send, "m_zombieClass") == 8));
    if (damage <= 0 || (!isLiveAiTank && !isRetiredTankRock))
    {
        return;
    }
    TR_Audit("native_hurt epoch=%d src_uid=%d dst_uid=%d remaining=%d tick=%d serial=%d dst_team=%d damage=%d src=%d dst=%d weapon=%s",
        g_NativeMapEpoch, event.GetInt("attacker"), event.GetInt("userid"), event.GetInt("health"), GetGameTickCount(),
        TR_ClientIdentity(attacker) ? GetClientSerial(attacker) : 0,
        TR_ClientIdentity(victim) ? GetClientTeam(victim) : 0, damage, attacker, victim, weapon);
}

// ---------------------------------------------------------------- 聊天输入
public Action OnClientSayCommand(int client, const char[] command, const char[] sArgs)
{
    if (client <= 0 || client > MaxClients)
    {
        return Plugin_Continue;
    }
    HS_OnClientActivity(client, true);
    if (sArgs[0] == '!' || sArgs[0] == '/')
    {
        return Plugin_Continue;
    }
    if (TR_HandleChatInput(client, sArgs))
    {
        return Plugin_Handled;
    }
    return Plugin_Continue;
}

// ---------------------------------------------------------------- 实体生命周期转发（友伤/仇恨代理/石头结算）
public void OnEntityCreated(int entity, const char[] classname)
{
    TR_PairCreated(entity, classname);
    TR_FF_OnEntityCreated(entity, classname);
}

public void OnEntityDestroyed(int entity)
{
    TR_PairDestroyed(entity);
    TR_FF_OnEntityDestroyed(entity);
    TR_Glow_OnEntityDestroyed(entity);
    TR_BaitRockDestroyed(entity);
    TR_Rock_OnEntityDestroyed(entity);
    TC_CombatOnEntityDestroyed(entity);
}
