// SPDX-License-Identifier: GPL-3.0-only
// Public hl2sdk-l4d2 read-only compile adapter for endpoint_link.hpp.
// Uses ONLY public hl2sdk-l4d2 headers and VClientEntityList003 methods:
//   - IClientEntityList::GetClientNetworkable(int entnum)
//   - IClientEntityList::GetClientNetworkableFromHandle(CBaseHandle hEnt)
//
// Deliberately does NOT include iclientnetworkable.h, client_class.h, or icliententity.h
// so IClientNetworkable remains an incomplete type at compile time.
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "endpoint_link.hpp"

// Public hl2sdk-l4d2 headers only.
#include "const.h"
#include "basehandle.h"
#include "icliententitylist.h"
#include "edict.h"
#include "eiface.h"
#include "game/server/iplayerinfo.h"
#include "cdll_int.h"

namespace endpoint_links::sdk {

namespace detail {

template <class T, class = void>
struct IsCompleteType : std::false_type {};

template <class T>
struct IsCompleteType<T, std::void_t<decltype(sizeof(T))>> : std::true_type {};

constexpr bool sameLiteral(const char* a, const char* b) noexcept {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == *b;
}

} // namespace detail

// Compile-time conformance assertions against cached official hl2sdk-l4d2 headers.
static_assert(sizeof(void*) == 4, "Target ABI must be Windows x86 (32-bit pointers).");
static_assert(sizeof(CBaseHandle) == 4, "hl2sdk-l4d2 CBaseHandle must be 4 bytes.");
static_assert(sizeof(player_info_t) == 144, "hl2sdk-l4d2 player_info_t must be 144 bytes.");
static_assert(ABSOLUTE_PLAYER_LIMIT == kAbsolutePlayerLimit, "ABSOLUTE_PLAYER_LIMIT mismatch.");
static_assert(MAX_EDICT_BITS == kMaxEdictBits, "MAX_EDICT_BITS mismatch.");
static_assert(MAX_EDICTS == kMaxEdicts, "MAX_EDICTS mismatch.");
static_assert(NUM_ENT_ENTRY_BITS == kEntEntryBits, "NUM_ENT_ENTRY_BITS mismatch.");
static_assert(NUM_ENT_ENTRIES == kNumEntEntries, "NUM_ENT_ENTRIES mismatch.");
static_assert(ENT_ENTRY_MASK == kEntEntryMask, "ENT_ENTRY_MASK mismatch.");
static_assert(NUM_SERIAL_NUM_BITS == kHandleSerialBits, "NUM_SERIAL_NUM_BITS mismatch.");
static_assert(NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS == kNetworkSerialBits,
              "NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS mismatch.");
static_assert(INVALID_EHANDLE_INDEX == kInvalidEHandleIndex, "INVALID_EHANDLE_INDEX mismatch.");
static_assert(detail::sameLiteral(VCLIENTENTITYLIST_INTERFACE_VERSION, "VClientEntityList003"),
              "VCLIENTENTITYLIST_INTERFACE_VERSION must be VClientEntityList003.");
static_assert(!detail::IsCompleteType<IClientNetworkable>::value,
              "IClientNetworkable must stay incomplete to make dereferencing ill-formed.");
static_assert(!detail::IsCompleteType<IClientEntity>::value,
              "IClientEntity must stay incomplete to forbid entity/resource reads.");

// Construct a validated hl2sdk-l4d2 CBaseHandle from (slot, 10-bit network serial).
inline bool makeSdkNetworkHandle(int slot, int networkSerial10, CBaseHandle& out) noexcept {
    out.Term();
    std::uint32_t expectedRaw = kInvalidEHandleIndex;
    if (!encodeNetworkHandleRaw(slot, networkSerial10, expectedRaw)) {
        return false;
    }
    CBaseHandle handle(slot, networkSerial10);
    if (!handle.IsValid()) {
        return false;
    }
    if (handle.GetEntryIndex() != slot || handle.GetSerialNumber() != networkSerial10) {
        return false;
    }
    if (static_cast<std::uint32_t>(handle.ToInt()) != expectedRaw) {
        return false;
    }
    out = handle;
    return true;
}

// Verify stability of a borrowed client CreateInterface factory for VClientEntityList003 only.
// Does not load modules, search memory, or persist pointers globally.
template <class FactoryFn>
inline IClientEntityList* queryStableEntityList003(FactoryFn&& factory) noexcept {
    using Decayed = std::decay_t<FactoryFn>;
    if constexpr (std::is_pointer_v<Decayed> || std::is_constructible_v<bool, const Decayed&>) {
        if (!factory) {
            return nullptr;
        }
    }
    int rc1 = -1;
    int rc2 = -1;
    void* const p1 = factory(VCLIENTENTITYLIST_INTERFACE_VERSION, &rc1);
    void* const p2 = factory(VCLIENTENTITYLIST_INTERFACE_VERSION, &rc2);
    if (!p1 || p1 != p2 || rc1 != IFACE_OK || rc2 != IFACE_OK) {
        return nullptr;
    }
    return static_cast<IClientEntityList*>(p1);
}

// Minimal read-only adapter over public VClientEntityList003.
// Borrows IClientEntityList* for the duration of one synchronous call only.
class ClientEntityList003Adapter final {
public:
    explicit ClientEntityList003Adapter(IClientEntityList* list) noexcept : list_(list) {}
    ClientEntityList003Adapter(const ClientEntityList003Adapter&) = delete;
    ClientEntityList003Adapter& operator=(const ClientEntityList003Adapter&) = delete;

    bool isAvailable() const noexcept { return list_ != nullptr; }

    const void* networkableByIndexOpaque(int slot) const noexcept {
        if (!list_ || slot < 1 || slot > kAbsolutePlayerLimit || slot >= MAX_EDICTS) {
            return nullptr;
        }
        IClientNetworkable* const net = list_->GetClientNetworkable(slot);
        return static_cast<const void*>(net);
    }

    const void* networkableByHandleOpaque(int slot, int networkSerial10) const noexcept {
        if (!list_) {
            return nullptr;
        }
        CBaseHandle handle;
        if (!makeSdkNetworkHandle(slot, networkSerial10, handle)) {
            return nullptr;
        }
        IClientNetworkable* const net = list_->GetClientNetworkableFromHandle(handle);
        return static_cast<const void*>(net);
    }

private:
    IClientEntityList* const list_;
};

// Host-supplied read-only lookup for SM serial and host generation without coupling to SM headers.
struct HostPlayerMeta {
    std::uint32_t smSerial = kInvalidSmSerial;
    std::uint64_t generation = 0;
    bool valid = false;
};

using ReadHostPlayerMetaFn = bool (*)(void* userData, int slot, HostPlayerMeta& out) noexcept;
using IsMainThreadFn = bool (*)(void* userData) noexcept;

// Borrowed public hl2sdk-l4d2 read-only references for one synchronous main-thread frame check.
template <class EngineServerT = IVEngineServer, class EngineClientT = IVEngineClient>
struct BasicBorrowedSdkView {
    IPlayerInfoManager* playerInfoMgr = nullptr;
    EngineServerT* engineServer = nullptr;
    EngineClientT* engineClient = nullptr;
    edict_t* edicts = nullptr;
    int edictCount = 0;
    int activeCapacity = 0;
    std::uint64_t mapEpoch = 0;
    std::uint64_t frameSequence = 0;
    bool inActiveFrame = false;
    bool serverActivated = false;
    ReadHostPlayerMetaFn readHostMeta = nullptr;
    IsMainThreadFn isMainThread = nullptr;
    void* userData = nullptr;
};

using BorrowedSdkView = BasicBorrowedSdkView<IVEngineServer, IVEngineClient>;

// Read-only SDK StateReader performing symmetric pre/post read-back from public hl2sdk-l4d2 interfaces.
template <class EngineServerT = IVEngineServer, class EngineClientT = IVEngineClient>
class BasicSdkStateReader final {
public:
    explicit BasicSdkStateReader(const BasicBorrowedSdkView<EngineServerT, EngineClientT>& view) noexcept
        : view_(view) {}
    BasicSdkStateReader(const BasicSdkStateReader&) = delete;
    BasicSdkStateReader& operator=(const BasicSdkStateReader&) = delete;

    bool readContext(FrameContext& out) const noexcept {
        out = FrameContext{};
        if (!view_.playerInfoMgr || !view_.engineServer || !view_.engineClient || !view_.edicts) {
            return false;
        }
        if (!isValidCapacity(view_.activeCapacity) ||
            view_.edictCount <= view_.activeCapacity ||
            view_.edictCount > MAX_EDICTS) {
            return false;
        }
        const bool onMain = view_.isMainThread ? view_.isMainThread(view_.userData) : false;
        CGlobalVars* const globals = view_.playerInfoMgr->GetGlobalVars();
        if (!globals || globals->bMapLoadFailed || globals->pEdicts != view_.edicts ||
            globals->maxEntities < view_.edictCount || globals->maxEntities > MAX_EDICTS) {
            return false;
        }
        const bool dedicated = view_.engineServer->IsDedicatedServer();
        const bool connected = view_.engineClient->IsConnected();
        const bool inGame = connected && view_.engineClient->IsInGame();
        const int globalMax = globals->maxClients;
        const int clientMax = inGame ? view_.engineClient->GetMaxClients() : 0;
        const int localSlot = inGame ? view_.engineClient->GetLocalPlayer() : 0;

        out.mapEpoch = view_.mapEpoch;
        out.frameSequence = view_.frameSequence;
        out.tick = globals->tickcount;
        out.serverCount = globals->serverCount;
        out.activeCapacity = (globalMax == view_.activeCapacity && clientMax == view_.activeCapacity)
                                 ? view_.activeCapacity
                                 : 0;
        out.localHostSlot = localSlot;
        out.mainThread = onMain;
        out.inActiveFrame = view_.inActiveFrame;
        out.listenActive = (!dedicated) && view_.serverActivated;
        out.clientConnected = connected;
        out.clientInGame = inGame;
        return true;
    }

    bool readPlayer(int slot, ConfirmedPlayerIdentity& out) const noexcept {
        out = ConfirmedPlayerIdentity{};
        if (!view_.playerInfoMgr || !view_.engineServer || !view_.edicts || !view_.readHostMeta) {
            return false;
        }
        if (!isValidPlayerSlot(slot, view_.activeCapacity) || slot >= view_.edictCount) {
            return false;
        }
        edict_t* const edict = view_.edicts + slot;
        const bool isFree = edict->IsFree();
        if (isFree) {
            out.slot = slot;
            out.present = false;
            out.edictFree = true;
            return true;
        }

        IPlayerInfo* const info = view_.playerInfoMgr->GetPlayerInfo(edict);
        if (!info || !info->IsConnected()) {
            out.slot = slot;
            out.present = false;
            out.edictFree = false;
            return true;
        }

        const int infoUid = info->GetUserID();
        const int engineUid = view_.engineServer->GetPlayerUserId(edict);
        if (infoUid <= 0 || infoUid != engineUid) {
            return false;
        }

        HostPlayerMeta meta{};
        if (!view_.readHostMeta(view_.userData, slot, meta) || !meta.valid) {
            return false;
        }

        out.slot = slot;
        out.uid = infoUid;
        out.smSerial = meta.smSerial;
        out.generation = meta.generation;
        out.networkSerial = edict->m_NetworkSerialNumber;
        out.present = true;
        out.edictFree = false;
        out.fakeClient = info->IsFakeClient();
        return true;
    }

    ClientPlayerCheck checkClientPlayerIdentity(int slot, int uid, bool fakeClient) const noexcept {
        if (!view_.engineClient || !isValidPlayerSlot(slot, view_.activeCapacity) || uid <= 0) {
            return ClientPlayerCheck::Unavailable;
        }
        if (!view_.engineClient->IsConnected() || !view_.engineClient->IsInGame()) {
            return ClientPlayerCheck::Disagreed;
        }
        player_info_t pi{};
        if (!view_.engineClient->GetPlayerInfo(slot, &pi)) {
            return ClientPlayerCheck::Disagreed;
        }
        if (pi.userID != uid || pi.fakeplayer != fakeClient) {
            return ClientPlayerCheck::Disagreed;
        }
        if (view_.engineClient->GetPlayerForUserID(uid) != slot) {
            return ClientPlayerCheck::Disagreed;
        }
        return ClientPlayerCheck::Agreed;
    }

private:
    const BasicBorrowedSdkView<EngineServerT, EngineClientT>& view_;
};

using SdkStateReader = BasicSdkStateReader<IVEngineServer, IVEngineClient>;

// Convenience read-only entry point combining BasicSdkStateReader and ClientEntityList003Adapter.
template <class EngineServerT = IVEngineServer, class EngineClientT = IVEngineClient>
inline VerificationResult verifyWithPublicSdk(
    const ConfirmedPlayerIdentity& expected,
    const FrameContext& expectedContext,
    const BasicBorrowedSdkView<EngineServerT, EngineClientT>& sdkView,
    IClientEntityList* entityList,
    const SlotHistoryAnchor* previousSlot = nullptr) noexcept {
    BasicSdkStateReader<EngineServerT, EngineClientT> reader(sdkView);
    ClientEntityList003Adapter listAdapter(entityList);
    return verifyPlayerClientEntityLink(expected, expectedContext, reader, listAdapter, previousSlot);
}

} // namespace endpoint_links::sdk
