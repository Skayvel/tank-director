// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace tr {
struct Limits { int minimum,maximum,initial; };
constexpr bool Supported(Limits in) {
    return in.minimum>=1 && in.initial>=in.minimum && in.maximum>=in.initial
        && in.maximum>=1 && in.maximum<=32;
}
constexpr int Decimal(const wchar_t *s) {
    if (!s || !*s || *s==L'0') return -1;
    int v=0;
    for (; *s; ++s) {
        if (*s<L'0' || *s>L'9') return -1;
        v=v*10+(*s-L'0');
        if (v>255) return -1;
    }
    return v;
}
constexpr bool Total(int n) {return 33<=n && n<=255;}
constexpr bool Matches(int profile,int requested) {return Total(profile) && requested==profile;}
constexpr Limits Propose(Limits in,int selected) {
    (void)selected; return in;
}
constexpr int HumanTarget(int orig,int actual,int profile,int requested,bool ready) {
    return ready && Total(profile) && actual==profile && requested==profile && orig>0 && orig<=profile ? profile:orig;
}
}
