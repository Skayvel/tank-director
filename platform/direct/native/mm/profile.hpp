// SPDX-License-Identifier: Zlib
// Tank Run personal 255. One fixed local profile with optional silent audio.
#pragma once
#include <cwchar>
#include "raw.hpp"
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
       !_wcsicmp(loader+k,LR"(left4dead2\addons\tankrun_js\metamod\bin\server.dll)");
}
inline bool isolated(const wchar_t* exe,const wchar_t* mod,int n,const wchar_t*const* args) {
 return mounted(exe,mod) && tr305::requested(n,args);
}
}
