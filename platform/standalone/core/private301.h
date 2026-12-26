// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <string.h>
#include <wchar.h>

namespace tr301 {
constexpr char base[]="addons/tankrun255/sourcemod";
constexpr wchar_t bin[]=L"\\left4dead2\\addons\\tankrun255\\sourcemod\\bin\\";
constexpr wchar_t coreName[]=L"sourcemod.2.l4d2.dll";
constexpr wchar_t loaderName[]=L"sourcemod_mm.dll";

inline bool config(const char* value, const char* alternate) {
    return value && !strcmp(value,base) && !alternate;
}

// Use the engine's actual argument vector. Reject duplicate keys and alternate forms.
template<class Cmd> bool arguments(Cmd* cmd, bool dedicated) {
    if (!cmd || dedicated) return false;
    struct Arg { const char* key; const char* value; bool seen; };
    Arg required[]={
        {"-game","left4dead2",false},{"-insecure",nullptr,false},{"-play255",nullptr,false},
        {"-ip","127.0.0.1",false},{"+sv_lan","1",false},{"+sm_basepath",base,false},
        {"-tr263_f3",nullptr,false},{"-tr263_runtime",nullptr,false},
        {"-tr263_probe",nullptr,false},{"-tr263_bridge",nullptr,false}
    };
    for(int i=1;i<cmd->ParmCount();++i){
        const char* arg=cmd->GetParm(i);
        if(!arg) return false;
        if(*arg!='+' && *arg!='-') continue;
        const size_t len=strcspn(arg,"= \t");
        auto keyIs=[&](const char* name) {
            return len==strlen(name)+1 && !_strnicmp(arg+1,name,len-1);
        };
        if(keyIs("tr_native_slots") || keyIs("sm_corecfgfile") || keyIs("dedicated") || keyIs("secure"))return false;
        for(auto& option:required){
            if(!keyIs(option.key+1))continue;
            if(option.seen || strcmp(arg,option.key))return false;
            if(option.value){
                const char* next=i+1<cmd->ParmCount()?cmd->GetParm(i+1):nullptr;
                if(!next || strcmp(next,option.value))return false;
            }
            option.seen=true;
        }
    }
    for(const auto& option:required)if(!option.seen || !cmd->FindParm(option.key))return false;
    return !cmd->FindParm("-tr_native_slots") && !strcmp(cmd->ParmValue("-ip",""),"127.0.0.1");
}

inline bool canonical(const wchar_t* s) {
    if(!s || !*s || !s[1] || s[1]!=L':' || s[2]!=L'\\')return false;
    wchar_t actual[MAX_PATH];
    DWORD n=GetFullPathNameW(s,MAX_PATH,actual,nullptr);
    return n && n<MAX_PATH && !_wcsicmp(actual,s);
}
inline bool gameMatches(const char* game,const wchar_t* expected,UINT cp) {
    wchar_t path[MAX_PATH];
    int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,game,-1,path,MAX_PATH);
    if(n<2)return false;
    for(wchar_t* p=path;*p;++p)if(*p==L'/')*p=L'\\';
    if(path[n-2]==L'\\')path[n-2]=0;
    return !_wcsicmp(path,expected);
}
inline bool paths(const wchar_t* host,const wchar_t* self,const wchar_t* loader,const char* game) {
    if(!game || !canonical(host) || !canonical(self) || !canonical(loader))return false;
    const wchar_t* end=wcsrchr(host,L'\\');
    if(!end || _wcsicmp(end+1,L"left4dead2.exe"))return false;
    const size_t root=end-host;
    wchar_t expected[MAX_PATH]={};
    if(root+wcslen(bin)+wcslen(coreName)>=MAX_PATH)return false;
    wmemcpy(expected,host,root);
    wcscat_s(expected,L"\\left4dead2");
    if(!gameMatches(game,expected,CP_ACP) && !gameMatches(game,expected,CP_UTF8))return false;
    expected[root]=0;
    wcscat_s(expected,bin);
    size_t n=wcslen(expected);
    return !_wcsnicmp(expected,self,n) && !_wcsicmp(self+n,coreName) &&
           !_wcsnicmp(expected,loader,n) && !_wcsicmp(loader+n,loaderName);
}
inline bool image(HMODULE mod,wchar_t (&path)[MAX_PATH]) {
    DWORD n=GetModuleFileNameW(mod,path,MAX_PATH);
    return n && n<MAX_PATH;
}
// No redirections through a junction or a file link inside the game's private tree.
inline bool ordinary(const wchar_t* name,size_t root) {
    wchar_t path[MAX_PATH];
    if(wcscpy_s(path,name)!=0)return false;
    for(wchar_t* p=path+root+1;*p;++p){
        if(*p!=L'\\')continue;
        *p=0;
        DWORD attr=GetFileAttributesW(path);
        *p=L'\\';
        if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) ||
           (attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
    }
    HANDLE h=CreateFileW(name,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok=GetFileInformationByHandle(h,&info) && info.nNumberOfLinks==1 &&
            !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
    CloseHandle(h);
    return ok;
}
inline bool location(const char* game){
    static const char anchor=0;
    HMODULE module=nullptr,loader=GetModuleHandleW(loaderName);
    wchar_t host[MAX_PATH],self[MAX_PATH],parent[MAX_PATH];
    if(!loader || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&anchor),&module) ||
       !image(nullptr,host) || !image(module,self) || !image(loader,parent) ||
       !paths(host,self,parent,game))return false;
    size_t root=wcsrchr(host,L'\\')-host;
    return ordinary(self,root) && ordinary(parent,root);
}
}
