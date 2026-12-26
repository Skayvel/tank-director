// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

// Read-only pairing. g_RockClientLife is the unconditional player event counter
// (spawn/team/death/replacement/disconnect). Bait settings never reset it.
// Positive tokens carry the slot in the low two decimal digits. Never resolve
// a recycled slot using only that two-digit index.
#define TR_PAIR_CAP 99
#define TR_PAIR_STACK TR_RELEASE_DEPTH
#define TR_PAIR_FLIGHT 8.0

enum struct TR_PairSample
{
    int uid;
    int life;
    int target;
    int targetUid;
    int targetLife;
    float at;
}

enum struct TR_PairShot
{
    int token;
    int owner;       // native client or replica entity
    int replica;     // -1 for native
    int identity;    // user ID or actor EntRef
    int life;        // player life or actor birth
    int target;
    int targetUid;
    int targetLife;
    float sampled;
    float until;
    int rockRef;
    int rock;
    int mark;       // shared palette index, zero when unassigned
    bool materialOnly;
}

TR_PairShot g_Pair[TR_PAIR_CAP + 1];
TR_PairSample g_PairRecent[MAXPLAYERS + 1];
int g_PairWindup[MAXPLAYERS + 1];
int g_PairSerial, g_PairCount, g_PairSkipped, g_PairMerged;
float g_PairNext;

// Native release forwards can nest or lose Post. Exact key lookup, never pop
// an arbitrary top frame. The receipt guard runs even when UI is disabled.
enum struct TR_ReleaseFrame
{
    int tank;
    int uid;
    int life;
    int serial;
    int rock;
    int ref;
    int token;
    int tick;
    float comparisonAt;
    bool posted;
    bool impact;
    bool detonated;
    bool destroyed;
    float origin[3];
    float firstPos[3];
    bool sampledPos;
}

TR_ReleaseFrame g_ReleaseFrame[TR_PAIR_STACK];

enum struct TR_PairLaunch
{
    int token;
    int ref;
    int entity;
    bool failed;
    int slot;
    int birth;
    int actor;
    bool detonated;
}

TR_PairLaunch g_PairLaunch[TR_PAIR_STACK];
int g_PairDepth, g_PairBeam;
int g_FlightMissing, g_FlightYielded, g_FlightApplied;
// L4D2 network edicts. A claimed or detonated reference cannot be reused,
// even after its display expires, the UI toggles, or callbacks arrive late.
int g_PairClosed[2049];
int g_ReleaseSeen[2049];

int TR_ThrowLife(int tank)
{
    return g_RockClientLife[tank];
}

bool TR_PairEnabled()
{
    return !g_ThrowComparison && g_cvRockPairing != null && (g_cvRockPairing.BoolValue || g_cvRockGlow.BoolValue) && g_cvRockEnabled.BoolValue
        && !g_bRoundEnded && !g_bMapEnding && TR_IsTankRunCoop();
}

int TR_PairIndex(int token)
{
    if (token <= 0) return 0;
    int i = token % 100;
    return g_Pair[i].token == token ? i : 0;
}

void TR_PairDrop(int token)
{
    int i = TR_PairIndex(token);
    if (!i) return;
    if (g_Pair[i].replica < 0 && g_PairWindup[g_Pair[i].owner] == token)
        g_PairWindup[g_Pair[i].owner] = 0;
    TR_MarkDrop(i);
    g_Pair[i].token = 0;
    g_PairCount--;
}

void TR_PairCancelNative(int tank)
{
    TR_PairDrop(g_PairWindup[tank]);
    g_PairRecent[tank].uid = 0;
}

void TR_PairClientGone(int client)
{
    g_PairRecent[client].uid = 0;
    for (int i = 1; i <= TR_PAIR_CAP; i++)
    {
        if (!g_Pair[i].token) continue;
        if (g_Pair[i].owner == client) TR_PairDrop(g_Pair[i].token);
        else if (g_Pair[i].target == client) g_Pair[i].target = 0;
    }
}

void TR_PairClear()
{
    for (int i = 1; i <= TR_PAIR_CAP; i++) TR_PairDrop(g_Pair[i].token);
    for (int t = 1; t <= MaxClients; t++) g_PairRecent[t].uid = 0;
    // Keep stack depth balanced through nested config changes. Old tokens are dead.
}

void TR_PairResetRound(bool clearGuards = true)
{
    TR_PairClear();
    for (int t = 1; t <= MaxClients; t++) g_ThrowReceipt[t].serial = 0;
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        g_ReleaseFrame[d].tank = 0;
        if (d < g_PairDepth) g_PairLaunch[d].failed = true;
    }
    if (clearGuards) TR_ClearRockGuards();
    g_PairNext = 0.0;
}

void TR_PairSetting(ConVar convar, const char[] oldValue, const char[] newValue)
{
    if (convar == g_cvRockPairing || convar == g_cvRockGlow)
    {
        if (!TR_PairEnabled()) TR_PairClear();
        else
        {
            for (int i = 1; i <= TR_PAIR_CAP; i++)
            {
                if (!g_Pair[i].token) continue;
                if (!g_cvRockGlow.BoolValue) TR_FlightRelease(i);
                else if (!g_cvRockPairing.BoolValue && !g_Pair[i].rock) TR_MarkDrop(i);
            }
        }
    }
    else if (convar == g_cvFirstRock || convar == g_cvAiAbilities || convar == g_cvRockTypes)
    {
        if (!TR_FirstRockEnabled())
            for (int t = 1; t <= MaxClients; t++) g_ThrowReceipt[t].first = false;
    }
    else TR_PairResetRound(false);
}

void TR_PairStart()
{
    g_cvRockGlow.AddChangeHook(TR_PairSetting);
    g_cvRockPairing.AddChangeHook(TR_PairSetting);
    g_cvEnabled.AddChangeHook(TR_PairSetting);
    g_cvRockEnabled.AddChangeHook(TR_PairSetting);
    g_cvFirstRock.AddChangeHook(TR_PairSetting);
    g_cvRockTypes.AddChangeHook(TR_PairSetting);
    if (g_cvAiAbilities != null) g_cvAiAbilities.AddChangeHook(TR_PairSetting);
    ConVar mode = FindConVar("mp_gamemode");
    if (mode != null) mode.AddChangeHook(TR_PairSetting);
    TR_MarkStart();
    RegAdminCmd("sm_tankrun_pair", TR_PairStatus, ADMFLAG_CONFIG);
}

void TR_PairReport(int client, File file)
{
    if (file == null)
    {
        TR_Reply(client, "v2.3.3 起投对照：%s", g_ThrowComparison ? "开（暂停单克、配对和飞石提示）" : "关");
        TR_Reply(client, "配对：设置 %d / 作用域 %d / 光束 %d / 文字 %d / 在场 %d / 转移 %d / 跳过 %d",
            g_cvRockPairing.BoolValue, g_cvRockPairing.BoolValue && TR_PairEnabled(), g_PairBeam, 0, g_PairCount, g_PairMerged, g_PairSkipped);
        TR_Reply(client, "飞石描边：设置 %d / 字段写入 %d / 缺字段 %d / 让权 %d",
            g_cvRockGlow.BoolValue, g_FlightApplied, g_FlightMissing, g_FlightYielded);
        return;
    }
    file.WriteLine("throw_comparison_233=%d", g_ThrowComparison);
    file.WriteLine("flight_glow=%d applied=%d missing=%d yielded=%d", g_cvRockGlow.BoolValue, g_FlightApplied, g_FlightMissing, g_FlightYielded);
    file.WriteLine("pair=%d active=%d beam=%d text=%d helper=%d contact=%d live=%d flights=%d skipped=%d",
        g_cvRockPairing.BoolValue, g_cvRockPairing.BoolValue && TR_PairEnabled(), g_PairBeam, 0, g_bGlowNativeTargetReady,
        g_bGlowContactHookReady, g_PairCount, g_PairMerged, g_PairSkipped);
}

public Action TR_PairStatus(int client, int args)
{
    ReplyToCommand(client, "[TankRun] pair=%d active=%d beam=%d text=%d helper=%d contact=%d live=%d flights=%d skipped=%d",
        g_cvRockPairing.BoolValue, g_cvRockPairing.BoolValue && TR_PairEnabled(), g_PairBeam, 0, g_bGlowNativeTargetReady,
        g_bGlowContactHookReady, g_PairCount, g_PairMerged, g_PairSkipped);
    ReplyToCommand(client, "[TankRun] throw_comparison_233=%d", g_ThrowComparison);
    ReplyToCommand(client, "[TankRun] flight_glow=%d applied=%d missing=%d yielded=%d", g_cvRockGlow.BoolValue, g_FlightApplied, g_FlightMissing, g_FlightYielded);
    ReplyToCommand(client, "[TankRun] %s", g_sGlowNativeStatus);
    return Plugin_Handled;
}

int TR_PairAlloc(int owner, int replica, int identity, int life)
{
    for (int n = 0; n < TR_PAIR_CAP; n++)
    {
        if (++g_PairSerial > 20000000) g_PairSerial = 1;
        int i = (g_PairSerial - 1) % TR_PAIR_CAP + 1;
        if (g_Pair[i].token) continue;
        TR_PairShot shot;
        shot.token = g_PairSerial * 100 + i;
        shot.owner = owner;
        shot.replica = replica;
        shot.identity = identity;
        shot.life = life;
        shot.until = GetGameTime() + (replica < 0 ? TR_ROCK_WINDUP_LIMIT : TC_ROCK_DURATION + 0.35);
        g_Pair[i] = shot;
        g_PairCount++;
        return i;
    }
    g_PairSkipped++;
    return 0;
}

bool TR_PairOwner(int i)
{
    int slot = g_Pair[i].replica;
    int owner = g_Pair[i].owner;
    if (slot < 0)
        return TR_IsAiTank(owner) && GetClientUserId(owner) == g_Pair[i].identity
            && g_RockClientLife[owner] == g_Pair[i].life;
    return g_TCActorBirths[slot] == g_Pair[i].life && g_TCEntityRefs[slot] == g_Pair[i].identity
        && EntRefToEntIndex(g_Pair[i].identity) == owner && TC_CombatHealth(slot) > 0;
}

void TR_PairValidateTarget(int i)
{
    int t = g_Pair[i].target;
    if (!t) return;
    if (!TR_IsSurvivor(t) || GetClientUserId(t) != g_Pair[i].targetUid || g_RockClientLife[t] != g_Pair[i].targetLife
        || (!g_Pair[i].rockRef && g_Pair[i].replica < 0 && (!g_bGlowNativeTargetReady
            || GetGameTime() - g_Pair[i].sampled > TR_GLOW_NATIVE_OBS_TTL)))
        g_Pair[i].target = 0;
}

void TR_PairAdopt(int i, TR_PairSample sample)
{
    g_Pair[i].target = sample.target;
    g_Pair[i].targetUid = sample.targetUid;
    g_Pair[i].targetLife = sample.targetLife;
    g_Pair[i].sampled = sample.at;
    TR_PairValidateTarget(i);
}

void TR_PairObserve(int tank, int target, float now)
{
    if (!TR_PairEnabled()) return;
    TR_PairSample sample;
    sample.uid = GetClientUserId(tank);
    sample.life = g_RockClientLife[tank];
    sample.target = target;
    sample.targetUid = target ? GetClientUserId(target) : 0;
    sample.targetLife = g_RockClientLife[target];
    sample.at = now;
    int i = TR_PairIndex(g_PairWindup[tank]);
    if (i && TR_PairOwner(i)) TR_PairAdopt(i, sample);
    else g_PairRecent[tank] = sample;
}

void TR_PairBeginNative(int tank)
{
    if (!TR_PairEnabled()) return;
    TR_PairSample sample;
    sample = g_PairRecent[tank];
    TR_PairCancelNative(tank);
    int i = TR_PairAlloc(tank, -1, GetClientUserId(tank), g_RockClientLife[tank]);
    if (!i) return;
    g_PairWindup[tank] = g_Pair[i].token;
    float age = GetGameTime() - sample.at;
    if (sample.uid == g_Pair[i].identity && sample.life == g_Pair[i].life
        && age >= 0.0 && age <= TR_GLOW_RECENT_HELPER_TTL)
        TR_PairAdopt(i, sample);
}

int TR_PairBeginReplica(int slot, int entity, int target)
{
    if (!TR_PairEnabled() || g_TCActorBirths[slot] <= 0 || EntRefToEntIndex(g_TCEntityRefs[slot]) != entity) return 0;
    int i = TR_PairAlloc(entity, slot, g_TCEntityRefs[slot], g_TCActorBirths[slot]);
    if (!i) return 0;
    if (TR_IsSurvivor(target))
    {
        g_Pair[i].target = target;
        g_Pair[i].targetUid = GetClientUserId(target);
        g_Pair[i].targetLife = g_RockClientLife[target];
    }
    return g_Pair[i].token;
}

int TR_PairRockRef(int rock)
{
    char name[24];
    if (rock <= MaxClients || !IsValidEntity(rock) || !GetEntityClassname(rock, name, sizeof(name))
        || !StrEqual(name, "tank_rock")) return 0;
    return EntIndexToEntRef(rock);
}

void TR_PairFly(int token, int rock, int ref)
{
    int i = TR_PairIndex(token);
    if (!i) return;
    int thrower = ref ? TR_BaitRockGetThrower(rock) : -1;
    if (!ref || rock <= MaxClients || rock >= sizeof(g_PairClosed) || g_PairClosed[rock] == ref
        || ref != TR_PairRockRef(rock) || !TR_PairOwner(i) || g_Pair[i].until < GetGameTime()
        || (g_Pair[i].replica < 0 ? thrower != g_Pair[i].owner : thrower > 0))
    {
        TR_TraceEvent("投石配对拒绝转移 token=%d 投手=%d rock=%d ref=%d thrower=%d", token, g_Pair[i].owner, rock, ref, thrower);
        TR_PairDrop(token);
        g_PairSkipped++;
        return;
    }
    TR_PairValidateTarget(i);
    g_PairClosed[rock] = ref;
    g_Pair[i].rock = rock;
    g_Pair[i].rockRef = ref;
    g_Pair[i].until = GetGameTime() + TR_PAIR_FLIGHT;
    g_PairMerged++;
    if (g_cvRockGlow.BoolValue) RequestFrame(TR_FlightFrame, token);
    TR_TraceEvent("投石配对 #%02d token=%d 投手=%d 身份=%d 生命=%d rockRef=%d 离手目标=%d",
        i, token, g_Pair[i].owner, g_Pair[i].identity, g_Pair[i].life, ref, g_Pair[i].target ? g_Pair[i].targetUid : 0);
}

// World forwards are evidence only. Commit exactly once on the return edge
// of this launch, including when Left4DHooks omits one or both forwards.
void TR_PairPush(int token, int slot)
{
    int d = g_PairDepth++;
    if (d >= TR_PAIR_STACK)
    {
        TR_PairDrop(token);
        g_PairSkipped++;
        return;
    }
    TR_PairLaunch frame;
    frame.token = token;
    frame.slot = slot;
    frame.birth = g_TCActorBirths[slot];
    frame.actor = g_TCEntityRefs[slot];
    TR_SnapshotRelease(d + TR_PAIR_STACK, slot, 0, 0);
    g_PairLaunch[d] = frame;
}

void TR_PairWorld(int rock, int createdRef = 0)
{
    int d = g_PairDepth - 1;
    if (d < 0 || d >= TR_PAIR_STACK) return;
    int ref = createdRef ? createdRef : TR_PairRockRef(rock);
    if (!ref || ref == INVALID_ENT_REFERENCE || (g_PairLaunch[d].ref && g_PairLaunch[d].ref != ref))
        g_PairLaunch[d].failed = true;
    g_PairLaunch[d].ref = ref;
    g_PairLaunch[d].entity = rock;
    g_ReleaseIntent[d + TR_PAIR_STACK].preRockRef = ref;
}

void TR_PairCreated(int entity, const char[] classname)
{
    // The SDKHooks class argument can be available before the classname
    // property. Record the actual reference now, validate the class at return.
    if (g_PairDepth && StrEqual(classname, "tank_rock") && IsValidEntity(entity))
        TR_PairWorld(entity, EntIndexToEntRef(entity));
}

int TR_PairPop(int token, int rock, const float origin[3])
{
    if (!g_PairDepth) return 0;
    int d = --g_PairDepth;
    if (d >= TR_PAIR_STACK) return 0;
    int ref = g_PairLaunch[d].ref;
    int slot = g_PairLaunch[d].slot;
    int actor = g_PairLaunch[d].actor;
    bool ended = g_PairLaunch[d].detonated;
    bool shattered = ended && rock < -MaxClients && g_PairLaunch[d].entity == -rock && !IsValidEntity(-rock);
    if (!ref || g_PairLaunch[d].failed || g_PairLaunch[d].token != token
        || (!shattered && (g_PairLaunch[d].entity != rock || TR_PairRockRef(rock) != ref || TR_BaitRockGetThrower(rock) > 0))
        || g_TCActorBirths[slot] != g_PairLaunch[d].birth || g_TCEntityRefs[slot] != actor)
    {
        TR_PairDrop(token);
        return 0;
    }
    // A proven early detonation consumes the replica attempt but cannot
    // become a live projectile reference. Zero denotes no confirmation.
    if (shattered)
    {
        TR_PairDrop(token);
        return INVALID_ENT_REFERENCE;
    }
    if (rock >= sizeof(g_ReleaseSeen) || (!ended && g_ReleaseSeen[rock] == ref))
    {
        TR_PairDrop(token);
        return 0;
    }
    g_ReleaseSeen[rock] = ref;
    TR_PairFly(token, rock, ended ? 0 : ref);
    TR_BaitRockReleased(slot, EntRefToEntIndex(actor), rock, origin, d + TR_PAIR_STACK, ended);
    return ended ? INVALID_ENT_REFERENCE : ref;
}

// Protect physical projectiles independently of the current attempt, UI,
// bait eligibility and lastRef. The edict slot is never sufficient proof.
enum struct TR_RockGuard
{
    int uid;
    int life;
    int ref;
    float until;
    int index;
}

TR_RockGuard g_RockGuard[2049];
int g_GuardList[2049], g_GuardCount;

void TR_Unguard(int rock)
{
    int index = g_RockGuard[rock].index;
    if (!index) return;
    int tail = g_GuardList[g_GuardCount--];
    g_GuardList[index] = tail;
    g_RockGuard[tail].index = index;
    g_RockGuard[rock].index = 0;
}

bool TR_GuardedRocks(int tank, float deferUntil = 0.0)
{
    int uid = GetClientUserId(tank);
    bool found;
    for (int i = g_GuardCount; i > 0; i--)
    {
        int r = g_GuardList[i];
        if (g_RockGuard[r].uid != uid || g_RockGuard[r].life != g_RockClientLife[tank]) continue;
        int ref = g_RockGuard[r].ref;
        if (GetEngineTime() > g_RockGuard[r].until || EntRefToEntIndex(ref) != r)
        {
            TR_Unguard(r);
            continue;
        }
        if (deferUntil <= 0.0) return true;
        TR_BaitRockAddDeferredKick(uid, ref, deferUntil);
        found = true;
    }
    return found;
}

int TR_ActiveReplicaSlot()
{
    int d = g_PairDepth - 1;
    return d >= 0 && d < TR_PAIR_STACK ? g_PairLaunch[d].slot : -1;
}

bool TR_ReleaseInProgress(int ref)
{
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        if (g_ReleaseFrame[d].tank && g_ReleaseFrame[d].ref == ref) return true;
        if (d < g_PairDepth && g_PairLaunch[d].ref == ref) return true;
    }
    return false;
}

void TR_ReleaseCapture(int tank, int rock)
{
    if (tank <= 0)
    {
        TR_PairWorld(rock);
        return;
    }
    if (!TR_IsTankClient(tank) || rock <= MaxClients || rock >= sizeof(g_ReleaseSeen)) return;
    int ref = TR_PairRockRef(rock);
    if (!ref) return;
    int free = -1;
    int serial = TR_ConfirmedThrow(tank) ? g_ThrowReceipt[tank].serial : 0;
    bool ambiguous;
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        if (!g_ReleaseFrame[d].tank) free = d;
        else if (g_ReleaseFrame[d].rock == rock)
        {
            if (g_ReleaseFrame[d].posted && g_ReleaseFrame[d].ref == ref) return;
            // Reused index before original Post. Reject both ambiguous frames.
            TR_PairDrop(g_ReleaseFrame[d].token);
            g_ReleaseFrame[d].tank = 0;
            return;
        }
        else if (serial && g_ReleaseFrame[d].tank == tank && g_ReleaseFrame[d].serial == serial
            && g_ReleaseSeen[rock] != ref)
        {
            // Two different rocks claiming the very same animation: neither
            // may close it, but both can still have independent physical guards.
            g_ReleaseFrame[d].serial = 0;
            ambiguous = true;
        }
    }
    if (g_ReleaseSeen[rock] == ref) return;
    g_ReleaseSeen[rock] = ref;
    if (free < 0)
    {
        g_PairSkipped++;
        return;
    }
    TR_ReleaseFrame frame;
    frame.tank = tank;
    frame.uid = GetClientUserId(tank);
    frame.life = g_RockClientLife[tank];
    frame.serial = ambiguous ? 0 : serial;
    frame.rock = rock;
    frame.ref = ref;
    frame.tick = GetGameTickCount();
    frame.comparisonAt = g_ThrowComparison ? GetGameTime() : 0.0;
    frame.token = g_PairWindup[tank];
    int i = TR_PairIndex(frame.token);
    if (i)
    {
        TR_PairValidateTarget(i);
        g_Pair[i].rockRef = ref;
        g_PairWindup[tank] = 0;
    }
    g_PairRecent[tank].uid = 0;
    TR_SnapshotRelease(free, -1, tank, ref);
    g_ReleaseFrame[free] = frame;
}

void TR_ReleaseImpact(int tank, int rock, bool detonated)
{
    int ref = TR_PairRockRef(rock);
    if (!ref) return;
    int thrower = TR_BaitRockGetThrower(rock);
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        int owner = g_ReleaseFrame[d].tank;
        if (!owner || g_ReleaseFrame[d].ref != ref || g_ReleaseFrame[d].destroyed) continue;
        if ((tank > 0 && tank != owner) || (thrower > 0 && thrower != owner)
            || (tank != owner && thrower != owner)) continue;
        g_ReleaseFrame[d].impact = true;
        if (detonated) g_ReleaseFrame[d].detonated = true;
    }
}

void TR_ReleaseFinish(int d)
{
    TR_ReleaseFrame frame;
    frame = g_ReleaseFrame[d];
    int tank = frame.tank;
    int rock = frame.rock;
    int ref = TR_PairRockRef(rock);
    int age = GetGameTickCount() - frame.tick;
    bool valid = age >= 0 && age <= 2 && TR_IsTankClient(tank)
        && GetClientUserId(tank) == frame.uid && g_RockClientLife[tank] == frame.life
        && (!ref || ref == frame.ref);
    bool live = valid && !frame.destroyed && ref == frame.ref;
    int thrower = live ? TR_BaitRockGetThrower(rock) : -1;
    if (thrower > 0 && thrower != tank) valid = false;
    float pos[3], vel[3];
    bool moving;
    if (valid && live && !frame.detonated && thrower == tank && TR_BaitRockReadKinematics(rock, pos, vel))
    {
        // Both positions are entity samples. Never compare with the requested
        // spawn origin (other plugins can adjust it inside the forward).
        moving = GetVectorLength(vel) > 0.0 || (frame.sampledPos && GetVectorDistance(frame.firstPos, pos) > 1.0);
        if (!frame.sampledPos)
        {
            g_ReleaseFrame[d].firstPos = pos;
            g_ReleaseFrame[d].sampledPos = true;
        }
    }
    if (valid && live && !frame.impact && !moving && age < 2) return;

    // Retire before any side effect. A duplicate Post cannot consume this
    // attempt or a replacement even if candidate registration was skipped.
    g_ReleaseFrame[d].tank = 0;
    if (moving)
    {
        if (!g_RockGuard[rock].index)
        {
            g_GuardList[++g_GuardCount] = rock;
            g_RockGuard[rock].index = g_GuardCount;
        }
        g_RockGuard[rock].uid = frame.uid;
        g_RockGuard[rock].life = frame.life;
        g_RockGuard[rock].ref = frame.ref;
        g_RockGuard[rock].until = GetEngineTime() + TR_ROCK_SETTLE_MAX_AGE;
    }
    if (!valid || (!moving && !frame.impact) || !frame.serial || TR_BaitRockFindByRef(frame.ref) >= 0
        || frame.serial != g_ThrowReceipt[tank].serial || !TR_ConfirmedThrow(tank)
        || (g_NativeRockIntent[tank].generation && g_NativeRockIntent[tank].generation != g_ReleaseIntent[d].generation)
        || GetGameTime() - g_ThrowReceipt[tank].at > TR_ROCK_WINDUP_LIMIT)
    {
        TR_PairDrop(frame.token);
        return;
    }
    TR_TakeFirstAttempt(tank);
    g_PairRecent[tank].uid = 0;
    TR_PairFly(frame.token, rock, moving ? frame.ref : 0);
    if (live) TR_BaitRockReleased(-1, tank, rock, frame.origin, d, frame.detonated);
    TR_BaitRockCancelWindup(tank);
    g_fTankPendingActivation[tank] = 0.0;
    TR_Glow_EndNativeThrow(tank);
    // Pre and Post must share a tick. Only a proven release can start these
    // clocks. Never backdate unlock, guard lifetime or adjudication.
    float releasedAt = GetGameTime();
    if (frame.comparisonAt > 0.0 && frame.comparisonAt <= releasedAt) releasedAt = frame.comparisonAt;
    if (TR_AttackControlsActive(tank)) TR_EndRockWindup(tank, releasedAt, "真实离手", true);
    g_iTankReleaseCount[tank]++;
    g_iStatReleases++;
    g_fTankLastRelease[tank] = releasedAt;
    if (moving)
    {
        g_iTankRockLastRef[tank] = frame.ref;
        g_fTankRockReleaseClock[tank] = GetEngineTime();
    }
    if (g_bTankRockWindow[tank] || !g_bTankFirstRockDone[tank])
    {
        TR_Log("严格首石离手：Tank#%d userid=%d rock=%d，解除禁拳", tank, frame.uid, rock);
        TR_CloseRockWindow(tank, true, "同代离手且确认运动或碰撞", true);
    }
    TR_TraceEvent("投石离手 Tank=%d serial=%d ref=%d moving=%d impact=%d", tank, frame.serial, frame.ref, moving, frame.impact);
}

void TR_ReleaseConfirm(int tank, int rock, const float origin[3])
{
    if (tank <= 0)
    {
        TR_PairWorld(rock);
        return;
    }
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        if (g_ReleaseFrame[d].tank != tank || g_ReleaseFrame[d].rock != rock || g_ReleaseFrame[d].posted) continue;
        if (g_ReleaseFrame[d].tick != GetGameTickCount()) return;
        g_ReleaseFrame[d].origin = origin;
        g_ReleaseFrame[d].posted = true;
        TR_ReleaseFinish(d);
        return;
    }
}

void TR_ReleasePoll()
{
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        if (!g_ReleaseFrame[d].tank || g_ReleaseFrame[d].tick == GetGameTickCount()) continue;
        if (!g_ReleaseFrame[d].posted)
        {
            // A missing Post cannot confirm an attempt. A real moving rock
            // still needs its own retirement guard.
            g_ReleaseFrame[d].serial = 0;
            TR_PairDrop(g_ReleaseFrame[d].token);
        }
        TR_ReleaseFinish(d);
    }
}

void TR_ClearRockGuards()
{
    while (g_GuardCount > 0) TR_Unguard(g_GuardList[g_GuardCount]);
}

void TR_PairDetonate(int entity)
{
    if (entity > MaxClients && entity < sizeof(g_PairClosed) && IsValidEntity(entity))
    {
        g_PairClosed[entity] = EntIndexToEntRef(entity);
        g_ReleaseSeen[entity] = g_PairClosed[entity];
    }
    TR_PairDestroyed(entity, true);
}

void TR_PairDestroyed(int entity, bool detonated = false)
{
    if (entity <= MaxClients || entity >= sizeof(g_RockGuard)) return;
    int ref = IsValidEntity(entity) ? EntIndexToEntRef(entity) : 0;
    if (!ref || g_RockGuard[entity].ref == ref) TR_Unguard(entity);
    for (int d = 0; d < TR_PAIR_STACK; d++)
    {
        if (d < g_PairDepth && g_PairLaunch[d].entity == entity && (!ref || g_PairLaunch[d].ref == ref))
        {
            if (detonated) g_PairLaunch[d].detonated = true;
            else if (!g_PairLaunch[d].detonated) g_PairLaunch[d].failed = true;
        }
        if (g_ReleaseFrame[d].tank && g_ReleaseFrame[d].rock == entity && (!ref || g_ReleaseFrame[d].ref == ref))
        {
            if (!detonated || !g_ReleaseFrame[d].detonated) g_ReleaseFrame[d].destroyed = true;
            TR_PairDrop(g_ReleaseFrame[d].token);
        }
    }
    if (!g_PairCount) return;
    for (int i = 1; i <= TR_PAIR_CAP; i++)
        if (g_Pair[i].token && ((g_Pair[i].owner == entity && (!ref || g_Pair[i].identity == ref))
            || (g_Pair[i].rock == entity && (!ref || g_Pair[i].rockRef == ref)))) TR_PairDrop(g_Pair[i].token);
}
