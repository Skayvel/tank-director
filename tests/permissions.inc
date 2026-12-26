// SPDX-License-Identifier: GPL-3.0-or-later
void TryMenus(int c,bool ok){
    firstMenu=0;secondMenu=0;thirdMenu=0;notify=0;
    Command_TankMenu(c,0);
    Command_TankMenu2(c,0);
    Command_TankMenu3(c,0);
    Check(firstMenu==view_as<int>(ok) && secondMenu==view_as<int>(ok) && thirdMenu==view_as<int>(ok));
    Check(ok ? notify==0 : notify==3);
    Check(TR_CommandAccess(c,ADMFLAG_CONFIG)==ok);
}
void HostChecks(){
    localRun=true;g_bRoundEnded=false;g_cvPublicReadonly=CV(14,0);
    TR306_OpenMap();
    TryMenus(1,true);
    cap=0;TryMenus(1,false);cap=255;TryMenus(1,true);
    cap=18;TryMenus(1,false);cap=255;
    TryMenus(0,false);TryMenus(2,false);
    fake=true;TryMenus(1,false);fake=false;
    authorized=false;TryMenus(1,false);authorized=true;
    kick=true;TryMenus(1,false);kick=false;
    reverse=2;TryMenus(1,false);reverse=1;
    mockSerial=0;TryMenus(1,false);mockSerial=1;
    Copy(addrLocal,32,"192.0.2.10");TryMenus(1,false);
    Copy(addrLocal,32,"loopback");TryMenus(1,true);
    engineStep=1.0/30.0;TryMenus(1,true);
    engineStep=0.01;TryMenus(1,true);
    engineStep=1.0/64.0;TryMenus(1,true);
    engineStep=0.0;TryMenus(1,false);
    engineStep=-0.01;TryMenus(1,false);
    engineStep=0.25;TryMenus(1,false);
    engineStep=0.01;TryMenus(1,true);
    dedicated=true;TryMenus(1,false);dedicated=false;
    g_bRoundEnded=true;Check(!TR251_Admin(1));g_bRoundEnded=false;
    g_bSessionReady=false;Check(!TR251_Admin(1));g_bSessionReady=true;
    g_bMapEnding=true;Check(!TR251_Admin(1));g_bMapEnding=false;
    localRun=false;Check(!TR_CanEdit(1) && !TR251_Admin(1));localRun=true;
    TryMenus(1,true);
    Check(TR_ViewWrite(1)); authorized=false;vars[14]=1;
    Check(TR_GroupAccess(1,1) && TR_GroupAccess(1,2) && !TR_GroupAccess(1,3) && !TR_ViewWrite(1));
    vars[14]=0;authorized=true;
    Check(!TR_GroupAccess(1,0) && !TR_GroupAccess(1,4));
    TR306_CloseMap();
}
