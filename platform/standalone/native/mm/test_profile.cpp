// SPDX-License-Identifier: Zlib
// Calls only the pure profile matcher; no Windows API, loader or game invoked.
#include "profile.hpp"
#include <cstdio>
using namespace trace14;
int main(){
    const wchar_t* exe=LR"(C:\Example\Left 4 Dead 2\left4dead2.exe)";
    const wchar_t* module=LR"(C:\Example\Left 4 Dead 2\left4dead2\addons\tankrun255\metamod\bin\server.dll)";
    const wchar_t* misplaced=LR"(C:\Example\Left 4 Dead 2\left4dead2\addons\metamod\bin\server.dll)";
    if(mounted(exe,misplaced)||mounted(L"X",module)||mounted(L"\\\\test\\left4dead2.exe",module))return 30;
    if(!mounted(LR"(E:\我的游戏\left4dead2.exe)",LR"(E:\我的游戏\left4dead2\addons\tankrun255\metamod\bin\server.dll)"))return 31;

    const wchar_t* args[count+9]={exe};
    for(int i=0;i<count;++i)args[i+1]=wanted[i];
    const auto accepts=[&](){return isolated(exe,module,count+1,args);};
    if(!accepts() || isolated(nullptr,module,count+1,args) || isolated(exe,nullptr,count+1,args) ||
       isolated(exe,module,count+1,nullptr) || isolated(exe,module,count,args))return 1;
    int edits=0;
    for(int i=1;i<=count;++i){
        auto item=args[i];
        const wchar_t* invalid[]={L"",L"-tr263_f10d",L"+connect",L"+maxplayers",L"+map",L"-tr_native_slots",L"0.0.0.0",L"255"};
        for(auto bad:invalid){
            args[i]=bad;
            if(accepts())return 2;
            ++edits;
        }
        args[i]=nullptr;if(accepts())return 3;++edits;
        args[i]=item;
    }
    if(!accepts())return 4;
    args[count+1]=L"-nosound";
    if(!isolated(exe,module,count+2,args))return 7;
    args[count+1]=L"+map";
    if(isolated(exe,module,count+2,args))return 5;
    if(isolated(LR"(D:\TestFolder\tr263_F8\client\left4dead2.exe)",module,count+1,args) ||
       isolated(L"srcds.exe",module,count+1,args) ||
       isolated(exe,L"server.dll",count+1,args))return 6;
    const wchar_t* flags[]={L"-nosound",L"-sw",L"-w",L"1280",L"-h",L"720",L"-nojoy"};
    for(int i=0;i<7;++i)args[count+1+i]=flags[i];
    if(!isolated(exe,module,count+8,args)||isolated(exe,module,count+7,args))return 18;
    args[count+3]=L"+connect";if(isolated(exe,module,count+8,args))return 19;
    std::printf("PASS Play 255 profile offline: argc=%d, field negatives=%d, wrong path/extra/missing rejected\n",count+1,edits);
}
