// SPDX-License-Identifier: GPL-3.0-only
// Independent read-only client entity serial verification header for TR263.
// Scope: prove ONLY whether a server-confirmed player corresponds to the SAME
// non-null opaque client networkable via public VClientEntityList003
// GetClientNetworkable(index) and GetClientNetworkableFromHandle(CBaseHandle).
//
// Hard invariants:
// - Never dereference any client entity/networkable pointer.
// - Never read ClientClass, entity properties, dormancy, visibility, or player resources.
// - Never synthesize empty-slot players or cache client pointers across calls/frames.
// - Never modify capacity, allocate slots, issue bot/player requests, or mutate game state.
// - Return Verdict::Unknown whenever public SDK contracts cannot prove sameness.
#pragma once

#include <cstdint>
#include <array>

namespace endpoint_links {

// Public Source / hl2sdk-l4d2 constants (verified statically in endpoint_link_sdk.hpp).
inline constexpr int kAbsolutePlayerLimit = 255;       // ABSOLUTE_PLAYER_LIMIT
inline constexpr int kMaxEdictBits = 11;               // MAX_EDICT_BITS
inline constexpr int kMaxEdicts = 1 << kMaxEdictBits;  // MAX_EDICTS = 2048
inline constexpr int kEntEntryBits = kMaxEdictBits + 1; // NUM_ENT_ENTRY_BITS = 12
inline constexpr int kNumEntEntries = 1 << kEntEntryBits; // NUM_ENT_ENTRIES = 4096
inline constexpr std::uint32_t kEntEntryMask = (1u << kEntEntryBits) - 1u; // 0xFFF
inline constexpr int kHandleSerialBits = 32 - kEntEntryBits; // NUM_SERIAL_NUM_BITS = 20
inline constexpr int kNetworkSerialBits = 10;          // NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS
inline constexpr int kNetworkSerialCount = 1 << kNetworkSerialBits; // 1024
inline constexpr int kNetworkSerialMax = kNetworkSerialCount - 1;   // 1023 (0x3FF)
inline constexpr std::uint32_t kInvalidEHandleIndex = 0xFFFFFFFFu;  // INVALID_EHANDLE_INDEX
inline constexpr std::uint32_t kInvalidSmSerial = 0xFFFFFFFFu;      // SourceMod INVALID_SERIAL

// Strict slot validation: players are 1..activeCapacity (<= 255). Slot 0 is never a player.
constexpr bool isValidCapacity(int activeCapacity) noexcept {
    return activeCapacity >= 1 && activeCapacity <= kAbsolutePlayerLimit;
}

constexpr bool isValidPlayerSlot(int slot, int activeCapacity) noexcept {
    return isValidCapacity(activeCapacity) && slot >= 1 && slot <= activeCapacity && slot < kMaxEdicts;
}

// Strict 10-bit networked edict serial validation: [0, 1023].
// Note: 0 is a valid 10-bit networked serial (e.g. after 1023 -> 0 wrap-around).
// Out-of-range values (< 0 or >= 1024) are NEVER masked/truncated silently.
constexpr bool isValidNetworkSerial10(int networkSerial) noexcept {
    return networkSerial >= 0 && networkSerial <= kNetworkSerialMax;
}

// Next 10-bit networked serial under natural wrap-around (1023 -> 0).
constexpr int nextNetworkSerial10(int networkSerial) noexcept {
    return (networkSerial + 1) & kNetworkSerialMax;
}

// Produces a guaranteed distinct valid 10-bit serial for negative handle-discrimination probing.
// Never returns negative or > 1023 when input is in [0, 1023].
constexpr int probeMismatchNetworkSerial10(int networkSerial) noexcept {
    return (networkSerial ^ 1) & kNetworkSerialMax;
}

// SourceMod 251-f 8+24-bit player serial format:
//   low  8 bits: slot index (1..255)
//   high 24 bits: per-connection counter (skipping 0xFFFFFF for slot 255 to avoid 0xFFFFFFFF sentinel)
// This is completely distinct from edict_t::m_NetworkSerialNumber (10-bit [0, 1023]).
constexpr bool isValidSmSerialForSlot(std::uint32_t smSerial, int slot) noexcept {
    return slot >= 1 && slot <= kAbsolutePlayerLimit &&
           smSerial != 0u && smSerial != kInvalidSmSerial &&
           (smSerial & 0xFFu) == static_cast<std::uint32_t>(slot);
}

// Pure 32-bit CBaseHandle raw word encoding matching hl2sdk-l4d2 public/basehandle.h:
//   m_Index = iEntry | (iSerialNumber << NUM_ENT_ENTRY_BITS)
constexpr bool encodeNetworkHandleRaw(int slot, int networkSerial, std::uint32_t& rawOut) noexcept {
    rawOut = kInvalidEHandleIndex;
    if (slot < 1 || slot > kAbsolutePlayerLimit || slot >= kMaxEdicts) {
        return false;
    }
    if (!isValidNetworkSerial10(networkSerial)) {
        return false;
    }
    const std::uint32_t encoded =
        static_cast<std::uint32_t>(slot) |
        (static_cast<std::uint32_t>(networkSerial) << kEntEntryBits);
    if (encoded == kInvalidEHandleIndex) {
        return false;
    }
    if (static_cast<int>(encoded & kEntEntryMask) != slot) {
        return false;
    }
    if (static_cast<int>(encoded >> kEntEntryBits) != networkSerial) {
        return false;
    }
    rawOut = encoded;
    return true;
}

constexpr int decodeHandleEntryIndex(std::uint32_t raw) noexcept {
    return static_cast<int>(raw & kEntEntryMask);
}

constexpr int decodeHandleSerialNumber(std::uint32_t raw) noexcept {
    return static_cast<int>(raw >> kEntEntryBits);
}

// Map and single-frame execution context checked symmetrically before and after client queries.
struct FrameContext {
    std::uint64_t mapEpoch = 0;      // Monotonically increasing local map epoch (> 0)
    std::uint64_t frameSequence = 0; // Monotonically increasing host frame sequence (> 0)
    int tick = -1;                   // Current simulation tick (>= 0)
    int serverCount = 0;             // CGlobalVars::serverCount (0 allowed in pure model; must stay invariant pre/post)
    int activeCapacity = 0;          // Active player slot limit for this map (1..255)
    int localHostSlot = 0;           // Local listen-server host slot (must be 1)
    bool mainThread = false;         // Caller is on the engine main thread
    bool inActiveFrame = false;      // Synchronous active simulation frame
    bool listenActive = false;       // Local listen server (non-dedicated) and activated
    bool clientConnected = false;    // Local client connected
    bool clientInGame = false;       // Local client in-game

    constexpr bool hasCompleteCoordinates() const noexcept {
        return mapEpoch > 0 && frameSequence > 0 && tick >= 0 &&
               isValidCapacity(activeCapacity) && localHostSlot == 1;
    }

    constexpr bool isActiveListenState() const noexcept {
        return inActiveFrame && listenActive && clientConnected && clientInGame;
    }

    constexpr bool operator==(const FrameContext& o) const noexcept {
        return mapEpoch == o.mapEpoch &&
               frameSequence == o.frameSequence &&
               tick == o.tick &&
               serverCount == o.serverCount &&
               activeCapacity == o.activeCapacity &&
               localHostSlot == o.localHostSlot &&
               mainThread == o.mainThread &&
               inActiveFrame == o.inActiveFrame &&
               listenActive == o.listenActive &&
               clientConnected == o.clientConnected &&
               clientInGame == o.clientInGame;
    }

    constexpr bool operator!=(const FrameContext& o) const noexcept {
        return !(*this == o);
    }
};

// Server-confirmed player identity and edict 10-bit network serial.
// Value-only snapshot; contains no pointers and never represents an empty slot.
struct ConfirmedPlayerIdentity {
    int slot = 0;                              // 1..activeCapacity (<= 255)
    int uid = 0;                               // > 0 server-confirmed UserID
    std::uint32_t smSerial = kInvalidSmSerial; // SourceMod 8+24 serial (NOT network serial)
    std::uint64_t generation = 0;              // > 0 host/roster monotonic identity generation
    int networkSerial = -1;                    // edict_t::m_NetworkSerialNumber, strict [0, 1023]
    bool present = false;                      // Must be true (never fabricate empty players)
    bool edictFree = true;                     // Must be false (edict must be occupied)
    bool fakeClient = false;                   // Human vs bot flag (checked pre/post)

    constexpr bool operator==(const ConfirmedPlayerIdentity& o) const noexcept {
        return slot == o.slot &&
               uid == o.uid &&
               smSerial == o.smSerial &&
               generation == o.generation &&
               networkSerial == o.networkSerial &&
               present == o.present &&
               edictFree == o.edictFree &&
               fakeClient == o.fakeClient;
    }

    constexpr bool operator!=(const ConfirmedPlayerIdentity& o) const noexcept {
        return !(*this == o);
    }
};

// Value-only per-slot history anchor used solely to detect reuse and 10-bit wrap-around aliasing.
// Strictly pointer-free: never caches any client or server pointer.
struct SlotHistoryAnchor {
    std::uint64_t mapEpoch = 0;
    int slot = 0;
    int uid = 0;
    std::uint32_t smSerial = kInvalidSmSerial;
    std::uint64_t generation = 0;
    int networkSerial = -1;
    bool valid = false;

    static constexpr SlotHistoryAnchor fromConfirmed(std::uint64_t mapEpoch,
                                                     const ConfirmedPlayerIdentity& id) noexcept {
        SlotHistoryAnchor a{};
        if (mapEpoch > 0 && id.present && !id.edictFree &&
            id.slot >= 1 && id.slot <= kAbsolutePlayerLimit &&
            id.uid > 0 && id.generation > 0 &&
            isValidSmSerialForSlot(id.smSerial, id.slot) &&
            isValidNetworkSerial10(id.networkSerial)) {
            a.mapEpoch = mapEpoch;
            a.slot = id.slot;
            a.uid = id.uid;
            a.smSerial = id.smSerial;
            a.generation = id.generation;
            a.networkSerial = id.networkSerial;
            a.valid = true;
        }
        return a;
    }
};

// Optional pointer-free value table tracking prior slot identities within one map epoch.
// Clears completely on map epoch transition.
class SlotHistoryTracker {
public:
    void reset() noexcept {
        mapEpoch_ = 0;
        for (auto& entry : entries_) {
            entry = SlotHistoryAnchor{};
        }
    }

    void beginMap(std::uint64_t newMapEpoch) noexcept {
        reset();
        mapEpoch_ = newMapEpoch;
    }

    const SlotHistoryAnchor* find(std::uint64_t mapEpoch, int slot) const noexcept {
        if (mapEpoch == 0 || mapEpoch != mapEpoch_ || slot < 1 || slot > kAbsolutePlayerLimit) {
            return nullptr;
        }
        const auto& entry = entries_[static_cast<std::size_t>(slot)];
        return (entry.valid && entry.mapEpoch == mapEpoch && entry.slot == slot) ? &entry : nullptr;
    }

    bool record(std::uint64_t mapEpoch, const ConfirmedPlayerIdentity& id) noexcept {
        if (mapEpoch == 0 || id.slot < 1 || id.slot > kAbsolutePlayerLimit) {
            return false;
        }
        if (mapEpoch != mapEpoch_) {
            beginMap(mapEpoch);
        }
        const SlotHistoryAnchor anchor = SlotHistoryAnchor::fromConfirmed(mapEpoch, id);
        if (!anchor.valid) {
            return false;
        }
        entries_[static_cast<std::size_t>(id.slot)] = anchor;
        return true;
    }

    void clearSlot(int slot) noexcept {
        if (slot >= 1 && slot <= kAbsolutePlayerLimit) {
            entries_[static_cast<std::size_t>(slot)] = SlotHistoryAnchor{};
        }
    }

    std::uint64_t currentMapEpoch() const noexcept { return mapEpoch_; }

private:
    std::uint64_t mapEpoch_ = 0;
    std::array<SlotHistoryAnchor, kAbsolutePlayerLimit + 1> entries_{};
};

// Result of optional client-side player-info cross-check (e.g., IVEngineClient::GetPlayerInfo).
enum class ClientPlayerCheck : std::uint8_t {
    Unavailable = 0, // Caller/reader does not provide client player metadata check
    Agreed,          // Client metadata matches slot/uid/fakeClient and reverse UserID lookup
    Disagreed        // Client metadata disagrees with server-confirmed player identity
};

enum class Verdict : std::uint8_t {
    Unknown = 0,             // Public SDK contract cannot prove same client networkable
    VerifiedSameNetworkable, // Same non-null opaque networkable across index & 10-bit handle + pre/post match
    Mismatch                 // Explicit disagreement in identity, context, serial, or pointers
};

enum class Reason : std::uint8_t {
    None = 0,
    ClientListUnavailable,
    NotMainThread,
    ContextIncomplete,
    ContextInactive,
    SlotOutOfRange,
    PlayerNotPresentOrEdictFree,
    InvalidUid,
    InvalidSmSerial,
    InvalidGeneration,
    InvalidNetworkSerial10Bit,
    HandleEncodingFailed,
    IdentityGenerationStale,
    IdentityGenerationNotMonotonic,
    NetworkSerialWrapAmbiguity,
    PreContextReadFailed,
    PrePlayerReadFailed,
    PreContextMismatch,
    PreIdentityMismatch,
    PreClientIdentityDisagreed,
    PostContextReadFailed,
    PostPlayerReadFailed,
    PostContextChanged,
    PostIdentityChanged,
    PostClientIdentityDisagreed,
    ClientEntityAbsent,
    HandleSerialMismatch,
    IndexMissingButHandlePresent,
    CrossLookupPointerMismatch,
    SecondIndexLookupDrifted,
    SerialDiscriminationUnproven,
    PreviousSerialStillActive
};

inline const char* verdictName(Verdict v) noexcept {
    switch (v) {
        case Verdict::Unknown: return "Unknown";
        case Verdict::VerifiedSameNetworkable: return "VerifiedSameNetworkable";
        case Verdict::Mismatch: return "Mismatch";
    }
    return "Unknown";
}

inline const char* reasonName(Reason r) noexcept {
    switch (r) {
        case Reason::None: return "None";
        case Reason::ClientListUnavailable: return "ClientListUnavailable";
        case Reason::NotMainThread: return "NotMainThread";
        case Reason::ContextIncomplete: return "ContextIncomplete";
        case Reason::ContextInactive: return "ContextInactive";
        case Reason::SlotOutOfRange: return "SlotOutOfRange";
        case Reason::PlayerNotPresentOrEdictFree: return "PlayerNotPresentOrEdictFree";
        case Reason::InvalidUid: return "InvalidUid";
        case Reason::InvalidSmSerial: return "InvalidSmSerial";
        case Reason::InvalidGeneration: return "InvalidGeneration";
        case Reason::InvalidNetworkSerial10Bit: return "InvalidNetworkSerial10Bit";
        case Reason::HandleEncodingFailed: return "HandleEncodingFailed";
        case Reason::IdentityGenerationStale: return "IdentityGenerationStale";
        case Reason::IdentityGenerationNotMonotonic: return "IdentityGenerationNotMonotonic";
        case Reason::NetworkSerialWrapAmbiguity: return "NetworkSerialWrapAmbiguity";
        case Reason::PreContextReadFailed: return "PreContextReadFailed";
        case Reason::PrePlayerReadFailed: return "PrePlayerReadFailed";
        case Reason::PreContextMismatch: return "PreContextMismatch";
        case Reason::PreIdentityMismatch: return "PreIdentityMismatch";
        case Reason::PreClientIdentityDisagreed: return "PreClientIdentityDisagreed";
        case Reason::PostContextReadFailed: return "PostContextReadFailed";
        case Reason::PostPlayerReadFailed: return "PostPlayerReadFailed";
        case Reason::PostContextChanged: return "PostContextChanged";
        case Reason::PostIdentityChanged: return "PostIdentityChanged";
        case Reason::PostClientIdentityDisagreed: return "PostClientIdentityDisagreed";
        case Reason::ClientEntityAbsent: return "ClientEntityAbsent";
        case Reason::HandleSerialMismatch: return "HandleSerialMismatch";
        case Reason::IndexMissingButHandlePresent: return "IndexMissingButHandlePresent";
        case Reason::CrossLookupPointerMismatch: return "CrossLookupPointerMismatch";
        case Reason::SecondIndexLookupDrifted: return "SecondIndexLookupDrifted";
        case Reason::SerialDiscriminationUnproven: return "SerialDiscriminationUnproven";
        case Reason::PreviousSerialStillActive: return "PreviousSerialStillActive";
    }
    return "UnknownReason";
}

// Explicit statement of what this read-only verification proved and did NOT prove.
struct ProofBoundary {
    bool sameOpaqueNonNullPointer = false;
    bool wrongSerialProbeNull = false;
    bool previousSerialProbeChecked = false;
    bool previousSerialProbeNull = false;
    bool prePostContextMatched = false;
    bool prePostIdentityMatched = false;
    bool clientIdentityCrossChecked = false;
    bool wrapped10BitTransition = false;
    bool slotAbove32 = false;

    // Compile-time invariants documenting hard non-claims of this component.
    static constexpr bool provesEntityClass = false;
    static constexpr bool provesPlayerResource = false;
    static constexpr bool provesNonDormant = false;
    static constexpr bool provesClientVisibility = false;
    static constexpr bool provesLive255EngineSupport = false;
    static constexpr bool cachesClientPointers = false;
    static constexpr bool modifiesCapacityOrIssues = false;
};

// Pure value result. Never carries or exposes any client entity pointer.
struct VerificationResult {
    Verdict verdict = Verdict::Unknown;
    Reason reason = Reason::None;
    int slot = 0;
    int networkSerial10 = -1;
    std::uint32_t encodedHandleRaw = kInvalidEHandleIndex;
    ProofBoundary proof{};

    constexpr bool verified() const noexcept {
        return verdict == Verdict::VerifiedSameNetworkable && reason == Reason::None;
    }
};

// StateReader concept (duck-typed for C++17 compatibility):
//   bool readContext(FrameContext& out) const;
//   bool readPlayer(int slot, ConfirmedPlayerIdentity& out) const;
//   ClientPlayerCheck checkClientPlayerIdentity(int slot, int uid, bool fakeClient) const;
//
// ClientListAdapter concept:
//   bool isAvailable() const;
//   const void* networkableByIndexOpaque(int slot) const;
//   const void* networkableByHandleOpaque(int slot, int networkSerial10) const;
//
// Note: client pointers are strictly reduced to local opaque `const void*` comparisons
// inside this synchronous call frame, never dereferenced, never returned, never cached.
template <class StateReader, class ClientListAdapter>
VerificationResult verifyPlayerClientEntityLink(
    const ConfirmedPlayerIdentity& expected,
    const FrameContext& expectedContext,
    const StateReader& reader,
    const ClientListAdapter& clientList,
    const SlotHistoryAnchor* previousSlot = nullptr) noexcept {
    VerificationResult res{};
    res.slot = expected.slot;
    res.networkSerial10 = expected.networkSerial;
    res.proof.slotAbove32 = (expected.slot > 32);

    auto finish = [&](Verdict v, Reason r) noexcept -> VerificationResult {
        res.verdict = v;
        res.reason = r;
        return res;
    };

    // 1. Validate caller thread and map/frame context before touching any client API.
    if (!expectedContext.mainThread) {
        return finish(Verdict::Unknown, Reason::NotMainThread);
    }
    if (!expectedContext.hasCompleteCoordinates()) {
        return finish(Verdict::Unknown, Reason::ContextIncomplete);
    }
    if (!expectedContext.isActiveListenState()) {
        return finish(Verdict::Unknown, Reason::ContextInactive);
    }

    // 2. Validate server-confirmed player identity and strict 10-bit network serial contract.
    if (!isValidPlayerSlot(expected.slot, expectedContext.activeCapacity)) {
        return finish(Verdict::Mismatch, Reason::SlotOutOfRange);
    }
    if (!expected.present || expected.edictFree) {
        return finish(Verdict::Mismatch, Reason::PlayerNotPresentOrEdictFree);
    }
    if (expected.uid <= 0) {
        return finish(Verdict::Mismatch, Reason::InvalidUid);
    }
    if (!isValidSmSerialForSlot(expected.smSerial, expected.slot)) {
        return finish(Verdict::Mismatch, Reason::InvalidSmSerial);
    }
    if (expected.generation == 0) {
        return finish(Verdict::Mismatch, Reason::InvalidGeneration);
    }
    if (!isValidNetworkSerial10(expected.networkSerial)) {
        return finish(Verdict::Mismatch, Reason::InvalidNetworkSerial10Bit);
    }

    std::uint32_t encodedRaw = kInvalidEHandleIndex;
    if (!encodeNetworkHandleRaw(expected.slot, expected.networkSerial, encodedRaw)) {
        return finish(Verdict::Unknown, Reason::HandleEncodingFailed);
    }
    res.encodedHandleRaw = encodedRaw;

    // 3. Check optional same-map, same-slot history anchor for reuse and 10-bit wrap aliasing.
    bool needPreviousSerialProbe = false;
    int previousSerialToProbe = -1;
    if (previousSlot != nullptr && previousSlot->valid &&
        previousSlot->mapEpoch == expectedContext.mapEpoch &&
        previousSlot->slot == expected.slot) {
        const bool sameIdentity =
            previousSlot->uid == expected.uid &&
            previousSlot->smSerial == expected.smSerial &&
            previousSlot->generation == expected.generation;
        if (sameIdentity) {
            if (previousSlot->networkSerial != expected.networkSerial) {
                return finish(Verdict::Mismatch, Reason::IdentityGenerationStale);
            }
        } else {
            if (expected.generation <= previousSlot->generation) {
                return finish(Verdict::Mismatch, Reason::IdentityGenerationNotMonotonic);
            }
            if (previousSlot->networkSerial == expected.networkSerial) {
                // Public VClientEntityList003 cannot distinguish a newly spawned entity with
                // a wrapped/aliased 10-bit serial from a stale client entity of the previous
                // occupant without dereferencing private/client entity state.
                return finish(Verdict::Unknown, Reason::NetworkSerialWrapAmbiguity);
            }
            if (isValidNetworkSerial10(previousSlot->networkSerial)) {
                needPreviousSerialProbe = true;
                previousSerialToProbe = previousSlot->networkSerial;
                res.proof.wrapped10BitTransition =
                    (expected.networkSerial < previousSlot->networkSerial);
            }
        }
    }

    if (!clientList.isAvailable()) {
        return finish(Verdict::Unknown, Reason::ClientListUnavailable);
    }

    // 4. Pre-query read-back of context, server identity, and optional client player metadata.
    FrameContext preCtx{};
    if (!reader.readContext(preCtx)) {
        return finish(Verdict::Unknown, Reason::PreContextReadFailed);
    }
    if (preCtx != expectedContext) {
        return finish(Verdict::Mismatch, Reason::PreContextMismatch);
    }

    ConfirmedPlayerIdentity preId{};
    if (!reader.readPlayer(expected.slot, preId)) {
        return finish(Verdict::Unknown, Reason::PrePlayerReadFailed);
    }
    if (preId != expected) {
        return finish(Verdict::Mismatch, Reason::PreIdentityMismatch);
    }

    const ClientPlayerCheck preClientCheck =
        reader.checkClientPlayerIdentity(expected.slot, expected.uid, expected.fakeClient);
    if (preClientCheck == ClientPlayerCheck::Disagreed) {
        return finish(Verdict::Mismatch, Reason::PreClientIdentityDisagreed);
    }

    // 5. Public VClientEntityList003 opaque cross-lookup (index vs 10-bit CBaseHandle).
    // Pointers are local only, never dereferenced, never persisted beyond this block.
    const int wrongSerial = probeMismatchNetworkSerial10(expected.networkSerial);
    bool idx1NonNull = false;
    bool hdlNonNull = false;
    bool sameNonNull = false;
    bool secondIdxStable = false;
    bool wrongProbeNull = false;
    bool prevProbeNull = true;
    {
        const void* const byIndex1 = clientList.networkableByIndexOpaque(expected.slot);
        const void* const byHandle =
            clientList.networkableByHandleOpaque(expected.slot, expected.networkSerial);
        const void* const byWrongSerial =
            clientList.networkableByHandleOpaque(expected.slot, wrongSerial);
        const void* byPreviousSerial = nullptr;
        if (needPreviousSerialProbe) {
            if (previousSerialToProbe == wrongSerial) {
                byPreviousSerial = byWrongSerial;
            } else {
                byPreviousSerial =
                    clientList.networkableByHandleOpaque(expected.slot, previousSerialToProbe);
            }
        }
        const void* const byIndex2 = clientList.networkableByIndexOpaque(expected.slot);

        idx1NonNull = (byIndex1 != nullptr);
        hdlNonNull = (byHandle != nullptr);
        sameNonNull = idx1NonNull && (byIndex1 == byHandle);
        secondIdxStable = idx1NonNull && (byIndex2 == byIndex1);
        wrongProbeNull = (byWrongSerial == nullptr);
        prevProbeNull = (!needPreviousSerialProbe) || (byPreviousSerial == nullptr);
    }

    // 6. Post-query read-back of context, server identity, and optional client player metadata.
    FrameContext postCtx{};
    if (!reader.readContext(postCtx)) {
        return finish(Verdict::Unknown, Reason::PostContextReadFailed);
    }
    if (postCtx != expectedContext) {
        return finish(Verdict::Mismatch, Reason::PostContextChanged);
    }

    ConfirmedPlayerIdentity postId{};
    if (!reader.readPlayer(expected.slot, postId)) {
        return finish(Verdict::Unknown, Reason::PostPlayerReadFailed);
    }
    if (postId != expected) {
        return finish(Verdict::Mismatch, Reason::PostIdentityChanged);
    }

    const ClientPlayerCheck postClientCheck =
        reader.checkClientPlayerIdentity(expected.slot, expected.uid, expected.fakeClient);
    if (postClientCheck == ClientPlayerCheck::Disagreed) {
        return finish(Verdict::Mismatch, Reason::PostClientIdentityDisagreed);
    }

    res.proof.prePostContextMatched = true;
    res.proof.prePostIdentityMatched = true;
    res.proof.clientIdentityCrossChecked =
        (preClientCheck == ClientPlayerCheck::Agreed &&
         postClientCheck == ClientPlayerCheck::Agreed);
    res.proof.previousSerialProbeChecked = needPreviousSerialProbe;
    res.proof.previousSerialProbeNull = needPreviousSerialProbe && prevProbeNull;
    res.proof.wrongSerialProbeNull = wrongProbeNull;

    // 7. Strict verdict classification.
    if (!idx1NonNull && !hdlNonNull) {
        return finish(Verdict::Unknown, Reason::ClientEntityAbsent);
    }
    if (idx1NonNull && !hdlNonNull) {
        return finish(Verdict::Mismatch, Reason::HandleSerialMismatch);
    }
    if (!idx1NonNull && hdlNonNull) {
        return finish(Verdict::Mismatch, Reason::IndexMissingButHandlePresent);
    }
    if (!sameNonNull) {
        return finish(Verdict::Mismatch, Reason::CrossLookupPointerMismatch);
    }
    if (!secondIdxStable) {
        return finish(Verdict::Mismatch, Reason::SecondIndexLookupDrifted);
    }
    if (!wrongProbeNull) {
        return finish(Verdict::Unknown, Reason::SerialDiscriminationUnproven);
    }
    if (needPreviousSerialProbe && !prevProbeNull) {
        return finish(Verdict::Mismatch, Reason::PreviousSerialStillActive);
    }

    res.proof.sameOpaqueNonNullPointer = true;
    return finish(Verdict::VerifiedSameNetworkable, Reason::None);
}

} // namespace endpoint_links
