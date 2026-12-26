// SPDX-License-Identifier: GPL-3.0-only
// Derived only from authorized item 278 test doubles.
// Offline x86 SDK-header ABI & contract harness compiled directly against cached official hl2sdk-l4d2 headers.
// Exercises real hl2sdk-l4d2 IClientEntityList vtable, CBaseHandle pass-by-value ABI, edict_t::m_NetworkSerialNumber,
// CGlobalVars, IPlayerInfoManager, IPlayerInfo, player_info_t (144 bytes), and CreateInterfaceFn stability checks
// using in-process harnesses ONLY. No left4dead2.exe, client.dll, server.dll, or Steam is loaded or executed.

#include "joint.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>

namespace {

using namespace endpoint_links;
using namespace endpoint_links::sdk;

#define CHECK(expr)                                                                     \
    do {                                                                                \
        if (!(expr)) {                                                                  \
            std::fprintf(stderr, "SDK HARNESS FAIL line %d: %s\n", __LINE__, #expr);    \
            std::exit(1);                                                               \
        }                                                                               \
    } while (false)

// Mirrors TR251_NextSerial (8+24 SM ABI).
std::uint32_t nextSmSerial(int slot, std::uint32_t& counter) noexcept {
    std::uint32_t gen = counter++ & 0xFFFFFFu;
    if (slot == 255 && gen == 0xFFFFFFu) {
        gen = counter++ & 0xFFFFFFu;
    }
    return (gen << 8) | static_cast<std::uint32_t>(slot & 0xFF);
}

// Real hl2sdk-l4d2 IClientEntityList vtable test harness.
// Note: IClientNetworkable remains an incomplete type throughout this TU!
class HarnessClientEntityList final : public IClientEntityList {
public:
    struct Entry {
        bool present = false;
        int serial10 = -1;
        IClientNetworkable* ptrByIndex = nullptr;
        IClientNetworkable* ptrByHandle = nullptr;
    };

    std::array<Entry, MAX_EDICTS> entries{};
    std::array<char, MAX_EDICTS> primaryTokens{};
    std::array<char, MAX_EDICTS> alternateTokens{};
    int stale=-1;
    bool ignoreSerial = false;
    bool driftSecondIndex = false;
    int indexCallCount = 0;
    int handleCallCount = 0;
    int queryIndexStep = 0;
    int forbiddenCalls = 0;
    std::function<void()> onFirstIndexCall;

    IClientNetworkable* opaqueToken(int slot, bool alt = false) noexcept {
        char* p = alt ? &alternateTokens[static_cast<std::size_t>(slot)]
                      : &primaryTokens[static_cast<std::size_t>(slot)];
        return reinterpret_cast<IClientNetworkable*>(p);
    }

    void resetQueryStep() noexcept { queryIndexStep = 0; }

    void setEntity(int slot, int serial10, bool altPtr = false) noexcept {
        auto& e = entries[static_cast<std::size_t>(slot)];
        e.present = true;
        e.serial10 = serial10;
        e.ptrByIndex = opaqueToken(slot, altPtr);
        e.ptrByHandle = e.ptrByIndex;
    }

    void clearEntity(int slot) noexcept {
        entries[static_cast<std::size_t>(slot)] = Entry{};
    }

    // Slot 0 of VClientEntityList003 vtable:
    IClientNetworkable* GetClientNetworkable(int entnum) override {
        ++indexCallCount;
        ++queryIndexStep;
        if (queryIndexStep == 1 && onFirstIndexCall) {
            auto cb = onFirstIndexCall;
            onFirstIndexCall = nullptr;
            cb();
        }
        if (entnum < 0 || entnum >= MAX_EDICTS) {
            return nullptr;
        }
        const auto& e = entries[static_cast<std::size_t>(entnum)];
        if (!e.present) {
            return nullptr;
        }
        if (queryIndexStep >= 2 && driftSecondIndex) {
            return opaqueToken(entnum, true);
        }
        return e.ptrByIndex;
    }

    // Slot 1 of VClientEntityList003 vtable (real hl2sdk-l4d2 CBaseHandle by-value ABI):
    IClientNetworkable* GetClientNetworkableFromHandle(CBaseHandle hEnt) override {
        ++handleCallCount;
        if (!hEnt.IsValid()) {
            return nullptr;
        }
        const int idx = hEnt.GetEntryIndex();
        const int ser = hEnt.GetSerialNumber();
        if (idx < 0 || idx >= MAX_EDICTS) {
            return nullptr;
        }
        const auto& e = entries[static_cast<std::size_t>(idx)];
        if (!e.present) {
            return nullptr;
        }
        if (ignoreSerial || e.serial10 == ser || (idx==255 && ser==stale)) {
            return e.ptrByHandle;
        }
        return nullptr;
    }

    // Remaining IClientEntityList slots MUST NOT be called by ClientEntityList003Adapter.
    IClientUnknown* GetClientUnknownFromHandle(CBaseHandle) override { ++forbiddenCalls; return nullptr; }
    IClientEntity* GetClientEntity(int) override { ++forbiddenCalls; return nullptr; }
    IClientEntity* GetClientEntityFromHandle(CBaseHandle) override { ++forbiddenCalls; return nullptr; }
    int NumberOfEntities(bool) override { ++forbiddenCalls; return 0; }
    int GetHighestEntityIndex(void) override { ++forbiddenCalls; return -1; }
    void SetMaxEntities(int) override { ++forbiddenCalls; }
    int GetMaxEntities() override { ++forbiddenCalls; return 0; }
};

class HarnessPlayerInfo final : public IPlayerInfo {
public:
    bool connected = false;
    int uid = 0;
    bool fake = false;

    const char* GetName() override { return ""; }
    int GetUserID() override { return uid; }
    const char* GetNetworkIDString() override { return ""; }
    int GetTeamIndex() override { return 2; }
    void ChangeTeam(int) override {}
    int GetFragCount() override { return 0; }
    int GetDeathCount() override { return 0; }
    bool IsConnected() override { return connected; }
    int GetArmorValue() override { return 0; }
    bool IsHLTV() override { return false; }
    bool IsPlayer() override { return true; }
    bool IsFakeClient() override { return fake; }
    bool IsDead() override { return false; }
    bool IsInAVehicle() override { return false; }
    bool IsObserver() override { return false; }
    const Vector GetAbsOrigin() override { return Vector(0.0f, 0.0f, 0.0f); }
    const QAngle GetAbsAngles() override { return QAngle(0.0f, 0.0f, 0.0f); }
    const Vector GetPlayerMins() override { return Vector(0.0f, 0.0f, 0.0f); }
    const Vector GetPlayerMaxs() override { return Vector(0.0f, 0.0f, 0.0f); }
    const char* GetWeaponName() override { return ""; }
    const char* GetModelName() override { return ""; }
    const int GetHealth() override { return 100; }
    const int GetMaxHealth() override { return 100; }
    CBotCmd GetLastUserCommand() override { return CBotCmd{}; }
};

class HarnessPlayerInfoManager final : public IPlayerInfoManager {
public:
    CGlobalVars globals{false};
    edict_t* edictsBase = nullptr;
    std::array<HarnessPlayerInfo, kAbsolutePlayerLimit + 1> infos{};

    IPlayerInfo* GetPlayerInfo(edict_t* pEdict) override {
        if (!pEdict || !edictsBase) {
            return nullptr;
        }
        const std::ptrdiff_t idx = pEdict - edictsBase;
        if (idx < 1 || idx > kAbsolutePlayerLimit) {
            return nullptr;
        }
        return &infos[static_cast<std::size_t>(idx)];
    }

    CGlobalVars* GetGlobalVars() override { return &globals; }
};

struct HarnessEngineServer {
    bool dedicated = false;
    edict_t* edictsBase = nullptr;
    std::array<int, kAbsolutePlayerLimit + 1> engineUids{};

    bool IsDedicatedServer() const noexcept { return dedicated; }

    int GetPlayerUserId(const edict_t* e) const noexcept {
        if (!e || !edictsBase) {
            return -1;
        }
        const std::ptrdiff_t idx = e - edictsBase;
        if (idx < 1 || idx > kAbsolutePlayerLimit) {
            return -1;
        }
        return engineUids[static_cast<std::size_t>(idx)];
    }
};

struct HarnessEngineClient {
    bool connected = true;
    bool inGame = true;
    int maxClients = 255;
    int localPlayer = 1;
    std::array<bool, kAbsolutePlayerLimit + 1> present{};
    std::array<player_info_t, kAbsolutePlayerLimit + 1> infos{};

    bool IsConnected() const noexcept { return connected; }
    bool IsInGame() const noexcept { return inGame; }
    int GetMaxClients() const noexcept { return maxClients; }
    int GetLocalPlayer() const noexcept { return localPlayer; }

    bool GetPlayerInfo(int ent_num, player_info_t* pinfo) const noexcept {
        if (!pinfo || ent_num < 1 || ent_num > kAbsolutePlayerLimit ||
            !present[static_cast<std::size_t>(ent_num)]) {
            return false;
        }
        *pinfo = infos[static_cast<std::size_t>(ent_num)];
        return true;
    }

    int GetPlayerForUserID(int userID) const noexcept {
        if (userID <= 0) {
            return 0;
        }
        for (int i = 1; i <= kAbsolutePlayerLimit; ++i) {
            const auto u = static_cast<std::size_t>(i);
            if (present[u] && infos[u].userID == userID) {
                return i;
            }
        }
        return 0;
    }
};

struct SdkHarness {
    std::array<edict_t, MAX_EDICTS> edicts{};
    HarnessPlayerInfoManager infoMgr{};
    HarnessEngineServer engSv{};
    HarnessEngineClient engCl{};
    HarnessClientEntityList clList{};
    std::uint32_t smCounter=1;
    explicit SdkHarness(int capacity = 255) {
        for (auto& e : edicts) {
            std::memset(&e, 0, sizeof(e));
            e.SetFree();
            e.m_NetworkSerialNumber = 0;
        }
        // Worldspawn slot 0 occupied, never a player.
        edicts[0].ClearFree();

        infoMgr.edictsBase = edicts.data();
        infoMgr.globals.pEdicts = edicts.data();
        infoMgr.globals.maxClients = capacity;
        infoMgr.globals.maxEntities = MAX_EDICTS;
        infoMgr.globals.tickcount = 500;
        infoMgr.globals.serverCount = 1;
        infoMgr.globals.bMapLoadFailed = false;

        engSv.edictsBase = edicts.data();
        engCl.maxClients = capacity;
        engCl.localPlayer = 1;

    }

    void addPlayer(int slot, int uid, int netSerial10, bool bot,
                                      bool createClientEnt = true, int clientSerialOverride = -2) {
        const auto u = static_cast<std::size_t>(slot);
        edicts[u].ClearFree();
        edicts[u].m_NetworkSerialNumber = netSerial10;

        infoMgr.infos[u].connected = true;
        infoMgr.infos[u].uid = uid;
        infoMgr.infos[u].fake = bot;
        engSv.engineUids[u] = uid;

        engCl.present[u] = true;
        std::memset(&engCl.infos[u], 0, sizeof(player_info_t));
        engCl.infos[u].userID = uid;
        engCl.infos[u].fakeplayer = bot;

        if (createClientEnt) {
            clList.setEntity(slot, (clientSerialOverride == -2) ? netSerial10 : clientSerialOverride);
        } else {
            clList.clearEntity(slot);
        }

    }
};
}
