// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Tank Run v2.3 规则与机制层：
//   1. 取消友伤（tankrun_no_friendly_fire，默认 1，仅 Tank Run 合作）
//      严格实体实例级归因（按 EntRef 绑定）+ 精确 C++ 同步引爆调用栈限定（Pre 压栈 / Post 立即弹栈），
//      彻底移除跨实体时间窗口（1 tick）与距离（32u）猜测逻辑，绝不吞掉邻近独立无主地图火。
//   2. 取消水中减速（tankrun_no_water_slowdown，默认 1，仅 Tank Run 合作，原版 WaterSlowsMovement）
//   3. 死门模式（tankrun_deaths_door，默认 0，站立倒地即死同步栈限定拦截 + <40HP 黑白与心跳精确门控 + 无损还原）

#if defined _tankrun_v23_rules_included
 #endinput
#endif
#define _tankrun_v23_rules_included

#define TR_MAX_TRACKED_ENTS 2048
#define TR_FF_DET_STACK_MAX 8
#define TR_FF_FUEL_BARREL_ATTACKER_OFF 0x16A4

// ---------------------------------------------------------------- 友伤归因状态（严格实体实例 EntRef 级 + 同步调用栈）
int g_iFFSourceRef[TR_MAX_TRACKED_ENTS];
int g_iFFSourceUid[TR_MAX_TRACKED_ENTS];
int g_iFFSourceTeam[TR_MAX_TRACKED_ENTS];

// 同步引爆 C++ 调用栈（仅在 Detonate / Event_Killed / Explode / SpawnFire Pre..Post 同步执行期间非空，Post 立即弹栈）
int g_iFFDetStackDepth;
int g_iFFDetStackUid[TR_FF_DET_STACK_MAX];
int g_iFFDetStackTeam[TR_FF_DET_STACK_MAX];

// CFuelBarrelProp::Explode 与 CFuelBarrelPiece::SpawnFire 只读 Pre/Post detour
// （将油桶本体爆炸及碎片落地创建的 owner=0 inferno 严格限定于该油桶的同步调用栈）
DynamicDetour g_hFFFuelBarrelExplodeDetour;
DynamicDetour g_hFFFuelBarrelSpawnFireDetour;
bool g_bFFFuelBarrelDetourReady;
bool g_bFFPendingOsRetry;
int  g_iFFFuelBarrelAttackerOff = -1;

int g_iStatFFBlockedDirect;
int g_iStatFFBlockedDelayed;

// ---------------------------------------------------------------- 水中减速状态（原版 WaterSlowsMovement）
bool  g_bWaterApplied;
bool  g_bWaterSavedOriginal;
bool  g_bWaterOrigHasSO;
int   g_iWaterOrigSO = 1;
bool  g_bWaterOrigHasDO;
int   g_iWaterOrigDO = 1;
char  g_sWaterStatus[128] = "尚未应用";

// ---------------------------------------------------------------- 死门模式状态（同步受伤栈 + 40 血黑白/音效门控）
#define TR_DD_BW_THRESHOLD_HP     40
#define TR_DD_DAMAGE_STACK_MAX    16
#define TR_DD_HEARTBEAT_SNDLEVEL  90
#define TR_DD_HEARTBEAT_VOLUME    0.7
#define TR_DD_SOUND_HEARTBEAT_CAP "player/HeartbeatLoop.wav"
#define TR_DD_SOUND_HEARTBEAT_LOW "player/heartbeatloop.wav"
#define TR_DD_SOUND_ENTRY_HB      "Player.Heartbeat"

bool   g_bDeathsDoorActive;
bool   g_bDeathsDoorSyncing;
bool   g_bDeathsDoorHasOrigCvar;
int    g_iDeathsDoorOrigCvar = 2;
bool   g_bDeathsDoorHasOrigScript;
bool   g_bDeathsDoorOrigHasSO;
int    g_iDeathsDoorOrigSO = 2;
bool   g_bDeathsDoorOrigHasDO;
int    g_iDeathsDoorOrigDO = 2;
char   g_sDeathsDoorLastResult[160] = "默认关闭";

int    g_iDDDamageStackDepth;
int    g_iDDDamageStackTick;
int    g_iDDDamageStackVictim[TR_DD_DAMAGE_STACK_MAX];
bool   g_bDDTransientCvarActive;
int    g_iDDTransientSavedCvar = 2;
bool   g_bDDInTakeOver;
int    g_iDDTakeOverDepth;
int    g_iDDTakeOverTick;

int    g_iDDHookedUserId[MAXPLAYERS + 1];
bool   g_bDDHeartbeatPlaying[MAXPLAYERS + 1];
bool   g_bDDHeartbeatPrecached;
bool   g_bDDSoundHookInstalled;
DynamicDetour g_hDDGetScriptValueIntDetour;
bool   g_bDDGetScriptValueDetourReady;
Handle g_hDeathsDoorTickTimer;
ConVar g_cvDDPillsDecayRate;

int    g_iStatDDHeartbeatStarts;
int    g_iStatDDHeartbeatStops;
int    g_iStatDDHeartbeatBlocked;
int    g_iStatDDHeartbeatAllowed;

// ---------------------------------------------------------------- 基础作用域
bool TR_IsTankRunCoop()
{
    return TR_FeatureEnabled() && TR_IsTankRunMode() && TR_FlowIsCoopMode();
}

bool TR_NoFriendlyFireActive()
{
    return TR_IsTankRunCoop() && g_cvNoFriendlyFire != null && g_cvNoFriendlyFire.BoolValue;
}

bool TR_NoWaterSlowdownActive()
{
    return TR_IsTankRunCoop() && g_cvNoWaterSlowdown != null && g_cvNoWaterSlowdown.BoolValue;
}

bool TR_DeathsDoorShouldBeActive()
{
    return TR_FeatureEnabled() && g_cvDeathsDoor != null && g_cvDeathsDoor.BoolValue;
}

// ---------------------------------------------------------------- 1. 取消友伤（No Friendly Fire）
bool TR_FF_IsExplosivePropClass(const char[] classname)
{
    return StrEqual(classname, "prop_physics", false)
        || StrEqual(classname, "prop_physics_override", false)
        || StrEqual(classname, "prop_fuel_barrel", false)
        || StrEqual(classname, "prop_fuel_barrel_piece", false)
        || StrEqual(classname, "weapon_gascan", false)
        || StrEqual(classname, "weapon_propanetank", false)
        || StrEqual(classname, "weapon_oxygentank", false)
        || StrEqual(classname, "weapon_fireworkcrate", false);
}

bool TR_FF_IsDelayedHazardClass(const char[] classname)
{
    return StrEqual(classname, "inferno", false)
        || StrEqual(classname, "fire_cracker_blast", false)
        || StrEqual(classname, "molotov_projectile", false)
        || StrEqual(classname, "pipe_bomb_projectile", false)
        || StrEqual(classname, "grenade_launcher_projectile", false)
        || StrEqual(classname, "entityflame", false)
        || StrEqual(classname, "env_explosion", false);
}

void TR_FF_ClearEntity(int entity)
{
    if (entity <= 0 || entity >= TR_MAX_TRACKED_ENTS)
    {
        return;
    }
    g_iFFSourceRef[entity] = INVALID_ENT_REFERENCE;
    g_iFFSourceUid[entity] = 0;
    g_iFFSourceTeam[entity] = 0;
}

void TR_FF_ResetAll()
{
    for (int i = 0; i < TR_MAX_TRACKED_ENTS; i++)
    {
        g_iFFSourceRef[i] = INVALID_ENT_REFERENCE;
        g_iFFSourceUid[i] = 0;
        g_iFFSourceTeam[i] = 0;
    }
    g_iFFDetStackDepth = 0;
}

void TR_FF_RememberEntity(int entity, int uid, int team)
{
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity) || uid <= 0 || team <= 0)
    {
        return;
    }
    g_iFFSourceRef[entity] = EntIndexToEntRef(entity);
    g_iFFSourceUid[entity] = uid;
    g_iFFSourceTeam[entity] = team;
}

bool TR_FF_ReadClientSource(int client, int &uid, int &team)
{
    if (client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        uid = GetClientUserId(client);
        team = GetClientTeam(client);
        return uid > 0 && team > 0;
    }
    return false;
}

bool TR_FF_ReadStoredSource(int entity, int &uid, int &team)
{
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity))
    {
        return false;
    }
    if (g_iFFSourceRef[entity] != INVALID_ENT_REFERENCE
        && g_iFFSourceRef[entity] == EntIndexToEntRef(entity)
        && g_iFFSourceUid[entity] > 0 && g_iFFSourceTeam[entity] > 0)
    {
        uid = g_iFFSourceUid[entity];
        team = g_iFFSourceTeam[entity];
        return true;
    }
    return false;
}

void TR_FF_PushDetonationContext(int uid, int team)
{
    if (g_iFFDetStackDepth < TR_FF_DET_STACK_MAX)
    {
        g_iFFDetStackUid[g_iFFDetStackDepth] = uid;
        g_iFFDetStackTeam[g_iFFDetStackDepth] = team;
    }
    g_iFFDetStackDepth++;
}

void TR_FF_PopDetonationContext()
{
    if (g_iFFDetStackDepth > 0)
    {
        g_iFFDetStackDepth--;
        if (g_iFFDetStackDepth < TR_FF_DET_STACK_MAX)
        {
            g_iFFDetStackUid[g_iFFDetStackDepth] = 0;
            g_iFFDetStackTeam[g_iFFDetStackDepth] = 0;
        }
    }
}

bool TR_FF_PeekDetonationContext(int &uid, int &team)
{
    if (g_iFFDetStackDepth <= 0)
    {
        return false;
    }
    int top = g_iFFDetStackDepth - 1;
    if (top >= TR_FF_DET_STACK_MAX)
    {
        top = TR_FF_DET_STACK_MAX - 1;
    }
    uid = g_iFFDetStackUid[top];
    team = g_iFFDetStackTeam[top];
    return uid > 0 && team > 0;
}

void TR_FF_HookExistingProps()
{
    if (!TR_IsMapRunning())
    {
        return;
    }
    static const char classes[][] = {
        "prop_physics",
        "prop_physics_override",
        "prop_fuel_barrel",
        "weapon_gascan",
        "weapon_propanetank",
        "weapon_oxygentank",
        "weapon_fireworkcrate"
    };
    for (int i = 0; i < sizeof(classes); i++)
    {
        int ent = MaxClients;
        while ((ent = FindEntityByClassname(ent, classes[i])) != -1)
        {
            if (ent > MaxClients && ent < TR_MAX_TRACKED_ENTS && IsValidEntity(ent))
            {
                SDKHook(ent, SDKHook_OnTakeDamagePost, TR_FF_OnPropDamagedPost);
            }
        }
    }
}

bool TR_FF_ResolveEntityOwner(int entity, int &uid, int &team)
{
    uid = 0;
    team = 0;
    if (entity <= 0)
    {
        return false;
    }
    if (entity <= MaxClients)
    {
        return TR_FF_ReadClientSource(entity, uid, team);
    }
    if (entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity))
    {
        return false;
    }

    // 1) 优先读取本实体实例精确记录的归属（严格按 EntRef 校验，防实体索引复用）
    if (TR_FF_ReadStoredSource(entity, uid, team))
    {
        return true;
    }

    // 2) 读取引擎实体自身的所有者/投掷者句柄（m_hOwnerEntity / m_hThrower）
    int owner = -1;
    if (HasEntProp(entity, Prop_Send, "m_hOwnerEntity"))
    {
        owner = GetEntPropEnt(entity, Prop_Send, "m_hOwnerEntity");
    }
    else if (HasEntProp(entity, Prop_Data, "m_hOwnerEntity"))
    {
        owner = GetEntPropEnt(entity, Prop_Data, "m_hOwnerEntity");
    }
    if ((owner <= 0 || owner > MaxClients) && HasEntProp(entity, Prop_Send, "m_hThrower"))
    {
        int thrower = GetEntPropEnt(entity, Prop_Send, "m_hThrower");
        if (thrower > 0)
        {
            owner = thrower;
        }
    }

    if (TR_FF_ReadClientSource(owner, uid, team))
    {
        return true;
    }
    if (owner > MaxClients && owner != entity && TR_FF_ReadStoredSource(owner, uid, team))
    {
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- 油桶 Explode / 碎片 SpawnFire 同步调用栈 Detour
void TR_FF_UninstallFuelBarrelDetour()
{
    g_bFFFuelBarrelDetourReady = false;
    g_iFFFuelBarrelAttackerOff = -1;
    if (g_hFFFuelBarrelExplodeDetour != null)
    {
        g_hFFFuelBarrelExplodeDetour.Disable(Hook_Pre, TR_FF_DetourFuelBarrelExplodePre);
        g_hFFFuelBarrelExplodeDetour.Disable(Hook_Post, TR_FF_DetourFuelBarrelExplodePost);
        delete g_hFFFuelBarrelExplodeDetour;
        g_hFFFuelBarrelExplodeDetour = null;
    }
    if (g_hFFFuelBarrelSpawnFireDetour != null)
    {
        g_hFFFuelBarrelSpawnFireDetour.Disable(Hook_Pre, TR_FF_DetourFuelBarrelSpawnFirePre);
        g_hFFFuelBarrelSpawnFireDetour.Disable(Hook_Post, TR_FF_DetourFuelBarrelSpawnFirePost);
        delete g_hFFFuelBarrelSpawnFireDetour;
        g_hFFFuelBarrelSpawnFireDetour = null;
    }
}

void TR_FF_InstallFuelBarrelDetour()
{
    TR_FF_UninstallFuelBarrelDetour();
    g_bFFPendingOsRetry = false;

    if (GetFeatureStatus(FeatureType_Native, "L4D_GetServerOS") != FeatureStatus_Available)
    {
        g_bFFPendingOsRetry = true;
        return;
    }
    if (L4D_GetServerOS() != 0)
    {
        return;
    }
    if (GetFeatureStatus(FeatureType_Native, "DynamicDetour.DynamicDetour") != FeatureStatus_Available)
    {
        return;
    }

    char gdPath[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, gdPath, sizeof(gdPath), "gamedata/tankrun_rocktarget.txt");
    if (!FileExists(gdPath))
    {
        return;
    }
    GameData gd = LoadGameConfigFile("tankrun_rocktarget");
    if (gd == null)
    {
        return;
    }

    Address fnExplode = gd.GetMemSig("TankRun::CFuelBarrelProp::Explode");
    Address fnSpawnFire = gd.GetMemSig("TankRun::CFuelBarrelPiece::SpawnFire");
    int attackerOff = gd.GetOffset("CFuelBarrelProp::m_hAttacker");
    delete gd;

    if (fnExplode == Address_Null || fnSpawnFire == Address_Null || attackerOff != TR_FF_FUEL_BARREL_ATTACKER_OFF)
    {
        return;
    }

    static const int sigExpEntry[] = { 0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x18, 0x01, 0x00, 0x00 };
    static const int sigExpAtt[] = { 0x8B, 0xB6, 0xA4, 0x16, 0x00, 0x00 };
    static const int sigPieceEntry[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18, 0x53, 0x56, 0x8B, 0xF1 };
    static const int sigPieceCreate[] = { 0x6A, 0x00, 0x8D, 0x96, 0x68, 0x03, 0x00, 0x00, 0x52 };
    int badOff = 0, expB = 0, actB = 0;
    if (!TR_Glow_VerifyCodeBytes(fnExplode, 0x00, sigExpEntry, sizeof(sigExpEntry), badOff, expB, actB)
        || !TR_Glow_VerifyCodeBytes(fnExplode, 0x7CA, sigExpAtt, sizeof(sigExpAtt), badOff, expB, actB)
        || !TR_Glow_VerifyCodeBytes(fnSpawnFire, 0x00, sigPieceEntry, sizeof(sigPieceEntry), badOff, expB, actB)
        || !TR_Glow_VerifyCodeBytes(fnSpawnFire, 0x32, sigPieceCreate, sizeof(sigPieceCreate), badOff, expB, actB))
    {
        TR_Log("友伤油桶 Explode/SpawnFire 字节校验不符，降级跳过 (+0x%02X exp=0x%02X act=0x%02X)", badOff, expB, actB);
        return;
    }

    g_hFFFuelBarrelExplodeDetour = new DynamicDetour(fnExplode, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity);
    g_hFFFuelBarrelSpawnFireDetour = new DynamicDetour(fnSpawnFire, CallConv_THISCALL, ReturnType_Void, ThisPointer_CBaseEntity);
    if (g_hFFFuelBarrelExplodeDetour == null || g_hFFFuelBarrelSpawnFireDetour == null)
    {
        TR_FF_UninstallFuelBarrelDetour();
        return;
    }
    if (!g_hFFFuelBarrelExplodeDetour.Enable(Hook_Pre, TR_FF_DetourFuelBarrelExplodePre)
        || !g_hFFFuelBarrelExplodeDetour.Enable(Hook_Post, TR_FF_DetourFuelBarrelExplodePost)
        || !g_hFFFuelBarrelSpawnFireDetour.Enable(Hook_Pre, TR_FF_DetourFuelBarrelSpawnFirePre)
        || !g_hFFFuelBarrelSpawnFireDetour.Enable(Hook_Post, TR_FF_DetourFuelBarrelSpawnFirePost))
    {
        TR_FF_UninstallFuelBarrelDetour();
        return;
    }

    g_iFFFuelBarrelAttackerOff = attackerOff;
    g_bFFFuelBarrelDetourReady = true;
    TR_Log("友伤油桶调用栈归因已启用（CFuelBarrelProp::Explode + CFuelBarrelPiece::SpawnFire Pre/Post）");
}

public MRESReturn TR_FF_DetourFuelBarrelExplodePre(int barrel)
{
    int uid = 0, team = 0;
    if (barrel > MaxClients && barrel < TR_MAX_TRACKED_ENTS && IsValidEntity(barrel))
    {
        bool resolvedFromEngine = false;
        if (g_bFFFuelBarrelDetourReady && g_iFFFuelBarrelAttackerOff == TR_FF_FUEL_BARREL_ATTACKER_OFF)
        {
            Address addr = GetEntityAddress(barrel);
            if (addr != Address_Null)
            {
                int rawHandle = LoadFromAddress(addr + view_as<Address>(g_iFFFuelBarrelAttackerOff), NumberType_Int32);
                int entIdx = -1, serial = 0;
                int att = TR_Glow_DecodePlayerHandle(rawHandle, entIdx, serial);
                if (TR_FF_ReadClientSource(att, uid, team))
                {
                    TR_FF_RememberEntity(barrel, uid, team);
                    resolvedFromEngine = true;
                }
            }
        }
        if (!resolvedFromEngine)
        {
            TR_FF_ResolveEntityOwner(barrel, uid, team);
        }
    }
    TR_FF_PushDetonationContext(uid, team);
    return MRES_Ignored;
}

public MRESReturn TR_FF_DetourFuelBarrelExplodePost(int barrel)
{
    #pragma unused barrel
    TR_FF_PopDetonationContext();
    return MRES_Ignored;
}

public MRESReturn TR_FF_DetourFuelBarrelSpawnFirePre(int piece)
{
    int uid = 0, team = 0;
    if (piece > MaxClients && piece < TR_MAX_TRACKED_ENTS && IsValidEntity(piece))
    {
        TR_FF_ResolveEntityOwner(piece, uid, team);
    }
    TR_FF_PushDetonationContext(uid, team);
    return MRES_Ignored;
}

public MRESReturn TR_FF_DetourFuelBarrelSpawnFirePost(int piece)
{
    #pragma unused piece
    TR_FF_PopDetonationContext();
    return MRES_Ignored;
}

// ---------------------------------------------------------------- 投掷物、油桶与道具实例级归因钩子
public void TR_FF_OnPropDamagedPost(int entity, int attacker, int inflictor, float damage,
    int damagetype, int weapon, const float damageForce[3], const float damagePosition[3])
{
    #pragma unused damage, damagetype, weapon, damageForce, damagePosition
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity))
    {
        return;
    }

    int uid = 0, team = 0;
    if (!TR_FF_ReadClientSource(attacker, uid, team))
    {
        if (!TR_FF_ResolveEntityOwner(inflictor, uid, team) && attacker == 0)
        {
            // 仅在同步引爆调用栈内的连锁引爆时继承上游归属，绝不跨实体按时间/距离猜测
            TR_FF_PeekDetonationContext(uid, team);
        }
    }
    if (uid > 0 && team > 0)
    {
        TR_FF_RememberEntity(entity, uid, team);
    }
}

public void TR_FF_OnBreakPropPre(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    int entity = event.GetInt("entindex");
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity))
    {
        return;
    }
    char classname[40];
    GetEntityClassname(entity, classname, sizeof(classname));
    if (!TR_FF_IsExplosivePropClass(classname))
    {
        return;
    }
    int uid = 0, team = 0;
    if (TR_FF_ReadClientSource(GetClientOfUserId(event.GetInt("userid")), uid, team))
    {
        TR_FF_RememberEntity(entity, uid, team);
    }
}

public void L4D_MolotovProjectile_Post(int client, int projectile, const float vecPos[3],
    const float vecAng[3], const float vecVel[3], const float vecRot[3])
{
    #pragma unused vecPos, vecAng, vecVel, vecRot
    int uid = 0, team = 0;
    if (TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_RememberEntity(projectile, uid, team);
    }
}

public void L4D_PipeBombProjectile_Post(int client, int projectile, const float vecPos[3],
    const float vecAng[3], const float vecVel[3], const float vecRot[3])
{
    #pragma unused vecPos, vecAng, vecVel, vecRot
    int uid = 0, team = 0;
    if (TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_RememberEntity(projectile, uid, team);
    }
}

public void L4D2_GrenadeLauncherProjectile_Post(int client, int projectile, const float vecPos[3],
    const float vecAng[3], const float vecVel[3], const float vecRot[3], bool bIncendiary)
{
    #pragma unused vecPos, vecAng, vecVel, vecRot, bIncendiary
    int uid = 0, team = 0;
    if (TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_RememberEntity(projectile, uid, team);
    }
}

public Action L4D_Molotov_Detonate(int entity, int client)
{
    int uid = 0, team = 0;
    if (!TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_ResolveEntityOwner(entity, uid, team);
    }
    TR_FF_PushDetonationContext(uid, team);
    return Plugin_Continue;
}

public void L4D_Molotov_Detonate_Post(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public void L4D_Molotov_Detonate_PostHandled(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public Action L4D_PipeBomb_Detonate(int entity, int client)
{
    int uid = 0, team = 0;
    if (!TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_ResolveEntityOwner(entity, uid, team);
    }
    TR_FF_PushDetonationContext(uid, team);
    return Plugin_Continue;
}

public void L4D_PipeBomb_Detonate_Post(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public void L4D_PipeBomb_Detonate_PostHandled(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public Action L4D2_GrenadeLauncher_Detonate(int entity, int client)
{
    int uid = 0, team = 0;
    if (!TR_FF_ReadClientSource(client, uid, team))
    {
        TR_FF_ResolveEntityOwner(entity, uid, team);
    }
    TR_FF_PushDetonationContext(uid, team);
    return Plugin_Continue;
}

public void L4D2_GrenadeLauncher_Detonate_Post(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public void L4D2_GrenadeLauncher_Detonate_PostHandled(int entity, int client)
{
    #pragma unused entity, client
    TR_FF_PopDetonationContext();
}

public Action L4D2_CGasCan_EventKilled(int gascan, int &inflictor, int &attacker)
{
    int uid = 0, team = 0;
    if (!TR_FF_ReadClientSource(attacker, uid, team)
        && !TR_FF_ResolveEntityOwner(inflictor, uid, team))
    {
        TR_FF_ResolveEntityOwner(gascan, uid, team);
    }
    if (uid > 0 && team > 0)
    {
        TR_FF_RememberEntity(gascan, uid, team);
    }
    TR_FF_PushDetonationContext(uid, team);
    return Plugin_Continue;
}

public void L4D2_CGasCan_EventKilled_Post(int gascan, int inflictor, int attacker)
{
    #pragma unused gascan, inflictor, attacker
    TR_FF_PopDetonationContext();
}

public void L4D2_CGasCan_EventKilled_PostHandled(int gascan, int inflictor, int attacker)
{
    #pragma unused gascan, inflictor, attacker
    TR_FF_PopDetonationContext();
}

public void TR_FF_OnHazardSpawnPost(int entity)
{
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS || !IsValidEntity(entity))
    {
        return;
    }

    int uid = 0, team = 0;
    if (TR_FF_ResolveEntityOwner(entity, uid, team))
    {
        TR_FF_RememberEntity(entity, uid, team);
    }
}

void TR_FF_OnEntityCreated(int entity, const char[] classname)
{
    if (entity <= MaxClients || entity >= TR_MAX_TRACKED_ENTS)
    {
        return;
    }
    TR_FF_ClearEntity(entity);

    if (TR_FF_IsExplosivePropClass(classname))
    {
        // 若为油桶爆炸同步调用栈内飞出的 prop_fuel_barrel_piece 碎片，精确绑定母油桶归属
        if (StrEqual(classname, "prop_fuel_barrel_piece", false))
        {
            int stackUid = 0, stackTeam = 0;
            if (TR_FF_PeekDetonationContext(stackUid, stackTeam))
            {
                TR_FF_RememberEntity(entity, stackUid, stackTeam);
            }
        }
        SDKHook(entity, SDKHook_OnTakeDamagePost, TR_FF_OnPropDamagedPost);
    }
    else if (TR_FF_IsDelayedHazardClass(classname))
    {
        // 仅当该危害实体正处于已验证引爆的同步 C++ 调用栈内创建时，直接绑定本实体实例 EntRef；
        // 离开调用栈后创建的任何同 tick 邻近无主地图火绝不继承归属。
        int stackUid = 0, stackTeam = 0;
        if (TR_FF_PeekDetonationContext(stackUid, stackTeam))
        {
            TR_FF_RememberEntity(entity, stackUid, stackTeam);
        }
        SDKHook(entity, SDKHook_SpawnPost, TR_FF_OnHazardSpawnPost);
    }
}

void TR_FF_OnEntityDestroyed(int entity)
{
    TR_FF_ClearEntity(entity);
}

// 返回 true 表示确认属于同队其他生还者友伤（应拦截）；自身/感染者/真实环境/独立无主火一律返回 false。
bool TR_FF_ShouldBlockDamage(int victim, int attacker, int inflictor, int damagetype, int weapon)
{
    #pragma unused weapon
    if (!TR_NoFriendlyFireActive())
    {
        return false;
    }
    if (victim < 1 || victim > MaxClients || !IsClientInGame(victim) || GetClientTeam(victim) != 2)
    {
        return false;
    }

    // 保留坠落等真实环境伤害与自身伤害
    if ((damagetype & DMG_FALL) != 0 || attacker == victim)
    {
        return false;
    }

    // 明确来自感染者的伤害一律保留
    if (attacker >= 1 && attacker <= MaxClients && IsClientInGame(attacker) && GetClientTeam(attacker) == 3)
    {
        return false;
    }

    int victimUid = GetClientUserId(victim);

    // 1) 直接来自其他同队生还者（真人或 Bot）
    if (attacker >= 1 && attacker <= MaxClients && attacker != victim
        && IsClientInGame(attacker) && GetClientTeam(attacker) == 2)
    {
        if (inflictor > MaxClients && IsValidEntity(inflictor))
        {
            char infCls[32];
            GetEntityClassname(inflictor, infCls, sizeof(infCls));
            if (TR_FF_IsDelayedHazardClass(infCls) || TR_FF_IsExplosivePropClass(infCls))
            {
                g_iStatFFBlockedDelayed++;
                return true;
            }
        }
        g_iStatFFBlockedDirect++;
        return true;
    }

    // 2) 严格实体实例级可追溯的延迟燃烧/爆炸实体（燃烧瓶/油桶/煤气罐/土制炸弹/榴弹等）
    if (inflictor > MaxClients && IsValidEntity(inflictor))
    {
        char infCls[32];
        GetEntityClassname(inflictor, infCls, sizeof(infCls));
        // 明确豁免感染者实体与地图环境伤害实体
        if (StrEqual(infCls, "insect_swarm", false) || StrEqual(infCls, "tank_rock", false)
            || StrEqual(infCls, "trigger_hurt", false) || StrEqual(infCls, "worldspawn", false))
        {
            return false;
        }

        int srcUid = 0, srcTeam = 0;
        if (TR_FF_ResolveEntityOwner(inflictor, srcUid, srcTeam))
        {
            // 仅当明确归因到另一名同队生还者时拦截；自身造成的延迟燃烧/爆炸保留！
            if (srcTeam == 2 && srcUid > 0 && srcUid != victimUid)
            {
                g_iStatFFBlockedDelayed++;
                return true;
            }
            // 已明确归因为自身或非生还者：绝不降级继续猜测
            return false;
        }
    }

    // 3) 若 attacker 本身是已追踪爆炸物实体
    if (attacker > MaxClients && attacker < TR_MAX_TRACKED_ENTS && IsValidEntity(attacker))
    {
        int srcUid = 0, srcTeam = 0;
        if (TR_FF_ResolveEntityOwner(attacker, srcUid, srcTeam))
        {
            if (srcTeam == 2 && srcUid > 0 && srcUid != victimUid)
            {
                g_iStatFFBlockedDelayed++;
                return true;
            }
            return false;
        }
    }

    // 4) 同步引爆调用栈内的世界归因直接爆炸伤害（例如 Detonate/Explode 内部同步发出的无主半径冲击波）
    if (attacker == 0)
    {
        int stackUid = 0, stackTeam = 0;
        if (TR_FF_PeekDetonationContext(stackUid, stackTeam) && stackTeam == 2 && stackUid != victimUid)
        {
            g_iStatFFBlockedDelayed++;
            return true;
        }
    }

    return false;
}

// ---------------------------------------------------------------- 2. 取消水中减速（原版 WaterSlowsMovement）
bool TR_Water_ReadScriptState(bool &hasSO, int &valSO, bool &hasDO, int &valDO)
{
    hasSO = false;
    valSO = 1;
    hasDO = false;
    valDO = 1;
    if (!TR_IsMapRunning())
    {
        return false;
    }

    char code[768], res[64];
    Format(code, sizeof(code),
        "local r = getroottable(); local hSO = (\"SessionOptions\" in r) && (\"WaterSlowsMovement\" in r.SessionOptions); local vSO = hSO ? r.SessionOptions.WaterSlowsMovement.tointeger() : 1; local hDO = (\"DirectorOptions\" in r) && (\"WaterSlowsMovement\" in r.DirectorOptions); local vDO = hDO ? r.DirectorOptions.WaterSlowsMovement.tointeger() : 1; Convars.SetValue(\"%s\", format(\"W|%%d|%%d|%%d|%%d\", hSO ? 1 : 0, vSO, hDO ? 1 : 0, vDO));",
        TR_BRIDGE);
    if (!TR_RunVScript(code, res, sizeof(res)))
    {
        return false;
    }

    char parts[5][16];
    if (ExplodeString(res, "|", parts, sizeof(parts), sizeof(parts[])) != 5 || !StrEqual(parts[0], "W"))
    {
        return false;
    }
    hasSO = StringToInt(parts[1]) != 0;
    valSO = StringToInt(parts[2]);
    hasDO = StringToInt(parts[3]) != 0;
    valDO = StringToInt(parts[4]);
    return true;
}

bool TR_Water_WriteScriptState(bool setSO, int valSO, bool setDO, int valDO)
{
    if (!TR_IsMapRunning())
    {
        return false;
    }

    char stmtSO[160], stmtDO[160], code[768], res[32];
    if (setSO)
    {
        Format(stmtSO, sizeof(stmtSO), "if (\"SessionOptions\" in r) r.SessionOptions.WaterSlowsMovement <- %d;", valSO);
    }
    else
    {
        strcopy(stmtSO, sizeof(stmtSO), "if ((\"SessionOptions\" in r) && (\"WaterSlowsMovement\" in r.SessionOptions)) delete r.SessionOptions.WaterSlowsMovement;");
    }

    if (setDO)
    {
        Format(stmtDO, sizeof(stmtDO), "if (\"DirectorOptions\" in r) r.DirectorOptions.WaterSlowsMovement <- %d;", valDO);
    }
    else
    {
        strcopy(stmtDO, sizeof(stmtDO), "if ((\"DirectorOptions\" in r) && (\"WaterSlowsMovement\" in r.DirectorOptions)) delete r.DirectorOptions.WaterSlowsMovement;");
    }

    Format(code, sizeof(code), "local r = getroottable(); %s %s Convars.SetValue(\"%s\", \"WOK\");", stmtSO, stmtDO, TR_BRIDGE);
    return TR_RunVScript(code, res, sizeof(res)) && StrEqual(res, "WOK");
}

void TR_Water_Sync(const char[] reason)
{
    bool want = TR_NoWaterSlowdownActive();
    if (want)
    {
        if (!TR_IsMapRunning())
        {
            strcopy(g_sWaterStatus, sizeof(g_sWaterStatus), "等待地图就绪");
            return;
        }
        if (!g_bWaterSavedOriginal)
        {
            if (TR_Water_ReadScriptState(g_bWaterOrigHasSO, g_iWaterOrigSO, g_bWaterOrigHasDO, g_iWaterOrigDO))
            {
                g_bWaterSavedOriginal = true;
            }
        }
        bool wrote = TR_Water_WriteScriptState(true, 0, true, 0);
        bool hSO, hDO;
        int vSO, vDO;
        bool readOk = TR_Water_ReadScriptState(hSO, vSO, hDO, vDO);
        int engineVal = -1;
        if (GetFeatureStatus(FeatureType_Native, "L4D2_GetScriptValueInt") == FeatureStatus_Available)
        {
            engineVal = L4D2_GetScriptValueInt("WaterSlowsMovement", -1);
        }
        g_bWaterApplied = true;
        if (wrote && readOk && hSO && vSO == 0)
        {
            Format(g_sWaterStatus, sizeof(g_sWaterStatus), "已生效（WaterSlowsMovement=0，引擎读回=%d）", engineVal);
            TR_Log("取消水中减速已应用（%s）：SessionOptions.WaterSlowsMovement=0 DirectorOptions=%d/%d 引擎读回=%d",
                reason, hDO ? 1 : 0, vDO, engineVal);
        }
        else
        {
            Format(g_sWaterStatus, sizeof(g_sWaterStatus), "脚本直写未确认（依赖 GetScriptValueInt 钩子，引擎读回=%d）", engineVal);
            TR_Log("取消水中减速（%s）：VScript 写回未完全确认（wrote=%d readOk=%d），已启用 GetScriptValueInt 钩子",
                reason, wrote ? 1 : 0, readOk ? 1 : 0);
        }
        return;
    }

    if (g_bWaterApplied || g_bWaterSavedOriginal)
    {
        g_bWaterApplied = false;
        if (TR_IsMapRunning() && g_bWaterSavedOriginal)
        {
            bool restored = TR_Water_WriteScriptState(g_bWaterOrigHasSO, g_iWaterOrigSO, g_bWaterOrigHasDO, g_iWaterOrigDO);
            int engineVal = -1;
            if (GetFeatureStatus(FeatureType_Native, "L4D2_GetScriptValueInt") == FeatureStatus_Available)
            {
                engineVal = L4D2_GetScriptValueInt("WaterSlowsMovement", 1);
            }
            Format(g_sWaterStatus, sizeof(g_sWaterStatus), "已恢复原值（%s，引擎读回=%d）", restored ? "成功" : "部分", engineVal);
            TR_Log("取消水中减速已还原（%s）：恢复原值=%d 引擎读回=%d", reason, restored ? 1 : 0, engineVal);
        }
        else
        {
            strcopy(g_sWaterStatus, sizeof(g_sWaterStatus), "未启用（原版减速）");
        }
    }
    else
    {
        strcopy(g_sWaterStatus, sizeof(g_sWaterStatus), "未启用（原版减速）");
    }
}

void TR_Water_OnMapReset()
{
    g_bWaterApplied = false;
    g_bWaterSavedOriginal = false;
    g_bWaterOrigHasSO = false;
    g_iWaterOrigSO = 1;
    g_bWaterOrigHasDO = false;
    g_iWaterOrigDO = 1;
}

// ---------------------------------------------------------------- 3. 死门模式（Death's Door）
bool TR_DeathsDoor_ReadScriptState(bool &hasSO, int &valSO, bool &hasDO, int &valDO)
{
    hasSO = false;
    valSO = -1;
    hasDO = false;
    valDO = -1;
    if (!TR_IsMapRunning())
    {
        return false;
    }

    char code[896], res[64];
    Format(code, sizeof(code),
        "local r = getroottable(); local hSO = (\"SessionOptions\" in r) && (\"SurvivorMaxIncapacitatedCount\" in r.SessionOptions); local vSO = hSO ? r.SessionOptions.SurvivorMaxIncapacitatedCount.tointeger() : -1; local hDO = (\"DirectorOptions\" in r) && (\"SurvivorMaxIncapacitatedCount\" in r.DirectorOptions); local vDO = hDO ? r.DirectorOptions.SurvivorMaxIncapacitatedCount.tointeger() : -1; Convars.SetValue(\"%s\", format(\"D|%%d|%%d|%%d|%%d\", hSO ? 1 : 0, vSO, hDO ? 1 : 0, vDO));",
        TR_BRIDGE);
    if (!TR_RunVScript(code, res, sizeof(res)))
    {
        return false;
    }
    char parts[5][16];
    if (ExplodeString(res, "|", parts, sizeof(parts), sizeof(parts[])) != 5 || !StrEqual(parts[0], "D"))
    {
        return false;
    }
    hasSO = StringToInt(parts[1]) != 0;
    valSO = StringToInt(parts[2]);
    hasDO = StringToInt(parts[3]) != 0;
    valDO = StringToInt(parts[4]);
    return true;
}

bool TR_DeathsDoor_WriteScriptState(bool setSO, int valSO, bool setDO, int valDO)
{
    if (!TR_IsMapRunning())
    {
        return false;
    }

    char stmtSO[192], stmtDO[192], code[896], res[32];
    if (setSO)
    {
        Format(stmtSO, sizeof(stmtSO), "if (\"SessionOptions\" in r) r.SessionOptions.SurvivorMaxIncapacitatedCount <- %d;", valSO);
    }
    else
    {
        strcopy(stmtSO, sizeof(stmtSO), "if ((\"SessionOptions\" in r) && (\"SurvivorMaxIncapacitatedCount\" in r.SessionOptions)) delete r.SessionOptions.SurvivorMaxIncapacitatedCount;");
    }

    if (setDO)
    {
        Format(stmtDO, sizeof(stmtDO), "if (\"DirectorOptions\" in r) r.DirectorOptions.SurvivorMaxIncapacitatedCount <- %d;", valDO);
    }
    else
    {
        strcopy(stmtDO, sizeof(stmtDO), "if ((\"DirectorOptions\" in r) && (\"SurvivorMaxIncapacitatedCount\" in r.DirectorOptions)) delete r.DirectorOptions.SurvivorMaxIncapacitatedCount;");
    }

    Format(code, sizeof(code), "local r = getroottable(); %s %s Convars.SetValue(\"%s\", \"DOK\");", stmtSO, stmtDO, TR_BRIDGE);
    return TR_RunVScript(code, res, sizeof(res)) && StrEqual(res, "DOK");
}

int TR_DeathsDoor_GetNormalMaxIncap()
{
    ConVar cvIncap = FindConVar("survivor_max_incapacitated_count");
    if (cvIncap != null && cvIncap.IntValue > 0)
    {
        return cvIncap.IntValue;
    }
    return (g_bDeathsDoorHasOrigCvar && g_iDeathsDoorOrigCvar > 0) ? g_iDeathsDoorOrigCvar : 2;
}

void TR_DeathsDoor_EnsureHeartbeatPrecached()
{
    if (!TR_IsMapRunning())
    {
        return;
    }
    if (!g_bDDHeartbeatPrecached)
    {
        PrecacheSound(TR_DD_SOUND_HEARTBEAT_CAP, true);
        g_bDDHeartbeatPrecached = true;
    }
}

bool TR_DeathsDoor_IsHumanOrPlayerEntity(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return false;
    }
    if (!IsFakeClient(client))
    {
        return true;
    }
    char netCls[32];
    if (!GetEntityNetClass(client, netCls, sizeof(netCls)))
    {
        return false;
    }
    return StrEqual(netCls, "CTerrorPlayer", false);
}

bool TR_DeathsDoor_IsStandingAliveSurvivor(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return false;
    }
    if (GetClientTeam(client) != 2 || !IsPlayerAlive(client))
    {
        return false;
    }
    if (GetEntProp(client, Prop_Send, "m_isIncapacitated") != 0
        || GetEntProp(client, Prop_Send, "m_isHangingFromLedge") != 0)
    {
        return false;
    }
    return true;
}

// 与 client.dll C_TerrorPlayer::GetTotalHealth (0x10252360) 逐指令对齐：
// RoundToFloor(float(max(0, m_iHealth)) + max(0.0, m_healthBuffer - max(0.0, curtime - m_healthBufferTime) * pain_pills_decay_rate))
int TR_DeathsDoor_GetEffectiveHealth(int client)
{
    int permHealth = GetClientHealth(client);
    if (permHealth < 0)
    {
        permHealth = 0;
    }

    float buffer = GetEntPropFloat(client, Prop_Send, "m_healthBuffer");
    float tempHealth = 0.0;
    if (buffer > 0.0)
    {
        float bufferTime = GetEntPropFloat(client, Prop_Send, "m_healthBufferTime");
        float elapsed = GetGameTime() - bufferTime;
        if (elapsed < 0.0)
        {
            elapsed = 0.0;
        }
        if (g_cvDDPillsDecayRate == null)
        {
            g_cvDDPillsDecayRate = FindConVar("pain_pills_decay_rate");
        }
        float decayRate = (g_cvDDPillsDecayRate != null) ? g_cvDDPillsDecayRate.FloatValue : 0.27;
        tempHealth = buffer - (elapsed * decayRate);
        if (tempHealth < 0.0)
        {
            tempHealth = 0.0;
        }
    }

    return RoundToFloor(float(permHealth) + tempHealth);
}

bool TR_DeathsDoor_ShouldHaveThirdStrike(int client)
{
    return TR_DeathsDoor_IsStandingAliveSurvivor(client)
        && (TR_DeathsDoor_GetEffectiveHealth(client) < TR_DD_BW_THRESHOLD_HP);
}

void TR_DeathsDoor_Debug(const char[] fmt, any ...)
{
    if (g_cvDebug == null || !g_cvDebug.BoolValue)
    {
        return;
    }
    char buf[512];
    VFormat(buf, sizeof(buf), fmt, 2);
    TR_Log("[DD] %s", buf);
}

void TR_DeathsDoor_StartHeartbeat(int client)
{
    if (!TR_DeathsDoor_IsHumanOrPlayerEntity(client))
    {
        return;
    }
    if (g_bDDHeartbeatPlaying[client])
    {
        return;
    }
    TR_DeathsDoor_EnsureHeartbeatPrecached();
    g_bDDHeartbeatPlaying[client] = true;
    g_iStatDDHeartbeatStarts++;
    EmitSoundToClient(client, TR_DD_SOUND_HEARTBEAT_CAP, client, SNDCHAN_STATIC,
        TR_DD_HEARTBEAT_SNDLEVEL, SND_NOFLAGS, TR_DD_HEARTBEAT_VOLUME, SNDPITCH_NORMAL);
    TR_DeathsDoor_Debug("死门心跳启动：client=#%d starts=%d", client, g_iStatDDHeartbeatStarts);
}

void TR_DeathsDoor_StopHeartbeat(int client, bool forceSend = false)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    if (!IsClientInGame(client))
    {
        g_bDDHeartbeatPlaying[client] = false;
        return;
    }
    bool wasPlaying = g_bDDHeartbeatPlaying[client];
    g_bDDHeartbeatPlaying[client] = false;
    if (!TR_DeathsDoor_IsHumanOrPlayerEntity(client))
    {
        return;
    }
    if (!wasPlaying && !forceSend)
    {
        return;
    }
    g_iStatDDHeartbeatStops++;
    StopSound(client, SNDCHAN_STATIC, TR_DD_SOUND_HEARTBEAT_CAP);
    StopSound(client, SNDCHAN_STATIC, TR_DD_SOUND_HEARTBEAT_LOW);
    TR_DeathsDoor_Debug("死门心跳停止：client=#%d force=%d stops=%d", client, forceSend ? 1 : 0, g_iStatDDHeartbeatStops);
}

void TR_DeathsDoor_SyncClient(int client, bool forceStopWhenClear = false)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    if (!IsClientInGame(client))
    {
        g_bDDHeartbeatPlaying[client] = false;
        return;
    }
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }

    if (!TR_DeathsDoor_IsStandingAliveSurvivor(client))
    {
        if (GetClientTeam(client) == 2 && HasEntProp(client, Prop_Send, "m_bIsOnThirdStrike")
            && GetEntProp(client, Prop_Send, "m_bIsOnThirdStrike") != 0)
        {
            SetEntProp(client, Prop_Send, "m_bIsOnThirdStrike", 0);
        }
        TR_DeathsDoor_StopHeartbeat(client, forceStopWhenClear);
        return;
    }

    int effHp = TR_DeathsDoor_GetEffectiveHealth(client);
    bool wantBW = (effHp < TR_DD_BW_THRESHOLD_HP);
    bool curBW = (GetEntProp(client, Prop_Send, "m_bIsOnThirdStrike") != 0);
    if (curBW != wantBW)
    {
        SetEntProp(client, Prop_Send, "m_bIsOnThirdStrike", wantBW ? 1 : 0);
        TR_DeathsDoor_Debug("死门黑白门控切换：client=#%d effHp=%d thirdStrike=%d->%d reviveCount=%d goingToDie=%d",
            client, effHp, curBW ? 1 : 0, wantBW ? 1 : 0,
            GetEntProp(client, Prop_Send, "m_currentReviveCount"),
            GetEntProp(client, Prop_Send, "m_isGoingToDie"));
    }

    if (wantBW)
    {
        TR_DeathsDoor_StartHeartbeat(client);
    }
    else
    {
        TR_DeathsDoor_StopHeartbeat(client, forceStopWhenClear);
    }
}

void TR_DeathsDoor_SyncAllClients(bool forceStopWhenClear = false, bool resetPlayingBeforeSync = false)
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (resetPlayingBeforeSync)
        {
            g_bDDHeartbeatPlaying[i] = false;
        }
        if (IsClientInGame(i))
        {
            TR_DeathsDoor_SyncClient(i, forceStopWhenClear);
        }
        else
        {
            g_bDDHeartbeatPlaying[i] = false;
        }
    }
}

void TR_DeathsDoor_RestoreAllClients(int normalMaxIncap)
{
    int threshold = normalMaxIncap > 0 ? normalMaxIncap : 2;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!IsClientInGame(i))
        {
            g_bDDHeartbeatPlaying[i] = false;
            continue;
        }
        if (GetClientTeam(i) != 2)
        {
            TR_DeathsDoor_StopHeartbeat(i, true);
            continue;
        }

        bool incap = GetEntProp(i, Prop_Send, "m_isIncapacitated") != 0;
        bool ledge = GetEntProp(i, Prop_Send, "m_isHangingFromLedge") != 0;
        int reviveCount = GetEntProp(i, Prop_Send, "m_currentReviveCount");
        bool nativeBW = (IsPlayerAlive(i) && !incap && !ledge && reviveCount >= threshold);

        SetEntProp(i, Prop_Send, "m_bIsOnThirdStrike", nativeBW ? 1 : 0);
        if (nativeBW)
        {
            g_bDDHeartbeatPlaying[i] = false;
            TR_DeathsDoor_StartHeartbeat(i);
        }
        else
        {
            TR_DeathsDoor_StopHeartbeat(i, true);
        }
        TR_DeathsDoor_Debug("死门关闭还原客户端：client=#%d reviveCount=%d/%d nativeBW=%d",
            i, reviveCount, threshold, nativeBW ? 1 : 0);
    }
}

public void TR_DeathsDoor_FrameSyncUserId(int userid)
{
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int client = GetClientOfUserId(userid);
    if (client > 0 && client <= MaxClients && IsClientInGame(client))
    {
        TR_DeathsDoor_SyncClient(client, true);
    }
}

void TR_DeathsDoor_SyncClientWithRestartGuard(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return;
    }
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    g_bDDHeartbeatPlaying[client] = false;
    TR_DeathsDoor_SyncClient(client, true);
    int uid = GetClientUserId(client);
    if (uid > 0)
    {
        RequestFrame(TR_DeathsDoor_FrameSyncUserId, uid);
    }
}

// ---------------------------------------------------------------- 死门周期巡检定时器（0.1s 捕获虚血自然衰减）
void TR_DeathsDoor_StopTickTimer()
{
    if (g_hDeathsDoorTickTimer != null)
    {
        delete g_hDeathsDoorTickTimer;
        g_hDeathsDoorTickTimer = null;
    }
}

public Action TR_DeathsDoor_TimerTick(Handle timer)
{
    if (timer != g_hDeathsDoorTickTimer)
    {
        return Plugin_Stop;
    }
    if (!g_bV23MapStarted || !TR_IsMapRunning() || !g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        g_hDeathsDoorTickTimer = null;
        return Plugin_Stop;
    }
    TR_DeathsDoor_SyncAllClients(false, false);
    return Plugin_Continue;
}

void TR_DeathsDoor_EnsureTickTimer()
{
    if (!g_bDeathsDoorActive || !TR_IsMapRunning())
    {
        TR_DeathsDoor_StopTickTimer();
        return;
    }
    if (g_hDeathsDoorTickTimer == null)
    {
        g_hDeathsDoorTickTimer = CreateTimer(0.1, TR_DeathsDoor_TimerTick, 0, TIMER_REPEAT);
    }
}

// ---------------------------------------------------------------- 死门同步受伤栈与降级兜底
void TR_DeathsDoor_AcquireTransientZeroCvar()
{
    ConVar cvIncap = FindConVar("survivor_max_incapacitated_count");
    if (cvIncap == null)
    {
        return;
    }
    if (!g_bDDTransientCvarActive)
    {
        int cur = cvIncap.IntValue;
        g_iDDTransientSavedCvar = (cur > 0) ? cur : ((g_bDeathsDoorHasOrigCvar && g_iDeathsDoorOrigCvar > 0) ? g_iDeathsDoorOrigCvar : 2);
        g_bDDTransientCvarActive = true;
    }
    if (cvIncap.IntValue != 0)
    {
        cvIncap.SetInt(0);
    }
}

void TR_DeathsDoor_RestoreTransientCvar()
{
    if (!g_bDDTransientCvarActive)
    {
        return;
    }
    g_bDDTransientCvarActive = false;
    ConVar cvIncap = FindConVar("survivor_max_incapacitated_count");
    if (cvIncap != null && cvIncap.IntValue == 0)
    {
        cvIncap.SetInt(g_iDDTransientSavedCvar > 0 ? g_iDDTransientSavedCvar : 2);
    }
}

void TR_DeathsDoor_ResetDamageStack()
{
    g_iDDDamageStackDepth = 0;
    g_iDDDamageStackTick = 0;
    for (int i = 0; i < TR_DD_DAMAGE_STACK_MAX; i++)
    {
        g_iDDDamageStackVictim[i] = 0;
    }
    TR_DeathsDoor_RestoreTransientCvar();
}

void TR_DeathsDoor_PopDamageStackForVictim(int victim)
{
    if (g_iDDDamageStackDepth <= 0)
    {
        return;
    }
    int nowTick = GetGameTickCount();
    if (g_iDDDamageStackTick != nowTick)
    {
        TR_DeathsDoor_ResetDamageStack();
        return;
    }

    int topIdx = g_iDDDamageStackDepth - 1;
    if (g_iDDDamageStackVictim[topIdx] == victim)
    {
        g_iDDDamageStackDepth--;
        g_iDDDamageStackVictim[topIdx] = 0;
    }
    else
    {
        for (int i = topIdx; i >= 0; i--)
        {
            if (g_iDDDamageStackVictim[i] == victim)
            {
                for (int j = i; j < g_iDDDamageStackDepth - 1; j++)
                {
                    g_iDDDamageStackVictim[j] = g_iDDDamageStackVictim[j + 1];
                }
                g_iDDDamageStackDepth--;
                g_iDDDamageStackVictim[g_iDDDamageStackDepth] = 0;
                break;
            }
        }
    }

    if (g_iDDDamageStackDepth <= 0)
    {
        g_iDDDamageStackDepth = 0;
        TR_DeathsDoor_RestoreTransientCvar();
    }
}

bool TR_DeathsDoor_IsTakeOverGuardActive()
{
    if (g_bDDInTakeOver)
    {
        return true;
    }
    if (g_iDDTakeOverDepth > 0)
    {
        if (g_iDDTakeOverTick == GetGameTickCount())
        {
            return true;
        }
        g_iDDTakeOverDepth = 0;
    }
    return false;
}

bool TR_DeathsDoor_ShouldInterceptIncapCount()
{
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return false;
    }
    if (TR_DeathsDoor_IsTakeOverGuardActive())
    {
        return false;
    }
    int nowTick = GetGameTickCount();
    if (g_iDDDamageStackDepth <= 0 || g_iDDDamageStackTick != nowTick)
    {
        if (g_iDDDamageStackDepth > 0 && g_iDDDamageStackTick != nowTick)
        {
            TR_DeathsDoor_ResetDamageStack();
        }
        return false;
    }

    int topVictim = g_iDDDamageStackVictim[g_iDDDamageStackDepth - 1];
    if (topVictim < 1 || topVictim > MaxClients || !IsClientInGame(topVictim))
    {
        return false;
    }
    if (GetClientTeam(topVictim) != 2 || GetEntProp(topVictim, Prop_Send, "m_lifeState") != 0)
    {
        return false;
    }
    if (GetEntProp(topVictim, Prop_Send, "m_isIncapacitated") != 0
        || GetEntProp(topVictim, Prop_Send, "m_isHangingFromLedge") != 0)
    {
        return false;
    }
    return true;
}

public MRESReturn TR_DeathsDoor_DetourGetScriptValueIntPre(DHookReturn hReturn, DHookParam hParams)
{
    if (!g_bV23MapStarted || !TR_DeathsDoor_ShouldInterceptIncapCount())
    {
        return MRES_Ignored;
    }
    char key[64];
    hParams.GetString(1, key, sizeof(key));
    if (StrEqual(key, "SurvivorMaxIncapacitatedCount", false))
    {
        TR_DeathsDoor_Debug("死门即死前置拦截命中：stackDepth=%d topVictim=#%d",
            g_iDDDamageStackDepth, g_iDDDamageStackVictim[g_iDDDamageStackDepth - 1]);
        hReturn.Value = 0;
        return MRES_Supercede;
    }
    return MRES_Ignored;
}

void TR_DeathsDoor_UninstallScriptValueDetour()
{
    if (g_hDDGetScriptValueIntDetour != null)
    {
        if (g_bDDGetScriptValueDetourReady)
        {
            g_hDDGetScriptValueIntDetour.Disable(Hook_Pre, TR_DeathsDoor_DetourGetScriptValueIntPre);
        }
        delete g_hDDGetScriptValueIntDetour;
        g_hDDGetScriptValueIntDetour = null;
    }
    g_bDDGetScriptValueDetourReady = false;
}

void TR_DeathsDoor_InstallScriptValueDetour()
{
    if (g_bDDGetScriptValueDetourReady)
    {
        return;
    }
    if (GetFeatureStatus(FeatureType_Native, "DynamicDetour.FromConf") != FeatureStatus_Available)
    {
        return;
    }
    char gdPath[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, gdPath, sizeof(gdPath), "gamedata/left4dhooks.l4d2.txt");
    if (!FileExists(gdPath))
    {
        return;
    }
    GameData gd = LoadGameConfigFile("left4dhooks.l4d2");
    if (gd == null)
    {
        return;
    }
    g_hDDGetScriptValueIntDetour = DynamicDetour.FromConf(gd, "L4DD::CDirector::GetScriptValueInt");
    delete gd;
    if (g_hDDGetScriptValueIntDetour == null)
    {
        return;
    }
    if (g_hDDGetScriptValueIntDetour.Enable(Hook_Pre, TR_DeathsDoor_DetourGetScriptValueIntPre))
    {
        g_bDDGetScriptValueDetourReady = true;
        TR_Log("死门即死前置拦截已启用：CDirector::GetScriptValueInt Hook_Pre 就绪");
    }
    else
    {
        delete g_hDDGetScriptValueIntDetour;
        g_hDDGetScriptValueIntDetour = null;
    }
}

void TR_DeathsDoor_PushDamageStackForVictim(int victim)
{
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }

    int nowTick = GetGameTickCount();
    if (g_iDDDamageStackDepth > 0 && g_iDDDamageStackTick != nowTick)
    {
        TR_DeathsDoor_ResetDamageStack();
    }

    if (!TR_DeathsDoor_IsStandingAliveSurvivor(victim))
    {
        return;
    }

    // 幂等保护：同一受击者在同一调用层（OnTakeDamage Pre -> OnTakeDamageAlive Pre）不重复压栈
    if (g_iDDDamageStackDepth > 0
        && g_iDDDamageStackTick == nowTick
        && g_iDDDamageStackVictim[g_iDDDamageStackDepth - 1] == victim)
    {
        return;
    }

    if (g_iDDDamageStackDepth < TR_DD_DAMAGE_STACK_MAX)
    {
        g_iDDDamageStackVictim[g_iDDDamageStackDepth] = victim;
        g_iDDDamageStackDepth++;
        g_iDDDamageStackTick = nowTick;
        // 同步瞬时置 0（survivor_max_incapacitated_count 仅含 FCVAR_CHEAT，无 FCVAR_REPLICATED/NOTIFY，零网络广播），
        // 并在同一 C++ 调用栈退出 TakeDamage 时立即恢复原值 2，消除 server.dll 内联 GetScriptValue 漏检风险。
        TR_DeathsDoor_AcquireTransientZeroCvar();
    }
}

public Action TR_DeathsDoor_OnTakeDamagePre(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    #pragma unused attacker, inflictor, damage, damagetype
    TR_DeathsDoor_PushDamageStackForVictim(victim);
    return Plugin_Continue;
}

public Action TR_DeathsDoor_OnTakeDamageAlivePre(int victim, int &attacker, int &inflictor, float &damage, int &damagetype)
{
    #pragma unused attacker, inflictor, damage, damagetype
    TR_DeathsDoor_PushDamageStackForVictim(victim);
    return Plugin_Continue;
}

public void TR_DeathsDoor_OnTakeDamageAlivePost(int victim, int attacker, int inflictor, float damage, int damagetype)
{
    #pragma unused attacker, inflictor, damage, damagetype
    TR_DeathsDoor_PopDamageStackForVictim(victim);
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive())
    {
        TR_DeathsDoor_SyncClient(victim, false);
    }
}

// 防泄露兜底：若其他插件在 OnTakeDamageAlive Pre 返回 Plugin_Handled/Plugin_Stop，
// SDKHooks 不会调用 OnTakeDamageAlivePost，但外层 OnTakeDamagePost 仍会同步触发弹出栈顶。
public void TR_DeathsDoor_OnTakeDamagePostFallback(int victim, int attacker, int inflictor, float damage, int damagetype)
{
    #pragma unused attacker, inflictor, damage, damagetype
    if (g_iDDDamageStackDepth > 0)
    {
        TR_DeathsDoor_PopDamageStackForVictim(victim);
    }
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive()
        && victim >= 1 && victim <= MaxClients && IsClientInGame(victim) && GetClientTeam(victim) == 2)
    {
        TR_DeathsDoor_SyncClient(victim, false);
    }
}

void TR_DeathsDoor_HookClient(int client)
{
    if (client < 1 || client > MaxClients || !IsClientInGame(client))
    {
        return;
    }
    int uid = GetClientUserId(client);
    if (uid <= 0 || g_iDDHookedUserId[client] == uid)
    {
        return;
    }
    if (g_iDDHookedUserId[client] != 0)
    {
        SDKUnhook(client, SDKHook_OnTakeDamage, TR_DeathsDoor_OnTakeDamagePre);
        SDKUnhook(client, SDKHook_OnTakeDamageAlive, TR_DeathsDoor_OnTakeDamageAlivePre);
        SDKUnhook(client, SDKHook_OnTakeDamageAlivePost, TR_DeathsDoor_OnTakeDamageAlivePost);
        SDKUnhook(client, SDKHook_OnTakeDamagePost, TR_DeathsDoor_OnTakeDamagePostFallback);
    }
    SDKHook(client, SDKHook_OnTakeDamage, TR_DeathsDoor_OnTakeDamagePre);
    SDKHook(client, SDKHook_OnTakeDamageAlive, TR_DeathsDoor_OnTakeDamageAlivePre);
    SDKHook(client, SDKHook_OnTakeDamageAlivePost, TR_DeathsDoor_OnTakeDamageAlivePost);
    SDKHook(client, SDKHook_OnTakeDamagePost, TR_DeathsDoor_OnTakeDamagePostFallback);
    g_iDDHookedUserId[client] = uid;
}

void TR_DeathsDoor_UnhookClient(int client)
{
    if (client < 1 || client > MaxClients)
    {
        return;
    }
    if (g_iDDHookedUserId[client] != 0)
    {
        if (IsClientConnected(client))
        {
            SDKUnhook(client, SDKHook_OnTakeDamage, TR_DeathsDoor_OnTakeDamagePre);
            SDKUnhook(client, SDKHook_OnTakeDamageAlive, TR_DeathsDoor_OnTakeDamageAlivePre);
            SDKUnhook(client, SDKHook_OnTakeDamageAlivePost, TR_DeathsDoor_OnTakeDamageAlivePost);
            SDKUnhook(client, SDKHook_OnTakeDamagePost, TR_DeathsDoor_OnTakeDamagePostFallback);
        }
        g_iDDHookedUserId[client] = 0;
    }
    g_bDDHeartbeatPlaying[client] = false;
}

void TR_DeathsDoor_HookAllClients()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        if (IsClientInGame(i))
        {
            TR_DeathsDoor_HookClient(i);
        }
        else
        {
            g_iDDHookedUserId[i] = 0;
            g_bDDHeartbeatPlaying[i] = false;
        }
    }
}

void TR_DeathsDoor_UnhookAllClients()
{
    for (int i = 1; i <= MaxClients; i++)
    {
        TR_DeathsDoor_UnhookClient(i);
    }
}

// ---------------------------------------------------------------- 引擎音效钩子（NormalSoundHook）
public Action TR_DeathsDoor_OnNormalSound(int clients[MAXPLAYERS], int &numClients, char sample[PLATFORM_MAX_PATH],
    int &entity, int &channel, float &volume, int &level, int &pitch, int &flags,
    char soundEntry[PLATFORM_MAX_PATH], int &seed)
{
    #pragma unused channel, volume, level, pitch, seed
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return Plugin_Continue;
    }

    bool isHeartbeat = (StrContains(sample, "heartbeatloop.wav", false) != -1)
        || StrEqual(soundEntry, TR_DD_SOUND_ENTRY_HB, false);
    if (!isHeartbeat)
    {
        return Plugin_Continue;
    }

    // 停音指令永远放行，确保 StopSound 不会被反向拦截
    if ((flags & (SND_STOP | SND_STOPLOOPING)) != 0)
    {
        if (entity >= 1 && entity <= MaxClients)
        {
            g_bDDHeartbeatPlaying[entity] = false;
        }
        for (int i = 0; i < numClients; i++)
        {
            int c = clients[i];
            if (c >= 1 && c <= MaxClients)
            {
                g_bDDHeartbeatPlaying[c] = false;
            }
        }
        return Plugin_Continue;
    }

    if (entity >= 1 && entity <= MaxClients && !TR_DeathsDoor_ShouldHaveThirdStrike(entity))
    {
        g_bDDHeartbeatPlaying[entity] = false;
        g_iStatDDHeartbeatBlocked++;
        TR_DeathsDoor_Debug("死门拦截越权心跳音效（entity）：entity=#%d sample=%s entry=%s blocked=%d",
            entity, sample, soundEntry, g_iStatDDHeartbeatBlocked);
        return Plugin_Stop;
    }

    int origCount = numClients;
    int writeIdx = 0;
    for (int i = 0; i < origCount; i++)
    {
        int c = clients[i];
        if (c >= 1 && c <= MaxClients && TR_DeathsDoor_ShouldHaveThirdStrike(c))
        {
            clients[writeIdx++] = c;
            g_bDDHeartbeatPlaying[c] = true;
        }
        else if (c >= 1 && c <= MaxClients)
        {
            g_bDDHeartbeatPlaying[c] = false;
        }
    }

    if (writeIdx <= 0)
    {
        g_iStatDDHeartbeatBlocked += (origCount > 0 ? origCount : 1);
        TR_DeathsDoor_Debug("死门拦截越权心跳音效（recipients）：orig=%d sample=%s entry=%s blocked=%d",
            origCount, sample, soundEntry, g_iStatDDHeartbeatBlocked);
        return Plugin_Stop;
    }

    g_iStatDDHeartbeatAllowed += writeIdx;
    TR_DeathsDoor_Debug("死门放行合法心跳音效：kept=%d/%d sample=%s entry=%s allowed=%d",
        writeIdx, origCount, sample, soundEntry, g_iStatDDHeartbeatAllowed);
    if (writeIdx < origCount)
    {
        numClients = writeIdx;
        g_iStatDDHeartbeatBlocked += (origCount - writeIdx);
        return Plugin_Changed;
    }
    return Plugin_Continue;
}

void TR_DeathsDoor_EnsureSoundHook(bool install)
{
    if (install && !g_bDDSoundHookInstalled)
    {
        AddNormalSoundHook(TR_DeathsDoor_OnNormalSound);
        g_bDDSoundHookInstalled = true;
    }
    else if (!install && g_bDDSoundHookInstalled)
    {
        RemoveNormalSoundHook(TR_DeathsDoor_OnNormalSound);
        g_bDDSoundHookInstalled = false;
    }
}

// ---------------------------------------------------------------- 全生命周期事件与 !jg 接管同步
void TR_DeathsDoor_OnHumanTakeOverPre(int human, int bot)
{
    #pragma unused human
    g_bDDInTakeOver = true;
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive()
        && bot >= 1 && bot <= MaxClients && IsClientInGame(bot))
    {
        TR_DeathsDoor_SyncClient(bot, false);
    }
}

void TR_DeathsDoor_OnHumanTakeOver(int human, int bot)
{
    g_bDDInTakeOver = false;
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    if (bot >= 1 && bot <= MaxClients && IsClientInGame(bot))
    {
        TR_DeathsDoor_SyncClient(bot, false);
    }
    if (human >= 1 && human <= MaxClients && IsClientInGame(human))
    {
        TR_DeathsDoor_HookClient(human);
        TR_DeathsDoor_SyncClientWithRestartGuard(human);
    }
}

public Action L4D_OnTakeOverBot(int client)
{
    #pragma unused client
    int nowTick = GetGameTickCount();
    if (g_iDDTakeOverDepth > 0 && g_iDDTakeOverTick != nowTick)
    {
        g_iDDTakeOverDepth = 0;
    }
    g_iDDTakeOverDepth++;
    g_iDDTakeOverTick = nowTick;
    return Plugin_Continue;
}

public void L4D_OnTakeOverBot_Post(int client, bool success)
{
    #pragma unused success
    if (g_iDDTakeOverDepth > 0)
    {
        g_iDDTakeOverDepth--;
    }
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive()
        && client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        TR_DeathsDoor_HookClient(client);
        TR_DeathsDoor_SyncClientWithRestartGuard(client);
    }
}

public void L4D_OnTakeOverBot_PostHandled(int client, bool success)
{
    #pragma unused client, success
    if (g_iDDTakeOverDepth > 0)
    {
        g_iDDTakeOverDepth--;
    }
}

public void L4D2_OnRevived(int client)
{
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive()
        && client >= 1 && client <= MaxClients && IsClientInGame(client))
    {
        TR_DeathsDoor_SyncClientWithRestartGuard(client);
    }
}

public void TR_DeathsDoor_OnEventBotPlayerReplace(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int bot = GetClientOfUserId(event.GetInt("bot"));
    int player = GetClientOfUserId(event.GetInt("player"));
    if (bot > 0 && bot <= MaxClients && IsClientInGame(bot))
    {
        TR_DeathsDoor_SyncClient(bot, true);
    }
    if (player > 0 && player <= MaxClients && IsClientInGame(player))
    {
        TR_DeathsDoor_HookClient(player);
        TR_DeathsDoor_SyncClientWithRestartGuard(player);
    }
}

public void TR_DeathsDoor_OnEventPlayerBotReplace(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int player = GetClientOfUserId(event.GetInt("player"));
    int bot = GetClientOfUserId(event.GetInt("bot"));
    if (player > 0 && player <= MaxClients && IsClientInGame(player))
    {
        TR_DeathsDoor_SyncClient(player, true);
    }
    if (bot > 0 && bot <= MaxClients && IsClientInGame(bot))
    {
        TR_DeathsDoor_HookClient(bot);
        TR_DeathsDoor_SyncClient(bot, false);
    }
}

public void TR_DeathsDoor_OnEventRestartGuardSubject(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused dontBroadcast
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int target = 0;
    if (StrEqual(name, "survivor_rescued", false))
    {
        target = GetClientOfUserId(event.GetInt("victim"));
    }
    else if (StrEqual(name, "revive_success", false)
        || StrEqual(name, "defibrillator_used", false)
        || StrEqual(name, "heal_success", false))
    {
        target = GetClientOfUserId(event.GetInt("subject"));
    }
    if (target <= 0)
    {
        target = GetClientOfUserId(event.GetInt("userid"));
    }
    if (target > 0 && target <= MaxClients && IsClientInGame(target))
    {
        TR_DeathsDoor_HookClient(target);
        TR_DeathsDoor_SyncClientWithRestartGuard(target);
    }
}

public void TR_DeathsDoor_OnEventTempHeal(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused name, dontBroadcast
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int subject = GetClientOfUserId(event.GetInt("subject"));
    int actor = GetClientOfUserId(event.GetInt("userid"));
    if (subject > 0 && subject <= MaxClients && IsClientInGame(subject))
    {
        TR_DeathsDoor_SyncClient(subject, true);
    }
    if (actor > 0 && actor <= MaxClients && actor != subject && IsClientInGame(actor))
    {
        TR_DeathsDoor_SyncClient(actor, true);
    }
}

public void TR_DeathsDoor_OnEventClientState(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused dontBroadcast
    if (!g_bDeathsDoorActive || !TR_DeathsDoorShouldBeActive())
    {
        return;
    }
    int client = GetClientOfUserId(event.GetInt("userid"));
    if (client <= 0 || client > MaxClients || !IsClientInGame(client))
    {
        return;
    }
    TR_DeathsDoor_HookClient(client);
    if (StrEqual(name, "player_spawn", false))
    {
        TR_DeathsDoor_SyncClientWithRestartGuard(client);
    }
    else if (StrEqual(name, "player_team", false)
        || StrEqual(name, "player_death", false)
        || StrEqual(name, "player_incapacitated", false)
        || StrEqual(name, "player_ledge_grab", false))
    {
        TR_DeathsDoor_SyncClient(client, true);
    }
    else
    {
        TR_DeathsDoor_SyncClient(client, false);
    }
}

public void TR_DeathsDoor_OnEventRoundStart(Event event, const char[] name, bool dontBroadcast)
{
    #pragma unused event, name, dontBroadcast
    TR_DeathsDoor_ResetDamageStack();
    g_bDDInTakeOver = false;
    g_iDDTakeOverDepth = 0;
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive())
    {
        TR_DeathsDoor_EnsureHeartbeatPrecached();
        TR_DeathsDoor_HookAllClients();
        TR_DeathsDoor_EnsureTickTimer();
        TR_DeathsDoor_SyncAllClients(true, true);
    }
}

// ---------------------------------------------------------------- 死门主开关切换与还原（全局上限绝不置 0）
bool TR_DeathsDoor_Apply(bool enable, char[] message, int maxlen, bool isUnload = false)
{
    message[0] = '\0';
    ConVar cvIncap = FindConVar("survivor_max_incapacitated_count");
    if (cvIncap == null)
    {
        strcopy(message, maxlen, "死门切换失败：未找到 survivor_max_incapacitated_count ConVar");
        strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
        TR_Log("%s", message);
        return false;
    }

    if (!TR_IsMapRunning())
    {
        TR_DeathsDoor_StopTickTimer();
        TR_DeathsDoor_ResetDamageStack();
        g_bDDInTakeOver = false;
        g_iDDTakeOverDepth = 0;
        if (isUnload || !enable)
        {
            if (g_bDeathsDoorHasOrigCvar && cvIncap.IntValue <= 0)
            {
                cvIncap.SetInt(g_iDeathsDoorOrigCvar > 0 ? g_iDeathsDoorOrigCvar : 2);
            }
            g_bDeathsDoorActive = false;
            strcopy(message, maxlen, "死门已关闭（无运行中地图）");
            strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
            return true;
        }
        strcopy(message, maxlen, "死门切换未生效：当前没有运行中的地图，已回滚");
        strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
        TR_Log("%s", message);
        return false;
    }

    int prevCvar = cvIncap.IntValue;
    if (!g_bDeathsDoorHasOrigCvar)
    {
        g_iDeathsDoorOrigCvar = prevCvar > 0 ? prevCvar : 2;
        g_bDeathsDoorHasOrigCvar = true;
    }
    else if (prevCvar > 0)
    {
        g_iDeathsDoorOrigCvar = prevCvar;
    }

    int normalMaxIncap = g_iDeathsDoorOrigCvar > 0 ? g_iDeathsDoorOrigCvar : 2;

    bool curHasSO, curHasDO;
    int curSO, curDO;
    bool scriptReadOk = TR_DeathsDoor_ReadScriptState(curHasSO, curSO, curHasDO, curDO);
    if (!g_bDeathsDoorHasOrigScript && scriptReadOk)
    {
        g_bDeathsDoorOrigHasSO = (curHasSO && curSO > 0);
        g_iDeathsDoorOrigSO = (curHasSO && curSO > 0) ? curSO : normalMaxIncap;
        g_bDeathsDoorOrigHasDO = (curHasDO && curDO > 0);
        g_iDeathsDoorOrigDO = (curHasDO && curDO > 0) ? curDO : normalMaxIncap;
        g_bDeathsDoorHasOrigScript = true;
    }

    // 防御性清理：若重载前旧版遗留将全局 ConVar 或脚本表写成 <= 0，立即恢复为正常非零上限
    if (cvIncap.IntValue <= 0)
    {
        cvIncap.SetInt(normalMaxIncap);
    }
    if (scriptReadOk && ((curHasSO && curSO <= 0) || (curHasDO && curDO <= 0)))
    {
        bool keepSO = g_bDeathsDoorHasOrigScript ? g_bDeathsDoorOrigHasSO : (curHasSO && curSO > 0);
        int valSO = g_bDeathsDoorHasOrigScript ? g_iDeathsDoorOrigSO : normalMaxIncap;
        bool keepDO = g_bDeathsDoorHasOrigScript ? g_bDeathsDoorOrigHasDO : (curHasDO && curDO > 0);
        int valDO = g_bDeathsDoorHasOrigScript ? g_iDeathsDoorOrigDO : normalMaxIncap;
        TR_DeathsDoor_WriteScriptState(keepSO, valSO, keepDO, valDO);
    }

    if (enable)
    {
        bool wasAlreadyActive = g_bDeathsDoorActive;
        TR_DeathsDoor_ResetDamageStack();
        g_bDDInTakeOver = false;
        g_iDDTakeOverDepth = 0;

        TR_DeathsDoor_EnsureHeartbeatPrecached();
        TR_DeathsDoor_EnsureSoundHook(true);
        TR_DeathsDoor_HookAllClients();

        g_bDeathsDoorActive = true;
        TR_DeathsDoor_EnsureTickTimer();

        int afterCvar = cvIncap.IntValue;
        int nonDamageEngineVal = afterCvar;
        if (GetFeatureStatus(FeatureType_Native, "L4D2_GetScriptValueInt") == FeatureStatus_Available)
        {
            nonDamageEngineVal = L4D2_GetScriptValueInt("SurvivorMaxIncapacitatedCount", afterCvar);
        }

        if (afterCvar <= 0 || nonDamageEngineVal <= 0)
        {
            g_bDeathsDoorActive = false;
            TR_DeathsDoor_StopTickTimer();
            Format(message, maxlen, "死门开启校验异常并已回滚：全局上限未保持正数（cvar=%d engine=%d）",
                afterCvar, nonDamageEngineVal);
            strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
            TR_Log("%s", message);
            return false;
        }

        TR_DeathsDoor_SyncAllClients(true, !wasAlreadyActive);

        Format(message, maxlen, "死门已开启（站立倒地即死；<40HP 黑白心跳门控；全局上限=%d 非受伤态引擎值=%d）",
            afterCvar, nonDamageEngineVal);
        strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
        TR_Log("%s", message);
        return true;
    }

    // 关闭死门或插件卸载：停止定时器与受伤栈，保持非零全局上限并无损还原全员原生黑白/心跳状态
    g_bDeathsDoorActive = false;
    TR_DeathsDoor_StopTickTimer();
    TR_DeathsDoor_ResetDamageStack();
    g_bDDInTakeOver = false;
    g_iDDTakeOverDepth = 0;

    int targetCvar = TR_DeathsDoor_GetNormalMaxIncap();
    if (cvIncap.IntValue <= 0)
    {
        cvIncap.SetInt(targetCvar);
    }
    int activeNormalMax = cvIncap.IntValue > 0 ? cvIncap.IntValue : targetCvar;
    TR_DeathsDoor_RestoreAllClients(activeNormalMax);

    Format(message, maxlen, "死门已关闭并无损还原（survivor_max_incapacitated_count=%d）", activeNormalMax);
    strcopy(g_sDeathsDoorLastResult, sizeof(g_sDeathsDoorLastResult), message);
    TR_Log("%s", message);
    return true;
}

bool TR_DeathsDoor_SetEnabled(bool enable, char[] message, int maxlen)
{
    if (g_cvDeathsDoor == null)
    {
        strcopy(message, maxlen, "死门开关未初始化");
        return false;
    }
    if (enable && !TR_FeatureEnabled())
    {
        strcopy(message, maxlen, "插件总开关已关闭，无法开启死门");
        return false;
    }

    bool ok = TR_DeathsDoor_Apply(enable, message, maxlen, false);
    g_bDeathsDoorSyncing = true;
    g_cvDeathsDoor.SetBool(ok ? enable : !enable);
    g_bDeathsDoorSyncing = false;
    if (ok)
    {
        int idx = TR_FindParamByName("tankrun_deaths_door");
        if (idx >= 0)
        {
            TR_RememberParam(idx, enable ? 1.0 : 0.0);
        }
    }
    return ok;
}

void TR_V23Rules_OnClientPutInServer(int client)
{
    TR_DeathsDoor_HookClient(client);
    if (client >= 1 && client <= MaxClients)
    {
        g_bDDHeartbeatPlaying[client] = false;
    }
    if (g_bDeathsDoorActive && TR_DeathsDoorShouldBeActive())
    {
        TR_DeathsDoor_SyncClient(client, true);
    }
}

void TR_V23Rules_OnClientDisconnect(int client)
{
    if (g_iDDDamageStackDepth > 0)
    {
        TR_DeathsDoor_PopDamageStackForVictim(client);
    }
    TR_DeathsDoor_UnhookClient(client);
}

void TR_V23Rules_OnConVarChanged(ConVar convar, const char[] oldValue, const char[] newValue)
{
    ConVar cvMode = FindConVar("mp_gamemode");
    if (convar == cvMode)
    {
        TR_Water_Sync("模式变更");
        if (!TR_RockGlowEnabled())
        {
            TR_Glow_ClearAll();
        }
        return;
    }
    if (convar == g_cvNoWaterSlowdown || convar == g_cvEnabled)
    {
        TR_Water_Sync("ConVar 变更");
    }
    if (convar == g_cvEnabled && !convar.BoolValue && g_bDeathsDoorActive)
    {
        char msg[160];
        TR_DeathsDoor_Apply(false, msg, sizeof(msg), true);
    }
    if (convar == g_cvDeathsDoor && !g_bDeathsDoorSyncing)
    {
        bool want = convar.BoolValue;
        bool prev = StringToInt(oldValue) != 0;
        if (!TR_IsMapRunning())
        {
            if (!want && g_bDeathsDoorActive)
            {
                char msg[160];
                TR_DeathsDoor_Apply(false, msg, sizeof(msg), true);
            }
            return;
        }
        if (want == g_bDeathsDoorActive)
        {
            return;
        }
        char msg[160];
        if (!TR_DeathsDoor_Apply(want, msg, sizeof(msg), false))
        {
            g_bDeathsDoorSyncing = true;
            convar.SetBool(prev);
            g_bDeathsDoorSyncing = false;
            TR_Chat(0, "%s", msg);
        }
    }
    #pragma unused newValue
}

void TR_V23Rules_OnPluginStart()
{
    g_bV23MapStarted = TR_IsMapRunning();
    g_cvDDPillsDecayRate = FindConVar("pain_pills_decay_rate");
    TR_FF_ResetAll();
    TR_DeathsDoor_ResetDamageStack();
    TR_FF_InstallFuelBarrelDetour();
    TR_DeathsDoor_InstallScriptValueDetour();
    TR_DeathsDoor_EnsureSoundHook(true);

    HookEventEx("break_prop", TR_FF_OnBreakPropPre, EventHookMode_Pre);
    HookEventEx("bot_player_replace", TR_DeathsDoor_OnEventBotPlayerReplace, EventHookMode_Post);
    HookEventEx("player_bot_replace", TR_DeathsDoor_OnEventPlayerBotReplace, EventHookMode_Post);
    HookEventEx("player_team", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);
    HookEventEx("player_spawn", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);
    HookEventEx("round_start", TR_DeathsDoor_OnEventRoundStart, EventHookMode_Post);
    HookEventEx("revive_success", TR_DeathsDoor_OnEventRestartGuardSubject, EventHookMode_Post);
    HookEventEx("defibrillator_used", TR_DeathsDoor_OnEventRestartGuardSubject, EventHookMode_Post);
    HookEventEx("survivor_rescued", TR_DeathsDoor_OnEventRestartGuardSubject, EventHookMode_Post);
    HookEventEx("heal_success", TR_DeathsDoor_OnEventRestartGuardSubject, EventHookMode_Post);
    HookEventEx("pills_used", TR_DeathsDoor_OnEventTempHeal, EventHookMode_Post);
    HookEventEx("adrenaline_used", TR_DeathsDoor_OnEventTempHeal, EventHookMode_Post);
    HookEventEx("player_incapacitated", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);
    HookEventEx("player_ledge_grab", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);
    HookEventEx("player_hurt", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);
    HookEventEx("player_death", TR_DeathsDoor_OnEventClientState, EventHookMode_Post);

    if (g_cvNoWaterSlowdown != null)
    {
        g_cvNoWaterSlowdown.AddChangeHook(TR_V23Rules_OnConVarChanged);
    }
    if (g_cvDeathsDoor != null)
    {
        g_cvDeathsDoor.AddChangeHook(TR_V23Rules_OnConVarChanged);
    }
    if (g_cvEnabled != null)
    {
        g_cvEnabled.AddChangeHook(TR_V23Rules_OnConVarChanged);
    }
    ConVar cvMode = FindConVar("mp_gamemode");
    if (cvMode != null)
    {
        cvMode.AddChangeHook(TR_V23Rules_OnConVarChanged);
    }
    if (TR_IsMapRunning())
    {
        TR_DeathsDoor_EnsureHeartbeatPrecached();
        TR_FF_HookExistingProps();
        TR_DeathsDoor_HookAllClients();
    }
}

void TR_V23Rules_OnAllPluginsLoaded()
{
    if (!g_bFFFuelBarrelDetourReady && g_bFFPendingOsRetry
        && GetFeatureStatus(FeatureType_Native, "L4D_GetServerOS") == FeatureStatus_Available)
    {
        TR_FF_InstallFuelBarrelDetour();
    }
}

void TR_V23Rules_OnMapStart()
{
    g_bV23MapStarted = true;
    g_cvDDPillsDecayRate = FindConVar("pain_pills_decay_rate");
    TR_FF_ResetAll();
    TR_Water_OnMapReset();
    TR_DeathsDoor_StopTickTimer();
    TR_DeathsDoor_ResetDamageStack();
    g_bDDInTakeOver = false;
    g_iDDTakeOverDepth = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        g_bDDHeartbeatPlaying[i] = false;
    }
    g_bDeathsDoorHasOrigScript = false;
    g_bDeathsDoorActive = false;
    g_bDDHeartbeatPrecached = false;
    TR_DeathsDoor_EnsureHeartbeatPrecached();
    TR_DeathsDoor_EnsureSoundHook(true);
    TR_FF_HookExistingProps();
    TR_DeathsDoor_HookAllClients();
}

void TR_V23Rules_OnRuntimeReady(const char[] reason)
{
    if (!g_bV23MapStarted || !TR_IsMapRunning())
    {
        return;
    }
    TR_Water_Sync(reason);
    if (TR_DeathsDoorShouldBeActive())
    {
        char msg[160];
        if (!TR_DeathsDoor_Apply(true, msg, sizeof(msg), false))
        {
            g_bDeathsDoorSyncing = true;
            g_cvDeathsDoor.SetBool(false);
            g_bDeathsDoorSyncing = false;
        }
    }
    else if (g_bDeathsDoorActive)
    {
        char msg[160];
        TR_DeathsDoor_Apply(false, msg, sizeof(msg), true);
    }
}

void TR_V23Rules_OnMapEnd()
{
    g_bV23MapStarted = false;
    g_bDDHeartbeatPrecached = false;
    TR_DeathsDoor_StopTickTimer();
    TR_DeathsDoor_ResetDamageStack();
    g_bDDInTakeOver = false;
    g_iDDTakeOverDepth = 0;
    for (int i = 1; i <= MaxClients; i++)
    {
        g_bDDHeartbeatPlaying[i] = false;
    }
    TR_FF_ResetAll();
}

void TR_V23Rules_OnPluginEnd()
{
    TR_FF_UninstallFuelBarrelDetour();
    TR_DeathsDoor_UninstallScriptValueDetour();
    // 卸载插件时务必恢复 WaterSlowsMovement 与死门规则原值
    if (g_bWaterApplied || g_bWaterSavedOriginal)
    {
        g_bWaterApplied = false;
        if (TR_IsMapRunning() && g_bWaterSavedOriginal)
        {
            TR_Water_WriteScriptState(g_bWaterOrigHasSO, g_iWaterOrigSO, g_bWaterOrigHasDO, g_iWaterOrigDO);
        }
    }
    if (g_bDeathsDoorActive)
    {
        char msg[160];
        TR_DeathsDoor_Apply(false, msg, sizeof(msg), true);
    }
    else
    {
        TR_DeathsDoor_StopTickTimer();
        TR_DeathsDoor_ResetDamageStack();
    }
    TR_DeathsDoor_UnhookAllClients();
    TR_DeathsDoor_EnsureSoundHook(false);
}

// ---------------------------------------------------------------- Left4DHooks ScriptValue 统一拦截
public Action L4D2_OnGetScriptValueVoid(const char[] key, fieldtype_t &type, VariantBuffer retVal, int hScope)
{
    #pragma unused hScope
    if (!g_bV23MapStarted)
    {
        return Plugin_Continue;
    }
    if (StrEqual(key, "WaterSlowsMovement", false))
    {
        if (TR_NoWaterSlowdownActive())
        {
            type = FIELD_INTEGER;
            retVal.m_int = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    if (StrEqual(key, "SurvivorMaxIncapacitatedCount", false))
    {
        if (TR_DeathsDoor_ShouldInterceptIncapCount())
        {
            type = FIELD_INTEGER;
            retVal.m_int = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    return Plugin_Continue;
}

public Action L4D2_OnGetScriptValueInt(const char[] key, int &retVal, int hScope)
{
    #pragma unused hScope
    if (!g_bV23MapStarted)
    {
        return Plugin_Continue;
    }
    if (StrEqual(key, "WaterSlowsMovement", false))
    {
        if (TR_NoWaterSlowdownActive())
        {
            retVal = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    if (StrEqual(key, "SurvivorMaxIncapacitatedCount", false))
    {
        if (TR_DeathsDoor_ShouldInterceptIncapCount())
        {
            retVal = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    return Plugin_Continue;
}

public Action L4D_OnGetScriptValueInt(const char[] key, int &retVal)
{
    if (!g_bV23MapStarted)
    {
        return Plugin_Continue;
    }
    if (StrEqual(key, "WaterSlowsMovement", false))
    {
        if (TR_NoWaterSlowdownActive())
        {
            retVal = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    if (StrEqual(key, "SurvivorMaxIncapacitatedCount", false))
    {
        if (TR_DeathsDoor_ShouldInterceptIncapCount())
        {
            retVal = 0;
            return Plugin_Handled;
        }
        return Plugin_Continue;
    }
    return Plugin_Continue;
}
