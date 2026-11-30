// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run 综合控制中心 - 核心层
// 参数注册、配置持久化、VScript 桥接、日志与时间换算。
// 本文件只使用 SourceMod / SDKTools / Left4DHooks 公开接口。

#if defined _tankrun_core_included
 #endinput
#endif
#define _tankrun_core_included

#include <sourcemod>
#include <sdktools>
#include <sdkhooks>
#include <left4dhooks>

#define TR_VERSION      "2.3.3"
#define TR_TAG          "[TankRun]"
#define TR_PARAM_MAX    112

#define TR_CLAW_ALL        7
#define TR_ROCK_ALL        15
#define TR_ROCK_WINDUP_LIMIT  3.25
#define TR_VIEW_NATIVE     0
#define TR_VIEW_BEFORE     1
#define TR_VIEW_AFTER      2

char TR_ClawTypeNames[][] = {"上勾拳", "右勾拳", "左勾拳"};
char TR_RockTypeNames[][] = {"下勾抛（斜抛）", "单手过肩抛", "腰侧抛", "双手过顶抛（高抛）"};
char TR_RockTypeShortNames[][] = {"下勾抛", "单手过肩抛", "腰侧抛", "双手过顶抛"};
char TR_RockViewNames[][] = {"原版跟随", "锁抬手前", "锁抬手后"};
char TR_ClawPhaseNames[][] = {"未投石", "投石期"};
char TR_ClawTypeParams[][] = {"tankrun_claw_types_idle", "tankrun_claw_types_rock"};
char TR_ClawRangeParams[][] = {"tankrun_claw_range_idle", "tankrun_claw_range_rock"};
char TR_RockViewParams[][] = {
    "tankrun_rock_view_undercut", "tankrun_rock_view_onehand", "tankrun_rock_view_hip", "tankrun_rock_view_twohand"
};
#define TR_QUICK_MAX    4
#define TR_PRESET_SLOTS 8
#define TR_BRIDGE       "tankrun_bridge"
#define TR_SESSION_EXTRA 5
#define TR_NUMERIC_MAX  3.402823466e38
#define TR_INT_MAX      2147483520.0  // Largest float below the signed 32-bit overflow boundary.

enum TR_Section
{
    SEC_SPAWN = 0,
    SEC_HEALTH,
    SEC_CLAW,
    SEC_ROCK,
    SEC_TARGET,
    SEC_POS,
    SEC_RULES,
    SEC_INSTANCE,
    SEC_PRESET,
    SEC_MONITOR,
    SEC_STATUS,
    SEC_COUNT
};

enum TR_PKind
{
    TRK_ENGINE = 0,     // 引擎原生 ConVar
    TRK_PLUGIN,         // 本插件 ConVar
    TRK_VSCRIPT         // Tank Run 模式脚本字段
};

enum TR_VField
{
    TRV_NONE = 0,
    TRV_INTERVAL,
    TRV_LIMIT,
    TRV_DOUBLE,
    TRV_TANKHEALTH
};

enum TR_SpawnMode
{
    TRSP_NATIVE = 0,    // 原生随机区域选位
    TRSP_BAND,          // 距离带（围绕幸存者）
    TRSP_AIM,           // 准星/视线位置
    TRSP_VSCRIPT,       // Tank Run 脚本 ZSpawn
    TRSP_NEAR,          // 幸存者附近原生选位
    TRSP_COUNT
};

enum TR_TargetMode
{
    TRT_NATIVE = 0,
    TRT_NEAREST,
    TRT_FARTHEST,
    TRT_LOWHP,
    TRT_FIXED,
    TRT_COUNT
};

// ---------------------------------------------------------------- 插件 ConVar
ConVar g_cvEnabled;
ConVar g_cvPublicReadonly;
ConVar g_cvDebug;
ConVar g_cvLogEvents;
ConVar g_cvAiOnly;
ConVar g_cvConflictMode;
ConVar g_cvDefaultExpert;

ConVar g_cvAutoSpawn;
ConVar g_cvAutoInterval;
ConVar g_cvAutoLimit;
ConVar g_cvRotateOldest;
ConVar g_cvFastSlotReclaim;
ConVar g_cvAutoDouble;
ConVar g_cvSpawnMode;
ConVar g_cvSpawnVisibility;
ConVar g_cvSpawnMin;
ConVar g_cvSpawnMax;
ConVar g_cvSpawnAttempts;
ConVar g_cvSpawnFallback;

ConVar g_cvTargetMode;
ConVar g_cvTargetFixed;
ConVar g_cvTargetScan;
ConVar g_cvTargetSkipIncap;
ConVar g_cvTargetHysteresis;

ConVar g_cvRockEnabled;
ConVar g_cvRockMinDelay;
ConVar g_cvRockForceScale;
ConVar g_cvRockTypes;
ConVar g_cvRockView[sizeof(TR_RockViewParams)];
ConVar g_cvRockNoTurn;
ConVar g_cvRockRecovery;
ConVar g_cvRockKeepLoft;
ConVar g_cvRockAfterDelay;
ConVar g_cvRockCancelClearStamina;

ConVar g_cvFirstRock;
ConVar g_cvFirstRockTimeout;
ConVar g_cvFirstRockAttempts;
ConVar g_cvFirstRockAllowProps;
ConVar g_cvFirstRockQuickThrow;
ConVar g_cvFirstRockQuickRange;

ConVar g_cvClawScale;
ConVar g_cvClawBlock;
ConVar g_cvClawTypes[sizeof(TR_ClawTypeParams)];
ConVar g_cvClawRange[sizeof(TR_ClawRangeParams)];
ConVar g_cvTankDmgScale;
ConVar g_cvFireScale;

ConVar g_cvTankHealth;
ConVar g_cvTankMaxHealth;
ConVar g_cvModeHealth;
ConVar g_cvSpeedScale;

ConVar g_cvSkipIntro;
ConVar g_cvFastWipe;
ConVar g_cvWipeDelay;

ConVar g_cvRockTargetGlow;
ConVar g_cvNoFriendlyFire;
ConVar g_cvNoWaterSlowdown;
ConVar g_cvDeathsDoor;
ConVar g_cvBaitPunchSlay;
ConVar g_cvBaitRockSlay;

ConVar g_cvBridge;

// ---------------------------------------------------------------- 参数表
char  g_sParamName[TR_PARAM_MAX][64];
char  g_sParamLabel[TR_PARAM_MAX][96];
char  g_sParamNote[TR_PARAM_MAX][160];
float g_fParamMin[TR_PARAM_MAX];
float g_fParamMax[TR_PARAM_MAX];
float g_fParamStep[TR_PARAM_MAX];
bool  g_bParamInt[TR_PARAM_MAX];
bool  g_bParamVerified[TR_PARAM_MAX];
TR_Section g_iParamSection[TR_PARAM_MAX];
TR_PKind   g_iParamKind[TR_PARAM_MAX];
TR_VField  g_iParamVField[TR_PARAM_MAX];
float g_fParamQuick[TR_PARAM_MAX][TR_QUICK_MAX];
int   g_iParamQuickCount[TR_PARAM_MAX];
int   g_iParamCount = 0;

ConVar g_ParamCVar[TR_PARAM_MAX];
float  g_fParamOriginal[TR_PARAM_MAX];
bool   g_bParamHasOriginal[TR_PARAM_MAX];
float  g_fParamLastWrite[TR_PARAM_MAX];
bool   g_bParamHasLastWrite[TR_PARAM_MAX];
int    g_iParamWriteCount[TR_PARAM_MAX];
ConVar g_ParamSession[TR_PARAM_MAX];
ConVar g_ExtraConfig[TR_SESSION_EXTRA];
ConVar g_ExtraSession[TR_SESSION_EXTRA];
bool g_bSessionReady;
bool g_bRestoringSession;

// ---------------------------------------------------------------- 运行环境
char g_sMap[128];
char g_sMode[64];
char g_sLogPath[PLATFORM_MAX_PATH];
char g_sSettingsPath[PLATFORM_MAX_PATH];
char g_sOriginalsPath[PLATFORM_MAX_PATH];
char g_sPresetDir[PLATFORM_MAX_PATH];

bool g_bLeft4D = false;
bool g_bSdkHooks = false;

// 地图运行态标志。OnMapEnd 置 true，OnMapStart 置 false。
// 任何需要 CreateEntityByName / DispatchSpawn / 生成 Tank 的路径都必须先通过
// TR_IsMapRunning()，否则引擎会报 "Cannot create new entity when no map is running"。
bool g_bMapEnding = false;
bool g_bV23MapStarted = false;

// Tank Run 脚本快照（逻辑脚本 SessionState / SessionOptions）
bool  g_bVValid = false;
bool  g_bVProbed = false;
char  g_sVStatus[128];
float g_fVSpawnInterval = 0.0;
int   g_iVTankLimit = 0;
bool  g_bVDoubleTanks = false;
bool  g_bVThink = false;
bool  g_bScriptThinkDisabled;
int   g_iOriginalStockLimit;
int   g_iLastManagedStockLimit;
int   g_iVTankHealth = 0;

// 累计统计（诊断用）
int g_iStatSpawns = 0;
int g_iStatSpawnFail = 0;
int g_iStatReleases = 0;
int g_iStatSwings = 0;
int g_iStatHits = 0;
int g_iStatOverrides = 0;
int g_iStatActivationNoRelease = 0;
int g_iStatFirstRockSuccess = 0;
int g_iStatFirstRockTimeout = 0;
int g_iStatParamsWritten = 0;
int g_iStatConflicts = 0;

// ---------------------------------------------------------------- 基础工具
void TR_Chat(int client, const char[] fmt, any ...)
{
    char buf[512];
    VFormat(buf, sizeof(buf), fmt, 3);
    if (client > 0 && client <= MaxClients && IsClientInGame(client))
    {
        PrintToChat(client, "%s %s", TR_TAG, buf);
    }
    else
    {
        PrintToServer("%s %s", TR_TAG, buf);
    }
}

void TR_Reply(int client, const char[] fmt, any ...)
{
    char buf[512];
    VFormat(buf, sizeof(buf), fmt, 3);
    if (client > 0 && client <= MaxClients && IsClientInGame(client))
    {
        PrintToChat(client, "%s %s", TR_TAG, buf);
        return;
    }
    PrintToServer("%s %s", TR_TAG, buf);
}

void TR_Log(const char[] fmt, any ...)
{
    char buf[512];
    VFormat(buf, sizeof(buf), fmt, 2);
    LogToFile(g_sLogPath, "[%.2f] %s", GetGameTime(), buf);
    if (g_cvDebug != null && g_cvDebug.BoolValue)
    {
        PrintToServer("%s %s", TR_TAG, buf);
    }
}

void TR_LogEvent(const char[] fmt, any ...)
{
    if (g_cvLogEvents == null || !g_cvLogEvents.BoolValue)
    {
        return;
    }
    char buf[512];
    VFormat(buf, sizeof(buf), fmt, 2);
    LogToFile(g_sLogPath, "[%.2f] EVENT %s", GetGameTime(), buf);
}

bool TR_FeatureEnabled()
{
    return g_cvEnabled != null && g_cvEnabled.BoolValue;
}

bool TR_IsAdmin(int client)
{
    if (client <= 0 || client > MaxClients || !IsClientInGame(client))
    {
        return false;
    }
    return CheckCommandAccess(client, "sm_tank", ADMFLAG_CONFIG);
}

bool TR_CanOpen(int client)
{
    if (TR_IsAdmin(client))
    {
        return true;
    }
    // 允许通过配置开放只读菜单，但只读菜单不能执行任何修改。
    return client > 0 && client <= MaxClients && IsClientInGame(client)
        && g_cvPublicReadonly != null && g_cvPublicReadonly.BoolValue;
}

bool TR_CanEdit(int client)
{
    return TR_IsAdmin(client) && TR_FeatureEnabled();
}

// 128 Tick 等：一律使用引擎 tick 间隔换算，不写死 tick 数。
float TR_TickInterval()
{
    float interval = GetTickInterval();
    if (interval <= 0.0)
    {
        interval = 0.0078125; // 128 tick 回退值，仅用于显示
    }
    return interval;
}

int TR_SecondsToTicks(float seconds)
{
    if (seconds <= 0.0)
    {
        return 0;
    }
    return RoundToNearest(seconds / TR_TickInterval());
}

float TR_TicksToSeconds(int ticks)
{
    return float(ticks) * TR_TickInterval();
}

float TR_CurrentTickRate()
{
    float interval = TR_TickInterval();
    if (interval <= 0.0)
    {
        return 0.0;
    }
    return 1.0 / interval;
}

void TR_GetMode(char[] buffer, int maxlen)
{
    ConVar mode = FindConVar("mp_gamemode");
    if (mode == null)
    {
        strcopy(buffer, maxlen, "<不可用>");
        return;
    }
    mode.GetString(buffer, maxlen);
    if (buffer[0] == '\0')
    {
        strcopy(buffer, maxlen, "<空>");
    }
}

bool TR_IsTankRunMode()
{
    char mode[64];
    TR_GetMode(mode, sizeof(mode));
    return StrContains(mode, "tankrun", false) != -1;
}

// 地图与实体系统是否真正就绪。
// 只做“读取”（地图名、实体数量、worldspawn 是否存在），不创建任何实体，因此可安全用于
// OnPluginStart / 定时器 / 命令等任意上下文。注意：地图名已存在并不代表实体系统就绪
// （服务器冷启动、换图期间就是这种情况），所以必须同时检查 worldspawn。
bool TR_IsMapRunning()
{
    if (g_bMapEnding)
    {
        return false;
    }
    char map[PLATFORM_MAX_PATH];
    GetCurrentMap(map, sizeof(map));
    if (map[0] == '\0')
    {
        return false;
    }
    // 未加载地图时实体表为空，短路后不再调用 FindEntityByClassname。
    if (GetEntityCount() <= 0)
    {
        return false;
    }
    return FindEntityByClassname(-1, "worldspawn") != -1;
}

void TR_GetDifficulty(char[] buffer, int maxlen)
{
    ConVar diff = FindConVar("z_difficulty");
    if (diff == null)
    {
        strcopy(buffer, maxlen, "<不可用>");
        return;
    }
    diff.GetString(buffer, maxlen);
}

// ---------------------------------------------------------------- 参数注册
int TR_AddParam(TR_Section section, TR_PKind kind, const char[] name, const char[] label,
    float min, float max, float step, bool isInt, bool verified, TR_VField vfield,
    const char[] note)
{
    if (g_iParamCount >= TR_PARAM_MAX)
    {
        TR_Log("参数表已满，忽略 %s", name);
        return -1;
    }
    int idx = g_iParamCount++;
    strcopy(g_sParamName[idx], sizeof(g_sParamName[]), name);
    strcopy(g_sParamLabel[idx], sizeof(g_sParamLabel[]), label);
    strcopy(g_sParamNote[idx], sizeof(g_sParamNote[]), note);
    g_fParamMin[idx] = min;
    g_fParamMax[idx] = max;
    g_fParamStep[idx] = step;
    g_bParamInt[idx] = isInt;
    g_bParamVerified[idx] = verified;
    g_iParamSection[idx] = section;
    g_iParamKind[idx] = kind;
    g_iParamVField[idx] = vfield;
    g_ParamCVar[idx] = null;
    g_iParamQuickCount[idx] = 0;
    return idx;
}

void TR_Quick(int idx, float a, float b = -1.0, float c = -1.0, float d = -1.0)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return;
    }
    float values[TR_QUICK_MAX];
    values[0] = a;
    values[1] = b;
    values[2] = c;
    values[3] = d;
    int count = 0;
    for (int i = 0; i < TR_QUICK_MAX; i++)
    {
        if (values[i] < 0.0)
        {
            break;
        }
        g_fParamQuick[idx][count++] = values[i];
    }
    g_iParamQuickCount[idx] = count;
}

bool TR_IsBoolParam(int idx)
{
    return idx >= 0 && idx < g_iParamCount && g_bParamInt[idx]
        && g_fParamMin[idx] == 0.0 && g_fParamMax[idx] == 1.0;
}

bool TR_IsScopeSwitchParam(int idx)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return false;
    }
    return StrEqual(g_sParamName[idx], "tankrun_skip_intro")
        || StrEqual(g_sParamName[idx], "tankrun_fast_wipe")
        || StrEqual(g_sParamName[idx], "tankrun_fast_slot_reclaim");
}

// 按 UTF-8 码点首字节宽度安全截断，绝不切碎半个多字节字符导致乱码
void TR_TruncateUtf8(const char[] src, char[] dst, int dstSize, int maxBytes)
{
    if (dstSize <= 0)
    {
        return;
    }
    int limit = maxBytes;
    if (limit >= dstSize)
    {
        limit = dstSize - 1;
    }
    if (limit <= 0)
    {
        dst[0] = '\0';
        return;
    }

    int srcLen = strlen(src);
    if (srcLen <= limit)
    {
        strcopy(dst, dstSize, src);
        return;
    }

    int cap = limit - 2;
    if (cap <= 0)
    {
        for (int k = 0; k < limit; k++)
        {
            dst[k] = '.';
        }
        dst[limit] = '\0';
        return;
    }

    int pos = 0;
    while (pos < srcLen)
    {
        int b = src[pos] & 0xFF;
        int charLen = 1;
        if ((b & 0x80) == 0)
        {
            charLen = 1;
        }
        else if ((b & 0xE0) == 0xC0)
        {
            charLen = 2;
        }
        else if ((b & 0xF0) == 0xE0)
        {
            charLen = 3;
        }
        else if ((b & 0xF8) == 0xF0)
        {
            charLen = 4;
        }

        if (pos + charLen > cap || pos + charLen > srcLen)
        {
            break;
        }
        for (int j = 0; j < charLen; j++)
        {
            dst[pos + j] = src[pos + j];
        }
        pos += charLen;
    }
    dst[pos] = '.';
    dst[pos + 1] = '.';
    dst[pos + 2] = '\0';
}

// 菜单展示专用紧凑数值格式化（消除单精度浮点 0.400000006 尾数噪音，保留 TR_FormatNumber 供配置文件与脚本精确序列化）
void TR_FormatMenuNumber(float value, char[] buffer, int maxlen)
{
    float magnitude = FloatAbs(value);
    if (!(magnitude <= TR_NUMERIC_MAX))
    {
        strcopy(buffer, maxlen, "invalid");
        return;
    }
    if (magnitude == 0.0)
    {
        strcopy(buffer, maxlen, "0");
        return;
    }
    if (magnitude < 0.001 || magnitude >= 1000000.0)
    {
        int exponent = 0;
        while (magnitude < 1.0)
        {
            magnitude *= 10.0;
            exponent--;
        }
        while (magnitude >= 10.0)
        {
            magnitude /= 10.0;
            exponent++;
        }
        Format(buffer, maxlen, "%.2fe%d", value < 0.0 ? -magnitude : magnitude, exponent);
        return;
    }
    Format(buffer, maxlen, "%.3f", value);
    int end = strlen(buffer) - 1;
    while (end > 0 && buffer[end] == '0')
    {
        buffer[end--] = '\0';
    }
    if (end > 0 && buffer[end] == '.')
    {
        buffer[end] = '\0';
    }
    if (StrEqual(buffer, "-0"))
    {
        strcopy(buffer, maxlen, "0");
    }
}

void TR_FormatParamValueForMenu(int idx, float value, char[] buffer, int maxlen)
{
    if (TR_IsBoolParam(idx))
    {
        strcopy(buffer, maxlen, value != 0.0 ? "开" : "关");
        return;
    }
    if (TR_IsScopeSwitchParam(idx))
    {
        int iv = RoundToNearest(value);
        strcopy(buffer, maxlen, iv <= 0 ? "关" : (iv == 1 ? "开" : "开(全局)"));
        return;
    }
    if (g_bParamInt[idx])
    {
        Format(buffer, maxlen, "%d", RoundToNearest(value));
        return;
    }
    TR_FormatMenuNumber(value, buffer, maxlen);
}

int TR_FindParamByName(const char[] name)
{
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (StrEqual(g_sParamName[i], name, false))
        {
            return i;
        }
    }
    return -1;
}

int TR_FindParamByVField(TR_VField vfield)
{
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_VSCRIPT && g_iParamVField[i] == vfield)
        {
            return i;
        }
    }
    return -1;
}

void TR_BindConVars()
{
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_VSCRIPT)
        {
            continue;
        }
        g_ParamCVar[i] = FindConVar(g_sParamName[i]);
    }
}

// 读取当前值（不经冲突处理，供写入前比较与显示）
bool TR_ParamRead(int idx, float &value)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return false;
    }

    if (g_iParamKind[idx] == TRK_VSCRIPT)
    {
        switch (g_iParamVField[idx])
        {
            case TRV_INTERVAL:    { value = g_cvAutoInterval.FloatValue; return true; }
            case TRV_LIMIT:       { value = g_cvAutoSpawn.BoolValue ? float(g_cvAutoLimit.IntValue) : 0.0; return true; }
            case TRV_DOUBLE:      { value = g_cvAutoDouble.BoolValue ? 1.0 : 0.0; return true; }
            case TRV_TANKHEALTH:  { if (!g_bVValid) return false; value = float(g_iVTankHealth); return true; }
        }
        return false;
    }

    ConVar cv = g_ParamCVar[idx];
    if (cv == null)
    {
        return false;
    }
    if (g_bParamInt[idx])
    {
        value = float(cv.IntValue);
    }
    else
    {
        value = cv.FloatValue;
    }
    return true;
}

float TR_ParamDefault(int idx)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return 0.0;
    }
    ConVar cv = g_ParamCVar[idx];
    if (cv == null)
    {
        return 0.0;
    }
    char buf[64];
    cv.GetDefault(buf, sizeof(buf));
    return StringToFloat(buf);
}

void TR_FormatValue(int idx, char[] buffer, int maxlen)
{
    float value;
    if (!TR_ParamRead(idx, value))
    {
        strcopy(buffer, maxlen, "不可用");
        return;
    }
    TR_FormatParamValueForMenu(idx, value, buffer, maxlen);
}

void TR_ParamLabelValue(int idx, char[] buffer, int maxlen)
{
    char value[32];
    TR_FormatValue(idx, value, sizeof(value));
    if (g_iParamKind[idx] == TRK_VSCRIPT && !g_bVValid)
    {
        Format(buffer, maxlen, "%s：%s[脚本未连]", g_sParamLabel[idx], value);
        return;
    }
    if (g_ParamCVar[idx] == null && g_iParamKind[idx] != TRK_VSCRIPT)
    {
        Format(buffer, maxlen, "%s：未注册", g_sParamLabel[idx]);
        return;
    }
    Format(buffer, maxlen, "%s：%s", g_sParamLabel[idx], value);
}

// ---------------------------------------------------------------- 原始值持久化
void TR_SaveOriginals()
{
    StringMap map = new StringMap();
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (!g_bParamHasOriginal[i])
        {
            continue;
        }
        char buf[64];
        if (g_bParamInt[i])
        {
            Format(buf, sizeof(buf), "%d", RoundToNearest(g_fParamOriginal[i]));
        }
        else
        {
            Format(buf, sizeof(buf), "%.6f", g_fParamOriginal[i]);
        }
        map.SetString(g_sParamName[i], buf);
    }
    TR_WriteKeyValueFile(g_sOriginalsPath, map);
    delete map;
}

void TR_LoadOriginals()
{
    StringMap map = new StringMap();
    if (!TR_ReadKeyValueFile(g_sOriginalsPath, map))
    {
        delete map;
        return;
    }
    for (int i = 0; i < g_iParamCount; i++)
    {
        char buf[64];
        if (map.GetString(g_sParamName[i], buf, sizeof(buf)))
        {
            g_fParamOriginal[i] = StringToFloat(buf);
            g_bParamHasOriginal[i] = true;
        }
    }
    delete map;
}

// 引擎写入前记录初始值；首次接触时记录，之后不覆盖。
void TR_RecordOriginal(int idx, float current)
{
    if (g_bParamHasOriginal[idx])
    {
        return;
    }
    g_fParamOriginal[idx] = current;
    g_bParamHasOriginal[idx] = true;
    TR_SaveOriginals();
}

// Format small and large numbers without rounding subsecond settings to zero.
void TR_FormatNumber(float value, char[] buffer, int maxlen)
{
    float magnitude = FloatAbs(value);
    if (!(magnitude <= TR_NUMERIC_MAX))
    {
        strcopy(buffer, maxlen, "invalid");
        return;
    }
    if (magnitude != 0.0 && (magnitude < 0.01 || magnitude >= 10000000.0))
    {
        int exponent;
        while (magnitude < 1.0)
        {
            magnitude *= 10.0;
            exponent--;
        }
        while (magnitude >= 10.0)
        {
            magnitude /= 10.0;
            exponent++;
        }
        Format(buffer, maxlen, "%.8fe%d", value < 0.0 ? -magnitude : magnitude, exponent);
        return;
    }
    Format(buffer, maxlen, "%.9f", value);
    int end = strlen(buffer) - 1;
    while (end > 0 && buffer[end] == '0') buffer[end--] = '\0';
    if (end > 0 && buffer[end] == '.') buffer[end] = '\0';
}

bool TR_IsPositiveSpawnInterval(int idx)
{
    return StrEqual(g_sParamName[idx], "tankrun_auto_interval") || g_iParamVField[idx] == TRV_INTERVAL;
}

// ---------------------------------------------------------------- 参数写入
bool TR_ClampValue(int idx, float &value)
{
    if (!(FloatAbs(value) <= TR_NUMERIC_MAX) || (TR_IsPositiveSpawnInterval(idx) && value <= 0.0))
    {
        return false;
    }

    // The registry retains the old menu range for display. Only semantic and execution bounds apply here.
    bool fixedRange = TR_IsBoolParam(idx)
        || StrEqual(g_sParamName[idx], "tankrun_spawn_mode")
        || StrEqual(g_sParamName[idx], "tankrun_spawn_visibility")
        || StrEqual(g_sParamName[idx], "tankrun_auto_limit")
        || g_iParamVField[idx] == TRV_LIMIT
        || StrEqual(g_sParamName[idx], "tankrun_target_mode")
        || StrEqual(g_sParamName[idx], "tankrun_target_fixed")
        || StrEqual(g_sParamName[idx], "tankrun_spawn_attempts")
        || StrEqual(g_sParamName[idx], "tank_throw_max_loft_angle")
        || StrEqual(g_sParamName[idx], "tank_rock_overhead_percent")
        || StrEqual(g_sParamName[idx], "tankrun_human_seats")
        || StrEqual(g_sParamName[idx], "tankrun_afk_timeout")
        || StrEqual(g_sParamName[idx], "tankrun_skip_intro")
        || StrEqual(g_sParamName[idx], "tankrun_fast_wipe")
        || StrEqual(g_sParamName[idx], "tankrun_wipe_delay");
    float min = fixedRange ? g_fParamMin[idx] : 0.0;
    float max = fixedRange ? g_fParamMax[idx] : TR_NUMERIC_MAX;
    if (g_bParamInt[idx] && !fixedRange)
    {
        max = TR_INT_MAX;
        if (g_iParamVField[idx] == TRV_TANKHEALTH || StrEqual(g_sParamName[idx], "tankrun_firstrock_attempts")) min = 1.0;
    }
    if (value < min) value = min;
    if (value > max) value = max;
    if (g_bParamInt[idx])
    {
        value = float(RoundToNearest(value));
    }
    return true;
}

bool TR_ParamWrite(int idx, float value, bool silent = false)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return false;
    }
    if (!TR_FeatureEnabled())
    {
        if (!silent)
        {
            TR_Log("插件已关闭，拒绝写入 %s", g_sParamName[idx]);
        }
        return false;
    }
    if (!TR_ClampValue(idx, value)) return false;

    if (g_iParamKind[idx] == TRK_VSCRIPT)
    {
        if (g_iParamVField[idx] == TRV_INTERVAL || g_iParamVField[idx] == TRV_LIMIT || g_iParamVField[idx] == TRV_DOUBLE)
        {
            char common[32];
            strcopy(common, sizeof(common), g_iParamVField[idx] == TRV_INTERVAL ? "tankrun_auto_interval"
                : (g_iParamVField[idx] == TRV_DOUBLE ? "tankrun_auto_double" : "tankrun_auto_limit"));
            if (g_iParamVField[idx] == TRV_LIMIT && value == 0.0)
            {
                g_cvAutoSpawn.SetBool(false);
                return true;
            }
            return TR_ParamWrite(TR_FindParamByName(common), value, silent);
        }
        if (!TR_VScriptSetField(idx, value)) return false;
        TR_RememberParam(idx, g_fParamLastWrite[idx]);
        return true;
    }

    ConVar cv = g_ParamCVar[idx];
    if (cv == null)
    {
        TR_Log("参数 %s 在本构建未注册，无法写入", g_sParamName[idx]);
        return false;
    }

    float current = 0.0;
    bool haveCurrent = TR_ParamRead(idx, current);

    // 冲突处理：检测到外部写入时不静默覆盖记录。
    if (haveCurrent && g_bParamHasLastWrite[idx]
        && FloatAbs(current - g_fParamLastWrite[idx]) > 0.0001)
    {
        g_iStatConflicts++;
        if (g_cvConflictMode != null && g_cvConflictMode.IntValue == 1)
        {
            TR_Log("冲突：%s 当前值 %.3f 与本插件上次写入 %.3f 不一致，已按配置拒绝写入",
                g_sParamName[idx], current, g_fParamLastWrite[idx]);
            if (!silent)
            {
                TR_Chat(0, "参数 %s 检测到外部修改，已拒绝写入（冲突模式=拒绝）", g_sParamName[idx]);
            }
            return false;
        }
        TR_Log("冲突：%s 被外部修改（当前 %.3f，本插件上次写入 %.3f），保留原始值并继续写入",
            g_sParamName[idx], current, g_fParamLastWrite[idx]);
    }

    if (haveCurrent)
    {
        TR_RecordOriginal(idx, current);
    }

    if (g_bParamInt[idx])
    {
        cv.SetInt(RoundToNearest(value));
    }
    else
    {
        cv.SetFloat(value);
    }

    float after = 0.0;
    if (!TR_ParamRead(idx, after))
    {
        return false;
    }
    g_fParamLastWrite[idx] = after;
    g_bParamHasLastWrite[idx] = true;
    g_iParamWriteCount[idx]++;
    g_iStatParamsWritten++;

    bool ok = FloatAbs(after - value) <= (g_bParamInt[idx] ? 0.5 : 0.0005);
    if (!ok)
    {
        TR_Log("参数 %s 写入未完全生效：请求 %.3f，实际 %.3f（引擎可能限制范围）",
            g_sParamName[idx], value, after);
    }
    else
    {
        TR_Log("参数 %s 写入 %.3f（原值 %s）", g_sParamName[idx], after,
            g_bParamHasOriginal[idx] ? "已记录" : "未记录");
    }
    // An engine bound may accept a different value. Keep the value that actually took effect.
    if (ok || (haveCurrent && after != current)) TR_RememberParam(idx, after);
    return ok;
}

bool TR_ParamRestore(int idx, bool silent = false)
{
    if (idx < 0 || idx >= g_iParamCount)
    {
        return false;
    }
    if (g_iParamKind[idx] == TRK_VSCRIPT)
    {
        // 脚本字段没有“注册默认值”，只做再次读取提示。
        if (!silent)
        {
            TR_Chat(0, "脚本字段 %s 无引擎注册默认值，不能恢复默认", g_sParamName[idx]);
        }
        return false;
    }
    ConVar cv = g_ParamCVar[idx];
    if (cv == null)
    {
        return false;
    }
    float target;
    if (g_bParamHasOriginal[idx])
    {
        target = g_fParamOriginal[idx];
    }
    else
    {
        target = TR_ParamDefault(idx);
    }
    bool ok = TR_ParamWrite(idx, target, silent);
    return ok;
}

void TR_RestoreAll(bool silent = false)
{
    int restored = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_VSCRIPT || !g_bParamHasOriginal[i])
        {
            continue;
        }
        if (TR_ParamRestore(i, true))
        {
            restored++;
        }
    }
    TR_Log("恢复全部参数：%d 项", restored);
    if (!silent)
    {
        TR_Chat(0, "已恢复 %d 项引擎参数到本插件记录的初始值", restored);
    }
}

// ---------------------------------------------------------------- 简易键值文件
bool TR_ReadKeyValueFile(const char[] path, StringMap out)
{
    if (!FileExists(path))
    {
        return false;
    }
    File file = OpenFile(path, "r");
    if (file == null)
    {
        return false;
    }
    char line[256];
    while (!file.EndOfFile() && file.ReadLine(line, sizeof(line)))
    {
        TrimString(line);
        if (line[0] == '\0' || (line[0] == '#' && StrContains(line, "#name=") != 0) || line[0] == ';')
        {
            continue;
        }
        char key[96];
        int split = SplitString(line, "=", key, sizeof(key));
        if (split <= 0)
        {
            continue;
        }
        char value[128];
        strcopy(value, sizeof(value), line[split]);
        TrimString(key);
        TrimString(value);
        if (key[0] != '\0')
        {
            out.SetString(key, value);
        }
    }
    delete file;
    return true;
}

bool TR_WriteKeyValueFile(const char[] path, StringMap map)
{
    File file = OpenFile(path, "w");
    if (file == null)
    {
        TR_Log("无法写入 %s", path);
        return false;
    }
    file.WriteLine("# Tank Run 综合控制中心 - 自动生成，请勿手工编辑");
    StringMapSnapshot snap = map.Snapshot();
    char key[96];
    char value[192];
    for (int i = 0; i < snap.Length; i++)
    {
        snap.GetKey(i, key, sizeof(key));
        if (map.GetString(key, value, sizeof(value)))
        {
            file.WriteLine("%s=%s", key, value);
        }
    }
    delete snap;
    delete file;
    return true;
}

// Hidden ConVars live in the SourceMod process and survive a plugin unload/reload.
// The default empty value means there is no override for this server session.
ConVar TR_SessionSlot(const char[] name)
{
    char key[96];
    Format(key, sizeof(key), "_tr_session_%s", name);
    return CreateConVar(key, "", "Tank Run session value", FCVAR_HIDDEN | FCVAR_DONTRECORD);
}

void TR_InitSession()
{
    g_ExtraConfig[0] = g_cvEnabled;
    g_ExtraConfig[1] = g_cvPublicReadonly;
    g_ExtraConfig[2] = g_cvDebug;
    g_ExtraConfig[3] = g_cvLogEvents;
    g_ExtraConfig[4] = g_cvConflictMode;
    char name[64];
    for (int i = 0; i < TR_SESSION_EXTRA; i++)
    {
        g_ExtraConfig[i].GetName(name, sizeof(name));
        g_ExtraSession[i] = TR_SessionSlot(name);
        g_ExtraConfig[i].AddChangeHook(TR_OnPluginConfigChanged);
    }
    for (int i = 0; i < g_iParamCount; i++)
    {
        g_ParamSession[i] = TR_SessionSlot(g_sParamName[i]);
        if (g_iParamKind[i] == TRK_PLUGIN && g_ParamCVar[i] != null)
        {
            g_ParamCVar[i].AddChangeHook(TR_OnPluginConfigChanged);
        }
    }
}

void TR_RememberParam(int idx, float value)
{
    if (g_bRestoringSession) return;
    // Keep the exact float bits, including intervals too small for fixed decimal formatting.
    char bits[24];
    IntToString(view_as<int>(value), bits, sizeof(bits));
    g_ParamSession[idx].SetString(bits);
}

bool TR_ReadSessionParam(int idx, float &value)
{
    char bits[24];
    g_ParamSession[idx].GetString(bits, sizeof(bits));
    if (bits[0] == '\0') return false;
    value = view_as<float>(StringToInt(bits));
    return TR_ClampValue(idx, value);
}

void TR_ApplySessionConVars()
{
    g_bRestoringSession = true;
    char saved[24];
    for (int i = 0; i < TR_SESSION_EXTRA; i++)
    {
        g_ExtraSession[i].GetString(saved, sizeof(saved));
        if (saved[0] != '\0') g_ExtraConfig[i].SetString(saved);
    }
    for (int i = 0; i < g_iParamCount; i++)
    {
        ConVar cv = g_ParamCVar[i];
        float value;
        if (cv == null || !TR_ReadSessionParam(i, value)) continue;
        if (g_iParamKind[i] == TRK_ENGINE && !TR_FeatureEnabled()) continue;
        if (g_bParamInt[i]) cv.SetInt(RoundToNearest(value));
        else cv.SetFloat(value);
        TR_ParamRead(i, g_fParamLastWrite[i]);
        g_bParamHasLastWrite[i] = true;
    }
    g_bRestoringSession = false;
}

void TR_ApplySessionScript()
{
    if (!g_bVValid || !TR_FeatureEnabled()) return;
    for (int i = 0; i < g_iParamCount; i++)
    {
        float value, current;
        if (g_iParamKind[i] == TRK_VSCRIPT && g_iParamVField[i] == TRV_TANKHEALTH
            && TR_ReadSessionParam(i, value)
            && TR_ParamRead(i, current) && current != value)
        {
            TR_VScriptSetField(i, value);
        }
    }
}

// ---------------------------------------------------------------- 手动配置文件（与进程内自动保留分开）
void TR_SaveSettings()
{
    StringMap map = new StringMap();
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] != TRK_PLUGIN || g_ParamCVar[i] == null)
        {
            continue;
        }
        char buf[64];
        if (g_bParamInt[i])
        {
            Format(buf, sizeof(buf), "%d", g_ParamCVar[i].IntValue);
        }
        else
        {
            TR_FormatNumber(g_ParamCVar[i].FloatValue, buf, sizeof(buf));
        }
        map.SetString(g_sParamName[i], buf);
    }
    TR_WriteKeyValueFile(g_sSettingsPath, map);
    delete map;
}

void TR_LoadSettings()
{
    StringMap map = new StringMap();
    if (!TR_ReadKeyValueFile(g_sSettingsPath, map))
    {
        delete map;
        return;
    }
    int applied = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] != TRK_PLUGIN || g_ParamCVar[i] == null)
        {
            continue;
        }
        char buf[64];
        if (!map.GetString(g_sParamName[i], buf, sizeof(buf)))
        {
            continue;
        }
        float value = StringToFloat(buf);
        if (!TR_ClampValue(i, value)) continue;
        if (g_bParamInt[i])
        {
            g_ParamCVar[i].SetInt(RoundToNearest(value));
        }
        else
        {
            g_ParamCVar[i].SetFloat(value);
        }
        TR_ParamRead(i, value);
        TR_RememberParam(i, value);
        applied++;
    }
    delete map;
    TR_Log("已加载插件设置 %d 项", applied);
}

// ---------------------------------------------------------------- 预设（8 个槽位）
void TR_GetPresetPath(int slot, char[] path, int maxlen)
{
    BuildPath(Path_SM, path, maxlen, "%s/tankrun_control_preset%d.cfg", g_sPresetDir, slot + 1);
}

bool TR_GetPresetName(int slot, char[] name, int maxlen)
{
    char path[PLATFORM_MAX_PATH];
    TR_GetPresetPath(slot, path, sizeof(path));
    StringMap map = new StringMap();
    bool ok = TR_ReadKeyValueFile(path, map) && map.GetString("#name", name, maxlen);
    if (!ok)
    {
        strcopy(name, maxlen, "");
    }
    delete map;
    return ok && name[0] != '\0';
}

void TR_FormatPresetSlot(int slot, char[] buffer, int maxlen)
{
    char name[64];
    if (TR_GetPresetName(slot, name, sizeof(name)))
    {
        char safeName[32];
        TR_TruncateUtf8(name, safeName, sizeof(safeName), 20);
        Format(buffer, maxlen, "预设 %d：%s", slot + 1, safeName);
    }
    else
    {
        Format(buffer, maxlen, "预设 %d：（空）", slot + 1);
    }
}

bool TR_SavePreset(int slot, const char[] name)
{
    char path[PLATFORM_MAX_PATH];
    TR_GetPresetPath(slot, path, sizeof(path));
    StringMap map = new StringMap();
    map.SetString("#name", name);
    int stored = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_VSCRIPT)
        {
            continue;
        }
        float value;
        if (!TR_ParamRead(i, value))
        {
            continue;
        }
        char buf[64];
        if (g_bParamInt[i])
        {
            Format(buf, sizeof(buf), "%d", RoundToNearest(value));
        }
        else
        {
            TR_FormatNumber(value, buf, sizeof(buf));
        }
        map.SetString(g_sParamName[i], buf);
        stored++;
    }
    bool ok = TR_WriteKeyValueFile(path, map);
    delete map;
    TR_Log("保存预设 %d（%s）：%d 项，结果 %s", slot + 1, name, stored, ok ? "成功" : "失败");
    return ok;
}

int TR_ApplyPreset(int slot, int client)
{
    char path[PLATFORM_MAX_PATH];
    TR_GetPresetPath(slot, path, sizeof(path));
    StringMap map = new StringMap();
    if (!TR_ReadKeyValueFile(path, map))
    {
        delete map;
        return -1;
    }
    int applied = 0;
    int skipped = 0;
    for (int i = 0; i < g_iParamCount; i++)
    {
        if (g_iParamKind[i] == TRK_VSCRIPT)
        {
            continue;
        }
        char buf[64];
        if (!map.GetString(g_sParamName[i], buf, sizeof(buf)))
        {
            continue;
        }
        float value = StringToFloat(buf);
        float validated = value;
        if (!TR_ClampValue(i, validated) || validated != value)
        {
            TR_Log("预设 %d：跳过越界参数 %s=%s", slot + 1, g_sParamName[i], buf);
            skipped++;
            continue;
        }
        bool ok = TR_ParamWrite(i, value, true);
        if (ok)
        {
            applied++;
        }
        else
        {
            skipped++;
        }
    }
    delete map;
    TR_Log("应用预设 %d：成功 %d 项，跳过 %d 项", slot + 1, applied, skipped);
    if (client > 0)
    {
        TR_Chat(client, "应用预设 %d：成功 %d 项，跳过 %d 项", slot + 1, applied, skipped);
    }
    return applied;
}

bool TR_DeletePreset(int slot)
{
    char path[PLATFORM_MAX_PATH];
    TR_GetPresetPath(slot, path, sizeof(path));
    if (!FileExists(path))
    {
        return false;
    }
    bool ok = DeleteFile(path);
    TR_Log("删除预设 %d：%s", slot + 1, ok ? "成功" : "失败");
    return ok;
}

// ---------------------------------------------------------------- VScript 桥
void TR_BuildVProbe(char[] out, int maxlen)
{
    // Preserve fractional seconds instead of truncating to hundredths of a second.
    Format(out, maxlen,
        "local s = ::SessionState; local o = ::SessionOptions; if ((\"SpawnInterval\" in s) && (\"cm_TankLimit\" in o)) { Convars.SetValue(\"%s\", format(\"V|%%.9g|%%d|%%d|%%d|%%d\", s.SpawnInterval.tofloat(), o.cm_TankLimit.tointeger(), ((\"DoubleTanks\" in s) ? (s.DoubleTanks ? 1 : 0) : 0), ((\"SpawnTankThink\" in s) ? (s.SpawnTankThink ? 1 : 0) : -1), ((\"TankHealth\" in s) ? s.TankHealth.tointeger() : 0))); } else { Convars.SetValue(\"%s\", \"NOSCRIPT\"); }",
        TR_BRIDGE, TR_BRIDGE);
}

bool TR_ParseVSnapshot(const char[] result)
{
    if (StrEqual(result, "NOSCRIPT", false))
    {
        g_bVValid = false;
        g_bVProbed = true;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "模式脚本未提供 SessionState/SessionOptions");
        return false;
    }
    if (StrContains(result, "ERR", false) == 0 || result[0] == '\0')
    {
        g_bVValid = false;
        g_bVProbed = true;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "脚本执行失败（详见日志）");
        TR_Log("VScript 探测失败：%s", result);
        return false;
    }
    char parts[6][32];
    int count = ExplodeString(result, "|", parts, sizeof(parts), sizeof(parts[]));
    if (count < 6 || !StrEqual(parts[0], "V", false))
    {
        g_bVValid = false;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "脚本返回值格式不匹配");
        return false;
    }
    g_fVSpawnInterval = StringToFloat(parts[1]);
    g_iVTankLimit = StringToInt(parts[2]);
    g_bVDoubleTanks = StringToInt(parts[3]) != 0;
    g_bVThink = StringToInt(parts[4]) != 0;
    g_iVTankHealth = StringToInt(parts[5]);
    g_bVValid = true;
    g_bVProbed = true;
    strcopy(g_sVStatus, sizeof(g_sVStatus), "已连接 Tank Run 模式脚本");
    return true;
}

// 运行一段 VScript（由调用方给出语句），返回桥变量内容。
// 防御：没有运行中的地图时直接拒绝，绝不调用 CreateEntityByName。
bool TR_RunVScript(const char[] body, char[] out, int outlen)
{
    out[0] = '\0';
    if (!TR_IsMapRunning())
    {
        TR_Log("VScript：当前没有运行中的地图，已拒绝创建 logic_script");
        return false;
    }
    int entity = CreateEntityByName("logic_script");
    if (entity <= 0)
    {
        TR_Log("VScript：无法创建 logic_script 实体");
        return false;
    }
    if (!DispatchSpawn(entity))
    {
        RemoveEntity(entity);
        TR_Log("VScript：logic_script DispatchSpawn 失败");
        return false;
    }
    char code[2048];
    Format(code, sizeof(code),
        "try { %s } catch(e) { Convars.SetValue(\"%s\", \"ERR\"); }", body, TR_BRIDGE);
    g_cvBridge.SetString("");
    SetVariantString(code);
    AcceptEntityInput(entity, "RunScriptCode");
    RemoveEntity(entity);
    g_cvBridge.GetString(out, outlen);
    return out[0] != '\0';
}

bool TR_VScriptProbe(bool force = false)
{
    if (!TR_IsMapRunning())
    {
        g_bVValid = false;
        g_bVProbed = false;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "地图/实体系统未就绪，脚本探测已推迟");
        return false;
    }
    if (!TR_IsTankRunMode())
    {
        g_bVValid = false;
        g_bVProbed = true;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "当前模式不是 tankrun");
        return false;
    }
    if (g_bVProbed && !force && !g_bVValid)
    {
        // 允许偶尔重试，但避免每次菜单刷新都新建实体。
        return false;
    }
    char probe[1024];
    TR_BuildVProbe(probe, sizeof(probe));
    char result[256];
    if (!TR_RunVScript(probe, result, sizeof(result)))
    {
        g_bVValid = false;
        g_bVProbed = true;
        strcopy(g_sVStatus, sizeof(g_sVStatus), "脚本桥无返回值（logic_script 不可用？）");
        return false;
    }
    return TR_ParseVSnapshot(result);
}

bool TR_VScriptSetField(int idx, float value)
{
    if (!g_bVValid && !TR_VScriptProbe(true))
    {
        TR_Log("脚本字段 %s 写入失败：脚本接口不可用", g_sParamName[idx]);
        return false;
    }
    char setStmt[256];
    switch (g_iParamVField[idx])
    {
        case TRV_INTERVAL:
        {
            char number[48];
            TR_FormatNumber(value, number, sizeof(number));
            Format(setStmt, sizeof(setStmt), "::SessionState.SpawnInterval = %s;", number);
        }
        case TRV_LIMIT:
        {
            Format(setStmt, sizeof(setStmt), "::SessionOptions.cm_TankLimit = %d;", RoundToNearest(value));
        }
        case TRV_DOUBLE:
        {
            Format(setStmt, sizeof(setStmt), "::SessionState.DoubleTanks = %s;", value != 0.0 ? "true" : "false");
        }
        case TRV_TANKHEALTH:
        {
            Format(setStmt, sizeof(setStmt), "::SessionState.TankHealth = %d;", RoundToNearest(value));
        }
        default:
        {
            return false;
        }
    }

    char probe[1024];
    TR_BuildVProbe(probe, sizeof(probe));
    char code[1400];
    Format(code, sizeof(code), "%s %s", setStmt, probe);
    char result[256];
    if (!TR_RunVScript(code, result, sizeof(result)))
    {
        TR_Log("脚本字段 %s 写入无返回：%s", g_sParamName[idx], result);
        return false;
    }
    if (!TR_ParseVSnapshot(result))
    {
        return false;
    }

    float actual;
    if (!TR_ParamRead(idx, actual))
    {
        return false;
    }
    bool ok = g_bParamInt[idx] ? actual == value : actual > 0.0 && FloatAbs(actual - value) <= value * 0.000001;
    g_fParamLastWrite[idx] = actual;
    g_bParamHasLastWrite[idx] = true;
    if (ok)
    {
        g_iStatParamsWritten++;
        TR_Log("脚本字段 %s 写入 %.3f 成功", g_sParamName[idx], actual);
    }
    else
    {
        TR_Log("脚本字段 %s 写入未生效：请求 %.3f，实际 %.3f（模式脚本可能覆盖）",
            g_sParamName[idx], value, actual);
    }
    return ok;
}

bool TR_VScriptReadFrontPhase()
{
    char code[840], result[32];
    Format(code, sizeof(code),
        "local s = ::SessionState; local o = ::SessionOptions; if (s.TanksDisabled || o.cm_TankLimit <= 0) { Convars.SetValue(\"%s\", \"PAUSE\"); } else { local old = o.cm_TankLimit; local wasOn = s.SpawnTankThink; o.cm_TankLimit = %d; s.SpawnTankThink = false; Convars.SetValue(\"%s\", format(\"OPEN|%%d|%%d\", old.tointeger(), wasOn ? 1 : 0)); }",
        TR_BRIDGE, g_cvAutoLimit.IntValue, TR_BRIDGE);
    if (!TR_RunVScript(code, result, sizeof(result))) return false;
    if (StrEqual(result, "PAUSE"))
    {
        g_iVTankLimit = 0;
        return false;
    }
    char parts[3][16];
    if (ExplodeString(result, "|", parts, sizeof(parts), sizeof(parts[])) != 3 || !StrEqual(parts[0], "OPEN")) return false;
    int before = StringToInt(parts[1]);
    if (before != g_iLastManagedStockLimit) g_iOriginalStockLimit = before;
    g_iLastManagedStockLimit = g_cvAutoLimit.IntValue;
    g_iVTankLimit = g_cvAutoLimit.IntValue;
    g_bVThink = false;
    if (StringToInt(parts[2]) != 0) g_bScriptThinkDisabled = true;
    return true;
}

void TR_VScriptReleaseFrontPhase(bool restoreThink)
{
    char code[768], result[16];
    Format(code, sizeof(code),
        "local s = ::SessionState; local o = ::SessionOptions; if (%d > 0 && o.cm_TankLimit == %d) { o.cm_TankLimit = %d; } if (%s && !s.TanksDisabled && o.cm_TankLimit > 0) { s.SpawnTankThink = true; } Convars.SetValue(\"%s\", \"RESTORED\");",
        g_iOriginalStockLimit, g_iLastManagedStockLimit, g_iOriginalStockLimit, restoreThink ? "true" : "false", TR_BRIDGE);
    TR_RunVScript(code, result, sizeof(result));
}

// ---------------------------------------------------------------- 初始化
void TR_CreateConVars()
{
    g_cvEnabled         = CreateConVar("tankrun_enabled", "1", "Tank Run 综合控制中心：功能总开关", FCVAR_NOTIFY);
    g_cvPublicReadonly  = CreateConVar("tankrun_public_readonly", "0", "允许普通玩家打开只读菜单（不能修改）", FCVAR_NOTIFY);
    g_cvDebug           = CreateConVar("tankrun_debug", "0", "控制台调试输出", FCVAR_NOTIFY);
    g_cvLogEvents       = CreateConVar("tankrun_log_events", "1", "记录 Tank/投石/拳击事件到日志", FCVAR_NOTIFY);
    g_cvAiOnly          = CreateConVar("tankrun_ai_only", "1", "只对 AI Tank 应用策略（玩家控制的 Tank 不介入）", FCVAR_NOTIFY);
    g_cvConflictMode    = CreateConVar("tankrun_conflict_mode", "0", "参数冲突处理：0=警告后写入 1=拒绝写入", FCVAR_NOTIFY);
    g_cvDefaultExpert   = CreateConVar("tankrun_default_expert", "1", "Tank Run 进图时默认专家难度", FCVAR_NOTIFY, true, 0.0, true, 1.0);

    g_cvAutoSpawn       = CreateConVar("tankrun_auto_spawn", "1", "Tank Run 统一自动生成开关", FCVAR_NOTIFY);
    g_cvAutoInterval    = CreateConVar("tankrun_auto_interval", "2.0", "插件自动生成间隔（秒）", FCVAR_NOTIFY);
    g_cvAutoLimit       = CreateConVar("tankrun_auto_limit", "30", "Tank Run 脚本与插件共用的在场 Tank 上限", FCVAR_NOTIFY, true, 1.0, true, 31.0);
    g_cvRotateOldest    = CreateConVar("tankrun_rotate_oldest", "1", "自动生成满员时处死最早出生的 AI Tank 再补位", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvFastSlotReclaim = CreateConVar("tankrun_fast_slot_reclaim", "1", "死亡 AI Tank 快速回收槽位：0=原版6秒 1=仅Tank Run次帧回收 2=全模式次帧回收", FCVAR_NOTIFY, true, 0.0, true, 2.0);
    g_cvAutoDouble      = CreateConVar("tankrun_auto_double", "0", "插件自动生成时每次尝试双 Tank", FCVAR_NOTIFY);
    g_cvSpawnMode       = CreateConVar("tankrun_spawn_mode", "0", "生成方式：0=原生随机区域 1=距离带 2=准星位置 3=Tank Run 脚本 4=幸存者附近原生选位", FCVAR_NOTIFY);
    g_cvSpawnVisibility = CreateConVar("tankrun_spawn_visibility", "0", "Tank Run 刷点规则：0=跟随游戏难度 1=普通遮挡 2=高难度前线", FCVAR_NOTIFY, true, 0.0, true, 2.0);
    g_cvSpawnMin        = CreateConVar("tankrun_spawn_min_dist", "220.0", "生成最小距离（单位）", FCVAR_NOTIFY);
    g_cvSpawnMax        = CreateConVar("tankrun_spawn_max_dist", "3000.0", "生成最大距离（单位）", FCVAR_NOTIFY);
    g_cvSpawnAttempts   = CreateConVar("tankrun_spawn_attempts", "6", "生成位置尝试次数", FCVAR_NOTIFY);
    g_cvSpawnFallback   = CreateConVar("tankrun_spawn_fallback", "1", "距离/准星失败时回退原生选位", FCVAR_NOTIFY);

    g_cvTargetMode      = CreateConVar("tankrun_target_mode", "0", "目标策略：0=原生 1=最近 2=最远 3=最低血 4=固定玩家", FCVAR_NOTIFY);
    g_cvTargetFixed     = CreateConVar("tankrun_target_fixed", "0", "固定目标玩家序号（1..MaxClients）", FCVAR_NOTIFY);
    g_cvTargetScan      = CreateConVar("tankrun_target_scan", "0.4", "感知扫描间隔（秒）", FCVAR_NOTIFY);
    g_cvTargetSkipIncap = CreateConVar("tankrun_target_skip_incap", "1", "目标策略优先跳过倒地/挂边/被特感控制幸存者（全员倒地时自动回退）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvTargetHysteresis = CreateConVar("tankrun_target_hysteresis", "200.0", "最近/最远目标策略的距离滞回阈值（单位，0=关闭）", FCVAR_NOTIFY, true, 0.0, true, 2000.0);

    g_cvRockEnabled     = CreateConVar("tankrun_rock_enabled", "1", "允许原生投石（关闭=拦截投石激活）", FCVAR_NOTIFY);
    g_cvRockMinDelay    = CreateConVar("tankrun_rock_min_delay", "0.0", "插件侧投石最小间隔（秒，0=不限制）", FCVAR_NOTIFY);
    g_cvRockForceScale  = CreateConVar("tankrun_rock_force_scale", "1.0", "投石释放速度倍率（1=原版）", FCVAR_NOTIFY);
    g_cvRockTypes       = CreateConVar("tankrun_rock_types", "15", "AI Tank 投石动作掩码：1=下勾 2=单手过肩 4=腰侧 8=双手过顶", FCVAR_NOTIFY, true, 0.0, true, float(TR_ROCK_ALL));
    g_cvRockNoTurn      = CreateConVar("tankrun_rock_no_turn", "0", "不改变视角：所有启用的投石动作统一锁定抬手前视角", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvRockRecovery    = CreateConVar("tankrun_rock_recovery", "0.75", "离手或中断后保持投石阶段的秒数", FCVAR_NOTIFY, true, 0.0, true, 3.0);
    g_cvRockKeepLoft    = CreateConVar("tankrun_rock_keep_loft", "1", "锁投石视角时保留引擎计算的抛射抬角 Pitch（仅锁水平 Yaw）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvRockAfterDelay  = CreateConVar("tankrun_rock_after_delay", "0.35", "锁定抬手后视角模式等待转向完成的采样延迟（秒）", FCVAR_NOTIFY, true, 0.0, true, 1.5);
    g_cvRockCancelClearStamina = CreateConVar("tankrun_rock_cancel_clear_stamina", "0", "投石前摇被硬直中断时尝试清零 Tank 体力减速惩罚（实验项）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    for (int i = 0; i < sizeof(TR_RockViewParams); i++)
        g_cvRockView[i] = CreateConVar(TR_RockViewParams[i], "0", "视角：0=原版 1=抬手前 2=抬手后", FCVAR_NOTIFY, true, 0.0, true, 2.0);

    g_cvFirstRock       = CreateConVar("tankrun_firstrock_enabled", "1", "出生即严锁拳击直至确认首次原版投石（方案1b）", FCVAR_NOTIFY);
    g_cvFirstRockTimeout = CreateConVar("tankrun_firstrock_timeout", "0.0", "首石窗口超时（秒，0=禁用超时，默认禁用）", FCVAR_NOTIFY, true, 0.0, true, 30.0);
    g_cvFirstRockAttempts = CreateConVar("tankrun_firstrock_attempts", "2", "首石能力激活尝试上限（仅超时>0时启用）", FCVAR_NOTIFY);
    g_cvFirstRockAllowProps = CreateConVar("tankrun_firstrock_allow_props", "0", "首石前允许拍打汽车/门等障碍物：0=全部严锁 1=远离幸存者时允许破障", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvFirstRockQuickThrow = CreateConVar("tankrun_firstrock_quick_throw", "1", "首石未完成且近距离无法出拳时，落地后立刻触发原版右键扔饼", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvFirstRockQuickRange = CreateConVar("tankrun_firstrock_quick_range", "280.0", "近距离极速扔饼触发距离（单位，0=仅贴脸试图出拳时触发）", FCVAR_NOTIFY, true, 0.0, true, 1000.0);

    g_cvClawScale       = CreateConVar("tankrun_claw_damage_scale", "1.0", "Tank 拳击伤害倍率", FCVAR_NOTIFY);
    g_cvClawBlock       = CreateConVar("tankrun_claw_block_hit", "0", "阻挡 Tank 拳击命中判定（仅影响击退，风险项）", FCVAR_NOTIFY);
    for (int i = 0; i < sizeof(TR_ClawTypeParams); i++)
    {
        g_cvClawTypes[i] = CreateConVar(TR_ClawTypeParams[i], "7", "AI Tank 拳种掩码：1=上勾 2=右勾 4=左勾", FCVAR_NOTIFY, true, 0.0, true, float(TR_CLAW_ALL));
        g_cvClawRange[i] = CreateConVar(TR_ClawRangeParams[i], "0", "拳击允许的最大碰撞边界距离（0=原版）", FCVAR_NOTIFY, true, 0.0, true, 500.0);
    }
    g_cvTankDmgScale    = CreateConVar("tankrun_tank_damage_scale", "1.0", "Tank 受到伤害倍率", FCVAR_NOTIFY);
    g_cvFireScale       = CreateConVar("tankrun_fire_damage_scale", "1.0", "Tank 火焰伤害倍率", FCVAR_NOTIFY);

    g_cvTankHealth      = CreateConVar("tankrun_tank_health", "0", "生成时设置 Tank 当前血量（0=不干预）", FCVAR_NOTIFY);
    g_cvTankMaxHealth   = CreateConVar("tankrun_tank_maxhealth", "0", "生成时设置 Tank 最大生命（0=不干预）", FCVAR_NOTIFY);
    g_cvModeHealth      = CreateConVar("tankrun_mode_health_sync", "1", "把 Tank 血量同步到 Tank Run 脚本 TankHealth", FCVAR_NOTIFY);
    g_cvSpeedScale      = CreateConVar("tankrun_speed_scale", "1.0", "Tank 移动速度倍率（1=不干预）", FCVAR_NOTIFY);

    g_cvSkipIntro       = CreateConVar("tankrun_skip_intro", "1", "跳过战役关卡开场过场动画：0=关闭 1=仅 Tank Run 合作 2=所有合作", FCVAR_NOTIFY, true, 0.0, true, 2.0);
    g_cvFastWipe        = CreateConVar("tankrun_fast_wipe", "1", "缩短合作团灭结束演出与重开等待：0=关闭 1=仅 Tank Run 合作 2=所有合作", FCVAR_NOTIFY, true, 0.0, true, 2.0);
    g_cvWipeDelay       = CreateConVar("tankrun_wipe_delay", "1.5", "合作团灭后缩短到的结束演出与重开等待时长（秒，原版 7.0）", FCVAR_NOTIFY, true, 0.5, true, 7.0);

    g_cvRockTargetGlow  = CreateConVar("tankrun_rock_target_glow", "0", "投石目标描边：真实 Tank 本体可透视实时动作描边，起手鲜红、转锁闪烁琥珀金（仅 Tank Run 合作，默认 0）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvNoFriendlyFire  = CreateConVar("tankrun_no_friendly_fire", "1", "取消生还者友伤（仅 Tank Run 合作，保留自伤/感染者/真实环境伤害）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvNoWaterSlowdown = CreateConVar("tankrun_no_water_slowdown", "1", "取消生还者水中减速（仅 Tank Run 合作，使用原版 WaterSlowsMovement 机制）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvDeathsDoor      = CreateConVar("tankrun_deaths_door", "0", "死门模式（站立倒地即死，<40血黑白心跳门控，不切模式/不重启/不追杀已倒地玩家）", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvBaitRockSlay    = CreateConVar("tankrun_bait_rock_slay", "0", "骗饼处死：近距离手的原石确认越界背离或碎裂且未命中生还者时处死", FCVAR_NOTIFY, true, 0.0, true, 1.0);
    g_cvBaitPunchSlay   = CreateConVar("tankrun_bait_punch_slay", "0", "骗拳处死（原版 AI Tank 与补位 Tank，打中生还者免死，近距朝玩家挥空才处死）", FCVAR_NOTIFY, true, 0.0, true, 1.0);

    g_cvBridge          = CreateConVar(TR_BRIDGE, "", "内部 VScript 读回通道；请勿手工修改", FCVAR_DONTRECORD);
}

void TR_RegisterParams()
{
    // ---------------- M02 生成与数量 ----------------
    int p;
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_auto_spawn", "自动生成 AI Tank",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "Tank Run 自动生成总开关；原版脚本仍提供地图阶段门");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_auto_interval", "自动生成间隔(秒)",
        0.5, 600.0, 0.5, false, true, TRV_NONE, "使用引擎 tick 间隔换算，不按固定 tick 计");
    TR_Quick(p, 2.0, 5.0, 20.0, 60.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_auto_limit", "在场 Tank 上限(只)",
        1.0, 31.0, 1.0, true, true, TRV_NONE, "默认只刷原生 Tank，实际数量随客户端槽位调整");
    TR_Quick(p, 2.0, 8.0, 20.0, 30.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_rotate_oldest", "满员轮换最早 Tank",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "自动生成到期且满员时处死最早出生的 AI Tank，给新 Tank 腾位置");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_fast_slot_reclaim", "死亡 Tank 快速回收槽位",
        0.0, 2.0, 1.0, true, true, TRV_NONE, "0=原版6秒 1=仅Tank Run次帧回收（单人/本地主机省槽减负） 2=全模式次帧回收");
    TR_Quick(p, 0.0, 1.0, 2.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_auto_double", "每次生成双 Tank",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "插件策略：一次调度生成两只");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_SPAWN, TRK_PLUGIN, "tankrun_spawn_mode", "生成方式",
        0.0, float(_:TRSP_COUNT) - 1.0, 1.0, true, true, TRV_NONE,
        "0=原生随机区域 1=距离带 2=准星位置 3=Tank Run 脚本 4=幸存者附近原生选位");
    TR_Quick(p, 0.0, 1.0, 2.0, 3.0);

    // ---------------- M09 生命/伤害/速度 ----------------
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_tank_health", "初始血量(0=不干预)",
        0.0, 20000.0, 100.0, true, true, TRV_NONE, "本插件在 Tank 生成后写入实体血量");
    TR_Quick(p, 0.0, 2000.0, 4000.0, 8000.0);
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_tank_maxhealth", "最大生命(0=不干预)",
        0.0, 20000.0, 100.0, true, true, TRV_NONE, "写入实体 m_iMaxHealth；引擎/模式可能在生成时重算");
    TR_Quick(p, 0.0, 3000.0, 6000.0, 12000.0);
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_mode_health_sync", "同步血量至模式脚本",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "写入 SessionState.TankHealth，由模式脚本在生成时应用");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_tank_damage_scale", "Tank 受伤倍率",
        0.1, 10.0, 0.1, false, true, TRV_NONE, "SDKHooks OnTakeDamage 插件策略，只对 AI Tank 生效");
    TR_Quick(p, 0.5, 1.0, 2.0, 5.0);
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_fire_damage_scale", "Tank 火焰受伤倍率",
        0.0, 10.0, 0.1, false, true, TRV_NONE, "仅对带燃烧属性的伤害生效");
    TR_Quick(p, 0.0, 0.5, 1.0, 2.0);
    p = TR_AddParam(SEC_HEALTH, TRK_PLUGIN, "tankrun_speed_scale", "移动速度倍率",
        0.5, 2.0, 0.05, false, true, TRV_NONE, "写实体 m_flMaxSpeed；引擎状态可能覆盖，插件会再次校正");
    TR_Quick(p, 0.75, 1.0, 1.25, 1.5);

    // ---------------- M07 拳击 ----------------
    char attackLabel[96];
    for (int i = 0; i < sizeof(TR_ClawTypeParams); i++)
    {
        Format(attackLabel, sizeof(attackLabel), "%s拳种", TR_ClawPhaseNames[i]);
        TR_AddParam(SEC_CLAW, TRK_PLUGIN, TR_ClawTypeParams[i], attackLabel,
            0.0, float(TR_CLAW_ALL), 1.0, true, false, TRV_NONE, "1=上勾拳 2=右勾拳 4=左勾拳，累加多选，0=禁拳");
        Format(attackLabel, sizeof(attackLabel), "%s拳距上限", TR_ClawPhaseNames[i]);
        p = TR_AddParam(SEC_CLAW, TRK_PLUGIN, TR_ClawRangeParams[i], attackLabel,
            0.0, 500.0, 2.0, false, false, TRV_NONE, "按三维碰撞边界距离限制起拳、伤害和击退；0=原版");
        TR_Quick(p, 0.0, 30.0, 50.0, 80.0);
    }
    p = TR_AddParam(SEC_CLAW, TRK_PLUGIN, "tankrun_claw_damage_scale", "拳击伤害倍率",
        0.05, 10.0, 0.05, false, true, TRV_NONE, "插件策略：拦截 Tank 攻击者的伤害并缩放");
    TR_Quick(p, 0.5, 1.0, 2.0, 5.0);
    p = TR_AddParam(SEC_CLAW, TRK_PLUGIN, "tankrun_claw_block_hit", "阻挡拳击命中判定",
        0.0, 1.0, 1.0, true, false, TRV_NONE, "L4D_TankClaw_OnPlayerHit_Pre 返回 Handled；仅阻挡击退，风险项");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_swing_range", "挥击范围",
        16.0, 500.0, 2.0, false, true, TRV_NONE, "原生注册参数");
    TR_Quick(p, 40.0, 56.0, 80.0, 120.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_attack_range", "攻击范围参数",
        0.0, 500.0, 2.0, false, false, TRV_NONE, "已审 AI 普通起拳门使用固定 50，未见业务读取此项，可改但效果未验证");
    TR_Quick(p, 50.0, 80.0, 120.0, 200.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_fist_radius", "拳击扫描半径",
        0.0, 200.0, 1.0, false, true, TRV_NONE, "静态实证：CTankClaw::Sweep 盒体扫描半边长（默认 15）");
    TR_Quick(p, 10.0, 15.0, 25.0, 40.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_swing_interval", "普通挥击间隔(秒)",
        0.1, 10.0, 0.1, false, true, TRV_NONE, "原生注册参数");
    TR_Quick(p, 0.5, 1.0, 1.5, 3.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_swing_fast_interval", "快速挥击间隔(秒)",
        0.1, 10.0, 0.1, false, true, TRV_NONE, "原生注册参数");
    TR_Quick(p, 0.3, 0.6, 1.0, 2.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_swing_miss_interval", "挥空间隔(秒)",
        0.1, 10.0, 0.1, false, true, TRV_NONE, "原生注册参数");
    TR_Quick(p, 0.5, 1.0, 2.0, 3.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_windup_time", "拳击前摇(秒)",
        0.0, 5.0, 0.05, false, true, TRV_NONE, "静态实证：StartSwing 起手到触发 DoSwing 命中扫描的延迟（默认 0.5）");
    TR_Quick(p, 0.2, 0.5, 0.8, 1.2);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "tank_swing_duration", "判定持续时长(秒)",
        0.0, 5.0, 0.05, false, true, TRV_NONE, "静态实证：DoSwing 命中扫描有效窗口时长（默认 0.2）");
    TR_Quick(p, 0.2, 0.4, 0.6, 1.0);
    p = TR_AddParam(SEC_CLAW, TRK_ENGINE, "z_tank_attack_interval", "击飞后挥击冷却(秒)",
        0.1, 10.0, 0.1, false, true, TRV_NONE, "静态实证：CTankClaw::OnHitPlayer 击飞站立幸存者后重置的挥击冷却（默认 1.5）");
    TR_Quick(p, 0.5, 1.5, 2.5, 4.0);

    // ---------------- M05/M06 投石 ----------------
    TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_types", "投石动作类型",
        0.0, float(TR_ROCK_ALL), 1.0, true, false, TRV_NONE, "1=下勾抛 2=单手过肩抛 4=腰侧抛 8=双手过顶抛，累加多选，0=禁投");
    TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_no_turn", "锁抬手前视角",
        0.0, 1.0, 1.0, true, false, TRV_NONE, "覆盖各投石类型的视角设置，统一锁定抬手前视角");
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_keep_loft", "锁视角保留抛射抬角",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "开启后仅锁定水平朝向 Yaw，保留引擎计算的俯仰抬角 Pitch，防石头砸脚");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_after_delay", "抬手后采样延迟(秒)",
        0.0, 1.5, 0.05, false, true, TRV_NONE, "抬手后锁角模式等待 AI 完成转向的延迟，避免在第 1 帧锁死半途残角");
    TR_Quick(p, 0.0, 0.2, 0.35, 0.6);
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_cancel_clear_stamina", "硬直断投清零体力",
        0.0, 1.0, 1.0, true, false, TRV_NONE, "实验项：投石前摇被硬直中断时尝试清零 m_flStamina，避免持续减速");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_recovery", "投石后视角保持(秒)",
        0.0, 3.0, 0.05, false, false, TRV_NONE, "真实离手、动画中断或超时后延续视角锁定及投石阶段拳击设置");
    TR_Quick(p, 0.0, 0.5, 0.75, 1.0);
    for (int i = 0; i < sizeof(TR_RockViewParams); i++)
    {
        Format(attackLabel, sizeof(attackLabel), "%s视角", TR_RockTypeShortNames[i]);
        TR_AddParam(SEC_ROCK, TRK_PLUGIN, TR_RockViewParams[i], attackLabel,
            0.0, 2.0, 1.0, true, false, TRV_NONE, "0=原版跟随 1=锁抬手前 2=锁抬手后");
    }
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_enabled", "允许原生投石",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "关闭后拦截 CThrow 激活，Tank 无法投石（真实拦截）");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_min_delay", "插件投石最小间隔(秒)",
        0.0, 60.0, 0.5, false, true, TRV_NONE, "按 Tank 记录真实释放时间，窗口内拦截新的投石激活");
    TR_Quick(p, 0.0, 2.0, 5.0, 10.0);
    p = TR_AddParam(SEC_ROCK, TRK_PLUGIN, "tankrun_rock_force_scale", "投石速度倍率",
        0.2, 3.0, 0.05, false, true, TRV_NONE, "在 CTankRock::OnRelease 修改真实释放速度");
    TR_Quick(p, 0.5, 1.0, 1.5, 2.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "z_tank_throw_interval", "原生投石冷却(秒)",
        0.0, 999999.0, 1.0, false, true, TRV_NONE, "原生执行冷却；Tank Run 等模式可能覆盖为极大值，请看实际值");
    TR_Quick(p, 5.0, 15.0, 30.0, 60.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_min_interval", "AI 投石请求间隔(秒)",
        0.0, 120.0, 0.5, false, true, TRV_NONE, "与 z_tank_throw_interval 不是同一个控制点");
    TR_Quick(p, 0.0, 2.0, 8.0, 20.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "z_tank_throw_fail_interval", "投石失败间隔(秒)",
        0.0, 120.0, 0.5, false, true, TRV_NONE, "原生注册参数");
    TR_Quick(p, 0.0, 1.0, 5.0, 10.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_allow_range", "投石允许距离",
        0.0, 5000.0, 10.0, false, true, TRV_NONE, "原生资格距离门");
    TR_Quick(p, 250.0, 500.0, 1000.0, 1500.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "z_tank_throw_force", "原生投石力度",
        0.0, 3000.0, 10.0, false, true, TRV_NONE, "原生注册参数；与释放速度倍率共同影响轨迹");
    TR_Quick(p, 400.0, 800.0, 1200.0, 1600.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_lead_time_factor", "瞄准提前量系数",
        0.0, 5.0, 0.05, false, true, TRV_NONE, "原生瞄准预测参数");
    TR_Quick(p, 0.0, 0.5, 1.0, 2.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_loft_rate", "抛射抬升率",
        0.0, 1.0, 0.01, false, true, TRV_NONE, "参与准抬角计算，不是完整飞行物理");
    TR_Quick(p, 0.005, 0.01, 0.05, 0.1);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_max_loft_angle", "最大抬升角(度)",
        0.0, 89.0, 1.0, false, true, TRV_NONE, "原生瞄准参数");
    TR_Quick(p, 15.0, 30.0, 45.0, 60.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_throw_aim_error", "Easy 瞄准误差",
        0.0, 500.0, 5.0, false, true, TRV_NONE, "静态实证：仅 Easy 难度由 ThrowRockAimHelper 施加垂直视线随机偏移半径（默认 100）");
    TR_Quick(p, 0.0, 50.0, 100.0, 200.0);
    p = TR_AddParam(SEC_ROCK, TRK_ENGINE, "tank_rock_overhead_percent", "过肩投掷比例(%)",
        0.0, 100.0, 5.0, false, false, TRV_NONE, "研究记录存在但本构建注册未确认；缺失时显示不可用");
    TR_Quick(p, 0.0, 50.0, 100.0);

    // ---------------- M04/M08 目标与策略 ----------------
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_target_mode", "目标选择策略",
        0.0, float(_:TRT_COUNT) - 1.0, 1.0, true, false, TRV_NONE,
        "插件策略，通过 L4D2_OnChooseVictim 覆盖；原生机枪手/胆汁抢占可能先于此门");
    TR_Quick(p, 0.0, 1.0, 3.0, 4.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_target_fixed", "固定目标槽位号",
        0.0, float(MaxClients), 1.0, true, false, TRV_NONE, "1..MaxClients；仅策略=固定玩家时使用");
    TR_Quick(p, 0.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_target_skip_incap", "跳过倒地与被控目标",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "优先选可站立幸存者，防止与原生首石资格冲突；全员倒地时自动回退");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_target_hysteresis", "换目标距离滞回",
        0.0, 2000.0, 25.0, false, true, TRV_NONE, "最近/最远策略需优于当前目标该距离才切换（对齐原生 200u 滞回）");
    TR_Quick(p, 0.0, 100.0, 200.0, 400.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_target_scan", "感知扫描间隔(秒)",
        0.1, 5.0, 0.1, false, true, TRV_NONE, "插件观察/首次接敌检测周期，默认 0.4 秒");
    TR_Quick(p, 0.2, 0.4, 1.0, 2.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_enabled", "首石前严锁拳击",
        0.0, 1.0, 1.0, true, true, TRV_NONE,
        "出生即严锁拳击直至真实离手或起手遭硬直打断（方案1b）；近距无法出拳时极速扔饼");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_allow_props", "首石前允许破障拍车",
        0.0, 1.0, 1.0, true, true, TRV_NONE,
        "0=全部严锁（默认）；1=远离幸存者(>130u)时允许破障拍车，近身与对人命中仍严锁");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_quick_throw", "近距禁拳极速扔饼",
        0.0, 1.0, 1.0, true, true, TRV_NONE,
        "首石未完成且脚已踩实地面、处于近距离或试图出拳被锁时，立即触发原版右键投石");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_quick_range", "极速扔饼距离",
        0.0, 1000.0, 20.0, false, true, TRV_NONE,
        "覆盖原生 tank_throw_allow_range=250 盲区；0=仅在贴脸试图出拳被锁时触发");
    TR_Quick(p, 0.0, 260.0, 280.0, 400.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_timeout", "首石超时(秒,0=禁)",
        0.0, 30.0, 1.0, false, true, TRV_NONE,
        "0=禁用时间超时触发（方案1b默认）；正数=等待该秒数后强制恢复近战");
    TR_Quick(p, 0.0, 3.0, 6.0, 10.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_firstrock_attempts", "首石尝试上限",
        1.0, 5.0, 1.0, true, true, TRV_NONE, "仅在首石超时>0 时启用：尝试用尽且无待离手石头时解禁");
    TR_Quick(p, 1.0, 2.0, 3.0);
    p = TR_AddParam(SEC_TARGET, TRK_PLUGIN, "tankrun_ai_only", "仅控制 AI Tank",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "开启时列表与策略只面向 AI Tank；关闭后玩家控制的 Tank 只观察不修改");
    TR_Quick(p, 0.0, 1.0);

    // ---------------- M03 生成位置 ----------------
    p = TR_AddParam(SEC_POS, TRK_PLUGIN, "tankrun_spawn_visibility", "Tank Run 刷点规则",
        0.0, 2.0, 1.0, true, true, TRV_NONE, "0 跟随游戏难度，1 只刷在遮挡后，2 沿用前线选位");
    TR_Quick(p, 0.0, 1.0, 2.0);
    p = TR_AddParam(SEC_POS, TRK_PLUGIN, "tankrun_spawn_min_dist", "最小生成距离",
        0.0, 5000.0, 50.0, false, true, TRV_NONE, "Tank Run 刷点至少离所有存活生还者这么远");
    TR_Quick(p, 200.0, 300.0, 600.0, 1000.0);
    p = TR_AddParam(SEC_POS, TRK_PLUGIN, "tankrun_spawn_max_dist", "最大生成距离",
        100.0, 10000.0, 50.0, false, true, TRV_NONE, "Tank Run 距离领先玩家的最远距离，范围内分近中远三段随机选位");
    TR_Quick(p, 1000.0, 2000.0, 3000.0, 5000.0);
    p = TR_AddParam(SEC_POS, TRK_PLUGIN, "tankrun_spawn_attempts", "选位尝试次数",
        1.0, 20.0, 1.0, true, true, TRV_NONE, "距离带/附近选位的重试次数");
    TR_Quick(p, 3.0, 6.0, 10.0, 15.0);
    p = TR_AddParam(SEC_POS, TRK_PLUGIN, "tankrun_spawn_fallback", "失败回退原生选位",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "距离带失败后回退原生随机区域");
    TR_Quick(p, 0.0, 1.0);

    // ---------------- M01/M11 规则 ----------------
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_human_seats", "真人席位(清闲置Bot)",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "仅 Tank Run 合作生效：清理无主幸存者 Bot（含最后一人 AFK 清位归零），保留在线 AFK 替身至倒计时结束，入队按需补 Bot");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_afk_timeout", "挂机倒计时阈值(秒,0=关)",
        0.0, 3600.0, 10.0, true, true, TRV_NONE, "挂机满该秒数后向本人显示 10 秒倒计时，归零转旁观并解绑踢出对应 Bot；托管 director_afk_timeout 防抢跑");
    TR_Quick(p, 0.0, 60.0, 120.0, 180.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_skip_intro", "跳过开场过场动画",
        0.0, 2.0, 1.0, true, true, TRV_NONE, "0=关闭 1=仅 Tank Run 合作（默认） 2=所有合作；保留开门/传送/实体 I/O，不碰终局与转场");
    TR_Quick(p, 0.0, 1.0, 2.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_fast_wipe", "团灭快进重开",
        0.0, 2.0, 1.0, true, true, TRV_NONE, "0=关闭 1=仅 Tank Run 合作（默认） 2=所有合作；仅在权威 mission_lost 后缩短 7.0s 等待");
    TR_Quick(p, 0.0, 1.0, 2.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_wipe_delay", "团灭重开等待(秒)",
        0.5, 7.0, 0.25, false, true, TRV_NONE, "合作全灭后同步缩短 m_RestartTimer 与客户端黑屏淡出（原版 7.0s，默认 1.5s）");
    TR_Quick(p, 1.0, 1.5, 2.5, 7.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_no_friendly_fire", "取消生还者友伤",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "拦截同队生还者直接与可追溯延迟燃烧/爆炸伤害，保留自伤、感染者与真实环境伤害");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_no_water_slowdown", "取消水中减速",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "使用原版 WaterSlowsMovement=0 消除生还者水中减速，退出或停用时自动恢复原值");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_rock_target_glow", "投石目标描边",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "仅Tank Run合作：真实Tank本体可透视实时动作描边（起手常亮鲜红 / 转锁闪烁琥珀金；也可在 !tank2 切换）");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_deaths_door", "死门模式(倒地即死)",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "也可由 !tank2 -> 模式选择 切换；站立倒地即死，有效血量<40才出黑白与心跳，关闭无损还原");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_bait_rock_slay", "骗饼处死",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "离手时原锁定真人边缘距<=64u，确认完全越界背离或碎裂且未中生还者时处死");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_PLUGIN, "tankrun_bait_punch_slay", "骗拳处死",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "也可由 !tank2 -> 处死选择 切换；0~2身位边缘距+朝真人出拳，打中生还者免死，整拳挥空才处死");
    TR_Quick(p, 0.0, 1.0);

    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "z_spawn_range", "原生 Z 生成范围",
        200.0, 10000.0, 100.0, false, true, TRV_NONE, "原生注册参数；不是 VScript 自动生成的最大距离");
    TR_Quick(p, 500.0, 1500.0, 3000.0, 6000.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "z_spawn_safety_range", "生成安全距离",
        0.0, 5000.0, 50.0, false, true, TRV_NONE, "只影响局部门，不是统一最小距离");
    TR_Quick(p, 300.0, 550.0, 800.0, 1200.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "z_finale_spawn_tank_safety_range", "终局生成安全距离",
        0.0, 5000.0, 50.0, false, true, TRV_NONE, "本构建可能未注册，缺失时显示不可用");
    TR_Quick(p, 400.0, 600.0, 900.0, 1200.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "nb_allow_avoiding", "允许导航避让",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "原生导航参数");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "nb_allow_climbing", "允许导航攀爬",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "原生导航参数");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "tank_stuck_failsafe", "卡死自杀安全阀",
        0.0, 1.0, 1.0, true, true, TRV_NONE, "静态实证：TankAttack 在不可见且卡死超时后自杀退场的总开关");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "tank_stuck_time_choose_new_target", "卡死换目标延迟(秒)",
        0.0, 30.0, 0.5, false, true, TRV_NONE, "静态实证：Tank 卡死超过此时长时触发重选目标（默认 2.0）");
    TR_Quick(p, 1.0, 2.0, 5.0, 10.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "tank_stuck_time_suicide", "卡死自杀阈值(秒)",
        0.0, 60.0, 1.0, false, true, TRV_NONE, "静态实证：卡死满此时长且不可见时触发原生自杀（默认 10.0）");
    TR_Quick(p, 5.0, 10.0, 20.0, 40.0);
    p = TR_AddParam(SEC_RULES, TRK_ENGINE, "tank_visibility_tolerance_suicide", "不可见自杀容忍(秒)",
        0.0, 120.0, 5.0, false, true, TRV_NONE, "静态实证：卡死自杀需同时满足不可见时长门限（默认 60.0）");
    TR_Quick(p, 15.0, 30.0, 60.0, 90.0);

    p = TR_AddParam(SEC_RULES, TRK_VSCRIPT, "tankrun_script_spawn_interval", "脚本生成间隔(秒)",
        0.5, 600.0, 0.5, false, true, TRV_INTERVAL,
        "统一自动生成间隔的兼容入口");
    TR_Quick(p, 2.0, 5.0, 20.0, 60.0);
    p = TR_AddParam(SEC_RULES, TRK_VSCRIPT, "tankrun_script_tank_limit", "脚本数量门(只)",
        0.0, 31.0, 1.0, true, true, TRV_LIMIT,
        "0=暂停阶段生成；正值同步到在场总量上限");
    TR_Quick(p, 0.0, 2.0, 8.0, 30.0);
    p = TR_AddParam(SEC_RULES, TRK_VSCRIPT, "tankrun_script_double_tanks", "脚本双 Tank 开关",
        0.0, 1.0, 1.0, true, true, TRV_DOUBLE,
        "统一双 Tank 开关的兼容入口");
    TR_Quick(p, 0.0, 1.0);
    p = TR_AddParam(SEC_RULES, TRK_VSCRIPT, "tankrun_script_tank_health", "脚本 Tank 血量",
        500.0, 20000.0, 100.0, true, true, TRV_TANKHEALTH,
        "Tank Run 脚本 SessionState.TankHealth；模式在 tank_spawn 时应用");
    TR_Quick(p, 2000.0, 3000.0, 4000.0, 5000.0);
}
