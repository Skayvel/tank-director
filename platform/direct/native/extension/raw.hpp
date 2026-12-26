// SPDX-License-Identifier: Zlib
#pragma once
#include <cwchar>
namespace tr305 {
inline bool requested(int n,const wchar_t*const* args){
    if(n<2 || n>21 || !args || !args[0] || !*args[0])return false;
    const wchar_t* tokens[]={ L"-insecure", L"-steam", L"-novid", L"-console",
                              L"-nosound", L"-nojoy", L"-game", L"-unuse", L"-high",
                              L"-condebug", L"-conclearlog", L"-nohltv", L"-noassert",
                              L"-l4n_no_compatibility_check", L"+cl_interp_ratio" };
    constexpr unsigned total=sizeof(tokens)/sizeof(*tokens);
    unsigned seen=0;
    for(int i=1;i<n;i++){
        if(!args[i])return false;
        unsigned j=0;
        while(j<total && wcscmp(args[i],tokens[j]))++j;
        if(j>=total || (seen&(1U<<j)))return false;
        seen|=1U<<j;
        if(j==6 && (++i>=n||!args[i]||wcscmp(args[i],L"left4dead2")))return false;
        if(j==14 && (++i>=n||!args[i]||wcscmp(args[i],L"0")))return false;
    }
    return (seen&1)!=0;
}
}
