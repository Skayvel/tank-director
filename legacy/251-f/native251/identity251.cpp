// SPDX-License-Identifier: GPL-3.0-or-later
// Dedicated-only identity binding at MM:S GameBin DLLInit_Pre. No loading or polling.
#include <windows.h>
#include <psapi.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <memory>
#include <cstdio>
#include "identity251.h"
using namespace std;
static_assert(sizeof(void*)==4);
namespace {
struct Image { HMODULE h{}; DWORD size{}; };
struct Known {
    Image server,engine,stub,mmcore,dedicated;
};
wstring pathOf(HMODULE h) {
    vector<wchar_t> p(32768);
    DWORD n=GetModuleFileNameW(h,p.data(),DWORD(p.size()));
    return n && n<p.size()?wstring(p.data(),n):L"";
}
bool same(const wstring &a,const wstring &b) {
    return !a.empty() && CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
wstring fullPath(const wstring &p) {
    vector<wchar_t> q(32768);
    DWORD n=GetFullPathNameW(p.c_str(),DWORD(q.size()),q.data(),nullptr);
    if (!n || n>=q.size()) return {};
    while(n && (q[n-1]==L'\\' || q[n-1]==L'/')) n--;
    return wstring(q.data(),n);
}
bool digest(const wstring &p,const char *expected) {
    HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
            BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
    unsigned char data[16384],out[32]; DWORD got=0;
    while(ok) {
        ok=ReadFile(f,data,sizeof(data),&got,nullptr)!=FALSE;
        if(!ok || !got) break;
        ok=BCryptHashData(hash,data,got,0)>=0;
    }
    ok=ok && BCryptFinishHash(hash,out,sizeof(out),0)>=0;
    if(hash) BCryptDestroyHash(hash);
    if(alg) BCryptCloseAlgorithmProvider(alg,0);
    CloseHandle(f);
    if(!ok) return false;
    char hex[65]={};
    for(unsigned i=0;i<32;i++) sprintf_s(hex+2*i,65-2*i,"%02x",out[i]);
    return strcmp(hex,expected)==0;
}
HMODULE owner(const void *address) {
    HMODULE h=nullptr;
    if(address) GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(address),&h);
    return h;
}
bool readable(const void *address,size_t size) {
    MEMORY_BASIC_INFORMATION m{};
    if (!address || !VirtualQuery(address,&m,sizeof(m)) || m.State!=MEM_COMMIT ||
        (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))) return false;
    auto delta=uintptr_t(address)-uintptr_t(m.BaseAddress);
    return size<=m.RegionSize && delta<=m.RegionSize-size;
}
bool api(void *instance,HMODULE image,size_t index) {
    if(!readable(instance,sizeof(void*))) return false;
    auto table=*static_cast<void***>(instance);
    return owner(table)==image && readable(table,(index+1)*sizeof(void*)) &&
           owner(table[index])==image;
}
const char *identify(const char *mod,Known &r,const char *gameHash,const char *engineHash) {
    const auto host=fullPath(pathOf(nullptr));
    if(host.empty() || !mod || !*mod) return "root.missing";
    auto slash=host.find_last_of(L"\\/");
    if(slash==wstring::npos) return "root.invalid";
    const auto root=host.substr(0,slash), game=root+L"\\left4dead2";
    auto len=MultiByteToWideChar(CP_ACP,0,mod,-1,nullptr,0);
    if(!len) return "mod.encoding";
    vector<wchar_t> buf(len);
    if(!MultiByteToWideChar(CP_ACP,0,mod,-1,buf.data(),len) || !same(game,fullPath(buf.data()))) return "mod.wrong-directory";
    const auto server=game+L"\\bin\\server.dll", engine=root+L"\\bin\\engine.dll";
    const auto mmdir=game+L"\\addons\\metamod\\bin\\";
    HMODULE handles[1024]; DWORD bytes=0;
    if(!EnumProcessModules(GetCurrentProcess(),handles,sizeof(handles),&bytes) ||
        bytes>sizeof(handles) || !bytes || bytes%sizeof(HMODULE)) return "inventory.invalid";
    for(unsigned i=0;i<bytes/sizeof(HMODULE);i++){
        auto path=pathOf(handles[i]);
        if(path.empty()) return "inventory.unreadable";
        path=fullPath(path);
        if(path.empty())return "inventory.invalid-path";
        auto name=path.substr(path.find_last_of(L"\\/")+1);
        Image *img=nullptr;
        if(same(name,L"server.dll")){
            if(same(path,server)) img=&r.server;
            else if(same(path,mmdir+L"server.dll")) img=&r.stub;
            else return "server.ambiguous";
        } else if(same(name,L"engine.dll")){
            if(!same(path,engine)) return "engine.ambiguous";
            img=&r.engine;
        } else if(same(path,mmdir+L"metamod.2.l4d2.dll")) img=&r.mmcore;
        else if(same(path,root+L"\\bin\\dedicated.dll")) img=&r.dedicated;
        else continue;
        if(img->h) return "inventory.duplicate";
        MODULEINFO info{};
        if(!GetModuleInformation(GetCurrentProcess(),handles[i],&info,sizeof(info)) ||
            info.lpBaseOfDll!=handles[i] || !info.SizeOfImage) return "inventory.invalid-image";
        *img={handles[i],info.SizeOfImage};
    }
    if(!r.server.h) return r.stub.h?"server.only-mm-stub":"server.not-ready";
    if(!r.stub.h) return "gamebin.stub-missing";
    if(!r.engine.h) return "engine.not-ready";
    if(!digest(server,gameHash)) return "server.version";
    if(!digest(engine,engineHash)) return "engine.version";
    if(r.dedicated.h && !digest(root+L"\\bin\\dedicated.dll","cae991b4ccf7aa94df2b057dbc252fdb5fbe6abde90fce051744aa1f2175f6b4")) return "dedicated.version";
    return nullptr;
}
}
const char *TR251_Bind(const char *mod,TRFactory ef,TRFactory gf,TRBinding &out,
                       const char *gameHash,const char *engineHash) {
    Known k{};
    if(auto why=identify(mod,k,gameHash,engineHash)) return why;
    if(!gf || !ef) return "factory.not-ready";
    auto g=owner(reinterpret_cast<const void*>(gf)),e=owner(reinterpret_cast<const void*>(ef));
    const auto server=k.server.h, engine=k.engine.h;
    if(!g || (g!=server && g!=k.mmcore.h && g!=k.stub.h)) return "factory.game-owner";
    if(!e || (e!=engine && e!=k.mmcore.h && e!=k.dedicated.h)) return "factory.engine-owner";
    auto real=reinterpret_cast<TRFactory>(GetProcAddress(server,"CreateInterface"));
    if(!real || owner(reinterpret_cast<const void*>(real))!=server) return "factory.game-export";
    if(g==server && gf!=real) return "factory.game-mismatch";
    auto game=gf("ServerGameDLL005",nullptr), clients=gf("ServerGameClients003",nullptr);
    if(g!=server && (game!=real("ServerGameDLL005",nullptr) || clients!=real("ServerGameClients003",nullptr)))
        return "factory.unconfirmed-forward";
    if(!api(game,server,TR_TICK_METHOD)) return "ServerGameDLL005.owner-or-readiness";
    if(!api(clients,server,0) || !api(clients,server,TR_HUMAN_METHOD)) return "ServerGameClients003.owner-or-readiness";
    auto sv=ef("VEngineServer022",nullptr),tables=ef("VEngineServerStringTable001",nullptr);
    if(!api(sv,engine,2)) return "VEngineServer022.owner-or-readiness";
    if(!api(tables,engine,1)) return "VEngineServerStringTable001.owner-or-readiness";
    out={server,engine,k.server.size,k.engine.size,game,clients,sv,tables,g!=server,e!=engine};
    return nullptr;
}
