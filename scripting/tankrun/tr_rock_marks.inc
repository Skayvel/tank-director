// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Tank Director contributors

#define TR_MARK_PERIOD 0.20
#define TR_MARK_LIFE 0.20
#define TR_MARK_REUSE 0.30
#define TR_MARK_PALETTE 6

// A single lease per throw, shared across all recipients. Slot zero is
// reserved for a neutral, unpaired outline when every color is in use.
int g_MarkToken[TR_MARK_PALETTE+1];
float g_MarkReuseAt[TR_MARK_PALETTE+1];
int g_MarkColors[TR_MARK_PALETTE+1][4] = {
    {190, 190, 190, 255},
    {30, 230, 255, 255}, {255, 190, 25, 255}, {255, 60, 225, 255},
    {60, 255, 70, 255}, {255, 75, 50, 255}, {145, 110, 255, 255}
};
TR_GlowSnapshot g_FlightSnap[TR_PAIR_CAP+1];

bool TR_PairHasMaterial()
{
    return g_PairBeam > 0;
}

void TR_MarkStart()
{
    CreateTimer(TR_MARK_PERIOD, TR_MarkTimer, 0, TIMER_REPEAT);
}

void TR_PairMapStart()
{
    for (int k = 1; k <= TR_MARK_PALETTE; k++)
    {
        g_MarkToken[k] = 0;
        g_MarkReuseAt[k] = 0.0;
    }
    for (int e = 0; e < sizeof(g_PairClosed); e++)
    {
        g_PairClosed[e] = 0;
        g_ReleaseSeen[e] = 0;
    }
    g_PairBeam = 0;
    char materials[][] = {"materials/sprites/laserbeam.vmt", "materials/sprites/physbeam.vmt"};
    for (int i = 0; i < sizeof(materials); i++)
    {
        if (!FileExists(materials[i], true)) continue;
        g_PairBeam = PrecacheModel(materials[i], true);
        if (g_PairBeam > 0) return;
    }
    TR_Log("投石视觉：无内置光束材质，停用辅助短标");
}

void TR_MarkAcquire(int i, float now)
{
    if (g_Pair[i].mark) return;
    for (int c = 1; c <= TR_MARK_PALETTE; c++)
    {
        if (g_MarkToken[c] || now < g_MarkReuseAt[c]) continue;
        g_MarkToken[c] = g_Pair[i].token;
        g_Pair[i].mark = c;
        return;
    }
}

void TR_FlightRelease(int i)
{
    int rock = g_Pair[i].rock;
    if (g_FlightSnap[i].captured && rock && g_FlightSnap[i].entRef == g_Pair[i].rockRef
        && TR_PairRockRef(rock) == g_FlightSnap[i].entRef)
        TR_Glow_Yield(g_FlightSnap[i], rock);
    TR_GlowSnapshot empty;
    g_FlightSnap[i] = empty;
    g_Pair[i].materialOnly = false;
}

void TR_MarkDrop(int i)
{
    TR_FlightRelease(i);
    int c = g_Pair[i].mark;
    g_Pair[i].mark = 0;
    if (c && g_MarkToken[c] == g_Pair[i].token)
    {
        g_MarkToken[c] = 0;
        g_MarkReuseAt[c] = GetGameTime() + TR_MARK_REUSE;
    }
}

// No player health/team gates here. The projectile itself must expose the
// properties. A successful server readback says nothing about client shaders.
void TR_FlightApply(int i)
{
    int rock = g_Pair[i].rock;
    if (!rock || !g_cvRockGlow.BoolValue || g_FlightSnap[i].yielded || g_Pair[i].materialOnly) return;
    if (TR_PairRockRef(rock) != g_Pair[i].rockRef) return;
    if (!HasEntProp(rock, Prop_Send, "m_iGlowType")
        || !HasEntProp(rock, Prop_Send, "m_glowColorOverride")
        || !HasEntProp(rock, Prop_Send, "m_nGlowRange"))
    {
        TR_FlightRelease(i);
        g_Pair[i].materialOnly = true;
        g_FlightMissing++;
        return;
    }
    bool fresh = !g_FlightSnap[i].captured;
    TR_Glow_EnsureSnapshot(g_FlightSnap[i], rock);
    if (fresh && (g_FlightSnap[i].origType || g_FlightSnap[i].origColor || g_FlightSnap[i].origFlashing))
    {
        g_FlightSnap[i].yielded = true;
        g_FlightYielded++;
        return;
    }
    int c = g_Pair[i].mark;
    int rgb = TR_GLOW_RGB(g_MarkColors[c][0], g_MarkColors[c][1], g_MarkColors[c][2]);
    TR_Glow_ApplyProps(g_FlightSnap[i], rock, TR_GLOW_TYPE_CONSTANT, rgb, 0, 0, 0);
    if (g_FlightSnap[i].yielded || !TR_Glow_MatchesLast(g_FlightSnap[i], rock))
    {
        TR_Glow_Yield(g_FlightSnap[i], rock);
        g_FlightYielded++;
    }
    else if (fresh) g_FlightApplied++;
}

// Do not mutate sendprops inside either launch stack. A very short flight
// may have ended before this callback. Never infer a replacement by index.
public void TR_FlightFrame(int token)
{
    int i = TR_PairIndex(token);
    if (!i || !TR_PairEnabled() || !g_cvRockGlow.BoolValue || !TR_PairOwner(i)
        || GetGameTime() > g_Pair[i].until) return;
    TR_MarkAcquire(i, GetGameTime());
    TR_FlightApply(i);
}

// These short strokes are sampled positions, not outlines. Use the same
// screen-relative slant on all three endpoints, offset concurrent throws.
// For one's own lock, place the target stroke below the crosshair.
void TR_MarkBeam(int viewer, int entity, int c, float height, const float right[3], const float ahead[3], const float up[3])
{
    float base[3], tip[3];
    bool personal = entity == viewer;
    float scale = personal ? 0.10 : 1.0;
    if (personal) GetClientEyePosition(viewer, base);
    else
    {
        GetEntPropVector(entity, Prop_Data, "m_vecAbsOrigin", base);
        base[2] += height;
    }
    // Keep the same six lanes and slopes, sorted by slope so strokes
    // sharing a carrier cannot cross (left to right: 1,4,2,5,3,6).
    float slope = float((c - 1) % 3 - 1);
    float offset = slope * 20.0 + (c > 3 ? 5.0 : -5.0);
    float lean = slope * 15.0;
    for (int axis = 0; axis < 3; axis++)
    {
        if (personal) base[axis] += ahead[axis] * 60.0 - up[axis] * 14.0;
        base[axis] += right[axis] * offset * scale;
        tip[axis] = base[axis] + (up[axis] * 22.0 + right[axis] * lean) * scale;
    }
    TE_SetupBeamPoints(base, tip, g_PairBeam, 0, 0, 0, TR_MARK_LIFE, 3.0 * scale, 5.0 * scale, 0, 0.0, g_MarkColors[c], 0);
    TE_SendToClient(viewer);
}

// TE hooks run synchronously. Recheck identities between sends, including
// when a slot changes without an intervening display timer.
bool TR_MarkCurrent(int viewer, int uid, int c, int i, int token, int rock)
{
    return IsClientInGame(viewer) && !IsClientInKickQueue(viewer) && GetClientUserId(viewer) == uid
        && g_MarkToken[c] == token && g_Pair[i].token == token && TR_PairOwner(i)
        && g_Pair[i].rock == rock && (rock ? TR_PairRockRef(rock) == g_Pair[i].rockRef : !g_Pair[i].rockRef);
}

void TR_MarkViewer(int viewer)
{
    int uid = GetClientUserId(viewer);
    float look[3], right[3], ahead[3], up[3];
    GetClientEyeAngles(viewer, look);
    GetAngleVectors(look, ahead, right, up);
    for (int c = 1; c <= TR_MARK_PALETTE; c++)
    {
        int token = g_MarkToken[c];
        int i = TR_PairIndex(token);
        if (!i) continue;
        int rock = g_Pair[i].rock;
        if (!TR_MarkCurrent(viewer, uid, c, i, token, rock)) continue;
        bool pair = g_cvRockPairing.BoolValue;
        if (!pair && !g_Pair[i].materialOnly) continue;
        if (pair)
        {
            TR_MarkBeam(viewer, g_Pair[i].owner, c, 100.0, right, ahead, up);
            if (!g_cvRockPairing.BoolValue || !TR_MarkCurrent(viewer, uid, c, i, token, rock)) continue;
            TR_PairValidateTarget(i);
            if (g_Pair[i].target) TR_MarkBeam(viewer, g_Pair[i].target, c, rock ? 8.0 : 82.0, right, ahead, up);
        }
        if (!rock || (pair && !g_cvRockPairing.BoolValue)
            || !TR_MarkCurrent(viewer, uid, c, i, token, rock)) continue;
        TR_MarkBeam(viewer, rock, c, 14.0, right, ahead, up);
        if (pair && g_cvRockPairing.BoolValue && TR_MarkCurrent(viewer, uid, c, i, token, rock))
        {
            // Both endpoints use actual entities. An auxiliary tether only.
            TE_SetupBeamLaser(g_Pair[i].owner, rock, g_PairBeam, 0, 0, 0, TR_MARK_LIFE, 1.0, 1.0, 0, 0.0, g_MarkColors[c], 0);
            TE_SendToClient(viewer);
        }
    }
}

public Action TR_MarkTimer(Handle timer)
{
    TR_PairFrame();
    return Plugin_Continue;
}

void TR_PairFrame()
{
    if (!g_PairCount) return;
    float now = GetGameTime();
    // The repeating timer already sets the cadence. A callback one tick
    // late must not suppress the next on-time refresh.
    if (now + GetTickInterval() + 0.001 < g_PairNext) return;
    g_PairNext = now + TR_MARK_PERIOD;
    if (!TR_PairEnabled())
    {
        TR_PairClear();
        return;
    }
    bool show;
    for (int i = 1; i <= TR_PAIR_CAP; i++)
    {
        if (!g_Pair[i].token) continue;
        int rock = g_Pair[i].rock;
        if (!rock && g_Pair[i].rockRef && TR_ReleaseInProgress(g_Pair[i].rockRef)) continue;
        int owner = g_Pair[i].owner;
        int slot = g_Pair[i].replica;
        if (now > g_Pair[i].until || !TR_PairOwner(i)
            || (rock && TR_PairRockRef(rock) != g_Pair[i].rockRef)
            || (!rock && (slot < 0 ? (g_PairWindup[owner] != g_Pair[i].token || TR_IsTankStaggering(owner))
                : (g_TCCombat[slot].pairToken != g_Pair[i].token || g_TCCombat[slot].attack != TC_ATTACK_ROCK
                    || g_TCCombat[slot].applied))))
        {
            TR_PairDrop(g_Pair[i].token);
            continue;
        }
        TR_PairValidateTarget(i);
        if (rock || g_cvRockPairing.BoolValue) TR_MarkAcquire(i, now);
        if (rock) TR_FlightApply(i);
        if (g_Pair[i].mark && (g_cvRockPairing.BoolValue || g_Pair[i].materialOnly)) show = true;
    }
    if (!show || g_PairBeam <= 0) return;
    for (int v = 1; v <= MaxClients; v++)
        if (IsClientInGame(v) && !IsFakeClient(v) && !IsClientInKickQueue(v)) TR_MarkViewer(v);
}
