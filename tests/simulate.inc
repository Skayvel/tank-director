// SPDX-License-Identifier: GPL-3.0-or-later
// Simulated inputs only. Actual legacy and current functions are compiled separately.
#include <shell>
#pragma newdecls required
#define MAXPLAYERS 255
#define TR_VIEW_BEFORE 1
#define TR_VIEW_AFTER 2
#define TR_VIEW_NATIVE 0
#define TR_ROCK_WINDUP_LIMIT 3.25
#define Prop_Send 0
#define Prop_Data 1
#define NULL_VECTOR nullv
enum Action { Plugin_Continue, Plugin_Changed, Plugin_Handled }
float nullv[3],eye[3],deltaTime,virtualTime,speedY,rangeX,logged[3],height;
int MaxClients=255,body,pose,frameNumber,fail,total,vwrites;
bool easy,ai=true,stagger;
float cv[16];
methodmap ConVar < Handle {
    property float FloatValue {
        public get(){ return cv[view_as<int>(this)]; }
    }
    property bool BoolValue {
        public get(){ return this.FloatValue!=0.0; }
    }
    property int IntValue {
        public get(){ return RoundToNearest(this.FloatValue); }
    }
}
ConVar g_cvTankThrowForce,g_cvTankThrowLeadFactor,g_cvTankThrowLoftRate,g_cvTankThrowMaxLoft;
ConVar g_cvRockEnabled,g_cvRockTypes,g_cvRockKeepLoft,g_cvRockForceScale,g_cvRockNoTurn;
ConVar g_cvRockAfterDelay,g_cvRockView[4];
ConVar CV(int slot,float value){cv[slot]=value;return view_as<ConVar>(slot);}
int g_iTankQuickTargetUid[256],g_iTankChosenTarget[256];
float g_fQuickRockView[256][3],g_fTankQuickAlignUntil[256],g_fTankPendingActivation[256];
bool g_bQuickFirstRockThrow[256],g_bQuickRockViewInit[256];
float DegToRad(float x){return x*0.01745329252;}
float SquareRoot(float x){if(x<=0.0)return 0.0;float y=x;for(int k=0;k<28;k++)y=0.5*(y+x/y);return y;}
float Cosine(float x){float v=1.0,sum=1.0;for(int n=1;n<=11;n++){v*=-x*x/float(2*n*(2*n-1));sum+=v;}return sum;}
float Sine(float x){float v=x,sum=x;for(int n=1;n<=11;n++){v*=-x*x/float(2*n*(2*n+1));sum+=v;}return sum;}
float Tangent(float a){return Sine(a)/Cosine(a);}
float atanDeg(float y,float x){
    float a=-90.0,b=90.0;
    for (int i=0;i<23;i++){
        float mid=(a+b)/2.0;
        if(Tangent(DegToRad(mid))*x<y) a=mid;else b=mid;
    }
    return (a+b)/2.0;
}
float GetVectorLength(const float v[3]){return SquareRoot(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
void ScaleVector(float v[3],float s){for(int i=0;i<3;i++)v[i]*=s;}
void MakeVectorFromPoints(const float a[3],const float b[3],float v[3]){for(int i=0;i<3;i++)v[i]=b[i]-a[i];}
float GetVectorDistance(const float a[3],const float b[3]){float v[3];MakeVectorFromPoints(a,b,v);return GetVectorLength(v);}
void GetVectorAngles(const float v[3],float angles[3]){
    logged=v;
    angles[1]=atanDeg(v[1],v[0]);angles[0]=atanDeg(-v[2],SquareRoot(v[0]*v[0]+v[1]*v[1]));
}
void GetClientAbsOrigin(int c,float v[3]){v[0]=rangeX;v[1]=0.0;v[2]=height;}
void GetClientMins(int c,float v[3]){v[0]=-16.0;v[1]=-16.0;v[2]=0.0;}
void GetClientMaxs(int c,float v[3]){v[0]=16.0;v[1]=16.0;v[2]=72.0;}
void GetClientEyePosition(int c,float v[3]){v[0]=0.0;v[1]=0.0;v[2]=64.0;}
void GetClientEyeAngles(int c,float v[3]){v=eye;}
bool HasEntProp(int c,int p,const char[] s){return true;}
int GetEntProp(int c,int p,const char[] s){return pose;}
void GetEntPropVector(int c,int p,const char[] s,float v[3]){v[0]=0.0;v[1]=speedY;v[2]=123.0;}
int GetClientOfUserId(int uid){return uid==101?1:0;}
void TR_GetDifficulty(char[] dst,int n){dst[0]=easy?'E':'I';dst[1]=0;}
bool StrEqual(const char[] a,const char[] b,bool exact){return a[0]==b[0];}
void TeleportEntity(int c,float p[3],float v[3],float m[3]){eye=v;vwrites++;}
int GetGameTickCount(){return frameNumber;}
float GetTickInterval(){return deltaTime;}
float GetGameTime(){return virtualTime;}
bool TR_IsTankClient(int c){return c==body;}
bool TR_IsSurvivor(int c){return c==1;}
bool TR_IsAiTank(int c){return ai && c==body;}
bool TR_FeatureEnabled(){return true;}
bool g_bRoundEnded;
bool TR_IsTankStaggering(int c){return stagger;}
bool TR_FirstRockPending(int c,float t){return true;}
int TR_FindNearestQuickThrowTarget(int c,float &d){d=rangeX;return 1;}
bool TR_Tracing(){return false;}
float TR_NearestSurvivorDistance(const float v[3],int &c){return rangeX;}
void TR_Log(const char[] s,any ...){}
void TR_TraceEvent(const char[] s,any ...){}
void TR_LogEvent(const char[] s,any ...){}
void TR_ReleaseCapture(int c,int r){}
void TR_LogNativeRockReleasePose(int c,int r,const float a[3]){}
void TR_EnsureRockPostThinkHook(int c){}
void TR_PairCancelNative(int c){}
void TR_BaitRockCancelWindup(int c){}
void TR_Glow_EndNativeThrow(int c){}
void TR_ClearQuickFirstRockThrow(int c){g_bQuickFirstRockThrow[c]=false;g_bQuickRockViewInit[c]=false;}
void TR_OnRockCancelled(int c,const char[] reason){TR_EndRockWindup(c,virtualTime,reason);}
void Check(bool ok){total++;if(!ok){print("FAIL ");printnum(total);fail++;}}
void Dump3(const float v[3]){for(int j=0;j<3;j++)printnum(view_as<int>(v[j]));}
