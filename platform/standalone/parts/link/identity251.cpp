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
#include "sourcehook.h"
#include "cdll_int.h"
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
bool fileDigest(const wstring &p,const char *expected,char* report) {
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
    if(report){memcpy(report,hex,sizeof hex);return true;}
    return expected&&strcmp(hex,expected)==0;
}
bool digest(const wstring& p,const char* expected){
    return fileDigest(p,expected,nullptr);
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
    const auto mmdir=game+L"\\addons\\tankrun255\\metamod\\bin\\";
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
    if(r.dedicated.h||!r.mmcore.h||!r.stub.h) return "gamebin.stub-missing";
    if(!r.engine.h) return "engine.not-ready";
    if(!digest(server,gameHash)) return "server.version";
    if(!digest(engine,engineHash)) return "engine.version";
    if(r.dedicated.h && !digest(root+L"\\bin\\dedicated.dll","cae991b4ccf7aa94df2b057dbc252fdb5fbe6abde90fce051744aa1f2175f6b4")) return "dedicated.version";
    return nullptr;
}
}
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ownership.hpp"
#include "sourcehook.h"
#include "cdll_int.h"
#include "networkstringtabledefs.h"
template<class Method> int sdkIndex(Method p){
    SourceHook::MemFuncInfo info{};
    SourceHook::GetFuncInfo(p,info);
    return info.isVirtual&&!info.thisptroffs&&!info.vtbloffs?info.vtblindex:-1;
}
namespace {
const char* category(const void* ptr,const Known& k){
    if(!ptr)return "null";
    HMODULE image=owner(ptr);
    if(image){
        if(image==k.engine.h)return "engine";
        if(image==k.server.h)return "server";
        if(image==k.mmcore.h)return "mmcore";
        if(image==k.stub.h)return "mmstub";
        if(image==k.dedicated.h)return "dedicated";
        return "other-image";
    }
    MEMORY_BASIC_INFORMATION page{};
    if(!VirtualQuery(ptr,&page,sizeof page)||page.State!=MEM_COMMIT)return "unmapped";
    return page.Type==MEM_PRIVATE?"private":"unclassified";
}
bool dataOwner(const char* name){return !strcmp(name,"engine")||!strcmp(name,"private");}
void auditContainer(Face& f,const Known& k,void* value,void* repeated,void* exported){
    f.supplied=value!=nullptr;f.stable=value&&value==repeated;f.canonical=value&&value==exported;
    f.object=category(value,k);
    if(!readable(value,sizeof(void*)))return;
    auto vt=*static_cast<void***>(value);
    f.storage=category(vt,k);
    using T=INetworkStringTableContainer;
    if(!readable(vt,6*sizeof(void*))||sdkIndex(&T::CreateStringTable)!=1||
        sdkIndex(&T::FindTable)!=3||sdkIndex(&T::GetTable)!=4||sdkIndex(&T::GetNumTables)!=5)return;
    f.readable=true;
    // SDK x86 indices independently tested on an SDK-typed sentinel container.
    f.create=category(vt[1],k);f.find=category(vt[3],k);
    f.get=category(vt[4],k);f.count=category(vt[5],k);
    bool reads=owner(vt[3])==k.engine.h&&owner(vt[4])==k.engine.h&&owner(vt[5])==k.engine.h;
    f.assess(dataOwner(f.object),dataOwner(f.storage),reads,
             owner(vt)==k.engine.h&&owner(vt[1])==k.engine.h);
}
}
const char* InspectListen(const char* mod,TRFactory ef,TRFactory gf,TRBinding& out,Audit& a){
    Known k{};
    if(auto why=identify(mod,k,"6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950",
        "d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3"))return why;
    if(!ef||!gf)return "factory-null";
    a.engineSource=category(reinterpret_cast<const void*>(ef),k);
    a.gameSource=category(reinterpret_cast<const void*>(gf),k);
    auto ge=owner(reinterpret_cast<const void*>(gf)),ee=owner(reinterpret_cast<const void*>(ef));
    auto server=k.server.h,engine=k.engine.h;
    auto rawGame=reinterpret_cast<TRFactory>(GetProcAddress(server,"CreateInterface"));
    auto rawEngine=reinterpret_cast<TRFactory>(GetProcAddress(engine,"CreateInterface"));
    const bool gfOk=ge&&rawGame&&owner(reinterpret_cast<const void*>(rawGame))==server&&
        ((ge==server&&gf==rawGame)||ge==k.mmcore.h||ge==k.stub.h);
    const bool efOk=ee&&rawEngine&&owner(reinterpret_cast<const void*>(rawEngine))==engine&&
        (ee==engine||ee==k.mmcore.h);
    a.engineExport=efOk;a.gameExport=gfOk;
    if(gfOk){
        out.game=gf("ServerGameDLL005",nullptr);out.clients=gf("ServerGameClients003",nullptr);
        a.gameFactory=out.game&&out.clients&&out.game==rawGame("ServerGameDLL005",nullptr)&&
             out.clients==rawGame("ServerGameClients003",nullptr);
        a.gameOwner=api(out.game,server,TR_TICK_METHOD);
        a.playersOwner=api(out.clients,server,0)&&api(out.clients,server,TR_HUMAN_METHOD);
    }
    if(efOk){
        out.sv=ef("VEngineServer022",nullptr);
        auto local=ef("VEngineClient013",nullptr);
        a.engineFactory=out.sv&&local&&out.sv==rawEngine("VEngineServer022",nullptr)&&
            local==rawEngine("VEngineClient013",nullptr);
        a.engineOwner=api(out.sv,engine,2);
        a.localEngine=local;
        int connected=sdkIndex(&IVEngineClient::IsConnected),inGame=sdkIndex(&IVEngineClient::IsInGame);
        a.connectedOwner=connected>=0&&api(local,engine,connected);
        a.inGameOwner=inGame>=0&&api(local,engine,inGame);
        a.clientOwner=a.connectedOwner&&a.inGameOwner&&local==ef("VEngineClient013",nullptr);
        auto read=[&](const char* n,Face& face){
            void* v=ef(n,nullptr);
            auditContainer(face,k,v,ef(n,nullptr),rawEngine(n,nullptr));return v;
        };
        out.tables=read("VEngineServerStringTable001",a.server);
        a.clientContainer=read("VEngineClientStringTable001",a.client);
        a.distinct=out.tables&&a.clientContainer&&out.tables!=a.clientContainer;
    }
    out.engine=engine;out.server=server;out.engineSize=k.engine.size;out.serverSize=k.server.size;
    out.gameForward=ge!=server;out.engineForward=ee!=engine;
    if(!gfOk||!efOk)return "factory-owner-or-export";
    if(!a.common())return "core-interface-owner-or-factory";
    return nullptr;
}
// SPDX-License-Identifier: GPL-3.0-only
// Read only the two SDK creator owners. Never invoke either implementation.
#include "creator.hpp"
namespace {
HMODULE describeCreator(void* object,const Face& f,CreatorInfo& dst,void*& method,void*& storage){
    if(!f.reader||!object||!readable(object,sizeof(void*)))return nullptr;
    auto vt=*static_cast<void***>(object);
    if(!readable(vt,6*sizeof(void*)))return nullptr;
    storage=vt;
    method=vt[1];
    auto h=owner(method);
    if(!h)return nullptr;
    auto file=fullPath(pathOf(h)),exe=fullPath(pathOf(nullptr));
    if(file.empty()||exe.empty())return nullptr;
    auto base=exe.substr(0,exe.find_last_of(L"\\/"));
    auto pivot=file.find_last_of(L"\\/");
    if(pivot==wstring::npos)return nullptr;
    auto dir=file.substr(0,pivot),name=file.substr(pivot+1);
    dst.location=same(dir,base+L"\\bin")?"bin":same(dir,base+L"\\left4dead2\\bin")?"gamebin":
        same(dir,base)?"root":"outside";
    if(name.size()>0&&name.size()<sizeof dst.leaf){
        for(size_t i=0;i<name.size();++i){
            auto ch=name[i];
            dst.leaf[i]=(ch>=L'a'&&ch<=L'z')||(ch>=L'A'&&ch<=L'Z')||(ch>=L'0'&&ch<=L'9')||
              ch==L'_'||ch==L'-'||ch==L'.'?char(ch):'_';
        }
        dst.leaf[name.size()]=0;
    }
    // No files outside this isolated game's own binary directories.
    if(strcmp(dst.location,"outside")&&owner(method)==h){
        fileDigest(file,nullptr,dst.hash);
        DWORD handle=0,n=GetFileVersionInfoSizeW(file.c_str(),&handle);
        if(n&&n<=1024*1024){
            vector<unsigned char> resource(n);
            void* p=nullptr;UINT sz=0;
            if(GetFileVersionInfoW(file.c_str(),0,n,resource.data())&&
               VerQueryValueW(resource.data(),L"\\",&p,&sz)&&p&&sz>=sizeof(VS_FIXEDFILEINFO)){
                auto info=static_cast<VS_FIXEDFILEINFO*>(p);
                if(info->dwSignature==0xfeef04bd)sprintf_s(dst.version,"%u.%u.%u.%u",
                    HIWORD(info->dwFileVersionMS),LOWORD(info->dwFileVersionMS),
                    HIWORD(info->dwFileVersionLS),LOWORD(info->dwFileVersionLS));
            }
        }
    }
    return h;
}
}
void InspectCreators(const TRBinding& v,const Audit& a,CreatorProof& pair){
    void *sm=nullptr,*cm=nullptr,*sv=nullptr,*cv=nullptr;
    auto left=describeCreator(v.tables,a.server,pair.server,sm,sv);
    auto right=describeCreator(a.clientContainer,a.client,pair.client,cm,cv);
    pair.sameImage=left&&right&&left==right;
    pair.sameStorage=sv&&cv&&sv==cv;
    pair.sameMethod=sm&&cm&&sm==cm;
}
