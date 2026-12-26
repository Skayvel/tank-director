// SPDX-License-Identifier: GPL-3.0-or-later
// Versioned settings separate from legacy presets. No slot change on a live server.
#define TR_PEND_TOTAL 5
#define TR_PEND_GOAL 6
int g_SlotDraft[MAXPLAYERS + 1];
int g_GoalDraft[MAXPLAYERS + 1];
int g_ColdSlots, g_SavedGoal, g_SettingsGeneration, g_EditGeneration[MAXPLAYERS + 1];
bool g_SettingsRead;

int TR251_Integer(const char[] text, int low, int high)
{
    int size = strlen(text);
    if (size < 1 || size > 3 || (size > 1 && text[0] == '0')) return -1;
    int value;
    for (int i = 0; i < size; i++)
    {
        if (text[i] < '0' || text[i] > '9') return -1;
        value = value * 10 + text[i] - '0';
    }
    return value >= low && value <= high ? value : -1;
}

void TR251_Path(char[] path, int size)
{
    BuildPath(Path_SM, path, size, "data/tr251-slots.txt");
}

bool TR251_Read(int &total, int &goal)
{
    char path[PLATFORM_MAX_PATH], line[64], parts[3][16];
    TR251_Path(path, sizeof(path));
    File file = OpenFile(path, "r");
    if (file == null) return false;
    bool ok = file.ReadLine(line, sizeof(line)) && !file.ReadLine(path, sizeof(path));
    delete file;
    TrimString(line);
    if (!ok || ExplodeString(line, " ", parts, 3, 16) != 3 || !StrEqual(parts[0], "TR251")) return false;
    int a = TR251_Integer(parts[1], 33, 255);
    int b = TR251_Integer(parts[2], 0, 254);
    char canonical[32];
    Format(canonical, sizeof(canonical), "TR251 %d %d", a, b);
    if (a < 33 || b < 0 || b >= a || !StrEqual(line, canonical)) return false;
    total = a;
    goal = b;
    return true;
}

void TR251_LoadSettings()
{
    if (g_SettingsRead) return;
    g_SettingsRead = true;
    g_ColdSlots = MaxClients;
    g_SavedGoal = g_cvAutoLimit.IntValue;
    char path[PLATFORM_MAX_PATH];
    TR251_Path(path, sizeof(path));
    if (!FileExists(path)) return;
    if (!TR251_Read(g_ColdSlots, g_SavedGoal))
    {
        SetFailState("Invalid data/tr251-slots.txt");
        return;
    }
    if (g_ColdSlots == MaxClients && !TR_ParamWrite(TR_FindParamByName("tankrun_auto_limit"), float(g_SavedGoal)))
        TR_Log("TR251 saved goal unavailable, inspect live value");
}

bool TR251_Save(int total, int goal)
{
    if (total < 33 || total > 255 || goal < 0 || goal >= total) return false;
    char path[PLATFORM_MAX_PATH], tmp[PLATFORM_MAX_PATH];
    TR251_Path(path, sizeof(path));
    BuildPath(Path_SM, tmp, sizeof(tmp), "data/tr251-slots.tmp");
    File file = OpenFile(tmp, "w");
    if (file == null) return false;
    bool ok = file.WriteLine("TR251 %d %d", total, goal) && file.Flush();
    delete file;
    if (!ok) return false;
    // Windows RenameFile cannot replace an existing destination. Keep the
    // old value until the staged file is closed, roll back a failed rename.
    char backup[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, backup, sizeof(backup), "data/tr251-slots.bak");
    bool existed = FileExists(path);
    if (existed && ((FileExists(backup) && !DeleteFile(backup)) || !RenameFile(backup, path)))
        return false;
    if (!RenameFile(path, tmp))
    {
        if (existed && !RenameFile(path, backup)) TR_Log("TR251: restore data/tr251-slots.bak before restart");
        return false;
    }
    int a, b;
    if (!TR251_Read(a, b) || a != total || b != goal) return false;
    g_ColdSlots = total;
    g_SavedGoal = goal;
    g_SettingsGeneration++;
    return true;
}

bool TR251_Admin(int client)
{
    return client > 0 && client <= MaxClients && TR_CanEdit(client) && !IsFakeClient(client)
        && CheckCommandAccess(client, "sm_tank3", ADMFLAG_CONFIG)
        && !g_bMapEnding && !g_bRoundEnded && g_bSessionReady;
}

// Read-only snapshot on menu open. Never re-run start-area detection here:
// TR_HumanHasLeftStart can issue script commands and change the leader.
int TR251_MenuEstimate(int free, int need, int slots, int goalRoom)
{
    if (free < 0 || need <= 0 || slots < 0) return -1;
    if (free < need || slots == 0 || goalRoom <= 0) return 0;
    // First admission includes all existing rock reservations. Charge the
    // same full native + rock allowance for each further attempt.
    int count = 1 + (free - need) / (TR_NATIVE_EDICTS + TR_ROCK_EDICTS);
    if (count > slots) count = slots;
    if (count > goalRoom) count = goalRoom;
    return count;
}

void TR251_MenuTitle(char[] title, int size)
{
    if (!TR251_Ready() || !TR_IsMapRunning() || GetMaxEntities() <= MaxClients + 1)
    {
        strcopy(title, size, "三号 · 容量未就绪，估算未知\n总槽+1 实体位-1");
        return;
    }
    ConVar survivors = FindConVar("survivor_limit");
    int reserved = TR_ReservedTankSlots();
    int live = TR_FrontTankCount();
    int available = TR_FreeNativeSlots();
    int free = TR_FreeEdicts();
    int need = TR_EDICT_RESERVE + (live + 1) * TR_ROCK_EDICTS + TR_NATIVE_EDICTS;
    char estimate[16] = "未知";
    if (g_bLeft4D && TR_ManagedCapacityActive() && TR_NativeRosterReady()
        && !TC_ManagedMode() && !TC_GetLiveReplicas() && !g_BatchRequested && !g_BatchWait
        && !g_TCSpawning && !g_bFrontSpawnOwned && !g_bFrontReplacement && !TR_NativePending()
        && !HS_HandoffInProgress() && g_bHumanLeftStart && TR_HasLeader()
        && TR_LeadEligible(GetClientFromSerial(g_ExitSerial))
#if !defined TR_LAB_244
        && HS_IsActive()
#endif
        )
    {
        int count = TR251_MenuEstimate(free, need, available, TR_FrontGoal() - live);
        if (count >= 0) IntToString(count, estimate, sizeof(estimate));
    }
    // In this profile a populated team reserves one handoff, an empty
    // team also reserves one player, and active solo-full reserves neither.
    Format(title, size, "三号 总槽%d 已占%d 可用%d\n预留 玩家%d 交接%d 生还限%d\n在场%d 目标%d 已存%d/%d\n非玩家实体余%d 下只需%d\n保守估可加%s（不保证）\n总槽+1 实体位-1",
        MaxClients, GetClientCount(false), available, reserved > 1 ? 1 : 0, reserved > 0 ? 1 : 0,
        survivors == null ? -1 : survivors.IntValue, live, g_cvAutoLimit.IntValue,
        g_ColdSlots, g_SavedGoal, free, need, estimate);
}

void TR251_Open(int client, bool fresh = true)
{
    if (!TR251_Admin(client)) return;
    if (fresh)
    {
        g_SlotDraft[client] = g_ColdSlots;
        g_GoalDraft[client] = g_cvAutoLimit.IntValue;
        g_EditGeneration[client] = g_SettingsGeneration;
    }
    char title[256], line[64];
    TR251_MenuTitle(title, sizeof(title));
    Menu menu = TR_NewMenu(TR251_Menu, title, true, 5);
    TR_BindMenu(client, menu);
    Format(line, sizeof(line), "重启总槽 %d", g_SlotDraft[client]);
    menu.AddItem("total", line);
    Format(line, sizeof(line), "目标 %d（0自动）", g_GoalDraft[client]);
    menu.AddItem("goal", line);
    menu.AddItem("apply", "仅应用目标");
    menu.AddItem("save", "保存供重启");
    menu.AddItem("restore", "恢复已存草稿");
    menu.Display(client, MENU_TIME_FOREVER);
}

public int TR251_Menu(Menu menu, MenuAction action, int client, int item)
{
    if (action == MenuAction_End) { delete menu; return 0; }
    if (action != MenuAction_Select && action != MenuAction_Cancel) return 0;
    if (!TR251_Admin(client) || !TR_CurrentMenu(client, menu)) return 0;
    if (action == MenuAction_Cancel)
    {
        if (item == MenuCancel_ExitBack) ShowMainMenu(client);
        return 0;
    }
    if (g_EditGeneration[client] != g_SettingsGeneration)
    {
        TR_Chat(client, "设置已变，请重新确认");
        TR251_Open(client);
        return 0;
    }
    char key[16];
    menu.GetItem(item, key, sizeof(key));
    int total = g_SlotDraft[client], goal = g_GoalDraft[client];
    if (StrEqual(key, "total") || StrEqual(key, "goal"))
    {
        bool cold = StrEqual(key, "total");
        if (TR_BeginInput(client, cold ? TR_PEND_TOTAL : TR_PEND_GOAL, 0))
            TR_Chat(client, cold ? "输入重启总槽 33–255，或 cancel" : "输入目标 0–254，或 cancel");
        return 0;
    }
    if (StrEqual(key, "restore"))
    {
        g_SlotDraft[client] = g_ColdSlots;
        g_GoalDraft[client] = g_SavedGoal;
    }
    else if (StrEqual(key, "apply"))
    {
        if (goal < 0 || goal >= MaxClients || !TR_ParamWrite(TR_FindParamByName("tankrun_auto_limit"), float(goal))
            || g_cvAutoLimit.IntValue != goal) TR_Chat(client, "当前容量或参数拒绝，未应用目标");
        else
        {
            g_EditGeneration[client] = ++g_SettingsGeneration;
            TR_Chat(client, "已应用目标 %d，实际受可用槽和实体余量限制", goal);
        }
    }
    else if (StrEqual(key, "save"))
    {
        if (!TR251_Save(total, goal)) TR_Chat(client, "保存失败，请核对目标小于总槽及目录可写");
        else
        {
            g_EditGeneration[client] = g_SettingsGeneration;
            TR_Chat(client, "已保存，下次冷启读取。当前总槽不变");
        }
    }
    TR251_Open(client, false);
    return 0;
}

public Action Command_TankMenu3(int client, int args)
{
    if (!TR251_Admin(client)) TR_Reply(client, "三号菜单仅限游戏内配置管理员");
    else TR251_Open(client);
    return Plugin_Handled;
}
