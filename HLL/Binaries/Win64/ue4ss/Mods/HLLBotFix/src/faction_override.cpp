// =============================================================================
// HLLFaction — Zero-Mutation Custom Faction vs Faction Override (Req 4c)
//
// Hooks all three live IHLLMapMetaInterface vtables in both Steam
// (HLL-Win64-Shipping.exe) and Epic (HLLEpicGamesStore-Win64-Shipping.exe):
//   0. Wrapper  UMapMeta::IHLLMapMetaInterface            (owner = iface - 0x28; inner UObject* at +0x30)
//   1. Legacy   UHLLMapMetaTemplate::IHLLMapMetaInterface (owner = iface - 0x28)
//   2. Scenario UMapMetaDataAsset::IHLLMapMetaInterface   (owner = iface - 0x30)
//
// FMapMetaRetriever::Get(world) and AShooterGameState::CachedMapMeta (+0x360)
// return an outer wrapper UMapMeta* object whose IHLLMapMetaInterface subobject
// sits at +0x28 and forwards to inner TScriptInterface<IHLLMapMetaInterface>
// (ObjectPointer at +0x30, InterfacePointer at +0x38). Hooking UMapMeta directly
// AND matching both activeMeta and its unwrapped inner object at [activeMeta+0x30]
// ensures 100% of native callers (PreInitializeComponents loadout preloader,
// AShooterPlayerState::GetPlayerFaction, UHLLUI_CharacterSelection / LoadoutSelector,
// AShooterCharacter::SpawnDefaultInventory / UpdateCharacterMeshes, and
// AShooterGameState::InitCommanderAbilities) receive the overridden factions from
// frame 0 while leaving MainMenu/Enlist and online multiplayer untouched.
// =============================================================================

#include "faction_override.h"
#include "host_sync.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace HLLFaction {

namespace {

constexpr ptrdiff_t kOff_UMapMeta_Iface       = 0x28;
constexpr ptrdiff_t kOff_UMapMeta_InnerObj    = 0x30;
constexpr ptrdiff_t kOff_UMapMeta_InnerIface  = 0x38;
constexpr ptrdiff_t kOff_MapMeta_Iface        = 0x28;
constexpr ptrdiff_t kOff_MapData_Iface        = 0x30;

} // namespace

// =============================================================================
// Pure offline-testable mapping, policy & UMapMeta unwrap helpers
// =============================================================================

int MapOptionToEFaction(int option) {
    // 0 = Map Default (-1)
    // 1..6 -> EFaction::Germany(0)..Brit_EighthArmy(5)
    if (option >= 1 && option <= kOptMax) {
        return option - 1;
    }
    return -1;
}

uint8_t ResolveTeamFaction(uint8_t nativeFaction, int option) {
    const int mapped = MapOptionToEFaction(option);
    if (mapped >= 0) {
        return static_cast<uint8_t>(mapped);
    }
    return nativeFaction;
}

bool ShouldSuppressOverrideData(int option) {
    return MapOptionToEFaction(option) >= 0;
}

bool ShouldSuppressTeamOverrideData(uint8_t team,
                                    uint8_t nativeAxisFaction,
                                    uint8_t nativeAlliesFaction,
                                    int team1Option,
                                    int team2Option) {
    if (team != 1u && team != 2u) {
        return false;
    }
    if ((team == 1u && ShouldSuppressOverrideData(team1Option)) ||
        (team == 2u && ShouldSuppressOverrideData(team2Option))) {
        return true;
    }
    // Civil War guard: if both teams resolve to the same EFaction (e.g. one side
    // Map Default and the other overridden to match it), suppress per-map override
    // tables on BOTH teams so UMapMeta::FactionToTeam never mis-routes loadouts
    // or commander overrides across teams.
    const uint8_t effAxis   = ResolveTeamFaction(nativeAxisFaction, team1Option);
    const uint8_t effAllies = ResolveTeamFaction(nativeAlliesFaction, team2Option);
    return effAxis == effAllies;
}

void* ExtractUMapMetaInnerObject(const void* candidateMeta,
                                 const void* expectedUMapMetaPrimaryVtbl) {
    if (!candidateMeta || !expectedUMapMetaPrimaryVtbl) {
        return nullptr;
    }
    const auto* bytes = static_cast<const uint8_t*>(candidateMeta);
    const void* vtbl = nullptr;
    std::memcpy(&vtbl, bytes, sizeof(vtbl));
    if (vtbl != expectedUMapMetaPrimaryVtbl) {
        return nullptr;
    }
    void* innerObj = nullptr;
    std::memcpy(&innerObj, bytes + kOff_UMapMeta_InnerObj, sizeof(innerObj));
    return innerObj;
}

bool MatchesActiveMapMeta(const void* ownerObj,
                          const void* activeMeta,
                          const void* activeInnerObj) {
    if (!ownerObj || !activeMeta) {
        return false;
    }
    return ownerObj == activeMeta || (activeInnerObj != nullptr && ownerObj == activeInnerObj);
}

namespace {

std::string ToLowerCopy(const char* s) {
    if (!s) return {};
    std::string out;
    out.reserve(std::strlen(s));
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
        out.push_back(static_cast<char>(std::tolower(*p)));
    }
    return out;
}

bool ContainsToken(const std::string& hay, const char* needle) {
    return hay.find(needle) != std::string::npos;
}

bool ContainsWordToken(const std::string& hay, const char* tok) {
    const size_t tlen = std::strlen(tok);
    if (tlen == 0) return false;
    size_t pos = 0;
    while ((pos = hay.find(tok, pos)) != std::string::npos) {
        const bool leftOk  = (pos == 0) || !std::isalnum(static_cast<unsigned char>(hay[pos - 1]));
        const size_t end   = pos + tlen;
        const bool rightOk = (end >= hay.size()) || !std::isalnum(static_cast<unsigned char>(hay[end]));
        if (leftOk && rightOk) return true;
        pos += 1;
    }
    return false;
}

int BaseFactionFor(int fac) {
    if (fac == 4) return 0; // Ger_DAK -> Germany
    if (fac == 5) return 3; // Brit_EighthArmy -> Commonwealth
    return fac;
}

} // namespace

int ClassifyClimateFromName(const char* nameOrPath) {
    const std::string low = ToLowerCopy(nameOrPath);
    if (low.empty()) return 0;
    if (ContainsToken(low, "winter") || ContainsToken(low, "snow") ||
        ContainsToken(low, "foy") || ContainsToken(low, "kharkov") ||
        ContainsToken(low, "elsenborn") || ContainsToken(low, "kha_") || ContainsToken(low, "ebr_")) {
        return 1; // winter
    }
    if (ContainsToken(low, "desert") || ContainsToken(low, "_na") || ContainsToken(low, "na_") ||
        ContainsToken(low, "elalamein") || ContainsToken(low, "ela_") ||
        ContainsToken(low, "tobruk") || ContainsToken(low, "tob_") ||
        ContainsToken(low, "africa") || ContainsToken(low, "dak") ||
        ContainsToken(low, "eighth") || ContainsToken(low, "8th")) {
        return 2; // desert
    }
    return 0; // std
}

VehicleArchetype ClassifyVehicleArchetype(const char* nameOrPath) {
    const std::string low = ToLowerCopy(nameOrPath);
    if (low.empty()) return VehicleArchetype::Unknown;

    // Halftrack
    if (ContainsToken(low, "halftrack")) {
        return VehicleArchetype::Halftrack;
    }
    // Jeeps (Kubelwagen / Jeep / GAZ-67 / GAZ-68)
    if (ContainsToken(low, "jeep") || ContainsToken(low, "kubel") || ContainsToken(low, "gaz67") || ContainsToken(low, "gaz68")) {
        return ContainsToken(low, "supply") ? VehicleArchetype::SupplyJeep : VehicleArchetype::Jeep;
    }
    // Trucks (Opel Blitz / GMC Deuce / ZiS-5 / Bedford / Ford)
    if (ContainsToken(low, "opel") || ContainsToken(low, "gmc") || ContainsToken(low, "deuce") ||
        ContainsToken(low, "zis") || ContainsToken(low, "bedford") || ContainsToken(low, "ford") ||
        ContainsToken(low, "truck")) {
        if (ContainsToken(low, "supply")) return VehicleArchetype::SupplyTruck;
        if (ContainsToken(low, "transport") || ContainsToken(low, "troop")) return VehicleArchetype::TransportTruck;
        return VehicleArchetype::TransportTruck;
    }
    // SPGs / Assault Howitzers
    if (ContainsToken(low, "brummbar") || ContainsToken(low, "bishop") ||
        ContainsToken(low, "sherman_105") || ContainsToken(low, "kv-2") || ContainsToken(low, "kv2") ||
        ContainsToken(low, "churchill_avre") || ContainsToken(low, "panzeriii") || ContainsToken(low, "spg")) {
        return VehicleArchetype::Spg;
    }
    // Recon / Scout Armored Cars
    if (ContainsToken(low, "puma") || ContainsToken(low, "greyhound") ||
        ContainsToken(low, "ba_10") || ContainsToken(low, "ba-10") || ContainsToken(low, "ba10") ||
        ContainsToken(low, "daimler") || ContainsToken(low, "recon") || ContainsToken(low, "scout")) {
        return VehicleArchetype::ReconTank;
    }
    // Light Tanks
    if (ContainsToken(low, "luchs") || ContainsToken(low, "stuart") ||
        ContainsToken(low, "t70") || ContainsToken(low, "t-70") || ContainsToken(low, "t_70") ||
        ContainsToken(low, "tetrarch") || ContainsToken(low, "lighttank") || ContainsToken(low, "light_tank")) {
        return VehicleArchetype::LightTank;
    }
    // Heavy Tanks
    if (ContainsToken(low, "tiger") || ContainsToken(low, "panther") ||
        ContainsToken(low, "jumbo") || ContainsToken(low, "is_1") || ContainsToken(low, "is-1") || ContainsToken(low, "is1") ||
        ContainsToken(low, "churchill") || ContainsToken(low, "firefly") ||
        ContainsToken(low, "heavytank") || ContainsToken(low, "heavy_tank")) {
        return VehicleArchetype::HeavyTank;
    }
    // Medium Tanks
    if (ContainsToken(low, "panzeriv") || ContainsToken(low, "pziv") || ContainsToken(low, "pz4") ||
        ContainsToken(low, "sherman") || ContainsToken(low, "t34") || ContainsToken(low, "t-34") || ContainsToken(low, "t_34") ||
        ContainsToken(low, "cromwell") || ContainsToken(low, "crusader") ||
        ContainsToken(low, "mediumtank") || ContainsToken(low, "medium_tank")) {
        return VehicleArchetype::MediumTank;
    }
    return VehicleArchetype::Unknown;
}

int ClassifyVehicleFactionFromName(const char* nameOrPath) {
    const std::string low = ToLowerCopy(nameOrPath);
    if (low.empty()) return -1;
    const bool isDesert = (ClassifyClimateFromName(low.c_str()) == 2);

    // Soviet / Russia (EFaction::Russia = 2)
    if (ContainsToken(low, "t34") || ContainsToken(low, "t-34") || ContainsToken(low, "t_34") ||
        ContainsToken(low, "t70") || ContainsToken(low, "t-70") || ContainsToken(low, "is_1") ||
        ContainsToken(low, "is-1") || ContainsToken(low, "kv-2") || ContainsToken(low, "kv2") ||
        ContainsToken(low, "ba_10") || ContainsToken(low, "ba-10") || ContainsToken(low, "zis") ||
        ContainsToken(low, "gaz67") || ContainsToken(low, "gaz68") ||
        ContainsWordToken(low, "ru") || ContainsWordToken(low, "rus") || ContainsToken(low, "soviet") || ContainsToken(low, "ussr")) {
        return 2;
    }
    // British / Commonwealth / 8th Army (EFaction::Commonwealth = 3, Brit_EighthArmy = 5)
    if (ContainsToken(low, "cromwell") || ContainsToken(low, "crusader") || ContainsToken(low, "churchill") ||
        ContainsToken(low, "firefly") || ContainsToken(low, "tetrarch") || ContainsToken(low, "daimler") ||
        ContainsToken(low, "bedford") || ContainsToken(low, "bishop") || ContainsToken(low, "jeepcom") ||
        ContainsToken(low, "stuart_honey") || ContainsToken(low, "halftrack_uk") ||
        ContainsWordToken(low, "uk") || ContainsWordToken(low, "gb") || ContainsWordToken(low, "com") ||
        ContainsToken(low, "brit") || ContainsToken(low, "commonwealth") || ContainsToken(low, "eighth") || ContainsToken(low, "8th")) {
        return isDesert ? 5 : 3;
    }
    // Germany / DAK (EFaction::Germany = 0, Ger_DAK = 4)
    if (ContainsToken(low, "panzer") || ContainsToken(low, "tiger") || ContainsToken(low, "panther") ||
        ContainsToken(low, "luchs") || ContainsToken(low, "puma") || ContainsToken(low, "opel") ||
        ContainsToken(low, "kubel") || ContainsToken(low, "brummbar") || ContainsToken(low, "halftrack_ger") ||
        ContainsToken(low, "halftrackwinter_ger") || ContainsWordToken(low, "ger") || ContainsToken(low, "germany") ||
        ContainsToken(low, "dak") || ContainsWordToken(low, "axis")) {
        return isDesert ? 4 : 0;
    }
    // United States (EFaction::UnitedStates = 1)
    if (ContainsToken(low, "sherman") || ContainsToken(low, "stuart") || ContainsToken(low, "greyhound") ||
        ContainsToken(low, "gmc") || ContainsToken(low, "deuce") || ContainsToken(low, "jeepus") ||
        ContainsToken(low, "jeepwinterus") || ContainsToken(low, "halftrack_us") ||
        ContainsToken(low, "halftrackwinter_us") || ContainsToken(low, "ford") ||
        ContainsWordToken(low, "us") || ContainsWordToken(low, "usa") || ContainsToken(low, "american")) {
        return 1;
    }
    return -1;
}

int ClassifyAbilityAssetPath(const char* path, int* outClimate, bool* outIsSkirmish) {
    const std::string low = ToLowerCopy(path);
    if (outClimate)    *outClimate    = ClassifyClimateFromName(low.c_str());
    if (outIsSkirmish) *outIsSkirmish = ContainsToken(low, "skirmish") || ContainsToken(low, "_skm") || ContainsToken(low, "skm_");
    if (low.empty()) return -1;

    const bool isDesert = (ClassifyClimateFromName(low.c_str()) == 2);

    // Explicit DAK (4)
    if (ContainsToken(low, "dak") || ContainsToken(low, "afrikakorps") ||
        ((ContainsToken(low, "elalamein") || ContainsToken(low, "tobruk") || ContainsToken(low, "desert") || ContainsToken(low, "africa")) &&
         (ContainsWordToken(low, "ger") || ContainsToken(low, "germany") || ContainsToken(low, "axis")))) {
        return 4;
    }
    // Explicit British 8th Army (5)
    if (ContainsToken(low, "8th") || ContainsToken(low, "eighth") || ContainsWordToken(low, "b8a") ||
        ((ContainsToken(low, "elalamein") || ContainsToken(low, "tobruk") || ContainsToken(low, "desert") || ContainsToken(low, "africa")) &&
         (ContainsWordToken(low, "gb") || ContainsWordToken(low, "uk") || ContainsWordToken(low, "com") ||
          ContainsToken(low, "brit") || ContainsToken(low, "allies")))) {
        return 5;
    }
    // Russia / Soviet (2)
    if (ContainsToken(low, "soviet") || ContainsToken(low, "russia") || ContainsToken(low, "ussr") ||
        ContainsWordToken(low, "rus") || ContainsWordToken(low, "ru") || ContainsWordToken(low, "sov") ||
        ((ContainsToken(low, "kursk") || ContainsToken(low, "stalingrad") || ContainsToken(low, "kharkov")) &&
         ContainsToken(low, "allies"))) {
        return 2;
    }
    // Great Britain / Commonwealth (3)
    if (ContainsToken(low, "commonwealth") || ContainsToken(low, "british") || ContainsToken(low, "britain") ||
        ContainsWordToken(low, "gb") || ContainsWordToken(low, "uk") || ContainsWordToken(low, "com") ||
        ContainsWordToken(low, "brit") || ContainsToken(low, "canadian") ||
        (ContainsToken(low, "driel") && ContainsToken(low, "allies"))) {
        return isDesert ? 5 : 3;
    }
    // United States (1)
    if (ContainsToken(low, "unitedstates") || ContainsToken(low, "american") ||
        ContainsWordToken(low, "usa") || ContainsWordToken(low, "us") || ContainsToken(low, "allies_us")) {
        return 1;
    }
    // Germany (0)
    if (ContainsToken(low, "germany") || ContainsToken(low, "german") || ContainsToken(low, "wehrmacht") ||
        ContainsWordToken(low, "ger") || ContainsToken(low, "axis_ger")) {
        return isDesert ? 4 : 0;
    }
    return -1;
}

namespace {

// =============================================================================
// Dual-Build Verified RVA Profiles (Steam & Epic Games Store, UE 4.25)
// =============================================================================

struct FactionRvaProfile {
    HLLBuild::Target target;

    uintptr_t guObjectArrayObjects;
    uintptr_t guObjectArrayNumElements;
    uintptr_t gWorld;
    uintptr_t bNamePoolInitialized;
    uintptr_t namePoolData;

    uintptr_t getCurrentMapMeta;
    uintptr_t netDriverGetNetMode;
    uintptr_t staticLoadObject;
    uintptr_t mapAbilityDataStaticClass;

    uintptr_t anchorGWorldLoad;
    uintptr_t anchorUMapMetaCtor;
    uintptr_t anchorMapMetaCtorLea;
    uintptr_t anchorMapDataCtorLea;

    uint8_t   sigGWorldLoad[12];
    uint8_t   sigUMapMetaCtor[31]; // Verifies Primary vtbl, Iface vtbl (+0x28), innerObj (+0x30), innerIface (+0x38)
    uint8_t   sigMapMetaCtorLea[7];
    uint8_t   sigMapDataCtorLea[7];
    uint8_t   sigMapAbilityDataStaticClass[16];
    uint8_t   sigPrePlacedBeginPlay[16];

    // Primary UObject vtables (used to safely identify UMapMeta / UHLLMapMetaTemplate / UMapMetaDataAsset)
    uintptr_t vtUMapMetaPrimary;
    uintptr_t vtMapMetaPrimary;
    uintptr_t vtMapDataPrimary;
    uintptr_t vtPrePlacedSpawnerPrimary;

    // Interface subobject vtables (IHLLMapMetaInterface)
    uintptr_t vtUMapMetaIface;
    uintptr_t vtMapMetaIface;
    uintptr_t vtMapDataIface;

    // Target function RVAs — VTable 0 (UMapMeta wrapper)
    uintptr_t uMapMetaGetAxisFaction;
    uintptr_t uMapMetaGetAlliesFaction;
    uintptr_t uMapMetaGetAxisAbilityData;
    uintptr_t uMapMetaGetAlliesAbilityData;
    uintptr_t uMapMetaGetLoadoutOverrideData;
    uintptr_t uMapMetaGetCommanderOverrideData;

    // Target function RVAs — VTable 1 (UHLLMapMetaTemplate)
    uintptr_t mapMetaGetAxisFaction;
    uintptr_t mapMetaGetAlliesFaction;
    uintptr_t mapMetaGetAxisAbilityData;
    uintptr_t mapMetaGetAlliesAbilityData;
    uintptr_t mapMetaGetLoadoutOverrideData;
    uintptr_t mapMetaGetCommanderOverrideData;

    // Target function RVAs — VTable 2 (UMapMetaDataAsset)
    uintptr_t mapDataGetAxisFaction;
    uintptr_t mapDataGetAlliesFaction;
    uintptr_t mapDataGetAxisAbilityData;
    uintptr_t mapDataGetAlliesAbilityData;
    uintptr_t mapDataGetLoadoutOverrideData;
    uintptr_t mapDataGetCommanderOverrideData;

    // Target function RVAs — VTable 3 (AHLLVehicleSpawner_PrePlaced)
    uintptr_t prePlacedBeginPlay;
};

constexpr FactionRvaProfile kProfileSteam = {
    HLLBuild::Target::Steam,
    0x0460F740, // GUObjectArray.Objects
    0x0460F754, // GUObjectArray.NumElements
    0x04750600, // GWorld
    0x045E3730, // bNamePoolInitialized
    0x045E3740, // NamePoolData
    0x00A89F70, // FMapMetaRetriever::Get
    0x026B5AD0, // UNetDriver::GetNetMode
    0x012C6A20, // StaticLoadObject
    0x00EE0050, // UHLLMapAbilityData::StaticClass
    0x005BD542, // Anchor_GWorldLoad
    0x00F2CBE9, // Anchor_UMapMetaCtor (InternalConstructor<UMapMeta>+0x19)
    0x00B10E08, // Anchor_MapMetaCtorLea
    0x00F2CDE9, // Anchor_MapDataCtorLea
    { 0x48, 0x8B, 0x1D, 0xB7, 0x30, 0x19, 0x04, 0x48, 0x85, 0xDB, 0x74, 0x3B },
    {
        0x48, 0x8D, 0x05, 0xE8, 0x1E, 0x61, 0x02, // lea rax, [vtUMapMetaPrimary = 0x0353EAD8]
        0x48, 0x89, 0x03,                         // mov [rbx], rax
        0x48, 0x8D, 0x05, 0x3E, 0x21, 0x61, 0x02, // lea rax, [vtUMapMetaIface   = 0x0353ED38]
        0x48, 0x89, 0x43, 0x28,                   // mov [rbx + 0x28], rax
        0x33, 0xC0,                               // xor eax, eax
        0x48, 0x89, 0x43, 0x30,                   // mov [rbx + 0x30], rax
        0x48, 0x89, 0x43, 0x38                    // mov [rbx + 0x38], rax
    },
    { 0x48, 0x8D, 0x05, 0x61, 0xC7, 0x87, 0x02 },
    { 0x48, 0x8D, 0x05, 0xB0, 0x24, 0x61, 0x02 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x87, 0xF5, 0x5E },
    { 0x40, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA8, 0x06, 0x6A, 0x03 },
    0x0353EAD8, // VT_UMapMeta_Primary
    0x0338D570, // VT_MapMeta_Primary
    0x0353F2A0, // VT_MapData_Primary
    0x03426DA0, // VT_PrePlacedSpawner_Primary
    0x0353ED38, // VT_UMapMeta_Iface
    0x0338D7D0, // VT_MapMeta_Iface
    0x0353F500, // VT_MapData_Iface
    0x00A89000, // UMapMeta::GetAxisFaction
    0x00A88FC0, // UMapMeta::GetAlliesFaction
    0x00A88FE0, // UMapMeta::GetAxisAbilityData
    0x00A88FA0, // UMapMeta::GetAlliesAbilityData
    0x00A89110, // UMapMeta::GetLoadoutOverrideData
    0x00A89020, // UMapMeta::GetCommanderOverrideData
    0x00B114A0, // MapMeta::GetAxisFaction
    0x00B11490, // MapMeta::GetAlliesFaction
    0x008F6470, // MapMeta::GetAxisAbilityData
    0x00B11480, // MapMeta::GetAlliesAbilityData
    0x00B11510, // MapMeta::GetLoadoutOverrideData
    0x00B114B0, // MapMeta::GetCommanderOverrideData
    0x0085DAE0, // MapData::GetAxisFaction
    0x00A87510, // MapData::GetAlliesFaction
    0x00A87520, // MapData::GetAxisAbilityData
    0x00A87490, // MapData::GetAlliesAbilityData
    0x00A87B30, // MapData::GetLoadoutOverrideData
    0x00A875A0, // MapData::GetCommanderOverrideData
    0x00DF31C0  // AHLLVehicleSpawner_PrePlaced::BeginPlay
};

constexpr FactionRvaProfile kProfileEpic = {
    HLLBuild::Target::Epic,
    0x0460E580, // GUObjectArray.Objects (-0x11C0)
    0x0460E594, // GUObjectArray.NumElements (-0x11C0)
    0x0474F440, // GWorld (-0x11C0)
    0x045E2570, // bNamePoolInitialized (-0x11C0)
    0x045E2580, // NamePoolData (-0x11C0)
    0x00A89F80, // FMapMetaRetriever::Get (+0x10)
    0x026B4E10, // UNetDriver::GetNetMode (-0xCC0)
    0x012C5E20, // StaticLoadObject (-0xC00)
    0x00EDF590, // UHLLMapAbilityData::StaticClass (-0xAC0)
    0x005BD542, // Anchor_GWorldLoad (+0x0)
    0x00F2C0E9, // Anchor_UMapMetaCtor (InternalConstructor<UMapMeta>+0x19, -0xB00)
    0x00B10E18, // Anchor_MapMetaCtorLea (+0x10)
    0x00F2C2E9, // Anchor_MapDataCtorLea (-0xB00)
    { 0x48, 0x8B, 0x1D, 0xF7, 0x1E, 0x19, 0x04, 0x48, 0x85, 0xDB, 0x74, 0x3B },
    {
        0x48, 0x8D, 0x05, 0x48, 0x15, 0x61, 0x02, // lea rax, [vtUMapMetaPrimary = 0x0353D638]
        0x48, 0x89, 0x03,                         // mov [rbx], rax
        0x48, 0x8D, 0x05, 0x9E, 0x17, 0x61, 0x02, // lea rax, [vtUMapMetaIface   = 0x0353D898]
        0x48, 0x89, 0x43, 0x28,                   // mov [rbx + 0x28], rax
        0x33, 0xC0,                               // xor eax, eax
        0x48, 0x89, 0x43, 0x30,                   // mov [rbx + 0x30], rax
        0x48, 0x89, 0x43, 0x38                    // mov [rbx + 0x38], rax
    },
    { 0x48, 0x8D, 0x05, 0x71, 0xB7, 0x87, 0x02 },
    { 0x48, 0x8D, 0x05, 0x10, 0x1B, 0x61, 0x02 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x87, 0xEE, 0x5E },
    { 0x40, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x68, 0xFE, 0x69, 0x03 },
    0x0353D638, // VT_UMapMeta_Primary (-0x14A0)
    0x0338C590, // VT_MapMeta_Primary (-0xFE0)
    0x0353DE00, // VT_MapData_Primary (-0x14A0)
    0x03425900, // VT_PrePlacedSpawner_Primary (-0x14A0)
    0x0353D898, // VT_UMapMeta_Iface (-0x14A0)
    0x0338C7F0, // VT_MapMeta_Iface (-0xFE0)
    0x0353E060, // VT_MapData_Iface (-0x14A0)
    0x00A89010, // UMapMeta::GetAxisFaction (+0x10)
    0x00A88FD0, // UMapMeta::GetAlliesFaction (+0x10)
    0x00A88FF0, // UMapMeta::GetAxisAbilityData (+0x10)
    0x00A88FB0, // UMapMeta::GetAlliesAbilityData (+0x10)
    0x00A89120, // UMapMeta::GetLoadoutOverrideData (+0x10)
    0x00A89030, // UMapMeta::GetCommanderOverrideData (+0x10)
    0x00B114B0, // MapMeta::GetAxisFaction (+0x10)
    0x00B114A0, // MapMeta::GetAlliesFaction (+0x10)
    0x008F6480, // MapMeta::GetAxisAbilityData (+0x10)
    0x00B11490, // MapMeta::GetAlliesAbilityData (+0x10)
    0x00B11520, // MapMeta::GetLoadoutOverrideData (+0x10)
    0x00B114C0, // MapMeta::GetCommanderOverrideData (+0x10)
    0x0085DAE0, // MapData::GetAxisFaction (+0x0)
    0x00A87520, // MapData::GetAlliesFaction (+0x10)
    0x00A87530, // MapData::GetAxisAbilityData (+0x10)
    0x00A874A0, // MapData::GetAlliesAbilityData (+0x10)
    0x00A87B40, // MapData::GetLoadoutOverrideData (+0x10)
    0x00A875B0, // MapData::GetCommanderOverrideData (+0x10)
    0x00DF2850  // AHLLVehicleSpawner_PrePlaced::BeginPlay (-0x970)
};

const FactionRvaProfile* SelectProfile(HLLBuild::Target target) {
    if (target == HLLBuild::Target::Steam) return &kProfileSteam;
    if (target == HLLBuild::Target::Epic)  return &kProfileEpic;
    return nullptr;
}

// VTable slot offsets (100% identical across Steam & Epic)
constexpr uintptr_t kVOff_GetAxisFaction           = 0x0E8;
constexpr uintptr_t kVOff_GetAlliesFaction         = 0x0F0;
constexpr uintptr_t kVOff_GetAxisAbilityData       = 0x100;
constexpr uintptr_t kVOff_GetAlliesAbilityData     = 0x108;
constexpr uintptr_t kVOff_GetLoadoutOverrideData   = 0x128;
constexpr uintptr_t kVOff_GetCommanderOverrideData = 0x130;
constexpr uintptr_t kVOff_Actor_BeginPlay          = 0x328;

// Struct field offsets (100% identical across Steam & Epic)
constexpr ptrdiff_t kOff_UWorld_NetDriver          = 0x38;
constexpr ptrdiff_t kOff_GameState_CachedMapMeta   = 0x360;
constexpr ptrdiff_t kOff_UObject_Flags             = 0x08;
constexpr ptrdiff_t kOff_UObject_InternalIndex     = 0x0C;
constexpr ptrdiff_t kOff_UObject_Class             = 0x10;
constexpr ptrdiff_t kOff_UObject_Name              = 0x18;
constexpr ptrdiff_t kOff_UObject_Outer             = 0x20;
constexpr ptrdiff_t kOff_UStruct_SuperStruct       = 0x40;
constexpr ptrdiff_t kOff_DataTable_RowMap          = 0x30;
constexpr ptrdiff_t kOff_PrePlaced_SpawnData       = 0x260;
constexpr ptrdiff_t kOff_VehicleSpawnData_AssetFName = 0x18; // +0x08 VehicleClass + 0x10 ObjectID.AssetPathName

constexpr uint32_t  kRF_ClassDefaultObject         = 0x00000010u;
constexpr int32_t   kFUObjFlag_UnreachableOrKill   = 0x30000000; // Unreachable (0x10000000) | PendingKill (0x20000000)
constexpr int32_t   kFUObjFlag_RootSet             = 0x40000000; // EInternalObjectFlags::RootSet
constexpr int       kNumSelectableFactions         = 6;          // EFaction 0..5

struct RawUObjectItem {
    void*   Object;
    int32_t Flags;
    int32_t ClusterRootIndex;
    int32_t SerialNumber;
    int32_t Pad;
};
static_assert(sizeof(RawUObjectItem) == 24, "UE 4.25 FUObjectItem must be 24 bytes");

using FnGetFaction        = uint8_t (*)(void* iface);
using FnGetAbilityData    = void*   (*)(void* iface);
using FnGetTeamData       = void*   (*)(void* iface, const uint8_t* teamPtr);
using FnGetCurrentMapMeta = void*   (*)(void* world);
using FnNetDriverNetMode  = int     (*)(void* netDriver);
using FnStaticClass       = void*   (*)();
using FnStaticLoadObject  = void*   (*)(void* cls, void* inOuter, const wchar_t* name,
                                        const wchar_t* filename, uint32_t loadFlags,
                                        void* sandbox, bool bAllowObjectReconciliation,
                                        const void* inSerializeContext);
using FnActorBeginPlay    = void    (*)(void* actor);

struct VSlotSpec {
    const char* name;
    uintptr_t   slotRva;
    uintptr_t   expectedFnRva;
    size_t      sigLen;
    uint8_t     sig[32];
    void*       hookFn;
    void**      origOut;
};

struct WeakObjRef {
    void*   ptr           = nullptr;
    int32_t internalIndex = -1;
    int32_t serialNumber  = 0;

    bool Matches(void* p, int32_t idx, int32_t serial) const {
        return ptr != nullptr && ptr == p && internalIndex == idx && serialNumber == serial;
    }
};

// =============================================================================
// Lightweight SpinLock for diagnostic log deduplication (no CRT/OS init order deps)
// =============================================================================

struct SpinLock {
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    void Lock() {
        while (flag.test_and_set(std::memory_order_acquire)) {
            YieldProcessor();
        }
    }
    void Unlock() {
        flag.clear(std::memory_order_release);
    }
};

struct ScopedSpinLock {
    SpinLock& lock;
    explicit ScopedSpinLock(SpinLock& l) : lock(l) { lock.Lock(); }
    ~ScopedSpinLock() { lock.Unlock(); }
};

// =============================================================================
// Runtime state
// =============================================================================

uintptr_t                   g_gameBase            = 0;
const FactionRvaProfile*    g_activeProfile       = nullptr;
std::atomic<bool>           g_initialized{false};
std::atomic<bool>           g_hooksInstalled{false};
std::atomic<int>            g_team1Opt{kOptDefault};
std::atomic<int>            g_team2Opt{kOptDefault};
std::atomic<uint8_t>        g_zombieTeam{0};
std::atomic<bool>           g_clientSyncActive{false};
std::atomic<int>            g_clientTeam1Opt{kOptDefault};
std::atomic<int>            g_clientTeam2Opt{kOptDefault};
std::atomic<LogCallbackFn>  g_logCallback{nullptr};

std::atomic<void*>          g_tickWorld{nullptr};
std::atomic<int32_t>        g_tickWorldIdx{-1};
std::atomic<int32_t>        g_tickWorldSerial{0};
std::atomic<void*>          g_tickActiveMapMeta{nullptr};
std::atomic<bool>           g_tickIsListenServer{false};
std::atomic<bool>           g_tickIsClientSynced{false};

// Early-match cache (handles PreInitializeComponents / InitGame / BeginPlay before first tick)
WeakObjRef                  g_earlyWorld;
WeakObjRef                  g_earlyMapMeta;

// Cross-faction UHLLAbilityData* cache (weak-validated via GUObjectArray serial+flags)
WeakObjRef                  g_abilityCacheWorld;
bool                        g_abilityScanDone     = false;
WeakObjRef                  g_abilityByFaction[kNumSelectableFactions];
bool                        g_abilityFromStaticLoad[kNumSelectableFactions]{};

struct AbilityAssetEntry {
    std::string objPath;
    int         faction    = -1;
    int         climate    = 0;
    bool        isSkirmish = false;
};
SpinLock                       g_abilityIndexLock;
std::vector<AbilityAssetEntry> g_abilityAssetEntries;
uint64_t                       g_abilityIndexMtime   = 0;
std::vector<WeakObjRef>        g_pinnedRootObjects;

wchar_t                     g_modDirPath[MAX_PATH]   = {};
std::atomic<int>            g_mapClimate{0};
std::atomic<bool>           g_mapIsSkirmish{false};

// Diagnostic log dedupe state (logs once per active match + config tuple)
SpinLock                    g_logDedupeLock;
void*                       g_loggedMeta          = nullptr;
int                         g_loggedT1            = -1;
int                         g_loggedT2            = -1;
uint32_t                    g_loggedEventMask     = 0; // bit0=factionFired, bit1=axisAb, bit2=alliesAb, bit3..6=ovrSuppress
wchar_t                     g_dllLogPath[MAX_PATH] = {};
bool                        g_dllLogPathResolved  = false;

FnGetCurrentMapMeta         g_fnGetCurrentMapMeta = nullptr;
FnNetDriverNetMode          g_fnNetDriverNetMode  = nullptr;
FnStaticLoadObject          g_fnStaticLoadObject  = nullptr;
FnStaticClass               g_fnAbilityDataClass  = nullptr;

// Saved original VTable targets — VTable 0 (UMapMeta wrapper)
FnGetFaction                g_origUMapMeta_GetAxisFaction           = nullptr;
FnGetFaction                g_origUMapMeta_GetAlliesFaction         = nullptr;
FnGetAbilityData            g_origUMapMeta_GetAxisAbilityData       = nullptr;
FnGetAbilityData            g_origUMapMeta_GetAlliesAbilityData     = nullptr;
FnGetTeamData               g_origUMapMeta_GetLoadoutOverrideData   = nullptr;
FnGetTeamData               g_origUMapMeta_GetCommanderOverrideData = nullptr;

// Saved original VTable targets — VTable 1 (UHLLMapMetaTemplate)
FnGetFaction                g_origMapMeta_GetAxisFaction            = nullptr;
FnGetFaction                g_origMapMeta_GetAlliesFaction          = nullptr;
FnGetAbilityData            g_origMapMeta_GetAxisAbilityData        = nullptr;
FnGetAbilityData            g_origMapMeta_GetAlliesAbilityData      = nullptr;
FnGetTeamData               g_origMapMeta_GetLoadoutOverrideData    = nullptr;
FnGetTeamData               g_origMapMeta_GetCommanderOverrideData  = nullptr;

// Saved original VTable targets — VTable 2 (UMapMetaDataAsset)
FnGetFaction                g_origMapData_GetAxisFaction            = nullptr;
FnGetFaction                g_origMapData_GetAlliesFaction          = nullptr;
FnGetAbilityData            g_origMapData_GetAxisAbilityData        = nullptr;
FnGetAbilityData            g_origMapData_GetAlliesAbilityData      = nullptr;
FnGetTeamData               g_origMapData_GetLoadoutOverrideData    = nullptr;
FnGetTeamData               g_origMapData_GetCommanderOverrideData  = nullptr;

// Saved original VTable target — VTable 3 (AHLLVehicleSpawner_PrePlaced)
FnActorBeginPlay            g_origPrePlaced_BeginPlay               = nullptr;

struct PatchedSlot {
    void** slotAddr = nullptr;
    void*  origFn   = nullptr;
};
constexpr size_t kNumPatchedSlots = 19;
PatchedSlot g_patchedSlots[kNumPatchedSlots];
size_t      g_patchedCount = 0;

thread_local bool tl_inSelfScan = false;

struct SelfScanGuard {
    bool prev;
    SelfScanGuard() : prev(tl_inSelfScan) { tl_inSelfScan = true; }
    ~SelfScanGuard() { tl_inSelfScan = prev; }
};

// =============================================================================
// Diagnostic logging (callback or direct append to HLLBotFix.log inside main.dll)
// =============================================================================

void ResolveDllLogPathOnce() {
    if (g_dllLogPathResolved) return;
    g_dllLogPathResolved = true;
    g_dllLogPath[0] = L'\0';

    HMODULE selfMod = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&ResolveDllLogPathOnce),
            &selfMod) || !selfMod) {
        return;
    }

    wchar_t modPath[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(selfMod, modPath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return;
    }

    // Only write directly to HLLBotFix.log when loaded as UE4SS ...\Mods\HLLBotFix\dlls\main.dll
    // (never create stray files when linked into standalone test binaries like behavior.exe).
    const wchar_t* slash1 = std::wcsrchr(modPath, L'\\');
    if (!slash1 || _wcsicmp(slash1 + 1, L"main.dll") != 0) {
        return;
    }
    wchar_t dirBuf[MAX_PATH] = {};
    const size_t dirLen = static_cast<size_t>(slash1 - modPath);
    if (dirLen == 0 || dirLen >= MAX_PATH) {
        return;
    }
    std::wmemcpy(dirBuf, modPath, dirLen);
    dirBuf[dirLen] = L'\0';

    wchar_t* slash2 = std::wcsrchr(dirBuf, L'\\');
    if (slash2) {
        *slash2 = L'\0';
    }
    std::swprintf(g_dllLogPath, MAX_PATH, L"%ls\\HLLBotFix.log", dirBuf);
}

void FactionLog(const char* fmt, ...) {
    char body[512];
    va_list ap;
    va_start(ap, fmt);
    const int bodyLen = std::vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);
    if (bodyLen <= 0) return;

    const LogCallbackFn cb = g_logCallback.load(std::memory_order_acquire);
    if (cb) {
        cb(body);
        return;
    }

    ResolveDllLogPathOnce();
    if (g_dllLogPath[0] == L'\0') {
        return;
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char line[640];
    int len = std::snprintf(line, sizeof(line),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [HLLBotFix] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    if (len <= 0) return;
    if (static_cast<size_t>(len) >= sizeof(line)) len = static_cast<int>(sizeof(line) - 1);

    OutputDebugStringA(line);

    HANDLE hFile = CreateFileW(
        g_dllLogPath,
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hFile, line, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(hFile);
    }
}

void ResetLogDedupeState() {
    ScopedSpinLock guard(g_logDedupeLock);
    g_loggedMeta      = nullptr;
    g_loggedT1        = -1;
    g_loggedT2        = -1;
    g_loggedEventMask = 0;
}

bool ClaimLogBit(void* activeMeta, int t1Opt, int t2Opt, uint32_t bit) {
    ScopedSpinLock guard(g_logDedupeLock);
    if (g_loggedMeta != activeMeta || g_loggedT1 != t1Opt || g_loggedT2 != t2Opt) {
        g_loggedMeta      = activeMeta;
        g_loggedT1        = t1Opt;
        g_loggedT2        = t2Opt;
        g_loggedEventMask = 0;
    }
    if ((g_loggedEventMask & bit) != 0u) {
        return false;
    }
    g_loggedEventMask |= bit;
    return true;
}

// =============================================================================
// Verification & memory helpers
// =============================================================================

bool CheckSig(uintptr_t addr, const uint8_t* expected, size_t len) {
    if (addr == 0 || expected == nullptr || len == 0) return false;
    return std::memcmp(reinterpret_cast<const void*>(addr), expected, len) == 0;
}

bool WriteVTableSlot(void** slotAddr, void* newVal) {
    if (!slotAddr) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(slotAddr, sizeof(void*), PAGE_READWRITE, &oldProt)) {
        return false;
    }
    *slotAddr = newVal;
    DWORD dummy = 0;
    VirtualProtect(slotAddr, sizeof(void*), oldProt, &dummy);
    return true;
}

const RawUObjectItem* GetObjectItemByIndex(int32_t idx) {
    if (g_gameBase == 0 || !g_activeProfile || idx < 0) return nullptr;
    const int32_t numElements =
        *reinterpret_cast<const int32_t*>(g_gameBase + g_activeProfile->guObjectArrayNumElements);
    if (idx >= numElements) return nullptr;
    const RawUObjectItem* const* chunks =
        *reinterpret_cast<const RawUObjectItem* const* const*>(g_gameBase + g_activeProfile->guObjectArrayObjects);
    if (!chunks) return nullptr;
    const int32_t chunkIdx = idx >> 16;
    const int32_t inChunk  = idx & 0xFFFF;
    const RawUObjectItem* chunk = chunks[chunkIdx];
    if (!chunk) return nullptr;
    return &chunk[inChunk];
}

bool IsLiveUObject(void* obj, int32_t* outIdx = nullptr, int32_t* outSerial = nullptr) {
    if (!obj || g_gameBase == 0 || !g_activeProfile) return false;
    const int32_t idx = *reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(obj) + kOff_UObject_InternalIndex);
    const RawUObjectItem* item = GetObjectItemByIndex(idx);
    if (!item || item->Object != obj) return false;
    if ((item->Flags & kFUObjFlag_UnreachableOrKill) != 0) return false;
    if (outIdx)    *outIdx    = idx;
    if (outSerial) *outSerial = item->SerialNumber;
    return true;
}

bool IsLiveWeakRef(const WeakObjRef& ref) {
    if (!ref.ptr) return false;
    const RawUObjectItem* item = GetObjectItemByIndex(ref.internalIndex);
    return item != nullptr &&
           item->Object == ref.ptr &&
           item->SerialNumber == ref.serialNumber &&
           (item->Flags & kFUObjFlag_UnreachableOrKill) == 0;
}

void ClearAbilityCache() {
    for (int i = 0; i < kNumSelectableFactions; ++i) {
        g_abilityByFaction[i]      = WeakObjRef{};
        g_abilityFromStaticLoad[i] = false;
    }
    g_abilityScanDone = false;
}

bool ReadFNameByIdx(uint32_t cmpIdx, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 4 || g_gameBase == 0 || !g_activeProfile) return false;
    outBuf[0] = '\0';
    if (*reinterpret_cast<const uint8_t*>(g_gameBase + g_activeProfile->bNamePoolInitialized) == 0) return false;
    const uint32_t blockIdx = cmpIdx >> 16;
    const uint32_t byteOff  = (cmpIdx & 0xFFFFu) * 2u;
    const auto* pool = reinterpret_cast<const uint8_t*>(g_gameBase + g_activeProfile->namePoolData);
    const uint32_t curBlock = *reinterpret_cast<const uint32_t*>(pool + 0x08);
    if (blockIdx > curBlock || blockIdx >= 8192u) return false;
    const uint8_t* blk = *reinterpret_cast<const uint8_t* const*>(pool + 0x10 + blockIdx * sizeof(void*));
    if (!blk) return false;
    const uint16_t hdr = *reinterpret_cast<const uint16_t*>(blk + byteOff);
    const bool wide = (hdr & 1u) != 0;
    uint32_t len = hdr >> 6;
    if (len == 0 || len >= 256u) return false;
    if (len >= bufSize) len = static_cast<uint32_t>(bufSize - 1);
    if (!wide) {
        std::memcpy(outBuf, blk + byteOff + 2u, len);
        outBuf[len] = '\0';
    } else {
        const uint16_t* ws = reinterpret_cast<const uint16_t*>(blk + byteOff + 2u);
        for (uint32_t i = 0; i < len; ++i) outBuf[i] = static_cast<char>(ws[i] & 0x7Fu);
        outBuf[len] = '\0';
    }
    return true;
}

bool ReadUObjectName(const void* obj, char* outBuf, size_t bufSize) {
    if (!obj || !outBuf || bufSize < 4) return false;
    const uint32_t cmpIdx = *reinterpret_cast<const uint32_t*>(
        static_cast<const uint8_t*>(obj) + kOff_UObject_Name);
    return ReadFNameByIdx(cmpIdx, outBuf, bufSize);
}

bool ReadUObjectPackagePath(const void* obj, std::string& outPkgPath) {
    outPkgPath.clear();
    if (!obj) return false;
    const void* cur = obj;
    for (int depth = 0; depth < 8 && cur; ++depth) {
        const void* outer = *reinterpret_cast<void* const*>(
            static_cast<const uint8_t*>(cur) + kOff_UObject_Outer);
        if (!outer) {
            char nm[256] = {};
            if (ReadUObjectName(cur, nm, sizeof(nm)) && nm[0] == '/') {
                outPkgPath = nm;
                return true;
            }
            return false;
        }
        cur = outer;
    }
    return false;
}

std::string g_discoveredAbilityDir;

bool IsUObjectA(const void* obj, const void* targetClass) {
    if (!obj || !targetClass) return false;
    const void* cls = *reinterpret_cast<const void* const*>(
        static_cast<const uint8_t*>(obj) + kOff_UObject_Class);
    for (int depth = 0; cls && depth < 32; ++depth) {
        if (cls == targetClass) return true;
        cls = *reinterpret_cast<const void* const*>(
            static_cast<const uint8_t*>(cls) + kOff_UStruct_SuperStruct);
    }
    return false;
}

RawUObjectItem* GetMutableObjectItemByIndex(int32_t idx) {
    if (g_gameBase == 0 || !g_activeProfile || idx < 0) return nullptr;
    const int32_t numElements =
        *reinterpret_cast<const int32_t*>(g_gameBase + g_activeProfile->guObjectArrayNumElements);
    if (idx >= numElements) return nullptr;
    RawUObjectItem* const* chunks =
        *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + g_activeProfile->guObjectArrayObjects);
    if (!chunks) return nullptr;
    RawUObjectItem* chunk = chunks[idx >> 16];
    if (!chunk) return nullptr;
    return &chunk[idx & 0xFFFF];
}

void PinObjectRootSet(void* obj) {
    if (!obj) return;
    int32_t idx = -1, serial = 0;
    if (!IsLiveUObject(obj, &idx, &serial)) return;
    RawUObjectItem* item = GetMutableObjectItemByIndex(idx);
    if (!item || item->Object != obj || item->SerialNumber != serial) return;
    if ((item->Flags & kFUObjFlag_RootSet) != 0) return; // Already RootSet
    InterlockedOr(reinterpret_cast<volatile LONG*>(&item->Flags), static_cast<LONG>(kFUObjFlag_RootSet));
    ScopedSpinLock guard(g_abilityIndexLock);
    for (const auto& p : g_pinnedRootObjects) {
        if (p.Matches(obj, idx, serial)) return;
    }
    g_pinnedRootObjects.push_back(WeakObjRef{ obj, idx, serial });
}

void UnpinAllRootSetObjects() {
    ScopedSpinLock guard(g_abilityIndexLock);
    for (const auto& ref : g_pinnedRootObjects) {
        RawUObjectItem* item = GetMutableObjectItemByIndex(ref.internalIndex);
        if (item && item->Object == ref.ptr && item->SerialNumber == ref.serialNumber) {
            InterlockedAnd(reinterpret_cast<volatile LONG*>(&item->Flags), ~static_cast<LONG>(kFUObjFlag_RootSet));
        }
    }
    g_pinnedRootObjects.clear();
}

void ReloadAbilityAssetsIndexLocked() {
    if (g_modDirPath[0] == L'\0') return;
    wchar_t tsvPath[MAX_PATH] = {};
    std::swprintf(tsvPath, MAX_PATH, L"%ls\\ability_assets.tsv", g_modDirPath);

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(tsvPath, GetFileExInfoStandard, &fad)) {
        return;
    }
    const uint64_t mtime =
        (static_cast<uint64_t>(fad.ftLastWriteTime.dwHighDateTime) << 32) |
        static_cast<uint64_t>(fad.ftLastWriteTime.dwLowDateTime);
    if (mtime != 0 && mtime == g_abilityIndexMtime && !g_abilityAssetEntries.empty()) {
        return;
    }

    HANDLE h = CreateFileW(tsvPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    const DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 2 * 1024 * 1024) {
        CloseHandle(h);
        return;
    }
    std::string raw(sz, '\0');
    DWORD got = 0;
    const BOOL ok = ReadFile(h, &raw[0], sz, &got, nullptr);
    CloseHandle(h);
    if (!ok || got == 0) return;
    raw.resize(got);

    std::vector<AbilityAssetEntry> parsed;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t eol = raw.find_first_of("\r\n", pos);
        if (eol == std::string::npos) eol = raw.size();
        std::string line = raw.substr(pos, eol - pos);
        pos = (eol < raw.size()) ? (eol + 1) : raw.size();
        while (pos < raw.size() && (raw[pos] == '\r' || raw[pos] == '\n')) ++pos;
        if (line.empty() || line[0] == '#') continue;

        // Format: <ObjectPath>\t<EFactionInt(-1..5)>\t<Climate(0..2)>\t<IsSkirmish(0|1)>
        // (Or single column <ObjectPath>, classified automatically!)
        size_t t1 = line.find('\t');
        std::string objPath = (t1 == std::string::npos) ? line : line.substr(0, t1);
        while (!objPath.empty() && (objPath.back() == ' ' || objPath.back() == '\t')) objPath.pop_back();
        if (objPath.empty() || objPath[0] != '/') continue;

        int fac = -1;
        int clim = 0;
        bool skm = false;
        fac = ClassifyAbilityAssetPath(objPath.c_str(), &clim, &skm);
        if (t1 != std::string::npos) {
            size_t t2 = line.find('\t', t1 + 1);
            const std::string facStr = (t2 == std::string::npos) ? line.substr(t1 + 1) : line.substr(t1 + 1, t2 - t1 - 1);
            if (!facStr.empty()) {
                const int parsedFac = std::atoi(facStr.c_str());
                if (parsedFac >= 0 && parsedFac < kNumSelectableFactions) fac = parsedFac;
            }
            if (t2 != std::string::npos) {
                size_t t3 = line.find('\t', t2 + 1);
                const std::string climStr = (t3 == std::string::npos) ? line.substr(t2 + 1) : line.substr(t2 + 1, t3 - t2 - 1);
                if (!climStr.empty()) clim = std::atoi(climStr.c_str());
                if (t3 != std::string::npos) {
                    const std::string skmStr = line.substr(t3 + 1);
                    if (!skmStr.empty()) skm = (std::atoi(skmStr.c_str()) != 0);
                }
            }
        }
        if (fac >= 0 && fac < kNumSelectableFactions) {
            parsed.push_back(AbilityAssetEntry{ std::move(objPath), fac, clim, skm });
        }
    }

    if (!parsed.empty()) {
        g_abilityAssetEntries = std::move(parsed);
        g_abilityIndexMtime   = mtime;
        FactionLog("[HLLFaction] Loaded ability_assets.tsv entries=%zu", g_abilityAssetEntries.size());
    }
}

void* TryStaticLoadAbilityForFaction(int targetFac, std::string* outLoadedPath = nullptr) {
    if (targetFac < 0 || targetFac >= kNumSelectableFactions) return nullptr;
    if (!g_fnStaticLoadObject || !g_fnAbilityDataClass) return nullptr;
    void* abCls = g_fnAbilityDataClass();
    if (!abCls) return nullptr;

    const int wantClim = g_mapClimate.load(std::memory_order_relaxed);
    const bool wantSkm = g_mapIsSkirmish.load(std::memory_order_relaxed);
    const int baseFac  = BaseFactionFor(targetFac);

    std::vector<std::pair<int, std::string>> ranked;
    {
        ScopedSpinLock guard(g_abilityIndexLock);
        ReloadAbilityAssetsIndexLocked();
        for (const auto& e : g_abilityAssetEntries) {
            if (e.faction != targetFac && e.faction != baseFac) continue;
            int score = 0;
            if (e.faction == targetFac) score += 100;
            else                        score += 50;
            if (e.isSkirmish == wantSkm) score += 40;
            else if (e.isSkirmish)       score -= 30;
            if (e.climate == wantClim)   score += 20;
            else if (e.climate == 0)     score += 10;
            // Prefer canonical commander ability data over test/dev/override assets
            const std::string low = ToLowerCopy(e.objPath.c_str());
            if (ContainsToken(low, "test") || ContainsToken(low, "debug") || ContainsToken(low, "dev")) {
                score -= 80;
            }
            ranked.emplace_back(score, e.objPath);
        }
    }
    SelfScanGuard guard;
    if (!ranked.empty()) {
        // Sort highest score first (simple insertion/selection for tiny list)
        for (size_t i = 0; i < ranked.size(); ++i) {
            size_t best = i;
            for (size_t j = i + 1; j < ranked.size(); ++j) {
                if (ranked[j].first > ranked[best].first) best = j;
            }
            if (best != i) std::swap(ranked[i], ranked[best]);
        }

        for (const auto& cand : ranked) {
            wchar_t wPath[512] = {};
            const int wLen = MultiByteToWideChar(CP_UTF8, 0, cand.second.c_str(), -1, wPath, 512);
            if (wLen <= 1) continue;
            void* loaded = g_fnStaticLoadObject(abCls, nullptr, wPath, nullptr, 0u, nullptr, true, nullptr);
            if (loaded && IsLiveUObject(loaded) && IsUObjectA(loaded, abCls)) {
                PinObjectRootSet(loaded);
                int32_t idx = -1, serial = 0;
                if (IsLiveUObject(loaded, &idx, &serial)) {
                    g_abilityByFaction[targetFac]      = WeakObjRef{ loaded, idx, serial };
                    g_abilityFromStaticLoad[targetFac] = true;
                }
                if (outLoadedPath) *outLoadedPath = cand.second;
                return loaded;
            }
        }
    }

    // Sibling-directory StaticLoadObject fallback (uses real cooked package dir observed from RU/US/GER_DefaultAbilities!)
    if (!g_discoveredAbilityDir.empty()) {
        static const char* const kFacPrefixes[kNumSelectableFactions][6] = {
            { "GER_DefaultAbilities", "Axis_DefaultAbilities", "Germany_DefaultAbilities", nullptr, nullptr, nullptr },
            { "US_DefaultAbilities",  "Allies_DefaultAbilities", "USA_DefaultAbilities",   nullptr, nullptr, nullptr },
            { "RU_DefaultAbilities",  "RUS_DefaultAbilities", "Soviet_DefaultAbilities",   nullptr, nullptr, nullptr },
            { "GB_DefaultAbilities",  "COM_DefaultAbilities", "UK_DefaultAbilities", "BRIT_DefaultAbilities", "Allies_GB_DefaultAbilities", "Commonwealth_DefaultAbilities" },
            { "DAK_DefaultAbilities", "GER_DAK_DefaultAbilities", "GER_ElAlamein_DefaultAbilities", "GER_Desert_DefaultAbilities", "GER_DefaultAbilities", nullptr },
            { "B8A_DefaultAbilities", "8thArmy_DefaultAbilities", "GB_8thArmy_DefaultAbilities", "GB_ElAlamein_DefaultAbilities", "GB_Desert_DefaultAbilities", "GB_DefaultAbilities" }
        };
        for (int pi = 0; pi < 6 && kFacPrefixes[targetFac][pi] != nullptr; ++pi) {
            const char* stem = kFacPrefixes[targetFac][pi];
            std::string fullPath = g_discoveredAbilityDir + "/" + stem + "." + stem;
            wchar_t wPath[512] = {};
            const int wLen = MultiByteToWideChar(CP_UTF8, 0, fullPath.c_str(), -1, wPath, 512);
            if (wLen <= 1) continue;
            void* loaded = g_fnStaticLoadObject(abCls, nullptr, wPath, nullptr, 0u, nullptr, true, nullptr);
            if (loaded && IsLiveUObject(loaded) && IsUObjectA(loaded, abCls)) {
                PinObjectRootSet(loaded);
                int32_t idx = -1, serial = 0;
                if (IsLiveUObject(loaded, &idx, &serial)) {
                    g_abilityByFaction[targetFac]      = WeakObjRef{ loaded, idx, serial };
                    g_abilityFromStaticLoad[targetFac] = true;
                }
                if (outLoadedPath) *outLoadedPath = fullPath;
                return loaded;
            }
        }
    }
    return nullptr;
}

void* GetCurrentGWorld() {
    if (g_gameBase == 0 || !g_activeProfile) return nullptr;
    return *reinterpret_cast<void* const*>(g_gameBase + g_activeProfile->gWorld);
}

int GetWorldNetMode(void* world) {
    if (!world || !g_fnNetDriverNetMode) return 0;
    void* netDriver = *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(world) + kOff_UWorld_NetDriver);
    if (!netDriver) return 0; // Standalone (MainMenu) has NetDriver == nullptr
    return g_fnNetDriverNetMode(netDriver); // 1=Dedicated, 2=ListenServer, 3=Client
}

bool LatchClientSyncFromWorld(void* world) {
    if (!world) return false;
    void* gs = *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(world) + 0x130);
    if (gs && IsLiveUObject(gs)) {
        HLLHostSync::Payload payload{};
        if (HLLHostSync::TryDecodeFromGameState(gs, payload)) {
            const int f1 = (payload.factionTeam1 <= kOptMax) ? static_cast<int>(payload.factionTeam1) : kOptDefault;
            const int f2 = (payload.factionTeam2 <= kOptMax) ? static_cast<int>(payload.factionTeam2) : kOptDefault;
            const bool changed = !g_clientSyncActive.load(std::memory_order_acquire) ||
                                 g_clientTeam1Opt.load(std::memory_order_relaxed) != f1 ||
                                 g_clientTeam2Opt.load(std::memory_order_relaxed) != f2;
            g_clientTeam1Opt.store(f1, std::memory_order_relaxed);
            g_clientTeam2Opt.store(f2, std::memory_order_relaxed);
            g_clientSyncActive.store(true, std::memory_order_release);
            if (changed) {
                ResetLogDedupeState();
                FactionLog("[HLLFaction] [NM_Client] Latched HostSync custom factions: team1Opt=%d team2Opt=%d", f1, f2);
            }
            return true;
        }
    }
    return g_clientSyncActive.load(std::memory_order_acquire);
}

void* ResolveActiveListenServerMapMeta(void** outWorld, bool allowClient = false, bool* outIsClient = nullptr) {
    if (outIsClient) *outIsClient = false;
    void* world = GetCurrentGWorld();
    if (!world && (g_tickIsListenServer.load(std::memory_order_acquire) ||
                   (allowClient && g_tickIsClientSynced.load(std::memory_order_acquire)))) {
        world = g_tickWorld.load(std::memory_order_acquire);
    }
    if (outWorld) *outWorld = world;
    if (!world) return nullptr;

    int32_t wIdx = -1;
    int32_t wSerial = 0;
    if (!IsLiveUObject(world, &wIdx, &wSerial)) {
        g_earlyWorld   = WeakObjRef{};
        g_earlyMapMeta = WeakObjRef{};
        return nullptr;
    }

    const int netMode = GetWorldNetMode(world);
    const bool isListen = (netMode == 2);
    const bool isClient = (allowClient && netMode == 3);
    if (!isListen && !isClient) {
        g_earlyWorld   = WeakObjRef{};
        g_earlyMapMeta = WeakObjRef{};
        return nullptr;
    }

    if (isClient) {
        if (!LatchClientSyncFromWorld(world)) {
            return nullptr;
        }
        const int cf1 = g_clientTeam1Opt.load(std::memory_order_relaxed);
        const int cf2 = g_clientTeam2Opt.load(std::memory_order_relaxed);
        if (cf1 == kOptDefault && cf2 == kOptDefault) {
            return nullptr;
        }
        if (outIsClient) *outIsClient = true;
    } else {
        if (g_team1Opt.load(std::memory_order_relaxed) == kOptDefault &&
            g_team2Opt.load(std::memory_order_relaxed) == kOptDefault) {
            return nullptr;
        }
    }

    // Fast path when OnListenServerTick / OnClientTick has already observed this exact live UWorld instance
    if (world == g_tickWorld.load(std::memory_order_acquire) &&
        wIdx == g_tickWorldIdx.load(std::memory_order_acquire) &&
        wSerial == g_tickWorldSerial.load(std::memory_order_acquire)) {
        const bool tickReady = isClient
            ? g_tickIsClientSynced.load(std::memory_order_acquire)
            : g_tickIsListenServer.load(std::memory_order_acquire);
        if (tickReady) {
            void* cached = g_tickActiveMapMeta.load(std::memory_order_acquire);
            if (cached != nullptr && IsLiveUObject(cached)) {
                return cached;
            }
        }
    }

    // Early-match path (PreInitializeComponents / InitGame / PostInitializeComponents / BeginPlay before first tick)
    if (g_earlyWorld.Matches(world, wIdx, wSerial) && IsLiveWeakRef(g_earlyMapMeta)) {
        return g_earlyMapMeta.ptr;
    }

    void* curMeta = nullptr;
    int32_t mIdx = -1;
    int32_t mSerial = 0;
    if (isClient) {
        void* gs = *reinterpret_cast<void* const*>(static_cast<const uint8_t*>(world) + 0x130);
        if (gs && IsLiveUObject(gs)) {
            void* gsMeta = *reinterpret_cast<void* const*>(
                static_cast<const uint8_t*>(gs) + kOff_GameState_CachedMapMeta);
            if (gsMeta && IsLiveUObject(gsMeta, &mIdx, &mSerial)) {
                curMeta = gsMeta;
            }
        }
    }
    if (!curMeta && g_fnGetCurrentMapMeta) {
        SelfScanGuard guard;
        void* found = g_fnGetCurrentMapMeta(world);
        if (found != nullptr && IsLiveUObject(found, &mIdx, &mSerial)) {
            curMeta = found;
        }
    }
    if (curMeta != nullptr) {
        if (!g_abilityCacheWorld.Matches(world, wIdx, wSerial)) {
            g_abilityCacheWorld = WeakObjRef{ world, wIdx, wSerial };
            ClearAbilityCache();
            char wNm[128] = {};
            if (ReadUObjectName(world, wNm, sizeof(wNm)) && wNm[0] != '\0') {
                SetMapContext(wNm);
            }
        }
        g_earlyWorld   = WeakObjRef{ world, wIdx, wSerial };
        g_earlyMapMeta = WeakObjRef{ curMeta, mIdx, mSerial };
        return curMeta;
    }
    return nullptr;
}

void* ResolveActiveMapMetaInner(void* activeMeta) {
    if (!activeMeta || g_gameBase == 0 || !g_activeProfile) return nullptr;
    const void* expectedVtbl = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtUMapMetaPrimary);
    void* innerObj = ExtractUMapMetaInnerObject(activeMeta, expectedVtbl);
    if (innerObj != nullptr && IsLiveUObject(innerObj)) {
        return innerObj;
    }
    return nullptr;
}

bool IsActiveMatchMapMeta(void* iface,
                          ptrdiff_t ifaceOffset,
                          void** outActiveMeta = nullptr,
                          void** outInnerObj   = nullptr,
                          int* outTeam1Opt     = nullptr,
                          int* outTeam2Opt     = nullptr,
                          bool* outIsClient    = nullptr) {
    if (!iface || tl_inSelfScan || !g_hooksInstalled.load(std::memory_order_acquire)) {
        return false;
    }
    void* ownerObj   = static_cast<uint8_t*>(iface) - ifaceOffset;
    bool  isClient   = false;
    void* activeMeta = ResolveActiveListenServerMapMeta(nullptr, true, &isClient);
    if (!activeMeta) {
        return false;
    }
    void* activeInner = ResolveActiveMapMetaInner(activeMeta);
    if (!MatchesActiveMapMeta(ownerObj, activeMeta, activeInner)) {
        return false;
    }
    const int t1 = isClient ? g_clientTeam1Opt.load(std::memory_order_relaxed) : g_team1Opt.load(std::memory_order_relaxed);
    const int t2 = isClient ? g_clientTeam2Opt.load(std::memory_order_relaxed) : g_team2Opt.load(std::memory_order_relaxed);
    if (t1 == kOptDefault && t2 == kOptDefault) {
        return false;
    }
    if (outActiveMeta) *outActiveMeta = activeMeta;
    if (outInnerObj)   *outInnerObj   = activeInner;
    if (outTeam1Opt)   *outTeam1Opt   = t1;
    if (outTeam2Opt)   *outTeam2Opt   = t2;
    if (outIsClient)   *outIsClient   = isClient;
    return true;
}

// =============================================================================
// Cross-faction UHLLAbilityData* cache (weak-validated, zero UDataAsset mutation)
// =============================================================================

void RecordAbilityCandidate(int fac, void* abilityPtr) {
    if (fac < 0 || fac >= kNumSelectableFactions || !abilityPtr) return;
    if (g_discoveredAbilityDir.empty()) {
        std::string pkg;
        if (ReadUObjectPackagePath(abilityPtr, pkg)) {
            const size_t slash = pkg.rfind('/');
            if (slash != std::string::npos && slash > 0) {
                g_discoveredAbilityDir = pkg.substr(0, slash);
                FactionLog("[HLLFaction] Discovered cooked UHLLMapAbilityData dir=%s (sample=%s)",
                           g_discoveredAbilityDir.c_str(), pkg.c_str());
            }
        }
    }
    if (g_abilityByFaction[fac].ptr != nullptr) return;
    int32_t idx = -1;
    int32_t serial = 0;
    if (!IsLiveUObject(abilityPtr, &idx, &serial)) return;
    g_abilityByFaction[fac].ptr           = abilityPtr;
    g_abilityByFaction[fac].internalIndex = idx;
    g_abilityByFaction[fac].serialNumber  = serial;
}

void ScanLoadedAbilityData() {
    if (g_gameBase == 0 || !g_activeProfile) return;
    SelfScanGuard guard;

    const int32_t numElements =
        *reinterpret_cast<const int32_t*>(g_gameBase + g_activeProfile->guObjectArrayNumElements);
    const RawUObjectItem* const* chunks =
        *reinterpret_cast<const RawUObjectItem* const* const*>(g_gameBase + g_activeProfile->guObjectArrayObjects);
    if (!chunks || numElements <= 0 || numElements > 4 * 1024 * 1024) return;

    const void* const vtMapMetaPrimary = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtMapMetaPrimary);
    const void* const vtMapDataPrimary = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtMapDataPrimary);

    // Pass 1: UHLLMapMetaTemplate (direct UPROPERTY pointers, loaded from MapMetaTable)
    // Pass 2: UMapMetaDataAsset (scenario commander ability pointers for any remaining factions)
    // Pass 3: Already-loaded UHLLMapAbilityData instances in GUObjectArray (e.g. preloaded by Lua)
    void* const abDataCls = g_fnAbilityDataClass ? g_fnAbilityDataClass() : nullptr;
    const bool wantSkm    = g_mapIsSkirmish.load(std::memory_order_relaxed);
    for (int pass = 0; pass < 3; ++pass) {
        bool allFound = true;
        for (int f = 0; f < kNumSelectableFactions; ++f) {
            if (g_abilityByFaction[f].ptr == nullptr) {
                allFound = false;
                break;
            }
        }
        if (allFound) break;
        if (pass == 2 && !abDataCls) break;

        for (int32_t i = 0; i < numElements; ++i) {
            const RawUObjectItem* chunk = chunks[i >> 16];
            if (!chunk) continue;
            const RawUObjectItem& item = chunk[i & 0xFFFF];
            void* obj = item.Object;
            if (!obj || (item.Flags & kFUObjFlag_UnreachableOrKill) != 0) continue;

            const auto* bytes = static_cast<const uint8_t*>(obj);
            const uint32_t objFlags = *reinterpret_cast<const uint32_t*>(bytes + kOff_UObject_Flags);
            if ((objFlags & kRF_ClassDefaultObject) != 0) continue;

            const void* vtbl = *reinterpret_cast<const void* const*>(bytes);
            if (pass == 0 && vtbl == vtMapMetaPrimary) {
                void* iface = const_cast<uint8_t*>(bytes + kOff_MapMeta_Iface);
                const uint8_t axisFac   = g_origMapMeta_GetAxisFaction(iface);
                const uint8_t alliesFac = g_origMapMeta_GetAlliesFaction(iface);
                if (axisFac < kNumSelectableFactions && g_abilityByFaction[axisFac].ptr == nullptr) {
                    RecordAbilityCandidate(axisFac, g_origMapMeta_GetAxisAbilityData(iface));
                }
                if (alliesFac < kNumSelectableFactions && g_abilityByFaction[alliesFac].ptr == nullptr) {
                    RecordAbilityCandidate(alliesFac, g_origMapMeta_GetAlliesAbilityData(iface));
                }
            } else if (pass == 1 && vtbl == vtMapDataPrimary) {
                void* iface = const_cast<uint8_t*>(bytes + kOff_MapData_Iface);
                const uint8_t axisFac   = g_origMapData_GetAxisFaction(iface);
                const uint8_t alliesFac = g_origMapData_GetAlliesFaction(iface);
                if (axisFac < kNumSelectableFactions && g_abilityByFaction[axisFac].ptr == nullptr) {
                    RecordAbilityCandidate(axisFac, g_origMapData_GetAxisAbilityData(iface));
                }
                if (alliesFac < kNumSelectableFactions && g_abilityByFaction[alliesFac].ptr == nullptr) {
                    RecordAbilityCandidate(alliesFac, g_origMapData_GetAlliesAbilityData(iface));
                }
            } else if (pass == 2 && IsUObjectA(obj, abDataCls)) {
                char nm[192] = {};
                if (ReadUObjectName(obj, nm, sizeof(nm))) {
                    int clim = 0;
                    bool skm = false;
                    const int fac = ClassifyAbilityAssetPath(nm, &clim, &skm);
                    if (fac >= 0 && fac < kNumSelectableFactions &&
                        g_abilityByFaction[fac].ptr == nullptr &&
                        (skm == wantSkm || !skm)) {
                        RecordAbilityCandidate(fac, obj);
                    }
                }
            }
        }
    }
    g_abilityScanDone = true;
}

void* LookupCachedAbilityForFaction(int targetFac, const char** outSourceTag = nullptr, std::string* outLoadedPath = nullptr) {
    if (outSourceTag) *outSourceTag = "cachedAsset";
    if (targetFac < 0 || targetFac >= kNumSelectableFactions) return nullptr;

    void* world = GetCurrentGWorld();
    int32_t wIdx = -1;
    int32_t wSerial = 0;
    if (world != nullptr && IsLiveUObject(world, &wIdx, &wSerial) &&
        !g_abilityCacheWorld.Matches(world, wIdx, wSerial)) {
        g_abilityCacheWorld = WeakObjRef{ world, wIdx, wSerial };
        ClearAbilityCache();
    }

    WeakObjRef& entry = g_abilityByFaction[targetFac];
    if (entry.ptr != nullptr) {
        if (IsLiveWeakRef(entry)) {
            if (outSourceTag && g_abilityFromStaticLoad[targetFac]) *outSourceTag = "staticLoad";
            return entry.ptr;
        }
        entry = WeakObjRef{};
        g_abilityFromStaticLoad[targetFac] = false;
        g_abilityScanDone = false;
    }

    if (!g_abilityScanDone) {
        ScanLoadedAbilityData();
        if (entry.ptr != nullptr) {
            if (IsLiveWeakRef(entry)) {
                if (outSourceTag) *outSourceTag = "cachedAsset";
                return entry.ptr;
            }
            entry = WeakObjRef{};
        }
    }

    // Cross-theater on-demand StaticLoadObject (reads ability_assets.tsv + pins RootSet)
    void* loaded = TryStaticLoadAbilityForFaction(targetFac, outLoadedPath);
    if (loaded != nullptr) {
        if (outSourceTag) *outSourceTag = "staticLoad";
        return loaded;
    }

    // Base-faction fallback for desert variants (DAK -> GER, B8A -> COM) if distinct desert asset wasn't found
    const int baseFac = BaseFactionFor(targetFac);
    if (baseFac != targetFac && baseFac >= 0 && baseFac < kNumSelectableFactions) {
        if (g_abilityByFaction[baseFac].ptr != nullptr && IsLiveWeakRef(g_abilityByFaction[baseFac])) {
            if (outSourceTag) *outSourceTag = "baseFactionCache";
            return g_abilityByFaction[baseFac].ptr;
        }
        void* baseLoaded = TryStaticLoadAbilityForFaction(baseFac, outLoadedPath);
        if (baseLoaded != nullptr) {
            if (outSourceTag) *outSourceTag = "staticLoadBase";
            return baseLoaded;
        }
    }
    return nullptr;
}

// =============================================================================
// Shared hook policy helpers (shared by UMapMeta, UHLLMapMetaTemplate & UMapMetaDataAsset)
// =============================================================================

uint8_t ResolveFactionHook(
    void* iface,
    ptrdiff_t ifaceOffset,
    bool isAxisSlot,
    const char* viaLabel,
    FnGetFaction origGetAxisFac,
    FnGetFaction origGetAlliesFac)
{
    FnGetFaction origSelf  = isAxisSlot ? origGetAxisFac   : origGetAlliesFac;
    FnGetFaction origOther = isAxisSlot ? origGetAlliesFac : origGetAxisFac;

    uint8_t nativeSelf = 7;
    {
        SelfScanGuard guard;
        nativeSelf = origSelf(iface);
    }

    void* activeMeta  = nullptr;
    void* activeInner = nullptr;
    int   t1Opt       = kOptDefault;
    int   t2Opt       = kOptDefault;
    bool  isClient    = false;
    if (!IsActiveMatchMapMeta(iface, ifaceOffset, &activeMeta, &activeInner, &t1Opt, &t2Opt, &isClient)) {
        return nativeSelf;
    }

    const uint8_t resolved = ResolveTeamFaction(nativeSelf, isAxisSlot ? t1Opt : t2Opt);

    if (ClaimLogBit(activeMeta, t1Opt, t2Opt, 1u << 0)) {
        uint8_t nativeOther = 7;
        {
            SelfScanGuard guard;
            nativeOther = origOther(iface);
        }
        const uint8_t natAxis   = isAxisSlot ? nativeSelf  : nativeOther;
        const uint8_t natAllies = isAxisSlot ? nativeOther : nativeSelf;
        const uint8_t effAxis   = ResolveTeamFaction(natAxis, t1Opt);
        const uint8_t effAllies = ResolveTeamFaction(natAllies, t2Opt);
        FactionLog(
            "[HLLFaction] Active override FIRED via=%s mode=%s activeMeta=0x%p inner=0x%p "
            "team1Opt=%d(nat=%u->eff=%u) team2Opt=%d(nat=%u->eff=%u) civilWar=%d",
            viaLabel, isClient ? "NM_Client" : "NM_Listen", activeMeta, activeInner,
            t1Opt, static_cast<unsigned>(natAxis), static_cast<unsigned>(effAxis),
            t2Opt, static_cast<unsigned>(natAllies), static_cast<unsigned>(effAllies),
            (effAxis == effAllies) ? 1 : 0);
    }

    return resolved;
}

void* ResolveAbilityHook(
    void* iface,
    ptrdiff_t ifaceOffset,
    int /*unusedTeamOption*/,
    bool isAxisSlot,
    const char* viaLabel,
    FnGetFaction origGetAxisFac,
    FnGetFaction origGetAlliesFac,
    FnGetAbilityData origGetAxisAb,
    FnGetAbilityData origGetAlliesAb)
{
    FnGetAbilityData origSelf     = isAxisSlot ? origGetAxisAb    : origGetAlliesAb;
    FnGetAbilityData origOther    = isAxisSlot ? origGetAlliesAb  : origGetAxisAb;
    FnGetFaction     origSelfFac  = isAxisSlot ? origGetAxisFac   : origGetAlliesFac;
    FnGetFaction     origOtherFac = isAxisSlot ? origGetAlliesFac : origGetAxisFac;

    void* activeMeta  = nullptr;
    void* activeInner = nullptr;
    int   t1Opt       = kOptDefault;
    int   t2Opt       = kOptDefault;
    if (!IsActiveMatchMapMeta(iface, ifaceOffset, &activeMeta, &activeInner, &t1Opt, &t2Opt, nullptr)) {
        SelfScanGuard guard;
        return origSelf(iface);
    }

    const int teamOption = isAxisSlot ? t1Opt : t2Opt;
    const int targetFac = MapOptionToEFaction(teamOption);
    if (targetFac < 0) {
        SelfScanGuard guard;
        return origSelf(iface);
    }

    uint8_t nativeSelfFac  = 7;
    uint8_t nativeOtherFac = 7;
    {
        SelfScanGuard guard;
        nativeSelfFac  = origSelfFac(iface);
        nativeOtherFac = origOtherFac(iface);
    }

    const uint32_t logBit = isAxisSlot ? (1u << 1) : (1u << 2);

    if (static_cast<int>(nativeSelfFac) == targetFac) {
        SelfScanGuard guard;
        return origSelf(iface);
    }

    if (static_cast<int>(nativeOtherFac) == targetFac) {
        void* otherAb = nullptr;
        {
            SelfScanGuard guard;
            otherAb = origOther(iface);
        }
        if (otherAb != nullptr) {
            if (ClaimLogBit(activeMeta, t1Opt, t2Opt, logBit)) {
                FactionLog("[HLLFaction] Ability override via=%s slot=%s targetFac=%d source=otherTeam ptr=0x%p",
                           viaLabel, isAxisSlot ? "Axis" : "Allies", targetFac, otherAb);
            }
            return otherAb;
        }
    }

    const char* sourceTag = "cachedAsset";
    std::string loadedPath;
    void* cachedAb = LookupCachedAbilityForFaction(targetFac, &sourceTag, &loadedPath);
    if (cachedAb != nullptr) {
        if (ClaimLogBit(activeMeta, t1Opt, t2Opt, logBit)) {
            char abNm[128] = {};
            ReadUObjectName(cachedAb, abNm, sizeof(abNm));
            FactionLog("[HLLFaction] Ability override via=%s slot=%s targetFac=%d source=%s name=%s path=%s ptr=0x%p",
                       viaLabel, isAxisSlot ? "Axis" : "Allies", targetFac, sourceTag,
                       abNm[0] ? abNm : "?", loadedPath.empty() ? "-" : loadedPath.c_str(), cachedAb);
        }
        return cachedAb;
    }

    void* fallbackAb = nullptr;
    {
        SelfScanGuard guard;
        fallbackAb = origSelf(iface);
    }
    if (ClaimLogBit(activeMeta, t1Opt, t2Opt, logBit)) {
        FactionLog("[HLLFaction] Ability override via=%s slot=%s targetFac=%d source=nativeFallback ptr=0x%p",
                   viaLabel, isAxisSlot ? "Axis" : "Allies", targetFac, fallbackAb);
    }
    return fallbackAb;
}

void* ResolveOverrideDataHook(
    void* iface,
    ptrdiff_t ifaceOffset,
    const uint8_t* teamPtr,
    bool isLoadoutOverride,
    const char* viaLabel,
    FnGetFaction origGetAxisFac,
    FnGetFaction origGetAlliesFac,
    FnGetTeamData origGetOverride)
{
    void* activeMeta  = nullptr;
    void* activeInner = nullptr;
    int   t1Opt       = kOptDefault;
    int   t2Opt       = kOptDefault;
    if (!teamPtr || !IsActiveMatchMapMeta(iface, ifaceOffset, &activeMeta, &activeInner, &t1Opt, &t2Opt, nullptr)) {
        SelfScanGuard guard;
        return origGetOverride(iface, teamPtr);
    }

    const uint8_t team = *teamPtr;

    uint8_t nativeAxis   = 7;
    uint8_t nativeAllies = 7;
    {
        SelfScanGuard guard;
        nativeAxis   = origGetAxisFac(iface);
        nativeAllies = origGetAlliesFac(iface);
    }

    if (ShouldSuppressTeamOverrideData(team, nativeAxis, nativeAllies, t1Opt, t2Opt)) {
        const uint32_t bit = (isLoadoutOverride ? (1u << 3) : (1u << 5)) << ((team == 2u) ? 1u : 0u);
        if (ClaimLogBit(activeMeta, t1Opt, t2Opt, bit)) {
            const bool civilWar = ResolveTeamFaction(nativeAxis, t1Opt) == ResolveTeamFaction(nativeAllies, t2Opt);
            FactionLog("[HLLFaction] %s override suppressed via=%s team=%u civilWar=%d -> nullptr",
                       isLoadoutOverride ? "Loadout" : "Commander",
                       viaLabel, static_cast<unsigned>(team), civilWar ? 1 : 0);
        }
        return nullptr;
    }

    SelfScanGuard guard;
    return origGetOverride(iface, teamPtr);
}

// =============================================================================
// VTable 0 hooks — Outer Wrapper UMapMeta::IHLLMapMetaInterface (owner = iface - 0x28)
// =============================================================================

uint8_t Hook_UMapMeta_GetAxisFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_UMapMeta_Iface, true, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction);
}

uint8_t Hook_UMapMeta_GetAlliesFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_UMapMeta_Iface, false, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction);
}

void* Hook_UMapMeta_GetAxisAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_UMapMeta_Iface, g_team1Opt.load(std::memory_order_relaxed), true, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction,
        g_origUMapMeta_GetAxisAbilityData, g_origUMapMeta_GetAlliesAbilityData);
}

void* Hook_UMapMeta_GetAlliesAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_UMapMeta_Iface, g_team2Opt.load(std::memory_order_relaxed), false, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction,
        g_origUMapMeta_GetAxisAbilityData, g_origUMapMeta_GetAlliesAbilityData);
}

void* Hook_UMapMeta_GetLoadoutOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_UMapMeta_Iface, teamPtr, true, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction,
        g_origUMapMeta_GetLoadoutOverrideData);
}

void* Hook_UMapMeta_GetCommanderOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_UMapMeta_Iface, teamPtr, false, "UMapMeta",
        g_origUMapMeta_GetAxisFaction, g_origUMapMeta_GetAlliesFaction,
        g_origUMapMeta_GetCommanderOverrideData);
}

// =============================================================================
// VTable 1 hooks — Legacy UHLLMapMetaTemplate::IHLLMapMetaInterface (owner = iface - 0x28)
// =============================================================================

uint8_t Hook_MapMeta_GetAxisFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_MapMeta_Iface, true, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction);
}

uint8_t Hook_MapMeta_GetAlliesFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_MapMeta_Iface, false, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction);
}

void* Hook_MapMeta_GetAxisAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_MapMeta_Iface, g_team1Opt.load(std::memory_order_relaxed), true, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction,
        g_origMapMeta_GetAxisAbilityData, g_origMapMeta_GetAlliesAbilityData);
}

void* Hook_MapMeta_GetAlliesAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_MapMeta_Iface, g_team2Opt.load(std::memory_order_relaxed), false, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction,
        g_origMapMeta_GetAxisAbilityData, g_origMapMeta_GetAlliesAbilityData);
}

void* Hook_MapMeta_GetLoadoutOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_MapMeta_Iface, teamPtr, true, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction,
        g_origMapMeta_GetLoadoutOverrideData);
}

void* Hook_MapMeta_GetCommanderOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_MapMeta_Iface, teamPtr, false, "UHLLMapMetaTemplate",
        g_origMapMeta_GetAxisFaction, g_origMapMeta_GetAlliesFaction,
        g_origMapMeta_GetCommanderOverrideData);
}

// =============================================================================
// VTable 2 hooks — Scenario UMapMetaDataAsset::IHLLMapMetaInterface (owner = iface - 0x30)
// =============================================================================

uint8_t Hook_MapData_GetAxisFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_MapData_Iface, true, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction);
}

uint8_t Hook_MapData_GetAlliesFaction(void* iface) {
    return ResolveFactionHook(
        iface, kOff_MapData_Iface, false, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction);
}

void* Hook_MapData_GetAxisAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_MapData_Iface, g_team1Opt.load(std::memory_order_relaxed), true, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction,
        g_origMapData_GetAxisAbilityData, g_origMapData_GetAlliesAbilityData);
}

void* Hook_MapData_GetAlliesAbilityData(void* iface) {
    return ResolveAbilityHook(
        iface, kOff_MapData_Iface, g_team2Opt.load(std::memory_order_relaxed), false, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction,
        g_origMapData_GetAxisAbilityData, g_origMapData_GetAlliesAbilityData);
}

void* Hook_MapData_GetLoadoutOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_MapData_Iface, teamPtr, true, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction,
        g_origMapData_GetLoadoutOverrideData);
}

void* Hook_MapData_GetCommanderOverrideData(void* iface, const uint8_t* teamPtr) {
    return ResolveOverrideDataHook(
        iface, kOff_MapData_Iface, teamPtr, false, "UMapMetaDataAsset",
        g_origMapData_GetAxisFaction, g_origMapData_GetAlliesFaction,
        g_origMapData_GetCommanderOverrideData);
}

// =============================================================================
// VTable 3 hook — AHLLVehicleSpawner_PrePlaced::BeginPlay (+0x328)
// Remaps SpawnData[team].RowName on the spawner actor instance (NEVER mutating
// shared UDataTable assets!) when the DataTable contains a matching row for the
// overridden custom faction & vehicle archetype.
// =============================================================================

struct RawFName {
    uint32_t cmpIdx = 0;
    uint32_t number = 0;
};

struct RawSparseMapHeader {
    uint8_t*  data;            // +0x00
    int32_t   num;             // +0x08
    int32_t   max;             // +0x0C
    uint32_t  inlineBits[4];   // +0x10
    uint32_t* secondaryBits;   // +0x20
    int32_t   numBits;         // +0x28
    int32_t   maxBits;         // +0x2C
};

bool IsSparseSlotAllocated(const RawSparseMapHeader& hdr, int32_t idx) {
    if (idx < 0 || idx >= hdr.num || idx >= hdr.numBits) return false;
    const uint32_t* bits = (hdr.secondaryBits != nullptr) ? hdr.secondaryBits : hdr.inlineBits;
    if (!bits) return false;
    return (bits[idx >> 5] & (1u << (idx & 31))) != 0u;
}

bool LookupDataTableRowAssetName(const void* dataTable, const RawFName& rowName,
                                 char* outAssetBuf, size_t outAssetCap) {
    if (!dataTable || !outAssetBuf || outAssetCap < 4) return false;
    outAssetBuf[0] = '\0';
    const auto* hdr = reinterpret_cast<const RawSparseMapHeader*>(
        static_cast<const uint8_t*>(dataTable) + kOff_DataTable_RowMap);
    if (!hdr->data || hdr->num <= 0 || hdr->num > 4096) return false;
    for (int32_t i = 0; i < hdr->num; ++i) {
        if (!IsSparseSlotAllocated(*hdr, i)) continue;
        const uint8_t* elem = hdr->data + static_cast<size_t>(i) * 0x18u;
        const auto* key = reinterpret_cast<const RawFName*>(elem);
        if (key->cmpIdx == rowName.cmpIdx && key->number == rowName.number) {
            const uint8_t* rowPtr = *reinterpret_cast<const uint8_t* const*>(elem + 0x08);
            if (!rowPtr) return false;
            const auto* assetFn = reinterpret_cast<const RawFName*>(rowPtr + kOff_VehicleSpawnData_AssetFName);
            return ReadFNameByIdx(assetFn->cmpIdx, outAssetBuf, outAssetCap);
        }
    }
    return false;
}

bool FindReplacementRowInDataTable(const void* dataTable,
                                   int targetFac,
                                   VehicleArchetype wantArch,
                                   int wantClimate,
                                   RawFName& outRowName,
                                   char* outRowText,
                                   size_t outRowTextCap) {
    if (!dataTable || targetFac < 0 || targetFac >= kNumSelectableFactions || wantArch == VehicleArchetype::Unknown) {
        return false;
    }
    const auto* hdr = reinterpret_cast<const RawSparseMapHeader*>(
        static_cast<const uint8_t*>(dataTable) + kOff_DataTable_RowMap);
    if (!hdr->data || hdr->num <= 0 || hdr->num > 4096) return false;

    const int baseFac = BaseFactionFor(targetFac);
    const int prefClim = (targetFac == 4 || targetFac == 5) ? 2 : wantClimate;
    int bestScore = -1;
    RawFName bestKey{};
    char bestName[128] = {};

    for (int32_t i = 0; i < hdr->num; ++i) {
        if (!IsSparseSlotAllocated(*hdr, i)) continue;
        const uint8_t* elem = hdr->data + static_cast<size_t>(i) * 0x18u;
        const auto* key = reinterpret_cast<const RawFName*>(elem);
        const uint8_t* rowPtr = *reinterpret_cast<const uint8_t* const*>(elem + 0x08);
        if (!rowPtr) continue;

        char rowStr[128] = {};
        char assetStr[256] = {};
        ReadFNameByIdx(key->cmpIdx, rowStr, sizeof(rowStr));
        const auto* assetFn = reinterpret_cast<const RawFName*>(rowPtr + kOff_VehicleSpawnData_AssetFName);
        ReadFNameByIdx(assetFn->cmpIdx, assetStr, sizeof(assetStr));

        const char* probe = assetStr[0] ? assetStr : rowStr;
        VehicleArchetype candArch = ClassifyVehicleArchetype(probe);
        if (candArch == VehicleArchetype::Unknown && rowStr[0]) {
            candArch = ClassifyVehicleArchetype(rowStr);
        }
        if (candArch != wantArch) continue;

        int candFac = ClassifyVehicleFactionFromName(probe);
        if (candFac < 0 && rowStr[0]) candFac = ClassifyVehicleFactionFromName(rowStr);
        if (candFac != targetFac && candFac != baseFac) continue;

        const int candClim = ClassifyClimateFromName(probe);
        int score = (candFac == targetFac) ? 100 : 60;
        if (candClim == prefClim) score += 25;
        else if (candClim == 0)   score += 10;

        if (score > bestScore) {
            bestScore = score;
            bestKey   = *key;
            std::snprintf(bestName, sizeof(bestName), "%s", rowStr[0] ? rowStr : probe);
        }
    }

    if (bestScore < 0) return false;
    outRowName = bestKey;
    if (outRowText && outRowTextCap > 0) {
        std::snprintf(outRowText, outRowTextCap, "%s", bestName);
    }
    return true;
}

bool QueryNativeActiveFactions(void* activeMeta, uint8_t& outAxis, uint8_t& outAllies) {
    if (!activeMeta || g_gameBase == 0 || !g_activeProfile) return false;
    const void* vtbl = *reinterpret_cast<const void* const*>(activeMeta);
    const void* vtUMap    = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtUMapMetaPrimary);
    const void* vtMapMeta = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtMapMetaPrimary);
    const void* vtMapData = reinterpret_cast<const void*>(g_gameBase + g_activeProfile->vtMapDataPrimary);
    SelfScanGuard guard;
    if (vtbl == vtUMap && g_origUMapMeta_GetAxisFaction && g_origUMapMeta_GetAlliesFaction) {
        void* iface = static_cast<uint8_t*>(activeMeta) + kOff_UMapMeta_Iface;
        outAxis   = g_origUMapMeta_GetAxisFaction(iface);
        outAllies = g_origUMapMeta_GetAlliesFaction(iface);
        return true;
    }
    if (vtbl == vtMapMeta && g_origMapMeta_GetAxisFaction && g_origMapMeta_GetAlliesFaction) {
        void* iface = static_cast<uint8_t*>(activeMeta) + kOff_MapMeta_Iface;
        outAxis   = g_origMapMeta_GetAxisFaction(iface);
        outAllies = g_origMapMeta_GetAlliesFaction(iface);
        return true;
    }
    if (vtbl == vtMapData && g_origMapData_GetAxisFaction && g_origMapData_GetAlliesFaction) {
        void* iface = static_cast<uint8_t*>(activeMeta) + kOff_MapData_Iface;
        outAxis   = g_origMapData_GetAxisFaction(iface);
        outAllies = g_origMapData_GetAlliesFaction(iface);
        return true;
    }
    return false;
}

void Hook_PrePlacedSpawner_BeginPlay(void* spawner) {
    // Zombie Mod: suppress pre-placed HQ vehicle spawners belonging exclusively to the zombie team!
    const uint8_t zTeam = g_zombieTeam.load(std::memory_order_relaxed);
    if (spawner && (zTeam == 1u || zTeam == 2u) && g_hooksInstalled.load(std::memory_order_acquire)) {
        const auto* mapHdr = reinterpret_cast<const RawSparseMapHeader*>(
            static_cast<const uint8_t*>(spawner) + kOff_PrePlaced_SpawnData);
        if (mapHdr->data && mapHdr->num > 0 && mapHdr->num <= 16) {
            int totalEntries = 0;
            int zombieEntries = 0;
            for (int32_t i = 0; i < mapHdr->num; ++i) {
                if (!IsSparseSlotAllocated(*mapHdr, i)) continue;
                uint8_t* elem = mapHdr->data + static_cast<size_t>(i) * 0x20u;
                const uint8_t team = elem[0];
                if (team == 1u || team == 2u) {
                    totalEntries++;
                    if (team == zTeam) zombieEntries++;
                }
            }
            if (totalEntries > 0 && zombieEntries == totalEntries) {
                FactionLog("[HLLFaction] ZombieMod: suppressed PrePlacedSpawner for zombie team=%u",
                           static_cast<unsigned>(zTeam));
                return;
            }
        }
    }
    if (spawner && HasActiveOverride() && g_hooksInstalled.load(std::memory_order_acquire)) {
        void* activeMeta = ResolveActiveListenServerMapMeta(nullptr);
        uint8_t natAxis = 7, natAllies = 7;
        if (activeMeta && QueryNativeActiveFactions(activeMeta, natAxis, natAllies)) {
            const int t1Opt = g_team1Opt.load(std::memory_order_relaxed);
            const int t2Opt = g_team2Opt.load(std::memory_order_relaxed);
            const int wantClim = g_mapClimate.load(std::memory_order_relaxed);

            const auto* mapHdr = reinterpret_cast<const RawSparseMapHeader*>(
                static_cast<const uint8_t*>(spawner) + kOff_PrePlaced_SpawnData);
            if (mapHdr->data && mapHdr->num > 0 && mapHdr->num <= 16) {
                for (int32_t i = 0; i < mapHdr->num; ++i) {
                    if (!IsSparseSlotAllocated(*mapHdr, i)) continue;
                    uint8_t* elem = mapHdr->data + static_cast<size_t>(i) * 0x20u;
                    const uint8_t team = elem[0];
                    if (team != 1u && team != 2u) continue;

                    const int opt = (team == 1u) ? t1Opt : t2Opt;
                    const uint8_t natFac = (team == 1u) ? natAxis : natAllies;
                    const uint8_t effFac = ResolveTeamFaction(natFac, opt);
                    if (effFac == natFac || effFac >= kNumSelectableFactions) continue;

                    void* dt = *reinterpret_cast<void* const*>(elem + 0x08);
                    auto* rowName = reinterpret_cast<RawFName*>(elem + 0x10);
                    if (!dt || !IsLiveUObject(dt)) continue;

                    char origRowStr[128] = {};
                    char origAssetStr[256] = {};
                    ReadFNameByIdx(rowName->cmpIdx, origRowStr, sizeof(origRowStr));
                    LookupDataTableRowAssetName(dt, *rowName, origAssetStr, sizeof(origAssetStr));

                    VehicleArchetype arch = ClassifyVehicleArchetype(origAssetStr[0] ? origAssetStr : origRowStr);
                    if (arch == VehicleArchetype::Unknown && origRowStr[0]) {
                        arch = ClassifyVehicleArchetype(origRowStr);
                    }
                    if (arch == VehicleArchetype::Unknown) continue;

                    RawFName newRow{};
                    char newRowStr[128] = {};
                    if (FindReplacementRowInDataTable(dt, static_cast<int>(effFac), arch, wantClim,
                                                      newRow, newRowStr, sizeof(newRowStr))) {
                        *rowName = newRow;
                        FactionLog("[HLLFaction] PrePlacedSpawner remapped team=%u orig=%s -> new=%s (arch=%u targetFac=%u)",
                                   static_cast<unsigned>(team),
                                   origRowStr[0] ? origRowStr : origAssetStr,
                                   newRowStr,
                                   static_cast<unsigned>(arch),
                                   static_cast<unsigned>(effFac));
                    } else {
                        FactionLog("[HLLFaction] PrePlacedSpawner table-miss team=%u orig=%s (arch=%u targetFac=%u) -> Lua HQ sync will replace",
                                   static_cast<unsigned>(team),
                                   origRowStr[0] ? origRowStr : origAssetStr,
                                   static_cast<unsigned>(arch),
                                   static_cast<unsigned>(effFac));
                    }
                }
            }
        }
    }
    if (g_origPrePlaced_BeginPlay) {
        g_origPrePlaced_BeginPlay(spawner);
    }
}

void RestoreAllPatchedSlots() {
    for (size_t i = g_patchedCount; i > 0; --i) {
        const PatchedSlot& ps = g_patchedSlots[i - 1];
        if (ps.slotAddr && ps.origFn) {
            WriteVTableSlot(ps.slotAddr, ps.origFn);
        }
    }
    g_patchedCount = 0;
}

} // namespace

// =============================================================================
// Public dual-build query, logging & lifecycle API
// =============================================================================

bool SupportsTarget(HLLBuild::Target target) {
    return SelectProfile(target) != nullptr;
}

HLLBuild::Target GetActiveTarget() {
    return (g_initialized.load(std::memory_order_acquire) && g_activeProfile)
        ? g_activeProfile->target
        : HLLBuild::Target::Unknown;
}

void SetLogCallback(LogCallbackFn cb) {
    g_logCallback.store(cb, std::memory_order_release);
}

void SetModDir(const wchar_t* modDir) {
    if (!modDir || modDir[0] == L'\0') return;
    std::wcsncpy(g_modDirPath, modDir, MAX_PATH - 1);
    g_modDirPath[MAX_PATH - 1] = L'\0';
    ScopedSpinLock guard(g_abilityIndexLock);
    g_abilityIndexMtime = 0;
}

void SetMapContext(const char* mapName) {
    const int clim = ClassifyClimateFromName(mapName);
    const std::string low = ToLowerCopy(mapName);
    const bool skm = ContainsToken(low, "skirmish") || ContainsToken(low, "_skm");
    g_mapClimate.store(clim, std::memory_order_relaxed);
    g_mapIsSkirmish.store(skm, std::memory_order_relaxed);
}

bool HasAbilityPreloadSupport() {
    return g_initialized.load(std::memory_order_acquire) &&
           g_fnStaticLoadObject != nullptr &&
           g_fnAbilityDataClass != nullptr;
}

void Init(uintptr_t gameBase) {
    if (gameBase == 0 || g_initialized.load(std::memory_order_acquire)) {
        return;
    }

    const HLLBuild::Target target = HLLBuild::DetectModuleTarget(gameBase);
    const FactionRvaProfile* prof = SelectProfile(target);
    if (!prof) {
        FactionLog("[HLLFaction] Init ABORT: unsupported binary target=%s", HLLBuild::TargetName(target));
        return; // Unsupported binary — never patch blindly
    }

    // Verify all 8 auxiliary binary anchors before patching anything
    static constexpr uint8_t kSig_GetCurrentMapMeta[16] = {
        0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
        0xF9, 0x48, 0x85, 0xC9, 0x0F, 0x84, 0x94, 0x01
    };
    static constexpr uint8_t kSig_UNetDriver_GetNetMode[16] = {
        0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x01, 0xFF,
        0x90, 0x68, 0x03, 0x00, 0x00, 0x84, 0xC0, 0x74
    };
    static constexpr uint8_t kSig_StaticLoadObject[20] = {
        0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
        0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC,
        0x24, 0x28, 0xFA, 0xFF
    };

    const char* failedAnchor = nullptr;
    if (!CheckSig(gameBase + prof->getCurrentMapMeta, kSig_GetCurrentMapMeta, sizeof(kSig_GetCurrentMapMeta))) {
        failedAnchor = "FMapMetaRetriever::Get";
    } else if (!CheckSig(gameBase + prof->netDriverGetNetMode, kSig_UNetDriver_GetNetMode, sizeof(kSig_UNetDriver_GetNetMode))) {
        failedAnchor = "UNetDriver::GetNetMode";
    } else if (!CheckSig(gameBase + prof->staticLoadObject, kSig_StaticLoadObject, sizeof(kSig_StaticLoadObject))) {
        failedAnchor = "StaticLoadObject";
    } else if (!CheckSig(gameBase + prof->mapAbilityDataStaticClass, prof->sigMapAbilityDataStaticClass, sizeof(prof->sigMapAbilityDataStaticClass))) {
        failedAnchor = "UHLLMapAbilityData::StaticClass";
    } else if (!CheckSig(gameBase + prof->anchorGWorldLoad, prof->sigGWorldLoad, sizeof(prof->sigGWorldLoad))) {
        failedAnchor = "Anchor_GWorldLoad";
    } else if (!CheckSig(gameBase + prof->anchorUMapMetaCtor, prof->sigUMapMetaCtor, sizeof(prof->sigUMapMetaCtor))) {
        failedAnchor = "Anchor_UMapMetaCtor";
    } else if (!CheckSig(gameBase + prof->anchorMapMetaCtorLea, prof->sigMapMetaCtorLea, sizeof(prof->sigMapMetaCtorLea))) {
        failedAnchor = "Anchor_MapMetaCtorLea";
    } else if (!CheckSig(gameBase + prof->anchorMapDataCtorLea, prof->sigMapDataCtorLea, sizeof(prof->sigMapDataCtorLea))) {
        failedAnchor = "Anchor_MapDataCtorLea";
    }
    if (failedAnchor != nullptr) {
        FactionLog("[HLLFaction] Init ABORT target=%s reason=anchor_mismatch(%s)",
                   HLLBuild::TargetName(target), failedAnchor);
        return;
    }

    // All 18 target function signatures are byte-identical across Steam & Epic:
    //   - VTable 0 (UMapMeta): full 31-byte thunk signatures (16B entry + exact jmp [rax+voff] tail)
    //   - VTable 1 (UHLLMapMetaTemplate): verified 16-byte entry signatures
    //   - VTable 2 (UMapMetaDataAsset):   verified 16-byte entry signatures
    const VSlotSpec specs[kNumPatchedSlots] = {
        // VTable 0: UMapMeta::IHLLMapMetaInterface
        {
            "UMapMeta::GetAxisFaction",
            prof->vtUMapMetaIface + kVOff_GetAxisFaction,
            prof->uMapMetaGetAxisFaction,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0xE8, 0x00, 0x00, 0x00, 0xB0, 0x07, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetAxisFaction),
            reinterpret_cast<void**>(&g_origUMapMeta_GetAxisFaction)
        },
        {
            "UMapMeta::GetAlliesFaction",
            prof->vtUMapMetaIface + kVOff_GetAlliesFaction,
            prof->uMapMetaGetAlliesFaction,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0xF0, 0x00, 0x00, 0x00, 0xB0, 0x07, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetAlliesFaction),
            reinterpret_cast<void**>(&g_origUMapMeta_GetAlliesFaction)
        },
        {
            "UMapMeta::GetAxisAbilityData",
            prof->vtUMapMetaIface + kVOff_GetAxisAbilityData,
            prof->uMapMetaGetAxisAbilityData,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0x00, 0x01, 0x00, 0x00, 0x33, 0xC0, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetAxisAbilityData),
            reinterpret_cast<void**>(&g_origUMapMeta_GetAxisAbilityData)
        },
        {
            "UMapMeta::GetAlliesAbilityData",
            prof->vtUMapMetaIface + kVOff_GetAlliesAbilityData,
            prof->uMapMetaGetAlliesAbilityData,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0x08, 0x01, 0x00, 0x00, 0x33, 0xC0, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetAlliesAbilityData),
            reinterpret_cast<void**>(&g_origUMapMeta_GetAlliesAbilityData)
        },
        {
            "UMapMeta::GetLoadoutOverrideData",
            prof->vtUMapMetaIface + kVOff_GetLoadoutOverrideData,
            prof->uMapMetaGetLoadoutOverrideData,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0x28, 0x01, 0x00, 0x00, 0x33, 0xC0, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetLoadoutOverrideData),
            reinterpret_cast<void**>(&g_origUMapMeta_GetLoadoutOverrideData)
        },
        {
            "UMapMeta::GetCommanderOverrideData",
            prof->vtUMapMetaIface + kVOff_GetCommanderOverrideData,
            prof->uMapMetaGetCommanderOverrideData,
            31,
            {
                0x48, 0x83, 0x79, 0x08, 0x00, 0x74, 0x15, 0x48,
                0x83, 0x79, 0x10, 0x00, 0x74, 0x0E, 0x48, 0x8B,
                0x49, 0x10, 0x48, 0x8B, 0x01, 0x48, 0xFF, 0xA0,
                0x30, 0x01, 0x00, 0x00, 0x33, 0xC0, 0xC3
            },
            reinterpret_cast<void*>(&Hook_UMapMeta_GetCommanderOverrideData),
            reinterpret_cast<void**>(&g_origUMapMeta_GetCommanderOverrideData)
        },
        // VTable 1: UHLLMapMetaTemplate::IHLLMapMetaInterface
        {
            "UHLLMapMetaTemplate::GetAxisFaction",
            prof->vtMapMetaIface + kVOff_GetAxisFaction,
            prof->mapMetaGetAxisFaction,
            16,
            { 0x0F, 0xB6, 0x81, 0xFC, 0x00, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapMeta_GetAxisFaction),
            reinterpret_cast<void**>(&g_origMapMeta_GetAxisFaction)
        },
        {
            "UHLLMapMetaTemplate::GetAlliesFaction",
            prof->vtMapMetaIface + kVOff_GetAlliesFaction,
            prof->mapMetaGetAlliesFaction,
            16,
            { 0x0F, 0xB6, 0x81, 0xFD, 0x00, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapMeta_GetAlliesFaction),
            reinterpret_cast<void**>(&g_origMapMeta_GetAlliesFaction)
        },
        {
            "UHLLMapMetaTemplate::GetAxisAbilityData",
            prof->vtMapMetaIface + kVOff_GetAxisAbilityData,
            prof->mapMetaGetAxisAbilityData,
            16,
            { 0x48, 0x8B, 0x81, 0x00, 0x01, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapMeta_GetAxisAbilityData),
            reinterpret_cast<void**>(&g_origMapMeta_GetAxisAbilityData)
        },
        {
            "UHLLMapMetaTemplate::GetAlliesAbilityData",
            prof->vtMapMetaIface + kVOff_GetAlliesAbilityData,
            prof->mapMetaGetAlliesAbilityData,
            16,
            { 0x48, 0x8B, 0x81, 0x08, 0x01, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapMeta_GetAlliesAbilityData),
            reinterpret_cast<void**>(&g_origMapMeta_GetAlliesAbilityData)
        },
        {
            "UHLLMapMetaTemplate::GetLoadoutOverrideData",
            prof->vtMapMetaIface + kVOff_GetLoadoutOverrideData,
            prof->mapMetaGetLoadoutOverrideData,
            16,
            { 0x0F, 0xB6, 0x02, 0x3C, 0x02, 0x75, 0x08, 0x48, 0x8B, 0x81, 0x20, 0x01, 0x00, 0x00, 0xC3, 0x3C },
            reinterpret_cast<void*>(&Hook_MapMeta_GetLoadoutOverrideData),
            reinterpret_cast<void**>(&g_origMapMeta_GetLoadoutOverrideData)
        },
        {
            "UHLLMapMetaTemplate::GetCommanderOverrideData",
            prof->vtMapMetaIface + kVOff_GetCommanderOverrideData,
            prof->mapMetaGetCommanderOverrideData,
            16,
            { 0x0F, 0xB6, 0x02, 0x3C, 0x02, 0x75, 0x08, 0x48, 0x8B, 0x81, 0x30, 0x01, 0x00, 0x00, 0xC3, 0x3C },
            reinterpret_cast<void*>(&Hook_MapMeta_GetCommanderOverrideData),
            reinterpret_cast<void**>(&g_origMapMeta_GetCommanderOverrideData)
        },
        // VTable 2: UMapMetaDataAsset::IHLLMapMetaInterface
        {
            "UMapMetaDataAsset::GetAxisFaction",
            prof->vtMapDataIface + kVOff_GetAxisFaction,
            prof->mapDataGetAxisFaction,
            16,
            { 0x0F, 0xB6, 0x41, 0x30, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapData_GetAxisFaction),
            reinterpret_cast<void**>(&g_origMapData_GetAxisFaction)
        },
        {
            "UMapMetaDataAsset::GetAlliesFaction",
            prof->vtMapDataIface + kVOff_GetAlliesFaction,
            prof->mapDataGetAlliesFaction,
            16,
            { 0x0F, 0xB6, 0x41, 0x31, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC },
            reinterpret_cast<void*>(&Hook_MapData_GetAlliesFaction),
            reinterpret_cast<void**>(&g_origMapData_GetAlliesFaction)
        },
        {
            "UMapMetaDataAsset::GetAxisAbilityData",
            prof->vtMapDataIface + kVOff_GetAxisAbilityData,
            prof->mapDataGetAxisAbilityData,
            16,
            { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x83, 0xC1, 0xD0, 0xE8, 0x13, 0x02, 0x00, 0x00, 0x4C, 0x8B, 0xC0 },
            reinterpret_cast<void*>(&Hook_MapData_GetAxisAbilityData),
            reinterpret_cast<void**>(&g_origMapData_GetAxisAbilityData)
        },
        {
            "UMapMetaDataAsset::GetAlliesAbilityData",
            prof->vtMapDataIface + kVOff_GetAlliesAbilityData,
            prof->mapDataGetAlliesAbilityData,
            16,
            { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x83, 0xC1, 0xD0, 0xE8, 0xA3, 0x02, 0x00, 0x00, 0x4C, 0x8B, 0xC0 },
            reinterpret_cast<void*>(&Hook_MapData_GetAlliesAbilityData),
            reinterpret_cast<void**>(&g_origMapData_GetAlliesAbilityData)
        },
        {
            "UMapMetaDataAsset::GetLoadoutOverrideData",
            prof->vtMapDataIface + kVOff_GetLoadoutOverrideData,
            prof->mapDataGetLoadoutOverrideData,
            16,
            { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xC1, 0xD0, 0x48, 0x8B, 0xDA, 0xE8, 0xFE, 0xFB },
            reinterpret_cast<void*>(&Hook_MapData_GetLoadoutOverrideData),
            reinterpret_cast<void**>(&g_origMapData_GetLoadoutOverrideData)
        },
        {
            "UMapMetaDataAsset::GetCommanderOverrideData",
            prof->vtMapDataIface + kVOff_GetCommanderOverrideData,
            prof->mapDataGetCommanderOverrideData,
            16,
            { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xC1, 0xD0, 0x48, 0x8B, 0xDA, 0xE8, 0x8E, 0x01 },
            reinterpret_cast<void*>(&Hook_MapData_GetCommanderOverrideData),
            reinterpret_cast<void**>(&g_origMapData_GetCommanderOverrideData)
        },
        // VTable 3: AHLLVehicleSpawner_PrePlaced::BeginPlay (+0x328)
        {
            "AHLLVehicleSpawner_PrePlaced::BeginPlay",
            prof->vtPrePlacedSpawnerPrimary + kVOff_Actor_BeginPlay,
            prof->prePlacedBeginPlay,
            16,
            {
                prof->sigPrePlacedBeginPlay[0],  prof->sigPrePlacedBeginPlay[1],
                prof->sigPrePlacedBeginPlay[2],  prof->sigPrePlacedBeginPlay[3],
                prof->sigPrePlacedBeginPlay[4],  prof->sigPrePlacedBeginPlay[5],
                prof->sigPrePlacedBeginPlay[6],  prof->sigPrePlacedBeginPlay[7],
                prof->sigPrePlacedBeginPlay[8],  prof->sigPrePlacedBeginPlay[9],
                prof->sigPrePlacedBeginPlay[10], prof->sigPrePlacedBeginPlay[11],
                prof->sigPrePlacedBeginPlay[12], prof->sigPrePlacedBeginPlay[13],
                prof->sigPrePlacedBeginPlay[14], prof->sigPrePlacedBeginPlay[15]
            },
            reinterpret_cast<void*>(&Hook_PrePlacedSpawner_BeginPlay),
            reinterpret_cast<void**>(&g_origPrePlaced_BeginPlay)
        }
    };

    // Pre-verify ALL 19 VTable slots and function signatures atomically before patching any slot
    for (size_t i = 0; i < kNumPatchedSlots; ++i) {
        const VSlotSpec& sp = specs[i];
        void* const* slotPtr   = reinterpret_cast<void* const*>(gameBase + sp.slotRva);
        void* const expectedFn = reinterpret_cast<void*>(gameBase + sp.expectedFnRva);
        if (*slotPtr != expectedFn) {
            FactionLog("[HLLFaction] Init ABORT target=%s reason=vslot_mismatch(%s)",
                       HLLBuild::TargetName(target), sp.name);
            return;
        }
        if (!CheckSig(gameBase + sp.expectedFnRva, sp.sig, sp.sigLen)) {
            FactionLog("[HLLFaction] Init ABORT target=%s reason=sig_mismatch(%s)",
                       HLLBuild::TargetName(target), sp.name);
            return;
        }
    }

    g_gameBase            = gameBase;
    g_activeProfile       = prof;
    g_fnGetCurrentMapMeta = reinterpret_cast<FnGetCurrentMapMeta>(gameBase + prof->getCurrentMapMeta);
    g_fnNetDriverNetMode  = reinterpret_cast<FnNetDriverNetMode>(gameBase + prof->netDriverGetNetMode);
    g_fnStaticLoadObject  = reinterpret_cast<FnStaticLoadObject>(gameBase + prof->staticLoadObject);
    g_fnAbilityDataClass  = reinterpret_cast<FnStaticClass>(gameBase + prof->mapAbilityDataStaticClass);
    g_patchedCount        = 0;
    ResetLogDedupeState();

    // Save all original function pointers first so hooks can safely call originals immediately
    for (size_t i = 0; i < kNumPatchedSlots; ++i) {
        *specs[i].origOut = reinterpret_cast<void*>(gameBase + specs[i].expectedFnRva);
    }

    // Install VTable hooks (roll back all patched slots if any VirtualProtect fails)
    for (size_t i = 0; i < kNumPatchedSlots; ++i) {
        void** slotAddr = reinterpret_cast<void**>(gameBase + specs[i].slotRva);
        void*  origFn   = reinterpret_cast<void*>(gameBase + specs[i].expectedFnRva);
        if (!WriteVTableSlot(slotAddr, specs[i].hookFn)) {
            RestoreAllPatchedSlots();
            g_gameBase            = 0;
            g_activeProfile       = nullptr;
            g_fnGetCurrentMapMeta = nullptr;
            g_fnNetDriverNetMode  = nullptr;
            g_fnStaticLoadObject  = nullptr;
            g_fnAbilityDataClass  = nullptr;
            FactionLog("[HLLFaction] Init ABORT target=%s reason=vprotect_failed(%s)",
                       HLLBuild::TargetName(target), specs[i].name);
            return;
        }
        g_patchedSlots[g_patchedCount++] = PatchedSlot{ slotAddr, origFn };
    }

    g_hooksInstalled.store(true, std::memory_order_release);
    g_initialized.store(true, std::memory_order_release);
    FactionLog(
        "[HLLFaction] Init OK target=%s (19 VTable slots hooked: UMapMeta=0x%llX Template=0x%llX DataAsset=0x%llX PrePlaced=0x%llX + StaticLoadObject)",
        HLLBuild::TargetName(target),
        static_cast<unsigned long long>(prof->vtUMapMetaIface),
        static_cast<unsigned long long>(prof->vtMapMetaIface),
        static_cast<unsigned long long>(prof->vtMapDataIface),
        static_cast<unsigned long long>(prof->vtPrePlacedSpawnerPrimary));
}

void SetOverrides(int team1Option, int team2Option) {
    const int t1 = (team1Option >= kOptDefault && team1Option <= kOptMax) ? team1Option : kOptDefault;
    const int t2 = (team2Option >= kOptDefault && team2Option <= kOptMax) ? team2Option : kOptDefault;
    g_team1Opt.store(t1, std::memory_order_relaxed);
    g_team2Opt.store(t2, std::memory_order_relaxed);
}

void SetClientSyncedOverrides(int team1Option, int team2Option, bool active) {
    if (!active) {
        const bool wasActive = g_clientSyncActive.exchange(false, std::memory_order_acq_rel);
        g_clientTeam1Opt.store(kOptDefault, std::memory_order_relaxed);
        g_clientTeam2Opt.store(kOptDefault, std::memory_order_relaxed);
        g_tickIsClientSynced.store(false, std::memory_order_release);
        if (wasActive) ResetLogDedupeState();
        return;
    }
    const int t1 = (team1Option >= kOptDefault && team1Option <= kOptMax) ? team1Option : kOptDefault;
    const int t2 = (team2Option >= kOptDefault && team2Option <= kOptMax) ? team2Option : kOptDefault;
    const bool changed = !g_clientSyncActive.load(std::memory_order_acquire) ||
                         g_clientTeam1Opt.load(std::memory_order_relaxed) != t1 ||
                         g_clientTeam2Opt.load(std::memory_order_relaxed) != t2;
    g_clientTeam1Opt.store(t1, std::memory_order_relaxed);
    g_clientTeam2Opt.store(t2, std::memory_order_relaxed);
    g_clientSyncActive.store(true, std::memory_order_release);
    if (changed) ResetLogDedupeState();
}

bool HasActiveOverride() {
    return g_team1Opt.load(std::memory_order_relaxed) != kOptDefault ||
           g_team2Opt.load(std::memory_order_relaxed) != kOptDefault;
}

void OnListenServerTick(void* world, void* gameState, bool isListenServer) {
    if (!g_initialized.load(std::memory_order_acquire)) {
        return;
    }

    if (!isListenServer) {
        g_tickIsListenServer.store(false, std::memory_order_release);
        g_tickIsClientSynced.store(false, std::memory_order_release);
        g_clientSyncActive.store(false, std::memory_order_release);
        g_clientTeam1Opt.store(kOptDefault, std::memory_order_relaxed);
        g_clientTeam2Opt.store(kOptDefault, std::memory_order_relaxed);
        g_tickActiveMapMeta.store(nullptr, std::memory_order_release);
        g_tickWorld.store(nullptr, std::memory_order_release);
        g_tickWorldIdx.store(-1, std::memory_order_release);
        g_tickWorldSerial.store(0, std::memory_order_release);
        g_earlyWorld   = WeakObjRef{};
        g_earlyMapMeta = WeakObjRef{};
        ResetLogDedupeState();
        return;
    }
    g_tickIsClientSynced.store(false, std::memory_order_release);
    g_clientSyncActive.store(false, std::memory_order_release);

    if (!world) {
        world = GetCurrentGWorld();
    }
    int32_t wIdx = -1;
    int32_t wSerial = 0;
    if (!world || !IsLiveUObject(world, &wIdx, &wSerial)) {
        g_tickIsListenServer.store(false, std::memory_order_release);
        g_tickActiveMapMeta.store(nullptr, std::memory_order_release);
        return;
    }

    if (!g_abilityCacheWorld.Matches(world, wIdx, wSerial)) {
        g_abilityCacheWorld = WeakObjRef{ world, wIdx, wSerial };
        ClearAbilityCache();
        g_earlyWorld   = WeakObjRef{};
        g_earlyMapMeta = WeakObjRef{};
        ResetLogDedupeState();
    }

    void* activeMeta = nullptr;
    int32_t mIdx = -1;
    int32_t mSerial = 0;
    if (gameState) {
        void* gsMeta = *reinterpret_cast<void* const*>(
            static_cast<const uint8_t*>(gameState) + kOff_GameState_CachedMapMeta);
        if (gsMeta && IsLiveUObject(gsMeta, &mIdx, &mSerial)) {
            activeMeta = gsMeta;
        }
    }
    if (!activeMeta && g_fnGetCurrentMapMeta) {
        SelfScanGuard guard;
        void* cur = g_fnGetCurrentMapMeta(world);
        if (cur && IsLiveUObject(cur, &mIdx, &mSerial)) {
            activeMeta = cur;
        }
    }

    g_tickWorldIdx.store(wIdx, std::memory_order_release);
    g_tickWorldSerial.store(wSerial, std::memory_order_release);
    g_tickWorld.store(world, std::memory_order_release);
    g_tickActiveMapMeta.store(activeMeta, std::memory_order_release);
    g_tickIsListenServer.store(true, std::memory_order_release);
    if (activeMeta) {
        g_earlyWorld   = WeakObjRef{ world, wIdx, wSerial };
        g_earlyMapMeta = WeakObjRef{ activeMeta, mIdx, mSerial };
    }
}

void OnClientTick(void* world, void* gameState, bool hasHostSync, int hostTeam1Opt, int hostTeam2Opt) {
    if (!g_initialized.load(std::memory_order_acquire)) {
        return;
    }
    g_tickIsListenServer.store(false, std::memory_order_release);
    if (!hasHostSync) {
        SetClientSyncedOverrides(kOptDefault, kOptDefault, false);
        return;
    }
    if (!world) {
        world = GetCurrentGWorld();
    }
    int32_t wIdx = -1;
    int32_t wSerial = 0;
    if (!world || !IsLiveUObject(world, &wIdx, &wSerial)) {
        g_tickIsClientSynced.store(false, std::memory_order_release);
        return;
    }

    SetClientSyncedOverrides(hostTeam1Opt, hostTeam2Opt, true);

    if (!g_abilityCacheWorld.Matches(world, wIdx, wSerial)) {
        g_abilityCacheWorld = WeakObjRef{ world, wIdx, wSerial };
        ClearAbilityCache();
        g_earlyWorld   = WeakObjRef{};
        g_earlyMapMeta = WeakObjRef{};
        ResetLogDedupeState();
        char wNm[128] = {};
        if (ReadUObjectName(world, wNm, sizeof(wNm)) && wNm[0] != '\0') {
            SetMapContext(wNm);
        }
    }

    void* activeMeta = nullptr;
    int32_t mIdx = -1;
    int32_t mSerial = 0;
    if (gameState) {
        void* gsMeta = *reinterpret_cast<void* const*>(
            static_cast<const uint8_t*>(gameState) + kOff_GameState_CachedMapMeta);
        if (gsMeta && IsLiveUObject(gsMeta, &mIdx, &mSerial)) {
            activeMeta = gsMeta;
        }
    }
    if (!activeMeta && g_fnGetCurrentMapMeta) {
        SelfScanGuard guard;
        void* cur = g_fnGetCurrentMapMeta(world);
        if (cur && IsLiveUObject(cur, &mIdx, &mSerial)) {
            activeMeta = cur;
        }
    }

    g_tickWorldIdx.store(wIdx, std::memory_order_release);
    g_tickWorldSerial.store(wSerial, std::memory_order_release);
    g_tickWorld.store(world, std::memory_order_release);
    g_tickActiveMapMeta.store(activeMeta, std::memory_order_release);
    g_tickIsClientSynced.store(true, std::memory_order_release);
    if (activeMeta) {
        g_earlyWorld   = WeakObjRef{ world, wIdx, wSerial };
        g_earlyMapMeta = WeakObjRef{ activeMeta, mIdx, mSerial };
    }
}

void SetZombieTeam(uint8_t zombieTeam) {
    g_zombieTeam.store((zombieTeam == 1u || zombieTeam == 2u) ? zombieTeam : 0u, std::memory_order_relaxed);
}

void Shutdown() {
    g_hooksInstalled.store(false, std::memory_order_release);
    g_tickIsListenServer.store(false, std::memory_order_release);
    g_tickIsClientSynced.store(false, std::memory_order_release);
    g_clientSyncActive.store(false, std::memory_order_release);
    g_clientTeam1Opt.store(kOptDefault, std::memory_order_relaxed);
    g_clientTeam2Opt.store(kOptDefault, std::memory_order_relaxed);
    g_tickActiveMapMeta.store(nullptr, std::memory_order_release);
    g_tickWorld.store(nullptr, std::memory_order_release);
    g_tickWorldIdx.store(-1, std::memory_order_release);
    g_tickWorldSerial.store(0, std::memory_order_release);
    g_earlyWorld        = WeakObjRef{};
    g_earlyMapMeta      = WeakObjRef{};
    g_abilityCacheWorld = WeakObjRef{};
    ClearAbilityCache();
    UnpinAllRootSetObjects();
    ResetLogDedupeState();

    RestoreAllPatchedSlots();

    g_team1Opt.store(kOptDefault, std::memory_order_relaxed);
    g_team2Opt.store(kOptDefault, std::memory_order_relaxed);
    g_zombieTeam.store(0u, std::memory_order_relaxed);
    g_fnGetCurrentMapMeta = nullptr;
    g_fnNetDriverNetMode  = nullptr;
    g_fnStaticLoadObject  = nullptr;
    g_fnAbilityDataClass  = nullptr;
    g_origPrePlaced_BeginPlay = nullptr;
    g_activeProfile       = nullptr;
    g_gameBase            = 0;
    g_initialized.store(false, std::memory_order_release);
}

} // namespace HLLFaction
