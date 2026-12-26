// SPDX-License-Identifier: Zlib
// TR263 F48. Local lab audit. No logs outside this one test folder.
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <cwchar>
#include "one_factory.hpp"
#include "profile.hpp"
#include "gamepath.hpp"
#include "admit.hpp"
#include "logpath.hpp"
#include "maps.hpp"
extern "C" IMAGE_DOS_HEADER __ImageBase;
static LocalFactory once263;
static DWORD activeThread263;
static const tr305::RunLog log263(LR"(left4dead2\addons\tankrun_js\tr263_trace\bin\direct-mm)");
static bool logLine263(const char* eventName,int version,bool first=false){
    if(!activeThread263||activeThread263!=GetCurrentThreadId())return false;
    HANDLE f=CreateFileW(log263,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,
        first?CREATE_NEW:OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    char line[220]={};
    int n=snprintf(line,sizeof(line),"pid=%lu tid=%lu event=%s version=%d calls=%u repeats=%u init=%u\r\n",
        GetCurrentProcessId(),activeThread263,eventName,version,once263.tries,once263.repeats,once263.entries);
    DWORD written=0;
    bool ok=n>0&&n<int(sizeof(line))&&WriteFile(f,line,DWORD(n),&written,nullptr)&&written==unsigned(n);
    CloseHandle(f);
    return ok;
}
static bool localLaunch263() {
    if(activeThread263)return activeThread263==GetCurrentThreadId();
    wchar_t exe[MAX_PATH]={};
    DWORD n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!n||n>=MAX_PATH)return false;
    wchar_t module[MAX_PATH]={};
    DWORD m=GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase),module,MAX_PATH);
    if(!m||m>=MAX_PATH)return false;
    int count=0;
    wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&count);
    if(!argv)return false;
    const bool good=tr305::approved()&&trace14::isolated(exe,module,count,argv);
    LocalFree(argv);
    if(!good)return false;
    activeThread263=GetCurrentThreadId();
    if(!logLine263("open",0,true)){activeThread263=0;return false;}
    return true;
}
