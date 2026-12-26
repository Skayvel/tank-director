// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run 综合控制中心 - 控制台命令与诊断（M11）

#if defined _tankrun_diag_included
 #endinput
#endif
#define _tankrun_diag_included

bool TR_CommandAccess(int client, int flags)
{
#if defined TR_STANDARD
    if (IsDedicatedServer())
        return client == 0 || (TR_LocalHost(client) && CheckCommandAccess(client,
            flags == ADMFLAG_CONFIG ? "tankrun_config" : "tankrun_status", flags, true));
#endif
    if (!TR_LocalHost(client))
    {
        TR306_MenuRefused(client);
        return false;
    }
    if (!CheckCommandAccess(client, "sm_tank", flags))
    {
        TR_Reply(client, "房主命令权限检查未通过，请核对标准框架及本地身份");
        return false;
    }
    return true;
}

public Action Command_TankMenu(int client, int args)
{
    if (client == 0)
    {
        TR_Reply(client, "请在游戏聊天输入 !tank。");
        return Plugin_Handled;
    }
    if (!TR_CanOpen(client))
    {
        TR306_MenuRefused(client);
        return Plugin_Handled;
    }
    TR_Audit("event=tr306_main slot=%d host=%d", client, TR_LocalHost(client));
    TR_OpenGroup(client, 1);
    return Plugin_Handled;
}

public Action Command_TankMenu2(int client, int args)
{
    if (client == 0)
    {
        TR_Reply(client, "请在游戏聊天输入 !tank2。");
        return Plugin_Handled;
    }
    if (!TR_CanOpen(client))
    {
        TR306_MenuRefused(client);
        return Plugin_Handled;
    }
    TR_OpenGroup(client, 2);
    return Plugin_Handled;
}

public Action Command_Status(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_GENERIC))
    {
        return Plugin_Handled;
    }
    TR_PrintStatus(client);
    return Plugin_Handled;
}

public Action Command_Diag(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_GENERIC))
    {
        return Plugin_Handled;
    }
    TR_ProbeDependencies();
    TR_PrintStatus(client);
    char path[PLATFORM_MAX_PATH];
    TR_WriteDiagnosticDump(path, sizeof(path));
    if (path[0] != '\0')
    {
        TR_Reply(client, "诊断文件：%s", path);
    }
    return Plugin_Handled;
}

public Action Command_Dump(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_GENERIC))
    {
        return Plugin_Handled;
    }
    char path[PLATFORM_MAX_PATH];
    TR_WriteDiagnosticDump(path, sizeof(path));
    if (path[0] == '\0')
    {
        TR_Reply(client, "诊断导出失败，请查看 sourcemod 日志");
        return Plugin_Handled;
    }
    TR_Reply(client, "诊断文件：%s", path);
    return Plugin_Handled;
}

// Keep the one-shot count independent of the automatic batch ConVar.
int TR_OnceCount(const char[] text)
{
    float count;
    if (strlen(text) >= 63 || !TR_Number(text, count, true) || count < 1.0) return 0;
    return RoundToNearest(count);
}

public Action Command_Spawn(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    TR_SpawnMode mode = view_as<TR_SpawnMode>(g_cvSpawnMode.IntValue);
    int once;
    if (args > 1)
    {
        TR_Reply(client, "!tank_spawn [单批数量或方式]");
        return Plugin_Handled;
    }
    if (args == 1)
    {
        char arg[64];
        GetCmdArg(1, arg, sizeof(arg));
        once = TR_OnceCount(arg);
        if (once > 0)
        {
            if (!TR_IsTankRunMode())
            {
                TR_Reply(client, "指定单批数量仅适用于 Tank Run");
                return Plugin_Handled;
            }
        }
        else if (StrEqual(arg, "native", false))
        {
            mode = TRSP_NATIVE;
        }
        else if (StrEqual(arg, "band", false))
        {
            mode = TRSP_BAND;
        }
        else if (StrEqual(arg, "aim", false))
        {
            mode = TRSP_AIM;
        }
        else if (StrEqual(arg, "script", false) || StrEqual(arg, "vscript", false))
        {
            mode = TRSP_VSCRIPT;
        }
        else if (StrEqual(arg, "near", false))
        {
            mode = TRSP_NEAR;
        }
        else
        {
            TR_Reply(client, "数量或方式无效：%s（正整数或 native/band/aim/script/near）", arg);
            return Plugin_Handled;
        }
    }
    char message[192];
    int tank = TR_SpawnNow(client, mode, message, sizeof(message), once);
    TR_Reply(client, "%s", message);
    TR_Log("命令生成：发起者=%d 方式=%d 结果=%d", client, mode, tank);
    return Plugin_Handled;
}

public Action Command_Clear(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    int killed = TR_KillAllTanks("命令清理");
    TR_Reply(client, "已清理 %d 只 AI Tank", killed);
    return Plugin_Handled;
}

public Action Command_KillTank(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG)) return Plugin_Handled;
    char target[32];
    if (args != 1 || !GetCmdArg(1, target, sizeof(target)))
    {
        TR_Reply(client, "用法：!tank_kill <Tank客户端编号|oldest|newest>");
        return Plugin_Handled;
    }
    int tank;
    if (StrEqual(target, "oldest", false) || StrEqual(target, "newest", false))
        tank = TR_FindBirthOrderedTank(StrEqual(target, "newest", false));
    else if (StringToIntEx(target, tank) != strlen(target))
        tank = 0;
    if (!TR_IsAiTank(tank))
    {
        TR_Reply(client, "没有对应的存活 AI Tank，或出生顺序不可确认。可从 Tank 列表选择具体编号。");
        return Plugin_Handled;
    }
    bool killed = TR_KillTank(tank, "管理员命令处死", true);
    TR_Reply(client, "Tank #%d：%s", tank, killed ? "已处死" : "未确认退场");
    return Plugin_Handled;
}

void TR_ThrowReadback(int client, const char[] key)
{
    int idx = TR_FindParamByName(key);
    float value;
    if (idx < 0 || !TR_ParamRead(idx, value))
    {
        TR_Reply(client, "%s 不可用", key);
        return;
    }
    char actual[32], registered[32] = "-", original[32] = "-", saved[32] = "-";
    TR_FormatNumber(value, actual, sizeof(actual));
    if (TR_ParamDefault(idx, value)) TR_FormatNumber(value, registered, sizeof(registered));
    if (g_bParamHasOriginal[idx]) TR_FormatNumber(g_fParamOriginal[idx], original, sizeof(original));
    if (TR_ReadSessionParam(idx, value)) TR_FormatNumber(value, saved, sizeof(saved));
    TR_Reply(client, "%s 当前 %s 注册默认 %s 首次备份 %s 会话 %s", key, actual, registered, original, saved);
}

void TR_ShowThrowComparison(int client)
{
    TR_Reply(client, "v2.3.3 对照：%s（- 表示无有效记录）",
        g_ThrowComparison ? "开，暂停单克、配对和飞石提示" : "关");
    TR_ThrowReadback(client, "tankrun_firstrock_enabled");
    TR_ThrowReadback(client, "tank_throw_allow_range");
    TR_ThrowReadback(client, "tankrun_rock_types");
    TR_ThrowReadback(client, "z_tank_throw_force");
    TR_ThrowReadback(client, "tankrun_rock_force_scale");
    TR_ThrowReadback(client, "tankrun_rock_min_delay");
    TR_ThrowReadback(client, "tankrun_rock_recovery");
    TR_ThrowReadback(client, "tankrun_rock_no_turn");
    TR_ThrowReadback(client, "tankrun_rock_after_delay");
    TR_ThrowReadback(client, "tankrun_rock_keep_loft");
    for (int i = 0; i < sizeof(TR_RockViewParams); i++) TR_ThrowReadback(client, TR_RockViewParams[i]);
}

// Console convenience only. Settings and presets keep their canonical keys.
int TR_CommandParameter(const char[] name)
{
    int idx = TR_FindParamByName(name);
    if (idx >= 0) return idx;
    if (StrEqual(name, "auto_count", false)) return TR_FindParamByName("tankrun_auto_count");
    if (StrEqual(name, "auto_limit", false)) return TR_FindParamByName("tankrun_auto_limit");
    if (StrEqual(name, "player_limit", false)) return TR_FindParamByName("tankrun_player_limit");
    if (StrEqual(name, "capacity_enabled", false)) return TR_FindParamByName("tankrun_capacity_enabled");
    return -1;
}

public Action Command_Set(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    char name[64];
    if (args > 0) GetCmdArg(1, name, sizeof(name));
    ConVar flag;
    if (StrEqual(name, "tankrun_enabled", false)) flag = g_cvEnabled;
    else if (StrEqual(name, "tankrun_debug", false) || StrEqual(name, "debug", false)) flag = g_cvDebug;
    else if (StrEqual(name, "tankrun_log_events", false) || StrEqual(name, "log_events", false)) flag = g_cvLogEvents;
    else if (StrEqual(name, "tankrun_trace_events", false) || StrEqual(name, "trace_events", false)) flag = g_cvTraceEvents;
    if (flag != null)
    {
        char raw[8];
        if (args == 2 && GetCmdArg(2, raw, sizeof(raw)) == 1 && (raw[0] == '0' || raw[0] == '1'))
            flag.SetInt(raw[0] - '0');
        else if (args != 1)
        {
            TR_Reply(client, "仅接受 0 或 1，省略数值可查询");
            return Plugin_Handled;
        }
        TR_Reply(client, "%s=%d", name, flag.BoolValue);
        return Plugin_Handled;
    }
    if (StrEqual(name, "throw233"))
    {
        char arg[8];
        if (args == 1) TR_ShowThrowComparison(client);
        else if (args == 2 && GetCmdArg(2, arg, sizeof(arg)) == 1 && (arg[0] == '0' || arg[0] == '1'))
            TR_SetThrowComparison(client, arg[0] == '1');
        else TR_Reply(client, "!tank_set throw233 [1 开 | 0 关]，省略数值核对参数");
        return Plugin_Handled;
    }
    if (args != 2)
    {
        TR_Reply(client, "用法：!tank_set <参数名> <数值>（参数名清单见 !tank_params）");
        return Plugin_Handled;
    }
    char valueText[64];
    GetCmdArg(2, valueText, sizeof(valueText));

    int idx = TR_CommandParameter(name);
    if (idx < 0)
    {
        TR_Reply(client, "未知参数：%s（使用 !tank_params 查看已注册参数）", name);
        return Plugin_Handled;
    }
    float value;
    if (strlen(valueText) >= sizeof(valueText)-1 || !TR_Number(valueText, value, g_bParamInt[idx]) || !TR_ValidValue(idx, value))
    {
        TR_Reply(client, "数值无效或越界");
        return Plugin_Handled;
    }
    TR_SetAndReport(client, idx, value);
    return Plugin_Handled;
}

public Action Command_Restore(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    if (args < 1)
    {
        TR_Reply(client, "用法：!tank_restore <参数名|all>");
        return Plugin_Handled;
    }
    char name[64];
    GetCmdArg(1, name, sizeof(name));
    if (StrEqual(name, "all", false))
    {
        TR_Restore(client);
        return Plugin_Handled;
    }
    int idx = TR_CommandParameter(name);
    if (idx < 0)
    {
        TR_Reply(client, "未知参数：%s", name);
        return Plugin_Handled;
    }
    TR_Restore(client, idx);
    return Plugin_Handled;
}

public Action Command_Params(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_GENERIC))
    {
        return Plugin_Handled;
    }
    for (int i = 0; i < g_iParamCount; i++)
    {
        float value;
        char text[32];
        if (TR_ParamRead(i, value))
        {
            Format(text, sizeof(text), "%.4f", value);
        }
        else
        {
            strcopy(text, sizeof(text), "unavailable");
        }
        ReplyToCommand(client, "%s = %s（%s，分区 %d）", g_sParamName[i], text, g_sParamLabel[i],
            g_iParamSection[i]);
    }
    return Plugin_Handled;
}

public Action Command_Preset(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    if (args < 1)
    {
        TR_Reply(client, "用法：!tank_preset <save|load|delete|list> [槽位1-8] [名称]");
        return Plugin_Handled;
    }
    char action[32];
    GetCmdArg(1, action, sizeof(action));

    if (StrEqual(action, "list", false))
    {
        for (int i = 0; i < TR_PRESET_SLOTS; i++)
        {
            char text[128];
            TR_FormatPresetSlot(i, text, sizeof(text));
            TR_Reply(client, "%s", text);
        }
        return Plugin_Handled;
    }

    if (args < 2)
    {
        TR_Reply(client, "缺少槽位（1-%d）", TR_PRESET_SLOTS);
        return Plugin_Handled;
    }
    char slotText[16];
    GetCmdArg(2, slotText, sizeof(slotText));
    int slot = slotText[0] - '1';
    if (strlen(slotText) != 1 || slot < 0 || slot >= TR_PRESET_SLOTS)
    {
        TR_Reply(client, "槽位超出范围（1-%d）", TR_PRESET_SLOTS);
        return Plugin_Handled;
    }

    if (StrEqual(action, "save", false))
    {
        char name[65];
        if (args >= 3)
        {
            if (args != 3 || GetCmdArg(3, name, sizeof(name)) >= sizeof(name)-1)
            {
                TR_Reply(client, "名称最多 63 字节，含空格时请加引号");
                return Plugin_Handled;
            }
        }
        else
        {
            Format(name, sizeof(name), "预设%d", slot + 1);
        }
        TR_SaveConfig(client, slot, name);
        return Plugin_Handled;
    }
    if (StrEqual(action, "load", false))
    {
        TR_LoadConfig(client, slot);
        return Plugin_Handled;
    }
    if (StrEqual(action, "delete", false))
    {
        TR_DeletePreset(client, slot);
        return Plugin_Handled;
    }
    TR_Reply(client, "未知操作：%s", action);
    return Plugin_Handled;
}

public Action Command_Debug(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    if (args >= 1)
    {
        char arg[16];
        GetCmdArg(1, arg, sizeof(arg));
        if (args != 1 || (!StrEqual(arg, "0") && !StrEqual(arg, "1")))
        {
            TR_Reply(client, "请输入 0 或 1");
            return Plugin_Handled;
        }
        g_cvDebug.BoolValue = arg[0] == '1';
    }
    TR_Reply(client, "调试输出：%s", g_cvDebug.BoolValue ? "开" : "关");
    return Plugin_Handled;
}

public Action Command_Log(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    if (args >= 1)
    {
        char arg[16];
        GetCmdArg(1, arg, sizeof(arg));
        if (args != 1 || (!StrEqual(arg, "0") && !StrEqual(arg, "1")))
        {
            TR_Reply(client, "请输入 0 或 1");
            return Plugin_Handled;
        }
        g_cvLogEvents.BoolValue = arg[0] == '1';
    }
    TR_Reply(client, "事件日志：%s（文件 %s）", g_cvLogEvents.BoolValue ? "开" : "关", g_sLogPath);
    return Plugin_Handled;
}

public Action Command_Reload(int client, int args)
{
    if (!TR_CommandAccess(client, ADMFLAG_CONFIG))
    {
        return Plugin_Handled;
    }
    TR_LoadConfig(client);
    TR_ProbeDependencies();
    TR_EnsureAutoTimer();
    TR_WipeRefresh();
    TR_Reply(client, "团灭准入复查：%s（更换数据或撤销覆盖须冷启进程）", g_sWipeGate);
    TR_Reply(client, "依赖复查：%s", g_sVStatus);
    return Plugin_Handled;
}

public Action Command_Help(int client, int args)
{
    TR_Reply(client, "!tank1（!tank、!tankmenu）开局与控场 | !tank2 战斗与规则 | !tank3 槽位与目标");
    TR_Reply(client, "维护开关 !tank_set tankrun_enabled 1 | !tank_status 查看状态，预设命令独立于分组菜单");
    TR_Reply(client, "出门后 !tank_spawn 1 请求单只。!tank_set tankrun_auto_spawn 1 恢复自动。先关自动再 !tank_clear。");
    TR_Reply(client, "起投对照：!tank_set throw233 [1|0]，无参数核对数值");
    TR_Reply(client, "写入：!tank_set <参数> <值> | !tank_restore <参数|all> | !tank_spawn [单批数量或方式] | !tank_clear");
    TR_Reply(client, "处死：!tank_kill <Tank客户端编号|oldest|newest>");
    TR_Reply(client, "玩家自杀：!zs 或 /zs");
    TR_Reply(client, "日志：!tank_set log_events/debug/trace_events [0|1]，原生审计常开");
    TR_Reply(client, "预设：!tank_preset <save|load|delete|list> <槽位> [名称] | !tank_debug 0/1 | !tank_log 0/1 | !tank_reload");
    TR_Reply(client, "说明：本插件不伪造投石/动画；无法通过公开接口实现的功能会显示为不可用。");
    return Plugin_Handled;
}

public Action Command_Suicide(int client, int args)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client) || IsFakeClient(client)) return Plugin_Handled;
    if (args == 0 && TR_FeatureEnabled() && IsPlayerAlive(client)) ForcePlayerSuicide(client);
    return Plugin_Handled;
}

void TR_RegisterCommands()
{
    // 普通玩家是否可用由 TR_CanOpen 在回调内检查（只读模式）。
    RegConsoleCmd("sm_tank1", Command_TankMenu, "开局与控场");
    RegConsoleCmd("sm_tank", Command_TankMenu, "打开一号开局与控场");
    RegConsoleCmd("sm_tankmenu", Command_TankMenu, "打开一号开局与控场（别名）");
    RegAdminCmd("sm_tank3", Command_TankMenu3, ADMFLAG_CONFIG, "三号槽位菜单");
    RegConsoleCmd("sm_tank2", Command_TankMenu2, "打开 Tank Run 二号战斗与规则");
    RegConsoleCmd("sm_tank_help", Command_Help, "Tank Run 控制帮助");
    RegConsoleCmd("sm_zs", Command_Suicide, "自杀（只作用于命令发起者）");

    RegAdminCmd("sm_tank_status", Command_Status, ADMFLAG_GENERIC, "Tank Run 控制状态");
    RegAdminCmd("sm_tank_diag", Command_Diag, ADMFLAG_GENERIC, "Tank Run 诊断摘要并写日志");
    RegAdminCmd("sm_tank_dump", Command_Dump, ADMFLAG_GENERIC, "导出 Tank Run 诊断文件");
    RegAdminCmd("sm_tank_params", Command_Params, ADMFLAG_GENERIC, "列出全部已注册参数和当前值");

    RegAdminCmd("sm_tank_spawn", Command_Spawn, ADMFLAG_CONFIG, "手动生成 AI Tank");
    RegAdminCmd("sm_tank_clear", Command_Clear, ADMFLAG_CONFIG, "清理全部 AI Tank");
    RegAdminCmd("sm_tank_kill", Command_KillTank, ADMFLAG_CONFIG, "处死指定、最早或最后出生的 AI Tank");
    RegAdminCmd("sm_tank_set", Command_Set, ADMFLAG_CONFIG, "写入参数");
    RegAdminCmd("sm_tank_restore", Command_Restore, ADMFLAG_CONFIG, "恢复参数初始值");
    RegAdminCmd("sm_tank_preset", Command_Preset, ADMFLAG_CONFIG, "预设管理");
    RegAdminCmd("sm_tank_debug", Command_Debug, ADMFLAG_CONFIG, "调试输出开关");
    RegAdminCmd("sm_tank_log", Command_Log, ADMFLAG_CONFIG, "事件日志开关");
    RegAdminCmd("sm_tank_reload", Command_Reload, ADMFLAG_CONFIG, "重新加载设置并探测依赖");
}
