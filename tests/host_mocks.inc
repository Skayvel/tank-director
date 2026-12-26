// SPDX-License-Identifier: GPL-3.0-or-later
#define ADMFLAG_CONFIG 128
ConVar g_cvPublicReadonly;
bool g_TR251Active=true, g_bMapEnding, g_bSessionReady=true, gameIn=true, kick, fake, authorized=true;
int g_TR251Actual=255, cap=255, mockSerial=1, reverse=1, firstMenu, secondMenu, thirdMenu, notify;
float engineStep=0.01;
char addrLocal[32]="127.0.0.1";
int TR263_CurrentCapacity(){return fakeReady?cap:0;}
float GetTickInterval(){return engineStep;}
bool IsClientInGame(int c){return gameIn;}
bool IsFakeClient(int c){return fake;}
bool IsClientInKickQueue(int c){return kick;}
int GetClientSerial(int c){return mockSerial;}
int GetClientOfUserId(int i){return reverse;}
int GetClientFromSerial(int s){return reverse;}
bool GetClientIP(int c,char[] dest,int len,bool remove){Copy(dest,len,addrLocal);return true;}
bool CheckCommandAccess(int c,const char[] name,int flags){return authorized;}
void TR_Reply(int c,const char[] fmt,any ...){notify++;}
enum struct View
{
    int group;
}
View g_View[256];
void TR_OpenGroup(int c,int group)
{
    if(!TR_GroupAccess(c, group))return;
    g_View[c].group = group;
    if (group == 1) firstMenu++;
    if (group == 2) secondMenu++;
    if (group == 3) thirdMenu++;
}
