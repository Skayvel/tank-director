// SPDX-License-Identifier: GPL-3.0-or-later
void Check(bool v) {
    tests++;
    if (!v){fail++;print("FAIL ");printnum(tests);}
}
int cmd(int c,int b) {
    int i,w,s,mouse[2],num=1,tick=2,seed=3;
    float vel[3],a[3];
    clockTime+=0.2;
    OnPlayerRunCmd(c,b,i,vel,a,w,s,num,tick,seed,mouse);
    return b;
}
public int main(){
    g_cvEnabled=CV(1,1);g_cvDefaultExpert=CV(2,1);g_cvFirstRock=CV(3,1);
    g_cvRockEnabled=CV(4,1);g_cvRockTypes=CV(5,15);g_cvAiAbilities=CV(6,1);
    g_cvFirstRockQuickThrow=CV(7,1);g_cvFirstRockQuickRange=CV(8,280);
    g_cvInfectedGuard=CV(9,0);g_cvRotateOldest=CV(10,1);g_cvAutoLimit=CV(11,254);
    g_cvFirstRockAllowProps=CV(12,0);g_cvTankThrowAllowRange=CV(13,250);
    Check(!TR_FirstRockEnabled());
    dedicated=true;TR306_OpenMap();Check(!writes);dedicated=false;
    localRun=false;TR306_OpenMap();Check(!writes);localRun=true;
    MaxClients=18;TR306_OpenMap();Check(!writes);MaxClients=255;
    fakeReady=false;TR306_OpenMap();Check(!writes);fakeReady=true;
    vars[1]=0;TR306_OpenMap();Check(!writes);vars[1]=1;
    vars[2]=0;TR306_OpenMap();Check(!writes);TR306_CloseMap();vars[2]=1;
    TR306_OpenMap();Check(writes==1 && StrEqual(difficulty,"Impossible"));
    TR306_OpenMap();Check(writes==1);
    TR306_CloseMap();Check(writes==2 && StrEqual(difficulty,"Normal"));
    TR306_OpenMap();TR306_ChangeDifficulty(2);Check(writes==3);
    TR306_ChangeDifficulty(1);TR306_OpenMap();Check(StrEqual(difficulty,"Easy"));
    TR306_CloseMap();Check(StrEqual(difficulty,"Easy") && !TR_FirstRockEnabled());
    TR306_OpenMap();Check(StrEqual(difficulty,"Impossible"));
    Copy(difficulty,32,"Hard");TR306_OpenMap();TR306_CloseMap();Check(StrEqual(difficulty,"Hard"));
    TR306_OpenMap();Check(TR_FirstRockEnabled());
    Check(cmd(1,1)==1);
    vars[3]=0;Check(cmd(player,1)==1);vars[3]=1;
    vars[6]=0;Check(cmd(player,1)==1);vars[6]=1;
    vars[7]=0;Check(cmd(player,1)==0);vars[7]=1;
    g_bRoundEnded=true;Check(cmd(player,1)==1);g_bRoundEnded=false;
    g_bTankStrategyOff[player]=true;Check(cmd(player,1)==1);g_bTankStrategyOff[player]=false;
    distance=800.0;Check(cmd(player,1)==0);Check(cmd(player,IN_ATTACK2)==IN_ATTACK2);
    distance=150.0;blocked=true;Check(cmd(player,1)==0);blocked=false;
    grounded=false;Check(cmd(player,1)==0);grounded=true;
    climbing=true;Check(cmd(player,1)==0);climbing=false;
    stagger=true;Check(cmd(player,1)==0);stagger=false;
    cooldown=1.0;Check(cmd(player,1)==0);cooldown=0.0;
    pending=true;Check(cmd(player,1)==0);pending=false;
    facing=0.1;Check(cmd(player,1)==0 && g_fTankQuickAlignUntil[player]>clockTime);facing=1.0;
    Check(cmd(player,1)==IN_ATTACK2 && g_bTankRockWindow[player]);
    Check(cmd(player,1)==0);Check(cmd(player,0)==IN_ATTACK2);
    TR_CloseRockWindow(player,true,"test");Check(cmd(player,1)==1 && g_iStatFirstRockSuccess==1);
    Check(cmd(player,IN_ATTACK2)==IN_ATTACK2);
    player=255;Check(cmd(player,1)==IN_ATTACK2);TR_CloseRockWindow(player,true,"test");Check(cmd(player,1)==1);
    userid++;Check(cmd(player,1)==IN_ATTACK2);
    TR306_CloseMap();Check(cmd(player,1)==1);
    HostChecks();
    print(fail==0 ? "PASS " : "FAIL ");printnum(tests);return fail;
}
