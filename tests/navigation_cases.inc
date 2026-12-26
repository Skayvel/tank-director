// SPDX-License-Identifier: GPL-3.0-or-later
// 保留生成的路由、回调和目标更新。替换框架绘制、文件与实体操作。
void TR_Header(int c,const char[] name,int width){g_View[c].width=width;}
void TR_Row(int c,int op,const char[] label,int arg=0){
    int n=g_View[c].total++-g_View[c].offset;
    if(n<0||n>=g_View[c].width)return;
    g_View[c].action[n]=op;g_View[c].arg[n]=arg;
    if(op==A_Go)Check(TR_PageGroup(arg)==g_View[c].group);
}
void TR_List(int c,bool monitor){for(int i=1;i<255;i++)TR_Row(c,A_Select,"AI",i);}
void TR_Render(int c){
    opens++;
    g_EditMenu[c]=view_as<Menu>(++callbackId);
    for(int i=0;i<10;i++)g_View[c].action[i]=A_none;
    if(g_View[c].confirm){
        g_View[c].action[0]=A_Reject;g_View[c].action[1]=A_Accept;
    } else {
        g_View[c].total=0;
        TR_BuildPage(c,g_View[c].page);
        if(g_View[c].offset || g_View[c].depth)g_View[c].action[7]=A_Prev;
        if(g_View[c].offset+g_View[c].width<g_View[c].total)g_View[c].action[8]=A_Next;
    }
    g_View[c].action[9]=A_Exit;
}
void TR_Execute(int c,Menu m,int op,int arg){
    if(op==A_Go)TR_Enter(c,arg);
    else if(op==A_Prev)TR_Back(c);
    else if(op==A_Next)g_View[c].offset+=g_View[c].width;
    else if(op==A_Commit || op==A_Revert || op==A_Persist)TR_GoalAction(c,op);
    else if(!TR_ReadAction(op)){last=op;writes++;}
}
void key(int k){TR_MenuCallback(g_EditMenu[1],MenuAction_Select,1,(k+9)%10);}
public int main()
{
    g_cvAutoLimit.IntValue=254;
    for(int p=1;p<=M3_seats;p++){
        int group=TR_PageGroup(p);
        Check(group>=1 && group<=3);
        TR_OpenGroup(1,group);
        TR_Enter(1,p);
        TR_Render(1);
        Check(g_View[1].total>0 && g_View[1].width<=7);
        int limit=80;
        while(g_View[1].action[8]==A_Next && --limit)key(9);
        Check(limit>0 && g_View[1].offset<g_View[1].total);
        while(g_View[1].offset>0 && --limit>-80)key(8);
        Check(g_View[1].offset==0);
        key(8);Check(g_View[1].depth==0 && g_View[1].action[7]==A_none);
        key(0);Check(g_EditMenu[1]==null);
    }
    TR_OpenGroup(1,1);key(1);key(4);Check(last==A_Spawn && writes==1);
    key(8);key(2);key(5);Check(g_View[1].confirm==A_Clear && writes==1);
    key(1);Check(!g_View[1].confirm && writes==1);
    key(5);canWrite=false;key(2);Check(writes==1);canWrite=true;
    Menu stale=g_EditMenu[1];
    TR_OpenGroup(1,2);TR_MenuCallback(stale,MenuAction_Select,1,1);
    Check(writes==1 && g_View[1].page==M2_home);
    key(9);key(2);Check(g_View[1].page==M2_death);
    key(8);Check(g_View[1].page==M2_home && g_View[1].offset==5);
    key(8);key(1);key(1);Check(last==A_Toggle && writes==2);
    TR_OpenGroup(1,1);key(2);key(5);key(2);Check(last==A_Clear && writes==3);
    TR_Enter(1,M2_target);Check(g_View[1].page==M1_live);
    TR_OpenGroup(1,3);key(2);Check(inputKind==TR_PEND_GOAL);
    TR_OpenGroup(1,2);Check(inputKind==0);
    TR_OpenGroup(1,3);
    g_GoalDraft[1]=8;key(4);Check(g_SavedGoal==8 && g_cvAutoLimit.IntValue==254);
    g_GoalDraft[1]=17;key(3);Check(g_SavedGoal==8 && g_cvAutoLimit.IntValue==17);
    key(5);Check(g_GoalDraft[1]==8 && g_cvAutoLimit.IntValue==17);
    saveOk=false;g_GoalDraft[1]=9;key(4);Check(g_SavedGoal==8);
    g_SettingsGeneration++;key(3);Check(g_cvAutoLimit.IntValue==17 && g_GoalDraft[1]==17);
    g_GoalDraft[1]=255;key(3);Check(g_cvAutoLimit.IntValue==17);
    Check(TR251_Integer("0",0,254)==0 && TR251_Integer("254",0,254)==254);
    Check(TR251_Integer("255",0,254)<0 && TR251_Integer("00",0,254)<0);
    Check(TR251_Integer(" +1",0,254)<0 && TR251_Integer("８",0,254)<0);
    Check(TR251_Integer("-1",0,254)<0 && TR251_Integer("1.0",0,254)<0);
    int total,goal;
    Check(TR251_ParseSaved("TR251 255 254\n",255,total,goal) && total==255 && goal==254);
    Check(!TR251_ParseSaved("TR251 255 255",255,total,goal));
    Check(!TR251_ParseSaved("TR251 255 12",32,total,goal));
    Check(TR251_ParseSaved("TR251 8 0",8,total,goal));
    Check(!TR251_ParseSaved("TR251 8 08",8,total,goal));
    Check(!TR251_ParseSaved("TR251 8 2 extra",8,total,goal));
    for(int i=0;i<5;i++)g_ParamCVar[i]=view_as<Handle>(1);
    for(int group=1;group<=3;group++)for(int i=0;i<5;i++){
        Check(TR_Owns(TR_SETTINGS,i,group)==(group==1 && i==0));
        Check(TR_Owns(TR_PRESET,i,group)==((group==1 && i==0)||(group==2 && i==1)));
        Check(TR_Owns(TR_ORIGINALS,i,group)==TR_Owns(TR_PRESET,i,group));
    }
    Check(!TR_SafeName("") && !TR_SafeName("bad\nname") && TR_SafeName("中文预设"));
    char result[64];
    for(int bytes=3;bytes<60;bytes++){
        TR_TruncateUtf8("长长长长长长长长长长长长长长长长长长长长长长长长",result,sizeof(result),bytes);
        Check(strlen(result)<=bytes && (strlen(result)-2)%3==0);
    }
    print(fail==0?"PASS ":"FAIL ");printnum(tests);return fail;
}
