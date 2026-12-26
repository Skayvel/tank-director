// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors
#if defined _tankrun_menu_included
 #endinput
#endif
#define _tankrun_menu_included

// 待输入状态
#define TR_PEND_NONE      0
#define TR_PEND_PARAM     1
#define TR_PEND_PRESET    2
#define TR_PEND_TANKHP    3
#define TR_PEND_RENAME    4


int g_iPendKind[MAXPLAYERS + 1];
int g_iPendParam[MAXPLAYERS + 1];
int g_iPendSlot[MAXPLAYERS + 1];
int g_iPendTank[MAXPLAYERS + 1];


// Dedicated menu generation, independent of AI tracking (also covers human admins).
int g_MenuLife[MAXPLAYERS + 1];
int g_PendingCount;

enum struct TR_MenuIdentity
{
    int serial;
    int userid;
    int life;
    int tankLife;
    bool bot;
    AdminId admin;

    void Capture(int client)
    {
        this.serial = GetClientSerial(client);
        this.userid = GetClientUserId(client);
        this.life = g_MenuLife[client];
        this.tankLife = g_iTankLifeGen[client];
        this.bot = IsFakeClient(client);
        this.admin = GetUserAdmin(client);
    }

    bool Matches(int client)
    {
        return client > 0 && client <= MaxClients && IsClientInGame(client)
            && this.serial == GetClientSerial(client) && this.life == g_MenuLife[client]
            && this.userid == GetClientUserId(client) && this.tankLife == g_iTankLifeGen[client]
            && this.bot == IsFakeClient(client) && this.admin == GetUserAdmin(client);
    }
}

TR_MenuIdentity g_MenuOwner[MAXPLAYERS + 1];
TR_MenuIdentity g_MenuTarget[MAXPLAYERS + 1];
Menu g_EditMenu[MAXPLAYERS + 1];
TR_MenuIdentity g_InputOwner[MAXPLAYERS + 1];
TR_MenuIdentity g_InputTarget[MAXPLAYERS + 1];
float g_InputExpiry[MAXPLAYERS + 1];

void TR_CancelInput(int client, bool notify = false)
{
    if (g_iPendKind[client] == TR_PEND_NONE) return;
    g_iPendKind[client] = TR_PEND_NONE;
    g_PendingCount--;
    if (notify && IsClientInGame(client) && GetClientSerial(client) == g_InputOwner[client].serial)
        TR_Chat(client, "身份、权限或输入时限已变，输入已取消");
}

void TR_MenuNewLife(int client)
{
    if (client < 1 || client > MaxClients) return;
    g_MenuLife[client]++;
    TR_ProfileNewLife(client);
    if (!g_PendingCount) return;
    TR_CancelInput(client);
    for (int i = 1; i <= MaxClients; i++)
        if (g_iPendKind[i] == TR_PEND_TANKHP && g_iPendTank[i] == client) TR_CancelInput(i, true);
}

public void TR_MenuSpawn(Event event, const char[] name, bool dontBroadcast)
{
    TR_MenuNewLife(GetClientOfUserId(event.GetInt("userid")));
}

void TR_ExpireMenus(bool resetProfiles = true)
{
    if (resetProfiles) g_ProfileEpoch++;
    for (int i = 1; i <= MaxClients; i++)
    {
        g_MenuLife[i]++;
        if (resetProfiles) TR_ProfileNewLife(i);
        TR_CancelInput(i);
    }
}

public void OnRebuildAdminCache(AdminCachePart part)
{
    TR_ExpireMenus();
}

void TR_BindMenu(int client, Menu menu)
{
    TR_CancelInput(client);
    g_EditMenu[client] = menu;
    g_MenuOwner[client].Capture(client);
}

bool TR_CurrentMenu(int client, Menu menu)
{
    return g_EditMenu[client] == menu && g_MenuOwner[client].Matches(client);
}

bool TR_CanTargetTank(int client, int tank)
{
    return TR_IsTankClient(tank) && IsFakeClient(tank)
        && CanUserTarget(client, tank);
}

bool TR_BeginInput(int client, int kind, int argument)
{
    TR_CancelInput(client);
    if (!TR_CanEdit(client) || g_bMapEnding || g_bRoundEnded || IsFakeClient(client)) return false;
    if (kind == TR_PEND_TANKHP)
    {
        if (!TR_CanTargetTank(client, argument)) return false;
        g_iPendTank[client] = argument;
        g_InputTarget[client].Capture(argument);
    }
    else if (kind == TR_PEND_PARAM)
    {
        if (argument < 0 || argument >= g_iParamCount) return false;
        g_iPendParam[client] = argument;
    }
    else
    {
        if (argument < 0 || argument >= TR_PRESET_SLOTS) return false;
        g_iPendSlot[client] = argument;
    }
    g_InputOwner[client].Capture(client);
    g_InputExpiry[client] = GetEngineTime() + 30.0;
    g_iPendKind[client] = kind;
    g_PendingCount++;
    return true;
}

bool TR_InputCurrent(int client)
{
    if (g_iPendKind[client] == TR_PEND_NONE || g_bMapEnding || g_bRoundEnded
        || GetEngineTime() >= g_InputExpiry[client] || !g_InputOwner[client].Matches(client)
        || !TR_CanEdit(client) || IsFakeClient(client)) return false;
    if (g_iPendKind[client] != TR_PEND_TANKHP) return true;
    int tank = g_iPendTank[client];
    return g_InputTarget[client].Matches(tank) && TR_CanTargetTank(client, tank);
}

void TR_PruneInputs()
{
    if (!g_PendingCount) return;
    for (int i = 1; i <= MaxClients; i++)
        if (g_iPendKind[i] != TR_PEND_NONE && !TR_InputCurrent(i)) TR_CancelInput(i, true);
}

void TR_FormatCompactHp(int hp, char[] buffer, int maxlen)
{
    if (hp >= 1000000)
    {
        Format(buffer, maxlen, "%dM", hp / 1000000);
    }
    else if (hp >= 100000)
    {
        Format(buffer, maxlen, "%dk", hp / 1000);
    }
    else
    {
        Format(buffer, maxlen, "%d", hp);
    }
}

// 菜单列表专用紧凑 Tank 摘要行（单行最坏 <= 45B，彻底防止多 Tank 同屏撑爆 511B 上限）
void TR_FormatMenuTankLine(int client, char[] buffer, int maxlen)
{
    char stateTag[16];
    if (!TR_IsAiTank(client))
    {
        strcopy(stateTag, sizeof(stateTag), "玩家");
    }
    else if (g_bTankRockWindow[client])
    {
        strcopy(stateTag, sizeof(stateTag), "首石");
    }
    else if (g_bTankStrategyOff[client])
    {
        strcopy(stateTag, sizeof(stateTag), "停策");
    }
    else if (g_bTankFirstContact[client])
    {
        strcopy(stateTag, sizeof(stateTag), "接敌");
    }
    else
    {
        strcopy(stateTag, sizeof(stateTag), "待命");
    }

    char hpStr[16];
    TR_FormatCompactHp(GetClientHealth(client), hpStr, sizeof(hpStr));

    char targetText[20];
    int target = g_iTankChosenTarget[client];
    if (target > 0 && target <= MaxClients && IsClientInGame(target))
    {
        char rawName[MAX_NAME_LENGTH];
        GetClientName(target, rawName, sizeof(rawName));
        TR_TruncateUtf8(rawName, targetText, sizeof(targetText), 10);
    }
    else
    {
        strcopy(targetText, sizeof(targetText), "无");
    }

    Format(buffer, maxlen, "#%d [%s] %sHP 石%d 拳%d 目:%s",
        client, stateTag, hpStr, g_iTankReleaseCount[client], g_iTankSwingCount[client], targetText);
}

#include "tr_slots.inc"
bool TR_ProfileApply(int client, Menu menu, int tank, const char[] key)
{
    if (!TR_CurrentMenu(client, menu) || !g_MenuTarget[client].Matches(tank)
        || !TR_ProfileEligible(tank) || !TR_CanEdit(client) || !TR_CanTargetTank(client, tank)
        || g_ProfileMenuLife[client] != g_RockClientLife[tank]
        || g_ProfileMenuRevision[client] != g_ProfileRevision[tank]) return false;
    TR_Profile kind;
    if (StrEqual(key, "rock")) kind = TRP_ROCK;
    else if (StrEqual(key, "melee")) kind = TRP_MELEE;
    else if (!StrEqual(key, "clear")) return false;

    TR_ProfileClear(tank);
    if (kind != TRP_NONE)
    {
        g_Profile[tank].serial = GetClientSerial(tank);
        g_Profile[tank].userid = GetClientUserId(tank);
        g_Profile[tank].life = g_RockClientLife[tank];
        g_Profile[tank].trackedLife = g_iTankLifeGen[tank];
        g_Profile[tank].epoch = g_ProfileEpoch;
        g_Profile[tank].kind = kind;
    }
    TR_LogEvent("单克预设：管理员#%d Tank#%d 类型=%d", client, tank, kind);
    return true;
}


#include "tr_routes.inc"
#include "tr_actions.inc"
