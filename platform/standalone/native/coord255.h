// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Same-build in-process interface returned only by the joint MM:S owner.
// No sockets, console commands, external loader or override of engine getters.
namespace tr263 {
static constexpr const char* agreementName="TR263Listen_F3_003";
struct Agreement {
    virtual bool activate(void* edictList,int arg,int globals,int manager,int built,int edicts)=0;
    virtual bool observe(int tick,int slot,int uid,unsigned serial,int byUid,int bySerial,bool human,bool local)=0;
    virtual void departed(int slot,unsigned serial)=0;
    virtual void endMap()=0;
};
}