// SPDX-License-Identifier: Zlib
// Tank Run personal 255. One fixed local profile with optional silent audio.
#pragma once
#include <cwchar>
#include <cstddef>
namespace trace14 {

// F50. Installer and game use the same root, even when Steam is on another drive.
inline bool mounted(const wchar_t* app,const wchar_t* loader) {
    if(!app||!loader||!*app||!*loader)return false;
    auto last=wcsrchr(app,L'\\');
    if(!last||last-app<2||app[1]!=L':'||app[2]!=L'\\'||
       _wcsicmp(last+1,L"left4dead2.exe"))return false;
    size_t k=size_t(last-app)+1;
    return k<245 && wcslen(loader)>k && !_wcsnicmp(app,loader,k) &&
       !_wcsicmp(loader+k,LR"(left4dead2\addons\tankrun255\metamod\bin\server.dll)");
}
inline constexpr const wchar_t* wanted[]={L"-game",L"left4dead2",L"-insecure",L"-console",L"-ip",L"127.0.0.1",L"-port",L"27049",L"-play255",L"-tr263_f12",L"-tr263_f3",L"-tr263_runtime",L"-tr263_probe",L"-tr263_bridge",L"-novid",L"-skiploadingworkshopaddons",L"+mm_basedir",L"addons/tankrun255/metamod",L"+mm_pluginsfile",L"addons/tankrun255/metamod/metaplugins.ini",L"+sm_basepath",L"addons/tankrun255/sourcemod",L"+sv_lan",L"1",L"+mp_gamemode",L"tankrun",L"+tr263_dual_sample",L"+exec",L"tankrun255/start.cfg"};
inline constexpr int count=int(sizeof(wanted)/sizeof(wanted[0]));
inline bool isolated(const wchar_t* application,const wchar_t* loaded,int argc,const wchar_t*const* argv) {
    if(!mounted(application,loaded)|| !argv||argc<count+1|| !argv[0]||!*argv[0])return false;
    constexpr const wchar_t* qa[]={L"-nosound",L"-sw",L"-w",L"1280",L"-h",L"720",L"-nojoy"};
    int extra=argc-count-1;
    if(extra!=0&&extra!=1&&extra!=7)return false;
    for(int i=0;i<extra;++i)if(!argv[count+1+i]||wcscmp(argv[count+1+i],qa[i]))return false;
    for(int i=0;i<count;++i)if(!argv[i+1] || wcscmp(argv[i+1],wanted[i]))return false;
    return true;
}
}
