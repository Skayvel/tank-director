// SPDX-License-Identifier: GPL-3.0-or-later
// Optional second public method. The build validates the order and ABI
// against the pinned ServerGameClients003 declaration in public/eiface.h.
#pragma once
#ifndef TR_HUMAN_METHOD
#error Run build_limits.py to check the SDK interface
#endif
static_assert(TR_HUMAN_METHOD==18,"Unexpected SDK");
struct __single_inheritance SH_MFHCls(TRHumans);
using HumanCallback=int (SH_MFHCls(TRHumans)::*)();
namespace SourceHook {
    template<> inline void GetFuncInfo<HumanCallback>(HumanCallback,MemFuncInfo &info) {
        info=MemFuncInfo{true,0,0,0};
    }
}
SH_DECL_MANUALHOOK0(TRHumans, TR_HUMAN_METHOD, 0, 0, int);
using HumanManager=SH_MFHCls(TRHumans);
static_assert(sizeof(HumanManager)==sizeof(void *) && sizeof(HumanCallback)==sizeof(void *),"Win32");
static_assert(TR_SAME(decltype(&HumanManager::Func),HumanCallback),"Unexpected human slot signature");
struct HumanDescription final: public SourceHook::IHookManagerInfo {
    bool good=false;
    void SetInfo(int version,int off,int idx,SourceHook::ProtoInfo *proto,void *callback) override {
        good=version==SH_HOOKMAN_VERSION && off==0 && idx==TR_HUMAN_METHOD && callback &&
            proto && proto->numOfParams==0 && proto->retPassInfo.size==sizeof(int);
    }
};
static bool CheckHumanRegistration() {
    if (!g_SHPtr || g_SHPtr->GetIfaceVersion()!=SH_IFACE_VERSION
        || g_SHPtr->GetImplVersion()<SH_IMPL_VERSION || !HumanManager::ms_MFI.isVirtual) return false;
    SourceHook::MemFuncInfo self{false,-1,-1,-1};
    SourceHook::GetFuncInfo(&HumanManager::Func,self);
    if (!self.isVirtual || self.thisptroffs || self.vtblindex || self.vtbloffs) return false;
    HumanDescription check;
    return HumanManager::HookManPubFunc(false,&check)==0 && check.good;
}
static unsigned humanCalls,changes;
static int AfterHumans() {
    const int before=META_RESULT_ORIG_RET(int);
    const int slots=Physical();
    const int agree=tr::HumanTarget(before,slots,profile,humanRequest,negotiated && slots==profile && TR251_Matches(slots,false));
    const bool change=agree!=before && META_RESULT_STATUS<MRES_OVERRIDE;
    ++humanCalls;
    if (change) ++changes;
    if (g_SMAPI && (humanCalls<=4 || (change && changes==1)))
        g_SMAPI->ConPrintf("[TRLimits] humans_query=%u game=%d requested=%d physical=%d response=%d changed=%d\n",
            humanCalls,before,humanRequest,slots,change?agree:before,int(change));
    if (change) RETURN_META_VALUE(MRES_OVERRIDE,agree);
    RETURN_META_VALUE(MRES_IGNORED,before);
}
