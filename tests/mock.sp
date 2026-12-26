int g_TR306Releases;
// SPDX-License-Identifier: GPL-3.0-or-later
#include <shell>
#pragma newdecls required
#define IN_ATTACK 1
#define IN_ATTACK2 2048
#define FL_ONGROUND 1
#define MOVETYPE_LADDER 9
#define Prop_Send 0
#define NULL_VECTOR mockVec
enum Action { Plugin_Continue, Plugin_Changed, Plugin_Handled }
float mockVec[3], clockTime = 1.0, cooldown, distance = 140.0, facing = 1.0;
int MaxClients = 255, player = 37, writes, tests, fail, userid = 111;
bool fakeReady = true, localRun = true, dedicated, grounded = true, blocked, climbing, stagger, pending, g_bRoundEnded;
char difficulty[32] = "Normal";
void Copy(char[] dest,int size,const char[] source) {
    int i;
    while (source[i] && i<size-1) {dest[i]=source[i];i++;}
    dest[i]=0;
}
bool StrEqual(const char[] a,const char[] b,bool exact=true) {
    int i;
    while (a[i] && a[i]==b[i]) i++;
    return a[i]==b[i];
}
int vars[16];
methodmap ConVar < Handle {
    property bool BoolValue {
        public get() {return vars[view_as<int>(this)]!=0;}
    }
    property float FloatValue {
        public get() {return float(vars[view_as<int>(this)]);}
    }
    property int IntValue {
        public get() {return vars[view_as<int>(this)];}
    }
    public void SetString(const char[] s) {Copy(difficulty,32,s);writes++;}
    public void GetString(char[] s,int n) {Copy(s,n,difficulty);}
}
ConVar g_cvDefaultExpert,g_cvFirstRock,g_cvRockEnabled,g_cvRockTypes,g_cvAiAbilities,g_cvFirstRockQuickThrow;
ConVar g_cvFirstRockQuickRange,g_cvInfectedGuard,g_cvRotateOldest,g_cvAutoLimit,g_cvEnabled,g_cvFirstRockAllowProps,g_cvTankThrowAllowRange;
ConVar CV(int i,int initial) {vars[i]=initial;return view_as<ConVar>(i);}
ConVar FindConVar(const char[] name) {return StrEqual(name,"z_difficulty") ? view_as<ConVar>(15) : null;}
void TR_GetDifficulty(char[] s,int n){ Copy(s,n,difficulty); }

bool TR_IsTankRunMode(){return localRun;}
bool IsDedicatedServer(){return dedicated;}

void TR_Audit(const char[] fmt,any ...){}
void TR_TraceEvent(const char[] fmt,any ...){}
void TR_Chat(int c,const char[] fmt,any ...){}
bool g_bTankFirstRockDone[256],g_bTankStrategyOff[256],g_bQuickFirstRockThrow[256],g_bTankTracked[256];
bool g_bTankQuickPulseOff[256],g_bTankFirstContact[256],g_bTankRockWindow[256];
int g_iTankUserId[256],g_iTankCachedQuickTarget[256],g_iTankQuickTargetUid[256],g_iStatQuickFirstRock,g_iStatFirstRockSuccess;
float g_fTankNextQuickLoS[256],g_fTankQuickAlignUntil[256],g_fTankQuickAllowBandSince[256],g_fTankQuickInjectedAt[256];
float g_fTankFirstContactTime[256],g_fTankNextQuickThrowLog[256],g_fTankRockDeadline[256],g_fTankRockHardDeadline[256];
float g_fTankRockAbsoluteDeadline[256],g_fTankRockPausedAt[256],g_fTankTraversalPunchUntil[256],g_fTankPendingActivation[256];
enum struct Rec {
    bool first;
}
Rec g_ThrowReceipt[256];
float GetGameTime(){return clockTime;}
float GetEngineTime(){return clockTime;}
int GetClientUserId(int c){return c==1 ? 77 : userid;}
bool TR_IsAiTank(int t){return t==player;}
bool TR_IsSurvivor(int c){return c==1;}
bool TR_StockThrows(){return true;}
void TR_TrackTank(int t,const char[] reason){g_bTankTracked[t]=true;g_iTankUserId[t]=userid;g_bTankFirstRockDone[t]=false;}
void TR_UpdateFirstRockWindow(int t,float time){}
bool TR_HasSurvivorInClawDanger(int t,float radius){return distance<=radius;}
bool TR_IsTankThrowPending(int t){return pending;}
int GetEntityFlags(int t){return grounded?1:0;}
int GetEntityMoveType(int t){return climbing?9:0;}
bool HasEntProp(int t,int k,const char[] s){return false;}
int GetEntPropEnt(int t,int k,const char[] s){return 1;}
bool TR_IsTankStaggering(int t){return stagger;}
bool TR_IsTankClimbOrJumpActivity(int t){return climbing;}
float TR_GetThrowAbilityCooldownRemaining(int t,float time){return cooldown;}
void GetClientAbsOrigin(int c,float x[3]){x[0]=c==1 ? distance : 0.0;}
float GetVectorDistance(const float x[3],const float y[3]){return distance;}
int TR_FindNearestQuickThrowTarget(int t,float &d){d=distance;return 1;}
void GetClientEyePosition(int c,float x[3]){GetClientAbsOrigin(c,x);}
bool TR_HasLineOfSight(int t,int c,float a[3],float b[3]){return !blocked;}
void GetClientEyeAngles(int t,float a[3]){a[1]=0.0;}
void GetAngleVectors(float a[3],float b[3],float c[3],float d[3]){b[0]=1.0;}
void MakeVectorFromPoints(float a[3],float b[3],float c[3]){c[0]=distance;}
float NormalizeVector(float x[3],float y[3]){return distance;}
float GetVectorDotProduct(float a[3],float b[3]){return facing;}
bool TR_ComputeNativeEquivalentRockAim(int t,int c,float a[3]){return false;}
void TR_StartRockWindow(int t,const char[] s){g_bTankRockWindow[t]=true;}
void TR_UpdateQuickFirstRockAimPre(int t,float time,float v[3]){}
void TR_ClearQuickFirstRockState(int t){g_bQuickFirstRockThrow[t]=false;}
void HS_OnPlayerRunCmd(int c,int &b,int &imp,float a[3]){}
void TR_EnsureRockPostThinkHook(int c){}
bool TR_ControlRockCmd(int c,float t,float m[3],float a[3]){return false;}
void TR_UpdateFirstContact(int c,bool e){}
bool TR_BaitRockIsPunchLocked(int c){return false;}
void TR_Bait_CancelPendingOnPunchLock(int c){}
bool TR_ClawPolicyBlocks(int c,float t){return false;}
void TR_BaitRockNotePunchBlocked(int c,const char[] s){}
void TR_LogBlockedFirstRockClaw(int c,const char[] s){}
