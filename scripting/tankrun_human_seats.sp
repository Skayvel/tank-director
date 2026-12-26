// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors
//
// Tank Run 幸存者真人席位管理与挂机转旁观（支持独立编译与主插件内嵌双模）
//
// 设计原则：
// 1. 仅在 Tank Run 合作流程生效，非 Tank Run 自动休眠并恢复 survivor_limit 与 director_afk_timeout。
// 2. 清理空出、未被真人占用/预约的幸存者 Bot；绝不碰感染者、Tank 或容量替身。
// 3. 实证（server.dll 0x1026d5f0 与隔离服验证）：合作团灭判定要求 totalSurvivors != 0 && standingSurvivors == 0；
//    因此在清零前先清理已死亡的无主 Bot，使最后一名真人离队时可精准踢除对应 Bot 归零而不触发误团灭，
//    后续玩家入队或 !jg/!join/jointeam 2 仍可通过 L4D2Direct_AddSurvivorBot 从 0 幸存者正常按需补位。
// 4. 在线真人的 AFK/Idle 替身保护持续至挂机倒计时结束并安全解绑为止；主动普通旁观者不参与挂机计时。
// 5. 托管原生 director_afk_timeout（调高至不小于 tankrun_afk_timeout + 120，而非置 0），
//    既防止原生 45s 自动闲置抢跑，又完整保留玩家手动使用游戏“闲置（go_away_from_keyboard）”功能。
// 6. 还有可玩真人队友时才计时，挂机满阈值后启动仅本人可见的 10 秒倒计时，操作或取回控制立即取消；
//    归零后转入真正旁观、清除 m_humanSpectatorUserID/EntIndex 绑定并精准移除对应 Bot（无确认归属绝不乱踢）。
// 7. 并发加入 FIFO 序列化、满槽含 AFK 预约计入、客户端池上限严格护栏、独立版与内嵌版防冲突自动接管。

#if !defined TR_EMBEDDED_HUMAN_SEATS
#pragma semicolon 1
#pragma newdecls required
#pragma dynamic 8192 // Fixed 32 KiB stack/heap budget across spcomp processes.

#include "tankrun/tr_version.inc"
#include <sourcemod>
#include <sdktools>
#include <left4dhooks>
#endif

#include "tankrun/tr_providers.inc"

#define HS_TEAM_UNASSIGNED 0
#define HS_TEAM_SPECTATOR  1
#define HS_TEAM_SURVIVOR   2
#define HS_EXPANDED_SURVIVORS 8
#define HS_AFK_COUNTDOWN_SECONDS 10
#define HS_AFK_ACTIVE_BUTTONS (IN_ATTACK | IN_ATTACK2 | IN_JUMP | IN_DUCK | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_USE | IN_RELOAD | IN_SPEED | IN_ZOOM)

#if !defined TR_EMBEDDED_HUMAN_SEATS
public Plugin myinfo =
{
    name = "Tank Run Human Survivor Seats",
    author = "Tank Run project",
    description = "Keeps Tank Run survivor seats human-only with safe on-demand bot handoffs and private AFK countdown",
    version = TR_VERSION,
    url = ""
};
#endif

enum struct HS_JoinRequest
{
    int userid;
    int serial;
    int request;
    bool starter;
    int resumeBot;
    float requestedAt;
    float deadline;
}

// player_team can consume the queue entry inside TakeOverBot. Keep proof of
// this one issued takeover independent of both the FIFO and its next user.
enum struct HS_Deployment
{
    int request;
    int userid;
    int serial;
    int botUid;
    int botSerial;
    int initialSlot[2];
    int round;
    int life;
    bool spawned;
    bool accepted;
    bool replaced;
    bool finished;
    float deadline;
}

HS_Deployment g_HS_Deploy[MAXPLAYERS + 1];
int g_HS_Life[MAXPLAYERS + 1];
bool g_HS_Played[MAXPLAYERS + 1];
int g_HS_Round;
int g_HS_NextRequest;
int g_HS_ActiveRequest;

ConVar g_HS_Enabled;
ConVar g_HS_AfkTimeout;
ConVar g_HS_Mode;
ConVar g_HS_SurvivorLimit;
#if defined TR_EMBEDDED_HUMAN_SEATS
ConVar g_HS_CapacityProfile;
#endif
ConVar g_HS_NativeAfkTimeout;
Handle g_HS_Timer;
#if !defined TR_EMBEDDED_HUMAN_SEATS
bool g_HS_Late;
#endif
bool g_HS_YieldedToOther;
bool g_HS_Transitioning;
float g_HS_ReadyAt;
bool g_HS_OwnerWarning;
bool g_HS_CapacityActive;
bool g_HS_QueueCapacityRoster;
int g_HS_AppliedLimit;
#if defined TR_EMBEDDED_HUMAN_SEATS
int g_HS_RollingPeak;
int g_HS_PreviousSurvivorLimit;
bool g_HS_RestoreDeferred;
bool g_HS_HadSurvivorUpperBound;
float g_HS_PreviousSurvivorUpperBound;
bool g_HS_RaisedSurvivorUpperBound;
float g_HS_AppliedUpperBound;
#endif
bool g_HS_ManagedNativeAfk;
bool g_HS_NativeAfkOverridden;
bool g_HS_AfkEligible[MAXPLAYERS + 1];
int g_HS_SavedNativeAfk;
int g_HS_AppliedNativeAfk;

HS_JoinRequest g_HS_Requests[MAXPLAYERS + 1];
bool g_HS_EverJoined[MAXPLAYERS + 1];
bool g_HS_VoluntarySpec[MAXPLAYERS + 1];
float g_HS_RetryCooldown[MAXPLAYERS + 1];
int g_HS_DepartingUid[MAXPLAYERS + 1];
int g_HS_ReplacementOwnerUid[MAXPLAYERS + 1];
int g_HS_ReplacementBotUid[MAXPLAYERS + 1];
int g_HS_RetiredBotUid[MAXPLAYERS + 1];

// 挂机检测与仅个人可见 10 秒倒计时状态（按客户端槽位独立隔离，配合 userid 防串台）
float g_HS_AfkLastActive[MAXPLAYERS + 1];
int g_HS_AfkLastButtons[MAXPLAYERS + 1];
float g_HS_AfkLastAngles[MAXPLAYERS + 1][3];
bool g_HS_AfkHasAngles[MAXPLAYERS + 1];
Handle g_HS_AfkTimer[MAXPLAYERS + 1];
int g_HS_AfkCountdownUid[MAXPLAYERS + 1];
int g_HS_AfkCountdownLeft[MAXPLAYERS + 1];
bool g_HS_AfkWasIdleBot[MAXPLAYERS + 1];
int g_HS_AfkEvictingUid[MAXPLAYERS + 1];
int g_HS_AfkEvictedBotUid[MAXPLAYERS + 1];
int g_HS_StatAfkEvictions;

int g_HS_HumanUid;
int g_HS_BotUid;
float g_HS_OperationDeadline;
bool g_HS_CreationRequested;
bool g_HS_ReplacementConfirmed;
float g_HS_VerifyAt;
int g_HS_BotBeforeCreate[MAXPLAYERS + 1];

#if !defined TR_EMBEDDED_HUMAN_SEATS
public APLRes AskPluginLoad2(Handle myself, bool late, char[] error, int maxlen)
{
    if (GetEngineVersion() != Engine_Left4Dead2)
    {
        strcopy(error, maxlen, "Tank Run Human Survivor Seats requires Left 4 Dead 2.");
        return APLRes_SilentFailure;
    }
    MarkNativeAsOptional("L4D2_IsGenericCooperativeMode");
    MarkNativeAsOptional("L4D_IsInIntro");
    MarkNativeAsOptional("L4D_IsFinaleEscapeInProgress");
    RegPluginLibrary("tankrun_seats_solo_v2");
    g_HS_Late = late;
    return APLRes_Success;
}

public void OnPluginStart() { HS_OnPluginStart(); }
public void OnAllPluginsLoaded() { HS_CheckPluginConflict(); HS_RegisterCommands(); }
public void OnLibraryAdded(const char[] name) { HS_CheckPluginConflict(); }
public void OnLibraryRemoved(const char[] name)
{
    if (StrEqual(name, "left4dhooks")) HS_Suspend();
    HS_CheckPluginConflict();
}
public void OnMapStart() { HS_OnMapStart(); }
public void OnConfigsExecuted() { HS_OnConfigsExecuted(); }
public void OnMapEnd() { HS_OnMapEnd(); }
public void OnPluginEnd() { HS_OnPluginEnd(); }
public void OnClientPostAdminCheck(int client) { HS_OnClientPostAdminCheck(client); }
public void OnClientDisconnect(int client) { HS_OnClientDisconnect(client); }

public Action OnPlayerRunCmd(int client, int &buttons, int &impulse, float vel[3], float angles[3],
    int &weapon, int &subtype, int &cmdnum, int &tickcount, int &seed, int mouse[2])
{
    HS_OnPlayerRunCmd(client, buttons, impulse, angles);
    return Plugin_Continue;
}

public Action OnClientSayCommand(int client, const char[] command, const char[] sArgs)
{
    HS_OnClientActivity(client, true);
    return Plugin_Continue;
}
#endif

// ---------------------------------------------------------------- 双插件防冲突检测
void HS_CancelPending()
{
    g_HS_Round++;
    HS_StopOperation();
    HS_CancelAllAfkCountdowns();
    for (int i = 1; i <= MaxClients; i++)
    {
        HS_ClearRequest(i);
        g_HS_Deploy[i].request = 0;
        g_HS_ReplacementBotUid[i] = g_HS_ReplacementOwnerUid[i] = 0;
        g_HS_AfkLastActive[i] = 0.0;
    }
}

void HS_Suspend()
{
    HS_CancelPending();
    HS_RestoreNativeAfkGuard();
    HS_RestoreSurvivorLimit();
}

#if !defined TR_EMBEDDED_HUMAN_SEATS
public int HS_YieldV2()
{
    if (!g_HS_YieldedToOther)
    {
        g_HS_YieldedToOther = true;
        HS_Suspend();
        LogMessage("[HumanSeats] Standalone paused. Keep one provider and cold restart to reactivate.");
    }
    return 1;
}
#endif

void HS_CheckPluginConflict()
{
    if (g_HS_YieldedToOther) return;
#if defined TR_EMBEDDED_HUMAN_SEATS
    if (!TR_ProviderConflict(true, true)) return;
    g_HS_YieldedToOther = true;
    HS_Suspend();
    LogError("[HumanSeats] Unconfirmed provider. Embedded seats paused. Remove duplicate and cold restart.");
#else
    if (LibraryExists("tankrun_human_seats_embedded") || TR_ProviderConflict(true, false))
        HS_YieldV2();
#endif
}

void HS_RegisterCommands()
{
    if (g_HS_YieldedToOther) return;
    if (TR_CommandFree("sm_jg")) RegConsoleCmd("sm_jg", HS_Command_JoinSeat, "Join a free human survivor seat.");
    if (TR_CommandFree("sm_join")) RegConsoleCmd("sm_join", HS_Command_JoinSeat, "Join a free human survivor seat.");
}

public void HS_OnAfkSwitch(ConVar convar, const char[] oldValue, const char[] newValue)
{
    HS_CancelAllAfkCountdowns();
    if (!convar.IntValue) HS_RestoreNativeAfkGuard();
}

public void HS_OnSwitch(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (!convar.BoolValue) HS_Suspend();
}

// ---------------------------------------------------------------- 生命周期
void HS_OnPluginStart()
{
    g_HS_Enabled = FindConVar("tankrun_human_seats");
    if (g_HS_Enabled == null)
    {
        g_HS_Enabled = CreateConVar("tankrun_human_seats", "1", "Use human-only survivor seats in Tank Run.", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    }
    g_HS_AfkTimeout = FindConVar("tankrun_afk_timeout");
    if (g_HS_AfkTimeout == null)
    {
        g_HS_AfkTimeout = CreateConVar("tankrun_afk_timeout", "30", "AFK idle seconds before a private 10s countdown moves the player to spectator and removes their bot (0=off).", FCVAR_NOTIFY, true, 0.0, true, 3600.0);
    }
    g_HS_Mode = FindConVar("mp_gamemode");
    g_HS_SurvivorLimit = FindConVar("survivor_limit");
    g_HS_NativeAfkTimeout = FindConVar("director_afk_timeout");

    g_HS_Enabled.AddChangeHook(HS_OnSwitch);
    g_HS_AfkTimeout.AddChangeHook(HS_OnAfkSwitch);
#if defined TR_EMBEDDED_HUMAN_SEATS
    g_cvEnabled.AddChangeHook(HS_OnSwitch);
#endif
    AddCommandListener(HS_Cmd_JoinTeam, "jointeam");
    AddCommandListener(HS_Cmd_Spectate, "spectate");

    HookEvent("player_bot_replace", HS_Event_PlayerBotReplace, EventHookMode_Post);
    HookEvent("bot_player_replace", HS_Event_BotPlayerReplace, EventHookMode_Post);
    HookEvent("player_team", HS_Event_PlayerTeam, EventHookMode_Post);
    HookEvent("player_death", HS_Event_Life, EventHookMode_Post);
    HookEvent("player_spawn", HS_Event_Life, EventHookMode_Post);
    HookEvent("player_incapacitated", HS_Event_Life, EventHookMode_Post);
    HookEvent("round_start_post_nav", HS_Event_RoundReady, EventHookMode_PostNoCopy);
    HookEvent("round_end", HS_Event_TransitionPause, EventHookMode_PostNoCopy);
    HookEvent("mission_lost", HS_Event_TransitionPause, EventHookMode_PostNoCopy);
    HookEvent("map_transition", HS_Event_TransitionPause, EventHookMode_PostNoCopy);
    HookEvent("finale_vehicle_leaving", HS_Event_TransitionPause, EventHookMode_PostNoCopy);

    HS_CheckPluginConflict();
#if defined TR_EMBEDDED_HUMAN_SEATS
    HS_RegisterCommands();
#else
    if (g_HS_Late)
    {
        HS_StartMap();
    }
#endif
}

void HS_OnMapStart()
{
    HS_CheckPluginConflict();
    HS_StartMap();
}

void HS_OnConfigsExecuted()
{
    HS_CheckPluginConflict();
    if (HS_IsActive())
    {
        HS_UpdateSurvivorLimit();
        HS_UpdateNativeAfkGuard();
    }
    else
    {
        HS_RestoreNativeAfkGuard();
        HS_RestoreSurvivorLimit();
    }
}

void HS_OnPluginEnd()
{
    delete g_HS_Timer;
    HS_CancelPending();
    HS_RestoreNativeAfkGuard();
    HS_RestoreSurvivorLimit();
#if defined TR_EMBEDDED_HUMAN_SEATS
    if (g_HS_RestoreDeferred)
        LogMessage("[HumanSeats] Kept survivor_limit at %d on unload to protect the live team. Restore %d on an empty server.", g_HS_AppliedLimit, g_HS_PreviousSurvivorLimit);
#endif
}

void HS_StartMap()
{
    g_HS_Transitioning = false;
#if defined TR_EMBEDDED_HUMAN_SEATS
    g_HS_RollingPeak = 0;
#endif
    g_HS_ReadyAt = GetGameTime() + 3.0;
    g_HS_OwnerWarning = false;
    g_HS_QueueCapacityRoster = true;
    HS_CancelPending();
    float now = GetGameTime();
    for (int i = 1; i <= MaxClients; i++)
    {
        HS_ClearRequest(i);
        g_HS_EverJoined[i] = false;
        g_HS_Played[i] = false;
        g_HS_VoluntarySpec[i] = false;
        g_HS_RetryCooldown[i] = 0.0;
        g_HS_DepartingUid[i] = 0;
        g_HS_ReplacementOwnerUid[i] = 0;
        g_HS_ReplacementBotUid[i] = 0;
        g_HS_RetiredBotUid[i] = 0;
        HS_ResetClientAfkState(i, now);
        if (HS_IsHuman(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR)
        {
            g_HS_EverJoined[i] = true;
            g_HS_Played[i] = true;
        }
    }
    delete g_HS_Timer;
    g_HS_Timer = CreateTimer(0.25, HS_Timer_Reconcile, _, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
}

void HS_OnMapEnd()
{
    g_HS_Transitioning = true;
    delete g_HS_Timer;
    HS_CancelPending();
}

public void HS_Event_RoundReady(Event event, const char[] name, bool dontBroadcast)
{
    HS_CancelPending();
    g_HS_Transitioning = false;
    g_HS_ReadyAt = GetGameTime() + 1.0;
    g_HS_QueueCapacityRoster = true;
    float now = GetGameTime();
    for (int i = 1; i <= MaxClients; i++)
    {
        g_HS_Played[i] = HS_IsHuman(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR;
        g_HS_AfkLastActive[i] = now;
        g_HS_AfkHasAngles[i] = false;
        g_HS_AfkEvictingUid[i] = 0;
        g_HS_AfkEvictedBotUid[i] = 0;
    }
}

public void HS_Event_TransitionPause(Event event, const char[] name, bool dontBroadcast)
{
    g_HS_Transitioning = true;
    HS_CancelPending();
}

// ---------------------------------------------------------------- 模式与基础判断
bool HS_IsTankRunCoop()
{
    if (g_HS_Mode == null)
    {
        return false;
    }
    char mode[64];
    g_HS_Mode.GetString(mode, sizeof(mode));
    if (StrContains(mode, "tankrun", false) == -1)
    {
        return false;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D2_IsGenericCooperativeMode") == FeatureStatus_Available)
    {
        return L4D2_IsGenericCooperativeMode();
    }
    if (StrContains(mode, "versus", false) != -1
        || StrContains(mode, "scavenge", false) != -1
        || StrContains(mode, "survival", false) != -1)
    {
        return false;
    }
    return true;
}

bool HS_IsActive()
{
#if defined TR_LAB_244
    if (FindCommandLineParam("-tr244_lab")) return false;
#endif
    if (g_HS_YieldedToOther || g_HS_Enabled == null || !g_HS_Enabled.BoolValue)
    {
        return false;
    }
#if defined TR_EMBEDDED_HUMAN_SEATS
    if (!TR_FeatureEnabled())
    {
        return false;
    }
#endif
#if !defined TR_EMBEDDED_HUMAN_SEATS
    if (LibraryExists("tankrun_human_seats_embedded")) return false;
#endif
    return LibraryExists("left4dhooks") && HS_IsTankRunCoop();
}

bool HS_IsHuman(int client)
{
    return client > 0 && client <= MaxClients && IsClientInGame(client) && !IsFakeClient(client)
        && !IsClientInKickQueue(client);
}

bool HS_IsSurvivorBot(int client)
{
    return client > 0 && client <= MaxClients && IsClientInGame(client) && IsFakeClient(client)
        && !IsClientSourceTV(client) && !IsClientReplay(client) && !IsClientInKickQueue(client)
        && GetClientTeam(client) == HS_TEAM_SURVIVOR;
}

bool HS_CanJoin(int client)
{
    return HS_IsHuman(client) && GetClientTeam(client) <= HS_TEAM_SPECTATOR;
}

// 缺失属性时视为未知归属（返回 -1），防止误删。
int HS_OwnerUserId(int bot)
{
    if (HasEntProp(bot, Prop_Send, "m_humanSpectatorUserID"))
    {
        return GetEntProp(bot, Prop_Send, "m_humanSpectatorUserID");
    }
    if (!g_HS_OwnerWarning)
    {
        g_HS_OwnerWarning = true;
        LogError("[HumanSeats] Cannot read survivor bot owner; skipping bots with unknown ownership.");
    }
    return -1;
}

void HS_UnbindBotOwner(int bot)
{
    if (bot <= 0 || bot > MaxClients || !IsClientInGame(bot))
    {
        return;
    }
    if (HasEntProp(bot, Prop_Send, "m_humanSpectatorUserID"))
    {
        SetEntProp(bot, Prop_Send, "m_humanSpectatorUserID", 0);
    }
    if (HasEntProp(bot, Prop_Send, "m_humanSpectatorEntIndex"))
    {
        SetEntProp(bot, Prop_Send, "m_humanSpectatorEntIndex", -1);
    }
}

bool HS_IsBotReservedByOnlineHuman(int bot, int &ownerClient)
{
    ownerClient = 0;
    int ownerUid = HS_OwnerUserId(bot);
    if (ownerUid <= 0)
    {
        return false;
    }
    int owner = GetClientOfUserId(ownerUid);
    if (owner <= 0 || owner > MaxClients || !IsClientConnected(owner) || IsFakeClient(owner))
    {
        return false;
    }
    if (g_HS_DepartingUid[owner] == ownerUid)
    {
        return false;
    }
    ownerClient = owner;
    return true;
}

int HS_FindOwnedBot(int humanUid, bool requireAlive)
{
    if (humanUid <= 0)
    {
        return 0;
    }
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!HS_IsSurvivorBot(i))
        {
            continue;
        }
        if (g_HS_RetiredBotUid[i] == GetClientUserId(i))
        {
            continue;
        }
        if (HS_OwnerUserId(i) != humanUid)
        {
            continue;
        }
        if (requireAlive && !IsPlayerAlive(i))
        {
            continue;
        }
        return i;
    }
    return 0;
}

// ---------------------------------------------------------------- 原生 director_afk_timeout 防冲突托管
void HS_UpdateNativeAfkGuard()
{
    if (g_HS_NativeAfkTimeout == null)
    {
        g_HS_NativeAfkTimeout = FindConVar("director_afk_timeout");
    }
    if (g_HS_NativeAfkTimeout == null)
    {
        return;
    }
    int configured = g_HS_AfkTimeout != null ? g_HS_AfkTimeout.IntValue : 0;
    if (!HS_IsActive() || configured <= 0)
    {
        HS_RestoreNativeAfkGuard();
        return;
    }
    // 实证：server.dll 中原生 director_afk_timeout 默认 45s；若置 0 会令 CTerrorPlayer::IsIdle() 恒返回 false
    // 并连带破坏玩家手动 go_away_from_keyboard（VA 0x102fbafa / 0x1030101e）。
    // 因此将其抬高到不小于 configured + 120（至少 180s），既阻止原生 45s 抢跑，又完整保留手动闲置功能。
    int desired = configured + 120;
    if (desired < 180)
    {
        desired = 180;
    }
    int current = g_HS_NativeAfkTimeout.IntValue;
    if (g_HS_ManagedNativeAfk && current != g_HS_AppliedNativeAfk)
    {
        g_HS_ManagedNativeAfk = false;
        g_HS_NativeAfkOverridden = true;
    }
    if (g_HS_NativeAfkOverridden) return;
    if (current > 0 && current < desired)
    {
        if (!g_HS_ManagedNativeAfk)
        {
            g_HS_ManagedNativeAfk = true;
            g_HS_SavedNativeAfk = current;
        }
        g_HS_AppliedNativeAfk = desired;
        g_HS_NativeAfkTimeout.SetInt(desired);
        LogMessage("[HumanSeats] Raised director_afk_timeout %d -> %d to prevent vanilla AFK preempting %ds+10s countdown (manual idle preserved).",
            g_HS_SavedNativeAfk, desired, configured);
    }
}

void HS_RestoreNativeAfkGuard()
{
    g_HS_NativeAfkOverridden = false;
    if (!g_HS_ManagedNativeAfk)
    {
        return;
    }
    g_HS_ManagedNativeAfk = false;
    if (g_HS_NativeAfkTimeout != null && g_HS_NativeAfkTimeout.IntValue == g_HS_AppliedNativeAfk)
    {
        g_HS_NativeAfkTimeout.SetInt(g_HS_SavedNativeAfk);
        LogMessage("[HumanSeats] Restored director_afk_timeout to %d.", g_HS_SavedNativeAfk);
    }
    g_HS_AppliedNativeAfk = 0;
}

// ---------------------------------------------------------------- 挂机检测、私有 10 秒倒计时与解绑踢 Bot
void HS_ResetClientAfkState(int client, float now)
{
    g_HS_AfkEligible[client] = false;
    g_HS_AfkLastActive[client] = now;
    g_HS_AfkLastButtons[client] = 0;
    g_HS_AfkHasAngles[client] = false;
    g_HS_AfkCountdownUid[client] = 0;
    g_HS_AfkCountdownLeft[client] = 0;
    g_HS_AfkWasIdleBot[client] = false;
    g_HS_AfkEvictingUid[client] = 0;
    g_HS_AfkEvictedBotUid[client] = 0;
}

void HS_CancelAfkCountdown(int client, bool notifyClient)
{
    bool hadCountdown = (g_HS_AfkTimer[client] != null || g_HS_AfkCountdownUid[client] != 0);
    if (g_HS_AfkTimer[client] != null)
    {
        KillTimer(g_HS_AfkTimer[client]);
        g_HS_AfkTimer[client] = null;
    }
    g_HS_AfkCountdownUid[client] = 0;
    g_HS_AfkCountdownLeft[client] = 0;
    g_HS_AfkWasIdleBot[client] = false;

    if (notifyClient && hadCountdown && HS_IsHuman(client))
    {
        PrintCenterText(client, "已检测到操作，挂机倒计时已取消。");
    }
}

void HS_CancelAllAfkCountdowns()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        g_HS_AfkEligible[i] = false;
        HS_CancelAfkCountdown(i, false);
        g_HS_AfkEvictingUid[i] = 0;
        g_HS_AfkEvictedBotUid[i] = 0;
    }
}

void HS_OnClientActivity(int client, bool notifyIfCancelled)
{
    if (!HS_IsHuman(client))
    {
        return;
    }
    g_HS_AfkLastActive[client] = GetGameTime();
    if (g_HS_AfkTimer[client] != null || g_HS_AfkCountdownUid[client] != 0)
    {
        HS_CancelAfkCountdown(client, notifyIfCancelled);
    }
}

void HS_OnPlayerRunCmd(int client, int buttons, int impulse, const float angles[3])
{
    if (client <= 0 || client > MaxClients || IsFakeClient(client) || !IsClientInGame(client))
    {
        return;
    }
    if (!HS_IsActive() || g_HS_AfkTimeout == null || g_HS_AfkTimeout.IntValue <= 0)
    {
        return;
    }

    int team = GetClientTeam(client);
    int prevButtons = g_HS_AfkLastButtons[client];
    g_HS_AfkLastButtons[client] = buttons;

    if (team == HS_TEAM_SURVIVOR && IsPlayerAlive(client))
    {
        bool hasAction = ((buttons & HS_AFK_ACTIVE_BUTTONS) != 0) || impulse != 0;
        if (!hasAction && g_HS_AfkHasAngles[client])
        {
            float pitchDelta = FloatAbs(angles[0] - g_HS_AfkLastAngles[client][0]);
            float yawDelta = FloatAbs(angles[1] - g_HS_AfkLastAngles[client][1]);
            if (yawDelta > 180.0)
            {
                yawDelta = 360.0 - yawDelta;
            }
            if (pitchDelta > 1.5 || yawDelta > 1.5)
            {
                hasAction = true;
            }
        }
        g_HS_AfkLastAngles[client][0] = angles[0];
        g_HS_AfkLastAngles[client][1] = angles[1];
        g_HS_AfkLastAngles[client][2] = angles[2];
        g_HS_AfkHasAngles[client] = true;

        if (hasAction)
        {
            HS_OnClientActivity(client, true);
        }
        return;
    }

    if (team == HS_TEAM_SPECTATOR)
    {
        // 旁观/Idle 模式下镜头视角可能随被观察的 Bot 自动旋转，绝不用 angles 重置计时，
        // 仅认明确的新按键操作或 impulse（且仅当该玩家处于 Idle 拥有替身时生效）。
        int newlyPressed = (buttons & ~prevButtons) & HS_AFK_ACTIVE_BUTTONS;
        if (newlyPressed != 0 || impulse != 0)
        {
            int uid = GetClientUserId(client);
            if (g_HS_AfkCountdownUid[client] == uid || HS_FindOwnedBot(uid, false) > 0)
            {
                HS_OnClientActivity(client, true);
            }
        }
    }
}

bool HS_IsClientExemptFromAfk(int client)
{
    if (g_HS_Transitioning || GetGameTime() < g_HS_ReadyAt)
    {
        return true;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsInIntro") == FeatureStatus_Available && L4D_IsInIntro() != 0)
    {
        return true;
    }
    if (GetFeatureStatus(FeatureType_Native, "L4D_IsFinaleEscapeInProgress") == FeatureStatus_Available
        && L4D_IsFinaleEscapeInProgress())
    {
        return true;
    }
    if (GetClientTeam(client) == HS_TEAM_SURVIVOR)
    {
        if (!IsPlayerAlive(client))
        {
            // 已死亡等待救援室复活的幸存者无法控制角色，不误计挂机。
            return true;
        }
        if ((GetEntityFlags(client) & (FL_FROZEN | FL_ATCONTROLS)) != 0
            || GetEntityMoveType(client) == MOVETYPE_NONE)
        {
            return true;
        }
    }
    return false;
}

bool HS_Standing(int client)
{
    return IsPlayerAlive(client) && GetEntityMoveType(client) != MOVETYPE_NONE
        && !(GetEntityFlags(client) & (FL_FROZEN | FL_ATCONTROLS))
        && !GetEntProp(client, Prop_Send, "m_isIncapacitated")
        && !GetEntProp(client, Prop_Send, "m_isHangingFromLedge");
}

bool HS_PlayingHuman(int client)
{
    return HS_IsHuman(client) && GetClientTeam(client) == HS_TEAM_SURVIVOR
        && g_HS_DepartingUid[client] != GetClientUserId(client)
        && !g_HS_AfkEvictingUid[client] && HS_Standing(client) && HS_FreeToMove(client);
}

bool HS_HasTeammate(int client)
{
    for (int i = 1; i <= MaxClients; i++)
        if (i != client && HS_PlayingHuman(i)) return true;
    return false;
}

// Rebase both edges, including a departure and return between timer ticks.
void HS_RefreshAfkRoster(int leaving = 0)
{
    int count;
    bool playing[MAXPLAYERS + 1];
    for (int i = 1; i <= MaxClients; i++)
    {
        playing[i] = i != leaving && HS_PlayingHuman(i);
        if (playing[i]) count++;
    }
    for (int i = 1; i <= MaxClients; i++)
    {
        bool eligible = i != leaving && HS_IsHuman(i) && count > (playing[i] ? 1 : 0);
        if (!eligible || !g_HS_AfkEligible[i])
        {
            HS_CancelAfkCountdown(i, false);
            g_HS_AfkLastActive[i] = GetGameTime();
        }
        g_HS_AfkEligible[i] = eligible;
    }
}

public void HS_Event_Life(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (!HS_IsHuman(client)) return;
    bool spawn = StrEqual(name, "player_spawn");
    if (spawn || StrEqual(name, "player_death"))
    {
        if (GetClientTeam(client) == HS_TEAM_SURVIVOR) g_HS_Played[client] = true;
        if (!spawn) g_HS_Requests[client].starter = false;
        g_HS_Life[client]++;
        if (spawn && g_HS_Deploy[client].request && !g_HS_Deploy[client].spawned
            && !g_HS_Deploy[client].finished && !g_HS_Deploy[client].replaced)
        {
            g_HS_Deploy[client].spawned = true;
            g_HS_Deploy[client].life = g_HS_Life[client];
        }
        else g_HS_Deploy[client].request = 0;
    }
    if (!HS_IsActive() || g_HS_Transitioning) return;
    HS_RefreshAfkRoster(spawn ? 0 : client);
}

void HS_ShowPrivateAfkCountdown(int client, int secondsLeft, bool isIdleBot)
{
    if (!HS_IsHuman(client))
    {
        return;
    }
    if (isIdleBot)
    {
        PrintCenterText(client, "长时间闲置提醒：%d 秒后将解除替身并移除 Bot（按左键或输入 !jg 取回控制即可取消）", secondsLeft);
        if (secondsLeft == HS_AFK_COUNTDOWN_SECONDS || secondsLeft <= 3)
        {
            PrintHintText(client, "闲置倒计时 %d 秒：按左键或输入 !jg 取回控制即可取消", secondsLeft);
        }
    }
    else
    {
        PrintCenterText(client, "挂机提醒：%d 秒后将转入旁观并移除替身 Bot（移动/转动视角/按键即可取消）", secondsLeft);
        if (secondsLeft == HS_AFK_COUNTDOWN_SECONDS || secondsLeft <= 3)
        {
            PrintHintText(client, "挂机倒计时 %d 秒：任意操作即可取消", secondsLeft);
        }
    }
}

void HS_StartAfkCountdown(int client, bool isIdleBot)
{
    if (!HS_IsHuman(client))
    {
        return;
    }
    int uid = GetClientUserId(client);
    if (uid <= 0)
    {
        return;
    }
    HS_CancelAfkCountdown(client, false);
    g_HS_AfkCountdownUid[client] = uid;
    g_HS_AfkCountdownLeft[client] = HS_AFK_COUNTDOWN_SECONDS;
    g_HS_AfkWasIdleBot[client] = isIdleBot;

    HS_ShowPrivateAfkCountdown(client, HS_AFK_COUNTDOWN_SECONDS, isIdleBot);
    g_HS_AfkTimer[client] = CreateTimer(1.0, HS_Timer_AfkCountdown, uid, TIMER_REPEAT | TIMER_FLAG_NO_MAPCHANGE);
    LogMessage("[HumanSeats] Started private %ds AFK countdown for player userid=%d (idleBot=%d).",
        HS_AFK_COUNTDOWN_SECONDS, uid, isIdleBot ? 1 : 0);
}

bool HS_IsBotPendingAfkEviction(int botUid)
{
    if (botUid <= 0)
    {
        return false;
    }
    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_HS_AfkEvictingUid[i] != 0 && g_HS_AfkEvictedBotUid[i] == botUid)
        {
            return true;
        }
    }
    return false;
}

// 在踢除最后存活幸存者 Bot 前清理场上已死亡的无主 Bot，避免残留死 Bot 令
// CDirector::CheckForAllSurvivorsDead (totalSurvivors != 0 && standingSurvivors == 0) 误判团灭。
void HS_PurgeDeadUnownedBots(int excludeBot)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (i == excludeBot || !HS_IsSurvivorBot(i) || IsPlayerAlive(i))
        {
            continue;
        }
        int botUid = GetClientUserId(i);
        if (botUid == g_HS_BotUid || g_HS_RetiredBotUid[i] == botUid)
        {
            continue;
        }
        int ownerUid = HS_OwnerUserId(i);
        if (ownerUid < 0)
        {
            continue;
        }
        int ownerClient = 0;
        if (HS_IsBotReservedByOnlineHuman(i, ownerClient))
        {
            continue;
        }
        HS_UnbindBotOwner(i);
        g_HS_RetiredBotUid[i] = botUid;
        LogMessage("[HumanSeats] Purging dead unowned survivor bot before seat removal: bot userid=%d.", botUid);
        KickClient(i, "Unused dead survivor seat");
    }
}

void HS_RemoveAfkTargetBot(int bot, int humanUid, const char[] reason)
{
    if (!HS_IsActive() || g_HS_Transitioning || !HS_IsSurvivorBot(bot))
    {
        return;
    }
    int botUid = GetClientUserId(bot);
    if (botUid == g_HS_BotUid || g_HS_RetiredBotUid[bot] == botUid)
    {
        LogMessage("[HumanSeats] Skipped bot removal for AFK player userid=%d: bot #%d (userid=%d) is in an active join handoff.",
            humanUid, bot, botUid);
        return;
    }
    int owner = HS_OwnerUserId(bot);
    // 严禁踢其他在线真人的 Bot；仅允许移除归属为 0 或当前挂机玩家本人的对应 Bot。
    if (owner < 0 || (owner != 0 && owner != humanUid))
    {
        LogMessage("[HumanSeats] Skipped bot removal for AFK player userid=%d: bot #%d belongs to userid=%d.",
            humanUid, bot, owner);
        return;
    }
    HS_PurgeDeadUnownedBots(bot);
    if (!HS_IsActive() || g_HS_Transitioning || !HS_IsSurvivorBot(bot)
        || GetClientUserId(bot) != botUid || HS_OwnerUserId(bot) != owner
        || g_HS_BotUid == botUid || g_HS_RetiredBotUid[bot] == botUid) return;
    HS_UnbindBotOwner(bot);
    g_HS_RetiredBotUid[bot] = botUid;
    LogMessage("[HumanSeats] Removing AFK player's survivor bot (%s): bot userid=%d, player userid=%d.",
        reason, botUid, humanUid);
    KickClient(bot, "AFK survivor removed");
}

public void HS_Frame_FinalizeAfkEviction(any userid)
{
    int client = GetClientOfUserId(userid);
    if (client <= 0 || client > MaxClients)
    {
        return;
    }
    if (g_HS_AfkEvictingUid[client] != userid)
    {
        return;
    }
    int botUid = g_HS_AfkEvictedBotUid[client];
    g_HS_AfkEvictingUid[client] = 0;
    g_HS_AfkEvictedBotUid[client] = 0;

    if (!HS_IsActive() || g_HS_Transitioning || !HS_IsHuman(client)
        || GetClientTeam(client) != HS_TEAM_SPECTATOR || g_HS_AfkTimeout.IntValue <= 0)
    {
        return;
    }
    int bot = botUid > 0 ? GetClientOfUserId(botUid) : HS_FindOwnedBot(userid, false);
    if (bot > 0 && HS_IsSurvivorBot(bot))
    {
        HS_RemoveAfkTargetBot(bot, userid, "afk timeout (next-frame)");
    }
    else
    {
        LogMessage("[HumanSeats] AFK player userid=%d moved to spectator; no confirmed owned survivor bot remained to kick.", userid);
    }
}

void HS_ExecuteAfkEviction(int client, int humanUid)
{
    if (!HS_IsHuman(client) || GetClientUserId(client) != humanUid || !HS_IsActive() || g_HS_Transitioning)
    {
        return;
    }
    if (!g_HS_AfkTimeout.IntValue || HS_IsClientExemptFromAfk(client) || !HS_HasTeammate(client))
    {
        HS_OnClientActivity(client, false);
        return;
    }

    int team = GetClientTeam(client);
    int ownedBot = HS_FindOwnedBot(humanUid, false);
    if (team != HS_TEAM_SURVIVOR && !(team == HS_TEAM_SPECTATOR && ownedBot > 0))
    {
        return;
    }

    g_HS_VoluntarySpec[client] = true;
    HS_ClearRequest(client);
    if (g_HS_HumanUid == humanUid)
    {
        HS_StopOperation();
    }
    if (team == HS_TEAM_SPECTATOR && ownedBot > 0)
    {
        g_HS_StatAfkEvictions++;
        HS_RemoveAfkTargetBot(ownedBot, humanUid, "idle timeout");
        PrintCenterText(client, "你因长时间闲置已解除替身并转为普通旁观，输入 !jg 或 !join 可重新加入。");
        PrintToChat(client, "[HumanSeats] 你因长时间闲置已转为普通旁观并清理对应替身，输入 !jg 或 !join 可重新加入。");
        return;
    }

    // 玩家仍在幸存者队伍：记录本次转旁观事件，捕捉 ChangeClientTeam 同步产生的对应 Bot 后精准解绑与移除。
    g_HS_AfkEvictingUid[client] = humanUid;
    g_HS_AfkEvictedBotUid[client] = 0;
    ChangeClientTeam(client, HS_TEAM_SPECTATOR);
    if (HS_IsHuman(client) && GetClientUserId(client) == humanUid
        && GetClientTeam(client) == HS_TEAM_SURVIVOR)
    {
        g_HS_AfkEvictingUid[client] = g_HS_AfkEvictedBotUid[client] = 0;
        g_HS_VoluntarySpec[client] = false;
        HS_OnClientActivity(client, false);
    }
    HS_RefreshAfkRoster();

    if (!HS_IsActive() || g_HS_Transitioning || !HS_IsHuman(client)
        || GetClientUserId(client) != humanUid || GetClientTeam(client) != HS_TEAM_SPECTATOR
        || g_HS_AfkEvictingUid[client] != humanUid) return;
    g_HS_StatAfkEvictions++;
#if defined TR_EMBEDDED_HUMAN_SEATS
    // Only a verified team change can leave a transient replacement pending cleanup.
    TR_FlowSuppressWipe(3.0);
#endif
    int bot = g_HS_AfkEvictedBotUid[client] > 0
        ? GetClientOfUserId(g_HS_AfkEvictedBotUid[client])
        : HS_FindOwnedBot(humanUid, false);
    if (bot > 0 && HS_IsSurvivorBot(bot))
    {
        g_HS_AfkEvictingUid[client] = 0;
        g_HS_AfkEvictedBotUid[client] = 0;
        HS_RemoveAfkTargetBot(bot, humanUid, "afk timeout");
    }
    else
    {
        // 若引擎在同帧稍后才发出 player_bot_replace，推迟至次帧按确认归属精准清理，绝不盲踢其他槽位。
        RequestFrame(HS_Frame_FinalizeAfkEviction, humanUid);
    }

    if (HS_IsHuman(client))
    {
        PrintCenterText(client, "你因长时间挂机已转入旁观并清理对应 Bot，输入 !jg 或 !join 可重新加入。");
        PrintToChat(client, "[HumanSeats] 你因长时间挂机已转入旁观并清理对应 Bot，输入 !jg 或 !join 可重新加入。");
    }
}

public Action HS_Timer_AfkCountdown(Handle timer, any userid)
{
    int client = GetClientOfUserId(userid);
    if (client <= 0 || client > MaxClients || g_HS_AfkTimer[client] != timer)
    {
        return Plugin_Stop;
    }
    if (!HS_IsHuman(client) || g_HS_AfkCountdownUid[client] != userid || !HS_IsActive() || g_HS_Transitioning)
    {
        g_HS_AfkTimer[client] = null;
        HS_CancelAfkCountdown(client, false);
        return Plugin_Stop;
    }
    if (g_HS_AfkTimeout == null || g_HS_AfkTimeout.IntValue <= 0 || HS_IsClientExemptFromAfk(client)
        || !HS_HasTeammate(client))
    {
        g_HS_AfkEligible[client] = false;
        g_HS_AfkTimer[client] = null;
        HS_CancelAfkCountdown(client, false);
        g_HS_AfkLastActive[client] = GetGameTime();
        return Plugin_Stop;
    }

    int team = GetClientTeam(client);
    int ownedBot = (team == HS_TEAM_SPECTATOR) ? HS_FindOwnedBot(userid, false) : 0;
    if (team != HS_TEAM_SURVIVOR && ownedBot == 0)
    {
        g_HS_AfkTimer[client] = null;
        HS_CancelAfkCountdown(client, false);
        return Plugin_Stop;
    }

    g_HS_AfkCountdownLeft[client]--;
    if (g_HS_AfkCountdownLeft[client] > 0)
    {
        HS_ShowPrivateAfkCountdown(client, g_HS_AfkCountdownLeft[client], ownedBot > 0);
        return Plugin_Continue;
    }

    g_HS_AfkTimer[client] = null;
    g_HS_AfkCountdownUid[client] = 0;
    g_HS_AfkCountdownLeft[client] = 0;
    g_HS_AfkWasIdleBot[client] = false;
    HS_ExecuteAfkEviction(client, userid);
    return Plugin_Stop;
}

void HS_CheckAfkPlayers()
{
    HS_UpdateNativeAfkGuard();
    int timeout = g_HS_AfkTimeout != null ? g_HS_AfkTimeout.IntValue : 0;
    if (timeout <= 0)
    {
        HS_CancelAllAfkCountdowns();
        return;
    }
    float now = GetGameTime();
    float threshold = float(timeout);
    HS_RefreshAfkRoster();
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!HS_IsHuman(client))
        {
            HS_CancelAfkCountdown(client, false);
            continue;
        }
        int uid = GetClientUserId(client);
        int team = GetClientTeam(client);
        int ownedBot = (team == HS_TEAM_SPECTATOR) ? HS_FindOwnedBot(uid, false) : 0;
        bool monitored = (team == HS_TEAM_SURVIVOR) || (team == HS_TEAM_SPECTATOR && ownedBot > 0);
        if (!monitored || !g_HS_AfkEligible[client])
        {
            // 主动普通旁观者不参与挂机倒计时。
            HS_CancelAfkCountdown(client, false);
            g_HS_AfkLastActive[client] = now;
            continue;
        }
        if (HS_IsClientExemptFromAfk(client))
        {
            HS_CancelAfkCountdown(client, false);
            g_HS_AfkLastActive[client] = now;
            continue;
        }
        if (g_HS_AfkLastActive[client] <= 0.0)
        {
            g_HS_AfkLastActive[client] = now;
            continue;
        }
        if (g_HS_AfkTimer[client] == null && (now - g_HS_AfkLastActive[client]) >= threshold)
        {
            HS_StartAfkCountdown(client, ownedBot > 0);
        }
    }
}

// ---------------------------------------------------------------- 容量上限联动
#if defined TR_EMBEDDED_HUMAN_SEATS
// Console changes must also apply on a sleeping dedicated server. Reconcile
// players only on the normal timer, never inside a ConVar callback.
public void HS_OnSeatPlanChanged(ConVar cvar, const char[] previous, const char[] current)
{
    if (g_HS_Timer != null && !g_HS_Transitioning && !g_bMapEnding && !g_bRestoringSession && HS_IsActive())
        HS_UpdateSurvivorLimit();
}

// The Director counts every survivor, including the dead and unclaimed Bots.
// The admission counter counts owners only. Lowering the engine value to that
// smaller number can displace a live player before the next reconcile.
int HS_TeamSize()
{
    int count;
    for (int i = 1; i <= MaxClients; i++)
        if (IsClientInGame(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR)
            count++;
    return count;
}

void HS_ReportSeatPlan(int client)
{
    ReplyToCommand(client, "[TankCapacity] survivor_limit=%d team=%d restore_pending=%d auto_spawn=%d",
        g_HS_SurvivorLimit == null ? -1 : g_HS_SurvivorLimit.IntValue, HS_TeamSize(), g_HS_RestoreDeferred, g_cvAutoSpawn.BoolValue);
}

// Leave one index for the temporary survivor Bot used during a handoff.
// sv_maxplayers controls connections independently and is never written here.
int HS_PlayerCeiling()
{
    int limit = MaxClients - 1;
    if (limit < 1) return 0;
    if (MaxClients > 32) return TR_NativeGate() == 0 ? 1 : 0;
    ConVar admitted = FindConVar("sv_maxplayers");
    if (admitted != null && admitted.IntValue > 0 && admitted.IntValue < limit)
        limit = admitted.IntValue;
    return limit;
}

int HS_PlannedSeats()
{
    int request = g_cvPlayerLimit == null ? -1 : g_cvPlayerLimit.IntValue;
    if (MaxClients > 32) return HS_PlayerCeiling();
    if (request < 0)
        return g_HS_CapacityProfile != null && g_HS_CapacityProfile.BoolValue ? HS_EXPANDED_SURVIVORS : 0;
    int ceiling = HS_PlayerCeiling();
    if (request > 0) return request < ceiling ? request : ceiling;
    // Grow on demand rather than asking the Director for thirty Bots at map load.
    int next = 1;
    for (int i = 1; i <= MaxClients; i++)
        if (HS_IsHuman(i)) next++;
    if (next < 4) next = 4;
    if (next < g_HS_RollingPeak) next = g_HS_RollingPeak;
    return next < ceiling ? next : ceiling;
}

// A temporary handoff Bot already occupies a client index. Avoid retiring
// a second Tank while the owner is taking over that very Bot.
bool HS_HandoffInProgress()
{
    if (g_HS_HumanUid <= 0 || GetGameTime() >= g_HS_OperationDeadline) return false;
    return g_HS_BotUid != 0 || g_HS_CreationRequested || GetClientCount(false) < MaxClients;
}

int HS_ReserveForPlayers()
{
    if (MaxClients > 32) return HS_TeamSize() > 0 ? 1 : 2;
    if (g_cvPlayerLimit == null || g_cvPlayerLimit.IntValue < 0 || !HS_IsActive()) return 1;
    int humans, afk;
    int missing = HS_PlannedSeats() - HS_CountOccupiedSeats(humans, afk);
    if (missing <= 0) return 1;
    // Auto mode keeps the next arrival + handoff available. Fixed plans
    // retain all promised seats. AFK owners already consume a human seat.
    return g_cvPlayerLimit.IntValue == 0 ? 2 : missing + 1;
}
#endif

void HS_UpdateSurvivorLimit()
{
#if defined TR_EMBEDDED_HUMAN_SEATS
    if (g_HS_CapacityProfile == null)
        g_HS_CapacityProfile = FindConVar("tankrun_capacity_enabled");
    int desired = HS_PlannedSeats();
    if (g_TCConflict || desired <= 0)
    {
        HS_RestoreSurvivorLimit();
        return;
    }
    // Changing survivor_limit down and up on every disconnect can move
    // survivors to spectator or cause the Director to insert dead Bots.
    // Keep this map's high water mark only while the rolling plan is active.
    g_HS_RestoreDeferred = false;
    g_HS_RollingPeak = g_cvPlayerLimit != null && g_cvPlayerLimit.IntValue == 0 ? desired : 0;
    if (g_HS_SurvivorLimit != null && desired < g_HS_SurvivorLimit.IntValue && HS_TeamSize() > desired)
        desired = g_HS_SurvivorLimit.IntValue;
    bool changed = !g_HS_CapacityActive || desired != g_HS_AppliedLimit;
    if (!g_HS_CapacityActive && g_HS_SurvivorLimit != null)
    {
        g_HS_PreviousSurvivorLimit = g_HS_SurvivorLimit.IntValue;
        g_HS_HadSurvivorUpperBound = g_HS_SurvivorLimit.GetBounds(ConVarBound_Upper, g_HS_PreviousSurvivorUpperBound);
    }
    g_HS_CapacityActive = true;
    g_HS_AppliedLimit = desired;
    if (g_HS_SurvivorLimit != null)
    {
        float bound;
        if (g_HS_SurvivorLimit.GetBounds(ConVarBound_Upper, bound) && bound < float(desired))
        {
            g_HS_SurvivorLimit.SetBounds(ConVarBound_Upper, true, float(desired));
            g_HS_RaisedSurvivorUpperBound = true;
            g_HS_AppliedUpperBound = float(desired);
        }
        if (g_HS_SurvivorLimit.IntValue != desired)
            g_HS_SurvivorLimit.SetInt(desired);
    }
    if (changed)
    {
        g_HS_QueueCapacityRoster = true;
        LogMessage("[HumanSeats] Seat plan=%d, engine survivor_limit=%d, MaxClients=%d.",
            desired, g_HS_SurvivorLimit == null ? -1 : g_HS_SurvivorLimit.IntValue, MaxClients);
    }
#endif
}

void HS_RestoreSurvivorLimit()
{
#if defined TR_EMBEDDED_HUMAN_SEATS
    g_HS_RollingPeak = 0;
    if (!g_HS_CapacityActive) return;
    if (g_HS_SurvivorLimit != null && g_HS_SurvivorLimit.IntValue == g_HS_AppliedLimit
        && g_HS_PreviousSurvivorLimit < g_HS_AppliedLimit && HS_TeamSize() > g_HS_PreviousSurvivorLimit)
    {
        // Keep both the saved value and the raised upper bound. The reconcile
        // timer retries this path even if the seats switch was turned off.
        if (!g_HS_RestoreDeferred)
            LogMessage("[HumanSeats] Waiting for the team to fit before restoring survivor_limit to %d.", g_HS_PreviousSurvivorLimit);
        g_HS_RestoreDeferred = true;
        return;
    }
    g_HS_RestoreDeferred = false;
    g_HS_CapacityActive = false;
    if (g_HS_SurvivorLimit == null) return;
    // Undo only our own values. A later provider may already own the bound.
    if (g_HS_SurvivorLimit.IntValue == g_HS_AppliedLimit)
        g_HS_SurvivorLimit.SetInt(g_HS_PreviousSurvivorLimit);
    float bound;
    if (g_HS_RaisedSurvivorUpperBound
        && g_HS_SurvivorLimit.GetBounds(ConVarBound_Upper, bound)
        && bound == g_HS_AppliedUpperBound)
        g_HS_SurvivorLimit.SetBounds(ConVarBound_Upper, g_HS_HadSurvivorUpperBound, g_HS_PreviousSurvivorUpperBound);
    g_HS_RaisedSurvivorUpperBound = false;
    g_HS_AppliedLimit = 0;
#endif
}

// ---------------------------------------------------------------- 请求队列与退服清理
void HS_ClearRequest(int client)
{
    HS_JoinRequest empty;
    g_HS_Requests[client] = empty;
}

int HS_Serial(int client)
{
    return GetFeatureStatus(FeatureType_Native, "GetClientSerial") == FeatureStatus_Available
        ? GetClientSerial(client) : 0;
}

void HS_QueueJoin(int client, int resumeBot, bool explicitRequest, bool starter = false)
{
    if (!HS_CanJoin(client))
    {
        return;
    }
    if (explicitRequest)
    {
        g_HS_VoluntarySpec[client] = false;
        g_HS_RetryCooldown[client] = 0.0;
        HS_OnClientActivity(client, true);
    }
    float now = GetGameTime();
    int serial = HS_Serial(client);
    if (g_HS_Requests[client].userid == GetClientUserId(client)
        && g_HS_Requests[client].serial == serial && g_HS_Requests[client].deadline > now)
    {
        // Upgrade a waiting automatic request without extending its lifetime.
        if (explicitRequest && (g_HS_ActiveRequest != g_HS_Requests[client].request || !g_HS_BotUid))
        {
            if (resumeBot || !starter) g_HS_Requests[client].starter = false;
            else if (!g_HS_Requests[client].resumeBot) g_HS_Requests[client].starter = true;
            if (resumeBot) g_HS_Requests[client].resumeBot = resumeBot;
        }
        return;
    }
    g_HS_Requests[client].request = ++g_HS_NextRequest;
    g_HS_Requests[client].serial = serial;
    g_HS_Requests[client].starter = starter && !resumeBot;
    g_HS_Requests[client].requestedAt = now;
    g_HS_Requests[client].userid = GetClientUserId(client);
    g_HS_Requests[client].resumeBot = resumeBot;
    g_HS_Requests[client].deadline = now + (resumeBot > 0 ? 5.0 : 20.0);
}

int HS_CountConnectedHumans(int excludeClient)
{
    int count = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (i == excludeClient || !IsClientConnected(i) || IsFakeClient(i))
        {
            continue;
        }
        if (g_HS_DepartingUid[i] == GetClientUserId(i))
        {
            continue;
        }
        count++;
    }
    return count;
}

void HS_RetireReplacement(int bot, int botUid, int ownerUid)
{
    if (botUid <= 0 || g_HS_Transitioning || !HS_IsActive())
    {
        return;
    }
    if (botUid == g_HS_BotUid || g_HS_RetiredBotUid[bot] == botUid)
    {
        return;
    }
    if (!HS_IsSurvivorBot(bot) || GetClientUserId(bot) != botUid)
    {
        return;
    }
    int owner = HS_OwnerUserId(bot);
    if (owner != 0 && owner != ownerUid)
    {
        return;
    }
    HS_PurgeDeadUnownedBots(bot);
    if (!HS_IsActive() || g_HS_Transitioning || !HS_IsSurvivorBot(bot)
        || GetClientUserId(bot) != botUid || HS_OwnerUserId(bot) != owner
        || g_HS_BotUid == botUid || g_HS_RetiredBotUid[bot] == botUid) return;
    HS_UnbindBotOwner(bot);
    g_HS_RetiredBotUid[bot] = botUid;
    LogMessage("[HumanSeats] Removing departing player's survivor bot: bot userid=%d, player userid=%d.", botUid, ownerUid);
    KickClient(bot, "Player left the server");
}

void HS_OnClientPostAdminCheck(int client)
{
    HS_CancelAfkCountdown(client, false);
    HS_ResetClientAfkState(client, GetGameTime());
    g_HS_EverJoined[client] = false;
    g_HS_VoluntarySpec[client] = false;
    g_HS_RetryCooldown[client] = 0.0;
    g_HS_DepartingUid[client] = 0;

    if (!HS_IsActive() || g_HS_Transitioning)
    {
        return;
    }
    if (HS_IsHuman(client) && GetClientTeam(client) == HS_TEAM_SURVIVOR)
    {
        g_HS_Played[client] = true;
        g_HS_EverJoined[client] = true;
        return;
    }
    if (HS_CanJoin(client))
    {
        HS_QueueJoin(client, 0, false);
    }
}

void HS_OnClientDisconnect(int client)
{
    g_HS_Deploy[client].request = 0;
    g_HS_Played[client] = false;
    HS_CancelAfkCountdown(client, false);
    HS_ResetClientAfkState(client, 0.0);
    HS_ClearRequest(client);
    g_HS_EverJoined[client] = false;
    g_HS_VoluntarySpec[client] = false;
    g_HS_RetryCooldown[client] = 0.0;
    if (IsFakeClient(client) || !HS_IsActive())
    {
        return;
    }
    int uid = GetClientUserId(client);
    if (uid <= 0)
    {
        return;
    }
    g_HS_DepartingUid[client] = uid;
    HS_RefreshAfkRoster(client);
    // player_bot_replace 可能早于 OnClientDisconnect 触发。
    for (int bot = 1; bot <= MaxClients; bot++)
    {
        if (g_HS_ReplacementOwnerUid[bot] == uid)
        {
            HS_RetireReplacement(bot, g_HS_ReplacementBotUid[bot], uid);
        }
    }
}

// ---------------------------------------------------------------- 玩家命令与事件
public Action HS_Command_JoinSeat(int client, int args)
{
    if (client <= 0 || client > MaxClients)
    {
        return Plugin_Handled;
    }
    if (!HS_IsActive())
    {
#if !defined TR_EMBEDDED_HUMAN_SEATS
        ReplyToCommand(client, "[HumanSeats] Survivor seat handoff is active only in Tank Run coop.");
#endif
        return Plugin_Continue;
    }
    HS_OnClientActivity(client, true);
    if (!HS_CanJoin(client))
    {
        ReplyToCommand(client, "[HumanSeats] You are already on a playable team.");
        return Plugin_Handled;
    }
    if (g_HS_Transitioning)
    {
        ReplyToCommand(client, "[HumanSeats] Map transition or round end in progress; please retry after round start.");
        return Plugin_Handled;
    }

    int uid = GetClientUserId(client);
    int ownedAlive = HS_FindOwnedBot(uid, true);
    if (ownedAlive > 0)
    {
        HS_QueueJoin(client, GetClientUserId(ownedAlive), true);
        ReplyToCommand(client, "[HumanSeats] Resuming your reserved survivor bot.");
        return Plugin_Handled;
    }
    int ownedDead = HS_FindOwnedBot(uid, false);
    if (ownedDead > 0)
    {
        ReplyToCommand(client, "[HumanSeats] Your reserved survivor is currently dead; wait for rescue or round restart.");
        return Plugin_Handled;
    }
    if (!HS_HasCapacity(uid))
    {
        ReplyToCommand(client, "[HumanSeats] All survivor seats are currently occupied.");
        return Plugin_Handled;
    }

    HS_QueueJoin(client, 0, true, true);
    ReplyToCommand(client, "[HumanSeats] Survivor seat requested.");
    return Plugin_Handled;
}

public Action HS_Cmd_JoinTeam(int client, const char[] command, int argc)
{
    if (!HS_IsActive() || !HS_IsHuman(client) || g_HS_Transitioning || argc < 1)
    {
        return Plugin_Continue;
    }
    char arg[32];
    GetCmdArg(1, arg, sizeof(arg));
    TrimString(arg);

    if (StrEqual(arg, "1") || StrEqual(arg, "spectator", false) || StrEqual(arg, "spec", false))
    {
        g_HS_Deploy[client].request = 0;
        g_HS_VoluntarySpec[client] = true;
        HS_ClearRequest(client);
        HS_CancelAfkCountdown(client, false);
        return Plugin_Continue;
    }
    if ((StrEqual(arg, "2") || StrEqual(arg, "survivor", false) || StrEqual(arg, "survivors", false))
        && HS_CanJoin(client))
    {
        g_HS_Deploy[client].request = 0;
        HS_OnClientActivity(client, true);
        int uid = GetClientUserId(client);
        int ownedAlive = HS_FindOwnedBot(uid, true);
        if (ownedAlive > 0)
        {
            HS_QueueJoin(client, GetClientUserId(ownedAlive), true);
        }
        else if (HS_FindOwnedBot(uid, false) == 0)
        {
            if (HS_HasCapacity(uid))
            {
                HS_QueueJoin(client, 0, true);
            }
            else
            {
                PrintToChat(client, "[HumanSeats] All survivor seats are currently occupied.");
                return Plugin_Handled;
            }
        }
    }
    return Plugin_Continue;
}

public Action HS_Cmd_Spectate(int client, const char[] command, int argc)
{
    if (HS_IsActive() && HS_IsHuman(client))
    {
        g_HS_Deploy[client].request = 0;
        g_HS_VoluntarySpec[client] = true;
        HS_ClearRequest(client);
        HS_CancelAfkCountdown(client, false);
    }
    return Plugin_Continue;
}

public void HS_Event_PlayerTeam(Event event, const char[] name, bool dontBroadcast)
{
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (!HS_IsHuman(client))
    {
        return;
    }
    int newTeam = event.GetInt("team");
    int oldTeam = event.GetInt("oldteam");
    if (newTeam == HS_TEAM_SURVIVOR) g_HS_Played[client] = true;
    else if (oldTeam == HS_TEAM_SURVIVOR || newTeam > HS_TEAM_SURVIVOR)
    {
        g_HS_Deploy[client].request = 0;
        HS_ClearRequest(client);
    }
    if (!HS_IsActive()) return;
    bool disconnect = event.GetBool("disconnect");
    HS_RefreshAfkRoster(disconnect || newTeam != HS_TEAM_SURVIVOR ? client : 0);
    if (disconnect)
    {
        return;
    }
    if (newTeam == HS_TEAM_SURVIVOR)
    {
        g_HS_EverJoined[client] = true;
        g_HS_VoluntarySpec[client] = false;
        HS_ClearRequest(client);
        HS_OnClientActivity(client, true);
    }
    else if (newTeam == HS_TEAM_SPECTATOR && oldTeam == HS_TEAM_SURVIVOR)
    {
        // 玩家从幸存者主动切旁观、进入游戏闲置或因挂机被转旁观：绝不自动拉回。
        g_HS_VoluntarySpec[client] = true;
        HS_ClearRequest(client);
        if (g_HS_AfkEvictingUid[client] != GetClientUserId(client))
        {
            // 若玩家是主动按“闲置（Idle）”，从进入闲置时刻开始重新计算闲置挂机时长。
            HS_CancelAfkCountdown(client, false);
            g_HS_AfkLastActive[client] = GetGameTime();
        }
    }
}

public void HS_Event_PlayerBotReplace(Event event, const char[] name, bool dontBroadcast)
{
    if (!HS_IsActive())
    {
        return;
    }
    int humanUid = event.GetInt("player");
    int botUid = event.GetInt("bot");
    int human = GetClientOfUserId(humanUid);
    int bot = GetClientOfUserId(botUid);
    if (humanUid <= 0 || bot <= 0)
    {
        return;
    }
    g_HS_ReplacementOwnerUid[bot] = humanUid;
    g_HS_ReplacementBotUid[bot] = botUid;

    if (human == 0 || g_HS_DepartingUid[human] == humanUid)
    {
        HS_RetireReplacement(bot, botUid, humanUid);
        return;
    }
    // 若正处于本插件挂机倒计时归零的转旁观过程，精确记录本次离队产生的对应 Bot userid。
    if (g_HS_AfkEvictingUid[human] == humanUid)
    {
        g_HS_AfkEvictedBotUid[human] = botUid;
        return;
    }
    // 玩家主动进入游戏“闲置（Idle）”状态：保留该替身 Bot 直到其归来或挂机倒计时结束并安全解绑，绝不强拉回来。
    if (HS_IsHuman(human))
    {
        g_HS_Deploy[human].request = 0;
        HS_RefreshAfkRoster(human);
        g_HS_VoluntarySpec[human] = true;
        HS_ClearRequest(human);
        g_HS_AfkLastActive[human] = GetGameTime();
        HS_CancelAfkCountdown(human, false);
    }
}

public void HS_Event_BotPlayerReplace(Event event, const char[] name, bool dontBroadcast)
{
    int botUid = event.GetInt("bot");
    int playerUid = event.GetInt("player");
    int human = GetClientOfUserId(playerUid);
    int bot = GetClientOfUserId(botUid);
    if (bot > 0 && g_HS_ReplacementBotUid[bot] == botUid)
        g_HS_ReplacementBotUid[bot] = g_HS_ReplacementOwnerUid[bot] = 0;
    if (HS_IsHuman(human))
    {
        g_HS_Played[human] = true;
        if (g_HS_Deploy[human].request)
        {
            if (g_HS_Deploy[human].botUid == botUid && g_HS_Deploy[human].userid == playerUid
                && (!bot || HS_Serial(bot) == g_HS_Deploy[human].botSerial))
                g_HS_Deploy[human].replaced = true;
            else g_HS_Deploy[human].request = 0;
        }
        g_HS_AfkEvictingUid[human] = g_HS_AfkEvictedBotUid[human] = 0;
        g_HS_EverJoined[human] = true;
        g_HS_VoluntarySpec[human] = false;
        HS_OnClientActivity(human, true);
    }
    if (g_HS_BotUid > 0 && botUid == g_HS_BotUid && playerUid == g_HS_HumanUid)
    {
        g_HS_ReplacementConfirmed = true;
    }
}

// ---------------------------------------------------------------- 席位上限与选择
bool HS_RequestIsCurrent(int client)
{
    return HS_IsActive() && !g_HS_Transitioning && HS_CanJoin(client)
        && !g_HS_VoluntarySpec[client]
        && g_HS_Requests[client].userid == GetClientUserId(client)
        && g_HS_Requests[client].serial == HS_Serial(client)
        && g_HS_Requests[client].deadline > GetGameTime()
        && g_HS_RetryCooldown[client] <= GetGameTime();
}

int HS_GetSeatLimit()
{
    int maximum = 4;
    if (g_HS_CapacityActive)
    {
        maximum = g_HS_AppliedLimit;
#if defined TR_EMBEDDED_HUMAN_SEATS
        // A smaller plan closes admission immediately while current owners
        // keep their places. The engine limit follows as those owners leave.
        int planned = g_HS_RestoreDeferred ? g_HS_PreviousSurvivorLimit : HS_PlannedSeats();
        if (planned > 0 && maximum > planned) maximum = planned;
#endif
        if (g_HS_SurvivorLimit != null && g_HS_SurvivorLimit.IntValue < maximum)
            maximum = g_HS_SurvivorLimit.IntValue;
    }
    else if (g_HS_SurvivorLimit != null && g_HS_SurvivorLimit.IntValue > 0)
    {
        maximum = g_HS_SurvivorLimit.IntValue;
    }
    return maximum;
}

int HS_CountOccupiedSeats(int &humanSurvivors, int &reservedAfkBots)
{
    humanSurvivors = 0;
    reservedAfkBots = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (HS_IsHuman(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR)
        {
            humanSurvivors++;
        }
        else if (HS_IsSurvivorBot(i))
        {
            int ownerClient = 0;
            if (HS_IsBotReservedByOnlineHuman(i, ownerClient) && GetClientTeam(ownerClient) != HS_TEAM_SURVIVOR)
            {
                reservedAfkBots++;
            }
        }
    }
    return humanSurvivors + reservedAfkBots;
}

bool HS_HasCapacity(int forHumanUid)
{
    if (forHumanUid > 0 && HS_FindOwnedBot(forHumanUid, true) > 0)
    {
        return true;
    }
    int humans = 0;
    int afkBots = 0;
    int occupied = HS_CountOccupiedSeats(humans, afkBots);
    return occupied < HS_GetSeatLimit();
}

void HS_StopOperation()
{
    g_HS_ActiveRequest = 0;
    g_HS_HumanUid = 0;
    g_HS_BotUid = 0;
    g_HS_CreationRequested = false;
    g_HS_ReplacementConfirmed = false;
    g_HS_OperationDeadline = 0.0;
    g_HS_VerifyAt = 0.0;
}

bool HS_BotCanBeAssigned(int bot, int humanUid)
{
    if (!HS_IsSurvivorBot(bot) || !IsPlayerAlive(bot))
    {
        return false;
    }
    int botUid = GetClientUserId(bot);
    if (g_HS_RetiredBotUid[bot] == botUid || HS_IsBotPendingAfkEviction(botUid))
    {
        return false;
    }
    int ownerUid = HS_OwnerUserId(bot);
    if (ownerUid < 0)
    {
        return false;
    }
    if (ownerUid == humanUid || ownerUid == 0)
    {
        return true;
    }
    int ownerClient = 0;
    return !HS_IsBotReservedByOnlineHuman(bot, ownerClient);
}

int HS_FindSeat(int human)
{
    int humanUid = GetClientUserId(human);
    int resumeUid = g_HS_Requests[human].resumeBot;
    if (resumeUid != 0)
    {
        int bot = GetClientOfUserId(resumeUid);
        return HS_BotCanBeAssigned(bot, humanUid) && HS_OwnerUserId(bot) == humanUid ? bot : 0;
    }
    int ownedAlive = HS_FindOwnedBot(humanUid, true);
    if (ownedAlive > 0 && HS_BotCanBeAssigned(ownedAlive, humanUid))
    {
        return ownedAlive;
    }
    int available = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!HS_BotCanBeAssigned(i, humanUid))
        {
            continue;
        }
        if (!g_HS_CreationRequested || g_HS_BotBeforeCreate[i] != GetClientUserId(i))
        {
            available = i;
            break;
        }
    }
    return available;
}

int HS_ChooseCharacter()
{
    int offset = L4D2_GetSurvivorSetMod() == 1 ? 4 : 0;
    int occupied = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR
            && HasEntProp(i, Prop_Send, "m_survivorCharacter"))
        {
            int relative = GetEntProp(i, Prop_Send, "m_survivorCharacter") - offset;
            if (relative >= 0 && relative < 4)
            {
                occupied |= 1 << relative;
            }
        }
    }
    for (int slot = 0; slot < 4; slot++)
    {
        if ((occupied & (1 << slot)) == 0)
        {
            return slot;
        }
    }
    return g_HS_CapacityActive ? GetRandomInt(0, 3) : SurvivorCharacter_First;
}

void HS_RequestBot()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        g_HS_BotBeforeCreate[i] = HS_IsSurvivorBot(i) ? GetClientUserId(i) : 0;
    }
    g_HS_CreationRequested = true;
    // L4D2Direct_AddSurvivorBot 直接走 CDirector::AddSurvivorBot，不要求场上已有存活幸存者。
    L4D2Direct_AddSurvivorBot(HS_ChooseCharacter());
}

void HS_FinishJoin(int human, bool success)
{
    if (HS_IsHuman(human) && GetClientUserId(human) == g_HS_HumanUid)
    {
        if (g_HS_Deploy[human].request == g_HS_ActiveRequest)
        {
            if (!success || GetGameTime() >= g_HS_OperationDeadline
                || (g_HS_VerifyAt > 0.0 && GetGameTime() >= g_HS_VerifyAt))
                g_HS_Deploy[human].request = 0;
            else
            {
                g_HS_Deploy[human].finished = true;
                for (int slot = 0; slot < 2; slot++)
                    g_HS_Deploy[human].initialSlot[slot] = HS_SlotRef(human, slot);
            }
        }
        if (g_HS_Requests[human].request == g_HS_ActiveRequest) HS_ClearRequest(human);
        if (success)
        {
            g_HS_Played[human] = true;
            g_HS_EverJoined[human] = true;
            g_HS_VoluntarySpec[human] = false;
            HS_OnClientActivity(human, false);
            #if defined TR_EMBEDDED_HUMAN_SEATS
            TR_DeathsDoor_OnHumanTakeOver(human, GetClientOfUserId(g_HS_BotUid));
            #endif
            if (g_HS_ReplacementConfirmed)
            {
                LogMessage("[HumanSeats] Survivor handoff confirmed: player userid=%d, bot userid=%d.", g_HS_HumanUid, g_HS_BotUid);
            }
            else if (g_HS_BotUid != 0)
            {
                LogMessage("[HumanSeats] Player reached survivors: player userid=%d, requested bot userid=%d.", g_HS_HumanUid, g_HS_BotUid);
            }
        }
        else
        {
            g_HS_RetryCooldown[human] = GetGameTime() + 1.0;
            if (GetClientTeam(human) == HS_TEAM_UNASSIGNED)
            {
                ChangeClientTeam(human, HS_TEAM_SPECTATOR);
            }
            PrintToChat(human, "[HumanSeats] No survivor seat could be assigned right now. Try !jg or !join.");
            LogMessage("[HumanSeats] Survivor handoff expired: player userid=%d, bot userid=%d.", g_HS_HumanUid, g_HS_BotUid);
        }
    }
    HS_StopOperation();
}

int HS_SelectNextRequester()
{
    int bestClient = 0;
    float bestTime = 0.0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!HS_RequestIsCurrent(i))
        {
            continue;
        }
        int uid = g_HS_Requests[i].userid;
        if (!HS_HasCapacity(uid))
        {
            continue;
        }
        if (bestClient == 0 || g_HS_Requests[i].requestedAt < bestTime)
        {
            bestClient = i;
            bestTime = g_HS_Requests[i].requestedAt;
        }
    }
    return bestClient;
}

void HS_ReconcileJoin()
{
    if (!HS_IsActive() || g_HS_Transitioning)
    {
        HS_StopOperation();
        return;
    }
    if (g_HS_HumanUid == 0)
    {
        int nextClient = HS_SelectNextRequester();
        if (nextClient <= 0)
        {
            return;
        }
        g_HS_HumanUid = g_HS_Requests[nextClient].userid;
        g_HS_ActiveRequest = g_HS_Requests[nextClient].request;
        g_HS_OperationDeadline = GetGameTime() + 2.5;
        if (g_HS_OperationDeadline > g_HS_Requests[nextClient].deadline)
            g_HS_OperationDeadline = g_HS_Requests[nextClient].deadline;
    }

    int human = GetClientOfUserId(g_HS_HumanUid);
    if (!HS_IsHuman(human))
    {
        HS_StopOperation();
        return;
    }
    if (GetClientTeam(human) == HS_TEAM_SURVIVOR)
    {
        HS_FinishJoin(human, true);
        return;
    }
    if (g_HS_Requests[human].request != g_HS_ActiveRequest
        || !HS_RequestIsCurrent(human) || GetGameTime() >= g_HS_OperationDeadline)
    {
        HS_FinishJoin(human, false);
        return;
    }
    if (g_HS_VerifyAt > 0.0)
    {
        if (GetGameTime() >= g_HS_VerifyAt)
        {
            HS_FinishJoin(human, false);
        }
        return;
    }

    if (HS_FindOwnedBot(g_HS_HumanUid, true) == 0 && HS_FindOwnedBot(g_HS_HumanUid, false) > 0)
    {
        HS_ClearRequest(human);
        HS_StopOperation();
        return;
    }

    int bot = HS_FindSeat(human);
    if (bot == 0 && !g_HS_CreationRequested && g_HS_Requests[human].resumeBot == 0)
    {
        if (!HS_HasCapacity(g_HS_HumanUid) || GetClientCount(false) >= MaxClients)
        {
            return;
        }
        HS_RequestBot();
        bot = HS_FindSeat(human);
    }
    if (bot == 0 || !HS_RequestIsCurrent(human) || !HS_BotCanBeAssigned(bot, g_HS_HumanUid)
        || !HS_HasCapacity(g_HS_HumanUid) || g_HS_Requests[human].request != g_HS_ActiveRequest)
    {
        return;
    }

    g_HS_BotUid = GetClientUserId(bot);
    bool starter = g_HS_Requests[human].starter && !g_HS_Played[human]
        && !g_HS_Requests[human].resumeBot && !HS_OwnerUserId(bot)
        && !HS_FindOwnedBot(g_HS_HumanUid, false);
    if (GetClientTeam(human) != HS_TEAM_UNASSIGNED)
    {
        ChangeClientTeam(human, HS_TEAM_UNASSIGNED);
    }
    if (!HS_RequestIsCurrent(human) || GetClientOfUserId(g_HS_BotUid) != bot || !HS_BotCanBeAssigned(bot, g_HS_HumanUid))
    {
        HS_FinishJoin(human, HS_IsHuman(human) && GetClientTeam(human) == HS_TEAM_SURVIVOR);
        return;
    }
    #if defined TR_EMBEDDED_HUMAN_SEATS
    TR_DeathsDoor_OnHumanTakeOverPre(human, bot);
    #endif
    if (HS_OwnerUserId(bot) != g_HS_HumanUid)
    {
        if (!L4D_SetHumanSpec(bot, human)) starter = false;
    }
    else starter = false;
    if (HS_RequestIsCurrent(human) && GetClientOfUserId(g_HS_BotUid) == bot
        && HS_IsSurvivorBot(bot) && HS_OwnerUserId(bot) == g_HS_HumanUid)
    {
        int request = g_HS_ActiveRequest;
        if (starter && g_HS_Requests[human].starter && request == g_HS_Requests[human].request && HS_Serial(human)
            && !g_HS_Played[human] && GetGameTime() < g_HS_OperationDeadline)
        {
            HS_Deployment pending;
            pending.request = request;
            pending.userid = g_HS_HumanUid;
            pending.serial = HS_Serial(human);
            pending.botUid = g_HS_BotUid;
            pending.botSerial = HS_Serial(bot);
            pending.round = g_HS_Round;
            pending.life = g_HS_Life[human];
            pending.deadline = g_HS_OperationDeadline;
            g_HS_Deploy[human] = pending;
        }
        bool accepted = L4D_TakeOverBot(human);
        if (g_HS_Deploy[human].request == request)
        {
            if (accepted) g_HS_Deploy[human].accepted = true;
            else g_HS_Deploy[human].request = 0;
        }
    }
    #if defined TR_EMBEDDED_HUMAN_SEATS
    TR_DeathsDoor_OnHumanTakeOver(human, bot);
    #endif
    if (HS_IsHuman(human) && GetClientTeam(human) == HS_TEAM_SURVIVOR)
    {
        HS_FinishJoin(human, true);
    }
    else
    {
        g_HS_VerifyAt = GetGameTime() + 0.5;
    }
}

// ---------------------------------------------------------------- Explicit first admission
bool HS_FreeToMove(int client)
{
    static const char pins[][] = {"m_tongueOwner", "m_pounceAttacker", "m_jockeyAttacker",
        "m_pummelAttacker", "m_carryAttacker"};
    for (int i = 0; i < sizeof(pins); i++)
        if (HasEntProp(client, Prop_Send, pins[i]) && GetEntPropEnt(client, Prop_Send, pins[i]) > 0)
            return false;
    return true;
}

bool HS_CurrentLife(int client, int request)
{
    return request && g_HS_Deploy[client].request == request && HS_IsActive() && !g_HS_Transitioning
        && g_HS_Deploy[client].round == g_HS_Round && g_HS_Deploy[client].life == g_HS_Life[client]
        && HS_IsHuman(client) && HS_Serial(client) == g_HS_Deploy[client].serial
        && GetClientUserId(client) == g_HS_Deploy[client].userid && !g_HS_VoluntarySpec[client]
        && GetClientTeam(client) == HS_TEAM_SURVIVOR && IsPlayerAlive(client);
}

bool HS_ReadyToDeploy(int client, int request)
{
    return HS_CurrentLife(client, request) && GetGameTime() < g_HS_Deploy[client].deadline
        && HS_Standing(client) && !HS_IsClientExemptFromAfk(client)
        && GetEntityMoveType(client) == MOVETYPE_WALK && HS_FreeToMove(client);
}

int HS_ItemOwner(int item)
{
    return GetEntPropEnt(item, Prop_Send, "m_hOwnerEntity");
}

void HS_DiscardLoose(int ref)
{
    int item = EntRefToEntIndex(ref);
    if (item > MaxClients && HS_ItemOwner(item) == -1) RemoveEntity(item);
}

bool HS_MatchesItem(int item, const char[] weapon, const char[] script)
{
    char actual[64];
    if (!GetEntityClassname(item, actual, sizeof(actual)) || !StrEqual(actual, weapon)) return false;
    if (!script[0]) return HasEntProp(item, Prop_Send, "m_iClip1")
        && GetEntProp(item, Prop_Send, "m_iClip1") > 0;
    if (!HasEntProp(item, Prop_Data, "m_strMapSetScriptName")) return false;
    GetEntPropString(item, Prop_Data, "m_strMapSetScriptName", actual, sizeof(actual));
    return StrEqual(script, actual);
}

// Prepare out of inventory. No give command, dropped copy or cheat flag change.
int HS_PrepareItem(const char[] weapon, const char[] script)
{
    int item = CreateEntityByName(weapon);
    if (item <= MaxClients) return INVALID_ENT_REFERENCE;
    int ref = EntIndexToEntRef(item);
    if (script[0] && !DispatchKeyValue(item, "melee_script_name", script))
    {
        HS_DiscardLoose(ref);
        return INVALID_ENT_REFERENCE;
    }
    if (DispatchSpawn(item) && EntRefToEntIndex(ref) == item && HS_ItemOwner(item) == -1)
    {
        if (HS_MatchesItem(item, weapon, script)) return ref;
        LogMessage("[HumanSeats] Spawned item failed class, clip or script check (%s %s).", weapon, script);
    }
    HS_DiscardLoose(ref);
    return INVALID_ENT_REFERENCE;
}

bool HS_Equipped(int client, int slot, int ref)
{
    int item = EntRefToEntIndex(ref);
    return item > MaxClients && GetPlayerWeaponSlot(client, slot) == item && HS_ItemOwner(item) == client;
}

int HS_SlotRef(int client, int slot)
{
    int item = GetPlayerWeaponSlot(client, slot);
    return item > MaxClients ? EntIndexToEntRef(item) : INVALID_ENT_REFERENCE;
}

void HS_EquipPrepared(int client, int request, int slot, int ref, const char[] weapon, const char[] script)
{
    int item = EntRefToEntIndex(ref);
    if (!HS_ReadyToDeploy(client, request) || item <= MaxClients || HS_ItemOwner(item) != -1)
    {
        HS_DiscardLoose(ref);
        return;
    }

    if (HS_SlotRef(client, slot) != g_HS_Deploy[client].initialSlot[slot])
    {
        HS_DiscardLoose(ref);
        LogMessage("[HumanSeats] Slot %d changed after takeover, left intact.", slot);
        return;
    }
    int old = GetPlayerWeaponSlot(client, slot);
    int backup = INVALID_ENT_REFERENCE;
    if (old != -1)
    {
        if (old <= MaxClients || HS_ItemOwner(old) != client)
        {
            HS_DiscardLoose(ref);
            LogMessage("[HumanSeats] Slot %d ownership uncertain, skipped.", slot);
            return;
        }
        backup = EntIndexToEntRef(old);
        if (!RemovePlayerItem(client, old))
        {
            HS_DiscardLoose(ref);
            LogMessage("[HumanSeats] Slot %d detach refused.", slot);
            return;
        }
    }

    if (HS_ReadyToDeploy(client, request) && GetPlayerWeaponSlot(client, slot) == -1
        && EntRefToEntIndex(ref) == item && HS_ItemOwner(item) == -1)
        EquipPlayerWeapon(client, item);

    if (HS_CurrentLife(client, request) && HS_Equipped(client, slot, ref)
        && HS_MatchesItem(item, weapon, script))
    {
        if (backup != INVALID_ENT_REFERENCE && EntRefToEntIndex(backup) == old
            && (HS_ItemOwner(old) == -1 || HS_ItemOwner(old) == client))
            RemoveEntity(old);
        return;
    }

    if (HS_CurrentLife(client, request) && HS_Equipped(client, slot, ref))
        RemovePlayerItem(client, item);
    HS_DiscardLoose(ref);
    if (backup != INVALID_ENT_REFERENCE && HS_CurrentLife(client, request)
        && GetPlayerWeaponSlot(client, slot) == -1 && EntRefToEntIndex(backup) == old
        && (HS_ItemOwner(old) == -1 || HS_ItemOwner(old) == client))
        EquipPlayerWeapon(client, old);
    if (backup != INVALID_ENT_REFERENCE && HS_CurrentLife(client, request) && HS_Equipped(client, slot, backup))
        LogMessage("[HumanSeats] Slot %d equip failed, original restored.", slot);
    else LogMessage("[HumanSeats] Slot %d equip failed, no verified rollback.", slot);
}

void HS_EquipPrimary(int client, int request)
{
    static const char guns[][] = {"weapon_smg", "weapon_smg_silenced", "weapon_smg_mp5",
        "weapon_pumpshotgun", "weapon_shotgun_chrome"};
    static const char models[][] = {
        "models/w_models/weapons/w_smg_uzi.mdl", "models/w_models/weapons/w_smg_a.mdl",
        "models/w_models/weapons/w_smg_mp5.mdl", "models/w_models/weapons/w_shotgun.mdl",
        "models/w_models/weapons/w_pumpshotgun_a.mdl"};
    int pool[sizeof(guns)], count;
    for (int i = 0; i < sizeof(guns); i++)
        if (IsModelPrecached(models[i]) && L4D2_IsValidWeapon(guns[i])) pool[count++] = i;
    if (!count)
    {
        LogMessage("[HumanSeats] No precached primary with a valid weapon definition, slot unchanged.");
        return;
    }
    // A random permutation gives equal first-success probability among spawnable entries.
    while (count > 0 && HS_ReadyToDeploy(client, request))
    {
        int pick = GetRandomInt(0, count - 1);
        int index = pool[pick];
        pool[pick] = pool[--count];
        int ref = HS_PrepareItem(guns[index], "");
        if (ref == INVALID_ENT_REFERENCE) continue;
        HS_EquipPrepared(client, request, 0, ref, guns[index], "");
        return;
    }
    LogMessage("[HumanSeats] No primary prepared, slot unchanged.");
}

void HS_EquipMelee(int client, int request)
{
    int table = FindStringTable("MeleeWeapons");
    int count = table == INVALID_STRING_TABLE ? 0 : GetStringTableNumStrings(table);
    int pool[64], used;
    char script[64];
    for (int i = 0; i < count && count <= sizeof(pool); i++)
    {
        int length = ReadStringTable(table, i, script, sizeof(script));
        if (length <= 0 || length >= sizeof(script) - 1) continue;
        bool valid = true;
        for (int j = 0; j < length; j++)
            if (!IsCharAlpha(script[j]) && !IsCharNumeric(script[j]) && script[j] != '_') valid = false;
        if (!valid || FindStringIndex(table, script) != i || L4D2_GetMeleeWeaponIndex(script) < 0) continue;
        pool[used++] = i;
    }
    if (!used)
    {
        LogMessage("[HumanSeats] No valid loaded melee script (table %d, count %d), secondary unchanged.", table, count);
        return;
    }
    while (used && HS_ReadyToDeploy(client, request))
    {
        int pick = GetRandomInt(0, used - 1);
        ReadStringTable(table, pool[pick], script, sizeof(script));
        pool[pick] = pool[--used];
        int ref = HS_PrepareItem("weapon_melee", script);
        if (ref == INVALID_ENT_REFERENCE) continue;
        HS_EquipPrepared(client, request, 1, ref, "weapon_melee", script);
        return;
    }
    LogMessage("[HumanSeats] No verified melee prepared (table count %d), secondary unchanged.", count);
}

// ---------------------------------------------------------------- Survivor placement only
bool HS_CanAnchor(int client, int other)
{
    if (other == client || (!HS_IsHuman(other) && !HS_IsSurvivorBot(other))
        || GetClientTeam(other) != HS_TEAM_SURVIVOR || !HS_Standing(other)
        || GetEntityMoveType(other) != MOVETYPE_WALK || !(GetEntityFlags(other) & FL_ONGROUND)
        || !HS_FreeToMove(other)) return false;
    int uid = GetClientUserId(other);
    if (!IsFakeClient(other)) return g_HS_DepartingUid[other] != uid && !g_HS_AfkEvictingUid[other];
    int owner = HS_OwnerUserId(other);
    if (uid == g_HS_Deploy[client].botUid || uid == g_HS_BotUid || g_HS_RetiredBotUid[other] == uid
        || HS_IsBotPendingAfkEviction(uid) || owner < 0 || owner == g_HS_Deploy[client].userid
        || L4D_IsInFirstCheckpoint(other)) return false;
    float pos[3];
    GetClientAbsOrigin(other, pos);
    Address area = view_as<Address>(L4D_GetNearestNavArea(pos, 32.0, false, true, true, 2));
    return area != Address_Null && !(L4D_GetNavArea_SpawnAttributes(area) & NAV_SPAWN_PLAYER_START);
}

// One survivor needs no flow. With several, only compare valid route distances.
// Equal flow keeps the lower client index. A failed anchor is excluded on retry.
int HS_LastSurvivor(int client, const bool skipped[MAXPLAYERS + 1])
{
    int count, first, best;
    float minimum;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (skipped[i] || !HS_CanAnchor(client, i)) continue;
        if (++count == 1)
        {
            first = i;
            continue;
        }
        if (count == 2)
        {
            minimum = L4D2Direct_GetFlowDistance(first);
            if (minimum > 0.0 && minimum < 10000000.0) best = first;
        }
        float flow = L4D2Direct_GetFlowDistance(i);
        if (flow > 0.0 && flow < 10000000.0 && (!best || flow < minimum))
        {
            best = i;
            minimum = flow;
        }
    }
    return count == 1 ? first : best;
}

public bool HS_TraceLanding(int entity, int mask, any ignore)
{
    return !ignore || (entity != (ignore & 255) && entity != (ignore >> 8));
}

bool g_HS_Unsafe;
public bool HS_CheckHazard(int entity, any wide)
{
    if (entity <= MaxClients || !IsValidEntity(entity)) return true;
    char name[64];
    GetEntityClassname(entity, name, sizeof(name));
    if (StrEqual(name, "inferno") || StrEqual(name, "insect_swarm") || StrEqual(name, "entityflame")
        || StrEqual(name, "env_fire") || (!wide && (StrContains(name, "door") != -1
        || StrEqual(name, "trigger_hurt") || StrEqual(name, "trigger_teleport")
        || StrEqual(name, "trigger_push") || StrEqual(name, "trigger_changelevel")
        || StrEqual(name, "func_movelinear") || StrEqual(name, "func_rotating"))))
    {
        g_HS_Unsafe = true;
        return false;
    }
    return true;
}

bool HS_ClearSite(float pos[3])
{
    if (TR_GetPointContents(pos) & (CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_SOLID | CONTENTS_PLAYERCLIP))
        return false;
    Address area = view_as<Address>(L4D_GetNearestNavArea(pos, 24.0, false, true, true, 2));
    if (area == Address_Null || L4D_NavArea_IsBlocked(area, 2, false)
        || FloatAbs(L4D_NavArea_GetZ(area, pos) - pos[2]) > 12.0
        || (L4D_GetNavArea_AttributeFlags(area) & (NAV_BASE_CLIFF | NAV_BASE_AVOID | NAV_BASE_CROUCH
            | NAV_BASE_JUMP | NAV_BASE_PLAYERCLIP | NAV_BASE_OUTSIDE_WORLD | NAV_BASE_HAS_ELEVATOR)))
        return false;
    float lo[3], hi[3];
    AddVectors(pos, {-28.0, -28.0, -8.0}, lo);
    AddVectors(pos, {28.0, 28.0, 84.0}, hi);
    g_HS_Unsafe = false;
    TR_EnumerateEntitiesBox(lo, hi, PARTITION_TRIGGER_EDICTS | PARTITION_NON_STATIC_EDICTS, HS_CheckHazard, 0);
    if (!g_HS_Unsafe) TR_EnumerateEntitiesSphere(pos, 320.0, PARTITION_NON_STATIC_EDICTS, HS_CheckHazard, 1);
    return !g_HS_Unsafe;
}

bool HS_Floor(float pos[3], float dx, float dy, float &height)
{
    float from[3], to[3], normal[3];
    from = pos;
    from[0] += dx;
    from[1] += dy;
    from[2] += 9.0;
    to = from;
    to[2] -= 18.0;
    Handle ray = TR_TraceRayFilterEx(from, to, MASK_PLAYERSOLID_BRUSHONLY, RayType_EndPoint,
        HS_TraceLanding, 0);
    bool safe = TR_DidHit(ray) && !TR_StartSolid(ray) && !TR_AllSolid(ray) && TR_GetEntityIndex(ray) == 0;
    if (safe)
    {
        TR_GetPlaneNormal(ray, normal);
        TR_GetEndPosition(to, ray);
        height = to[2];
        safe = normal[2] >= 0.85;
    }
    delete ray;
    return safe;
}

bool HS_ClearHull(float from[3], float to[3], int client, int anchor)
{
    float mins[3] = {-16.0, -16.0, 0.0}, maxs[3] = {16.0, 16.0, 72.0};
    Handle trace = TR_TraceHullFilterEx(from, to, mins, maxs, MASK_PLAYERSOLID,
        HS_TraceLanding, client | ((anchor ? anchor : client) << 8));
    bool clear = !TR_DidHit(trace) && !TR_StartSolid(trace) && !TR_AllSolid(trace);
    delete trace;
    return clear;
}

bool HS_LandingPoint(int client, int anchor, float feet[3], float pos[3])
{
    float floor;
    if (!HS_Floor(pos, 0.0, 0.0, floor) || FloatAbs(floor - feet[2]) > 6.0) return false;
    pos[2] = floor + 1.0;
    // The destination trace includes the anchor. Only the sweep from their feet ignores them.
    if (!HS_ClearHull(pos, pos, client, 0) || !HS_ClearSite(pos)) return false;
    // Some servers omit players from movement traces but still apply push-away.
    for (int i = 1; i <= MaxClients; i++)
    {
        if (i == client || !IsClientInGame(i) || !IsPlayerAlive(i)
            || (GetEntProp(i, Prop_Send, "m_usSolidFlags") & 4)) continue;
        float other[3];
        GetClientAbsOrigin(i, other);
        if (FloatAbs(pos[0] - other[0]) < 33.0 && FloatAbs(pos[1] - other[1]) < 33.0
            && FloatAbs(pos[2] - other[2]) < 72.0) return false;
    }
    float start[3], middle[3];
    start = feet;
    start[2] += 1.0;
    if (!HS_ClearHull(start, pos, client, anchor)) return false;
    AddVectors(start, pos, middle);
    ScaleVector(middle, 0.5);
    float height;
    if (!HS_Floor(middle, 0.0, 0.0, height) || FloatAbs(height - floor) > 6.0) return false;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            if ((x || y) && (!HS_Floor(pos, x * 15.0, y * 15.0, height)
                || FloatAbs(height - floor) > 5.0)) return false;
    return true;
}

void HS_PlaceSurvivor(int client, int request)
{
    static const float offsets[][2] = {
        {0.0, 0.0}, {40.0, 0.0}, {-40.0, 0.0}, {0.0, 40.0}, {0.0, -40.0},
        {36.0, 36.0}, {-36.0, 36.0}, {36.0, -36.0}, {-36.0, -36.0}};
    bool skipped[MAXPLAYERS + 1];
    int tried;
    for (int attempt = 0; attempt < MaxClients; attempt++)
    {
        int anchor = HS_LastSurvivor(client, skipped);
        if (!anchor) break;
        tried++;
        int serial = HS_Serial(anchor);
        float feet[3], pos[3];
        GetClientAbsOrigin(anchor, feet);
        for (int i = 0; i < sizeof(offsets); i++)
        {
            pos = feet;
            pos[0] += offsets[i][0];
            pos[1] += offsets[i][1];
            if (!HS_LandingPoint(client, anchor, feet, pos)) continue;
            if (!HS_ReadyToDeploy(client, request)) return;
            if (HS_LastSurvivor(client, skipped) != anchor || HS_Serial(anchor) != serial) break;
            float current[3];
            GetClientAbsOrigin(anchor, current);
            if (GetVectorDistance(current, feet) > 1.0) break;
            float stop[3];
            TeleportEntity(client, pos, NULL_VECTOR, stop);
            return;
        }
        skipped[anchor] = true;
    }
    if (!HS_CurrentLife(client, request)) return;
    if (tried) PrintToChat(client, "[HumanSeats] 队友位置已变动或附近无法安全站立，保留原位。");
    else PrintToChat(client, "[HumanSeats] 没有合格队友或无法比较路线进度，保留原位。");
}

void HS_ProcessDeployments()
{
    for (int client = 1; client <= MaxClients; client++)
    {
        int request = g_HS_Deploy[client].request;
        if (!request || !g_HS_Deploy[client].finished) continue;
        if (!HS_CurrentLife(client, request) || GetGameTime() >= g_HS_Deploy[client].deadline)
        {
            g_HS_Deploy[client].request = 0;
            LogMessage("[HumanSeats] Admission expired or life changed before deployment.");
            continue;
        }
        if (!g_HS_Deploy[client].accepted || !g_HS_Deploy[client].replaced
            || !HS_ReadyToDeploy(client, request)) continue;
        // Consume before calling any native which can cause a nested event.
        g_HS_Deploy[client].finished = false;
        HS_EquipPrimary(client, request);
        if (HS_ReadyToDeploy(client, request)) HS_EquipMelee(client, request);
        if (HS_ReadyToDeploy(client, request)) HS_PlaceSurvivor(client, request);
        if (g_HS_Deploy[client].request == request) g_HS_Deploy[client].request = 0;
    }
}

void HS_RemoveUnusedBots()
{
    if (!HS_IsActive() || g_HS_Transitioning)
    {
        return;
    }

    int humanSurvivors = 0;
    int aliveReservedBots = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (HS_IsHuman(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR)
        {
            humanSurvivors++;
        }
        else if (HS_IsSurvivorBot(i) && IsPlayerAlive(i))
        {
            int ownerClient = 0;
            if (HS_IsBotReservedByOnlineHuman(i, ownerClient))
            {
                aliveReservedBots++;
            }
        }
    }

    // 开局宽限期内若有真人在线连入，暂缓清理无主 Bot 以便首个连入玩家平滑接管。
    if (humanSurvivors == 0 && aliveReservedBots == 0
        && GetGameTime() < g_HS_ReadyAt && HS_CountConnectedHumans(0) > 0)
    {
        return;
    }

    // 分两轮：先清理已死亡的无主 Bot，再清理存活的无主 Bot，防止残存死 Bot 触发误团灭。
    for (int pass = 0; pass < 2; pass++)
    {
        bool wantAlive = (pass == 1);
        for (int bot = 1; bot <= MaxClients; bot++)
        {
            if (!HS_IsSurvivorBot(bot) || IsPlayerAlive(bot) != wantAlive)
            {
                continue;
            }
            int botUid = GetClientUserId(bot);
            if (botUid == g_HS_BotUid || g_HS_RetiredBotUid[bot] == botUid)
            {
                continue;
            }
            int ownerUid = HS_OwnerUserId(bot);
            if (ownerUid < 0)
            {
                continue;
            }
            if (g_HS_CreationRequested && g_HS_BotUid == 0 && g_HS_BotBeforeCreate[bot] != botUid
                && g_HS_RetiredBotUid[bot] != botUid && (ownerUid == 0 || ownerUid == g_HS_HumanUid))
            {
                continue;
            }
            // 在线真人的 AFK/Idle 替身保护持续至挂机倒计时结束并安全解绑为止。
            int ownerClient = 0;
            if (HS_IsBotReservedByOnlineHuman(bot, ownerClient))
            {
                continue;
            }
            HS_UnbindBotOwner(bot);
            g_HS_RetiredBotUid[bot] = botUid;
            LogMessage("[HumanSeats] Removing unused survivor bot: bot userid=%d, owner userid=%d.", botUid, ownerUid);
            KickClient(bot, "Unused survivor seat");
        }
    }
}

public Action HS_Timer_Reconcile(Handle timer)
{
    if (timer != g_HS_Timer) return Plugin_Stop;
    HS_CheckPluginConflict();
    if (!HS_IsActive())
    {
        HS_Suspend();
        return Plugin_Continue;
    }
    if (!IsServerProcessing() || !LibraryExists("left4dhooks") || g_HS_Transitioning)
    {
        return Plugin_Continue;
    }
    HS_UpdateSurvivorLimit();
    HS_CheckAfkPlayers();
    if (GetGameTime() >= g_HS_ReadyAt)
    {
        if (g_HS_CapacityActive && g_HS_QueueCapacityRoster)
        {
            g_HS_QueueCapacityRoster = false;
            for (int client = 1; client <= MaxClients; client++)
            {
                if (HS_CanJoin(client) && !g_HS_EverJoined[client] && !g_HS_VoluntarySpec[client] && !HS_RequestIsCurrent(client))
                {
                    HS_QueueJoin(client, 0, false);
                }
            }
        }
        HS_ReconcileJoin();
        HS_ProcessDeployments();
    }
    HS_RemoveUnusedBots();

    float now = GetGameTime();
    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_HS_Requests[i].userid == 0 || g_HS_Requests[i].deadline > now)
        {
            continue;
        }
        if (HS_CanJoin(i) && g_HS_Requests[i].userid == GetClientUserId(i) && g_HS_Requests[i].resumeBot == 0)
        {
            PrintToChat(i, "[HumanSeats] Survivor seat unavailable. Try !jg or !join when a seat opens.");
        }
        HS_ClearRequest(i);
    }
    return Plugin_Continue;
}

#if defined TR_EMBEDDED_HUMAN_SEATS
void HS_GetDiagnosticStats(int &humanSurvivors, int &reservedAfkBots, int &unownedBots, int &seatLimit, int &activeCountdowns)
{
    humanSurvivors = 0;
    reservedAfkBots = 0;
    unownedBots = 0;
    activeCountdowns = 0;
    seatLimit = HS_GetSeatLimit();
    for (int i = 1; i <= MaxClients; i++)
    {
        if (g_HS_AfkTimer[i] != null && g_HS_AfkCountdownUid[i] != 0)
        {
            activeCountdowns++;
        }
        if (HS_IsHuman(i) && GetClientTeam(i) == HS_TEAM_SURVIVOR)
        {
            humanSurvivors++;
        }
        else if (HS_IsSurvivorBot(i))
        {
            int ownerClient = 0;
            if (HS_IsBotReservedByOnlineHuman(i, ownerClient))
            {
                reservedAfkBots++;
            }
            else
            {
                unownedBots++;
            }
        }
    }
}
#endif
