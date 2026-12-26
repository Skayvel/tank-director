// SPDX-License-Identifier: Zlib
// Resolve plugin paths against this game only. The caller also checks the loaded module.
#pragma once
namespace tr301 {
struct GameFile final {
    wchar_t name[MAX_PATH]{};
    explicit GameFile(const wchar_t* suffix) noexcept {
        wchar_t host[MAX_PATH]{};
        const DWORD n=GetModuleFileNameW(nullptr,host,MAX_PATH);
        if(!n || n>=MAX_PATH)return;
        const auto cut=wcsrchr(host,L'\\');
        if(!cut || _wcsicmp(cut+1,L"left4dead2.exe") || cut-host<2 ||
            host[1]!=L':' || host[2]!=L'\\') return;
        const size_t k=size_t(cut-host)+1,length=wcslen(suffix);
        if(k+length>=MAX_PATH)return;
        for(size_t i=0;i<k;++i)name[i]=host[i];
        for(size_t i=0;i<=length;++i)name[k+i]=suffix[i];
    }
    operator const wchar_t*()const noexcept {return name;}
};
}
