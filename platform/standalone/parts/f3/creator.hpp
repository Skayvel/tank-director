// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ownership.hpp"
struct CreatorInfo{
    const char* location="unknown";
    char leaf[96]="unknown";
    char version[48]="unavailable";
    char hash[65]="unread";
};
struct CreatorProof{
    CreatorInfo server,client;
    bool sameImage=false,sameMethod=false,sameStorage=false;
};
void InspectCreators(const TRBinding&,const Audit&,CreatorProof&);
