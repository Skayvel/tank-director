// SPDX-License-Identifier: Zlib
// Only the public loader request dispatcher, using fake objects and no game DLL.
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include "one_factory.hpp"
using namespace std;
struct IServerGameDLL {int tag;};
struct ISource2ServerConfig {};
using QueryValveInterface=void*(*)(const char*,int*);
static int calls=0,binds=0,loads=0,reuses=0,attempts=0;
bool g_is_source2=false;
int game_info_detected=1,gamedll_version=0;
int gamedll_path_count=1;
void* gamedll_lib=nullptr;
IServerGameDLL service{17},*gamedll_iface=nullptr;
ISource2ServerConfig* config_iface=nullptr;
QueryValveInterface gamedll_qvi=nullptr;
void* gamedll_bridge=nullptr;
const char* gamedll_paths[]={"fixture"};
void* gamedll_libs[]={nullptr};
LocalFactory once263;
static bool directTest=true;
bool localLaunch263(){return directTest;}
bool logLine263(const char* event,int){
    if(!strcmp(event,"reuse"))++reuses;
    return true;
}
bool mm_DetectGameInformation(){return true;}
void mm_LogFatal(const char*,...){std::abort();}
void mm_FreeCachedLibraries(){}
void mm_PatchConnect(bool){std::abort();}
void mm_PatchAllowDedicated(bool){std::abort();}
// Do not touch a dispatch table or any pointer address. This simply counts registrations.
void mm_PatchDllInit(bool){++binds;}
void* mm_LoadLibrary(const char*,char*,size_t){++loads;return &service;}
void* fakePublicQuery(const char* n,int* ret){
    ++calls;
    if(ret)*ret=1;
    if(std::strcmp(n,"ServerGameDLL005"))return nullptr;
    if(ret)*ret=0;
    return &service;
}
void* mm_GetLibAddress(void*,const char*){return reinterpret_cast<void*>(&fakePublicQuery);}
static unsigned plainCount=0;
void finishStock305(){}
void* stockService305(void* p,void(*)()){++plainCount;return p;}
#include "requests.inc"
int main(int argc,char**){
#if FIXED
    if(argc==2){
        directTest=false;
        int status=0;
        if(mm_GameDllRequest("ServerGameDLL009",&status)||status!=1)return 30;
        if(mm_GameDllRequest("ServerGameDLL005",&status)!=&service||status)return 31;
        directTest=true; // a late change must not switch to private mode
        for(int i=0;i<5;i++){
            if(mm_GameDllRequest("ServerGameDLL005",&status)!=&service||status)return 32;
        }
        if(mm_GameDllRequest("Other",&status)||status!=1||binds||loads!=1||reuses||plainCount!=1||once263.tries)return 33;
        puts("PASS stock service available, no private initialization");
        return 0;
    }
#endif
    int r=0;
    if(mm_GameDllRequest("ServerGameDLL009",&r)||r!=1)return 1;
    for(int i=0;i<5;i++){
        r=1;++attempts;
        if(mm_GameDllRequest("ServerGameDLL005",&r)!=&service||r)return 2;
    }
    if(mm_GameDllRequest("ServerGameDLL004",nullptr)!=nullptr)return 3;
    if(mm_GameDllRequest("NonGameInterface",&r)||r!=1)return 4;
#if FIXED
    if(binds!=1||reuses!=4||calls!=3||loads!=1||!once263.begin()||once263.begin())return 5;
    LocalFactory none;
    if(none.begin())return 6;
    LocalFactory other;
    if(other.bind("ServerGameDLL004",&service))return 7;
    LocalFactory noService;
    if(noService.bind("ServerGameDLL005",nullptr))return 8;
    LocalFactory high;
    for(int i=0;i<64;i++)if(high.ask("ServerGameDLL009")!=LocalFactory::First)return 9;
    if(high.ask("ServerGameDLL005")!=LocalFactory::Refuse)return 10;
#else
    if(binds!=5||reuses!=0)return 11;
#endif
    std::printf("PASS no engine; fixed=%d; successful requests=%d registrations=%d reuses=%d\n",
        FIXED,attempts,binds,reuses);
}
