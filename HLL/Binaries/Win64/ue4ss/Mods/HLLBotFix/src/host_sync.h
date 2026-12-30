#pragma once

#include <cstdint>
#include <cstring>

// =============================================================================
// HLLHostSync — Native UE4 Replication Host->Client Config Sync Codec
//
// Encodes host solo.ini visual, custom-faction, map-intel, and sandbox settings
// into 64 valid 2-bit ECheatRoles symbols (0..3) stored in the existing replicated
// TArray<ECheatRoles> AShooterGameState::AllowedCheatRoles (+0x3C0, identical on
// Steam & Epic). Zero extra ports, zero UI side effects, works over LAN direct
// and CloudHub UDP relay alike, arrives on Frame 0 and updates live mid-match.
// =============================================================================

namespace HLLHostSync {

constexpr uint32_t kOff_GS_AllowedCheatRoles = 0x3C0u;
constexpr uint8_t  kMagic0                   = 0xA7u;
constexpr uint8_t  kMagic1                   = 0x5Cu;
constexpr uint8_t  kProtoVersion             = 0x01u;
constexpr int32_t  kPayloadBytes             = 16;
constexpr int32_t  kSymbolCount              = kPayloadBytes * 4; // 64 uint8 values, each strictly in 0..3

struct RawTArrayUint8 {
    uint8_t* Data = nullptr;
    int32_t  Num  = 0;
    int32_t  Max  = 0;
};

struct Payload {
    uint8_t factionTeam1           = 0; // 0..6
    uint8_t factionTeam2           = 0; // 0..6
    uint8_t uniformMode            = 0; // 0..1
    uint8_t botHeadMode            = 0; // 0..6
    uint8_t gerUniform             = 0; // 0..6
    uint8_t usUniform              = 0; // 0..5
    uint8_t rusUniform             = 0; // 0..9
    uint8_t gerHelmet              = 0; // 0..8
    uint8_t usHelmet               = 0; // 0..6
    uint8_t rusHelmet              = 0; // 0..6
    uint8_t gbHelmet               = 0; // 0..2
    uint8_t dakHelmet              = 0; // 0..3
    uint8_t gbDesertHelmet         = 0; // 0..2
    uint8_t mapEnemyInfantry       = 1; // 0..1
    uint8_t mapEnemyVehicles       = 1; // 0..1
    uint8_t mapEnemySpawns         = 1; // 0..1
    uint8_t freeTeamSwitch         = 1; // 0..1
    uint8_t instantFreeBuild       = 1; // 0..1
    uint8_t freeSatchelPlace       = 1; // 0..1
    uint8_t freeRoles              = 1; // 0..1
    uint8_t perfCorpse             = 0; // 0..3
    uint8_t perfMapIconCull        = 1; // 0..1
    uint8_t perfFarMarkerCull      = 1; // 0..1
    uint8_t lanForceSameTeam       = 1; // 0..1
    uint8_t lanHumanTeam           = 0; // 0..2
    uint8_t lanHumanReplacesBot    = 1; // 0..1
    uint8_t playerGod              = 0; // 0..1
    uint8_t playerTankGod          = 0; // 0..1
    uint8_t tankAmmo               = 0; // 0..2
    uint8_t allowBombTankDestroyGR = 1; // 0..1
    uint8_t forbidAiAtWeapons      = 0; // 0..1
    uint8_t aiInfantryOnly         = 0; // 0..1
    uint8_t friendlyFire           = 0; // 0..2
    uint8_t zombieTeam             = 0; // 0=Off, 1=Team1(Axis), 2=Team2(Allies)
    uint8_t tankBattleMode         = 0; // 0=Off, 1=Pure AI Tank Battle (0 AI infantry)
    uint8_t fastVehicleRepair      = 0; // 0=Off, 1=Instant Blowtorch & Repair Station repair
    uint8_t seq                    = 0; // 0..255
};

inline void PackBytes(const Payload& p, uint8_t outBytes[kPayloadBytes]) {
    std::memset(outBytes, 0, kPayloadBytes);
    outBytes[0]  = kMagic0;
    outBytes[1]  = kMagic1;
    outBytes[2]  = kProtoVersion;
    outBytes[3]  = static_cast<uint8_t>((p.factionTeam1 & 0x0Fu) | ((p.factionTeam2 & 0x0Fu) << 4));
    outBytes[4]  = static_cast<uint8_t>((p.uniformMode & 0x03u) |
                                        ((p.botHeadMode & 0x0Fu) << 2) |
                                        ((p.mapEnemyInfantry & 1u) << 6) |
                                        ((p.mapEnemyVehicles & 1u) << 7));
    outBytes[5]  = static_cast<uint8_t>((p.gerUniform & 0x0Fu) | ((p.usUniform & 0x0Fu) << 4));
    outBytes[6]  = static_cast<uint8_t>((p.rusUniform & 0x0Fu) | ((p.gerHelmet & 0x0Fu) << 4));
    outBytes[7]  = static_cast<uint8_t>((p.usHelmet & 0x0Fu) | ((p.rusHelmet & 0x0Fu) << 4));
    outBytes[8]  = static_cast<uint8_t>((p.gbHelmet & 0x0Fu) | ((p.dakHelmet & 0x0Fu) << 4));
    outBytes[9]  = static_cast<uint8_t>((p.gbDesertHelmet & 0x0Fu) |
                                        ((p.mapEnemySpawns & 1u) << 4) |
                                        ((p.freeTeamSwitch & 1u) << 5) |
                                        ((p.instantFreeBuild & 1u) << 6) |
                                        ((p.freeSatchelPlace & 1u) << 7));
    outBytes[10] = static_cast<uint8_t>((p.perfCorpse & 0x0Fu) |
                                        ((p.perfMapIconCull & 1u) << 4) |
                                        ((p.perfFarMarkerCull & 1u) << 5) |
                                        ((p.lanForceSameTeam & 1u) << 6) |
                                        ((p.freeRoles & 1u) << 7));
    outBytes[11] = static_cast<uint8_t>((p.lanHumanTeam & 0x03u) |
                                        ((p.playerGod & 1u) << 2) |
                                        ((p.playerTankGod & 1u) << 3) |
                                        ((p.tankAmmo & 0x03u) << 4) |
                                        ((p.allowBombTankDestroyGR & 1u) << 6) |
                                        ((p.forbidAiAtWeapons & 1u) << 7));
    outBytes[12] = static_cast<uint8_t>((p.aiInfantryOnly & 1u) |
                                        ((p.lanHumanReplacesBot & 1u) << 1) |
                                        ((p.friendlyFire & 0x03u) << 2) |
                                        ((p.zombieTeam & 0x03u) << 4) |
                                        ((p.tankBattleMode & 1u) << 6) |
                                        ((p.fastVehicleRepair & 1u) << 7));
    outBytes[13] = p.seq;
    uint32_t sum = 0x3Du;
    uint8_t  x   = 0x5Au;
    for (int i = 0; i < 14; ++i) {
        sum += outBytes[i];
        x ^= outBytes[i];
    }
    outBytes[14] = static_cast<uint8_t>(sum & 0xFFu);
    outBytes[15] = x;
}

inline void EncodeSymbols(const Payload& p, uint8_t outSyms[kSymbolCount]) {
    uint8_t bytes[kPayloadBytes];
    PackBytes(p, bytes);
    for (int i = 0; i < kPayloadBytes; ++i) {
        outSyms[i * 4 + 0] = static_cast<uint8_t>((bytes[i] >> 0) & 3u);
        outSyms[i * 4 + 1] = static_cast<uint8_t>((bytes[i] >> 2) & 3u);
        outSyms[i * 4 + 2] = static_cast<uint8_t>((bytes[i] >> 4) & 3u);
        outSyms[i * 4 + 3] = static_cast<uint8_t>((bytes[i] >> 6) & 3u);
    }
}

inline bool DecodeSymbols(const uint8_t* syms, int32_t count, Payload& out) {
    if (!syms || count < kSymbolCount) return false;
    uint8_t bytes[kPayloadBytes];
    for (int i = 0; i < kPayloadBytes; ++i) {
        const uint8_t s0 = syms[i * 4 + 0] & 3u;
        const uint8_t s1 = syms[i * 4 + 1] & 3u;
        const uint8_t s2 = syms[i * 4 + 2] & 3u;
        const uint8_t s3 = syms[i * 4 + 3] & 3u;
        bytes[i] = static_cast<uint8_t>(s0 | (s1 << 2) | (s2 << 4) | (s3 << 6));
    }
    if (bytes[0] != kMagic0 || bytes[1] != kMagic1 || bytes[2] != kProtoVersion) {
        return false;
    }
    uint32_t sum = 0x3Du;
    uint8_t  x   = 0x5Au;
    for (int i = 0; i < 14; ++i) {
        sum += bytes[i];
        x ^= bytes[i];
    }
    if (bytes[14] != static_cast<uint8_t>(sum & 0xFFu) || bytes[15] != x) {
        return false;
    }

    out = Payload{};
    out.factionTeam1           = static_cast<uint8_t>(bytes[3] & 0x0Fu);
    out.factionTeam2           = static_cast<uint8_t>((bytes[3] >> 4) & 0x0Fu);
    if (out.factionTeam1 > 6u) out.factionTeam1 = 0u;
    if (out.factionTeam2 > 6u) out.factionTeam2 = 0u;
    out.uniformMode            = static_cast<uint8_t>(bytes[4] & 0x03u);
    out.botHeadMode            = static_cast<uint8_t>((bytes[4] >> 2) & 0x0Fu);
    out.mapEnemyInfantry       = static_cast<uint8_t>((bytes[4] >> 6) & 1u);
    out.mapEnemyVehicles       = static_cast<uint8_t>((bytes[4] >> 7) & 1u);
    out.gerUniform             = static_cast<uint8_t>(bytes[5] & 0x0Fu);
    out.usUniform              = static_cast<uint8_t>((bytes[5] >> 4) & 0x0Fu);
    out.rusUniform             = static_cast<uint8_t>(bytes[6] & 0x0Fu);
    out.gerHelmet              = static_cast<uint8_t>((bytes[6] >> 4) & 0x0Fu);
    out.usHelmet               = static_cast<uint8_t>(bytes[7] & 0x0Fu);
    out.rusHelmet              = static_cast<uint8_t>((bytes[7] >> 4) & 0x0Fu);
    out.gbHelmet               = static_cast<uint8_t>(bytes[8] & 0x0Fu);
    out.dakHelmet              = static_cast<uint8_t>((bytes[8] >> 4) & 0x0Fu);
    out.gbDesertHelmet         = static_cast<uint8_t>(bytes[9] & 0x0Fu);
    out.mapEnemySpawns         = static_cast<uint8_t>((bytes[9] >> 4) & 1u);
    out.freeTeamSwitch         = static_cast<uint8_t>((bytes[9] >> 5) & 1u);
    out.instantFreeBuild       = static_cast<uint8_t>((bytes[9] >> 6) & 1u);
    out.freeSatchelPlace       = static_cast<uint8_t>((bytes[9] >> 7) & 1u);
    out.perfCorpse             = static_cast<uint8_t>(bytes[10] & 0x0Fu);
    out.perfMapIconCull        = static_cast<uint8_t>((bytes[10] >> 4) & 1u);
    out.perfFarMarkerCull      = static_cast<uint8_t>((bytes[10] >> 5) & 1u);
    out.lanForceSameTeam       = static_cast<uint8_t>((bytes[10] >> 6) & 1u);
    out.freeRoles              = static_cast<uint8_t>((bytes[10] >> 7) & 1u);
    out.lanHumanTeam           = static_cast<uint8_t>(bytes[11] & 0x03u);
    out.playerGod              = static_cast<uint8_t>((bytes[11] >> 2) & 1u);
    out.playerTankGod          = static_cast<uint8_t>((bytes[11] >> 3) & 1u);
    out.tankAmmo               = static_cast<uint8_t>((bytes[11] >> 4) & 0x03u);
    out.allowBombTankDestroyGR = static_cast<uint8_t>((bytes[11] >> 6) & 1u);
    out.forbidAiAtWeapons      = static_cast<uint8_t>((bytes[11] >> 7) & 1u);
    out.aiInfantryOnly         = static_cast<uint8_t>(bytes[12] & 1u);
    out.lanHumanReplacesBot    = static_cast<uint8_t>((bytes[12] >> 1) & 1u);
    out.friendlyFire           = static_cast<uint8_t>((bytes[12] >> 2) & 0x03u);
    out.zombieTeam             = static_cast<uint8_t>((bytes[12] >> 4) & 0x03u);
    if (out.zombieTeam > 2u) out.zombieTeam = 0u;
    out.tankBattleMode         = static_cast<uint8_t>((bytes[12] >> 6) & 1u);
    out.fastVehicleRepair      = static_cast<uint8_t>((bytes[12] >> 7) & 1u);
    if (out.tankBattleMode != 0u) out.zombieTeam = 0u;
    out.seq                    = bytes[13];
    return true;
}

inline bool TryDecodeFromGameState(const void* gameState, Payload& out) {
    if (!gameState) return false;
    const auto* arr = reinterpret_cast<const RawTArrayUint8*>(
        static_cast<const uint8_t*>(gameState) + kOff_GS_AllowedCheatRoles);
    if (!arr->Data || arr->Num < kSymbolCount || arr->Num > 256 || arr->Max < arr->Num) {
        return false;
    }
    return DecodeSymbols(arr->Data, arr->Num, out);
}

inline bool PayloadFieldsEqual(const Payload& a, const Payload& b) {
    uint8_t ba[kPayloadBytes], bb[kPayloadBytes];
    Payload pa = a; pa.seq = 0;
    Payload pb = b; pb.seq = 0;
    PackBytes(pa, ba);
    PackBytes(pb, bb);
    return std::memcmp(ba, bb, 13) == 0;
}

} // namespace HLLHostSync
