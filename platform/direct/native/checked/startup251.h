// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "limits_policy.h"
namespace tr {
// The startup answers belong to the game DLL. A later, one-shot console
// callback uses only the already parsed profile. No console-supplied total.
struct Startup {
    bool seen=false, committed=false, invalid=false;
    int wanted=0;
    bool observe(Limits x) {
        seen=true;
        invalid |= x.minimum!=18 || x.maximum!=18 || x.initial!=18;
        return !invalid;
    }
    template<class Server> const char *allocate(Server &sv,int total) {
        if (committed || invalid || !seen || !Total(total)) return "phase-or-profile";
        invalid=true;
        if (!sv.bound()) return "server-identity";
        if (sv.active() || sv.connected()!=0 || sv.count()!=0) return "not-empty-cold";
        const int previous=sv.capacity();
        if (previous!=18 || sv.minimum()!=18 || sv.upper()!=18) return "stock-range";
        sv.setUpper(total);
        sv.set(total);
        if (sv.capacity()!=total || sv.upper()!=total || sv.minimum()!=18 ||
            sv.count()!=0 || sv.connected()!=0) {
            sv.setUpper(18);
            sv.set(previous);
            return sv.capacity()==previous && sv.upper()==18 ? "readback-rolled-back":"rollback-failed";
        }
        wanted=total;
        committed=true;
        invalid=false;
        return nullptr;
    }
    template<class Server> bool matches(Server &sv,int globals) const {
        if (!committed || invalid || wanted!=globals || !sv.bound() ||
            sv.capacity()!=wanted || sv.upper()!=wanted || sv.minimum()!=18) return false;
        const int used=sv.connected(), slots=sv.count();
        return used>=0 && slots>=used && slots<=wanted;
    }
};
template<class Table> bool fill(Table *t) {
    if (!t || t->GetMaxStrings()!=256 || t->GetNumStrings()!=0) return false;
    for (int i=0;i<256;++i) {
        char key[8];
        sprintf_s(key,"%d",i);
        if (t->AddString(true,key,-1,nullptr)!=i) return false;
    }
    if (t->GetNumStrings()!=256 || t->GetEntryBits()!=8) return false;
    for (int i=0;i<256;++i) {
        char key[8];
        sprintf_s(key,"%d",i);
        auto value=t->GetString(i);
        if (!value || strcmp(value,key) || t->FindStringIndex(key)!=i) return false;
    }
    return true;
}
}
