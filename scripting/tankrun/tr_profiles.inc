// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors
// Volatile overlay. No snapshots of settings, no writes to engine timers.
enum TR_Profile
{
    TRP_NONE,
    TRP_ROCK,
    TRP_MELEE
}

enum struct TR_ProfileBinding
{
    TR_Profile kind;
    int serial;
    int userid;
    int life;
    int trackedLife;
    int epoch;
    float release;
    float deadline;
}

TR_ProfileBinding g_Profile[MAXPLAYERS + 1];
int g_ProfileEpoch;
int g_ProfileRevision[MAXPLAYERS + 1];
int g_ProfileMenuRevision[MAXPLAYERS + 1];
int g_ProfileMenuLife[MAXPLAYERS + 1];
float g_ProfilePriorRelease[MAXPLAYERS + 1];

void TR_ProfileClear(int tank)
{
    TR_ProfileBinding empty;
    g_Profile[tank] = empty;
    g_ProfileRevision[tank]++;
}

void TR_ProfileNewLife(int tank)
{
    TR_ProfileClear(tank);
    // Replacement events can retain the tracked client and its telemetry.
    g_ProfilePriorRelease[tank] = g_fTankLastRelease[tank];
}

bool TR_ProfileEligible(int tank)
{
    return !g_bMapEnding && TR_AttackControlsActive(tank) && g_bTankTracked[tank]
        && g_RockClientLife[tank] > 0 && g_iTankLifeGen[tank] > 0
        && g_iTankUserId[tank] == GetClientUserId(tank);
}

TR_Profile TR_ProfileBound(int tank)
{
    if (tank < 1 || tank > MaxClients || g_Profile[tank].kind == TRP_NONE) return TRP_NONE;
    if (!TR_ProfileEligible(tank) || g_Profile[tank].epoch != g_ProfileEpoch
        || g_Profile[tank].trackedLife != g_iTankLifeGen[tank]
        || g_Profile[tank].life != g_RockClientLife[tank]
        || g_Profile[tank].serial != GetClientSerial(tank)
        || g_Profile[tank].userid != GetClientUserId(tank)) return TRP_NONE;
    return g_Profile[tank].kind;
}

bool TR_ProfileWaitFirst(int tank)
{
    return TR_FirstRockEnabled() && !g_bTankStrategyOff[tank]
        && (!g_bTankFirstRockDone[tank] || g_bTankRockWindow[tank]);
}

bool TR_ProfileRockAllowed()
{
    return g_cvRockEnabled.BoolValue && g_cvRockTypes.IntValue != 0
        && (g_cvAiAbilities == null || g_cvAiAbilities.BoolValue);
}

bool TR_ProfileClawAllowed(int tank)
{
    return (g_cvClawTypes[0].IntValue & TR_CLAW_ALL) != 0 && !g_cvClawBlock.BoolValue
        && g_cvClawScale.FloatValue > 0.0 && !TR_BaitRockIsPunchLocked(tank);
}

TR_Profile TR_ProfileActive(int tank)
{
    if (g_ThrowComparison) return TRP_NONE;
    TR_Profile kind = TR_ProfileBound(tank);
    if (kind == TRP_NONE || TR_ProfileWaitFirst(tank)) return TRP_NONE;
    if (kind == TRP_ROCK && !TR_ProfileRockAllowed()) return TRP_NONE;
    if (kind == TRP_MELEE && !TR_ProfileClawAllowed(tank)) return TRP_NONE;
    return kind;
}

TR_TargetMode TR_ProfileTarget(int tank)
{
    TR_TargetMode mode = view_as<TR_TargetMode>(g_cvTargetMode.IntValue);
    if (mode != TRT_NATIVE) return mode;
    switch (TR_ProfileActive(tank))
    {
        case TRP_ROCK: return TRT_FARTHEST;
        case TRP_MELEE: return TRT_NEAREST;
    }
    return mode;
}

bool TR_ProfileTimer(int tank, int expected, float &ready)
{
    if (!HasEntProp(tank, Prop_Send, "m_customAbility")) return false;
    int ability = GetEntPropEnt(tank, Prop_Send, "m_customAbility");
    if (ability <= MaxClients || (expected && ability != expected) || !IsValidEntity(ability)
        || !HasEntProp(ability, Prop_Send, "m_nextActivationTimer")) return false;
    ready = GetEntPropFloat(ability, Prop_Send, "m_nextActivationTimer", 1);
    return ready >= 0.0 && ready <= TR_NUMERIC_MAX;
}

// At most two seconds from observed readiness. Missing, invalid or future
// timestamps yield to the engine. Never rebase the deadline on a retry.
bool TR_ProfileDelay(int tank, int ability, float now)
{
    if (TR_ProfileActive(tank) != TRP_MELEE || !TR_ProfileRockAllowed()
        || !g_bTankFirstRockDone[tank] || g_bTankRockWindow[tank]
        || TR_IsTankThrowPending(tank) || TR_InRockPhase(tank, now)) return false;
    float last = g_fTankLastRelease[tank];
    float ready;
    if (!(last > 0.0 && last <= now) || last == g_ProfilePriorRelease[tank]
        || ability <= MaxClients || !TR_ProfileTimer(tank, ability, ready) || ready > now) return false;
    if (ready < last) ready = last;
    if (now >= ready + 2.0 || (g_Profile[tank].release == last && now >= g_Profile[tank].deadline)
        || TR_IsTankStaggering(tank) || TR_RockTraversalBusy(tank, now)) return false;

    float range = g_cvClawRange[0].FloatValue;
    if (range <= 0.0 || range > 130.0) range = 130.0;
    for (int i = 1; i <= MaxClients; i++)
    {
        if (!TR_IsSurvivor(i) || TR_IsSurvivorIncapOrPinned(i)
            || !TR_ClawWithinRange(tank, i, range)) continue;
        float start[3], end[3];
        GetClientEyePosition(tank, start);
        GetClientEyePosition(i, end);
        if (!TR_HasLineOfSight(tank, i, start, end)) continue;
        if (g_Profile[tank].release != last)
        {
            g_Profile[tank].release = last;
            g_Profile[tank].deadline = ready + 2.0;
        }
        return true;
    }
    return false;
}
