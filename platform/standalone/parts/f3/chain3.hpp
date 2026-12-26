// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstring>
#include "creator.hpp"
namespace tr263 {
inline bool exactProvider(const CreatorInfo& i){
    return !strcmp(i.location,"bin")&&!_stricmp(i.leaf,"left4neko.dll")&&
        !strcmp(i.version,"2.51.0.0")&&
        !strcmp(i.hash,"f6f80f514088deb8ccfdecd7cd9c2eb9b43fedafd7c529eb1fc9f7300c0d2b50");
}
inline bool sameChain(const Audit& a,const CreatorProof& pair){
    auto owned=[](const Face& f){
        return f.reader&&!f.writer&&!strcmp(f.object,"engine")&&!strcmp(f.storage,"engine")
            &&!strcmp(f.create,"other-image")&&!strcmp(f.find,"engine")&&
            !strcmp(f.get,"engine")&&!strcmp(f.count,"engine");
    };
    return a.readers()&&owned(a.server)&&owned(a.client)&&pair.sameImage&&pair.sameMethod&&
        pair.sameStorage&&exactProvider(pair.server)&&exactProvider(pair.client);
}
template<class Log> bool prove(const TRBinding& b,const Audit& a,Log log){
    CreatorProof proof;
    InspectCreators(b,a,proof);
    bool chain=sameChain(a,proof);
    return log("event=chain exact=%d image=%d storage=%d method=%d reader=%d nativeCreator=%d",
               chain,proof.sameImage,proof.sameStorage,proof.sameMethod,a.readers(),a.creator())&&chain;
}
}