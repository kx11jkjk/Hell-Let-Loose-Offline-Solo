#pragma once

#include "binary_profile.h"
#include <cstdint>

// =============================================================================
// HLLFaction — Zero-Mutation Custom Faction vs Faction Override (Req 4c)
//
// Hooks all three live IHLLMapMetaInterface vtables in both Steam
// (HLL-Win64-Shipping.exe) and Epic Games Store
// (HLLEpicGamesStore-Win64-Shipping.exe):
//   0. Wrapper  UMapMeta::IHLLMapMetaInterface            (owner = iface - 0x28; inner UObject* at +0x30)
//   1. Legacy   UHLLMapMetaTemplate::IHLLMapMetaInterface (owner = iface - 0x28)
//   2. Scenario UMapMetaDataAsset::IHLLMapMetaInterface   (owner = iface - 0x30)
//
// Strictly scopes all overrides to the active ListenServer match's CurrentMapMeta
// (matching BOTH outer UMapMeta* AND its unwrapped inner object at [UMapMeta+0x30]),
// leaving MainMenu/Enlist map browser rows, online multiplayer sessions, and
// shared UDataAssets completely untouched.
// Supports arbitrary cross-theater matchups AND Civil War
// (FactionTeam1 == FactionTeam2) cleanly.
//
// solo.ini option mapping (0..6):
//   0 = Map Default (no override)
//   1 = Germany         (EFaction::Germany         = 0)
//   2 = United States   (EFaction::UnitedStates    = 1)
//   3 = Soviet Union    (EFaction::Russia          = 2)
//   4 = Great Britain   (EFaction::Commonwealth    = 3)
//   5 = German DAK      (EFaction::Ger_DAK         = 4)
//   6 = British 8thArmy (EFaction::Brit_EighthArmy = 5)
// =============================================================================

namespace HLLFaction {

constexpr int kOptDefault = 0;
constexpr int kOptMax     = 6;

enum class VehicleArchetype : uint8_t {
    Unknown        = 0,
    TransportTruck = 1,
    SupplyTruck    = 2,
    Jeep           = 3,
    SupplyJeep     = 4,
    Halftrack      = 5,
    ReconTank      = 6,
    LightTank      = 7,
    MediumTank     = 8,
    HeavyTank      = 9,
    Spg            = 10,
};

using LogCallbackFn = void (*)(const char* msg);

// Pure offline-testable mapping, policy, classification, UMapMeta unwrap & dual-build profile helpers
int              MapOptionToEFaction(int option);                     // -1 for default/invalid, else 0..5
uint8_t          ResolveTeamFaction(uint8_t nativeFaction, int option);
bool             ShouldSuppressOverrideData(int option);
bool             ShouldSuppressTeamOverrideData(uint8_t team,
                                                uint8_t nativeAxisFaction,
                                                uint8_t nativeAlliesFaction,
                                                int team1Option,
                                                int team2Option);
VehicleArchetype ClassifyVehicleArchetype(const char* nameOrPath);
int              ClassifyVehicleFactionFromName(const char* nameOrPath); // -1 unknown, else EFaction 0..5
int              ClassifyClimateFromName(const char* nameOrPath);        // 0=std, 1=winter, 2=desert
int              ClassifyAbilityAssetPath(const char* path,
                                          int* outClimate = nullptr,
                                          bool* outIsSkirmish = nullptr); // -1 unknown, else EFaction 0..5
void*            ExtractUMapMetaInnerObject(const void* candidateMeta,
                                            const void* expectedUMapMetaPrimaryVtbl);
bool             MatchesActiveMapMeta(const void* ownerObj,
                                      const void* activeMeta,
                                      const void* activeInnerObj);
bool             SupportsTarget(HLLBuild::Target target);
HLLBuild::Target GetActiveTarget();
bool             HasAbilityPreloadSupport();

// Optional diagnostic log callback (defaults to appending to HLLBotFix.log inside main.dll)
void             SetLogCallback(LogCallbackFn cb);

// Mod directory & map context (used for ability_assets.tsv + climate matching)
void             SetModDir(const wchar_t* modDir);
void             SetMapContext(const char* mapName);

// Runtime VTable hook lifecycle (called from dllmain.cpp)
void Init(uintptr_t gameBase);
void SetOverrides(int team1Option, int team2Option);         // Team 1=Axis slot, Team 2=Allies slot (ListenServer)
void SetZombieTeam(uint8_t zombieTeam);                      // 0=Off, 1=Team1(Axis), 2=Team2(Allies)
void SetClientSyncedOverrides(int team1Option, int team2Option, bool active); // Host-synced NM_Client overrides
bool HasActiveOverride();
void OnListenServerTick(void* world, void* gameState, bool isListenServer);
void OnClientTick(void* world, void* gameState, bool hasHostSync, int hostTeam1Opt, int hostTeam2Opt);
void Shutdown();

} // namespace HLLFaction
