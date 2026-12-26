// SPDX-License-Identifier: GPL-3.0-only
// Optional SourceMod 22 (TR251 SM_MAXPLAYERS=255) read-only player metadata adapter.
// Composes with endpoint_link_sdk.hpp without registering listeners, exports, or mutating state.
#pragma once

#include "endpoint_link_sdk.hpp"
#include "IPlayerHelpers.h"

namespace endpoint_links::sdk::sm22 {

static_assert(SM_MAXPLAYERS == kAbsolutePlayerLimit,
              "SourceMod 251-f header must define SM_MAXPLAYERS == 255.");
static_assert(SMINTERFACE_PLAYERMANAGER_VERSION == 22,
              "Expected SourceMod IPlayerManager interface version 22.");

using ReadGenerationFn = bool (*)(void* userData, int slot, int uid, std::uint32_t smSerial,
                                  std::uint64_t& generationOut) noexcept;

struct BorrowedSm22View {
    SourceMod::IPlayerManager* playerManager = nullptr;
    edict_t* edicts = nullptr;
    int edictCount = 0;
    int activeCapacity = 0;
    ReadGenerationFn readGeneration = nullptr;
    void* userData = nullptr;
};

// Read-only callback compatible with endpoint_links::sdk::ReadHostPlayerMetaFn.
// Verifies SM22 forward/reverse UID, SM serial, edict pointer, and non-kick state.
inline bool readSm22HostPlayerMeta(void* ctxPtr, int slot, HostPlayerMeta& out) noexcept {
    out = HostPlayerMeta{};
    const auto* ctx = static_cast<const BorrowedSm22View*>(ctxPtr);
    if (!ctx || !ctx->playerManager || !ctx->edicts || !ctx->readGeneration) {
        return false;
    }
    if (ctx->playerManager->GetInterfaceVersion() != 22) {
        return false;
    }
    if (!isValidPlayerSlot(slot, ctx->activeCapacity) || slot >= ctx->edictCount) {
        return false;
    }
    if (ctx->playerManager->GetMaxClients() != ctx->activeCapacity) {
        return false;
    }

    SourceMod::IGamePlayer* const gp = ctx->playerManager->GetGamePlayer(slot);
    edict_t* const expectedEdict = ctx->edicts + slot;
    if (!gp || !gp->IsConnected() || !gp->IsInGame() || gp->IsInKickQueue()) {
        return false;
    }
    if (gp->GetIndex() != slot || gp->GetEdict() != expectedEdict ||
        ctx->playerManager->GetGamePlayer(expectedEdict) != gp) {
        return false;
    }

    const int uid = gp->GetUserId();
    const std::uint32_t smSerial = gp->GetSerial();
    if (uid <= 0 || !isValidSmSerialForSlot(smSerial, slot)) {
        return false;
    }
    if (ctx->playerManager->GetClientOfUserId(uid) != slot ||
        ctx->playerManager->GetClientFromSerial(smSerial) != slot) {
        return false;
    }

    std::uint64_t generation = 0;
    if (!ctx->readGeneration(ctx->userData, slot, uid, smSerial, generation) || generation == 0) {
        return false;
    }

    out.smSerial = smSerial;
    out.generation = generation;
    out.valid = true;
    return true;
}

} // namespace endpoint_links::sdk::sm22
