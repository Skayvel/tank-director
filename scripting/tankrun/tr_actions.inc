// SPDX-License-Identifier: GPL-3.0-or-later
// 一次只显示十个物理键。翻页由本组栈处理，不使用框架的跨页回调。
enum struct TR_View
{
    int group;
    int page;
    int offset;
    int width;
    int total;
    int parent[8];
    int prior[8];
    int depth;
    int tank;
    int slot;
    int action[10];
    int arg[10];
    int life[10];
    int serial[10];

    char title[128];
    int confirm;
    int value;
    char request[128];
    char name[32];
}
char g_Row[MAXPLAYERS + 1][10][64];
TR_View g_View[MAXPLAYERS + 1];
int g_ContactOffset[MAXPLAYERS + 1];
bool g_ControlDebug, g_ControlEvents;

bool TR_GroupAccess(int c, int group)
{
    if (c < 1 || c > MaxClients || !TR_ClientIdentity(c) || IsFakeClient(c)) return false;
    if (group == 3) return TR251_Admin(c);
    return (group == 1 || group == 2) && TR_CanOpen(c);
}

bool TR_ViewWrite(int c)
{
    return TR_GroupAccess(c, g_View[c].group) && TR_CanEdit(c)
        && !g_bMapEnding && !g_bRoundEnded && g_bSessionReady;
}

bool TR_TargetCurrent(int c)
{
    int tank = g_View[c].tank;
    return tank > 0 && tank <= MaxClients && g_MenuTarget[c].Matches(tank)
        && TR_CanTargetTank(c, tank) && TR_IsAiTank(tank);
}

bool TR_PageTarget(int page)
{
    return page == M1_tank || page == M1_profile;
}

bool TR_ReadAction(int op)
{
    switch (op)
    {
        case A_Prev, A_Next, A_Exit, A_Reject, A_Go, A_Select, A_Note, A_Refresh,
            A_Help, A_Status, A_Probe, A_Report, A_Nearest, A_Aim, A_First, A_Punch,
            A_Rock, A_Contact, A_Inspect, A_Hint, A_Usage, A_Reserve: return true;
    }
    return false;
}

bool TR_Danger(int op)
{
    switch (op)
    {
        case A_Oldest, A_Newest, A_Clear, A_Kill, A_Heal, A_Hp, A_Health,
            A_Window, A_Strategy, A_Reset, A_Single, A_HealAll, A_HealthAll,
            A_SpeedAll, A_Store, A_Load, A_Restore, A_Apply, A_SaveAs, A_Rename,
            A_Delete, A_Default, A_Original: return true;
    }
    return false;
}

void TR_Header(int c, const char[] title, int width)
{
    g_View[c].width = width;
    strcopy(g_View[c].title, sizeof(g_View[].title), title);
}

int TR_MaskIndex(int page)
{
    if (page == M2_types) return TR_FindParamByName("tankrun_rock_types");
    return TR_FindParamByName(TR_ClawTypeParams[page == M2_idle ? 0 : 1]);
}

void TR_Row(int c, int op, const char[] label, int arg = 0)
{
    int n = g_View[c].total++ - g_View[c].offset;
    if (n < 0 || n >= g_View[c].width) return;

    int page = g_View[c].page, group = g_View[c].group;
    int idx = TR_PageParam(page);
    bool active = TR_ReadAction(op) || TR_ViewWrite(c);
    char text[192], value[64];
    strcopy(text, sizeof(text), label);
    if (op == A_Go) idx = TR_PageParam(arg);
    if (op == A_Toggle || op == A_View || op == A_Hint) idx = arg;
    if (op == A_Mask) idx = TR_MaskIndex(page);
    if (idx >= 0)
    {
        float current;
        bool ready = TR_InGroup(group, idx) && TR_ParamRead(idx, current);
        if (!ready && op != A_Note && op != A_Hint) active = false;
        if (op == A_View && ready && current >= 0.0 && current <= 2.0)
            strcopy(value, sizeof(value), TR_RockViewNames[RoundToNearest(current)]);
        else if (op == A_Mask)
        {
            strcopy(text, sizeof(text), page == M2_types ? TR_RockTypeNames[arg] : TR_ClawTypeNames[arg]);
            strcopy(value, sizeof(value), (RoundToNearest(current) & (1 << arg)) ? "开" : "关");
        }
        else if (op == A_Original || op == A_Default)
        {
            if (op == A_Default && !TR_ParamDefault(idx, current)) active = false;
            if (op == A_Original)
            {
                if (!g_bParamHasOriginal[idx]) active = false;
                current = g_fParamOriginal[idx];
            }
            if (active) TR_FormatParamValueForMenu(idx, current, value, sizeof(value));
            else strcopy(value, sizeof(value), "不可用");
        }
        else if (op == A_Go || op == A_Toggle || op == A_View || op == A_Hint || op == A_Flip)
            TR_FormatValue(idx, value, sizeof(value));
    }
    switch (op)
    {
        case A_Empty, A_Disabled: active = false;
        case A_Select:
        {
            g_View[c].life[n] = g_MenuLife[arg];
            g_View[c].serial[n] = GetClientSerial(arg);
            active = TR_CanTargetTank(c, arg) && TR_IsAiTank(arg);
        }
        case A_Oldest, A_Newest:
        {
            if (TR_FindBirthOrderedTank(op == A_Newest) == 0) active = false;
        }
        case A_Slot: TR_FormatPresetSlot(arg, text, sizeof(text), group);
        case A_Apply, A_Rename, A_Delete:
        {
            char saved[64];
            if (!TR_GetPresetName(g_View[c].slot, saved, sizeof(saved), group)) active = false;
        }
        case A_Difficulty:
        {
            if (!TR306_IsConfigured() || FindConVar("z_difficulty") == null) active = false;
            TR_GetDifficulty(value, sizeof(value));
        }
        case A_Strategy: strcopy(value, sizeof(value), g_bTankStrategyOff[g_View[c].tank] ? "关" : "开");
        case A_Observe:
        {
            active = false;
            strcopy(value, sizeof(value), g_bGlowNativeTargetReady ? "就绪" : "降级");
        }
        case A_Material:
        {
            active = false;
            strcopy(text, sizeof(text), !TR_IsTankRunCoop() ? "限合作" :
                (!g_cvRockEnabled.BoolValue ? "投石已禁用" : (TR_PairHasMaterial() ? "辅助材质可用" : "无辅助材质")));
        }
        case A_Compare: strcopy(value, sizeof(value), g_ThrowComparison ? "开" : "关");
        case A_Debug: strcopy(value, sizeof(value), g_ControlDebug ? "开" : "关");
        case A_Events: strcopy(value, sizeof(value), g_ControlEvents ? "开" : "关");
        case A_Usage: Format(value, sizeof(value), "%d / %d", GetClientCount(false), MaxClients);
        case A_Go:
        {
            if (arg == M2_death) strcopy(value, sizeof(value), g_cvDeathsDoor.BoolValue ? "开" : "关");
            if (arg == M1_profile && !TR_ProfileEligible(g_View[c].tank)) active = false;
        }
        case A_Goal: IntToString(g_GoalDraft[c], value, sizeof(value));
    }
    if (value[0]) Format(text, sizeof(text), "%s %s", text, value);
    g_View[c].action[n] = active ? op : A_none;
    g_View[c].arg[n] = arg;
    TR_TruncateUtf8(text, g_Row[c][n], 64, 240 / g_View[c].width);
}

void TR_List(int c, bool monitor)
{
    int tanks[MAXPLAYERS + 1];
    int count = TR_GetTankList(tanks, sizeof(tanks), monitor);
    if (!count) TR_Row(c, A_Empty, "暂无在场 Tank");
    for (int n = 0; n < count; n++)
    {
        char line[160];
        if (n >= g_View[c].offset && n < g_View[c].offset + 4)
            TR_FormatMenuTankLine(tanks[n], line, sizeof(line));
        TR_Row(c, A_Select, line, tanks[n]);
    }
}

void TR_Nav(int c, int n, int op, const char[] label)
{
    g_View[c].action[n] = op;
    g_View[c].arg[n] = 0;
    strcopy(g_Row[c][n], 64, label);
}

void TR_Render(int c)
{
    int page = g_View[c].page, group = g_View[c].group;
    if (!TR_GroupAccess(c, group) || TR_PageGroup(page) != group) return;
    if (TR_PageTarget(page) && !TR_TargetCurrent(c))
    {
        TR_Chat(c, "该 Tank 已变化，请重新选择");
        g_View[c].confirm = 0;
        while (g_View[c].depth && TR_PageTarget(g_View[c].page))
        {
            int d = --g_View[c].depth;
            g_View[c].page = g_View[c].parent[d];
            g_View[c].offset = g_View[c].prior[d];
        }
        if (!TR_PageTarget(g_View[c].page)) TR_Render(c);
        return;
    }
    for (int n = 0; n < 10; n++) TR_Nav(c, n, A_none, "");
    char header[256], title[64];
    if (g_View[c].confirm)
    {
        strcopy(header, sizeof(header), g_View[c].request);
        TR_Nav(c, 0, A_Reject, "取消");
        TR_Nav(c, 1, A_Accept, "确认");
        TR_Nav(c, 7, A_Reject, "返回");
    }
    else
    {
        g_View[c].total = 0;
        TR_BuildPage(c, page);
        int start = g_View[c].offset, width = g_View[c].width;
        if (start >= g_View[c].total && start > 0)
        {
            g_View[c].offset = (g_View[c].total - 1) / width * width;
            TR_Render(c);
            return;
        }
        if (start || g_View[c].depth) TR_Nav(c, 7, A_Prev, start ? "上页" : "返回");
        if (start + width < g_View[c].total) TR_Nav(c, 8, A_Next, "下页");
        int idx = TR_PageParam(page);
        Format(header, sizeof(header), "%s %d/%d", g_View[c].title, 1 + start/width, (g_View[c].total + width - 1)/width);
        if (idx >= 0)
        {
            char value[32];
            TR_FormatValue(idx, value, sizeof(value));
            Format(header, sizeof(header), "%s %s%s", header, value, g_bParamVerified[idx] ? "" : " 待验");
        }
        else if (page == M1_home)
        {
            char diff[32];
            TR_GetDifficulty(diff, sizeof(diff));
            Format(header, sizeof(header), "开局与控场 %s 自动%s %.1f秒×%d", diff, g_cvAutoSpawn.BoolValue ? "开" : "关", g_cvAutoInterval.FloatValue, TR_BatchSize());
        }
        else if (page == M3_home)
            Format(header, sizeof(header), "槽位与目标 %d/2 本局%d 已存%d/%d", 1 + start/width, g_cvAutoLimit.IntValue, g_SavedGoal, g_ColdSlots);
        else if (page == M1_tank || page == M1_profile)
        {
            int tank = g_View[c].tank;
            TR_Profile kind = TR_ProfileBound(tank);
            Format(header, sizeof(header), "%s #%d HP%d %s", header, tank, GetClientHealth(tank),
                kind == TRP_ROCK ? "投石型" : (kind == TRP_MELEE ? "近战型" : "跟随"));
        }
        else if (page == M1_preset || page == M2_preset)
            TR_FormatPresetSlot(g_View[c].slot, header, sizeof(header), group);
    }
    TR_Nav(c, 9, A_Exit, "退出");
    TR_TruncateUtf8(header, title, sizeof(title), 55);
    Menu menu = new Menu(TR_MenuCallback);
    menu.Pagination = MENU_NO_PAGINATION;
    menu.ExitButton = false;
    menu.SetTitle("%s", title);
    for (int n = 0; n < 10; n++)
    {
        int draw = !g_Row[c][n][0] ? ITEMDRAW_SPACER : (g_View[c].action[n] == A_none ? ITEMDRAW_DISABLED : ITEMDRAW_DEFAULT);
        menu.AddItem("key", g_Row[c][n], draw);
    }
    TR_BindMenu(c, menu);
    menu.Display(c, MENU_TIME_FOREVER);
}

void TR_OpenGroup(int c, int group)
{
    if (!TR_GroupAccess(c, group)) return;
    TR_CancelInput(c);
    g_ContactOffset[c] = 0;
    g_View[c].group = group;
    g_View[c].page = group == 1 ? M1_home : (group == 2 ? M2_home : M3_home);
    g_View[c].offset = 0;
    g_View[c].depth = 0;
    g_View[c].confirm = 0;
    g_View[c].tank = 0;
    if (group == 3)
    {
        g_SlotDraft[c] = g_ColdSlots;
        g_GoalDraft[c] = g_cvAutoLimit.IntValue;
        g_EditGeneration[c] = g_SettingsGeneration;
    }
    TR_Render(c);
}

public Action Command_TankMenu3(int client, int args)
{
    if (!TR251_Admin(client)) TR306_MenuRefused(client);
    else TR_OpenGroup(client, 3);
    return Plugin_Handled;
}

void TR_Enter(int c, int page)
{
    if (TR_PageGroup(page) != g_View[c].group || g_View[c].depth >= 8) return;
    int d = g_View[c].depth++;
    g_View[c].parent[d] = g_View[c].page;
    g_View[c].prior[d] = g_View[c].offset;
    g_View[c].page = page;
    g_View[c].offset = 0;
}

void TR_Back(int c)
{
    if (g_View[c].offset > 0) g_View[c].offset -= g_View[c].width;
    else if (g_View[c].depth)
    {
        int d = --g_View[c].depth;
        g_View[c].page = g_View[c].parent[d];
        g_View[c].offset = g_View[c].prior[d];
    }
}


void TR_Stats(int c, int op)
{
    int count, swings, hits, blocked, stones, contacts;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!TR_IsTankClient(i)) continue;
        count++;
        swings += g_iTankSwingCount[i];
        hits += g_iTankHitCount[i];
        blocked += g_iTankBlockedCount[i];
        stones += g_iTankReleaseCount[i];
        if (g_bTankFirstContact[i]) contacts++;
    }
    if (op == A_Punch)
        TR_Chat(c, "在场%d 挥拳%d 命中%d 阻挡%d", count, swings, hits, blocked);
    else if (op == A_Rock)
    {
        TR_Chat(c, "在场%d 离手%d 已接敌%d", count, stones, contacts);
        char summary[512], rows[8][128];
        TR_FormatRockSummary(summary, sizeof(summary));
        int n = ExplodeString(summary, "\n", rows, sizeof(rows), sizeof(rows[]));
        for (int i = 0; i < n; i++) TR_Chat(c, "%s", rows[i]);
    }
    else
    {
        int start, shown;
        char line[196];
        for (int i = 1; i <= MaxClients; i++)
        {
            if (!TR_IsTankClient(i)) continue;
            if (++start <= g_ContactOffset[c] || shown >= 4) continue;
            TR_FormatTankLine(i, line, sizeof(line));
            TR_Chat(c, "%s", line);
            shown++;
        }
        g_ContactOffset[c] = g_ContactOffset[c]+shown < count ? g_ContactOffset[c]+shown : 0;
        TR_Chat(c, "接敌 %d/%d%s", contacts, count, g_ContactOffset[c] ? "，再按看下四只" : "");
    }
}

void TR_HelpRow(int c, int arg)
{
    switch (arg)
    {
        case 1: TR_Chat(c, "!tank1 打开开局与控场");
        case 2: TR_Chat(c, "!tank 和 !tankmenu 都打开开局与控场");
        case 3: TR_Chat(c, "!tank_spawn 1 单次请求 1 只，受出门、落点和资源限制");
        case 4: TR_Chat(c, "!tank_clear 清理 AI，!tank_kill 按编号或顺序处死。命令直接执行");
        case 5: TR_Chat(c, "!tank_status 查维护状态，!tank_diag 探测并导出。此处只说明");
        case 6: TR_Chat(c, "!tank_dump 属于维护命令。本页不写诊断文件");
        case 7: TR_Chat(c, "!tank_help 查看文字帮助");
    }
}

void TR_TargetAction(int c, int op, int arg, Menu menu)
{
    if (!TR_TargetCurrent(c) || !TR_ViewWrite(c)) return;
    int tank = g_View[c].tank;
    switch (op)
    {
        case A_Single:
        {
            if (!TR_ProfileApply(c, menu, tank, arg == 1 ? "rock" : (arg == 2 ? "melee" : "clear")))
                TR_Chat(c, "对象或预设已变化，请重新选择");
            else
            {
                g_ProfileMenuRevision[c] = g_ProfileRevision[tank];
                TR_Chat(c, "已更新 #%d 单克预设", tank);
            }
        }
        case A_Kill, A_Oldest, A_Newest:
        {
            if ((op == A_Oldest || op == A_Newest) && TR_FindBirthOrderedTank(op == A_Newest) != tank)
            {
                TR_Chat(c, "出生顺序已变化，未处死");
                return;
            }
            TR_Chat(c, "#%d %s", tank, TR_KillTank(tank, "菜单处死", true) ? "已处死" : "未确认退场");
        }
        case A_Heal, A_Health, A_Hp:
        {
            if (op == A_Heal) TR_HealTank(tank);
            else if (op == A_Health) TR_ApplyHealthPolicy(tank, "单只菜单", false);
            else
            {
                if (arg < 1) return;
                if (arg > GetEntProp(tank, Prop_Data, "m_iMaxHealth"))
                    SetEntProp(tank, Prop_Data, "m_iMaxHealth", arg);
                SetEntityHealth(tank, arg);
            }
            TR_Chat(c, "#%d 当前血量 %d/%d", tank, GetClientHealth(tank), GetEntProp(tank, Prop_Data, "m_iMaxHealth"));
        }
        case A_Window:
        {
            g_bTankStrategyOff[tank] = false;
            TR_StartRockWindow(tank, "手动重开");
            TR_Chat(c, "首石窗口 %s", g_bTankRockWindow[tank] ? "开" : "未开启");
        }
        case A_Strategy:
        {
            g_bTankStrategyOff[tank] = !g_bTankStrategyOff[tank];
            if (g_bTankStrategyOff[tank]) g_ThrowReceipt[tank].first = false;
            TR_Chat(c, "单只首石 %s", g_bTankStrategyOff[tank] ? "关" : "开");
        }
        case A_Reset:
        {
            g_iTankReleaseCount[tank] = 0;
            g_iTankSwingCount[tank] = 0;
            g_iTankHitCount[tank] = 0;
            g_iTankBlockedCount[tank] = 0;
            g_iTankOverrides[tank] = 0;
            g_bTankFirstContact[tank] = false;
            TR_Chat(c, "已重置 #%d 统计", tank);
        }
    }
}

void TR_GoalAction(int c, int op)
{
    if (!TR251_Admin(c) || g_EditGeneration[c] != g_SettingsGeneration) return;
    int goal = g_GoalDraft[c];
    if (op == A_Revert)
    {
        g_GoalDraft[c] = g_SavedGoal;
        g_SlotDraft[c] = g_ColdSlots;
    }
    else if (goal < 0 || goal >= MaxClients) TR_Chat(c, "当前容量拒绝该目标");
    else if (op == A_Commit)
    {
        if (!TR_ParamWrite(TR_FindParamByName("tankrun_auto_limit"), float(goal)) || g_cvAutoLimit.IntValue != goal)
            TR_Chat(c, "未能应用目标");
        else
        {
            g_EditGeneration[c] = ++g_SettingsGeneration;
            TR_Chat(c, "本局目标 %d，未保存", goal);
        }
    }
    else if (op == A_Persist)
    {
        if (!TR251_Save(MaxClients, goal)) TR_Chat(c, "保存失败，请核对存档与容量");
        else
        {
            g_EditGeneration[c] = g_SettingsGeneration;
            TR_Chat(c, "已保存 %d，同容量下次载图读取", goal);
        }
    }
}

void TR_ValueAction(int c, int op, int arg)
{
    int page = g_View[c].page;
    int idx = TR_PageParam(page);
    if (op == A_Toggle || op == A_View) idx = arg;
    if (op == A_Mask) idx = TR_MaskIndex(page);
    if (!TR_InGroup(g_View[c].group, idx) || !TR_ViewWrite(c)) return;
    float value;
    if (!TR_ParamRead(idx, value)) return;
    switch (op)
    {
        case A_Toggle, A_Flip: value = value == 0.0 ? 1.0 : 0.0;
        case A_All: value = 2.0;
        case A_Step: value += g_fParamStep[idx] * arg;
        case A_Quick:
        {
            if (arg < 0 || arg >= g_iParamQuickCount[idx]) return;
            value = g_fParamQuick[idx][arg];
        }
        case A_Default:
        {
            if (!TR_ParamDefault(idx, value)) return;
        }
        case A_Original:
        {
            if (!g_bParamHasOriginal[idx]) return;
            value = g_fParamOriginal[idx];
        }
        case A_Mask: value = float(RoundToNearest(value) ^ (1 << arg));
        case A_View: value = float((RoundToNearest(value) + 1) % sizeof(TR_RockViewNames));
        default: return;
    }
    if (!TR_ValidValue(idx, value)) TR_Chat(c, "超出当前可用范围");
    else TR_SetAndReport(c, idx, value, g_ParamCVar[idx] == g_cvDeathsDoor);
}

void TR_Execute(int c, Menu menu, int op, int arg)
{
    int group = g_View[c].group;
    int slot = g_View[c].slot, page = g_View[c].page;
    int idx = TR_PageParam(page);
    if (TR_PageGroup(page) != group || (!TR_ReadAction(op) && !TR_ViewWrite(c))) return;
    if (group == 1 && g_ControlDebug) TR_Chat(c, "控场页 %d，操作 %d", page, op);
    if (group == 1 && g_ControlEvents && !TR_ReadAction(op)) TR_Log("控场菜单操作 %d 页 %d", op, page);
    switch (op)
    {
        case A_Go:
        {
            if (arg == M1_profile)
            {
                int tank = g_View[c].tank;
                if (!TR_TargetCurrent(c) || !TR_ProfileEligible(tank)) return;
                g_ProfileMenuLife[c] = g_RockClientLife[tank];
                g_ProfileMenuRevision[c] = g_ProfileRevision[tank];
            }
            TR_Enter(c, arg);
        }
        case A_Prev: TR_Back(c);
        case A_Next: g_View[c].offset += g_View[c].width;
        case A_Status, A_Report, A_Probe:
        {
            TR_Chat(c, "控场 自动%s 间隔%.1f秒 每批%d 在场AI%d", g_cvAutoSpawn.BoolValue ? "开" : "关",
                g_cvAutoInterval.FloatValue, TR_BatchSize(), TR_CountTanks(true));
            if (op == A_Probe && TR_ViewWrite(c)) TR_VScriptProbe(true);
            if (op != A_Status) TR_Chat(c, "生成接口%s 脚本%s 出门%s", TR_HasNative("L4D2_SpawnTank") ? "有" : "无",
                g_bVValid ? "就绪" : "未就绪", g_bHumanLeftStart ? "是" : "否");
        }
        case A_Help: TR_HelpRow(c, arg);
        case A_Debug: g_ControlDebug = !g_ControlDebug;
        case A_Events: g_ControlEvents = !g_ControlEvents;
        case A_Spawn:
        {
            char message[192];
            TR_SpawnNow(c, TRSP_NATIVE, message, sizeof(message), 1);
            TR_Chat(c, "%s", message);
        }
        case A_Difficulty: TR306_ChangeDifficulty(c);
        case A_Clear: TR_Chat(c, "已清理 %d 只 AI", TR_KillAllTanks("菜单清理"));
        case A_Nearest:
        {
            if (!TR_TargetCurrent(c)) return;
            float origin[3], distance, allowed;
            int who;
            GetClientAbsOrigin(g_View[c].tank, origin);
            distance = TR_NearestSurvivorDistance(origin, who);
            int range = TR_FindParamByName("tank_throw_allow_range");
            if (range < 0 || !TR_ParamRead(range, allowed)) allowed = -1.0;
            TR_Chat(c, "最近生还者 #%d 距离%.0f 允许投距%.0f（-1 未知）", who, distance, allowed);
        }
        case A_Oldest, A_Newest, A_Kill, A_Hp, A_Health, A_Heal, A_Reset, A_Strategy, A_Window, A_Single:
            TR_TargetAction(c, op, arg, menu);
        case A_HealAll, A_HealthAll, A_SpeedAll:
        {
            if (op == A_HealAll) TR_HealAllTanks();
            else if (op == A_HealthAll) TR_ApplyHealthToAll("战斗菜单");
            else TR_ApplySpeedToAll();
            TR_Chat(c, "已执行在场 AI 操作，请核对实际值");
        }
        case A_Script:
        {
            if (!TR_VScriptProbe(true)) TR_Chat(c, "脚本未就绪");
            else if (group == 1) TR_Chat(c, "生成脚本读值已刷新");
            else TR_Chat(c, "脚本血量 %d", g_iVTankHealth);
        }
        case A_Aim: TR_Chat(c, "保留原生选敌，记录的策略不会覆盖引擎目标");
        case A_First: TR_Chat(c, "见面投石 %s，近距请求 %s，仍受原生动作和冷却限制",
            g_cvFirstRock.BoolValue ? "开" : "关", g_cvFirstRockQuickThrow.BoolValue ? "开" : "关");
        case A_Punch, A_Rock, A_Contact: TR_Stats(c, op);
        case A_Compare: TR_SetThrowComparison(c, !g_ThrowComparison);
        case A_Inspect: TR_ShowThrowComparison(c);
        case A_Hint, A_Note:
        {
            if (op == A_Hint) idx = arg;
            if (TR_InGroup(group, idx))
            {
                char actual[160];
                TR_ParamLabelValue(idx, actual, sizeof(actual));
                TR_Chat(c, "%s", actual);
                TR_Chat(c, "%s %s", g_sParamName[idx], g_sParamNote[idx]);
                if (idx == TR_FindParamByName("tankrun_rock_min_delay")) TR_Chat(c, "可保存，本版不限制引擎原生投石冷却");
                else if (op == A_Hint) TR_Chat(c, "原生路径仅供查看，不写入");
                else TR_Chat(c, "标示范围 %.2f 至 %.2f，实际受校验与引擎限制", g_fParamMin[idx], g_fParamMax[idx]);
            }
        }
        case A_Slot:
        {
            g_View[c].slot = arg;
            TR_Enter(c, group == 1 ? M1_preset : M2_preset);
        }
        case A_Store: TR_SaveConfig(c, -1, "", false, group);
        case A_Restore: TR_Restore(c, -1, group);
        case A_Load: TR_LoadConfig(c, -1, group);
        case A_Apply: TR_LoadConfig(c, slot, group);
        case A_SaveAs, A_Rename: TR_SaveConfig(c, slot, g_View[c].name, op == A_Rename, group);
        case A_Delete: TR_DeletePreset(c, slot, group);
        case A_Usage:
        {
            char snapshot[320];
            TR251_MenuTitle(snapshot, sizeof(snapshot));
            TR_Chat(c, "%s", snapshot);
        }
        case A_Reserve: TR_Chat(c, "当前预留 %d 槽，已连接客户端在断开前仍占位，估算不保证生成", TR_ReservedTankSlots());
        case A_Revert, A_Commit, A_Persist: TR_GoalAction(c, op);
        case A_Quick, A_Flip, A_Toggle, A_Mask, A_View, A_Step, A_All, A_Default, A_Original: TR_ValueAction(c, op, arg);
    }
}

bool TR_CheckGeneration(int c)
{
    if (g_View[c].group != 3 || g_EditGeneration[c] == g_SettingsGeneration) return true;
    TR_Chat(c, "设置已变，请重新核对");
    TR_OpenGroup(c, 3);
    return false;
}

void TR_Ask(int c, int op, int arg, const char[] label)
{
    g_View[c].confirm = op;
    g_View[c].value = arg;
    int page = g_View[c].page;
    if (TR_PageTarget(page) || op == A_Oldest || op == A_Newest)
        Format(g_View[c].request, 128, "#%d %s？", g_View[c].tank, label);
    else if (page == M1_preset || page == M2_preset)
        Format(g_View[c].request, 128, "%d号槽%d %s？", g_View[c].group, g_View[c].slot+1, label);
    else Format(g_View[c].request, 128, "%d号 %s？", g_View[c].group, label);
}

public int TR_MenuCallback(Menu menu, MenuAction action, int c, int item)
{
    if (action == MenuAction_End) { delete menu; return 0; }
    if (action != MenuAction_Select && action != MenuAction_Cancel) return 0;
    if (c < 1 || c > MaxClients || !TR_CurrentMenu(c, menu)) return 0;
    if (action == MenuAction_Cancel || item < 0 || item >= 10 || !TR_GroupAccess(c, g_View[c].group))
    {
        g_EditMenu[c] = null;
        return 0;
    }
    int op = g_View[c].action[item], arg = g_View[c].arg[item];
    if (op == A_Exit || op == A_none)
    {
        g_EditMenu[c] = null;
        return 0;
    }
    if (!TR_CheckGeneration(c)) return 0;
    if (!TR_ReadAction(op) && !TR_ViewWrite(c)) return 0;
    if (TR_PageTarget(g_View[c].page) && !TR_TargetCurrent(c))
    {
        TR_Render(c);
        return 0;
    }
    if (op == A_Accept || op == A_Reject)
    {
        int pending = g_View[c].confirm;
        g_View[c].confirm = 0;
        if (op == A_Accept && TR_Danger(pending))
            TR_Execute(c, menu, pending, g_View[c].value);
    }
    else if (g_View[c].confirm) return 0;
    else if (op == A_Select)
    {
        if (TR_CanTargetTank(c, arg) && g_View[c].life[item] == g_MenuLife[arg]
            && g_View[c].serial[item] == GetClientSerial(arg))
        {
            g_View[c].tank = arg;
            g_MenuTarget[c].Capture(arg);
            TR_Enter(c, M1_tank);
        }
        else TR_Chat(c, "对象已变化，请重选");
    }
    else if (op == A_Input || op == A_Hp || op == A_SaveAs || op == A_Rename || op == A_Goal)
    {
        int kind = TR_PEND_GOAL, data;
        switch (op)
        {
            case A_Input:
            {
                kind = TR_PEND_PARAM;
                data = TR_PageParam(g_View[c].page);
                if (!TR_InGroup(g_View[c].group, data)) return 0;
            }
            case A_Hp: { kind = TR_PEND_TANKHP; data = g_View[c].tank; }
            case A_SaveAs, A_Rename: { kind = op == A_Rename ? TR_PEND_RENAME : TR_PEND_PRESET; data = g_View[c].slot; }
        }
        if (TR_BeginInput(c, kind, data))
        {
            g_EditMenu[c] = null;
            if (op == A_Goal) TR_Chat(c, "30秒内输入目标 0–%d，或 cancel", MaxClients - 1);
            else TR_Chat(c, "30秒内输入%s，或 cancel", op == A_Input ? "数值" : (op == A_Hp ? "正整数血量" : "预设名（1–31字节）"));
            return 0;
        }
    }
    else if (TR_Danger(op))
    {
        if (op == A_Oldest || op == A_Newest)
        {
            int tank = TR_FindBirthOrderedTank(op == A_Newest);
            if (!tank || !TR_CanTargetTank(c, tank))
            {
                TR_Chat(c, "没有可按出生顺序操作的 AI");
                TR_Render(c);
                return 0;
            }
            g_View[c].tank = tank;
            g_MenuTarget[c].Capture(tank);
        }
        TR_Ask(c, op, arg, op == A_Clear ? "清理全部 AI（自动不变）" : g_Row[c][item]);
    }
    else TR_Execute(c, menu, op, arg);
    if (g_EditMenu[c] == menu) TR_Render(c);
    return 0;
}

bool TR_HandleChatInput(int c, const char[] text)
{
    int kind = g_iPendKind[c];
    if (kind == TR_PEND_NONE) return false;
    if (!TR_InputCurrent(c) || !TR_ViewWrite(c))
    {
        TR_CancelInput(c, true);
        return true;
    }
    TR_CancelInput(c);
    if (!TR_CheckGeneration(c)) return true;
    char buffer[128];
    strcopy(buffer, sizeof(buffer), text);
    TrimString(buffer);
    int group = g_View[c].group;
    if (strlen(text) >= sizeof(buffer)) TR_Chat(c, "输入过长，已取消");
    else if (StrEqual(buffer, "cancel", false) || StrEqual(buffer, "取消")) TR_Chat(c, "已取消输入");
    else if (kind == TR_PEND_GOAL && group == 3 && TR251_Admin(c))
    {
        int value = TR251_Integer(buffer, 0, MaxClients - 1);
        if (value < 0) TR_Chat(c, "只接受范围内无前导零的十进制整数");
        else g_GoalDraft[c] = value;
    }
    else if ((kind == TR_PEND_PRESET || kind == TR_PEND_RENAME) && group != 3 && g_iPendSlot[c] == g_View[c].slot)
    {
        if (strlen(buffer) > 31 || !TR_SafeName(buffer)) TR_Chat(c, "名称需为 1–31 字节且不含控制字符");
        else
        {
            strcopy(g_View[c].name, 32, buffer);
            char prompt[96];
            Format(prompt, sizeof(prompt), "%s %s", kind == TR_PEND_RENAME ? "改名" : "覆盖", buffer);
            TR_Ask(c, kind == TR_PEND_RENAME ? A_Rename : A_SaveAs, 0, prompt);
        }
    }
    else if (kind == TR_PEND_TANKHP && group == 1 && TR_TargetCurrent(c))
    {
        float amount;
        if (!TR_Number(buffer, amount, true) || amount < 1.0) TR_Chat(c, "血量需为可精确表示的正整数");
        else
        {
            char label[64];
            Format(label, sizeof(label), "设置血量 %d", RoundToNearest(amount));
            TR_Ask(c, A_Hp, RoundToNearest(amount), label);
        }
    }
    else if (kind == TR_PEND_PARAM)
    {
        int idx = g_iPendParam[c];
        float value;
        if (TR_InGroup(group, idx) && idx == TR_PageParam(g_View[c].page)
            && TR_Number(buffer, value, g_bParamInt[idx]) && TR_ValidValue(idx, value))
            TR_SetAndReport(c, idx, value);
        else TR_Chat(c, "数值无效或越界");
    }
    TR_Render(c);
    return true;
}
