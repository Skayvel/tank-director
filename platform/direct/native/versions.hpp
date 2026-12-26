// SPDX-License-Identifier: GPL-3.0-only
// Test the existing build requirements in a running, disconnected Listen menu.
// These public source version records only contain the original expectations.
// xpbeats00-sudo/Left255Dead @ 04c0aba1dcbae67de298f9722b518ff38c63f2d1
// client/xpm64_client.cpp git blob 4c8ca4b0174e5f2036433c6debb5f7189d345e9d
// client/client_patches.inc git blob a3779d0c616515b91ae9712fb6769d76138afcf5
#pragma once
#include <cstdint>
#include <cstring>
namespace versions26 {
struct FixedVersion {
    bool client;
    uint32_t start, length;
    const uint8_t original[8];
    bool known(const uint8_t* data,size_t size)const{
        return data&&length&&length<=sizeof(original)&&size>=length&&start<=size-length&&
                memcmp(data+start,original,length)==0;
    }
};
constexpr FixedVersion build26770943[]={
    {false,349861u,3u,{131,248,32}},
    {false,349864u,6u,{15,143,236,3,0,0}},
    {true,2903210u,2u,{106,32}},
    {true,568239u,2u,{255,21}},
    {true,568446u,2u,{255,21}},
    {true,7169328u,1u,{1}},
};
static_assert(sizeof(build26770943)/sizeof(build26770943[0])==6);
struct Readiness {
    int engine=0,client=0;
    bool table=false,layout=false,native=false;
    bool accepted()const{return engine==2 && client==4 && table && layout && native;}
};
}
