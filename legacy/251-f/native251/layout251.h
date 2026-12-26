// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <cstring>
namespace layout {
// Build 26770943 only. Both InitMaxClients callers supply this same receiver.
// Validate the original argument order, guard, range stores, virtual dispatch,
// read interfaces and setter. Test the exact same predicates on inert sections.
constexpr unsigned server=0x645558,vtable=0x37af64,lower=0x224,upper=0x228,setter=0x122950;
inline bool valid(const uint8_t *p,unsigned size,uintptr_t load) {
    if (!p || size!=0x73f000 || load>UINT32_MAX-size) return false;
    auto address=[&](unsigned pos,unsigned offset) {
        uint32_t value;
        memcpy(&value,p+pos,4);
        return value==load+offset;
    };
    auto eq=[&](unsigned pos,const char *s,unsigned n){return !memcmp(p+pos,s,n);};
    return p[0x122466]==0xb9 && address(0x122467,server) && eq(0x12246b,"\xe8\x80\xfb\xff\xff",5)
        && p[0x122b6b]==0xb9 && address(0x122b6c,server) && eq(0x122b70,"\xe8\x7b\xf4\xff\xff",5)
        && address(0x1248ce,vtable)
        && eq(0x12201e,"\x8d\x55\xf4\x52\x8d\x55\xf8\x52\x8d\x55\xfc\x52\xff\xd0",14)
        && eq(0x122051,"\x8b\x55\xf8\x3b\xc2\x7f\x05\x39\x55\xf4\x7e\x15",12)
        && eq(0x122072,"\x83\xfa\x20\x7e\x15\x6a\x20",7)
        && eq(0x12208c,"\x89\x87\x24\x02\x00\x00\x89\x97\x28\x02\x00\x00",12)
        && eq(0x12212a,"\x8b\x17\x8b\x82\x94\x00\x00\x00\x56\x8b\xcf\xff\xd0",13)
        && address(vtable+2*4,0x135150) && address(vtable+5*4,0x134660)
        && address(vtable+6*4,0x04e870) && address(vtable+7*4,0x2670)
        && address(vtable+21*4,0x2c00) && address(vtable+22*4,0x1249f0)
        && address(vtable+0x94,setter)
        && eq(0x134660,"\x8b\x81\x04\x01\x00\x00\xc3",7)
        && eq(0x2670,"\x8b\x81\x20\x01\x00\x00\xc3",7)
        && eq(setter,"\x55\x8b\xec\x56\x8b\xf1\x8b\x86\x28\x02\x00\x00\x8b\x4d\x08\x3b\xc8\x7f\x0c\x8b\x86\x24\x02\x00\x00\x3b\xc8\x7c\x02\x8b\xc1\x89\x86\x04\x01\x00\x00",37);
}
}
