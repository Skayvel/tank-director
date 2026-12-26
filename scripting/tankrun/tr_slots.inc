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

// SPDX-License-Identifier: GPL-3.0-or-later
// F11. This module owns only a settings file. Its argument is a measured
// capacity, not a request. The menu adapter is responsible for readiness.
bool TR251_StorageClass(int measured)
{
    return (measured >= 1 && measured <= 32) || measured == 255;
}

bool TR251_PathFor(int measured, char[] path, int size, int kind)
{
    if (!TR251_StorageClass(measured) || kind < 0 || kind > 2 || size < PLATFORM_MAX_PATH)
        return false;
    static const char names[][] = {
        "data/tr251-listen.txt", "data/tr251-listen.tmp", "data/tr251-listen.bak",
        "data/tr251-listen-255.txt", "data/tr251-listen-255.tmp", "data/tr251-listen-255.bak"
    };
    int used = BuildPath(Path_SM, path, size, names[kind + (measured == 255 ? 3 : 0)]);
    return used > 0 && used < size - 1;
}

bool TR251_StoredPair(int measured, int total, int goal)
{
    return TR251_StorageClass(measured) && TR251_StorageClass(total)
        && (measured == 255) == (total == 255) && goal >= 0 && goal < total;
}

// Consume at most three decimal digits. Do not accept a sign, leading zero,
// whitespace, an extra field or a trailing comment.
int TR251_ReadField(const char[] line, int &pos)
{
    int start = pos;
    int number;
    while (line[pos] >= '0' && line[pos] <= '9')
    {
        if (pos - start == 3 || (pos > start && line[start] == '0')) return -1;
        number = number * 10 + line[pos++] - '0';
    }
    return pos == start ? -1 : number;
}

bool TR251_ParseSaved(const char[] line, int measured, int &total, int &goal)
{
    if (strncmp(line, "TR251 ", 6, true) != 0) return false;
    int pos = 6;
    int count = TR251_ReadField(line, pos);
    if (count < 1 || line[pos] != ' ') return false;
    pos++;
    int target = TR251_ReadField(line, pos);
    if (!TR251_StoredPair(measured, count, target)) return false;
    if (line[pos] == '\r')
    {
        pos++;
        if (line[pos] != '\n') return false;
    }
    if (line[pos] == '\n') pos++;
    if (line[pos] != '\0') return false;
    total = count;
    goal = target;
    return true;
}

bool TR251_ReadAt(const char[] path, int measured, int &total, int &goal)
{
    if (!TR251_StorageClass(measured)) return false;
    int bytes = FileSize(path);
    if (bytes < 9 || bytes > 15) return false;
    File f = OpenFile(path, "rb");
    if (f == null) return false;
    char line[32], extra[8];
    bool read = f.ReadLine(line, sizeof(line)) && !f.ReadLine(extra, sizeof(extra));
    delete f;
    if (!read || strlen(line) != bytes || FileSize(path) != bytes) return false;
    return TR251_ParseSaved(line, measured, total, goal);
}

bool TR251_Matches(const char[] path, int measured, int total, int goal)
{
    int a, b;
    return TR251_ReadAt(path, measured, a, b) && a == total && b == goal;
}

bool TR251_WriteAtCapacity(int measured, int total, int goal)
{
    if (measured != total || !TR251_StoredPair(measured, total, goal)) return false;
    char path[PLATFORM_MAX_PATH], tmp[PLATFORM_MAX_PATH], bak[PLATFORM_MAX_PATH];
    if (!TR251_PathFor(measured, path, sizeof(path), 0)
        || !TR251_PathFor(measured, tmp, sizeof(tmp), 1)
        || !TR251_PathFor(measured, bak, sizeof(bak), 2) || FileExists(tmp))
        return false;
    int previousSlots, previousGoal, a, b;
    bool existed = FileExists(path);
    if (existed && !TR251_ReadAt(path, measured, previousSlots, previousGoal)) return false;
    bool hadBackup = FileExists(bak);
    if (hadBackup && (!existed || !TR251_ReadAt(bak, measured, a, b))) return false;
    File f = OpenFile(tmp, "wb");
    if (f == null) return false;
    bool ok = f.WriteLine("TR251 %d %d", total, goal) && f.Flush();
    delete f;
    if (!ok || !TR251_Matches(tmp, measured, total, goal))
    {
        DeleteFile(tmp);
        return false;
    }
    if (existed)
    {
        if (!TR251_Matches(path, measured, previousSlots, previousGoal)
            || (hadBackup && (!TR251_Matches(bak, measured, a, b) || !DeleteFile(bak)))
            || !RenameFile(bak, path))
        {
            DeleteFile(tmp);
            return false;
        }
    }
    if (!RenameFile(path, tmp))
    {
        if (existed && !FileExists(path) && !RenameFile(path, bak))
            TR_Log("TR251: recover settings backup before retry");
        DeleteFile(tmp);
        return false;
    }
    if (TR251_Matches(path, measured, total, goal)) return true;
    // Keep the unreadable replacement for inspection. Never overwrite the
    // previous known-good record, even if the filesystem fails again.
    if (RenameFile(tmp, path) && existed && RenameFile(path, bak))
        TR_Log("TR251: settings verification failed, previous file restored");
    else
        TR_Log("TR251: settings verification failed, inspect backup and temporary files");
    return false;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside the local host main script. Observe the already validated
// runtime value. Do not request, initialize or change a slot.
bool TR251_SettingsReady()
{
    return TR251_Ready() && MaxClients <= MAXPLAYERS && TR251_StorageClass(MaxClients);
}

void TR251_LoadSettings()
{
    if (g_SettingsRead || !TR251_SettingsReady()) return;
#if defined TR_STANDARD
    if (g_cvAutoLimit.IntValue >= MaxClients) g_cvAutoLimit.IntValue = MaxClients - 1;
#endif
    g_ColdSlots = MaxClients;
    g_SavedGoal = g_cvAutoLimit.IntValue;
    char path[PLATFORM_MAX_PATH], bak[PLATFORM_MAX_PATH], tmp[PLATFORM_MAX_PATH];
    if (!TR251_PathFor(MaxClients, path, sizeof(path), 0)
        || !TR251_PathFor(MaxClients, bak, sizeof(bak), 2)
        || !TR251_PathFor(MaxClients, tmp, sizeof(tmp), 1))
    {
        SetFailState("TR251: settings path unavailable");
        return;
    }
    if (!FileExists(path))
    {
        if (FileExists(bak) || FileExists(tmp))
        {
            SetFailState("TR251: incomplete settings transaction for %d slots, review backup", MaxClients);
            return;
        }
        g_SettingsRead = true;
        TR_Audit("event=f49_load map=%d disk=0 total=%d goal=%d live=%d applied=0",
            g_NativeMapEpoch, MaxClients, g_SavedGoal, g_cvAutoLimit.IntValue);
        return;
    }
    int previousSlots, previousGoal;
    if (!TR251_ReadAt(path, MaxClients, previousSlots, previousGoal))
    {
        SetFailState("TR251: invalid goal file for %d slots", MaxClients);
        return;
    }
    g_SettingsRead = true;
    g_ColdSlots = previousSlots;
    g_SavedGoal = previousGoal;
    bool applied = previousSlots == MaxClients && TR_ParamWrite(TR_FindParamByName("tankrun_auto_limit"), float(previousGoal));
    if (previousSlots == MaxClients && !applied)
        TR_Log("TR251 saved goal unavailable, inspect live value");
    TR_Audit("event=f49_load map=%d disk=1 total=%d goal=%d live=%d applied=%d",
        g_NativeMapEpoch, previousSlots, previousGoal, g_cvAutoLimit.IntValue, applied && previousGoal == g_cvAutoLimit.IntValue);
}

bool TR251_Save(int total, int goal)
{
    if (!TR251_SettingsReady() || !g_SettingsRead || total != MaxClients) return false;
    if (!TR251_WriteAtCapacity(MaxClients, total, goal)) return false;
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
        strcopy(title, size, "三号 · 容量未就绪，估算未知\n原生槽位（只读）");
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
    Format(title, size, "三号 总槽%d 已占%d 可用%d\n预留 玩家%d 交接%d 生还限%d\n在场%d 目标%d 已存%d/%d\n非玩家实体余%d 下只需%d\n保守估可加%s（不保证）",
        MaxClients, GetClientCount(false), available, reserved > 1 ? reserved - 1 : 0, reserved > 0 ? 1 : 0,
        survivors == null ? -1 : survivors.IntValue, live, g_cvAutoLimit.IntValue,
        g_ColdSlots, g_SavedGoal, free, need, estimate);
}

