// SPDX-License-Identifier: Zlib
#include "profile.hpp"
#include <cstdio>
using namespace trace14;
int main(){
 const auto exe=LR"(C:\Example\Left 4 Dead 2\left4dead2.exe)";
 const auto module=LR"(C:\Example\Left 4 Dead 2\left4dead2\addons\tankrun_js\metamod\bin\server.dll)";
 const auto misplaced=LR"(C:\Example\Left 4 Dead 2\left4dead2\addons\metamod\bin\server.dll)";
 const wchar_t* args[]={exe,L"-insecure",L"-steam",L"-game",L"left4dead2",L"-novid",L"-console"};
 if(!isolated(exe,module,2,args)||!isolated(exe,module,7,args)||isolated(exe,module,4,args)||
    isolated(nullptr,module,2,args)||isolated(exe,nullptr,2,args)||isolated(exe,misplaced,2,args)||
    isolated(exe,module,1,args)||isolated(exe,module,2,nullptr))return 1;
 int count=0;
 const wchar_t* others[]={L"-secure",L"+connect",L"+map",L"+sv_lan",L"-ip",L"-insecure",L"-tickrate",L"+exec",L"",
               L"-dedicated",L"-game",L"-tr263_f3",L"+sm_basepath",L"-game=left4dead2",L"0.0.0.0",L"+plugin_load"};
 for(auto bad:others){
   args[2]=bad;if(isolated(exe,module,3,args))return 2; ++count;
 }
 args[2]=nullptr;if(isolated(exe,module,3,args))return 3;
 args[1]=L"-steam";if(isolated(exe,module,2,args))return 4;
 args[1]=L"-insecure";args[2]=L"-steam";args[4]=L"other";if(isolated(exe,module,5,args))return 5;
 const wchar_t* steam[]={exe,L"-steam",L"-unuse",L"-novid",L"-high",L"-nojoy",L"-condebug",L"-conclearlog",L"-nohltv",L"-noassert",L"-l4n_no_compatibility_check",L"+cl_interp_ratio",L"0",L"-insecure"};
 if(!isolated(exe,module,14,steam))return 7;
 for(auto bad:others){
     steam[12]=bad;
     if(isolated(exe,module,14,steam))return 8;
 }
 steam[12]=L"0";
 for(int i=1;i<14;++i){
     const auto old=steam[i];
     steam[i]=L"+connect";if(isolated(exe,module,14,steam))return 9;
     steam[i]=L"-exec";if(isolated(exe,module,14,steam))return 10;
     steam[i]=old;
 }
 if(isolated(exe,module,13,steam))return 11;
 steam[12]=nullptr;if(isolated(exe,module,14,steam))return 12;
 steam[12]=L"0";steam[3]=L"-nojoy";if(isolated(exe,module,14,steam))return 13;
 puts("PASS DIRECT allowlisted -insecure, path, duplicate and profile exclusions");
 return count==16?0:6;
}
