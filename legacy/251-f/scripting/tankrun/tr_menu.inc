// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run 综合控制中心 - 中文游戏内菜单（M11 交互层，v2.3.1 全菜单 <= 400B 严格字节治理）
//   - 全插件任意菜单任意页（含完整 SourceMod Radio 导航行与控制符）最坏情况严格 <= 360B（远低于 400B 红线与 511B 引擎上限）
//   - 全部开关/布尔类参数在菜单列表、子菜单、详情页默认值与初始值中统一显示为“开 / 关”
//   - 动态地图名/模式名/玩家名/预设名统一经 TR_TruncateUtf8 按码点边界截断，根绝半截汉字乱码
//   - !tank 投石控制与 !tank2 共用投石视觉菜单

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

int g_iMenuView[MAXPLAYERS + 1];
TR_Section g_iMenuSection[MAXPLAYERS + 1];
int g_iMenuParam[MAXPLAYERS + 1];
int g_iMenuTankUserid[MAXPLAYERS + 1];
int g_iMenuSlot[MAXPLAYERS + 1];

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

void TR_ExpireMenus()
{
    g_ProfileEpoch++;
    for (int i = 1; i <= MaxClients; i++)
    {
        g_MenuLife[i]++;
        TR_ProfileNewLife(i);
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
    return TR_IsTankClient(tank) && (!g_cvAiOnly.BoolValue || IsFakeClient(tank))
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

Menu TR_NewMenu(MenuHandler handler, const char[] title, bool back = true, int perPage = 5)
{
    Menu menu = new Menu(handler);
    menu.SetTitle("%s", title);
    menu.Pagination = perPage;
    menu.ExitBackButton = back;
    return menu;
}

int TR_EditDraw(int client)
{
    return TR_CanEdit(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED;
}

void TR_GetSectionName(TR_Section section, char[] buffer, int maxlen)
{
    switch (section)
    {
        case SEC_SPAWN:    strcopy(buffer, maxlen, "生成与数量");
        case SEC_HEALTH:   strcopy(buffer, maxlen, "血量、速度与属性");
        case SEC_CLAW:     strcopy(buffer, maxlen, "普通拳击控制");
        case SEC_ROCK:     strcopy(buffer, maxlen, "原版投石与视觉");
        case SEC_TARGET:   strcopy(buffer, maxlen, "目标与首石（原版）");
        case SEC_POS:      strcopy(buffer, maxlen, "生成位置与距离");
        case SEC_RULES:    strcopy(buffer, maxlen, "AI Director 与规则");
        case SEC_INSTANCE: strcopy(buffer, maxlen, "在场 Tank 独立控制");
        case SEC_PRESET:   strcopy(buffer, maxlen, "参数预设与保存");
        case SEC_MONITOR:  strcopy(buffer, maxlen, "实时监控与调试");
        case SEC_STATUS:   strcopy(buffer, maxlen, "状态、兼容与帮助");
        default:           strcopy(buffer, maxlen, "未知分区");
    }
}

void TR_FormatRange(int idx, char[] buffer, int maxlen)
{
    if (g_bParamInt[idx])
    {
        Format(buffer, maxlen, "%d~%d", RoundToNearest(g_fParamMin[idx]), RoundToNearest(g_fParamMax[idx]));
    }
    else
    {
        char minBuf[24], maxBuf[24];
        TR_FormatMenuNumber(g_fParamMin[idx], minBuf, sizeof(minBuf));
        TR_FormatMenuNumber(g_fParamMax[idx], maxBuf, sizeof(maxBuf));
        Format(buffer, maxlen, "%s~%s", minBuf, maxBuf);
    }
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

// ---------------------------------------------------------------- 主菜单（!tank）
void ShowMainMenu(int client)
{
    TR_CancelInput(client);
    g_iMenuView[client] = SEC_STATUS;
    char rawMode[64], rawMap[128], mode[24], map[32];
    TR_GetMode(rawMode, sizeof(rawMode));
    GetCurrentMap(rawMap, sizeof(rawMap));
    TR_TruncateUtf8(rawMode, mode, sizeof(mode), 14);
    TR_TruncateUtf8(rawMap, map, sizeof(map), 22);

    char title[160];
    Format(title, sizeof(title), "Tank Run 控制中心 v%s\n模式：%s | 地图：%s\n总开关：%s",
        TR_VERSION, mode, map, TR_FeatureEnabled() ? "开" : "关");

    Menu menu = TR_NewMenu(Handler_Main, title, false, 6);
    menu.AddItem("sec:0", "生成与数量");
    menu.AddItem("sec:1", "血量、速度与属性");
    menu.AddItem("menu3", "三号槽位菜单", TR251_Admin(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    menu.AddItem("sec:2", "普通拳击控制");
    menu.AddItem("sec:3", "投石控制");
    menu.AddItem("sec:4", "目标与首石策略");
    menu.AddItem("sec:5", "生成位置与距离");
    menu.AddItem("sec:6", "AI Director 与规则");
    menu.AddItem("sec:7", "在场 Tank 独立控制");
    menu.AddItem("sec:8", "参数预设与保存");
    menu.AddItem("sec:9", "实时监控与调试");
    menu.AddItem("sec:10", "状态、兼容与帮助");
    menu.AddItem("menu2", "二号功能菜单 (!tank2)");
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Main(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "menu3"))
    {
        TR251_Open(client);
        return 0;
    }
    if (StrEqual(info, "menu2"))
    {
        ShowMenu2(client);
        return 0;
    }
    if (StrContains(info, "sec:") == 0)
    {
        TR_Section section = view_as<TR_Section>(StringToInt(info[4]));
        switch (section)
        {
            case SEC_INSTANCE: ShowTankListMenu(client);
            case SEC_PRESET:   ShowPresetMenu(client);
            case SEC_MONITOR:  ShowMonitorMenu(client);
            case SEC_STATUS:   ShowStatusMenu(client);
            default:           ShowSectionMenu(client, section);
        }
    }
    return 0;
}

// ---------------------------------------------------------------- 二号并列菜单（!tank2 / sm_tank2）
void ShowMenu2(int client)
{
    TR_CancelInput(client);
    g_iMenuView[client] = 400;
    char rawMode[64], rawMap[128], mode[24], map[32];
    TR_GetMode(rawMode, sizeof(rawMode));
    GetCurrentMap(rawMap, sizeof(rawMap));
    TR_TruncateUtf8(rawMode, mode, sizeof(mode), 14);
    TR_TruncateUtf8(rawMap, map, sizeof(map), 22);

    char title[160];
    Format(title, sizeof(title), "Tank Run 二号菜单 v%s\n模式：%s | 地图：%s\n总开关：%s",
        TR_VERSION, mode, map, TR_FeatureEnabled() ? "开" : "关");

    Menu menu = TR_NewMenu(Handler_Menu2, title, false, 5);
    menu.AddItem("m2:mode", "模式选择");
    menu.AddItem("m2:slay", "处死选择");
    menu.AddItem("a:visual", "投石视觉");
    menu.AddItem("a:main1", "返回主菜单 (!tank)");
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Menu2(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "m2:mode"))
    {
        ShowMenu2Mode(client);
    }
    else if (StrEqual(info, "m2:slay"))
    {
        ShowMenu2Slay(client);
    }
    else if (StrEqual(info, "a:visual"))
    {
        ShowRockVisual(client, true);
    }
    else if (StrEqual(info, "a:main1"))
    {
        ShowMainMenu(client);
    }
    return 0;
}

void ShowMenu2Mode(int client)
{
    g_iMenuView[client] = 401;
    bool ddOn = (g_cvDeathsDoor != null && g_cvDeathsDoor.BoolValue && g_bDeathsDoorActive);
    char title[160];
    Format(title, sizeof(title), "二号菜单 - 模式选择\n死门：%s（仅改倒地即死，不重启回合）",
        ddOn ? "开" : "关");

    Menu menu = TR_NewMenu(Handler_Menu2Mode, title, true, 5);
    int draw = TR_EditDraw(client);
    char label[64];
    Format(label, sizeof(label), "死门模式：%s", ddOn ? "开" : "关");
    menu.AddItem("m2:deaths_door", label, draw);
    menu.AddItem("x:pending", "待定", ITEMDRAW_DISABLED);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Menu2Mode(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMenu2(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "m2:deaths_door"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足：只读模式或插件关闭时无法修改");
            ShowMenu2Mode(client);
            return 0;
        }
        bool targetState = !g_bDeathsDoorActive;
        int idx = TR_FindParamByName("tankrun_deaths_door");
        if (idx >= 0) TR_SetAndReport(client, idx, targetState ? 1.0 : 0.0, true);
        ShowMenu2Mode(client);
        return 0;
    }
    ShowMenu2Mode(client);
    return 0;
}

void ShowMenu2Slay(int client)
{
    g_iMenuView[client] = 402;
    char title[192];
    if (TR_Glow_IsNativeTargetPathEnabled())
    {
        strcopy(title, sizeof(title), "二号菜单 - 处死选择\n骗饼原版目标：已就绪（仅 Tank Run 合作生效）");
    }
    else
    {
        strcopy(title, sizeof(title), "二号菜单 - 处死选择\n骗饼原版目标：已降级关闭（当前仅补位 Tank 生效）");
    }
    Menu menu = TR_NewMenu(Handler_Menu2Slay, title, true, 5);
    int draw = TR_EditDraw(client);
    char label[64];
    Format(label, sizeof(label), "骗拳处死：%s", (g_cvBaitPunchSlay != null && g_cvBaitPunchSlay.BoolValue) ? "开" : "关");
    menu.AddItem("m2:bait_punch", label, draw);
    Format(label, sizeof(label), "骗饼处死：%s", (g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue) ? "开" : "关");
    menu.AddItem("m2:bait_rock", label, draw);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Menu2Slay(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMenu2(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    bool rock = StrEqual(info, "m2:bait_rock");
    if (rock || StrEqual(info, "m2:bait_punch"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足：只读模式或插件关闭时无法修改");
            ShowMenu2Slay(client);
            return 0;
        }
        int idx = TR_FindParamByName(rock ? "tankrun_bait_rock_slay" : "tankrun_bait_punch_slay");
        bool curVal = rock ? (g_cvBaitRockSlay != null && g_cvBaitRockSlay.BoolValue)
            : (g_cvBaitPunchSlay != null && g_cvBaitPunchSlay.BoolValue);
        bool next = !curVal;
        if (idx >= 0 && TR_ParamWrite(idx, next ? 1.0 : 0.0, false))
        {
            TR_Chat(client, "%s：%s", rock ? "骗饼处死" : "骗拳处死", next ? "开" : "关");
            if (rock && next)
            {
                if (!TR_Glow_IsNativeTargetPathEnabled())
                {
                    TR_Chat(client, "说明：原版 AI Tank 骗饼路径已关闭（%s），当前仅容量补位 Tank 生效", g_sGlowNativeStatus);
                }
                if (!TR_IsTankRunCoop())
                {
                    TR_Chat(client, "说明：当前非 Tank Run 合作模式，骗饼处死将在进入 Tank Run 合作后生效");
                }
            }
            TR_Log("管理员#%d 通过 !tank2 切换%s为 %d", client, rock ? "骗饼处死" : "骗拳处死", next ? 1 : 0);
        }
        else
        {
            TR_Chat(client, "%s切换未生效", rock ? "骗饼处死" : "骗拳处死");
        }
        ShowMenu2Slay(client);
        return 0;
    }
    ShowMenu2Slay(client);
    return 0;
}

void ShowThrowComparison(int client)
{
    Menu menu = TR_NewMenu(Handler_ThrowComparison, "v2.3.3 起投对照（全局临时）\n开首石不归零，暂停单克、配对和飞石\n确认后从离手计时，参数仍可手调", true, 5);
    menu.AddItem(g_ThrowComparison ? "off" : "on", g_ThrowComparison ? "关闭对照，沿用当前值" : "开启对照，沿用当前值");
    menu.AddItem("read", "核对投石参数（聊天栏）");
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_ThrowComparison(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) { delete menu; return 0; }
    if (!TR_CurrentMenu(client, menu) || !TR_CanEdit(client)) return 0;
    if (action == MenuAction_Cancel && item == MenuCancel_ExitBack) ShowSectionMenu(client, SEC_ROCK);
    else if (action == MenuAction_Select)
    {
        char key[8];
        menu.GetItem(item, key, sizeof(key));
        if (StrEqual(key, "read")) TR_ShowThrowComparison(client);
        else if (StrEqual(key, "on") || StrEqual(key, "off")) TR_SetThrowComparison(client, StrEqual(key, "on"));
        ShowThrowComparison(client);
    }
    return 0;
}

bool g_VisualFromSecond[MAXPLAYERS + 1];

void ShowRockVisual(int client, bool second)
{
    g_VisualFromSecond[client] = second;
    Menu menu = TR_NewMenu(Handler_RockVisual, g_ThrowComparison
        ? "投石视觉（设置值）\n对照中，暂停配对和飞石" : "投石视觉\n飞石仅示离手目标", true, 5);
    int draw = TR_EditDraw(client);
    menu.AddItem("tankrun_rock_target_glow", g_cvRockTargetGlow.BoolValue ? "投手描边：开" : "投手描边：关", draw);
    menu.AddItem("tankrun_rock_pairing", g_cvRockPairing.BoolValue ? "石头探测与配对：开" : "石头探测与配对：关", draw);
    menu.AddItem("tankrun_rock_glow", g_cvRockGlow.BoolValue ? "飞石实时描边：开" : "飞石实时描边：关", draw);
    menu.AddItem("x:helper", g_bGlowNativeTargetReady ? "原版观测：就绪" : "原版观测：降级", ITEMDRAW_DISABLED);
    menu.AddItem("x:scope", !TR_IsTankRunCoop() ? "限 Tank Run 合作" :
        (!g_cvRockEnabled.BoolValue ? "投石已禁用" : (TR_PairHasMaterial() ? "缺字段用材质辅助" : "辅助材质不可用")), ITEMDRAW_DISABLED);
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_RockVisual(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) { delete menu; return 0; }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu)) return 0;
    bool second = g_VisualFromSecond[client];
    if (action == MenuAction_Cancel && item == MenuCancel_ExitBack)
    {
        if (second) ShowMenu2(client);
        else ShowSectionMenu(client, SEC_ROCK);
    }
    else if (action == MenuAction_Select && TR_CanEdit(client))
    {
        char key[48];
        menu.GetItem(item, key, sizeof(key));
        int idx = TR_FindParamByName(key);
        if (idx >= 0 && TR_VisualParam(g_ParamCVar[idx]))
            TR_SetAndReport(client, idx, g_ParamCVar[idx].BoolValue ? 0.0 : 1.0);
        ShowRockVisual(client, second);
    }
    return 0;
}

bool TR_VisualParam(ConVar cv)
{
    return cv != null && (cv == g_cvRockTargetGlow || cv == g_cvRockPairing || cv == g_cvRockGlow);
}

void ShowSectionMenu(int client, TR_Section section)
{
    g_iMenuView[client] = section;
    g_iMenuSection[client] = section;

    char title[160];
    char sectionName[48];
    TR_GetSectionName(section, sectionName, sizeof(sectionName));
    if (section == SEC_RULES && TR_IsTankRunMode())
    {
        Format(title, sizeof(title), "%s\n生成阶段：%s（间隔/上限在生成菜单设置）",
            sectionName, g_bFrontPhaseOpen ? "开放" : "等待");
    }
    else if (section == SEC_RULES || section == SEC_SPAWN || section == SEC_POS)
    {
        Format(title, sizeof(title), "%s\n部分参数需下次生成或换图生效（*=待验证）", sectionName);
    }
    else if (section == SEC_ROCK || section == SEC_TARGET)
    {
        Format(title, sizeof(title), "%s\n实值（*待验）", sectionName);
    }
    else
    {
        Format(title, sizeof(title), "%s\n实时读取实际值（*=原生消费待验证）", sectionName);
    }

    int perPage = (section == SEC_POS) ? 6 : 5;
    Menu menu = TR_NewMenu(Handler_Section, title, true, perPage);
    char key[24];
    char text[128];
    int draw = TR_EditDraw(client);

    if (section == SEC_CLAW)
    {
        menu.AddItem("a:claw_idle", "未投石：拳种与范围");
        menu.AddItem("a:claw_rock", "投石期：拳种与范围");
    }
    else if (section == SEC_ROCK)
    {
        menu.AddItem("a:visual", "投石视觉");
        menu.AddItem("a:rock_types", "投石类型与视角锁定");
        menu.AddItem("a:compare", g_ThrowComparison ? "v2.3.3 起投对照：开" : "v2.3.3 起投对照：关", draw);
    }

    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamSection[i] != section)
        {
            continue;
        }
        if (StrEqual(g_sParamName[i], "tankrun_capacity_enabled")) continue;
        if (TR_VisualParam(g_ParamCVar[i]) || TR_AttackParamHasOwnMenu(g_ParamCVar[i])) continue;
        if (TR_IsTankRunMode() && (StrEqual(g_sParamName[i], "tankrun_spawn_mode")
            || g_iParamVField[i] == TRV_INTERVAL || g_iParamVField[i] == TRV_DOUBLE || g_iParamVField[i] == TRV_LIMIT)) continue;
        if (StrEqual(g_sParamName[i], "tankrun_spawn_visibility") && TR_IsTankRunMode())
        {
            char rule[64];
            TR_LeadRuleLabel(rule, sizeof(rule));
            Format(text, sizeof(text), "刷点规则：%s", rule);
        }
        else TR_ParamLabelValue(i, text, sizeof(text));
        int itemDraw = draw;
        if (g_iParamKind[i] == TRK_ENGINE && g_ParamCVar[i] == null)
        {
            itemDraw = ITEMDRAW_DISABLED;
        }
        if (g_iParamKind[i] == TRK_VSCRIPT && !g_bVValid)
        {
            itemDraw = ITEMDRAW_DISABLED;
        }
        Format(key, sizeof(key), "p:%d", i);
        if (!g_bParamVerified[i] && itemDraw != ITEMDRAW_DISABLED)
        {
            StrCat(text, sizeof(text), "*");
        }
        menu.AddItem(key, text, itemDraw);
    }

    // 分区动作
    switch (section)
    {
        case SEC_SPAWN:
        {
            if (TR_IsTankRunMode())
            {
                menu.AddItem("a:spawn_mode", "立即生成（领先前方）", draw);
                Format(text, sizeof(text), "统一自动生成：%s", g_cvAutoSpawn.BoolValue ? "开" : "关");
                menu.AddItem("a:auto_toggle", text, draw);
            }
            else
            {
                menu.AddItem("a:spawn_native", "立即生成（原生随机）", draw);
                menu.AddItem("a:spawn_band", "立即生成（距离带）", draw);
                menu.AddItem("a:spawn_aim", "立即生成（准星位置）", draw);
            }
            menu.AddItem("a:clear_tanks", "清理全部 AI Tank", draw);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_HEALTH:
        {
            menu.AddItem("a:heal_all", "治疗全部 AI Tank", draw);
            menu.AddItem("a:apply_health", "应用血量到现有 Tank", draw);
            menu.AddItem("a:apply_speed", "应用速度到现有 Tank", draw);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_CLAW:
        {
            menu.AddItem("a:claw_stats", "查看拳击统计（聊天栏）", ITEMDRAW_DEFAULT);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_ROCK:
        {
            menu.AddItem("a:rock_stats", "查看投石统计（聊天栏）", ITEMDRAW_DEFAULT);
            menu.AddItem("a:vscript_refresh", "刷新脚本实际值", ITEMDRAW_DEFAULT);
            menu.AddItem("x:force_throw", "强制投石（无公开接口）", ITEMDRAW_DISABLED);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_TARGET:
        {
            menu.AddItem("a:contact_list", "查看各 Tank 接敌状态", ITEMDRAW_DEFAULT);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_POS:
        {
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_RULES:
        {
            menu.AddItem("a:vscript_refresh", "刷新脚本实际值", ITEMDRAW_DEFAULT);
            menu.AddItem("a:refresh", "刷新实际值");
        }
        case SEC_STATUS:
        {
            menu.AddItem("a:help", "查看帮助与命令", ITEMDRAW_DEFAULT);
            menu.AddItem("a:probe", "重新探测依赖与脚本", ITEMDRAW_DEFAULT);
            menu.AddItem("a:restore_all", "恢复全部参数初始值", draw);
            menu.AddItem("a:dump", "导出诊断文件", ITEMDRAW_DEFAULT);
        }
    }
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Section(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMainMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }

    char info[64];
    menu.GetItem(item, info, sizeof(info));
    TR_Section section = g_iMenuSection[client];

    if (StrContains(info, "p:") == 0)
    {
        int idx = StringToInt(info[2]);
        if (idx >= 0 && idx < g_iParamCount)
        {
            g_iMenuParam[client] = idx;
            ShowParamMenu(client, idx);
        }
        return 0;
    }
    TR_HandleSectionAction(client, section, info);
    return 0;
}

void TR_HandleSectionAction(int client, TR_Section section, const char[] info)
{
    char message[192];
    if (StrEqual(info, "a:claw_idle") || StrEqual(info, "a:claw_rock"))
    {
        ShowClawTypesMenu(client, StrEqual(info, "a:claw_rock") ? 1 : 0);
        return;
    }
    if (StrEqual(info, "a:visual"))
    {
        ShowRockVisual(client, false);
        return;
    }
    if (StrEqual(info, "a:compare") && section == SEC_ROCK && TR_CanEdit(client))
    {
        ShowThrowComparison(client);
        return;
    }
    if (StrEqual(info, "a:rock_types"))
    {
        ShowRockTypesMenu(client);
        return;
    }
    if (StrEqual(info, "a:refresh"))
    {
        if (section == SEC_RULES)
        {
            TR_VScriptProbe(true);
        }
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:vscript_refresh"))
    {
        bool ok = TR_VScriptProbe(true);
        if (ok)
        {
            TR_Chat(client, "脚本实际值：SpawnInterval=%.1f 数量门=%d 双克=%s 脚本思考=%s 脚本血量=%d",
                g_fVSpawnInterval, g_iVTankLimit, g_bVDoubleTanks ? "开" : "关",
                g_bVThink ? "开" : "关", g_iVTankHealth);
        }
        else
        {
            TR_Chat(client, "脚本刷新失败：%s", g_sVStatus);
        }
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:spawn_mode"))
    {
        TR_ActionSpawn(client, view_as<TR_SpawnMode>(g_cvSpawnMode.IntValue));
        return;
    }
    if (StrEqual(info, "a:spawn_native"))
    {
        TR_ActionSpawn(client, TRSP_NATIVE);
        return;
    }
    if (StrEqual(info, "a:spawn_band"))
    {
        TR_ActionSpawn(client, TRSP_BAND);
        return;
    }
    if (StrEqual(info, "a:spawn_aim"))
    {
        TR_ActionSpawn(client, TRSP_AIM);
        return;
    }
    if (StrEqual(info, "a:auto_toggle"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足：只读模式不能修改");
            return;
        }
        if (!TR_ParamWrite(TR_FindParamByName("tankrun_auto_spawn"), g_cvAutoSpawn.BoolValue ? 0.0 : 1.0))
        {
            TR_Chat(client, "自动生成修改失败，请检查冲突和初始值记录");
            return;
        }
        TR_Chat(client, "统一自动生成：%s", g_cvAutoSpawn.BoolValue ? "开" : "关");
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:clear_tanks"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足：只读模式不能执行清理");
            return;
        }
        int killed = TR_KillAllTanks("菜单清理");
        TR_Chat(client, "已清理 %d 只 AI Tank", killed);
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:heal_all"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足：只读模式不能执行治疗");
            return;
        }
        TR_HealAllTanks();
        TR_Chat(client, "已治疗全部 AI Tank");
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:apply_health"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return;
        }
        TR_ApplyHealthToAll("菜单应用");
        TR_Chat(client, "已把当前血量设置应用到现有 AI Tank");
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:apply_speed"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return;
        }
        TR_ApplySpeedToAll();
        TR_Chat(client, "已把速度倍率 %.2f 应用到现有 AI Tank", g_cvSpeedScale.FloatValue);
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:claw_stats") || StrEqual(info, "a:rock_stats") || StrEqual(info, "a:contact_list"))
    {
        if (StrEqual(info, "a:contact_list"))
        {
            int tanks[MAXPLAYERS + 1];
            int count = TR_GetTankList(tanks, sizeof(tanks), true);
            if (count == 0)
            {
                TR_Chat(client, "当前没有在场 Tank");
            }
            for (int i = 0; i < count; i++)
            {
                char line[160];
                TR_FormatTankLine(tanks[i], line, sizeof(line));
                TR_Chat(client, "%s", line);
            }
        }
        else
        {
            char summary[512];
            TR_FormatRockSummary(summary, sizeof(summary));
            TR_Chat(client, "%s", summary);
        }
        ShowTankListMenu(client);
        return;
    }
    if (StrEqual(info, "a:restore_all"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return;
        }
        TR_Restore(client);
        ShowSectionMenu(client, section);
        return;
    }
    if (StrEqual(info, "a:help"))
    {
        ShowHelpMenu(client);
        return;
    }
    if (StrEqual(info, "a:probe"))
    {
        if (!TR_IsAdmin(client))
        {
            TR_Chat(client, "权限不足：依赖探测需要管理员权限");
            return;
        }
        TR_ProbeDependencies();
        TR_Chat(client, "依赖探测完成：Left4DHooks=%s 脚本=%s", g_bLeft4D ? "可用" : "不可用", g_sVStatus);
        ShowStatusMenu(client);
        return;
    }
    if (StrEqual(info, "a:dump"))
    {
        if (!TR_IsAdmin(client))
        {
            TR_Chat(client, "权限不足：导出诊断需要管理员权限");
            return;
        }
        char path[PLATFORM_MAX_PATH];
        TR_WriteDiagnosticDump(path, sizeof(path));
        TR_Chat(client, "诊断文件已写入：%s", path);
        ShowSectionMenu(client, section);
        return;
    }
    if (StrContains(info, "x:") == 0)
    {
        ShowSectionMenu(client, section);
        return;
    }
    Format(message, sizeof(message), "未知操作：%s", info);
    TR_Chat(client, "%s", message);
}

bool TR_AttackParamHasOwnMenu(ConVar convar)
{
    if (convar == null) return false;
    if (convar == g_cvRockTypes || convar == g_cvRockNoTurn || convar == g_cvRockRecovery) return true;
    for (int i = 0; i < sizeof(g_cvClawTypes); i++)
    {
        if (convar == g_cvClawTypes[i] || convar == g_cvClawRange[i]) return true;
    }
    for (int i = 0; i < sizeof(g_cvRockView); i++)
    {
        if (convar == g_cvRockView[i]) return true;
    }
    return false;
}

void TR_WriteAttackMenuParam(int client, const char[] name, int value)
{
    int idx = TR_FindParamByName(name);
    bool ok = TR_ParamWrite(idx, float(value));
    if (!ok) TR_Chat(client, "设置未生效：%s", name);
}

void ShowClawTypesMenu(int client, int phase)
{
    char title[96], name[96], key[8];
    Format(title, sizeof(title), "%s：拳种与范围\n点击切换启用状态", TR_ClawPhaseNames[phase]);
    Menu menu = TR_NewMenu(Handler_ClawTypes, title, true, 5);
    int draw = TR_EditDraw(client);
    int mask = g_cvClawTypes[phase].IntValue;
    for (int i = 0; i < sizeof(TR_ClawTypeNames); i++)
    {
        Format(key, sizeof(key), "%d%d", phase, i);
        Format(name, sizeof(name), "%s：%s", TR_ClawTypeNames[i], (mask & (1 << i)) != 0 ? "开" : "关");
        menu.AddItem(key, name, draw);
    }
    Format(key, sizeof(key), "%dr", phase);
    TR_ParamLabelValue(TR_FindParamByName(TR_ClawRangeParams[phase]), name, sizeof(name));
    menu.AddItem(key, name);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_ClawTypes(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) delete menu;
    else if (TR_CanOpen(client))
    {
        if (action == MenuAction_Cancel && item == MenuCancel_ExitBack) ShowSectionMenu(client, SEC_CLAW);
        else if (action == MenuAction_Select)
        {
            char key[8];
            menu.GetItem(item, key, sizeof(key));
            int phase = key[0] - '0';
            if (key[1] == 'r') ShowParamMenu(client, TR_FindParamByName(TR_ClawRangeParams[phase]));
            else if (TR_CanEdit(client))
            {
                int mask = g_cvClawTypes[phase].IntValue ^ (1 << (key[1] - '0'));
                TR_WriteAttackMenuParam(client, TR_ClawTypeParams[phase], mask);
                ShowClawTypesMenu(client, phase);
            }
        }
    }
    return 0;
}

void ShowRockTypesMenu(int client)
{
    Menu menu = TR_NewMenu(Handler_RockTypes, "投石类型与视角锁定\n点击切换动作与锁角开关", true, 7);
    int draw = TR_EditDraw(client);
    int mask = g_cvRockTypes.IntValue;
    char name[96], key[8];
    Format(name, sizeof(name), "锁抬手前视角：%s", g_cvRockNoTurn.BoolValue ? "开" : "关");
    menu.AddItem("no_turn", name, draw);
    for (int i = 0; i < sizeof(TR_RockTypeNames); i++)
    {
        IntToString(i, key, sizeof(key));
        Format(name, sizeof(name), "%s：%s", TR_RockTypeNames[i], (mask & (1 << i)) != 0 ? "开" : "关");
        menu.AddItem(key, name, draw);
    }
    menu.AddItem("views", "分别设置四种投石视角");
    TR_ParamLabelValue(TR_FindParamByName("tankrun_rock_recovery"), name, sizeof(name));
    menu.AddItem("recover", name);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_RockTypes(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) delete menu;
    else if (TR_CanOpen(client))
    {
        if (action == MenuAction_Cancel && item == MenuCancel_ExitBack) ShowSectionMenu(client, SEC_ROCK);
        else if (action == MenuAction_Select)
        {
            char key[16];
            menu.GetItem(item, key, sizeof(key));
            if (StrEqual(key, "views")) ShowRockViewsMenu(client);
            else if (StrEqual(key, "recover")) ShowParamMenu(client, TR_FindParamByName("tankrun_rock_recovery"));
            else if (TR_CanEdit(client))
            {
                if (StrEqual(key, "no_turn")) TR_WriteAttackMenuParam(client, "tankrun_rock_no_turn", g_cvRockNoTurn.BoolValue ? 0 : 1);
                else TR_WriteAttackMenuParam(client, "tankrun_rock_types", g_cvRockTypes.IntValue ^ (1 << StringToInt(key)));
                ShowRockTypesMenu(client);
            }
        }
    }
    return 0;
}

void ShowRockViewsMenu(int client)
{
    Menu menu = TR_NewMenu(Handler_RockViews, g_cvRockNoTurn.BoolValue
        ? "各投石类型的视角\n统一锁抬手前已开启（点击仍可预设）"
        : "各投石类型的视角\n选择一项切换视角模式", true, 5);
    int draw = TR_EditDraw(client);
    char name[96], key[8];
    for (int i = 0; i < sizeof(TR_RockTypeShortNames); i++)
    {
        IntToString(i, key, sizeof(key));
        Format(name, sizeof(name), "%s：%s", TR_RockTypeShortNames[i], TR_RockViewNames[g_cvRockView[i].IntValue]);
        menu.AddItem(key, name, draw);
    }
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_RockViews(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) delete menu;
    else if (TR_CanOpen(client))
    {
        if (action == MenuAction_Cancel && item == MenuCancel_ExitBack) ShowRockTypesMenu(client);
        else if (action == MenuAction_Select && TR_CanEdit(client))
        {
            char key[8];
            menu.GetItem(item, key, sizeof(key));
            int type = StringToInt(key);
            int next = (g_cvRockView[type].IntValue + 1) % sizeof(TR_RockViewNames);
            TR_WriteAttackMenuParam(client, TR_RockViewParams[type], next);
            ShowRockViewsMenu(client);
        }
    }
    return 0;
}

void TR_ActionSpawn(int client, TR_SpawnMode mode)
{
    if (!TR_CanEdit(client))
    {
        TR_Chat(client, "权限不足：只读模式不能生成 Tank");
        return;
    }
    char message[192];
    int tank = TR_SpawnNow(client, mode, message, sizeof(message));
    TR_Chat(client, "%s", message);
    TR_Log("管理员#%d 手动生成（方式 %d）：%s 结果=%d", client, mode, message, tank);
    ShowSectionMenu(client, g_iMenuSection[client]);
}

// ---------------------------------------------------------------- 参数编辑
void ShowParamMenu(int client, int idx)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        ShowMainMenu(client);
        return;
    }
    g_iMenuView[client] = 100 + idx;
    g_iMenuParam[client] = idx;

    bool isBool = TR_IsBoolParam(idx);
    bool isScope = TR_IsScopeSwitchParam(idx);
    bool isVisibility = StrEqual(g_sParamName[idx], "tankrun_spawn_visibility");

    char current[32];
    char def[32];
    char range[48];
    char title[240];
    TR_FormatValue(idx, current, sizeof(current));
    if (g_iParamKind[idx] == TRK_VSCRIPT)
    {
        strcopy(def, sizeof(def), "脚本");
    }
    else
    {
        float value;
        if (TR_ParamDefault(idx, value)) TR_FormatParamValueForMenu(idx, value, def, sizeof(def));
        else strcopy(def, sizeof(def), "不可用");
    }

    if (isVisibility)
    {
        char rule[64];
        TR_LeadRuleLabel(rule, sizeof(rule));
        Format(title, sizeof(title), "Tank Run 刷点规则（默认 0）\n%s%s",
            TR_IsTankRunMode() ? "生效：" : "仅 Tank Run：", rule);
    }
    else if (isBool || isScope)
    {
        Format(title, sizeof(title), "%s\n当前：%s | 默认：%s\n%s",
            g_sParamLabel[idx], current, def, g_sParamName[idx]);
    }
    else
    {
        TR_FormatRange(idx, range, sizeof(range));
        Format(title, sizeof(title), "%s\n当前：%s | 默认：%s | 范围：%s\n%s",
            g_sParamLabel[idx], current, def, range, g_sParamName[idx]);
    }

    Menu menu = TR_NewMenu(Handler_Param, title, true, 5);
    char key[32];
    char text[96];
    int draw = TR_EditDraw(client);

    if (g_iParamKind[idx] == TRK_VSCRIPT && !g_bVValid)
    {
        menu.AddItem("x:note2", "状态：需 tankrun 脚本就绪", ITEMDRAW_DISABLED);
    }
    else if (g_iParamKind[idx] == TRK_ENGINE && g_ParamCVar[idx] == null)
    {
        menu.AddItem("x:note3", "状态：本构建未注册此 ConVar", ITEMDRAW_DISABLED);
    }
    else if (!g_bParamVerified[idx])
    {
        menu.AddItem("x:note1", "注：原生消费待验证", ITEMDRAW_DISABLED);
    }

    if (isVisibility)
    {
        // Keep all three choices on page one, using the registered quick values.
        menu.AddItem("q:0", "0 跟随难度", draw);
        menu.AddItem("q:1", "1 全队遮挡", draw);
        menu.AddItem("q:2", "2 前线可直见或遮挡", draw);
        menu.AddItem("input", "自定义输入（聊天栏）", draw);
    }
    else if (isBool)
    {
        float value = 0.0;
        if (TR_ParamRead(idx, value))
        {
            Format(text, sizeof(text), "切换为：%s", value != 0.0 ? "关" : "开");
        }
        else
        {
            strcopy(text, sizeof(text), "切换开关");
        }
        menu.AddItem("toggle", text, draw);
    }
    else if (isScope)
    {
        float value = 0.0;
        bool okRead = TR_ParamRead(idx, value);
        int iv = okRead ? RoundToNearest(value) : 0;
        Format(text, sizeof(text), "切换开关：%s", iv > 0 ? "关" : "开");
        menu.AddItem("toggle_scope", text, draw);
        menu.AddItem("scope_all", "设为：开(全局)", draw);
    }
    else
    {
        char stepStr[24], step10Str[24];
        TR_FormatMenuNumber(g_fParamStep[idx], stepStr, sizeof(stepStr));
        TR_FormatMenuNumber(g_fParamStep[idx] * 10.0, step10Str, sizeof(step10Str));
        Format(text, sizeof(text), "减少 %s", stepStr);
        menu.AddItem("minus", text, draw);
        Format(text, sizeof(text), "增加 %s", stepStr);
        menu.AddItem("plus", text, draw);
        Format(text, sizeof(text), "减少 %s (x10)", step10Str);
        menu.AddItem("minus10", text, draw);
        Format(text, sizeof(text), "增加 %s (x10)", step10Str);
        menu.AddItem("plus10", text, draw);
        menu.AddItem("input", "自定义输入（聊天栏）", draw);
        for (int i = 0; i < g_iParamQuickCount[idx]; i++)
        {
            char qBuf[24];
            TR_FormatParamValueForMenu(idx, g_fParamQuick[idx][i], qBuf, sizeof(qBuf));
            Format(key, sizeof(key), "q:%d", i);
            Format(text, sizeof(text), "常用值：%s", qBuf);
            menu.AddItem(key, text, draw);
        }
    }

    menu.AddItem("default", "恢复默认值", draw);
    if (g_bParamHasOriginal[idx])
    {
        char original[32];
        TR_FormatParamValueForMenu(idx, g_fParamOriginal[idx], original, sizeof(original));
        Format(text, sizeof(text), "恢复初始值（%s）", original);
        menu.AddItem("original", text, draw);
    }
    if (g_sParamNote[idx][0] != '\0')
    {
        menu.AddItem("a:note", "查看参数说明（聊天栏）");
    }
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Param(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu))
    {
        return 0;
    }
    int idx = g_iMenuParam[client];
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowSectionMenu(client, g_iParamSection[idx]);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }

    char info[64];
    menu.GetItem(item, info, sizeof(info));

    if (StrEqual(info, "a:note"))
    {
        TR_Chat(client, "[%s] %s：%s", g_sParamName[idx], g_sParamLabel[idx], g_sParamNote[idx]);
        ShowParamMenu(client, idx);
        return 0;
    }
    if (StrContains(info, "x:") == 0)
    {
        ShowParamMenu(client, idx);
        return 0;
    }
    if (!TR_CanEdit(client))
    {
        TR_Chat(client, "权限不足：只读模式不能修改参数");
        ShowParamMenu(client, idx);
        return 0;
    }

    float current = 0.0;
    bool readable = TR_ParamRead(idx, current);
    float target = current;

    if (StrEqual(info, "toggle"))
    {
        target = readable && current != 0.0 ? 0.0 : 1.0;
    }
    else if (StrEqual(info, "toggle_scope"))
    {
        target = readable && RoundToNearest(current) > 0 ? 0.0 : 1.0;
    }
    else if (StrEqual(info, "scope_all"))
    {
        target = 2.0;
    }
    else if (StrEqual(info, "minus"))
    {
        target = current - g_fParamStep[idx];
    }
    else if (StrEqual(info, "plus"))
    {
        target = current + g_fParamStep[idx];
    }
    else if (StrEqual(info, "minus10"))
    {
        target = current - g_fParamStep[idx] * 10.0;
    }
    else if (StrEqual(info, "plus10"))
    {
        target = current + g_fParamStep[idx] * 10.0;
    }
    else if (StrContains(info, "q:") == 0)
    {
        int qi = StringToInt(info[2]);
        if (qi >= 0 && qi < g_iParamQuickCount[idx])
        {
            target = g_fParamQuick[idx][qi];
        }
    }
    else if (StrEqual(info, "default"))
    {
        if (g_iParamKind[idx] != TRK_ENGINE && g_iParamKind[idx] != TRK_PLUGIN)
        {
            TR_Chat(client, "脚本字段没有注册默认值；请直接输入数值");
            ShowParamMenu(client, idx);
            return 0;
        }
        if (!TR_ParamDefault(idx, target))
        {
            TR_Chat(client, "默认值无效或不可用");
            ShowParamMenu(client, idx);
            return 0;
        }
    }
    else if (StrEqual(info, "original"))
    {
        TR_Restore(client, idx);
        ShowParamMenu(client, idx);
        return 0;
    }
    else if (StrEqual(info, "input"))
    {
        if (!TR_BeginInput(client, TR_PEND_PARAM, idx))
        {
            TR_Chat(client, "操作已过期，请重新打开菜单");
            return 0;
        }
        TR_Chat(client, "请在 30 秒内在聊天栏输入 %s 的数值（发送 cancel 取消，或 !tank 重新打开菜单）", g_sParamLabel[idx]);
        return 0;
    }
    else
    {
        ShowParamMenu(client, idx);
        return 0;
    }

    TR_SetAndReport(client, idx, target);
    ShowParamMenu(client, idx);
    return 0;
}

// ---------------------------------------------------------------- Tank 列表
void ShowTankListMenu(int client)
{
    g_iMenuView[client] = SEC_INSTANCE;
    int aiCount = TR_CountTanks(true);
    int allCount = TR_CountTanks(false);
    char title[128];
    Format(title, sizeof(title), "在场 Tank 列表（AI:%d 玩家:%d）\n点击条目可单独控制",
        aiCount, allCount - aiCount);

    Menu menu = TR_NewMenu(Handler_TankList, title, true, 4);
    if (aiCount > 0)
    {
        menu.AddItem("a:kill_oldest", "处死最早 AI Tank", TR_EditDraw(client));
        menu.AddItem("a:kill_newest", "处死最新 AI Tank", TR_EditDraw(client));
    }
    int list[MAXPLAYERS + 1];
    int count = TR_GetTankList(list, sizeof(list), !g_cvAiOnly.BoolValue);
    if (count == 0)
    {
        menu.AddItem("x:none", "当前没有可控制的 Tank", ITEMDRAW_DISABLED);
    }
    char key[48];
    char text[96];
    for (int i = 0; i < count; i++)
    {
        Format(key, sizeof(key), "t:%d:%d", GetClientSerial(list[i]), g_MenuLife[list[i]]);
        TR_FormatMenuTankLine(list[i], text, sizeof(text));
        menu.AddItem(key, text);
    }
    menu.AddItem("a:kill_all", "清理全部 AI Tank", TR_EditDraw(client));
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_TankList(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMainMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrContains(info, "t:") == 0)
    {
        char token[2][16];
        if (ExplodeString(info[2], ":", token, 2, sizeof(token[])) != 2) return 0;
        int tank = GetClientFromSerial(StringToInt(token[0]));
        if (TR_IsTankClient(tank) && g_MenuLife[tank] == StringToInt(token[1]))
        {
            ShowTankMenu(client, tank);
        }
        else
        {
            TR_Chat(client, "该 Tank 已不存在，列表已刷新");
            ShowTankListMenu(client);
        }
        return 0;
    }
    if (StrEqual(info, "a:kill_all"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        int killed = TR_KillAllTanks("列表清理");
        TR_Chat(client, "已清理 %d 只 AI Tank", killed);
        ShowTankListMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:kill_oldest") || StrEqual(info, "a:kill_newest"))
    {
        if (!TR_CanEdit(client)) return 0;
        int tank = TR_FindBirthOrderedTank(StrEqual(info, "a:kill_newest"));
        if (tank == 0) TR_Chat(client, "没有可按出生顺序处死的 AI Tank，请从列表选择具体 Tank");
        else TR_Chat(client, "Tank #%d：%s", tank, TR_KillTank(tank, "Tank 列表处死", true) ? "已处死" : "未确认退场");
        ShowTankListMenu(client);
        return 0;
    }
    ShowTankListMenu(client);
    return 0;
}

void ShowProfileMenu(int client, int tank)
{
    g_MenuTarget[client].Capture(tank);
    g_iMenuTankUserid[client] = GetClientUserId(tank);
    g_ProfileMenuRevision[client] = g_ProfileRevision[tank];
    g_ProfileMenuLife[client] = g_RockClientLife[tank];
    TR_Profile kind = TR_ProfileBound(tank);
    TR_Profile active = TR_ProfileActive(tank);
    TR_TargetMode mode = TR_ProfileTarget(tank);
    char title[192], state[80];
    if (kind == TRP_NONE)
        strcopy(state, sizeof(state), "跟随当前设置");
    else if (g_ThrowComparison)
        strcopy(state, sizeof(state), "起投对照中，暂停单克");
    else if (TR_ProfileWaitFirst(tank))
        strcopy(state, sizeof(state), "首石优先，暂缓");
    else if (active == TRP_NONE)
        strcopy(state, sizeof(state), kind == TRP_ROCK ? "禁石，暂停" : "拳受限，暂停");
    else if (kind == TRP_ROCK)
        strcopy(state, sizeof(state), "原生节奏，服从全局间隔");
    else
    {
        float now = GetGameTime(), ready;
        char delay[48];
        if (!TR_ProfileRockAllowed()) strcopy(delay, sizeof(delay), "禁石");
        else if (!g_bTankFirstRockDone[tank] || g_bTankRockWindow[tank] || g_fTankLastRelease[tank] <= 0.0
            || g_fTankLastRelease[tank] == g_ProfilePriorRelease[tank]) strcopy(delay, sizeof(delay), "待离手，不延石");
        else if (!TR_ProfileTimer(tank, 0, ready)) strcopy(delay, sizeof(delay), "计时未知，不延石");
        else if (ready > now) strcopy(delay, sizeof(delay), "原生冷却中");
        else strcopy(delay, sizeof(delay), "近身有条件延石至多2秒");
        Format(state, sizeof(state), "%s | %s",
            TR_InRockPhase(tank, now) || g_cvClawTypes[0].IntValue != TR_CLAW_ALL ? "沿用拳种" : "上勾拳", delay);
    }
    Format(title, sizeof(title), "#%d %s | %s\n%s\n仅原版 AI，补位不支持",
        tank, kind == TRP_ROCK ? "投石型" : (kind == TRP_MELEE ? "近战型" : "未套用"),
        g_cvTargetMode.IntValue != 0 ? "全局选敌优先" :
        (mode == TRT_FARTHEST ? "偏远" : (mode == TRT_NEAREST ? "偏近" : "原生选敌")), state);
    Menu menu = TR_NewMenu(Handler_Profile, title, true, 4);
    int draw = TR_CanEdit(client) && TR_CanTargetTank(client, tank) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED;
    menu.AddItem("rock", "投石型", draw);
    menu.AddItem("melee", "近战型", draw);
    menu.AddItem("clear", "清除并跟随当前设置", draw);
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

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

public int Handler_Profile(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu)) return 0;
    int tank = GetClientOfUserId(g_iMenuTankUserid[client]);
    if (action == MenuAction_Cancel && item == MenuCancel_ExitBack)
    {
        if (g_MenuTarget[client].Matches(tank) && TR_IsTankClient(tank)) ShowTankMenu(client, tank);
        else ShowTankListMenu(client);
    }
    if (action != MenuAction_Select) return 0;
    char key[16];
    menu.GetItem(item, key, sizeof(key));
    if (TR_ProfileApply(client, menu, tank, key)) ShowProfileMenu(client, tank);
    else
    {
        TR_Chat(client, "身份、权限或预设已变，请重新选择");
        ShowTankListMenu(client);
    }
    return 0;
}

void ShowTankMenu(int client, int tank)
{
    g_iMenuView[client] = 200;
    g_iMenuTankUserid[client] = GetClientUserId(tank);
    g_MenuTarget[client].Capture(tank);
    char targetText[32];
    int target = g_iTankChosenTarget[tank];
    if (target > 0 && target <= MaxClients && IsClientInGame(target))
    {
        char rawName[MAX_NAME_LENGTH];
        GetClientName(target, rawName, sizeof(rawName));
        TR_TruncateUtf8(rawName, targetText, sizeof(targetText), 18);
    }
    else
    {
        strcopy(targetText, sizeof(targetText), "无");
    }

    char hpCur[16], hpMax[16];
    TR_FormatCompactHp(GetClientHealth(tank), hpCur, sizeof(hpCur));
    TR_FormatCompactHp(GetEntProp(tank, Prop_Data, "m_iMaxHealth"), hpMax, sizeof(hpMax));

    char title[160];
    Format(title, sizeof(title), "Tank #%d 控制 | %s/%sHP\n石%d 拳%d | 首石：%s | 目：%s",
        tank, hpCur, hpMax,
        g_iTankReleaseCount[tank], g_iTankSwingCount[tank],
        g_bTankRockWindow[tank] ? "激活" : (g_bTankStrategyOff[tank] ? "已停" : "待命"),
        targetText);

    Menu menu = TR_NewMenu(Handler_Tank, title, true, 3);
    int draw = TR_EditDraw(client);
    char info[96];
    bool eligible = TR_ProfileEligible(tank);
    TR_Profile kind = TR_ProfileBound(tank);
    Format(info, sizeof(info), "单克预设：%s", !eligible ? "需已记录生命的原版 AI" :
        (kind == TRP_ROCK ? "投石型" : (kind == TRP_MELEE ? "近战型" : "未套用")));
    menu.AddItem("a:profile", info, eligible ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    int nearestWho = 0;
    float nearestDist = -1.0;
    if (TR_IsTankClient(tank))
    {
        float origin[3];
        GetClientAbsOrigin(tank, origin);
        nearestDist = TR_NearestSurvivorDistance(origin, nearestWho);
    }
    float allowRange = 0.0;
    int throwRangeIdx = TR_FindParamByName("tank_throw_allow_range");
    if (throwRangeIdx >= 0)
    {
        TR_ParamRead(throwRangeIdx, allowRange);
    }
    if (nearestDist >= 0.0)
    {
        Format(info, sizeof(info), "最近生还者 %.0f / 允许投距 %.0f", nearestDist, allowRange);
    }
    else
    {
        strcopy(info, sizeof(info), "当前没有存活生还者");
    }
    menu.AddItem("x:range", info, ITEMDRAW_DISABLED);
    menu.AddItem("a:kill", "处死该 Tank", draw);
    menu.AddItem("a:heal", "治疗至满血", draw);
    menu.AddItem("a:sethp", "设置血量（聊天输入）", draw);
    menu.AddItem("a:applyhp", "应用当前血量策略", draw);
    menu.AddItem("a:window", "重开首石窗口", draw);
    Format(info, sizeof(info), "该 Tank 首石策略：%s", !g_bTankStrategyOff[tank] ? "开" : "关");
    menu.AddItem("a:togglestrategy", info, draw);
    menu.AddItem("a:reset", "重置该 Tank 统计", draw);
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Tank(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu))
    {
        return 0;
    }
    int tank = GetClientOfUserId(g_iMenuTankUserid[client]);
    if (!g_MenuTarget[client].Matches(tank)) tank = 0;
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowTankListMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrContains(info, "x:") == 0)
    {
        if (TR_IsTankClient(tank)) ShowTankMenu(client, tank);
        else ShowTankListMenu(client);
        return 0;
    }
    if (!TR_IsTankClient(tank))
    {
        TR_Chat(client, "该 Tank 已不存在");
        ShowTankListMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:profile") && TR_ProfileEligible(tank))
    {
        ShowProfileMenu(client, tank);
        return 0;
    }
    if (!TR_CanEdit(client) || !TR_CanTargetTank(client, tank))
    {
        TR_Chat(client, "权限不足或当前策略禁止控制该 Tank");
        ShowTankMenu(client, tank);
        return 0;
    }

    if (StrEqual(info, "a:heal"))
    {
        TR_HealTank(tank);
        TR_Chat(client, "Tank #%d 已治疗", tank);
    }
    else if (StrEqual(info, "a:sethp"))
    {
        if (!TR_BeginInput(client, TR_PEND_TANKHP, tank))
        {
            TR_Chat(client, "操作已过期，请重新打开菜单");
            return 0;
        }
        TR_Chat(client, "请在 30 秒内在聊天栏输入 Tank #%d 的目标血量（发送 cancel 取消）", tank);
        return 0;
    }
    else if (StrEqual(info, "a:applyhp"))
    {
        TR_ApplyHealthPolicy(tank, "单独应用");
        TR_Chat(client, "已应用当前血量策略（当前 %d 最大 %d）", GetClientHealth(tank),
            GetEntProp(tank, Prop_Data, "m_iMaxHealth"));
    }
    else if (StrEqual(info, "a:window"))
    {
        g_bTankStrategyOff[tank] = false;
        TR_StartRockWindow(tank, "管理员手动开启");
        TR_Chat(client, "首石窗口状态：%s", g_bTankRockWindow[tank] ? "开" : "关");
    }
    else if (StrEqual(info, "a:togglestrategy"))
    {
        g_bTankStrategyOff[tank] = !g_bTankStrategyOff[tank];
        if (g_bTankStrategyOff[tank]) g_ThrowReceipt[tank].first = false;
        TR_Chat(client, "该 Tank 首石策略：%s", !g_bTankStrategyOff[tank] ? "开" : "关");
    }
    else if (StrEqual(info, "a:reset"))
    {
        g_iTankReleaseCount[tank] = 0;
        g_iTankSwingCount[tank] = 0;
        g_iTankHitCount[tank] = 0;
        g_iTankBlockedCount[tank] = 0;
        g_iTankOverrides[tank] = 0;
        g_bTankFirstContact[tank] = false;
        TR_Chat(client, "该 Tank 统计已重置");
    }
    else if (StrEqual(info, "a:kill"))
    {
        bool killed = TR_KillTank(tank, "单只菜单处死", true);
        TR_Chat(client, "Tank #%d：%s", tank, killed ? "已处死" : "未确认退场");
        ShowTankListMenu(client);
        return 0;
    }
    ShowTankMenu(client, tank);
    return 0;
}

// ---------------------------------------------------------------- 预设
void ShowPresetMenu(int client)
{
    g_iMenuView[client] = SEC_PRESET;
    Menu menu = TR_NewMenu(Handler_Preset, "参数预设与保存\n会话改动自动保留；预设槽持久化到文件", true, 6);
    char key[24];
    char text[96];
    for (int i = 0; i < TR_PRESET_SLOTS; i++)
    {
        TR_FormatPresetSlot(i, text, sizeof(text));
        Format(key, sizeof(key), "ps:%d", i);
        menu.AddItem(key, text);
    }
    menu.AddItem("a:restore_all", "恢复全部初始值", TR_EditDraw(client));
    menu.AddItem("a:save_settings", "保存当前设置到文件", TR_EditDraw(client));
    menu.AddItem("a:reload", "重新加载设置文件", TR_EditDraw(client));
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Preset(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMainMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "a:restore_all"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        TR_Restore(client);
        ShowPresetMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:save_settings"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        TR_SaveConfig(client);
        ShowPresetMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:reload"))
    {
        if (!TR_CanEdit(client)) return 0;
        TR_LoadConfig(client);
        ShowPresetMenu(client);
        return 0;
    }
    if (StrContains(info, "ps:") == 0)
    {
        int slot = StringToInt(info[3]);
        if (slot >= 0 && slot < TR_PRESET_SLOTS)
        {
            g_iMenuSlot[client] = slot;
            ShowPresetSlotMenu(client, slot);
        }
        return 0;
    }
    return 0;
}

void ShowPresetSlotMenu(int client, int slot)
{
    g_iMenuView[client] = 300 + slot;
    char rawName[64], safeName[32];
    if (TR_GetPresetName(slot, rawName, sizeof(rawName)))
    {
        TR_TruncateUtf8(rawName, safeName, sizeof(safeName), 20);
    }
    else
    {
        strcopy(safeName, sizeof(safeName), "（空）");
    }
    char title[128];
    Format(title, sizeof(title), "预设槽 %d：%s\n选择预设操作", slot + 1, safeName);
    Menu menu = TR_NewMenu(Handler_PresetSlot, title, true, 5);
    int draw = TR_EditDraw(client);
    menu.AddItem("a:apply", "应用该预设", draw);
    menu.AddItem("a:save", "保存当前参数到该槽（聊天输入名）", draw);
    menu.AddItem("a:rename", "重命名该槽（聊天输入名）", draw);
    menu.AddItem("a:delete", "删除该槽", draw);
    TR_BindMenu(client, menu);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_PresetSlot(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client) || !TR_CurrentMenu(client, menu))
    {
        return 0;
    }
    int slot = g_iMenuSlot[client];
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowPresetMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (!TR_CanEdit(client))
    {
        TR_Chat(client, "权限不足：只读模式不能修改预设");
        ShowPresetSlotMenu(client, slot);
        return 0;
    }
    if (StrEqual(info, "a:apply"))
    {
        TR_LoadConfig(client, slot);
        ShowPresetSlotMenu(client, slot);
        return 0;
    }
    if (StrEqual(info, "a:save") || StrEqual(info, "a:rename"))
    {
        if (!TR_BeginInput(client, StrEqual(info, "a:save") ? TR_PEND_PRESET : TR_PEND_RENAME, slot))
        {
            TR_Chat(client, "操作已过期，请重新打开菜单");
            return 0;
        }
        TR_Chat(client, "请在 30 秒内在聊天栏输入预设名称（最多 31 字节，发送 cancel 取消）");
        return 0;
    }
    if (StrEqual(info, "a:delete"))
    {
        TR_DeletePreset(client, slot);
        ShowPresetSlotMenu(client, slot);
        return 0;
    }
    return 0;
}

// ---------------------------------------------------------------- 监控
void ShowMonitorMenu(int client)
{
    g_iMenuView[client] = SEC_MONITOR;
    char title[160];
    Format(title, sizeof(title), "实时监控 | %.0fT(%.3fs)\n生%d 投%d 拳%d 中%d",
        TR_CurrentTickRate(), TR_TickInterval(), g_iStatSpawns,
        g_iStatReleases, g_iStatSwings, g_iStatHits);

    Menu menu = TR_NewMenu(Handler_Monitor, title, true, 4);
    int list[MAXPLAYERS + 1];
    int count = TR_GetTankList(list, sizeof(list), true);
    char key[24];
    char text[96];
    if (count == 0)
    {
        menu.AddItem("x:none", "当前没有在场 Tank", ITEMDRAW_DISABLED);
    }
    for (int i = 0; i < count; i++)
    {
        Format(key, sizeof(key), "t:%d", list[i]);
        TR_FormatMenuTankLine(list[i], text, sizeof(text));
        menu.AddItem(key, text);
    }
    menu.AddItem("a:refresh", "刷新监控数据");
    Format(text, sizeof(text), "调试输出：%s", g_cvDebug.BoolValue ? "开" : "关");
    menu.AddItem("a:toggledebug", text, TR_EditDraw(client));
    Format(text, sizeof(text), "事件日志：%s", g_cvLogEvents.BoolValue ? "开" : "关");
    menu.AddItem("a:togglelog", text, TR_EditDraw(client));
    menu.AddItem("a:dump", "导出诊断文件");
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Monitor(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMainMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "a:refresh") || StrContains(info, "x:") == 0)
    {
        ShowMonitorMenu(client);
        return 0;
    }
    if (StrContains(info, "t:") == 0)
    {
        int tank = StringToInt(info[2]);
        if (tank > 0 && tank <= MaxClients && TR_IsTankClient(tank))
        {
            ShowTankMenu(client, tank);
        }
        else
        {
            ShowMonitorMenu(client);
        }
        return 0;
    }
    if (StrEqual(info, "a:toggledebug") || StrEqual(info, "a:togglelog"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        if (StrEqual(info, "a:toggledebug"))
        {
            g_cvDebug.BoolValue = !g_cvDebug.BoolValue;
            TR_Chat(client, "调试输出：%s", g_cvDebug.BoolValue ? "开" : "关");
        }
        else
        {
            g_cvLogEvents.BoolValue = !g_cvLogEvents.BoolValue;
            TR_Chat(client, "事件日志：%s", g_cvLogEvents.BoolValue ? "开" : "关");
        }
        ShowMonitorMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:dump"))
    {
        if (!TR_IsAdmin(client))
        {
            TR_Chat(client, "权限不足：导出诊断需要管理员权限");
            return 0;
        }
        char path[PLATFORM_MAX_PATH];
        TR_WriteDiagnosticDump(path, sizeof(path));
        TR_Chat(client, "诊断文件已写入：%s", path);
        ShowMonitorMenu(client);
        return 0;
    }
    return 0;
}

// ---------------------------------------------------------------- 状态与帮助
void ShowStatusMenu(int client)
{
    g_iMenuView[client] = SEC_STATUS;
    char rawMode[64], rawMap[128], rawDiff[32], mode[24], map[32], diff[24];
    TR_GetMode(rawMode, sizeof(rawMode));
    GetCurrentMap(rawMap, sizeof(rawMap));
    TR_GetDifficulty(rawDiff, sizeof(rawDiff));
    TR_TruncateUtf8(rawMode, mode, sizeof(mode), 14);
    TR_TruncateUtf8(rawMap, map, sizeof(map), 22);
    TR_TruncateUtf8(rawDiff, diff, sizeof(diff), 14);

    char title[192];
    Format(title, sizeof(title), "状态、兼容与帮助 v%s\n模式：%s | 难度：%s\n地图：%s",
        TR_VERSION, mode, diff, map);

    Menu menu = TR_NewMenu(Handler_Status, title, true, 6);
    menu.AddItem("a:toggle_enabled", TR_FeatureEnabled() ? "功能总开关：开" : "功能总开关：关", TR_IsAdmin(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    menu.AddItem("a:chat_status", "聊天栏输出完整状态");
    menu.AddItem("a:probe", "重新探测依赖与脚本", TR_IsAdmin(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    menu.AddItem("a:help", "查看帮助与命令");
    menu.AddItem("a:restore_all", "恢复全部参数初始值", TR_EditDraw(client));
    menu.AddItem("a:dump", "导出诊断文件", TR_IsAdmin(client) ? ITEMDRAW_DEFAULT : ITEMDRAW_DISABLED);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Status(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowMainMenu(client);
        }
        return 0;
    }
    if (action != MenuAction_Select)
    {
        return 0;
    }
    char info[64];
    menu.GetItem(item, info, sizeof(info));
    if (StrEqual(info, "a:toggle_enabled"))
    {
        if (!TR_IsAdmin(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        g_cvEnabled.BoolValue = !g_cvEnabled.BoolValue;
        TR_Chat(client, "功能总开关：%s（关闭后所有修改与策略停止）", g_cvEnabled.BoolValue ? "开" : "关");
        TR_Log("管理员#%d 切换功能总开关为 %d", client, g_cvEnabled.BoolValue ? 1 : 0);
        ShowStatusMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:chat_status"))
    {
        TR_PrintStatus(client);
        ShowStatusMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:probe"))
    {
        TR_ProbeDependencies();
        TR_Chat(client, "依赖探测：Left4DHooks=%s；脚本=%s", g_bLeft4D ? "可用" : "不可用", g_sVStatus);
        ShowStatusMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:help"))
    {
        ShowHelpMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:restore_all"))
    {
        if (!TR_CanEdit(client))
        {
            TR_Chat(client, "权限不足");
            return 0;
        }
        TR_Restore(client);
        ShowStatusMenu(client);
        return 0;
    }
    if (StrEqual(info, "a:dump"))
    {
        char path[PLATFORM_MAX_PATH];
        TR_WriteDiagnosticDump(path, sizeof(path));
        TR_Chat(client, "诊断文件已写入：%s", path);
        ShowStatusMenu(client);
        return 0;
    }
    return 0;
}

void ShowHelpMenu(int client)
{
    g_iMenuView[client] = SEC_STATUS;
    Menu menu = TR_NewMenu(Handler_Help, "帮助与控制台命令\n聊天：!tank 主菜单 | !tank2 二号菜单", true, 5);
    menu.AddItem("x:1", "sm_tank / sm_tank2：打开主/二号菜单", ITEMDRAW_DISABLED);
    menu.AddItem("x:2", "sm_tank_status / diag：查看状态与诊断", ITEMDRAW_DISABLED);
    menu.AddItem("x:3", "sm_tank_dump：导出诊断文件", ITEMDRAW_DISABLED);
    menu.AddItem("x:4", "sm_tank_spawn [native|band|aim|near]", ITEMDRAW_DISABLED);
    menu.AddItem("x:5", "sm_tank_clear / kill：清理或处死 Tank", ITEMDRAW_DISABLED);
    menu.AddItem("x:6", "sm_tank_set <参数> <值>：修改参数", ITEMDRAW_DISABLED);
    menu.AddItem("x:7", "sm_tank_restore [参数|all]：恢复初值", ITEMDRAW_DISABLED);
    menu.AddItem("x:8", "sm_tank_preset <save|load|del|list>", ITEMDRAW_DISABLED);
    menu.AddItem("x:9", "sm_tank_debug / log / reload：调试重载", ITEMDRAW_DISABLED);
    menu.Display(client, MENU_TIME_FOREVER);
}

public int Handler_Help(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End)
    {
        delete menu;
        return 0;
    }
    if (!TR_CanOpen(client))
    {
        return 0;
    }
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack)
        {
            ShowStatusMenu(client);
        }
        return 0;
    }
    if (action == MenuAction_Select)
    {
        ShowStatusMenu(client);
    }
    return 0;
}

// ---------------------------------------------------------------- 聊天输入
bool TR_HandleChatInput(int client, const char[] text)
{
    if (g_iPendKind[client] == TR_PEND_NONE)
    {
        return false;
    }
    if (!TR_InputCurrent(client))
    {
        TR_CancelInput(client, true);
        return true;
    }
    char buffer[128];
    if (strlen(text) >= sizeof(buffer))
    {
        TR_CancelInput(client);
        TR_Chat(client, "输入过长，已取消");
        return true;
    }
    strcopy(buffer, sizeof(buffer), text);
    TrimString(buffer);

    if (StrEqual(buffer, "cancel", false) || StrEqual(buffer, "取消", false))
    {
        TR_CancelInput(client);
        TR_Chat(client, "已取消输入");
        return true;
    }

    int kind = g_iPendKind[client];
    TR_CancelInput(client);

    if (kind == TR_PEND_TOTAL || kind == TR_PEND_GOAL)
    {
        if (!TR251_Admin(client)) return true;
        bool cold = kind == TR_PEND_TOTAL;
        int value = TR251_Integer(buffer, cold ? 33 : 0, cold ? 255 : 254);
        if (value < 0) TR_Chat(client, "只接受范围内的十进制整数");
        else if (cold) g_SlotDraft[client] = value;
        else g_GoalDraft[client] = value;
        TR251_Open(client, false);
        return true;
    }
    if (kind == TR_PEND_PRESET || kind == TR_PEND_RENAME)
    {
        int slot = g_iPendSlot[client];
        if (strlen(buffer) < 1 || strlen(buffer) > 31)
        {
            TR_Chat(client, "预设名称长度必须为 1~31 字节");
            return true;
        }
        TR_SaveConfig(client, slot, buffer, kind == TR_PEND_RENAME);
        ShowPresetSlotMenu(client, slot);
        return true;
    }

    if (kind == TR_PEND_TANKHP)
    {
        int tank = g_iPendTank[client];
        if (!TR_IsTankClient(tank))
        {
            TR_Chat(client, "该 Tank 已不存在");
            return true;
        }
        float amount;
        if (!TR_Number(buffer, amount, true) || amount < 1.0)
        {
            TR_Chat(client, "请输入可表示的正整数血量");
            return true;
        }
        int hp = RoundToNearest(amount);
        int maxhp = GetEntProp(tank, Prop_Data, "m_iMaxHealth");
        if (hp > maxhp)
        {
            SetEntProp(tank, Prop_Data, "m_iMaxHealth", hp);
        }
        SetEntityHealth(tank, hp);
        TR_Chat(client, "Tank #%d 血量已设为 %d（最大 %d）", tank, GetClientHealth(tank),
            GetEntProp(tank, Prop_Data, "m_iMaxHealth"));
        ShowTankMenu(client, tank);
        return true;
    }

    if (kind == TR_PEND_PARAM)
    {
        int idx = g_iPendParam[client];
        if (idx < 0 || idx >= g_iParamCount)
        {
            TR_Chat(client, "参数状态已失效，请重新打开菜单");
            return true;
        }
        float value;
        if (!TR_Number(buffer, value, g_bParamInt[idx]) || !TR_ValidValue(idx, value))
        {
            TR_Chat(client, "数值无效或越界");
            return true;
        }
        TR_SetAndReport(client, idx, value);
        ShowParamMenu(client, idx);
        return true;
    }

    return false;
}
