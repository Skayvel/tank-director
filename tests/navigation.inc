// SPDX-License-Identifier: GPL-3.0-or-later
#include <shell>
#pragma newdecls required
#define MAXPLAYERS 255
#define TR_PEND_GOAL 6
#define TR_PEND_PARAM 1
#define TR_PEND_PRESET 2
#define TR_PEND_TANKHP 3
#define TR_PEND_RENAME 4
enum MenuAction { MenuAction_Select, MenuAction_Cancel, MenuAction_End }
enum TR_FileKind { TR_SETTINGS, TR_ORIGINALS, TR_PRESET }
enum { TRK_PLUGIN, TRK_ENGINE, TRK_VSCRIPT, SEC_ROCK }
methodmap Menu < Handle {}
Menu g_EditMenu[256];
int g_MenuLife[256], g_iParamCount=5, g_Owner[]={1,2,3,1,2};
int g_iParamKind[]={TRK_PLUGIN,TRK_ENGINE,TRK_PLUGIN,TRK_VSCRIPT,TRK_ENGINE};
int g_iParamSection[]={0,0,0,0,SEC_ROCK};
Handle g_ParamCVar[5];
int g_SlotDraft[256],g_GoalDraft[256],g_EditGeneration[256],g_ColdSlots=255,g_SettingsGeneration;
int g_SavedGoal=254, MaxClients=255;
enum struct CV
{
    int IntValue;
}
CV g_cvAutoLimit;
enum struct Target
{
    int slot;
    void Capture(int tank) { this.slot=tank; }
}
Target g_MenuTarget[256];
int tests,fail,opens,writes,callbackId,inputKind,last;
bool access=true,current=true,saveOk=true,canWrite=true;
void Check(bool test)
{
    tests++;
    if(!test){fail++;print("FAIL ");printnum(tests);}
}
bool TR_GroupAccess(int c,int group){return access;}
bool TR251_Admin(int c){return access;}
bool TR_ViewWrite(int c){return canWrite;}
bool TR_CurrentMenu(int c,Menu m){return m==g_EditMenu[c];}
bool TR_TargetCurrent(int c){return current;}
bool TR_CanTargetTank(int c,int arg){return current;}
int GetClientSerial(int arg){return 1;}
int TR_FindBirthOrderedTank(bool newest){return 37;}
void TR_Chat(int c,const char[] s,any ...){}
void Format(char[] dest,int size,const char[] fmt,any ...){dest[0]=0;}
bool TR_BeginInput(int c,int kind,int arg){inputKind=kind;return true;}
void TR_CancelInput(int c){inputKind=0;}
int TR_FindParamByName(const char[] key){return 1;}
bool TR_ParamWrite(int idx,float value){g_cvAutoLimit.IntValue=RoundToNearest(value);return true;}
bool TR251_Save(int total,int goal){
    if(!saveOk)return false;
    g_SavedGoal=goal;g_SettingsGeneration++;return true;
}
int strlen(const char[] s){int n;while(s[n])n++;return n;}
void strcopy(char[] out,int size,const char[] s){
    int n;
    while(n<size-1 && s[n]){out[n]=s[n];n++;}
    out[n]=0;
}
int strncmp(const char[] a,const char[] b,int size,bool exact){
    for(int i=0;i<size;i++)if(a[i]!=b[i])return 1;
    return 0;
}
