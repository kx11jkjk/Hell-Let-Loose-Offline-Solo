#pragma once

#include <cstdint>
#include <cstring>

// =============================================================================
// HLLBuild — Unified Steam + Epic Games Store Binary Profile Detection
//
// Steam: HLL\Binaries\Win64\HLL-Win64-Shipping.exe
// Epic : HLL\Binaries\Win64\HLLEpicGamesStore-Win64-Shipping.exe
//
// Zero external dependencies (no <windows.h> required) so standalone unit tests
// can link faction_override.cpp / tank_platform.cpp cleanly.
// =============================================================================

namespace HLLBuild {

enum class Target : uint8_t {
    Unknown = 0,
    Steam   = 1,
    Epic    = 2,
};

constexpr uint32_t kSteamSizeOfImage = 0x4C4C000u;
constexpr uint32_t kSteamTimeStamp   = 0x6B1877EDu;
constexpr uint32_t kSteamEntryPoint  = 0x3169630u;

constexpr uint32_t kEpicSizeOfImage  = 0x4C4A000u;
constexpr uint32_t kEpicTimeStamp    = 0x6B1878CDu;
constexpr uint32_t kEpicEntryPoint   = 0x3168960u;

inline Target ClassifyPeHeader(uint32_t sizeOfImage, uint32_t timeDateStamp, uint32_t entryPoint) {
    if (sizeOfImage == kSteamSizeOfImage &&
        timeDateStamp == kSteamTimeStamp &&
        entryPoint == kSteamEntryPoint) {
        return Target::Steam;
    }
    if (sizeOfImage == kEpicSizeOfImage &&
        timeDateStamp == kEpicTimeStamp &&
        entryPoint == kEpicEntryPoint) {
        return Target::Epic;
    }
    return Target::Unknown;
}

inline bool ReadPeHeaderFields(uintptr_t moduleBase,
                               uint32_t& outSizeOfImage,
                               uint32_t& outTimeDateStamp,
                               uint32_t& outEntryPoint) {
    outSizeOfImage   = 0;
    outTimeDateStamp = 0;
    outEntryPoint    = 0;
    if (moduleBase < 0x10000u) return false;

    const auto* base = reinterpret_cast<const uint8_t*>(moduleBase);
    uint16_t dosMagic = 0;
    std::memcpy(&dosMagic, base, sizeof(dosMagic));
    if (dosMagic != 0x5A4Du) return false; // 'MZ'

    uint32_t lfanew = 0;
    std::memcpy(&lfanew, base + 0x3C, sizeof(lfanew));
    if (lfanew < 0x40u || lfanew > 0x2000u) return false;

    const uint8_t* nt = base + lfanew;
    uint32_t peSig = 0;
    std::memcpy(&peSig, nt, sizeof(peSig));
    if (peSig != 0x00004550u) return false; // 'PE\0\0'

    uint16_t optMagic = 0;
    std::memcpy(&optMagic, nt + 0x18, sizeof(optMagic));
    if (optMagic != 0x020Bu) return false; // PE32+ (x64)

    std::memcpy(&outTimeDateStamp, nt + 0x08, sizeof(outTimeDateStamp)); // FileHeader.TimeDateStamp
    std::memcpy(&outEntryPoint,    nt + 0x28, sizeof(outEntryPoint));    // OptionalHeader.AddressOfEntryPoint
    std::memcpy(&outSizeOfImage,   nt + 0x50, sizeof(outSizeOfImage));   // OptionalHeader.SizeOfImage
    return true;
}

inline Target DetectModuleTarget(uintptr_t moduleBase) {
    uint32_t sizeOfImage = 0, timeDateStamp = 0, entryPoint = 0;
    if (!ReadPeHeaderFields(moduleBase, sizeOfImage, timeDateStamp, entryPoint)) {
        return Target::Unknown;
    }
    return ClassifyPeHeader(sizeOfImage, timeDateStamp, entryPoint);
}

inline const char* TargetName(Target t) {
    return t == Target::Steam ? "Steam" : (t == Target::Epic ? "Epic" : "Unknown");
}

} // namespace HLLBuild
