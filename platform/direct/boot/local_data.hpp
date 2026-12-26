// SPDX-License-Identifier: MIT
#pragma once
// Runtime state belongs to the player. It is never a file in the JSGME manifest.
namespace tr305 {
inline bool absent(const wchar_t* relative) {
    tr301::GameFile path(relative);
    if(!path.name[0])return false;
    if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)return false;
    DWORD e=GetLastError();
    return e==ERROR_FILE_NOT_FOUND || e==ERROR_PATH_NOT_FOUND;
}
inline bool privateSet(const wchar_t* pattern,const wchar_t* const* allowed,int count){
    tr301::GameFile path(pattern);
    if(!path.name[0])return false;
    WIN32_FIND_DATAW data{};
    auto h=FindFirstFileW(path,&data);
    if(h==INVALID_HANDLE_VALUE)return !count && GetLastError()==ERROR_FILE_NOT_FOUND;
    int matched=0;bool ok=true;
    do{
        if(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)){ok=false;break;}
        int i=0;while(i<count&&_wcsicmp(data.cFileName,allowed[i]))++i;
        if(i==count){ok=false;break;}
        ++matched;
    }while(FindNextFileW(h,&data));
    const auto e=GetLastError();
    FindClose(h);
    return ok && e==ERROR_NO_MORE_FILES && matched==count;
}
inline bool loadOrder(){
    const wchar_t* vdf[]={L"tankrun_js.vdf"};
    const wchar_t* gameplay[]={L"left4dhooks.smx",L"tankdirector_menu.smx"
#include "optional.inc"
    };
    return absent(LR"(left4dead2\addons\tankrun255\.switch)") &&
        privateSet(LR"(left4dead2\addons\*.vdf)",vdf,1) &&
        privateSet(LR"(left4dead2\addons\tankrun_js\metamod\*.vdf)",nullptr,0) &&
        privateSet(LR"(left4dead2\addons\tankrun_js\sourcemod\plugins\*.smx)",gameplay,_countof(gameplay));
}
inline bool validGoal(const char* bytes, DWORD n){
    constexpr char prefix[]="TR251 255 ";
    const DWORD start=DWORD(sizeof prefix-1);
    if(n<=start||n>15||memcmp(bytes,prefix,start))return false;
    if(bytes[n-1]=='\n'){--n;if(bytes[n-1]=='\r')--n;}
    if(n<=start||n>start+3||(bytes[start]=='0'&&n>start+1))return false;
    int v=0;
    for(DWORD i=start;i<n;i++){
        if(bytes[i]<'0'||bytes[i]>'9')return false;
        v=10*v+(bytes[i]-'0');
    }
    return v<255;
}
inline bool checkedGoal(const wchar_t* name){
    if(!regular(name))return false;
    auto f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                     FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION info{};char bytes[16]{};DWORD n=0;
    bool ok=GetFileInformationByHandle(f,&info)&&info.nNumberOfLinks==1&&
        !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&!info.nFileSizeHigh&&
        info.nFileSizeLow<sizeof bytes&&ReadFile(f,bytes,sizeof bytes,&n,nullptr)&&
        n==info.nFileSizeLow&&validGoal(bytes,n);
    CloseHandle(f);
    return ok;
}
inline bool ensureGoal(){
    constexpr auto target=LR"(left4dead2\addons\tankrun_js\sourcemod\data\tr251-listen-255.txt)";
    constexpr auto backup=LR"(left4dead2\addons\tankrun_js\sourcemod\data\tr251-listen-255.bak)";
    const tr301::GameFile file(target);
    if(!regular(file,true)||!absent(LR"(left4dead2\addons\tankrun_js\sourcemod\data\tr251-listen-255.tmp)"))return false;
    if(!absent(target))return checkedGoal(file)&&(absent(backup)||checkedGoal(tr301::GameFile(backup)));
    if(!absent(backup))return false;
    static constexpr char first[]="TR251 255 254\n";
    auto f=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD bytes=0;
    const bool ok=WriteFile(f,first,sizeof first-1,&bytes,nullptr)&&bytes==sizeof first-1&&FlushFileBuffers(f);
    CloseHandle(f);
    return ok&&checkedGoal(file);
}
}
