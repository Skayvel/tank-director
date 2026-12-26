// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Called only by the Direct core, after its private Listen admission.
// Convert a single SDK-domain frame to the observed live step. No engine writes.
namespace tr305 {
inline bool within(float x,float y,float tol){return x>=y-tol && x<=y+tol;}
inline float privateDelta(float now,float last,float step,int cap,int tick){
    const float delta=now-last;
    if(cap!=255||tick<=0||!(step>=0.001f && step<=0.1f)||delta==0)return delta;
    constexpr float sdk=1.0f/30.0f;
    const bool sdkNow=within(now,float(tick)*sdk,0.003f);
    const bool sdkLast=within(last,float(tick-1)*sdk,0.003f);
    if(sdkNow && sdkLast && within(delta,sdk,0.003f))
        return step==sdk ? delta : step;
    // The game's time origin can change between adjacent frames. Only
    // compensate an observed single-frame 30/100 rebase; never catch up a pause.
    constexpr float fast=0.01f;
    if((step==fast && sdkLast && within(now,float(tick)*fast,0.003f)) ||
       (step==sdk && sdkNow && within(last,float(tick-1)*fast,0.003f)))return step;
    return delta;
}
}
