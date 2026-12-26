// SPDX-License-Identifier: MIT
// F52. Left4Neko v2 public startup plugin. Local listen server only.
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <tier0/icommandline.h>
#include "l4n_plugin.h"
#include "raw.hpp"
#include "gamepath.hpp"
#include "logpath.hpp"
#include "integrity.hpp"
#include "local_data.hpp"
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {
DWORD owner=0;
bool mounted=false;
struct Arg {const char* key;const char* value;};
constexpr Arg flags[]={
    {"-ip","127.0.0.1"},{"-port","27049"},{"-play255",nullptr},
    {"-tr263_f12",nullptr},{"-tr263_f3",nullptr},{"-tr263_runtime",nullptr},
    {"-tr263_probe",nullptr},{"-tr263_bridge",nullptr},{"-skiploadingworkshopaddons",nullptr},
    {"+mm_basedir","addons/tankrun_js/metamod"},
    {"+mm_pluginsfile","addons/tankrun_js/metamod/metaplugins.ini"},
    {"+sm_basepath","addons/tankrun_js/sourcemod"},
    {"+sv_lan","1"},{"+mp_gamemode","tankrun"},
    {"+tr263_dual_sample",nullptr}
};
bool rawOK(){
    int count=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&count);
    bool ok=argv&&tr305::requested(count,argv);
    if(argv)LocalFree(argv);
    return ok;
}
bool pathOK(){
    wchar_t exe[MAX_PATH]{},my[MAX_PATH]{};
    if(!GetModuleFileNameW(nullptr,exe,MAX_PATH)||!GetModuleFileNameW(
        reinterpret_cast<HMODULE>(&__ImageBase),my,MAX_PATH))return false;
    const tr301::GameFile plugin(LR"(bin\neko\plugins\TankRun255.dll)");
    return plugin.name[0] && !_wcsicmp(plugin,my) && tr305::regular(my) && tr305::regular(exe);
}
bool logStatus(const char* event,int detail=0){
    static const tr305::RunLog name(LR"(left4dead2\addons\tankrun_js\boot)");
    static int seq=0;
    if(!tr305::regular(name,true))return false;
    auto f=CreateFileW(name,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,seq?OPEN_EXISTING:CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;BY_HANDLE_FILE_INFORMATION stat{};char buf[192]{};
    int count=snprintf(buf,sizeof buf,"pid=%lu tid=%lu seq=%d event=%s detail=%d\r\n",
         GetCurrentProcessId(),GetCurrentThreadId(),seq+1,event,detail);
    bool ok=GetFileInformationByHandle(f,&stat)&&stat.nNumberOfLinks==1&&
        !(stat.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&count>0&&count<int(sizeof buf)
        &&WriteFile(f,buf,DWORD(count),&n,nullptr)&&n==DWORD(count);
    if(ok)++seq;
    CloseHandle(f);return ok;
}

// Before loading, accept only a known command line. In particular this never supplies
// -insecure for the user and never overrides connect or another user's networking flags.
template<class Cmd>
bool permitted(Cmd* cmd,bool applied,bool game){
    if(!cmd||cmd->ParmCount()<2||cmd->ParmCount()>60)return false;
    bool seen[sizeof(flags)/sizeof(flags[0])]{};
    int offline=0,gameName=0;
    for(int i=1;i<cmd->ParmCount();i++){
        const char* k=cmd->GetParm(i);
        if(!k||!*k)return false;
        if(!strcmp(k,"-insecure")){++offline;continue;}
        if(!strcmp(k,"-game")){
            if(++i>=cmd->ParmCount()||!cmd->GetParm(i)||strcmp(cmd->GetParm(i),"left4dead2"))return false;
            ++gameName;continue;
        }
        if(!strcmp(k,"+cl_interp_ratio")){
            if(++i>=cmd->ParmCount()||!cmd->GetParm(i)||strcmp(cmd->GetParm(i),"0"))return false;
            continue;
        }
        if(!strcmp(k,"-unuse")||!strcmp(k,"-high")||!strcmp(k,"-condebug")||
            !strcmp(k,"-conclearlog")||!strcmp(k,"-nohltv")||!strcmp(k,"-noassert")||
            !strcmp(k,"-l4n_no_compatibility_check"))continue;
        if(!strcmp(k,"-heapsize")){
            if(++i>=cmd->ParmCount())return false;
            auto val=cmd->GetParm(i);
            if(!val||!*val||strspn(val,"0123456789")!=strlen(val))return false;
            continue;
        }
        if(!strcmp(k,"-steam")||!strcmp(k,"-novid")||!strcmp(k,"-console")||
           !strcmp(k,"-nosound")||!strcmp(k,"-nojoy")||!strcmp(k,"-nominidumps"))continue;
        if(!applied)return false;
        unsigned index=0;
        for(const auto& opt:flags){
            if(!strcmp(k,opt.key)){
                if(seen[index])return false;
                seen[index]=true;
                if(opt.value&&(++i>=cmd->ParmCount()||!cmd->GetParm(i)||strcmp(opt.value,cmd->GetParm(i))))return false;
                break;
            }
            ++index;
        }
        if(index>=sizeof(flags)/sizeof(flags[0]))return false;
    }
    if(applied)for(bool got:seen)if(!got)return false;
    return offline==1&&gameName<=1&&(!game||gameName==1);
}
class Launch final:public IL4NPlugin {
public:
    const char* GetName()override{return "Tank Run 255 - local";}
    const char* GetVersion()override{return "0.52.8";}
    void OnGameLaunch()override{
        auto* cmd=CommandLine();
        if(owner||!cmd||!pathOK())return;
        owner=GetCurrentThreadId();
        if(!logStatus("requested"))return;
        if(!rawOK()){logStatus("steam-options-refused");return;}
        if(!permitted(cmd,false,false)){logStatus("options-refused",cmd->ParmCount());return;}
        const int problem=tr305::verifyAll();
        if(problem){logStatus("incompatible",problem);return;}
        if(!tr305::loadOrder()){logStatus("load-order");return;}
        if(!tr305::ensureGoal()){logStatus("settings-refused");return;}
        for(auto opt:flags)cmd->AppendParm(opt.key,opt.value);
        if(!permitted(cmd,true,false)){logStatus("incomplete");return;}
        mounted=logStatus("prepared");
    }
};
}
extern "C" __declspec(dllexport) int __cdecl TR305_LocalProfile(){
    return mounted&&owner==GetCurrentThreadId()&&permitted(CommandLine(),true,true)?305:0;
}
extern "C" __declspec(dllexport) IL4NPlugin* GetL4NPluginInstance(){
    static Launch mainPlugin;return &mainPlugin;
}
