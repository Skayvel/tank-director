// SPDX-License-Identifier: Zlib
// TR263 F14. New local code. Treat repeated requests for the same
// ServerGameDLL version as lookups. Give each initialization a single owner.
#pragma once
#include <cstring>
struct LocalFactory {
    enum Step { First, Again, Refuse };
    unsigned tries=0, repeats=0, entries=0;
    void* picked=nullptr;
    const char* error=nullptr;
    Step ask(const char* name) {
        if(error||++tries>64){error="request-limit";return Refuse;}
        if(!picked)return First;
        if(std::strcmp(name,"ServerGameDLL005")!=0)return Refuse;
        ++repeats;
        return Again;
    }
    bool bind(const char* name,void* service) {
        if(!service||picked||error||std::strcmp(name,"ServerGameDLL005")){
            error="binding";return false;
        }
        picked=service;
        return true;
    }
    bool begin(){
        if(!picked||++entries!=1||error){error="repeated-or-invalid-init";return false;}
        return true;
    }
};
