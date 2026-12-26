// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run 综合控制中心 - 状态、依赖探测与诊断导出

#if defined _tankrun_status_included
 #endinput
#endif
#define _tankrun_status_included

char g_sLastDumpPath[PLATFORM_MAX_PATH];

// 普通依赖探测：只检查原生/扩展是否可用，不创建任何实体。
// 可在 OnPluginStart / 命令 / 定时器等任意上下文安全调用。
void TR_ProbeLibraries()
{
    g_bLeft4D = GetFeatureStatus(FeatureType_Native, "L4D2_SpawnTank") == FeatureStatus_Available;
    if (!g_bLeft4D)
    {
        g_bLeft4D = GetFeatureStatus(FeatureType_Native, "L4D_GetRandomPZSpawnPosition") == FeatureStatus_Available;
    }
    g_bSdkHooks = GetFeatureStatus(FeatureType_Native, "SDKHook") == FeatureStatus_Available;
}

// 运行态探测：需要运行中的地图和已就绪的实体系统（会创建 logic_script）。
// 只在 OnMapStart / OnConfigsExecuted 的延迟回调或游戏内命令中调用。
bool TR_ProbeRuntime()
{
    if (!TR_IsMapRunning())
    {
        g_bVValid = false;
        g_bVProbed = false;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "地图/实体系统未就绪，脚本探测已推迟");
        TR_Log("运行态探测跳过：地图或实体系统未就绪");
        return false;
    }
    g_bVProbed = false;
    bool ok = TR_VScriptProbe(true);
    TR_Log("运行态探测：Left4DHooks=%s SDKHooks=%s 模式=%s 脚本=%s",
        g_bLeft4D ? "可用" : "不可用",
        g_bSdkHooks ? "可用" : "不可用",
        TR_IsTankRunMode() ? "tankrun" : "其他",
        g_sVStatus);
    return ok;
}

// 供菜单/命令使用的组合探测：先做安全依赖探测，地图就绪时才做运行态探测。
void TR_ProbeDependencies()
{
    TR_ProbeLibraries();
    if (!TR_IsMapRunning())
    {
        g_bVValid = false;
        g_bVProbed = false;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "地图/实体系统未就绪，脚本探测已推迟");
        TR_Log("依赖探测：Left4DHooks=%s SDKHooks=%s（地图未运行，跳过脚本探测）",
            g_bLeft4D ? "可用" : "不可用", g_bSdkHooks ? "可用" : "不可用");
        return;
    }
    TR_ProbeRuntime();
}

// 只读安装结果，不重装 detour；文件在场、句柄已安装与功能开关分别报告。
void TR_Capability(int client, File file, const char[] key, const char[] state, const char[] reason)
{
    if (file != null) file.WriteLine("capability=%s state=%s reason=%s", key, state, reason);
    else TR_Reply(client, "%s %s（%s）", key, state, reason);
}

void TR_ReportHook(int client, File file, const char[] key, bool installed, const char[] data,
    const char[] failure, bool fromConf = false)
{
    char path[PLATFORM_MAX_PATH], reason[192];
    BuildPath(Path_SM, path, sizeof(path), "gamedata/%s.txt", data);
    bool present = FileExists(path);
    bool dhooks = TR_HasNative(fromConf ? "DynamicDetour.FromConf" : "DynamicDetour.DynamicDetour")
        && TR_HasNative("DynamicDetour.Enable");
    if (!dhooks || !present)
    {
        Format(reason, sizeof(reason), "%s%s.txt %s，安装记录=%d",
            dhooks ? "" : "缺 DHooks；", data, present ? "在场" : "缺失", installed);
        TR_Capability(client, file, key, installed ? "受限" : "关闭", reason);
    }
    else if (StrEqual(data, "tankrun_rocktarget") &&
        (!TR_HasNative("L4D_GetServerOS") || L4D_GetServerOS() != 0))
    {
        TR_Capability(client, file, key, installed ? "受限" : "关闭", "当前无法确认 Windows 平台");
    }
    else if (!installed)
    {
        TR_Capability(client, file, key, "关闭", failure);
    }
    else
    {
        bool checked = StrEqual(data, "tankrun_rocktarget");
        Format(reason, sizeof(reason), "%s %s", data,
            checked ? "安装时通过局部字节校验，未验证完整构建兼容性" : "安装成功，未独立核验构建与布局");
        TR_Capability(client, file, key, checked ? "可用" : "受限", reason);
    }
}

// 普通查看只筛当前环境并展示上次准入，不重载 GameData、不取 Director、不改变冷启锁。
bool TR_WipeStatus(char[] reason)
{
    if (g_bWipeColdStartRequired) return TR_WipeUnavailable(reason, g_sWipeColdReason);
    if (!TR_FeatureEnabled() || g_cvFastWipe.IntValue <= 0 || g_cvFastWipe.IntValue > 2)
        return TR_WipeUnavailable(reason, "开关关闭或范围无效");
    if (!g_bV23MapStarted || !TR_IsMapRunning()) return TR_WipeUnavailable(reason, "地图未就绪");
    if (!TR_WipeDependencies(reason) || !TR_WipeCheckFiles("tankrun_wipe", true, reason)
        || !TR_WipeCheckFiles("left4dhooks.l4d2", false, reason)) return false;
    if (!g_bWipeGamedataLoaded)
    {
        Format(reason, 128, "上次准入：%s", g_sWipeGate);
        return false;
    }
    if (!TR_FlowIsFastWipeAllowed()) return TR_WipeUnavailable(reason, "开关或模式不符");
    if (g_bWipeMapTransition || g_bWipeFinaleLeaving) return TR_WipeUnavailable(reason, "过图或终局");
    if (!TR_WipeDelayValid(g_cvWipeDelay.FloatValue)) return TR_WipeUnavailable(reason, "目标时间不适用");
    strcopy(reason, 128, "上次准入通过，事件时重新核验");
    return true;
}

void TR_ReportWipeEvent(int client, File file)
{
    if (file != null)
    {
        file.WriteLine("fast_wipe_round=%d round_events=%d total_events=%d event_id=%d event_round=%d duplicates=%d",
            g_iWipeRound, g_iWipeRoundEvents, g_iWipeEvents, g_iWipeEventId, g_iWipeEventRound, g_iWipeDuplicates);
        if (!g_iWipeEventId) return;
        file.WriteLine("fast_wipe_event_mode=%s scope=%d delay=%.3f humans=%d standing_humans=%d standing_bots=%d afk=%d transition=%d leaving=%d escape=%d",
            g_sWipeEventMode, g_iWipeEventScope, g_fWipeEventDelay, g_iWipeHumans, g_iWipeStandingHumans,
            g_iWipeStandingBots, g_bWipeEventAfk, g_bWipeEventTransition, g_bWipeEventLeaving, g_iWipeEventEscape);
        file.WriteLine("fast_wipe_event_reads=%d fast_wipe_event_writes=%d remaining=%.3f shortened=%d fade=%d readback=%s",
            g_iWipeEventReads, g_iWipeEventWrites, g_fWipeEventRemaining, g_iWipeShortened, g_iWipeFade, g_sWipeReadback);
        return;
    }
    TR_Reply(client, "团灭上次准入：%s", g_sWipeGate);
    TR_Reply(client, "回合 %d | mission_lost 本轮 %d / 总计 %d | 当前设置 %d | 冷启锁 %d",
        g_iWipeRound, g_iWipeRoundEvents, g_iWipeEvents, g_cvFastWipe.IntValue, g_bWipeColdStartRequired);
    if (!g_iWipeEventId) return;
    TR_Reply(client, "事件 #%d 回合 %d | %s 范围 %d 目标 %.3fs | 写后重复 %d",
        g_iWipeEventId, g_iWipeEventRound, g_sWipeEventMode, g_iWipeEventScope, g_fWipeEventDelay, g_iWipeDuplicates);
    TR_Reply(client, "队2真人 %d | 站立真人/Bot %d/%d | 挂机保护 %d 过图 %d 离场 %d 逃脱 %s",
        g_iWipeHumans, g_iWipeStandingHumans, g_iWipeStandingBots, g_bWipeEventAfk, g_bWipeEventTransition,
        g_bWipeEventLeaving, g_iWipeEventEscape < 0 ? "未查" : (g_iWipeEventEscape ? "是" : "否"));
    TR_Reply(client, "单次读写 %d/%d | %s | 计时器缩短 %s | 淡出%s", g_iWipeEventReads, g_iWipeEventWrites,
        g_sWipeReadback, g_iWipeShortened < 0 ? "未知" : (g_iWipeShortened ? "是" : "否"),
        g_iWipeFade == 1 ? "已提交" : (g_iWipeFade < 0 ? "未能发起" : "未请求"));
    if (g_fWipeEventRemaining >= 0.0) TR_Reply(client, "核验时剩余 %.3f 秒", g_fWipeEventRemaining);
    if (g_fWipeLastElapsed > 0.0) TR_Reply(client, "事件至 round_start 实测 %.3f 秒", g_fWipeLastElapsed);
    else TR_Reply(client, "事件至 round_start 未测");
}

bool TR_ReportCapabilities(int client, File file)
{
    char reason[128];
    bool active = TR_WipeStatus(reason);
    TR_Capability(client, file, "团灭计时器", active ? "可用" : "关闭", reason);
    TR_Capability(client, file, "团灭数据缓存", g_bWipeColdStartRequired ? "已锁定" : "提示",
        "更换模块、依赖、数据或撤销覆盖后，完整重启进程");
    TR_ReportHook(client, file, "首石禁拳", g_hFirstRockClawGate != null, "tankrun_firstrock", "签名或安装未成功");
    TR_ReportHook(client, file, "原版目标/骗石", g_bGlowNativeTargetReady, "tankrun_rocktarget", g_sGlowNativeStatus);
    TR_ReportHook(client, file, "目标接触", g_bGlowContactHookReady, "tankrun_rocktarget", "OnContact 未安装");
    TR_ReportHook(client, file, "原版骗拳", g_bBaitNativeCauseReady, "tankrun_rocktarget", g_sBaitNativeStatus);
    TR_ReportHook(client, file, "油桶归因", g_bFFFuelBarrelDetourReady, "tankrun_rocktarget",
        g_bFFPendingOsRetry ? "待平台探测" : "平台、签名、布局或安装未通过");
    TR_ReportHook(client, file, "死门前置", g_bDDGetScriptValueDetourReady, "left4dhooks.l4d2",
        "外部 GetScriptValueInt 配置或安装未通过", true);
    TR_Capability(client, file, "涉水参数读回", TR_HasNative("L4D2_GetScriptValueInt") ? "可用" : "关闭",
        "Left4DHooks L4D2_GetScriptValueInt 接口");
    TR_Capability(client, file, "原版生成", TR_HasNative("L4D2_SpawnTank") ? "可用" : "关闭", "L4D2_SpawnTank 接口");
    TR_Capability(client, file, "随机刷点", TR_HasNative("L4D_GetRandomPZSpawnPosition") ? "可用" : "关闭",
        "L4D_GetRandomPZSpawnPosition 接口");
    return active;
}

void TR_PrintStatus(int client)
{
    TR_ProbeLibraries();
    char mode[64];
    char map[128];
    char diff[32];
    TR_GetMode(mode, sizeof(mode));
    GetCurrentMap(map, sizeof(map));
    TR_GetDifficulty(diff, sizeof(diff));
    TR_Reply(client, "Tank Run 综合控制中心 v%s | 功能开关：%s", TR_VERSION,
        TR_FeatureEnabled() ? "开启" : "关闭");
    TR_PairReport(client, null);
    TR_Reply(client, "模式：%s | 地图：%s | 难度：%s | tick 间隔 %.4f 秒（%d tick）",
        mode, map, diff, TR_TickInterval(), RoundToNearest(TR_CurrentTickRate()));
    TR_Reply(client, "依赖：Left4DHooks 生成或刷点接口=%s | SDKHooks=%s | Tank Run 脚本=%s",
        g_bLeft4D ? "可用" : "不可用", g_bSdkHooks ? "可用" : "不可用", g_sVStatus);
    int nativeTanks = TR_CountTanks(false);
    if (g_TCConflict) TR_Reply(client, "容量冲突，统一生成与回收已暂停，移走重复件后冷启");
    int aiTanks = TR_CountTanks(true);
    TR_Reply(client, "Tank：AI %d 只 / 玩家 %d 只 | 自动生成：%s（间隔 %.3f 秒，每批 %d，目标 %d，0 按余量）",
        aiTanks, nativeTanks - aiTanks,
        g_cvAutoSpawn.BoolValue ? "开" : "关", g_cvAutoInterval.FloatValue, TR_BatchSize(), g_cvAutoLimit.IntValue);
    if (TR_IsTankRunMode())
    {
        int replicas = TC_GetLiveReplicas();
        bool mixed = TC_ManagedMode();
        TR_Reply(client, "统一生成：在场 %d（原生 %d，补位 %d，补位开关%s）| 领跑者离开安全区：%s | 阶段：%s",
            nativeTanks + replicas, nativeTanks, replicas, mixed ? "开" : "关",
            g_bHumanLeftStart ? "是" : "否", g_bFrontPhaseOpen ? "开放" : "暂停");
        char rule[64], sight[16];
        TR_LeadRuleLabel(rule, sizeof(rule));
        TR_LeadSightLabel(sight, sizeof(sight));
        TR_Reply(client, "刷点规则：%s | 最近候选射线：%s（含被拒点）", rule, sight);
    }
    int connected = GetClientCount(false);
    TR_Reply(client, "客户端槽位：%d/%d | 剩余 %d | 真人及交接预留 %d | 当前原版 Tank 上限 %d",
        connected, MaxClients, MaxClients - connected, TR_ReservedTankSlots(), TR_NativeTankLimit(nativeTanks));
    TR_Reply(client, "原版可用位 %d | 死亡未排队 %d | 全服待退 %d | 回收待定 %d | 请求/断线 %d/%d | 补位 %d",
        TR_FreeNativeSlots(), TR_CountDyingAiTankSlots(), TC_QueuedClients(), g_RetiringCount,
        g_KicksRequested, g_KickDisconnects, TC_GetLiveReplicas());
    TR_Reply(client, "首石优先：%s | 武器入口安装记录：%s | 投石视角：%s",
        TR_FirstRockEnabled() ? "开" : "关", g_hFirstRockClawGate != null ? "已加载" : "未加载",
        g_cvRockNoTurn.BoolValue ? "不改变视角（统一抬手前）" : "按投石类型设置");
    int hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit, hsCountdowns;
    HS_GetDiagnosticStats(hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit, hsCountdowns);
    TR_Reply(client, "真人席位：%s（%s）| 真人 %d / AFK替身 %d / 空闲Bot %d / 上限 %d",
        HS_IsActive() ? "运行中" : "未生效",
        g_HS_YieldedToOther ? "冲突暂停，移走重复件后冷启" : (g_HS_Enabled != null && g_HS_Enabled.BoolValue ? "内嵌模式" : "开关关闭"),
        hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit);
    TR_Reply(client, "挂机管理：阈值 %d 秒+10秒私有倒计时 | 倒计时中 %d 人 | 累计转旁观 %d 次 | 原生 director_afk_timeout=%d（%s）",
        g_HS_AfkTimeout != null ? g_HS_AfkTimeout.IntValue : 0, hsCountdowns, g_HS_StatAfkEvictions,
        g_HS_NativeAfkTimeout != null ? g_HS_NativeAfkTimeout.IntValue : -1,
        g_HS_ManagedNativeAfk ? "已托管防抢跑" : "原值");
    bool wipeActive = TR_ReportCapabilities(client, null);
    TR_Reply(client, "开场跳过：%s（累计 %d 次）| 团灭快进：%s（目标 %.2fs，累计 %d 次/回退 %d 次）",
        TR_FlowIsIntroAllowed() ? "生效" : "未生效", g_iStatIntroSkipped,
        wipeActive ? "可用" : "关闭", g_cvWipeDelay.FloatValue,
        g_iStatWipeAccelerated, g_iStatWipeFallbacks);
    TR_Reply(client, "团灭最近：%s | 全局槽核对 %d，计时器读/写 %d/%d", g_sWipeLastResult, g_iWipeSlotChecks, g_iWipeReads, g_iWipeWrites);
    TR_ReportWipeEvent(client, null);
    TR_Reply(client, "取消友伤：%s（拦截直接 %d / 延迟 %d / 油桶栈=%s）| 取消水中减速：%s（%s）",
        TR_NoFriendlyFireActive() ? "生效" : "未生效", g_iStatFFBlockedDirect, g_iStatFFBlockedDelayed,
        g_bFFFuelBarrelDetourReady ? "已安装" : "未安装",
        TR_NoWaterSlowdownActive() ? "生效" : "未生效", g_sWaterStatus);
    TR_Reply(client, "死门模式：%s（%s）",
        g_bDeathsDoorActive ? "开" : "关", g_sDeathsDoorLastResult);
    TR_Reply(client, "骗拳处死：%s（原版 %d / 补位 %d / 死亡阻断 %d / 障碍排除 %d / 原版因果=%s）",
        TR_BaitPunchEnabled() ? "开" : "关", g_iStatBaitPunchSlaysNative, g_iStatBaitPunchSlaysReplica,
        g_iStatBaitPunchBlockedDeath, g_iStatBaitPunchExcludedObstacle,
        TR_Bait_IsNativeCauseReady() ? "已安装" : "未安装");
    int brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel;
    int brEnv, brOver, brDet, brDefer, brPunchBlk;
    TR_BaitRockGetStats(brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel);
    TR_BaitRockGetFastStats(brEnv, brOver, brDet, brDefer, brPunchBlk);
    TR_Reply(client, "骗饼处死：%s（开关=%d 原版=%s | 待决 %d | 候选 %d/%d | 处死 %d/%d | 命中免死 %d | 取消 %d）",
        TR_BaitRockEnabled() ? "生效" : "未生效",
        (g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue) ? 1 : 0,
        TR_Glow_IsNativeTargetPathEnabled() ? "已安装" : "未安装", TR_BaitRockPendingCount(),
        brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel);
    TR_Reply(client, "骗饼细分：碎裂确证 %d（早到命中 %d）| 禁拳拦截 %d | 延迟快踢 %d/%d",
        brDet, TR_BaitRockEarlyHitCount(), brPunchBlk, TR_BaitRockDeferredKickCount(), brDefer);
    TR_BaitRockReport(client, null);
    TR_Reply(client, "仇恨提示：%s（本体锁定 %d / 原版目标=%s / 读数 %d / 锁定命中 %d）| 轮换跳过保护 %d / 延迟 %d",
        TR_RockGlowEnabled() ? "开" : "关", TR_Glow_CountActiveGroups(),
        TR_Glow_IsNativeTargetPathEnabled() ? "已安装" : "未安装", g_iStatGlowNativeReads, g_iStatGlowNativeLockHits,
        g_iStatRotateSkippedProtected, g_iStatRotateDeferred);
    TR_Reply(client, "累计：生成 %d（失败 %d）| 投石释放 %d | 投石拦截 %d+%d | 拳击 %d/%d | 首石成功 %d 超时 %d",
        g_iStatSpawns, g_iStatSpawnFail, g_iStatReleases, g_iStatThrowGateBlocked,
        g_iStatDelayedBlocked, g_iStatSwings, g_iStatHits, g_iStatFirstRockSuccess,
        g_iStatFirstRockTimeout);
    TR_Reply(client, "参数写入 %d 次 | 冲突 %d 次 | 记录原始值 %d 项 | 未实现功能见帮助菜单",
        g_iStatParamsWritten, g_iStatConflicts, TR_CountOriginals());
    TR_Reply(client, "时间换算：感知扫描 %.2f 秒 = %d tick（按引擎 tick 间隔，非固定值）",
        g_cvTargetScan.FloatValue, TR_SecondsToTicks(g_cvTargetScan.FloatValue));

    if (!g_bLeft4D)
    {
        TR_Reply(client, "警告：未探测到 Left4DHooks 生成和随机刷点接口。");
    }
    if (TR_IsTankRunMode() && !g_bVValid)
    {
        TR_Reply(client, "警告：tankrun 模式下脚本接口未连接，脚本参数不可读写。");
    }
}

int TR_CountOriginals()
{
    int count = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_bParamHasOriginal[i])
        {
            count++;
        }
    }
    return count;
}

void TR_WriteDiagnosticDump(char[] path, int maxlen)
{
    BuildPath(Path_SM, path, maxlen, "logs/tankrun_control_dump.txt");
    File file = OpenFile(path, "w");
    if (file == null)
    {
        TR_Log("诊断导出失败：无法写入 %s", path);
        path[0] = '\0';
        return;
    }

    char mode[64];
    char map[128];
    char diff[32];
    TR_GetMode(mode, sizeof(mode));
    GetCurrentMap(map, sizeof(map));
    TR_GetDifficulty(diff, sizeof(diff));

    bool mapRunning = TR_IsMapRunning();
    if (mapRunning && TR_IsTankRunMode()) TR_VScriptProbe(true);

    TR_ProbeLibraries();
    file.WriteLine("# Tank Run 综合控制中心 诊断快照");
    file.WriteLine("version=%s", TR_VERSION);
    file.WriteLine("batch=%s", TR_VERSION); // Keep the existing export key.
    TR_PairReport(0, file);
    file.WriteLine("game_time=%.2f tick_interval=%.6f tickrate=%.2f",
        GetGameTime(), TR_TickInterval(), TR_CurrentTickRate());
    file.WriteLine("map=%s mode=%s difficulty=%s", map, mode, diff);
    file.WriteLine("plugin_enabled=%d left4dhooks=%d sdkhooks=%d vscript_valid=%d",
        TR_FeatureEnabled() ? 1 : 0, g_bLeft4D ? 1 : 0, g_bSdkHooks ? 1 : 0, g_bVValid ? 1 : 0);
    file.WriteLine("vscript_status=%s", g_sVStatus);

    ConVar slotSetting = FindConVar("sv_setmax");
    int connected = GetClientCount(false);
    file.WriteLine("max_clients=%d connected_clients=%d free_client_slots=%d sv_setmax=%d",
        MaxClients, connected, MaxClients - connected, slotSetting == null ? -1 : slotSetting.IntValue);
    file.WriteLine("usable_native_slots=%d queued_clients=%d pending_retirements=%d kicks_requested=%d kick_disconnects=%d replacement_pending=%d",
        TR_FreeNativeSlots(), TC_QueuedClients(), g_RetiringCount, g_KicksRequested, g_KickDisconnects, g_bFrontReplacement);
    int directorTankCount = -1;
    if (mapRunning && GetFeatureStatus(FeatureType_Native, "L4D2_GetTankCount") == FeatureStatus_Available)
    {
        directorTankCount = L4D2_GetTankCount();
    }
    int nativeTanks = TR_CountTanks(false);
    int dyingAiSlots = TR_CountDyingAiTankSlots();
    int replicas = TC_GetLiveReplicas();
    int nativeLimit = TR_NativeTankLimit(nativeTanks);
    bool mixed = TC_ManagedMode();
    file.WriteLine("director_tank_count=%d live_tanks=%d dying_ai_tank_slots=%d director_vs_live_delta=%d mounted_gun_survivor=%d",
        directorTankCount, nativeTanks, dyingAiSlots,
        directorTankCount >= 0 ? directorTankCount - nativeTanks : 0,
        TR_FindMountedGunSurvivor());
    file.WriteLine("# note: director_tank_count includes dying Tanks during native 6s leave window (Body+0x1c==0)");
    file.WriteLine("front_live_total=%d front_replicas=%d front_limit=%d human_left_start=%d phase_open=%d",
        nativeTanks + replicas, replicas, TR_FrontEffectiveLimit(), g_bHumanLeftStart, g_bFrontPhaseOpen);
    file.WriteLine("configured_tank_limit=%d native_tank_limit=%d reserved_handoff_slots=%d replica_enabled=%d",
        g_cvAutoLimit.IntValue, nativeLimit, TR_ReservedTankSlots(), mixed);
    int hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit, hsCountdowns;
    HS_GetDiagnosticStats(hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit, hsCountdowns);
    file.WriteLine("human_seats_active=%d human_seats_yielded=%d humans=%d afk_bots=%d unowned_bots=%d seat_limit=%d afk_timeout=%d afk_countdowns=%d afk_evictions=%d native_afk_managed=%d native_afk_val=%d",
        HS_IsActive() ? 1 : 0, g_HS_YieldedToOther ? 1 : 0, hsHumans, hsAfkBots, hsUnownedBots, hsSeatLimit,
        g_HS_AfkTimeout != null ? g_HS_AfkTimeout.IntValue : 0, hsCountdowns, g_HS_StatAfkEvictions,
        g_HS_ManagedNativeAfk ? 1 : 0, g_HS_NativeAfkTimeout != null ? g_HS_NativeAfkTimeout.IntValue : -1);
    file.WriteLine("skip_intro_allowed=%d skip_intro_count=%d skip_intro_last_elapsed=%.2f",
        TR_FlowIsIntroAllowed() ? 1 : 0, g_iStatIntroSkipped, g_fIntroLastElapsed);
    bool wipeActive = TR_ReportCapabilities(0, file);
    TR_ReportWipeEvent(0, file);
    file.WriteLine("fast_wipe_slot_checks=%d fast_wipe_requires_restart=%d",
        g_iWipeSlotChecks, g_bWipeColdStartRequired ? 1 : 0);
    file.WriteLine("fast_wipe_setting=%d fast_wipe_gate=%s fast_wipe_reads=%d fast_wipe_writes=%d",
        g_cvFastWipe.IntValue, g_sWipeGate, g_iWipeReads, g_iWipeWrites);
    file.WriteLine("fast_wipe_allowed=%d fast_wipe_delay=%.2f fast_wipe_gamedata=%d fast_wipe_offset=%d fast_wipe_count=%d fast_wipe_fallbacks=%d fast_wipe_last_elapsed=%.2f fast_wipe_last_result=%s",
        wipeActive ? 1 : 0, g_cvWipeDelay.FloatValue, g_bWipeGamedataLoaded ? 1 : 0,
        g_iOffDirectorRestartTimer, g_iStatWipeAccelerated, g_iStatWipeFallbacks, g_fWipeLastElapsed, g_sWipeLastResult);
    file.WriteLine("no_friendly_fire=%d ff_blocked_direct=%d ff_blocked_delayed=%d ff_barrel_detour=%d",
        TR_NoFriendlyFireActive() ? 1 : 0, g_iStatFFBlockedDirect, g_iStatFFBlockedDelayed, g_bFFFuelBarrelDetourReady ? 1 : 0);
    file.WriteLine("no_water_slowdown=%d water_applied=%d water_status=%s",
        TR_NoWaterSlowdownActive() ? 1 : 0, g_bWaterApplied ? 1 : 0, g_sWaterStatus);
    file.WriteLine("deaths_door_active=%d deaths_door_cvar=%d deaths_door_last=%s",
        g_bDeathsDoorActive ? 1 : 0, g_cvDeathsDoor != null ? g_cvDeathsDoor.IntValue : 0, g_sDeathsDoorLastResult);
    file.WriteLine("bait_punch_enabled=%d bait_native_cause_ready=%d bait_slays_native=%d bait_slays_replica=%d bait_blocked_death=%d bait_excluded_obstacle=%d",
        TR_BaitPunchEnabled() ? 1 : 0, TR_Bait_IsNativeCauseReady() ? 1 : 0, g_iStatBaitPunchSlaysNative, g_iStatBaitPunchSlaysReplica,
        g_iStatBaitPunchBlockedDeath, g_iStatBaitPunchExcludedObstacle);
    int brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel;
    int brEnv, brOver, brDet, brDefer, brPunchBlk;
    TR_BaitRockGetStats(brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel);
    TR_BaitRockGetFastStats(brEnv, brOver, brDet, brDefer, brPunchBlk);
    file.WriteLine("bait_rock_enabled=%d bait_rock_cvar=%d bait_rock_native_ready=%d bait_rock_pending=%d bait_rock_cand_native=%d bait_rock_cand_replica=%d bait_rock_slays_native=%d bait_rock_slays_replica=%d bait_rock_blocked_hit=%d bait_rock_cancelled=%d bait_rock_native_status=%s",
        TR_BaitRockEnabled() ? 1 : 0, (g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue) ? 1 : 0,
        TR_Glow_IsNativeTargetPathEnabled() ? 1 : 0, TR_BaitRockPendingCount(),
        brCandN, brCandR, brSlayN, brSlayR, brHit, brCancel, g_sGlowNativeStatus);
    file.WriteLine("bait_rock_slay_envelope=%d bait_rock_slay_overshoot=%d bait_rock_slay_detonate=%d bait_rock_early_hits=%d bait_rock_punch_blocked=%d bait_rock_defer_kick_active=%d bait_rock_defer_kick_total=%d",
        brEnv, brOver, brDet, TR_BaitRockEarlyHitCount(), brPunchBlk, TR_BaitRockDeferredKickCount(), brDefer);
    TR_BaitRockReport(0, file);
    file.WriteLine("rock_glow_enabled=%d glow_live_proxies=%d glow_peak_proxies=%d glow_active_groups=%d glow_overflow=%d glow_native_path=%d",
        TR_RockGlowEnabled() ? 1 : 0, g_iGlowLiveProxies, g_iGlowPeakProxies,
        TR_Glow_CountActiveGroups(), g_iGlowOverflowCount, TR_Glow_IsNativeTargetPathEnabled() ? 1 : 0);
    file.WriteLine("rotate_skipped_protected=%d rotate_deferred=%d",
        g_iStatRotateSkippedProtected, g_iStatRotateDeferred);
    if (TR_IsTankRunMode())
    {
        char sight[16];
        TR_LeadSightLabel(sight, sizeof(sight));
        file.WriteLine("spawn_visibility_setting=%d spawn_cover_required=%d", g_cvSpawnVisibility.IntValue, TR_LeadSpawnNeedsCover() ? 1 : 0);
        file.WriteLine("spawn_last_candidate_sight=%s", sight);
    }

    file.WriteLine("# 脚本字段");
    file.WriteLine("SessionState.SpawnInterval=%.2f", g_fVSpawnInterval);
    file.WriteLine("SessionOptions.cm_TankLimit=%d", g_iVTankLimit);
    file.WriteLine("SessionState.DoubleTanks=%d", g_bVDoubleTanks ? 1 : 0);
    file.WriteLine("SessionState.SpawnTankThink=%d", g_bVThink ? 1 : 0);
    file.WriteLine("SessionState.TankHealth=%d", g_iVTankHealth);

    file.WriteLine("# 参数（kind: 0=引擎 1=插件 2=脚本；unit: 1=整数）");
    for (int i = 0; i < g_iParamCount; i++)
    {
        float value;
        bool readable = TR_ParamRead(i, value);
        char current[32];
        if (readable)
        {
            Format(current, sizeof(current), "%.4f", value);
        }
        else
        {
            strcopy(current, sizeof(current), "unavailable");
        }
        file.WriteLine("param=%s kind=%d section=%d current=%s original=%s writes=%d verified=%d note=%s",
            g_sParamName[i], g_iParamKind[i], g_iParamSection[i], current,
            g_bParamHasOriginal[i] ? "recorded" : "none", g_iParamWriteCount[i],
            g_bParamVerified[i] ? 1 : 0, g_sParamNote[i]);
    }

    file.WriteLine("# Tank 实例");
    file.WriteLine("live_ai_tanks=%d peak_live_ai_tanks=%d", TR_CountTanks(true), g_iPeakLiveAiTanks);
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!TR_IsTankClient(i))
        {
            continue;
        }
        file.WriteLine("tank client=%d userid=%d ai=%d tracked=%d hp=%d maxhp=%d spawn_age=%.1f",
            i, GetClientUserId(i), IsFakeClient(i) ? 1 : 0, g_bTankTracked[i] ? 1 : 0,
            GetClientHealth(i), GetEntProp(i, Prop_Data, "m_iMaxHealth"),
            g_fTankSpawnTime[i] > 0.0 ? GetGameTime() - g_fTankSpawnTime[i] : -1.0);
        if (!g_bTankTracked[i])
        {
            continue;
        }
        file.WriteLine("  state first_contact=%d first_age=%.1f first_done=%d window=%d deadline=%.1f abs_deadline=%.1f attempts=%d strategy_off=%d staggering=%d stamina=%.1f",
            g_bTankFirstContact[i] ? 1 : 0,
            g_fTankFirstContactTime[i] > 0.0 ? GetGameTime() - g_fTankFirstContactTime[i] : -1.0,
            g_bTankFirstRockDone[i] ? 1 : 0,
            g_bTankRockWindow[i] ? 1 : 0, g_fTankRockDeadline[i], g_fTankRockAbsoluteDeadline[i],
            g_iTankRockAttempts[i], g_bTankStrategyOff[i] ? 1 : 0,
            TR_IsTankStaggering(i) ? 1 : 0, TR_GetTankStamina(i));
        file.WriteLine("  counts rock=%d blocked=%d swing=%d hit=%d overrides=%d last_activity=%d chosen_target=%d",
            g_iTankReleaseCount[i], g_iTankBlockedCount[i], g_iTankSwingCount[i],
            g_iTankHitCount[i], g_iTankOverrides[i], g_iTankLastActivity[i],
            g_iTankChosenTarget[i]);
        char detail[512];
        TR_FormatTankDetail(i, detail, sizeof(detail));
        file.WriteLine("%s", detail);
    }

    file.WriteLine("native_gate=%d auto_count=%d batch_requested=%d batch_confirmed=%d", TR_NativeGate(), TR_BatchSize(), g_BatchRequested, g_BatchSent);
    file.WriteLine("auto_spawn_interval=%.2f ticks=%d roundtrip=%.4f", g_cvAutoInterval.FloatValue, TR_SecondsToTicks(g_cvAutoInterval.FloatValue), TR_TicksToSeconds(TR_SecondsToTicks(g_cvAutoInterval.FloatValue)));
    file.WriteLine("# 统计");
    file.WriteLine("spawns=%d spawn_fail=%d releases=%d blocked_gate=%d blocked_delay=%d activation_no_release=%d stagger_cancel=%d quick_firstrock=%d swings=%d hits=%d overrides=%d firstrock_ok=%d firstrock_timeout=%d params_written=%d conflicts=%d",
        g_iStatSpawns, g_iStatSpawnFail, g_iStatReleases, g_iStatThrowGateBlocked,
        g_iStatDelayedBlocked, g_iStatActivationNoRelease, g_iStatThrowStaggerCancel, g_iStatQuickFirstRock, g_iStatSwings, g_iStatHits, g_iStatOverrides,
        g_iStatFirstRockSuccess, g_iStatFirstRockTimeout, g_iStatParamsWritten, g_iStatConflicts);

    delete file;
    strcopy(g_sLastDumpPath, sizeof(g_sLastDumpPath), path);
    TR_Log("诊断文件已写入 %s", path);
}
