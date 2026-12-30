// HLLBotFix - Minimal UE4SS v4 C++ VTable Fix & Offline Sandbox Mod for Hell Let Loose ListenServer
//
// Pure runtime .rdata VTable patching on offline ListenServer matches (NM_ListenServer == 2):
//
//   1. AShooterCharacter::Destroyed() (RVA 0x00BC96C0, VTable +0x530):
//      Prevents bot destruction from detaching the local human player controller.
//   2. AShooterAIController::BeginInactiveState() (RVA 0x009ED820, VTable +0x750):
//      Suppresses native unconfigured bot auto-respawn timer.
//   3. AShooterGameMode::FinishRestartPlayer() (RVA 0x00B346C0, VTable +0x7E0 across 10 GameMode classes):
//      Calls OnRep_Pawn() ONLY on NewPlayer instead of iterating all PlayerControllers.
//   4. AShooterPlayerController::Tick (slot 0x033B5EC8) + AShooterGameState::Tick (4 GameState slots):
//      - Spawns complete vanilla 5-strongpoint map icons & 3D HUD 'T' indicators on ListenServer
//        (even on Warfare/Offensive where AShooterGameState::PrimaryActorTick.bCanEverTick == false).
//      - Applies offline sandbox rules (all players Level 50 for Commander unlock, endless team resources
//        30000, 5s universal respawn & 0s TK punish, unlimited vehicles/heavy tanks, 1s vehicle/instant
//        commander cooldowns, full vanilla plane/bombing/airhead animations with fast ~15-35s cooldown,
//        <=10 resource costs, zero placement spacing, infinite reserve ammo with normal magazine reload,
//        zero ADS breathing sway).
//      - Runs a 5.8s human deploy watchdog paired with ServerDeployAtSpawn/ServerDeploy hooks so the
//        local player never hangs on the deployment countdown after death.
//   5. UHLLMapComponent::BeginPlay() (RVA 0x00A97E50, VTable +0x320 at RVA 0x03381AA0):
//      Ensures every human & bot AShooterCharacter spawns native BP_MapData_Player_C map icons.
//   6. UHLLMapIcon_Player::Update() (RVA 0x00CC3630, VTable +0x4A8 at RVA 0x033E74A0):
//      Temporarily enables admin-map visibility during icon update on ListenServer so native
//      UHLLMapIcon_Player renders enemy units as RED icons on Tactical & Deployment maps.
//   7. AHLLCommanderAbility_PlaneDrop / Artillery / DiveBomber / StrafingRun BeginPlay +
//      OnDrop / DiveBomber::Tick / StrafingRun::Tick:
//      Pre-allocates kMaxCmdStrikesAlloc (50) slots before BeginPlay allocates PlacementData/MapComponents,
//      clamps live to CmdMaxStrikes (1..50, default 5), zeroes MinimumDistanceBetweenPlacements,
//      and executes ALL marked target locations simultaneously across all 4 offensive strike classes.
//   8. AHLLDispenserItem_StructureBase::BeginPlay (10 StructureBase/Garrison VTable +0x328 slots):
//      Zeroes SuppliesCost (+0x518), bDifferentCostInNonFriendlySector (+0x51C), and
//      NonFriendlySectorSuppliesCost (+0x520) on both spawned ghosts and CDOs so Watch Garrisons
//      and all Engineer Wrench structures cost 0 supplies instantaneously.
//   9. AHLLHowitzerShell::BeginPlay (slot 0x0334FBA0) + SetLifeSpan (slot 0x0334FC08):
//      AHLLHowitzerShell::Explode (0x009D6F40) skips spawning AExplosionEffect at 0x009D721D
//      whenever Role == ROLE_Authority (3), suppressing Bombing Run / Precision Strike /
//      Katyusha / Artillery explosion fireballs, smoke, audio & camera shake on ListenServer.
//      At detonation (SetLifeSpan), invokes Explode once more with Role=ROLE_SimulatedProxy (2)
//      and zeroed damage/suppression so full native explosion VFX plays with zero duplicate damage.
//
//  14. AHLLDynamicSpawn / AGarrison / AOutpost BeginPlay (3 VTable +0x328 slots):
//      Routes ListenServer Authority BeginPlay through AHLLPrePlacedGarrison::BeginPlay (0x00A14470)
//      so directly-spawned System Garrisons and AI Outposts build native SpawnLocations (+0x340) and
//      arm live 5s spawn waves (+0x2AC) instead of displaying '0' and hanging on 'DEPLOYING 0'.
//  15. AShooterWeapon_Ballistic::GetAdjustedAim (RVA 0x00E58D50, 3 VTable +0x728 slots):
//      Vanilla 0x00E58D50 overwrites ControlRotation.Vector() with MyPawn->Mesh_1P (+0x5B8) socket
//      transform. Because bots hide Mesh_1P, its unrendered pose deflected every bot round wildly
//      off-target. For AShooterBot on ListenServer, routes directly to base AShooterWeapon::GetAdjustedAim
//      (0x00E495A0 -> AIController->GetControlRotation().Vector()) while leaving human weapons untouched.
//
// Pure runtime .rdata VTable patching only: zero modifications to HLL-Win64-Shipping.exe on disk,
// zero .text inline patches, strict byte-signature verification, and full restoration on uninstall_mod.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cwchar>
#include <cmath>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>
#include "ai_engine.h"
#include "binary_profile.h"
#include "ai_perf.h"
#include "bot_local_guard.h"
#include "faction_override.h"
#include "host_sync.h"
#include "nav_recast.h"
#include "settings_guard.h"
#include "tank_engine.h"
#include "armor_director.h"

namespace {

// ---------------------------------------------------------------------------
// Verified RVAs for HLL-Win64-Shipping.exe (UE 4.25 Shipping, 76,779,008 bytes)
// ---------------------------------------------------------------------------
constexpr uintptr_t kRva_AShooterCharacter_Destroyed          = 0x00BC96C0;
constexpr uintptr_t kRva_AShooterCharacter_Destroyed_BugBlock = 0x00BC97A6;
constexpr uintptr_t kRva_AShooterCharacter_DisablePostProcess = 0x00BC8DF0;
constexpr uintptr_t kRva_APawn_Destroyed                      = 0x02760F20;
constexpr uintptr_t kRva_AShooterCharacter_DestroyInventory   = 0x00BC9590;
constexpr uintptr_t kRva_GetWorldManager                      = 0x009240F0;
constexpr uintptr_t kRva_ClearSeatOccupant                    = 0x00C2A8E0;
constexpr uintptr_t kRva_AActor_GetNetMode                    = 0x02301F10;

constexpr uintptr_t kRva_AShooterAIController_BeginInactive   = 0x009ED820;
constexpr uintptr_t kRva_AController_BeginInactive            = 0x005BC410;

constexpr uintptr_t kRva_AShooterGameMode_FinishRestartPlayer = 0x00B346C0;
constexpr uintptr_t kRva_AGameModeBase_FinishRestartPlayer    = 0x0256B330;
constexpr uintptr_t kRva_AShooterGameMode_FinishMatch         = 0x00B33D00;
constexpr uintptr_t kRva_AShooterGameMode_PreLogin            = 0x00B3B7E0;
constexpr uintptr_t kRva_AGameModeBase_PreLogin               = 0x0257BFA0;
constexpr uintptr_t kRva_FCrossplayAuth_Initialize            = 0x00998670;
constexpr uintptr_t kRva_FCrossplayAuth_NotifyHandshakeBegin  = 0x00998730;
constexpr uintptr_t kRva_FSteamAuth_Initialize                = 0x00601970;
constexpr uintptr_t kRva_FSteamAuth_NotifyHandshakeBegin      = 0x00603490;
constexpr uintptr_t kRva_HandlerComponent_Initialized         = 0x02217FC0;
constexpr uintptr_t kRva_WeakObjectPtr_Get                    = 0x012D4130;
constexpr uintptr_t kRva_AShooterPlayerController_StaticClass = 0x00F6C370;
constexpr uintptr_t kRva_AShooterPlayerController_OnRep_Pawn  = 0x00C0CCA0;

constexpr uintptr_t kRva_AShooterGameState_Tick               = 0x00B597E0;
constexpr uintptr_t kRva_AShooterGameState_OnRep_Sectors      = 0x00B56A60;
constexpr uintptr_t kRva_UHLLMapStateComp_SpawnSectorData     = 0x00A994B0;
constexpr uintptr_t kRva_AShooterGameState_StaticClass        = 0x00F5C760;

constexpr uintptr_t kRva_UHLLMapComponent_BeginPlay           = 0x00A97E50;
constexpr uintptr_t kRva_AShooterCharacter_StaticClass        = 0x00F51CF0;
constexpr uintptr_t kRva_AHLLMapData_Player_StaticClass       = 0x00EE18D0;
constexpr uintptr_t kRva_AHLLMapData_Sector_StaticClass       = 0x00EE4840;
constexpr uintptr_t kRva_AHLLMapData_Vehicle_StaticClass      = 0x00EE4C30;

// Offline sandbox & native enemy map ESP RVAs
constexpr uintptr_t kRva_UHLLMapIcon_Player_Update            = 0x00CC3630;
constexpr uintptr_t kRva_UHLLMapIcon_SeatBase_Update          = 0x00CC45C0; // UHLLMapIcon_Vehicle / SeatBase::Update
constexpr uintptr_t kRva_UHLLMapIcon_HalfTrack_Update         = 0x00CC5EC0; // UHLLMapIcon_Vehicle_HalfTrack::Update
constexpr uintptr_t kRva_UHLLMapIcon_SpawnBase_Update         = 0x00CC5690; // UHLLMapIcon_Garrison / Airhead / SpawnBase::Update
constexpr uintptr_t kRva_UHLLMapIcon_Outpost_Update           = 0x00CC1C30; // UHLLMapIcon_Outpost::Update
constexpr uintptr_t kRva_UHLLMapIcon_MobileSpawn_Update       = 0x00CC1600; // UHLLMapIcon_MobileSpawn::Update
constexpr uintptr_t kRva_UHLLMapIcon_ForwardPos_Update        = 0x00CC0FC0; // UHLLMapIcon_ForwardPosition::Update
constexpr uintptr_t kRva_AShooterGameMode_StaticClass         = 0x00F5B290;
constexpr uintptr_t kRva_AShooterPlayerState_StaticClass      = 0x00F746B0;
constexpr uintptr_t kRva_AHLLDynamicSpawn_StaticClass         = 0x00EAA9A0;
constexpr uintptr_t kRva_AHLLSpawnPoint_StaticClass           = 0x00F2EFD0;
constexpr uintptr_t kRva_AHLLCommanderAbility_StaticClass     = 0x00EC68A0;
constexpr uintptr_t kRva_AHLLPlacementAbility_StaticClass     = 0x00EC74C0;
constexpr uintptr_t kRva_AHLLPlaneAbility_StaticClass         = 0x00EC7C20;
constexpr uintptr_t kRva_AHLLPlaneDropAbility_StaticClass     = 0x00EC7B60;
constexpr uintptr_t kRva_AHLLSpawnVehicleAbility_StaticClass  = 0x00EB70F0;
constexpr uintptr_t kRva_AShooterWeapon_StaticClass           = 0x00F7AD00;
constexpr uintptr_t kRva_SPC_ServerDeployAtSpawn              = 0x00C0FAD0;
constexpr uintptr_t kRva_SPC_ServerDeploy                     = 0x00C0FBB0;
constexpr uintptr_t kRva_AHLLPlacementAbility_BeginPlay       = 0x00B8C870;
constexpr uintptr_t kRva_AHLLPlaneAbility_BeginPlay           = 0x00B8EAB0;
constexpr uintptr_t kRva_AHLLPlaneDropAbility_OnDrop          = 0x00B8F0C0;
constexpr uintptr_t kRva_InvalidPlacementPos2D                = 0x045AC258;
constexpr uintptr_t kRva_InvalidWorldPos3D                    = 0x045AC260;
constexpr uintptr_t kRva_AHLLDiveBomber_StaticClass           = 0x00EB5BB0;
constexpr uintptr_t kRva_AHLLStrafingRun_StaticClass          = 0x00EC8760;
constexpr uintptr_t kRva_AHLLProjStrike_StaticClass           = 0x00EB6770;
constexpr uintptr_t kRva_AHLLDropBombingRun_StaticClass       = 0x00EB5000;
constexpr uintptr_t kRva_AHLLCmdAbility_Activate              = 0x00B8B730;
constexpr uintptr_t kRva_AHLLPlaceAbility_SetPos              = 0x00B8DF70;
constexpr uintptr_t kRva_AHLLPlaceAbility_Rotate              = 0x00B8E300;
constexpr uintptr_t kRva_AActor_Tick                          = 0x0230F870;
constexpr uintptr_t kRva_AActor_BeginPlay                     = 0x022EECC0;
constexpr uintptr_t kRva_AActor_SetLifeSpan                   = 0x0230D070;
constexpr uintptr_t kRva_AHLLHowitzerShell_BeginPlay          = 0x009D6800;
constexpr uintptr_t kRva_AHLLHowitzerShell_Explode            = 0x009D6F40;
constexpr uintptr_t kRva_UCMC_SetMovementMode                 = 0x02439830;
constexpr uintptr_t kRva_USCM_GetMaxSpeed                     = 0x00BF6180;
constexpr uintptr_t kRva_USCM_GetMaxAcceleration              = 0x00BF6120;
constexpr uintptr_t kRva_AShooterChar_OnMovementModeChanged   = 0x00BDC010;
constexpr uintptr_t kRva_AHLLDynamicSpawn_BeginPlay           = 0x00A0D080;
constexpr uintptr_t kRva_AHLLDynamicSpawn_SetSpawnLocs        = 0x00A0E950;
constexpr uintptr_t kRva_AHLLDynamicSpawn_StartNextSpawnWave  = 0x00A0F560;
constexpr uintptr_t kRva_AHLLPrePlacedGarrison_BeginPlay      = 0x00A14470;
constexpr uintptr_t kRva_AShooterPlayerState_OnPawnRestarted  = 0x00B6A380;
constexpr uintptr_t kRva_AShooterGM_RestartPlayerAtTransform  = 0x00B3FA80;
constexpr uintptr_t kRva_AShooterBot_StaticClass              = 0x00F4F830;
constexpr uintptr_t kRva_AShooterWeapon_GetAdjustedAim        = 0x00E495A0;
constexpr uintptr_t kRva_AShooterWeaponBallistic_GetAdjAim    = 0x00E58D50;
constexpr uintptr_t kRva_AController_UnPossess                = 0x024E17C0;
constexpr uintptr_t kRva_AActor_Destroy                       = 0x022F1F70;
constexpr uintptr_t kRva_AShooterChar_OnRepHealthDelta        = 0x00BDDA60;
constexpr uintptr_t kRva_UHLLSeat_CanEnter                    = 0x00C286F0;
constexpr uintptr_t kRva_UHLLToolSeat_CanEnter                = 0x00C21B00;
constexpr uintptr_t kRva_SeatRole_Tank                        = 0x00C1F950;
constexpr uintptr_t kRva_SeatRole_Veh                         = 0x00C24C30;
constexpr uintptr_t kRva_SeatRole_Base                        = 0x00C27550;
constexpr uintptr_t kRva_SeatRole_AVeh                        = 0x00C26860;

// VTable slot RVAs in .rdata
constexpr uintptr_t kRva_VTable_AShooterBot                   = 0x033561B8;
constexpr uintptr_t kRva_VSlot_AShooterBot_Destroyed          = 0x033566E8; // 0x033561B8 + 0x530
// All 3 VTable slots pointing to AShooterCharacter::Destroyed (0x00BC96C0):
//   AShooterBot (0x033566E8), AShooterCharacter (0x033B1990), and subclass (0x033C48D8).
//   Hooking ALL 3 prevents a remote LAN/PvE client's human pawn destruction / redeploy from
//   invoking vanilla 0x00BC97A6..0x00BC97FB (GetPlayerController(0)->ChangeState(NAME_Inactive))
//   and freezing the Host on the map/spectator screen!
constexpr uintptr_t kRva_VSlots_ShooterChar_Destroyed[]       = {
    0x033566E8, 0x033B1990, 0x033C48D8,
};
// Client-side friendly bot 3D overhead indicator registration & cleanup (verified on Steam & Epic)
constexpr uintptr_t kRva_HUDWidget_AddIndicator               = 0x00D4A590; // Epic 0x00D4A290
constexpr uintptr_t kRva_Nameplate_Disable                    = 0x00C84710; // Epic 0x00C85390
constexpr uint8_t   kSig_HUDWidgetAddIndicator[16] = {
    0x40, 0x53, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC,
    0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF2, 0x4C,
};
constexpr uint8_t   kSig_NameplateDisable[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6,
    0x81, 0xB8, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9,
};
constexpr uintptr_t kRva_VSlot_AShooterAI_BeginInactiveState  = 0x03355F70; // 0x03355820 + 0x750
constexpr uintptr_t kRva_VSlot_UHLLMapComponent_BeginPlay     = 0x03381AA0; // 0x03381780 + 0x320
constexpr uintptr_t kRva_VSlot_UHLLMapIcon_Player_Update      = 0x033E74A0; // 0x033E6FF8 + 0x4A8
constexpr uintptr_t kRva_VSlots_MapIcon_Vehicle_Update[]      = { 0x033E9C00, 0x033E8348 }; // Vehicle (0x033E9758) & SeatBase (0x033E7EA0) +0x4A8
constexpr uintptr_t kRva_VSlot_MapIcon_HalfTrack_Update       = 0x034D5D18; // UHLLMapIcon_Vehicle_HalfTrack (0x034D5870) +0x4A8
constexpr uintptr_t kRva_VSlots_MapIcon_SpawnBase_Update[]    = { 0x033E4338, 0x033E91C8 }; // Garrison/Airhead (0x033E3E90) & SpawnBase (0x033E8D20) +0x4A8
constexpr uintptr_t kRva_VSlot_MapIcon_Outpost_Update         = 0x033E6AC0; // UHLLMapIcon_Outpost (0x033E6618) +0x4A8
constexpr uintptr_t kRva_VSlot_MapIcon_MobileSpawn_Update     = 0x033E65F8; // UHLLMapIcon_MobileSpawn (0x033E6150) +0x4A8
constexpr uintptr_t kRva_VSlot_MapIcon_ForwardPos_Update      = 0x033E5BC8; // UHLLMapIcon_ForwardPosition (0x033E5720) +0x4A8
constexpr uintptr_t kRva_VSlot_PlaneDrop_BeginPlay            = 0x033A7930; // 0x033A7608 + 0x328
constexpr uintptr_t kRva_VSlot_Artillery_BeginPlay            = 0x0339E540; // 0x0339E218 + 0x328
constexpr uintptr_t kRva_VSlot_PlaneDrop_OnDrop               = 0x033A7CC8; // 0x033A7608 + 0x6C0
constexpr uintptr_t kRva_VSlot_SPC_Tick                       = 0x033B5EC8; // 0x033B5A78 + 0x450
constexpr uintptr_t kRva_VSlot_SPC_ServerDeployAtSpawn        = 0x033B6C40; // 0x033B5A78 + 0x11C8
constexpr uintptr_t kRva_VSlot_SPC_ServerDeploy               = 0x033B6C48; // 0x033B5A78 + 0x11D0
constexpr uintptr_t kRva_VSlot_HowitzerShell_BeginPlay        = 0x0334FBA0; // 0x0334F878 + 0x328
constexpr uintptr_t kRva_VSlot_HowitzerShell_SetLifeSpan      = 0x0334FC08; // 0x0334F878 + 0x390
constexpr uintptr_t kRva_VSlot_USCM_SetMovementMode           = 0x033B4068; // 0x033B3AD8 + 0x590
constexpr uintptr_t kRva_VSlots_USCM_GetMaxSpeed[]            = { 0x033B3EC8, 0x033C5998 };
constexpr uintptr_t kRva_VSlots_USCM_GetMaxAccel[]            = { 0x033B3EC0, 0x033C5990 };
constexpr uintptr_t kRva_VSlot_AShooterBot_OnMoveModeChanged  = 0x033569E0; // 0x033561B8 + 0x828

// All 10 GameMode VTable slots inheriting AShooterGameMode::FinishRestartPlayer (+0x7E0)
constexpr uintptr_t kRva_VSlots_GameMode_FinishRestartPlayer[] = {
    0x03377410, 0x03377DF8, 0x033787E0, 0x03379B60, 0x0337A548,
    0x0337B378, 0x033929F0, 0x03397FA8, 0x035457D0, 0x035461C0,
};

// All 10 GameMode VTable slots inheriting AShooterGameMode::FinishMatch (+0x980 -> 0x00B33D00)
constexpr uintptr_t kRva_VSlots_GameMode_FinishMatch[] = {
    0x033775B0, 0x03377F98, 0x03378980, 0x03379D00, 0x0337A6E8,
    0x0337B518, 0x03392B90, 0x03398148, 0x03545970, 0x03546360,
};

// All 10 GameMode VTable slots inheriting AShooterGameMode::PreLogin (+0x738 -> Steam 0x00B3B7E0 / Epic 0x00B3C2D0)
constexpr uintptr_t kRva_VSlots_GameMode_PreLogin[] = {
    0x03377368, 0x03377D50, 0x03378738, 0x03379AB8, 0x0337A4A0,
    0x0337B2D0, 0x03392948, 0x03397F00, 0x03545728, 0x03546118,
};
constexpr uint8_t kSig_GMPreLogin[] = {
    0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC,
};

// Offline LAN/PvE PacketHandler Auth bypass VTable slots (Steam & Epic 16-byte verified)
constexpr uintptr_t kRva_VSlot_CrossplayAuth_Init  = 0x033442C8; // FCrossplayAuthHandlerComponent::Initialize (+0x60)
constexpr uintptr_t kRva_VSlot_CrossplayAuth_Begin = 0x033442D0; // FCrossplayAuthHandlerComponent::NotifyHandshakeBegin (+0x68)
constexpr uintptr_t kRva_VSlot_SteamAuth_Init      = 0x032560C8; // FSteamAuthHandlerComponent::Initialize (+0x60)
constexpr uintptr_t kRva_VSlot_SteamAuth_Begin     = 0x032560D0; // FSteamAuthHandlerComponent::NotifyHandshakeBegin (+0x68)
constexpr uint8_t kSig_CrossplayAuthInit[]  = { 0x80, 0x79, 0x28, 0x00, 0x75, 0x10, 0x48, 0x83, 0x79, 0x08, 0x00, 0x75, 0x0E, 0x48, 0x8B, 0x01 };
constexpr uint8_t kSig_CrossplayAuthBegin[] = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x28, 0x00, 0x48, 0x8B, 0xD9, 0x74, 0x4E, 0x48 };
constexpr uint8_t kSig_SteamAuthInit[]      = { 0x48, 0x8B, 0x41, 0x28, 0x48, 0x85, 0xC0, 0x74, 0x09, 0x80, 0xB8, 0x90, 0x00, 0x00, 0x00, 0x00 };
constexpr uint8_t kSig_SteamAuthBegin[]     = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x41, 0x00, 0x48, 0x8B, 0xD9, 0x74, 0x48, 0x48 };
constexpr uint8_t kSig_HandlerCompInit[]    = { 0xC6, 0x41, 0x1B, 0x01, 0x48, 0x8B, 0xD1, 0x48, 0x8B, 0x49, 0x08, 0xE9, 0x20, 0xF1, 0xFF, 0xFF };

// All 4 GameState VTable slots inheriting AShooterGameState::Tick (+0x450)
constexpr uintptr_t kRva_VSlots_GameState_Tick[] = {
    0x0337B9D0, 0x033947A0, 0x03573750, 0x035C9E70,
};

// All 10 AHLLDispenserItem_StructureBase / Garrison VTable BeginPlay (+0x328) slots
constexpr uintptr_t kRva_VSlots_DispenserStructure_BeginPlay[] = {
    0x0342FF30, 0x034305F0, 0x03430F58, 0x03431688, 0x03431D30,
    0x03432508, 0x03432BB0, 0x03433AE0, 0x03434178, 0x034B96E8,
};

// All 3 VTable BeginPlay (+0x328) slots inheriting AHLLDynamicSpawn::BeginPlay (0x00A0D080):
// AHLLDynamicSpawn (0x0335E410), AGarrison (0x0335EE50), AOutpost (0x03360D10).
constexpr uintptr_t kRva_VSlots_DynamicSpawn_BeginPlay[] = {
    0x0335E738, 0x0335F178, 0x03361038,
};

// All 3 VTable GetAdjustedAim (+0x728) slots inheriting AShooterWeapon_Ballistic::GetAdjustedAim (0x00E58D50)
constexpr uintptr_t kRva_VSlots_BallisticWeapon_GetAdjustedAim[] = {
    0x0343E428, 0x03443CE0, 0x03444578,
};

// All 13 UHLLSeat / Vehicle / Tank / Artillery VTable CanEnter (+0x638) & IsRoleSupported (+0x650) slots
constexpr uintptr_t kRva_VSlots_Seat_CanEnter[] = {
    0x033BB0C0, 0x033BB748, 0x033BC068, 0x033BCFA0, 0x033BD6F0, 0x033BDE80,
    0x033BE668, 0x033BED00, 0x033BF410, 0x033BFC10, 0x033C02B8, 0x033C0978, 0x033C10E8,
};
constexpr uintptr_t kRva_VSlot_ToolSeat_CanEnter = 0x033BC7C0;

constexpr uintptr_t kRva_VSlots_SeatRole_Tank[] = { 0x033BB0D8, 0x033BB760, 0x033BC080 };
constexpr uintptr_t kRva_VSlots_SeatRole_Veh[]  = { 0x033BCFB8, 0x033BD708, 0x033BDE98, 0x033BE680, 0x033BF428 };
constexpr uintptr_t kRva_VSlots_SeatRole_Base[] = { 0x033BC7D8, 0x033BED18, 0x033BFC28, 0x033C0990 };
constexpr uintptr_t kRva_VSlot_SeatRole_AVeh    = 0x033C02D0;

// Exact return-address RVAs inside AHLLSeat::EnterSeat, Server_TrySwitchSeat_Impl, Server_TryEnterSeatActor_Impl
constexpr uintptr_t kRva_Ret_EnterSeat_CanEnter       = 0x00C27E3D;
constexpr uintptr_t kRva_Ret_SwitchSeat_CanEnter      = 0x00C2B680;
constexpr uintptr_t kRva_Ret_EnterSeatActor_CanEnter  = 0x00BE6DBE;

// Exact byte signatures to ensure we NEVER patch an updated/different game binary
constexpr uint8_t kSig_Destroyed[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0x01, 0x48, 0x8B, 0xF9, 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0,
};
constexpr uint8_t kSig_DestroyedBug[] = {
    0x48, 0x8B, 0xCF, 0xE8, 0x62, 0x87, 0x73, 0x01, 0x83, 0xF8, 0x02, 0x75,
    0x48, 0x48, 0x8B, 0x07, 0x48, 0x8B, 0xCF, 0xFF, 0x90, 0x50, 0x01, 0x00,
    0x00, 0x48, 0x8B, 0xC8, 0x33, 0xD2, 0xE8, 0xF7,
};
constexpr uint8_t kSig_BeginInactive[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x68, 0x18, 0x48,
    0x89, 0x70, 0x20, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F,
};
constexpr uint8_t kSig_FinishRestart[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B,
    0xF9, 0xE8, 0x5E, 0x6C, 0xA3, 0x01, 0x8B, 0x8F, 0xE8, 0x00, 0x00, 0x00,
};
constexpr uint8_t kSig_GMFinishMatch[] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x49, 0x8D,
    0x6B, 0x88, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x05,
};
constexpr uint8_t kSig_WeakPtrGet[] = {
    0x44, 0x8B, 0x41, 0x04, 0x45, 0x85, 0xC0, 0x74, 0x5C, 0x8B, 0x09, 0x85,
    0xC9, 0x78, 0x56, 0x3B,
};
constexpr uint8_t kSig_GameStateTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x82, 0x60,
    0x7B, 0x01, 0x48, 0x8B, 0xCB, 0xE8, 0xFA, 0x64, 0xFF, 0xFF, 0x48, 0x8B,
};
constexpr uint8_t kSig_OnRepSectors[] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57,
    0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x89, 0x6C, 0x24, 0x78,
};
constexpr uint8_t kSig_SpawnSectorData[] = {
    0x40, 0x55, 0x57, 0x48, 0x83, 0xEC, 0x78, 0x48, 0x8B, 0xB9, 0xA0, 0x00,
    0x00, 0x00, 0x48, 0x8B, 0xE9, 0x48, 0x85, 0xFF, 0x0F, 0x84, 0xD5, 0x01,
};
constexpr uint8_t kSig_MapCompBeginPlay[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x22, 0x33,
    0x98, 0x01, 0x48, 0x8B, 0x83, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0,
};
constexpr uint8_t kSig_ShooterCharStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xE7, 0x85, 0x58, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_ShooterGSStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x67, 0xE7, 0x57, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_MapDataPlayerStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x0F, 0xDF, 0x5E, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_MapDataSectorStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x67, 0xB0, 0x5E, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_MapDataVehicleStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xCF, 0xAC, 0x5E,
};
constexpr uint8_t kSig_MapIconPlayerUpdate[] = {
    0x40, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0xB9, 0x38, 0x02,
    0x00, 0x00, 0x48, 0x8B, 0xF1, 0x48, 0x85, 0xFF, 0x0F, 0x84, 0x90, 0x04,
};
constexpr uint8_t kSig_MapIconSeatBaseUpdate[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0xB9, 0x38, 0x02, 0x00,
};
constexpr uint8_t kSig_MapIconHalfTrackUpdate[] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0xB1, 0x38, 0x02, 0x00,
};
constexpr uint8_t kSig_MapIconSpawnBaseUpdate[] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x81, 0xEC, 0x80, 0x00,
    0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_MapIconOutpostUpdate[] = {
    0xE9, 0x5B, 0x3A, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0xCC,
};
constexpr uint8_t kSig_MapIconMobileSpawnUpdate[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0xE8, 0x82, 0x40,
    0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_MapIconForwardPosUpdate[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20, 0x48,
    0x8B, 0xD9, 0x0F, 0x28,
};
constexpr uint8_t kSig_ShooterGMStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x87, 0xF9, 0x57, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_ShooterPSStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xA7, 0x84, 0x56, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_DynamicSpawnStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xA7, 0x0A, 0x62, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_SpawnPointStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xEF, 0x67, 0x5A, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_CommanderAbilityStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x47, 0x73, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_PlacementAbilityStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xB7, 0x67, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_PlaneAbilityStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xA7, 0x60, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_PlaneDropStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x7F, 0x61, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_SpawnVehicleStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x6F, 0x53, 0x61, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_ShooterWeaponStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xCF, 0x26, 0x56, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00,
};
constexpr uint8_t kSig_ServerDeployAtSpawn[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xE8, 0xB2, 0x6A,
    0x00, 0x00, 0x84, 0xC0, 0x0F, 0x85, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_ServerDeploy[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
    0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xB9, 0x28,
};
constexpr uint8_t kSig_PlacementBeginPlay[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B,
};
constexpr uint8_t kSig_PlaneBeginPlay[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xB2, 0xDD,
    0xFF, 0xFF, 0x48, 0x8B, 0x03, 0x48, 0x8B, 0xCB, 0x48, 0x83, 0xC4, 0x20,
};
constexpr uint8_t kSig_PlaneDropOnDrop[] = {
    0x40, 0x55, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB1, 0x48, 0x81, 0xEC, 0xA8,
    0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA2, 0x47, 0x90, 0x03, 0x48, 0x33,
};
constexpr uint8_t kSig_ActorTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x41, 0x10, 0x48, 0x8B,
    0xD9, 0x0F, 0x29, 0x74, 0x24, 0x20, 0x0F, 0x28, 0xF1, 0x8B, 0x88, 0xCC,
};
constexpr uint8_t kSig_ActorBeginPlay[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89,
    0x74, 0x24, 0x20, 0x57, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00, 0x48,
};
constexpr uint8_t kSig_ActorSetLifeSpan[] = {
    0x40, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F, 0x29, 0xB4,
    0x24, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF0, 0x67, 0x18, 0x02,
};
constexpr uint8_t kSig_HowitzerBeginPlay[] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x53, 0x41, 0x56, 0x49, 0x8D, 0x6B, 0xC8, 0x48,
    0x81, 0xEC, 0x20, 0x01, 0x00, 0x00, 0x41, 0x0F, 0x29, 0x7B, 0xB8, 0x48,
};
constexpr uint8_t kSig_HowitzerExplode[] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0xA0, 0xFE, 0xFF, 0xFF,
    0x48, 0x81, 0xEC, 0x60, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1E, 0xC9,
};
constexpr uint8_t kSig_SetMoveMode[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89,
    0x74, 0x24, 0x20, 0x57,
};
constexpr uint8_t kSig_OnMoveModeChanged[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x8B, 0xFA,
    0x48, 0x8B, 0xD9, 0xE8,
};
constexpr uint8_t kSig_DynSpawnBeginPlay[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x55,
    0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xA1, 0x48,
};
constexpr uint8_t kSig_DynSpawnSetSpawnLocs[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x48, 0x89, 0x78, 0x20, 0x41,
    0x56, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x99, 0x40,
};
constexpr uint8_t kSig_DynSpawnStartWave[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x68, 0x18, 0x48,
    0x89, 0x70, 0x20, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F,
};
constexpr uint8_t kSig_PrePlacedGarrisonBeginPlay[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xD9, 0xE8, 0x02, 0x8C,
    0xFF, 0xFF, 0x80, 0xBB, 0xF0, 0x00, 0x00, 0x00, 0x03, 0x0F, 0x85, 0xB3,
};
constexpr uint8_t kSig_PSOnPawnRestarted[] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xB9, 0x48, 0x04, 0x00,
    0x00, 0x00, 0x0F, 0x57, 0xC0, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x89,
};
constexpr uint8_t kSig_GMRestartAtTransform[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56,
    0x57, 0x48, 0x83, 0xEC, 0x30, 0x49, 0x8B, 0xF8, 0x48, 0x8B, 0xF2, 0x48,
};
constexpr uint8_t kSig_ControllerUnPossess[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0x01, 0x48, 0x8B, 0xF9, 0x48, 0x8B, 0x99, 0x50, 0x02, 0x00, 0x00, 0xFF,
};
constexpr uint8_t kSig_ActorDestroy[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
    0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83,
};
constexpr uint8_t kSig_ShooterBotStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x4F, 0xA4, 0x58,
};
constexpr uint8_t kSig_WeaponGetAdjustedAim[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x80, 0xB9,
    0x69, 0x06, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9, 0x74,
};
constexpr uint8_t kSig_BallisticGetAdjustedAim[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57,
    0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0x90, 0x48, 0x81, 0xEC, 0x70, 0x01,
};
constexpr uint8_t kSig_OnRepHealthDelta[] = {
    0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0xB6,
    0x42, 0x24, 0x48, 0x8D, 0xA9, 0xB8, 0x0A, 0x00, 0x00, 0x48, 0x8B, 0xF1,
};
constexpr uint8_t kSig_SeatRoleTank[] = {
    0x4C, 0x8B, 0xCA, 0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xD2, 0x74, 0x79, 0x44,
    0x8B, 0x42, 0x0C, 0x44,
};
constexpr uint8_t kSig_SeatRoleVeh[] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48,
    0x83, 0xEC, 0x20, 0x48,
};
constexpr uint8_t kSig_SeatRoleBase[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
    0x74, 0x24, 0x18, 0x57,
};
constexpr uint8_t kSig_SeatRoleAVeh[] = {
    0x48, 0x85, 0xD2, 0x74, 0x28, 0x44, 0x0F, 0xB6, 0x82, 0xB5, 0x04, 0x00,
    0x00, 0x41, 0x8D, 0x40,
};
constexpr uintptr_t kRva_VSlot_AShooterBot_Tick = 0x03356608; // AShooterBot::Tick (+0x450)
constexpr uintptr_t kRva_AShooterCharacter_Tick = 0x00BED030;
constexpr uint8_t kSig_ShooterCharTick[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x57, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xA8,
    0x48, 0x81, 0xEC, 0x38,
};
constexpr uintptr_t kRva_VSlot_AShooterBot_TakeDamage = 0x03356740; // AShooterBot::TakeDamage (+0x588)
constexpr uintptr_t kRva_AShooterChar_TakeDamage      = 0x00BEC4E0;
constexpr uintptr_t kRva_AShooterChar_GetHitZone      = 0x00BC9820;
constexpr uintptr_t kRva_SPC_PlayBodyNotifySound      = 0x00C0A830;
constexpr uint8_t kSig_ShooterCharTakeDamage[] = {
    0x48, 0x8B, 0xC4, 0xF3, 0x0F, 0x11, 0x48, 0x10, 0x55, 0x56, 0x57, 0x41,
    0x55, 0x48, 0x8D, 0xA8,
};
constexpr uint8_t kSig_ShooterCharGetHitZone[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x56, 0x48,
    0x83, 0xEC, 0x20, 0x48,
};
constexpr uint8_t kSig_SPCPlayBodyNotifySound[] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0x14, 0x02, 0x00, 0x00, 0x53, 0x48, 0x81,
    0xEC, 0x80, 0x00, 0x00,
};
constexpr uintptr_t kRva_FNamePool_GetCheck   = 0x010E3BE4;
constexpr uintptr_t kRva_bNamePoolInitialized = 0x045E3730;
constexpr uintptr_t kRva_NamePoolData         = 0x045E3740;
constexpr uint8_t kSig_NamePoolGet[] = {
    0x80, 0x3D, 0x45, 0xFB, 0x4F, 0x03, 0x00, 0x74, 0x09, 0x48, 0x8D, 0x05,
    0x4C, 0xFB, 0x4F, 0x03,
};
constexpr uint8_t kSig_USCMGetMaxSpeed[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xB2, 0x1F,
    0x83, 0x01, 0x48, 0x8B,
};
constexpr uint8_t kSig_USCMGetMaxAccel[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0x58, 0x06, 0x00,
    0x00, 0x48, 0x8B, 0xD9,
};
constexpr uint8_t kSig_DiveBomberStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xA7, 0x67, 0x61,
};
constexpr uint8_t kSig_StrafingRunStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x0F, 0x56, 0x60,
};
constexpr uint8_t kSig_ProjStrikeStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x6F, 0x5C, 0x61,
};
constexpr uint8_t kSig_DropBombingRunStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0x47, 0x72, 0x61,
};
constexpr uint8_t kSig_CmdAbilityActivate[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xF9,
    0xFF, 0x90, 0x48, 0x06,
};
constexpr uint8_t kSig_PlaceAbilitySetPos[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0x59, 0x03, 0x00, 0x00,
    0x02, 0x48, 0x8B, 0xD9,
};
constexpr uint8_t kSig_PlaceAbilityRotate[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0x59, 0x03, 0x00, 0x00,
    0x02, 0x44, 0x0F, 0xB6,
};
// UHLLDismembermentComponent (+0x10B8) null DismembermentData (+0xB0) crash-guard RVAs:
//   OnDeath (0x00BD912E) & TakeDamage corpse-hit (0x00BECFB3) pass [victim+0x10B8] unchecked to
//   UHLLDismembermentComponent::OnDeath (0x00B94BC0). Both ApplyPoint (0x00B941A0) and ApplyRadial
//   (0x00B94580 -> crash 0x00B94693 reading 0x58) dereference [dismComp+0xB0] unchecked.
//   Raising MinTimeBetweenDismemberments (+0x174) to 1e30f triggers the native cooldown early-out
//   (0x00B94D25: subss [rbx+0x18C]; comiss [rbx+0x174]; jb 0x00B94F94) cleanly after EnableRagdoll.
constexpr uintptr_t kRva_AShooterChar_OnDeath_Dismember  = 0x00BD912E;
constexpr uintptr_t kRva_DismemberComp_OnDeath           = 0x00B94BC0;
constexpr uintptr_t kRva_DismemberComp_CooldownGate      = 0x00B94D25;
constexpr uintptr_t kRva_DismemberComp_ApplyRadial_Data  = 0x00B9467E;
constexpr uintptr_t kRva_UHLLGoreComp_OnRegister         = 0x00B956A0;
constexpr uintptr_t kRva_VSlot_UHLLGoreComp_OnRegister   = 0x033A9578; // UHLLGoreComponent::OnRegister (+0x2B8)
constexpr uint8_t kSig_GoreCompOnRegister[] = {
    0x40, 0x55, 0x41, 0x54, 0x48, 0x8D, 0x6C, 0x24,
    0xB1, 0x48, 0x81, 0xEC, 0xB8, 0x00, 0x00, 0x00,
};
// UHLLGoreComponent::SetBloodTrailState(EBloodTrailState) (Steam 0x00B95A30 / Epic 0x00B966B0):
// Dispatches Bleeding (1 -> UpdateTrail_Bleeding), Dismemberment (2), and BloodPool (3 -> 0xB97630),
// all of which dereference [this+0xB0]->+0x40 unchecked (client-join 0x00000040 AV on AShooterBot!).
constexpr uintptr_t kRva_UHLLGoreComp_SetBloodTrailState = 0x00B95A30;
constexpr uint8_t kSig_GoreCompSetBloodTrailState[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x20,
    0x0F, 0xB6, 0x81, 0x78, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xD9,
};
// AHLLMapData_Player::SetUsePlayerMapReplicator NetMode check (Steam 0x00A96BE6 / Epic 0x00A96BF6):
// Vanilla checks `cmp eax, 1; jne +0x83` (NM_DedicatedServer only), skipping NM_ListenServer (2) so
// remote LAN/PvE clients receive ZERO infantry map icons! Patching to `nop; test al, 3; jpe +0x83`
// enables PlayerMapReplicator on BOTH NM_DedicatedServer (1) & NM_ListenServer (2) while skipping
// NM_Standalone (0) & NM_Client (3).
constexpr uintptr_t kRva_MapDataPlayer_SetUseMapRep_NetMode = 0x00A96BE6;
constexpr uint8_t kSig_MapDataPlayer_SetUseMapRep_NetMode[] = {
    0x83, 0xF8, 0x01, 0x0F, 0x85, 0x83, 0x00, 0x00,
    0x00, 0x48, 0x8B, 0x8B, 0x50, 0x02, 0x00, 0x00,
};
// AShooterGameMode::CheckPlayerGlobalBanStatus(APlayerController*) (Steam 0x00B30050 / Epic 0x00B30B40):
// On Epic ListenServer, when a Steam Client joins directly over LAN/CloudHub with a FUniqueNetIdSteam,
// CheckPlayerGlobalBanStatus calls FUserManagerEOS::QueryUserInfo which blind-casts it to FUniqueNetIdEOS
// and crashes reading [rdi+0x30] (0xe3030040). Patching entry to `ret` (0xC3) skips the online ban query
// cleanly on both Steam & Epic ListenServers (never invoked on NM_Client).
constexpr uintptr_t kRva_AShooterGM_CheckGlobalBanStatus = 0x00B30050;
constexpr uint8_t kSig_GMCheckGlobalBanStatus[] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0xD1, 0x02, 0x00,
    0x00, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48,
    0x83, 0xBA, 0x28, 0x02, 0x00, 0x00, 0x00, 0x48,
};
// AShooterGameState::SetAllowedCheatRoles(const TArray<ECheatRoles>&) (Steam 0x00B58B50 / Epic 0x00B597D0):
// Safely populates replicated TArray<uint8> AllowedCheatRoles (+0x3C0) using UE4's native allocator
// to replicate HostSync config payload (64 valid 2-bit symbols in 0..3) to all remote clients.
constexpr uintptr_t kRva_AShooterGS_SetAllowedCheatRoles = 0x00B58B50;
constexpr uint8_t kSig_GSSetAllowedCheatRoles[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8D, 0x99, 0xC0, 0x03, 0x00,
    0x00, 0x48, 0x8B, 0xF2, 0x83, 0x7B, 0x0C, 0x00,
};
constexpr uintptr_t kRva_UGameplayStatics_SetGlobalTimeDilation = 0x02580F00;
constexpr uintptr_t kRva_UWorld_GetWorldSettings                = 0x029A1E40;
constexpr uintptr_t kRva_AGameState_HasMatchEnded               = 0x02574090;
// Bug 3 Root-Cause Fix (Distant AI Tank 2D Interior Audio Leak):
//   AShooterBot::IsLocallyControlled (VTable 0x033561B8 + 0x6B0 = 0x03356868 -> APawn::IsLocallyControlled 0x02767E20)
//   returns true on ListenServer -> IVehicleInterface::IsLocalPlayerInside (0x00A82D80) returns true ->
//   ABaseTank::Tick (0x00DEAB00) & ABaseWheeledVehicle::Tick (0x00DEF850 + subclasses 0x00DE4520, 0x00DEC7E0)
//   force 2D interior audio=1.0 and mute 3D exterior audio=0.0 every frame!
constexpr uintptr_t kRva_AShooterBot_IsLocallyControlled        = 0x02767E20;
constexpr uintptr_t kRva_VSlot_AShooterBot_IsLocallyControlled  = 0x03356868;
constexpr uintptr_t kRva_ABaseTank_Tick                         = 0x00DEAB00;
constexpr uintptr_t kRva_VSlots_BaseTank_Tick[]                 = {
    0x034251B8, 0x03428020, 0x03429E60, 0x0342A840,
};
// Item 4 Defense-in-depth: wrap ABaseTank::TakeDamage in ScopedSuppressBotLocalCtrl on ListenServer
constexpr uintptr_t kRva_ABaseTank_TakeDamage                   = 0x00DEA780;
constexpr uintptr_t kRva_VSlots_BaseTank_TakeDamage[]           = {
    0x034252F0, 0x03428158, 0x03429538, 0x03429F98, 0x0342A978,
};
constexpr uintptr_t kRva_VSlot_AShooterBot_SetLifeSpan          = 0x03356548; // 0x033561B8 + 0x390 -> 0x0230D070
constexpr uintptr_t kRva_ConsoleManager_Singleton               = 0x0456A800; // FConsoleManager::Singleton
constexpr uintptr_t kRva_ConsoleManager_SetupSingleton          = 0x00FD4E10;
constexpr uintptr_t kRva_Prim_SetCastShadow                     = 0x02466A30; // UPrimitiveComponent::SetCastShadow(bool)
constexpr uintptr_t kRva_Scene_SetVisibility                    = 0x0248BF40; // USceneComponent::SetVisibilityInternal(bool, uint8)
constexpr uintptr_t kRva_Widget_IsVisible                       = 0x020F8590; // UWidget::IsVisible()
constexpr uintptr_t kRva_Widget_GetParent                       = 0x020EE530; // UWidget::GetParent()
// P1-4: Binary-verified pure local-player/HUD/camera IsLocallyControlled() call sites inside AShooterCharacter::Tick & 0x00BEE6D0
//   Leaves weapon/ADS/fire branches (0x00BED07E, 0x00BED899, 0x00BEDE46) 100% untouched!
constexpr uintptr_t kRva_Call_CharTick_LocalSpc                 = 0x00BED118; // ret=0x00BED11E (AShooterPlayerController HUD action)
constexpr uintptr_t kRva_Ret_CharTick_LocalSpc                  = 0x00BED11E;
constexpr uintptr_t kRva_Call_CharTick_LocalPC                  = 0x00BEDAB5; // ret=0x00BEDABB (APlayerController check)
constexpr uintptr_t kRva_Ret_CharTick_LocalPC                   = 0x00BEDABB;
constexpr uintptr_t kRva_Call_CharTick_LocalHud                 = 0x00BEDE80; // ret=0x00BEDE86 (0x00BF19A0 sway + 0x00BF1E30 17-way HUD interact!)
constexpr uintptr_t kRva_Ret_CharTick_LocalHud                  = 0x00BEDE86;
constexpr uintptr_t kRva_Call_CharTick_LocalPP                  = 0x00BEDEB9; // ret=0x00BEDEBF (local camera suppression post-process)
constexpr uintptr_t kRva_Ret_CharTick_LocalPP                   = 0x00BEDEBF;
constexpr uintptr_t kRva_Call_CharTick_LocalBob                 = 0x00BEE6FD; // ret=0x00BEE703 (0x00BEE6D0 local head-bob/footstep shake)
constexpr uintptr_t kRva_Ret_CharTick_LocalBob                  = 0x00BEE703;
// R21: Binary-verified LocallyControlledActorCache (0x144246550) audio-thread registration call sites.
//   USoundNodeLocalPlayer::ParseNodes (0x140C2F770) reads LocallyControlledActorCache[OwnerID]:
//   true -> 1P LocalPlayer stereo dry gunshot; false -> authentic 3P NotLocalPlayer + DistanceCrossFade!
constexpr uintptr_t kRva_Call_CharTick_LocalAudio               = 0x00BEE071; // ret=0x00BEE077 (AShooterCharacter::Tick -> BotPawnID cache)
constexpr uintptr_t kRva_Ret_CharTick_LocalAudio                = 0x00BEE077;
constexpr uintptr_t kRva_Call_WeapEquip_LocalAudio              = 0x00E4F8A7; // ret=0x00E4F8AD (AShooterWeapon::OnEquip -> BotWeaponID cache)
constexpr uintptr_t kRva_Ret_WeapEquip_LocalAudio               = 0x00E4F8AD;
constexpr uintptr_t kOff_Actor_InitialLifeSpan                  = 0x94;       // Verified via AActor::SetLifeSpan (0x0230D09D)
constexpr uint8_t kSig_WidgetIsVisible[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D,
    0x54, 0x24, 0x20, 0xE8,
};
constexpr uint8_t kSig_WidgetGetParent[] = {
    0x48, 0x8B, 0x41, 0x28, 0x48, 0x85, 0xC0, 0x74, 0x05, 0x48, 0x8B, 0x40,
    0x28, 0xC3, 0xC3,
};
constexpr uint8_t kSig_CharTickLocalSpc[] = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x24 };
constexpr uint8_t kSig_CharTickLocalPC[]  = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x0F, 0x84 };
constexpr uint8_t kSig_CharTickLocalHud[] = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x1D };
constexpr uint8_t kSig_CharTickLocalPP[]  = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x0F, 0x84 };
constexpr uint8_t kSig_CharTickLocalBob[]    = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x0F, 0x84 };
constexpr uint8_t kSig_CharTickLocalAudio[]  = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x8B, 0x4F, 0x0C, 0x89 };
constexpr uint8_t kSig_WeapEquipLocalAudio[] = { 0xFF, 0x90, 0xB0, 0x06, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x04 };
constexpr uintptr_t kRva_ABaseWheeledVehicle_Tick               = 0x00DEF850;
constexpr uintptr_t kRva_VSlot_BaseWheeledVehicle_Tick          = 0x03426108;
constexpr uintptr_t kRva_WheeledSub1_Tick                       = 0x00DE4520;
constexpr uintptr_t kRva_VSlot_WheeledSub1_Tick                 = 0x034230E0;
constexpr uintptr_t kRva_WheeledSub2_Tick                       = 0x00DEC7E0;
constexpr uintptr_t kRva_VSlot_WheeledSub2_Tick                 = 0x034245D0;
constexpr uint8_t kSig_PawnIsLocallyControlled[] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x89, 0x58, 0x02, 0x00, 0x00, 0x48,
    0x85, 0xC9, 0x74, 0x14,
};
constexpr uint8_t kSig_BaseTankTick[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x56, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x90, 0x00,
    0x00, 0x00, 0x0F, 0x29,
};
constexpr uint8_t kSig_BaseTankTakeDamage[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0xF3, 0x0F, 0x11, 0x48, 0x10,
    0x55, 0x57, 0x41, 0x56,
};
constexpr uint8_t kSig_BaseWheeledVehicleTick[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x60, 0x0F, 0x29,
    0x74, 0x24, 0x50, 0x48,
};
constexpr uint8_t kSig_WheeledSub1Tick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x22, 0xB3,
    0x00, 0x00, 0x80, 0xBB,
};
constexpr uint8_t kSig_WheeledSub2Tick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20, 0x48,
    0x8B, 0xD9, 0x0F, 0x28,
};
constexpr uint8_t kSig_OnDeathDismember[] = {
    0x48, 0x8B, 0x8F, 0xB8, 0x10, 0x00, 0x00, 0x4D, 0x8B, 0xCC, 0x48, 0x89,
    0x9C, 0x24, 0xC8, 0x01,
};
constexpr uint8_t kSig_DismemberOnDeath[] = {
    0x40, 0x55, 0x53, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0xB9, 0x48, 0x81, 0xEC,
    0xC0, 0x00, 0x00, 0x00,
};
constexpr uint8_t kSig_DismemberCooldownGate[] = {
    0xF3, 0x0F, 0x5C, 0x83, 0x8C, 0x01, 0x00, 0x00, 0x0F, 0x2F, 0x83, 0x74,
    0x01, 0x00, 0x00, 0x0F,
};
constexpr uint8_t kSig_ApplyRadialDismemberData[] = {
    0x49, 0x8B, 0x84, 0x24, 0xB0, 0x00, 0x00, 0x00, 0xF3, 0x41, 0x0F, 0x10,
    0x85, 0xB0, 0x00, 0x00,
};
constexpr uint8_t kSig_SetGlobalTimeDilation[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0xD1, 0x0F, 0x29, 0x74, 0x24, 0x20,
    0x48, 0x8B, 0x0D, 0x25,
};
constexpr uint8_t kSig_UWorldGetWorldSettings[] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48,
    0x83, 0xEC, 0x20, 0x48,
};
constexpr uint8_t kSig_AGameStateHasMatchEnded[] = {
    0x48, 0x8B, 0x81, 0x70, 0x02, 0x00, 0x00, 0x48, 0x3B, 0x05, 0x12, 0xE0,
    0x1B, 0x02, 0x74, 0x0B,
};
constexpr uint8_t kSig_ConsoleManagerSetup[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x83, 0x3D, 0xE4, 0x59, 0x59, 0x03, 0x00,
    0x0F, 0x85, 0x42, 0x01,
};
constexpr uint8_t kSig_PrimSetCastShadow[] = {
    0x44, 0x0F, 0xB6, 0x81, 0x0B, 0x02, 0x00, 0x00, 0x41, 0x0F, 0xB6, 0xC0,
    0xC0, 0xE8, 0x03, 0x24,
};
constexpr uint8_t kSig_SceneSetVisibility[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57,
    0x41, 0x56, 0x48, 0x8D,
};

// Opt-in Deterministic Sector Layout & Native Sector Advance Test Harness RVAs
//   Strictly inactive unless HLLBotFix\autotest_layout.txt or autotest_advance.txt exists!
constexpr uintptr_t kRva_AOffensiveGM_InitSectors          = 0x00A91B60; // GM[4] VTable 0x03379D68 + 0x988
constexpr uintptr_t kRva_VSlot_OffensiveGM_InitSectors     = 0x0337A6F0;
constexpr uintptr_t kRva_AOffensiveGM_CollectDefSectors    = 0x00A8FF30;
constexpr uintptr_t kRva_AWarfareGM_InitSectors            = 0x00A8E810; // GM[3] VTable 0x03379380 + 0x988
constexpr uintptr_t kRva_VSlot_WarfareGM_InitSectors       = 0x03379D08;
constexpr uintptr_t kRva_AWarfareGM_ApplyCustomLayout      = 0x00A8D1E0;
constexpr uintptr_t kRva_AShooterGM_MaybeReverseLayout     = 0x00B2F450;
constexpr uintptr_t kRva_AShooterGS_CaptureSector          = 0x00B5AD80;
constexpr uintptr_t kRva_AShooterGS_UpdateCapturable       = 0x00B5E970;
constexpr uintptr_t kRva_FText_ToString                    = 0x01042730;
constexpr uintptr_t kRva_TArrayFString_Resize              = 0x005CC7F0;
constexpr uintptr_t kRva_TArrayWchar_Resize                = 0x005CC880;

constexpr uint8_t kSig_OffensiveGMInitSectors[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89,
    0x74, 0x24, 0x20, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x70,
};
constexpr uint8_t kSig_OffensiveGMCollectDefSectors[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89,
    0x7C, 0x24, 0x20, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr uint8_t kSig_WarfareGMInitSectors[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57,
    0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xB9, 0x80, 0x02, 0x00,
};
constexpr uint8_t kSig_WarfareGMApplyCustomLayout[] = {
    0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x48, 0x8D, 0x6C,
    0x24, 0xD1, 0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05,
};
constexpr uint8_t kSig_ShooterGMMaybeReverseLayout[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xDA,
    0xFF, 0x90, 0x50, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0xE8, 0x06, 0xAB,
};
constexpr uint8_t kSig_ShooterGSCaptureSector[] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x49, 0x8D, 0x6B, 0xA1, 0x48, 0x81, 0xEC, 0xE0,
    0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xE2, 0x8A, 0x93, 0x03, 0x48, 0x33,
};
constexpr uint8_t kSig_ShooterGSUpdateCapturable[] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0x01, 0x48, 0x8B, 0xF1, 0xFF, 0x90, 0x50, 0x01, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_FTextToString[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x62, 0x6B,
    0xFF, 0xFF, 0x48, 0x8B, 0x0B, 0x48, 0x8B, 0x01, 0x48, 0x83, 0xC4, 0x20,
};
constexpr uint8_t kSig_TArrayFStringResize[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48,
    0x83, 0xEC, 0x20, 0x48, 0x63, 0xDA, 0x41, 0x8B, 0xF0, 0x48, 0x8B, 0xF9,
    0x85, 0xD2, 0x74, 0x1E, 0x48, 0x8B, 0xCB, 0x33, 0xD2, 0x48, 0xC1, 0xE1,
    0x04, 0xE8, 0x06, 0x41,
};
constexpr uint8_t kSig_TArrayWcharResize[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48,
    0x83, 0xEC, 0x20, 0x48, 0x63, 0xDA, 0x41, 0x8B, 0xF0, 0x48, 0x8B, 0xF9,
    0x85, 0xD2, 0x74, 0x1C, 0x48, 0x8B, 0xCB, 0x33, 0xD2, 0x48, 0x03, 0xC9,
    0xE8, 0x77, 0x40, 0xA3,
};

// Issue #1: Binary-verified UE 4.25 GUObjectArray RVAs (verified via FWeakObjectPtr::Get 0x012D4130 &
// UObjectBaseUtility::AddToRoot 0x012B157B..0x012B16B8 -> EInternalObjectFlags::RootSet = bit 30 = 0x40000000).
constexpr uintptr_t kRva_GUObjectArray_Objects           = 0x0460F740;
constexpr uintptr_t kRva_GUObjectArray_NumElements       = 0x0460F754;
constexpr uintptr_t kRva_WeakPtrGet_NumElementsCmp       = 0x012D413F;
constexpr uintptr_t kRva_WeakPtrGet_ObjectsMov           = 0x012D416E;
constexpr uint8_t kSig_WeakPtrGet_NumElementsCmp[]       = { 0x3B, 0x0D, 0x0F, 0xB6, 0x33, 0x03, 0x7D, 0x4E };
constexpr uint8_t kSig_WeakPtrGet_ObjectsMov[]           = { 0x48, 0x8B, 0x05, 0xCB, 0xB5, 0x33, 0x03, 0x4A };

// Issue #4: Vanilla Match Countdown, Overtime, Win/Loss & PostMatch Stage RVAs (Pure VTable +0x920 DefaultTimer Hook)
constexpr uintptr_t kRva_AShooterGM_DefaultTimer            = 0x00B31090;
constexpr uintptr_t kRva_AShooterGM_DefaultTimer_ListenSkip = 0x00B31145;
constexpr uintptr_t kRva_AOffensiveGM_DefaultTimer          = 0x00A8FEA0;
constexpr uintptr_t kRva_AMultiObjGM_DefaultTimer           = 0x00A7E230;
constexpr uintptr_t kRva_AConquestGM_DefaultTimer           = 0x00A7CFD0;
constexpr uintptr_t kRva_AShooterGS_OnRep_RemainingTime     = 0x00B569F0;
constexpr uintptr_t kRva_AShooterGM_TickPostMatchStages     = 0x00B40440;
constexpr uintptr_t kRva_AShooterGS_CheckMidMatchDrop       = 0x00B55180;
constexpr uintptr_t kRva_AShooterGS_AddMunitions            = 0x00B56160;
constexpr uintptr_t kRva_AShooterGS_AddManpower             = 0x00B561B0;
constexpr uintptr_t kRva_AShooterGS_AddFuel                 = 0x00B562C0;
constexpr uintptr_t kRva_MatchState_WaitingToStart          = 0x047320A0;
constexpr uintptr_t kRva_MatchState_InProgress              = 0x047320A8;
constexpr uintptr_t kRva_MatchState_WaitingPostMatch        = 0x047320B0;

// 9 active GameMode VTable +0x920 (DefaultTimer) slots (skipping GM[7] Practice 0x033980E8 -> 0x005BC410)
constexpr uintptr_t kRva_VSlots_GMDefaultTimer_Base[] = {
    0x03377550, 0x03377F38, 0x03378920, 0x03379CA0, 0x0337B4B8, 0x03392B30,
};
constexpr uintptr_t kRva_VSlot_GMDefaultTimer_Offensive = 0x0337A688;
constexpr uintptr_t kRva_VSlot_GMDefaultTimer_MultiObj  = 0x03545910;
constexpr uintptr_t kRva_VSlot_GMDefaultTimer_Conquest  = 0x03546300;

constexpr uint8_t kSig_GMDefaultTimerBase[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0xB9, 0x80, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xFF, 0x0F,
};
constexpr uint8_t kSig_GMDefaultTimerListenSkip[] = {
    0x48, 0x8B, 0xCB, 0xE8, 0xC3, 0x0D, 0x7D, 0x01, 0x83, 0xF8, 0x02, 0x0F,
    0x84, 0xC0, 0x01, 0x00, 0x00,
};
constexpr uint8_t kSig_GMDefaultTimerOff[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x32, 0xF8,
    0xFF, 0xFF, 0x48, 0x8B, 0xCB, 0x48, 0x83, 0xC4, 0x20, 0x5B, 0xE9, 0xD5,
};
constexpr uint8_t kSig_GMDefaultTimerMultiObj[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0x99, 0x80, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xF9, 0x48, 0x85, 0xDB, 0x0F,
};
constexpr uint8_t kSig_GMDefaultTimerConquest[] = {
    0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0xF1, 0xE8, 0x4E, 0x12, 0x00, 0x00, 0x48, 0x8B, 0xAE, 0x80, 0x02, 0x00,
};
constexpr uint8_t kSig_GSOnRepRemainingTime[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xF9,
    0xFF, 0x90, 0x50, 0x01, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x45, 0x48,
};
constexpr uint8_t kSig_GMTickPostMatchStages[] = {
    0x40, 0x56, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x81,
    0xC0, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xF1, 0x48, 0x3B, 0x05, 0x56, 0x1C,
};
constexpr uint8_t kSig_GSCheckMidMatchDrop[] = {
    0x4C, 0x8B, 0x81, 0x60, 0x03, 0x00, 0x00, 0x4D, 0x85, 0xC0, 0x74, 0x5F,
    0x41, 0x8B, 0x48, 0x0C, 0x3B, 0x0D, 0xBE, 0xA5, 0xAB, 0x03, 0x7D, 0x38,
};
constexpr uint8_t kSig_GSAddMunitions[] = {
    0x48, 0x83, 0xEC, 0x38, 0x45, 0x0F, 0xB6, 0xD1, 0x45, 0x8B, 0xC8, 0x44,
    0x0F, 0xB6, 0xC2, 0x84, 0xD2, 0x74, 0x32, 0x41, 0x80, 0xF8, 0x01, 0xBA,
};
constexpr uint8_t kSig_GSAddManpower[] = {
    0x48, 0x83, 0xEC, 0x28, 0x45, 0x8B, 0xD8, 0x84, 0xD2, 0x0F, 0x84, 0xFB,
    0x00, 0x00, 0x00, 0x80, 0xFA, 0x01, 0xB8, 0x90, 0x03, 0x00, 0x00, 0x41,
};
constexpr uint8_t kSig_GSAddFuel[] = {
    0x48, 0x83, 0xEC, 0x38, 0x45, 0x0F, 0xB6, 0xD1, 0x45, 0x8B, 0xC8, 0x44,
    0x0F, 0xB6, 0xC2, 0x84, 0xD2, 0x74, 0x32, 0x41, 0x80, 0xF8, 0x01, 0xBA,
};

// R18 Item 3: 4-Layer Zero-Flicker Non-MG / Binoculars Mount Prompt Fix RVAs & VTable slots
constexpr uintptr_t kRva_UHLLUseContext_MountWeapon_Update    = 0x00D1CAF0;
constexpr uintptr_t kRva_VSlot_MountWeaponWidget_Update       = 0x034001F0; // VT 0x033FFD80 + 0x470
constexpr uintptr_t kRva_VSlot_MountWeaponWidget_SetVis       = 0x033FFFF0; // VT 0x033FFD80 + 0x270 -> UWidget::SetVisibility
constexpr uintptr_t kRva_UHLLUseContextContainer_NativeTick   = 0x00D26D40;
constexpr uintptr_t kRva_VSlot_UseContextContainer_NativeTick = 0x03403888; // VT 0x03403560 + 0x328
constexpr uintptr_t kRva_VSlot_AShooterCharacter_Tick         = 0x033B18B0; // VT 0x033B1460 + 0x450 -> 0x00BED030 (separate from AShooterBot)
constexpr uintptr_t kRva_UserWidget_GetOwningPlayerPawn       = 0x020EE440;
constexpr uintptr_t kRva_Widget_SetVisibility                 = 0x0212B8E0;
constexpr uintptr_t kRva_AShooterWeapon_Dispenser_StaticClass = 0x00F7DE30;

constexpr uint8_t kSig_MountWeaponWidgetUpdate[] = {
    0x40, 0x55, 0x53, 0x41, 0x55, 0x48, 0x8D, 0xAC, 0x24, 0x90, 0xFD, 0xFF,
    0xFF, 0x48, 0x81, 0xEC,
};
constexpr uint8_t kSig_UseContextContainerNativeTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x29, 0x74, 0x24, 0x30, 0x48,
    0x8B, 0xD9, 0x0F, 0x28,
};
constexpr uint8_t kSig_UserWidgetGetOwningPlayerPawn[] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x01, 0xFF, 0x90, 0x88, 0x02, 0x00,
    0x00, 0x48, 0x85, 0xC0,
};
constexpr uint8_t kSig_WidgetSetVisibility[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0xB6, 0xDA, 0x48, 0x8D, 0x54,
    0x24, 0x20, 0x88, 0x99,
};
constexpr uint8_t kSig_DispenserWeaponStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B,
    0x05, 0xF7, 0xF8, 0x55,
};

// Cosmetic-Swap / Parallel-Anim Double-Buffer Crash Fix (HLL-Win64-Shipping + 0x024A1732 NULL+0x200 AV)
//   UE4.27 bug: CompleteParallelAnimationEvaluation(false / mismatch) skips SwapEvaluationContextWithComponent,
//   leaving CST[CurrentEditable] = {NULL, 0}. AllocateTransformData only checks CST[CurrentRead].Num() ==
//   RefSkeleton.Num() and skips reallocating CST[1-CurrentRead]; FlipEditableSpaceBases then promotes the
//   NULL buffer to CurrentRead, crashing slave GetBoneTransform (e.g. HeadMesh during HLLCosmeticCharacter::SetUniformMesh).
constexpr uintptr_t kRva_TaskGraph_Get                         = 0x00FA7FF0;
constexpr uintptr_t kRva_TaskGraph_WaitUntilTaskCompletes      = 0x005CDCC0;
constexpr uintptr_t kRva_USkelMeshComp_SetSkeletalMesh         = 0x0248B770;
constexpr uintptr_t kRva_USkelMeshComp_AllocateTransformData   = 0x024733C0;
constexpr uintptr_t kRva_USkelMeshComp_CompleteParallelAnim    = 0x024786B0;
constexpr uintptr_t kRva_VTables_USkelMeshComp[]               = {
    0x033A4E90, 0x03482518, 0x035BF848, 0x03A45C38,
};
constexpr uintptr_t kRva_VSlots_SkelMesh_SetSkeletalMesh[]     = {
    0x033A5738, 0x03482DC0, 0x035C00F0, 0x03A464E0, // +0x8A8
};
constexpr uintptr_t kRva_VSlots_SkelMesh_AllocateTransform[]   = {
    0x033A57B0, 0x03482E38, 0x035C0168, 0x03A46558, // +0x920
};
constexpr uintptr_t kRva_VSlots_SkelMesh_CompleteParallel[]    = {
    0x033A5860, 0x03482EE8, 0x035C0218, 0x03A46608, // +0x9D0
};

constexpr uint8_t kSig_TaskGraphGet[] = {
    0x48, 0x8B, 0x05, 0x39, 0x25, 0x54, 0x03, 0xC3,
};
constexpr uint8_t kSig_TaskGraphWait[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B,
};
constexpr uint8_t kSig_SkelSetSkeletalMesh[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x48,
};
constexpr uint8_t kSig_SkelAllocateTransform[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x22, 0x40,
};
constexpr uint8_t kSig_SkelCompleteParallelAnim[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48,
};

// R20 Issue #1 (Tank Gunner Optic Pitch Black Safeguard) & Issue #4 (All-Role Loadout Unlock) RVAs
//   Binary-verified in HLL-Win64-Shipping.exe (UE 4.25 Shipping, 76,779,008 bytes):
//   - UHLLTeamLoadouts (PropertySize=0x148) holds 17 contiguous TArray<FLoadout> at +0x38..+0x138
//     (role 0..16, role 13 = ArmyCommander at +0x108; sizeof(FLoadout)=0xC0).
//     Inside FLoadout: +0xA1 = ELoadoutAvailability (0=LA_Always, 1=LA_Unlockable, 2=LA_Disabled),
//     +0xA2 = LevelRequirement (Career), +0xA3 = RoleLevelRequirement.
//     FLoadout::IsUnlockedForPlayer (0x00BA70A0) returns true immediately at 0x00BA7246..0x00BA724C
//     when +0xA1 == 0, unlocking all loadouts natively in both UHLLUI_LoadoutSelector (0x00C91E76)
//     and server ValidateLoadout (0x009FE24F -> 0x00BA7490).
//   - APlayerController::PlayerCameraManager (+0x2B8) -> APlayerCameraManager (VT 0x03ADF358):
//     FadeAmount=+0x25C, FadeAlpha=(+0x265C,+0x2660), FadeTime=+0x2664, FadeTimeRemaining=+0x2668,
//     FadeFlags=+0x2710 (bit 2=bEnableFading, bit 3=bFadeAudio, bit 11=bHoldFadeWhenFinished, bit 12=bActiveFadeTimer).
//     AShooterPlayerCameraManager::bSeatTransitionBlackout = +0x2D38 bit 0 (set by 0x00BFE1A0 via
//     SetManualCameraFade(1.0f, Black) on any seat transition desync; cleared by 0x00BFD6B0).
constexpr uintptr_t kRva_UHLLTeamLoadouts_StaticClass            = 0x00EDEBF0;
constexpr uintptr_t kRva_FLoadout_IsUnlockedForPlayer            = 0x00BA70A0;
constexpr uintptr_t kRva_UHLLTeamLoadouts_GetRoleLoadouts        = 0x00BA75E0;
constexpr uintptr_t kRva_ATankSeatBase_StaticClass               = 0x00F8ABD0;
constexpr uintptr_t kRva_ATankGunnerSeat_StaticClass             = 0x00F8A780;
constexpr uintptr_t kRva_ATankCommanderSeat_StaticClass          = 0x00F8A200;
constexpr uintptr_t kRva_ATankDriverSeat_StaticClass             = 0x00F8A420;
constexpr uintptr_t kRva_UTankGunnerSeatUI_StaticClass           = 0x00F8A980;
constexpr uintptr_t kRva_UHLLScopeWidget_StaticClass             = 0x00EFB8E0;
constexpr uintptr_t kRva_APlayerCameraManager_StaticClass        = 0x02AD2C10;
constexpr uintptr_t kRva_AShooterPlayerCameraManager_StaticClass = 0x00F69230;
constexpr uintptr_t kRva_APlayerCameraManager_StartCameraFade    = 0x027C65A0;
constexpr uintptr_t kRva_APlayerCameraManager_StopCameraFade     = 0x027C6F00;
constexpr uintptr_t kRva_APlayerCameraManager_SetManualFade      = 0x027C4370;
constexpr uintptr_t kRva_AShooterPCM_ClearSeatBlackout           = 0x00BFD6B0;
constexpr uintptr_t kRva_AShooterPCM_SetSeatBlackout             = 0x00BFE1A0;

constexpr uint8_t kSig_TeamLoadoutsStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0x08, 0x5F,
};
constexpr uint8_t kSig_FLoadoutIsUnlocked[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56,
};
constexpr uint8_t kSig_TeamLoadoutsGetRoleLoadouts[] = {
    0x0F, 0xB6, 0xC2, 0xFF, 0xC8, 0x83, 0xF8, 0x0F, 0x0F, 0x87, 0x8A, 0x00, 0x00, 0x00, 0x4C, 0x8D,
};
constexpr uint8_t kSig_TankSeatBaseStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x8F, 0x44, 0x55,
};
constexpr uint8_t kSig_TankGunnerSeatStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0x48, 0x55,
};
constexpr uint8_t kSig_TankCommanderSeatStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xCF, 0x4C, 0x55,
};
constexpr uint8_t kSig_TankDriverSeatStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x5F, 0x4B, 0x55,
};
constexpr uint8_t kSig_TankGunnerSeatUIStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xB7, 0x46, 0x55,
};
constexpr uint8_t kSig_HLLScopeWidgetStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x07, 0x65, 0x5D,
};
constexpr uint8_t kSig_PlayerCameraMgrStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x3F, 0xAC, 0xC8,
};
constexpr uint8_t kSig_ShooterPlayerCameraMgrStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x2F, 0x2A, 0x57,
};
constexpr uint8_t kSig_PCMStartCameraFade[] = {
    0x48, 0x8B, 0x44, 0x24, 0x28, 0x0F, 0xB6, 0x54, 0x24, 0x30, 0xC1, 0xE2, 0x03, 0xF3, 0x0F, 0x11,
};
constexpr uint8_t kSig_PCMStopCameraFade[] = {
    0x8B, 0x91, 0x10, 0x27, 0x00, 0x00, 0xF6, 0xC2, 0x04, 0x74, 0x1F, 0x8B, 0x81, 0x60, 0x26, 0x00,
};
constexpr uint8_t kSig_PCMSetManualFade[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0x10, 0x27, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0x41,
};
constexpr uint8_t kSig_ShooterPCMClearBlackout[] = {
    0x48, 0x83, 0xEC, 0x58, 0x0F, 0xB6, 0x81, 0x38, 0x2D, 0x00, 0x00, 0xA8, 0x01, 0x74, 0x59, 0x24,
};
constexpr uint8_t kSig_ShooterPCMSetBlackout[] = {
    0x48, 0x83, 0xEC, 0x38, 0x0F, 0xB6, 0x81, 0x38, 0x2D, 0x00, 0x00, 0xA8, 0x01, 0x75, 0x2E, 0xF3,
};

// R22 Item 2: 1-second vehicle engine ignition across ALL drivable vehicles (tanks, SPGs,
//   recon vehicles, halftracks, supply/transport trucks, jeeps) on ListenServer.
//   ABaseTank::GetEngineWarmupDuration (0x00DE8330) reads float +0x348 (ctor default 5.0f @ 0x00DE5930).
//   ABaseVehicle::GetEngineWarmupDuration (0x00DEDCF0) reads float +0x2F0 (ctor default 1.0f @ 0x00DED2EF,
//   overridden to 3..6s in Blueprints). Both ATankDriverSeat::OnStartEnginePressed (0x00C235FF -> seat+0x9F0
//   timer -> EngineProgressWheel 0x00C22E50) and AVehicleDriverSeat::OnStartEnginePressed (0x00C26E3C ->
//   seat+0x9E8 timer -> EngineProgressWheel 0x00C26910), plus throttle unlock & IsEngineWarmedUp, read this
//   single field directly; EngineShutdownDuration (+0x34C/+0x2F4) and EngineSoundFadeInTime (+0x350/+0x328)
//   remain completely untouched.
constexpr uintptr_t kRva_ABaseTank_BeginPlay            = 0x00DE6120;
constexpr uintptr_t kRva_ABaseTank_GetWarmup            = 0x00DE8330;
constexpr uintptr_t kRva_ASPG_Tick                      = 0x00DF7890;
constexpr uintptr_t kRva_ABaseVehicle_BeginPlay         = 0x00DED680;
constexpr uintptr_t kRva_ABaseVehicle_GetWarmup         = 0x00DEDCF0;
constexpr uintptr_t kRva_WheeledSub1_BeginPlay          = 0x00DE3F60;
constexpr uintptr_t kRva_WheeledSub2_BeginPlay          = 0x00DEC110;
constexpr uintptr_t kRva_Halftrack_BeginPlay            = 0x00DE2910;
constexpr uintptr_t kRva_Halftrack_Tick                 = 0x00DE30C0;
constexpr uintptr_t kOff_BaseTank_EngineWarmup          = 0x348;
constexpr uintptr_t kOff_BaseVehicle_EngineWarmup       = 0x2F0;
constexpr float     kVehEngineIgnitionCapSec            = 1.0f;

constexpr uintptr_t kRva_VSlots_BaseTank_BeginPlay[] = {
    0x03425090, 0x03427EF8, 0x034292D8, 0x03429D38, 0x0342A718,
};
constexpr uintptr_t kRva_VSlot_SPG_Tick                 = 0x03429400; // 0x03428FB0 + 0x450
constexpr uintptr_t kRva_VSlot_BaseVehicle_BeginPlay    = 0x03425FE0; // 0x03425CB8 + 0x328
constexpr uintptr_t kRva_VSlot_WheeledSub1_BeginPlay    = 0x03422FB8; // 0x03422C90 + 0x328
constexpr uintptr_t kRva_VSlot_WheeledSub2_BeginPlay    = 0x034244A8; // 0x03424180 + 0x328
constexpr uintptr_t kRva_VSlots_Halftrack_BeginPlay[]   = { 0x034239B0, 0x034288D0 };
constexpr uintptr_t kRva_VSlots_Halftrack_Tick[]        = { 0x03423AD8, 0x034289F8 };

constexpr uint8_t kSig_BaseTankBeginPlay[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x48, 0x8D, 0x68, 0x98, 0x48, 0x81, 0xEC, 0x60, 0x01, 0x00, 0x00, 0x48,
};
constexpr uint8_t kSig_BaseTankGetWarmup[] = {
    0xF3, 0x0F, 0x10, 0x81, 0x48, 0x03, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
};
constexpr uint8_t kSig_SPGTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0x14, 0x07, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9,
};
constexpr uint8_t kSig_BaseVehicleBeginPlay[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xE8, 0x4E, 0xD4,
};
constexpr uint8_t kSig_BaseVehicleGetWarmup[] = {
    0xF3, 0x0F, 0x10, 0x81, 0xF0, 0x02, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
};
constexpr uint8_t kSig_WheeledSub1BeginPlay[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x12, 0x97, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_WheeledSub2BeginPlay[] = {
    0xE9, 0x6B, 0x15, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
};
constexpr uint8_t kSig_HalftrackBeginPlay[] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0xE8, 0xEF, 0x97, 0x00,
};
constexpr uint8_t kSig_HalftrackTick[] = {
    0x40, 0x55, 0x56, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0xF1, 0xE8, 0x11, 0x97, 0x00, 0x00, 0x48,
};

// R22 Item 6 / R23 Item 5: Configurable Max Simultaneous Commander Strikes (CmdMaxStrikes 1..50, default 5)
//   Pre-allocates kMaxCmdStrikesAlloc (50) slots in BeginPlay across ALL 4 offensive strike classes:
//     - AHLLCommanderAbility_DropperPlane (Bombing Run / Supply / Airhead, VT 0x033A7608)
//     - AHLLAbility_ProjectileStrike      (Artillery / Katyusha Barrage, VT 0x0339E218, native multi-placement)
//     - AHLLCommanderAbility_DiveBomber   (Precision Strike, VT 0x0339CC08)
//     - AHLLCommanderAbility_StrafingRun  (Strafing Run, VT 0x033A0E00)
//   Live-updates both MaxPlacementsInSingleUse (+0x373) and PlacementData.Num (+0x368, read by
//   TryPlaceAtMapPos 0x00B8D590) safely when inactive, and executes all valid placed targets on
//   DropperPlane::OnDrop, DiveBomber::Tick (via native DropBomb 0x00B7C730), and StrafingRun::Tick
//   (via native FireBullet 0x00B841D0).
constexpr int       kMaxCmdStrikesAlloc                 = 50;
constexpr uintptr_t kRva_DiveBomber_Tick                = 0x00B7CAB0;
constexpr uintptr_t kRva_DiveBomber_DropBomb            = 0x00B7C730;
constexpr uintptr_t kRva_StrafingRun_Tick               = 0x00B854E0;
constexpr uintptr_t kRva_StrafingRun_FireBullet         = 0x00B841D0;
constexpr uintptr_t kRva_VSlot_DiveBomber_BeginPlay     = 0x0339CF30; // 0x0339CC08 + 0x328
constexpr uintptr_t kRva_VSlot_DiveBomber_Tick          = 0x0339D058; // 0x0339CC08 + 0x450
constexpr uintptr_t kRva_VSlot_StrafingRun_BeginPlay    = 0x033A1128; // 0x033A0E00 + 0x328
constexpr uintptr_t kRva_VSlot_StrafingRun_Tick         = 0x033A1250; // 0x033A0E00 + 0x450

constexpr uint8_t kSig_DiveBomberTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20, 0x48, 0x8B, 0xD9, 0x0F, 0x28,
};
constexpr uint8_t kSig_DiveBomberDropBomb[] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x41, 0x57, 0x49, 0x8D, 0x6B, 0xA1, 0x48, 0x81, 0xEC, 0xA0, 0x00,
};
constexpr uint8_t kSig_StrafingRunTick[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x29, 0x74, 0x24, 0x30, 0x48, 0x8B, 0xD9, 0x0F, 0x28,
};
constexpr uint8_t kSig_StrafingRunFireBullet[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x78, 0x18, 0x55, 0x48, 0x8D, 0xA8, 0x28,
};

// Reqs 3, 4b, 5: PlayerTankGod (Tank+Recon), AllowBombTankDestroyGR (Garrison TakeDamage), TankAmmo (Cannon Fire/Reload)
constexpr uintptr_t kRva_ABaseTank_StaticClass             = 0x00E98AD0;
constexpr uintptr_t kRva_ABaseReconVehicle_StaticClass     = 0x00E986E0;
constexpr uintptr_t kRva_AGarrison_StaticClass             = 0x00EB3050;
constexpr uintptr_t kRva_AHLLHowitzerShell_StaticClass     = 0x00EDB980;
constexpr uintptr_t kRva_ASpgProjectile_StaticClass        = 0x00F4BE20;
constexpr uintptr_t kRva_ArmourWeapProj_StaticClass        = 0x00EC2300;
constexpr uintptr_t kRva_ArmourWeapMountedHow_StaticClass  = 0x00EC1DE0;
constexpr uintptr_t kRva_UShooterDamageType_StaticClass    = 0x00F58FA0;

constexpr uintptr_t kRva_ABaseWheeledVehicle_TakeDamage    = 0x00DEF7C0;
constexpr uintptr_t kRva_VSlots_WheeledVehicle_TakeDamage[] = {
    0x03423218, 0x03423C10, 0x03424708, 0x03426240, 0x03428B30,
};

constexpr uintptr_t kRva_AHLLDynamicSpawn_TakeDamage       = 0x00A0F320;
constexpr uintptr_t kRva_VSlots_DynamicSpawn_TakeDamage[]  = {
    0x0335D588, 0x0335E998, 0x0335F3D8, 0x03361298, 0x03361AB0, 0x033627C0, 0x033A45E8,
};

constexpr uintptr_t kRva_ArmourWeapProj_FireWeapon         = 0x00DDF690;
constexpr uintptr_t kRva_VSlot_ArmourWeapProj_FireWeapon   = 0x03421D50; // VT 0x03421700 + 0x650
constexpr uintptr_t kRva_ArmourWeapMountedHow_FireWeapon   = 0x00DDDF20;
constexpr uintptr_t kRva_VSlot_ArmourWeapMountedHow_Fire   = 0x03420F98; // VT 0x03420948 + 0x650
constexpr uintptr_t kRva_AmmoMgr_FinishLoad                = 0x00DDA8C0;
constexpr uintptr_t kRva_ArmourWeap_OnLoadDone             = 0x00DD72E0;

constexpr uint8_t kSig_ABaseTankStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x15, 0x63,
};
constexpr uint8_t kSig_ABaseReconStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0x17, 0x63,
};
constexpr uint8_t kSig_AGarrisonStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x8E, 0x61,
};
constexpr uint8_t kSig_AHowitzerShellStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0x36, 0x5F,
};
constexpr uint8_t kSig_ASpgProjStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0xD9, 0x58,
};
constexpr uint8_t kSig_ArmourWeapProjStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xB1, 0x60,
};
constexpr uint8_t kSig_ArmourWeapMountedHowStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x8F, 0xB5, 0x60,
};
constexpr uint8_t kSig_UShooterDmgTypeStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0x18, 0x58,
};
constexpr uint8_t kSig_WheeledVehTakeDamage[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0xF3,
};
constexpr uint8_t kSig_DynSpawnTakeDamage[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0xF3,
};
constexpr uint8_t kSig_ArmourWeapProjFire[] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x0F, 0x29, 0xB4, 0x24, 0x90, 0x00, 0x00,
};
constexpr uint8_t kSig_ArmourWeapMountedHowFire[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x48, 0x89, 0x78, 0x20, 0x55,
};
constexpr uint8_t kSig_AmmoMgrFinishLoad[] = {
    0x0F, 0xB6, 0x41, 0x1A, 0x4C, 0x8B, 0xC1, 0xA8, 0x01, 0x74, 0x49, 0x44, 0x0F, 0xB6, 0x51, 0x18,
};
constexpr uint8_t kSig_ArmourWeapOnLoadDone[] = {
    0x48, 0x8B, 0xC4, 0x56, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58,
};

// Phase 2 Reqs 2, 3, 5: FreeTeamSwitch, InstantFreeBuild, FreeSatchelPlace
constexpr uintptr_t kRva_SPC_ServerSetTeam                 = 0x00C0FF60;
constexpr uintptr_t kRva_VSlot_SPC_ServerSetTeam           = 0x033B6C50; // VT 0x033B5A78 + 0x11D8
constexpr uintptr_t kRva_AShooterPS_SetTeam                = 0x00B6CD30;

constexpr uintptr_t kRva_UHLLUpgradeData_StaticClass       = 0x00F16540;
constexpr uintptr_t kRva_AShooterWeapon_Hammer_StaticClass = 0x00F7F880;
// Native Practice-Range / Admin Observer Free-Camera (AShooterPlayerController::ToggleAdminCam)
constexpr uintptr_t kRva_SPC_ToggleAdminCam                    = 0x00C15E20; // Epic 0x00C16AA0
constexpr uintptr_t kRva_SPC_CanPlayerUseAdminCamera           = 0x00C091D0; // Epic 0x00C09E50
constexpr uintptr_t kRva_SPC_IsDeploymentScreenVisible         = 0x00C09F50; // Epic 0x00C0ABD0
constexpr uintptr_t kRva_SPC_OnRep_AdminCamera                 = 0x00C0C6F0; // Epic 0x00C0D370
constexpr uintptr_t kRva_HUD_HideDeploymentScreen              = 0x00D87EE0; // Epic 0x00D87580
constexpr uintptr_t kRva_HUD_ShowDeploymentScreen              = 0x00D8AD10; // Epic 0x00D8A3B0
// FHLLRconLog::LogAdminCamera(PlayerState*, bool bEntered) (Steam 0x00B08090 / Epic 0x00B080A0):
// Called by LeaveAdminCamera (0x00C0A370, triggered on UnPossess/LeaveServer/Quit/Death) and
// Server_AdminCamera_Implementation (0x00C086C0, triggered by remote LAN clients). On ListenServer,
// the DedicatedServer-only RconLog singleton (0x044B7EA8) is NULL, so LogAdminCamera passes RCX=NULL
// to EnterCriticalSection and crashes (AV writing 0x00000008). Patching entry to `ret` (0xC3) eliminates
// all OBS exit/death/client-toggle crashes cleanly on both Steam & Epic.
constexpr uintptr_t kRva_RconLog_LogAdminCam                   = 0x00B08090; // Epic 0x00B080A0
constexpr uint8_t   kSig_RconLogAdminCam[16] = {
    0x44, 0x88, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55
};
constexpr uint8_t   kSig_SPCToggleAdminCam[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57
};

// Instant Vehicle Repair (Blowtorch AShooterWeapon_Repair + Repair Station AHLLRepairStation + native RepairComponent)
constexpr uintptr_t kRva_ArmourHealth_RepairComponent          = 0x00DBB580; // Epic 0x00DBAC10
constexpr uintptr_t kRva_UHLLArmourHealthComponent_StaticClass = 0x00EBCA70; // Epic 0x00EBBFB0
constexpr uintptr_t kRva_AHLLRepairStation_StaticClass         = 0x00EF7950; // Epic 0x00EF6E90
constexpr uintptr_t kRva_AShooterWeapon_Repair_StaticClass     = 0x00F82CF0; // Epic 0x00F820A0
constexpr uint8_t   kSig_ArmourHealthRepairComponent[16] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48
};
constexpr uintptr_t kRva_VSlot_DispenserBase_BeginPlay     = 0x0342F328; // VT 0x0342F000 + 0x328 (Mines/Crates/Base)
constexpr uintptr_t kRva_VTable_DispenserNode              = 0x03431A08;

constexpr uintptr_t kRva_Dispenser_UpdatePlacement         = 0x00E1A360;
constexpr uintptr_t kRva_Dispenser_ApplyPlacement          = 0x00E19EA0;
constexpr uintptr_t kRva_DispenserSlot638_DynSpawn         = 0x00E1DAC0;
constexpr uintptr_t kRva_DispenserSlot638_StructBase       = 0x00E23170;
constexpr uintptr_t kRva_DispenserSlot638_Node             = 0x00E1FE10;
constexpr uintptr_t kRva_DispenserSlot638_Sub6             = 0x00E21050;
constexpr uintptr_t kRva_DispenserSlot638_SupplyOnly       = 0x00E23230;

constexpr uintptr_t kRva_VSlots_Dispenser638_DynSpawn[]    = { 0x03430240, 0x03431268, 0x03431998, 0x03432818 };
constexpr uintptr_t kRva_VSlots_Dispenser638_StructBase[]  = { 0x03430900, 0x03434488, 0x034B99F8 };
constexpr uintptr_t kRva_VSlot_Dispenser638_Node           = 0x03432040;
constexpr uintptr_t kRva_VSlot_Dispenser638_Sub6           = 0x03432EC0;
constexpr uintptr_t kRva_VSlot_Dispenser638_SupplyOnly     = 0x03433DF0;

constexpr uintptr_t kRva_VSlot_TimedSatchel_Slot630        = 0x03433648; // VT 0x03433018 + 0x630
constexpr uintptr_t kRva_VSlot_TimedSatchel_Slot638        = 0x03433650; // VT 0x03433018 + 0x638
constexpr uintptr_t kRva_MID_SetScalarParam                = 0x0267F430;
constexpr uintptr_t kRva_Name_GhostValidLoc                = 0x044C6C30;
constexpr uintptr_t kRva_Name_GhostCanPlace                = 0x044C6C38;
constexpr uintptr_t kRva_Name_GhostIsAttached              = 0x044C6C40;

constexpr uint8_t kSig_SPCServerSetTeam[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x99, 0x28, 0x02, 0x00,
};
constexpr uint8_t kSig_PSSetTeam[] = {
    0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xF0, 0x00, 0x00, 0x00,
};
constexpr uint8_t kSig_UHLLUpgradeDataStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0xD3, 0x5B,
};
constexpr uint8_t kSig_HammerWeaponStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0xE1, 0x55,
};
constexpr uint8_t kSig_DispenserUpdatePlacement[] = {
    0x40, 0x55, 0x53, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0x90, 0xFC, 0xFF, 0xFF,
};
constexpr uint8_t kSig_DispenserApplyPlacement[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr uint8_t kSig_Dispenser638DynSpawn[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x89, 0xBC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_Dispenser638StructBase[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xB2, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_Dispenser638Node[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20, 0x48,
};
constexpr uint8_t kSig_Dispenser638Sub6[] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x89, 0x5C, 0x24, 0x50, 0x48, 0x8B, 0xF1, 0x48, 0x89,
};
constexpr uint8_t kSig_Dispenser638SupplyOnly[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x4C, 0x89, 0x74, 0x24, 0x68, 0x48, 0x8B, 0xD9, 0x4C, 0x8B,
};
constexpr uint8_t kSig_MidSetScalarParam[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0x54, 0x24, 0x20, 0x48, 0x8D, 0x54, 0x24, 0x20, 0xC6, 0x44,
};

// Native HLL Water Volume & Ground Trace RVAs (verified on BOTH Steam & Epic binaries)
//   - AHLLWaterVolume::WaterVolume (+0x270 = UBoxComponent*, BoxExtent at +0x410),
//     SurfacePlane (+0x280 = UStaticMeshComponent*, world Z at +0x1D8),
//     APhysicsVolume::bWaterVolume (+0x264 bit 0), BrushComponent (+0x238),
//     USceneComponent::Bounds (+0x100 Origin, +0x10C BoxExtent), ComponentToWorld (+0x1C0).
constexpr uintptr_t kRva_AHLLWaterVolume_ContainsPoint         = 0x00A17F60;
constexpr uintptr_t kRva_AHLLWaterVolume_FindWaterVolume       = 0x00A18360;
constexpr uintptr_t kRva_AHLLWaterVolume_GetWaterDepth         = 0x00A185E0;
constexpr uintptr_t kRva_AHLLWaterVolume_GetWaterPlaneHeightWS = 0x00A18650;
constexpr uintptr_t kRva_AHLLWaterVolume_StaticClass           = 0x00F1F9A0;
constexpr uintptr_t kRva_APhysicsVolume_StaticClass            = 0x02ACE410;
constexpr uintptr_t kRva_UWorld_LineTraceSingleByChannel       = 0x024096B0;
constexpr uintptr_t kRva_CollisionDefaultRespParam             = 0x0472C160;

constexpr uint8_t kSig_WaterContainsPoint[] = {
    0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0x89, 0x70, 0x02, 0x00, 0x00, 0x4C, 0x8D, 0x4C, 0x24, 0x20,
};
constexpr uint8_t kSig_WaterFindVolume[] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr uint8_t kSig_WaterGetDepth[] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x81, 0x80, 0x02, 0x00, 0x00, 0x0F, 0x28, 0xE1, 0x0F, 0x10,
};
constexpr uint8_t kSig_WaterGetPlaneHeightWS[] = {
    0x48, 0x8B, 0x81, 0x80, 0x02, 0x00, 0x00, 0xF3, 0x0F, 0x10, 0x80, 0xD8, 0x01, 0x00, 0x00, 0xC3,
};
constexpr uint8_t kSig_WaterVolumeStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x87, 0x4D, 0x5B,
};
constexpr uint8_t kSig_PhysicsVolumeStaticClass[] = {
    0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0xEF, 0xC8,
};
constexpr uint8_t kSig_WorldLineTraceSingle[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x56, 0x57, 0x41, 0x56, 0x48,
};

// ---------------------------------------------------------------------------
// Offline Engagement Bypass (Epic + Offline Steam: zero "Network Error" on Press Any Button, and
// zero splash hang even when 100% offline / Team17 DirectoryService unreachable!)
//   - UDirectoryServiceSetupSubsystem::OnBackendDataRetrieved (Steam 0x00A62290 / Epic 0x00A622A0):
//     NOP `je +0x2F` when bSuccess==false so offline/blocked boot still broadcasts setup-complete & inits EOS!
//   - FClientUserEngagementSubsystemDesktop::CustomTick DirectoryService check (Steam 0x00D97971 / Epic 0x00D97011)
//   - FClientUserEngagementSubsystemDesktop::HandlePreClientTravelModify T17 guard (Steam 0x00D98681 / Epic 0x00D97D21):
//     NOP the two `jle` early-returns when GlobalPlayerID/PlatformID are empty so HandlePreClientTravelModify
//     ALWAYS reaches UEosUserSubsystem::GetLoggedInEosId() and appends `?EosId=<PUID>` to ListenServer travel URLs
//     (fixes Epic fatal assert "Couldn't spawn player: EosId is empty" in AShooterGameMode::InitNewPlayer!).
//   - FClientUserEngagementSubsystemDesktop::SetupXplay (Steam 0x00D99E50 / Epic 0x00D994E0)
//   - FClientUserEngagementSubsystemDesktop::OnXplaySetupFailed (Steam 0x00D995D0 / Epic 0x00D98C80)
// Full Loadout Deploy + All Cosmetics Unlock (Uniforms, Helmets, Heads, Skins, DLCs):
//   - Patch ONLY the 7 exact CALL UHLLFunctionLibrary::IsRunningPlaytest sites inside CosmeticManager &
//     FLoadout (`E8 rel32` -> `B8 01 00 00 00` = `mov eax, 1`), leaving execIsRunningPlaytest (Blueprints),
//     UHLLPlayerAchievements, and UHLLOnlinePlayerStats untouched so startup/splash/EOS boot never alters!
// ---------------------------------------------------------------------------
constexpr uintptr_t kRva_Call_CosmCheckDLC_IsPlaytest        = 0x009FADFD;
constexpr uintptr_t kRva_Call_CosmQueryVis1_IsPlaytest       = 0x009FB3F8;
constexpr uintptr_t kRva_Call_CosmQueryVis2_IsPlaytest       = 0x009FB50D;
constexpr uintptr_t kRva_Call_CosmMetRoleLvl_IsPlaytest      = 0x009FB73A;
constexpr uintptr_t kRva_Call_LoadoutCanUse_IsPlaytest       = 0x00BA71C0;
constexpr uintptr_t kRva_Call_LoadoutMetPlrLvl_IsPlaytest    = 0x00BA7C21;
constexpr uintptr_t kRva_Call_LoadoutMetRoleLvl_IsPlaytest   = 0x00BA7E56;
constexpr uintptr_t kRva_UDirSvcSetup_OnBackendRetrieved     = 0x00A62290;
constexpr uintptr_t kRva_ClientEngage_CustomTick_DirChk      = 0x00D97971;
constexpr uintptr_t kRva_ClientEngage_PreTravel_T17Guard     = 0x00D98681;
constexpr uintptr_t kRva_ClientEngage_OnXplaySetupFailed     = 0x00D995D0;
constexpr uintptr_t kRva_ClientEngage_SetupXplay             = 0x00D99E50;

constexpr uint8_t kSig_CallCosmCheckDLC[] = {
    0xE8, 0xFE, 0xBC, 0x04, 0x00, 0x84, 0xC0, 0x0F, 0x85, 0x7C, 0x05, 0x00, 0x00, 0x65, 0x48, 0x8B,
};
constexpr uint8_t kSig_CallCosmQueryVis1[] = {
    0xE8, 0x03, 0xB7, 0x04, 0x00, 0x44, 0x0F, 0xB6, 0x56, 0x60, 0x84, 0xC0, 0x74, 0x20, 0xB8, 0x02,
};
constexpr uint8_t kSig_CallCosmQueryVis2[] = {
    0xE8, 0xEE, 0xB5, 0x04, 0x00, 0x84, 0xC0, 0x0F, 0x85, 0x56, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x87,
};
constexpr uint8_t kSig_CallCosmMetRoleLvl[] = {
    0xE8, 0xC1, 0xB3, 0x04, 0x00, 0x84, 0xC0, 0x0F, 0x85, 0x61, 0x01, 0x00, 0x00, 0x0F, 0xB6, 0x0B,
};
constexpr uint8_t kSig_CallLoadoutCanUse[] = {
    0xE8, 0x3B, 0xF9, 0xE9, 0xFF, 0x41, 0x0F, 0xB6, 0x8E, 0xA1, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x74,
};
constexpr uint8_t kSig_CallLoadoutMetPlrLvl[] = {
    0xE8, 0xDA, 0xEE, 0xE9, 0xFF, 0x84, 0xC0, 0x74, 0x0A, 0x33, 0xFF, 0x48, 0x89, 0x3B, 0xE9, 0xCB,
};
constexpr uint8_t kSig_CallLoadoutMetRoleLvl[] = {
    0xE8, 0xA5, 0xEC, 0xE9, 0xFF, 0x84, 0xC0, 0x74, 0x0A, 0x33, 0xFF, 0x48, 0x89, 0x3B, 0xE9, 0x0B,
};
constexpr uint8_t kSig_OnBackendRetrieved[] = {
    0x84, 0xD2, 0x74, 0x2F, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x5F, 0xEC, 0xFF,
};
constexpr uint8_t kSig_CustomTickDirChk[] = {
    0x49, 0x39, 0x70, 0x48, 0x75, 0x1E, 0x49, 0x8B, 0x40, 0x60, 0x48, 0xF7,
    0xD8, 0x1B, 0xC9, 0x83, 0xC1, 0x03, 0x89, 0x8F, 0xBC, 0x00, 0x00, 0x00,
};
constexpr uint8_t kSig_PreTravelT17Guard[] = {
    0x0F, 0x8E, 0x58, 0x02, 0x00, 0x00, 0x83, 0x79, 0x50, 0x01, 0x0F, 0x8E, 0x4E, 0x02, 0x00, 0x00,
};
constexpr uint8_t kSig_OnXplaySetupFailed[] = {
    0xC7, 0x81, 0xD8, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
};
constexpr uint8_t kSig_SetupXplay[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10,
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30,
};

// ---------------------------------------------------------------------------
// Function pointer typedefs (Microsoft x64 ABI)
// ---------------------------------------------------------------------------
using FnVoid1        = void(*)(void*);
using FnVoid2        = void(*)(void*, void*);
using FnVoid3        = void(*)(void*, void*, const void*);
using FnTick         = void(*)(void*, float);
using FnPtr1         = void*(*)(void*);
using FnPtr0         = void*(*)();
using FnInt1         = int32_t(*)(void*);
using FnFloat1       = float(*)(void*);
using FnBool1        = uint8_t(*)(void*);
using FnSetCastShadow  = void(*)(void* primComp, uint8_t bCastShadow);
using FnSetVisibility  = void(*)(void* sceneComp, uint8_t bNewVis, uint8_t propMode);
using FnFindCVar       = void*(*)(void* mgr, const wchar_t* name, uint8_t bTrack);
using FnCVarSetStr     = void(*)(void* cvar, const wchar_t* val, uint32_t setBy);
using FnCVarGetInt     = int32_t(*)(void* cvar);
using FnCVarGetFloat   = float(*)(void* cvar);
using FnActorDestroy = uint8_t(*)(void*, uint8_t, uint8_t);
using FnModBaseCtor          = void*(*)(void*);
using FnModBaseDtor          = void*(*)(void*);
using FnPutEnvS              = int(*)(const char*, const char*);
using FnServerDeployAtSpawn  = void(*)(void*, void*, float, const void*);
using FnServerDeploy         = void(*)(void*, uint8_t, uint8_t, float);
using FnSetMoveMode          = void(*)(void*, uint8_t, uint8_t);
using FnGetAdjustedAim       = void*(*)(void*, void*);
using FnSeatCanEnter         = void*(*)(void*, void*, void*);
using FnSeatRoleSupported    = uint8_t(*)(void*, void*);
using FnCharTakeDamage       = float(*)(void*, float, void*, void*, void*);
using FnCharGetHitZone       = uint8_t(*)(void*, uint64_t);
using FnDmgEventBestHit      = void(*)(void*, void*, void*, void*, void*);
using FnPlaceSetPos           = void(*)(void*, const float*, uint8_t);
using FnPlaceRotate           = void(*)(void*, uint8_t, uint8_t);
using FnMapIconUpdate         = void(*)(void*, float, float);
using FnSetGlobalTimeDilation = void(*)(const void*, float);
using FnGetWorldSettings      = void*(*)(void*, uint8_t, uint8_t);
using FnCaptureSector         = void(*)(void* thisGS, void* sectorPtr, uint8_t newTeam, uint8_t bBroadcast);
using FnTArrayResize          = void(*)(void* arr, int32_t newNum, int32_t prevMax);
using FnGMFinishMatch         = void(*)(void* thisGM, uint8_t matchResult, const void* reason);
using FnWeakPtrGet                  = void*(*)(const void* weakPtr);
using FnAddTeamResource             = void(*)(void* thisGS, uint8_t team, int32_t amount, uint8_t arg4, uint8_t arg5);
using FnMountWeaponWidgetUpdate     = void(*)(void* thisWidget, float deltaTime, const void* useContext);
using FnUseContextContainerNativeTick = void(*)(void* thisContainer, const void* myGeometry, float deltaTime);
using FnWidgetSetVisibility         = void(*)(void* thisWidget, uint8_t visibility);
using FnTaskGraphWait               = void(*)(void* taskGraph, const void* graphEventRef, int32_t currentThreadIfKnown);
using FnSkelSetSkeletalMesh         = void(*)(void* thisComp, void* newMesh, uint8_t bReinitPose);
using FnSkelCompleteParallelAnim    = void(*)(void* thisComp, uint8_t bDoPostAnimEvaluation);
using FnServerSetTeam               = void(*)(void* thisPC, uint8_t newTeam);
using FnPSSetTeam                   = void(*)(void* thisPS, uint8_t newTeam, uint8_t bForce);
using FnDispenserUpdatePlacement    = void(*)(void* thisItem, void* ownerPawn, float rotDelta, uint64_t errName);
using FnDispenserApplyPlacement     = void(*)(void* thisItem, const void* placementInfo, uint64_t errName);
using FnMidSetScalarParam           = void(*)(void* mid, uint64_t paramFName, float value);

struct RawTArray16 {
    void*   data;
    int32_t num;
    int32_t max;
};
static_assert(sizeof(RawTArray16) == 16, "UE4 TArray must be 16 bytes");

struct UEVec3 {
    float x, y, z;
};
struct UEVec3Array {
    UEVec3* data;
    int32_t num;
    int32_t max;
};
struct UEFString {
    wchar_t* data;
    int32_t  num;
    int32_t  max;
};
struct UEFStringArray {
    UEFString* data;
    int32_t    num;
    int32_t    max;
};
using FnFTextToString = const UEFString*(*)(const void* ftextPtr);

// UE 4.25 vectorized FTransform layout (48 bytes, 16-byte aligned)
struct alignas(16) UETransform {
    float rx, ry, rz, rw;
    float tx, ty, tz, tpad;
    float sx, sy, sz, spad;
};

struct alignas(16) UEQuat {
    float x, y, z, w;
};

struct alignas(16) UECollisionShape {
    int32_t shapeType; // 0=Line, 1=Box, 2=Sphere, 3=Capsule
    float   data[3];   // Sphere: data[0]=radius; Box: halfExtent X,Y,Z
};
static_assert(sizeof(UECollisionShape) == 16, "UE4 FCollisionShape must be 16 bytes");

struct alignas(8) WaterTraceQueryParams {
    uint64_t traceTag                = 0;
    uint64_t ownerTag                = 0;
    uint8_t  bTraceComplex           = 0;
    uint8_t  bFindInitialOverlaps    = 1;
    uint8_t  bReturnFaceIndex        = 0;
    uint8_t  bReturnPhysicalMaterial = 0;
    uint8_t  bIgnoreBlocks           = 0;
    uint8_t  bIgnoreTouches          = 0;
    uint8_t  bSkipNarrowPhase        = 0;
    uint8_t  pad17                   = 0;
    uint32_t mobilityType            = 0;
    uint8_t  bIgnoreMask             = 0;
    uint8_t  pad1D                   = 0;
    uint8_t  bComponentListUnique    = 1;
    uint8_t  pad1F                   = 0;
    uint32_t inlineComps[8]{};
    void*    compHeapPtr             = nullptr;
    int32_t  compNum                 = 0;
    int32_t  compMax                 = 8;
    uint32_t inlineActors[4]{};
    void*    actorHeapPtr            = nullptr;
    int32_t  actorNum                = 0;
    int32_t  actorMax                = 4;
};
static_assert(sizeof(WaterTraceQueryParams) == 0x70, "WaterTraceQueryParams layout mismatch");

struct alignas(8) WaterTraceHitResult {
    uint8_t  flags = 0; // bit 0 = bBlockingHit, bit 1 = bStartPenetrating
    uint8_t  pad01[3]{};
    int32_t  faceIndex = -1;
    float    time = 1.0f;
    float    distance = 0.0f;
    UEVec3   location{};
    UEVec3   impactPoint{};
    UEVec3   normal{};
    UEVec3   impactNormal{};
    UEVec3   traceStart{};
    UEVec3   traceEnd{};
    float    penetrationDepth = 0.0f;
    int32_t  item = -1;
    uint64_t physMaterial = 0;
    uint64_t actorWeak = 0;
    uint64_t componentWeak = 0;
    uint64_t boneName = 0;
    uint64_t myBoneName = 0;
};
static_assert(sizeof(WaterTraceHitResult) == 0x88, "WaterTraceHitResult layout mismatch");

using FnFindWaterVolume       = void*(*)(const void* world, const UEVec3* pos, const UEQuat* rot, const UECollisionShape* shape);
using FnWaterContainsPoint    = uint8_t(*)(const void* waterVol, const UEVec3* point);
using FnWaterGetDepth         = float(*)(const void* waterVol, float worldZ);
using FnWaterGetPlaneHeightWS = float(*)(const void* waterVol);
using FnWorldLineTrace        = bool(*)(void* world, WaterTraceHitResult* outHit, const UEVec3* start, const UEVec3* end,
                                        uint8_t channel, const WaterTraceQueryParams* params, const void* respParams);

struct PatchRecord {
    void** slot;
    void*  original;
    void*  replacement;
};

constexpr size_t kMaxPatches   = 384;
constexpr size_t kFSectorSize  = 0x88;

thread_local int g_suppressBotLocalCtrl      = 0;
thread_local int t_inBotCharacterTick        = 0;
volatile LONG64  g_botLocalCtrlSuppressed    = 0;
volatile LONG64  g_mapIconsCulled            = 0;
float            g_perfLastWorldTime         = -1.0f;

HMODULE          g_selfModule                = nullptr;
wchar_t          g_logPath[MAX_PATH]         = {};
wchar_t          g_soloSettings[MAX_PATH]    = {};
wchar_t          g_leavingFlagPath[MAX_PATH] = {};
wchar_t          g_clearTanksFlagPath[MAX_PATH] = {};
wchar_t          g_obsToggleFlagPath[MAX_PATH]  = {};
wchar_t          g_autotestSpeedPath[MAX_PATH]   = {};
wchar_t          g_autotestLayoutPath[MAX_PATH]  = {};
wchar_t          g_autotestAdvancePath[MAX_PATH] = {};
wchar_t          g_autotestFastRepairPath[MAX_PATH] = {};
wchar_t          g_waterVolumesPath[MAX_PATH]    = {};
wchar_t          g_waterVolumesTmpPath[MAX_PATH] = {};
wchar_t          g_grSiteReqPath[MAX_PATH]       = {};
wchar_t          g_grSiteResPath[MAX_PATH]       = {};
wchar_t          g_grSiteResTmpPath[MAX_PATH]    = {};
wchar_t          g_packagesPath[MAX_PATH]    = {};
wchar_t          g_panelExePath[MAX_PATH]    = {};
wchar_t          g_rootDirPath[MAX_PATH]     = {};
bool             g_packagesDumped            = false;
CRITICAL_SECTION g_logLock                   = {};
bool             g_logLockInit               = false;
HANDLE           g_logFileHandle             = INVALID_HANDLE_VALUE;

uintptr_t        g_gameBase                  = 0;
size_t           g_gameImageSize             = 0;

PatchRecord      g_patches[kMaxPatches]      = {};
size_t           g_patchCount                = 0;
bool             g_installed                 = false;

FnPtr1           g_fnGetWorldMgr             = nullptr;
FnInt1           g_fnGetNetMode              = nullptr;
FnVoid2          g_fnClearSeat               = nullptr;
FnVoid1          g_fnDisablePostProcess      = nullptr;
FnVoid1          g_fnPawnDestroyed           = nullptr;
FnVoid1          g_fnDestroyInventory        = nullptr;
FnVoid1          g_fnSuperBeginInactive      = nullptr;
struct RawFStringLan {
    const wchar_t* Data     = nullptr;
    int32_t        ArrayNum = 0;
    int32_t        ArrayMax = 0;
};
using FnGMPreLogin = void(*)(void* thisGM, const RawFStringLan* options, const RawFStringLan* address,
                             const void* uniqueId, RawFStringLan* errorMessage);
using FnSetAllowedCheatRoles = void(*)(void* thisGS, const HLLHostSync::RawTArrayUint8* roles);
using FnSetBloodTrailState   = void(*)(void* thisComp, uint8_t newState);
FnGMPreLogin           g_fnOrigGMPreLogin          = nullptr;
FnVoid1                g_fnHandlerCompInitialized  = nullptr;
FnVoid1                g_fnOrigGoreOnRegister      = nullptr;
FnSetAllowedCheatRoles g_fnGSSetAllowedCheatRoles  = nullptr;
FnSetBloodTrailState   g_fnOrigSetBloodTrailState  = nullptr;
void*                  g_trampSetBloodTrail        = nullptr;
volatile LONG    g_authBypassLogCount        = 0;
FnVoid1          g_fnOrigShooterCharDestroyed = nullptr;
FnVoid2          g_fnHUDWidgetAddIndicator    = nullptr;
FnVoid1          g_fnNameplateDisable         = nullptr;
FnVoid3          g_fnSuperFinishRestart       = nullptr;
FnPtr0           g_fnSPCStaticClass          = nullptr;
FnVoid1          g_fnSPCOnRepPawn            = nullptr;

FnTick           g_fnOrigGameStateTick       = nullptr;
FnVoid1          g_fnGSOnRepSectors          = nullptr;
FnPtr0           g_fnGSStaticClass           = nullptr;
FnVoid1          g_fnOrigMapCompBeginPlay    = nullptr;
FnPtr0           g_fnShooterCharStaticClass  = nullptr;
FnPtr0           g_fnMapDataPlayerClass      = nullptr;
FnPtr0           g_fnMapDataSectorClass      = nullptr;
FnPtr0           g_fnMapDataVehicleClass     = nullptr;

FnMapIconUpdate  g_fnOrigMapIconPlayerUpdate      = nullptr;
FnMapIconUpdate  g_fnOrigMapIconSeatBaseUpdate    = nullptr;
FnMapIconUpdate  g_fnOrigMapIconHalfTrackUpdate   = nullptr;
FnMapIconUpdate  g_fnOrigMapIconSpawnBaseUpdate   = nullptr;
FnMapIconUpdate  g_fnOrigMapIconOutpostUpdate     = nullptr;
FnMapIconUpdate  g_fnOrigMapIconMobileSpawnUpdate = nullptr;
FnMapIconUpdate  g_fnOrigMapIconForwardPosUpdate  = nullptr;
FnPtr0           g_fnGMStaticClass           = nullptr;
FnPtr0           g_fnPSStaticClass           = nullptr;
FnPtr0           g_fnDynSpawnStaticClass     = nullptr;
FnPtr0           g_fnSpawnPointStaticClass   = nullptr;
FnPtr0                g_fnCmdAbilityStaticClass    = nullptr;
FnPtr0                g_fnPlaceAbilityStaticClass  = nullptr;
FnPtr0                g_fnPlaneAbilityStaticClass  = nullptr;
FnPtr0                g_fnPlaneDropStaticClass     = nullptr;
FnPtr0                g_fnSpawnVehStaticClass      = nullptr;
FnPtr0                g_fnDiveBomberStaticClass    = nullptr;
FnPtr0                g_fnStrafingRunStaticClass   = nullptr;
FnPtr0                g_fnProjStrikeStaticClass    = nullptr;
FnPtr0                g_fnDropBombingRunStaticClass = nullptr;
FnVoid1               g_fnCmdAbilityActivate       = nullptr;
FnPlaceSetPos         g_fnPlaceAbilitySetPos       = nullptr;
FnPlaceRotate         g_fnPlaceAbilityRotate       = nullptr;
FnPtr0                g_fnWeaponStaticClass        = nullptr;
FnVoid1               g_fnOrigPlacementBeginPlay   = nullptr;
FnVoid1               g_fnOrigPlaneBeginPlay       = nullptr;
FnVoid1               g_fnOrigPlaneDropOnDrop      = nullptr;
FnTick                g_fnOrigActorTick            = nullptr;
FnVoid1               g_fnOrigActorBeginPlay       = nullptr;
FnTick                g_fnOrigActorSetLifeSpan     = nullptr;
FnVoid1               g_fnOrigHowitzerBeginPlay    = nullptr;
FnVoid1               g_fnHowitzerExplode          = nullptr;
FnServerDeployAtSpawn g_fnOrigServerDeployAtSpawn  = nullptr;
FnServerDeploy        g_fnOrigServerDeploy         = nullptr;
FnVoid1               g_fnOrigDynSpawnBeginPlay    = nullptr;
FnVoid1               g_fnPrePlacedGarrisonBeginPlay = nullptr;
FnVoid3               g_fnDynSpawnSetSpawnLocs     = nullptr;
FnVoid1               g_fnPSOnPawnRestarted        = nullptr;
FnVoid1               g_fnControllerUnPossess      = nullptr;
FnActorDestroy        g_fnActorDestroy             = nullptr;
FnPtr0                g_fnBotStaticClass           = nullptr;
FnGetAdjustedAim      g_fnBaseWeaponGetAdjustedAim = nullptr;
FnGetAdjustedAim      g_fnOrigBallisticGetAdjAim   = nullptr;
FnVoid2               g_fnCharOnRepHealthDelta     = nullptr;
FnSeatCanEnter        g_fnOrigSeatCanEnter         = nullptr;
FnSeatCanEnter        g_fnOrigToolSeatCanEnter     = nullptr;
FnSeatRoleSupported   g_fnOrigSeatRoleTank         = nullptr;
FnSeatRoleSupported   g_fnOrigSeatRoleVeh          = nullptr;
FnSeatRoleSupported   g_fnOrigSeatRoleBase         = nullptr;
FnSeatRoleSupported   g_fnOrigSeatRoleAVeh         = nullptr;
FnTick                g_fnOrigBotTick              = nullptr;
FnCharTakeDamage        g_fnOrigCharTakeDamage       = nullptr;
FnCharGetHitZone        g_fnCharGetHitZone           = nullptr;
FnVoid2                 g_fnSPCPlayBodyNotify        = nullptr;
FnSetGlobalTimeDilation g_fnSetGlobalTimeDilation    = nullptr;
FnGetWorldSettings      g_fnGetWorldSettings         = nullptr;
FnBool1                 g_fnGSHasMatchEnded          = nullptr;
FnBool1                 g_fnOrigBotIsLocallyCtrl     = nullptr;
FnTick                  g_fnOrigBaseTankTick         = nullptr;
FnCharTakeDamage        g_fnOrigBaseTankTakeDamage   = nullptr;
FnTick                  g_fnOrigBaseWheeledTick      = nullptr;
FnTick                  g_fnOrigWheeledSub1Tick      = nullptr;
FnTick                  g_fnOrigWheeledSub2Tick      = nullptr;
FnVoid1                 g_fnOrigBaseTankBeginPlay    = nullptr;
FnTick                  g_fnOrigSPGTick              = nullptr;
FnVoid1                 g_fnOrigBaseVehicleBeginPlay = nullptr;
FnVoid1                 g_fnOrigWheeledSub1BeginPlay = nullptr;
FnVoid1                 g_fnOrigWheeledSub2BeginPlay = nullptr;
FnVoid1                 g_fnOrigHalftrackBeginPlay   = nullptr;
FnTick                  g_fnOrigHalftrackTick        = nullptr;
FnTick                  g_fnOrigDiveBomberTick       = nullptr;
FnVoid2                 g_fnDiveBomberDropBomb       = nullptr;
FnTick                  g_fnOrigStrafingRunTick      = nullptr;
FnVoid2                 g_fnStrafingRunFireBullet    = nullptr;
FnSetCastShadow         g_fnPrimSetCastShadow        = nullptr;
FnSetVisibility         g_fnSceneSetVisibility       = nullptr;
FnVoid1                 g_fnOrigOffInitSectors       = nullptr;
FnVoid1                 g_fnOffCollectDefSectors     = nullptr;
FnVoid1                 g_fnOrigWarInitSectors       = nullptr;
FnVoid2                 g_fnWarApplyCustomLayout     = nullptr;
FnVoid2                 g_fnGMMaybeReverseLayout     = nullptr;
FnCaptureSector         g_fnGSCaptureSector          = nullptr;
FnVoid1                 g_fnGSUpdateCapturable       = nullptr;
FnFTextToString         g_fnFTextToString            = nullptr;
FnTArrayResize          g_fnTArrayFStringResize      = nullptr;
FnTArrayResize          g_fnTArrayWcharResize        = nullptr;
FnGMFinishMatch         g_fnOrigGMFinishMatch        = nullptr;
FnWeakPtrGet            g_fnWeakPtrGet               = nullptr;
FnVoid1                 g_fnOrigGMDefaultTimerBase   = nullptr;
FnVoid1                 g_fnOrigGMDefaultTimerOff    = nullptr;
FnVoid1                 g_fnOrigGMDefaultTimerMultiObj = nullptr;
FnVoid1                 g_fnOrigGMDefaultTimerConquest = nullptr;
FnVoid1                 g_fnGSOnRepRemainingTime     = nullptr;
FnVoid1                 g_fnGMTickPostMatchStages    = nullptr;
FnBool1                 g_fnGSCheckMidMatchDrop      = nullptr;
FnAddTeamResource       g_fnGSAddMunitions           = nullptr;
FnAddTeamResource       g_fnGSAddManpower            = nullptr;
FnAddTeamResource       g_fnGSAddFuel                = nullptr;
FnBool1                         g_fnWidgetIsVisible                   = nullptr;
FnPtr1                          g_fnWidgetGetParent                   = nullptr;
FnMountWeaponWidgetUpdate       g_fnOrigMountWeaponWidgetUpdate       = nullptr;
FnUseContextContainerNativeTick g_fnOrigUseContextContainerNativeTick = nullptr;
FnTick                          g_fnOrigShooterCharTick               = nullptr;
FnPtr1                          g_fnWidgetGetOwningPlayerPawn         = nullptr;
FnPtr0                          g_fnDispenserWeaponStaticClass        = nullptr;
FnPtr0                          g_fnTaskGraphGet                      = nullptr;
FnTaskGraphWait                 g_fnTaskGraphWait                     = nullptr;
FnSkelSetSkeletalMesh           g_fnOrigSkelSetSkeletalMesh           = nullptr;
FnBool1                         g_fnOrigSkelAllocateTransform         = nullptr;
FnSkelCompleteParallelAnim      g_fnOrigSkelCompleteParallelAnim      = nullptr;
FnPtr0                          g_fnTeamLoadoutsStaticClass           = nullptr;
FnPtr0                          g_fnTankSeatBaseStaticClass           = nullptr;
FnPtr0                          g_fnTankGunnerSeatStaticClass         = nullptr;
FnPtr0                          g_fnTankCommanderSeatStaticClass      = nullptr;
FnPtr0                          g_fnTankDriverSeatStaticClass         = nullptr;
FnPtr0                          g_fnTankGunnerSeatUIStaticClass       = nullptr;
FnPtr0                          g_fnHLLScopeWidgetStaticClass         = nullptr;
FnPtr0                          g_fnPlayerCameraMgrStaticClass        = nullptr;
FnPtr0                          g_fnShooterPlayerCameraMgrStaticClass = nullptr;
FnPtr0                          g_fnBaseTankStaticClass               = nullptr;
FnPtr0                          g_fnBaseReconStaticClass              = nullptr;
FnPtr0                          g_fnGarrisonStaticClass               = nullptr;
FnPtr0                          g_fnHowitzerShellStaticClass          = nullptr;
FnPtr0                          g_fnSpgProjStaticClass                = nullptr;
FnPtr0                          g_fnArmourWeapProjStaticClass         = nullptr;
FnPtr0                          g_fnArmourWeapMountedHowStaticClass   = nullptr;
FnPtr0                          g_fnShooterDmgTypeStaticClass         = nullptr;
FnCharTakeDamage                g_fnOrigBaseWheeledTakeDamage         = nullptr;
FnCharTakeDamage                g_fnOrigDynSpawnTakeDamage            = nullptr;
FnBool1                         g_fnOrigArmourWeapProjFire            = nullptr;
FnBool1                         g_fnOrigArmourWeapMountedHowFire      = nullptr;
FnVoid1                         g_fnAmmoMgrFinishLoad                 = nullptr;
FnSetCastShadow                 g_fnArmourWeapOnLoadDone              = nullptr;
FnServerSetTeam                 g_fnOrigSPCServerSetTeam              = nullptr;
FnPSSetTeam                     g_fnPSSetTeam                         = nullptr;
FnPtr0                          g_fnUpgradeDataStaticClass            = nullptr;
FnPtr0                          g_fnHammerWeaponStaticClass           = nullptr;
FnVoid1                         g_fnSPCToggleAdminCam                 = nullptr;
FnBool1                         g_fnSPCIsDeploymentScreenVisible      = nullptr;
FnVoid1                         g_fnHUDHideDeploymentScreen           = nullptr;
FnVoid1                         g_fnHUDShowDeploymentScreen           = nullptr;
using FnArmourRepairComp = uint16_t(*)(void* armourHealthComp, uint16_t amount, uint8_t category, void* instigatorCtrl, void* repairActor);
FnArmourRepairComp              g_fnArmourRepairComponent             = nullptr;
FnPtr0                          g_fnArmourHealthStaticClass           = nullptr;
FnPtr0                          g_fnRepairStationStaticClass          = nullptr;
FnPtr0                          g_fnRepairWeaponStaticClass           = nullptr;
FnDispenserUpdatePlacement      g_fnOrigTimedSatchelSlot630           = nullptr;
FnDispenserApplyPlacement       g_fnOrigTimedSatchelSlot638           = nullptr;
FnDispenserApplyPlacement       g_fnOrigDisp638DynSpawn               = nullptr;
FnDispenserApplyPlacement       g_fnOrigDisp638StructBase             = nullptr;
FnDispenserApplyPlacement       g_fnOrigDisp638Node                   = nullptr;
FnDispenserApplyPlacement       g_fnOrigDisp638Sub6                   = nullptr;
FnDispenserApplyPlacement       g_fnOrigDisp638SupplyOnly             = nullptr;
FnMidSetScalarParam             g_fnMidSetScalarParam                 = nullptr;
FnPtr0                          g_fnWaterVolumeStaticClass            = nullptr;
FnPtr0                          g_fnPhysicsVolumeStaticClass          = nullptr;
FnFindWaterVolume               g_fnFindWaterVolume                   = nullptr;
FnWaterContainsPoint            g_fnWaterContainsPoint                = nullptr;
FnWaterGetDepth                 g_fnWaterGetDepth                     = nullptr;
FnWaterGetPlaneHeightWS         g_fnWaterGetPlaneHeightWS             = nullptr;
FnWorldLineTrace                g_fnWorldLineTrace                    = nullptr;
const void*                     g_pDefaultRespParam                   = nullptr;
bool                            g_waterApiVerified                    = false;
bool                            g_botTickLocalSitesVerified           = false;
bool                            g_botAudioLocalSitesVerified          = false;
volatile LONG64                 g_botAudioCache3PForced               = 0;
bool                            g_guobjectArrayVerified               = false;
bool                            g_loadoutUnlockVerified               = false;
bool                            g_tankOpticGuardVerified              = false;
volatile LONG64                 g_corpseFastCleanups                  = 0;
volatile LONG64                 g_defaultTimerTicks                   = 0;
volatile LONG64                 g_defaultTimerMatchEnds               = 0;
volatile LONG64                 g_pinnedAssetTotalCount               = 0;
volatile LONG64                 g_mountUiBlocks                       = 0;
volatile LONG64                 g_mountContainerScrubs                = 0;
volatile LONG64                 g_mountCharTickScrubs                 = 0;
volatile LONG64                 g_dispenserCtxScrubs                  = 0;
volatile LONG64                 g_skelTransformRepairs                = 0;
volatile LONG64                 g_loadoutsUnlockedTotal               = 0;
volatile LONG64                 g_tankOpticFadeClears                 = 0;
volatile LONG64                 g_vehIgnitionClamps                   = 0;
volatile LONG64                 g_playerTankGodBlocks                 = 0;
volatile LONG64                 g_grBombTankBlocks                    = 0;
volatile LONG64                 g_grBombTankAllows                    = 0;
volatile LONG64                 g_playerTankAmmoNoReloadShots         = 0;
volatile LONG64                 g_clearTanksCalls                     = 0;
volatile LONG64                 g_multiDiveBombCalls                  = 0;
volatile LONG64                 g_multiStrafeCalls                    = 0;
volatile LONG64                 g_freeTeamSwitchCalls                 = 0;
volatile LONG64                 g_freeBuildUpgradeDataCount           = 0;
volatile LONG64                 g_freeBuildHammerFastCount            = 0;
volatile LONG64                 g_freeBuildSlot638Count               = 0;
volatile LONG64                 g_freeSatchelPlaceCount               = 0;

struct RawUObjectItem {
    void*         Object;
    volatile LONG Flags;
    int32_t       ClusterRootIndex;
    int32_t       SerialNumber;
    int32_t       Pad;
};
static_assert(sizeof(RawUObjectItem) == 24, "UE 4.25 FUObjectItem must be 24 bytes");

struct PinnedAssetEntry {
    void*   obj          = nullptr;
    int32_t internalIdx  = -1;
    int32_t serialNumber = 0;
};
constexpr size_t kMaxPinnedMatchAssets = 256;
std::vector<PinnedAssetEntry> g_pinnedMatchAssets;

struct WorldRenderSettings {
    int grass          = 2;   // 0=Vanilla, 1=NoShadow, 2=HalfDist, 3=NearDist, 4=Off
    int foliage        = 1;   // 0=Vanilla, 1=LowLod+NoShadow, 2=HideNoColl+LowLod, 3=HideAll
    int worldShadow    = 1;   // 0=Vanilla, 1=Mid, 2=Low, 3=Off
    int postFx         = 1;   // 0=Vanilla, 1=Trim, 2=Low, 3=Extreme(NoFog)
    int sceneParticles = 1;   // 0=Vanilla, 1=Trim, 2=Perf, 3=Extreme
    int screenPct      = 100; // 50..100 (r.ScreenPercentage)

    bool operator==(const WorldRenderSettings& o) const {
        return grass == o.grass && foliage == o.foliage && worldShadow == o.worldShadow &&
               postFx == o.postFx && sceneParticles == o.sceneParticles && screenPct == o.screenPct;
    }
    bool operator!=(const WorldRenderSettings& o) const { return !(*this == o); }
};

WorldRenderSettings MakePresetWorldRender(int profile) {
    switch (std::clamp(profile, 0, 5)) {
        case 0: return { 0, 0, 0, 0, 0, 100 }; // Vanilla
        case 1: return { 1, 0, 0, 1, 0, 100 }; // Light
        case 2: return { 2, 1, 1, 1, 1, 100 }; // Balanced (Recommended)
        case 3: return { 3, 2, 2, 2, 2, 100 }; // Performance
        case 4: return { 4, 2, 2, 2, 2, 100 }; // Strong
        case 5: return { 4, 2, 3, 3, 3, 100 }; // Extreme (explicit PerfScreenPct in solo.ini overrides)
        default:return { 2, 1, 1, 1, 1, 100 };
    }
}

struct FoliageCompOrig {
    uint8_t origVisible    = 1;
    uint8_t origCastShadow = 1;
    uint8_t collEnabled    = 0;
    uint8_t pawnResp       = 0;
    uint8_t vehResp        = 0;
    bool    blocksMove     = true;
};

constexpr uint32_t kECVF_SetByConsole = 0x0A000000u;
WorldRenderSettings g_worldPerfCfg{};
bool                g_worldPerfApplied           = false;
bool                g_botPerfCfgLogged           = false;
bool                g_mtCvarsLogged              = false;
bool                g_gcCvarsLogged              = false;
DWORD               g_lastFoliageScanMs          = 0;
void*               g_lastFoliageWorld           = nullptr;
int                 g_lastFoliageMode            = -1;
int32_t             g_lastFoliageLevelCount      = -1;
uint64_t            g_lastFoliageLevelHash       = 0;
std::unordered_map<std::wstring, int32_t>         g_cvarOrigInt;
std::unordered_map<std::wstring, float>           g_cvarOrigFloat;
std::unordered_map<void*, FoliageCompOrig>        g_foliageOrig;

// P1-3: Single-ReadFile in-memory solo.ini cache (replaces 44x GetPrivateProfileIntW every 0.75s)
bool                                              g_soloIniLoadedOnce = false;
bool                                              g_soloIniHaveMeta   = false;
FILETIME                                          g_soloIniLastWrite{};
uint64_t                                          g_soloIniLastSize   = 0;
std::unordered_map<std::string, int>              g_soloIniCache;

// P3: MapIcon cull & FarMarkerCull settings + per-frame visibility cache
int                 g_cfgPerfMapIconCull         = 1;
int                 g_cfgPerfFarMarkerCull       = 0;
bool                g_perfExtraCfgLogged         = false;
uint64_t            g_mapIconCullFrameId         = 0;
void*               g_destroyedAiWorld           = nullptr;

bool                  g_soloSingleHumanActive      = false;
int                   g_cfgFreeRoles               = 1;
int                   g_cfgHitSound                = 1;
int                   g_cfgPlayerTankGod           = 0;
int                   g_cfgAllowBombTankDestroyGR  = 1;
int                   g_cfgTankAmmo                = 0;
int                   g_cfgFreeTeamSwitch          = 1;
int                   g_cfgInstantFreeBuild        = 1;
int                   g_cfgFreeSatchelPlace        = 1;
int                   g_cfgFactionTeam1            = 0;
int                   g_cfgFactionTeam2            = 0;
int                   g_cfgLanEnabled              = 0;
int                   g_cfgPvEServerMode           = 0;
int                   g_cfgLanMaxPlayers           = 16;
int                   g_cfgLanForceSameTeam        = 1;
wchar_t               g_cfgLanPassword[64]         = {};
int                   g_lastLiveHumans             = 1;
bool                  g_lanCfgLogged               = false;
int                   g_lastLoggedLanEnabled       = -1;
int                   g_lastLoggedPvEServer        = -1;
int                   g_lastLoggedLanMaxPlayers    = -1;
bool                  g_req25CfgLogged             = false;
bool                  g_p2NewCfgLogged             = false;
int                   g_lastLoggedFreeTeamSwitch   = 1;
int                   g_lastLoggedInstantFreeBuild = 1;
int                   g_lastLoggedFreeSatchelPlace = 1;
int                   g_lastLoggedFactionTeam1     = 0;
int                   g_lastLoggedFactionTeam2     = 0;

struct OrigTeamSwitchGsState {
    void*   gs              = nullptr;
    bool    valid           = false;
    bool    overridden      = false;
    uint8_t autoBalFlag     = 0;
    uint8_t autoBalThresh   = 2;
    uint8_t cooldownMin     = 15;
    uint8_t maxPlayers      = 100;
};
OrigTeamSwitchGsState g_origTeamSwitchGs{};

struct OrigDispenserFields {
    uint8_t maxPerPlayer     = 1;
    float   placementDur     = 0.0f;
    uint8_t teamLimit        = 0;
    bool    hasStructFields  = false;
    int32_t suppliesCost     = 0;
    uint8_t diffNonFriendly  = 0;
    int32_t nonFriendlyCost  = 0;
    int32_t activeCost       = 0;
    float   minDist          = 0.0f;
    bool    isNodeClass      = false;
    float   nodeSpacing      = 0.0f;
    uint8_t nodeSecLimit     = 0;
};
struct OrigHammerParams {
    float    tickRate    = 1.0f;
    uint16_t workPerTick = 1u;
    float    salvageTime = 10.0f;
};
struct OrigBlowtorchParams {
    float   timeBetweenRepairs = 1.0f;
    int32_t repairPerSecond    = 20;
};
std::unordered_map<void*, OrigDispenserFields> g_origDispenserFields;
std::unordered_map<void*, int32_t>             g_origUpgradeDataCost;
std::unordered_map<void*, OrigHammerParams>    g_origHammerParams;
std::unordered_map<void*, OrigBlowtorchParams> g_origBlowtorchParams;
std::unordered_map<void*, int32_t>             g_origRepairStationRps;
std::vector<void*>                             g_cachedRepairStations;
std::vector<void*>                             g_cachedRepairTanks;
void*                                          g_lastRepairScanWorld = nullptr;
ULONGLONG                                      g_lastRepairScanMs    = 0;
ULONGLONG                                      g_lastRepairTickMs    = 0;
volatile LONG64                                g_fastRepairTorchHits = 0;
volatile LONG64                                g_fastRepairStatHits  = 0;
void*                                          g_lastUpgradeDataScanWorld = nullptr;
int32_t                                        g_lastUpgradeDataObjCount  = 0;
DWORD                                          g_lastUpgradeDataScanMs    = 0;
int                                            g_lastUpgradeDataMode      = -1;
bool                  g_lastLoggedSpgEnabled       = true;
bool                  g_lastLoggedForbidAt         = false;
int                   g_lastLoggedPlayerTankGod    = 0;
bool                  g_lastLoggedDefSpGrRespawn   = true;
int                   g_lastLoggedDefSpGrSec       = 120;
int                   g_lastLoggedAllowBombTankGr  = 1;
int                   g_lastLoggedTankAmmo         = 0;
void*                 g_localHumanPawn             = nullptr;
std::unordered_map<uint64_t, int32_t> g_playerTankAmmoMaxSeen;
int                   g_cfgTimerWarfare            = 0;
int                   g_cfgTimerOffensive          = 0;
int                   g_cfgTimerSkirmish           = 0;
bool                  g_timerCfgLogged             = false;
bool                  g_timerInitialApplied        = false;
int                   g_lastAppliedTimerMin        = -1;
int                   g_lastOffAtkOwnedSectors     = -1;
uint8_t               g_timerOffAtkTeam            = 0;
float                 g_timerPhaseStartWorldTime   = 0.0f;
int32_t               g_timerVanillaDefaultSec     = 0;
int32_t               g_timerVanillaRoundTime      = 0;
int                   g_cfgAiCommander             = 1;
int                   g_cfgAiCmdAllowBomb          = 1;
int                   g_cfgAiCmdAllowPrecision     = 1;
int                   g_cfgAiCmdAllowStrafe        = 1;
int                   g_cfgAiCmdAllowArty          = 1;
int                   g_cfgAiCmdBombCd             = 0;
int                   g_cfgAiCmdPrecisionCd        = 0;
int                   g_cfgAiCmdStrafeCd           = 0;
int                   g_cfgAiCmdArtyCd             = 0;
int                   g_cfgAiCmdFreq               = 100;
int                   g_cfgCmdMaxStrikes           = 5;
bool                  g_cmdMaxStrikesLogged        = false;
bool                  g_cmdMaxStrikesDirty         = false;
int                   g_cfgMapEnemyInfantry        = 1;
int                   g_cfgMapEnemyVehicles        = 1;
int                   g_cfgMapEnemySpawns          = 1;
bool                  g_aiCmdCfgLogged             = false;
bool                  g_mapIntelCfgLogged          = false;
DWORD                 g_lastMapIntelLogMs          = 0;

// R20 Issue #4: UHLLTeamLoadouts unlock cache (ListenServer-only)
void*                 g_lastLoadoutUnlockWorld     = nullptr;
int32_t               g_lastLoadoutUnlockObjCount  = 0;
int32_t               g_lastLoadoutAssetsSeen      = 0;
DWORD                 g_lastLoadoutScanMs          = 0;

// R20 Issue #1: Local human tank seat optic safeguard & stuck-blackout auto-clear state
void*                 g_humanTankSeat              = nullptr;
float                 g_humanTankSeatEnterTime     = -1.0f;
float                 g_humanTankBlackoutStartTime = -1.0f;
bool                  g_tankOpticCvarBoostActive   = false;
DWORD                 g_lastTankOpticClearLogMs    = 0;
bool                  g_r15CfgLogged               = false;
bool                  g_tankIgnoreArmorLogged      = false;
bool                  g_armorBalanceCfgLogged      = false;
bool                  g_lastLoggedArmorBalance     = true;
int                   g_lastLoggedBalanceScore     = 6;
bool                  g_botAmmoCfgLogged           = false;
bool                  g_botFireRateCfgLogged       = false;
bool                  g_autoBurstCfgLogged         = false;
int                   g_lastLoggedDiffPct          = -1;
int                   g_lastLoggedBotFireRatePct   = -1;
int                   g_lastLoggedAutoBurstInt     = -1;
int                   g_lastLoggedTankSpwDist      = -1;
int                   g_lastLoggedOffFlankGR       = -1;
int                   g_lastLoggedOffFlankGrSec    = -1;
int                   g_lastLoggedFlankDelay       = -1;
ULONGLONG             g_lastClearTanksPollMs64     = 0;

// Leave-Game / World-Teardown freeze guard state (Item 7)
bool                  g_matchLeavingFreeze         = false;
void*                 g_frozenLeaveGS              = nullptr;
void*                 g_frozenLeaveWorld           = nullptr;
ULONGLONG             g_lastLeaveFlagPollMs64      = 0;
bool                  g_cachedLeaveFlagExists      = false;

// Non-MG weapon mount/bipod UE4 reflection cache (Item 1)
struct MountBoolProp {
    int32_t offset     = -1; // Offset_Internal + ByteOffset (total byte offset from UObject base)
    int32_t propOffset = -1; // raw Offset_Internal (or structOffset + Offset_Internal)
    uint8_t byteOffset = 0;
    uint8_t byteMask   = 0;
    uint8_t fieldMask  = 0;
    uint8_t fieldSize  = 0;
    bool    isPrimary  = false;
    char    name[96]   = {};
};
struct MountClassCache {
    bool                       scanned        = false;
    bool                       logged         = false;
    int32_t                    propSize       = 0;
    std::vector<MountBoolProp> props;
    char                       className[96]  = {};
    char                       diagNames[256] = {};
};
std::unordered_map<void*, MountClassCache> g_mountClassCache;
void*                 g_lastNonMgSuppressedWeap    = nullptr;
void*                 g_lastInventoryClearedPawn   = nullptr;
int32_t               g_lastInventoryClearedNum    = -1;
uint64_t              g_lastInventoryClearedHash   = 0;
uint32_t              g_binoUseCtxDiagMask         = 0;
DWORD                 g_lastMountUiBlockLogMs      = 0;
uint8_t               g_mountWidgetOrigVis         = 0xFFu;

// Exact CDO BombingRun bomb drop template cache (Item 6)
struct BombDropLocal {
    float lx       = 0.0f;
    float ly       = 0.0f;
    float delayMin = 0.0f;
    float delayMax = 0.0f;
    float delayMid = 0.0f;
};
struct BombRunTemplate {
    bool                       valid     = false;
    bool                       fromCdo   = false;
    std::vector<BombDropLocal> bombs;
    float                      cxLoc     = 0.0f;
    float                      cyLoc     = 0.0f;
    float                      pux       = 1.0f;
    float                      puy       = 0.0f;
    float                      halfLen   = 8500.0f;
    float                      halfWidth = 2200.0f;
    float                      avgDelay  = 4.0f;
    float                      minDelay  = 0.0f;
    float                      maxDelay  = 8.0f;
    float                      minX      = -8500.0f;
    float                      maxX      = 8500.0f;
    float                      minY      = 0.0f;
    float                      maxY      = 0.0f;
    float                      tPlane    = 20.0f;
};
std::unordered_map<void*, BombRunTemplate> g_bombRunTemplateCache;

// Predictive AI Commander velocity history (Item 6)
struct AiCmdVelHist {
    float anchorX      = 0.0f;
    float anchorY      = 0.0f;
    float anchorTime   = 0.0f;
    float vx           = 0.0f;
    float vy           = 0.0f;
    float lastSeenTime = 0.0f;
    bool  hasDisp      = false;
};
std::unordered_map<void*, AiCmdVelHist> g_aiCmdVelHist;
float                 g_aiCmdQualityDeferUntil[3][5] = {};

// AI Director Commander runtime state (per-match, independent vanilla cooldowns!)
void*                              g_aiCmdGS                   = nullptr;
float                              g_aiCmdNextEvalAt           = 0.0f;
float                              g_aiCmdTeamNextStrike[3]    = { 0.0f, 135.0f, 180.0f };
bool                               g_aiCmdHumanWasCmd[3]       = { false, false, false };
std::unordered_map<void*, float>   g_aiCmdVanillaCd;
std::unordered_map<void*, float>   g_aiCmdNextReadyAt;
bool                               g_aiCmdCatalogLogged[3]     = { false, false, false };
volatile LONG64                    g_aiCmdStrikesFired         = 0;
uint32_t                           g_aiCmdRngState             = 0x9E3779B9u;
uint8_t                            g_aiCmdEvalTurn             = 0;
float                              g_aiCmdArmedAt[3][5]        = {};
float                              g_aiCmdArmedDelay[3][5]     = {};
float                              g_aiCmdPatienceSec[3][5]    = {};
float                              g_aiCmdLastFiredAt[3][5]    = {};
float                              g_aiCmdPeerDeferUntil[3][5] = {};
std::unordered_map<void*, uint8_t> g_aiCmdSeenActCnt;
void*                 g_lastHumanHitPawn           = nullptr;
uint8_t               g_lastHumanHitCounter        = 0;
float                 g_lastHumanHitHP             = 100.0f;
bool                  g_f8WasDown                  = false;
DWORD                 g_lastPanelSpawnMs           = 0;
volatile LONG64       g_hitSoundCalls              = 0;
volatile LONG64       g_bodyHitSoundCalls          = 0;
volatile LONG64       g_seatUnlockCalls            = 0;
volatile LONG64       g_seatEvictCalls             = 0;
volatile LONG64       g_dismemberNullGuards        = 0;
volatile LONG64       g_bloodTrailNullGuards       = 0;

// Host -> Client full config sync state (encoded into AShooterGameState::AllowedCheatRoles +0x3C0)
int                   g_cfgUniformMode             = 0;
int                   g_cfgBotHeadMode             = 0;
int                   g_cfgGerUniform              = 0;
int                   g_cfgUsUniform               = 0;
int                   g_cfgRusUniform              = 0;
int                   g_cfgGerHelmet               = 0;
int                   g_cfgUsHelmet                = 0;
int                   g_cfgRusHelmet               = 0;
int                   g_cfgGbHelmet                = 0;
int                   g_cfgDakHelmet               = 0;
int                   g_cfgGbDesertHelmet          = 0;
int                   g_cfgLanHumanTeam            = 0;
int                   g_cfgLanHumanReplacesBot     = 1;
int                   g_cfgPlayerGod               = 0;
int                   g_cfgForbidAiAtWeapons       = 0;
int                   g_cfgAiInfantryOnly          = 0;
int                   g_cfgFriendlyFire            = 0;
int                   g_cfgPerfCorpse              = 0;
int                   g_cfgZombieTeam              = 0;
int                   g_cfgZombieSpeedPct          = 125;
int                   g_cfgZombieCapMult           = 250;
bool                  g_tankBattleCfgLogged        = false;
int                   g_cfgTankBattleMode          = 0;
int                   g_cfgTankBattleBaseTanks     = 5;
int                   g_cfgTankBattleBaseTanksTeam1 = 5;
int                   g_cfgTankBattleBaseTanksTeam2 = 5;
int                   g_cfgTankBattleMaxTanks      = 0;
int                   g_cfgTankBattleDifficulty    = 1;
int                   g_cfgFastVehicleRepair       = 0;
int                   g_cfgCapture                 = 0;
bool                  g_zombieCfgLogged            = false;
HLLHostSync::Payload  g_lastPublishedHostSync{};
bool                  g_hasPublishedHostSync       = false;
void*                 g_hostSyncPublishedGS        = nullptr;
uint8_t               g_hostSyncSeq                = 0;
bool                  g_clientHostSyncValid        = false;
HLLHostSync::Payload  g_clientHostSync{};
void*                 g_clientHostSyncGS           = nullptr;
float                 g_lastClientWorldTime        = -1.0f;
float                 g_lastServerAiWorldTime      = -1.0f;

// Client-side (NM_Client == 3) replicated bot grounding + 3D friendly overhead marker sync state
int                   g_clientBotCdoFixStage       = 0; // 0=unfixed, 1=fallback(-hh), 2=human-calibrated
float                 g_clientTargetBotMeshZ       = -88.0f;
void*                 g_clientBotSyncWorld         = nullptr;
ULONGLONG             g_clientLastBotSyncMs        = 0;
ULONGLONG             g_clientLastIndScanMs        = 0;
void*                 g_clientPlayerIndCls         = nullptr;
void*                 g_clientMedicIndCls          = nullptr;
void*                 g_clientCritIndCls           = nullptr;
volatile LONG64       g_clientBotFeetFixes         = 0;
volatile LONG64       g_clientBotMarkerEnables     = 0;
volatile LONG64       g_clientBotMarkerDisables    = 0;
volatile LONG64       g_remoteCharDestroyGuards    = 0;

// In-game crash-resilient user settings monitor state (GameUserSettings.ini / Input.ini / ProgressionData.sav)
ULONGLONG             g_settingsGuardLastPollMs    = 0;
FILETIME              g_settingsGuardGusMtime{};
uint64_t              g_settingsGuardGusSize       = 0;
bool                  g_settingsGuardHaveGusMeta   = false;
FILETIME              g_settingsGuardInpMtime{};
uint64_t              g_settingsGuardInpSize       = 0;
bool                  g_settingsGuardHaveInpMeta   = false;

FnModBaseDtor    g_fnCppModDtor              = nullptr;

bool      g_obsF7PrevDown       = false;
bool      g_obsHidDeployScreen  = false;
bool      g_obsPatchedActive    = false;
ULONGLONG g_obsLastToggleMs     = 0;
ULONGLONG g_obsLastFlagPollMs   = 0;

void*            g_activeMapGS               = nullptr;
void*            g_activeMapWorld            = nullptr;
float            g_activeMapLastWorldTime    = -1.0f;
DWORD            g_lastSoloPollMs            = 0;

// Test-only Global TimeDilation & Deterministic Sector Test Harness state
// (strictly inactive unless autotest_speed.txt / autotest_layout.txt / autotest_advance.txt exist!)
DWORD            g_lastAutotestSpeedPollMs   = 0;
void*            g_autotestTimeDilationWorld = nullptr;
float            g_autotestAppliedSpeed      = 1.0f;
bool             g_autotestSpeedBoosted      = false;
bool             g_autotestLowResApplied     = false;
void*            g_autotestLowResWorld       = nullptr;

void*            g_autotestLayoutGS          = nullptr;
bool             g_autotestLayoutApplied     = false;
bool             g_autotestLayoutPosLogged   = false;
bool             g_autotestModeActive        = false;
int              g_autotestLayoutCols[5]     = { -1, -1, -1, -1, -1 };
DWORD            g_lastAutotestAdvancePollMs = 0;

struct AutoTestSectorSnap {
    bool    valid               = false;
    uint8_t sectorIdx           = 255;
    int     row                 = -1;
    int     col                 = -1;
    uint8_t owner               = 0;
    float   startWorldTime      = 0.0f;
    float   lastReportWorldTime = -999.0f;
    int32_t peakAtkInCircle     = 0;
    int64_t baseBypass          = 0;
    int64_t baseNavFail         = 0;
    int64_t baseVault           = 0;
    int64_t baseVaultFail       = 0;
    int64_t baseZDrop           = 0;
    int64_t baseRedeploy        = 0;
    int64_t baseApHits          = 0;
    int64_t baseApMisses        = 0;
    int64_t baseHeHits          = 0;
    int64_t baseHeMisses        = 0;
    int64_t baseTkStuck         = 0;
    int64_t baseTkRepos         = 0;
    float   peakTkStall         = 0.0f;
};
AutoTestSectorSnap g_autotestSecSnap{};
volatile LONG64    g_autotestLayoutCalls     = 0;
volatile LONG64    g_autotestAdvanceCalls    = 0;

// Match-end / MatchState / RemainingTime telemetry (reset per map)
uint32_t         g_lastMatchStateIdx         = 0;
bool             g_hasLastMatchState         = false;
bool             g_matchSawInProgress        = false;
int32_t          g_lastRemainingTime         = -1;
bool             g_matchEndedLogged          = false;
bool             g_matchInitSectorsCaptured  = false;
int32_t          g_matchInitAxisSectors      = 0;
int32_t          g_matchInitAlliesSectors    = 0;
int32_t          g_matchInitInPlay           = 0;

void*            g_lastInitGS                = nullptr;
int32_t          g_gsWaitTicks               = 0;
void*            g_lastWarnNoClassGS         = nullptr;
void*            g_lastSandboxGS             = nullptr;
void*            g_lastSandboxFullGS         = nullptr;
uint32_t         g_sandboxTickCounter        = 0;
bool             g_inMultiPlaneDrop          = false;
bool             g_inMultiDiveBomb           = false;
bool             g_inMultiStrafing           = false;
bool             g_inHowitzerVfx             = false;
bool             g_inDynSpawnBeginPlay       = false;
LONG64           g_dynSpawnInitCalls         = 0;

// Per-PlayerController deploy watchdog state (isolates Host and every remote LAN/PvE Client!)
struct HumanDeployWatchdogState {
    bool    pending   = false;
    void*   spawn     = nullptr;
    float   startTime = 0.0f;
    int32_t attempts  = 0;
    float   due       = 0.0f;
    float   loc[3]    = {};
    bool    hasLoc    = false;
    void*   pinPawn   = nullptr;
    float   pinUntil  = 0.0f;
    float   pinLoc[3] = {};
};
std::unordered_map<void*, HumanDeployWatchdogState> g_deployWatchdogs;

volatile LONG64  g_destroyedCalls            = 0;
volatile LONG64  g_inactiveCalls             = 0;
volatile LONG64  g_restartCalls              = 0;
volatile LONG64  g_sectorInitCalls           = 0;
volatile LONG64  g_sectorUpdateCalls         = 0;
volatile LONG64  g_playerMapCompCalls        = 0;
volatile LONG64  g_espIconCalls              = 0;
volatile LONG64  g_mapVehIconCalls           = 0;
volatile LONG64  g_mapSpawnIconCalls         = 0;
volatile LONG64  g_multiDropCalls            = 0;
volatile LONG64  g_freeStructCalls           = 0;
volatile LONG64  g_deployRescueCalls         = 0;
volatile LONG64  g_howitzerVfxCalls          = 0;
volatile LONG64  g_botAimFixCalls            = 0;

// ---------------------------------------------------------------------------
// Environment handshake (updates BOTH Win32 env block and UE4SS's UCRT _environ)
// ---------------------------------------------------------------------------
void SetFixEnvFlag(const char* value) {
    SetEnvironmentVariableA("HLL_BOTFIX_ACTIVE", value);
    // Update ucrtbase.dll's cached _environ so UE4SS Lua os.getenv() sees it immediately
    HMODULE hUcrt = GetModuleHandleW(L"ucrtbase.dll");
    if (!hUcrt) hUcrt = GetModuleHandleW(L"api-ms-win-crt-environment-l1-1-0.dll");
    if (hUcrt) {
        auto fnPutEnv = reinterpret_cast<FnPutEnvS>(reinterpret_cast<void*>(GetProcAddress(hUcrt, "_putenv_s")));
        if (fnPutEnv) {
            fnPutEnv("HLL_BOTFIX_ACTIVE", value);
        }
    }
}

// ---------------------------------------------------------------------------
// Logging (pure Win32 CreateFileW / WriteFile, zero CRT file dependencies)
// ---------------------------------------------------------------------------
void InitLogPath() {
    if (!g_logLockInit) {
        InitializeCriticalSection(&g_logLock);
        g_logLockInit = true;
    }
    wchar_t dllPath[MAX_PATH] = {};
    if (g_selfModule && GetModuleFileNameW(g_selfModule, dllPath, MAX_PATH) > 0) {
        // Expected: ...\Mods\HLLBotFix\dlls\main.dll -> log at ...\Mods\HLLBotFix\HLLBotFix.log
        wchar_t* slash1 = std::wcsrchr(dllPath, L'\\');
        if (slash1) {
            *slash1 = L'\0';
            wchar_t* slash2 = std::wcsrchr(dllPath, L'\\');
            if (slash2) *slash2 = L'\0';
            std::swprintf(g_soloSettings, MAX_PATH, L"%ls\\solo.ini", dllPath);
            std::swprintf(g_leavingFlagPath, MAX_PATH, L"%ls\\leaving_match.flag", dllPath);
            std::swprintf(g_clearTanksFlagPath, MAX_PATH, L"%ls\\clear_tanks.flag", dllPath);
            DeleteFileW(g_clearTanksFlagPath);
            std::swprintf(g_obsToggleFlagPath, MAX_PATH, L"%ls\\obs_toggle.flag", dllPath);
            DeleteFileW(g_obsToggleFlagPath);
            std::swprintf(g_autotestSpeedPath, MAX_PATH, L"%ls\\autotest_speed.txt", dllPath);
            std::swprintf(g_autotestLayoutPath, MAX_PATH, L"%ls\\autotest_layout.txt", dllPath);
            std::swprintf(g_autotestAdvancePath, MAX_PATH, L"%ls\\autotest_advance.txt", dllPath);
            std::swprintf(g_autotestFastRepairPath, MAX_PATH, L"%ls\\autotest_fast_repair.txt", dllPath);
            std::swprintf(g_waterVolumesPath, MAX_PATH, L"%ls\\water_volumes.txt", dllPath);
            std::swprintf(g_waterVolumesTmpPath, MAX_PATH, L"%ls\\water_volumes.txt.tmp", dllPath);
            std::swprintf(g_grSiteReqPath, MAX_PATH, L"%ls\\gr_site_req.txt", dllPath);
            std::swprintf(g_grSiteResPath, MAX_PATH, L"%ls\\gr_site_res.txt", dllPath);
            std::swprintf(g_grSiteResTmpPath, MAX_PATH, L"%ls\\gr_site_res.txt.tmp", dllPath);
            DeleteFileW(g_waterVolumesPath);
            DeleteFileW(g_waterVolumesTmpPath);
            DeleteFileW(g_grSiteReqPath);
            DeleteFileW(g_grSiteResPath);
            DeleteFileW(g_grSiteResTmpPath);
            std::swprintf(g_packagesPath, MAX_PATH, L"%ls\\packages.tsv", dllPath);
            std::swprintf(g_logPath, MAX_PATH, L"%ls\\HLLBotFix.log", dllPath);
            HLLTank::SetModDir(dllPath);
            HLLFaction::SetModDir(dllPath);
            {
                char modDirUtf8[MAX_PATH * 3] = {};
                const int n = WideCharToMultiByte(CP_UTF8, 0, dllPath, -1, modDirUtf8, sizeof(modDirUtf8), nullptr, nullptr);
                if (n > 1) {
                    HLLNav::SetCacheDir(modDirUtf8);
                }
            }
            // Resolve root workspace directory: ...\HLL\Binaries\Win64\ue4ss\Mods\HLLBotFix -> 6 parents up
            wchar_t rootBuf[MAX_PATH] = {};
            std::wcsncpy(rootBuf, dllPath, MAX_PATH - 1);
            for (int up = 0; up < 6; ++up) {
                wchar_t* s = std::wcsrchr(rootBuf, L'\\');
                if (s) *s = L'\0';
            }
            if (rootBuf[0] != L'\0') {
                std::swprintf(g_rootDirPath, MAX_PATH, L"%ls", rootBuf);
                std::swprintf(g_panelExePath, MAX_PATH, L"%ls\\HLLSoloConsole.exe", rootBuf);
                if (GetFileAttributesW(g_panelExePath) == INVALID_FILE_ATTRIBUTES) {
                    std::swprintf(g_panelExePath, MAX_PATH, L"%ls\\\x5355\x673A\x63A7\x5236\x53F0.exe", rootBuf);
                }
            }
            return;
        }
    }
    std::wcsncpy(g_logPath, L"HLLBotFix.log", MAX_PATH - 1);
    g_logPath[MAX_PATH - 1] = L'\0';
}

void CloseLogFileHandle() {
    if (g_logLockInit) EnterCriticalSection(&g_logLock);
    if (g_logFileHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(g_logFileHandle);
        g_logFileHandle = INVALID_HANDLE_VALUE;
    }
    if (g_logLockInit) LeaveCriticalSection(&g_logLock);
}

void LogMsg(const char* fmt, ...) {
    char body[768];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char line[896];
    int len = std::snprintf(line, sizeof(line),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [HLLBotFix] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    if (len <= 0) return;
    if (static_cast<size_t>(len) >= sizeof(line)) len = static_cast<int>(sizeof(line) - 1);

    OutputDebugStringA(line);

    if (g_logLockInit) EnterCriticalSection(&g_logLock);
    if (g_logPath[0] != L'\0') {
        if (g_logFileHandle == INVALID_HANDLE_VALUE) {
            g_logFileHandle = CreateFileW(g_logPath, FILE_APPEND_DATA,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        }
        if (g_logFileHandle != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            if (!WriteFile(g_logFileHandle, line, static_cast<DWORD>(len), &written, nullptr)) {
                CloseHandle(g_logFileHandle);
                g_logFileHandle = INVALID_HANDLE_VALUE;
            }
        }
    }
    if (g_logLockInit) LeaveCriticalSection(&g_logLock);
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
// Verified Steam -> Epic RVA & signature tables (binary-audited against HLLEpicGamesStore-Win64-Shipping.exe)
struct RvaPair { uintptr_t steam; uintptr_t epic; };
constexpr RvaPair kEpicRvaMap[] = {
    { 0x005BC410u, 0x005BC410u },
    { 0x005CC7F0u, 0x005CC7F0u },
    { 0x005CC880u, 0x005CC880u },
    { 0x005CDCC0u, 0x005CDCC0u },
    { 0x00601970u, 0x00601970u },
    { 0x00603490u, 0x00603490u },
    { 0x009240F0u, 0x00924100u },
    { 0x00998670u, 0x00998680u },
    { 0x00998730u, 0x00998740u },
    { 0x009D6800u, 0x009D6810u },
    { 0x009D6F40u, 0x009D6F50u },
    { 0x009ED820u, 0x009ED830u },
    { 0x009FADFDu, 0x009FAE0Du },
    { 0x009FB3F8u, 0x009FB408u },
    { 0x009FB50Du, 0x009FB51Du },
    { 0x009FB73Au, 0x009FB74Au },
    { 0x00A0D080u, 0x00A0D090u },
    { 0x00A0E950u, 0x00A0E960u },
    { 0x00A0F320u, 0x00A0F330u },
    { 0x00A0F560u, 0x00A0F570u },
    { 0x00A14470u, 0x00A14480u },
    { 0x00A17F60u, 0x00A17F70u },
    { 0x00A18360u, 0x00A18370u },
    { 0x00A185E0u, 0x00A185F0u },
    { 0x00A18650u, 0x00A18660u },
    { 0x00A62290u, 0x00A622A0u },
    { 0x00A7CFD0u, 0x00A7CFE0u },
    { 0x00A7E230u, 0x00A7E240u },
    { 0x00A8D1E0u, 0x00A8D1F0u },
    { 0x00A8E810u, 0x00A8E820u },
    { 0x00A8FEA0u, 0x00A8FEB0u },
    { 0x00A8FF30u, 0x00A8FF40u },
    { 0x00A91B60u, 0x00A91B70u },
    { 0x00A96BE6u, 0x00A96BF6u },
    { 0x00A97E50u, 0x00A97E60u },
    { 0x00A994B0u, 0x00A994C0u },
    { 0x00B08090u, 0x00B080A0u },
    { 0x00B2F450u, 0x00B2FF40u },
    { 0x00B30050u, 0x00B30B40u },
    { 0x00B31090u, 0x00B31B80u },
    { 0x00B31145u, 0x00B31C35u },
    { 0x00B33D00u, 0x00B347F0u },
    { 0x00B346C0u, 0x00B351B0u },
    { 0x00B3B7E0u, 0x00B3C2D0u },
    { 0x00B3FA80u, 0x00B40570u },
    { 0x00B40440u, 0x00B40F30u },
    { 0x00B55180u, 0x00B55E00u },
    { 0x00B56160u, 0x00B56DE0u },
    { 0x00B561B0u, 0x00B56E30u },
    { 0x00B562C0u, 0x00B56F40u },
    { 0x00B569F0u, 0x00B57670u },
    { 0x00B56A60u, 0x00B576E0u },
    { 0x00B58B50u, 0x00B597D0u },
    { 0x00B597E0u, 0x00B5A460u },
    { 0x00B5AD80u, 0x00B5BA00u },
    { 0x00B5E970u, 0x00B5F5F0u },
    { 0x00B6A380u, 0x00B6B000u },
    { 0x00B6CD30u, 0x00B6D9B0u },
    { 0x00B7C730u, 0x00B7D3B0u },
    { 0x00B7CAB0u, 0x00B7D730u },
    { 0x00B841D0u, 0x00B84E50u },
    { 0x00B854E0u, 0x00B86160u },
    { 0x00B8B730u, 0x00B8C3B0u },
    { 0x00B8C870u, 0x00B8D4F0u },
    { 0x00B8DF70u, 0x00B8EBF0u },
    { 0x00B8E300u, 0x00B8EF80u },
    { 0x00B8EAB0u, 0x00B8F730u },
    { 0x00B8F0C0u, 0x00B8FD40u },
    { 0x00B9467Eu, 0x00B952FEu },
    { 0x00B94BC0u, 0x00B95840u },
    { 0x00B94D25u, 0x00B959A5u },
    { 0x00B956A0u, 0x00B96320u },
    { 0x00B95A30u, 0x00B966B0u },
    { 0x00BA70A0u, 0x00BA7D20u },
    { 0x00BA71C0u, 0x00BA7E40u },
    { 0x00BA75E0u, 0x00BA8260u },
    { 0x00BA7C21u, 0x00BA88A1u },
    { 0x00BA7E56u, 0x00BA8AD6u },
    { 0x00BC8DF0u, 0x00BC9A70u },
    { 0x00BC9590u, 0x00BCA210u },
    { 0x00BC96C0u, 0x00BCA340u },
    { 0x00BC97A6u, 0x00BCA426u },
    { 0x00BC9820u, 0x00BCA4A0u },
    { 0x00BD912Eu, 0x00BD9DAEu },
    { 0x00BDC010u, 0x00BDCC90u },
    { 0x00BDDA60u, 0x00BDE6E0u },
    { 0x00BE6DBEu, 0x00BE7A3Eu },
    { 0x00BEC4E0u, 0x00BED160u },
    { 0x00BED030u, 0x00BEDCB0u },
    { 0x00BED118u, 0x00BEDD98u },
    { 0x00BED11Eu, 0x00BEDD9Eu },
    { 0x00BEDAB5u, 0x00BEE735u },
    { 0x00BEDABBu, 0x00BEE73Bu },
    { 0x00BEDE80u, 0x00BEEB00u },
    { 0x00BEDE86u, 0x00BEEB06u },
    { 0x00BEDEB9u, 0x00BEEB39u },
    { 0x00BEDEBFu, 0x00BEEB3Fu },
    { 0x00BEE071u, 0x00BEECF1u },
    { 0x00BEE077u, 0x00BEECF7u },
    { 0x00BEE6FDu, 0x00BEF37Du },
    { 0x00BEE703u, 0x00BEF383u },
    { 0x00BF6120u, 0x00BF6DA0u },
    { 0x00BF6180u, 0x00BF6E00u },
    { 0x00BFD6B0u, 0x00BFE330u },
    { 0x00BFE1A0u, 0x00BFEE20u },
    { 0x00C091D0u, 0x00C09E50u },
    { 0x00C09F50u, 0x00C0ABD0u },
    { 0x00C0A830u, 0x00C0B4B0u },
    { 0x00C0C6F0u, 0x00C0D370u },
    { 0x00C0CCA0u, 0x00C0D920u },
    { 0x00C0FAD0u, 0x00C10750u },
    { 0x00C0FBB0u, 0x00C10830u },
    { 0x00C0FF60u, 0x00C10BE0u },
    { 0x00C15E20u, 0x00C16AA0u },
    { 0x00C1F950u, 0x00C205D0u },
    { 0x00C21B00u, 0x00C22780u },
    { 0x00C24C30u, 0x00C258B0u },
    { 0x00C26860u, 0x00C274E0u },
    { 0x00C27550u, 0x00C281D0u },
    { 0x00C27E3Du, 0x00C28ABDu },
    { 0x00C286F0u, 0x00C29370u },
    { 0x00C2A8E0u, 0x00C2B560u },
    { 0x00C2B680u, 0x00C2C300u },
    { 0x00C84710u, 0x00C85390u },
    { 0x00CC0FC0u, 0x00CC0CC0u },
    { 0x00CC1600u, 0x00CC1300u },
    { 0x00CC1C30u, 0x00CC1930u },
    { 0x00CC3630u, 0x00CC3330u },
    { 0x00CC45C0u, 0x00CC42C0u },
    { 0x00CC5690u, 0x00CC5390u },
    { 0x00CC5EC0u, 0x00CC5BC0u },
    { 0x00D1CAF0u, 0x00D1C7F0u },
    { 0x00D26D40u, 0x00D26A40u },
    { 0x00D4A590u, 0x00D4A290u },
    { 0x00D87EE0u, 0x00D87580u },
    { 0x00D8AD10u, 0x00D8A3B0u },
    { 0x00D97971u, 0x00D97011u },
    { 0x00D98681u, 0x00D97D21u },
    { 0x00D995D0u, 0x00D98C80u },
    { 0x00D99E50u, 0x00D994E0u },
    { 0x00DBB580u, 0x00DBAC10u },
    { 0x00DD72E0u, 0x00DD6970u },
    { 0x00DDA8C0u, 0x00DD9F50u },
    { 0x00DDDF20u, 0x00DDD5B0u },
    { 0x00DDF690u, 0x00DDED20u },
    { 0x00DE2910u, 0x00DE1FA0u },
    { 0x00DE30C0u, 0x00DE2750u },
    { 0x00DE3F60u, 0x00DE35F0u },
    { 0x00DE4520u, 0x00DE3BB0u },
    { 0x00DE6120u, 0x00DE57B0u },
    { 0x00DE8330u, 0x00DE79C0u },
    { 0x00DEA780u, 0x00DE9E10u },
    { 0x00DEAB00u, 0x00DEA190u },
    { 0x00DEC110u, 0x00DEB7A0u },
    { 0x00DEC7E0u, 0x00DEBE70u },
    { 0x00DED680u, 0x00DECD10u },
    { 0x00DEDCF0u, 0x00DED380u },
    { 0x00DEF7C0u, 0x00DEEE50u },
    { 0x00DEF850u, 0x00DEEEE0u },
    { 0x00DF7890u, 0x00DF6F20u },
    { 0x00E19EA0u, 0x00E19530u },
    { 0x00E1A360u, 0x00E199F0u },
    { 0x00E1DAC0u, 0x00E1D150u },
    { 0x00E1FE10u, 0x00E1F4A0u },
    { 0x00E21050u, 0x00E206E0u },
    { 0x00E23170u, 0x00E22800u },
    { 0x00E23230u, 0x00E228C0u },
    { 0x00E495A0u, 0x00E48C30u },
    { 0x00E4F8A7u, 0x00E4EF37u },
    { 0x00E4F8ADu, 0x00E4EF3Du },
    { 0x00E58D50u, 0x00E583E0u },
    { 0x00E986E0u, 0x00E97C20u },
    { 0x00E98AD0u, 0x00E98010u },
    { 0x00EAA9A0u, 0x00EA9EE0u },
    { 0x00EB3050u, 0x00EB2590u },
    { 0x00EB5000u, 0x00EB4540u },
    { 0x00EB5BB0u, 0x00EB50F0u },
    { 0x00EB6770u, 0x00EB5CB0u },
    { 0x00EB70F0u, 0x00EB6630u },
    { 0x00EBCA70u, 0x00EBBFB0u },
    { 0x00EC1DE0u, 0x00EC1320u },
    { 0x00EC2300u, 0x00EC1840u },
    { 0x00EC68A0u, 0x00EC5DE0u },
    { 0x00EC74C0u, 0x00EC6A00u },
    { 0x00EC7B60u, 0x00EC70A0u },
    { 0x00EC7C20u, 0x00EC7160u },
    { 0x00EC8760u, 0x00EC7CA0u },
    { 0x00EDB980u, 0x00EDAEC0u },
    { 0x00EDEBF0u, 0x00EDE130u },
    { 0x00EE18D0u, 0x00EE0E10u },
    { 0x00EE4840u, 0x00EE3D80u },
    { 0x00EE4C30u, 0x00EE4170u },
    { 0x00EF7950u, 0x00EF6E90u },
    { 0x00EFB8E0u, 0x00EFAE20u },
    { 0x00F16540u, 0x00F15A40u },
    { 0x00F1F9A0u, 0x00F1EEA0u },
    { 0x00F2EFD0u, 0x00F2E4D0u },
    { 0x00F4BE20u, 0x00F4B1D0u },
    { 0x00F4F830u, 0x00F4EBE0u },
    { 0x00F51CF0u, 0x00F510A0u },
    { 0x00F58FA0u, 0x00F58350u },
    { 0x00F5B290u, 0x00F5A640u },
    { 0x00F5C760u, 0x00F5BB10u },
    { 0x00F69230u, 0x00F685E0u },
    { 0x00F6C370u, 0x00F6B720u },
    { 0x00F746B0u, 0x00F73A60u },
    { 0x00F7AD00u, 0x00F7A0B0u },
    { 0x00F7DE30u, 0x00F7D1E0u },
    { 0x00F7F880u, 0x00F7EC30u },
    { 0x00F82CF0u, 0x00F820A0u },
    { 0x00F8A200u, 0x00F895B0u },
    { 0x00F8A420u, 0x00F897D0u },
    { 0x00F8A780u, 0x00F89B30u },
    { 0x00F8A980u, 0x00F89D30u },
    { 0x00F8ABD0u, 0x00F89F80u },
    { 0x00FA7FF0u, 0x00FA73A0u },
    { 0x00FD4E10u, 0x00FD41C0u },
    { 0x01042730u, 0x01041AE0u },
    { 0x010E3BE4u, 0x010E2FE4u },
    { 0x012D4130u, 0x012D3530u },
    { 0x012D413Fu, 0x012D353Fu },
    { 0x012D416Eu, 0x012D356Eu },
    { 0x020EE440u, 0x020ED7E0u },
    { 0x020EE530u, 0x020ED8D0u },
    { 0x020F8590u, 0x020F7930u },
    { 0x0212B8E0u, 0x0212AC80u },
    { 0x02217FC0u, 0x02217330u },
    { 0x022EECC0u, 0x022EE030u },
    { 0x022F1F70u, 0x022F12E0u },
    { 0x02301F10u, 0x02301280u },
    { 0x0230D070u, 0x0230C3E0u },
    { 0x0230F870u, 0x0230EBE0u },
    { 0x024096B0u, 0x02408A20u },
    { 0x02439830u, 0x02438BA0u },
    { 0x02466A30u, 0x02465DA0u },
    { 0x024733C0u, 0x02472730u },
    { 0x024786B0u, 0x02477A20u },
    { 0x0248B770u, 0x0248AAE0u },
    { 0x0248BF40u, 0x0248B2B0u },
    { 0x024E17C0u, 0x024E0B00u },
    { 0x0256B330u, 0x0256A670u },
    { 0x02574090u, 0x025733D0u },
    { 0x0257BFA0u, 0x0257B2E0u },
    { 0x02580F00u, 0x02580240u },
    { 0x0267F430u, 0x0267E770u },
    { 0x02760F20u, 0x02760260u },
    { 0x02767E20u, 0x02767160u },
    { 0x027C4370u, 0x027C36B0u },
    { 0x027C65A0u, 0x027C58E0u },
    { 0x027C6F00u, 0x027C6240u },
    { 0x029A1E40u, 0x029A1180u },
    { 0x02ACE410u, 0x02ACD750u },
    { 0x02AD2C10u, 0x02AD1F50u },
    { 0x032560C8u, 0x032550E8u },
    { 0x032560D0u, 0x032550F0u },
    { 0x033442C8u, 0x033432E8u },
    { 0x033442D0u, 0x033432F0u },
    { 0x0334FBA0u, 0x0334EBC0u },
    { 0x0334FC08u, 0x0334EC28u },
    { 0x03355F70u, 0x03354F90u },
    { 0x033561B8u, 0x033551D8u },
    { 0x03356548u, 0x03355568u },
    { 0x03356608u, 0x03355628u },
    { 0x033566E8u, 0x03355708u },
    { 0x03356740u, 0x03355760u },
    { 0x03356868u, 0x03355888u },
    { 0x033569E0u, 0x03355A00u },
    { 0x0335D588u, 0x0335C5A8u },
    { 0x0335E738u, 0x0335D758u },
    { 0x0335E998u, 0x0335D9B8u },
    { 0x0335F178u, 0x0335E198u },
    { 0x0335F3D8u, 0x0335E3F8u },
    { 0x03361038u, 0x03360058u },
    { 0x03361298u, 0x033602B8u },
    { 0x03361AB0u, 0x03360AD0u },
    { 0x033627C0u, 0x033617E0u },
    { 0x03377368u, 0x03376388u },
    { 0x03377410u, 0x03376430u },
    { 0x03377550u, 0x03376570u },
    { 0x033775B0u, 0x033765D0u },
    { 0x03377D50u, 0x03376D70u },
    { 0x03377DF8u, 0x03376E18u },
    { 0x03377F38u, 0x03376F58u },
    { 0x03377F98u, 0x03376FB8u },
    { 0x03378738u, 0x03377758u },
    { 0x033787E0u, 0x03377800u },
    { 0x03378920u, 0x03377940u },
    { 0x03378980u, 0x033779A0u },
    { 0x03379AB8u, 0x03378AD8u },
    { 0x03379B60u, 0x03378B80u },
    { 0x03379CA0u, 0x03378CC0u },
    { 0x03379D00u, 0x03378D20u },
    { 0x03379D08u, 0x03378D28u },
    { 0x0337A4A0u, 0x033794C0u },
    { 0x0337A548u, 0x03379568u },
    { 0x0337A688u, 0x033796A8u },
    { 0x0337A6E8u, 0x03379708u },
    { 0x0337A6F0u, 0x03379710u },
    { 0x0337B2D0u, 0x0337A2F0u },
    { 0x0337B378u, 0x0337A398u },
    { 0x0337B4B8u, 0x0337A4D8u },
    { 0x0337B518u, 0x0337A538u },
    { 0x0337B9D0u, 0x0337A9F0u },
    { 0x03381AA0u, 0x03380AC0u },
    { 0x03392948u, 0x03391968u },
    { 0x033929F0u, 0x03391A10u },
    { 0x03392B30u, 0x03391B50u },
    { 0x03392B90u, 0x03391BB0u },
    { 0x033947A0u, 0x033937C0u },
    { 0x03397F00u, 0x03396F20u },
    { 0x03397FA8u, 0x03396FC8u },
    { 0x03398148u, 0x03397168u },
    { 0x0339CF30u, 0x0339BF50u },
    { 0x0339D058u, 0x0339C078u },
    { 0x0339E540u, 0x0339D560u },
    { 0x033A1128u, 0x033A0148u },
    { 0x033A1250u, 0x033A0270u },
    { 0x033A45E8u, 0x033A3608u },
    { 0x033A4E90u, 0x033A3EB0u },
    { 0x033A5738u, 0x033A4758u },
    { 0x033A57B0u, 0x033A47D0u },
    { 0x033A5860u, 0x033A4880u },
    { 0x033A7930u, 0x033A6950u },
    { 0x033A7CC8u, 0x033A6CE8u },
    { 0x033A9578u, 0x033A8598u },
    { 0x033B18B0u, 0x033B08D0u },
    { 0x033B1990u, 0x033B09B0u },
    { 0x033B3EC0u, 0x033B2EE0u },
    { 0x033B3EC8u, 0x033B2EE8u },
    { 0x033B4068u, 0x033B3088u },
    { 0x033B5EC8u, 0x033B4EE8u },
    { 0x033B6C40u, 0x033B5C60u },
    { 0x033B6C48u, 0x033B5C68u },
    { 0x033B6C50u, 0x033B5C70u },
    { 0x033BB0C0u, 0x033BA0E0u },
    { 0x033BB0D8u, 0x033BA0F8u },
    { 0x033BB748u, 0x033BA768u },
    { 0x033BB760u, 0x033BA780u },
    { 0x033BC068u, 0x033BB088u },
    { 0x033BC080u, 0x033BB0A0u },
    { 0x033BC7C0u, 0x033BB7E0u },
    { 0x033BC7D8u, 0x033BB7F8u },
    { 0x033BCFA0u, 0x033BBFC0u },
    { 0x033BCFB8u, 0x033BBFD8u },
    { 0x033BD6F0u, 0x033BC710u },
    { 0x033BD708u, 0x033BC728u },
    { 0x033BDE80u, 0x033BCEA0u },
    { 0x033BDE98u, 0x033BCEB8u },
    { 0x033BE668u, 0x033BD688u },
    { 0x033BE680u, 0x033BD6A0u },
    { 0x033BED00u, 0x033BDD20u },
    { 0x033BED18u, 0x033BDD38u },
    { 0x033BF410u, 0x033BE430u },
    { 0x033BF428u, 0x033BE448u },
    { 0x033BFC10u, 0x033BEC30u },
    { 0x033BFC28u, 0x033BEC48u },
    { 0x033C02B8u, 0x033BF2D8u },
    { 0x033C02D0u, 0x033BF2F0u },
    { 0x033C0978u, 0x033BF998u },
    { 0x033C0990u, 0x033BF9B0u },
    { 0x033C10E8u, 0x033C0108u },
    { 0x033C48D8u, 0x033C38F8u },
    { 0x033C5990u, 0x033C49B0u },
    { 0x033C5998u, 0x033C49B8u },
    { 0x033E4338u, 0x033E3058u },
    { 0x033E5BC8u, 0x033E48E8u },
    { 0x033E65F8u, 0x033E5318u },
    { 0x033E6AC0u, 0x033E57E0u },
    { 0x033E74A0u, 0x033E61C0u },
    { 0x033E8348u, 0x033E7068u },
    { 0x033E91C8u, 0x033E7EE8u },
    { 0x033E9C00u, 0x033E8920u },
    { 0x033FFFF0u, 0x033FED10u },
    { 0x034001F0u, 0x033FEF10u },
    { 0x03403888u, 0x034025A8u },
    { 0x03420F98u, 0x0341FAF8u },
    { 0x03421D50u, 0x034208B0u },
    { 0x03422FB8u, 0x03421B18u },
    { 0x034230E0u, 0x03421C40u },
    { 0x03423218u, 0x03421D78u },
    { 0x034239B0u, 0x03422510u },
    { 0x03423AD8u, 0x03422638u },
    { 0x03423C10u, 0x03422770u },
    { 0x034244A8u, 0x03423008u },
    { 0x034245D0u, 0x03423130u },
    { 0x03424708u, 0x03423268u },
    { 0x03425090u, 0x03423BF0u },
    { 0x034251B8u, 0x03423D18u },
    { 0x034252F0u, 0x03423E50u },
    { 0x03425FE0u, 0x03424B40u },
    { 0x03426108u, 0x03424C68u },
    { 0x03426240u, 0x03424DA0u },
    { 0x03427EF8u, 0x03426A58u },
    { 0x03428020u, 0x03426B80u },
    { 0x03428158u, 0x03426CB8u },
    { 0x034288D0u, 0x03427430u },
    { 0x034289F8u, 0x03427558u },
    { 0x03428B30u, 0x03427690u },
    { 0x034292D8u, 0x03427E38u },
    { 0x03429400u, 0x03427F60u },
    { 0x03429538u, 0x03428098u },
    { 0x03429D38u, 0x03428898u },
    { 0x03429E60u, 0x034289C0u },
    { 0x03429F98u, 0x03428AF8u },
    { 0x0342A718u, 0x03429278u },
    { 0x0342A840u, 0x034293A0u },
    { 0x0342A978u, 0x034294D8u },
    { 0x0342F328u, 0x0342DE88u },
    { 0x0342FF30u, 0x0342EA90u },
    { 0x03430240u, 0x0342EDA0u },
    { 0x034305F0u, 0x0342F150u },
    { 0x03430900u, 0x0342F460u },
    { 0x03430F58u, 0x0342FAB8u },
    { 0x03431268u, 0x0342FDC8u },
    { 0x03431688u, 0x034301E8u },
    { 0x03431998u, 0x034304F8u },
    { 0x03431A08u, 0x03430568u },
    { 0x03431D30u, 0x03430890u },
    { 0x03432040u, 0x03430BA0u },
    { 0x03432508u, 0x03431068u },
    { 0x03432818u, 0x03431378u },
    { 0x03432BB0u, 0x03431710u },
    { 0x03432EC0u, 0x03431A20u },
    { 0x03433648u, 0x034321A8u },
    { 0x03433650u, 0x034321B0u },
    { 0x03433AE0u, 0x03432640u },
    { 0x03433DF0u, 0x03432950u },
    { 0x03434178u, 0x03432CD8u },
    { 0x03434488u, 0x03432FE8u },
    { 0x0343E428u, 0x0343CF88u },
    { 0x03443CE0u, 0x03442840u },
    { 0x03444578u, 0x034430D8u },
    { 0x03482518u, 0x03481078u },
    { 0x03482DC0u, 0x03481920u },
    { 0x03482E38u, 0x03481998u },
    { 0x03482EE8u, 0x03481A48u },
    { 0x034B96E8u, 0x034B8248u },
    { 0x034B99F8u, 0x034B8558u },
    { 0x034D5D18u, 0x034D4878u },
    { 0x03545728u, 0x03544288u },
    { 0x035457D0u, 0x03544330u },
    { 0x03545910u, 0x03544470u },
    { 0x03545970u, 0x035444D0u },
    { 0x03546118u, 0x03544C78u },
    { 0x035461C0u, 0x03544D20u },
    { 0x03546300u, 0x03544E60u },
    { 0x03546360u, 0x03544EC0u },
    { 0x03573750u, 0x03572280u },
    { 0x035BF848u, 0x035BE378u },
    { 0x035C00F0u, 0x035BEC20u },
    { 0x035C0168u, 0x035BEC98u },
    { 0x035C0218u, 0x035BED48u },
    { 0x035C9E70u, 0x035C89A0u },
    { 0x03A45C38u, 0x03A44768u },
    { 0x03A464E0u, 0x03A45010u },
    { 0x03A46558u, 0x03A45088u },
    { 0x03A46608u, 0x03A45138u },
    { 0x044C6C30u, 0x044C5A70u },
    { 0x044C6C38u, 0x044C5A78u },
    { 0x044C6C40u, 0x044C5A80u },
    { 0x0456A800u, 0x04569640u },
    { 0x045AC258u, 0x045AB098u },
    { 0x045AC260u, 0x045AB0A0u },
    { 0x045E3730u, 0x045E2570u },
    { 0x045E3740u, 0x045E2580u },
    { 0x0460F740u, 0x0460E580u },
    { 0x0460F754u, 0x0460E594u },
    { 0x0472C160u, 0x0472AFA0u },
    { 0x047320A0u, 0x04730EE0u },
    { 0x047320A8u, 0x04730EE8u },
    { 0x047320B0u, 0x04730EF0u },
};

struct EpicSigOverride { uintptr_t epicRva; uint8_t len; uint8_t bytes[40]; };
constexpr EpicSigOverride kEpicSigOverrides[] = {
    { 0x005CC7F0u, 40, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0xDA, 0x41, 0x8B, 0xF0, 0x48, 0x8B, 0xF9, 0x85, 0xD2, 0x74, 0x1E, 0x48, 0x8B, 0xCB, 0x33, 0xD2, 0x48, 0xC1, 0xE1, 0x04, 0xE8, 0xB6, 0x34 } },
    { 0x005CC880u, 40, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0xDA, 0x41, 0x8B, 0xF0, 0x48, 0x8B, 0xF9, 0x85, 0xD2, 0x74, 0x1C, 0x48, 0x8B, 0xCB, 0x33, 0xD2, 0x48, 0x03, 0xC9, 0xE8, 0x27, 0x34, 0xA3 } },
    { 0x009D6F50u, 24, { 0x40, 0x55, 0x53, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0xA0, 0xFE, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x60, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x5E, 0xB7 } },
    { 0x00A8FEB0u, 24, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x32, 0xF8, 0xFF, 0xFF, 0x48, 0x8B, 0xCB, 0x48, 0x83, 0xC4, 0x20, 0x5B, 0xE9, 0xB5 } },
    { 0x00A97E60u, 24, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x82, 0x26, 0x98, 0x01, 0x48, 0x8B, 0x83, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0 } },
    { 0x00B2FF40u, 24, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xDA, 0xFF, 0x90, 0x50, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0xE8, 0x26, 0xA0 } },
    { 0x00B31C35u, 17, { 0x48, 0x8B, 0xCB, 0xE8, 0x43, 0xF6, 0x7C, 0x01, 0x83, 0xF8, 0x02, 0x0F, 0x84, 0xC0, 0x01, 0x00, 0x00 } },
    { 0x00B351B0u, 24, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xF9, 0xE8, 0xAE, 0x54, 0xA3, 0x01, 0x8B, 0x8F, 0xE8, 0x00, 0x00, 0x00 } },
    { 0x00B40F30u, 24, { 0x40, 0x56, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x81, 0xC0, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xF1, 0x48, 0x3B, 0x05, 0xA6, 0xFF } },
    { 0x00B55E00u, 24, { 0x4C, 0x8B, 0x81, 0x60, 0x03, 0x00, 0x00, 0x4D, 0x85, 0xC0, 0x74, 0x5F, 0x41, 0x8B, 0x48, 0x0C, 0x3B, 0x0D, 0x7E, 0x87, 0xAB, 0x03, 0x7D, 0x38 } },
    { 0x00B5A460u, 24, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x72, 0x47, 0x7B, 0x01, 0x48, 0x8B, 0xCB, 0xE8, 0xFA, 0x64, 0xFF, 0xFF, 0x48, 0x8B } },
    { 0x00B5BA00u, 24, { 0x4C, 0x8B, 0xDC, 0x55, 0x49, 0x8D, 0x6B, 0xA1, 0x48, 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xB2, 0x6C, 0x93, 0x03, 0x48, 0x33 } },
    { 0x00B8FD40u, 24, { 0x40, 0x55, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB1, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x72, 0x29, 0x90, 0x03, 0x48, 0x33 } },
    { 0x00BA7E40u, 16, { 0xE8, 0xCB, 0xEC, 0xE9, 0xFF, 0x41, 0x0F, 0xB6, 0x8E, 0xA1, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x74 } },
    { 0x00BA88A1u, 16, { 0xE8, 0x6A, 0xE2, 0xE9, 0xFF, 0x84, 0xC0, 0x74, 0x0A, 0x33, 0xFF, 0x48, 0x89, 0x3B, 0xE9, 0xCB } },
    { 0x00BA8AD6u, 16, { 0xE8, 0x35, 0xE0, 0xE9, 0xFF, 0x84, 0xC0, 0x74, 0x0A, 0x33, 0xFF, 0x48, 0x89, 0x3B, 0xE9, 0x0B } },
    { 0x00BCA426u, 32, { 0x48, 0x8B, 0xCF, 0xE8, 0x52, 0x6E, 0x73, 0x01, 0x83, 0xF8, 0x02, 0x75, 0x48, 0x48, 0x8B, 0x07, 0x48, 0x8B, 0xCF, 0xFF, 0x90, 0x50, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0x33, 0xD2, 0xE8, 0xB7 } },
    { 0x00BF6E00u, 16, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xA2, 0x06, 0x83, 0x01, 0x48, 0x8B } },
    { 0x00DECD10u, 16, { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xE8, 0xBE, 0xDD } },
    { 0x00E97C20u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0x10, 0x63 } },
    { 0x00E98010u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x0E, 0x63 } },
    { 0x00EA9EE0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA7, 0x03, 0x62, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EB2590u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x87, 0x61 } },
    { 0x00EB4540u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x47, 0x6B, 0x61 } },
    { 0x00EB50F0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA7, 0x60, 0x61 } },
    { 0x00EB5CB0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0x55, 0x61 } },
    { 0x00EB6630u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0x4C, 0x61, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EC1320u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x8F, 0xAE, 0x60 } },
    { 0x00EC1840u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xAA, 0x60 } },
    { 0x00EC5DE0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x47, 0x6C, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EC6A00u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xB7, 0x60, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EC70A0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x7F, 0x5A, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EC7160u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA7, 0x59, 0x60, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EC7CA0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0x4F, 0x60 } },
    { 0x00EDAEC0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0x2F, 0x5F } },
    { 0x00EDE130u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0x01, 0x5F } },
    { 0x00EE0E10u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xD8, 0x5E, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EE3D80u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x67, 0xA9, 0x5E, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00EE4170u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xCF, 0xA5, 0x5E } },
    { 0x00EFAE20u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x07, 0x5E, 0x5D } },
    { 0x00F15A40u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x37, 0xCD, 0x5B } },
    { 0x00F1EEA0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xC7, 0x46, 0x5B } },
    { 0x00F2E4D0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x2F, 0x61, 0x5A, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F4B1D0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x67, 0xD4, 0x58 } },
    { 0x00F4EBE0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x9E, 0x58 } },
    { 0x00F510A0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x80, 0x58, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F58350u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x9F, 0x12, 0x58 } },
    { 0x00F5A640u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0xF4, 0x57, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F5BB10u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0xE1, 0x57, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F685E0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x24, 0x57 } },
    { 0x00F73A60u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x37, 0x7F, 0x56, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F7A0B0u, 24, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x5F, 0x21, 0x56, 0x03, 0x48, 0x85, 0xC0, 0x0F, 0x85, 0x90, 0x00 } },
    { 0x00F7D1E0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x87, 0xF3, 0x55 } },
    { 0x00F7EC30u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0xDC, 0x55 } },
    { 0x00F895B0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x5F, 0x47, 0x55 } },
    { 0x00F897D0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xEF, 0x45, 0x55 } },
    { 0x00F89B30u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xFF, 0x42, 0x55 } },
    { 0x00F89D30u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x47, 0x41, 0x55 } },
    { 0x00F89F80u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x3F, 0x55 } },
    { 0x00FA73A0u, 8, { 0x48, 0x8B, 0x05, 0xC9, 0x1F, 0x54, 0x03, 0xC3 } },
    { 0x00FD41C0u, 16, { 0x48, 0x83, 0xEC, 0x38, 0x48, 0x83, 0x3D, 0x74, 0x54, 0x59, 0x03, 0x00, 0x0F, 0x85, 0x42, 0x01 } },
    { 0x010E2FE4u, 16, { 0x80, 0x3D, 0x85, 0xF5, 0x4F, 0x03, 0x00, 0x74, 0x09, 0x48, 0x8D, 0x05, 0x8C, 0xF5, 0x4F, 0x03 } },
    { 0x012D353Fu, 8, { 0x3B, 0x0D, 0x4F, 0xB0, 0x33, 0x03, 0x7D, 0x4E } },
    { 0x012D356Eu, 8, { 0x48, 0x8B, 0x05, 0x0B, 0xB0, 0x33, 0x03, 0x4A } },
    { 0x0230C3E0u, 24, { 0x40, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F, 0x29, 0xB4, 0x24, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD0, 0x62, 0x18, 0x02 } },
    { 0x025733D0u, 16, { 0x48, 0x8B, 0x81, 0x70, 0x02, 0x00, 0x00, 0x48, 0x3B, 0x05, 0x12, 0xDB, 0x1B, 0x02, 0x74, 0x0B } },
    { 0x02ACD750u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0xEA, 0xC8 } },
    { 0x02AD1F50u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x3F, 0xA7, 0xC8 } },
};

HLLBuild::Target g_buildTarget = HLLBuild::Target::Unknown;

uintptr_t ResolveRva(uintptr_t steamRva) {
    if (g_buildTarget == HLLBuild::Target::Steam) return steamRva;
    if (g_buildTarget != HLLBuild::Target::Epic)  return 0;
    size_t lo = 0;
    size_t hi = sizeof(kEpicRvaMap) / sizeof(kEpicRvaMap[0]);
    while (lo < hi) {
        const size_t mid = lo + ((hi - lo) >> 1);
        if (kEpicRvaMap[mid].steam < steamRva) lo = mid + 1;
        else hi = mid;
    }
    if (lo < sizeof(kEpicRvaMap) / sizeof(kEpicRvaMap[0]) && kEpicRvaMap[lo].steam == steamRva) {
        return kEpicRvaMap[lo].epic;
    }
    return 0; // Fail-closed: never silently apply a Steam RVA on Epic
}

const uint8_t* LookupEpicSigBytes(uintptr_t epicRva, size_t len) {
    for (size_t i = 0; i < sizeof(kEpicSigOverrides) / sizeof(kEpicSigOverrides[0]); ++i) {
        if (kEpicSigOverrides[i].epicRva == epicRva && kEpicSigOverrides[i].len == len) {
            return kEpicSigOverrides[i].bytes;
        }
    }
    return nullptr;
}

bool CheckBytes(uintptr_t steamRva, const uint8_t* sig, size_t len) {
    const uintptr_t rva = ResolveRva(steamRva);
    if (rva == 0 || rva + len > g_gameImageSize) return false;
    const uint8_t* expected = (g_buildTarget == HLLBuild::Target::Epic)
        ? LookupEpicSigBytes(rva, len) : nullptr;
    if (!expected) expected = sig;
    return std::memcmp(reinterpret_cast<const void*>(g_gameBase + rva), expected, len) == 0;
}

bool PatchVTableSlot(uintptr_t slotSteamRva, uintptr_t expectedTargetSteamRva, void* replacement, const char* label) {
    if (g_patchCount >= kMaxPatches) {
        LogMsg("ERROR: patch table full for %s", label);
        return false;
    }
    const uintptr_t slotRva = ResolveRva(slotSteamRva);
    const uintptr_t expectedTargetRva = ResolveRva(expectedTargetSteamRva);
    if (slotRva == 0 || expectedTargetRva == 0 || slotRva + sizeof(void*) > g_gameImageSize) {
        LogMsg("ERROR: slot RVA 0x%llX (resolved 0x%llX -> 0x%llX) invalid for %s",
            static_cast<unsigned long long>(slotSteamRva),
            static_cast<unsigned long long>(slotRva),
            static_cast<unsigned long long>(expectedTargetRva), label);
        return false;
    }
    void** slot = reinterpret_cast<void**>(g_gameBase + slotRva);
    void* expected = reinterpret_cast<void*>(g_gameBase + expectedTargetRva);
    void* current = *slot;
    if (current != expected) {
        LogMsg("ERROR: vtable mismatch at %s (RVA 0x%llX): expected 0x%p, found 0x%p",
            label, static_cast<unsigned long long>(slotRva), expected, current);
        return false;
    }

    DWORD oldProt = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProt)) {
        LogMsg("ERROR: VirtualProtect(RW) failed for %s (err=%lu)", label, GetLastError());
        return false;
    }
    *slot = replacement;
    DWORD dummy = 0;
    VirtualProtect(slot, sizeof(void*), oldProt, &dummy);

    g_patches[g_patchCount++] = PatchRecord{ slot, expected, replacement };
    return true;
}

struct CodePatchRecord {
    uint8_t* addr;
    size_t   len;
    uint8_t  orig[24];
};
constexpr size_t kMaxCodePatches = 32;
CodePatchRecord g_codePatches[kMaxCodePatches]{};
size_t          g_codePatchCount = 0;

bool PatchCodeBytes(uintptr_t steamRva, size_t offsetInSite, const uint8_t* newBytes, size_t len, const char* label) {
    if (!newBytes || len == 0 || len > 24 || g_codePatchCount >= kMaxCodePatches) {
        LogMsg("ERROR: code patch invalid/full for %s", label);
        return false;
    }
    const uintptr_t rva = ResolveRva(steamRva);
    if (rva == 0 || rva + offsetInSite + len > g_gameImageSize) {
        LogMsg("ERROR: code patch RVA 0x%llX invalid for %s", static_cast<unsigned long long>(steamRva), label);
        return false;
    }
    uint8_t* dst = reinterpret_cast<uint8_t*>(g_gameBase + rva + offsetInSite);
    CodePatchRecord rec{};
    rec.addr = dst;
    rec.len  = len;
    std::memcpy(rec.orig, dst, len);

    DWORD oldProt = 0;
    if (!VirtualProtect(dst, len, PAGE_EXECUTE_READWRITE, &oldProt)) {
        LogMsg("ERROR: VirtualProtect(RWX) failed for %s (err=%lu)", label, GetLastError());
        return false;
    }
    std::memcpy(dst, newBytes, len);
    DWORD dummy = 0;
    VirtualProtect(dst, len, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), dst, len);
    FlushInstructionCache(GetCurrentProcess(), dst, len);

    g_codePatches[g_codePatchCount++] = rec;
    return true;
}

bool ReadUObjectNameSafe(void* obj, char* out, size_t outSz);

bool DetectWorldMapName(void* world, char* out, size_t outSz) {
    if (!out || outSz < 2) return false;
    out[0] = '\0';
    if (!world) return false;
    if (ReadUObjectNameSafe(world, out, outSz) && out[0] != '\0' &&
        std::strcmp(out, "None") != 0 && std::strcmp(out, "Untitled") != 0) {
        return true;
    }
    void* outer = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x20);
    char pkg[256] = {};
    if (outer && ReadUObjectNameSafe(outer, pkg, sizeof(pkg)) && pkg[0] != '\0') {
        const char* slash = std::strrchr(pkg, '/');
        const char* base  = slash ? (slash + 1) : pkg;
        if (base[0] != '\0') {
            std::snprintf(out, outSz, "%s", base);
            return true;
        }
    }
    return false;
}

void AiCmdSeedRng(uint64_t seed) {
    uint32_t s = static_cast<uint32_t>(seed ^ (seed >> 32));
    if (s == 0u) s = 0x9E3779B9u;
    g_aiCmdRngState = s;
    for (int i = 0; i < 3; ++i) {
        uint32_t x = g_aiCmdRngState;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        g_aiCmdRngState = (x != 0u) ? x : 0x9E3779B9u;
    }
}

float AiCmdRand01() {
    uint32_t x = g_aiCmdRngState;
    if (x == 0u) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_aiCmdRngState = (x != 0u) ? x : 0x9E3779B9u;
    return static_cast<float>(g_aiCmdRngState >> 8) * (1.0f / 16777216.0f);
}

float AiCmdRandRange(float lo, float hi) {
    return lo + (hi - lo) * AiCmdRand01();
}

void ResetAiCommanderState(bool clearVanillaCd) {
    g_aiCmdGS                = nullptr;
    g_aiCmdNextEvalAt        = 0.0f;
    g_aiCmdTeamNextStrike[0] = 0.0f;
    g_aiCmdTeamNextStrike[1] = 135.0f;
    g_aiCmdTeamNextStrike[2] = 180.0f;
    g_aiCmdEvalTurn          = 0;
    if (clearVanillaCd) {
        g_aiCmdVanillaCd.clear();
    }
    g_aiCmdNextReadyAt.clear();
    g_aiCmdSeenActCnt.clear();
    g_aiCmdVelHist.clear();
    for (int t = 0; t < 3; ++t) {
        g_aiCmdHumanWasCmd[t]   = false;
        g_aiCmdCatalogLogged[t] = false;
        for (int k = 0; k < 5; ++k) {
            g_aiCmdArmedAt[t][k]           = -1.0f;
            g_aiCmdArmedDelay[t][k]        = 0.0f;
            g_aiCmdPatienceSec[t][k]       = 0.0f;
            g_aiCmdLastFiredAt[t][k]       = -9999.0f;
            g_aiCmdPeerDeferUntil[t][k]    = 0.0f;
            g_aiCmdQualityDeferUntil[t][k] = 0.0f;
        }
    }
}

void UnpinAllMatchAssets(const char* reason);
bool IsSafeUObjectLive(void* obj);
bool IsSafeCachedPtrLive(void* obj);
void ResetWaterAndGrSiteState(bool deleteFiles);
void PruneDeadOrigCaches(bool clearWorldActors = false);
void RestoreAllCachedBuildAndTeamState();
void RefreshFactionOverridesFromIni();
void ApplyTeamSwitchSandbox(void* thisGS, bool enabled);
void ApplyHumanHammerBuildPolicy(void* pawn, bool enabled);
void ApplyHumanBlowtorchRepairPolicy(void* pawn, bool enabled, bool hasAuthority, float worldTime);
void TickFastRepairStations(void* world, void* gs, bool enabled, ULONGLONG nowMs);
void TickTankBattleSectorCapture(void* world, void* thisGS, float deltaSeconds, ULONGLONG nowMs);
void PollAutoTestFastRepair(void* world, void* thisGS, ULONGLONG nowMs);
void SyncUpgradeDataSupplies(void* world, bool enabled, bool forceScan);
void ReapplyAllTrackedDispensers(bool enabled);

void ResetPerMapState(void* newGS, void* newWorld, float worldTime, bool resetEngines) {
    UnpinAllMatchAssets("ResetPerMapState");
    PruneDeadOrigCaches(true);
    if (newGS == nullptr || newGS != g_origTeamSwitchGs.gs) {
        g_origTeamSwitchGs = OrigTeamSwitchGsState{};
    }
    g_lastUpgradeDataScanWorld = nullptr;
    g_lastUpgradeDataObjCount  = 0;
    g_lastUpgradeDataScanMs    = 0;
    g_lastUpgradeDataMode      = -1;
    HLLFaction::OnListenServerTick(newWorld, newGS, newGS != nullptr);
    g_activeMapGS              = newGS;
    g_activeMapWorld           = newWorld;
    g_activeMapLastWorldTime   = worldTime;
    g_perfLastWorldTime        = -1.0f;
    g_lastSoloPollMs           = 0;
    g_lastAutotestSpeedPollMs  = 0;
    g_autotestTimeDilationWorld = nullptr;
    g_autotestAppliedSpeed     = 1.0f;
    g_autotestSpeedBoosted     = false;
    g_autotestLowResWorld      = nullptr;
    if (!newWorld) {
        g_autotestLowResApplied = false;
    }
    g_lastAutotestAdvancePollMs = 0;
    g_autotestSecSnap          = AutoTestSectorSnap{};
    if (newGS == nullptr || newGS != g_autotestLayoutGS) {
        g_autotestLayoutGS        = nullptr;
        g_autotestLayoutApplied   = false;
        g_autotestLayoutPosLogged = false;
        g_autotestModeActive      = false;
        for (int r = 0; r < 5; ++r) g_autotestLayoutCols[r] = -1;
    } else {
        g_autotestLayoutPosLogged = false;
        g_autotestModeActive      = true;
    }

    g_lastMatchStateIdx        = 0;
    g_hasLastMatchState        = false;
    g_matchSawInProgress       = false;
    g_lastRemainingTime        = -1;
    g_matchEndedLogged         = false;
    g_matchInitSectorsCaptured = false;
    g_matchInitAxisSectors     = 0;
    g_matchInitAlliesSectors   = 0;
    g_matchInitInPlay          = 0;

    g_timerInitialApplied      = false;
    g_lastAppliedTimerMin      = -1;
    g_lastOffAtkOwnedSectors   = -1;
    g_timerOffAtkTeam          = 0;
    g_timerPhaseStartWorldTime = 0.0f;
    g_timerVanillaDefaultSec   = 0;
    g_timerVanillaRoundTime    = 0;

    g_lastInitGS               = nullptr;
    g_gsWaitTicks              = 0;
    g_lastWarnNoClassGS        = nullptr;
    g_lastSandboxGS            = nullptr;
    g_lastSandboxFullGS        = nullptr;
    g_sandboxTickCounter       = 0;
    g_inMultiPlaneDrop         = false;
    g_inMultiDiveBomb          = false;
    g_inMultiStrafing          = false;
    g_inHowitzerVfx            = false;
    g_inDynSpawnBeginPlay      = false;

    ResetAiCommanderState(true);

    g_lastHumanHitPawn         = nullptr;
    g_lastHumanHitCounter      = 0;
    g_lastHumanHitHP           = 100.0f;
    g_localHumanPawn           = nullptr;
    g_playerTankAmmoMaxSeen.clear();

    g_deployWatchdogs.clear();
    g_clientBotSyncWorld       = nullptr;
    g_clientPlayerIndCls       = nullptr;
    g_clientMedicIndCls        = nullptr;
    g_clientCritIndCls         = nullptr;
    g_foliageOrig.clear();
    g_lastFoliageScanMs        = 0;
    g_worldPerfApplied         = false;
    g_mountClassCache.clear();
    g_lastNonMgSuppressedWeap  = nullptr;
    g_lastInventoryClearedPawn = nullptr;
    g_lastInventoryClearedNum  = -1;
    g_lastInventoryClearedHash = 0;
    g_binoUseCtxDiagMask       = 0;
    g_lastMountUiBlockLogMs    = 0;
    g_mountWidgetOrigVis       = 0xFFu;
    g_bombRunTemplateCache.clear();
    ResetWaterAndGrSiteState(true);

    if (resetEngines) {
        HLLNav::FlushDiskCache();
        HLLTank::Reset();
        HLLAI::Reset();
        char mapName[128] = {};
        if (DetectWorldMapName(newWorld, mapName, sizeof(mapName))) {
            HLLNav::SetMapName(mapName);
            HLLFaction::SetMapContext(mapName);
        }
        LogMsg("MapTransition: per-map state reset (gs=0x%p, world=0x%p, map=%s, worldTime=%.2f)",
            newGS, newWorld, mapName[0] ? mapName : "?", worldTime);
    }
}

void RestoreAllWorldPerfCVars();

void RestoreAllPatches() {
    UnpinAllMatchAssets("RestoreAllPatches");
    RestoreAllCachedBuildAndTeamState();
    HLLFaction::Shutdown();
    HLLNav::SetWaterCheckCallback(nullptr);
    HLLTank::SetWaterDepthCallback(nullptr);
    ResetWaterAndGrSiteState(true);
    RestoreAllWorldPerfCVars();
    for (size_t i = g_codePatchCount; i > 0; --i) {
        const CodePatchRecord& rec = g_codePatches[i - 1];
        DWORD oldProt = 0;
        if (rec.addr && rec.len > 0 && VirtualProtect(rec.addr, rec.len, PAGE_EXECUTE_READWRITE, &oldProt)) {
            std::memcpy(rec.addr, rec.orig, rec.len);
            DWORD dummy = 0;
            VirtualProtect(rec.addr, rec.len, oldProt, &dummy);
            FlushInstructionCache(GetCurrentProcess(), rec.addr, rec.len);
        }
    }
    if (g_codePatchCount > 0) {
        LogMsg("Restored %u code patch(es).", static_cast<unsigned>(g_codePatchCount));
    }
    g_codePatchCount = 0;
    if (g_trampSetBloodTrail) {
        VirtualFree(g_trampSetBloodTrail, 0, MEM_RELEASE);
        g_trampSetBloodTrail = nullptr;
    }
    g_fnOrigSetBloodTrailState = nullptr;
    g_hasPublishedHostSync     = false;
    g_hostSyncPublishedGS      = nullptr;
    g_clientHostSyncValid      = false;
    g_clientHostSyncGS         = nullptr;
    g_lastClientWorldTime      = -1.0f;
    g_lastServerAiWorldTime    = -1.0f;
    for (size_t i = g_patchCount; i > 0; --i) {
        const PatchRecord& rec = g_patches[i - 1];
        DWORD oldProt = 0;
        if (VirtualProtect(rec.slot, sizeof(void*), PAGE_READWRITE, &oldProt)) {
            if (*rec.slot == rec.replacement) {
                *rec.slot = rec.original;
            }
            DWORD dummy = 0;
            VirtualProtect(rec.slot, sizeof(void*), oldProt, &dummy);
        }
    }
    if (g_patchCount > 0) {
        LogMsg("Restored %u VTable slot(s).", static_cast<unsigned>(g_patchCount));
    }
    g_patchCount = 0;
    g_installed = false;
    g_matchLeavingFreeze = false;
    g_frozenLeaveGS = nullptr;
    g_frozenLeaveWorld = nullptr;
    g_lastLeaveFlagPollMs64 = 0;
    g_cachedLeaveFlagExists = false;
    ResetPerMapState(nullptr, nullptr, -1.0f, false);
    SetFixEnvFlag("0");
}

// UE 4.25 inlined FStructBaseChain::IsChildOf on a UClass* directly (matches 0x00A97EE0..0x00A97EFF)
bool IsClassChildOf_Fast(const void* cls, const void* targetClass) {
    if (!cls || !targetClass) return false;
    const auto* clsBytes = reinterpret_cast<const uint8_t*>(cls);
    const auto* tgtBytes = reinterpret_cast<const uint8_t*>(targetClass);
    const int32_t targetDepth = *reinterpret_cast<const int32_t*>(tgtBytes + 0x38);
    const int32_t clsDepth    = *reinterpret_cast<const int32_t*>(clsBytes + 0x38);
    if (targetDepth < 0 || targetDepth > clsDepth) return false;

    const void* const* chain = *reinterpret_cast<const void* const* const*>(clsBytes + 0x30);
    if (!chain) return false;
    return chain[targetDepth] == reinterpret_cast<const void*>(tgtBytes + 0x30);
}

// UE 4.25 inlined UObjectBaseUtility::IsA (matches 0x00B3475C..0x00B3477D)
bool IsA_Fast(const void* obj, const void* targetClass) {
    if (!obj || !targetClass) return false;
    const auto* objBytes = reinterpret_cast<const uint8_t*>(obj);
    const void* cls = *reinterpret_cast<void* const*>(objBytes + 0x10);
    return IsClassChildOf_Fast(cls, targetClass);
}

// UE 4.25 UClass::GetDefaultObject() (matches 0x00A97F0E..0x00A97F24)
void* GetClassCDO(void* cls) {
    if (!cls) return nullptr;
    auto* clsBytes = reinterpret_cast<uint8_t*>(cls);
    void* cdo = *reinterpret_cast<void**>(clsBytes + 0x118);
    if (!cdo) {
        void** clsVtbl = *reinterpret_cast<void***>(cls);
        auto fnCreateCDO = reinterpret_cast<FnPtr1>(clsVtbl[0x390 / sizeof(void*)]);
        if (fnCreateCDO) {
            fnCreateCDO(cls);
            cdo = *reinterpret_cast<void**>(clsBytes + 0x118);
        }
    }
    return cdo;
}

inline bool IsValidAlignedPtr(const void* p) {
    const uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a >= 0x10000ULL && a < 0x00007FFFFFFFFFFFULL && (a & 0x7ULL) == 0ULL;
}

// Helper: check APlayerController::IsLocalPlayerController (vtable +0x6A8) safely
bool IsLocalPlayerControllerSafe(void* pc) {
    if (!pc || !IsSafeUObjectLive(pc)) return false;
    void** pcVtbl = *reinterpret_cast<void***>(pc);
    if (!IsValidAlignedPtr(pcVtbl)) return false;
    auto fnIsLocalPC = reinterpret_cast<FnBool1>(pcVtbl[0x6A8 / sizeof(void*)]);
    return fnIsLocalPC && (fnIsLocalPC(pc) != 0);
}

// Periodic zero-overhead in-game SettingsGuard (snapshots valid GameUserSettings.ini / Input.ini
// immediately after EULA acceptance or Options Apply, and restores automatically if corrupted/wiped!)
void TickInGameSettingsGuard() {
    const ULONGLONG nowMs = GetTickCount64();
    if (g_settingsGuardLastPollMs != 0 && (nowMs - g_settingsGuardLastPollMs) < 3000ULL) return;
    g_settingsGuardLastPollMs = nowMs;

    const std::wstring savedDir = HLLSettingsGuard::GetDefaultHllSavedDir();
    if (savedDir.empty()) return;
    const std::wstring gusPath = savedDir + L"\\Config\\WindowsNoEditor\\GameUserSettings.ini";
    const std::wstring inpPath = savedDir + L"\\Config\\WindowsNoEditor\\Input.ini";

    bool needGuard = !g_settingsGuardHaveGusMeta || !g_settingsGuardHaveInpMeta;
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(gusPath.c_str(), GetFileExInfoStandard, &fad)) {
        const uint64_t sz = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
        if (!g_settingsGuardHaveGusMeta ||
            fad.ftLastWriteTime.dwLowDateTime  != g_settingsGuardGusMtime.dwLowDateTime ||
            fad.ftLastWriteTime.dwHighDateTime != g_settingsGuardGusMtime.dwHighDateTime ||
            sz != g_settingsGuardGusSize) {
            needGuard = true;
        }
    } else {
        needGuard = true; // GameUserSettings.ini missing!
    }
    if (!needGuard) {
        if (GetFileAttributesExW(inpPath.c_str(), GetFileExInfoStandard, &fad)) {
            const uint64_t sz = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
            if (!g_settingsGuardHaveInpMeta ||
                fad.ftLastWriteTime.dwLowDateTime  != g_settingsGuardInpMtime.dwLowDateTime ||
                fad.ftLastWriteTime.dwHighDateTime != g_settingsGuardInpMtime.dwHighDateTime ||
                sz != g_settingsGuardInpSize) {
                needGuard = true;
            }
        } else {
            needGuard = true;
        }
    }
    if (!needGuard) return;

    const HLLSettingsGuard::GuardReport rep = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    if (GetFileAttributesExW(gusPath.c_str(), GetFileExInfoStandard, &fad)) {
        g_settingsGuardGusMtime    = fad.ftLastWriteTime;
        g_settingsGuardGusSize     = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
        g_settingsGuardHaveGusMeta = true;
    }
    if (GetFileAttributesExW(inpPath.c_str(), GetFileExInfoStandard, &fad)) {
        g_settingsGuardInpMtime    = fad.ftLastWriteTime;
        g_settingsGuardInpSize     = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
        g_settingsGuardHaveInpMeta = true;
    }
    if (rep.gusBackedUp || rep.gusRestored || rep.inputBackedUp || rep.inputRestored || rep.saveBackedUp || rep.saveRestored) {
        LogMsg("[SettingsGuard] LiveSync: gus(valid=%d bak=%d rest=%d) input(valid=%d bak=%d rest=%d) save(valid=%d bak=%d rest=%d)",
            rep.gusValid ? 1 : 0, rep.gusBackedUp ? 1 : 0, rep.gusRestored ? 1 : 0,
            rep.inputValid ? 1 : 0, rep.inputBackedUp ? 1 : 0, rep.inputRestored ? 1 : 0,
            rep.saveValid ? 1 : 0, rep.saveBackedUp ? 1 : 0, rep.saveRestored ? 1 : 0);
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #1: AShooterCharacter::Destroyed (ALL 3 VTable slots: AShooterBot, AShooterCharacter, subclass)
//   Vanilla AShooterCharacter::Destroyed (0x00BC97A6..0x00BC97FB) has a ListenServer bug:
//   whenever ANY pawn is destroyed on NM_ListenServer (2), it unconditionally calls
//   UGameplayStatics::GetPlayerController(World, 0)->ChangeState(NAME_Inactive), which detaches
//   and freezes the HOST player whenever a bot dies OR a remote LAN/PvE client redeploys!
//   Fix: delegate to vanilla Destroyed ONLY when thisChar is genuinely the Host's own currently
//   possessed local human pawn; for all bots, remote clients, and unpossessed corpses, run the
//   complete safe cleanup WITHOUT touching GetPlayerController(0)!
// ---------------------------------------------------------------------------
void Hook_AShooterBot_Destroyed(void* thisChar) {
    if (!thisChar) return;

    void* botCls = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
    const bool isBot = (botCls != nullptr && IsA_Fast(thisChar, botCls));
    const int32_t netMode = g_fnGetNetMode ? g_fnGetNetMode(thisChar) : 0;

    // Non-ListenServer (Client/Standalone) or genuinely the Host's currently possessed local pawn:
    // run vanilla AShooterCharacter::Destroyed verbatim!
    if (!isBot) {
        if (netMode != 2) {
            if (g_fnOrigShooterCharDestroyed) g_fnOrigShooterCharDestroyed(thisChar);
            return;
        }
        void* ctrl = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(thisChar) + 0x258);
        if (ctrl && IsLocalPlayerControllerSafe(ctrl)) {
            void* ctrlPawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ctrl) + 0x250);
            if (ctrlPawn == thisChar && g_fnOrigShooterCharDestroyed) {
                g_fnOrigShooterCharDestroyed(thisChar);
                return;
            }
        }
        const LONG64 rGuard = InterlockedIncrement64(&g_remoteCharDestroyGuards);
        if (rGuard <= 10 || (rGuard % 10) == 0) {
            LogMsg("[LAN-GUARD] Remote/unowned AShooterCharacter::Destroyed intercepted safely (count=%lld, char=0x%p, ctrl=0x%p) -> Host ChangeState(NAME_Inactive) blocked!",
                static_cast<long long>(rGuard), thisChar, ctrl);
        }
    } else {
        const LONG64 n = InterlockedIncrement64(&g_destroyedCalls);
        if (n <= 5 || (n % 25) == 0) {
            LogMsg("AShooterBot::Destroyed intercepted safely (count=%lld, bot=0x%p)",
                static_cast<long long>(n), thisChar);
        }
    }

    auto* obj = reinterpret_cast<uint8_t*>(thisChar);
    void** vtbl = *reinterpret_cast<void***>(obj);

    // 1. Original 0x00BC96CA..0x00BC970F: if (!IsLocallyControlled()) unregister from world manager
    auto fnIsLocallyControlled = reinterpret_cast<FnBool1>(vtbl[0x6B0 / sizeof(void*)]);
    if (fnIsLocallyControlled && !fnIsLocallyControlled(thisChar)) {
        auto fnGetWorld = reinterpret_cast<FnPtr1>(vtbl[0x150 / sizeof(void*)]);
        void* world = fnGetWorld ? fnGetWorld(thisChar) : nullptr;
        if (world) {
            void* mgr = g_fnGetWorldMgr(world);
            if (mgr) {
                void** mgrVtbl = *reinterpret_cast<void***>(mgr);
                auto fnUnreg = reinterpret_cast<FnVoid2>(mgrVtbl[0x280 / sizeof(void*)]);
                if (fnUnreg) fnUnreg(mgr, thisChar);
                *(obj + 0xA68) = 0xFF;
            }
        }
    }

    // 2. Original 0x00BC9746..0x00BC976F: on NM_ListenServer (2), clear seat occupant if still seated
    if (netMode == 2) {
        void* seat = *reinterpret_cast<void**>(obj + 0x1058);
        if (seat && *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(seat) + 0x7B8) == thisChar) {
            g_fnClearSeat(seat, nullptr);
        }
    }

    // 3. Buggy block 0x00BC97A6..0x00BC97FB intentionally omitted:
    //    NEVER call GetPlayerController(0)->ChangeState(NAME_Inactive) on bot or remote client destruction!

    // 4. Original 0x00BC97FB..0x00BC981D: DisablePostProcess, APawn::Destroyed, DestroyInventory
    g_fnDisablePostProcess(thisChar);
    g_fnPawnDestroyed(thisChar);
    g_fnDestroyInventory(thisChar);
}

// ---------------------------------------------------------------------------
// VTable Hook #2: AShooterAIController::BeginInactiveState
// ---------------------------------------------------------------------------
void Hook_AShooterAIController_BeginInactiveState(void* thisAI) {
    if (!thisAI) return;
    const LONG64 n = InterlockedIncrement64(&g_inactiveCalls);
    if (n <= 5 || (n % 25) == 0) {
        LogMsg("AShooterAIController::BeginInactiveState suppressed native auto-respawn (count=%lld, ai=0x%p)",
            static_cast<long long>(n), thisAI);
    }
    // Call AController::BeginInactiveState (no-op) without scheduling TimerHandle_Respawn
    g_fnSuperBeginInactive(thisAI);
}

// ---------------------------------------------------------------------------
// VTable Hook #3b: AShooterGameMode::PreLogin (+0x738 across all 10 GameModes)
// Strictly local ListenServer (NM_ListenServer == 2) when LanEnabled=1 or PvEServerMode=1:
// Approves LAN/VPN/PvE client connections without hitting HLL's online RCON/EOS/Ban web APIs,
// while enforcing optional room password and LanMaxPlayers cap.
bool LanOptionsMatchPassword(const RawFStringLan* options, const wchar_t* expectedPw) {
    if (!expectedPw || expectedPw[0] == L'\0') return true;
    if (!options || !options->Data || options->ArrayNum <= 0 || options->ArrayNum > 4096) return false;
    const wchar_t* s = options->Data;
    const size_t pwLen = std::wcslen(expectedPw);
    const wchar_t* p = s;
    while (p && *p) {
        if ((p == s || *(p - 1) == L'?') && _wcsnicmp(p, L"Password=", 9) == 0) {
            const wchar_t* val = p + 9;
            const wchar_t* end = val;
            while (*end && *end != L'?') ++end;
            const size_t valLen = static_cast<size_t>(end - val);
            return (valLen == pwLen) && (std::wcsncmp(val, expectedPw, pwLen) == 0);
        }
        ++p;
    }
    return false;
}

void Hook_GameMode_PreLogin(void* thisGM, const RawFStringLan* options, const RawFStringLan* address,
                            const void* uniqueId, RawFStringLan* errorMessage) {
    const bool isListen = thisGM && g_fnGetNetMode && (g_fnGetNetMode(thisGM) == 2);
    if (isListen && (g_cfgLanEnabled != 0 || g_cfgPvEServerMode != 0)) {
        char addrUtf8[128] = "unknown";
        if (address && address->Data && address->ArrayNum > 0 && address->ArrayNum < 128) {
            WideCharToMultiByte(CP_UTF8, 0, address->Data, -1, addrUtf8, sizeof(addrUtf8) - 1, nullptr, nullptr);
            addrUtf8[sizeof(addrUtf8) - 1] = '\0';
        }
        const int maxCap = std::clamp(g_cfgLanMaxPlayers, 2, 32);
        if (g_lastLiveHumans >= maxCap) {
            LogMsg("[LAN] PreLogin REJECTED (room full %d/%d) addr=%s", g_lastLiveHumans, maxCap, addrUtf8);
            if (g_fnOrigGMPreLogin) g_fnOrigGMPreLogin(thisGM, options, address, uniqueId, errorMessage);
            return;
        }
        if (!LanOptionsMatchPassword(options, g_cfgLanPassword)) {
            LogMsg("[LAN] PreLogin REJECTED (password mismatch) addr=%s", addrUtf8);
            if (g_fnOrigGMPreLogin) g_fnOrigGMPreLogin(thisGM, options, address, uniqueId, errorMessage);
            return;
        }
        LogMsg("[LAN] PreLogin APPROVED client addr=%s (humans=%d/%d, pve=%d, forceSameTeam=%d)",
            addrUtf8, g_lastLiveHumans, maxCap, g_cfgPvEServerMode, g_cfgLanForceSameTeam);
        return; // Leave ErrorMessage empty -> UE4 immediately calls UWorld::WelcomePlayer!
    }
    if (g_fnOrigGMPreLogin) {
        g_fnOrigGMPreLogin(thisGM, options, address, uniqueId, errorMessage);
    }
}

// VTable Hook #3c: Offline LAN/PvE PacketHandler Auth Bypass
// Disables online-only CrossplayAuth / SteamAuth PacketHandler components on local LAN/PvE
// ListenServer & LAN Client so StatelessConnect -> NMT_Hello -> PreLogin completes offline
// across Steam <-> Steam, Epic <-> Epic, and Steam <-> Epic!
void BypassAuthHandlerComponent(void* comp, size_t enabledOff, size_t stateOff, const char* tag) {
    if (!comp) return;
    auto* bytes = reinterpret_cast<uint8_t*>(comp);
    bytes[enabledOff] = 0; // bEnabled = false (IsValid() -> false)
    if (stateOff != 0) bytes[stateOff] = 3; // EState::Initialized
    bytes[0x1A] = 0;       // HandlerComponent::bActive = false (zero bit-wrapping in Incoming/Outgoing)
    void* handler = *reinterpret_cast<void**>(bytes + 0x08);
    const bool alreadyInit = (bytes[0x1B] != 0);
    if (handler && !alreadyInit && g_fnHandlerCompInitialized) {
        g_fnHandlerCompInitialized(comp); // sets bInitialized=1 (+0x1B) and notifies PacketHandler
    } else if (!handler) {
        bytes[0x1B] = 1;
    }
    const LONG n = InterlockedIncrement(&g_authBypassLogCount);
    if (n <= 12) {
        LogMsg("[LAN] Bypassed %s (comp=0x%p handler=0x%p wasInit=%d)", tag, comp, handler, alreadyInit ? 1 : 0);
    }
}
void Hook_CrossplayAuth_Init(void* comp)  { BypassAuthHandlerComponent(comp, 0x28, 0, "CrossplayAuth::Initialize"); }
void Hook_CrossplayAuth_Begin(void* comp) { BypassAuthHandlerComponent(comp, 0x28, 0, "CrossplayAuth::NotifyHandshakeBegin"); }
void Hook_SteamAuth_Init(void* comp)      { BypassAuthHandlerComponent(comp, 0x41, 0x40, "SteamAuth::Initialize"); }
void Hook_SteamAuth_Begin(void* comp)     { BypassAuthHandlerComponent(comp, 0x41, 0x40, "SteamAuth::NotifyHandshakeBegin"); }

// VTable Hook #3: AShooterGameMode::FinishRestartPlayer
// ---------------------------------------------------------------------------
void Hook_FinishRestartPlayer(void* thisGM, void* newPlayer, const void* startRotation) {
    g_fnSuperFinishRestart(thisGM, newPlayer, startRotation);

    if (newPlayer && g_fnGetNetMode(thisGM) == 2) {
        void* spcClass = g_fnSPCStaticClass();
        if (spcClass && IsA_Fast(newPlayer, spcClass)) {
            void* pawn = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(newPlayer) + 0x250);
            if (pawn) {
                void* charClass = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
                if (charClass && IsA_Fast(pawn, charClass)) {
                    auto wit = g_deployWatchdogs.find(newPlayer);
                    if (wit != g_deployWatchdogs.end()) {
                        wit->second.pending  = false;
                        wit->second.spawn    = nullptr;
                        wit->second.attempts = 0;
                    }
                }
                // ONLY invoke local OnRep_Pawn on the Host's own local PlayerController!
                // Remote LAN/PvE clients receive OnRep_Pawn via replication on their own machine.
                if (IsLocalPlayerControllerSafe(newPlayer)) {
                    const LONG64 n = InterlockedIncrement64(&g_restartCalls);
                    if (n <= 5 || (n % 25) == 0) {
                        LogMsg("AShooterGameMode::FinishRestartPlayer targeted local OnRep_Pawn (count=%lld, pc=0x%p)",
                            static_cast<long long>(n), newPlayer);
                    }
                    g_fnSPCOnRepPawn(newPlayer);
                }
            }
        }
    }
}

// R22 Item 6 / R23 Item 5: Live-adjustable Max Simultaneous Commander Strikes (CmdMaxStrikes 1..50, default 5)
//   TryPlaceAtMapPos (0x00B8D590), OnMapRemove (0x00B8D6F0), RemoveLast (0x00B8D520), and
//   UpdatePlacement (0x00B8E3A0) all inspect PlacementData.Num (+0x368), while OnDeactivate
//   (0x00B8DF24) and ServerPlace (0x00B8DFDA) inspect MaxPlacementsInSingleUse (+0x373).
//   BeginPlay pre-allocates kMaxCmdStrikesAlloc (50) slots + MapComponents; ApplyCmdMaxStrikesLive
//   safely adjusts both +0x373 and +0x368 when inactive without reallocating TArrays.
bool IsMultiStrikeAbility(void* ab) {
    if (!ab) return false;
    void* pdCls = g_fnPlaneDropStaticClass   ? g_fnPlaneDropStaticClass()   : nullptr;
    void* prCls = g_fnProjStrikeStaticClass  ? g_fnProjStrikeStaticClass()  : nullptr;
    void* dbCls = g_fnDiveBomberStaticClass  ? g_fnDiveBomberStaticClass()  : nullptr;
    void* srCls = g_fnStrafingRunStaticClass ? g_fnStrafingRunStaticClass() : nullptr;
    return (pdCls && IsA_Fast(ab, pdCls)) ||
           (prCls && IsA_Fast(ab, prCls)) ||
           (dbCls && IsA_Fast(ab, dbCls)) ||
           (srCls && IsA_Fast(ab, srCls));
}

void ApplyCmdMaxStrikesLive(void* ab, int desiredLimit) {
    if (!ab || !IsSafeUObjectLive(ab) || !g_gameBase || !IsMultiStrikeAbility(ab)) return;
    auto* p = reinterpret_cast<uint8_t*>(ab);

    // Never shrink/grow PlacementData while an ability is currently active / in-flight
    if (*(p + 0x338) != *(p + 0x339)) return;

    auto* placeData   = *reinterpret_cast<uint8_t**>(p + 0x360);
    int32_t placeNum  = *reinterpret_cast<int32_t*>(p + 0x368);
    int32_t placeMax  = *reinterpret_cast<int32_t*>(p + 0x36C);
    auto** mapComps   = *reinterpret_cast<void***>(p + 0x380);
    int32_t mapNum    = *reinterpret_cast<int32_t*>(p + 0x388);
    // PlacementData grows via TArray::ResizeGrow + FMemory::QuantizeSize, so ArrayMax reaches ~85
    // for kMaxCmdStrikesAlloc=50 while mapNum stays exact (50 <= 64).
    if (!placeData || placeMax < 1 || placeMax > 256 || mapNum < 1 || mapNum > 64) return;
    if (placeNum < 0 || placeNum > placeMax) return;

    *reinterpret_cast<float*>(p + 0x374) = 0.0f; // MinimumDistanceBetweenPlacements = 0

    const int32_t maxCap = std::min<int32_t>(kMaxCmdStrikesAlloc, std::min<int32_t>(placeMax, mapNum));
    const int32_t eff    = std::clamp<int32_t>(desiredLimit, 1, maxCap);
    if (*(p + 0x373) == static_cast<uint8_t>(eff) && placeNum == eff) return;

    const auto* inv2D = reinterpret_cast<const float*>(g_gameBase + ResolveRva(kRva_InvalidPlacementPos2D));
    const auto* inv3D = reinterpret_cast<const float*>(g_gameBase + ResolveRva(kRva_InvalidWorldPos3D));
    const uint8_t defaultRot = (placeNum > 0) ? *(placeData + 0x08) : 0u;

    auto clearSlotAndHideIcon = [&](int32_t idx, uint8_t rotIdx) {
        uint8_t* elem = placeData + static_cast<size_t>(idx) * 0x18;
        std::memcpy(elem + 0x00, inv2D, 8);
        *(elem + 0x08) = rotIdx;
        std::memcpy(elem + 0x0C, inv3D, 12);
        if (mapComps && idx >= 0 && idx < mapNum && IsSafeUObjectLive(mapComps[idx])) {
            void* mapData = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(mapComps[idx]) + 0xC0);
            if (IsSafeUObjectLive(mapData)) {
                void* mdCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(mapData) + 0x10);
                const int32_t mdPropSize = IsSafeUObjectLive(mdCls)
                    ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(mdCls) + 0x58) : 0;
                if (mdPropSize > 0x250) {
                    *(reinterpret_cast<uint8_t*>(mapData) + 0x250) = 0u;
                }
            }
        }
    };

    if (eff < placeNum) {
        for (int32_t i = eff; i < placeNum; ++i) {
            clearSlotAndHideIcon(i, 0u);
        }
    } else if (eff > placeNum) {
        for (int32_t i = placeNum; i < eff; ++i) {
            clearSlotAndHideIcon(i, defaultRot);
        }
    }

    *(p + 0x373) = static_cast<uint8_t>(eff);
    *reinterpret_cast<int32_t*>(p + 0x368) = eff;

    // Resync ActivePlacementCount (+0x393, uint8) and NextPlacementIdx (+0x394, uint8)
    uint8_t activeCnt = 0u;
    for (int32_t i = 0; i < eff; ++i) {
        const uint8_t* elem = placeData + static_cast<size_t>(i) * 0x18;
        const float mx = *reinterpret_cast<const float*>(elem + 0x00);
        const float my = *reinterpret_cast<const float*>(elem + 0x04);
        if (mx != inv2D[0] || my != inv2D[1]) ++activeCnt;
    }
    *(p + 0x393) = activeCnt;
    if (*(p + 0x394) >= static_cast<uint8_t>(eff)) {
        *(p + 0x394) = 0u;
    }
}

// ---------------------------------------------------------------------------
// Offline ListenServer Sandbox Rules Helper (called throttled from GameState::Tick)
// ---------------------------------------------------------------------------
void ApplyCommanderAbilitySandbox(void* arrData, int32_t arrNum,
    void* abilityClass, void* placeClass, void* planeClass, void* planeDropClass, void* spawnVehClass,
    bool isZombieTeam = false) {
    if (!arrData || arrNum <= 0 || arrNum > 128) return;
    auto** list = reinterpret_cast<void**>(arrData);
    for (int32_t i = 0; i < arrNum; ++i) {
        void* ab = list[i];
        if (!ab || !IsA_Fast(ab, abilityClass)) continue;
        auto* p = reinterpret_cast<uint8_t*>(ab);

        // Zombie Mod: completely lock out ALL commander abilities (bombing, precision, strafe, arty, vehicles, etc.)
        if (isZombieTeam) {
            *reinterpret_cast<int32_t*>(p + 0x23C) = 999999; // Cost = impossible
            *reinterpret_cast<int32_t*>(p + 0x334) = 0;      // SpawnLimit = 0
            *(p + 0x234) = 1;                                // bHasLimitedUses = true (0 remaining uses)
            *reinterpret_cast<float*>(p + 0x240)   = 999999.0f;
            if (spawnVehClass && IsA_Fast(ab, spawnVehClass)) {
                *(p + 0x3A0) |= 1u;
                *(p + 0x3A1) = 0;
            }
            continue;
        }

        // Cost <= 10, unlimited uses (SpawnLimit = 0, bHasLimitedUses = false)
        int32_t& cost = *reinterpret_cast<int32_t*>(p + 0x23C);
        if (cost > 10) cost = 10;
        *reinterpret_cast<int32_t*>(p + 0x334) = 0;
        *(p + 0x234) = 0;

        if (placeClass && IsA_Fast(ab, placeClass)) {
            *reinterpret_cast<float*>(p + 0x374) = 0.0f; // MinimumDistanceBetweenPlacements = 0
            ApplyCmdMaxStrikesLive(ab, g_cfgCmdMaxStrikes);
        }

        // Preserve each ability's TRUE original vanilla CooldownTime (+0x240) BEFORE sandbox override
        // so the AI Director Commander always obeys authentic HLL vanilla cooldowns (never spams!).
        if (g_aiCmdVanillaCd.find(ab) == g_aiCmdVanillaCd.end()) {
            const float rawCd = *reinterpret_cast<const float*>(p + 0x240);
            g_aiCmdVanillaCd[ab] = (std::isfinite(rawCd) && rawCd > 1.0f && rawCd < 7200.0f) ? rawCd : 0.0f;
        }

        const bool isPlane = (planeClass && IsA_Fast(ab, planeClass)) ||
                             (planeDropClass && IsA_Fast(ab, planeDropClass));
        if (isPlane) {
            // Preserve 100% vanilla FlightTime (+0x3C8) and DropDelay (+0x3F8) so Bombing Run,
            // Airhead, Supply Drop, Strafing Run, Recon Plane, and Precision Strike play their
            // complete flyover & explosion/parachute animations without ever being cut off.
            // Set CooldownTime just past FlightTime (15..35s instead of vanilla 180..600s).
            const float flightTime = *reinterpret_cast<const float*>(p + 0x3C8);
            float cd = (std::isfinite(flightTime) && flightTime >= 5.0f && flightTime <= 60.0f)
                ? (flightTime + 2.0f) : 20.0f;
            if (cd < 15.0f) cd = 15.0f;
            if (cd > 35.0f) cd = 35.0f;
            *reinterpret_cast<float*>(p + 0x240) = cd;
        } else {
            // Vehicle-spawn abilities & instant commander abilities keep 1.0s cooldown.
            *reinterpret_cast<float*>(p + 0x240) = 1.0f;
        }

        if (spawnVehClass && IsA_Fast(ab, spawnVehClass)) {
            *(p + 0x3A0) &= static_cast<uint8_t>(~1u); // bLimitTotalCountPerTeam = false
            *(p + 0x3A1) = 250;                        // MaxTotalCountPerTeam = 250
        }
    }
}

// ---------------------------------------------------------------------------
// Native AHLLDynamicSpawn spawn-ring & repeating 5s wave-timer maintenance
//   Directly-spawned AGarrison / AOutpost actors inherit AHLLDynamicSpawn::BeginPlay
//   (0x00A0D080), which leaves SpawnLocations (+0x340) empty and NextWaveTime (+0x2AC) == 0
//   until DispenserItem::OnConstructionFinished runs. Calling AHLLPrePlacedGarrison::BeginPlay
//   (0x00A14470) + SetSpawnLocations (0x00A0E950) + StartNextSpawnWave (+0x628 = 0x00A0F560)
//   gives every Garrison & Outpost a valid spawn ring and a live 5..4..3..2..1 countdown.
// ---------------------------------------------------------------------------
int32_t EnsureDynamicSpawnLocations(void* sp) {
    if (!sp || !g_fnDynSpawnSetSpawnLocs) return 0;
    auto* spBytes = reinterpret_cast<uint8_t*>(sp);
    int32_t curNum = *reinterpret_cast<int32_t*>(spBytes + 0x348);
    if (curNum > 0 && curNum <= 512) return curNum;

    void* rootComp = *reinterpret_cast<void**>(spBytes + 0x130);
    if (!rootComp) return 0;
    const auto* pos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0);
    if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2]) ||
        std::fabs(pos[0]) > 5e6f || std::fabs(pos[1]) > 5e6f || std::fabs(pos[2]) > 5e6f) {
        return 0;
    }

    constexpr int32_t kRingCount = 8;
    constexpr float kTwoPi = 6.2831853f;
    UEVec3 ring[kRingCount];
    for (int32_t k = 0; k < kRingCount; ++k) {
        const float ang = (static_cast<float>(k) / static_cast<float>(kRingCount)) * kTwoPi;
        const float rad = (k & 1) ? 240.0f : 190.0f;
        ring[k].x = pos[0] + std::cos(ang) * rad;
        ring[k].y = pos[1] + std::sin(ang) * rad;
        ring[k].z = pos[2] + 95.0f;
    }
    UEVec3Array arr{ ring, kRingCount, kRingCount };
    g_fnDynSpawnSetSpawnLocs(sp, &arr, spBytes + 0x288);
    return *reinterpret_cast<int32_t*>(spBytes + 0x348);
}

void EnsureDynamicSpawnWaveRunning(void* sp, float serverTime) {
    if (!sp) return;
    auto* spBytes = reinterpret_cast<uint8_t*>(sp);
    *reinterpret_cast<float*>(spBytes + 0x29C) = 5.0f; // WaveIntervalSeconds
    if (*(spBytes + 0xF0) != 3) return;                // ROLE_Authority only

    if (*reinterpret_cast<int32_t*>(spBytes + 0x348) <= 0) {
        EnsureDynamicSpawnLocations(sp);
    }

    const float nextWave = *reinterpret_cast<const float*>(spBytes + 0x2AC);
    if (serverTime > 0.5f &&
        (!std::isfinite(nextWave) || nextWave <= 0.1f ||
         nextWave < serverTime - 1.5f || nextWave > serverTime + 5.8f)) {
        void** spVtbl = *reinterpret_cast<void***>(sp);
        auto fnStartWave = reinterpret_cast<FnVoid1>(spVtbl[0x628 / sizeof(void*)]);
        if (fnStartWave) fnStartWave(sp);
    }
}

// 5. All registered spawns (Garrisons, Outposts, Airheads, Halftracks) = 5s live wave timer & valid spawn ring
void ApplyRegisteredSpawnsSandbox(void* thisGS, float worldTime) {
    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    void** gsVtbl = *reinterpret_cast<void***>(thisGS);
    auto fnGetServerTime = reinterpret_cast<FnFloat1>(gsVtbl[0x630 / sizeof(void*)]);
    float serverTime = fnGetServerTime ? fnGetServerTime(thisGS) : worldTime;
    if (!std::isfinite(serverTime) || serverTime <= 0.0f) serverTime = worldTime;

    void* spData = *reinterpret_cast<void**>(gs + 0x410);
    int32_t spNum = *reinterpret_cast<int32_t*>(gs + 0x418);
    void* dynClass = g_fnDynSpawnStaticClass ? g_fnDynSpawnStaticClass() : nullptr;
    void* spClass  = g_fnSpawnPointStaticClass ? g_fnSpawnPointStaticClass() : nullptr;
    if (spData && spNum > 0 && spNum <= 4096) {
        auto** spawns = reinterpret_cast<void**>(spData);
        for (int32_t i = 0; i < spNum; ++i) {
            void* sp = spawns[i];
            if (!sp) continue;
            auto* spBytes = reinterpret_cast<uint8_t*>(sp);
            if (dynClass && IsA_Fast(sp, dynClass)) {
                EnsureDynamicSpawnWaveRunning(sp, serverTime);
            } else if (spClass && IsA_Fast(sp, spClass)) {
                *reinterpret_cast<float*>(spBytes + 0x230) = 5.0f; // WaveIntervalSeconds
                *reinterpret_cast<float*>(spBytes + 0x234) = 1.0f; // MinimalWaveIntervalSeconds
            }
        }
    }
}

void SuppressHumanNonMgMountable(void* pc, void* pawn, void* weapon, void* psClass);

void ApplyOfflineSandboxRules(void* thisGS, void* activePC) {
    if (g_matchLeavingFreeze) return;
    auto* gs = reinterpret_cast<uint8_t*>(thisGS);

    const bool firstForGS = (g_lastSandboxGS != thisGS);
    if (firstForGS) {
        g_deployWatchdogs.clear();
        ResetAiCommanderState(true);
    }
    const bool forceCmdStrikes = g_cmdMaxStrikesDirty;
    if (!firstForGS && !forceCmdStrikes && ((++g_sandboxTickCounter) % 8u) != 0u) return;
    if (forceCmdStrikes) g_cmdMaxStrikesDirty = false;

    // 1. Endless team resources (uint16_t Manpower/+0, Fuel/+2, Munitions/+4; max safe value 30000)
    //    Pause Manpower refill while Offensive Overtime (offComp+0xB1 bit 0) is active so vanilla
    //    -5/s Manpower drain and 0x00B561B0(INT_MIN+1) zeroing on lost capture progress conclude cleanly!
    bool isOffensiveOvertime = false;
    if (*(gs + 0x358) == 3u) {
        void* offComp = *reinterpret_cast<void* const*>(gs + 0x3D8);
        if (IsSafeUObjectLive(offComp) &&
            ((*(reinterpret_cast<const uint8_t*>(offComp) + 0xB1) & 1u) != 0)) {
            isOffensiveOvertime = true;
        }
    }
    static constexpr uintptr_t kTeamOffsets[2] = { 0x378, 0x390 };
    static constexpr uintptr_t kResOffsets[3]  = { 0x0, 0x2, 0x4 };
    for (int ti = 0; ti < 2; ++ti) {
        const uintptr_t teamOff = kTeamOffsets[ti];
        const bool teamIsZombie = (g_cfgZombieTeam == (ti + 1));
        for (uintptr_t resOff : kResOffsets) {
            if (isOffensiveOvertime && resOff == 0x0) continue;
            uint16_t& val = *reinterpret_cast<uint16_t*>(gs + teamOff + resOff);
            if (teamIsZombie && resOff != 0x0) {
                // Zero Fuel (+2) & Munitions (+4) on zombie team while preserving Manpower (+0) for Offensive Overtime!
                val = 0u;
            } else if (val < 25000u) {
                val = 30000u;
            }
        }
    }

    // 2. GameState 5s HQ wave interval, unlimited commander vehicle/heavy tank slots & Req 2 FreeTeamSwitch
    *reinterpret_cast<float*>(gs + 0x324) = 5.0f; // BaseWaveIntervalSeconds
    *(gs + 0x691) = 250;                          // AbilityVehicleSlots.MaxSlots
    *(gs + 0x6B8) = 250;                          // AbilityVehicleSlots.MaxHeavyTanks
    ApplyTeamSwitchSandbox(thisGS, g_cfgFreeTeamSwitch != 0);

    // 3. GameMode 5s KIA screen, 0s TK punish, unlimited vehicles & heavy tanks
    void** gsVtbl = *reinterpret_cast<void***>(thisGS);
    auto fnGetWorld = reinterpret_cast<FnPtr1>(gsVtbl[0x150 / sizeof(void*)]);
    void* world = fnGetWorld ? fnGetWorld(thisGS) : nullptr;
    const float worldTime = world
        ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520) : 0.0f;
    if (worldTime > 1.0f) {
        float& gsNextWave = *reinterpret_cast<float*>(gs + 0x708);
        if (gsNextWave > worldTime + 5.5f) gsNextWave = worldTime + 5.0f;
    }
    void* gm = world ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x128) : nullptr;
    void* gmClass = g_fnGMStaticClass ? g_fnGMStaticClass() : nullptr;
    if (gm && gmClass && IsA_Fast(gm, gmClass)) {
        auto* gmBytes = reinterpret_cast<uint8_t*>(gm);
        *reinterpret_cast<float*>(gmBytes + 0x2D8) = 5.0f; // MinRespawnDelay
        *reinterpret_cast<float*>(gmBytes + 0x58C) = 0.0f; // MaximumPunishTime
        *(gmBytes + 0x590) = 0;                            // bEnablePlayerPunishment = false
        *(gmBytes + 0x380) = 250;                          // MaxVehiclesPerTeam
        *(gmBytes + 0x381) = 250;                          // MaxHeavyTanksPerTeam
    }

    // Helper for human PC: normal magazine reload + infinite RESERVE ammo only, zero ADS sway,
    // and non-MG mountable/bipod detection suppression (Item 1).
    void* spcClass = g_fnSPCStaticClass ? g_fnSPCStaticClass() : nullptr;
    void* charClass = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
    void* weaponClass = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
    void* psClass = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    auto applyPC = [&](void* pc) {
        if (g_matchLeavingFreeze || !pc || !spcClass || !IsA_Fast(pc, spcClass)) return;
        auto* pcBytes = reinterpret_cast<uint8_t*>(pc);
        // Clear BOTH bInfiniteAmmo (bit 0) and bInfiniteClip (bit 1) so HLL's AShooterWeapon::UseAmmo
        // (0x00E56E2A) drains CurrentAmmoInWeapon (+0x5FA) normally and requires real magazine reloads.
        const int ammoMode = HLLAI::GetConfig().ammoMode;
        *(pcBytes + 0x608) = static_cast<uint8_t>((*(pcBytes + 0x608) & ~3u) | (ammoMode==2 ? 3u : 0u));

        void* pawn = *reinterpret_cast<void**>(pcBytes + 0x250);
        if (pawn && charClass && IsA_Fast(pawn, charClass)) {
            auto* ch = reinterpret_cast<uint8_t*>(pawn);
            *reinterpret_cast<float*>(ch + 0xF10) = 0.0f; // WeaponSway_ProneModifier
            *reinterpret_cast<float*>(ch + 0xF14) = 0.0f; // WeaponSway_CrouchedModifier
            *reinterpret_cast<float*>(ch + 0xF18) = 0.0f; // WeaponSway_StandingModifier
            *reinterpret_cast<float*>(ch + 0xF1C) = 0.0f; // WeaponSway_FallingModifier

            // Top up ONLY CurrentAmmoInfo.CurrentAmmo (+0x5F6 = total mag+reserve) while NEVER
            // modifying CurrentClipInfo.CurrentAmmoInWeapon (+0x5FA) or bChambered (+0x5FB).
            void* weapon = *reinterpret_cast<void**>(ch + 0x610);
            if (weapon && weaponClass && IsA_Fast(weapon, weaponClass)) {
                auto* wp = reinterpret_cast<uint8_t*>(weapon);
                const uint8_t maxClips    = *(wp + 0x5F4);
                const uint8_t ammoPerClip = *(wp + 0x3E0);
                const uint8_t curInMag    = *(wp + 0x5FA);
                if (ammoMode != 0 && maxClips > 0 && ammoPerClip > 0) {
                    const uint32_t maxTotal  = static_cast<uint32_t>(maxClips) * static_cast<uint32_t>(ammoPerClip);
                    const uint32_t minNeeded = static_cast<uint32_t>(curInMag) + static_cast<uint32_t>(ammoPerClip);
                    uint32_t desired32 = (maxTotal > minNeeded) ? maxTotal : minNeeded;
                    if (desired32 > 999u) desired32 = 999u;
                    const uint16_t desired = static_cast<uint16_t>(desired32);
                    uint16_t& curAmmo = *reinterpret_cast<uint16_t*>(wp + 0x5F6);
                    if (curAmmo < desired) {
                        curAmmo = desired;
                        *(wp + 0x5F8) = static_cast<uint8_t>((*(wp + 0x5F8) + 1u) & 0x0Fu);
                    }
                }
                SuppressHumanNonMgMountable(pc, pawn, weapon, psClass);
            }
            ApplyHumanHammerBuildPolicy(pawn, g_cfgInstantFreeBuild != 0);
            const bool fastRepOn = (g_cfgFastVehicleRepair != 0 || g_cfgTankBattleMode != 0);
            const float wtNow = (world && IsSafeUObjectLive(world))
                ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520) : 0.0f;
            ApplyHumanBlowtorchRepairPolicy(pawn, fastRepOn, true, wtNow);
        }
    };
    if (activePC) applyPC(activePC);

    // 4. All players Level 50 (unlocks Commander >= Lv30), 0 TK punish, human infinite reserve ammo & 0 breath sway
    void* psData = *reinterpret_cast<void**>(gs + 0x238);
    int32_t psNum = *reinterpret_cast<int32_t*>(gs + 0x240);
    if (psData && psNum > 0 && psNum <= 16384 && psClass) {
        auto** players = reinterpret_cast<void**>(psData);
        for (int32_t i = 0; i < psNum; ++i) {
            void* ps = players[i];
            if (!ps || !IsA_Fast(ps, psClass)) continue;
            auto* psBytes = reinterpret_cast<uint8_t*>(ps);
            uint16_t& lvl = *reinterpret_cast<uint16_t*>(psBytes + 0x4B0);
            if (lvl < 50u) lvl = 50u;
            *reinterpret_cast<float*>(psBytes + 0x834) = 0.0f; // AccruedPunishTime
            *(psBytes + 0x831) = 0;                            // NumPunishments
            if ((psBytes[0x22A] & 8u) == 0u && g_cfgFreeTeamSwitch != 0) {
                *reinterpret_cast<float*>(psBytes + 0x4A8) = 0.0f; // LastTeamSwitchTime
            }

            // Sync native Tab Scoreboard CombatEffectiveness (+0x3A4 TotalScoreData, +0x3B4 CurrentLifeScoreData)
            // with confirmed NumKills (+0x378) so pressing Tab in-game displays live kills, deaths, and combat points.
            const int32_t numKills = *reinterpret_cast<const int32_t*>(psBytes + 0x378);
            if (numKills > 0 && numKills < 100000) {
                int32_t& totalCombat = *reinterpret_cast<int32_t*>(psBytes + 0x3A4);
                int32_t& lifeCombat  = *reinterpret_cast<int32_t*>(psBytes + 0x3B4);
                const int32_t minScore = numKills * 10;
                if (totalCombat < minScore) totalCombat = minScore;
                if (lifeCombat < 0 || lifeCombat < minScore) lifeCombat = minScore;
            }

            void* owner = *reinterpret_cast<void**>(psBytes + 0xE0);
            if (owner && owner != activePC) applyPC(owner);
        }
    }

    // 5. All registered spawns (Garrisons, Outposts, Airheads, Halftracks) = 5s live wave timer & valid spawn ring
    ApplyRegisteredSpawnsSandbox(thisGS, worldTime);
    const int32_t spNum = *reinterpret_cast<int32_t*>(gs + 0x418);

    // 6. All Axis & Allied Commander Abilities
    void* abClass = g_fnCmdAbilityStaticClass ? g_fnCmdAbilityStaticClass() : nullptr;
    void* plClass = g_fnPlaceAbilityStaticClass ? g_fnPlaceAbilityStaticClass() : nullptr;
    void* pnClass = g_fnPlaneAbilityStaticClass ? g_fnPlaneAbilityStaticClass() : nullptr;
    void* pdClass = g_fnPlaneDropStaticClass ? g_fnPlaneDropStaticClass() : nullptr;
    void* svClass = g_fnSpawnVehStaticClass ? g_fnSpawnVehStaticClass() : nullptr;
    const int32_t axisAbNum   = *reinterpret_cast<int32_t*>(gs + 0x678);
    const int32_t alliesAbNum = *reinterpret_cast<int32_t*>(gs + 0x688);
    if (abClass) {
        ApplyCommanderAbilitySandbox(
            *reinterpret_cast<void**>(gs + 0x670), axisAbNum,
            abClass, plClass, pnClass, pdClass, svClass, g_cfgZombieTeam == 1);
        ApplyCommanderAbilitySandbox(
            *reinterpret_cast<void**>(gs + 0x680), alliesAbNum,
            abClass, plClass, pnClass, pdClass, svClass, g_cfgZombieTeam == 2);
    }

    if (world && IsSafeUObjectLive(world)) {
        SyncUpgradeDataSupplies(world, g_cfgInstantFreeBuild != 0, false);
    }

    if (firstForGS) {
        g_lastSandboxGS = thisGS;
        LogMsg("Offline sandbox rules applied (gs=0x%p, pc=0x%p, players=%d, spawns=%d, axisAb=%d, alliesAb=%d, res=30000, respawn=5s, lv=50)",
            thisGS, activePC, psNum, spNum, axisAbNum, alliesAbNum);
    }
    if (g_lastSandboxFullGS != thisGS && psNum > 0 && (axisAbNum > 0 || alliesAbNum > 0)) {
        g_lastSandboxFullGS = thisGS;
        LogMsg("Offline sandbox fully synced (gs=0x%p, players=%d, spawns=%d, axisAb=%d, alliesAb=%d)",
            thisGS, psNum, spNum, axisAbNum, alliesAbNum);
    }
}

// ---------------------------------------------------------------------------
// ListenServer Per-Frame Driver (invoked from AShooterPlayerController::Tick & GameState::Tick)
//   Spawns complete vanilla strongpoint MapData (AHLLMapData_Sector -> UHLLMapIcon_Sector)
//   and 3D HUD strongpoint markers (UHLLIndicatorComponent_Sector) on NM_ListenServer,
//   keeps OnSectorOwnerChanged / OnSectorStateChanged synchronized when sectors change,
//   and maintains offline ListenServer sandbox rules.
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// AI Director Commander System (1.0 Hz, Vanilla Cooldowns, Offensive Strikes Only)
//   * Uses ONLY native offensive strikes: Bombing Run (DropperPlane -> BombingRunDrop),
//     Precision Strike (DiveBomber), Strafing Run (StrafingRun), and Katyusha / Artillery
//     Barrage (ProjectileStrike, non-smoke). NEVER uses vehicle spawns, airheads, supply
//     drops, recon planes, smoke, reinforce, encourage, or resource conversion.
//   * Enforces each ability's TRUE original vanilla CooldownTime (+0x240 cached before
//     sandbox override, min floor 240s; defaults: 600s Bombing/Artillery, 1200s Precision,
//     300s Strafing) PLUS 150s per-team spacing & 135/180s match-start warmup.
//   * Automatically yields full control of team T to the human player whenever the human
//     occupies EPlayerRole::ArmyCommander (13) on team T, while the enemy team keeps its
//     AI Commander active. Toggleable live via solo.ini / 单机控制台 (`AICommander`).
// ---------------------------------------------------------------------------
enum class AiStrikeKind : uint8_t {
    None = 0,
    BombingRun = 1,
    ArtilleryBarrage = 2,
    PrecisionStrike = 3,
    StrafingRun = 4,
};

bool ReadFNameIndexSafe(uint32_t nameIdx, char* out, size_t outSz) {
    if (!out || outSz < 2 || g_gameBase == 0) return false;
    out[0] = '\0';
    if (*reinterpret_cast<const uint8_t*>(g_gameBase + ResolveRva(kRva_bNamePoolInitialized)) == 0) return false;
    const uint32_t blockIdx = nameIdx >> 16;
    const uint32_t wordOff  = (nameIdx & 0xFFFFu) * 2u;
    const auto* pool = reinterpret_cast<const uint8_t*>(g_gameBase + ResolveRva(kRva_NamePoolData));
    const uint32_t curBlock = *reinterpret_cast<const uint32_t*>(pool + 0x08);
    if (blockIdx > curBlock || blockIdx >= 8192u) return false;
    const uint8_t* blk = *reinterpret_cast<const uint8_t* const*>(pool + 0x10 + blockIdx * sizeof(void*));
    if (!blk) return false;
    const uint16_t hdr = *reinterpret_cast<const uint16_t*>(blk + wordOff);
    const uint32_t len = hdr >> 6;
    const bool wide = (hdr & 1u) != 0;
    if (len == 0 || len >= 256u) return false;
    const size_t copyLen = std::min<size_t>(len, outSz - 1);
    if (!wide) {
        std::memcpy(out, blk + wordOff + 2u, copyLen);
    } else {
        const auto* ws = reinterpret_cast<const uint16_t*>(blk + wordOff + 2u);
        for (size_t i = 0; i < copyLen; ++i) out[i] = (ws[i] < 128u) ? static_cast<char>(ws[i]) : '?';
    }
    out[copyLen] = '\0';
    return true;
}

bool ReadUObjectNameSafe(void* obj, char* out, size_t outSz) {
    if (!obj || !out || outSz < 2) return false;
    const uint32_t nameIdx = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x18);
    return ReadFNameIndexSafe(nameIdx, out, outSz);
}

bool StrContainsCI_Local(const char* hay, const char* needle);

// ---------------------------------------------------------------------------
// World Render Optimizer (Grass / Foliage / Global Shadow / PostFX / Particles)
// Snapshots vanilla CVar values before first override and restores cleanly on 0/Vanilla or unload.
// ---------------------------------------------------------------------------
void* FindConsoleVar(const wchar_t* name) {
    if (!g_gameBase || !name || !name[0]) return nullptr;
    void* mgr = *reinterpret_cast<void* const*>(g_gameBase + ResolveRva(kRva_ConsoleManager_Singleton));
    if (!mgr) return nullptr;
    auto** vt = *reinterpret_cast<void***>(mgr);
    if (!vt) return nullptr;
    auto fnFind = reinterpret_cast<FnFindCVar>(vt[0xB0 / sizeof(void*)]);
    return fnFind ? fnFind(mgr, name, 1) : nullptr;
}

void ApplyCVarInt(const wchar_t* name, int32_t val, bool restoreOriginal) {
    void* cvar = FindConsoleVar(name);
    if (!cvar) return;
    auto** vt = *reinterpret_cast<void***>(cvar);
    if (!vt) return;
    auto fnSet = reinterpret_cast<FnCVarSetStr>(vt[0x80 / sizeof(void*)]);
    auto fnGet = reinterpret_cast<FnCVarGetInt>(vt[0x90 / sizeof(void*)]);
    if (!fnSet || !fnGet) return;

    std::wstring key(name);
    if (restoreOriginal) {
        auto it = g_cvarOrigInt.find(key);
        if (it == g_cvarOrigInt.end()) return;
        val = it->second;
    } else if (g_cvarOrigInt.find(key) == g_cvarOrigInt.end()) {
        g_cvarOrigInt.emplace(key, fnGet(cvar));
    }
    wchar_t buf[32] = {};
    std::swprintf(buf, 32, L"%d", val);
    fnSet(cvar, buf, kECVF_SetByConsole);
}

void ApplyCVarFloat(const wchar_t* name, float val, bool restoreOriginal) {
    void* cvar = FindConsoleVar(name);
    if (!cvar) return;
    auto** vt = *reinterpret_cast<void***>(cvar);
    if (!vt) return;
    auto fnSet = reinterpret_cast<FnCVarSetStr>(vt[0x80 / sizeof(void*)]);
    auto fnGet = reinterpret_cast<FnCVarGetFloat>(vt[0x98 / sizeof(void*)]);
    if (!fnSet || !fnGet) return;

    std::wstring key(name);
    if (restoreOriginal) {
        auto it = g_cvarOrigFloat.find(key);
        if (it == g_cvarOrigFloat.end()) return;
        val = it->second;
    } else if (g_cvarOrigFloat.find(key) == g_cvarOrigFloat.end()) {
        g_cvarOrigFloat.emplace(key, fnGet(cvar));
    }
    wchar_t buf[32] = {};
    std::swprintf(buf, 32, L"%.3f", val);
    fnSet(cvar, buf, kECVF_SetByConsole);
}

void RestoreAllWorldPerfCVars() {
    for (const auto& kv : g_cvarOrigInt) {
        void* cvar = FindConsoleVar(kv.first.c_str());
        if (!cvar) continue;
        auto** vt = *reinterpret_cast<void***>(cvar);
        if (!vt) continue;
        auto fnSet = reinterpret_cast<FnCVarSetStr>(vt[0x80 / sizeof(void*)]);
        if (!fnSet) continue;
        wchar_t buf[32] = {};
        std::swprintf(buf, 32, L"%d", kv.second);
        fnSet(cvar, buf, kECVF_SetByConsole);
    }
    for (const auto& kv : g_cvarOrigFloat) {
        void* cvar = FindConsoleVar(kv.first.c_str());
        if (!cvar) continue;
        auto** vt = *reinterpret_cast<void***>(cvar);
        if (!vt) continue;
        auto fnSet = reinterpret_cast<FnCVarSetStr>(vt[0x80 / sizeof(void*)]);
        if (!fnSet) continue;
        wchar_t buf[32] = {};
        std::swprintf(buf, 32, L"%.3f", kv.second);
        fnSet(cvar, buf, kECVF_SetByConsole);
    }
    g_cvarOrigInt.clear();
    g_cvarOrigFloat.clear();
    g_foliageOrig.clear();
    g_worldPerfApplied      = false;
    g_mtCvarsLogged         = false;
    g_gcCvarsLogged         = false;
    g_lastFoliageWorld      = nullptr;
    g_lastFoliageMode       = -1;
    g_lastFoliageLevelCount = -1;
    g_lastFoliageLevelHash  = 0;
    g_autotestLowResApplied = false;
    g_autotestLowResWorld   = nullptr;
}

bool IsSafeUObjectLive(void* obj) {
    if (!obj) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(obj);
    if (addr < 0x10000ULL || (addr & 0x7ULL) != 0ULL) return false;
    const uint32_t flags = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x08);
    if ((flags & 0x30000000u) != 0u) return false; // RF_BeginDestroyed | RF_FinishDestroyed
    void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
    return cls != nullptr;
}

// ---------------------------------------------------------------------------
// Issue #1: Binary-verified UE 4.25 GC Asset Pinning (EInternalObjectFlags::RootSet = bit 30 = 0x40000000)
//   In UE 4.25 (verified at 0x012AE753 & 0x012B157B..0x012B16B8), GC reachability checks bit 30
//   (0x40000000) inside GUObjectArray's FUObjectItem::Flags (+0x08), NOT UObject::ObjectFlags (+0x08).
//   We ONLY pin objects that do NOT already carry RootSet (never touching engine-owned RootSet objects)
//   and unconditionally clear RootSet on every object we pinned on map change, leave, or uninstall.
// ---------------------------------------------------------------------------
RawUObjectItem* GetUObjectItemSafe(int32_t internalIdx) {
    if (!g_guobjectArrayVerified || g_gameBase == 0 || internalIdx < 0) return nullptr;
    const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
    if (internalIdx >= numElements) return nullptr;
    RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
    if (!objects) return nullptr;
    const int32_t chunkIdx    = internalIdx >> 16;
    const int32_t withinChunk = internalIdx & 0xFFFF;
    if (chunkIdx < 0 || chunkIdx >= 1024) return nullptr;
    RawUObjectItem* chunk = objects[chunkIdx];
    if (!chunk) return nullptr;
    return &chunk[withinChunk];
}

// Memory-safe liveness probe for cached raw UObject* pointers that may have survived a GC / map transition.
// Uses VirtualQuery + GUObjectArray identity verification before reading UObject headers so freed/unmapped pages never AV.
bool IsSafeCachedPtrLive(void* obj) {
    if (!obj) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(obj);
    if (addr < 0x10000ULL || (addr & 0x7ULL) != 0ULL) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(obj, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    const DWORD prot = mbi.Protect & 0xFFu;
    const bool readable = (prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
                           prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY);
    if (!readable || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0u) return false;
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    if (addr + 0x20ULL > regionEnd) return false;
    if (!IsSafeUObjectLive(obj)) return false;
    if (g_guobjectArrayVerified) {
        const int32_t internalIdx = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x0C);
        RawUObjectItem* item = GetUObjectItemSafe(internalIdx);
        if (!item || item->Object != obj) return false;
    }
    return true;
}

void PinMatchAssetAgainstGC(void* asset) {
    if (!g_guobjectArrayVerified || g_matchLeavingFreeze || !IsSafeUObjectLive(asset)) return;
    const int32_t internalIdx = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(asset) + 0x0C);
    RawUObjectItem* item = GetUObjectItemSafe(internalIdx);
    if (!item || item->Object != asset) return;

    // Fast path (~2ns): skip PendingKill/Unreachable or any object already marked RootSet (ours OR engine-owned).
    const LONG curFlags = item->Flags;
    if ((curFlags & 0x30000000L) != 0L) return;
    if ((curFlags & 0x40000000L) != 0L) return;
    if (g_pinnedMatchAssets.size() >= kMaxPinnedMatchAssets) return;

    // Atomic CAS loop matching UObjectBaseUtility::AddToRoot (0x012B15E0..0x012B15FA).
    LONG prev = curFlags;
    for (;;) {
        if ((prev & 0x70000000L) != 0L) return; // Bail if RootSet, PendingKill, or Unreachable raced in
        const LONG next = prev | 0x40000000L;
        const LONG actual = InterlockedCompareExchange(&item->Flags, next, prev);
        if (actual == prev) break;
        prev = actual;
    }

    g_pinnedMatchAssets.push_back(PinnedAssetEntry{ asset, internalIdx, item->SerialNumber });
    const LONG64 tot = InterlockedIncrement64(&g_pinnedAssetTotalCount);
    if (g_pinnedMatchAssets.size() <= 8 || (g_pinnedMatchAssets.size() % 16) == 0) {
        char nm[96] = {};
        ReadUObjectNameSafe(asset, nm, sizeof(nm));
        LogMsg("GCPin: pinned active-match asset #%zu (%s, idx=%d, total=%lld)",
               g_pinnedMatchAssets.size(), nm[0] ? nm : "?", internalIdx, static_cast<long long>(tot));
    }
}

void UnpinAllMatchAssets(const char* reason) {
    if (g_pinnedMatchAssets.empty()) return;
    size_t cleared = 0;
    size_t skipped = 0;
    for (const PinnedAssetEntry& e : g_pinnedMatchAssets) {
        RawUObjectItem* item = GetUObjectItemSafe(e.internalIdx);
        if (!item || item->Object != e.obj || (e.serialNumber != 0 && item->SerialNumber != e.serialNumber)) {
            ++skipped;
            continue;
        }
        // Atomic CAS loop matching UObjectBaseUtility::RemoveFromRoot (0x012B16A0..0x012B16B6).
        LONG prev = item->Flags;
        while ((prev & 0x40000000L) != 0L) {
            const LONG next = prev & ~0x40000000L;
            const LONG actual = InterlockedCompareExchange(&item->Flags, next, prev);
            if (actual == prev) {
                ++cleared;
                break;
            }
            prev = actual;
        }
    }
    const size_t total = g_pinnedMatchAssets.size();
    g_pinnedMatchAssets.clear();
    LogMsg("GCPin: unpinned %zu/%zu active-match assets (skipped=%zu, reason=%s)",
           cleared, total, skipped, reason ? reason : "?");
}

void ObserveBotAssetsForGCPin(void* botPawn) {
    if (!g_guobjectArrayVerified || g_matchLeavingFreeze || (!g_soloSingleHumanActive && !g_clientHostSyncValid)) return;
    if (g_pinnedMatchAssets.size() >= kMaxPinnedMatchAssets || !IsSafeUObjectLive(botPawn)) return;

    const auto* pb = reinterpret_cast<const uint8_t*>(botPawn);

    // 1. Body Mesh (USkeletalMeshComponent +0x280 -> SkeletalMesh +0x420)
    void* bodyMesh = *reinterpret_cast<void* const*>(pb + 0x280);
    if (IsSafeUObjectLive(bodyMesh)) {
        PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(bodyMesh) + 0x420));
    }

    // 2. HeadMesh (USkeletalMeshComponent +0x5C0 -> SkeletalMesh +0x420)
    void* headMesh = *reinterpret_cast<void* const*>(pb + 0x5C0);
    if (IsSafeUObjectLive(headMesh)) {
        PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(headMesh) + 0x420));
    }

    // 3. Helmet (+0x5C8) & HelmetAccessory (+0x5D0) (UStaticMeshComponent -> StaticMesh +0x430)
    void* helmetComp = *reinterpret_cast<void* const*>(pb + 0x5C8);
    if (IsSafeUObjectLive(helmetComp)) {
        PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(helmetComp) + 0x430));
    }
    void* helmetAccComp = *reinterpret_cast<void* const*>(pb + 0x5D0);
    if (IsSafeUObjectLive(helmetAccComp)) {
        PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(helmetAccComp) + 0x430));
    }

    // 4. CurrentWeapon (+0x610) -> UClass (+0x10) & Mesh3P (+0x400 -> SkeletalMesh +0x420)
    void* weapon = *reinterpret_cast<void* const*>(pb + 0x610);
    if (IsSafeUObjectLive(weapon)) {
        const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
        PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(wb + 0x10));
        void* weapMesh3P = *reinterpret_cast<void* const*>(wb + 0x400);
        if (IsSafeUObjectLive(weapMesh3P)) {
            PinMatchAssetAgainstGC(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weapMesh3P) + 0x420));
        }
    }
}

void ApplyWorldFoliageComponents(void* world, int foliageMode, bool logStats) {
    if (!IsSafeUObjectLive(world) || !g_fnSceneSetVisibility || !g_fnPrimSetCastShadow) return;
    if (foliageMode == 0 && g_foliageOrig.empty()) return;

    struct RawTArray { void** Data; int32_t Num; int32_t Max; };
    const auto& levelsArr = *reinterpret_cast<const RawTArray*>(reinterpret_cast<const uint8_t*>(world) + 0x148);

    void* fallbackLevel = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x30);
    int32_t levelCount = (levelsArr.Data && levelsArr.Num > 0 && levelsArr.Num <= 256) ? levelsArr.Num : 1;
    void**  levelPtrs  = (levelsArr.Data && levelsArr.Num > 0 && levelsArr.Num <= 256) ? levelsArr.Data : &fallbackLevel;

    // P1-3: Compute fast signature of loaded levels + actor counts to skip redundant 5s walks on unchanged levels!
    uint64_t levelHash = static_cast<uint64_t>(levelCount) * 0x9E3779B97F4A7C15ULL;
    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsSafeUObjectLive(lvl)) continue;
        const auto& aArr = *reinterpret_cast<const RawTArray*>(reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        const uint64_t item = reinterpret_cast<uintptr_t>(lvl) ^
                              (static_cast<uint64_t>(static_cast<uint32_t>(aArr.Num)) << 33);
        levelHash ^= item + 0x9E3779B97F4A7C15ULL + (levelHash << 6) + (levelHash >> 2);
    }
    if (!logStats &&
        world == g_lastFoliageWorld &&
        foliageMode == g_lastFoliageMode &&
        levelCount == g_lastFoliageLevelCount &&
        levelHash == g_lastFoliageLevelHash) {
        return;
    }

    int totalComps = 0, hiddenComps = 0, noCollComps = 0, shadowOffComps = 0;

    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsSafeUObjectLive(lvl)) continue;
        const auto& actorsArr = *reinterpret_cast<const RawTArray*>(reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        if (!actorsArr.Data || actorsArr.Num <= 0 || actorsArr.Num > 65536) continue;

        for (int32_t ai = 0; ai < actorsArr.Num; ++ai) {
            void* act = actorsArr.Data[ai];
            if (!IsSafeUObjectLive(act)) continue;
            void* actCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(act) + 0x10);
            char actClsName[96] = {};
            if (!ReadUObjectNameSafe(actCls, actClsName, sizeof(actClsName))) continue;
            if (std::strcmp(actClsName, "InstancedFoliageActor") != 0) continue;

            // Iterate AActor::OwnedComponents (TSet<UActorComponent*> at +0x1A0, element stride 0x10)
            const uint8_t* setBase = reinterpret_cast<const uint8_t*>(act) + 0x1A0;
            const uint8_t* elemData = *reinterpret_cast<const uint8_t* const*>(setBase + 0x00);
            const int32_t  elemNum  = *reinterpret_cast<const int32_t*>(setBase + 0x08);
            const uint32_t* inlineBits = reinterpret_cast<const uint32_t*>(setBase + 0x10);
            const uint32_t* heapBits   = *reinterpret_cast<const uint32_t* const*>(setBase + 0x20);
            const int32_t   numBits    = *reinterpret_cast<const int32_t*>(setBase + 0x28);
            if (!elemData || elemNum <= 0 || elemNum > 4096 || numBits <= 0) continue;
            const uint32_t* bits = heapBits ? heapBits : inlineBits;
            const int32_t limit = std::min(elemNum, numBits);

            for (int32_t ci = 0; ci < limit; ++ci) {
                if (((bits[ci >> 5] >> (ci & 31)) & 1u) == 0u) continue;
                void* comp = *reinterpret_cast<void* const*>(elemData + static_cast<size_t>(ci) * 0x10);
                if (!IsSafeUObjectLive(comp)) continue;
                void* cCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(comp) + 0x10);
                char cClsName[96] = {};
                if (!ReadUObjectNameSafe(cCls, cClsName, sizeof(cClsName))) continue;
                if (!StrContainsCI_Local(cClsName, "FoliageInstancedStaticMesh") &&
                    !StrContainsCI_Local(cClsName, "HierarchicalInstancedStaticMesh")) continue;

                auto* cb = reinterpret_cast<const uint8_t*>(comp);
                const uint8_t curVis = (*(cb + 0x14C) >> 5) & 1u;
                const uint8_t curSh  = (*(cb + 0x20B) >> 3) & 1u;

                auto it = g_foliageOrig.find(comp);
                if (it == g_foliageOrig.end()) {
                    FoliageCompOrig orig{};
                    orig.origVisible    = curVis;
                    orig.origCastShadow = curSh;
                    auto** cvt = *reinterpret_cast<void***>(comp);
                    using FnGetColl = uint8_t(*)(void*);
                    using FnGetResp = uint8_t(*)(void*, uint8_t);
                    auto fnColl = cvt ? reinterpret_cast<FnGetColl>(cvt[0x4C8 / sizeof(void*)]) : nullptr;
                    auto fnResp = cvt ? reinterpret_cast<FnGetResp>(cvt[0x4D0 / sizeof(void*)]) : nullptr;
                    orig.collEnabled = fnColl ? fnColl(comp) : 3u;
                    orig.pawnResp    = fnResp ? fnResp(comp, 2u /*ECC_Pawn*/) : 2u;
                    orig.vehResp     = fnResp ? fnResp(comp, 6u /*ECC_Vehicle*/) : 2u;

                    // Verify the StaticMesh actually has PhysX collision geometry (BodySetup +0x88 -> AggGeom +0x28):
                    // decorative bushes/wheat/grass often inherit BlockAllDynamic profile while having 0 collision shapes!
                    bool hasGeom = true;
                    void* sm = *reinterpret_cast<void* const*>(cb + 0x430); // UStaticMeshComponent::StaticMesh
                    if (IsSafeUObjectLive(sm)) {
                        void* bs = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(sm) + 0x88); // UStaticMesh::BodySetup
                        if (!IsSafeUObjectLive(bs)) {
                            hasGeom = false;
                        } else {
                            const auto* bsb = reinterpret_cast<const uint8_t*>(bs);
                            const uint8_t traceFlag = *(bsb + 0x8C); // CTF_UseComplexAsSimple == 3
                            const int32_t nSphere = *reinterpret_cast<const int32_t*>(bsb + 0x28 + 0x08);
                            const int32_t nBox    = *reinterpret_cast<const int32_t*>(bsb + 0x38 + 0x08);
                            const int32_t nSphyl  = *reinterpret_cast<const int32_t*>(bsb + 0x48 + 0x08);
                            const int32_t nConvex = *reinterpret_cast<const int32_t*>(bsb + 0x58 + 0x08);
                            if (traceFlag != 3u && nSphere <= 0 && nBox <= 0 && nSphyl <= 0 && nConvex <= 0) {
                                hasGeom = false;
                            }
                        }
                    }

                    // Physically blocks movement iff collision enabled AND blocks Pawn/Vehicle AND has collision geometry
                    orig.blocksMove = hasGeom && (orig.collEnabled != 0u) && (orig.pawnResp == 2u || orig.vehResp == 2u);
                    it = g_foliageOrig.emplace(comp, orig).first;
                }
                const FoliageCompOrig& orig = it->second;
                totalComps++;
                if (!orig.blocksMove) noCollComps++;

                uint8_t wantVis = orig.origVisible;
                uint8_t wantSh  = orig.origCastShadow;
                if (foliageMode == 1) {
                    wantSh = 0u;
                } else if (foliageMode == 2) {
                    wantSh = 0u;
                    if (!orig.blocksMove) wantVis = 0u;
                } else if (foliageMode >= 3) {
                    wantSh = 0u;
                    wantVis = 0u;
                }

                if (curVis != wantVis) {
                    g_fnSceneSetVisibility(comp, wantVis, 1u);
                }
                if (curSh != wantSh) {
                    g_fnPrimSetCastShadow(comp, wantSh);
                }
                if (wantVis == 0u) hiddenComps++;
                if (wantSh  == 0u) shadowOffComps++;
            }
        }
    }

    g_lastFoliageWorld      = world;
    g_lastFoliageMode       = foliageMode;
    g_lastFoliageLevelCount = levelCount;
    g_lastFoliageLevelHash  = levelHash;

    if (logStats) {
        LogMsg("WorldPerf foliage: mode=%d levels=%d comps=%d noColl=%d hidden=%d shadowOff=%d",
               foliageMode, levelCount, totalComps, noCollComps, hiddenComps, shadowOffComps);
    }
}

// ---------------------------------------------------------------------------
// Native HLL Water Volume Scanner, NavMesh Exclusion & GR Site IPC
//   - Scans live AHLLWaterVolume & APhysicsVolume(bWaterVolume) across all
//     UWorld::Levels (+0x148) -> ULevel::Actors (+0x98), extracting exact
//     rotated OBBs from WaterVolume (UBoxComponent +0x270) / BrushComponent
//     (+0x238) / RootComponent (+0x130) and exact surface Z from SurfacePlane
//     (+0x280 -> GetWaterPlaneHeightWS).
//   - Exports atomically to <modDir>\water_volumes.txt whenever map or volume
//     geometry changes (picks up streamed sublevels reliably).
//   - Feeds HLLNav::SetWaterCheckCallback so Recast marks deep submerged
//     riverbeds/canals (>85cm below surface) as RC_NULL_AREA while keeping
//     dry bridges & shallow puddles walkable.
//   - Polls <modDir>\gr_site_req.txt (zero cost when absent) and writes
//     <modDir>\gr_site_res.txt atomically with native water + halo + Recast
//     connectivity + straight-segment river-block evaluation.
// ---------------------------------------------------------------------------
struct CachedWaterVol {
    float cx = 0.0f, cy = 0.0f, cz = 0.0f;
    float ex = 0.0f, ey = 0.0f, ez = 0.0f;
    float ux = 1.0f, uy = 0.0f;
    float vx = 0.0f, vy = 1.0f;
    float topZ = 0.0f;
    float bottomZ = 0.0f;
    float aabbMinX = 0.0f, aabbMaxX = 0.0f;
    float aabbMinY = 0.0f, aabbMaxY = 0.0f;
    bool  isHllWater = false;
    char  name[96]{};
};

std::vector<CachedWaterVol> g_waterVolumes;
void*    g_waterScanWorld        = nullptr;
int32_t  g_waterScanLevelCount   = -1;
uint64_t g_waterScanLevelHash    = 0;
DWORD    g_waterLastScanMs       = 0;
int32_t  g_waterExportRev        = 0;
int32_t  g_waterExportedCount    = -1;
uint64_t g_waterExportedGeomHash = 0;
bool     g_waterExportedForWorld = false;
char     g_waterExportedMap[128] = {};

int64_t  g_grSiteLastReqSeq      = -1;
FILETIME g_grSiteLastWriteTime   = {};
DWORD    g_grSiteLastFileSize    = 0;

void ResetWaterAndGrSiteState(bool deleteFiles) {
    g_waterVolumes.clear();
    g_waterScanWorld        = nullptr;
    g_waterScanLevelCount   = -1;
    g_waterScanLevelHash    = 0;
    g_waterLastScanMs       = 0;
    g_waterExportedCount    = -1;
    g_waterExportedGeomHash = 0;
    g_waterExportedForWorld = false;
    g_waterExportedMap[0]   = '\0';
    g_grSiteLastReqSeq      = -1;
    g_grSiteLastWriteTime   = {};
    g_grSiteLastFileSize    = 0;
    if (deleteFiles) {
        if (g_waterVolumesPath[0]    != L'\0') DeleteFileW(g_waterVolumesPath);
        if (g_waterVolumesTmpPath[0] != L'\0') DeleteFileW(g_waterVolumesTmpPath);
        if (g_grSiteReqPath[0]       != L'\0') DeleteFileW(g_grSiteReqPath);
        if (g_grSiteResPath[0]       != L'\0') DeleteFileW(g_grSiteResPath);
        if (g_grSiteResTmpPath[0]    != L'\0') DeleteFileW(g_grSiteResTmpPath);
    }
}

bool WriteTextFileAtomic(const wchar_t* tmpPath, const wchar_t* finalPath, const char* data, size_t len) {
    if (!tmpPath || tmpPath[0] == L'\0' || !finalPath || finalPath[0] == L'\0' || !data) return false;
    HANDLE hFile = CreateFileW(tmpPath, GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    size_t writtenTotal = 0;
    bool ok = true;
    while (writtenTotal < len) {
        DWORD chunk = 0;
        const DWORD toWrite = static_cast<DWORD>(std::min<size_t>(len - writtenTotal, 65536u));
        if (!WriteFile(hFile, data + writtenTotal, toWrite, &chunk, nullptr) || chunk == 0) {
            ok = false;
            break;
        }
        writtenTotal += chunk;
    }
    CloseHandle(hFile);
    if (!ok) {
        DeleteFileW(tmpPath);
        return false;
    }
    if (!MoveFileExW(tmpPath, finalPath, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmpPath);
        return false;
    }
    return true;
}

bool ReadSceneCompWorldBounds(void* comp, float& cx, float& cy, float& cz,
                              float& ex, float& ey, float& ez) {
    if (!IsSafeUObjectLive(comp)) return false;
    const auto* cb = reinterpret_cast<const uint8_t*>(comp);
    // USceneComponent::Bounds (FBoxSphereBounds at +0x100: Origin +0x100, BoxExtent +0x10C)
    const float ox  = *reinterpret_cast<const float*>(cb + 0x100);
    const float oy  = *reinterpret_cast<const float*>(cb + 0x104);
    const float oz  = *reinterpret_cast<const float*>(cb + 0x108);
    const float bex = std::fabs(*reinterpret_cast<const float*>(cb + 0x10C));
    const float bey = std::fabs(*reinterpret_cast<const float*>(cb + 0x110));
    const float bez = std::fabs(*reinterpret_cast<const float*>(cb + 0x114));
    if (!std::isfinite(ox) || !std::isfinite(oy) || !std::isfinite(oz) ||
        !std::isfinite(bex) || !std::isfinite(bey) || !std::isfinite(bez)) {
        return false;
    }
    if (bex < 50.0f || bey < 50.0f || bex > 500000.0f || bey > 500000.0f) return false;
    cx = ox; cy = oy; cz = oz;
    ex = bex; ey = bey; ez = bez;
    return true;
}

bool ExtractWaterVolumeOBB(void* act, bool isHllWater, CachedWaterVol& out) {
    if (!IsSafeUObjectLive(act)) return false;
    const auto* ab = reinterpret_cast<const uint8_t*>(act);
    out = CachedWaterVol{};
    out.isHllWater = isHllWater;

    char rawName[96] = {};
    if (!ReadUObjectNameSafe(act, rawName, sizeof(rawName)) || rawName[0] == '\0') {
        std::snprintf(rawName, sizeof(rawName), "WaterVol");
    }
    // Skip CDOs / archetypes
    if (std::strncmp(rawName, "Default__", 9) == 0) return false;
    size_t ni = 0;
    for (size_t i = 0; rawName[i] != '\0' && ni + 1 < sizeof(out.name); ++i) {
        const char ch = rawName[i];
        out.name[ni++] = (ch == '|' || ch == '\r' || ch == '\n') ? '_' : ch;
    }
    out.name[ni] = '\0';

    bool gotGeom = false;
    if (isHllWater) {
        // Primary: AHLLWaterVolume::WaterVolume (UBoxComponent* at +0x270)
        //   ComponentToWorld FTransform at +0x1C0 (Quat +0x1C0, Trans +0x1D0, Scale +0x1E0)
        //   UBoxComponent::BoxExtent at +0x410 (X, Y, Z)
        void* waterBox = *reinterpret_cast<void* const*>(ab + 0x270);
        if (IsSafeUObjectLive(waterBox)) {
            const auto* wb = reinterpret_cast<const uint8_t*>(waterBox);
            const float qx = *reinterpret_cast<const float*>(wb + 0x1C0);
            const float qy = *reinterpret_cast<const float*>(wb + 0x1C4);
            const float qz = *reinterpret_cast<const float*>(wb + 0x1C8);
            const float qw = *reinterpret_cast<const float*>(wb + 0x1CC);
            const float tx = *reinterpret_cast<const float*>(wb + 0x1D0);
            const float ty = *reinterpret_cast<const float*>(wb + 0x1D4);
            const float tz = *reinterpret_cast<const float*>(wb + 0x1D8);
            const float sx = std::fabs(*reinterpret_cast<const float*>(wb + 0x1E0));
            const float sy = std::fabs(*reinterpret_cast<const float*>(wb + 0x1E4));
            const float sz = std::fabs(*reinterpret_cast<const float*>(wb + 0x1E8));
            const float bx = std::fabs(*reinterpret_cast<const float*>(wb + 0x410));
            const float by = std::fabs(*reinterpret_cast<const float*>(wb + 0x414));
            const float bz = std::fabs(*reinterpret_cast<const float*>(wb + 0x418));
            const float ex = bx * sx;
            const float ey = by * sy;
            const float ez = bz * sz;
            if (std::isfinite(tx) && std::isfinite(ty) && std::isfinite(tz) &&
                std::isfinite(ex) && std::isfinite(ey) && std::isfinite(ez) &&
                ex >= 50.0f && ey >= 50.0f && ex <= 500000.0f && ey <= 500000.0f) {
                out.cx = tx; out.cy = ty; out.cz = tz;
                out.ex = ex; out.ey = ey; out.ez = std::max(ez, 10.0f);

                // Normalize quaternion and extract exact horizontal local X (u) & Y (v) unit axes
                float qn = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
                float nqx = 0.0f, nqy = 0.0f, nqz = 0.0f, nqw = 1.0f;
                if (std::isfinite(qn) && qn > 1e-4f) {
                    const float invQ = 1.0f / qn;
                    nqx = qx * invQ; nqy = qy * invQ; nqz = qz * invQ; nqw = qw * invQ;
                }
                const float rx = 1.0f - 2.0f * (nqy * nqy + nqz * nqz);
                const float ry = 2.0f * (nqx * nqy + nqz * nqw);
                const float rLen = std::hypot(rx, ry);
                if (std::isfinite(rLen) && rLen > 1e-4f) {
                    out.ux = rx / rLen;
                    out.uy = ry / rLen;
                } else {
                    out.ux = 1.0f;
                    out.uy = 0.0f;
                }
                const float yx = 2.0f * (nqx * nqy - nqz * nqw);
                const float yy = 1.0f - 2.0f * (nqx * nqx + nqz * nqz);
                const float yLen = std::hypot(yx, yy);
                if (std::isfinite(yLen) && yLen > 1e-4f) {
                    out.vx = yx / yLen;
                    out.vy = yy / yLen;
                } else {
                    out.vx = -out.uy;
                    out.vy =  out.ux;
                }
                gotGeom = true;
            } else if (ReadSceneCompWorldBounds(waterBox, out.cx, out.cy, out.cz, out.ex, out.ey, out.ez)) {
                out.ux = 1.0f; out.uy = 0.0f;
                out.vx = 0.0f; out.vy = 1.0f;
                gotGeom = true;
            }
        }
        // Fallback for AHLLWaterVolume if WaterVolume box was null/degenerate: SurfacePlane / BrushComponent / RootComponent
        if (!gotGeom) {
            void* fallbacks[3] = {
                *reinterpret_cast<void* const*>(ab + 0x280),
                *reinterpret_cast<void* const*>(ab + 0x238),
                *reinterpret_cast<void* const*>(ab + 0x130),
            };
            for (void* comp : fallbacks) {
                if (ReadSceneCompWorldBounds(comp, out.cx, out.cy, out.cz, out.ex, out.ey, out.ez)) {
                    out.ux = 1.0f; out.uy = 0.0f;
                    out.vx = 0.0f; out.vy = 1.0f;
                    gotGeom = true;
                    break;
                }
            }
        }
        if (!gotGeom) return false;

        // Exact water surface Z from AHLLWaterVolume::GetWaterPlaneHeightWS (SurfacePlane +0x280 -> +0x1D8)
        float surfZ = out.cz + out.ez;
        void* surfPlane = *reinterpret_cast<void* const*>(ab + 0x280);
        if (IsSafeUObjectLive(surfPlane) && g_fnWaterGetPlaneHeightWS) {
            const float wsZ = g_fnWaterGetPlaneHeightWS(act);
            if (std::isfinite(wsZ)) surfZ = wsZ;
        }
        out.topZ    = surfZ;
        out.bottomZ = std::min(out.cz - out.ez, surfZ - 2.0f * std::max(out.ez, 100.0f));
    } else {
        // Plain APhysicsVolume with bWaterVolume (+0x264 bit 0)
        void* brushComp = *reinterpret_cast<void* const*>(ab + 0x238);
        void* rootComp  = *reinterpret_cast<void* const*>(ab + 0x130);
        if (!ReadSceneCompWorldBounds(brushComp, out.cx, out.cy, out.cz, out.ex, out.ey, out.ez)) {
            if (!ReadSceneCompWorldBounds(rootComp, out.cx, out.cy, out.cz, out.ex, out.ey, out.ez)) {
                return false;
            }
        }
        out.ux = 1.0f; out.uy = 0.0f;
        out.vx = 0.0f; out.vy = 1.0f;
        out.topZ    = out.cz + out.ez;
        out.bottomZ = out.cz - out.ez;
    }

    const float aabbEx = std::fabs(out.ux) * out.ex + std::fabs(out.vx) * out.ey;
    const float aabbEy = std::fabs(out.uy) * out.ex + std::fabs(out.vy) * out.ey;
    out.aabbMinX = out.cx - aabbEx;
    out.aabbMaxX = out.cx + aabbEx;
    out.aabbMinY = out.cy - aabbEy;
    out.aabbMaxY = out.cy + aabbEy;
    return true;
}

void InvalidateNavTilesForWaterVolume(const CachedWaterVol& w) {
    // Only touches already-built tiles (O(1) map lookup in HLLNav::InvalidateTileAt);
    // stride 3200cm = 32m Recast tile width, capped so huge ocean planes stay bounded.
    constexpr float kTileStepCm = 3200.0f;
    const float minX = w.aabbMinX;
    const float maxX = w.aabbMaxX;
    const float minY = w.aabbMinY;
    const float maxY = w.aabbMaxY;
    const int stepsX = std::min(24, std::max(1, static_cast<int>(std::ceil((maxX - minX) / kTileStepCm)) + 1));
    const int stepsY = std::min(24, std::max(1, static_cast<int>(std::ceil((maxY - minY) / kTileStepCm)) + 1));
    const float dx = (stepsX > 1) ? ((maxX - minX) / static_cast<float>(stepsX - 1)) : 0.0f;
    const float dy = (stepsY > 1) ? ((maxY - minY) / static_cast<float>(stepsY - 1)) : 0.0f;
    for (int iy = 0; iy < stepsY; ++iy) {
        const float py = minY + static_cast<float>(iy) * dy;
        for (int ix = 0; ix < stepsX; ++ix) {
            const float px = minX + static_cast<float>(ix) * dx;
            HLLNav::InvalidateTileAt({ px, py, w.topZ });
        }
    }
}

void TickWaterVolumeScanner(void* world, DWORD nowMs) {
    if (!g_waterApiVerified || !IsSafeUObjectLive(world)) return;

    struct RawTArrayPtr { void** Data; int32_t Num; int32_t Max; };
    const auto& levelsArr = *reinterpret_cast<const RawTArrayPtr*>(reinterpret_cast<const uint8_t*>(world) + 0x148);
    void* fallbackLevel = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x30);
    const int32_t levelCount = (levelsArr.Data && levelsArr.Num > 0 && levelsArr.Num <= 256) ? levelsArr.Num : 1;
    void** levelPtrs = (levelsArr.Data && levelsArr.Num > 0 && levelsArr.Num <= 256) ? levelsArr.Data : &fallbackLevel;

    uint64_t levelHash = static_cast<uint64_t>(levelCount) * 0x9E3779B97F4A7C15ULL;
    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsSafeUObjectLive(lvl)) continue;
        const auto& aArr = *reinterpret_cast<const RawTArrayPtr*>(reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        const uint64_t item = reinterpret_cast<uintptr_t>(lvl) ^
                              (static_cast<uint64_t>(static_cast<uint32_t>(aArr.Num)) << 33);
        levelHash ^= item + 0x9E3779B97F4A7C15ULL + (levelHash << 6) + (levelHash >> 2);
    }

    const bool worldChanged = (world != g_waterScanWorld);
    const bool levelsChanged = (levelCount != g_waterScanLevelCount) || (levelHash != g_waterScanLevelHash);
    const bool periodicDue = (g_waterLastScanMs == 0u) || ((nowMs - g_waterLastScanMs) >= 4000u);
    if (!worldChanged && !levelsChanged && !periodicDue) {
        return;
    }

    g_waterScanWorld      = world;
    g_waterScanLevelCount = levelCount;
    g_waterScanLevelHash  = levelHash;
    g_waterLastScanMs     = nowMs;

    void* hllWaterCls = g_fnWaterVolumeStaticClass ? g_fnWaterVolumeStaticClass() : nullptr;
    void* physVolCls  = g_fnPhysicsVolumeStaticClass ? g_fnPhysicsVolumeStaticClass() : nullptr;
    if (!hllWaterCls && !physVolCls) return;

    std::vector<void*> seenActors;
    seenActors.reserve(128);
    std::vector<CachedWaterVol> scanned;
    scanned.reserve(128);

    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsSafeUObjectLive(lvl)) continue;
        const auto& actorsArr = *reinterpret_cast<const RawTArrayPtr*>(reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        if (!actorsArr.Data || actorsArr.Num <= 0 || actorsArr.Num > 65536) continue;

        for (int32_t ai = 0; ai < actorsArr.Num; ++ai) {
            void* act = actorsArr.Data[ai];
            if (!IsSafeUObjectLive(act)) continue;

            const bool isHllWater = (hllWaterCls != nullptr) && IsA_Fast(act, hllWaterCls);
            bool isPhysWater = false;
            if (!isHllWater && physVolCls != nullptr && IsA_Fast(act, physVolCls)) {
                const uint32_t physFlags = *reinterpret_cast<const uint32_t*>(
                    reinterpret_cast<const uint8_t*>(act) + 0x264);
                isPhysWater = (physFlags & 0x1u) != 0u;
            }
            if (!isHllWater && !isPhysWater) continue;

            bool dup = false;
            for (void* s : seenActors) {
                if (s == act) { dup = true; break; }
            }
            if (dup) continue;
            seenActors.push_back(act);

            CachedWaterVol vol{};
            if (ExtractWaterVolumeOBB(act, isHllWater, vol)) {
                scanned.push_back(vol);
            }
        }
    }

    char mapName[128] = {};
    if (!DetectWorldMapName(world, mapName, sizeof(mapName)) || mapName[0] == '\0') {
        std::snprintf(mapName, sizeof(mapName), "unknown");
    }
    for (char* p = mapName; *p != '\0'; ++p) {
        if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p - 'A' + 'a');
        else if (*p == '|' || *p == '\r' || *p == '\n') *p = '_';
    }

    uint64_t geomHash = static_cast<uint64_t>(scanned.size()) * 0x9E3779B97F4A7C15ULL;
    float maxSpanCm = 0.0f;
    for (const auto& v : scanned) {
        const float span = std::max(v.ex, v.ey) * 2.0f;
        if (span > maxSpanCm) maxSpanCm = span;
        const int64_t qx = static_cast<int64_t>(std::llround(v.cx * 0.1f));
        const int64_t qy = static_cast<int64_t>(std::llround(v.cy * 0.1f));
        const int64_t qz = static_cast<int64_t>(std::llround(v.topZ * 0.1f));
        const int64_t qe = static_cast<int64_t>(std::llround((v.ex + v.ey) * 0.1f));
        uint64_t h = static_cast<uint64_t>(qx * 73856093LL ^ qy * 19349663LL ^ qz * 83492791LL ^ qe * 2654435761LL);
        geomHash ^= h + 0x9E3779B97F4A7C15ULL + (geomHash << 6) + (geomHash >> 2);
    }

    const int32_t prevCount = g_waterExportedCount;
    const bool grew = (!worldChanged) && (prevCount >= 0) && (static_cast<int32_t>(scanned.size()) > prevCount);
    g_waterVolumes = std::move(scanned);

    // If a streamed sublevel just added new water volumes after NavMesh tiles started baking,
    // invalidate already-built tiles overlapped by water so underwater polygons get stripped cleanly!
    if (grew) {
        for (const auto& v : g_waterVolumes) {
            InvalidateNavTilesForWaterVolume(v);
        }
    }

    const bool mapChanged   = (std::strcmp(mapName, g_waterExportedMap) != 0);
    const bool countChanged = (static_cast<int32_t>(g_waterVolumes.size()) != g_waterExportedCount);
    const bool geomChanged  = (geomHash != g_waterExportedGeomHash);
    if (!g_waterExportedForWorld || worldChanged || mapChanged || countChanged || geomChanged) {
        ++g_waterExportRev;
        g_waterExportedCount    = static_cast<int32_t>(g_waterVolumes.size());
        g_waterExportedGeomHash = geomHash;
        g_waterExportedForWorld = true;
        std::snprintf(g_waterExportedMap, sizeof(g_waterExportedMap), "%s", mapName);

        std::string payload;
        payload.reserve(128u + g_waterVolumes.size() * 112u);
        char line[256];
        int hdrLen = std::snprintf(line, sizeof(line), "MAP=%s|COUNT=%d|REV=%d\n",
                                   mapName, g_waterExportedCount, g_waterExportRev);
        if (hdrLen > 0) payload.append(line, static_cast<size_t>(hdrLen));

        for (const auto& v : g_waterVolumes) {
            int rowLen = std::snprintf(line, sizeof(line),
                "%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%.5f|%.5f|%.5f|%.5f|%.1f|%s\n",
                v.cx, v.cy, v.cz, v.ex, v.ey, v.ez,
                v.ux, v.uy, v.vx, v.vy, v.topZ, v.name);
            if (rowLen > 0) payload.append(line, static_cast<size_t>(rowLen));
        }

        WriteTextFileAtomic(g_waterVolumesTmpPath, g_waterVolumesPath, payload.data(), payload.size());
        LogMsg("[Water] Exported %d live water volumes (maxSpan=%.0fm) rev=%d map=%s",
               g_waterExportedCount, maxSpanCm * 0.01f, g_waterExportRev, mapName);
    }
}

// Fast O(N) NavMesh underwater predicate registered via HLLNav::SetWaterCheckCallback.
// Returns true for submerged riverbed/canal ground (>85cm below live water surface),
// leaving bridges above water and shallow puddles (<=85cm) walkable!
bool NavWaterCheckCallback(float x, float y, float z) {
    if (g_waterVolumes.empty()) return false;
    for (const auto& w : g_waterVolumes) {
        if (x < w.aabbMinX || x > w.aabbMaxX || y < w.aabbMinY || y > w.aabbMaxY) continue;
        if (z >= w.topZ - 85.0f) continue;
        const float minZ = (w.ez < 90.0f) ? (w.topZ - 1800.0f) : (w.bottomZ - 350.0f);
        if (z < minZ) continue;
        const float dx = x - w.cx;
        const float dy = y - w.cy;
        const float du = dx * w.ux + dy * w.uy;
        const float dv = dx * w.vx + dy * w.vy;
        if (std::fabs(du) <= w.ex && std::fabs(dv) <= w.ey) {
            return true;
        }
    }
    return false;
}

bool TraceWorldGroundZ(void* world, float x, float y, float refZ, float& outGroundZ) {
    outGroundZ = refZ;
    if (!world || !g_fnWorldLineTrace || !g_pDefaultRespParam) return false;
    struct alignas(16) { WaterTraceQueryParams p; uint8_t tail[32]; } qbuf{};
    WaterTraceHitResult hit{};
    // Start 5m above refZ to stay beneath tall tree canopies/roofs while catching uphill banks & bridge decks
    const UEVec3 startLow{ x, y, refZ + 500.0f };
    const UEVec3 endPt{ x, y, refZ - 2500.0f };
    if (g_fnWorldLineTrace(world, &hit, &startLow, &endPt, 0 /*ECC_WorldStatic*/, &qbuf.p, g_pDefaultRespParam) &&
        (hit.flags & 1u) != 0u && (hit.flags & 2u) == 0u && std::isfinite(hit.impactPoint.z)) {
        outGroundZ = hit.impactPoint.z;
        return true;
    }
    // Retry higher if refZ+500 started inside a tall hill/embankment
    hit = WaterTraceHitResult{};
    const UEVec3 startHigh{ x, y, refZ + 2200.0f };
    if (g_fnWorldLineTrace(world, &hit, &startHigh, &endPt, 0 /*ECC_WorldStatic*/, &qbuf.p, g_pDefaultRespParam) &&
        (hit.flags & 1u) != 0u && (hit.flags & 2u) == 0u && std::isfinite(hit.impactPoint.z)) {
        outGroundZ = hit.impactPoint.z;
        return true;
    }
    return false;
}

struct WaterPointEval {
    bool  inWater = false;
    float depthCm = 0.0f;
    float topZ    = -99999.0f;
};

WaterPointEval EvaluateWaterAtPointNative(void* world, float x, float y, float z) {
    WaterPointEval res{};

    // 1. Native engine AHLLWaterVolume::FindWaterVolume (UWorld::OverlapMultiByObjectType)
    if (world && g_fnFindWaterVolume) {
        static constexpr UEQuat kIdentQuat = { 0.0f, 0.0f, 0.0f, 1.0f };
        const UECollisionShape sphereShape = { 2 /*Sphere*/, { 25.0f, 0.0f, 0.0f } };
        const UEVec3 probes[2] = {
            { x, y, z },
            { x, y, z - 55.0f }, // Catches waterline edges within +55cm above water surface
        };
        for (int pi = 0; pi < 2; ++pi) {
            void* vol = g_fnFindWaterVolume(world, &probes[pi], &kIdentQuat, &sphereShape);
            if (!IsSafeUObjectLive(vol)) continue;
            const auto* vb = reinterpret_cast<const uint8_t*>(vol);
            void* surfPlane = *reinterpret_cast<void* const*>(vb + 0x280);
            void* waterBox  = *reinterpret_cast<void* const*>(vb + 0x270);
            float surfZ = -99999.0f;
            float depth = 0.0f;
            if (IsSafeUObjectLive(surfPlane) && g_fnWaterGetPlaneHeightWS) {
                const float wsZ = g_fnWaterGetPlaneHeightWS(vol);
                if (std::isfinite(wsZ)) surfZ = wsZ;
            }
            if (IsSafeUObjectLive(surfPlane) && IsSafeUObjectLive(waterBox) && g_fnWaterGetDepth) {
                const float d = g_fnWaterGetDepth(vol, z);
                if (std::isfinite(d) && d > 0.0f) depth = d;
            }
            if (surfZ > -90000.0f) {
                if (pi == 0 && z < surfZ && (surfZ - z) > depth) {
                    // Direct overlap deeper than BoxExtent.Z still reports true submergence depth
                    depth = surfZ - z;
                }
                if (depth > 15.0f || z <= surfZ + 55.0f) {
                    res.inWater = true;
                    if (depth > res.depthCm) res.depthCm = depth;
                    if (surfZ > res.topZ)    res.topZ    = surfZ;
                }
            } else if (pi == 0) {
                res.inWater = true;
                if (res.depthCm < 20.0f) res.depthCm = 20.0f;
                if (z > res.topZ)        res.topZ    = z;
            }
            if (res.inWater) break;
        }
    }

    // 2. Exact OBB check against all scanned live water volumes (covers APhysicsVolume(bWaterVolume) + margin)
    for (const auto& w : g_waterVolumes) {
        if (x < w.aabbMinX - 80.0f || x > w.aabbMaxX + 80.0f ||
            y < w.aabbMinY - 80.0f || y > w.aabbMaxY + 80.0f) {
            continue;
        }
        const float minZ = (w.ez < 90.0f) ? (w.topZ - 1800.0f) : (w.bottomZ - 450.0f);
        if (z < minZ || z > w.topZ + 55.0f) continue;

        const float dx = x - w.cx;
        const float dy = y - w.cy;
        const float du = dx * w.ux + dy * w.uy;
        const float dv = dx * w.vx + dy * w.vy;
        if (std::fabs(du) <= w.ex + 40.0f && std::fabs(dv) <= w.ey + 40.0f) {
            const float d = std::max(0.0f, w.topZ - z);
            if (d > 15.0f || z <= w.topZ + 55.0f) {
                res.inWater = true;
                if (d > res.depthCm)   res.depthCm = d;
                if (w.topZ > res.topZ) res.topZ    = w.topZ;
            }
        }
    }

    return res;
}

void PollGrSiteRequest(void* world) {
    if (!g_waterApiVerified || g_grSiteReqPath[0] == L'\0' || !IsSafeUObjectLive(world)) return;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(g_grSiteReqPath, GetFileExInfoStandard, &fad)) {
        return; // Zero cost when absent
    }
    if (fad.ftLastWriteTime.dwLowDateTime  == g_grSiteLastWriteTime.dwLowDateTime &&
        fad.ftLastWriteTime.dwHighDateTime == g_grSiteLastWriteTime.dwHighDateTime &&
        fad.nFileSizeLow == g_grSiteLastFileSize) {
        return;
    }

    HANDLE hFile = CreateFileW(g_grSiteReqPath, GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return;

    char buf[256] = {};
    DWORD bytesRead = 0;
    const BOOL okRead = ReadFile(hFile, buf, sizeof(buf) - 1, &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!okRead || bytesRead == 0) return;
    buf[bytesRead] = '\0';

    long long reqSeq = -1;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float gx = 0.0f, gy = 0.0f, gz = 0.0f;
    if (std::sscanf(buf, "%lld|%f|%f|%f|%f|%f|%f", &reqSeq, &x, &y, &z, &gx, &gy, &gz) != 7) {
        return; // Possibly mid-write; retry next frame
    }
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        !std::isfinite(gx) || !std::isfinite(gy) || !std::isfinite(gz)) {
        return;
    }

    g_grSiteLastWriteTime = fad.ftLastWriteTime;
    g_grSiteLastFileSize  = fad.nFileSizeLow;
    if (reqSeq == g_grSiteLastReqSeq) return;
    g_grSiteLastReqSeq = reqSeq;

    // a) Evaluate center + 4-way 450cm halo (ground-probed to catch canal drops right off banks!)
    WaterPointEval combined = EvaluateWaterAtPointNative(world, x, y, z);
    static constexpr float kHaloOffsets[4][2] = {
        {  450.0f,    0.0f },
        { -450.0f,    0.0f },
        {    0.0f,  450.0f },
        {    0.0f, -450.0f },
    };
    for (int hi = 0; hi < 4; ++hi) {
        const float hx = x + kHaloOffsets[hi][0];
        const float hy = y + kHaloOffsets[hi][1];
        float hz = z;
        TraceWorldGroundZ(world, hx, hy, z, hz);
        const WaterPointEval hw = EvaluateWaterAtPointNative(world, hx, hy, hz);
        if (hw.inWater) {
            combined.inWater = true;
            if (hw.depthCm > combined.depthCm) combined.depthCm = hw.depthCm;
            if (hw.topZ > combined.topZ)       combined.topZ    = hw.topZ;
        }
    }

    // b) Recast NavMesh connectivity check (projecting endpoints onto walkable NavMesh first)
    HLLNav::Vec3 navStart{ x, y, z };
    HLLNav::Vec3 navGoal{ gx, gy, gz };
    HLLNav::Vec3 proj{};
    if (HLLNav::ProjectToNavMesh(navStart, 1200.0f, 1600.0f, proj)) navStart = proj;
    if (HLLNav::ProjectToNavMesh(navGoal,  1200.0f, 1600.0f, proj)) navGoal  = proj;
    const bool navConnected = HLLNav::HasConnectedPath(navStart, navGoal, false);

    // c) Straight-line cross-river/canal water blocker check (15m sampling across 15%..85% of segment)
    bool straightWaterBlocked = false;
    const float segDx = gx - x;
    const float segDy = gy - y;
    const float segDist = std::hypot(segDx, segDy);
    if (segDist >= 1500.0f) {
        const float spanDist = segDist * 0.70f;
        const int steps = std::clamp(static_cast<int>(std::ceil(spanDist / 1500.0f)), 3, 48);
        int consecWater = 0;
        for (int si = 0; si <= steps; ++si) {
            const float t = 0.15f + 0.70f * (static_cast<float>(si) / static_cast<float>(steps));
            const float sx = x + segDx * t;
            const float sy = y + segDy * t;
            const float szRef = z + (gz - z) * t;
            float sgz = szRef;
            TraceWorldGroundZ(world, sx, sy, szRef, sgz);
            const WaterPointEval sw = EvaluateWaterAtPointNative(world, sx, sy, sgz);
            if (sw.inWater) {
                if (sw.depthCm > 95.0f) {
                    straightWaterBlocked = true;
                    break;
                }
                ++consecWater;
                if (consecWater >= 2) {
                    straightWaterBlocked = true;
                    break;
                }
            } else {
                consecWater = 0;
            }
        }
    }

    char outLine[160];
    const int outLen = std::snprintf(outLine, sizeof(outLine), "%lld|%d|%.1f|%.1f|%d|%d\n",
        reqSeq,
        combined.inWater ? 1 : 0,
        combined.inWater ? combined.depthCm : 0.0f,
        combined.inWater ? combined.topZ : -99999.0f,
        navConnected ? 1 : 0,
        straightWaterBlocked ? 1 : 0);
    if (outLen > 0) {
        WriteTextFileAtomic(g_grSiteResTmpPath, g_grSiteResPath, outLine, static_cast<size_t>(outLen));
    }
}

int32_t ReadCVarIntValue(const wchar_t* name, int32_t fallback = -1) {
    void* cvar = FindConsoleVar(name);
    if (!cvar) return fallback;
    auto** vt = *reinterpret_cast<void***>(cvar);
    if (!vt) return fallback;
    auto fnGet = reinterpret_cast<FnCVarGetInt>(vt[0x90 / sizeof(void*)]);
    return fnGet ? fnGet(cvar) : fallback;
}

float ReadCVarFloatValue(const wchar_t* name, float fallback = -1.0f) {
    void* cvar = FindConsoleVar(name);
    if (!cvar) return fallback;
    auto** vt = *reinterpret_cast<void***>(cvar);
    if (!vt) return fallback;
    auto fnGet = reinterpret_cast<FnCVarGetFloat>(vt[0x98 / sizeof(void*)]);
    return fnGet ? fnGet(cvar) : fallback;
}

void ApplyWorldRenderSettings(void* world, const WorldRenderSettings& cfg, bool forceLog) {
    // 0. Render Resolution Scale (r.ScreenPercentage, 50..100; 100 restores original!)
    const int clampedPct = std::clamp(cfg.screenPct, 50, 100);
    if (clampedPct >= 100) {
        ApplyCVarFloat(L"r.ScreenPercentage", 100.0f, true);
    } else {
        ApplyCVarFloat(L"r.ScreenPercentage", static_cast<float>(clampedPct), false);
    }

    // 1. Grass (0=Vanilla, 1=NoShadow, 2=HalfDist, 3=NearDist, 4=Off)
    switch (cfg.grass) {
        case 0:
            ApplyCVarInt(L"grass.Enable", 1, true);
            ApplyCVarFloat(L"grass.CullDistanceScale", 1.0f, true);
            ApplyCVarInt(L"grass.DisableDynamicShadows", 0, true);
            break;
        case 1:
            ApplyCVarInt(L"grass.Enable", 1, true);
            ApplyCVarFloat(L"grass.CullDistanceScale", 1.0f, true);
            ApplyCVarInt(L"grass.DisableDynamicShadows", 1, false);
            break;
        case 2:
            ApplyCVarInt(L"grass.Enable", 1, true);
            ApplyCVarFloat(L"grass.CullDistanceScale", 0.50f, false);
            ApplyCVarInt(L"grass.DisableDynamicShadows", 1, false);
            break;
        case 3:
            ApplyCVarInt(L"grass.Enable", 1, true);
            ApplyCVarFloat(L"grass.CullDistanceScale", 0.20f, false);
            ApplyCVarInt(L"grass.DisableDynamicShadows", 1, false);
            break;
        default: // 4: Off
            ApplyCVarInt(L"grass.Enable", 0, false);
            ApplyCVarFloat(L"grass.CullDistanceScale", 0.0f, false);
            ApplyCVarInt(L"grass.DisableDynamicShadows", 1, false);
            break;
    }

    // 2. Foliage LOD & Density CVars + Scene Foliage components (0=Vanilla, 1=LowLod+NoShadow, 2=HideNoColl, 3=HideAll)
    if (cfg.foliage == 0) {
        ApplyCVarFloat(L"foliage.LODDistanceScale", 1.0f, true);
        ApplyCVarFloat(L"foliage.MinimumScreenSize", 0.005f, true);
        ApplyCVarFloat(L"foliage.DensityScale", 1.0f, true);
    } else if (cfg.foliage == 1) {
        ApplyCVarFloat(L"foliage.LODDistanceScale", 0.50f, false);
        ApplyCVarFloat(L"foliage.MinimumScreenSize", 0.020f, false);
        ApplyCVarFloat(L"foliage.DensityScale", 0.75f, false);
    } else if (cfg.foliage == 2) {
        ApplyCVarFloat(L"foliage.LODDistanceScale", 0.30f, false);
        ApplyCVarFloat(L"foliage.MinimumScreenSize", 0.035f, false);
        ApplyCVarFloat(L"foliage.DensityScale", 0.35f, false);
    } else {
        ApplyCVarFloat(L"foliage.LODDistanceScale", 0.20f, false);
        ApplyCVarFloat(L"foliage.MinimumScreenSize", 0.050f, false);
        ApplyCVarFloat(L"foliage.DensityScale", 0.00f, false);
    }
    ApplyWorldFoliageComponents(world, cfg.foliage, forceLog);

    // 3. Global Dynamic Shadows + Light/Prepass Culling (0=Vanilla, 1=Mid, 2=Low, 3=Off)
    switch (cfg.worldShadow) {
        case 0:
            ApplyCVarInt(L"r.ShadowQuality", 3, true);
            ApplyCVarInt(L"r.Shadow.CSM.MaxCascades", 4, true);
            ApplyCVarFloat(L"r.Shadow.DistanceScale", 1.0f, true);
            ApplyCVarInt(L"r.Shadow.MaxResolution", 2048, true);
            ApplyCVarInt(L"r.Shadow.MaxCSMResolution", 2048, true);
            ApplyCVarInt(L"r.Shadow.PerObject", 1, true);
            ApplyCVarFloat(L"r.Shadow.RadiusThreshold", 0.03f, true);
            ApplyCVarInt(L"r.AllowLandscapeShadows", 1, true);
            ApplyCVarInt(L"r.ContactShadows", 1, true);
            ApplyCVarInt(L"r.CapsuleShadows", 1, true);
            ApplyCVarFloat(L"r.LightMaxDrawDistanceScale", 1.0f, true);
            ApplyCVarFloat(L"r.MinScreenRadiusForLights", 0.03f, true);
            ApplyCVarFloat(L"r.MinScreenRadiusForDepthPrepass", 0.03f, true);
            break;
        case 1:
            ApplyCVarInt(L"r.ShadowQuality", 2, false);
            ApplyCVarInt(L"r.Shadow.CSM.MaxCascades", 2, false);
            ApplyCVarFloat(L"r.Shadow.DistanceScale", 0.70f, false);
            ApplyCVarInt(L"r.Shadow.MaxResolution", 1024, false);
            ApplyCVarInt(L"r.Shadow.MaxCSMResolution", 1024, false);
            ApplyCVarInt(L"r.Shadow.PerObject", 1, true);
            ApplyCVarFloat(L"r.Shadow.RadiusThreshold", 0.045f, false);
            ApplyCVarInt(L"r.AllowLandscapeShadows", 1, true);
            ApplyCVarInt(L"r.ContactShadows", 0, false);
            ApplyCVarInt(L"r.CapsuleShadows", 0, false);
            ApplyCVarFloat(L"r.LightMaxDrawDistanceScale", 0.80f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForLights", 0.04f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForDepthPrepass", 0.035f, false);
            break;
        case 2:
            ApplyCVarInt(L"r.ShadowQuality", 1, false);
            ApplyCVarInt(L"r.Shadow.CSM.MaxCascades", 1, false);
            ApplyCVarFloat(L"r.Shadow.DistanceScale", 0.40f, false);
            ApplyCVarInt(L"r.Shadow.MaxResolution", 512, false);
            ApplyCVarInt(L"r.Shadow.MaxCSMResolution", 512, false);
            ApplyCVarInt(L"r.Shadow.PerObject", 0, false);
            ApplyCVarFloat(L"r.Shadow.RadiusThreshold", 0.06f, false);
            ApplyCVarInt(L"r.AllowLandscapeShadows", 0, false);
            ApplyCVarInt(L"r.ContactShadows", 0, false);
            ApplyCVarInt(L"r.CapsuleShadows", 0, false);
            ApplyCVarFloat(L"r.LightMaxDrawDistanceScale", 0.55f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForLights", 0.06f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForDepthPrepass", 0.045f, false);
            break;
        default: // 3: Off
            ApplyCVarInt(L"r.ShadowQuality", 0, false);
            ApplyCVarInt(L"r.Shadow.CSM.MaxCascades", 1, false);
            ApplyCVarFloat(L"r.Shadow.DistanceScale", 0.0f, false);
            ApplyCVarInt(L"r.Shadow.MaxResolution", 256, false);
            ApplyCVarInt(L"r.Shadow.MaxCSMResolution", 256, false);
            ApplyCVarInt(L"r.Shadow.PerObject", 0, false);
            ApplyCVarFloat(L"r.Shadow.RadiusThreshold", 0.10f, false);
            ApplyCVarInt(L"r.AllowLandscapeShadows", 0, false);
            ApplyCVarInt(L"r.ContactShadows", 0, false);
            ApplyCVarInt(L"r.CapsuleShadows", 0, false);
            ApplyCVarFloat(L"r.LightMaxDrawDistanceScale", 0.40f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForLights", 0.08f, false);
            ApplyCVarFloat(L"r.MinScreenRadiusForDepthPrepass", 0.06f, false);
            break;
    }

    // 4. PostFX, Volumetric Fog, Translucency & AA (0=Vanilla, 1=Trim, 2=Low, 3=Extreme/NoFog)
    switch (cfg.postFx) {
        case 0:
            ApplyCVarInt(L"r.DepthOfFieldQuality", 2, true);
            ApplyCVarInt(L"r.MotionBlurQuality", 3, true);
            ApplyCVarInt(L"r.LensFlareQuality", 2, true);
            ApplyCVarInt(L"r.SSR.Quality", 3, true);
            ApplyCVarInt(L"r.LightShaftQuality", 1, true);
            ApplyCVarInt(L"r.AmbientOcclusionLevels", 2, true);
            ApplyCVarInt(L"r.BloomQuality", 5, true);
            ApplyCVarInt(L"r.DistanceFieldAO", 1, true);
            ApplyCVarInt(L"r.DistanceFieldShadowing", 1, true);
            ApplyCVarInt(L"r.Fog", 1, true);
            ApplyCVarInt(L"r.PostProcessAAQuality", 4, true);
            ApplyCVarInt(L"r.VolumetricFog.GridPixelSize", 8, true);
            ApplyCVarInt(L"r.VolumetricFog.GridSizeZ", 128, true);
            ApplyCVarInt(L"r.VolumetricFog.TemporalReprojection", 1, true);
            ApplyCVarInt(L"r.VolumetricFog.InjectShadowedLightsSeparately", 1, true);
            ApplyCVarInt(L"r.TranslucencyLightingVolumeDim", 64, true);
            ApplyCVarInt(L"r.RefractionQuality", 2, true);
            ApplyCVarFloat(L"r.SSS.Scale", 1.0f, true);
            ApplyCVarInt(L"r.SceneColorFringeQuality", 1, true);
            ApplyCVarInt(L"r.EyeAdaptationQuality", 2, true);
            break;
        case 1:
            ApplyCVarInt(L"r.DepthOfFieldQuality", 0, false);
            ApplyCVarInt(L"r.MotionBlurQuality", 0, false);
            ApplyCVarInt(L"r.LensFlareQuality", 0, false);
            ApplyCVarInt(L"r.SSR.Quality", 0, false);
            ApplyCVarInt(L"r.LightShaftQuality", 0, false);
            ApplyCVarInt(L"r.AmbientOcclusionLevels", 2, true);
            ApplyCVarInt(L"r.BloomQuality", 5, true);
            ApplyCVarInt(L"r.DistanceFieldAO", 1, true);
            ApplyCVarInt(L"r.DistanceFieldShadowing", 1, true);
            ApplyCVarInt(L"r.Fog", 1, true);
            ApplyCVarInt(L"r.PostProcessAAQuality", 4, true);
            ApplyCVarInt(L"r.VolumetricFog.GridPixelSize", 16, false);
            ApplyCVarInt(L"r.VolumetricFog.GridSizeZ", 64, false);
            ApplyCVarInt(L"r.VolumetricFog.TemporalReprojection", 1, true);
            ApplyCVarInt(L"r.VolumetricFog.InjectShadowedLightsSeparately", 0, false);
            ApplyCVarInt(L"r.TranslucencyLightingVolumeDim", 32, false);
            ApplyCVarInt(L"r.RefractionQuality", 1, false);
            ApplyCVarFloat(L"r.SSS.Scale", 0.5f, false);
            ApplyCVarInt(L"r.SceneColorFringeQuality", 0, false);
            ApplyCVarInt(L"r.EyeAdaptationQuality", 2, true);
            break;
        case 2:
            ApplyCVarInt(L"r.DepthOfFieldQuality", 0, false);
            ApplyCVarInt(L"r.MotionBlurQuality", 0, false);
            ApplyCVarInt(L"r.LensFlareQuality", 0, false);
            ApplyCVarInt(L"r.SSR.Quality", 0, false);
            ApplyCVarInt(L"r.LightShaftQuality", 0, false);
            ApplyCVarInt(L"r.AmbientOcclusionLevels", 0, false);
            ApplyCVarInt(L"r.BloomQuality", 0, false);
            ApplyCVarInt(L"r.DistanceFieldAO", 0, false);
            ApplyCVarInt(L"r.DistanceFieldShadowing", 0, false);
            ApplyCVarInt(L"r.Fog", 1, true);
            ApplyCVarInt(L"r.PostProcessAAQuality", 2, false);
            ApplyCVarInt(L"r.VolumetricFog.GridPixelSize", 32, false);
            ApplyCVarInt(L"r.VolumetricFog.GridSizeZ", 32, false);
            ApplyCVarInt(L"r.VolumetricFog.TemporalReprojection", 0, false);
            ApplyCVarInt(L"r.VolumetricFog.InjectShadowedLightsSeparately", 0, false);
            ApplyCVarInt(L"r.TranslucencyLightingVolumeDim", 24, false);
            ApplyCVarInt(L"r.RefractionQuality", 0, false);
            ApplyCVarFloat(L"r.SSS.Scale", 0.0f, false);
            ApplyCVarInt(L"r.SceneColorFringeQuality", 0, false);
            ApplyCVarInt(L"r.EyeAdaptationQuality", 0, false);
            break;
        default: // 3: Extreme (+ No Fog)
            ApplyCVarInt(L"r.DepthOfFieldQuality", 0, false);
            ApplyCVarInt(L"r.MotionBlurQuality", 0, false);
            ApplyCVarInt(L"r.LensFlareQuality", 0, false);
            ApplyCVarInt(L"r.SSR.Quality", 0, false);
            ApplyCVarInt(L"r.LightShaftQuality", 0, false);
            ApplyCVarInt(L"r.AmbientOcclusionLevels", 0, false);
            ApplyCVarInt(L"r.BloomQuality", 0, false);
            ApplyCVarInt(L"r.DistanceFieldAO", 0, false);
            ApplyCVarInt(L"r.DistanceFieldShadowing", 0, false);
            ApplyCVarInt(L"r.Fog", 0, false);
            ApplyCVarInt(L"r.PostProcessAAQuality", 0, false);
            ApplyCVarInt(L"r.VolumetricFog.GridPixelSize", 32, false);
            ApplyCVarInt(L"r.VolumetricFog.GridSizeZ", 16, false);
            ApplyCVarInt(L"r.VolumetricFog.TemporalReprojection", 0, false);
            ApplyCVarInt(L"r.VolumetricFog.InjectShadowedLightsSeparately", 0, false);
            ApplyCVarInt(L"r.TranslucencyLightingVolumeDim", 16, false);
            ApplyCVarInt(L"r.RefractionQuality", 0, false);
            ApplyCVarFloat(L"r.SSS.Scale", 0.0f, false);
            ApplyCVarInt(L"r.SceneColorFringeQuality", 0, false);
            ApplyCVarInt(L"r.EyeAdaptationQuality", 0, false);
            break;
    }

    // 5. Scene Detail, Landscape/Skeletal LOD, Materials & Niagara Particles (0=Vanilla, 1=Trim, 2=Perf, 3=Extreme)
    switch (cfg.sceneParticles) {
        case 0:
            ApplyCVarInt(L"r.DetailMode", 2, true);
            ApplyCVarFloat(L"r.ViewDistanceScale", 1.0f, true);
            ApplyCVarFloat(L"r.StaticMeshLODDistanceScale", 1.0f, true);
            ApplyCVarFloat(L"r.EmitterSpawnRateScale", 1.0f, true);
            ApplyCVarInt(L"r.ParticleLODBias", 0, true);
            ApplyCVarInt(L"r.LandscapeLODBias", 0, true);
            ApplyCVarFloat(L"r.LandscapeLODDistributionScale", 1.0f, true);
            ApplyCVarInt(L"r.SkeletalMeshLODBias", 0, true);
            ApplyCVarInt(L"r.MaterialQualityLevel", 1, true);
            ApplyCVarInt(L"r.MaxAnisotropy", 16, true);
            ApplyCVarInt(L"fx.MaxNiagaraCPUParticlesPerEmitter", 1000000, true);
            ApplyCVarInt(L"fx.MaxNiagaraGPUParticlesSpawnPerFrame", 2000000, true);
            break;
        case 1:
            ApplyCVarInt(L"r.DetailMode", 1, false);
            ApplyCVarFloat(L"r.ViewDistanceScale", 1.0f, true);
            ApplyCVarFloat(L"r.StaticMeshLODDistanceScale", 1.0f, true);
            ApplyCVarFloat(L"r.EmitterSpawnRateScale", 0.70f, false);
            ApplyCVarInt(L"r.ParticleLODBias", 1, false);
            ApplyCVarInt(L"r.LandscapeLODBias", 0, true);
            ApplyCVarFloat(L"r.LandscapeLODDistributionScale", 0.80f, false);
            ApplyCVarInt(L"r.SkeletalMeshLODBias", 0, true);
            ApplyCVarInt(L"r.MaterialQualityLevel", 1, true);
            ApplyCVarInt(L"r.MaxAnisotropy", 8, false);
            ApplyCVarInt(L"fx.MaxNiagaraCPUParticlesPerEmitter", 2000, false);
            ApplyCVarInt(L"fx.MaxNiagaraGPUParticlesSpawnPerFrame", 50000, false);
            break;
        case 2:
            ApplyCVarInt(L"r.DetailMode", 0, false);
            ApplyCVarFloat(L"r.ViewDistanceScale", 0.70f, false);
            ApplyCVarFloat(L"r.StaticMeshLODDistanceScale", 1.40f, false);
            ApplyCVarFloat(L"r.EmitterSpawnRateScale", 0.45f, false);
            ApplyCVarInt(L"r.ParticleLODBias", 1, false);
            ApplyCVarInt(L"r.LandscapeLODBias", 1, false);
            ApplyCVarFloat(L"r.LandscapeLODDistributionScale", 0.60f, false);
            ApplyCVarInt(L"r.SkeletalMeshLODBias", 0, true); // Keep 0 across all tiers so GoreMesh/tanks never hit welded LOD2/3
            ApplyCVarInt(L"r.MaterialQualityLevel", 0, false);
            ApplyCVarInt(L"r.MaxAnisotropy", 4, false);
            ApplyCVarInt(L"fx.MaxNiagaraCPUParticlesPerEmitter", 800, false);
            ApplyCVarInt(L"fx.MaxNiagaraGPUParticlesSpawnPerFrame", 20000, false);
            break;
        default: // 3: Extreme
            ApplyCVarInt(L"r.DetailMode", 0, false);
            ApplyCVarFloat(L"r.ViewDistanceScale", 0.50f, false);
            ApplyCVarFloat(L"r.StaticMeshLODDistanceScale", 2.00f, false);
            ApplyCVarFloat(L"r.EmitterSpawnRateScale", 0.30f, false);
            ApplyCVarInt(L"r.ParticleLODBias", 2, false);
            ApplyCVarInt(L"r.LandscapeLODBias", 2, false);
            ApplyCVarFloat(L"r.LandscapeLODDistributionScale", 0.40f, false);
            ApplyCVarInt(L"r.SkeletalMeshLODBias", 0, true); // Keep 0 across all tiers so GoreMesh/tanks never hit welded LOD2/3
            ApplyCVarInt(L"r.MaterialQualityLevel", 0, false);
            ApplyCVarInt(L"r.MaxAnisotropy", 2, false);
            ApplyCVarInt(L"fx.MaxNiagaraCPUParticlesPerEmitter", 300, false);
            ApplyCVarInt(L"fx.MaxNiagaraGPUParticlesSpawnPerFrame", 8000, false);
            break;
    }

    // 6. P2: Binary-verified UE4 Multithreading CVars (enabled whenever any perf optimization is active; restored on pure Vanilla)
    const auto& botPerf = HLLAI::GetConfig().perf;
    const bool anyPerfActive = (botPerf.profile != 0) || (botPerf.animRate > 0) || (botPerf.aiThink > 0) ||
                               (botPerf.offscreenCull > 0) || (cfg.grass > 0) || (cfg.foliage > 0) ||
                               (cfg.worldShadow > 0) || (cfg.postFx > 0) || (cfg.sceneParticles > 0) ||
                               (clampedPct < 100);
    const wchar_t* kMtCvars[] = {
        L"a.ParallelAnimUpdate",
        L"a.ParallelAnimEvaluation",
        L"a.ParallelBlendPhysics",
        L"r.ParallelShadows",
        L"r.ParallelBasePass",
        L"r.ParallelTranslucency",
        L"tick.AllowAsyncComponentTicks",
    };
    int32_t mtBefore[7] = {};
    int32_t mtAfter[7]  = {};
    for (int i = 0; i < 7; ++i) {
        mtBefore[i] = ReadCVarIntValue(kMtCvars[i], -1);
        ApplyCVarInt(kMtCvars[i], 1, !anyPerfActive);
        mtAfter[i] = ReadCVarIntValue(kMtCvars[i], -1);
    }
    if (!g_mtCvarsLogged || forceLog) {
        g_mtCvarsLogged = true;
        LogMsg("WorldPerf MT CVars (active=%d): animUpd=%d->%d animEval=%d->%d blendPhys=%d->%d parSh=%d->%d parBase=%d->%d parTrans=%d->%d asyncTick=%d->%d",
               anyPerfActive ? 1 : 0,
               mtBefore[0], mtAfter[0], mtBefore[1], mtAfter[1], mtBefore[2], mtAfter[2],
               mtBefore[3], mtAfter[3], mtBefore[4], mtAfter[4], mtBefore[5], mtAfter[5],
               mtBefore[6], mtAfter[6]);
    }

    // 7. Issue #1: Binary-verified UE4 Parallel/Incremental GC CVars (reduces mid-match GC hitches; restored on Vanilla/uninstall)
    struct GcIntTarget { const wchar_t* name; int32_t val; };
    const GcIntTarget kGcIntCvars[] = {
        { L"gc.AllowParallelGC",                 1 },
        { L"gc.IncrementalBeginDestroyEnabled",  1 },
        { L"gc.MultithreadedDestructionEnabled", 1 },
        { L"gc.CreateGCClusters",                1 },
        { L"gc.FlushStreamingOnGC",              0 },
    };
    int32_t gcBefore[5] = {};
    int32_t gcAfter[5]  = {};
    for (int i = 0; i < 5; ++i) {
        gcBefore[i] = ReadCVarIntValue(kGcIntCvars[i].name, -1);
        ApplyCVarInt(kGcIntCvars[i].name, kGcIntCvars[i].val, !anyPerfActive);
        gcAfter[i] = ReadCVarIntValue(kGcIntCvars[i].name, -1);
    }
    const float gcPurgeBefore = ReadCVarFloatValue(L"gc.TimeBetweenPurgingPendingKillObjects", -1.0f);
    ApplyCVarFloat(L"gc.TimeBetweenPurgingPendingKillObjects", 90.0f, !anyPerfActive);
    const float gcPurgeAfter = ReadCVarFloatValue(L"gc.TimeBetweenPurgingPendingKillObjects", -1.0f);
    if (!g_gcCvarsLogged || forceLog) {
        g_gcCvarsLogged = true;
        LogMsg("WorldPerf GC CVars (active=%d): parGC=%d->%d incDestr=%d->%d mtDestr=%d->%d clusters=%d->%d flushStream=%d->%d purgeSec=%.1f->%.1f",
               anyPerfActive ? 1 : 0,
               gcBefore[0], gcAfter[0], gcBefore[1], gcAfter[1], gcBefore[2], gcAfter[2],
               gcBefore[3], gcAfter[3], gcBefore[4], gcAfter[4], gcPurgeBefore, gcPurgeAfter);
    }

    // R20 Issue #1: While local human occupies a tank seat, preserve optic-safe CVar floors
    // (never let aggressive PerfPostFx>=2 or PerfSceneParticles>=2 crush auto-exposure/refraction/detail).
    if (g_tankOpticCvarBoostActive) {
        if (ReadCVarIntValue(L"r.EyeAdaptationQuality", 2) < 2) ApplyCVarInt(L"r.EyeAdaptationQuality", 2, false);
        if (ReadCVarIntValue(L"r.RefractionQuality", 1) < 1)    ApplyCVarInt(L"r.RefractionQuality", 1, false);
        if (ReadCVarIntValue(L"r.DetailMode", 1) < 1)           ApplyCVarInt(L"r.DetailMode", 1, false);
    }

    if (forceLog) {
        LogMsg("WorldPerf CVars applied: grass=%d foliage=%d shadow=%d postFx=%d sceneParticles=%d screenPct=%d (savedInt=%zu savedFloat=%zu)",
               cfg.grass, cfg.foliage, cfg.worldShadow, cfg.postFx, cfg.sceneParticles, clampedPct,
               g_cvarOrigInt.size(), g_cvarOrigFloat.size());
    }
}

bool StrContainsCI_Local(const char* hay, const char* needle) {
    if (!hay || !needle || !needle[0]) return false;
    const size_t nlen = std::strlen(needle);
    for (const char* p = hay; *p; ++p) {
        size_t i = 0;
        for (; i < nlen && p[i]; ++i) {
            unsigned char a = static_cast<unsigned char>(p[i]);
            unsigned char b = static_cast<unsigned char>(needle[i]);
            if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a + 32);
            if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b + 32);
            if (a != b) break;
        }
        if (i == nlen) return true;
    }
    return false;
}

bool StrEqualsCI_Local(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        unsigned char ca = static_cast<unsigned char>(*a++);
        unsigned char cb = static_cast<unsigned char>(*b++);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb + 32);
        if (ca != cb) return false;
    }
    return *a == '\0' && *b == '\0';
}

// ---------------------------------------------------------------------------
// Item 7: Leave-Game / World-Teardown Freeze Safety Guard
//   Polls leaving_match.flag at most every ~100ms via GetTickCount64() and checks
//   MatchState (LeavingMap / Aborted) + UWorld/GameState pointer liveness.
//   Immediately halts all C++ ticks and wipes all cached raw UObject pointers so
//   MainMenu teardown NEVER dereferences stale pawns/abilities/GameStates.
// ---------------------------------------------------------------------------
bool PollLeavingMatchFlag(bool forceCheck = false) {
    if (g_leavingFlagPath[0] == L'\0') return false;
    const ULONGLONG now64 = GetTickCount64();
    if (!forceCheck && g_lastLeaveFlagPollMs64 != 0 && (now64 - g_lastLeaveFlagPollMs64) < 100ULL) {
        return g_cachedLeaveFlagExists;
    }
    g_lastLeaveFlagPollMs64 = now64;
    const DWORD attrs = GetFileAttributesW(g_leavingFlagPath);
    g_cachedLeaveFlagExists = (attrs != INVALID_FILE_ATTRIBUTES);
    return g_cachedLeaveFlagExists;
}

bool IsMainMenuOrTransitionWorld(void* world) {
    if (!IsSafeUObjectLive(world)) return true;
    char mapName[128] = {};
    if (!DetectWorldMapName(world, mapName, sizeof(mapName))) return true;
    return StrContainsCI_Local(mapName, "MainMenu") ||
           StrContainsCI_Local(mapName, "FrontEnd") ||
           StrContainsCI_Local(mapName, "Transition") ||
           StrContainsCI_Local(mapName, "Entry") ||
           StrContainsCI_Local(mapName, "Empty");
}

void ClearAllCachedRawPointersForLeave(bool resetSubEngines) {
    UnpinAllMatchAssets("LeaveMatchFreeze");
    g_soloSingleHumanActive     = false;
    g_timerInitialApplied       = false;
    g_lastAppliedTimerMin       = -1;
    g_lastOffAtkOwnedSectors    = -1;
    g_timerOffAtkTeam           = 0;
    g_timerPhaseStartWorldTime  = 0.0f;
    g_timerVanillaDefaultSec    = 0;
    g_timerVanillaRoundTime     = 0;
    g_activeMapGS               = nullptr;
    g_activeMapWorld            = nullptr;
    g_activeMapLastWorldTime    = -1.0f;
    g_perfLastWorldTime         = -1.0f;
    g_autotestTimeDilationWorld = nullptr;
    g_autotestLowResWorld       = nullptr;
    g_autotestLayoutGS          = nullptr;
    g_lastInitGS                = nullptr;
    g_lastWarnNoClassGS         = nullptr;
    g_lastSandboxGS             = nullptr;
    g_lastSandboxFullGS         = nullptr;
    g_lastHumanHitPawn          = nullptr;
    g_lastHumanHitCounter       = 0;
    g_lastHumanHitHP            = 100.0f;
    g_deployWatchdogs.clear();
    g_clientBotSyncWorld        = nullptr;
    g_clientPlayerIndCls        = nullptr;
    g_clientMedicIndCls         = nullptr;
    g_clientCritIndCls          = nullptr;
    g_obsF7PrevDown             = false;
    g_obsHidDeployScreen        = false;
    g_obsPatchedActive          = false;
    g_foliageOrig.clear();
    g_lastFoliageWorld          = nullptr;
    g_lastFoliageMode           = -1;
    g_lastFoliageLevelCount     = -1;
    g_lastFoliageLevelHash      = 0;
    g_mountClassCache.clear();
    g_lastNonMgSuppressedWeap   = nullptr;
    g_lastInventoryClearedPawn  = nullptr;
    g_lastInventoryClearedNum   = -1;
    g_lastInventoryClearedHash  = 0;
    g_binoUseCtxDiagMask        = 0;
    g_lastMountUiBlockLogMs     = 0;
    g_mountWidgetOrigVis        = 0xFFu;
    g_lastLoadoutUnlockWorld    = nullptr;
    g_lastLoadoutUnlockObjCount = 0;
    g_lastLoadoutAssetsSeen     = 0;
    g_lastLoadoutScanMs         = 0;
    g_humanTankSeat             = nullptr;
    g_humanTankSeatEnterTime    = -1.0f;
    g_humanTankBlackoutStartTime = -1.0f;
    g_tankOpticCvarBoostActive  = false;
    g_lastTankOpticClearLogMs   = 0;
    g_bombRunTemplateCache.clear();
    ResetWaterAndGrSiteState(true);
    ResetAiCommanderState(true);
    if (resetSubEngines) {
        HLLNav::FlushDiskCache(true);
        HLLTank::Reset();
        HLLAI::Reset();
    }
}

// P0-1: Synchronously destroy any remaining AShooterAIController instances on match exit / map unload
// using verified AActor::Destroy (0x022F1F70), which invokes UWorld::RemoveController (0x029AAD80).
// Strictly excludes human PlayerControllers (AShooterPlayerController).
int DestroyRemainingAiControllers(void* world, const char* context) {
    if (!IsSafeUObjectLive(world) || !g_fnWeakPtrGet || !g_fnActorDestroy) return 0;
    if (g_destroyedAiWorld == world) return 0;
    g_destroyedAiWorld = world;

    struct RawWeakPtrArray {
        uint64_t* Data;
        int32_t   Num;
        int32_t   Max;
    };
    auto* ctrlArr = reinterpret_cast<RawWeakPtrArray*>(reinterpret_cast<uint8_t*>(world) + 0x1B8);
    if (!ctrlArr->Data || ctrlArr->Num <= 0 || ctrlArr->Num > 2048 || ctrlArr->Num > ctrlArr->Max) {
        return 0;
    }

    void* spcCls = g_fnSPCStaticClass ? g_fnSPCStaticClass() : nullptr;
    std::vector<void*> toDestroy;
    toDestroy.reserve(static_cast<size_t>(ctrlArr->Num));
    for (int32_t i = 0; i < ctrlArr->Num; ++i) {
        uint64_t w = ctrlArr->Data[i];
        void* ctrl = g_fnWeakPtrGet(&w);
        if (!ctrl || !IsSafeUObjectLive(ctrl)) continue;
        if (spcCls && IsA_Fast(ctrl, spcCls)) continue;
        void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ctrl) + 0x10);
        char clsName[96] = {};
        if (!ReadUObjectNameSafe(cls, clsName, sizeof(clsName))) continue;
        if (!StrContainsCI_Local(clsName, "AIController")) continue;
        toDestroy.push_back(ctrl);
    }

    int destroyed = 0;
    for (void* ctrl : toDestroy) {
        if (!IsSafeUObjectLive(ctrl)) continue;
        void* pawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ctrl) + 0x250);
        if (IsSafeUObjectLive(pawn) && g_fnControllerUnPossess) {
            g_fnControllerUnPossess(ctrl);
        }
        if (g_fnActorDestroy(ctrl, 0, 1)) {
            ++destroyed;
        }
    }

    LogMsg("[TEARDOWN] DestroyRemainingAiControllers(%s): destroyed=%d/%d remainingControllers=%d",
           context ? context : "?", destroyed, static_cast<int>(toDestroy.size()), ctrlArr->Num);
    return destroyed;
}

void EnterLeaveMatchFreeze(void* gs, void* world, const char* reason) {
    if (g_matchLeavingFreeze) {
        if (gs && !g_frozenLeaveGS) g_frozenLeaveGS = gs;
        if (world && !g_frozenLeaveWorld) g_frozenLeaveWorld = world;
        return;
    }
    g_matchLeavingFreeze = true;
    g_frozenLeaveGS      = gs;
    g_frozenLeaveWorld   = world;
    ClearAllCachedRawPointersForLeave(true);
    LogMsg("[LEAVE] C++ ticks frozen & caches cleared (reason=%s, gs=0x%p, world=0x%p)",
        reason ? reason : "unknown", gs, world);
}

// Returns true if C++ ticks MUST remain frozen (leaving/teardown/MainMenu); false when safe to run.
bool CheckOrUpdateLeaveFreeze(void* thisGS, void* world) {
    const bool flagExists = PollLeavingMatchFlag();
    const bool gsLive     = IsSafeUObjectLive(thisGS);
    const bool worldLive  = IsSafeUObjectLive(world);

    bool isLeavingState = false;
    char msName[64] = {};
    if (gsLive && g_fnGSStaticClass && IsA_Fast(thisGS, g_fnGSStaticClass())) {
        const uint32_t msIdx = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(thisGS) + 0x270);
        if (ReadFNameIndexSafe(msIdx, msName, sizeof(msName))) {
            if (std::strcmp(msName, "LeavingMap") == 0 || std::strcmp(msName, "Aborted") == 0) {
                isLeavingState = true;
            }
        }
    }

    const bool worldGsMismatch = (worldLive && gsLive &&
        *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x130) != thisGS);

    if (flagExists || isLeavingState || !gsLive || !worldLive || worldGsMismatch) {
        const char* reason = flagExists ? "leaving_match.flag"
                           : isLeavingState ? msName
                           : !gsLive ? "invalid_gs"
                           : !worldLive ? "invalid_world"
                           : "world_gs_mismatch";
        EnterLeaveMatchFreeze(thisGS, world, reason);
        if (isLeavingState && worldLive) {
            DestroyRemainingAiControllers(world, msName[0] ? msName : "LeavingMap");
        }
        return true;
    }

    if (g_matchLeavingFreeze) {
        if (IsMainMenuOrTransitionWorld(world)) {
            return true;
        }
        const bool isNewGS = (thisGS != g_frozenLeaveGS) ||
                             (g_frozenLeaveWorld != nullptr && world != g_frozenLeaveWorld);
        if (!isNewGS) {
            return true;
        }
        char mapName[128] = {};
        DetectWorldMapName(world, mapName, sizeof(mapName));
        g_matchLeavingFreeze = false;
        g_frozenLeaveGS      = nullptr;
        g_frozenLeaveWorld   = nullptr;
        g_destroyedAiWorld   = nullptr;
        LogMsg("[LEAVE] C++ ticks resumed for fresh match (gs=0x%p, world=0x%p, map=%s)",
            thisGS, world, mapName[0] ? mapName : "?");
    }
    return false;
}

// ---------------------------------------------------------------------------
// Item 1: Non-MG Weapon Mount/Bipod Detection Suppression (UE 4.25 Reflection)
//   Walks UStruct::PropertyLink (+0x70 -> +0x58) and ChildProperties (+0x50 -> +0x20)
//   using verified UE 4.25 Shipping FField/FProperty/FBoolProperty offsets (cached per UClass)
//   to locate bCanDeployMountable & mountable-surface check flags on AShooterWeapon and
//   AShooterCharacter. Forces them false ONLY when the human holds a non-MG weapon.
// ---------------------------------------------------------------------------
bool IsTargetMountableBoolProp(const char* propName, bool& outIsPrimary) {
    outIsPrimary = false;
    if (!propName || !propName[0]) return false;
    if (StrEqualsCI_Local(propName, "bCanDeployMountable")) {
        outIsPrimary = true;
        return true;
    }
    static constexpr const char* kSecondaryMountBools[] = {
        "bCanMountWeapon",
        "bCanDeployBipod",
        "bCanMount",
        "bIsMountable",
        "bMountable",
        "bCanUseMountable",
        "bAllowMountable",
        "bHasMountableSurface",
        "bCanMountOnSurface",
        "bValidMountSurface",
        "bCheckMountableSurface",
        "bShouldCheckMountableSurface",
        "bEnableMountable",
        "bMountableSurfaceFound",
        "bHasValidMountLocation",
        "bCanBeMounted",
        "bSupportMounting",
        "bSupportsMounting",
    };
    for (const char* cand : kSecondaryMountBools) {
        if (StrEqualsCI_Local(propName, cand)) return true;
    }
    return false;
}

void AppendDiagToken(char* dst, size_t dstSz, const char* token) {
    if (!dst || dstSz < 4 || !token || !token[0]) return;
    if (StrContainsCI_Local(dst, token)) return;
    const size_t cur = std::strlen(dst);
    if (cur + 2 >= dstSz) return;
    std::snprintf(dst + cur, dstSz - cur, "%s%s", cur > 0 ? "," : "", token);
}

void ScanStructForMountableBools(void* structObj, int32_t baseOffset, int32_t maxObjSize,
                                 int depth, const char* prefix, MountClassCache& out) {
    if (!IsSafeUObjectLive(structObj) || depth > 1) return;

    auto processField = [&](const uint8_t* field) {
        if (!IsValidAlignedPtr(field)) return;
        const uint8_t* fcls = *reinterpret_cast<const uint8_t* const*>(field + 0x08); // FField::ClassPrivate
        if (!IsValidAlignedPtr(fcls)) return;

        char fclsName[64] = {};
        const uint32_t fclsNameIdx = *reinterpret_cast<const uint32_t*>(fcls + 0x00); // FFieldClass::Name
        if (!ReadFNameIndexSafe(fclsNameIdx, fclsName, sizeof(fclsName))) return;

        char propName[96] = {};
        const uint32_t propNameIdx = *reinterpret_cast<const uint32_t*>(field + 0x28); // FField::NamePrivate
        if (!ReadFNameIndexSafe(propNameIdx, propName, sizeof(propName)) || !propName[0]) return;

        const int32_t rawOff = *reinterpret_cast<const int32_t*>(field + 0x4C); // FProperty::Offset_Internal
        if (StrContainsCI_Local(propName, "mount") || StrContainsCI_Local(propName, "bipod")) {
            char tok[128] = {};
            if (prefix && prefix[0]) {
                std::snprintf(tok, sizeof(tok), "%s.%s(%s@0x%X)", prefix, propName, fclsName, baseOffset + rawOff);
            } else {
                std::snprintf(tok, sizeof(tok), "%s(%s@0x%X)", propName, fclsName, baseOffset + rawOff);
            }
            AppendDiagToken(out.diagNames, sizeof(out.diagNames), tok);
        }

        if (std::strcmp(fclsName, "BoolProperty") == 0) {
            bool isPrimary = false;
            if (!IsTargetMountableBoolProp(propName, isPrimary)) return;

            const uint8_t fSize = *(field + 0x78); // FBoolProperty::FieldSize
            const uint8_t bOff  = *(field + 0x79); // FBoolProperty::ByteOffset
            const uint8_t bMask = *(field + 0x7A); // FBoolProperty::ByteMask
            const uint8_t fMask = *(field + 0x7B); // FBoolProperty::FieldMask
            const int32_t totalPropOff = baseOffset + rawOff;
            const int32_t totalByteOff = totalPropOff + static_cast<int32_t>(bOff);
            if (fSize < 1 || fSize > 8 || bOff >= fSize || bMask == 0 || fMask == 0) return;
            if (rawOff < 0 || totalByteOff < 0x28 || totalByteOff >= maxObjSize) return;

            for (const auto& existing : out.props) {
                if (existing.offset == totalByteOff && existing.fieldMask == fMask) return;
            }
            MountBoolProp desc{};
            desc.offset     = totalByteOff;
            desc.propOffset = totalPropOff;
            desc.byteOffset = bOff;
            desc.byteMask   = bMask;
            desc.fieldMask  = fMask;
            desc.fieldSize  = fSize;
            desc.isPrimary  = isPrimary;
            if (prefix && prefix[0]) {
                std::snprintf(desc.name, sizeof(desc.name), "%s.%s", prefix, propName);
            } else {
                std::snprintf(desc.name, sizeof(desc.name), "%s", propName);
            }
            out.props.push_back(desc);
        } else if (depth == 0 && std::strcmp(fclsName, "StructProperty") == 0) {
            if (StrContainsCI_Local(propName, "mount") || StrContainsCI_Local(propName, "bipod") ||
                StrContainsCI_Local(propName, "weaponconfig") || StrContainsCI_Local(propName, "weapondata")) {
                void* innerStruct = *reinterpret_cast<void* const*>(field + 0x78); // FStructProperty::Struct
                if (rawOff >= 0x28 && rawOff < maxObjSize && IsSafeUObjectLive(innerStruct)) {
                    ScanStructForMountableBools(innerStruct, baseOffset + rawOff, maxObjSize, depth + 1, propName, out);
                }
            }
        }
    };

    // 1. Walk UStruct::PropertyLink (+0x70) -> FProperty::PropertyLinkNext (+0x58)
    const uint8_t* prop = *reinterpret_cast<const uint8_t* const*>(reinterpret_cast<const uint8_t*>(structObj) + 0x70);
    for (int guard = 0; IsValidAlignedPtr(prop) && guard < 4096; ++guard) {
        processField(prop);
        prop = *reinterpret_cast<const uint8_t* const*>(prop + 0x58);
    }

    // 2. Also walk SuperStruct (+0x40) -> ChildProperties (+0x50) -> FField::Next (+0x20)
    void* curStruct = structObj;
    for (int sDepth = 0; IsSafeUObjectLive(curStruct) && sDepth < 32; ++sDepth) {
        const uint8_t* child = *reinterpret_cast<const uint8_t* const*>(reinterpret_cast<const uint8_t*>(curStruct) + 0x50);
        for (int guard = 0; IsValidAlignedPtr(child) && guard < 1024; ++guard) {
            processField(child);
            child = *reinterpret_cast<const uint8_t* const*>(child + 0x20);
        }
        curStruct = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(curStruct) + 0x40);
    }
}

MountClassCache& GetOrScanMountClass(void* cls) {
    auto it = g_mountClassCache.find(cls);
    if (it != g_mountClassCache.end()) return it->second;

    MountClassCache cache{};
    cache.scanned = true;
    if (IsSafeUObjectLive(cls)) {
        ReadUObjectNameSafe(cls, cache.className, sizeof(cache.className));
        cache.propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
        if (cache.propSize >= 0x28 && cache.propSize <= 0x20000) {
            ScanStructForMountableBools(cls, 0, cache.propSize, 0, "", cache);
        }
    }
    auto res = g_mountClassCache.emplace(cls, std::move(cache));
    return res.first->second;
}

// True bipod-mountable MGs + AT rifles (Weap_BoysATRifle, Weap_PTRS41_V2 allowed per user decision)
bool IsTrueMachineGunWeapon(void* weapon) {
    if (!weapon || !IsSafeUObjectLive(weapon)) return false;

    auto isDeniedUtility = [](const char* s) -> bool {
        if (!s || !s[0]) return false;
        return StrContainsCI_Local(s, "binocular")       ||
               StrContainsCI_Local(s, "watch")           ||
               StrContainsCI_Local(s, "bandage")         ||
               StrContainsCI_Local(s, "morphine")        ||
               StrContainsCI_Local(s, "syringe")         ||
               StrContainsCI_Local(s, "wrench")          ||
               StrContainsCI_Local(s, "hammer")          ||
               StrContainsCI_Local(s, "torch")           ||
               StrContainsCI_Local(s, "supply")          ||
               StrContainsCI_Local(s, "ammo")            ||
               StrContainsCI_Local(s, "shovel")          ||
               StrContainsCI_Local(s, "spade")           ||
               StrContainsCI_Local(s, "feldspaten")      ||
               StrContainsCI_Local(s, "knife")           ||
               StrContainsCI_Local(s, "melee")           ||
               StrContainsCI_Local(s, "grenade")         ||
               StrContainsCI_Local(s, "smoke")           ||
               StrContainsCI_Local(s, "satchel")         ||
               StrContainsCI_Local(s, "mine")            ||
               StrContainsCI_Local(s, "pistol")          ||
               StrContainsCI_Local(s, "luger")           ||
               StrContainsCI_Local(s, "walther")         ||
               StrContainsCI_Local(s, "p38")             ||
               StrContainsCI_Local(s, "colt")            ||
               StrContainsCI_Local(s, "1911")            ||
               StrContainsCI_Local(s, "tt33")            ||
               StrContainsCI_Local(s, "nagant_revolver") ||
               StrContainsCI_Local(s, "webley")          ||
               StrContainsCI_Local(s, "flare")           ||
               StrContainsCI_Local(s, "flamethrower")    ||
               StrContainsCI_Local(s, "bazooka")         ||
               StrContainsCI_Local(s, "schreck")         ||
               StrContainsCI_Local(s, "piat")            ||
               StrContainsCI_Local(s, "panzerfaust")     ||
               StrContainsCI_Local(s, "crate")           ||
               StrContainsCI_Local(s, "box");
    };
    auto matchesAllowedMountableName = [](const char* s) -> bool {
        if (!s || !s[0]) return false;
        return StrContainsCI_Local(s, "mg42")         ||
               StrContainsCI_Local(s, "mg34")         ||
               StrContainsCI_Local(s, "m1919")        ||
               StrContainsCI_Local(s, "browning")     ||
               StrContainsCI_Local(s, "bren")         ||
               StrContainsCI_Local(s, "dp27")         ||
               StrContainsCI_Local(s, "dp-27")        ||
               StrContainsCI_Local(s, "lewis")        ||
               StrContainsCI_Local(s, "vickers")      ||
               StrContainsCI_Local(s, "bar_v2_bipod") ||
               StrContainsCI_Local(s, "boys")         ||
               StrContainsCI_Local(s, "ptrs");
    };

    char objName[128] = {};
    char clsName[128] = {};
    ReadUObjectNameSafe(weapon, objName, sizeof(objName));
    void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weapon) + 0x10);
    if (cls && IsSafeUObjectLive(cls)) {
        ReadUObjectNameSafe(cls, clsName, sizeof(clsName));
    }

    // Hard deny-list first: non-MG tools/items can NEVER mount regardless of soldier role
    if (isDeniedUtility(objName) || isDeniedUtility(clsName)) return false;

    // Strict allow-list: genuine bipod-mountable MGs + AT rifles (Boys, PTRS-41)
    return matchesAllowedMountableName(objName) || matchesAllowedMountableName(clsName);
}

int ClearMountableBoolsOnObject(void* obj, const char* roleTag) {
    if (!IsSafeUObjectLive(obj)) return 0;
    void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
    if (!IsSafeUObjectLive(cls)) return 0;

    MountClassCache& cache = GetOrScanMountClass(cls);
    if (!cache.logged) {
        cache.logged = true;
        if (!cache.props.empty()) {
            for (const auto& p : cache.props) {
                LogMsg("[MOUNT] Reflection resolved (%s) %s::%s off=0x%X (prop=0x%X+byte=%u bmask=0x%02X fmask=0x%02X fsize=%u)",
                    roleTag, cache.className[0] ? cache.className : "?", p.name,
                    p.offset, p.propOffset, static_cast<unsigned>(p.byteOffset),
                    static_cast<unsigned>(p.byteMask), static_cast<unsigned>(p.fieldMask),
                    static_cast<unsigned>(p.fieldSize));
            }
        } else {
            LogMsg("[MOUNT] Reflection scan (%s) %s: 0 target bools (mount/bipod fields: %s)",
                roleTag, cache.className[0] ? cache.className : "?",
                cache.diagNames[0] ? cache.diagNames : "none");
        }
    }

    int cleared = 0;
    auto* objBytes = reinterpret_cast<uint8_t*>(obj);
    for (const auto& p : cache.props) {
        if (p.offset < 0x28 || p.offset >= cache.propSize) continue;
        uint8_t& b = objBytes[p.offset];
        const uint8_t next = static_cast<uint8_t>(b & static_cast<uint8_t>(~p.fieldMask));
        if (next != b) {
            b = next;
            ++cleared;
        }
    }
    return cleared;
}

int ClearNonMgWeaponInstanceAndCdo(void* weapon, int& outClearedCdo) {
    outClearedCdo = 0;
    if (!IsSafeUObjectLive(weapon)) return 0;
    if (IsTrueMachineGunWeapon(weapon)) return 0;

    int clearedWeap = ClearMountableBoolsOnObject(weapon, "Weapon");
    void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weapon) + 0x10);
    if (IsSafeUObjectLive(cls)) {
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
        if (propSize > 0x828) {
            uint8_t& b = *(reinterpret_cast<uint8_t*>(weapon) + 0x828);
            if ((b & 0x01u) != 0) {
                b &= static_cast<uint8_t>(~0x01u);
                ++clearedWeap;
            }
        }
        // Clear MountableConfig.bSupportMounting (+0x828 bit 0) on UClass::ClassDefaultObject (+0x118)
        void* cdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(cls) + 0x118);
        if (cdo && cdo != weapon && IsSafeUObjectLive(cdo) && IsA_Fast(cdo, cls)) {
            outClearedCdo = ClearMountableBoolsOnObject(cdo, "WeaponCDO");
            if (propSize > 0x828) {
                uint8_t& cb = *(reinterpret_cast<uint8_t*>(cdo) + 0x828);
                if ((cb & 0x01u) != 0) {
                    cb &= static_cast<uint8_t>(~0x01u);
                    ++outClearedCdo;
                }
            }
        }
    }
    return clearedWeap;
}

// Scrub mountable state on a human AShooterCharacter when holding a non-MG/non-AT-rifle weapon.
// Also unlocks bUseContextLocked (+0x988 bit 0) whenever scrubbing a frozen UC_MountMG (Type==3) context.
int ScrubPawnMountState(void* pawn, bool clearReflectionBools) {
    if (!IsSafeUObjectLive(pawn)) return 0;
    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;

    int cleared = clearReflectionBools ? ClearMountableBoolsOnObject(pawn, "Character") : 0;
    if (pawnPropSize > 0x9A0) {
        // Clear bCanDeployMountable (+0x989)
        if (*(pb + 0x989) != 0u) {
            *(pb + 0x989) = 0u;
            ++cleared;
        }
        // Clear MountableDeploySurface.bValid (+0x998 bit 0)
        if ((*(pb + 0x998) & 0x01u) != 0u) {
            *(pb + 0x998) &= static_cast<uint8_t>(~0x01u);
            ++cleared;
        }
        // Clear MountableDeployContext (+0x98C) if UC_MountMG (3)
        if (*(pb + 0x98C) == 3u) {
            *reinterpret_cast<uint32_t*>(pb + 0x98C) = 0u;
            *reinterpret_cast<int32_t*>(pb + 0x990)  = -1;
            *reinterpret_cast<int32_t*>(pb + 0x994)  = 0;
            ++cleared;
        }
        // Clear Character::UseContext (+0x97C) if UC_MountMG (3) AND unlock bUseContextLocked (+0x988 bit 0)
        if (*(pb + 0x97C) == 3u) {
            *reinterpret_cast<uint32_t*>(pb + 0x97C) = 0u;
            *reinterpret_cast<int32_t*>(pb + 0x980)  = -1;
            *reinterpret_cast<int32_t*>(pb + 0x984)  = 0;
            if ((*(pb + 0x988) & 0x01u) != 0u) {
                *(pb + 0x988) &= static_cast<uint8_t>(~0x01u);
                ++cleared;
            }
            ++cleared;
        }
    }
    return cleared;
}

// Close stale Watch/Dispenser -> Binoculars/Rifle UC_UseDispenserWeapon (Type == 9) UseContext leak
// when the currently held weapon is NOT an AShooterWeapon_Dispenser.
bool ScrubStaleDispenserUseContext(void* pawn, void* curWeap) {
    if (!IsSafeUObjectLive(pawn)) return false;
    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;
    if (pawnPropSize <= 0x9A0) return false;
    if (*(pb + 0x97C) != 9u) return false;

    void* dispCls = g_fnDispenserWeaponStaticClass ? g_fnDispenserWeaponStaticClass() : nullptr;
    if (!dispCls) return false;
    const bool curIsDispenser = (curWeap != nullptr && IsSafeUObjectLive(curWeap) && IsA_Fast(curWeap, dispCls));
    if (curIsDispenser) return false;

    *reinterpret_cast<uint32_t*>(pb + 0x97C) = 0u;
    *reinterpret_cast<int32_t*>(pb + 0x980)  = -1;
    *reinterpret_cast<int32_t*>(pb + 0x984)  = 0;
    if ((*(pb + 0x988) & 0x01u) != 0u) {
        *(pb + 0x988) &= static_cast<uint8_t>(~0x01u);
    }
    return true;
}

void PreScrubHumanInventoryNonMgMountable(void* pawn) {
    if (!IsSafeUObjectLive(pawn)) return;
    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;
    if (pawnPropSize <= 0x8D0) return;

    void* const* invData = *reinterpret_cast<void* const* const*>(pb + 0x8C0);
    const int32_t invNum = *reinterpret_cast<const int32_t*>(pb + 0x8C8);
    uint64_t invHash = static_cast<uint64_t>(static_cast<uint32_t>(invNum)) * 0x9E3779B97F4A7C15ULL;
    if (IsValidAlignedPtr(invData) && invNum > 0 && invNum <= 32) {
        for (int32_t i = 0; i < invNum; ++i) {
            invHash ^= reinterpret_cast<uintptr_t>(invData[i]) + 0x9E3779B97F4A7C15ULL + (invHash << 6) + (invHash >> 2);
        }
    }
    if (pawn == g_lastInventoryClearedPawn && invNum == g_lastInventoryClearedNum && invHash == g_lastInventoryClearedHash) {
        return;
    }

    g_lastInventoryClearedPawn = pawn;
    g_lastInventoryClearedNum  = invNum;
    g_lastInventoryClearedHash = invHash;
    void* wpnCls = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
    if (!IsValidAlignedPtr(invData) || invNum <= 0 || invNum > 32 || !wpnCls) return;

    for (int32_t i = 0; i < invNum; ++i) {
        void* item = invData[i];
        if (item && IsSafeUObjectLive(item) && IsA_Fast(item, wpnCls)) {
            int cdoClr = 0;
            const int weapClr = ClearNonMgWeaponInstanceAndCdo(item, cdoClr);
            if (weapClr > 0 || cdoClr > 0) {
                char iName[128] = {};
                char iClsName[128] = {};
                ReadUObjectNameSafe(item, iName, sizeof(iName));
                void* iCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(item) + 0x10);
                if (IsSafeUObjectLive(iCls)) ReadUObjectNameSafe(iCls, iClsName, sizeof(iClsName));
                LogMsg("[MOUNT] Inventory pre-scrub cleared non-MG mountable: weap=%s cls=%s (weap=%d cdo=%d)",
                    iName[0] ? iName : "?", iClsName[0] ? iClsName : "?", weapClr, cdoClr);
            }
        }
    }
}

void SuppressHumanNonMgMountable(void* pc, void* pawn, void* weapon, void* /*psClass*/) {
    if (g_matchLeavingFreeze || !pc || !pawn) return;
    if (!IsSafeUObjectLive(pawn)) return;

    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;

    // Pre-scrub all non-MG weapons in AShooterCharacter::Inventory (+0x8C0 / +0x8C8) once per pawn/inventory change
    // so switching to Binoculars/Watch/Pistol/Shovel already has bSupportMounting==0 on frame 0 before Character::Tick!
    PreScrubHumanInventoryNonMgMountable(pawn);

    const bool hasWeap = (weapon != nullptr && IsSafeUObjectLive(weapon));
    ScrubStaleDispenserUseContext(pawn, hasWeap ? weapon : nullptr);
    if (hasWeap && IsTrueMachineGunWeapon(weapon)) return;

    int clearedCdo = 0;
    const int clearedWeap = hasWeap ? ClearNonMgWeaponInstanceAndCdo(weapon, clearedCdo) : 0;

    // One-shot diagnostic probe when holding Binoculars and Character::UseContext (+0x97C) != 0
    if (hasWeap && pawnPropSize > 0x9A0) {
        char wName[128] = {};
        char wClsName[128] = {};
        ReadUObjectNameSafe(weapon, wName, sizeof(wName));
        void* wCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weapon) + 0x10);
        if (IsSafeUObjectLive(wCls)) ReadUObjectNameSafe(wCls, wClsName, sizeof(wClsName));
        if (StrContainsCI_Local(wName, "binocular") || StrContainsCI_Local(wClsName, "binocular")) {
            const uint8_t rawUseType = *(pb + 0x97C);
            if (rawUseType != 0u) {
                const uint32_t bit = (rawUseType < 32u) ? (1u << rawUseType) : (1u << 31);
                if ((g_binoUseCtxDiagMask & bit) == 0u) {
                    g_binoUseCtxDiagMask |= bit;
                    LogMsg("[MOUNT] Binocular UseContext diag: weap=%s cls=%s UseContext.Type=%u DeployCtx.Type=%u bCanDeploy=%u bLocked=%u SurfValid=%u",
                        wName[0] ? wName : "?", wClsName[0] ? wClsName : "?",
                        static_cast<unsigned>(rawUseType),
                        static_cast<unsigned>(*(pb + 0x98C)),
                        static_cast<unsigned>(*(pb + 0x989)),
                        static_cast<unsigned>(*(pb + 0x988) & 1u),
                        static_cast<unsigned>(*(pb + 0x998) & 1u));
                }
            }
        }
    }

    const int clearedChar = ScrubPawnMountState(pawn, true);

    if (hasWeap && weapon != g_lastNonMgSuppressedWeap && (clearedWeap > 0 || clearedCdo > 0 || clearedChar > 0)) {
        g_lastNonMgSuppressedWeap = weapon;
        char wName[128] = {};
        ReadUObjectNameSafe(weapon, wName, sizeof(wName));
        LogMsg("[MOUNT] Suppressed non-MG mountable on weap=%s (cleared weap=%d cdo=%d char=%d)",
            wName[0] ? wName : "?", clearedWeap, clearedCdo, clearedChar);
    }
}

void SuppressLocalHumanNonMgMount(void* thisGS, void* activePC) {
    if (g_matchLeavingFreeze || !g_fnSPCStaticClass || !g_fnShooterCharStaticClass) return;
    void* spcCls = g_fnSPCStaticClass();
    void* chrCls = g_fnShooterCharStaticClass();
    void* wpnCls = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
    void* psCls  = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    if (!spcCls || !chrCls) return;

    void* pc = nullptr;
    if (activePC && IsSafeUObjectLive(activePC) && IsA_Fast(activePC, spcCls) && IsLocalPlayerControllerSafe(activePC)) {
        pc = activePC;
    } else if (thisGS && IsSafeUObjectLive(thisGS) && psCls) {
        auto* gs = reinterpret_cast<const uint8_t*>(thisGS);
        void* const* roster = *reinterpret_cast<void* const* const*>(gs + 0x238);
        const int32_t count = *reinterpret_cast<const int32_t*>(gs + 0x240);
        if (IsValidAlignedPtr(roster) && count > 0 && count <= 16384) {
            for (int32_t i = 0; i < count; ++i) {
                void* ps = roster[i];
                if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, psCls)) continue;
                auto* psb = reinterpret_cast<const uint8_t*>(ps);
                if ((*(psb + 0x22A) & 0x08u) != 0u) continue; // skip bots
                void* own = *reinterpret_cast<void* const*>(psb + 0xE0);
                if (own && IsSafeUObjectLive(own) && IsA_Fast(own, spcCls) && IsLocalPlayerControllerSafe(own)) {
                    pc = own;
                    break;
                }
            }
        }
    }
    if (!pc) return;

    void* hpawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pc) + 0x250);
    if (!hpawn || !IsSafeUObjectLive(hpawn) || !IsA_Fast(hpawn, chrCls)) return;
    void* hweap = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(hpawn) + 0x610);
    if (hweap && (!IsSafeUObjectLive(hweap) || (wpnCls && !IsA_Fast(hweap, wpnCls)))) {
        hweap = nullptr;
    }
    SuppressHumanNonMgMountable(pc, hpawn, hweap, psCls);
}

// ---------------------------------------------------------------------------
// R20 Issue #4: Unlock ALL Loadouts for ALL 17 Roles (including ArmyCommander 2nd Loadout)
//   Binary-verified in HLL-Win64-Shipping.exe:
//   - UHLLTeamLoadouts (StaticClass 0x00EDEBF0, PropertySize 0x148) contains 17 contiguous
//     TArray<FLoadout> fields at +0x38 + role*0x10 (role 0..16, role 13=ArmyCommander at +0x108).
//   - Each FLoadout is 0xC0 bytes: +0xA1 = ELoadoutAvailability (0=LA_Always, 1=LA_Unlockable,
//     2=LA_Disabled), +0xA2 = LevelRequirement (Career), +0xA3 = RoleLevelRequirement.
//   - FLoadout::IsUnlockedForPlayer (0x00BA70A0) returns true immediately at 0x00BA7246..0x00BA724C
//     when +0xA1 == 0, bypassing offline null UniqueNetId, Career/Role level, and DLC gates for
//     BOTH client UHLLUI_LoadoutSelector (0x00C91E76) and server ValidateLoadout (0x009FE24F).
//   - Strictly ListenServer-only; never touches non-UHLLTeamLoadouts objects or LA_Disabled (2).
// ---------------------------------------------------------------------------
void UnlockAllLoadouts(void* world, bool onDeployScreen, bool forceScan = false) {
    if (!g_loadoutUnlockVerified || !g_guobjectArrayVerified || g_matchLeavingFreeze ||
        g_gameBase == 0 || !g_fnTeamLoadoutsStaticClass || !IsSafeUObjectLive(world)) {
        return;
    }

    const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
    if (numElements <= 0 || numElements > 4 * 1024 * 1024) return;

    const DWORD nowMs = GetTickCount();
    const bool isNewWorld   = (world != g_lastLoadoutUnlockWorld);
    const bool noAssetsYet  = (g_lastLoadoutAssetsSeen == 0) && ((nowMs - g_lastLoadoutScanMs) >= 1500u);
    const bool grewEnough   = (numElements >= g_lastLoadoutUnlockObjCount + 256) && ((nowMs - g_lastLoadoutScanMs) >= 2500u);
    const bool deployRescan = onDeployScreen && (numElements != g_lastLoadoutUnlockObjCount) && ((nowMs - g_lastLoadoutScanMs) >= 2000u);
    const bool factionRescan = HLLFaction::HasActiveOverride() && (numElements != g_lastLoadoutUnlockObjCount) && ((nowMs - g_lastLoadoutScanMs) >= 800u);
    if (!forceScan && !isNewWorld && !noAssetsYet && !grewEnough && !deployRescan && !factionRescan) return;

    void* teamLoadoutsCls = g_fnTeamLoadoutsStaticClass();
    if (!teamLoadoutsCls || !IsSafeUObjectLive(teamLoadoutsCls)) return;

    RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
    if (!objects || !IsValidAlignedPtr(objects)) return;

    int32_t assetsSeen     = 0;
    int32_t totalLoadouts  = 0;
    int32_t unlockedNow    = 0;
    int32_t clampedReqs    = 0;
    int32_t disabledKept   = 0;
    int32_t cmdLoadouts    = 0;
    int32_t cmdUnlockedNow = 0;

    static constexpr uintptr_t kOff_TeamLoadouts_FirstRole = 0x38;
    static constexpr int32_t   kTeamLoadouts_RoleCount     = 17;
    static constexpr int32_t   kTeamLoadouts_MinPropSize   = 0x148;
    static constexpr size_t    kSize_FLoadout              = 0xC0;
    static constexpr size_t    kOff_FLoadout_Avail         = 0xA1;
    static constexpr size_t    kOff_FLoadout_CareerLvl     = 0xA2;
    static constexpr size_t    kOff_FLoadout_RoleLvl       = 0xA3;

    const int32_t numChunks = (numElements + 0xFFFF) >> 16;
    const int32_t maxChunks = (numChunks < 1024) ? numChunks : 1024;
    for (int32_t ci = 0; ci < maxChunks; ++ci) {
        RawUObjectItem* chunk = objects[ci];
        if (!chunk || !IsValidAlignedPtr(chunk)) continue;
        const int32_t baseIdx = ci << 16;
        const int32_t endIdx  = std::min<int32_t>(0x10000, numElements - baseIdx);
        for (int32_t wi = 0; wi < endIdx; ++wi) {
            const RawUObjectItem& item = chunk[wi];
            if ((item.Flags & 0x30000000L) != 0L) continue; // PendingKill | Unreachable
            void* obj = item.Object;
            if (!obj || !IsSafeUObjectLive(obj) || !IsA_Fast(obj, teamLoadoutsCls)) continue;

            void* objCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
            if (!IsSafeUObjectLive(objCls)) continue;
            const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(objCls) + 0x58);
            if (propSize < kTeamLoadouts_MinPropSize) continue;

            ++assetsSeen;
            auto* objBytes = reinterpret_cast<uint8_t*>(obj);
            for (int32_t r = 0; r < kTeamLoadouts_RoleCount; ++r) {
                const auto& arr = *reinterpret_cast<const RawTArray16*>(
                    objBytes + kOff_TeamLoadouts_FirstRole + static_cast<size_t>(r) * sizeof(RawTArray16));
                if (!arr.data || !IsValidAlignedPtr(arr.data) || arr.num <= 0 || arr.num > 32 || arr.num > arr.max) {
                    continue;
                }
                auto* basePtr = reinterpret_cast<uint8_t*>(arr.data);
                for (int32_t i = 0; i < arr.num; ++i) {
                    uint8_t* fl = basePtr + static_cast<size_t>(i) * kSize_FLoadout;
                    uint8_t& avail     = fl[kOff_FLoadout_Avail];
                    uint8_t& reqCareer = fl[kOff_FLoadout_CareerLvl];
                    uint8_t& reqRole   = fl[kOff_FLoadout_RoleLvl];
                    ++totalLoadouts;
                    if (r == 13) ++cmdLoadouts;

                    if (avail == 1u) {
                        avail     = 0u; // LA_Unlockable -> LA_Always
                        reqCareer = 0u;
                        reqRole   = 0u;
                        ++unlockedNow;
                        if (r == 13) ++cmdUnlockedNow;
                    } else if (avail == 0u) {
                        if (reqCareer > 0u || reqRole > 0u) {
                            reqCareer = 0u;
                            reqRole   = 0u;
                            ++clampedReqs;
                        }
                    } else if (avail == 2u) {
                        ++disabledKept;
                    }
                }
            }
        }
    }

    g_lastLoadoutUnlockWorld    = world;
    g_lastLoadoutUnlockObjCount = numElements;
    g_lastLoadoutAssetsSeen     = assetsSeen;
    g_lastLoadoutScanMs         = nowMs;

    if (unlockedNow > 0) {
        InterlockedAdd64(&g_loadoutsUnlockedTotal, static_cast<LONG64>(unlockedNow));
    }
    if (isNewWorld || unlockedNow > 0 || clampedReqs > 0) {
        LogMsg("[LOADOUT] UnlockAllLoadouts: assets=%d total=%d unlocked=%d(LA_Unlockable->LA_Always) clampedReqs=%d disabledKept=%d cmdLoadouts=%d(cmdUnlocked=%d) objs=%d",
            assetsSeen, totalLoadouts, unlockedNow, clampedReqs, disabledKept,
            cmdLoadouts, cmdUnlockedNow, numElements);
    }
}

// ---------------------------------------------------------------------------
// R20 Issue #1: Local Human Tank Seat Optic Safeguard & Diagnostics
//   Monitors the local human whenever seated in ATankSeatBase / ATankGunnerSeat /
//   ATankCommanderSeat / ATankDriverSeat on ListenServer:
//   1. Logs seat/vehicle class, zoom index/count, repSeated/occMatch, timing, camera fade
//      state, and live UTankGunnerSeatUI / UHLLScopeWidget counts on seat entry/switch.
//   2. Protects optic-sensitive CVars (r.EyeAdaptationQuality>=2, r.RefractionQuality>=1,
//      r.DetailMode>=1) while inside tank optics and restores configured WorldPerf on exit.
//   3. Auto-clears stuck pitch-black camera fades on APlayerCameraManager (+0x25C FadeAmount,
//      +0x2710 FadeFlags, +0x2660 FadeAlpha.Y, +0x2668 FadeTimeRemaining) and
//      AShooterPlayerCameraManager (+0x2D38 bit 0 bSeatTransitionBlackout) while alive in seat.
// ---------------------------------------------------------------------------
void CountLiveTankScopeWidgets(int32_t& outGunnerUI, int32_t& outGunnerUIVis,
                               int32_t& outScopeW, int32_t& outScopeWVis) {
    outGunnerUI = outGunnerUIVis = outScopeW = outScopeWVis = 0;
    if (!g_guobjectArrayVerified || g_gameBase == 0) return;
    void* gunnerUICls = g_fnTankGunnerSeatUIStaticClass ? g_fnTankGunnerSeatUIStaticClass() : nullptr;
    void* scopeWCls   = g_fnHLLScopeWidgetStaticClass   ? g_fnHLLScopeWidgetStaticClass()   : nullptr;
    if (!gunnerUICls && !scopeWCls) return;

    const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
    RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
    if (!objects || !IsValidAlignedPtr(objects) || numElements <= 0 || numElements > 4 * 1024 * 1024) return;

    const int32_t maxChunks = std::min<int32_t>((numElements + 0xFFFF) >> 16, 1024);
    for (int32_t ci = 0; ci < maxChunks; ++ci) {
        RawUObjectItem* chunk = objects[ci];
        if (!chunk || !IsValidAlignedPtr(chunk)) continue;
        const int32_t baseIdx = ci << 16;
        const int32_t endIdx  = std::min<int32_t>(0x10000, numElements - baseIdx);
        for (int32_t wi = 0; wi < endIdx; ++wi) {
            const RawUObjectItem& item = chunk[wi];
            if ((item.Flags & 0x30000000L) != 0L) continue;
            void* obj = item.Object;
            if (!obj || !IsSafeUObjectLive(obj)) continue;
            const uint32_t objFlags = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x08);
            if ((objFlags & 0x00000010u) != 0u) continue; // skip RF_ClassDefaultObject
            if (gunnerUICls && IsA_Fast(obj, gunnerUICls)) {
                ++outGunnerUI;
                const uint8_t vis = *(reinterpret_cast<const uint8_t*>(obj) + 0xC3);
                if (vis != 1u && vis != 2u) ++outGunnerUIVis;
            } else if (scopeWCls && IsA_Fast(obj, scopeWCls)) {
                ++outScopeW;
                const uint8_t vis = *(reinterpret_cast<const uint8_t*>(obj) + 0xC3);
                if (vis != 1u && vis != 2u) ++outScopeWVis;
            }
        }
    }
}

void MaintainLocalHumanTankSeatOptics(void* thisGS, void* activePC, void* world, float worldTime) {
    if (!g_tankOpticGuardVerified || g_matchLeavingFreeze || !g_fnSPCStaticClass || !g_fnShooterCharStaticClass) {
        return;
    }

    void* spcCls = g_fnSPCStaticClass();
    void* chrCls = g_fnShooterCharStaticClass();
    void* botCls = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
    void* psCls  = g_fnPSStaticClass  ? g_fnPSStaticClass()  : nullptr;
    if (!spcCls || !chrCls) return;

    void* pc = nullptr;
    if (activePC && IsSafeUObjectLive(activePC) && IsA_Fast(activePC, spcCls) && IsLocalPlayerControllerSafe(activePC)) {
        pc = activePC;
    } else if (thisGS && IsSafeUObjectLive(thisGS) && psCls) {
        const auto* gs = reinterpret_cast<const uint8_t*>(thisGS);
        void* const* roster = *reinterpret_cast<void* const* const*>(gs + 0x238);
        const int32_t count = *reinterpret_cast<const int32_t*>(gs + 0x240);
        if (IsValidAlignedPtr(roster) && count > 0 && count <= 16384) {
            for (int32_t i = 0; i < count; ++i) {
                void* ps = roster[i];
                if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, psCls)) continue;
                const auto* psb = reinterpret_cast<const uint8_t*>(ps);
                if ((*(psb + 0x22A) & 0x08u) != 0u) continue;
                void* own = *reinterpret_cast<void* const*>(psb + 0xE0);
                if (own && IsSafeUObjectLive(own) && IsA_Fast(own, spcCls) && IsLocalPlayerControllerSafe(own)) {
                    pc = own;
                    break;
                }
            }
        }
    }

    void* pawn = nullptr;
    if (pc) {
        void* p = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pc) + 0x250);
        if (p && IsSafeUObjectLive(p) && IsA_Fast(p, chrCls) && (!botCls || !IsA_Fast(p, botCls))) {
            pawn = p;
        }
    }

    void* seat = nullptr;
    bool inTankSeat = false;
    if (pawn) {
        void* s = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pawn) + 0x1058);
        if (s && IsSafeUObjectLive(s)) {
            void* tankBaseCls = g_fnTankSeatBaseStaticClass      ? g_fnTankSeatBaseStaticClass()      : nullptr;
            void* gunnerCls   = g_fnTankGunnerSeatStaticClass    ? g_fnTankGunnerSeatStaticClass()    : nullptr;
            void* cmdCls      = g_fnTankCommanderSeatStaticClass ? g_fnTankCommanderSeatStaticClass() : nullptr;
            void* drvCls      = g_fnTankDriverSeatStaticClass    ? g_fnTankDriverSeatStaticClass()    : nullptr;
            if ((tankBaseCls && IsA_Fast(s, tankBaseCls)) ||
                (gunnerCls   && IsA_Fast(s, gunnerCls))   ||
                (cmdCls      && IsA_Fast(s, cmdCls))      ||
                (drvCls      && IsA_Fast(s, drvCls))) {
                seat = s;
                inTankSeat = true;
            }
        }
    }

    if (!inTankSeat) {
        if (g_humanTankSeat != nullptr) {
            LogMsg("[TANK-OPTIC] Human exited tank seat (prevSeat=0x%p, totalFadeClears=%lld)",
                g_humanTankSeat, static_cast<long long>(g_tankOpticFadeClears));
            g_humanTankSeat              = nullptr;
            g_humanTankSeatEnterTime     = -1.0f;
            g_humanTankBlackoutStartTime = -1.0f;
            if (g_tankOpticCvarBoostActive) {
                g_tankOpticCvarBoostActive = false;
                if (g_worldPerfApplied && IsSafeUObjectLive(world)) {
                    ApplyWorldRenderSettings(world, g_worldPerfCfg, false);
                }
            }
        }
        return;
    }

    auto* sb = reinterpret_cast<uint8_t*>(seat);
    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* seatClsChk = *reinterpret_cast<void* const*>(sb + 0x10);
    const int32_t seatPropSz = IsSafeUObjectLive(seatClsChk)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(seatClsChk) + 0x58) : 0;
    if (seatPropSz < 0x96C) return;

    // Defense-in-depth floor on sub-frame seat transition timers (<0.12s -> 0.15s)
    for (uintptr_t tOff : { static_cast<uintptr_t>(0x960), static_cast<uintptr_t>(0x964), static_cast<uintptr_t>(0x968) }) {
        float& tVal = *reinterpret_cast<float*>(sb + tOff);
        if (std::isfinite(tVal) && tVal > 0.0f && tVal < 0.12f) {
            tVal = 0.15f;
        }
    }

    // Read PlayerCameraManager (+0x2B8 on APlayerController)
    void* pcm = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pc) + 0x2B8);
    void* pcmCls = g_fnPlayerCameraMgrStaticClass ? g_fnPlayerCameraMgrStaticClass() : nullptr;
    void* spcmCls = g_fnShooterPlayerCameraMgrStaticClass ? g_fnShooterPlayerCameraMgrStaticClass() : nullptr;
    bool validPcm = false;
    bool isShooterPcm = false;
    if (pcm && IsSafeUObjectLive(pcm) && pcmCls && IsA_Fast(pcm, pcmCls)) {
        void* pCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pcm) + 0x10);
        const int32_t pPropSz = IsSafeUObjectLive(pCls)
            ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pCls) + 0x58) : 0;
        if (pPropSz >= 0x2714) {
            validPcm = true;
            isShooterPcm = (spcmCls != nullptr && IsA_Fast(pcm, spcmCls) && pPropSz >= 0x2D39);
        }
    }

    uint32_t fadeFlags    = 0u;
    bool     bEnableFade  = false;
    bool     bHoldFade    = false;
    bool     seatBlackout = false;
    float    fadeAmt      = 0.0f;
    float    fadeTo       = 0.0f;
    float    fadeRem      = 0.0f;
    if (validPcm) {
        const auto* cb = reinterpret_cast<const uint8_t*>(pcm);
        fadeFlags    = *reinterpret_cast<const uint32_t*>(cb + 0x2710);
        bEnableFade  = (fadeFlags & 0x00000004u) != 0u;
        bHoldFade    = (fadeFlags & 0x00000800u) != 0u;
        fadeAmt      = *reinterpret_cast<const float*>(cb + 0x25C);
        fadeTo       = *reinterpret_cast<const float*>(cb + 0x2660);
        fadeRem      = *reinterpret_cast<const float*>(cb + 0x2668);
        seatBlackout = isShooterPcm && ((*(cb + 0x2D38) & 0x01u) != 0u);
    }

    const uint8_t repSeated = *(pb + 0x1061);
    const bool    occMatch  = (*reinterpret_cast<void* const*>(sb + 0x7B8) == pawn);

    if (seat != g_humanTankSeat) {
        g_humanTankSeat              = seat;
        g_humanTankSeatEnterTime     = worldTime;
        g_humanTankBlackoutStartTime = -1.0f;

        char seatClsName[96] = {};
        char vehClsName[96]  = {};
        void* seatCls = *reinterpret_cast<void* const*>(sb + 0x10);
        if (IsSafeUObjectLive(seatCls)) ReadUObjectNameSafe(seatCls, seatClsName, sizeof(seatClsName));
        void* veh = *reinterpret_cast<void* const*>(sb + 0x948);
        if (IsSafeUObjectLive(veh)) {
            void* vCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(veh) + 0x10);
            if (IsSafeUObjectLive(vCls)) ReadUObjectNameSafe(vCls, vehClsName, sizeof(vehClsName));
        }

        const int32_t zoomIdx   = *reinterpret_cast<const int32_t*>(sb + 0x770);
        const int32_t zoomCount = *reinterpret_cast<const int32_t*>(sb + 0x780);
        const float   entryT    = *reinterpret_cast<const float*>(sb + 0x960);
        const float   switchT   = *reinterpret_cast<const float*>(sb + 0x964);
        int32_t gunnerUI = 0, gunnerUIVis = 0, scopeW = 0, scopeWVis = 0;
        CountLiveTankScopeWidgets(gunnerUI, gunnerUIVis, scopeW, scopeWVis);

        // Protect optic-sensitive CVars if aggressive perf tiers pushed them below safe optic floors
        if (g_worldPerfApplied) {
            const bool needEye = ReadCVarIntValue(L"r.EyeAdaptationQuality", 2) < 2;
            const bool needRef = ReadCVarIntValue(L"r.RefractionQuality", 1) < 1;
            const bool needDet = ReadCVarIntValue(L"r.DetailMode", 1) < 1;
            if (needEye || needRef || needDet) {
                if (needEye) ApplyCVarInt(L"r.EyeAdaptationQuality", 2, false);
                if (needRef) ApplyCVarInt(L"r.RefractionQuality", 1, false);
                if (needDet) ApplyCVarInt(L"r.DetailMode", 1, false);
                g_tankOpticCvarBoostActive = true;
            }
        }

        LogMsg("[TANK-OPTIC] Human entered tank seat: seat=%s veh=%s zoom=%d/%d repSeated=%u occMatch=%u entry=%.2fs switch=%.2fs cvarBoost=%d fade(valid=%d en=%u hold=%u seatBlk=%u amt=%.2f to=%.2f rem=%.2f) ui(gunnerUI=%d/%d scopeW=%d/%d)",
            seatClsName[0] ? seatClsName : "?",
            vehClsName[0]  ? vehClsName  : "?",
            zoomIdx, zoomCount,
            static_cast<unsigned>(repSeated),
            occMatch ? 1u : 0u,
            entryT, switchT,
            g_tankOpticCvarBoostActive ? 1 : 0,
            validPcm ? 1 : 0,
            bEnableFade ? 1u : 0u,
            bHoldFade ? 1u : 0u,
            seatBlackout ? 1u : 0u,
            fadeAmt, fadeTo, fadeRem,
            gunnerUIVis, gunnerUI, scopeWVis, scopeW);
    }

    // Auto-clear stuck black camera fade ONLY while human pawn is alive (HealthState +0xAB4 == 2)
    // and cleanly seated (never interfere with KIA death fade or normal 0.5s 1.0->0.0 zoom blink).
    if (!validPcm || *(pb + 0xAB4) != 2u || !occMatch) {
        g_humanTankBlackoutStartTime = -1.0f;
        return;
    }

    const bool stuckHeldBlack = bEnableFade && std::isfinite(fadeAmt) && fadeAmt >= 0.85f &&
                                (seatBlackout || bHoldFade || fadeTo >= 0.85f || fadeRem <= 0.001f);
    const bool stuckStoppedBlack = !bEnableFade && std::isfinite(fadeAmt) && fadeAmt >= 0.85f;
    const bool isStuckCandidate = stuckHeldBlack || stuckStoppedBlack || (seatBlackout && repSeated != 0u);

    if (!isStuckCandidate) {
        g_humanTankBlackoutStartTime = -1.0f;
        return;
    }

    if (g_humanTankBlackoutStartTime < 0.0f) {
        g_humanTankBlackoutStartTime = worldTime;
    }
    const float blackoutDur = (worldTime >= g_humanTankBlackoutStartTime)
        ? (worldTime - g_humanTankBlackoutStartTime) : 0.0f;
    const float seatDur = (g_humanTankSeatEnterTime >= 0.0f && worldTime >= g_humanTankSeatEnterTime)
        ? (worldTime - g_humanTankSeatEnterTime) : 0.0f;

    // Allow normal 0.5s zoom/entry fade to finish naturally; clear any blackout persisting >0.65s
    // (or immediately if StopCameraFade left FadeAmount>=0.85 with bEnableFading==0).
    if (!stuckStoppedBlack && blackoutDur < 0.65f && !(seatDur >= 0.35f && seatBlackout && fadeRem <= 0.001f)) {
        return;
    }

    auto* cb = reinterpret_cast<uint8_t*>(pcm);
    if (isShooterPcm) {
        *(cb + 0x2D38) &= static_cast<uint8_t>(~0x01u); // Clear bSeatTransitionBlackout
    }
    // Zero FadeAlpha.Y BEFORE invoking StopCameraFade (+0x7C0) because StopCameraFade copies FadeAlpha.Y into FadeAmount!
    *reinterpret_cast<float*>(cb + 0x265C) = 0.0f; // FadeAlpha.X (FromAlpha)
    *reinterpret_cast<float*>(cb + 0x2660) = 0.0f; // FadeAlpha.Y (ToAlpha)
    *reinterpret_cast<float*>(cb + 0x2664) = 0.0f; // FadeTime
    *reinterpret_cast<float*>(cb + 0x2668) = 0.0f; // FadeTimeRemaining
    void** pcmVtbl = *reinterpret_cast<void***>(pcm);
    if (IsValidAlignedPtr(pcmVtbl)) {
        auto fnStopFade = reinterpret_cast<FnVoid1>(pcmVtbl[0x7C0 / sizeof(void*)]);
        if (fnStopFade) fnStopFade(pcm);
    }
    *reinterpret_cast<float*>(cb + 0x25C) = 0.0f;                      // FadeAmount = 0.0f
    *reinterpret_cast<uint32_t*>(cb + 0x2710) &= ~0x0000180Cu;         // Clear bEnableFading|bFadeAudio|bHoldFadeWhenFinished|bActiveFadeTimer
    g_humanTankBlackoutStartTime = -1.0f;

    const LONG64 n = InterlockedIncrement64(&g_tankOpticFadeClears);
    const DWORD nowMs = GetTickCount();
    if (n <= 10 || (nowMs - g_lastTankOpticClearLogMs) >= 2000u) {
        g_lastTankOpticClearLogMs = nowMs;
        char seatClsName[96] = {};
        char vehClsName[96]  = {};
        void* seatCls = *reinterpret_cast<void* const*>(sb + 0x10);
        if (IsSafeUObjectLive(seatCls)) ReadUObjectNameSafe(seatCls, seatClsName, sizeof(seatClsName));
        void* veh = *reinterpret_cast<void* const*>(sb + 0x948);
        if (IsSafeUObjectLive(veh)) {
            void* vCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(veh) + 0x10);
            if (IsSafeUObjectLive(vCls)) ReadUObjectNameSafe(vCls, vehClsName, sizeof(vehClsName));
        }
        LogMsg("[TANK-OPTIC] Auto-cleared stuck black camera fade (count=%lld, seat=%s, veh=%s, dur=%.2fs, prevSeatBlk=%u, prevEn=%u, prevHold=%u, prevAmt=%.2f, prevTo=%.2f, prevRem=%.2f)",
            static_cast<long long>(n),
            seatClsName[0] ? seatClsName : "?",
            vehClsName[0]  ? vehClsName  : "?",
            blackoutDur,
            seatBlackout ? 1u : 0u,
            bEnableFade ? 1u : 0u,
            bHoldFade ? 1u : 0u,
            fadeAmt, fadeTo, fadeRem);
    }
}

AiStrikeKind ClassifyAiOffensiveStrike(void* ab, char* outName, size_t outNameSz) {
    if (outName && outNameSz > 0) outName[0] = '\0';
    if (!ab || !g_fnCmdAbilityStaticClass || !g_fnPlaceAbilityStaticClass) return AiStrikeKind::None;
    void* placeCls = g_fnPlaceAbilityStaticClass();
    if (!placeCls || !IsA_Fast(ab, placeCls)) return AiStrikeKind::None;

    char nm[128] = {};
    char clsNm[128] = {};
    ReadUObjectNameSafe(ab, nm, sizeof(nm));
    void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ab) + 0x10);
    if (cls) ReadUObjectNameSafe(cls, clsNm, sizeof(clsNm));
    if (outName && outNameSz > 0) {
        std::snprintf(outName, outNameSz, "%s", clsNm[0] ? clsNm : nm);
    }

    auto hasBlockedWord = [](const char* s) -> bool {
        return StrContainsCI_Local(s, "smoke") || StrContainsCI_Local(s, "supply") ||
               StrContainsCI_Local(s, "airhead") || StrContainsCI_Local(s, "ammo") ||
               StrContainsCI_Local(s, "recon") || StrContainsCI_Local(s, "ghost") ||
               StrContainsCI_Local(s, "vehicle") || StrContainsCI_Local(s, "reinforce") ||
               StrContainsCI_Local(s, "encourage") || StrContainsCI_Local(s, "convert") ||
               StrContainsCI_Local(s, "resupply") || StrContainsCI_Local(s, "remove") ||
               StrContainsCI_Local(s, "finalstand") || StrContainsCI_Local(s, "halt");
    };
    if (hasBlockedWord(nm) || hasBlockedWord(clsNm)) return AiStrikeKind::None;

    void* pdCls   = g_fnPlaneDropStaticClass ? g_fnPlaneDropStaticClass() : nullptr;
    void* bombCls = g_fnDropBombingRunStaticClass ? g_fnDropBombingRunStaticClass() : nullptr;
    if (pdCls && IsA_Fast(ab, pdCls)) {
        void* dropCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ab) + 0x3E8);
        if (dropCls && bombCls && IsClassChildOf_Fast(dropCls, bombCls)) {
            return AiStrikeKind::BombingRun;
        }
        return AiStrikeKind::None; // Skip SupplyDrop / Airhead / AmmoCrate!
    }
    void* diveCls = g_fnDiveBomberStaticClass ? g_fnDiveBomberStaticClass() : nullptr;
    if (diveCls && IsA_Fast(ab, diveCls)) {
        return AiStrikeKind::PrecisionStrike;
    }
    void* strafeCls = g_fnStrafingRunStaticClass ? g_fnStrafingRunStaticClass() : nullptr;
    if (strafeCls && IsA_Fast(ab, strafeCls)) {
        return AiStrikeKind::StrafingRun;
    }
    void* projCls = g_fnProjStrikeStaticClass ? g_fnProjStrikeStaticClass() : nullptr;
    if (projCls && IsA_Fast(ab, projCls)) {
        return AiStrikeKind::ArtilleryBarrage;
    }
    return AiStrikeKind::None;
}

float GetAiVanillaCooldownSec(void* ab, AiStrikeKind kind) {
    float cd = 0.0f;
    auto it = g_aiCmdVanillaCd.find(ab);
    if (it != g_aiCmdVanillaCd.end() && it->second >= 180.0f) {
        cd = it->second;
    }
    if (cd < 180.0f) {
        switch (kind) {
            case AiStrikeKind::BombingRun:       cd = 600.0f;  break; // 10 min vanilla
            case AiStrikeKind::ArtilleryBarrage: cd = 600.0f;  break; // 10 min vanilla (Katyusha/Artillery)
            case AiStrikeKind::PrecisionStrike:  cd = 1200.0f; break; // 20 min vanilla
            case AiStrikeKind::StrafingRun:      cd = 300.0f;  break; // 5 min vanilla
            default:                             cd = 600.0f;  break;
        }
    }
    return std::max(240.0f, cd);
}

const char* AiStrikeKindName(AiStrikeKind k) {
    switch (k) {
        case AiStrikeKind::BombingRun:       return "BombingRun";
        case AiStrikeKind::ArtilleryBarrage: return "Artillery";
        case AiStrikeKind::PrecisionStrike:  return "PrecisionStrike";
        case AiStrikeKind::StrafingRun:      return "StrafingRun";
        default:                             return "None";
    }
}

bool IsAiStrikeKindAllowed(AiStrikeKind kind) {
    switch (kind) {
        case AiStrikeKind::BombingRun:
            return g_cfgAiCmdAllowBomb != 0;
        case AiStrikeKind::PrecisionStrike:
            return g_cfgAiCmdAllowPrecision != 0;
        case AiStrikeKind::StrafingRun:
            return g_cfgAiCmdAllowStrafe != 0;
        case AiStrikeKind::ArtilleryBarrage:
            return g_cfgAiCmdAllowArty != 0;
        default:
            return false;
    }
}

float GetAiEffectiveCooldownSec(void* ab, AiStrikeKind kind, float freqScale) {
    int overrideSec = 0;
    switch (kind) {
        case AiStrikeKind::BombingRun:
            overrideSec = g_cfgAiCmdBombCd;
            break;
        case AiStrikeKind::PrecisionStrike:
            overrideSec = g_cfgAiCmdPrecisionCd;
            break;
        case AiStrikeKind::StrafingRun:
            overrideSec = g_cfgAiCmdStrafeCd;
            break;
        case AiStrikeKind::ArtilleryBarrage:
            overrideSec = g_cfgAiCmdArtyCd;
            break;
        default:
            break;
    }
    if (overrideSec > 0) {
        return static_cast<float>(overrideSec);
    }
    const float van = GetAiVanillaCooldownSec(ab, kind);
    return std::max(20.0f, van / std::max(0.25f, freqScale));
}

const char* FireIntentName(HLLAI::FireIntentKind k) {
    switch (k) {
        case HLLAI::FireIntentKind::PrepAssault:        return "PrepAssault";
        case HLLAI::FireIntentKind::ClearForwardScreen: return "ClearForwardScreen";
        case HLLAI::FireIntentKind::EmergencyDefend:    return "EmergencyDefend";
        case HLLAI::FireIntentKind::DisruptStaging:     return "DisruptStaging";
        case HLLAI::FireIntentKind::EliminateArmor:     return "EliminateArmor";
        case HLLAI::FireIntentKind::Opportunistic:      return "Opportunistic";
        default:                                        return "None";
    }
}

// Extract exact AHLLAbilityDrop_BombingRun::Bombs (TArray<FBombDropInfo> at CDO+0x230, stride 0x10)
// and compute true local principal axis, centroid, half-extents, and delay bounds (cached per DropClass*).
void FinalizeBombRunTemplateGeometry(BombRunTemplate& tmpl) {
    if (tmpl.bombs.empty()) return;
    double sumX = 0.0, sumY = 0.0, sumDelay = 0.0;
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
    float minD = 1e9f, maxD = -1e9f;
    for (const auto& b : tmpl.bombs) {
        sumX     += static_cast<double>(b.lx);
        sumY     += static_cast<double>(b.ly);
        sumDelay += static_cast<double>(b.delayMid);
        if (b.lx < minX) minX = b.lx;
        if (b.lx > maxX) maxX = b.lx;
        if (b.ly < minY) minY = b.ly;
        if (b.ly > maxY) maxY = b.ly;
        if (b.delayMin < minD) minD = b.delayMin;
        if (b.delayMax > maxD) maxD = b.delayMax;
    }
    const double invN = 1.0 / static_cast<double>(tmpl.bombs.size());
    tmpl.cxLoc    = static_cast<float>(sumX * invN);
    tmpl.cyLoc    = static_cast<float>(sumY * invN);
    tmpl.avgDelay = static_cast<float>(sumDelay * invN);
    tmpl.minDelay = minD;
    tmpl.maxDelay = maxD;
    tmpl.minX     = minX;
    tmpl.maxX     = maxX;
    tmpl.minY     = minY;
    tmpl.maxY     = maxY;

    // 2D PCA principal axis (independent of whether blueprint uses +X, +Y, or diagonal layout)
    double sxx = 0.0, sxy = 0.0, syy = 0.0;
    for (const auto& b : tmpl.bombs) {
        const double dx = static_cast<double>(b.lx - tmpl.cxLoc);
        const double dy = static_cast<double>(b.ly - tmpl.cyLoc);
        sxx += dx * dx;
        sxy += dx * dy;
        syy += dy * dy;
    }
    float pux = 1.0f, puy = 0.0f;
    if ((sxx + syy) > 1.0) {
        const double theta = 0.5 * std::atan2(2.0 * sxy, sxx - syy);
        pux = static_cast<float>(std::cos(theta));
        puy = static_cast<float>(std::sin(theta));
        // Orient principal axis along increasing delay (rolling-carpet direction)
        double delayCorr = 0.0;
        for (const auto& b : tmpl.bombs) {
            const double proj = static_cast<double>((b.lx - tmpl.cxLoc) * pux + (b.ly - tmpl.cyLoc) * puy);
            delayCorr += proj * static_cast<double>(b.delayMid - tmpl.avgDelay);
        }
        if (delayCorr < -1.0) {
            pux = -pux;
            puy = -puy;
        }
    }
    tmpl.pux = pux;
    tmpl.puy = puy;

    float minU = 1e9f, maxU = -1e9f, minV = 1e9f, maxV = -1e9f;
    for (const auto& b : tmpl.bombs) {
        const float dx = b.lx - tmpl.cxLoc;
        const float dy = b.ly - tmpl.cyLoc;
        const float u  = dx * pux + dy * puy;
        const float v  = -dx * puy + dy * pux;
        if (u < minU) minU = u;
        if (u > maxU) maxU = u;
        if (v < minV) minV = v;
        if (v > maxV) maxV = v;
    }
    constexpr float kBombLethalRadCm = 2200.0f;
    tmpl.halfLen   = std::max(2500.0f, 0.5f * (maxU - minU) + kBombLethalRadCm);
    tmpl.halfWidth = std::max(2200.0f, 0.5f * (maxV - minV) + kBombLethalRadCm);
    tmpl.valid     = true;
}

bool ExtractBombingRunFootprint(void* ab, BombRunTemplate& out) {
    out = BombRunTemplate{};
    if (!ab || !IsSafeUObjectLive(ab)) return false;

    const auto* abBytes = reinterpret_cast<const uint8_t*>(ab);
    // Read AHLLCommanderAbility_PlaneDrop::DropDelay (+0x3F8; constructor default 20.0f at 0x00B8E581)
    float tPlane = 20.0f;
    const float rawDropDelay = *reinterpret_cast<const float*>(abBytes + 0x3F8);
    if (std::isfinite(rawDropDelay) && rawDropDelay >= 3.0f && rawDropDelay <= 45.0f) {
        tPlane = rawDropDelay;
    }

    void* dropCls = *reinterpret_cast<void* const*>(abBytes + 0x3E8);
    if (dropCls) {
        auto it = g_bombRunTemplateCache.find(dropCls);
        if (it != g_bombRunTemplateCache.end()) {
            out = it->second;
            out.tPlane = tPlane;
            return out.valid;
        }
    }

    struct RawBombDropInfo {
        float delayMin;
        float delayMax;
        float relOffX;
        float relOffY;
    };
    static_assert(sizeof(RawBombDropInfo) == 0x10, "FBombDropInfo must be 16 bytes");

    BombRunTemplate tmpl{};
    tmpl.tPlane = tPlane;

    void* bombBaseCls = g_fnDropBombingRunStaticClass ? g_fnDropBombingRunStaticClass() : nullptr;
    if (dropCls && IsSafeUObjectLive(dropCls) && (!bombBaseCls || IsClassChildOf_Fast(dropCls, bombBaseCls))) {
        const int32_t dropPropSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(dropCls) + 0x58);
        void* cdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(dropCls) + 0x118);
        if (!cdo) cdo = GetClassCDO(dropCls);
        if (cdo && dropPropSize >= 0x240 && IsSafeUObjectLive(cdo) && IsA_Fast(cdo, dropCls)) {
            const auto* cdoBytes = reinterpret_cast<const uint8_t*>(cdo);
            const auto* arrData  = *reinterpret_cast<const RawBombDropInfo* const*>(cdoBytes + 0x230);
            const int32_t arrNum = *reinterpret_cast<const int32_t*>(cdoBytes + 0x238);
            const int32_t arrMax = *reinterpret_cast<const int32_t*>(cdoBytes + 0x23C);
            if (IsValidAlignedPtr(arrData) && arrNum >= 1 && arrNum <= 128 && arrMax >= arrNum && arrMax <= 4096) {
                bool allOk = true;
                tmpl.bombs.reserve(static_cast<size_t>(arrNum));
                for (int32_t k = 0; k < arrNum; ++k) {
                    const RawBombDropInfo& info = arrData[k];
                    if (!std::isfinite(info.delayMin) || !std::isfinite(info.delayMax) ||
                        !std::isfinite(info.relOffX)  || !std::isfinite(info.relOffY)  ||
                        std::fabs(info.relOffX) > 35000.0f || std::fabs(info.relOffY) > 35000.0f ||
                        info.delayMin < 0.0f || info.delayMin > info.delayMax || info.delayMax > 60.0f) {
                        allOk = false;
                        break;
                    }
                    BombDropLocal b{};
                    b.lx       = info.relOffX;
                    b.ly       = info.relOffY;
                    b.delayMin = info.delayMin;
                    b.delayMax = info.delayMax;
                    b.delayMid = 0.5f * (info.delayMin + info.delayMax);
                    tmpl.bombs.push_back(b);
                }
                if (allOk && !tmpl.bombs.empty()) {
                    tmpl.fromCdo = true;
                } else {
                    tmpl.bombs.clear();
                }
            }
        }
    }

    // Safe fallback if CDO TArray is empty or failed validation: 20 evenly spaced bombs along [-8500..+8500]cm, 0..8s
    if (tmpl.bombs.empty()) {
        tmpl.fromCdo = false;
        tmpl.bombs.reserve(20);
        for (int k = 0; k < 20; ++k) {
            const float f = static_cast<float>(k) / 19.0f;
            BombDropLocal b{};
            b.lx       = -8500.0f + 17000.0f * f;
            b.ly       = 0.0f;
            b.delayMin = 8.0f * f;
            b.delayMax = 8.0f * f;
            b.delayMid = 8.0f * f;
            tmpl.bombs.push_back(b);
        }
    }

    FinalizeBombRunTemplateGeometry(tmpl);

    if (dropCls) {
        g_bombRunTemplateCache.emplace(dropCls, tmpl);
        char clsNm[128] = {};
        if (IsSafeUObjectLive(dropCls)) ReadUObjectNameSafe(dropCls, clsNm, sizeof(clsNm));
        LogMsg("[AICMD] BombingRun CDO footprint: cls=%s src=%s bombs=%zu spanX=[%.1f..%.1f]m spanY=[%.1f..%.1f]m delay=[%.1f..%.1f]s tPlane=%.1fs axis=(%.2f,%.2f) centroid=(%.1f,%.1f)m",
            clsNm[0] ? clsNm : "?", tmpl.fromCdo ? "CDO" : "fallback", tmpl.bombs.size(),
            tmpl.minX * 0.01f, tmpl.maxX * 0.01f,
            tmpl.minY * 0.01f, tmpl.maxY * 0.01f,
            tmpl.minDelay, tmpl.maxDelay, tmpl.tPlane,
            tmpl.pux, tmpl.puy, tmpl.cxLoc * 0.01f, tmpl.cyLoc * 0.01f);
    }

    out = tmpl;
    return out.valid;
}

void NotifyAirStrike(uint8_t team, AiStrikeKind kind, float cx, float cy, uint8_t rotIdx, float worldTime,
                     const BombRunTemplate* bombTmpl = nullptr) {
    if (team != 1 && team != 2) return;
    if (kind == AiStrikeKind::None) return;
    if (!std::isfinite(cx) || !std::isfinite(cy)) return;
    if (std::fabs(cx) > 3e5f || std::fabs(cy) > 3e5f) return;

    const float yawRad = static_cast<float>(rotIdx & 7u) * 0.7853981633974483f;
    HLLAI::AirStrikeNotice notice{};
    notice.team       = team;
    notice.strikeKind = static_cast<uint8_t>(kind);
    notice.centerX    = cx;
    notice.centerY    = cy;
    notice.yawRad     = yawRad;
    notice.orderedAt  = worldTime;

    float delaySec = 12.0f;
    float durSec   = 4.0f;
    switch (kind) {
        case AiStrikeKind::BombingRun:
            if (bombTmpl && bombTmpl->valid) {
                const float c = std::cos(yawRad), s = std::sin(yawRad);
                notice.centerX     = cx + (bombTmpl->cxLoc * c - bombTmpl->cyLoc * s);
                notice.centerY     = cy + (bombTmpl->cxLoc * s + bombTmpl->cyLoc * c);
                const float wPux   = bombTmpl->pux * c - bombTmpl->puy * s;
                const float wPuy   = bombTmpl->pux * s + bombTmpl->puy * c;
                notice.yawRad      = std::atan2(wPuy, wPux);
                notice.halfLenCm   = bombTmpl->halfLen;
                notice.halfWidthCm = bombTmpl->halfWidth;
                delaySec           = std::max(4.0f, bombTmpl->tPlane + bombTmpl->minDelay);
                durSec             = std::max(3.0f, (bombTmpl->maxDelay - bombTmpl->minDelay) + 2.0f);
            } else {
                notice.halfLenCm   = 8500.0f;
                notice.halfWidthCm = 2200.0f;
                delaySec           = 18.0f;
                durSec             = 11.0f;
            }
            break;
        case AiStrikeKind::ArtilleryBarrage:
            notice.halfLenCm   = 3800.0f;
            notice.halfWidthCm = 3800.0f;
            delaySec           = 14.0f;
            durSec             = 14.0f;
            break;
        case AiStrikeKind::StrafingRun:
            notice.halfLenCm   = 7500.0f;
            notice.halfWidthCm = 1000.0f;
            delaySec           = 8.0f;
            durSec             = 7.0f;
            break;
        case AiStrikeKind::PrecisionStrike:
        default:
            notice.halfLenCm   = 2200.0f;
            notice.halfWidthCm = 2200.0f;
            delaySec           = 12.0f;
            durSec             = 4.0f;
            break;
    }
    notice.impactStartAt = worldTime + delaySec;
    notice.impactEndAt   = notice.impactStartAt + durSec;
    HLLAI::NotifyAirStrikeOrdered(notice);
}

void TickAiCommander(void* thisGS, float worldTime) {
    if (!thisGS || g_matchLeavingFreeze) return;
    if (!std::isfinite(worldTime) || worldTime < 5.0f) return;
    if (g_fnGSHasMatchEnded && g_fnGSHasMatchEnded(thisGS) != 0) return; // Skip WaitingPostMatch / LeavingMap teardown

    const bool aiCmdActive     = (g_cfgAiCommander != 0 && g_fnCmdAbilityActivate != nullptr && g_fnPlaceAbilitySetPos != nullptr);
    const float freqScale      = std::max(0.25f, std::min(3.0f, static_cast<float>(g_cfgAiCmdFreq) * 0.01f));
    const float sqrtFreq       = std::sqrt(freqScale);
    const float globalWaitSec  = std::max(35.0f, std::min(600.0f, 150.0f / freqScale));
    const float evalIntervalSec = std::max(0.5f, std::min(4.0f, 1.0f / freqScale));

    if (g_aiCmdGS != thisGS) {
        ResetAiCommanderState(false);
        g_aiCmdGS = thisGS;
        AiCmdSeedRng(static_cast<uint64_t>(GetTickCount()) ^ reinterpret_cast<uintptr_t>(thisGS));
        g_aiCmdEvalTurn   = (AiCmdRand01() >= 0.5f) ? 1u : 0u;
        g_aiCmdNextEvalAt = worldTime + 2.0f;

        // Organic staggered match-start warmup: independent [95, 195]/freqScale clamped [25, 360],
        // nudging the later team by +(28..55)/freqScale if both land within < 28/freqScale.
        auto clampWarmup = [](float v) -> float {
            return std::max(25.0f, std::min(360.0f, v));
        };
        float w1 = clampWarmup(AiCmdRandRange(95.0f, 195.0f) / freqScale);
        float w2 = clampWarmup(AiCmdRandRange(95.0f, 195.0f) / freqScale);
        const float minSep = 28.0f / freqScale;
        if (std::fabs(w2 - w1) < minSep) {
            const float nudge = AiCmdRandRange(28.0f, 55.0f) / freqScale;
            if (w2 >= w1) {
                w2 = std::min(420.0f, w2 + nudge);
            } else {
                w1 = std::min(420.0f, w1 + nudge);
            }
        }
        g_aiCmdTeamNextStrike[1] = worldTime + w1;
        g_aiCmdTeamNextStrike[2] = worldTime + w2;
        if (aiCmdActive) {
            LogMsg("AICommander: organic warmups team1=+%.0fs team2=+%.0fs (freq=%d%%)",
                w1, w2, g_cfgAiCmdFreq);
        }
    }
    if (worldTime < g_aiCmdNextEvalAt) return;
    g_aiCmdNextEvalAt = worldTime + evalIntervalSec;

    // Live-clamp existing timers if user increased AiCmdFreq mid-match while preserving phase delta (t2 - t1)
    const float clampThresh = worldTime + globalWaitSec + 45.0f;
    if (g_aiCmdTeamNextStrike[1] > clampThresh || g_aiCmdTeamNextStrike[2] > clampThresh) {
        const float delta     = g_aiCmdTeamNextStrike[2] - g_aiCmdTeamNextStrike[1];
        const float maxDelta  = std::max(15.0f, std::min(44.0f, globalWaitSec * 0.65f));
        const float keptDelta = std::max(-maxDelta, std::min(maxDelta, delta));
        if (g_aiCmdTeamNextStrike[1] > clampThresh && g_aiCmdTeamNextStrike[2] > clampThresh) {
            if (keptDelta >= 0.0f) {
                g_aiCmdTeamNextStrike[1] = worldTime + globalWaitSec;
                g_aiCmdTeamNextStrike[2] = g_aiCmdTeamNextStrike[1] + keptDelta;
            } else {
                g_aiCmdTeamNextStrike[2] = worldTime + globalWaitSec;
                g_aiCmdTeamNextStrike[1] = g_aiCmdTeamNextStrike[2] - keptDelta;
            }
        } else if (g_aiCmdTeamNextStrike[1] > clampThresh) {
            float tNew = worldTime + globalWaitSec;
            if (std::fabs(tNew - g_aiCmdTeamNextStrike[2]) < 15.0f) {
                tNew = std::min(clampThresh - 1.0f, g_aiCmdTeamNextStrike[2] + std::max(15.0f, std::fabs(keptDelta)));
            }
            g_aiCmdTeamNextStrike[1] = tNew;
        } else {
            float tNew = worldTime + globalWaitSec;
            if (std::fabs(tNew - g_aiCmdTeamNextStrike[1]) < 15.0f) {
                tNew = std::min(clampThresh - 1.0f, g_aiCmdTeamNextStrike[1] + std::max(15.0f, std::fabs(keptDelta)));
            }
            g_aiCmdTeamNextStrike[2] = tNew;
        }
    }

    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    void** gsVtbl = *reinterpret_cast<void***>(thisGS);
    auto fnGetServerTime = reinterpret_cast<FnFloat1>(gsVtbl[0x630 / sizeof(void*)]);
    float serverTime = fnGetServerTime ? fnGetServerTime(thisGS) : worldTime;
    if (!std::isfinite(serverTime) || serverTime <= 0.0f) serverTime = worldTime;

    void* psData  = *reinterpret_cast<void**>(gs + 0x238);
    int32_t psNum = *reinterpret_cast<int32_t*>(gs + 0x240);
    void* psCls   = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    void* charCls = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
    void* spcCls  = g_fnSPCStaticClass ? g_fnSPCStaticClass() : nullptr;
    if (!psData || psNum <= 0 || psNum > 16384 || !psCls || !charCls) return;

    struct UnitPt {
        void*   pawn;
        float   x, y, z;
        float   vx, vy;
        uint8_t team;
        bool    isHuman;
    };
    std::vector<UnitPt> units;
    units.reserve(static_cast<size_t>(psNum));

    bool  humanIsCmd[3]   = { false, false, false };
    void* humanCmdPC[3]   = { nullptr, nullptr, nullptr };
    void* botOwnerCtrl[3] = { nullptr, nullptr, nullptr };

    auto** players = reinterpret_cast<void**>(psData);
    for (int32_t i = 0; i < psNum; ++i) {
        void* ps = players[i];
        if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, psCls)) continue;
        auto* psb = reinterpret_cast<uint8_t*>(ps);
        const uint8_t team = *(psb + 0x4B4);
        if (team != 1 && team != 2) continue;
        const bool isBot = ((*(psb + 0x22A)) & 0x08u) != 0;
        const uint8_t role = *(psb + 0x4B5);

        if (!isBot && role == 13 /* EPlayerRole::ArmyCommander */) {
            humanIsCmd[team] = true;
            void* owner = *reinterpret_cast<void**>(psb + 0xE0);
            if (owner && spcCls && IsA_Fast(owner, spcCls)) humanCmdPC[team] = owner;
        }
        if (isBot && !botOwnerCtrl[team]) {
            void* ctrl  = *reinterpret_cast<void**>(psb + 0xE0);
            void* stats = *reinterpret_cast<void**>(psb + 0x448); // required by Activate -> 0x00BBA610!
            if (ctrl && stats && *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(ctrl) + 0x228) == ps) {
                botOwnerCtrl[team] = ctrl;
            }
        }

        if (!aiCmdActive) continue;
        void* pawn = *reinterpret_cast<void**>(psb + 0x280);
        if (!pawn || !IsSafeUObjectLive(pawn) || !IsA_Fast(pawn, charCls)) continue;
        auto* pb = reinterpret_cast<uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2) continue; // Alive only
        void* root = *reinterpret_cast<void**>(pb + 0x130);
        if (!root || !IsSafeUObjectLive(root)) continue;
        const float* loc = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(root) + 0x1D0);
        if (!std::isfinite(loc[0]) || !std::isfinite(loc[1]) || !std::isfinite(loc[2])) continue;
        if (std::fabs(loc[0]) > 3e5f || std::fabs(loc[1]) > 3e5f) continue;

        // Read instantaneous CharacterMovementComponent Velocity (+0xC4), clamped <= 550 cm/s
        float instVx = 0.0f, instVy = 0.0f;
        void* moveComp = *reinterpret_cast<void* const*>(pb + 0x288);
        if (IsSafeUObjectLive(moveComp)) {
            const float* mv = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(moveComp) + 0xC4);
            if (std::isfinite(mv[0]) && std::isfinite(mv[1])) {
                instVx = mv[0];
                instVy = mv[1];
                const float ispd = std::hypot(instVx, instVy);
                if (ispd > 550.0f) {
                    const float s = 550.0f / ispd;
                    instVx *= s;
                    instVy *= s;
                }
            }
        }

        // Track 1.5-2.5s smoothed displacement velocity per pawn (clamped <= 550 cm/s)
        float smoothVx = instVx, smoothVy = instVy;
        auto vit = g_aiCmdVelHist.find(pawn);
        if (vit == g_aiCmdVelHist.end()) {
            AiCmdVelHist h{};
            h.anchorX      = loc[0];
            h.anchorY      = loc[1];
            h.anchorTime   = worldTime;
            h.vx           = instVx;
            h.vy           = instVy;
            h.lastSeenTime = worldTime;
            h.hasDisp      = false;
            g_aiCmdVelHist.emplace(pawn, h);
        } else {
            AiCmdVelHist& h = vit->second;
            h.lastSeenTime = worldTime;
            const float dt = worldTime - h.anchorTime;
            if (dt >= 0.4f && dt <= 6.0f) {
                const float dvx  = (loc[0] - h.anchorX) / dt;
                const float dvy  = (loc[1] - h.anchorY) / dt;
                const float dspd = std::hypot(dvx, dvy);
                if (dspd > 900.0f) {
                    // Teleport / respawn address reuse -> reset anchor
                    h.anchorX    = loc[0];
                    h.anchorY    = loc[1];
                    h.anchorTime = worldTime;
                    h.vx         = instVx;
                    h.vy         = instVy;
                    h.hasDisp    = false;
                } else if (dt >= 1.5f || !h.hasDisp) {
                    float cdvx = dvx, cdvy = dvy;
                    if (dspd > 550.0f) {
                        const float s = 550.0f / dspd;
                        cdvx *= s;
                        cdvy *= s;
                    }
                    if (h.hasDisp) {
                        h.vx = h.vx * 0.40f + cdvx * 0.60f;
                        h.vy = h.vy * 0.40f + cdvy * 0.60f;
                    } else {
                        h.vx = cdvx;
                        h.vy = cdvy;
                        h.hasDisp = (dt >= 1.2f);
                    }
                    if (dt >= 1.8f) {
                        h.anchorX    = loc[0];
                        h.anchorY    = loc[1];
                        h.anchorTime = worldTime;
                    }
                }
            } else if (dt > 6.0f || dt < 0.0f) {
                h.anchorX    = loc[0];
                h.anchorY    = loc[1];
                h.anchorTime = worldTime;
                h.vx         = instVx;
                h.vy         = instVy;
                h.hasDisp    = false;
            }
            if (h.hasDisp) {
                smoothVx = h.vx * 0.75f + instVx * 0.25f;
                smoothVy = h.vy * 0.75f + instVy * 0.25f;
            } else {
                smoothVx = h.vx * 0.50f + instVx * 0.50f;
                smoothVy = h.vy * 0.50f + instVy * 0.50f;
            }
            const float spd = std::hypot(smoothVx, smoothVy);
            if (spd > 550.0f) {
                const float s = 550.0f / spd;
                smoothVx *= s;
                smoothVy *= s;
            }
        }
        units.push_back({ pawn, loc[0], loc[1], loc[2], smoothVx, smoothVy, team, !isBot });
    }

    // Prune stale velocity-history entries so dead pawns are never retained
    for (auto it = g_aiCmdVelHist.begin(); it != g_aiCmdVelHist.end(); ) {
        if ((worldTime - it->second.lastSeenTime) > 10.0f || it->second.lastSeenTime > worldTime + 2.0f) {
            it = g_aiCmdVelHist.erase(it);
        } else {
            ++it;
        }
    }

    const float* inv2D = reinterpret_cast<const float*>(g_gameBase + ResolveRva(kRva_InvalidPlacementPos2D));
    const float* inv3D = reinterpret_cast<const float*>(g_gameBase + ResolveRva(kRva_InvalidWorldPos3D));

    // Pre-pass: track ActivationCounter (+0x338) on BOTH teams' offensive abilities so Human Commander
    // strike orders immediately broadcast AirStrikeNotice to friendly AI infantry & update peer pacing!
    for (uint8_t scanTeam = 1; scanTeam <= 2; ++scanTeam) {
        void*   sAbData = *reinterpret_cast<void**>(gs + (scanTeam == 1 ? 0x670 : 0x680));
        int32_t sAbNum  = *reinterpret_cast<int32_t*>(gs + (scanTeam == 1 ? 0x678 : 0x688));
        if (!sAbData || sAbNum <= 0 || sAbNum > 128) continue;
        auto** sAbList = reinterpret_cast<void**>(sAbData);
        for (int32_t i = 0; i < sAbNum; ++i) {
            void* ab = sAbList[i];
            if (!ab || !IsSafeUObjectLive(ab)) continue;
            const AiStrikeKind kind = ClassifyAiOffensiveStrike(ab, nullptr, 0);
            if (kind == AiStrikeKind::None) continue;
            const auto* p = reinterpret_cast<const uint8_t*>(ab);
            const uint8_t curAct = *(p + 0x338);
            auto it = g_aiCmdSeenActCnt.find(ab);
            if (it == g_aiCmdSeenActCnt.end()) {
                g_aiCmdSeenActCnt.emplace(ab, curAct);
                continue;
            }
            if (it->second != curAct) {
                it->second = curAct;
                if (humanIsCmd[scanTeam]) {
                    const uint8_t* placeData = *reinterpret_cast<const uint8_t* const*>(p + 0x360);
                    const int32_t  placeNum  = *reinterpret_cast<const int32_t*>(p + 0x368);
                    if (placeData && placeNum > 0 && placeNum <= 64) {
                        float px = *reinterpret_cast<const float*>(placeData + 0x00);
                        float py = *reinterpret_cast<const float*>(placeData + 0x04);
                        const uint8_t rot = *(placeData + 0x08);
                        bool posValid = !(px == inv2D[0] && py == inv2D[1]) &&
                                        std::isfinite(px) && std::isfinite(py) &&
                                        std::fabs(px) <= 3e5f && std::fabs(py) <= 3e5f;
                        if (!posValid) {
                            const float ix = *reinterpret_cast<const float*>(placeData + 0x0C);
                            const float iy = *reinterpret_cast<const float*>(placeData + 0x10);
                            if (!(ix == inv3D[0] && iy == inv3D[1]) &&
                                std::isfinite(ix) && std::isfinite(iy) &&
                                std::fabs(ix) <= 3e5f && std::fabs(iy) <= 3e5f) {
                                px = ix;
                                py = iy;
                                posValid = true;
                            }
                        }
                        if (posValid) {
                            BombRunTemplate hTmpl{};
                            const BombRunTemplate* pHTmpl = (kind == AiStrikeKind::BombingRun && ExtractBombingRunFootprint(ab, hTmpl))
                                ? &hTmpl : nullptr;
                            NotifyAirStrike(scanTeam, kind, px, py, rot, worldTime, pHTmpl);
                            g_aiCmdLastFiredAt[scanTeam][static_cast<int>(kind)] = worldTime;
                            LogMsg("HumanCommander strike detected: team=%u kind=%s pos=(%.0f,%.0f) yaw=%udeg",
                                scanTeam, AiStrikeKindName(kind), px, py, static_cast<unsigned>(rot & 7u) * 45u);
                        }
                    }
                }
            }
        }
    }

    if (!aiCmdActive) return;

    // Alternate which team is evaluated first each cycle so neither team has permanent priority bias
    g_aiCmdEvalTurn ^= 1u;
    const uint8_t teamOrder[2] = {
        static_cast<uint8_t>(g_aiCmdEvalTurn ? 2 : 1),
        static_cast<uint8_t>(g_aiCmdEvalTurn ? 1 : 2)
    };

    for (int ti = 0; ti < 2; ++ti) {
        const uint8_t team = teamOrder[ti];
        // Zombie Mod: zombie team NEVER uses any AI Commander skills (bombing, precision, strafe, artillery)
        if (g_cfgZombieTeam == static_cast<int>(team)) continue;
        void*   abData = *reinterpret_cast<void**>(gs + (team == 1 ? 0x670 : 0x680));
        int32_t abNum  = *reinterpret_cast<int32_t*>(gs + (team == 1 ? 0x678 : 0x688));
        if (!abData || abNum <= 0 || abNum > 128) continue;
        auto** abList = reinterpret_cast<void**>(abData);

        // Human took Commander on this team -> immediately yield ALL authority & hand ownership back cleanly!
        if (humanIsCmd[team]) {
            if (!g_aiCmdHumanWasCmd[team]) {
                g_aiCmdHumanWasCmd[team] = true;
                for (int k = 1; k <= 4; ++k) {
                    g_aiCmdArmedAt[team][k]        = -1.0f;
                    g_aiCmdPeerDeferUntil[team][k] = 0.0f;
                }
                for (int32_t i = 0; i < abNum; ++i) {
                    void* ab = abList[i];
                    if (!ab) continue;
                    auto* p = reinterpret_cast<uint8_t*>(ab);
                    *(p + 0x359) &= static_cast<uint8_t>(~0x02u); // ensure bIsBeingPlaced is cleared
                    if (humanCmdPC[team]) {
                        void* curOwn = *reinterpret_cast<void**>(p + 0xE0);
                        if (!curOwn || (spcCls && !IsA_Fast(curOwn, spcCls))) {
                            *reinterpret_cast<void**>(p + 0xE0) = humanCmdPC[team];
                        }
                    }
                }
                LogMsg("AICommander: human took Commander on team=%u -> yielded full control to player", team);
            }
            continue;
        }
        if (g_aiCmdHumanWasCmd[team]) {
            g_aiCmdHumanWasCmd[team] = false;
            g_aiCmdTeamNextStrike[team] = std::max(g_aiCmdTeamNextStrike[team], worldTime + 20.0f);
            for (int k = 1; k <= 4; ++k) {
                g_aiCmdArmedAt[team][k]        = -1.0f;
                g_aiCmdPeerDeferUntil[team][k] = 0.0f;
            }
            LogMsg("AICommander: human left Commander on team=%u -> AI Director resuming in 20s", team);
        }

        // One-time diagnostic inventory of offensive strikes available on this map & faction
        if (!g_aiCmdCatalogLogged[team]) {
            int nonNull = 0;
            for (int32_t i = 0; i < abNum; ++i) {
                if (abList[i] != nullptr) ++nonNull;
            }
            if (nonNull == 0) continue; // Ability array not yet populated or being torn down
            g_aiCmdCatalogLogged[team] = true;
            int found = 0;
            char nm[128] = {};
            for (int32_t i = 0; i < abNum; ++i) {
                AiStrikeKind k = ClassifyAiOffensiveStrike(abList[i], nm, sizeof(nm));
                if (k != AiStrikeKind::None) {
                    ++found;
                    LogMsg("AICommander catalog: team=%u kind=%s name=%s vanillaCd=%.0fs",
                        team, AiStrikeKindName(k), nm, GetAiVanillaCooldownSec(abList[i], k));
                } else if (abList[i]) {
                    // Surface any potentially offensive faction strike (e.g. Soviet Katyusha / British barrage) missed by classifier
                    char objNm[128] = {};
                    ReadUObjectNameSafe(abList[i], objNm, sizeof(objNm));
                    const char* chk = nm[0] ? nm : objNm;
                    const bool looksOff = StrContainsCI_Local(chk, "katyusha") || StrContainsCI_Local(chk, "bomb") ||
                                          StrContainsCI_Local(chk, "straf") || StrContainsCI_Local(chk, "strike") ||
                                          StrContainsCI_Local(chk, "artillery") || StrContainsCI_Local(chk, "barrage") ||
                                          StrContainsCI_Local(chk, "rocket") || StrContainsCI_Local(chk, "dive");
                    const bool looksBlk = StrContainsCI_Local(chk, "smoke") || StrContainsCI_Local(chk, "supply") ||
                                          StrContainsCI_Local(chk, "airhead") || StrContainsCI_Local(chk, "ammo") ||
                                          StrContainsCI_Local(chk, "recon") || StrContainsCI_Local(chk, "vehicle");
                    if (looksOff && !looksBlk) {
                        LogMsg("AICommander catalog unclassified: team=%u idx=%d cls=%s obj=%s",
                            team, i, nm[0] ? nm : "?", objNm[0] ? objNm : "?");
                    }
                }
            }
            if (found == 0) {
                LogMsg("AICommander catalog: team=%u found 0 offensive strikes (abNum=%d)", team, abNum);
                char rawBuf[560];
                int32_t chunkStart = 0;
                while (chunkStart < abNum) {
                    size_t pos = 0;
                    rawBuf[0] = '\0';
                    int32_t i = chunkStart;
                    for (; i < abNum; ++i) {
                        char rawCls[128] = {};
                        char rawObj[128] = {};
                        if (abList[i]) {
                            void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(abList[i]) + 0x10);
                            if (cls) ReadUObjectNameSafe(cls, rawCls, sizeof(rawCls));
                            ReadUObjectNameSafe(abList[i], rawObj, sizeof(rawObj));
                        }
                        const char* disp = rawCls[0] ? rawCls : (rawObj[0] ? rawObj : "<null>");
                        const size_t need = std::strlen(disp) + 3;
                        if (pos > 0 && pos + need >= sizeof(rawBuf)) break;
                        pos += static_cast<size_t>(std::snprintf(rawBuf + pos, sizeof(rawBuf) - pos,
                            "%s%s", pos > 0 ? ", " : "", disp));
                    }
                    LogMsg("AICommander catalog raw: team=%u [%d..%d] %s",
                        team, chunkStart, (i > chunkStart ? i - 1 : chunkStart), rawBuf);
                    chunkStart = (i > chunkStart) ? i : (chunkStart + 1);
                }
            }
        }

        if (worldTime < g_aiCmdTeamNextStrike[team]) continue;
        if (!botOwnerCtrl[team]) continue;

        const HLLAI::CommanderFireIntent intent = HLLAI::GetCommanderFireIntent(team);

        // Collect currently off-cooldown offensive strikes allowed by solo.ini category toggles
        struct StrikeCand {
            void*        ab;
            AiStrikeKind kind;
            float        effCd;
            bool         patienceExpired;
            int          priorityRank;
            char         name[128];
        };
        StrikeCand rawReady[8];
        int nRawReady = 0;
        bool kindOffCooldown[5] = { false, false, false, false, false };

        for (int32_t i = 0; i < abNum && nRawReady < 8; ++i) {
            void* ab = abList[i];
            if (!ab) continue;
            char nm[128] = {};
            const AiStrikeKind kind = ClassifyAiOffensiveStrike(ab, nm, sizeof(nm));
            if (kind == AiStrikeKind::None) continue;
            if (!IsAiStrikeKindAllowed(kind)) continue;
            auto* p = reinterpret_cast<uint8_t*>(ab);
            // Skip if ability is currently mid-flight / active (ActivationCounter != DeactivationCounter)
            if (*(p + 0x338) != *(p + 0x339)) continue;
            // Respect engine's own active cooldown as well
            const float engCd   = *reinterpret_cast<const float*>(p + 0x240);
            const float lastUse = *reinterpret_cast<const float*>(p + 0x33C);
            if (lastUse > 0.1f && (serverTime - lastUse) < engCd + 1.0f) continue;
            // Respect per-category override cooldown (or frequency-scaled vanilla cooldown)
            const float effCd = GetAiEffectiveCooldownSec(ab, kind, freqScale);
            auto rit = g_aiCmdNextReadyAt.find(ab);
            if (rit != g_aiCmdNextReadyAt.end()) {
                if (rit->second > worldTime + effCd) rit->second = worldTime + effCd;
                if (worldTime < rit->second) continue;
            }

            kindOffCooldown[static_cast<int>(kind)] = true;
            StrikeCand& sc = rawReady[nRawReady++];
            sc.ab              = ab;
            sc.kind            = kind;
            sc.effCd           = effCd;
            sc.patienceExpired = false;
            sc.priorityRank    = static_cast<int>(kind);
            std::snprintf(sc.name, sizeof(sc.name), "%s", nm);
        }

        // Update Armed Reaction Delay & Patience timestamps per strike kind
        for (int k = 1; k <= 4; ++k) {
            if (!kindOffCooldown[k]) {
                g_aiCmdArmedAt[team][k]     = -1.0f;
                g_aiCmdArmedDelay[team][k]  = 0.0f;
                g_aiCmdPatienceSec[team][k] = 0.0f;
            } else if (g_aiCmdArmedAt[team][k] < 0.0f) {
                g_aiCmdArmedAt[team][k]     = worldTime;
                g_aiCmdArmedDelay[team][k]  = (intent.urgency >= 0.80f)
                    ? AiCmdRandRange(1.0f, 4.0f)
                    : (AiCmdRandRange(8.0f, 35.0f) / sqrtFreq);
                g_aiCmdPatienceSec[team][k] = AiCmdRandRange(40.0f, 75.0f) / freqScale;
            } else if (intent.urgency >= 0.80f && g_aiCmdArmedDelay[team][k] > 4.0f) {
                g_aiCmdArmedDelay[team][k]  = AiCmdRandRange(1.0f, 4.0f);
            }
        }
        if (nRawReady == 0) continue;

        // Filter armed candidates & dynamically prioritize according to Director FireIntent
        StrikeCand ready[8];
        int nReady = 0;
        for (int i = 0; i < nRawReady; ++i) {
            StrikeCand sc = rawReady[i];
            const int kIdx = static_cast<int>(sc.kind);
            const float armedElapsed = worldTime - g_aiCmdArmedAt[team][kIdx];
            if (armedElapsed < g_aiCmdArmedDelay[team][kIdx]) continue;
            sc.patienceExpired = (armedElapsed >= g_aiCmdPatienceSec[team][kIdx]);

            if (intent.kind == HLLAI::FireIntentKind::None) {
                if (!sc.patienceExpired) continue;
                sc.priorityRank = kIdx;
            } else {
                const uint8_t kU8 = static_cast<uint8_t>(sc.kind);
                if (intent.preferredStrike != 0 && kU8 == intent.preferredStrike) {
                    sc.priorityRank = 0;
                } else if (intent.fallbackStrike != 0 && kU8 == intent.fallbackStrike) {
                    sc.priorityRank = 1;
                } else {
                    if (!sc.patienceExpired && intent.urgency < 0.65f) continue;
                    sc.priorityRank = 10 + kIdx;
                }
            }
            ready[nReady++] = sc;
        }
        if (nReady == 0) continue;

        std::sort(ready, ready + nReady, [](const StrikeCand& a, const StrikeCand& b) {
            if (a.priorityRank != b.priorityRank) return a.priorityRank < b.priorityRank;
            return static_cast<uint8_t>(a.kind) < static_cast<uint8_t>(b.kind);
        });

        const uint8_t enemyTeam = (team == 1) ? 2 : 1;

        // Inspect opposing team's ability array for currently active in-flight strikes (soft peer pacing)
        bool oppActiveKind[5] = { false, false, false, false, false };
        {
            void*   oppAbData = *reinterpret_cast<void**>(gs + (enemyTeam == 1 ? 0x670 : 0x680));
            int32_t oppAbNum  = *reinterpret_cast<int32_t*>(gs + (enemyTeam == 1 ? 0x678 : 0x688));
            if (oppAbData && oppAbNum > 0 && oppAbNum <= 128) {
                auto** oppAbList = reinterpret_cast<void**>(oppAbData);
                for (int32_t i = 0; i < oppAbNum; ++i) {
                    void* oab = oppAbList[i];
                    if (!oab) continue;
                    const AiStrikeKind ok = ClassifyAiOffensiveStrike(oab, nullptr, 0);
                    if (ok == AiStrikeKind::None) continue;
                    const auto* op = reinterpret_cast<const uint8_t*>(oab);
                    if (*(op + 0x338) != *(op + 0x339)) {
                        oppActiveKind[static_cast<int>(ok)] = true;
                    }
                }
            }
        }
        const float peerRecentSec = 25.0f / sqrtFreq;

        float objPt[3] = {};
        const bool hasObj = HLLAI::GetTeamObjectivePoint(team, objPt);
        float escPt[3] = {};
        const bool hasEsc = HLLAI::GetTeamEscortPoint(team, escPt);

        const bool hasFocus = intent.hasFocus &&
            std::isfinite(intent.focusPos[0]) && std::isfinite(intent.focusPos[1]) &&
            std::fabs(intent.focusPos[0]) <= 3e5f && std::fabs(intent.focusPos[1]) <= 3e5f;
        const float focusRad = (std::isfinite(intent.focusRadiusCm) && intent.focusRadiusCm > 500.0f)
            ? intent.focusRadiusCm : 8000.0f;

        // Query active enemy garrisons as fixed high-value strike magnets & pinned-zone anchors
        float enemyGarrRaw[16][2] = {};
        int nEnemyGarrRaw = HLLAI::GetActiveEnemyGarrisons(team, enemyGarrRaw, 16);
        if (nEnemyGarrRaw < 0) nEnemyGarrRaw = 0;
        if (nEnemyGarrRaw > 16) nEnemyGarrRaw = 16;
        float enemyGarrXY[16][2] = {};
        int nEnemyGarr = 0;
        for (int gi = 0; gi < nEnemyGarrRaw; ++gi) {
            if (std::isfinite(enemyGarrRaw[gi][0]) && std::isfinite(enemyGarrRaw[gi][1]) &&
                std::fabs(enemyGarrRaw[gi][0]) <= 3e5f && std::fabs(enemyGarrRaw[gi][1]) <= 3e5f) {
                enemyGarrXY[nEnemyGarr][0] = enemyGarrRaw[gi][0];
                enemyGarrXY[nEnemyGarr][1] = enemyGarrRaw[gi][1];
                ++nEnemyGarr;
            }
        }

        struct StrikePickMetrics {
            int   predEnemies     = 0;
            int   exactEnemies    = 0;
            int   cdoBombs        = 0;
            int   pinnedEnemies   = 0;
            int   garrHits        = 0;
            float avgLeadM        = 0.0f;
            float winWeight       = 0.0f;
            int   axisIdx         = 0;
            bool  qualityRejected = false;
        };

        struct PredMotionUnit {
            float x, y;
            float vx, vy;
            float bx, by;
            float effSpd;
            float weight;
            float maxTravelCm;
            int   count;
            bool  isPinned;
            bool  isGarr;
            bool  isTank;
            bool  isInfantry;
        };
        struct PredTarget {
            float x, y;
            float weight;
            int   count;
            float leadCm;
            bool  isPinned;
            bool  isGarr;
            bool  isInfantry;
        };
        struct RectFriend {
            float x, y;
            float vx, vy;
            bool  isHuman;
        };

        auto predictUnitPosAt = [](const PredMotionUnit& u, float tSec, float& outX, float& outY) -> float {
            if (!u.isInfantry || u.effSpd <= 0.1f || tSec <= 0.0f) {
                outX = u.x;
                outY = u.y;
                return 0.0f;
            }
            const float travel = std::min(u.maxTravelCm, u.effSpd * tSec);
            outX = u.x + u.bx * travel;
            outY = u.y + u.by * travel;
            return travel;
        };

        auto buildMotionModels = [&](std::vector<PredMotionUnit>& outUnits,
                                     std::vector<RectFriend>& outFriendlies,
                                     bool& outHasDomAdv, float& outAdvDirX, float& outAdvDirY) {
            outUnits.clear();
            outFriendlies.clear();
            outHasDomAdv = false;
            outAdvDirX = 0.0f;
            outAdvDirY = 0.0f;

            outFriendlies.reserve(units.size());
            for (const auto& u : units) {
                if (u.team == team) {
                    outFriendlies.push_back({ u.x, u.y, u.vx, u.vy, u.isHuman });
                }
            }

            const bool hasRef = hasFocus || hasObj;
            const float refX  = hasFocus ? intent.focusPos[0] : (hasObj ? objPt[0] : 0.0f);
            const float refY  = hasFocus ? intent.focusPos[1] : (hasObj ? objPt[1] : 0.0f);

            outUnits.reserve(units.size() + static_cast<size_t>(nEnemyGarr) + 4);
            float advSumX = 0.0f, advSumY = 0.0f;

            for (const auto& u : units) {
                if (u.team != enemyTeam) continue;
                const float spd = std::hypot(u.vx, u.vy);

                float nearFriendly = 1e9f;
                for (const auto& f : outFriendlies) {
                    const float df = std::hypot(u.x - f.x, u.y - f.y);
                    if (df < nearFriendly) nearFriendly = df;
                }
                float nearEnemyGarr = 1e9f;
                for (int gi = 0; gi < nEnemyGarr; ++gi) {
                    const float dg = std::hypot(u.x - enemyGarrXY[gi][0], u.y - enemyGarrXY[gi][1]);
                    if (dg < nearEnemyGarr) nearEnemyGarr = dg;
                }

                // Tightened isPinned rule (Item 6): ONLY truly stationary/pinned troops!
                const bool isPinned = (spd < 45.0f) ||
                                      (nearFriendly <= 3500.0f && spd < 100.0f) ||
                                      (nearEnemyGarr <= 1800.0f && spd < 90.0f);

                PredMotionUnit pm{};
                pm.x          = u.x;
                pm.y          = u.y;
                pm.vx         = u.vx;
                pm.vy         = u.vy;
                pm.count      = 1;
                pm.isPinned   = isPinned;
                pm.isGarr     = false;
                pm.isTank     = false;
                pm.isInfantry = true;

                if (isPinned) {
                    const float invSpd = (spd > 1.0f) ? (1.0f / spd) : 0.0f;
                    pm.bx          = u.vx * invSpd;
                    pm.by          = u.vy * invSpd;
                    pm.effSpd      = spd * 0.15f;
                    pm.maxTravelCm = 1200.0f;
                    pm.weight      = 1.50f;
                } else {
                    const float invSpd = 1.0f / std::max(1.0f, spd);
                    const float vdx = u.vx * invSpd;
                    const float vdy = u.vy * invSpd;
                    float bx = vdx, by = vdy;
                    if (hasRef) {
                        const float odx = refX - u.x;
                        const float ody = refY - u.y;
                        const float od  = std::hypot(odx, ody);
                        if (od > 100.0f) {
                            bx = 0.70f * vdx + 0.30f * (odx / od);
                            by = 0.70f * vdy + 0.30f * (ody / od);
                            const float bm = std::hypot(bx, by);
                            if (bm > 0.05f) {
                                bx /= bm;
                                by /= bm;
                            } else {
                                bx = vdx;
                                by = vdy;
                            }
                        }
                    }
                    pm.bx = bx;
                    pm.by = by;

                    const float alpha = std::max(0.0f, std::min(1.0f, (spd - 45.0f) / 55.0f));
                    pm.effSpd = std::min(460.0f, spd * (0.35f + 0.50f * alpha));
                    pm.weight = 1.50f - 0.35f * alpha; // 1.50 -> 1.15

                    float maxTrav = 10000.0f;
                    // Clamp travel at strongpoint rim so advancing attackers converge ON the point instead of overshooting!
                    if (hasRef) {
                        const float toRefX = refX - u.x;
                        const float toRefY = refY - u.y;
                        const float dRef   = std::hypot(toRefX, toRefY);
                        const float along  = toRefX * bx + toRefY * by;
                        if (dRef <= 3500.0f) {
                            maxTrav = std::min(maxTrav, 3000.0f);
                        } else if (along > 0.25f * dRef) {
                            maxTrav = std::min(maxTrav, std::max(2500.0f, along + 1500.0f));
                        }
                    }
                    pm.maxTravelCm = maxTrav;

                    if (spd >= 60.0f) {
                        advSumX += bx * spd;
                        advSumY += by * spd;
                    }
                }
                outUnits.push_back(pm);
            }

            const float advMag = std::hypot(advSumX, advSumY);
            if (advMag > 60.0f) {
                outHasDomAdv = true;
                outAdvDirX   = advSumX / advMag;
                outAdvDirY   = advSumY / advMag;
            }

            // High-value fixed targets: Active Enemy Garrisons
            for (int gi = 0; gi < nEnemyGarr; ++gi) {
                PredMotionUnit g{};
                g.x          = enemyGarrXY[gi][0];
                g.y          = enemyGarrXY[gi][1];
                g.weight     = 2.4f;
                g.count      = 1;
                g.isPinned   = true;
                g.isGarr     = true;
                g.isTank     = false;
                g.isInfantry = false;
                outUnits.push_back(g);
            }
        };

        auto buildPredictedTargets = [&](AiStrikeKind kind,
                                         std::vector<PredTarget>& outTargets,
                                         std::vector<RectFriend>& outFriendlies,
                                         bool& outHasDomAdv, float& outAdvDirX, float& outAdvDirY) {
            outTargets.clear();
            std::vector<PredMotionUnit> motionUnits;
            buildMotionModels(motionUnits, outFriendlies, outHasDomAdv, outAdvDirX, outAdvDirY);

            float tEff = 18.0f;
            switch (kind) {
                case AiStrikeKind::BombingRun:       tEff = 20.0f; break;
                case AiStrikeKind::ArtilleryBarrage: tEff = 16.0f; break;
                case AiStrikeKind::StrafingRun:      tEff = 7.0f;  break;
                case AiStrikeKind::PrecisionStrike:
                default:                             tEff = 10.0f; break;
            }

            const bool hasRef = hasFocus || hasObj;
            const float refX  = hasFocus ? intent.focusPos[0] : (hasObj ? objPt[0] : 0.0f);
            const float refY  = hasFocus ? intent.focusPos[1] : (hasObj ? objPt[1] : 0.0f);

            outTargets.reserve(motionUnits.size() + 4);
            float rimSumX = 0.0f, rimSumY = 0.0f;
            int   rimCnt  = 0;
            for (const auto& pm : motionUnits) {
                float px = pm.x, py = pm.y;
                const float leadCm = predictUnitPosAt(pm, tEff, px, py);
                if (pm.isInfantry && hasRef && std::hypot(pm.x - refX, pm.y - refY) <= 11000.0f) {
                    rimSumX += px;
                    rimSumY += py;
                    ++rimCnt;
                }
                outTargets.push_back({ px, py, pm.weight, pm.count, leadCm, pm.isPinned, pm.isGarr, pm.isInfantry });
            }
            if (hasRef && rimCnt >= 3) {
                outTargets.push_back({ rimSumX / static_cast<float>(rimCnt), rimSumY / static_cast<float>(rimCnt),
                                       1.6f, 0, 0.0f, true, false, false });
            }
        };

        // Compute best strike target:
        //   - BombingRun: Two-stage 8-direction (rotIdx=0..7) exact CDO rolling-carpet optimizer
        //     evaluating every bomb (lx_k, ly_k) at its exact impact time t_k = tPlane + delayMid_k.
        //   - StrafingRun: Full 8-direction (rotIdx=0..7) rolling-strip optimizer.
        //   - PrecisionStrike / ArtilleryBarrage: enemy tank priority + predictive cluster & garrison optimizer.
        auto pickTarget = [&](void* ab, AiStrikeKind kind, bool patienceExpired, float& outX, float& outY, uint8_t& outRotIdx,
                              int& outEnemies, int& outFriendlies, bool& outUsedRect,
                              StrikePickMetrics& outMetrics, BombRunTemplate& outBombTmpl) -> bool {
            outUsedRect  = false;
            outMetrics   = StrikePickMetrics{};
            outBombTmpl  = BombRunTemplate{};
            const int eagerDelta = (g_cfgAiCmdFreq >= 150) ? -1 : ((g_cfgAiCmdFreq <= 60) ? 1 : 0);
            const int minEnemies = std::max(2, ((kind == AiStrikeKind::StrafingRun) ? 3 : 4) + eagerDelta);

            if (kind == AiStrikeKind::BombingRun) {
                if (!ExtractBombingRunFootprint(ab, outBombTmpl) || outBombTmpl.bombs.empty()) return false;

                const float ffPenalty        = intent.allowDangerClose ? 10.0f : 18.0f;
                const bool  applyQualityGate = !patienceExpired && intent.urgency < 0.85f;
                const float minQualityWeight = static_cast<float>(minEnemies) * 1.15f;

                std::vector<PredMotionUnit> motionUnits;
                std::vector<RectFriend>     friendlies;
                bool  hasDomAdv = false;
                float advDirX = 0.0f, advDirY = 0.0f;
                buildMotionModels(motionUnits, friendlies, hasDomAdv, advDirX, advDirY);

                // Include live enemy combat tank near focusPos/objPt as high-value stationary target
                if (hasFocus || hasObj) {
                    void* enemyTank = nullptr;
                    float tankAim[3] = {};
                    float tankDist = 0.0f;
                    bool gotTank = false;
                    if (hasFocus) {
                        gotTank = HLLTank::QueryEnemyTankForAT(team, intent.focusPos, 0.0f, 35000.0f, &enemyTank, tankAim, &tankDist) && enemyTank != nullptr;
                    }
                    if (!gotTank && hasObj) {
                        gotTank = HLLTank::QueryEnemyTankForAT(team, objPt, 0.0f, 35000.0f, &enemyTank, tankAim, &tankDist) && enemyTank != nullptr;
                    }
                    if (gotTank) {
                        PredMotionUnit tk{};
                        tk.x          = tankAim[0];
                        tk.y          = tankAim[1];
                        tk.weight     = 3.5f;
                        tk.count      = 1;
                        tk.isPinned   = true;
                        tk.isGarr     = false;
                        tk.isTank     = true;
                        tk.isInfantry = false;
                        motionUnits.push_back(tk);
                    }
                }

                int totalTargetCount = 0;
                for (const auto& u : motionUnits) totalTargetCount += u.count;
                if (totalTargetCount < minEnemies) return false;

                const size_t nBombs   = outBombTmpl.bombs.size();
                const size_t nEnemies = motionUnits.size();
                const float  tMid     = outBombTmpl.tPlane + outBombTmpl.avgDelay;

                // Midpoint predicted enemy coordinates for Stage 1 coarse sliding-window search
                struct MidPt { float x, y, weight; int count; };
                std::vector<MidPt> midPts;
                midPts.reserve(nEnemies);
                for (const auto& u : motionUnits) {
                    float mx = u.x, my = u.y;
                    predictUnitPosAt(u, tMid, mx, my);
                    midPts.push_back({ mx, my, u.weight, u.count });
                }

                // Stage 1: Coarse candidate placement centers (tx, ty) across ALL 8 directed rotations (rotIdx = 0..7)
                struct PlaceCand {
                    float   tx, ty;
                    uint8_t rotIdx;
                    float   coarseScore;
                };
                std::vector<PlaceCand> allCands;
                allCands.reserve(96);

                struct ProjMid { float u, v, weight; int count; };
                struct ProjFr  { float u, v; bool isHuman; };
                std::vector<ProjMid> pMid;
                std::vector<ProjFr>  pFr;
                std::vector<float>   candV;
                std::vector<ProjMid> stripE;
                std::vector<ProjFr>  stripF;
                pMid.reserve(nEnemies);
                pFr.reserve(friendlies.size());

                // Pre-identify top 2 dense enemy infantry clusters at tMid as extra Stage 1 anchors
                float clusterAnchors[2][2] = {};
                int   nClusterAnchors = 0;
                {
                    float bestC1 = -1.0f, bestC2 = -1.0f;
                    for (size_t i = 0; i < nEnemies; ++i) {
                        if (!motionUnits[i].isInfantry) continue;
                        float cw = 0.0f, sx = 0.0f, sy = 0.0f;
                        for (size_t j = 0; j < nEnemies; ++j) {
                            const float dx = midPts[j].x - midPts[i].x;
                            const float dy = midPts[j].y - midPts[i].y;
                            if (dx * dx + dy * dy <= 4500.0f * 4500.0f) {
                                cw += midPts[j].weight;
                                sx += midPts[j].x * midPts[j].weight;
                                sy += midPts[j].y * midPts[j].weight;
                            }
                        }
                        if (cw <= 0.1f) continue;
                        const float cx = sx / cw, cy = sy / cw;
                        if (cw > bestC1) {
                            if (bestC1 > 0.0f && std::hypot(cx - clusterAnchors[0][0], cy - clusterAnchors[0][1]) > 4500.0f) {
                                bestC2 = bestC1;
                                clusterAnchors[1][0] = clusterAnchors[0][0];
                                clusterAnchors[1][1] = clusterAnchors[0][1];
                                nClusterAnchors = 2;
                            }
                            bestC1 = cw;
                            clusterAnchors[0][0] = cx;
                            clusterAnchors[0][1] = cy;
                            if (nClusterAnchors < 1) nClusterAnchors = 1;
                        } else if (cw > bestC2 &&
                                   std::hypot(cx - clusterAnchors[0][0], cy - clusterAnchors[0][1]) > 4500.0f) {
                            bestC2 = cw;
                            clusterAnchors[1][0] = cx;
                            clusterAnchors[1][1] = cy;
                            nClusterAnchors = 2;
                        }
                    }
                }

                const float twoLen    = 2.0f * outBombTmpl.halfLen;
                const float twoWidth  = 2.0f * outBombTmpl.halfWidth;
                const float ffCoarseL = outBombTmpl.halfLen + 800.0f;
                const float ffCoarseW = outBombTmpl.halfWidth + 800.0f;

                for (uint8_t rotIdx = 0; rotIdx < 8u; ++rotIdx) {
                    const float yawRad = static_cast<float>(rotIdx) * 0.7853981633974483f;
                    const float c = std::cos(yawRad), s = std::sin(yawRad);
                    // World principal axis of the CDO bomb carpet at rotIdx * 45 deg
                    const float fx = outBombTmpl.pux * c - outBombTmpl.puy * s;
                    const float fy = outBombTmpl.pux * s + outBombTmpl.puy * c;
                    const float rx = -fy, ry = fx;
                    // World centroid offset relative to Ability placement origin (tx, ty)
                    const float rotCx = outBombTmpl.cxLoc * c - outBombTmpl.cyLoc * s;
                    const float rotCy = outBombTmpl.cxLoc * s + outBombTmpl.cyLoc * c;

                    std::vector<PlaceCand> dirCands;
                    dirCands.reserve(20);

                    auto pushCarpetCand = [&](float carpetX, float carpetY, float coarseSc) {
                        const float candTx = carpetX - rotCx;
                        const float candTy = carpetY - rotCy;
                        for (auto& ex : dirCands) {
                            const float dx = ex.tx - candTx;
                            const float dy = ex.ty - candTy;
                            if (dx * dx + dy * dy <= 1400.0f * 1400.0f) {
                                if (coarseSc > ex.coarseScore) {
                                    ex.tx          = candTx;
                                    ex.ty          = candTy;
                                    ex.coarseScore = coarseSc;
                                }
                                return;
                            }
                        }
                        dirCands.push_back({ candTx, candTy, rotIdx, coarseSc });
                    };

                    pMid.clear();
                    for (const auto& mp : midPts) {
                        pMid.push_back({ mp.x * fx + mp.y * fy, mp.x * rx + mp.y * ry, mp.weight, mp.count });
                    }
                    pFr.clear();
                    for (const auto& fr : friendlies) {
                        pFr.push_back({ fr.x * fx + fr.y * fy, fr.x * rx + fr.y * ry, fr.isHuman });
                    }

                    candV.clear();
                    candV.reserve(pMid.size() * 4);
                    for (size_t i = 0; i < pMid.size(); ++i) {
                        candV.push_back(pMid[i].v);
                        for (size_t j = i + 1; j < pMid.size(); ++j) {
                            if (std::fabs(pMid[i].v - pMid[j].v) <= twoWidth) {
                                candV.push_back(0.5f * (pMid[i].v + pMid[j].v));
                            }
                        }
                    }
                    std::sort(candV.begin(), candV.end());
                    size_t uniq = 0;
                    for (size_t i = 0; i < candV.size(); ++i) {
                        if (uniq == 0 || (candV[i] - candV[uniq - 1]) > 180.0f) {
                            candV[uniq++] = candV[i];
                        }
                    }
                    candV.resize(uniq);

                    for (float cv : candV) {
                        stripE.clear();
                        int stripCnt = 0;
                        for (const auto& pm : pMid) {
                            if (std::fabs(pm.v - cv) <= outBombTmpl.halfWidth) {
                                stripE.push_back(pm);
                                stripCnt += pm.count;
                            }
                        }
                        if (stripCnt < std::max(2, minEnemies - 1)) continue;
                        stripF.clear();
                        for (const auto& pf : pFr) {
                            if (std::fabs(pf.v - cv) <= ffCoarseW) stripF.push_back(pf);
                        }
                        std::sort(stripE.begin(), stripE.end(), [](const ProjMid& a, const ProjMid& b) {
                            return a.u < b.u;
                        });
                        size_t left = 0;
                        float winW = 0.0f;
                        int   winC = 0;
                        for (size_t right = 0; right < stripE.size(); ++right) {
                            winW += stripE[right].weight;
                            winC += stripE[right].count;
                            while (left < right && (stripE[right].u - stripE[left].u) > twoLen) {
                                winW -= stripE[left].weight;
                                winC -= stripE[left].count;
                                ++left;
                            }
                            if (winC < std::max(2, minEnemies - 1)) continue;
                            const float cu = 0.5f * (stripE[left].u + stripE[right].u);
                            float vMin = stripE[left].v, vMax = stripE[left].v;
                            for (size_t k = left + 1; k <= right; ++k) {
                                if (stripE[k].v < vMin) vMin = stripE[k].v;
                                if (stripE[k].v > vMax) vMax = stripE[k].v;
                            }
                            const float cvTight = 0.5f * (vMin + vMax);
                            // Soft friendly-aware coarse score so human-clear shifted strips outrank overlapping ones
                            float coarseSc = winW * 12.0f;
                            for (const auto& pf : stripF) {
                                if (std::fabs(pf.u - cu) <= ffCoarseL && std::fabs(pf.v - cvTight) <= ffCoarseW) {
                                    coarseSc -= pf.isHuman ? 250.0f : ffPenalty;
                                }
                            }
                            const float carpetX = cu * fx + cvTight * rx;
                            const float carpetY = cu * fy + cvTight * ry;
                            pushCarpetCand(carpetX, carpetY, coarseSc);
                        }
                    }

                    // Keep Top-6 sliding-window candidates per direction, plus key tactical anchors
                    std::sort(dirCands.begin(), dirCands.end(), [](const PlaceCand& a, const PlaceCand& b) {
                        return a.coarseScore > b.coarseScore;
                    });
                    if (dirCands.size() > 6) dirCands.resize(6);

                    // Anchor candidates: dense enemy clusters, enemy garrisons, enemy tank, focusPos, objPt
                    for (int ci = 0; ci < nClusterAnchors; ++ci) {
                        pushCarpetCand(clusterAnchors[ci][0], clusterAnchors[ci][1], 1.0f);
                    }
                    for (const auto& u : motionUnits) {
                        if (u.isGarr || u.isTank) {
                            pushCarpetCand(u.x, u.y, u.weight);
                        }
                    }
                    if (hasFocus) pushCarpetCand(intent.focusPos[0], intent.focusPos[1], 1.0f);
                    if (hasObj)   pushCarpetCand(objPt[0], objPt[1], 1.0f);

                    for (const auto& dc : dirCands) allCands.push_back(dc);
                }

                if (allCands.empty()) return false;

                // Stage 2: Precompute exact per-bomb-time enemy & friendly-human positions (independent of rotIdx/tx/ty!)
                struct PredXYLead { float x, y, leadCm; };
                std::vector<PredXYLead> enemyAtBomb(nBombs * nEnemies);
                for (size_t k = 0; k < nBombs; ++k) {
                    const float tk = outBombTmpl.tPlane + outBombTmpl.bombs[k].delayMid;
                    for (size_t e = 0; e < nEnemies; ++e) {
                        PredXYLead& dst = enemyAtBomb[k * nEnemies + e];
                        dst.leadCm = predictUnitPosAt(motionUnits[e], tk, dst.x, dst.y);
                    }
                }

                std::vector<size_t> humanIdx;
                std::vector<size_t> friendAiIdx;
                humanIdx.reserve(2);
                friendAiIdx.reserve(friendlies.size());
                for (size_t fi = 0; fi < friendlies.size(); ++fi) {
                    if (friendlies[fi].isHuman) humanIdx.push_back(fi);
                    else friendAiIdx.push_back(fi);
                }
                const size_t nHumans = humanIdx.size();
                struct XY { float x, y; };
                std::vector<XY> humanAtBomb(nBombs * nHumans);
                for (size_t k = 0; k < nBombs; ++k) {
                    const float tk = outBombTmpl.tPlane + outBombTmpl.bombs[k].delayMid;
                    for (size_t hi = 0; hi < nHumans; ++hi) {
                        const RectFriend& fh = friendlies[humanIdx[hi]];
                        float dx = fh.vx * tk * 0.5f;
                        float dy = fh.vy * tk * 0.5f;
                        const float d = std::hypot(dx, dy);
                        if (d > 3000.0f) {
                            const float sc = 3000.0f / d;
                            dx *= sc;
                            dy *= sc;
                        }
                        humanAtBomb[k * nHumans + hi] = { fh.x + dx, fh.y + dy };
                    }
                }

                constexpr float kHumanSafeSq  = 3000.0f * 3000.0f;
                constexpr float kFriendAiSq   = 2800.0f * 2800.0f;
                constexpr float kBombLethalSq = 2200.0f * 2200.0f;
                constexpr float kObjNearSq    = 3500.0f * 3500.0f;

                std::vector<XY> worldBombs(nBombs);
                float   bestScore     = -1e9f;
                float   bestTx        = 0.0f, bestTy = 0.0f;
                uint8_t bestRotIdx    = 0;
                int     bestE         = 0, bestF = 0;
                int     bestPinned    = 0, bestGarr = 0;
                float   bestAvgLeadM  = 0.0f;
                float   bestWinWeight = 0.0f;
                bool    sawSubQuality = false;

                for (const auto& cand : allCands) {
                    const float yawRad = static_cast<float>(cand.rotIdx) * 0.7853981633974483f;
                    const float c = std::cos(yawRad), s = std::sin(yawRad);

                    for (size_t k = 0; k < nBombs; ++k) {
                        const auto& b = outBombTmpl.bombs[k];
                        worldBombs[k] = {
                            cand.tx + (b.lx * c - b.ly * s),
                            cand.ty + (b.lx * s + b.ly * c)
                        };
                    }

                    // 1. Hard friendly-human safety check (0 tolerance within 3000cm of ANY bomb, current OR predicted!)
                    bool humanHit = false;
                    for (size_t hi = 0; hi < nHumans && !humanHit; ++hi) {
                        const RectFriend& fh = friendlies[humanIdx[hi]];
                        for (size_t k = 0; k < nBombs; ++k) {
                            const float dx0 = fh.x - worldBombs[k].x;
                            const float dy0 = fh.y - worldBombs[k].y;
                            if (dx0 * dx0 + dy0 * dy0 <= kHumanSafeSq) {
                                humanHit = true;
                                break;
                            }
                            const XY& hp = humanAtBomb[k * nHumans + hi];
                            const float dx1 = hp.x - worldBombs[k].x;
                            const float dy1 = hp.y - worldBombs[k].y;
                            if (dx1 * dx1 + dy1 * dy1 <= kHumanSafeSq) {
                                humanHit = true;
                                break;
                            }
                        }
                    }
                    if (humanHit) continue;

                    // 2. Count deduplicated friendly AI within 2800cm of ANY bomb
                    int fCnt = 0;
                    for (size_t fi : friendAiIdx) {
                        const RectFriend& fa = friendlies[fi];
                        for (size_t k = 0; k < nBombs; ++k) {
                            const float dx = fa.x - worldBombs[k].x;
                            const float dy = fa.y - worldBombs[k].y;
                            if (dx * dx + dy * dy <= kFriendAiSq) {
                                ++fCnt;
                                break;
                            }
                        }
                    }

                    // 3. Count deduplicated enemies (infantry at P(t_k), garrisons, tanks) within 2200cm of >= 1 bomb
                    int   exactE    = 0;
                    int   pinnedCnt = 0;
                    int   garrCnt   = 0;
                    int   infCnt    = 0;
                    float sumW      = 0.0f;
                    float leadSumCm = 0.0f;

                    for (size_t e = 0; e < nEnemies; ++e) {
                        const PredMotionUnit& u = motionUnits[e];
                        if (u.count <= 0) continue;
                        bool  covered   = false;
                        float bestDist2 = 1e18f;
                        float hitLeadCm = 0.0f;
                        for (size_t k = 0; k < nBombs; ++k) {
                            const PredXYLead& ep = enemyAtBomb[k * nEnemies + e];
                            const float dx = ep.x - worldBombs[k].x;
                            const float dy = ep.y - worldBombs[k].y;
                            const float d2 = dx * dx + dy * dy;
                            if (d2 <= kBombLethalSq) {
                                covered = true;
                                if (d2 < bestDist2) {
                                    bestDist2 = d2;
                                    hitLeadCm = ep.leadCm;
                                }
                            }
                        }
                        if (covered) {
                            exactE += u.count;
                            sumW   += u.weight;
                            if (u.isGarr) ++garrCnt;
                            if (u.isInfantry) {
                                ++infCnt;
                                leadSumCm += hitLeadCm;
                                if (u.isPinned) ++pinnedCnt;
                            }
                        }
                    }

                    if (exactE < minEnemies) continue;
                    const bool ffBlocked = intent.allowDangerClose
                        ? (fCnt > 4 && exactE < fCnt * 2 + 2)
                        : (fCnt > 2 && exactE < fCnt * 3 + 3);
                    if (ffBlocked) continue;
                    if (applyQualityGate && sumW < minQualityWeight) {
                        sawSubQuality = true;
                        continue;
                    }

                    // 4. Objective, focus, and advance-corridor bonuses
                    float objBonus = 0.0f;
                    if (hasObj) {
                        for (size_t k = 0; k < nBombs; ++k) {
                            const float dx = objPt[0] - worldBombs[k].x;
                            const float dy = objPt[1] - worldBombs[k].y;
                            if (dx * dx + dy * dy <= kObjNearSq) {
                                objBonus = 12.0f;
                                break;
                            }
                        }
                    }
                    float focusBonus = 0.0f;
                    if (hasFocus) {
                        bool hitFocus = false;
                        for (size_t k = 0; k < nBombs; ++k) {
                            const float dx = intent.focusPos[0] - worldBombs[k].x;
                            const float dy = intent.focusPos[1] - worldBombs[k].y;
                            if (dx * dx + dy * dy <= kObjNearSq) {
                                hitFocus = true;
                                break;
                            }
                        }
                        if (hitFocus) {
                            focusBonus = 18.0f;
                        } else {
                            const float carpetX = cand.tx + (outBombTmpl.cxLoc * c - outBombTmpl.cyLoc * s);
                            const float carpetY = cand.ty + (outBombTmpl.cxLoc * s + outBombTmpl.cyLoc * c);
                            if (std::hypot(carpetX - intent.focusPos[0], carpetY - intent.focusPos[1]) <= focusRad) {
                                focusBonus = 10.0f;
                            }
                        }
                    }

                    const float fx = outBombTmpl.pux * c - outBombTmpl.puy * s;
                    const float fy = outBombTmpl.pux * s + outBombTmpl.puy * c;
                    const bool corridorAligned = hasDomAdv && (std::fabs(fx * advDirX + fy * advDirY) >= 0.88295f);

                    float score = sumW * 12.0f - static_cast<float>(fCnt) * ffPenalty + objBonus + focusBonus;
                    if (corridorAligned && score > 0.0f) score *= 1.15f;

                    if (score > bestScore) {
                        bestScore     = score;
                        bestTx        = cand.tx;
                        bestTy        = cand.ty;
                        bestRotIdx    = cand.rotIdx;
                        bestE         = exactE;
                        bestF         = fCnt;
                        bestPinned    = pinnedCnt;
                        bestGarr      = garrCnt;
                        bestAvgLeadM  = (infCnt > 0) ? (leadSumCm / (static_cast<float>(infCnt) * 100.0f)) : 0.0f;
                        bestWinWeight = sumW;
                    }
                }

                if (bestScore < 0.0f) {
                    if (sawSubQuality) outMetrics.qualityRejected = true;
                    return false;
                }

                outX                     = bestTx;
                outY                     = bestTy;
                outRotIdx                = static_cast<uint8_t>(bestRotIdx & 7u);
                outEnemies               = bestE;
                outFriendlies            = bestF;
                outUsedRect              = true;
                outMetrics.predEnemies   = bestE;
                outMetrics.exactEnemies  = bestE;
                outMetrics.cdoBombs      = static_cast<int>(nBombs);
                outMetrics.pinnedEnemies = bestPinned;
                outMetrics.garrHits      = bestGarr;
                outMetrics.avgLeadM      = bestAvgLeadM;
                outMetrics.winWeight     = bestWinWeight;
                outMetrics.axisIdx       = static_cast<int>(bestRotIdx);
                return true;
            }

            if (kind == AiStrikeKind::StrafingRun) {
                const float halfLen     = 7500.0f;
                const float halfWidth   = 1000.0f;
                const float ffHalfLen   = 8500.0f;
                const float ffHalfWidth = 1800.0f;
                const float twoLen      = 2.0f * halfLen;
                const float twoWidth    = 2.0f * halfWidth;
                const float ffPenalty   = intent.allowDangerClose ? 10.0f : 18.0f;

                struct ProjTarget {
                    float u, v, weight;
                    int   count;
                    float leadCm;
                    bool  isPinned;
                    bool  isGarr;
                    bool  isInfantry;
                };
                struct ProjFriend { float u, v; bool isHuman; };

                std::vector<PredTarget> rectTargets;
                std::vector<RectFriend> rectFriendlies;
                bool  hasDomAdv = false;
                float advDirX = 0.0f, advDirY = 0.0f;
                buildPredictedTargets(kind, rectTargets, rectFriendlies, hasDomAdv, advDirX, advDirY);

                float bestScore     = -1e9f;
                int   bestRot       = 0;
                float bestCu        = 0.0f, bestCv = 0.0f;
                int   bestE         = 0, bestF = 0;
                int   bestPinned    = 0, bestGarr = 0;
                float bestAvgLeadM  = 0.0f;
                float bestWinWeight = 0.0f;

                int totalTargetCount = 0;
                for (const auto& rt : rectTargets) totalTargetCount += rt.count;

                if (totalTargetCount >= minEnemies) {
                    std::vector<ProjTarget> pTargets;
                    std::vector<ProjFriend> pFriends;
                    std::vector<float>      candV;
                    std::vector<ProjTarget> stripE;
                    std::vector<ProjFriend> stripF;
                    pTargets.reserve(rectTargets.size());
                    pFriends.reserve(rectFriendlies.size());

                    // Evaluate all 8 directed headings (rotIdx = 0..7, 0..315 deg)
                    for (int rotIdx = 0; rotIdx < 8; ++rotIdx) {
                        const float rad = static_cast<float>(rotIdx) * 0.7853981633974483f;
                        const float fx  = std::cos(rad), fy = std::sin(rad);
                        const float rx  = -fy, ry = fx;
                        const bool  corridorAligned = hasDomAdv && (std::fabs(fx * advDirX + fy * advDirY) >= 0.88295f);

                        pTargets.clear();
                        for (const auto& t : rectTargets) {
                            pTargets.push_back({ t.x * fx + t.y * fy, t.x * rx + t.y * ry, t.weight, t.count,
                                                 t.leadCm, t.isPinned, t.isGarr, t.isInfantry });
                        }
                        pFriends.clear();
                        for (const auto& f : rectFriendlies) {
                            pFriends.push_back({ f.x * fx + f.y * fy, f.x * rx + f.y * ry, f.isHuman });
                        }
                        const float objU   = hasObj ? (objPt[0] * fx + objPt[1] * fy) : 0.0f;
                        const float objV   = hasObj ? (objPt[0] * rx + objPt[1] * ry) : 0.0f;
                        const float focusU = hasFocus ? (intent.focusPos[0] * fx + intent.focusPos[1] * fy) : 0.0f;
                        const float focusV = hasFocus ? (intent.focusPos[0] * rx + intent.focusPos[1] * ry) : 0.0f;

                        candV.clear();
                        candV.reserve(pTargets.size() * 4);
                        for (size_t i = 0; i < pTargets.size(); ++i) {
                            candV.push_back(pTargets[i].v);
                            for (size_t j = i + 1; j < pTargets.size(); ++j) {
                                if (std::fabs(pTargets[i].v - pTargets[j].v) <= twoWidth) {
                                    candV.push_back(0.5f * (pTargets[i].v + pTargets[j].v));
                                }
                            }
                        }
                        std::sort(candV.begin(), candV.end());
                        size_t uniq = 0;
                        for (size_t i = 0; i < candV.size(); ++i) {
                            if (uniq == 0 || (candV[i] - candV[uniq - 1]) > 150.0f) {
                                candV[uniq++] = candV[i];
                            }
                        }
                        candV.resize(uniq);

                        for (float cv : candV) {
                            stripE.clear();
                            int stripCnt = 0;
                            for (const auto& pt : pTargets) {
                                if (std::fabs(pt.v - cv) <= halfWidth) {
                                    stripE.push_back(pt);
                                    stripCnt += pt.count;
                                }
                            }
                            if (stripCnt < minEnemies) continue;

                            stripF.clear();
                            for (const auto& pf : pFriends) {
                                if (std::fabs(pf.v - cv) <= ffHalfWidth) stripF.push_back(pf);
                            }
                            std::sort(stripE.begin(), stripE.end(), [](const ProjTarget& a, const ProjTarget& b) {
                                return a.u < b.u;
                            });

                            size_t left = 0;
                            float winWeight = 0.0f;
                            int   winCount  = 0;
                            for (size_t right = 0; right < stripE.size(); ++right) {
                                winWeight += stripE[right].weight;
                                winCount  += stripE[right].count;
                                while (left < right && (stripE[right].u - stripE[left].u) > twoLen) {
                                    winWeight -= stripE[left].weight;
                                    winCount  -= stripE[left].count;
                                    ++left;
                                }
                                if (winCount < minEnemies) continue;

                                const float cu = 0.5f * (stripE[left].u + stripE[right].u);
                                int  fCnt     = 0;
                                bool humanHit = false;
                                for (const auto& pf : stripF) {
                                    if (std::fabs(pf.u - cu) <= ffHalfLen) {
                                        if (pf.isHuman) { humanHit = true; break; }
                                        ++fCnt;
                                    }
                                }
                                if (humanHit) continue;
                                const bool ffBlocked = intent.allowDangerClose
                                    ? (fCnt > 4 && winCount < fCnt * 2 + 2)
                                    : (fCnt > 2 && winCount < fCnt * 3 + 3);
                                if (ffBlocked) continue;

                                float vMin = stripE[left].v, vMax = stripE[left].v;
                                for (size_t k = left + 1; k <= right; ++k) {
                                    if (stripE[k].v < vMin) vMin = stripE[k].v;
                                    if (stripE[k].v > vMax) vMax = stripE[k].v;
                                }
                                const float cvTight = 0.5f * (vMin + vMax);

                                int  fTight     = 0;
                                bool humanTight = false;
                                for (const auto& pf : pFriends) {
                                    if (std::fabs(pf.u - cu) <= ffHalfLen && std::fabs(pf.v - cvTight) <= ffHalfWidth) {
                                        if (pf.isHuman) { humanTight = true; break; }
                                        ++fTight;
                                    }
                                }
                                if (humanTight) continue;
                                const bool ffTightBlocked = intent.allowDangerClose
                                    ? (fTight > 4 && winCount < fTight * 2 + 2)
                                    : (fTight > 2 && winCount < fTight * 3 + 3);
                                if (ffTightBlocked) continue;

                                const float objBonus = (hasObj && std::fabs(objU - cu) <= halfLen && std::fabs(objV - cvTight) <= halfWidth) ? 12.0f : 0.0f;
                                float focusBonus = 0.0f;
                                if (hasFocus) {
                                    const float du = std::fabs(focusU - cu);
                                    const float dv = std::fabs(focusV - cvTight);
                                    if (du <= halfLen && dv <= halfWidth) focusBonus = 18.0f;
                                    else if (std::hypot(du, dv) <= focusRad) focusBonus = 10.0f;
                                }
                                // Slight preference for strafing away from own backline/escort into enemy depth
                                const float wx = cu * fx + cvTight * rx;
                                const float wy = cu * fy + cvTight * ry;
                                float dirBonus = 0.0f;
                                if (hasEsc && ((wx - escPt[0]) * fx + (wy - escPt[1]) * fy) > 0.0f) {
                                    dirBonus = 1.5f;
                                }
                                float sc = winWeight * 12.0f - static_cast<float>(fTight) * ffPenalty + objBonus + focusBonus + dirBonus;
                                if (corridorAligned && sc > 0.0f) sc *= 1.15f;
                                if (sc > bestScore) {
                                    int   wPinned = 0, wGarr = 0, wInf = 0;
                                    float wLeadCm = 0.0f;
                                    for (size_t k = left; k <= right; ++k) {
                                        if (stripE[k].isGarr) ++wGarr;
                                        if (stripE[k].isInfantry) {
                                            ++wInf;
                                            wLeadCm += stripE[k].leadCm;
                                            if (stripE[k].isPinned) ++wPinned;
                                        }
                                    }
                                    bestScore     = sc;
                                    bestRot       = rotIdx;
                                    bestCu        = cu;
                                    bestCv        = cvTight;
                                    bestE         = winCount;
                                    bestF         = fTight;
                                    bestPinned    = wPinned;
                                    bestGarr      = wGarr;
                                    bestAvgLeadM  = (wInf > 0) ? (wLeadCm / (static_cast<float>(wInf) * 100.0f)) : 0.0f;
                                    bestWinWeight = winWeight;
                                }
                            }
                        }
                    }
                }

                // Fallback: test all 8 directed headings centered on focusPos / objPt
                if (bestScore < 0.0f && (hasFocus || hasObj)) {
                    const int minObjE = std::max(2, 3 + eagerDelta);
                    auto tryCenterFallback = [&](float cx, float cy) {
                        for (int rotIdx = 0; rotIdx < 8; ++rotIdx) {
                            const float rad = static_cast<float>(rotIdx) * 0.7853981633974483f;
                            const float fx  = std::cos(rad), fy = std::sin(rad);
                            const float rx  = -fy, ry = fx;
                            const bool  corridorAligned = hasDomAdv && (std::fabs(fx * advDirX + fy * advDirY) >= 0.88295f);
                            const float cU  = cx * fx + cy * fy;
                            const float cV  = cx * rx + cy * ry;

                            int   eCnt = 0, fCnt = 0, pinnedCnt = 0, garrCnt = 0, infCnt = 0;
                            float eW   = 0.0f, leadSumCm = 0.0f;
                            bool  humanHit = false;
                            for (const auto& f : rectFriendlies) {
                                const float fu = f.x * fx + f.y * fy;
                                const float fv = f.x * rx + f.y * ry;
                                if (std::fabs(fu - cU) <= ffHalfLen && std::fabs(fv - cV) <= ffHalfWidth) {
                                    if (f.isHuman) { humanHit = true; break; }
                                    ++fCnt;
                                }
                            }
                            if (humanHit) continue;
                            for (const auto& t : rectTargets) {
                                const float tu = t.x * fx + t.y * fy;
                                const float tv = t.x * rx + t.y * ry;
                                if (std::fabs(tu - cU) <= halfLen && std::fabs(tv - cV) <= halfWidth) {
                                    eCnt += t.count;
                                    eW   += t.weight;
                                    if (t.isGarr) ++garrCnt;
                                    if (t.isInfantry) {
                                        ++infCnt;
                                        leadSumCm += t.leadCm;
                                        if (t.isPinned) ++pinnedCnt;
                                    }
                                }
                            }
                            const bool ffFbBlocked = intent.allowDangerClose
                                ? (fCnt > 4 && eCnt < fCnt * 2 + 2)
                                : (fCnt > 2 && eCnt < fCnt * 3 + 3);
                            if (eCnt < minObjE || ffFbBlocked) continue;
                            float fbFocusBonus = 0.0f;
                            if (hasFocus) {
                                const float fU = intent.focusPos[0] * fx + intent.focusPos[1] * fy;
                                const float fV = intent.focusPos[0] * rx + intent.focusPos[1] * ry;
                                const float du = std::fabs(fU - cU);
                                const float dv = std::fabs(fV - cV);
                                if (du <= halfLen && dv <= halfWidth) fbFocusBonus = 18.0f;
                                else if (std::hypot(du, dv) <= focusRad) fbFocusBonus = 10.0f;
                            }
                            const float dirBonus = (hasEsc && ((cx - escPt[0]) * fx + (cy - escPt[1]) * fy) > 0.0f) ? 1.5f : 0.0f;
                            float sc = eW * 10.0f - static_cast<float>(fCnt) * ffPenalty + fbFocusBonus + dirBonus;
                            if (corridorAligned && sc > 0.0f) sc *= 1.15f;
                            if (sc > bestScore) {
                                bestScore     = sc;
                                bestRot       = rotIdx;
                                bestCu        = cU;
                                bestCv        = cV;
                                bestE         = eCnt;
                                bestF         = fCnt;
                                bestPinned    = pinnedCnt;
                                bestGarr      = garrCnt;
                                bestAvgLeadM  = (infCnt > 0) ? (leadSumCm / (static_cast<float>(infCnt) * 100.0f)) : 0.0f;
                                bestWinWeight = eW;
                            }
                        }
                    };
                    if (hasFocus) tryCenterFallback(intent.focusPos[0], intent.focusPos[1]);
                    if (hasObj && (!hasFocus || std::hypot(objPt[0] - intent.focusPos[0], objPt[1] - intent.focusPos[1]) > 500.0f)) {
                        tryCenterFallback(objPt[0], objPt[1]);
                    }
                }

                if (bestScore < 0.0f) return false;

                const float bestRad = static_cast<float>(bestRot) * 0.7853981633974483f;
                const float fx      = std::cos(bestRad), fy = std::sin(bestRad);
                const float rx      = -fy, ry = fx;
                outX                     = bestCu * fx + bestCv * rx;
                outY                     = bestCu * fy + bestCv * ry;
                outRotIdx                = static_cast<uint8_t>(bestRot & 7);
                outEnemies               = bestE;
                outFriendlies            = bestF;
                outUsedRect              = true;
                outMetrics.predEnemies   = bestE;
                outMetrics.exactEnemies  = bestE;
                outMetrics.pinnedEnemies = bestPinned;
                outMetrics.garrHits      = bestGarr;
                outMetrics.avgLeadM      = bestAvgLeadM;
                outMetrics.winWeight     = bestWinWeight;
                outMetrics.axisIdx       = bestRot;
                return true;
            }

            const float clusterRad = (kind == AiStrikeKind::PrecisionStrike) ? 2200.0f : 3400.0f;
            const float ffRad      = (kind == AiStrikeKind::PrecisionStrike) ? 2000.0f : 3000.0f;
            const float ffPen      = intent.allowDangerClose ? 9.0f : 14.0f;

            float bestScore     = -1e9f;
            float bestX         = 0.0f, bestY = 0.0f;
            int   bestE         = 0, bestF = 0;
            int   bestPinned    = 0, bestGarr = 0;
            float bestAvgLeadM  = 0.0f;
            float bestWinWeight = 0.0f;

            // Precision Strike priority #1: live enemy combat tank near focusPos (or objPt)!
            if (kind == AiStrikeKind::PrecisionStrike && (hasFocus || hasObj)) {
                void* enemyTank = nullptr;
                float tankAim[3] = {};
                float tankDist = 0.0f;
                bool foundTank = false;
                if (hasFocus) {
                    foundTank = HLLTank::QueryEnemyTankForAT(team, intent.focusPos, 0.0f, 35000.0f, &enemyTank, tankAim, &tankDist) && enemyTank != nullptr;
                }
                if (!foundTank && hasObj) {
                    foundTank = HLLTank::QueryEnemyTankForAT(team, objPt, 0.0f, 35000.0f, &enemyTank, tankAim, &tankDist) && enemyTank != nullptr;
                }
                if (foundTank) {
                    int fNear = 0, eNear = 1;
                    bool fHumanNear = false;
                    for (const auto& u : units) {
                        const float d = std::hypot(u.x - tankAim[0], u.y - tankAim[1]);
                        if (u.team == team && d <= ffRad) {
                            if (u.isHuman) fHumanNear = true;
                            ++fNear;
                        } else if (u.team == enemyTeam && d <= clusterRad) {
                            ++eNear;
                        }
                    }
                    const int maxFriendlyTank = intent.allowDangerClose ? 2 : 1;
                    if (!fHumanNear && fNear <= maxFriendlyTank) {
                        bestScore     = 100.0f + static_cast<float>(eNear) * 5.0f;
                        bestX         = tankAim[0]; bestY = tankAim[1];
                        bestE         = eNear;      bestF = fNear;
                        bestPinned    = eNear;
                        bestWinWeight = 3.5f + static_cast<float>(eNear);
                    }
                }
            }

            // Hold PrecisionStrike for enemy tanks until patienceSec expires!
            if (kind == AiStrikeKind::PrecisionStrike && bestScore < 0.0f && !patienceExpired) {
                return false;
            }

            std::vector<PredTarget> predTargets;
            std::vector<RectFriend> predFriends;
            bool  unusedAdv = false;
            float unusedDx = 0.0f, unusedDy = 0.0f;
            if (bestScore < 0.0f) {
                buildPredictedTargets(kind, predTargets, predFriends, unusedAdv, unusedDx, unusedDy);
            }

            // Scan predicted enemy clusters & active enemy garrison magnets
            if (bestScore < 0.0f) {
                for (const auto& seed : predTargets) {
                    if (seed.count <= 0) continue;
                    int   eCnt = 0, fCnt = 0, pinnedCnt = 0, garrCnt = 0, infCnt = 0;
                    bool  fHuman = false;
                    float sumW = 0.0f, sumWX = 0.0f, sumWY = 0.0f, leadSumCm = 0.0f;
                    for (const auto& f : predFriends) {
                        if (std::hypot(f.x - seed.x, f.y - seed.y) <= ffRad) {
                            if (f.isHuman) { fHuman = true; break; }
                            ++fCnt;
                        }
                    }
                    if (fHuman) continue;
                    for (const auto& t : predTargets) {
                        if (std::hypot(t.x - seed.x, t.y - seed.y) <= clusterRad) {
                            eCnt  += t.count;
                            sumW  += t.weight;
                            sumWX += t.x * t.weight;
                            sumWY += t.y * t.weight;
                            if (t.isGarr) ++garrCnt;
                            if (t.isInfantry) {
                                ++infCnt;
                                leadSumCm += t.leadCm;
                                if (t.isPinned) ++pinnedCnt;
                            }
                        }
                    }
                    if (eCnt < minEnemies || sumW <= 0.01f) continue;
                    const bool ffBlocked = intent.allowDangerClose
                        ? (fCnt > 4 && eCnt < fCnt * 2 + 2)
                        : (fCnt > 2 && eCnt < fCnt * 2 + 2);
                    if (ffBlocked) continue;
                    const float cx = sumWX / sumW;
                    const float cy = sumWY / sumW;
                    // Re-verify friendly safety around weighted centroid
                    int fCent = 0;
                    bool fHumanCent = false;
                    for (const auto& f : predFriends) {
                        if (std::hypot(f.x - cx, f.y - cy) <= ffRad) {
                            if (f.isHuman) { fHumanCent = true; break; }
                            ++fCent;
                        }
                    }
                    if (fHumanCent) continue;
                    const bool ffCentBlocked = intent.allowDangerClose
                        ? (fCent > 4 && eCnt < fCent * 2 + 2)
                        : (fCent > 2 && eCnt < fCent * 2 + 2);
                    if (ffCentBlocked) continue;

                    float sc = sumW * 10.0f - static_cast<float>(fCent) * ffPen;
                    if (hasObj && std::hypot(cx - objPt[0], cy - objPt[1]) <= 6000.0f) sc += 12.0f;
                    if (hasFocus) {
                        const float df = std::hypot(cx - intent.focusPos[0], cy - intent.focusPos[1]);
                        if (df <= clusterRad) sc += 18.0f;
                        else if (df <= focusRad) sc += 10.0f;
                    }
                    if (sc > bestScore) {
                        bestScore     = sc;
                        bestX         = cx;
                        bestY         = cy;
                        bestE         = eCnt;
                        bestF         = fCent;
                        bestPinned    = pinnedCnt;
                        bestGarr      = garrCnt;
                        bestAvgLeadM  = (infCnt > 0) ? (leadSumCm / (static_cast<float>(infCnt) * 100.0f)) : 0.0f;
                        bestWinWeight = sumW;
                    }
                }
            }

            // Fallback: Director focusPos / active Strongpoint if enemy garrison/defenders hold it
            if (bestScore < 0.0f && (hasFocus || hasObj)) {
                auto tryPtFallback = [&](float px, float py) {
                    int   eCnt = 0, fCnt = 0, pinnedCnt = 0, garrCnt = 0, infCnt = 0;
                    bool  fHuman = false;
                    float sumW = 0.0f, sumWX = 0.0f, sumWY = 0.0f, leadSumCm = 0.0f;
                    for (const auto& f : predFriends) {
                        if (std::hypot(f.x - px, f.y - py) <= 2600.0f) {
                            if (f.isHuman) { fHuman = true; break; }
                            ++fCnt;
                        }
                    }
                    if (fHuman) return;
                    for (const auto& t : predTargets) {
                        if (std::hypot(t.x - px, t.y - py) <= 4500.0f) {
                            eCnt  += t.count;
                            sumW  += t.weight;
                            sumWX += t.x * t.weight;
                            sumWY += t.y * t.weight;
                            if (t.isGarr) ++garrCnt;
                            if (t.isInfantry) {
                                ++infCnt;
                                leadSumCm += t.leadCm;
                                if (t.isPinned) ++pinnedCnt;
                            }
                        }
                    }
                    const bool ffFbBlocked = intent.allowDangerClose
                        ? (fCnt > 4 && eCnt < fCnt * 2 + 2)
                        : (fCnt > 2 && eCnt < fCnt * 2 + 2);
                    if (eCnt >= std::max(2, 3 + eagerDelta) && sumW > 0.01f && !ffFbBlocked) {
                        const float sc = sumW * 8.0f - static_cast<float>(fCnt) * ffPen +
                                         (hasFocus && std::hypot(px - intent.focusPos[0], py - intent.focusPos[1]) <= focusRad ? 10.0f : 0.0f);
                        if (sc > bestScore) {
                            bestScore     = sc;
                            bestX         = sumWX / sumW;
                            bestY         = sumWY / sumW;
                            bestE         = eCnt;
                            bestF         = fCnt;
                            bestPinned    = pinnedCnt;
                            bestGarr      = garrCnt;
                            bestAvgLeadM  = (infCnt > 0) ? (leadSumCm / (static_cast<float>(infCnt) * 100.0f)) : 0.0f;
                            bestWinWeight = sumW;
                        }
                    }
                };
                if (hasFocus) tryPtFallback(intent.focusPos[0], intent.focusPos[1]);
                if (hasObj)   tryPtFallback(objPt[0], objPt[1]);
            }

            if (bestScore < 0.0f) return false;

            float yawDeg = 0.0f;
            if (hasEsc) {
                const float dx = bestX - escPt[0], dy = bestY - escPt[1];
                if (dx * dx + dy * dy > 10000.0f) {
                    yawDeg = std::atan2(dy, dx) * 57.2957795f + 90.0f;
                }
            }
            int q = static_cast<int>(std::floor((yawDeg + 22.5f) / 45.0f)) % 8;
            if (q < 0) q += 8;
            outX                     = bestX;
            outY                     = bestY;
            outRotIdx                = static_cast<uint8_t>(q);
            outEnemies               = bestE;
            outFriendlies            = bestF;
            outMetrics.predEnemies   = bestE;
            outMetrics.exactEnemies  = bestE;
            outMetrics.pinnedEnemies = bestPinned;
            outMetrics.garrHits      = bestGarr;
            outMetrics.avgLeadM      = bestAvgLeadM;
            outMetrics.winWeight     = bestWinWeight;
            outMetrics.axisIdx       = q & 7;
            return true;
        };

        for (int ci = 0; ci < nReady; ++ci) {
            const auto& sc = ready[ci];
            const int kIdx = static_cast<int>(sc.kind);

            // Soft peer deferral window check (bypassed completely when urgent >= 0.72!)
            if (intent.urgency < 0.72f && worldTime < g_aiCmdPeerDeferUntil[team][kIdx]) {
                continue;
            }
            // BombingRun quality-gate convergence wait (bypassed on patienceExpired or urgent >= 0.85!)
            if (sc.kind == AiStrikeKind::BombingRun && !sc.patienceExpired && intent.urgency < 0.85f &&
                worldTime < g_aiCmdQualityDeferUntil[team][kIdx]) {
                continue;
            }

            float tx = 0.0f, ty = 0.0f;
            uint8_t rotIdx = 0;
            int eCnt = 0, fCnt = 0;
            bool usedRect = false;
            StrikePickMetrics pickM{};
            BombRunTemplate bombTmpl{};
            if (!pickTarget(sc.ab, sc.kind, sc.patienceExpired, tx, ty, rotIdx, eCnt, fCnt, usedRect, pickM, bombTmpl)) {
                if (pickM.qualityRejected) {
                    g_aiCmdQualityDeferUntil[team][kIdx] = worldTime + AiCmdRandRange(5.0f, 15.0f);
                }
                continue;
            }

            // Soft probabilistic peer deferral (70% defer by 15..40s / sqrt(freqScale) if opponent has
            // same strike kind active/recent AND intent is non-urgent; urgent >= 0.72 fires IMMEDIATELY!)
            if (intent.urgency < 0.72f) {
                const bool oppSameActiveOrRecent = oppActiveKind[kIdx] ||
                    ((worldTime - g_aiCmdLastFiredAt[enemyTeam][kIdx]) < peerRecentSec);
                if (oppSameActiveOrRecent && AiCmdRand01() < 0.70f) {
                    g_aiCmdPeerDeferUntil[team][kIdx] = worldTime + AiCmdRandRange(15.0f, 40.0f) / sqrtFreq;
                    continue;
                }
            }

            auto* p = reinterpret_cast<uint8_t*>(sc.ab);
            uint8_t* placeData = *reinterpret_cast<uint8_t**>(p + 0x360);
            int32_t  placeNum  = *reinterpret_cast<int32_t*>(p + 0x368);
            if (!placeData || placeNum <= 0 || placeNum > 64) continue;

            // Clear extra placement slots [1..N-1] to exact engine invalid sentinels so ONLY 1 strike drops!
            for (int32_t k = 1; k < placeNum; ++k) {
                uint8_t* elem = placeData + static_cast<size_t>(k) * 0x18;
                *reinterpret_cast<float*>(elem + 0x00) = inv2D[0];
                *reinterpret_cast<float*>(elem + 0x04) = inv2D[1];
                *(elem + 0x08) = 0;
                *reinterpret_cast<float*>(elem + 0x0C) = inv3D[0];
                *reinterpret_cast<float*>(elem + 0x10) = inv3D[1];
                *reinterpret_cast<float*>(elem + 0x14) = inv3D[2];
            }

            // Assign friendly bot AShooterAIController (verified IsA AController + valid PS + StatsComponent) as Owner
            *reinterpret_cast<void**>(p + 0xE0) = botOwnerCtrl[team];

            // Configure slot 0 at initial RotationIndex = 0 & run native Placement_SetPos (traces ground & updates map icon!)
            *(placeData + 0x08) = 0;
            *(p + 0x359) |= 0x02u; // bIsBeingPlaced = true (required by SetPos 0x00B8DF70 & RotatePlacement 0x00B8E300)
            *(p + 0x393) = 0;      // NumPlacements = 0 -> incremented to 1 by SetPos

            void**  mapComps    = *reinterpret_cast<void***>(p + 0x380);
            int32_t mapCompNum  = *reinterpret_cast<int32_t*>(p + 0x388);
            const bool hasMapData = (mapComps != nullptr && mapCompNum > 0 && mapComps[0] != nullptr &&
                                     *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(mapComps[0]) + 0xC0) != nullptr);
            const float targetXY[2] = { tx, ty };
            if (hasMapData) {
                g_fnPlaceAbilitySetPos(sc.ab, targetXY, 0);
            } else {
                *reinterpret_cast<float*>(placeData + 0x00) = tx;
                *reinterpret_cast<float*>(placeData + 0x04) = ty;
                void** abVtblTmp = *reinterpret_cast<void***>(sc.ab);
                auto fnValPlace = reinterpret_cast<FnVoid1>(abVtblTmp[0x6B0 / sizeof(void*)]);
                if (fnValPlace) fnValPlace(sc.ab);
                *(p + 0x392) = (*(p + 0x390)) & 1u;
                *(p + 0x393) = 1;
            }

            // Rotate via vanilla AHLLPlacementCommanderAbility::RotatePlacement (0x00B8E300)
            const uint8_t targetRot = static_cast<uint8_t>(rotIdx & 7u);
            const bool canNativeRotate = (g_fnPlaceAbilityRotate != nullptr) &&
                                         ((*(p + 0x370) & 0x04u) != 0) &&
                                         ((*(p + 0x372) & 0x01u) == 0);
            if (canNativeRotate) {
                for (uint8_t step = 0; step < targetRot; ++step) {
                    g_fnPlaceAbilityRotate(sc.ab, 1, 0);
                }
            }
            if (*(placeData + 0x08) != targetRot) {
                *(placeData + 0x08) = targetRot;
                void** abVtblRot = *reinterpret_cast<void***>(sc.ab);
                auto fnValPlace = reinterpret_cast<FnVoid1>(abVtblRot[0x6B0 / sizeof(void*)]);
                if (fnValPlace) fnValPlace(sc.ab);
                auto fnOnPlaceUpd = reinterpret_cast<FnVoid1>(abVtblRot[0x5E8 / sizeof(void*)]);
                if (fnOnPlaceUpd) fnOnPlaceUpd(sc.ab);
            }

            // Verify native CanActivate (vt+0x648) before triggering Execute (0x00B8B730)
            void** abVtbl = *reinterpret_cast<void***>(sc.ab);
            auto fnCanAct = reinterpret_cast<FnBool1>(abVtbl[0x648 / sizeof(void*)]);
            const bool canAct = fnCanAct && (fnCanAct(sc.ab) != 0);
            if (canAct) {
                g_fnCmdAbilityActivate(sc.ab);
                *(p + 0x359) &= static_cast<uint8_t>(~0x02u); // clear bIsBeingPlaced after activation
                g_aiCmdSeenActCnt[sc.ab]             = *(p + 0x338);
                g_aiCmdNextReadyAt[sc.ab]            = worldTime + sc.effCd;
                const float teamWaitSec              = globalWaitSec * (0.78f + AiCmdRand01() * 0.44f);
                g_aiCmdTeamNextStrike[team]          = worldTime + teamWaitSec;
                g_aiCmdLastFiredAt[team][kIdx]       = worldTime;
                g_aiCmdPeerDeferUntil[team][kIdx]    = 0.0f;
                g_aiCmdQualityDeferUntil[team][kIdx] = 0.0f;
                for (int k = 1; k <= 4; ++k) {
                    g_aiCmdArmedAt[team][k] = -1.0f;
                }

                const BombRunTemplate* pBombTmpl = (sc.kind == AiStrikeKind::BombingRun && bombTmpl.valid) ? &bombTmpl : nullptr;
                NotifyAirStrike(team, sc.kind, tx, ty, targetRot, worldTime, pBombTmpl);

                const HLLAI::FireIntentKind loggedIntent =
                    (intent.kind == HLLAI::FireIntentKind::None) ? HLLAI::FireIntentKind::Opportunistic : intent.kind;
                const LONG64 n = InterlockedIncrement64(&g_aiCmdStrikesFired);
                const char* modeTag = usedRect
                    ? (sc.kind == AiStrikeKind::BombingRun ? " mode=cdo8dir" : " mode=rect8dir")
                    : "";
                LogMsg("[AICMD] AICommander strike #%lld: team=%u kind=%s name=%s intent=%s urg=%.2f pos=(%.0f,%.0f) rotIdx=%u yaw=%udeg cdoBombs=%d exactE=%d enemies=%d friendlies=%d predE=%d pinned=%d avgLead=%.0fm axis=%d garr=%d w=%.1f nextCd=%.0fs teamWait=%.0fs freq=%d%%%s",
                    static_cast<long long>(n), team, AiStrikeKindName(sc.kind), sc.name,
                    FireIntentName(loggedIntent), intent.urgency,
                    tx, ty, static_cast<unsigned>(targetRot), static_cast<unsigned>(targetRot) * 45u,
                    pickM.cdoBombs, pickM.exactEnemies, eCnt, fCnt,
                    pickM.predEnemies, pickM.pinnedEnemies, pickM.avgLeadM, pickM.axisIdx,
                    pickM.garrHits, pickM.winWeight, sc.effCd, teamWaitSec, g_cfgAiCmdFreq,
                    modeTag);
                break; // At most 1 strike per team per evaluation cycle!
            } else {
                *(p + 0x359) &= static_cast<uint8_t>(~0x02u);
                *(p + 0x393) = 0;
            }
        }
    }
}

// Test-only Global TimeDilation helper (~1 Hz poll of optional autotest_speed.txt).
// Strictly inert when autotest_speed.txt is absent so normal gameplay NEVER alters TimeDilation!
void PollAutoTestTimeDilation(void* thisGS, void* world, DWORD nowMs) {
    if (!thisGS || !world || !g_fnSetGlobalTimeDilation || g_autotestSpeedPath[0] == L'\0') return;
    if (g_lastAutotestSpeedPollMs != 0 && (nowMs - g_lastAutotestSpeedPollMs) < 1000u &&
        world == g_autotestTimeDilationWorld) {
        return;
    }
    g_lastAutotestSpeedPollMs = nowMs;

    HANDLE hFile = CreateFileW(g_autotestSpeedPath, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        if (g_autotestSpeedBoosted && world == g_autotestTimeDilationWorld) {
            g_fnSetGlobalTimeDilation(thisGS, 1.0f);
            g_autotestSpeedBoosted      = false;
            g_autotestAppliedSpeed      = 1.0f;
            g_autotestTimeDilationWorld = world;
            LogMsg("AutoTest: TimeDilation=1.00 (autotest_speed.txt removed)");
        }
        if (g_autotestLowResApplied) {
            ApplyCVarFloat(L"r.ScreenPercentage", 100.0f, true);
            g_autotestLowResApplied = false;
            g_autotestLowResWorld   = nullptr;
            LogMsg("AutoTest: restored r.ScreenPercentage (autotest_speed.txt removed)");
        }
        return;
    }

    char buf[64] = {};
    DWORD bytesRead = 0;
    const BOOL readOk = ReadFile(hFile, buf, static_cast<DWORD>(sizeof(buf) - 1), &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!readOk || bytesRead == 0) return;
    buf[bytesRead] = '\0';

    const char* p = buf;
    if (bytesRead >= 3 && static_cast<uint8_t>(p[0]) == 0xEF &&
        static_cast<uint8_t>(p[1]) == 0xBB && static_cast<uint8_t>(p[2]) == 0xBF) {
        p += 3; // strip UTF-8 BOM if present
    }
    char* endPtr = nullptr;
    const float parsed = std::strtof(p, &endPtr);
    if (endPtr == p || !std::isfinite(parsed)) return;

    const float reqSpeed = std::max(1.0f, std::min(4.0f, parsed));
    if (reqSpeed > 1.01f) {
        void* ws = g_fnGetWorldSettings ? g_fnGetWorldSettings(world, 0, 1) : nullptr;
        float curTd = 1.0f;
        float maxTd = 20.0f;
        if (ws) {
            curTd = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ws) + 0x2E8);
            maxTd = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ws) + 0x2F8);
        }
        const float effTarget = (std::isfinite(maxTd) && maxTd >= 1.0f) ? std::min(reqSpeed, maxTd) : reqSpeed;
        const bool needApply = (!g_autotestSpeedBoosted) || (world != g_autotestTimeDilationWorld) ||
                               (!std::isfinite(curTd)) || (std::fabs(curTd - effTarget) > 0.02f);
        if (needApply) {
            g_fnSetGlobalTimeDilation(thisGS, reqSpeed);
            const float afterTd = ws
                ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ws) + 0x2E8)
                : reqSpeed;
            if (!g_autotestSpeedBoosted || world != g_autotestTimeDilationWorld ||
                std::fabs(afterTd - g_autotestAppliedSpeed) > 0.02f) {
                LogMsg("AutoTest: TimeDilation=%.2f (req=%.2f, max=%.2f, world=0x%p)",
                    afterTd, reqSpeed, maxTd, world);
            }
            g_autotestSpeedBoosted      = true;
            g_autotestAppliedSpeed      = afterTd;
            g_autotestTimeDilationWorld = world;
            g_autotestModeActive        = true;
        }
        // Test-only GPU offload: keep frame time tiny during 4x TimeDilation (strictly inactive without autotest_speed.txt)
        if (!g_autotestLowResApplied || world != g_autotestLowResWorld) {
            ApplyCVarFloat(L"r.ScreenPercentage", 30.0f, false);
            g_autotestLowResApplied = true;
            g_autotestLowResWorld   = world;
            LogMsg("AutoTest: GPU offload r.ScreenPercentage=30.0 (world=0x%p)", world);
        }
    } else {
        if (g_autotestSpeedBoosted) {
            g_fnSetGlobalTimeDilation(thisGS, 1.0f);
            g_autotestSpeedBoosted      = false;
            g_autotestAppliedSpeed      = 1.0f;
            g_autotestTimeDilationWorld = world;
            LogMsg("AutoTest: TimeDilation=1.00 (req=%.2f)", reqSpeed);
        }
        if (g_autotestLowResApplied) {
            ApplyCVarFloat(L"r.ScreenPercentage", 100.0f, true);
            g_autotestLowResApplied = false;
            g_autotestLowResWorld   = nullptr;
            LogMsg("AutoTest: restored r.ScreenPercentage (req=%.2f)", reqSpeed);
        }
    }
}

// Track AShooterGameState MatchState (+0x270), RemainingTime (+0x31C), HasMatchEnded (0x02574090),
// and genuine 5-0 sector sweeps (safe on Offensive where defenders start 5-0!).
void UpdateMatchStateTelemetry(void* thisGS, float worldTime) {
    if (!thisGS) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(thisGS);
    const uint32_t msIdx   = *reinterpret_cast<const uint32_t*>(gs + 0x270);
    const int32_t  remTime = *reinterpret_cast<const int32_t*>(gs + 0x31C);
    const int32_t  elapsed = *reinterpret_cast<const int32_t*>(gs + 0x280);
    const uint8_t  gmType  = *(gs + 0x358);
    const bool     hasEnded = g_fnGSHasMatchEnded && (g_fnGSHasMatchEnded(thisGS) != 0);

    int32_t inPlay = 0, axisOwned = 0, alliesOwned = 0;
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gs + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (sectorsData && sectorsNum > 0 && sectorsNum <= 64) {
        for (int32_t i = 0; i < sectorsNum; ++i) {
            const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
            if ((sec[0x80] & 1u) != 0) {
                ++inPlay;
                if (sec[0x01] == 1) ++axisOwned;
                else if (sec[0x01] == 2) ++alliesOwned;
            }
        }
    }
    if (!g_matchInitSectorsCaptured && *(gs + 0x3A8) != 0 && inPlay > 0 && (axisOwned + alliesOwned) > 0) {
        g_matchInitSectorsCaptured = true;
        g_matchInitAxisSectors     = axisOwned;
        g_matchInitAlliesSectors   = alliesOwned;
        g_matchInitInPlay          = inPlay;
    }

    char curState[64] = "?";
    ReadFNameIndexSafe(msIdx, curState, sizeof(curState));
    if (std::strcmp(curState, "InProgress") == 0) {
        g_matchSawInProgress = true;
    }
    if (!g_hasLastMatchState || msIdx != g_lastMatchStateIdx) {
        char prevState[64] = "None";
        if (g_hasLastMatchState) ReadFNameIndexSafe(g_lastMatchStateIdx, prevState, sizeof(prevState));
        g_hasLastMatchState = true;
        g_lastMatchStateIdx = msIdx;
        LogMsg("MatchState: %s -> %s (gs=0x%p, mode=%u, RemainingTime=%ds, elapsed=%ds, sectors=%d-%d/%d, worldTime=%.1fs)",
            prevState, curState, thisGS, static_cast<unsigned>(gmType),
            remTime, elapsed, axisOwned, alliesOwned, inPlay, worldTime);
    }

    if (!g_matchEndedLogged && g_matchSawInProgress) {
        const char* endReason = nullptr;
        if (hasEnded) {
            endReason = "HasMatchEnded";
        } else if (g_matchInitSectorsCaptured && inPlay >= 5 &&
                   ((axisOwned == inPlay && g_matchInitAxisSectors < inPlay) ||
                    (alliesOwned == inPlay && g_matchInitAlliesSectors < inPlay))) {
            endReason = (axisOwned == inPlay) ? "Sweep5_0_Axis" : "Sweep5_0_Allies";
        } else if (g_lastRemainingTime > 0 && remTime <= 0 && worldTime > 30.0f) {
            endReason = "RemainingTimeZero";
        }
        if (endReason) {
            g_matchEndedLogged = true;
            LogMsg("MatchEnded: reason=%s MatchState=%s RemainingTime=%ds elapsed=%ds sectors=%d-%d/%d mode=%u worldTime=%.1fs",
                endReason, curState, remTime, elapsed, axisOwned, alliesOwned, inPlay,
                static_cast<unsigned>(gmType), worldTime);
        }
    }
    g_lastRemainingTime = remTime;
}

// ---------------------------------------------------------------------------
// Issue #4: Unified C++ Match Timer Override Controller (Warfare / Offensive / Skirmish)
//   Single authoritative owner of GS->RemainingTime (+0x31C) & GM->RoundTime (+0x35C) overrides:
//     - Initial apply once MatchState == InProgress & sectors are ready (0 = keep vanilla).
//     - Offensive per-sector capture reset when attacking team captures a new sector.
//     - Live in-match F8 edits: >0 immediately sets RemainingTime = cfgMin * 60 (clearing Offensive
//       Overtime bit if active); 0 smoothly restores max(60, vanillaDefaultSec - elapsedInPhase).
// ---------------------------------------------------------------------------
void UpdateMatchTimerOverrides(void* thisGS, void* world, float worldTime) {
    if (!IsSafeUObjectLive(thisGS) || !IsSafeUObjectLive(world) || g_gameBase == 0) return;

    void* gm = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x128);
    void* gmClass = g_fnGMStaticClass ? g_fnGMStaticClass() : nullptr;
    if (!gm || !IsSafeUObjectLive(gm) || !gmClass || !IsA_Fast(gm, gmClass)) return;

    auto* gmBytes = reinterpret_cast<uint8_t*>(gm);
    auto* gsBytes = reinterpret_cast<uint8_t*>(thisGS);

    const uint64_t curMatchState = *reinterpret_cast<const uint64_t*>(gmBytes + 0x2C0);
    const uint64_t msInProgress  = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_MatchState_InProgress));
    if (curMatchState != msInProgress) return;

    int32_t inPlay = 0, axisOwned = 0, alliesOwned = 0;
    int32_t axisCanCap = 0, alliesCanCap = 0;
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gsBytes + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gsBytes + 0x370);
    if (sectorsData && sectorsNum > 0 && sectorsNum <= 64) {
        for (int32_t i = 0; i < sectorsNum; ++i) {
            const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
            if ((sec[0x80] & 1u) == 0) continue;
            ++inPlay;
            if (sec[0x01] == 1) ++axisOwned;
            else if (sec[0x01] == 2) ++alliesOwned;
            if ((sec[0x0D] & 1u) != 0 && sec[0x01] != 1) ++axisCanCap;
            if ((sec[0x0D] & 2u) != 0 && sec[0x01] != 2) ++alliesCanCap;
        }
    }
    const bool sectorsReady = (*(gsBytes + 0x3A8) != 0) || (inPlay > 0 && (axisOwned + alliesOwned) > 0);
    if (!sectorsReady) return;

    const uint8_t gmType = *(gsBytes + 0x358);
    const bool isOffensive = (gmType == 3u);
    const bool isWarfare   = !isOffensive && ((gmType == 1u || gmType == 2u) && inPlay != 1);
    const int cfgMin = isOffensive ? g_cfgTimerOffensive
                     : isWarfare   ? g_cfgTimerWarfare
                                   : g_cfgTimerSkirmish;
    const char* modeLabel = isOffensive ? "Offensive" : (isWarfare ? "Warfare" : "Skirmish");

    if (isOffensive && g_timerOffAtkTeam == 0) {
        if (axisCanCap > 0 && alliesCanCap == 0)      g_timerOffAtkTeam = 1;
        else if (alliesCanCap > 0 && axisCanCap == 0) g_timerOffAtkTeam = 2;
        else if (axisOwned == inPlay && alliesOwned == 0 && inPlay > 0) g_timerOffAtkTeam = 2;
        else if (alliesOwned == inPlay && axisOwned == 0 && inPlay > 0) g_timerOffAtkTeam = 1;
    }
    const int atkOwned = (g_timerOffAtkTeam == 1) ? axisOwned
                       : (g_timerOffAtkTeam == 2) ? alliesOwned : 0;

    auto clearOffensiveOvertime = [&]() {
        if (!isOffensive) return;
        void* offComp = *reinterpret_cast<void* const*>(gsBytes + 0x3D8);
        if (IsSafeUObjectLive(offComp)) {
            *(reinterpret_cast<uint8_t*>(offComp) + 0xB1) &= static_cast<uint8_t>(~1u);
        }
    };

    // 1. Initial apply once InProgress & sectors ready
    if (!g_timerInitialApplied) {
        const int32_t curRem   = *reinterpret_cast<const int32_t*>(gsBytes + 0x31C);
        const int32_t curRound = *reinterpret_cast<const int32_t*>(gmBytes + 0x35C);
        g_timerVanillaRoundTime    = (curRound > 0) ? curRound : (isWarfare ? 5400 : 1800);
        g_timerVanillaDefaultSec   = isOffensive ? 1920 : g_timerVanillaRoundTime;
        g_timerPhaseStartWorldTime = worldTime;
        g_lastOffAtkOwnedSectors   = atkOwned;
        g_timerInitialApplied      = true;
        g_lastAppliedTimerMin      = cfgMin;

        if (cfgMin > 0) {
            const int32_t sec = cfgMin * 60;
            *reinterpret_cast<int32_t*>(gsBytes + 0x31C) = sec;
            if (!isOffensive) {
                *reinterpret_cast<int32_t*>(gmBytes + 0x35C) = sec;
            }
            if (g_fnGSOnRepRemainingTime) g_fnGSOnRepRemainingTime(thisGS);
            LogMsg("MatchTimer[%s]: initial override applied %ds -> %ds (%d min, vanillaDef=%ds)",
                   modeLabel, curRem, sec, cfgMin, g_timerVanillaDefaultSec);
        } else {
            LogMsg("MatchTimer[%s]: using vanilla timer (%ds, roundTime=%ds, offAtkTeam=%u)",
                   modeLabel, curRem, g_timerVanillaRoundTime, static_cast<unsigned>(g_timerOffAtkTeam));
        }
        return;
    }

    // 2. Offensive per-sector capture reset (fires even when cfgMin > 30 where vanilla resets to 1800s!)
    if (isOffensive && g_timerOffAtkTeam != 0) {
        if (atkOwned > g_lastOffAtkOwnedSectors) {
            const int prevOwned = g_lastOffAtkOwnedSectors;
            g_lastOffAtkOwnedSectors   = atkOwned;
            g_timerPhaseStartWorldTime = worldTime;
            g_timerVanillaDefaultSec   = 1800; // Subsequent Offensive sectors are vanilla 30m (no +2m warmup)
            if (cfgMin > 0) {
                const int32_t sec = cfgMin * 60;
                *reinterpret_cast<int32_t*>(gsBytes + 0x31C) = sec;
                clearOffensiveOvertime();
                if (g_fnGSOnRepRemainingTime) g_fnGSOnRepRemainingTime(thisGS);
                LogMsg("MatchTimer[Offensive]: sector captured (%d->%d, atkTeam=%u), reset RemainingTime=%ds (%d min)",
                       prevOwned, atkOwned, static_cast<unsigned>(g_timerOffAtkTeam), sec, cfgMin);
            }
        } else if (atkOwned < g_lastOffAtkOwnedSectors) {
            g_lastOffAtkOwnedSectors = atkOwned;
        }
    }

    // 3. Live in-match F8 edit
    if (cfgMin != g_lastAppliedTimerMin) {
        const int prevCfg = g_lastAppliedTimerMin;
        g_lastAppliedTimerMin = cfgMin;
        if (cfgMin > 0) {
            const int32_t sec = cfgMin * 60;
            *reinterpret_cast<int32_t*>(gsBytes + 0x31C) = sec;
            clearOffensiveOvertime();
            if (!isOffensive) {
                *reinterpret_cast<int32_t*>(gmBytes + 0x35C) = sec;
            }
            if (g_fnGSOnRepRemainingTime) g_fnGSOnRepRemainingTime(thisGS);
            LogMsg("MatchTimer[%s]: live override %dm -> %dm (RemainingTime=%ds)",
                   modeLabel, prevCfg, cfgMin, sec);
        } else {
            const int32_t elapsedInPhase = (worldTime >= g_timerPhaseStartWorldTime)
                ? static_cast<int32_t>(worldTime - g_timerPhaseStartWorldTime) : 0;
            const int32_t baseVanilla = (g_timerVanillaDefaultSec > 0)
                ? g_timerVanillaDefaultSec : (isWarfare ? 5400 : 1800);
            const int32_t restored = std::max<int32_t>(60, baseVanilla - elapsedInPhase);
            *reinterpret_cast<int32_t*>(gsBytes + 0x31C) = restored;
            clearOffensiveOvertime();
            if (!isOffensive && g_timerVanillaRoundTime > 0) {
                *reinterpret_cast<int32_t*>(gmBytes + 0x35C) = g_timerVanillaRoundTime;
            }
            if (g_fnGSOnRepRemainingTime) g_fnGSOnRepRemainingTime(thisGS);
            LogMsg("MatchTimer[%s]: live revert to vanilla (%dm -> 0, RemainingTime=%ds, elapsed=%ds)",
                   modeLabel, prevCfg, restored, elapsedInPhase);
        }
    }
}

// ---------------------------------------------------------------------------
// Opt-in Deterministic Strongpoint Layout & Native Sector Advance Test Harness
//   Strictly inert during normal play: zero effect unless autotest_layout.txt
//   or autotest_advance.txt is explicitly placed in HLLBotFix\.
// ---------------------------------------------------------------------------
bool ReadSectorNameSafe(const uint8_t* sec, char* out, size_t outSz) {
    if (!out || outSz < 2) return false;
    out[0] = '\0';
    if (!sec) return false;
    const uint8_t secIdx = sec[0x00];
    if (g_fnFTextToString && *reinterpret_cast<void* const*>(sec + 0x10) != nullptr) {
        const UEFString* fs = g_fnFTextToString(sec + 0x10);
        if (fs && fs->data && fs->num > 1 && fs->num < 256) {
            const int wlen = fs->num - 1;
            const int n = WideCharToMultiByte(CP_UTF8, 0, fs->data, wlen, out,
                static_cast<int>(outSz - 1), nullptr, nullptr);
            if (n > 0) {
                out[n] = '\0';
                for (int i = 0; i < n; ++i) {
                    if (out[i] == '\r' || out[i] == '\n' || out[i] == '\t') out[i] = ' ';
                }
                int end = n;
                while (end > 0 && out[end - 1] == ' ') out[--end] = '\0';
                if (out[0] != '\0') return true;
            }
        }
    }
    std::snprintf(out, outSz, "Sector_%u", static_cast<unsigned>(secIdx));
    return false;
}

bool GetSectorStrongpointPos(const uint8_t* sec, float outPos[3], bool* outHasBooster = nullptr) {
    if (outHasBooster) *outHasBooster = false;
    if (!sec || !outPos) return false;
    outPos[0] = 0.0f; outPos[1] = 0.0f; outPos[2] = 0.0f;

    // 1. Live ASectorCaptureBooster actor root transform (+0x58 TArray<AActor*>)
    void* const* boostData = *reinterpret_cast<void* const* const*>(sec + 0x58);
    const int32_t boostNum = *reinterpret_cast<const int32_t*>(sec + 0x60);
    if (boostData && boostNum > 0 && boostNum < 16) {
        for (int32_t b = 0; b < boostNum; ++b) {
            void* actor = boostData[b];
            if (!IsSafeUObjectLive(actor)) continue;
            void* root = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(actor) + 0x130);
            if (!IsSafeUObjectLive(root)) continue;
            const float* p = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(root) + 0x1D0);
            if (std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) &&
                std::fabs(p[0]) < 5e6f && std::fabs(p[1]) < 5e6f && std::fabs(p[2]) < 5e6f) {
                outPos[0] = p[0]; outPos[1] = p[1]; outPos[2] = p[2];
                if (outHasBooster) *outHasBooster = true;
                return true;
            }
        }
    }

    // 2. Cached CaptureBoosterWorldLocation (FVector at +0x4C)
    const float bx = *reinterpret_cast<const float*>(sec + 0x4C);
    const float by = *reinterpret_cast<const float*>(sec + 0x50);
    const float bz = *reinterpret_cast<const float*>(sec + 0x54);
    if (std::isfinite(bx) && std::isfinite(by) && std::isfinite(bz) &&
        (bx != 0.0f || by != 0.0f || bz != 0.0f) &&
        std::fabs(bx) < 5e6f && std::fabs(by) < 5e6f && std::fabs(bz) < 5e6f) {
        outPos[0] = bx; outPos[1] = by; outPos[2] = bz;
        if (outHasBooster && boostNum > 0) *outHasBooster = true;
        return true;
    }

    // 3. Fallback: Grid square WorldLocation2D (FVector2D at +0x40)
    const float wx = *reinterpret_cast<const float*>(sec + 0x40);
    const float wy = *reinterpret_cast<const float*>(sec + 0x44);
    if (std::isfinite(wx) && std::isfinite(wy) && std::fabs(wx) < 5e6f && std::fabs(wy) < 5e6f) {
        outPos[0] = wx; outPos[1] = wy; outPos[2] = 0.0f;
        return true;
    }
    return false;
}

bool ComputeSectorRowCol(const uint8_t* sectorsData, int32_t sectorsNum, uint8_t gmType,
                         int32_t arrIdx, int& outRow, int& outCol) {
    outRow = -1;
    outCol = -1;
    if (!sectorsData || arrIdx < 0 || arrIdx >= sectorsNum) return false;
    const uint8_t* sec = sectorsData + static_cast<size_t>(arrIdx) * kFSectorSize;

    // Offensive (gmType == 3): AOffensiveWarfareGameMode sets FrontlineIndex (+0x83 = row 0..4)
    // and Order (+0x82 = row*10 + col, col in 0..2) on every grid sector.
    if (gmType == 3) {
        const int row = static_cast<int>(sec[0x83]);
        const int ord = static_cast<int>(sec[0x82]);
        if (row >= 0 && row < 16 && ord >= row * 10 && ord < row * 10 + 10) {
            outRow = row;
            outCol = ord - row * 10;
            return true;
        }
    }

    // Warfare: every sector in a row shares MasterSectorIndex (+0x81), and the master's Order (+0x82) is 0..4.
    const uint8_t masterIdx = sec[0x81];
    int masterRow = -1;
    for (int32_t j = 0; j < sectorsNum; ++j) {
        const uint8_t* m = sectorsData + static_cast<size_t>(j) * kFSectorSize;
        if (m[0x00] == masterIdx) {
            masterRow = static_cast<int>(m[0x82]);
            break;
        }
    }
    if (masterRow >= 0 && masterRow < 16) {
        int colRank = 0;
        const uint8_t myIdx = sec[0x00];
        for (int32_t j = 0; j < sectorsNum; ++j) {
            const uint8_t* o = sectorsData + static_cast<size_t>(j) * kFSectorSize;
            if (o[0x81] == masterIdx && o[0x00] < myIdx) ++colRank;
        }
        outRow = masterRow;
        outCol = colRank;
        return true;
    }

    // Fallback: raw Order / FrontlineIndex
    outRow = static_cast<int>(sec[0x83]);
    outCol = static_cast<int>(sec[0x82]) % 10;
    return true;
}

bool ReadAutoTestLayoutFile(int outCols[5]) {
    if (g_autotestLayoutPath[0] == L'\0') return false;
    HANDLE hFile = CreateFileW(g_autotestLayoutPath, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    char buf[128] = {};
    DWORD bytesRead = 0;
    const BOOL readOk = ReadFile(hFile, buf, static_cast<DWORD>(sizeof(buf) - 1), &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!readOk || bytesRead == 0) {
        LogMsg("AutoTestLayout: autotest_layout.txt empty/unreadable; using vanilla random strongpoints");
        return false;
    }
    buf[bytesRead] = '\0';

    const char* p = buf;
    if (bytesRead >= 3 && static_cast<uint8_t>(p[0]) == 0xEF &&
        static_cast<uint8_t>(p[1]) == 0xBB && static_cast<uint8_t>(p[2]) == 0xBF) {
        p += 3; // strip UTF-8 BOM if present
    }

    int parsed[5] = {};
    int count = 0;
    while (*p != '\0' && count < 5) {
        while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';' || *p == '\r' || *p == '\n') ++p;
        if (*p == '\0' || *p == '#') break;
        char* endPtr = nullptr;
        const long v = std::strtol(p, &endPtr, 10);
        if (endPtr == p) {
            LogMsg("AutoTestLayout: invalid token in autotest_layout.txt near '%s'; using vanilla", p);
            return false;
        }
        if (v < 0 || v > 2) {
            LogMsg("AutoTestLayout: column %ld out of range [0..2]; using vanilla", v);
            return false;
        }
        parsed[count++] = static_cast<int>(v);
        p = endPtr;
    }
    if (count == 0) {
        LogMsg("AutoTestLayout: no columns parsed from autotest_layout.txt; using vanilla");
        return false;
    }
    for (int r = 0; r < 5; ++r) {
        outCols[r] = (r < count) ? parsed[r] : parsed[count - 1];
    }
    return true;
}

int32_t FindActiveTargetSectorIndex(const uint8_t* gs, uint8_t preferTeam, uint8_t& outCapTeam) {
    outCapTeam = 0;
    if (!gs) return -1;
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gs + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return -1;

    const uint8_t gmType = *(gs + 0x358);
    int32_t axisCand = -1, alliedCand = -1;
    uint8_t axisBestOrd = 255, alliedBestOrd = 255;
    int     axisCanCount = 0, alliedCanCount = 0;

    for (int32_t i = 0; i < sectorsNum; ++i) {
        const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        if ((sec[0x80] & 1u) == 0) continue; // bInPlay only
        const uint8_t owner     = sec[0x01];
        const bool    canAxis   = (sec[0x0D] & 1u) != 0;
        const bool    canAllies = (sec[0x0D] & 2u) != 0;
        const uint8_t ord       = sec[0x82];

        if (canAxis && owner != 1) {
            ++axisCanCount;
            const bool better = (axisCand < 0) ||
                (owner == 0 && sectorsData[static_cast<size_t>(axisCand) * kFSectorSize + 0x01] != 0) ||
                (ord < axisBestOrd);
            if (better) {
                axisCand = i;
                axisBestOrd = ord;
            }
        }
        if (canAllies && owner != 2) {
            ++alliedCanCount;
            const bool better = (alliedCand < 0) ||
                (owner == 0 && sectorsData[static_cast<size_t>(alliedCand) * kFSectorSize + 0x01] != 0) ||
                (ord < alliedBestOrd);
            if (better) {
                alliedCand = i;
                alliedBestOrd = ord;
            }
        }
    }

    // Offensive (or asymmetric): only one side can capture an active strongpoint
    if (gmType == 3 || (axisCanCount > 0) != (alliedCanCount > 0)) {
        if (axisCand >= 0)   { outCapTeam = 1; return axisCand; }
        if (alliedCand >= 0) { outCapTeam = 2; return alliedCand; }
        return -1;
    }

    // Warfare / symmetric
    if (preferTeam == 2 && alliedCand >= 0) { outCapTeam = 2; return alliedCand; }
    if (preferTeam == 1 && axisCand >= 0)   { outCapTeam = 1; return axisCand; }
    if (axisCand >= 0)   { outCapTeam = 1; return axisCand; }
    if (alliedCand >= 0) { outCapTeam = 2; return alliedCand; }
    return -1;
}

void SnapshotAutoTestSectorBaseline(const uint8_t* gs, int32_t arrIdx, float worldTime) {
    g_autotestSecSnap = AutoTestSectorSnap{};
    if (!gs || arrIdx < 0) return;
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gs + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || arrIdx >= sectorsNum) return;

    const uint8_t* sec = sectorsData + static_cast<size_t>(arrIdx) * kFSectorSize;
    const auto& ai = HLLAI::GetStats();
    const auto& tk = HLLTank::GetStats();

    int row = -1, col = -1;
    ComputeSectorRowCol(sectorsData, sectorsNum, *(gs + 0x358), arrIdx, row, col);

    g_autotestSecSnap.valid               = true;
    g_autotestSecSnap.sectorIdx           = sec[0x00];
    g_autotestSecSnap.row                 = row;
    g_autotestSecSnap.col                 = col;
    g_autotestSecSnap.owner               = sec[0x01];
    g_autotestSecSnap.startWorldTime      = worldTime;
    g_autotestSecSnap.lastReportWorldTime = worldTime;
    g_autotestSecSnap.peakAtkInCircle     = 0;
    g_autotestSecSnap.baseBypass          = ai.bypassTriggers;
    g_autotestSecSnap.baseNavFail         = ai.navFails;
    g_autotestSecSnap.baseVault           = ai.nativeVaults;
    g_autotestSecSnap.baseVaultFail       = ai.vaultFails;
    g_autotestSecSnap.baseZDrop           = ai.zDrops;
    g_autotestSecSnap.baseRedeploy        = ai.stuckRedeploys;
    g_autotestSecSnap.baseApHits          = tk.apHits;
    g_autotestSecSnap.baseApMisses        = tk.apMisses;
    g_autotestSecSnap.baseHeHits          = tk.heHits;
    g_autotestSecSnap.baseHeMisses        = tk.heMisses;
    g_autotestSecSnap.baseTkStuck         = tk.stuckEscapes;
    g_autotestSecSnap.baseTkRepos         = tk.reposCount;
    g_autotestSecSnap.peakTkStall         = tk.maxStallSec;
}

void EmitAutoTestSectorReport(void* thisGS, const char* reason, float worldTime) {
    if (!thisGS || !g_autotestSecSnap.valid) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(thisGS);
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gs + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return;

    const uint8_t* sec = nullptr;
    for (int32_t i = 0; i < sectorsNum; ++i) {
        const uint8_t* cand = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        if (cand[0x00] == g_autotestSecSnap.sectorIdx) {
            sec = cand;
            break;
        }
    }
    char name[96] = "?";
    float pos[3] = { 0.0f, 0.0f, 0.0f };
    uint8_t curOwner = g_autotestSecSnap.owner;
    if (sec) {
        ReadSectorNameSafe(sec, name, sizeof(name));
        GetSectorStrongpointPos(sec, pos);
        curOwner = sec[0x01];
    }

    const auto& ai = HLLAI::GetStats();
    const auto& tk = HLLTank::GetStats();
    const float dur = std::max(0.0f, worldTime - g_autotestSecSnap.startWorldTime);
    const int32_t curAtkInCircle = (dur >= 2.0f) ? ai.lastAtkInCircle : 0;
    if (dur >= 2.0f && curAtkInCircle > g_autotestSecSnap.peakAtkInCircle) {
        g_autotestSecSnap.peakAtkInCircle = curAtkInCircle;
    }
    if (tk.maxStallSec > g_autotestSecSnap.peakTkStall) {
        g_autotestSecSnap.peakTkStall = tk.maxStallSec;
    }
    g_autotestSecSnap.lastReportWorldTime = worldTime;

    LogMsg("AutoTestSectorReport: reason=%s sector=%u row=%d col=%d name=%s pos=(%.0f,%.0f,%.0f) "
           "owner=%u dur=%.1fs bots=%d atkInCircle=%d peakAtkInCircle=%d "
           "dBypass=%lld dNavFail=%lld dVault=%lld/%lld dZDrop=%lld dRedeploy=%lld "
           "tanks=%d dAp=%lld/%lld dHe=%lld/%lld dTkStuck=%lld dTkRepos=%lld tkMaxStall=%.1fs",
           reason ? reason : "?",
           static_cast<unsigned>(g_autotestSecSnap.sectorIdx),
           g_autotestSecSnap.row, g_autotestSecSnap.col,
           name, pos[0], pos[1], pos[2],
           static_cast<unsigned>(curOwner), dur,
           static_cast<int>(ai.lastActiveBots),
           static_cast<int>(curAtkInCircle),
           static_cast<int>(g_autotestSecSnap.peakAtkInCircle),
           static_cast<long long>(ai.bypassTriggers - g_autotestSecSnap.baseBypass),
           static_cast<long long>(ai.navFails       - g_autotestSecSnap.baseNavFail),
           static_cast<long long>(ai.nativeVaults   - g_autotestSecSnap.baseVault),
           static_cast<long long>(ai.vaultFails     - g_autotestSecSnap.baseVaultFail),
           static_cast<long long>(ai.zDrops         - g_autotestSecSnap.baseZDrop),
           static_cast<long long>(ai.stuckRedeploys - g_autotestSecSnap.baseRedeploy),
           static_cast<int>(tk.activeTanks),
           static_cast<long long>(tk.apHits         - g_autotestSecSnap.baseApHits),
           static_cast<long long>(tk.apMisses       - g_autotestSecSnap.baseApMisses),
           static_cast<long long>(tk.heHits         - g_autotestSecSnap.baseHeHits),
           static_cast<long long>(tk.heMisses       - g_autotestSecSnap.baseHeMisses),
           static_cast<long long>(tk.stuckEscapes   - g_autotestSecSnap.baseTkStuck),
           static_cast<long long>(tk.reposCount     - g_autotestSecSnap.baseTkRepos),
           g_autotestSecSnap.peakTkStall);
}

void UpdateAutoTestSectorTelemetry(void* thisGS, float worldTime) {
    if (!thisGS) return;
    if (!g_autotestModeActive && !g_autotestSpeedBoosted && !g_autotestLayoutApplied) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(thisGS);
    if (*(gs + 0x3A8) == 0) return; // Wait until sectors initialized

    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gs + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return;
    const uint8_t gmType = *(gs + 0x358);

    // Emit full 3D strongpoint positions once CaptureBoosters have spawned (or after 6s fallback)
    if (g_autotestLayoutApplied && !g_autotestLayoutPosLogged) {
        int inPlayCnt = 0, withBoosterCnt = 0;
        struct RowEntry { int row; int col; int32_t arrIdx; uint8_t secIdx; float pos[3]; };
        RowEntry entries[16];
        int nEntries = 0;

        for (int32_t i = 0; i < sectorsNum; ++i) {
            const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
            if ((sec[0x80] & 1u) == 0) continue;
            ++inPlayCnt;
            bool hasBooster = false;
            float pos[3] = {};
            GetSectorStrongpointPos(sec, pos, &hasBooster);
            if (hasBooster) ++withBoosterCnt;
            if (nEntries < 16) {
                int row = -1, col = -1;
                ComputeSectorRowCol(sectorsData, sectorsNum, gmType, i, row, col);
                entries[nEntries++] = RowEntry{ row, col, i, sec[0x00], { pos[0], pos[1], pos[2] } };
            }
        }
        if (inPlayCnt > 0 && (withBoosterCnt >= inPlayCnt || worldTime >= 6.0f)) {
            std::sort(entries, entries + nEntries, [](const RowEntry& a, const RowEntry& b) {
                if (a.row != b.row) return a.row < b.row;
                return a.col < b.col;
            });
            for (int k = 0; k < nEntries; ++k) {
                const uint8_t* sec = sectorsData + static_cast<size_t>(entries[k].arrIdx) * kFSectorSize;
                char nm[96] = {};
                ReadSectorNameSafe(sec, nm, sizeof(nm));
                LogMsg("AutoTestLayout: row=%d col=%d name=%s pos=(%.0f,%.0f,%.0f) idx=%u",
                    entries[k].row, entries[k].col, nm,
                    entries[k].pos[0], entries[k].pos[1], entries[k].pos[2],
                    static_cast<unsigned>(entries[k].secIdx));
            }
            g_autotestLayoutPosLogged = true;
        }
    }

    // Track active target strongpoint & emit compact per-sector telemetry snapshots
    uint8_t capTeam = 0;
    const int32_t activeIdx = FindActiveTargetSectorIndex(gs, 0, capTeam);
    if (activeIdx >= 0) {
        const uint8_t* activeSec = sectorsData + static_cast<size_t>(activeIdx) * kFSectorSize;
        const uint8_t  secIdx    = activeSec[0x00];
        const auto& ai = HLLAI::GetStats();
        const auto& tk = HLLTank::GetStats();

        if (!g_autotestSecSnap.valid) {
            SnapshotAutoTestSectorBaseline(gs, activeIdx, worldTime);
            EmitAutoTestSectorReport(thisGS, "sector_start", worldTime);
        } else if (g_autotestSecSnap.sectorIdx != secIdx) {
            EmitAutoTestSectorReport(thisGS, "sector_end", worldTime);
            SnapshotAutoTestSectorBaseline(gs, activeIdx, worldTime);
            EmitAutoTestSectorReport(thisGS, "sector_start", worldTime);
        } else {
            const float sectorElapsed = worldTime - g_autotestSecSnap.startWorldTime;
            if (std::isfinite(sectorElapsed) && sectorElapsed >= 2.0f &&
                ai.lastAtkInCircle > g_autotestSecSnap.peakAtkInCircle) {
                g_autotestSecSnap.peakAtkInCircle = ai.lastAtkInCircle;
            }
            if (tk.maxStallSec > g_autotestSecSnap.peakTkStall) {
                g_autotestSecSnap.peakTkStall = tk.maxStallSec;
            }
            if (std::isfinite(worldTime) && (worldTime - g_autotestSecSnap.lastReportWorldTime) >= 15.0f) {
                EmitAutoTestSectorReport(thisGS, "periodic", worldTime);
            }
        }
    } else if (g_autotestSecSnap.valid) {
        EmitAutoTestSectorReport(thisGS, "match_complete", worldTime);
        g_autotestSecSnap.valid = false;
    }
}

void PollAutoTestAdvance(void* thisGS, void* world, float worldTime, DWORD nowMs) {
    if (!thisGS || !world || !g_fnGSCaptureSector || g_autotestAdvancePath[0] == L'\0') return;
    if (g_lastAutotestAdvancePollMs != 0 && (nowMs - g_lastAutotestAdvancePollMs) < 500u) return;
    g_lastAutotestAdvancePollMs = nowMs;

    if (GetFileAttributesW(g_autotestAdvancePath) == INVALID_FILE_ATTRIBUTES) return;

    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    if (*(gs + 0x3A8) == 0) return; // Wait until sectors initialized
    if (g_fnGSHasMatchEnded && g_fnGSHasMatchEnded(thisGS) != 0) {
        DeleteFileW(g_autotestAdvancePath);
        LogMsg("AutoTestAdvance: skipped (match already ended)");
        return;
    }
    // AOffensiveWarfareGameMode::OnSectorCaptured (0x00A914D8) checks MatchState == InProgress
    // before resetting RemainingTime & flipping sibling squares; wait until InProgress!
    char msName[64] = {};
    const uint32_t msIdx = *reinterpret_cast<const uint32_t*>(gs + 0x270);
    if (!ReadFNameIndexSafe(msIdx, msName, sizeof(msName)) || std::strcmp(msName, "InProgress") != 0) {
        return;
    }

    // Read optional team selector ("1"/"axis" or "2"/"allies") and delete trigger immediately
    uint8_t preferTeam = 0;
    HANDLE hFile = CreateFileW(g_autotestAdvancePath, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile != INVALID_HANDLE_VALUE) {
        char buf[64] = {};
        DWORD bytesRead = 0;
        if (ReadFile(hFile, buf, static_cast<DWORD>(sizeof(buf) - 1), &bytesRead, nullptr) && bytesRead > 0) {
            buf[bytesRead] = '\0';
            const char* p = buf;
            if (bytesRead >= 3 && static_cast<uint8_t>(p[0]) == 0xEF &&
                static_cast<uint8_t>(p[1]) == 0xBB && static_cast<uint8_t>(p[2]) == 0xBF) {
                p += 3;
            }
            if (StrContainsCI_Local(p, "allies") || std::strchr(p, '2') != nullptr) preferTeam = 2;
            else if (StrContainsCI_Local(p, "axis") || std::strchr(p, '1') != nullptr) preferTeam = 1;
        }
        CloseHandle(hFile);
    }
    DeleteFileW(g_autotestAdvancePath);
    g_autotestModeActive = true;

    uint8_t* sectorsData = *reinterpret_cast<uint8_t**>(gs + 0x368);
    const int32_t sectorsNum = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) {
        LogMsg("AutoTestAdvance: aborted (m_sectors invalid)");
        return;
    }

    uint8_t capTeam = 0;
    const int32_t targetArrIdx = FindActiveTargetSectorIndex(gs, preferTeam, capTeam);
    if (targetArrIdx < 0 || (capTeam != 1 && capTeam != 2)) {
        LogMsg("AutoTestAdvance: no capturable active sector found (sectors=%d)", sectorsNum);
        return;
    }

    uint8_t* targetSec = sectorsData + static_cast<size_t>(targetArrIdx) * kFSectorSize;
    const uint8_t gmType    = *(gs + 0x358);
    const uint8_t prevIdx   = targetSec[0x00];
    const uint8_t prevOwner = targetSec[0x01];
    int prevRow = -1, prevCol = -1;
    ComputeSectorRowCol(sectorsData, sectorsNum, gmType, targetArrIdx, prevRow, prevCol);
    char prevName[96] = {};
    ReadSectorNameSafe(targetSec, prevName, sizeof(prevName));

    // Flush exact end-of-sector metrics right before advancing
    if (g_autotestSecSnap.valid && g_autotestSecSnap.sectorIdx == prevIdx) {
        EmitAutoTestSectorReport(thisGS, "pre_advance", worldTime);
    }

    // Trigger native AShooterGameState::CaptureSector(thisGS, sectorPtr, capTeam, bBroadcast=1)
    // Fires native OnSectorCaptured -> resets Offensive 30m timer, flips sibling row squares,
    // destroys enemy spawns in sector, locks old sector, and unlocks next row's strongpoint!
    g_fnGSCaptureSector(thisGS, targetSec, capTeam, 1);
    if (g_fnGSOnRepSectors) {
        g_fnGSOnRepSectors(thisGS);
    }
    InterlockedIncrement64(&g_autotestAdvanceCalls);

    uint8_t nextCapTeam = 0;
    const int32_t nextArrIdx = FindActiveTargetSectorIndex(gs, preferTeam, nextCapTeam);
    if (nextArrIdx >= 0) {
        uint8_t* nextSec = sectorsData + static_cast<size_t>(nextArrIdx) * kFSectorSize;
        if (nextSec[0x0C] != 0) nextSec[0x0C] = 0; // Clear cap protection on newly active test sector
        int nextRow = -1, nextCol = -1;
        ComputeSectorRowCol(sectorsData, sectorsNum, gmType, nextArrIdx, nextRow, nextCol);
        char nextName[96] = {};
        ReadSectorNameSafe(nextSec, nextName, sizeof(nextName));
        float nextPos[3] = {};
        GetSectorStrongpointPos(nextSec, nextPos);
        LogMsg("AutoTestAdvance: captured sector=%u -> next (prevRow=%d prevCol=%d prevName=%s owner=%u->%u | nextSector=%u nextRow=%d nextCol=%d nextName=%s pos=(%.0f,%.0f,%.0f))",
            static_cast<unsigned>(prevIdx), prevRow, prevCol, prevName,
            static_cast<unsigned>(prevOwner), static_cast<unsigned>(capTeam),
            static_cast<unsigned>(nextSec[0x00]), nextRow, nextCol, nextName,
            nextPos[0], nextPos[1], nextPos[2]);
        SnapshotAutoTestSectorBaseline(gs, nextArrIdx, worldTime);
        EmitAutoTestSectorReport(thisGS, "sector_start", worldTime);
    } else {
        LogMsg("AutoTestAdvance: captured sector=%u -> next (prevRow=%d prevCol=%d prevName=%s owner=%u->%u | next=NONE, final sector captured)",
            static_cast<unsigned>(prevIdx), prevRow, prevCol, prevName,
            static_cast<unsigned>(prevOwner), static_cast<unsigned>(capTeam));
        g_autotestSecSnap.valid = false;
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #20a: AOffensiveWarfareGameMode::InitSectors (slot 0x0337A6F0 -> 0x00A91B60)
//   Strictly opt-in: if HLLBotFix\autotest_layout.txt does NOT exist, runs 100% vanilla.
//   When present (e.g. "0,0,0,0,0", "1,1,1,1,1", "2,2,2,2,2"), forces exact per-row
//   strongpoint selection (FrontlineIndex +0x83, Order +0x82 = row*10+col) and refreshes
//   DefenderSectors (+0x5D0) via 0x00A8FF30 before engine calls UpdateCapturableSectors().
// ---------------------------------------------------------------------------
void Hook_Offensive_InitSectors(void* thisGM) {
    if (thisGM && g_fnGetNetMode && g_fnGetNetMode(thisGM) == 2) {
        void** gmVtbl = *reinterpret_cast<void***>(thisGM);
        auto fnGetWorld = IsValidAlignedPtr(gmVtbl)
            ? reinterpret_cast<FnPtr1>(gmVtbl[0x150 / sizeof(void*)]) : nullptr;
        void* world = fnGetWorld ? fnGetWorld(thisGM) : nullptr;
        void* gs = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(thisGM) + 0x280);
        RefreshFactionOverridesFromIni();
        HLLFaction::OnListenServerTick(world, gs, true);
    }
    if (g_fnOrigOffInitSectors) g_fnOrigOffInitSectors(thisGM);
    if (!thisGM || !g_fnGetNetMode || g_fnGetNetMode(thisGM) != 2) return;
    auto* gmBytes = reinterpret_cast<uint8_t*>(thisGM);
    if (*(gmBytes + 0xF0) != 3) return; // ROLE_Authority only

    int wantCols[5] = {};
    if (!ReadAutoTestLayoutFile(wantCols)) return; // Normal play: 100% vanilla random strongpoints!

    void* gs = *reinterpret_cast<void**>(gmBytes + 0x280);
    if (!gs || !g_fnGSStaticClass || !IsA_Fast(gs, g_fnGSStaticClass())) return;
    auto* gsBytes = reinterpret_cast<uint8_t*>(gs);
    uint8_t* sectorsData = *reinterpret_cast<uint8_t**>(gsBytes + 0x368);
    const int32_t sectorsNum = *reinterpret_cast<const int32_t*>(gsBytes + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return;

    int32_t rowArrIdx[5][8];
    int     rowColVal[5][8];
    int     rowCnt[5] = {};

    for (int32_t i = 0; i < sectorsNum; ++i) {
        int row = -1, col = -1;
        if (ComputeSectorRowCol(sectorsData, sectorsNum, 3, i, row, col) && row >= 0 && row < 5) {
            if (rowCnt[row] < 8) {
                rowArrIdx[row][rowCnt[row]] = i;
                rowColVal[row][rowCnt[row]] = col;
                ++rowCnt[row];
            }
        }
    }

    int matchedRows = 0;
    int chosenCols[5] = { -1, -1, -1, -1, -1 };
    for (int r = 0; r < 5; ++r) {
        if (rowCnt[r] <= 0) continue;
        const int want = wantCols[r];
        int pickSlot = -1;
        // 1. Exact column with EnabledForRotation (+0x39) != 0
        for (int k = 0; k < rowCnt[r]; ++k) {
            const uint8_t* s = sectorsData + static_cast<size_t>(rowArrIdx[r][k]) * kFSectorSize;
            if (rowColVal[r][k] == want && s[0x39] != 0) {
                pickSlot = k;
                break;
            }
        }
        // 2. Fallback: nearest valid EnabledForRotation column in row
        if (pickSlot < 0) {
            int bestDiff = 999;
            for (int k = 0; k < rowCnt[r]; ++k) {
                const uint8_t* s = sectorsData + static_cast<size_t>(rowArrIdx[r][k]) * kFSectorSize;
                if (s[0x39] != 0) {
                    const int diff = std::abs(rowColVal[r][k] - want);
                    if (diff < bestDiff) { bestDiff = diff; pickSlot = k; }
                }
            }
        }
        // 3. Last resort: exact column regardless of EnabledForRotation
        if (pickSlot < 0) {
            for (int k = 0; k < rowCnt[r]; ++k) {
                if (rowColVal[r][k] == want) { pickSlot = k; break; }
            }
        }
        if (pickSlot < 0) pickSlot = 0;

        for (int k = 0; k < rowCnt[r]; ++k) {
            uint8_t* s = sectorsData + static_cast<size_t>(rowArrIdx[r][k]) * kFSectorSize;
            if (k == pickSlot) s[0x80] |= 1u;
            else               s[0x80] &= static_cast<uint8_t>(~1u);
        }
        chosenCols[r] = rowColVal[r][pickSlot];
        ++matchedRows;
    }

    if (matchedRows > 0) {
        // Rebuild AOffensiveWarfareGameMode::DefenderSectors (+0x5D0) to match our forced Row-4 strongpoint!
        *reinterpret_cast<int32_t*>(gmBytes + 0x5D8) = 0;
        if (g_fnOffCollectDefSectors) {
            g_fnOffCollectDefSectors(thisGM);
        }
        if (g_fnGSUpdateCapturable) {
            g_fnGSUpdateCapturable(gs);
        }
        const int32_t defSecCount = *reinterpret_cast<const int32_t*>(gmBytes + 0x5D8);

        g_autotestLayoutGS        = gs;
        g_autotestLayoutApplied   = true;
        g_autotestLayoutPosLogged = false;
        g_autotestModeActive      = true;
        for (int r = 0; r < 5; ++r) g_autotestLayoutCols[r] = chosenCols[r];
        InterlockedIncrement64(&g_autotestLayoutCalls);

        LogMsg("AutoTestLayout: forced Offensive layout req=[%d,%d,%d,%d,%d] applied=[%d,%d,%d,%d,%d] matchedRows=%d defSectors=%d totalSectors=%d",
            wantCols[0], wantCols[1], wantCols[2], wantCols[3], wantCols[4],
            chosenCols[0], chosenCols[1], chosenCols[2], chosenCols[3], chosenCols[4],
            matchedRows, defSecCount, sectorsNum);

        for (int r = 0; r < 5; ++r) {
            for (int k = 0; k < rowCnt[r]; ++k) {
                const uint8_t* s = sectorsData + static_cast<size_t>(rowArrIdx[r][k]) * kFSectorSize;
                char nm[96] = {};
                ReadSectorNameSafe(s, nm, sizeof(nm));
                LogMsg("AutoTestLayoutGrid: row=%d col=%d idx=%u inPlay=%u enRot=%u name=%s",
                    r, rowColVal[r][k], static_cast<unsigned>(s[0x00]),
                    static_cast<unsigned>(s[0x80] & 1u), static_cast<unsigned>(s[0x39]), nm);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #20b: AWarfareGameMode::InitSectors (slot 0x03379D08 -> 0x00A8E810)
//   Strictly opt-in: if HLLBotFix\autotest_layout.txt does NOT exist, runs 100% vanilla.
//   When present, invokes native AWarfareGameMode::ApplyCustomSectorLayout (0x00A8D1E0)
//   with UE4-allocated FStrings for the chosen 5-row layout.
// ---------------------------------------------------------------------------
void Hook_Warfare_InitSectors(void* thisGM) {
    if (thisGM && g_fnGetNetMode && g_fnGetNetMode(thisGM) == 2) {
        void** gmVtbl = *reinterpret_cast<void***>(thisGM);
        auto fnGetWorld = IsValidAlignedPtr(gmVtbl)
            ? reinterpret_cast<FnPtr1>(gmVtbl[0x150 / sizeof(void*)]) : nullptr;
        void* world = fnGetWorld ? fnGetWorld(thisGM) : nullptr;
        void* gs = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(thisGM) + 0x280);
        RefreshFactionOverridesFromIni();
        HLLFaction::OnListenServerTick(world, gs, true);
    }
    if (g_fnOrigWarInitSectors) g_fnOrigWarInitSectors(thisGM);
    if (!thisGM || !g_fnGetNetMode || g_fnGetNetMode(thisGM) != 2) return;
    auto* gmBytes = reinterpret_cast<uint8_t*>(thisGM);
    if (*(gmBytes + 0xF0) != 3) return;
    if (!g_fnWarApplyCustomLayout || !g_fnGMMaybeReverseLayout || !g_fnFTextToString ||
        !g_fnTArrayFStringResize || !g_fnTArrayWcharResize) {
        return;
    }

    int wantCols[5] = {};
    if (!ReadAutoTestLayoutFile(wantCols)) return;

    void* gs = *reinterpret_cast<void**>(gmBytes + 0x280);
    if (!gs || !g_fnGSStaticClass || !IsA_Fast(gs, g_fnGSStaticClass())) return;
    auto* gsBytes = reinterpret_cast<uint8_t*>(gs);
    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gsBytes + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gsBytes + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return;

    const uint8_t* pickedSec[5] = {};
    int chosenCols[5] = { -1, -1, -1, -1, -1 };
    int matchedRows = 0;

    for (int r = 0; r < 5; ++r) {
        int32_t candIdx[8];
        int     candCol[8];
        int     cnt = 0;
        for (int32_t i = 0; i < sectorsNum; ++i) {
            int row = -1, col = -1;
            if (ComputeSectorRowCol(sectorsData, sectorsNum, 1, i, row, col) && row == r && cnt < 8) {
                candIdx[cnt] = i;
                candCol[cnt] = col;
                ++cnt;
            }
        }
        if (cnt <= 0) continue;
        int pick = -1;
        for (int k = 0; k < cnt; ++k) {
            const uint8_t* s = sectorsData + static_cast<size_t>(candIdx[k]) * kFSectorSize;
            if (candCol[k] == wantCols[r] && s[0x39] != 0) { pick = k; break; }
        }
        if (pick < 0) {
            for (int k = 0; k < cnt; ++k) {
                if (candCol[k] == wantCols[r]) { pick = k; break; }
            }
        }
        if (pick < 0) pick = 0;
        pickedSec[r]  = sectorsData + static_cast<size_t>(candIdx[pick]) * kFSectorSize;
        chosenCols[r] = candCol[pick];
        ++matchedRows;
    }

    if (matchedRows != 5) {
        LogMsg("AutoTestLayout: Warfare matched only %d/5 rows; keeping vanilla layout", matchedRows);
        return;
    }

    UEFStringArray names{ nullptr, 5, 0 };
    g_fnTArrayFStringResize(&names, 5, 0);
    if (!names.data) return;

    for (int r = 0; r < 5; ++r) {
        names.data[r] = UEFString{ nullptr, 0, 0 };
        const UEFString* src = (*reinterpret_cast<void* const*>(pickedSec[r] + 0x10) != nullptr)
            ? g_fnFTextToString(pickedSec[r] + 0x10) : nullptr;
        if (src && src->data && src->num > 0 && src->num < 256) {
            names.data[r].num = src->num;
            g_fnTArrayWcharResize(&names.data[r], src->num, 0);
            if (names.data[r].data) {
                std::memcpy(names.data[r].data, src->data, static_cast<size_t>(src->num) * sizeof(wchar_t));
            } else {
                names.data[r].num = 0;
            }
        }
    }

    // ApplyCustomSectorLayout (0x00A8D1E0) internally calls MaybeReverseLayout (0x00B2F450);
    // pre-reversing cancels double-reversal so row 0 stays Allied base (Order=0) & row 4 Axis base (Order=4).
    g_fnGMMaybeReverseLayout(thisGM, &names);
    g_fnWarApplyCustomLayout(thisGM, &names); // consumes & frees `names` via UE4 FMemory::Free

    g_autotestLayoutGS        = gs;
    g_autotestLayoutApplied   = true;
    g_autotestLayoutPosLogged = false;
    g_autotestModeActive      = true;
    for (int r = 0; r < 5; ++r) g_autotestLayoutCols[r] = chosenCols[r];
    InterlockedIncrement64(&g_autotestLayoutCalls);

    LogMsg("AutoTestLayout: forced Warfare layout req=[%d,%d,%d,%d,%d] applied=[%d,%d,%d,%d,%d] totalSectors=%d",
        wantCols[0], wantCols[1], wantCols[2], wantCols[3], wantCols[4],
        chosenCols[0], chosenCols[1], chosenCols[2], chosenCols[3], chosenCols[4],
        sectorsNum);

    for (int32_t i = 0; i < sectorsNum; ++i) {
        const uint8_t* s = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        int row = -1, col = -1;
        ComputeSectorRowCol(sectorsData, sectorsNum, 1, i, row, col);
        char nm[96] = {};
        ReadSectorNameSafe(s, nm, sizeof(nm));
        LogMsg("AutoTestLayoutGrid: row=%d col=%d idx=%u inPlay=%u enRot=%u name=%s",
            row, col, static_cast<unsigned>(s[0x00]),
            static_cast<unsigned>(s[0x80] & 1u), static_cast<unsigned>(s[0x39]), nm);
    }
}

void PollClearTanksFlag() {
    if (g_matchLeavingFreeze || g_clearTanksFlagPath[0] == L'\0') return;
    const ULONGLONG now64 = GetTickCount64();
    if (g_lastClearTanksPollMs64 != 0 && (now64 - g_lastClearTanksPollMs64) < 100ULL) return;
    g_lastClearTanksPollMs64 = now64;
    if (GetFileAttributesW(g_clearTanksFlagPath) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(g_clearTanksFlagPath);
    HLLTank::ClearAllTanks();
    const LONG64 n = InterlockedIncrement64(&g_clearTanksCalls);
    LogMsg("ClearAllTanks: consumed clear_tanks.flag -> HLLTank::ClearAllTanks() executed (count=%lld)",
        static_cast<long long>(n));
}

void OnListenServerGameStateFrame(void* thisGS, void* activePC, float deltaSeconds) {
    if (!thisGS || !IsSafeUObjectLive(thisGS) || g_fnGetNetMode(thisGS) != 2) return;

    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    if (*(gs + 0xF0) != 3) return; // Expect ROLE_Authority on ListenServer

    // Unified leave/teardown freeze guard & seamless map-travel detection BEFORE any early return so
    // leaving a match immediately halts all C++ ticks & clears all cached raw UObject* pointers.
    void** gsVtblFrame = *reinterpret_cast<void***>(thisGS);
    auto fnGetWorldFrame = IsValidAlignedPtr(gsVtblFrame)
        ? reinterpret_cast<FnPtr1>(gsVtblFrame[0x150 / sizeof(void*)]) : nullptr;
    void* frameWorld = fnGetWorldFrame ? fnGetWorldFrame(thisGS) : nullptr;
    if (CheckOrUpdateLeaveFreeze(thisGS, frameWorld)) return;

    const float frameWorldTime = frameWorld
        ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(frameWorld) + 0x520) : 0.0f;
    const bool mapChanged = (thisGS != g_activeMapGS) || (frameWorld != g_activeMapWorld) ||
                            (std::isfinite(frameWorldTime) && g_activeMapLastWorldTime > 5.0f &&
                             frameWorldTime < g_activeMapLastWorldTime - 5.0f);
    if (mapChanged) {
        ResetPerMapState(thisGS, frameWorld, std::isfinite(frameWorldTime) ? frameWorldTime : 0.0f, true);
        RefreshFactionOverridesFromIni();
    } else if (std::isfinite(frameWorldTime)) {
        g_activeMapLastWorldTime = frameWorldTime;
    }
    HLLFaction::OnListenServerTick(frameWorld, thisGS, true);

    // Allow multi-human authority when LanEnabled=1 or PvEServerMode=1 (otherwise strict 1-human solo gate).
    auto** roster = *reinterpret_cast<void***>(gs + 0x238);
    const int count = *reinterpret_cast<int*>(gs + 0x240);
    if (!roster || count < 1 || count > 16384) {
        g_soloSingleHumanActive = false;
        g_lastLiveHumans = 0;
        return;
    }
    const int maxAllowedHumans = (g_cfgLanEnabled != 0 || g_cfgPvEServerMode != 0)
        ? std::clamp(g_cfgLanMaxPlayers, 2, 32) : 1;
    int humans = 0;
    for (int i = 0; i < count; ++i) {
        if (roster[i] && !(static_cast<uint8_t*>(roster[i])[0x22A] & 8u) && ++humans > maxAllowedHumans) {
            g_soloSingleHumanActive = false;
            g_lastLiveHumans = humans;
            return;
        }
    }
    g_lastLiveHumans = humans;
    g_soloSingleHumanActive = true;
    if (!g_packagesDumped && g_packagesPath[0] != L'\0' && g_gameBase != 0 &&
        *reinterpret_cast<const uint8_t*>(g_gameBase + ResolveRva(kRva_bNamePoolInitialized)) != 0) {
        g_packagesDumped = true;
        const auto* pool = reinterpret_cast<const uint8_t*>(g_gameBase + ResolveRva(kRva_NamePoolData));
        const uint32_t curBlock  = *reinterpret_cast<const uint32_t*>(pool + 0x08);
        const uint32_t curCursor = *reinterpret_cast<const uint32_t*>(pool + 0x0C);
        if (curBlock < 8192u && curCursor <= 0x20000u) {
            HANDLE hPkg = CreateFileW(g_packagesPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                      nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hPkg != INVALID_HANDLE_VALUE) {
                int dumped = 0;
                char lineBuf[512];
                for (uint32_t bIdx = 0; bIdx <= curBlock; ++bIdx) {
                    const uint8_t* blk = *reinterpret_cast<const uint8_t* const*>(pool + 0x10 + bIdx * sizeof(void*));
                    if (!blk) break;
                    const uint32_t limit = (bIdx < curBlock) ? 0x20000u : curCursor;
                    uint32_t off = 0;
                    while (off + 2u < limit) {
                        const uint16_t hdr = *reinterpret_cast<const uint16_t*>(blk + off);
                        const uint32_t slen = hdr >> 6;
                        if (slen == 0) break;
                        const bool wide = (hdr & 1u) != 0;
                        const uint32_t stepBytes = (2u + (wide ? slen * 2u : slen) + 1u) & ~1u;
                        if (off + stepBytes > limit) break;
                        if (!wide && slen > 25u && slen < 220u) {
                            const char* s = reinterpret_cast<const char*>(blk + off + 2u);
                            const bool isVeh = (std::memcmp(s, "/Game/Blueprints/Vehicles/", 26) == 0);
                            const bool isWpn = !isVeh && (std::memcmp(s, "/Game/Blueprints/Weapons/", 25) == 0);
                            if ((isVeh || isWpn) && std::memchr(s, '.', slen) == nullptr && s[slen - 1] != '/') {
                                int slash = static_cast<int>(slen) - 1;
                                while (slash >= 0 && s[slash] != '/') --slash;
                                const int baseLen = static_cast<int>(slen) - (slash + 1);
                                if (baseLen > 2 && baseLen < 120) {
                                    char keyLow[136];
                                    for (int k = 0; k < baseLen; ++k) {
                                        unsigned char ch = static_cast<unsigned char>(s[slash + 1 + k]);
                                        keyLow[k] = static_cast<char>((ch >= 'A' && ch <= 'Z') ? (ch + 32) : ch);
                                    }
                                    if (baseLen >= 2 && keyLow[baseLen - 2] == '_' && keyLow[baseLen - 1] == 'c') {
                                        keyLow[baseLen] = '\0';
                                    } else {
                                        keyLow[baseLen] = '_';
                                        keyLow[baseLen + 1] = 'c';
                                        keyLow[baseLen + 2] = '\0';
                                    }
                                    const int outLen = std::snprintf(lineBuf, sizeof(lineBuf), "%s\t%.*s\n",
                                                                     keyLow, static_cast<int>(slen), s);
                                    if (outLen > 0 && outLen < static_cast<int>(sizeof(lineBuf))) {
                                        DWORD wr = 0;
                                        WriteFile(hPkg, lineBuf, static_cast<DWORD>(outLen), &wr, nullptr);
                                        ++dumped;
                                    }
                                }
                            }
                        }
                        off += stepBytes;
                    }
                }
                CloseHandle(hPkg);
                LogMsg("Indexed %d cooked vehicle/weapon Blueprint packages into packages.tsv", dumped);
            }
        }
    }
    const DWORD nowMs = GetTickCount();
    PollAutoTestTimeDilation(thisGS, frameWorld, nowMs);
    if ((!g_lastSoloPollMs || nowMs - g_lastSoloPollMs >= 750u) && g_soloSettings[0]) {
        g_lastSoloPollMs = nowMs;

        // P1-3: Single GetFileAttributesExW mtime+size check; ONLY on change do ONE ReadFile into memory!
        bool soloChanged = !g_soloIniLoadedOnce;
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(g_soloSettings, GetFileExInfoStandard, &fad)) {
            const uint64_t fsize = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) |
                                   static_cast<uint64_t>(fad.nFileSizeLow);
            if (!g_soloIniHaveMeta ||
                fad.ftLastWriteTime.dwLowDateTime  != g_soloIniLastWrite.dwLowDateTime ||
                fad.ftLastWriteTime.dwHighDateTime != g_soloIniLastWrite.dwHighDateTime ||
                fsize != g_soloIniLastSize) {
                // Atomic parse into temporary map BEFORE updating metadata/cache so a transient
                // sharing violation during FieldPanel.cs File.Replace never wipes g_soloIniCache
                // or suppresses retry on the next poll.
                HANDLE hIni = CreateFileW(g_soloSettings, GENERIC_READ,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (hIni != INVALID_HANDLE_VALUE) {
                    std::unordered_map<std::string, int> parsedCache;
                    const DWORD toRead = static_cast<DWORD>(std::min<uint64_t>(fsize, 262144ULL));
                    bool readOk = (toRead == 0);
                    std::vector<uint8_t> raw(toRead);
                    DWORD got = 0;
                    if (toRead > 0 && ReadFile(hIni, raw.data(), toRead, &got, nullptr) && got > 0) {
                        readOk = true;
                        std::string text;
                        if (got >= 2 && raw[0] == 0xFFu && raw[1] == 0xFEu) {
                            // UTF-16LE BOM -> narrow ASCII for INI keys/numbers
                            const size_t wcnt = (got - 2u) / 2u;
                            text.reserve(wcnt);
                            for (size_t i = 0; i < wcnt; ++i) {
                                const uint16_t ch = static_cast<uint16_t>(raw[2u + i * 2u]) |
                                                    (static_cast<uint16_t>(raw[3u + i * 2u]) << 8);
                                text.push_back(ch < 128u ? static_cast<char>(ch) : '?');
                            }
                        } else {
                            size_t start = (got >= 3 && raw[0] == 0xEFu && raw[1] == 0xBBu && raw[2] == 0xBFu) ? 3u : 0u;
                            text.assign(reinterpret_cast<const char*>(raw.data() + start), got - start);
                        }

                        bool inSoloSection = false;
                        size_t pos = 0;
                        while (pos < text.size()) {
                            size_t nl = text.find('\n', pos);
                            if (nl == std::string::npos) nl = text.size();
                            size_t lineStart = pos;
                            size_t lineEnd   = nl;
                            pos = (nl < text.size()) ? (nl + 1u) : nl;
                            while (lineStart < lineEnd && (text[lineStart] == ' ' || text[lineStart] == '\t' || text[lineStart] == '\r')) ++lineStart;
                            while (lineEnd > lineStart && (text[lineEnd - 1] == ' ' || text[lineEnd - 1] == '\t' || text[lineEnd - 1] == '\r')) --lineEnd;
                            if (lineStart >= lineEnd) continue;
                            const char first = text[lineStart];
                            if (first == ';' || first == '#') continue;
                            if (first == '[') {
                                size_t closeB = text.find(']', lineStart + 1u);
                                if (closeB != std::string::npos && closeB < lineEnd) {
                                    std::string sec = text.substr(lineStart + 1u, closeB - (lineStart + 1u));
                                    inSoloSection = StrEqualsCI_Local(sec.c_str(), "Solo");
                                }
                                continue;
                            }
                            if (!inSoloSection) continue;
                            size_t eq = text.find('=', lineStart);
                            if (eq == std::string::npos || eq >= lineEnd) continue;
                            size_t kEnd = eq;
                            while (kEnd > lineStart && (text[kEnd - 1] == ' ' || text[kEnd - 1] == '\t')) --kEnd;
                            size_t vStart = eq + 1u;
                            while (vStart < lineEnd && (text[vStart] == ' ' || text[vStart] == '\t')) ++vStart;
                            if (kEnd <= lineStart || vStart >= lineEnd) continue;

                            std::string key;
                            key.reserve(kEnd - lineStart);
                            for (size_t i = lineStart; i < kEnd; ++i) {
                                unsigned char ch = static_cast<unsigned char>(text[i]);
                                key.push_back(static_cast<char>((ch >= 'A' && ch <= 'Z') ? (ch + 32) : ch));
                            }
                            char valBuf[32] = {};
                            const size_t vLen = std::min<size_t>(lineEnd - vStart, sizeof(valBuf) - 1u);
                            std::memcpy(valBuf, text.data() + vStart, vLen);
                            char* endPtr = nullptr;
                            const long parsed = std::strtol(valBuf, &endPtr, 10);
                            if (endPtr != valBuf) {
                                parsedCache[key] = static_cast<int>(parsed);
                            }
                        }
                    }
                    CloseHandle(hIni);
                    if (readOk) {
                        g_soloIniHaveMeta  = true;
                        g_soloIniLastWrite = fad.ftLastWriteTime;
                        g_soloIniLastSize  = fsize;
                        g_soloIniCache     = std::move(parsedCache);
                        soloChanged        = true;
                    }
                }
            }
        } else if (g_soloIniHaveMeta) {
            g_soloIniHaveMeta = false;
            g_soloIniCache.clear();
            soloChanged = true;
        }

        if (soloChanged) {
            g_soloIniLoadedOnce = true;
            auto setting = [](const char* nameLower, int def, int lo, int hi) {
                auto it = g_soloIniCache.find(nameLower);
                if (it == g_soloIniCache.end()) return def;
                const int n = it->second;
                return (n >= lo && n <= hi) ? n : def;
            };
            auto& config = HLLAI::GetConfig();
            const int newDiffPct = setting("difficulty", 140, 40, 300);
            config.difficulty = newDiffPct * 0.01f;
            const int newTankSpawnDistM = setting("tankspawndist", 360, 150, 600);
            config.tankSpawnDistM = newTankSpawnDistM;
            const bool newOffFlankGR = (setting("offflankgr", 1, 0, 1) != 0);
            config.enableOffFlankGR = newOffFlankGR;
            const int newOffFlankGrSec = setting("offflankgrsec", 300, 30, 900);
            config.offFlankGrSec = newOffFlankGrSec;
            const int newFlankGrTestDelay = setting("flankgrtestdelay", 0, 0, 600);
            config.flankGrTestDelaySec = newFlankGrTestDelay;
            if (!g_r15CfgLogged ||
                newDiffPct != g_lastLoggedDiffPct ||
                newTankSpawnDistM != g_lastLoggedTankSpwDist ||
                (newOffFlankGR ? 1 : 0) != g_lastLoggedOffFlankGR ||
                newOffFlankGrSec != g_lastLoggedOffFlankGrSec ||
                newFlankGrTestDelay != g_lastLoggedFlankDelay) {
                const bool wasLogged = g_r15CfgLogged;
                const int prevOffFlankGrSec = g_lastLoggedOffFlankGrSec;
                g_r15CfgLogged            = true;
                g_lastLoggedDiffPct       = newDiffPct;
                g_lastLoggedTankSpwDist   = newTankSpawnDistM;
                g_lastLoggedOffFlankGR    = newOffFlankGR ? 1 : 0;
                g_lastLoggedOffFlankGrSec = newOffFlankGrSec;
                g_lastLoggedFlankDelay    = newFlankGrTestDelay;
                LogMsg("SoloConfig: Difficulty=%d%% TankSpawnDist=%dm OffFlankGR=%d OffFlankGRSec=%ds FlankGRTestDelay=%ds",
                    newDiffPct, newTankSpawnDistM, newOffFlankGR ? 1 : 0, newOffFlankGrSec, newFlankGrTestDelay);
                if (wasLogged && prevOffFlankGrSec != newOffFlankGrSec) {
                    LogMsg("OffFlankGRSec updated live: %ds -> %ds", prevOffFlankGrSec, newOffFlankGrSec);
                }
            }
            const int newBotFireRatePct = setting("botfirerate", 100, 25, 300);
            config.botFireRateScale = newBotFireRatePct * 0.01f;
            if (!g_botFireRateCfgLogged || newBotFireRatePct != g_lastLoggedBotFireRatePct) {
                const int prevPct = g_lastLoggedBotFireRatePct;
                g_lastLoggedBotFireRatePct = newBotFireRatePct;
                if (!g_botFireRateCfgLogged) {
                    g_botFireRateCfgLogged = true;
                    LogMsg("SoloConfig: BotFireRate=%d%%", newBotFireRatePct);
                } else {
                    LogMsg("BotFireRate updated live: %d%% -> %d%%", prevPct, newBotFireRatePct);
                }
            }
            const int newAutoBurstInt = setting("autoburstinterval", 4, 0, 10);
            config.autoBurstIntervalSec = newAutoBurstInt;
            if (!g_autoBurstCfgLogged || newAutoBurstInt != g_lastLoggedAutoBurstInt) {
                const int prevBurst = g_lastLoggedAutoBurstInt;
                g_lastLoggedAutoBurstInt = newAutoBurstInt;
                if (!g_autoBurstCfgLogged) {
                    g_autoBurstCfgLogged = true;
                    LogMsg("SoloConfig: AutoBurstInterval=%ds", newAutoBurstInt);
                } else {
                    LogMsg("AutoBurstInterval updated live: %ds -> %ds", prevBurst, newAutoBurstInt);
                }
            }
            config.botHealth = setting("bothealth", 100, 10, 500);
            config.ammoMode = setting("ammo", 1, 0, 2);
            const int newBotAmmoMode = setting("botammo", 1, 0, 2);
            if (!g_botAmmoCfgLogged || newBotAmmoMode != config.botAmmoMode) {
                const int prevBotAmmoMode = config.botAmmoMode;
                config.botAmmoMode = newBotAmmoMode;
                if (!g_botAmmoCfgLogged) {
                    g_botAmmoCfgLogged = true;
                    LogMsg("SoloConfig: BotAmmo=%d (0=Finite, 1=Reserve+Reload, 2=InfClip)", newBotAmmoMode);
                } else {
                    LogMsg("BotAmmo mode updated live: %d -> %d", prevBotAmmoMode, newBotAmmoMode);
                }
            }
            config.atAmmoMode = setting("atammo", 1, 0, 2);
            const float newSpdScale = setting("playerspeed", 100, 50, 300) * .01f;
            if (std::fabs(newSpdScale - config.playerSpeedScale) > 0.005f) {
                LogMsg("PlayerSpeed scale updated: %.0f%% -> %.0f%%",
                    config.playerSpeedScale * 100.0f, newSpdScale * 100.0f);
            }
            config.playerSpeedScale = newSpdScale;
            auto& tcfg = HLLTank::GetConfig();
            tcfg.difficulty = config.difficulty;
            const bool newTanksEn = setting("tanksenabled", 1, 0, 1) != 0;
            if (newTanksEn != tcfg.tanksEnabled) {
                LogMsg("TanksEnabled updated: %d -> %d", tcfg.tanksEnabled ? 1 : 0, newTanksEn ? 1 : 0);
            }
            tcfg.tanksEnabled = newTanksEn;
            const bool newSpgEn = setting("spgenabled", 1, 0, 1) != 0;
            tcfg.spgEnabled = newSpgEn;
            const bool newForbidAt = setting("forbidaiatweapons", 0, 0, 1) != 0;
            config.forbidAiAtWeapons = newForbidAt;
            const int newPlayerTankGod = setting("playertankgod", 0, 0, 1);
            g_cfgPlayerTankGod = newPlayerTankGod;
            const bool newDefSpGrRespawn = setting("defspgrrespawn", 1, 0, 1) != 0;
            const int  newDefSpGrSec     = setting("defspgrrespawnsec", 120, 30, 900);
            config.enableDefSpGrRespawn  = newDefSpGrRespawn;
            config.defSpGrRespawnSec     = newDefSpGrSec;
            const int newAllowBombTankGr = setting("allowbombtankdestroygr", 1, 0, 1);
            g_cfgAllowBombTankDestroyGR  = newAllowBombTankGr;
            const int newTankAmmo        = HLLAI::NormalizeTankAmmoMode(setting("tankammo", 0, 0, 2));
            g_cfgTankAmmo                = newTankAmmo;
            if (!g_req25CfgLogged ||
                newSpgEn != g_lastLoggedSpgEnabled ||
                newForbidAt != g_lastLoggedForbidAt ||
                newPlayerTankGod != g_lastLoggedPlayerTankGod ||
                newDefSpGrRespawn != g_lastLoggedDefSpGrRespawn ||
                newDefSpGrSec != g_lastLoggedDefSpGrSec ||
                newAllowBombTankGr != g_lastLoggedAllowBombTankGr ||
                newTankAmmo != g_lastLoggedTankAmmo) {
                g_req25CfgLogged            = true;
                g_lastLoggedSpgEnabled      = newSpgEn;
                g_lastLoggedForbidAt        = newForbidAt;
                g_lastLoggedPlayerTankGod   = newPlayerTankGod;
                g_lastLoggedDefSpGrRespawn  = newDefSpGrRespawn;
                g_lastLoggedDefSpGrSec      = newDefSpGrSec;
                g_lastLoggedAllowBombTankGr = newAllowBombTankGr;
                g_lastLoggedTankAmmo        = newTankAmmo;
                LogMsg("SoloConfig: SpgEnabled=%d ForbidAiAtWeapons=%d PlayerTankGod=%d DefSpGrRespawn=%d(%ds) AllowBombTankDestroyGR=%d TankAmmo=%d",
                    newSpgEn ? 1 : 0, newForbidAt ? 1 : 0, newPlayerTankGod,
                    newDefSpGrRespawn ? 1 : 0, newDefSpGrSec, newAllowBombTankGr, newTankAmmo);
            }
            const int prevFreeTeamSwitch   = g_cfgFreeTeamSwitch;
            const int prevInstantFreeBuild = g_cfgInstantFreeBuild;
            const int newFreeTeamSwitch    = setting("freeteamswitch", 1, 0, 1);
            const int newInstantFreeBuild  = setting("instantfreebuild", 1, 0, 1);
            const int newFreeSatchelPlace  = setting("freesatchelplace", 1, 0, 1);
            const int newFactionTeam1      = setting("factionteam1", 0, 0, HLLFaction::kOptMax);
            const int newFactionTeam2      = setting("factionteam2", 0, 0, HLLFaction::kOptMax);
            g_cfgFreeTeamSwitch   = newFreeTeamSwitch;
            g_cfgInstantFreeBuild = newInstantFreeBuild;
            g_cfgFreeSatchelPlace = newFreeSatchelPlace;
            g_cfgFactionTeam1     = newFactionTeam1;
            g_cfgFactionTeam2     = newFactionTeam2;
            HLLFaction::SetOverrides(newFactionTeam1, newFactionTeam2);
            const int newLanEnabled       = setting("lanenabled", 0, 0, 1);
            const int newPvEServerMode    = setting("pveservermode", 0, 0, 1);
            const int newLanMaxPlayers    = setting("lanmaxplayers", 16, 2, 32);
            const int newLanForceSameTeam = setting("lanforcesameteam", 1, 0, 1);
            g_cfgLanEnabled       = newLanEnabled;
            g_cfgPvEServerMode    = newPvEServerMode;
            g_cfgLanMaxPlayers    = newLanMaxPlayers;
            g_cfgLanForceSameTeam = newLanForceSameTeam;
            if (g_soloSettings[0] != L'\0') {
                GetPrivateProfileStringW(L"Solo", L"LanPassword", L"", g_cfgLanPassword,
                    static_cast<DWORD>(sizeof(g_cfgLanPassword) / sizeof(wchar_t)), g_soloSettings);
            }
            if (!g_lanCfgLogged ||
                newLanEnabled != g_lastLoggedLanEnabled ||
                newPvEServerMode != g_lastLoggedPvEServer ||
                newLanMaxPlayers != g_lastLoggedLanMaxPlayers) {
                g_lanCfgLogged            = true;
                g_lastLoggedLanEnabled    = newLanEnabled;
                g_lastLoggedPvEServer     = newPvEServerMode;
                g_lastLoggedLanMaxPlayers = newLanMaxPlayers;
                LogMsg("[LAN] SoloConfig: LanEnabled=%d PvEServerMode=%d LanMaxPlayers=%d ForceSameTeam=%d HasPassword=%d",
                    newLanEnabled, newPvEServerMode, newLanMaxPlayers, newLanForceSameTeam,
                    g_cfgLanPassword[0] != L'\0' ? 1 : 0);
            }
            if (newFreeTeamSwitch != prevFreeTeamSwitch) {
                ApplyTeamSwitchSandbox(thisGS, newFreeTeamSwitch != 0);
            }
            if (newInstantFreeBuild != prevInstantFreeBuild) {
                ReapplyAllTrackedDispensers(newInstantFreeBuild != 0);
                if (frameWorld && IsSafeUObjectLive(frameWorld)) {
                    SyncUpgradeDataSupplies(frameWorld, newInstantFreeBuild != 0, true);
                }
            }
            if (!g_p2NewCfgLogged ||
                newFreeTeamSwitch != g_lastLoggedFreeTeamSwitch ||
                newInstantFreeBuild != g_lastLoggedInstantFreeBuild ||
                newFreeSatchelPlace != g_lastLoggedFreeSatchelPlace ||
                newFactionTeam1 != g_lastLoggedFactionTeam1 ||
                newFactionTeam2 != g_lastLoggedFactionTeam2) {
                g_p2NewCfgLogged             = true;
                g_lastLoggedFreeTeamSwitch   = newFreeTeamSwitch;
                g_lastLoggedInstantFreeBuild = newInstantFreeBuild;
                g_lastLoggedFreeSatchelPlace = newFreeSatchelPlace;
                g_lastLoggedFactionTeam1     = newFactionTeam1;
                g_lastLoggedFactionTeam2     = newFactionTeam2;
                LogMsg("SoloConfig(P2): FreeTeamSwitch=%d InstantFreeBuild=%d FreeSatchelPlace=%d FactionTeam1=%d FactionTeam2=%d",
                    newFreeTeamSwitch, newInstantFreeBuild, newFreeSatchelPlace,
                    newFactionTeam1, newFactionTeam2);
            }
            tcfg.tankRangeCm = static_cast<float>(setting("tankrange", 300, 30, 800)) * 100.0f;
            const bool newArmorBalance = setting("armorbalance", 1, 0, 1) != 0;
            const int  newBalanceScore = setting("balancescore", 6, 3, 12);
            tcfg.enableArmorBalance = newArmorBalance;
            tcfg.balanceScoreThresh = static_cast<float>(newBalanceScore);
            if (!g_armorBalanceCfgLogged ||
                newArmorBalance != g_lastLoggedArmorBalance ||
                newBalanceScore != g_lastLoggedBalanceScore) {
                const bool prevAb = g_lastLoggedArmorBalance;
                const int  prevBs = g_lastLoggedBalanceScore;
                g_lastLoggedArmorBalance = newArmorBalance;
                g_lastLoggedBalanceScore = newBalanceScore;
                if (!g_armorBalanceCfgLogged) {
                    g_armorBalanceCfgLogged = true;
                    LogMsg("SoloConfig: ArmorBalance=%d BalanceScore=%d",
                        newArmorBalance ? 1 : 0, newBalanceScore);
                } else {
                    LogMsg("ArmorBalance updated live: %d->%d BalanceScore=%d->%d",
                        prevAb ? 1 : 0, newArmorBalance ? 1 : 0, prevBs, newBalanceScore);
                }
            }
            const bool newTankIgnoreArmor = setting("tankignorearmor", 0, 0, 1) != 0;
            if (!g_tankIgnoreArmorLogged || newTankIgnoreArmor != tcfg.tankIgnoreArmor) {
                const bool prevIgnore = tcfg.tankIgnoreArmor;
                tcfg.tankIgnoreArmor = newTankIgnoreArmor;
                if (!g_tankIgnoreArmorLogged) {
                    g_tankIgnoreArmorLogged = true;
                    LogMsg("SoloConfig: TankIgnoreArmor=%d", newTankIgnoreArmor ? 1 : 0);
                } else {
                    LogMsg("TankIgnoreArmor updated: %d -> %d", prevIgnore ? 1 : 0, newTankIgnoreArmor ? 1 : 0);
                }
            }
            g_cfgFreeRoles   = setting("freeroles", 1, 0, 1);
            g_cfgHitSound    = setting("hitsound", 1, 0, 1);

            const int newWarfareMin   = setting("warfare",   0, 0, 360);
            const int newOffensiveMin = setting("offensive", 0, 0, 180);
            const int newSkirmishMin  = setting("skirmish",  0, 0, 180);
            if (!g_timerCfgLogged ||
                newWarfareMin != g_cfgTimerWarfare ||
                newOffensiveMin != g_cfgTimerOffensive ||
                newSkirmishMin != g_cfgTimerSkirmish) {
                g_timerCfgLogged    = true;
                g_cfgTimerWarfare   = newWarfareMin;
                g_cfgTimerOffensive = newOffensiveMin;
                g_cfgTimerSkirmish  = newSkirmishMin;
                LogMsg("SoloTimer config: Warfare=%dm Offensive=%dm Skirmish=%dm",
                       g_cfgTimerWarfare, g_cfgTimerOffensive, g_cfgTimerSkirmish);
            }

            // Modular Performance Profile (0=Vanilla..5=Extreme, 6=Custom) + 7 Bot + 6 World Render + UI Cull options
            const int perfProfile = setting("perfprofile", 2, 0, 6);
            const int presetBase  = (perfProfile >= 0 && perfProfile <= 5) ? perfProfile : 2;
            const HLLSig::PerfSettings defBot   = HLLSig::MakePresetPerfSettings(presetBase);
            const WorldRenderSettings  defWorld = MakePresetWorldRender(presetBase);

            HLLSig::PerfSettings newBotPerf{};
            newBotPerf.profile       = perfProfile;
            newBotPerf.animRate      = setting("perfanimrate",      defBot.animRate,      0, 5);
            newBotPerf.offscreenCull = setting("perfoffscreencull", defBot.offscreenCull, 0, 1);
            newBotPerf.botShadow     = setting("perfbotshadow",     defBot.botShadow,     0, 4);
            newBotPerf.botLod        = setting("perfbotlod",        defBot.botLod,        0, 3);
            newBotPerf.aiThink       = setting("perfaithink",       defBot.aiThink,       0, 4);
            newBotPerf.corpseMode    = setting("perfcorpse",        defBot.corpseMode,    0, 3);
            newBotPerf.autoGov       = setting("perfautogov",       defBot.autoGov,       0, 1);
            const bool botPerfChanged = (!g_botPerfCfgLogged || newBotPerf != config.perf);
            if (botPerfChanged) {
                g_botPerfCfgLogged = true;
                config.perf = newBotPerf;
                config.perfVersion++;
                LogMsg("BotPerf config: profile=%d anim=%d offCull=%d shadow=%d lod=%d aiThink=%d corpse=%d autoGov=%d (ver=%u)",
                       newBotPerf.profile, newBotPerf.animRate, newBotPerf.offscreenCull, newBotPerf.botShadow,
                       newBotPerf.botLod, newBotPerf.aiThink, newBotPerf.corpseMode, newBotPerf.autoGov,
                       config.perfVersion);
            }

            WorldRenderSettings newWorldPerf{};
            newWorldPerf.grass          = setting("perfgrass",          defWorld.grass,          0, 4);
            newWorldPerf.foliage        = setting("perffoliage",        defWorld.foliage,        0, 3);
            newWorldPerf.worldShadow    = setting("perfworldshadow",    defWorld.worldShadow,    0, 3);
            newWorldPerf.postFx         = setting("perfpostfx",         defWorld.postFx,         0, 3);
            newWorldPerf.sceneParticles = setting("perfsceneparticles", defWorld.sceneParticles, 0, 3);
            newWorldPerf.screenPct      = setting("perfscreenpct",      defWorld.screenPct,      50, 100);
            if (!g_worldPerfApplied || newWorldPerf != g_worldPerfCfg || botPerfChanged) {
                g_worldPerfCfg     = newWorldPerf;
                g_worldPerfApplied = true;
                g_lastFoliageScanMs = nowMs;
                ApplyWorldRenderSettings(frameWorld, g_worldPerfCfg, true);
            }

            const int newMapIconCull   = setting("perfmapiconcull",   1, 0, 1);
            const int newFarMarkerCull = setting("perffarmarkercull", 0, 0, 1);
            if (!g_perfExtraCfgLogged || newMapIconCull != g_cfgPerfMapIconCull || newFarMarkerCull != g_cfgPerfFarMarkerCull) {
                g_perfExtraCfgLogged   = true;
                g_cfgPerfMapIconCull   = newMapIconCull;
                g_cfgPerfFarMarkerCull = newFarMarkerCull;
                LogMsg("PerfExtra config: PerfScreenPct=%d PerfMapIconCull=%d PerfFarMarkerCull=%d",
                       g_worldPerfCfg.screenPct, g_cfgPerfMapIconCull, g_cfgPerfFarMarkerCull);
            }

            const int newAiCmd     = setting("aicommander", 1, 0, 1);
            const int newAllowBmb  = setting("aicmdallowbomb", 1, 0, 1);
            const int newAllowPrec = setting("aicmdallowprecision", 1, 0, 1);
            const int newAllowStr  = setting("aicmdallowstrafe", 1, 0, 1);
            const int newAllowArt  = setting("aicmdallowarty", 1, 0, 1);
            const int newBombCd    = setting("aicmdbombcd", 0, 0, 1200);
            const int newPrecCd    = setting("aicmdprecisioncd", 0, 0, 1200);
            const int newStrafeCd  = setting("aicmdstrafecd", 0, 0, 1200);
            const int newArtyCd    = setting("aicmdartycd", 0, 0, 1200);
            const int newFreq      = setting("aicmdfreq", 100, 25, 300);
            if (!g_aiCmdCfgLogged ||
                newAiCmd != g_cfgAiCommander || newAllowBmb != g_cfgAiCmdAllowBomb ||
                newAllowPrec != g_cfgAiCmdAllowPrecision ||
                newAllowStr != g_cfgAiCmdAllowStrafe || newAllowArt != g_cfgAiCmdAllowArty ||
                newBombCd != g_cfgAiCmdBombCd || newPrecCd != g_cfgAiCmdPrecisionCd ||
                newStrafeCd != g_cfgAiCmdStrafeCd ||
                newArtyCd != g_cfgAiCmdArtyCd || newFreq != g_cfgAiCmdFreq) {
                g_aiCmdCfgLogged         = true;
                g_cfgAiCommander         = newAiCmd;
                g_cfgAiCmdAllowBomb      = newAllowBmb;
                g_cfgAiCmdAllowPrecision = newAllowPrec;
                g_cfgAiCmdAllowStrafe    = newAllowStr;
                g_cfgAiCmdAllowArty      = newAllowArt;
                g_cfgAiCmdBombCd         = newBombCd;
                g_cfgAiCmdPrecisionCd    = newPrecCd;
                g_cfgAiCmdStrafeCd       = newStrafeCd;
                g_cfgAiCmdArtyCd         = newArtyCd;
                g_cfgAiCmdFreq           = newFreq;
                LogMsg("AICommander config: en=%d allow(bomb=%d prec=%d strafe=%d arty=%d) cd(bomb=%ds prec=%ds strafe=%ds arty=%ds) freq=%d%%",
                    g_cfgAiCommander, g_cfgAiCmdAllowBomb, g_cfgAiCmdAllowPrecision, g_cfgAiCmdAllowStrafe, g_cfgAiCmdAllowArty,
                    g_cfgAiCmdBombCd, g_cfgAiCmdPrecisionCd, g_cfgAiCmdStrafeCd, g_cfgAiCmdArtyCd, g_cfgAiCmdFreq);
            }

            const int newCmdMaxStrikes = setting("cmdmaxstrikes", 5, 1, 50);
            if (!g_cmdMaxStrikesLogged || newCmdMaxStrikes != g_cfgCmdMaxStrikes) {
                const int prevMax = g_cfgCmdMaxStrikes;
                g_cfgCmdMaxStrikes   = newCmdMaxStrikes;
                g_cmdMaxStrikesDirty = true;
                if (!g_cmdMaxStrikesLogged) {
                    g_cmdMaxStrikesLogged = true;
                    LogMsg("SoloConfig: CmdMaxStrikes=%d", g_cfgCmdMaxStrikes);
                } else {
                    LogMsg("CmdMaxStrikes updated live: %d -> %d", prevMax, g_cfgCmdMaxStrikes);
                }
            }

            const int newMapInf = setting("mapenemyinfantry", 1, 0, 1);
            const int newMapVeh = setting("mapenemyvehicles", 1, 0, 1);
            const int newMapSpw = setting("mapenemyspawns", 1, 0, 1);
            g_cfgUniformMode         = setting("uniformmode", 0, 0, 1);
            g_cfgBotHeadMode         = setting("botheadmode", 0, 0, 6);
            g_cfgGerUniform          = setting("geruniform", 0, 0, 6);
            g_cfgUsUniform           = setting("usuniform", 0, 0, 5);
            g_cfgRusUniform          = setting("rusuniform", 0, 0, 9);
            g_cfgGerHelmet           = setting("gerhelmet", 0, 0, 8);
            g_cfgUsHelmet            = setting("ushelmet", 0, 0, 6);
            g_cfgRusHelmet           = setting("rushelmet", 0, 0, 6);
            g_cfgGbHelmet            = setting("gbhelmet", 0, 0, 2);
            g_cfgDakHelmet           = setting("dakhelmet", 0, 0, 3);
            g_cfgGbDesertHelmet      = setting("gbdeserthelmet", 0, 0, 2);
            g_cfgLanHumanTeam        = setting("lanhumanteam", 0, 0, 2);
            g_cfgLanHumanReplacesBot = setting("lanhumanreplacesbot", 1, 0, 1);
            g_cfgPlayerGod           = setting("playergod", 0, 0, 1);
            g_cfgForbidAiAtWeapons   = newForbidAt ? 1 : 0;
            g_cfgAiInfantryOnly      = setting("aiinfantryonly", 0, 0, 1);
            g_cfgFriendlyFire        = setting("friendlyfire", 0, 0, 2);
            g_cfgPerfCorpse          = setting("perfcorpse", 0, 0, 3);
            const int newTankBattle    = setting("tankbattlemode", 0, 0, 1);
            const int newTbBaseTanks   = setting("tankbattlebasetanks", 5, 1, 999);
            const int newTbBaseTeam1   = setting("tankbattlebasetanksteam1", newTbBaseTanks, 1, 999);
            const int newTbBaseTeam2   = setting("tankbattlebasetanksteam2", newTbBaseTanks, 1, 999);
            const int newTbMaxTanks    = setting("tankbattlemaxtanks", 0, 0, 999);
            const int newTbDiff        = setting("tankbattledifficulty", 1, 0, 2);
            const int newFastRepair    = setting("fastvehiclerepair", 0, 0, 1);
            g_cfgCapture               = setting("capture", 0, 0, 600);
            // Tank Battle Mode is mutually exclusive with Zombie Mode (TankBattleMode takes precedence if both set)
            const int newZombieTeam  = (newTankBattle != 0) ? 0 : setting("zombieteam", 0, 0, 2);
            const int newZombieSpd   = setting("zombiespeedpct", 125, 80, 200);
            const int newZombieCap   = setting("zombiecapmult", 250, 100, 500);
            if (!g_tankBattleCfgLogged || newTankBattle != g_cfgTankBattleMode ||
                newTbBaseTanks != g_cfgTankBattleBaseTanks ||
                newTbBaseTeam1 != g_cfgTankBattleBaseTanksTeam1 ||
                newTbBaseTeam2 != g_cfgTankBattleBaseTanksTeam2 ||
                newTbMaxTanks != g_cfgTankBattleMaxTanks ||
                newTbDiff != g_cfgTankBattleDifficulty || newFastRepair != g_cfgFastVehicleRepair) {
                g_tankBattleCfgLogged          = true;
                g_cfgTankBattleMode            = newTankBattle;
                g_cfgTankBattleBaseTanks       = newTbBaseTanks;
                g_cfgTankBattleBaseTanksTeam1  = newTbBaseTeam1;
                g_cfgTankBattleBaseTanksTeam2  = newTbBaseTeam2;
                g_cfgTankBattleMaxTanks        = newTbMaxTanks;
                g_cfgTankBattleDifficulty      = newTbDiff;
                g_cfgFastVehicleRepair         = newFastRepair;
                tcfg.tankBattleMode            = (newTankBattle != 0);
                tcfg.tankBattleBaseTanks       = newTbBaseTanks;
                tcfg.tankBattleBaseTanksTeam1  = newTbBaseTeam1;
                tcfg.tankBattleBaseTanksTeam2  = newTbBaseTeam2;
                tcfg.tankBattleMaxTanks        = newTbMaxTanks;
                tcfg.tankBattleDifficulty      = static_cast<uint8_t>(newTbDiff);
                if (tcfg.tankBattleMode) {
                    tcfg.tanksEnabled    = true;
                    tcfg.tankIgnoreArmor = false;
                }
                LogMsg("TankBattleMod config: TankBattleMode=%d BaseTanks=%d (T1=%d T2=%d) MaxTanks=%d(0=Inf) Diff=%d FastVehicleRepair=%d (effectiveFastRepair=%d)",
                    g_cfgTankBattleMode, g_cfgTankBattleBaseTanks,
                    g_cfgTankBattleBaseTanksTeam1, g_cfgTankBattleBaseTanksTeam2,
                    g_cfgTankBattleMaxTanks, g_cfgTankBattleDifficulty, g_cfgFastVehicleRepair,
                    (g_cfgFastVehicleRepair != 0 || g_cfgTankBattleMode != 0) ? 1 : 0);
            }
            if (!g_zombieCfgLogged || newZombieTeam != g_cfgZombieTeam ||
                newZombieSpd != g_cfgZombieSpeedPct || newZombieCap != g_cfgZombieCapMult) {
                g_zombieCfgLogged   = true;
                g_cfgZombieTeam     = newZombieTeam;
                g_cfgZombieSpeedPct = newZombieSpd;
                g_cfgZombieCapMult  = newZombieCap;
                config.zombieTeam       = HLLAI::NormalizeZombieTeam(newZombieTeam);
                config.zombieSpeedScale = static_cast<float>(newZombieSpd) * 0.01f;
                config.zombieCapMult    = static_cast<float>(newZombieCap) * 0.01f;
                HLLFaction::SetZombieTeam(config.zombieTeam);
                LogMsg("ZombieMod config: ZombieTeam=%d ZombieSpeedPct=%d%% ZombieCapMult=%d%%",
                    g_cfgZombieTeam, g_cfgZombieSpeedPct, g_cfgZombieCapMult);
            }
            if (!g_mapIntelCfgLogged ||
                newMapInf != g_cfgMapEnemyInfantry ||
                newMapVeh != g_cfgMapEnemyVehicles ||
                newMapSpw != g_cfgMapEnemySpawns) {
                g_mapIntelCfgLogged   = true;
                g_cfgMapEnemyInfantry = newMapInf;
                g_cfgMapEnemyVehicles = newMapVeh;
                g_cfgMapEnemySpawns   = newMapSpw;
                LogMsg("MapIntel config: MapEnemyInfantry=%d MapEnemyVehicles=%d MapEnemySpawns=%d (playerEsp=%lld vehIcons=%lld spawnIcons=%lld)",
                    g_cfgMapEnemyInfantry, g_cfgMapEnemyVehicles, g_cfgMapEnemySpawns,
                    static_cast<long long>(g_espIconCalls),
                    static_cast<long long>(g_mapVehIconCalls),
                    static_cast<long long>(g_mapSpawnIconCalls));
            }
        }

        // O(1) signature-gated foliage check for new maps / newly streamed sublevels (returns immediately if unchanged)
        if (g_worldPerfApplied && g_worldPerfCfg.foliage > 0 &&
            (frameWorld != g_lastFoliageWorld || (nowMs - g_lastFoliageScanMs) >= 5000u)) {
            const bool isNewWorld = (frameWorld != g_lastFoliageWorld);
            g_lastFoliageScanMs = nowMs;
            ApplyWorldFoliageComponents(frameWorld, g_worldPerfCfg.foliage, isNewWorld);
        }

        if ((g_espIconCalls > 0 || g_mapVehIconCalls > 0 || g_mapSpawnIconCalls > 0) && (nowMs - g_lastMapIntelLogMs) >= 30000u) {
            g_lastMapIntelLogMs = nowMs;
            LogMsg("MapIntel: infEn=%d playerEsp=%lld vehEn=%d vehIcons=%lld spawnEn=%d spawnIcons=%lld",
                g_cfgMapEnemyInfantry, static_cast<long long>(g_espIconCalls),
                g_cfgMapEnemyVehicles, static_cast<long long>(g_mapVehIconCalls),
                g_cfgMapEnemySpawns, static_cast<long long>(g_mapSpawnIconCalls));
        }
    }

    // In-game F8 overlay launcher: if single-player user presses F8 and Solo Console is not running yet,
    // spawn it automatically in TopMost overlay mode so no manual Alt-Tab is ever required.
    const bool f8Down = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    if (f8Down && !g_f8WasDown && g_panelExePath[0] != L'\0' && (nowMs - g_lastPanelSpawnMs) > 1500u) {
        HANDLE hPanelMutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\HLL_SoloFieldPanel_Mutex");
        const bool panelRunning = (hPanelMutex != nullptr);
        if (hPanelMutex) CloseHandle(hPanelMutex);
        if (!panelRunning) {
            g_lastPanelSpawnMs = nowMs;
            wchar_t cmdLine[MAX_PATH + 32] = {};
            std::swprintf(cmdLine, MAX_PATH + 32, L"\"%ls\" --overlay", g_panelExePath);
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(g_panelExePath, cmdLine, nullptr, nullptr, FALSE, 0, nullptr,
                               g_rootDirPath[0] ? g_rootDirPath : nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                LogMsg("Launched in-game F8 control panel overlay (%ls)", g_panelExePath);
            }
        }
    }
    g_f8WasDown = f8Down;

    // Track live local human pawn every frame for O(1) PlayerTankGod & TankAmmo checks
    if (activePC && IsSafeUObjectLive(activePC) && g_fnShooterCharStaticClass) {
        void* hp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(activePC) + 0x250);
        void* charCls = g_fnShooterCharStaticClass();
        void* botCls  = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
        if (hp && IsSafeUObjectLive(hp) && charCls && IsA_Fast(hp, charCls) && (!botCls || !IsA_Fast(hp, botCls))) {
            g_localHumanPawn = hp;
        } else {
            g_localHumanPawn = nullptr;
        }
    }

    // Native Bullet-Hit-on-Player Audio Feedback on ListenServer:
    //   On NM_ListenServer (ROLE_Authority == 3), UE4 does NOT invoke OnRep_LastHealthDeltaInfo (0x00BDDA60)
    //   when the host pawn takes gunfire/shrapnel damage, skipping AShooterCharacter::OnDamageTaken (0x00BDA580)
    //   and its DamageSounds (+0xD40) lookup. Invoke OnRep_LastHealthDeltaInfo directly on fresh damage!
    if (activePC && g_cfgHitSound != 0 && g_fnCharOnRepHealthDelta && g_fnShooterCharStaticClass) {
        void* humanPawn = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(activePC) + 0x250);
        void* charCls   = g_fnShooterCharStaticClass();
        void* botCls    = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
        if (humanPawn && charCls && IsA_Fast(humanPawn, charCls) && (!botCls || !IsA_Fast(humanPawn, botCls))) {
            auto* hpBytes = reinterpret_cast<uint8_t*>(humanPawn);
            const float curHP       = *reinterpret_cast<const float*>(hpBytes + 0xAA4);
            const float deltaDmg    = *reinterpret_cast<const float*>(hpBytes + 0xAB8);
            const uint8_t newHState = *(hpBytes + 0xACC);
            const uint8_t counter   = *(hpBytes + 0xADC);
            if (humanPawn != g_lastHumanHitPawn) {
                g_lastHumanHitPawn    = humanPawn;
                g_lastHumanHitCounter = counter;
                g_lastHumanHitHP      = curHP;
            } else {
                const bool tookDamage = (curHP < g_lastHumanHitHP - 0.1f) || (counter != g_lastHumanHitCounter);
                if (tookDamage && std::isfinite(deltaDmg) && deltaDmg > 0.05f && (newHState == 1 || newHState == 2)) {
                    g_lastHumanHitCounter = counter;
                    g_lastHumanHitHP      = curHP;
                    alignas(16) uint8_t oldInfo[0x40] = {};
                    oldInfo[0x24] = static_cast<uint8_t>(counter ^ 1u);
                    g_fnCharOnRepHealthDelta(humanPawn, oldInfo);
                    const LONG64 n = InterlockedIncrement64(&g_hitSoundCalls);
                    if (n <= 10 || (n % 20) == 0) {
                        LogMsg("Native OnRep_LastHealthDeltaInfo triggered player hit audio (count=%lld, dmg=%.1f, hp=%.1f)",
                            static_cast<long long>(n), deltaDmg, curHP);
                    }
                } else {
                    g_lastHumanHitCounter = counter;
                    g_lastHumanHitHP      = curHP;
                }
            }
        } else {
            g_lastHumanHitPawn = nullptr;
        }
    }
    // Per-frame non-MG mountable suppression, tank optic safeguard, and all-role loadout unlock
    SuppressLocalHumanNonMgMount(thisGS, activePC);
    if (!g_matchLeavingFreeze && IsSafeUObjectLive(frameWorld)) {
        bool humanOnDeployScreen = false;
        if (activePC && IsSafeUObjectLive(activePC) && g_fnShooterCharStaticClass) {
            void* hp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(activePC) + 0x250);
            void* chrCls = g_fnShooterCharStaticClass();
            humanOnDeployScreen = (!hp || !IsSafeUObjectLive(hp) || !chrCls || !IsA_Fast(hp, chrCls));
        }
        UnlockAllLoadouts(frameWorld, humanOnDeployScreen);
        MaintainLocalHumanTankSeatOptics(thisGS, activePC, frameWorld, frameWorldTime);
    }

    // Publish HostSync settings payload into replicated AShooterGameState::AllowedCheatRoles (+0x3C0)
    // whenever on a new GameState or any host setting changes so remote LAN/PvE clients stay 100% synced!
    if (g_fnGSSetAllowedCheatRoles && IsSafeUObjectLive(thisGS)) {
        HLLHostSync::Payload cur{};
        cur.factionTeam1           = static_cast<uint8_t>(std::clamp(g_cfgFactionTeam1, 0, 6));
        cur.factionTeam2           = static_cast<uint8_t>(std::clamp(g_cfgFactionTeam2, 0, 6));
        cur.uniformMode            = static_cast<uint8_t>(std::clamp(g_cfgUniformMode, 0, 1));
        cur.botHeadMode            = static_cast<uint8_t>(std::clamp(g_cfgBotHeadMode, 0, 6));
        cur.gerUniform             = static_cast<uint8_t>(std::clamp(g_cfgGerUniform, 0, 6));
        cur.usUniform              = static_cast<uint8_t>(std::clamp(g_cfgUsUniform, 0, 5));
        cur.rusUniform             = static_cast<uint8_t>(std::clamp(g_cfgRusUniform, 0, 9));
        cur.gerHelmet              = static_cast<uint8_t>(std::clamp(g_cfgGerHelmet, 0, 8));
        cur.usHelmet               = static_cast<uint8_t>(std::clamp(g_cfgUsHelmet, 0, 6));
        cur.rusHelmet              = static_cast<uint8_t>(std::clamp(g_cfgRusHelmet, 0, 6));
        cur.gbHelmet               = static_cast<uint8_t>(std::clamp(g_cfgGbHelmet, 0, 2));
        cur.dakHelmet              = static_cast<uint8_t>(std::clamp(g_cfgDakHelmet, 0, 3));
        cur.gbDesertHelmet         = static_cast<uint8_t>(std::clamp(g_cfgGbDesertHelmet, 0, 2));
        cur.mapEnemyInfantry       = static_cast<uint8_t>(g_cfgMapEnemyInfantry != 0 ? 1 : 0);
        cur.mapEnemyVehicles       = static_cast<uint8_t>(g_cfgMapEnemyVehicles != 0 ? 1 : 0);
        cur.mapEnemySpawns         = static_cast<uint8_t>(g_cfgMapEnemySpawns != 0 ? 1 : 0);
        cur.freeTeamSwitch         = static_cast<uint8_t>(g_cfgFreeTeamSwitch != 0 ? 1 : 0);
        cur.instantFreeBuild       = static_cast<uint8_t>(g_cfgInstantFreeBuild != 0 ? 1 : 0);
        cur.freeSatchelPlace       = static_cast<uint8_t>(g_cfgFreeSatchelPlace != 0 ? 1 : 0);
        cur.freeRoles              = static_cast<uint8_t>(g_cfgFreeRoles != 0 ? 1 : 0);
        cur.perfCorpse             = static_cast<uint8_t>(std::clamp(g_cfgPerfCorpse, 0, 3));
        cur.perfMapIconCull        = static_cast<uint8_t>(g_cfgPerfMapIconCull != 0 ? 1 : 0);
        cur.perfFarMarkerCull      = static_cast<uint8_t>(g_cfgPerfFarMarkerCull != 0 ? 1 : 0);
        cur.lanForceSameTeam       = static_cast<uint8_t>(g_cfgLanForceSameTeam != 0 ? 1 : 0);
        cur.lanHumanTeam           = static_cast<uint8_t>(std::clamp(g_cfgLanHumanTeam, 0, 2));
        cur.lanHumanReplacesBot    = static_cast<uint8_t>(g_cfgLanHumanReplacesBot != 0 ? 1 : 0);
        cur.playerGod              = static_cast<uint8_t>(g_cfgPlayerGod != 0 ? 1 : 0);
        cur.playerTankGod          = static_cast<uint8_t>(g_cfgPlayerTankGod != 0 ? 1 : 0);
        cur.tankAmmo               = static_cast<uint8_t>(std::clamp(g_cfgTankAmmo, 0, 2));
        cur.allowBombTankDestroyGR = static_cast<uint8_t>(g_cfgAllowBombTankDestroyGR != 0 ? 1 : 0);
        cur.forbidAiAtWeapons      = static_cast<uint8_t>(g_cfgForbidAiAtWeapons != 0 ? 1 : 0);
        cur.aiInfantryOnly         = static_cast<uint8_t>(g_cfgAiInfantryOnly != 0 ? 1 : 0);
        cur.friendlyFire           = static_cast<uint8_t>(std::clamp(g_cfgFriendlyFire, 0, 2));
        cur.zombieTeam             = static_cast<uint8_t>(std::clamp(g_cfgZombieTeam, 0, 2));
        cur.tankBattleMode         = static_cast<uint8_t>(g_cfgTankBattleMode != 0 ? 1 : 0);
        cur.fastVehicleRepair      = static_cast<uint8_t>((g_cfgFastVehicleRepair != 0 || g_cfgTankBattleMode != 0) ? 1 : 0);

        const bool needPublish = (!g_hasPublishedHostSync || g_hostSyncPublishedGS != thisGS ||
                                  !HLLHostSync::PayloadFieldsEqual(cur, g_lastPublishedHostSync));
        if (needPublish) {
            ++g_hostSyncSeq;
            cur.seq = g_hostSyncSeq;
            uint8_t syms[HLLHostSync::kSymbolCount];
            HLLHostSync::EncodeSymbols(cur, syms);
            HLLHostSync::RawTArrayUint8 srcArr{ syms, HLLHostSync::kSymbolCount, HLLHostSync::kSymbolCount };
            g_fnGSSetAllowedCheatRoles(thisGS, &srcArr);
            g_lastPublishedHostSync = cur;
            g_hasPublishedHostSync  = true;
            g_hostSyncPublishedGS   = thisGS;
            LogMsg("[HostSync] Published host config to GameState+0x3C0 (seq=%u f1=%u f2=%u um=%u gu=%u uu=%u ru=%u gh=%u uh=%u rh=%u bh=%u map=%u/%u/%u rules=%u/%u/%u/%u)",
                static_cast<unsigned>(cur.seq),
                static_cast<unsigned>(cur.factionTeam1), static_cast<unsigned>(cur.factionTeam2),
                static_cast<unsigned>(cur.uniformMode), static_cast<unsigned>(cur.gerUniform),
                static_cast<unsigned>(cur.usUniform), static_cast<unsigned>(cur.rusUniform),
                static_cast<unsigned>(cur.gerHelmet), static_cast<unsigned>(cur.usHelmet),
                static_cast<unsigned>(cur.rusHelmet), static_cast<unsigned>(cur.botHeadMode),
                static_cast<unsigned>(cur.mapEnemyInfantry), static_cast<unsigned>(cur.mapEnemyVehicles),
                static_cast<unsigned>(cur.mapEnemySpawns), static_cast<unsigned>(cur.freeTeamSwitch),
                static_cast<unsigned>(cur.instantFreeBuild), static_cast<unsigned>(cur.freeSatchelPlace),
                static_cast<unsigned>(cur.freeRoles));
        }
    }

    if (CheckOrUpdateLeaveFreeze(thisGS, frameWorld)) return;

    const bool perfNewFrame = !(std::isfinite(frameWorldTime) && frameWorldTime > 0.0f &&
                                frameWorldTime == g_perfLastWorldTime);
    if (perfNewFrame) {
        g_perfLastWorldTime = frameWorldTime;
        ++g_mapIconCullFrameId;
        HLLPerf::BeginFrame();
    }
    const bool serverAiNewFrame = !(std::isfinite(frameWorldTime) && frameWorldTime > 0.0f &&
                                    frameWorldTime == g_lastServerAiWorldTime);
    const bool matchHasEnded = (g_fnGSHasMatchEnded && g_fnGSHasMatchEnded(thisGS) != 0);
    if (!matchHasEnded && serverAiNewFrame) {
        g_lastServerAiWorldTime = frameWorldTime;
        ApplyOfflineSandboxRules(thisGS, activePC);
        if (g_matchLeavingFreeze) return;
        UpdateMatchTimerOverrides(thisGS, frameWorld, frameWorldTime);
        if (g_matchLeavingFreeze) return;
        TickWaterVolumeScanner(frameWorld, nowMs);
        PollGrSiteRequest(frameWorld);
        HLLAI::Tick(thisGS, deltaSeconds);
        if (g_matchLeavingFreeze) return;
        PollClearTanksFlag();
        HLLTank::Tick(thisGS, deltaSeconds);
        if (g_matchLeavingFreeze) return;
        TickTankBattleSectorCapture(frameWorld, thisGS, deltaSeconds, nowMs);
        if (g_matchLeavingFreeze) return;
        TickFastRepairStations(frameWorld, thisGS, (g_cfgFastVehicleRepair != 0 || g_cfgTankBattleMode != 0), nowMs);
        if (g_matchLeavingFreeze) return;
        PollAutoTestFastRepair(frameWorld, thisGS, nowMs);
        if (g_matchLeavingFreeze) return;
        TickAiCommander(thisGS, frameWorldTime);
        if (g_matchLeavingFreeze) return;
    }
    UpdateMatchStateTelemetry(thisGS, frameWorldTime);
    UpdateAutoTestSectorTelemetry(thisGS, frameWorldTime);
    PollAutoTestAdvance(thisGS, frameWorld, frameWorldTime, nowMs);
    if (perfNewFrame) {
        const int64_t nowQpc = HLLPerf::detail::QpcNow();
        HLLPerf::detail::State& st = HLLPerf::detail::g_state;
        if (st.frameStartQpc != 0) {
            st.secUs[static_cast<int>(HLLPerf::Section::FrameTotal)] +=
                HLLPerf::detail::QpcTicksToUs(nowQpc - st.frameStartQpc);
            st.frameStartQpc = 0;
        }
        double frameMs = (deltaSeconds > 0.0005f && deltaSeconds < 0.5f)
            ? (static_cast<double>(deltaSeconds) * 1000.0) : 16.67;
        if (st.prevFrameQpc != 0) {
            const double wallMs = HLLPerf::detail::QpcTicksToUs(nowQpc - st.prevFrameQpc) * 0.001;
            if (wallMs >= 0.5 && wallMs <= 500.0) frameMs = wallMs;
        }
        st.prevFrameQpc = nowQpc;
        if (!st.hasRecent) {
            st.recentFrameMs = frameMs;
            st.hasRecent = true;
        } else {
            st.recentFrameMs = st.recentFrameMs * 0.85 + frameMs * 0.15;
        }
        st.sumFrameMs += frameMs;
        ++st.frameCount;
        if (st.windowStartQpc == 0) {
            st.windowStartQpc = nowQpc;
        } else {
            const double windowSec = HLLPerf::detail::QpcTicksToUs(nowQpc - st.windowStartQpc) * 1e-6;
            if (windowSec >= 5.0 && st.frameCount > 0) {
                const double invFrames  = 1.0 / static_cast<double>(st.frameCount);
                const double avgFrameMs = st.sumFrameMs * invFrames;
                const double fps        = (avgFrameMs > 0.01) ? (1000.0 / avgFrameMs) : 0.0;
                const double invMs      = invFrames * 0.001;
                int sigCnt[4] = { 0, 0, 0, 0 };
                HLLAI::GetSigTierCounts(sigCnt);

                // Count live controllers (World->ControllerList +0x1B8) and corpses (+ 0.2Hz fallback corpse sweep)
                int32_t liveControllers = 0;
                int32_t corpseCount     = 0;
                if (IsSafeUObjectLive(frameWorld)) {
                    struct RawWeakArr { uint64_t* Data; int32_t Num; int32_t Max; };
                    const auto& cArr = *reinterpret_cast<const RawWeakArr*>(
                        reinterpret_cast<const uint8_t*>(frameWorld) + 0x1B8);
                    if (cArr.Data && cArr.Num > 0 && cArr.Num <= 2048 && cArr.Num <= cArr.Max) {
                        if (g_fnWeakPtrGet) {
                            for (int32_t ci = 0; ci < cArr.Num; ++ci) {
                                uint64_t w = cArr.Data[ci];
                                void* c = g_fnWeakPtrGet(&w);
                                if (c && IsSafeUObjectLive(c)) ++liveControllers;
                            }
                        } else {
                            liveControllers = cArr.Num;
                        }
                    }

                    void* pLvl = *reinterpret_cast<void* const*>(
                        reinterpret_cast<const uint8_t*>(frameWorld) + 0x30);
                    void* botCls = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
                    if (IsSafeUObjectLive(pLvl) && botCls) {
                        struct RawPtrArr { void** Data; int32_t Num; int32_t Max; };
                        const auto& aArr = *reinterpret_cast<const RawPtrArr*>(
                            reinterpret_cast<const uint8_t*>(pLvl) + 0x98);
                        const float capSec = HLLSig::GetCorpseLifespanCap(HLLAI::GetConfig().perf.corpseMode);
                        if (aArr.Data && aArr.Num > 0 && aArr.Num <= 65536) {
                            for (int32_t ai = 0; ai < aArr.Num; ++ai) {
                                void* act = aArr.Data[ai];
                                if (!act || !IsSafeUObjectLive(act) || !IsA_Fast(act, botCls)) continue;
                                auto* ab = reinterpret_cast<uint8_t*>(act);
                                if (*(ab + 0xAB4) != 0u) continue;
                                ++corpseCount;
                                if (capSec > 0.0f && g_fnOrigActorSetLifeSpan) {
                                    const float curLife = *reinterpret_cast<const float*>(ab + kOff_Actor_InitialLifeSpan);
                                    if (!std::isfinite(curLife) || curLife <= 0.0f || curLife > capSec + 0.5f) {
                                        g_fnOrigActorSetLifeSpan(act, capSec);
                                        InterlockedIncrement64(&g_corpseFastCleanups);
                                    }
                                }
                            }
                        }
                    }
                }

                LogMsg("HLLPerf: fps=%.1f frame=%.2fms | mod=%.2fms "
                       "(infGrid=%.2f brain=%.2f crowd=%.2f loco=%.2f sig=%.2f nav=%.2f "
                       "armorDir=%.2f tankCrew=%.2f tankFcs=%.2f tankTot=%.2f) bots=%d tanks=%d "
                       "gov=L%d sig=%d/%d/%d/%d uroOn=%d corpseCount=%d corpseFast=%lld "
                       "liveControllers=%d botLocalSup=%lld mapCull=%lld",
                       fps, avgFrameMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::FrameTotal)] * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::InfGrid)]    * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::InfBrain)]   * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::InfCrowd)]   * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::InfLoco)]    * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::InfSig)]     * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::NavBake)]    * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::ArmorDir)]   * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::TankCrew)]   * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::TankFcs)]    * invMs,
                       st.secUs[static_cast<int>(HLLPerf::Section::TankTotal)]  * invMs,
                       HLLAI::GetStats().lastActiveBots,
                       HLLTank::GetStats().activeTanks,
                       HLLAI::GetGovernorLevel(),
                       sigCnt[0], sigCnt[1], sigCnt[2], sigCnt[3],
                       HLLAI::GetUroEnabledCount(),
                       corpseCount,
                       static_cast<long long>(g_corpseFastCleanups),
                       liveControllers,
                       static_cast<long long>(g_botLocalCtrlSuppressed),
                       static_cast<long long>(g_mapIconsCulled));
                for (int i = 0; i < static_cast<int>(HLLPerf::Section::Count); ++i) st.secUs[i] = 0.0;
                st.sumFrameMs = 0.0;
                st.frameCount = 0;
                st.windowStartQpc = nowQpc;
            }
        }
    }

    uint8_t* sectorsData = *reinterpret_cast<uint8_t**>(gs + 0x368);
    int32_t  sectorsNum  = *reinterpret_cast<int32_t*>(gs + 0x370);
    void*    mapStatePtr = *reinterpret_cast<void**>(gs + 0x3D0);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64 || !mapStatePtr) return;

    auto* mapState = reinterpret_cast<uint8_t*>(mapStatePtr);
    uint8_t sectorsInitialized = *(gs + 0x3A8);

    if (sectorsInitialized == 0) {
        if (g_lastInitGS != thisGS) {
            g_lastInitGS = thisGS;
            g_gsWaitTicks = 0;
        }
        ++g_gsWaitTicks;

        int32_t inPlayCount = 0;
        int32_t ownedCount  = 0;
        for (int32_t i = 0; i < sectorsNum; ++i) {
            const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
            if ((sec[0x80] & 1) != 0) ++inPlayCount;
            if (sec[0x01] != 0) ++ownedCount;
        }

        // Wait until GameMode has selected active strongpoints (InitSectors initially marks all 15
        // sectors bInPlay=1, Owner=0; Warfare/Offensive then selects 5 active strongpoints with owners).
        const bool sectorsReady = (inPlayCount > 0) &&
            (ownedCount > 0 || inPlayCount < sectorsNum || g_gsWaitTicks >= 30);
        if (!sectorsReady) return;

        // Guard against SpawnSectorData (0x00A994B0) null-dereference if DataClass_Sector (+0x100) is unset.
        void* sectorDataClass = *reinterpret_cast<void**>(mapState + 0x100);
        void* baseSectorClass = g_fnMapDataSectorClass();
        void* sectorCdo       = (sectorDataClass && baseSectorClass && IsClassChildOf_Fast(sectorDataClass, baseSectorClass))
            ? GetClassCDO(sectorDataClass) : nullptr;
        void* sectorIconClass = sectorCdo ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(sectorCdo) + 0x220) : nullptr;

        if (!sectorIconClass) {
            if (g_lastWarnNoClassGS != thisGS && g_gsWaitTicks >= 30) {
                g_lastWarnNoClassGS = thisGS;
                LogMsg("WARNING: MapStateComponent->DataClass_Sector invalid/no MapIconClass (gs=0x%p, cls=0x%p)",
                    thisGS, sectorDataClass);
            }
            return;
        }

        const int32_t objsBefore = *reinterpret_cast<int32_t*>(mapState + 0xB8);
        const int32_t indsBefore = *reinterpret_cast<int32_t*>(gs + 0x758);

        // Temporarily switch Role to ROLE_SimulatedProxy (2) so both SpawnSectorData (0x00A994F5)
        // and SectorIndicators creation (0x00B56A9B) execute, then immediately restore ROLE_Authority (3).
        *(gs + 0xF0) = 2;
        g_fnGSOnRepSectors(thisGS);
        *(gs + 0xF0) = 3;

        const int32_t objsAfter = *reinterpret_cast<int32_t*>(mapState + 0xB8);
        const int32_t indsAfter = *reinterpret_cast<int32_t*>(gs + 0x758);
        const LONG64 n = InterlockedIncrement64(&g_sectorInitCalls);
        LogMsg("Strongpoint map & 3D indicators initialized (count=%lld, gs=0x%p, sectors=%d, inPlay=%d, owned=%d, mapObjs=%d->%d, indicators=%d->%d, waitTicks=%d)",
            static_cast<long long>(n), thisGS, sectorsNum, inPlayCount, ownedCount,
            objsBefore, objsAfter, indsBefore, indsAfter, g_gsWaitTicks);
        return;
    }

    // Ongoing sync: whenever any sector's owner, lock/capturable flags, or bInPlay state changes,
    // call OnRep_SectorsChanged() (with Role == 3 intact) to broadcast delegates and update PrevSectors.
    const uint8_t* prevData = *reinterpret_cast<const uint8_t* const*>(gs + 0x3B0);
    const int32_t  prevNum  = *reinterpret_cast<const int32_t*>(gs + 0x3B8);
    bool changed = (prevNum != sectorsNum) || (prevData == nullptr);
    if (!changed) {
        for (int32_t i = 0; i < sectorsNum; ++i) {
            const uint8_t* cur = sectorsData + static_cast<size_t>(i) * kFSectorSize;
            const uint8_t* prv = prevData + static_cast<size_t>(i) * kFSectorSize;
            // FSector::operator= (0x00B4C700) only copies bits 0..1 of byte +0x0D into PrevSectors;
            // masking with & 3 prevents uncopied upper padding bits from retriggering OnRep every frame.
            if (cur[0x01] != prv[0x01] || cur[0x0C] != prv[0x0C] ||
                ((cur[0x0D] ^ prv[0x0D]) & 3) != 0 || ((cur[0x80] ^ prv[0x80]) & 1) != 0) {
                changed = true;
                break;
            }
        }
    }

    if (changed) {
        g_fnGSOnRepSectors(thisGS);
        const LONG64 n = InterlockedIncrement64(&g_sectorUpdateCalls);
        if (n <= 20 || (n % 25) == 0) {
            LogMsg("Sector state synchronized via OnRep_SectorsChanged (count=%lld, gs=0x%p, sectors=%d)",
                static_cast<long long>(n), thisGS, sectorsNum);
        }
    }
}

// Client-side (NM_Client == 3) replicated AShooterBot grounding + friendly 3D overhead markers:
//   1. Fixes AShooterBot CDO Mesh->RelativeLocation.Z (0 -> -88, matching human CDO) AND snaps any
//      floating replicated bot's Mesh RelativeLocation.Z / BaseTranslationOffset.Z / ComponentToWorld.Z
//      so bots walk solidly on the ground on LAN/PvE clients instead of floating 88cm in mid-air.
//   2. Copies non-replicated PlayerIndicator / MedicIndicator / CriticalIndicator IndicatorClass from
//      human pawn / CDO onto friendly replicated AShooterBots, enables bAutoCreate + bWantsIndicator,
//      and registers them via native UHLLHUDWidget::AddIndicator (0x00D4A590, duplicate-safe!) so
//      clients see full friendly teammate overhead markers on all friendly bots!
void EnsureClientBotCdoGrounded(void* humanPawn) {
    if (!g_fnBotStaticClass) return;
    void* bcls = g_fnBotStaticClass();
    if (!bcls || !IsSafeUObjectLive(bcls)) return;
    auto* bcdo = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(bcls) + 0x118);
    if (!bcdo || !IsSafeUObjectLive(bcdo)) return;
    auto* bmesh = *reinterpret_cast<uint8_t**>(bcdo + 0x280);
    auto* bcap  = *reinterpret_cast<uint8_t**>(bcdo + 0x290);
    if (!bmesh || !IsSafeUObjectLive(bmesh) || !bcap || !IsSafeUObjectLive(bcap)) return;

    const float bhh = *reinterpret_cast<const float*>(bcap + 0x410);
    if (!std::isfinite(bhh) || bhh < 40.0f || bhh > 140.0f) return;

    if (g_clientBotCdoFixStage < 2 && humanPawn && IsSafeUObjectLive(humanPawn)) {
        void* hcls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(humanPawn) + 0x10);
        auto* hcdo = (hcls && IsSafeUObjectLive(hcls))
            ? *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(hcls) + 0x118) : nullptr;
        auto* hmesh = (hcdo && IsSafeUObjectLive(hcdo)) ? *reinterpret_cast<uint8_t**>(hcdo + 0x280) : nullptr;
        auto* hcap  = (hcdo && IsSafeUObjectLive(hcdo)) ? *reinterpret_cast<uint8_t**>(hcdo + 0x290) : nullptr;
        if (hmesh && IsSafeUObjectLive(hmesh) && hcap && IsSafeUObjectLive(hcap)) {
            const float hz  = *reinterpret_cast<const float*>(hmesh + 0x124);
            const float hhh = *reinterpret_cast<const float*>(hcap + 0x410);
            if (std::isfinite(hz) && std::isfinite(hhh) && hz <= -10.0f && hz >= -250.0f) {
                const float oldZ = *reinterpret_cast<const float*>(bmesh + 0x124);
                const float newZ = hz + (hhh - bhh);
                *reinterpret_cast<float*>(bmesh + 0x124) = newZ;
                *reinterpret_cast<float*>(bcdo + 0x304)  = newZ;
                g_clientTargetBotMeshZ = newZ;
                g_clientBotCdoFixStage = 2;
                LogMsg("[LAN-CLIENT] Grounded AShooterBot CDO mesh Z %.1f -> %.1f (human-calibrated hz=%.1f hh=%.1f/%.1f)",
                    oldZ, newZ, hz, hhh, bhh);
                return;
            }
        }
    }

    if (g_clientBotCdoFixStage == 0) {
        const float oldZ = *reinterpret_cast<const float*>(bmesh + 0x124);
        const float newZ = -bhh;
        if (oldZ > -10.0f) {
            *reinterpret_cast<float*>(bmesh + 0x124) = newZ;
            *reinterpret_cast<float*>(bcdo + 0x304)  = newZ;
        }
        g_clientTargetBotMeshZ = (oldZ <= -10.0f) ? oldZ : newZ;
        g_clientBotCdoFixStage = 1;
        LogMsg("[LAN-CLIENT] Grounded AShooterBot CDO mesh Z %.1f -> %.1f (fallback -hh=%.1f)",
            oldZ, g_clientTargetBotMeshZ, bhh);
    }
}

void CaptureIndicatorClassesFromChar(void* ch) {
    if (!ch || !IsSafeUObjectLive(ch)) return;
    const auto* cb = reinterpret_cast<const uint8_t*>(ch);
    auto grab = [&](uintptr_t compOff, void*& dstCls) {
        if (dstCls && IsSafeUObjectLive(dstCls)) return;
        void* comp = *reinterpret_cast<void* const*>(cb + compOff);
        if (!comp || !IsSafeUObjectLive(comp)) return;
        void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(comp) + 0xB0);
        if (cls && IsSafeUObjectLive(cls)) dstCls = cls;
    };
    grab(0x12C8, g_clientPlayerIndCls);
    grab(0x12D0, g_clientMedicIndCls);
    grab(0x12D8, g_clientCritIndCls);
}

void EnsureClientIndicatorClasses(void* world, void* humanPawn, void* charCls, void* botCls) {
    if (humanPawn) CaptureIndicatorClassesFromChar(humanPawn);
    if (g_clientPlayerIndCls && IsSafeUObjectLive(g_clientPlayerIndCls)) return;

    // Fallback: scan GUObjectArray at most once per 1.5s for any human AShooterCharacter CDO (AxisPlayerPawn / AlliesPlayerPawn)
    const ULONGLONG nowMs = GetTickCount64();
    if (!g_guobjectArrayVerified || g_gameBase == 0 || !charCls) return;
    if (g_clientLastIndScanMs != 0 && (nowMs - g_clientLastIndScanMs) < 1500ULL) return;
    g_clientLastIndScanMs = nowMs;

    const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
    RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
    if (!objects || !IsValidAlignedPtr(objects) || numElements <= 0 || numElements > 4 * 1024 * 1024) return;

    const int32_t maxChunks = std::min<int32_t>((numElements + 0xFFFF) >> 16, 1024);
    for (int32_t ci = 0; ci < maxChunks; ++ci) {
        RawUObjectItem* chunk = objects[ci];
        if (!chunk || !IsValidAlignedPtr(chunk)) continue;
        const int32_t baseIdx = ci << 16;
        const int32_t endIdx  = std::min<int32_t>(0x10000, numElements - baseIdx);
        for (int32_t wi = 0; wi < endIdx; ++wi) {
            const RawUObjectItem& item = chunk[wi];
            if ((item.Flags & 0x30000000L) != 0L) continue;
            void* obj = item.Object;
            if (!obj || !IsSafeUObjectLive(obj) || !IsA_Fast(obj, charCls)) continue;
            if (botCls && IsA_Fast(obj, botCls)) continue;
            CaptureIndicatorClassesFromChar(obj);
            if (g_clientPlayerIndCls && IsSafeUObjectLive(g_clientPlayerIndCls)) {
                char clsNm[96] = {};
                ReadUObjectNameSafe(g_clientPlayerIndCls, clsNm, sizeof(clsNm));
                LogMsg("[LAN-CLIENT] Captured friendly overhead IndicatorClass=%s (medic=0x%p crit=0x%p)",
                    clsNm[0] ? clsNm : "?", g_clientMedicIndCls, g_clientCritIndCls);
                return;
            }
        }
    }
    (void)world;
}

void SyncClientReplicatedBots(void* thisGS, void* world, void* activePC) {
    if (!world || !IsSafeUObjectLive(world) || !g_fnBotStaticClass || !g_fnShooterCharStaticClass) return;
    const ULONGLONG nowMs = GetTickCount64();
    if (world != g_clientBotSyncWorld) {
        g_clientBotSyncWorld  = world;
        g_clientPlayerIndCls  = nullptr;
        g_clientMedicIndCls   = nullptr;
        g_clientCritIndCls    = nullptr;
        g_clientLastBotSyncMs = 0;
        g_clientLastIndScanMs = 0;
    }
    if (g_clientLastBotSyncMs != 0 && (nowMs - g_clientLastBotSyncMs) < 250ULL) return;
    g_clientLastBotSyncMs = nowMs;

    void* botCls  = g_fnBotStaticClass();
    void* charCls = g_fnShooterCharStaticClass();
    void* psCls   = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    if (!botCls || !charCls) return;

    // Identify local human pawn, local team, and live UHLLHUDWidget
    void* humanPawn = nullptr;
    void* hudWidget = nullptr;
    uint8_t localTeam = 0;
    if (activePC && IsSafeUObjectLive(activePC)) {
        const auto* pcb = reinterpret_cast<const uint8_t*>(activePC);
        void* p = *reinterpret_cast<void* const*>(pcb + 0x250);
        if (p && IsSafeUObjectLive(p) && IsA_Fast(p, charCls) && !IsA_Fast(p, botCls)) {
            humanPawn = p;
        }
        void* ps = *reinterpret_cast<void* const*>(pcb + 0x228);
        if (ps && IsSafeUObjectLive(ps) && (!psCls || IsA_Fast(ps, psCls))) {
            localTeam = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
        }
        void* hud = *reinterpret_cast<void* const*>(pcb + 0x2B0);
        if (hud && IsSafeUObjectLive(hud)) {
            void* hw = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(hud) + 0x378);
            if (hw && IsSafeUObjectLive(hw)) hudWidget = hw;
        }
    }

    EnsureClientBotCdoGrounded(humanPawn);
    EnsureClientIndicatorClasses(world, humanPawn, charCls, botCls);

    void* pLvl = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x30);
    if (!pLvl || !IsSafeUObjectLive(pLvl)) return;
    struct RawActorArr { void** Data; int32_t Num; int32_t Max; };
    const auto& actors = *reinterpret_cast<const RawActorArr*>(reinterpret_cast<const uint8_t*>(pLvl) + 0x98);
    if (!actors.Data || !IsValidAlignedPtr(actors.Data) || actors.Num <= 0 || actors.Num > 65536) return;

    int32_t liveBotsSeen = 0;
    int32_t friendlyBotsSeen = 0;
    int32_t groundedNow = 0;
    int32_t floatingAfter = 0;
    float   minRelZSeen = 999.0f;
    float   maxRelZSeen = -999.0f;
    const float wantZ = g_clientTargetBotMeshZ;
    const int32_t activeIndBefore = hudWidget
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(hudWidget) + 0x328) : -1;

    for (int32_t i = 0; i < actors.Num; ++i) {
        void* act = actors.Data[i];
        if (!act || !IsSafeUObjectLive(act)) continue;
        if (!IsA_Fast(act, botCls)) {
            if (!humanPawn && IsA_Fast(act, charCls)) {
                humanPawn = act;
                EnsureClientBotCdoGrounded(humanPawn);
                CaptureIndicatorClassesFromChar(humanPawn);
            }
            continue;
        }

        auto* pb = reinterpret_cast<uint8_t*>(act);
        const bool botAlive = (*(pb + 0xAB4) != 0u);
        if (botAlive) ++liveBotsSeen;

        // 1. Grounding fix (Item 2b): eliminate 88cm mid-air float on client-replicated AShooterBots!
        //    Fix BaseTranslationOffset.Z (+0x304) once from 0 -> targetZ (-88) so UE4's native
        //    SmoothClientPosition_UpdateVisuals() keeps feet solidly on the ground across slopes/stairs/prone,
        //    and only snap relZ (+0x124) when genuinely floating (> -20cm), NEVER fighting normal
        //    SmoothClientPosition terrain stepping or crouch/prone offsets!
        void* mesh = *reinterpret_cast<void**>(pb + 0x280);
        void* cap  = *reinterpret_cast<void**>(pb + 0x290);
        if (botAlive && mesh && IsSafeUObjectLive(mesh) && cap && IsSafeUObjectLive(cap)) {
            auto* mb = reinterpret_cast<uint8_t*>(mesh);
            const float hh = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(cap) + 0x410);
            const float targetZ = (wantZ <= -10.0f) ? wantZ : ((std::isfinite(hh) && hh > 40.0f && hh < 140.0f) ? -hh : -88.0f);
            float& baseOffZ = *reinterpret_cast<float*>(pb + 0x304);
            const bool baseWasFloating = (!std::isfinite(baseOffZ) || baseOffZ > -10.0f);
            if (baseWasFloating) {
                baseOffZ = targetZ;
            }
            void* moveComp = *reinterpret_cast<void**>(pb + 0x288);
            const uint8_t moveMode = (moveComp && IsSafeUObjectLive(moveComp))
                ? *(reinterpret_cast<const uint8_t*>(moveComp) + 0x168) : 1u;
            const bool isVaulting = (moveMode == 6u);
            float& relZ = *reinterpret_cast<float*>(mb + 0x124);
            if (!isVaulting && (!std::isfinite(relZ) || relZ > -20.0f)) {
                const float shift = targetZ - (std::isfinite(relZ) ? relZ : 0.0f);
                relZ = targetZ;
                *reinterpret_cast<float*>(mb + 0x1D8) += shift; // ComponentToWorld.Z immediate snap
                ++groundedNow;
                InterlockedIncrement64(&g_clientBotFeetFixes);
            }
            if (std::isfinite(relZ)) {
                if (relZ < minRelZSeen) minRelZSeen = relZ;
                if (relZ > maxRelZSeen) maxRelZSeen = relZ;
                if (!isVaulting && relZ > -20.0f) ++floatingAfter;
            }
        }

        // 2. Friendly 3D overhead teammate markers (Item 2a): enable on friendly live infantry bots!
        uint8_t botTeam = 0;
        void* ps = *reinterpret_cast<void**>(pb + 0x240);
        if (ps && IsSafeUObjectLive(ps) && (!psCls || IsA_Fast(ps, psCls))) {
            botTeam = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
        }
        if (botTeam != 1u && botTeam != 2u) {
            const uint8_t bk = *(pb + 0x12A9); // AShooterCharacter::m_BackupTeam
            if (bk == 1u || bk == 2u) botTeam = bk;
        }
        const bool seated = (*reinterpret_cast<void* const*>(pb + 0x1058) != nullptr);
        const bool wantMarker = botAlive && !seated && (localTeam == 1u || localTeam == 2u) && (botTeam == localTeam);
        if (wantMarker) ++friendlyBotsSeen;

        auto syncInd = [&](uintptr_t compOff, void* tmplCls, bool isPrimary) {
            void* comp = *reinterpret_cast<void**>(pb + compOff);
            if (!comp || !IsSafeUObjectLive(comp)) return;
            auto* cb = reinterpret_cast<uint8_t*>(comp);
            if (wantMarker) {
                if (tmplCls && IsSafeUObjectLive(tmplCls)) {
                    void*& clsSlot = *reinterpret_cast<void**>(cb + 0xB0);
                    if (!clsSlot || !IsSafeUObjectLive(clsSlot)) {
                        clsSlot = tmplCls;
                    }
                }
                const uint8_t prevFlags = *(cb + 0xB8);
                *(cb + 0xB8) = static_cast<uint8_t>(prevFlags | 0x03u); // bAutoCreate | bWantsIndicator
                void* curCls = *reinterpret_cast<void**>(cb + 0xB0);
                if (hudWidget && curCls && IsSafeUObjectLive(curCls) && g_fnHUDWidgetAddIndicator) {
                    // Native UHLLHUDWidget::AddIndicator (0x00D4A590) scans ActiveIndicatorWidgets (+0x320)
                    // first and returns immediately if already present -> 100% duplicate-safe!
                    g_fnHUDWidgetAddIndicator(hudWidget, comp);
                }
            } else {
                *(cb + 0xB8) &= static_cast<uint8_t>(~0x01u); // clear bAutoCreate
                if ((*(cb + 0xB8) & 0x02u) != 0u) {
                    if (g_fnNameplateDisable) {
                        g_fnNameplateDisable(comp);
                    } else {
                        *(cb + 0xB8) &= static_cast<uint8_t>(~0x02u);
                    }
                    if (isPrimary) InterlockedIncrement64(&g_clientBotMarkerDisables);
                }
            }
        };

        syncInd(0x12C8, g_clientPlayerIndCls, true);
        syncInd(0x12D0, g_clientMedicIndCls, false);
        syncInd(0x12D8, g_clientCritIndCls, false);
    }

    const int32_t activeIndAfter = hudWidget
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(hudWidget) + 0x328) : -1;
    const int32_t addedIndWidgets = (activeIndBefore >= 0 && activeIndAfter > activeIndBefore)
        ? (activeIndAfter - activeIndBefore) : 0;
    if (addedIndWidgets > 0) InterlockedAdd64(&g_clientBotMarkerEnables, addedIndWidgets);

    static ULONGLONG s_lastClientBotDiagMs = 0;
    if ((groundedNow > 0 || addedIndWidgets > 0) ||
        (liveBotsSeen > 0 && (s_lastClientBotDiagMs == 0 || (nowMs - s_lastClientBotDiagMs) >= 15000ULL))) {
        s_lastClientBotDiagMs = nowMs;
        LogMsg("[LAN-CLIENT] BotSync: liveBots=%d friendly=%d localTeam=%u hudWidget=0x%p indCls=0x%p activeInd=%d(+%d) groundedNow=%d(tot=%lld) floating=%d relZ=[%.1f..%.1f] targetZ=%.1f",
            liveBotsSeen, friendlyBotsSeen, static_cast<unsigned>(localTeam), hudWidget, g_clientPlayerIndCls,
            activeIndAfter, addedIndWidgets,
            groundedNow, static_cast<long long>(g_clientBotFeetFixes), floatingAfter,
            minRelZSeen < 500.0f ? minRelZSeen : 0.0f,
            maxRelZSeen > -500.0f ? maxRelZSeen : 0.0f, wantZ);
    }
    (void)thisGS;
}

// Client-side HostSync receiver (NM_Client == 3):
// Decodes Host's replicated settings from AShooterGameState::AllowedCheatRoles (+0x3C0),
// syncs HLLFaction custom factions, MapIntel, sandbox rules, UnlockAllLoadouts, PerfMapIconCull
// frame counter, and F8 overlay shortcut without touching server-only AI/Tank/Commander loops.
void OnClientGameStateFrame(void* thisGS, void* world, void* activePC) {
    if (!thisGS || !IsSafeUObjectLive(thisGS) || !g_fnGetNetMode || g_fnGetNetMode(thisGS) != 3) return;
    if (g_matchLeavingFreeze) return;

    const float worldTime = (world && IsSafeUObjectLive(world))
        ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520) : 0.0f;
    const bool newFrame = !(std::isfinite(worldTime) && worldTime > 0.0f && worldTime == g_lastClientWorldTime);
    if (newFrame) {
        g_lastClientWorldTime = worldTime;
        ++g_mapIconCullFrameId;
    }

    if (activePC && IsSafeUObjectLive(activePC)) {
        SyncClientReplicatedBots(thisGS, world, activePC);
    }

    const DWORD nowMs = GetTickCount();
    const bool f8Down = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    if (f8Down && !g_f8WasDown && g_panelExePath[0] != L'\0' && (nowMs - g_lastPanelSpawnMs) > 1500u) {
        HANDLE hPanelMutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\HLL_SoloFieldPanel_Mutex");
        const bool panelRunning = (hPanelMutex != nullptr);
        if (hPanelMutex) CloseHandle(hPanelMutex);
        if (!panelRunning) {
            g_lastPanelSpawnMs = nowMs;
            wchar_t cmdLine[MAX_PATH + 32] = {};
            std::swprintf(cmdLine, MAX_PATH + 32, L"\"%ls\" --overlay", g_panelExePath);
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(g_panelExePath, cmdLine, nullptr, nullptr, FALSE, 0, nullptr,
                               g_rootDirPath[0] ? g_rootDirPath : nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                LogMsg("Launched in-game F8 control panel overlay on NM_Client (%ls)", g_panelExePath);
            }
        }
    }
    g_f8WasDown = f8Down;

    HLLHostSync::Payload payload{};
    if (HLLHostSync::TryDecodeFromGameState(thisGS, payload)) {
        if (g_clientHostSyncGS != nullptr && g_clientHostSyncGS != thisGS) {
            UnpinAllMatchAssets("client_map_change");
        }
        const bool firstOrChanged = !g_clientHostSyncValid || g_clientHostSyncGS != thisGS ||
                                    payload.seq != g_clientHostSync.seq ||
                                    !HLLHostSync::PayloadFieldsEqual(payload, g_clientHostSync);
        const int prevFreeBuild = g_cfgInstantFreeBuild;
        g_clientHostSyncValid  = true;
        g_clientHostSync       = payload;
        g_clientHostSyncGS     = thisGS;
        g_cfgFactionTeam1      = payload.factionTeam1;
        g_cfgFactionTeam2      = payload.factionTeam2;
        g_cfgMapEnemyInfantry  = payload.mapEnemyInfantry;
        g_cfgMapEnemyVehicles  = payload.mapEnemyVehicles;
        g_cfgMapEnemySpawns    = payload.mapEnemySpawns;
        g_cfgFreeTeamSwitch    = payload.freeTeamSwitch;
        g_cfgInstantFreeBuild  = payload.instantFreeBuild;
        g_cfgFreeSatchelPlace  = payload.freeSatchelPlace;
        g_cfgFreeRoles         = payload.freeRoles;
        g_cfgPerfMapIconCull   = payload.perfMapIconCull;
        g_cfgPerfFarMarkerCull = payload.perfFarMarkerCull;
        g_cfgTankAmmo          = payload.tankAmmo;
        g_cfgPlayerTankGod     = payload.playerTankGod;
        g_cfgZombieTeam        = payload.zombieTeam;
        g_cfgTankBattleMode    = payload.tankBattleMode;
        g_cfgFastVehicleRepair = payload.fastVehicleRepair;
        HLLAI::GetConfig().zombieTeam = HLLAI::NormalizeZombieTeam(payload.zombieTeam);
        HLLFaction::SetZombieTeam(HLLAI::GetConfig().zombieTeam);

        HLLFaction::OnClientTick(world, thisGS, true, payload.factionTeam1, payload.factionTeam2);
        if (firstOrChanged) {
            LogMsg("[HostSync] [NM_Client] Synced host config (seq=%u f1=%u f2=%u um=%u gu=%u uu=%u ru=%u gh=%u uh=%u rh=%u bh=%u map=%u/%u/%u rules=%u/%u/%u/%u)",
                static_cast<unsigned>(payload.seq),
                static_cast<unsigned>(payload.factionTeam1), static_cast<unsigned>(payload.factionTeam2),
                static_cast<unsigned>(payload.uniformMode), static_cast<unsigned>(payload.gerUniform),
                static_cast<unsigned>(payload.usUniform), static_cast<unsigned>(payload.rusUniform),
                static_cast<unsigned>(payload.gerHelmet), static_cast<unsigned>(payload.usHelmet),
                static_cast<unsigned>(payload.rusHelmet), static_cast<unsigned>(payload.botHeadMode),
                static_cast<unsigned>(payload.mapEnemyInfantry), static_cast<unsigned>(payload.mapEnemyVehicles),
                static_cast<unsigned>(payload.mapEnemySpawns), static_cast<unsigned>(payload.freeTeamSwitch),
                static_cast<unsigned>(payload.instantFreeBuild), static_cast<unsigned>(payload.freeSatchelPlace),
                static_cast<unsigned>(payload.freeRoles));
            ApplyTeamSwitchSandbox(thisGS, g_cfgFreeTeamSwitch != 0);
            if (world && IsSafeUObjectLive(world)) {
                SyncUpgradeDataSupplies(world, g_cfgInstantFreeBuild != 0, prevFreeBuild != g_cfgInstantFreeBuild);
            }
        }
        if (newFrame && activePC && IsSafeUObjectLive(activePC)) {
            void* hp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(activePC) + 0x250);
            if (hp && IsSafeUObjectLive(hp) && g_fnShooterCharStaticClass &&
                IsA_Fast(hp, g_fnShooterCharStaticClass())) {
                ApplyHumanHammerBuildPolicy(hp, g_cfgInstantFreeBuild != 0);
                ApplyHumanBlowtorchRepairPolicy(hp, (g_cfgFastVehicleRepair != 0 || g_cfgTankBattleMode != 0), false, 0.0f);
            }
        }
    } else {
        if (g_clientHostSyncGS != thisGS) {
            g_clientHostSyncValid = false;
            g_clientHostSyncGS    = thisGS;
        }
        HLLFaction::OnClientTick(world, thisGS, false, 0, 0);
    }

    if (newFrame && world && IsSafeUObjectLive(world)) {
        bool humanOnDeployScreen = false;
        if (activePC && IsSafeUObjectLive(activePC) && g_fnShooterCharStaticClass) {
            void* hp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(activePC) + 0x250);
            void* chrCls = g_fnShooterCharStaticClass();
            humanOnDeployScreen = (!hp || !IsSafeUObjectLive(hp) || !chrCls || !IsA_Fast(hp, chrCls));
        }
        UnlockAllLoadouts(world, humanOnDeployScreen);
    }
}

// VTable Hook #4a: AShooterGameState::Tick (fires on modes with bCanEverTick=true)
void Hook_GameState_Tick(void* thisGS, float deltaSeconds) {
    g_fnOrigGameStateTick(thisGS, deltaSeconds);
    if (!thisGS || !IsSafeUObjectLive(thisGS)) {
        if (PollLeavingMatchFlag()) EnterLeaveMatchFreeze(thisGS, nullptr, "leaving_flag_invalid_gs");
        return;
    }
    void** gsVtbl = *reinterpret_cast<void***>(thisGS);
    void* world = nullptr;
    if (IsValidAlignedPtr(gsVtbl)) {
        auto fnGetWorld = reinterpret_cast<FnPtr1>(gsVtbl[0x150 / sizeof(void*)]);
        if (fnGetWorld) world = fnGetWorld(thisGS);
    }
    if (CheckOrUpdateLeaveFreeze(thisGS, world)) return;
    const int32_t nm = g_fnGetNetMode ? g_fnGetNetMode(thisGS) : 0;
    if (nm == 3) {
        OnClientGameStateFrame(thisGS, world, nullptr);
        return;
    }
    OnListenServerGameStateFrame(thisGS, nullptr, deltaSeconds);
    if (!g_matchLeavingFreeze && nm == 2) {
        SuppressLocalHumanNonMgMount(thisGS, nullptr);
    }
}

// VTable Hook #4b: AShooterPlayerController::Tick (ALWAYS ticks every frame on Warfare/Offensive/Skirmish)
// Deploy guarantee (per-PlayerController isolated!): when the deployment countdown ends and the native
// pipeline has not produced a pawn (silent refusals, e.g. a Garrison blocked by nearby enemies), restart
// ONLY that specific PlayerController and place the pawn at its chosen spawn without ever affecting the Host
// or other connected LAN/PvE players!
void CheckHumanDeployWatchdog(void* thisPC, void* world, void* gs) {
    if (!world || !gs || !thisPC) return;
    auto wit = g_deployWatchdogs.find(thisPC);
    if (wit == g_deployWatchdogs.end()) return;
    HumanDeployWatchdogState& wd = wit->second;

    auto* pcBytes = reinterpret_cast<uint8_t*>(thisPC);
    if (*reinterpret_cast<void**>(pcBytes + 0xA38) != nullptr) return; // Player is in OBS AdminCam
    void* pawn = *reinterpret_cast<void**>(pcBytes + 0x250);
    void* charClass = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
    const float worldTime = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520);

    // Keep a rescued pawn pinned at the chosen spawn for a moment (late HQ relocation guard)
    if (wd.pinPawn && pawn == wd.pinPawn && worldTime < wd.pinUntil) {
        void* root = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(pawn) + 0x130);
        if (root) {
            const float* p = reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(root) + 0x1D0);
            const float dx = p[0] - wd.pinLoc[0], dy = p[1] - wd.pinLoc[1];
            if (dx * dx + dy * dy > 1500.0f * 1500.0f) HLLAI::PlaceActorNear(pawn, wd.pinLoc, 1);
        }
    } else if (wd.pinPawn && (pawn != wd.pinPawn || worldTime >= wd.pinUntil)) {
        wd.pinPawn = nullptr;
    }

    if (!wd.pending) return;
    if (pawn && charClass && IsA_Fast(pawn, charClass)) {
        wd.pending  = false;   // native deploy succeeded
        wd.spawn    = nullptr;
        wd.attempts = 0;
        return;
    }
    if (worldTime < wd.due + 0.45f) return;
    if (wd.attempts >= 6) {
        wd.pending = false;
        return;
    }
    ++wd.attempts;
    wd.due = worldTime + 0.8f; // retry cadence if still no pawn

    void* gm = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x128);
    void* gmClass = g_fnGMStaticClass ? g_fnGMStaticClass() : nullptr;
    if (!gm || !gmClass || !IsA_Fast(gm, gmClass)) return;

    void* ps = *reinterpret_cast<void**>(pcBytes + 0x228);
    void* psClass = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    const bool validPS = (ps && psClass && IsA_Fast(ps, psClass));
    const uint8_t playerTeam = validPS ? *(reinterpret_cast<uint8_t*>(ps) + 0x4B4) : 0;

    // Refresh target location from chosen spawn (preferring native SpawnLocations +0x340 ring!)
    bool chosenRegistered = false;
    float spawnPt[3] = { wd.loc[0], wd.loc[1], wd.loc[2] };
    bool hasSpawnPt = wd.hasLoc;
    int32_t chosenLocCount = 0;
    void* dynClass = g_fnDynSpawnStaticClass ? g_fnDynSpawnStaticClass() : nullptr;

    auto* gsBytes = reinterpret_cast<uint8_t*>(gs);
    void* spData = *reinterpret_cast<void**>(gsBytes + 0x410);
    int32_t spNum = *reinterpret_cast<int32_t*>(gsBytes + 0x418);
    if (spData && spNum > 0 && spNum <= 4096) {
        auto** spawns = reinterpret_cast<void**>(spData);
        for (int32_t i = 0; i < spNum; ++i) {
            if (!wd.spawn || spawns[i] != wd.spawn) continue;
            chosenRegistered = true;
            auto* spBytes = reinterpret_cast<uint8_t*>(wd.spawn);
            if (dynClass && IsA_Fast(wd.spawn, dynClass)) {
                chosenLocCount = EnsureDynamicSpawnLocations(wd.spawn);
                auto* locData = *reinterpret_cast<const UEVec3* const*>(spBytes + 0x340);
                if (locData && chosenLocCount > 0 && chosenLocCount <= 512) {
                    const int32_t idx = (wd.attempts - 1) % chosenLocCount;
                    if (std::isfinite(locData[idx].x) && std::isfinite(locData[idx].y) && std::isfinite(locData[idx].z)) {
                        spawnPt[0] = locData[idx].x;
                        spawnPt[1] = locData[idx].y;
                        spawnPt[2] = locData[idx].z;
                        hasSpawnPt = true;
                    }
                }
            }
            void* rootComp = *reinterpret_cast<void**>(spBytes + 0x130);
            if (rootComp) {
                const auto* pos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0);
                if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]) &&
                    std::fabs(pos[0]) < 5e6f && std::fabs(pos[1]) < 5e6f && std::fabs(pos[2]) < 5e6f) {
                    wd.loc[0] = pos[0]; wd.loc[1] = pos[1]; wd.loc[2] = pos[2];
                    wd.hasLoc = true;
                    if (!hasSpawnPt) {
                        const float ang = static_cast<float>(wd.attempts) * 1.0471975f;
                        spawnPt[0] = pos[0] + std::cos(ang) * 200.0f;
                        spawnPt[1] = pos[1] + std::sin(ang) * 200.0f;
                        spawnPt[2] = pos[2] + 95.0f;
                        hasSpawnPt = true;
                    }
                }
            }
            break;
        }
        // Fallback if no spawn actor was captured: pick first registered friendly spawn
        if (!hasSpawnPt && playerTeam != 0) {
            for (int32_t i = 0; i < spNum; ++i) {
                void* sp = spawns[i];
                if (!sp) continue;
                void* rootComp = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(sp) + 0x130);
                if (!rootComp) continue;
                const auto* pos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0);
                if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2]) &&
                    std::fabs(pos[0]) < 5e6f && std::fabs(pos[1]) < 5e6f && std::fabs(pos[2]) < 5e6f) {
                    wd.loc[0] = pos[0]; wd.loc[1] = pos[1]; wd.loc[2] = pos[2];
                    wd.hasLoc = true;
                    spawnPt[0] = pos[0] + 200.0f; spawnPt[1] = pos[1]; spawnPt[2] = pos[2] + 95.0f;
                    hasSpawnPt = true;
                    break;
                }
            }
        }
    }
    const bool hasLoc = wd.hasLoc;
    float loc[3] = { wd.loc[0], wd.loc[1], wd.loc[2] };
    void* chosen = wd.spawn;
    const int attempt = wd.attempts;

    // 1. Destroy any lingering non-soldier pawn (e.g. ShooterSpectatorPawn) just like OnDeployTimerExpired
    //    (0x00B31BF8..0x00B31C08) so AGameModeBase::RestartPlayerAtTransform spawns a fresh soldier.
    if (pawn && (!charClass || !IsA_Fast(pawn, charClass))) {
        if (g_fnControllerUnPossess) g_fnControllerUnPossess(thisPC);
        if (g_fnActorDestroy) g_fnActorDestroy(pawn, 0, 1);
    }

    // 2. Record chosen spawn on PlayerState (+0x398) if still valid
    if (validPS && chosenRegistered && chosen) {
        *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(ps) + 0x398) = chosen;
    }

    // 3. Call AShooterGameMode::RestartPlayerAtTransform (+0x788 = 0x00B3FA80), NOT RestartPlayer (+0x778)!
    void** gmVtbl = *reinterpret_cast<void***>(gm);
    if (hasSpawnPt) {
        UETransform xform{};
        xform.rx = 0.0f; xform.ry = 0.0f; xform.rz = 0.0f; xform.rw = 1.0f;
        xform.tx = spawnPt[0]; xform.ty = spawnPt[1]; xform.tz = spawnPt[2]; xform.tpad = 0.0f;
        xform.sx = 1.0f; xform.sy = 1.0f; xform.sz = 1.0f; xform.spad = 0.0f;
        auto fnRestartAtTransform = reinterpret_cast<FnVoid3>(gmVtbl[0x788 / sizeof(void*)]);
        if (fnRestartAtTransform) fnRestartAtTransform(gm, thisPC, &xform);
    } else {
        auto fnRestart = reinterpret_cast<FnVoid2>(gmVtbl[0x778 / sizeof(void*)]);
        if (fnRestart) fnRestart(gm, thisPC);
    }

    void* newPawn = *reinterpret_cast<void**>(pcBytes + 0x250);
    const bool isChar = (newPawn && charClass && IsA_Fast(newPawn, charClass));
    bool placed = false;
    if (isChar) {
        if (validPS && g_fnPSOnPawnRestarted) {
            g_fnPSOnPawnRestarted(ps); // sets LastPawnRestartTime (+0x440) & broadcasts OnPlayerDeployed
        }
        if (hasLoc) {
            void* root = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(newPawn) + 0x130);
            float distSq = 0.0f;
            if (root) {
                const float* p = reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(root) + 0x1D0);
                const float dx = p[0] - loc[0], dy = p[1] - loc[1];
                distSq = dx * dx + dy * dy;
            }
            if (distSq > 1500.0f * 1500.0f) {
                placed = HLLAI::PlaceActorNear(newPawn, loc, attempt);
            } else {
                placed = true;
            }
            wd.pinPawn   = newPawn;
            wd.pinUntil  = worldTime + 1.5f;
            wd.pinLoc[0] = loc[0]; wd.pinLoc[1] = loc[1]; wd.pinLoc[2] = loc[2];
        }
        wd.pending  = false;
        wd.spawn    = nullptr;
        wd.attempts = 0;
    }
    const LONG64 rescues = InterlockedIncrement64(&g_deployRescueCalls);
    LogMsg("Human deploy guaranteed at countdown end (pc=0x%p, local=%d, rescues=%lld, attempt=%d, spawn=0x%p, locs=%d, isChar=%d, placed=%d, loc=%.0f,%.0f,%.0f, pawn=0x%p)",
        thisPC, IsLocalPlayerControllerSafe(thisPC) ? 1 : 0,
        static_cast<long long>(rescues), attempt, chosen, chosenLocCount, isChar ? 1 : 0, placed ? 1 : 0,
        spawnPt[0], spawnPt[1], spawnPt[2], newPawn);
}

// ---------------------------------------------------------------------------
// Native Practice-Range / Admin Observer Free-Camera (F7 Hotkey + Panel Button)
//   Reuses HLL's built-in AShooterPlayerController::ToggleAdminCam (AdminCam).
//   Allows players to fly freely anywhere over the battlefield & watch AI fight,
//   then press F7 again to drop seamlessly back into their live soldier or map!
// ---------------------------------------------------------------------------
void PollLocalObserverCamToggle(void* thisPC, void* world, int32_t pcNetMode) {
    if (!g_fnSPCToggleAdminCam || !thisPC || !world || g_matchLeavingFreeze) return;
    if (!IsSafeUObjectLive(thisPC) || !IsSafeUObjectLive(world)) return;

    // Must be the local human PlayerController (APlayerController::IsLocalPlayerController at vtbl +0x6A8)
    void** pcVtbl = *reinterpret_cast<void***>(thisPC);
    if (!IsValidAlignedPtr(pcVtbl)) return;
    auto fnIsLocalPC = reinterpret_cast<FnBool1>(pcVtbl[0x6A8 / sizeof(void*)]);
    if (!fnIsLocalPC || !fnIsLocalPC(thisPC)) return;

    const ULONGLONG nowMs = GetTickCount64();
    const char* triggerSrc = nullptr;

    // 1. Check IPC flag from Control Panel button (obs_toggle.flag)
    if (g_obsToggleFlagPath[0] != L'\0' && (nowMs - g_obsLastFlagPollMs) >= 180u) {
        g_obsLastFlagPollMs = nowMs;
        if (GetFileAttributesW(g_obsToggleFlagPath) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW(g_obsToggleFlagPath);
            triggerSrc = "panel";
        }
    }

    // 2. Check rising edge of F7 hotkey while HLL window is foreground
    const bool f7Down = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    const bool f7Edge = f7Down && !g_obsF7PrevDown;
    g_obsF7PrevDown = f7Down;
    if (!triggerSrc && f7Edge) {
        HWND fg = GetForegroundWindow();
        DWORD fgPid = 0;
        if (fg) GetWindowThreadProcessId(fg, &fgPid);
        if (fgPid == GetCurrentProcessId()) {
            triggerSrc = "F7";
        }
    }

    if (!triggerSrc) return;
    if ((nowMs - g_obsLastToggleMs) < 350u) return;
    g_obsLastToggleMs = nowMs;

    auto* pcB = reinterpret_cast<uint8_t*>(thisPC);
    void* beforeCam = *reinterpret_cast<void**>(pcB + 0xA38);
    void* ps        = *reinterpret_cast<void**>(pcB + 0x228);
    void* pawn      = *reinterpret_cast<void**>(pcB + 0x250);
    void* gm        = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x128);
    void* gmAdmCls  = (gm && IsSafeUObjectLive(gm)) ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(gm) + 0x328) : nullptr;

    uint8_t team = 0, activeFlag = 0;
    void* psClass = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    const bool validPS = (ps && IsSafeUObjectLive(ps) && (!psClass || IsA_Fast(ps, psClass)));
    if (validPS) {
        team       = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
        activeFlag = *(reinterpret_cast<const uint8_t*>(ps) + 0x808);
    }

    // If entering OBS while already seated in a vehicle, native CanPawnEnterAdminCam refuses safely
    void* seat = nullptr;
    void* charClass = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
    if (pawn && IsSafeUObjectLive(pawn) && (!charClass || IsA_Fast(pawn, charClass))) {
        seat = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(pawn) + 0x1058);
    }

    // If entering OBS right from the deploy screen (Team chosen, no pawn yet) and PS+0x808 == 0,
    // allow ToggleAdminCam cleanly on ListenServer without forcing the player to deploy first!
    bool tempActivePatched = false;
    if (!beforeCam && pcNetMode == 2 && validPS && (team == 1u || team == 2u) && !pawn && activeFlag == 0u) {
        *(reinterpret_cast<uint8_t*>(ps) + 0x808) = 1u;
        tempActivePatched = true;
    }

    const bool deployVisBefore = (g_fnSPCIsDeploymentScreenVisible && g_fnSPCIsDeploymentScreenVisible(thisPC));
    void* hud = *reinterpret_cast<void**>(pcB + 0x2B0);
    const bool validHud = (hud && IsSafeUObjectLive(hud));

    g_fnSPCToggleAdminCam(thisPC);

    void* afterCam = *reinterpret_cast<void**>(pcB + 0xA38);
    if (!beforeCam && afterCam) {
        // Entered OBS cleanly: hide blocking deployment screen overlay if we launched from deploy screen!
        g_obsPatchedActive = tempActivePatched;
        if (deployVisBefore && validHud && g_fnHUDHideDeploymentScreen) {
            g_fnHUDHideDeploymentScreen(hud);
            g_obsHidDeployScreen = true;
        } else {
            g_obsHidDeployScreen = false;
        }
    } else if (beforeCam && !afterCam) {
        // Exited OBS cleanly: restore deploy screen if we entered from deploy screen & still have no pawn!
        if (g_obsPatchedActive && !pawn && validPS && *(reinterpret_cast<const uint8_t*>(ps) + 0x808) == 1u) {
            *(reinterpret_cast<uint8_t*>(ps) + 0x808) = 0u;
        }
        g_obsPatchedActive = false;
        if (g_obsHidDeployScreen && !pawn && validHud && g_fnHUDShowDeploymentScreen) {
            g_fnHUDShowDeploymentScreen(hud);
        }
        g_obsHidDeployScreen = false;
    } else if (tempActivePatched && !afterCam && validPS) {
        *(reinterpret_cast<uint8_t*>(ps) + 0x808) = 0u;
    }

    const char* stateStr = (!beforeCam && afterCam) ? "ENTERED"
                         : (beforeCam && !afterCam) ? "EXITED"
                         : (pcNetMode == 3)         ? "CLIENT_RPC_SENT"
                         : "UNCHANGED";
    LogMsg("[OBS-CAM] ToggleAdminCam(%s) -> %s (netMode=%d before=0x%p after=0x%p team=%u active=%u tempAct=%d hidDeploy=%d pawn=0x%p seat=0x%p gmAdmCls=0x%p)",
        triggerSrc, stateStr, pcNetMode, beforeCam, afterCam,
        static_cast<unsigned>(team), static_cast<unsigned>(activeFlag), tempActivePatched ? 1 : 0,
        g_obsHidDeployScreen ? 1 : 0, pawn, seat, gmAdmCls);
}

void Hook_SPC_Tick(void* thisPC, float deltaSeconds) {
    g_fnOrigActorTick(thisPC, deltaSeconds);
    if (!thisPC || !IsSafeUObjectLive(thisPC)) return;
    if (PollLeavingMatchFlag()) {
        EnterLeaveMatchFreeze(g_activeMapGS, g_activeMapWorld, "leaving_match.flag");
        return;
    }
    const bool isLocalPC = IsLocalPlayerControllerSafe(thisPC);
    if (isLocalPC) {
        TickInGameSettingsGuard();
    }
    const int32_t pcNetMode = g_fnGetNetMode ? g_fnGetNetMode(thisPC) : 0;
    if (pcNetMode == 3) {
        if (!isLocalPC) return;
        void** pcVtbl = *reinterpret_cast<void***>(thisPC);
        auto fnGetWorld = IsValidAlignedPtr(pcVtbl) ? reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]) : nullptr;
        void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
        if (IsSafeUObjectLive(world)) {
            void* gs = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x130);
            void* gsClass = g_fnGSStaticClass ? g_fnGSStaticClass() : nullptr;
            if (gs && IsSafeUObjectLive(gs) && gsClass && IsA_Fast(gs, gsClass)) {
                OnClientGameStateFrame(gs, world, thisPC);
                PollLocalObserverCamToggle(thisPC, world, pcNetMode);
            }
        }
        return;
    }
    if (pcNetMode != 2) {
        if (g_clientHostSyncValid || g_clientHostSyncGS != nullptr) {
            g_clientHostSyncValid = false;
            g_clientHostSyncGS    = nullptr;
            g_clientBotSyncWorld  = nullptr;
            UnpinAllMatchAssets("client_return_to_menu");
        }
        static ULONGLONG s_lastMenuFactionPollMs64 = 0;
        const ULONGLONG now64 = GetTickCount64();
        if (s_lastMenuFactionPollMs64 == 0 || (now64 - s_lastMenuFactionPollMs64) >= 500ULL) {
            s_lastMenuFactionPollMs64 = now64;
            RefreshFactionOverridesFromIni();
        }
        void** pcVtbl = *reinterpret_cast<void***>(thisPC);
        auto fnGetWorld = IsValidAlignedPtr(pcVtbl) ? reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]) : nullptr;
        void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
        HLLFaction::OnListenServerTick(world, nullptr, false);
        return;
    }

    void** pcVtbl = *reinterpret_cast<void***>(thisPC);
    auto fnGetWorld = IsValidAlignedPtr(pcVtbl) ? reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]) : nullptr;
    void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
    if (!IsSafeUObjectLive(world)) {
        if (g_matchLeavingFreeze || PollLeavingMatchFlag(true)) {
            EnterLeaveMatchFreeze(g_activeMapGS, nullptr, "invalid_world");
        }
        return;
    }
    void* gs = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x130);
    void* gsClass = g_fnGSStaticClass ? g_fnGSStaticClass() : nullptr;
    if (gs && IsSafeUObjectLive(gs) && gsClass && IsA_Fast(gs, gsClass)) {
        if (CheckOrUpdateLeaveFreeze(gs, world)) return;
        // Pass activePC ONLY when thisPC is the Host's local PlayerController (never a remote LAN/PvE client PC!)
        OnListenServerGameStateFrame(gs, isLocalPC ? thisPC : nullptr, deltaSeconds);
        if (!g_matchLeavingFreeze) {
            CheckHumanDeployWatchdog(thisPC, world, gs);
            if (isLocalPC) {
                SuppressLocalHumanNonMgMount(gs, thisPC);
                PollLocalObserverCamToggle(thisPC, world, pcNetMode);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #10: AShooterPlayerController::ServerDeployAtSpawn & ServerDeploy
//   Clamps requested spawn's NextWaveTime (+0x2AC) to <= 5s and arms the per-PC deploy watchdog
//   so a silent OnDeployTimerExpired failure (0x00B323EE) can NEVER hang human respawn.
// ---------------------------------------------------------------------------
void Hook_ServerDeployAtSpawn(void* thisPC, void* spawnActor, float deployTime, const void* deployOpts) {
    if (!g_matchLeavingFreeze && thisPC && g_fnGetNetMode(thisPC) == 2) {
        void** pcVtbl = *reinterpret_cast<void***>(thisPC);
        auto fnGetWorld = reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]);
        void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
        const float worldTime = world
            ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520) : 0.0f;

        void* gs = world ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x130) : nullptr;
        float serverTime = worldTime;
        if (gs && g_fnGSStaticClass && IsA_Fast(gs, g_fnGSStaticClass())) {
            void** gsVtbl = *reinterpret_cast<void***>(gs);
            auto fnGetServerTime = reinterpret_cast<FnFloat1>(gsVtbl[0x630 / sizeof(void*)]);
            if (fnGetServerTime) {
                const float st = fnGetServerTime(gs);
                if (std::isfinite(st) && st > 0.0f) serverTime = st;
            }
        }

        void* dynClass = g_fnDynSpawnStaticClass ? g_fnDynSpawnStaticClass() : nullptr;
        float wait = std::isfinite(deployTime) ? std::max(0.0f, std::min(5.0f, deployTime)) : 0.0f;
        int32_t spawnLocs = -1;
        if (spawnActor && dynClass && IsA_Fast(spawnActor, dynClass)) {
            auto* spBytes = reinterpret_cast<uint8_t*>(spawnActor);
            EnsureDynamicSpawnWaveRunning(spawnActor, serverTime);
            spawnLocs = *reinterpret_cast<int32_t*>(spBytes + 0x348);
            const float nextWave = *reinterpret_cast<const float*>(spBytes + 0x2AC);
            if (serverTime > 0.5f && std::isfinite(nextWave)) {
                wait = std::max(0.0f, std::min(5.2f, nextWave - serverTime));
            }
        }

        HumanDeployWatchdogState& wd = g_deployWatchdogs[thisPC];
        wd.pending   = true;
        wd.spawn     = spawnActor;
        wd.startTime = worldTime;
        wd.attempts  = 0;
        wd.due       = worldTime + wait;   // the on-screen countdown end
        wd.hasLoc    = false;
        if (spawnActor) {
            void* rootComp = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(spawnActor) + 0x130);
            if (rootComp) {
                const auto* pos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0);
                if (std::isfinite(pos[0]) && std::isfinite(pos[1]) && std::isfinite(pos[2])) {
                    wd.loc[0] = pos[0]; wd.loc[1] = pos[1]; wd.loc[2] = pos[2];
                    wd.hasLoc = true;
                }
            }
        }
        LogMsg("Human ServerDeployAtSpawn (pc=0x%p, local=%d, spawn=0x%p, locs=%d, reqTime=%.2f, countdown=%.2f, worldTime=%.2f)",
            thisPC, IsLocalPlayerControllerSafe(thisPC) ? 1 : 0, spawnActor, spawnLocs, deployTime, wait, worldTime);
    }
    g_fnOrigServerDeployAtSpawn(thisPC, spawnActor, deployTime, deployOpts);
}

void Hook_ServerDeploy(void* thisPC, uint8_t role, uint8_t loadout, float deployTime) {
    if (!g_matchLeavingFreeze && thisPC && g_fnGetNetMode(thisPC) == 2) {
        void** pcVtbl = *reinterpret_cast<void***>(thisPC);
        auto fnGetWorld = reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]);
        void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
        const float worldTime = world
            ? *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520) : 0.0f;

        HumanDeployWatchdogState& wd = g_deployWatchdogs[thisPC];
        // Keep the spawn chosen on the map (ServerDeploy only carries role/loadout); never reset it to HQ.
        const bool freshSelection = wd.pending && (worldTime - wd.startTime) < 20.0f;
        if (!freshSelection) {
            wd.spawn  = nullptr;
            wd.hasLoc = false;
            wd.due    = worldTime;
        }
        const float wait = std::isfinite(deployTime) ? std::max(0.0f, std::min(5.0f, deployTime)) : 0.0f;
        wd.pending   = true;
        wd.startTime = worldTime;
        wd.attempts  = 0;
        wd.due       = std::max(wd.due, worldTime + wait);
        LogMsg("Human ServerDeploy (pc=0x%p, local=%d, role=%u, loadout=%u, reqTime=%.2f, keepSpawn=0x%p, worldTime=%.2f)",
            thisPC, IsLocalPlayerControllerSafe(thisPC) ? 1 : 0,
            static_cast<unsigned>(role), static_cast<unsigned>(loadout), deployTime, wd.spawn, worldTime);
        if (world && IsSafeUObjectLive(world)) {
            UnlockAllLoadouts(world, true, true);
        }
    }
    g_fnOrigServerDeploy(thisPC, role, loadout, deployTime);
}

// ---------------------------------------------------------------------------
// VTable Hook #5: UHLLMapComponent::BeginPlay
//   Ensures every AShooterCharacter (human player AND AShooterBot) on NM_ListenServer
//   spawns native BP_MapData_Player_C so UHLLMapIcon_Player displays the local player
//   (yellow arrow + ring) and friendly bots (green squad / blue team with role badges),
//   while hiding enemy units just like vanilla HLL.
// ---------------------------------------------------------------------------
void Hook_UHLLMapComponent_BeginPlay(void* thisComp) {
    if (!thisComp) return;

    auto* comp = reinterpret_cast<uint8_t*>(thisComp);
    void* owner = *reinterpret_cast<void**>(comp + 0xA0);
    bool  patched = false;
    bool  isBot   = false;
    void* origClass = nullptr;
    uint8_t origFlags = 0;
    void* appliedClass = nullptr;

    if (owner && *reinterpret_cast<void**>(comp + 0xC0) == nullptr) {
        void* charClass = g_fnShooterCharStaticClass();
        if (charClass && IsA_Fast(owner, charClass) && g_fnGetNetMode(owner) == 2) {
            void* world = *reinterpret_cast<void**>(comp + 0xA8);
            if (!world) {
                void** ownerVtbl = *reinterpret_cast<void***>(owner);
                auto fnGetWorld = reinterpret_cast<FnPtr1>(ownerVtbl[0x150 / sizeof(void*)]);
                if (fnGetWorld) world = fnGetWorld(owner);
            }
            void* gs = world ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x130) : nullptr;
            void* gsClass = g_fnGSStaticClass();
            if (gs && gsClass && IsA_Fast(gs, gsClass)) {
                void* playerRep = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(gs) + 0x720);
                void* repDataClass = playerRep
                    ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(playerRep) + 0x228) : nullptr;
                void* basePlayerDataClass = g_fnMapDataPlayerClass();

                if (repDataClass && basePlayerDataClass &&
                    IsClassChildOf_Fast(repDataClass, basePlayerDataClass)) {
                    void* repCdo = GetClassCDO(repDataClass);
                    void* repIconClass = repCdo
                        ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(repCdo) + 0x220) : nullptr;

                    if (repIconClass) {
                        origClass = *reinterpret_cast<void**>(comp + 0xB0);
                        origFlags = *(comp + 0xB8);

                        bool curHasValidIcon = false;
                        if (origClass && IsClassChildOf_Fast(origClass, basePlayerDataClass)) {
                            void* curCdo = GetClassCDO(origClass);
                            curHasValidIcon = (curCdo != nullptr &&
                                *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(curCdo) + 0x220) != nullptr);
                        }

                        if (!curHasValidIcon) {
                            *reinterpret_cast<void**>(comp + 0xB0) = repDataClass;
                        }
                        *(comp + 0xB8) = origFlags | 1; // Ensure bAutoSpawn = true
                        appliedClass = *reinterpret_cast<void**>(comp + 0xB0);

                        const uintptr_t ownerVtblAddr = reinterpret_cast<uintptr_t>(*reinterpret_cast<void***>(owner));
                        isBot = (ownerVtblAddr == g_gameBase + ResolveRva(kRva_VTable_AShooterBot));
                        patched = true;
                    }
                }
            }
        }
    }

    g_fnOrigMapCompBeginPlay(thisComp);

    if (patched) {
        const LONG64 n = InterlockedIncrement64(&g_playerMapCompCalls);
        if (!isBot || n <= 5 || (n % 40) == 0) {
            void* spawned = *reinterpret_cast<void**>(comp + 0xC0);
            LogMsg("UHLLMapComponent::BeginPlay native player icon enabled (count=%lld, isBot=%d, owner=0x%p, origCls=0x%p, origFlags=0x%02X, cls=0x%p, data=0x%p)",
                static_cast<long long>(n), isBot ? 1 : 0, owner, origClass,
                static_cast<unsigned>(origFlags), appliedClass, spawned);
        }
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #6: Native Tactical & Deployment Map Enemy Intel Icons
//   On NM_ListenServer (2), temporarily enables admin-map visibility ([pc + 0xA38] != null)
//   during icon Update(this, arg1, arg2) and restores immediately afterwards:
//     - UHLLMapIcon_Player::Update (slot 0x033E74A0): enemy infantry in RED
//     - UHLLMapIcon_Vehicle / SeatBase / HalfTrack::Update: enemy tanks/vehicles in RED (gated by MapEnemyVehicles)
//     - UHLLMapIcon_Garrison / Airhead / SpawnBase / Outpost / MobileSpawn / ForwardPosition::Update:
//       enemy Garrisons & Outposts in RED (gated by MapEnemySpawns; deploy button remains disabled via team check)
// ---------------------------------------------------------------------------
// P3: Check if a map icon widget and its entire parent UWidget/UUserWidget chain are visible
// (cached per parent per frame so 65+ icons walk the ancestor chain only ONCE per frame).
bool IsMapIconWidgetChainVisible(void* iconWidget) {
    if (!g_fnWidgetIsVisible || !g_fnWidgetGetParent || !IsSafeUObjectLive(iconWidget)) return true;

    // Check only the ancestor map-widget chain (NOT iconWidget itself): when MapEnemyInfantry/
    // Vehicles/Spawns=0 collapses an enemy icon, its parent map container is still visible when
    // the map is open, so toggling the setting 0->1 re-runs Update() and restores enemy icons
    // immediately while still culling 100% of icons whenever the tactical/deploy map is closed.
    void* parent = g_fnWidgetGetParent(iconWidget);
    if (!parent) return true;

    static void*    s_cachedParent  = nullptr;
    static uint64_t s_cachedFrameId = 0;
    static bool     s_cachedVis     = true;
    if (parent == s_cachedParent && g_mapIconCullFrameId != 0 && s_cachedFrameId == g_mapIconCullFrameId) {
        return s_cachedVis;
    }

    bool vis = true;
    void* cur = parent;
    for (int depth = 0; cur && depth < 16; ++depth) {
        if (!IsSafeUObjectLive(cur)) break;
        if (g_fnWidgetIsVisible(cur) == 0) {
            vis = false;
            break;
        }
        void* next = g_fnWidgetGetParent(cur);
        if (!next) {
            void* outer = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(cur) + 0x20);
            if (IsSafeUObjectLive(outer)) {
                void* outerCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(outer) + 0x10);
                char clsName[48] = {};
                if (ReadUObjectNameSafe(outerCls, clsName, sizeof(clsName)) &&
                    std::strcmp(clsName, "WidgetTree") == 0) {
                    void* enclosingWidget = *reinterpret_cast<void* const*>(
                        reinterpret_cast<const uint8_t*>(outer) + 0x20);
                    if (IsSafeUObjectLive(enclosingWidget)) {
                        next = enclosingWidget;
                    }
                }
            }
        }
        cur = next;
    }

    s_cachedParent  = parent;
    s_cachedFrameId = g_mapIconCullFrameId;
    s_cachedVis     = vis;
    return vis;
}

void InvokeMapIconUpdateWithIntel(void* thisIcon, float arg1, float arg2, FnMapIconUpdate origFn,
                                  bool allowEnemyIntel, volatile LONG64* counter, const char* firstLogTag) {
    if (!thisIcon || !origFn) return;

    // P3: PerfMapIconCull — skip 65+ map icon Slate/projection updates whenever the tactical/deploy map is hidden!
    if (g_cfgPerfMapIconCull != 0 && g_fnWidgetIsVisible && !IsMapIconWidgetChainVisible(thisIcon)) {
        InterlockedIncrement64(&g_mapIconsCulled);
        return;
    }

    void* pc = nullptr;
    void* origAdminCam = nullptr;
    bool  spoofed = false;

    if (allowEnemyIntel) {
        void** vtbl = *reinterpret_cast<void***>(thisIcon);
        auto fnGetOwningPlayer = reinterpret_cast<FnPtr1>(vtbl[0x288 / sizeof(void*)]);
        if (fnGetOwningPlayer) {
            pc = fnGetOwningPlayer(thisIcon);
            void* spcClass = g_fnSPCStaticClass ? g_fnSPCStaticClass() : nullptr;
            const int32_t pcNm = (pc && g_fnGetNetMode) ? g_fnGetNetMode(pc) : 0;
            if (pc && spcClass && IsA_Fast(pc, spcClass) &&
                (pcNm == 2 || (pcNm == 3 && g_clientHostSyncValid))) {
                auto* pcBytes = reinterpret_cast<uint8_t*>(pc);
                origAdminCam = *reinterpret_cast<void**>(pcBytes + 0xA38);
                if (!origAdminCam) {
                    *reinterpret_cast<void**>(pcBytes + 0xA38) = pc;
                    spoofed = true;
                }
            }
        }
    }

    origFn(thisIcon, arg1, arg2);

    if (spoofed && pc) {
        *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(pc) + 0xA38) = origAdminCam;
        if (counter) {
            const LONG64 n = InterlockedIncrement64(counter);
            if (n == 1 && firstLogTag) {
                LogMsg("%s (pc=0x%p)", firstLogTag, pc);
            }
        }
    }
}

void Hook_MapIconPlayer_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconPlayerUpdate,
        g_cfgMapEnemyInfantry != 0, &g_espIconCalls, "UHLLMapIcon_Player::Update enemy red-dot map ESP active");
}

void Hook_MapIconVehicle_Update(void* thisIcon, float arg1, float arg2) {
    bool isVehicle = false;
    if (thisIcon && g_cfgMapEnemyVehicles != 0 && g_fnMapDataVehicleClass) {
        void* mapData = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisIcon) + 0x238);
        void* vehDataCls = g_fnMapDataVehicleClass();
        if (mapData && vehDataCls && IsA_Fast(mapData, vehDataCls)) {
            isVehicle = true;
        }
    }
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconSeatBaseUpdate,
        isVehicle, &g_mapVehIconCalls, "MapIntel: UHLLMapIcon_Vehicle enemy tank/vehicle icons active");
}

void Hook_MapIconHalfTrack_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconHalfTrackUpdate,
        g_cfgMapEnemyVehicles != 0, &g_mapVehIconCalls, "MapIntel: UHLLMapIcon_Vehicle_HalfTrack enemy vehicle icons active");
}

void Hook_MapIconSpawnBase_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconSpawnBaseUpdate,
        g_cfgMapEnemySpawns != 0, &g_mapSpawnIconCalls, "MapIntel: UHLLMapIcon_Garrison/SpawnBase enemy spawn icons active");
}

void Hook_MapIconOutpost_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconOutpostUpdate,
        g_cfgMapEnemySpawns != 0, &g_mapSpawnIconCalls, "MapIntel: UHLLMapIcon_Outpost enemy OP icons active");
}

void Hook_MapIconMobileSpawn_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconMobileSpawnUpdate,
        g_cfgMapEnemySpawns != 0, &g_mapSpawnIconCalls, "MapIntel: UHLLMapIcon_MobileSpawn enemy spawn icons active");
}

void Hook_MapIconForwardPos_Update(void* thisIcon, float arg1, float arg2) {
    InvokeMapIconUpdateWithIntel(thisIcon, arg1, arg2, g_fnOrigMapIconForwardPosUpdate,
        g_cfgMapEnemySpawns != 0, &g_mapSpawnIconCalls, "MapIntel: UHLLMapIcon_ForwardPosition enemy spawn icons active");
}

// ---------------------------------------------------------------------------
// VTable Hook #7: Multi-Placement Commander Strike BeginPlay (R22 Item 6 / R23 Item 5)
//   Pre-allocates kMaxCmdStrikesAlloc (50) slots BEFORE Placement::BeginPlay allocates
//   PlacementData (+0x360) and MapComponents (+0x380), then clamps live to g_cfgCmdMaxStrikes
//   across Bombing Run (DropperPlane), Artillery/Katyusha (ProjectileStrike), Precision Strike
//   (DiveBomber), and Strafing Run (StrafingRun).
// ---------------------------------------------------------------------------
void HandleStrikeAbilityBeginPlay(void* thisAb, FnVoid1 origFn, const char* tag) {
    const bool isListen = (thisAb != nullptr && g_fnGetNetMode && g_fnGetNetMode(thisAb) == 2);
    if (isListen) {
        auto* p = reinterpret_cast<uint8_t*>(thisAb);
        if (*(p + 0x373) < static_cast<uint8_t>(kMaxCmdStrikesAlloc)) {
            *(p + 0x373) = static_cast<uint8_t>(kMaxCmdStrikesAlloc); // Pre-allocate 50 slots
        }
        *reinterpret_cast<float*>(p + 0x374) = 0.0f; // MinimumDistanceBetweenPlacements = 0
    }
    if (origFn) origFn(thisAb);
    if (isListen) {
        ApplyCmdMaxStrikesLive(thisAb, g_cfgCmdMaxStrikes);
        auto* p = reinterpret_cast<const uint8_t*>(thisAb);
        LogMsg("%s::BeginPlay multi-placement enabled (ab=0x%p, activeMax=%u, allocCap=%d)",
            tag, thisAb, static_cast<unsigned>(*(p + 0x373)), kMaxCmdStrikesAlloc);
    }
}

void Hook_PlaneDrop_BeginPlay(void* thisAb)   { HandleStrikeAbilityBeginPlay(thisAb, g_fnOrigPlaneBeginPlay,     "PlaneDrop"); }
void Hook_Artillery_BeginPlay(void* thisAb)   { HandleStrikeAbilityBeginPlay(thisAb, g_fnOrigPlacementBeginPlay, "Artillery"); }
void Hook_DiveBomber_BeginPlay(void* thisAb)  { HandleStrikeAbilityBeginPlay(thisAb, g_fnOrigPlacementBeginPlay, "DiveBomber"); }
void Hook_StrafingRun_BeginPlay(void* thisAb) { HandleStrikeAbilityBeginPlay(thisAb, g_fnOrigPlacementBeginPlay, "StrafingRun"); }

struct StrikePlacementSnap {
    float   ix, iy, iz;
    uint8_t rotIdx;
};

int CollectValidStrikePlacements(const uint8_t* ab, float origX, float origY,
                                 StrikePlacementSnap outExtra[kMaxCmdStrikesAlloc], uint8_t& outRefRotIdx) {
    outRefRotIdx = 0u;
    if (!ab || !g_gameBase) return 0;
    const auto* placeData = *reinterpret_cast<const uint8_t* const*>(ab + 0x360);
    const int32_t placeNum = *reinterpret_cast<const int32_t*>(ab + 0x368);
    if (!placeData || placeNum <= 1 || placeNum > 64) return 0;

    const auto* inv2D = reinterpret_cast<const float*>(g_gameBase + ResolveRva(kRva_InvalidPlacementPos2D));
    const float invX = inv2D[0];
    const float invY = inv2D[1];

    StrikePlacementSnap valid[kMaxCmdStrikesAlloc];
    int nValid = 0;
    int refIdx = -1;
    for (int32_t i = 0; i < placeNum && nValid < kMaxCmdStrikesAlloc; ++i) {
        const uint8_t* elem = placeData + static_cast<size_t>(i) * 0x18;
        const float mx = *reinterpret_cast<const float*>(elem + 0x00);
        const float my = *reinterpret_cast<const float*>(elem + 0x04);
        const uint8_t rot = *(elem + 0x08) & 7u;
        const float ix = *reinterpret_cast<const float*>(elem + 0x0C);
        const float iy = *reinterpret_cast<const float*>(elem + 0x10);
        const float iz = *reinterpret_cast<const float*>(elem + 0x14);
        if (mx == invX && my == invY) continue;
        if (!std::isfinite(ix) || !std::isfinite(iy) || !std::isfinite(iz)) continue;
        if (std::fabs(ix) > 5e6f || std::fabs(iy) > 5e6f || std::fabs(iz) > 5e6f) continue;
        if (ix == 0.0f && iy == 0.0f && iz == 0.0f) continue;
        valid[nValid] = StrikePlacementSnap{ ix, iy, iz, rot };
        // UpdatePlacement (0x00B8E3A0) iterates 0..placeNum-1 in order, so track the LAST matching slot
        if (std::fabs(ix - origX) < 5.0f && std::fabs(iy - origY) < 5.0f) {
            refIdx = nValid;
        }
        ++nValid;
    }
    if (nValid <= 1) return 0;
    if (refIdx < 0) refIdx = nValid - 1;
    outRefRotIdx = valid[refIdx].rotIdx;

    int nExtra = 0;
    for (int i = 0; i < nValid; ++i) {
        if (i == refIdx) continue;
        outExtra[nExtra++] = valid[i];
    }
    return nExtra;
}

// ---------------------------------------------------------------------------
// VTable Hook #8: AHLLCommanderAbility_DropperPlane::OnDrop (slot 0x033A7CC8)
//   Spawns SpawnClass (e.g. ABombingRunDrop / ASupplyDrop) for the primary placement AND every
//   additional valid placement in PlacementData (+0x360) simultaneously (0..placeNum-1, matching
//   both ImpactPoint and per-placement MapRotationIdx * 45 deg!).
// ---------------------------------------------------------------------------
void Hook_PlaneDrop_OnDrop(void* thisAb) {
    if (!thisAb) return;
    if (g_inMultiPlaneDrop || g_fnGetNetMode(thisAb) != 2) {
        g_fnOrigPlaneDropOnDrop(thisAb);
        return;
    }

    auto* ab = reinterpret_cast<uint8_t*>(thisAb);
    void* rootComp = *reinterpret_cast<void**>(ab + 0x130);
    float origLoc[3]  = {};
    float origQuat[4] = {};
    StrikePlacementSnap extras[kMaxCmdStrikesAlloc];
    int extraCount = 0;
    uint8_t refRotIdx = 0u;
    if (rootComp) {
        std::memcpy(origQuat, reinterpret_cast<const uint8_t*>(rootComp) + 0x1C0, sizeof(origQuat));
        std::memcpy(origLoc,  reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0, sizeof(origLoc));
        extraCount = CollectValidStrikePlacements(ab, origLoc[0], origLoc[1], extras, refRotIdx);
    }

    g_inMultiPlaneDrop = true;
    g_fnOrigPlaneDropOnDrop(thisAb);

    if (rootComp && extraCount > 0) {
        auto* rootQuat  = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rootComp) + 0x1C0);
        auto* rootTrans = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rootComp) + 0x1D0);

        for (int i = 0; i < extraCount; ++i) {
            const float halfYaw = static_cast<float>(extras[i].rotIdx & 7u) * 0.39269908169872414f; // (rotIdx * 45 deg) / 2
            rootQuat[0]  = 0.0f;
            rootQuat[1]  = 0.0f;
            rootQuat[2]  = std::sin(halfYaw);
            rootQuat[3]  = std::cos(halfYaw);
            rootTrans[0] = extras[i].ix;
            rootTrans[1] = extras[i].iy;
            rootTrans[2] = extras[i].iz;
            g_fnOrigPlaneDropOnDrop(thisAb);
        }

        std::memcpy(rootQuat,  origQuat, sizeof(origQuat));
        std::memcpy(rootTrans, origLoc,  sizeof(origLoc));

        const LONG64 n = InterlockedIncrement64(&g_multiDropCalls);
        LogMsg("PlaneDrop::OnDrop spawned %d extra simultaneous drop(s) (totalCalls=%lld, ab=0x%p)",
            extraCount, static_cast<long long>(n), thisAb);
    }

    g_inMultiPlaneDrop = false;
}

// ---------------------------------------------------------------------------
// VTable Hook #8b: AHLLCommanderAbility_DiveBomber::Tick (slot 0x0339D058 -> 0x00B7CAB0)
//   Precision Strike multi-placement execution: mirrors every native bomb drop from the TMap
//   at +0x3B8 onto all extra valid placements in PlacementData (+0x360) via native DropBomb
//   (0x00B7C730), preserving exact Z-rotation delta and relative release trajectory.
// ---------------------------------------------------------------------------
void Hook_DiveBomber_Tick(void* thisAb, float deltaSeconds) {
    if (!g_fnOrigDiveBomberTick) return;
    if (!thisAb || g_inMultiDiveBomb || !g_fnDiveBomberDropBomb ||
        !g_fnGetNetMode || g_fnGetNetMode(thisAb) != 2) {
        g_fnOrigDiveBomberTick(thisAb, deltaSeconds);
        return;
    }

    auto* ab = reinterpret_cast<uint8_t*>(thisAb);
    const bool isActiveAuth = (*(ab + 0xF0) == 3u) && (*(ab + 0x338) != *(ab + 0x339));
    const int32_t placeNum  = *reinterpret_cast<const int32_t*>(ab + 0x368);
    if (!isActiveAuth || placeNum <= 1 || placeNum > 64) {
        g_fnOrigDiveBomberTick(thisAb, deltaSeconds);
        return;
    }

    void* rootComp = *reinterpret_cast<void**>(ab + 0x130);
    float origLoc[3] = {};
    StrikePlacementSnap extras[kMaxCmdStrikesAlloc];
    uint8_t refRotIdx = 0u;
    int extraCount = 0;
    if (rootComp) {
        std::memcpy(origLoc, reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0, sizeof(origLoc));
        extraCount = CollectValidStrikePlacements(ab, origLoc[0], origLoc[1], extras, refRotIdx);
    }
    if (extraCount <= 0) {
        g_fnOrigDiveBomberTick(thisAb, deltaSeconds);
        return;
    }

    // Snapshot TMap (+0x3B8, stride 0x50) DroppedCount (+0x1D) per allocated entry BEFORE orig Tick
    // (because DiveBomber::Tick calls Deactivate -> clears PlacementData on the final tick).
    // 128 covers the full 4-word inline TBitArray capacity cleanly (256 bytes stack).
    constexpr int32_t kMaxDiveEntries = 128;
    uint8_t prevDropped[kMaxDiveEntries] = {};
    bool    wasAlloc[kMaxDiveEntries]    = {};
    int32_t snapBits = 0;
    {
        auto* mapData = *reinterpret_cast<const uint8_t* const*>(ab + 0x3B8);
        const auto* secBits = *reinterpret_cast<const uint32_t* const*>(ab + 0x3D8);
        const auto* bits    = secBits ? secBits : reinterpret_cast<const uint32_t*>(ab + 0x3C8);
        const int32_t nBits = *reinterpret_cast<const int32_t*>(ab + 0x3E0);
        if (mapData && nBits > 0 && nBits <= 4096) {
            snapBits = std::min<int32_t>(nBits, kMaxDiveEntries);
            for (int32_t idx = 0; idx < snapBits; ++idx) {
                if (((bits[idx >> 5] >> (idx & 31)) & 1u) != 0u) {
                    wasAlloc[idx]    = true;
                    prevDropped[idx] = *(mapData + static_cast<size_t>(idx) * 0x50 + 0x1D);
                }
            }
        }
    }

    g_inMultiDiveBomb = true;
    g_fnOrigDiveBomberTick(thisAb, deltaSeconds);

    if (snapBits > 0) {
        auto* mapData       = *reinterpret_cast<uint8_t**>(ab + 0x3B8);
        const auto* secBits = *reinterpret_cast<const uint32_t* const*>(ab + 0x3D8);
        const auto* bits    = secBits ? secBits : reinterpret_cast<const uint32_t*>(ab + 0x3C8);
        const int32_t nBits = *reinterpret_cast<const int32_t*>(ab + 0x3E0);
        const int32_t limit = (nBits > 0 && nBits <= 4096) ? std::min<int32_t>(snapBits, nBits) : 0;
        int extraBombsSpawned = 0;

        if (mapData && limit > 0) {
            for (int32_t idx = 0; idx < limit; ++idx) {
                if (!wasAlloc[idx] || (((bits[idx >> 5] >> (idx & 31)) & 1u) == 0u)) continue;
                uint8_t* entry = mapData + static_cast<size_t>(idx) * 0x50;
                const uint8_t newDrop = *(entry + 0x1D);
                if (newDrop <= prevDropped[idx]) continue;

                const int32_t bombCount = *reinterpret_cast<const int32_t*>(entry + 0x10);
                auto* xforms            = *reinterpret_cast<UETransform**>(entry + 0x28);
                const int32_t xformNum  = *reinterpret_cast<const int32_t*>(entry + 0x30);
                auto* vels              = *reinterpret_cast<UEVec3**>(entry + 0x38);
                const int32_t velNum    = *reinterpret_cast<const int32_t*>(entry + 0x40);
                if (!xforms || !vels || bombCount <= 0 || xformNum < bombCount || velNum < bombCount) continue;

                for (int ei = 0; ei < extraCount; ++ei) {
                    const float dYaw    = static_cast<float>((extras[ei].rotIdx - refRotIdx) & 7u) * 0.7853981633974483f;
                    const float cYaw    = std::cos(dYaw);
                    const float sYaw    = std::sin(dYaw);
                    const float cHalf   = std::cos(dYaw * 0.5f);
                    const float sHalf   = std::sin(dYaw * 0.5f);

                    for (int32_t b = static_cast<int32_t>(prevDropped[idx]);
                         b < static_cast<int32_t>(newDrop) && b < bombCount; ++b) {
                        const UETransform origXf = xforms[b];
                        const UEVec3      origVl = vels[b];

                        const float dx = origXf.tx - origLoc[0];
                        const float dy = origXf.ty - origLoc[1];
                        const float dz = origXf.tz - origLoc[2];

                        UETransform modXf = origXf;
                        modXf.tx = extras[ei].ix + (dx * cYaw - dy * sYaw);
                        modXf.ty = extras[ei].iy + (dx * sYaw + dy * cYaw);
                        modXf.tz = extras[ei].iz + dz;
                        modXf.rx =  cHalf * origXf.rx - sHalf * origXf.ry;
                        modXf.ry =  sHalf * origXf.rx + cHalf * origXf.ry;
                        modXf.rz =  cHalf * origXf.rz + sHalf * origXf.rw;
                        modXf.rw = -sHalf * origXf.rz + cHalf * origXf.rw;

                        UEVec3 modVl{};
                        modVl.x = origVl.x * cYaw - origVl.y * sYaw;
                        modVl.y = origVl.x * sYaw + origVl.y * cYaw;
                        modVl.z = origVl.z;

                        xforms[b]       = modXf;
                        vels[b]         = modVl;
                        *(entry + 0x1D) = static_cast<uint8_t>(b);
                        g_fnDiveBomberDropBomb(thisAb, entry + 0x08);

                        xforms[b] = origXf;
                        vels[b]   = origVl;
                        ++extraBombsSpawned;
                    }
                }
                *(entry + 0x1D) = newDrop;
            }
        }

        if (extraBombsSpawned > 0) {
            const LONG64 n = InterlockedIncrement64(&g_multiDiveBombCalls);
            LogMsg("DiveBomber::Tick spawned %d extra simultaneous bomb(s) across %d extra target(s) (totalCalls=%lld, ab=0x%p)",
                extraBombsSpawned, extraCount, static_cast<long long>(n), thisAb);
        }
    }

    g_inMultiDiveBomb = false;
}

// ---------------------------------------------------------------------------
// VTable Hook #8c: AHLLCommanderAbility_StrafingRun::Tick (slot 0x033A1250 -> 0x00B854E0)
//   Strafing Run multi-placement execution: mirrors each native bullet burst onto all extra
//   valid placements in PlacementData (+0x360) via native FireBullet (0x00B841D0), rotating
//   both RootComponent transform (+0x1C0/+0x1D0) and firing vector (+0x424..+0x42C).
// ---------------------------------------------------------------------------
void Hook_StrafingRun_Tick(void* thisAb, float deltaSeconds) {
    if (!g_fnOrigStrafingRunTick) return;
    if (!thisAb || g_inMultiStrafing || !g_fnStrafingRunFireBullet ||
        !g_fnGetNetMode || g_fnGetNetMode(thisAb) != 2) {
        g_fnOrigStrafingRunTick(thisAb, deltaSeconds);
        return;
    }

    auto* ab = reinterpret_cast<uint8_t*>(thisAb);
    const bool isActiveAuth = (*(ab + 0xF0) == 3u) && (*(ab + 0x338) != *(ab + 0x339));
    const int32_t placeNum  = *reinterpret_cast<const int32_t*>(ab + 0x368);
    if (!isActiveAuth || placeNum <= 1 || placeNum > 64) {
        g_fnOrigStrafingRunTick(thisAb, deltaSeconds);
        return;
    }

    void* rootComp = *reinterpret_cast<void**>(ab + 0x130);
    float origLoc[3] = {};
    float origDir[3] = {};
    StrikePlacementSnap extras[kMaxCmdStrikesAlloc];
    uint8_t refRotIdx = 0u;
    int extraCount = 0;
    if (rootComp) {
        std::memcpy(origLoc, reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0, sizeof(origLoc));
        std::memcpy(origDir, ab + 0x424, sizeof(origDir));
        extraCount = CollectValidStrikePlacements(ab, origLoc[0], origLoc[1], extras, refRotIdx);
    }
    if (extraCount <= 0) {
        g_fnOrigStrafingRunTick(thisAb, deltaSeconds);
        return;
    }

    const int32_t prevBullet = *reinterpret_cast<const int32_t*>(ab + 0x438);
    g_inMultiStrafing = true;
    g_fnOrigStrafingRunTick(thisAb, deltaSeconds);

    const int32_t newBullet    = *reinterpret_cast<const int32_t*>(ab + 0x438);
    const int32_t totalBullets = *reinterpret_cast<const int32_t*>(ab + 0x3E4);
    const float   strafeLen    = *reinterpret_cast<const float*>(ab + 0x3E0);

    if (rootComp && newBullet > prevBullet && totalBullets > 0 &&
        std::isfinite(strafeLen) && strafeLen > 1.0f) {
        auto* rootQuat  = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rootComp) + 0x1C0);
        auto* rootTrans = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(rootComp) + 0x1D0);
        auto* dirPtr    = reinterpret_cast<float*>(ab + 0x424);

        float savedQuat[4], savedTrans[3], savedDir[3];
        std::memcpy(savedQuat,  rootQuat,  sizeof(savedQuat));
        std::memcpy(savedTrans, rootTrans, sizeof(savedTrans));
        std::memcpy(savedDir,   dirPtr,    sizeof(savedDir));

        const float step = strafeLen / static_cast<float>(totalBullets);
        const float half = strafeLen * 0.5f;

        for (int ei = 0; ei < extraCount; ++ei) {
            const float halfYaw = static_cast<float>(extras[ei].rotIdx & 7u) * 0.39269908169872414f;
            rootQuat[0]  = 0.0f;
            rootQuat[1]  = 0.0f;
            rootQuat[2]  = std::sin(halfYaw);
            rootQuat[3]  = std::cos(halfYaw);
            rootTrans[0] = extras[ei].ix;
            rootTrans[1] = extras[ei].iy;
            rootTrans[2] = extras[ei].iz;

            const float dYaw = static_cast<float>((extras[ei].rotIdx - refRotIdx) & 7u) * 0.7853981633974483f;
            const float cYaw = std::cos(dYaw);
            const float sYaw = std::sin(dYaw);
            dirPtr[0] = origDir[0] * cYaw - origDir[1] * sYaw;
            dirPtr[1] = origDir[0] * sYaw + origDir[1] * cYaw;
            dirPtr[2] = origDir[2];

            for (int32_t b = prevBullet; b < newBullet; ++b) {
                float localOff[2] = { step * static_cast<float>(b) - half, 0.0f };
                g_fnStrafingRunFireBullet(thisAb, localOff);
            }
        }

        std::memcpy(rootQuat,  savedQuat,  sizeof(savedQuat));
        std::memcpy(rootTrans, savedTrans, sizeof(savedTrans));
        std::memcpy(dirPtr,    savedDir,   sizeof(savedDir));

        const LONG64 n = InterlockedIncrement64(&g_multiStrafeCalls);
        if (prevBullet == 0 || n <= 5) {
            LogMsg("StrafingRun::Tick mirrored bullets [%d..%d) across %d extra target(s) (calls=%lld, ab=0x%p)",
                prevBullet, newBullet, extraCount, static_cast<long long>(n), thisAb);
        }
    }

    g_inMultiStrafing = false;
}

// ---------------------------------------------------------------------------
// VTable Hook #9: AHLLDispenserItem_StructureBase / Garrison BeginPlay
//   Zeroes SuppliesCost (+0x518), bDifferentCostInNonFriendlySector (+0x51C), and
//   NonFriendlySectorSuppliesCost (+0x520) on both spawned ghosts and their CDOs on ListenServer.
// ---------------------------------------------------------------------------
// Phase 2 Reqs 2, 3, 5 & Req 4c Helpers:
//   - Req 2 (FreeTeamSwitch): Unrestricted instant team switching on ListenServer
//   - Req 3 (InstantFreeBuild): Zero-supply blueprints & hammer upgrades, fast
//     placement/hammer/salvage, unlimited per-player/per-team/spacing counts with
//     cached vanilla restoration on toggle-off or uninstall
//   - Req 5 (FreeSatchelPlace): Unrestricted solid-surface satchel placement
//   - Req 4c (HLLFaction): Early solo.ini sync before InitSectors/MatchStart
// ---------------------------------------------------------------------------
void PruneDeadOrigCaches(bool clearWorldActors) {
    if (clearWorldActors) {
        // World-owned actors/components from the previous map are already GC-destroyed/unmapped; clear without dereferencing!
        g_origDispenserFields.clear();
        g_origHammerParams.clear();
        g_origBlowtorchParams.clear();
        g_origRepairStationRps.clear();
        g_cachedRepairStations.clear();
        g_cachedRepairTanks.clear();
    } else {
        for (auto it = g_origDispenserFields.begin(); it != g_origDispenserFields.end(); ) {
            if (!IsSafeCachedPtrLive(it->first)) it = g_origDispenserFields.erase(it);
            else ++it;
        }
        for (auto it = g_origHammerParams.begin(); it != g_origHammerParams.end(); ) {
            if (!IsSafeCachedPtrLive(it->first)) it = g_origHammerParams.erase(it);
            else ++it;
        }
        for (auto it = g_origBlowtorchParams.begin(); it != g_origBlowtorchParams.end(); ) {
            if (!IsSafeCachedPtrLive(it->first)) it = g_origBlowtorchParams.erase(it);
            else ++it;
        }
        for (auto it = g_origRepairStationRps.begin(); it != g_origRepairStationRps.end(); ) {
            if (!IsSafeCachedPtrLive(it->first)) it = g_origRepairStationRps.erase(it);
            else ++it;
        }
    }
    for (auto it = g_origUpgradeDataCost.begin(); it != g_origUpgradeDataCost.end(); ) {
        if (!IsSafeCachedPtrLive(it->first)) it = g_origUpgradeDataCost.erase(it);
        else ++it;
    }
}

void RefreshFactionOverridesFromIni() {
    if (g_soloSettings[0] == L'\0') return;
    const int f1 = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"FactionTeam1", g_cfgFactionTeam1, g_soloSettings)),
        0, HLLFaction::kOptMax);
    const int f2 = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"FactionTeam2", g_cfgFactionTeam2, g_soloSettings)),
        0, HLLFaction::kOptMax);
    g_cfgFactionTeam1 = f1;
    g_cfgFactionTeam2 = f2;
    HLLFaction::SetOverrides(f1, f2);
    const int tbm = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"TankBattleMode", g_cfgTankBattleMode, g_soloSettings)),
        0, 1);
    const int tbBase = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"TankBattleBaseTanks", g_cfgTankBattleBaseTanks, g_soloSettings)),
        1, 999);
    const int tbMax = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"TankBattleMaxTanks", g_cfgTankBattleMaxTanks, g_soloSettings)),
        0, 999);
    const int tbDiff = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"TankBattleDifficulty", g_cfgTankBattleDifficulty, g_soloSettings)),
        0, 2);
    const int fastRep = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"FastVehicleRepair", g_cfgFastVehicleRepair, g_soloSettings)),
        0, 1);
    g_cfgTankBattleMode       = tbm;
    g_cfgTankBattleBaseTanks  = tbBase;
    g_cfgTankBattleMaxTanks   = tbMax;
    g_cfgTankBattleDifficulty = tbDiff;
    g_cfgFastVehicleRepair    = fastRep;
    g_cfgCapture              = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"Capture", g_cfgCapture, g_soloSettings)),
        0, 600);
    HLLTank::GetConfig().tankBattleMode       = (tbm != 0);
    HLLTank::GetConfig().tankBattleBaseTanks  = tbBase;
    HLLTank::GetConfig().tankBattleMaxTanks   = tbMax;
    HLLTank::GetConfig().tankBattleDifficulty = static_cast<uint8_t>(tbDiff);
    const int zt = (tbm != 0) ? 0 : std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Solo", L"ZombieTeam", g_cfgZombieTeam, g_soloSettings)),
        0, 2);
    g_cfgZombieTeam = zt;
    HLLAI::GetConfig().zombieTeam = HLLAI::NormalizeZombieTeam(zt);
    HLLFaction::SetZombieTeam(HLLAI::GetConfig().zombieTeam);
}

void LoadInitialPhase2SettingsFromIni() {
    if (g_soloSettings[0] == L'\0') return;
    g_cfgFreeTeamSwitch   = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"FreeTeamSwitch",   1, g_soloSettings)), 0, 1);
    g_cfgInstantFreeBuild = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"InstantFreeBuild", 1, g_soloSettings)), 0, 1);
    g_cfgFreeSatchelPlace = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"FreeSatchelPlace", 1, g_soloSettings)), 0, 1);
    g_cfgLanEnabled       = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"LanEnabled",       0, g_soloSettings)), 0, 1);
    g_cfgPvEServerMode    = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"PvEServerMode",    0, g_soloSettings)), 0, 1);
    g_cfgLanMaxPlayers    = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"LanMaxPlayers",   16, g_soloSettings)), 2, 32);
    g_cfgLanForceSameTeam = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Solo", L"LanForceSameTeam", 1, g_soloSettings)), 0, 1);
    GetPrivateProfileStringW(L"Solo", L"LanPassword", L"", g_cfgLanPassword,
        static_cast<DWORD>(sizeof(g_cfgLanPassword) / sizeof(wchar_t)), g_soloSettings);
    RefreshFactionOverridesFromIni();
    LogMsg("Initial Phase2 solo.ini preload: FreeTeamSwitch=%d InstantFreeBuild=%d FreeSatchelPlace=%d FactionTeam1=%d FactionTeam2=%d LanEnabled=%d PvE=%d MaxHumans=%d",
        g_cfgFreeTeamSwitch, g_cfgInstantFreeBuild, g_cfgFreeSatchelPlace,
        g_cfgFactionTeam1, g_cfgFactionTeam2, g_cfgLanEnabled, g_cfgPvEServerMode, g_cfgLanMaxPlayers);
}

void ApplyTeamSwitchSandbox(void* thisGS, bool enabled) {
    if (!thisGS || !IsSafeUObjectLive(thisGS)) return;
    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    if (g_origTeamSwitchGs.gs != thisGS) {
        g_origTeamSwitchGs               = OrigTeamSwitchGsState{};
        g_origTeamSwitchGs.gs            = thisGS;
        g_origTeamSwitchGs.autoBalFlag   = *(gs + 0x734);
        g_origTeamSwitchGs.autoBalThresh = *(gs + 0x735);
        g_origTeamSwitchGs.cooldownMin   = *(gs + 0x736);
        g_origTeamSwitchGs.maxPlayers    = *(gs + 0x323);
        g_origTeamSwitchGs.valid         = true;
    }
    const HLLAI::TeamSwitchPolicy pol = HLLAI::EvaluateTeamSwitchPolicy(enabled);
    if (pol.allowSwitch) {
        *(gs + 0x734) = static_cast<uint8_t>(*(gs + 0x734) & ~1u); // bTeamAutoBalanceEnabled = false
        *(gs + 0x735) = pol.targetAutoBalanceThreshold;            // TeamAutoBalanceThreshold = 255
        *(gs + 0x736) = 0u;                                        // TeamSwitchingCooldownMinutes = 0
        *(gs + 0x323) = pol.targetMaxPlayers;                      // MaxPlayers = 254 (half=127)
        g_origTeamSwitchGs.overridden = true;
    } else if (g_origTeamSwitchGs.valid && g_origTeamSwitchGs.overridden) {
        *(gs + 0x734) = g_origTeamSwitchGs.autoBalFlag;
        *(gs + 0x735) = g_origTeamSwitchGs.autoBalThresh;
        *(gs + 0x736) = g_origTeamSwitchGs.cooldownMin;
        *(gs + 0x323) = g_origTeamSwitchGs.maxPlayers;
        g_origTeamSwitchGs.overridden = false;
    }
}

void RefreshDispenserGhostMid(void* item, bool updateAttachParam, bool isAttached) {
    if (!item || !g_fnMidSetScalarParam || g_gameBase == 0) return;
    void* mid = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(item) + 0x280);
    if (!IsSafeUObjectLive(mid)) return;
    const auto* p = reinterpret_cast<const uint8_t*>(item);
    const uint64_t fnValidLoc = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_Name_GhostValidLoc));
    const uint64_t fnCanPlace = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_Name_GhostCanPlace));
    const float validLoc = ((*(p + 0x4F4) & 1u) != 0) ? 1.0f : 0.0f;
    if (fnValidLoc != 0ULL) {
        g_fnMidSetScalarParam(mid, fnValidLoc, validLoc);
    }
    if (fnCanPlace != 0ULL) {
        float canPlace = validLoc;
        void** vt = *reinterpret_cast<void***>(item);
        if (IsValidAlignedPtr(vt)) {
            auto fnIsValid = reinterpret_cast<FnBool1>(vt[0x640 / sizeof(void*)]);
            if (fnIsValid) {
                canPlace = (fnIsValid(item) != 0) ? 1.0f : 0.0f;
            }
        }
        g_fnMidSetScalarParam(mid, fnCanPlace, canPlace);
    }
    if (updateAttachParam) {
        const uint64_t fnIsAtt = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_Name_GhostIsAttached));
        if (fnIsAtt != 0ULL) {
            g_fnMidSetScalarParam(mid, fnIsAtt, isAttached ? 1.0f : 0.0f);
        }
    }
}

void ApplyDispenserBuildPolicy(void* item, bool enabled, bool isStructureBase) {
    if (!item || !IsSafeUObjectLive(item)) return;
    auto* p = reinterpret_cast<uint8_t*>(item);
    void* cls = *reinterpret_cast<void* const*>(p + 0x10);
    if (!IsSafeUObjectLive(cls)) return;
    const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
    if (propSize < 0x508) return;

    const bool hasStruct = isStructureBase && (propSize >= 0x550);
    const uintptr_t vtAddr = *reinterpret_cast<const uintptr_t*>(p);
    const bool isNode = hasStruct && (g_gameBase != 0) &&
                        (vtAddr == (g_gameBase + ResolveRva(kRva_VTable_DispenserNode))) &&
                        (propSize >= 0x580);

    auto it = g_origDispenserFields.find(item);
    if (it == g_origDispenserFields.end()) {
        OrigDispenserFields orig{};
        orig.maxPerPlayer    = *(p + 0x299);
        orig.placementDur    = *reinterpret_cast<const float*>(p + 0x310);
        orig.teamLimit       = *(p + 0x4E9);
        orig.hasStructFields = hasStruct;
        if (hasStruct) {
            orig.suppliesCost    = *reinterpret_cast<const int32_t*>(p + 0x518);
            orig.diffNonFriendly = *(p + 0x51C);
            orig.nonFriendlyCost = *reinterpret_cast<const int32_t*>(p + 0x520);
            orig.activeCost      = *reinterpret_cast<const int32_t*>(p + 0x528);
            orig.minDist         = *reinterpret_cast<const float*>(p + 0x548);
        }
        orig.isNodeClass = isNode;
        if (isNode) {
            orig.nodeSpacing  = *reinterpret_cast<const float*>(p + 0x558);
            orig.nodeSecLimit = *(p + 0x578);
        }
        it = g_origDispenserFields.emplace(item, orig).first;
    }

    const OrigDispenserFields& orig = it->second;
    const HLLAI::PlayerBuildPolicy pol = HLLAI::EvaluatePlayerBuildPolicy(enabled);
    if (pol.enabled) {
        *(p + 0x299) = pol.maxDeployedPerPlayer; // 255 -> never deletes oldest via bReplaceOldestItem
        *reinterpret_cast<float*>(p + 0x310) = HLLAI::ComputeEffectivePlacementDuration(true, orig.placementDur);
        *(p + 0x4E9) = pol.maxDeployedPerTeam;   // 255 -> removes team limits (Garrison max 8, Nodes max 3)
        if (orig.hasStructFields && propSize >= 0x550) {
            *reinterpret_cast<int32_t*>(p + 0x518) = pol.suppliesCost; // SuppliesCost = 0
            *(p + 0x51C) = 0u;                                         // bDifferentCostInNonFriendlySector = false
            *reinterpret_cast<int32_t*>(p + 0x520) = pol.suppliesCost; // NonFriendlySectorSuppliesCost = 0
            *reinterpret_cast<int32_t*>(p + 0x528) = pol.suppliesCost; // ActiveSuppliesCost = 0
            *reinterpret_cast<float*>(p + 0x548)   = pol.minSpacingCm; // MinDistanceBetweenSameStructures = 0
        }
        if (orig.isNodeClass && propSize >= 0x580) {
            *reinterpret_cast<float*>(p + 0x558) = pol.minSpacingCm;   // MinDistanceBetweenNodes = 0
            *(p + 0x578) = 0u;                                         // SectorNodeLimit = 0 (unlimited)
        }
    } else {
        *(p + 0x299) = orig.maxPerPlayer;
        *reinterpret_cast<float*>(p + 0x310) = orig.placementDur;
        *(p + 0x4E9) = orig.teamLimit;
        if (orig.hasStructFields && propSize >= 0x550) {
            *reinterpret_cast<int32_t*>(p + 0x518) = orig.suppliesCost;
            *(p + 0x51C) = orig.diffNonFriendly;
            *reinterpret_cast<int32_t*>(p + 0x520) = orig.nonFriendlyCost;
            *reinterpret_cast<int32_t*>(p + 0x528) = orig.activeCost;
            *reinterpret_cast<float*>(p + 0x548)   = orig.minDist;
        }
        if (orig.isNodeClass && propSize >= 0x580) {
            *reinterpret_cast<float*>(p + 0x558) = orig.nodeSpacing;
            *(p + 0x578) = orig.nodeSecLimit;
        }
    }
}

void ReapplyAllTrackedDispensers(bool enabled) {
    PruneDeadOrigCaches();
    for (const auto& kv : g_origDispenserFields) {
        ApplyDispenserBuildPolicy(kv.first, enabled, kv.second.hasStructFields);
    }
}

void SyncUpgradeDataSupplies(void* world, bool enabled, bool forceScan) {
    if (!g_guobjectArrayVerified || g_matchLeavingFreeze || g_gameBase == 0 ||
        !g_fnUpgradeDataStaticClass || !IsSafeUObjectLive(world)) {
        return;
    }
    const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
    if (numElements <= 0 || numElements > 4 * 1024 * 1024) return;

    const DWORD nowMs = GetTickCount();
    const int wantMode = enabled ? 1 : 0;
    const bool modeChanged = (wantMode != g_lastUpgradeDataMode);
    const bool isNewWorld  = (world != g_lastUpgradeDataScanWorld);
    const bool grewEnough  = (numElements >= g_lastUpgradeDataObjCount + 256) && ((nowMs - g_lastUpgradeDataScanMs) >= 2500u);
    if (!forceScan && !modeChanged && !isNewWorld && !grewEnough) return;

    if (!enabled) {
        int32_t restored = 0;
        for (const auto& kv : g_origUpgradeDataCost) {
            void* obj = kv.first;
            if (!IsSafeUObjectLive(obj)) continue;
            void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
            if (!IsSafeUObjectLive(cls)) continue;
            const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
            if (propSize >= 0x38) {
                *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(obj) + 0x34) = kv.second;
                ++restored;
            }
        }
        g_lastUpgradeDataMode      = 0;
        g_lastUpgradeDataScanWorld = world;
        g_lastUpgradeDataObjCount  = numElements;
        g_lastUpgradeDataScanMs    = nowMs;
        if (modeChanged || forceScan) {
            LogMsg("[FREEBUILD] SyncUpgradeDataSupplies: restored=%d vanilla UHLLUpgradeData costs", restored);
        }
        return;
    }

    void* upgradeCls = g_fnUpgradeDataStaticClass();
    if (!upgradeCls || !IsSafeUObjectLive(upgradeCls)) return;
    RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
    if (!objects || !IsValidAlignedPtr(objects)) return;

    int32_t assetsSeen = 0;
    int32_t zeroedNow  = 0;
    const int32_t numChunks = (numElements + 0xFFFF) >> 16;
    const int32_t maxChunks = (numChunks < 1024) ? numChunks : 1024;
    for (int32_t ci = 0; ci < maxChunks; ++ci) {
        RawUObjectItem* chunk = objects[ci];
        if (!chunk || !IsValidAlignedPtr(chunk)) continue;
        const int32_t baseIdx = ci << 16;
        const int32_t endIdx  = std::min<int32_t>(0x10000, numElements - baseIdx);
        for (int32_t wi = 0; wi < endIdx; ++wi) {
            const RawUObjectItem& item = chunk[wi];
            if ((item.Flags & 0x30000000L) != 0L) continue;
            void* obj = item.Object;
            if (!obj || !IsSafeUObjectLive(obj) || !IsA_Fast(obj, upgradeCls)) continue;
            void* objCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
            if (!IsSafeUObjectLive(objCls)) continue;
            const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(objCls) + 0x58);
            if (propSize < 0x38) continue;

            ++assetsSeen;
            int32_t& cost = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(obj) + 0x34);
            if (g_origUpgradeDataCost.find(obj) == g_origUpgradeDataCost.end()) {
                g_origUpgradeDataCost.emplace(obj, cost);
            }
            if (cost != 0) {
                cost = 0;
                ++zeroedNow;
            }
        }
    }

    g_lastUpgradeDataMode      = 1;
    g_lastUpgradeDataScanWorld = world;
    g_lastUpgradeDataObjCount  = numElements;
    g_lastUpgradeDataScanMs    = nowMs;
    if (zeroedNow > 0) {
        InterlockedAdd64(&g_freeBuildUpgradeDataCount, static_cast<LONG64>(zeroedNow));
    }
    if (isNewWorld || modeChanged || zeroedNow > 0) {
        LogMsg("[FREEBUILD] SyncUpgradeDataSupplies: assets=%d zeroed=%d objs=%d", assetsSeen, zeroedNow, numElements);
    }
}

void ApplyHumanHammerBuildPolicy(void* pawn, bool enabled) {
    if (!pawn || !IsSafeUObjectLive(pawn) || !g_fnHammerWeaponStaticClass) return;
    void* hammerCls = g_fnHammerWeaponStaticClass();
    if (!hammerCls || !IsSafeUObjectLive(hammerCls)) return;

    const HLLAI::PlayerBuildPolicy pol = HLLAI::EvaluatePlayerBuildPolicy(enabled);
    auto applyOneHammer = [&](void* w) {
        if (!w || !IsSafeUObjectLive(w) || !IsA_Fast(w, hammerCls)) return;
        auto* wb = reinterpret_cast<uint8_t*>(w);
        void* wCls = *reinterpret_cast<void* const*>(wb + 0x10);
        if (!IsSafeUObjectLive(wCls)) return;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(wCls) + 0x58);
        if (propSize < 0xBD4) return;

        auto it = g_origHammerParams.find(w);
        if (it == g_origHammerParams.end()) {
            OrigHammerParams orig{};
            orig.tickRate    = *reinterpret_cast<const float*>(wb + 0xBB4);
            orig.workPerTick = *reinterpret_cast<const uint16_t*>(wb + 0xBB8);
            orig.salvageTime = *reinterpret_cast<const float*>(wb + 0xBD0);
            it = g_origHammerParams.emplace(w, orig).first;
        }
        if (pol.enabled) {
            float&    tickRate    = *reinterpret_cast<float*>(wb + 0xBB4);
            uint16_t& workPerTick = *reinterpret_cast<uint16_t*>(wb + 0xBB8);
            float&    salvageTime = *reinterpret_cast<float*>(wb + 0xBD0);
            const bool changed = (workPerTick != pol.hammerWorkPerTick) ||
                                 (std::fabs(tickRate - pol.hammerTickRateSec) > 0.001f);
            tickRate    = pol.hammerTickRateSec;
            workPerTick = pol.hammerWorkPerTick;
            salvageTime = pol.hammerSalvageTimeSec;
            if (changed) {
                const LONG64 n = InterlockedIncrement64(&g_freeBuildHammerFastCount);
                if (n <= 8 || (n % 20) == 0) {
                    LogMsg("[FREEBUILD] Hammer fast-build applied (hammer=0x%p tick=%.2fs work=%u salvage=%.1fs count=%lld)",
                        w, tickRate, static_cast<unsigned>(workPerTick), salvageTime, static_cast<long long>(n));
                }
            }
        } else {
            *reinterpret_cast<float*>(wb + 0xBB4)    = it->second.tickRate;
            *reinterpret_cast<uint16_t*>(wb + 0xBB8) = it->second.workPerTick;
            *reinterpret_cast<float*>(wb + 0xBD0)    = it->second.salvageTime;
        }
    };

    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
    if (curWeap) applyOneHammer(curWeap);

    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;
    if (pawnPropSize > 0x8D0) {
        void* const* invData = *reinterpret_cast<void* const* const*>(pb + 0x8C0);
        const int32_t invNum = *reinterpret_cast<const int32_t*>(pb + 0x8C8);
        if (IsValidAlignedPtr(invData) && invNum > 0 && invNum <= 32) {
            for (int32_t i = 0; i < invNum; ++i) {
                if (invData[i] && invData[i] != curWeap) applyOneHammer(invData[i]);
            }
        }
    }
}

void RestoreAllCachedBuildAndTeamState() {
    if (g_origTeamSwitchGs.valid && g_origTeamSwitchGs.overridden && IsSafeCachedPtrLive(g_origTeamSwitchGs.gs)) {
        ApplyTeamSwitchSandbox(g_origTeamSwitchGs.gs, false);
    }
    g_origTeamSwitchGs = OrigTeamSwitchGsState{};

    for (const auto& kv : g_origDispenserFields) {
        if (IsSafeCachedPtrLive(kv.first)) {
            ApplyDispenserBuildPolicy(kv.first, false, kv.second.hasStructFields);
        }
    }
    g_origDispenserFields.clear();

    for (const auto& kv : g_origUpgradeDataCost) {
        void* obj = kv.first;
        if (!IsSafeCachedPtrLive(obj)) continue;
        void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
        if (!IsSafeCachedPtrLive(cls)) continue;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
        if (propSize >= 0x38) {
            *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(obj) + 0x34) = kv.second;
        }
    }
    g_origUpgradeDataCost.clear();

    for (const auto& kv : g_origHammerParams) {
        void* w = kv.first;
        if (!IsSafeCachedPtrLive(w)) continue;
        void* wCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(w) + 0x10);
        if (!IsSafeCachedPtrLive(wCls)) continue;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(wCls) + 0x58);
        if (propSize >= 0xBD4) {
            auto* wb = reinterpret_cast<uint8_t*>(w);
            *reinterpret_cast<float*>(wb + 0xBB4)    = kv.second.tickRate;
            *reinterpret_cast<uint16_t*>(wb + 0xBB8) = kv.second.workPerTick;
            *reinterpret_cast<float*>(wb + 0xBD0)    = kv.second.salvageTime;
        }
    }
    g_origHammerParams.clear();

    for (const auto& kv : g_origBlowtorchParams) {
        void* w = kv.first;
        if (!IsSafeCachedPtrLive(w)) continue;
        void* wCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(w) + 0x10);
        if (!IsSafeCachedPtrLive(wCls)) continue;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(wCls) + 0x58);
        if (propSize >= 0xBC0) {
            auto* wb = reinterpret_cast<uint8_t*>(w);
            *reinterpret_cast<float*>(wb + 0xBB0)   = kv.second.timeBetweenRepairs;
            *reinterpret_cast<int32_t*>(wb + 0xBB4) = kv.second.repairPerSecond;
        }
    }
    g_origBlowtorchParams.clear();

    for (const auto& kv : g_origRepairStationRps) {
        void* st = kv.first;
        if (!IsSafeCachedPtrLive(st)) continue;
        void* sCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(st) + 0x10);
        if (!IsSafeCachedPtrLive(sCls)) continue;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(sCls) + 0x58);
        if (propSize >= 0x388) {
            auto* sb = reinterpret_cast<uint8_t*>(st);
            *reinterpret_cast<int32_t*>(sb + 0x380) = kv.second;
        }
    }
    g_origRepairStationRps.clear();
    g_cachedRepairStations.clear();
    g_cachedRepairTanks.clear();
}

// Instant Blowtorch Repair (AShooterWeapon_Repair: TimeBetweenRepairs +0xBB0, RepairPerSecond +0xBB4,
// CurrentRepairTarget +0xBF0, LastRepairTime +0xBF8 -> instant full-vehicle 4-subsystem repair!)
void ApplyHumanBlowtorchRepairPolicy(void* pawn, bool enabled, bool hasAuthority, float worldTime) {
    if (!pawn || !IsSafeUObjectLive(pawn) || !g_fnRepairWeaponStaticClass) return;
    void* torchCls = g_fnRepairWeaponStaticClass();
    if (!torchCls || !IsSafeUObjectLive(torchCls)) return;
    void* tankCls   = g_fnBaseTankStaticClass ? g_fnBaseTankStaticClass() : nullptr;
    void* ahcCls    = g_fnArmourHealthStaticClass ? g_fnArmourHealthStaticClass() : nullptr;

    auto repairAllSubsystems = [&](void* tankActor, void* instigatorCtrl, void* repairSrc, const char* tag) {
        if (!hasAuthority || !g_fnArmourRepairComponent || !tankActor || !IsSafeUObjectLive(tankActor)) return;
        if (tankCls && !IsA_Fast(tankActor, tankCls)) return;
        auto* tb = reinterpret_cast<uint8_t*>(tankActor);
        void* tCls = *reinterpret_cast<void* const*>(tb + 0x10);
        if (!IsSafeUObjectLive(tCls)) return;
        if (*reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(tCls) + 0x58) < 0x578) return;
        void* ahc = *reinterpret_cast<void* const*>(tb + 0x520);
        if (!ahc || !IsSafeUObjectLive(ahc)) return;
        if (ahcCls && !IsA_Fast(ahc, ahcCls)) return;
        const auto* maxHp = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xC8);
        const auto* curHp = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xD0);
        if (curHp[0] == 0u || maxHp[0] == 0u) return; // dead/destroyed tank
        uint32_t totalFixed = 0;
        for (uint8_t cat = 0; cat < 4u; ++cat) {
            if (maxHp[cat] > 0u && curHp[cat] < maxHp[cat]) {
                totalFixed += g_fnArmourRepairComponent(ahc, 25000u, cat, instigatorCtrl, repairSrc);
            }
        }
        if (totalFixed > 0u) {
            const LONG64 n = InterlockedIncrement64(&g_fastRepairTorchHits);
            if (n <= 12 || (n % 25) == 0) {
                LogMsg("[FAST-REPAIR] %s instant-repaired tank=0x%p (+%u HP across all subsystems, count=%lld)",
                    tag, tankActor, static_cast<unsigned>(totalFixed), static_cast<long long>(n));
            }
        }
    };

    auto applyOneTorch = [&](void* w) {
        if (!w || !IsSafeUObjectLive(w) || !IsA_Fast(w, torchCls)) return;
        auto* wb = reinterpret_cast<uint8_t*>(w);
        void* wCls = *reinterpret_cast<void* const*>(wb + 0x10);
        if (!IsSafeUObjectLive(wCls)) return;
        const int32_t propSize = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(wCls) + 0x58);
        if (propSize < 0xC00) return;

        auto it = g_origBlowtorchParams.find(w);
        if (it == g_origBlowtorchParams.end()) {
            OrigBlowtorchParams orig{};
            orig.timeBetweenRepairs = *reinterpret_cast<const float*>(wb + 0xBB0);
            orig.repairPerSecond    = *reinterpret_cast<const int32_t*>(wb + 0xBB4);
            it = g_origBlowtorchParams.emplace(w, orig).first;
            if (enabled) {
                LogMsg("[FAST-REPAIR] Blowtorch patched (weap=0x%p TimeBetweenRepairs %.2fs->0.08s RepairPerSecond %d->2000)",
                    w, orig.timeBetweenRepairs, orig.repairPerSecond);
            }
        }
        if (enabled) {
            *reinterpret_cast<float*>(wb + 0xBB0)   = 0.08f; // 12.5 ticks/sec
            *reinterpret_cast<int32_t*>(wb + 0xBB4) = 2000;  // 2000 / 0.08 = 25000 <= 65535 uint16
            if (hasAuthority) {
                void* tgt = *reinterpret_cast<void* const*>(wb + 0xBF0);
                const float lastRepT = *reinterpret_cast<const float*>(wb + 0xBF8);
                if (tgt && IsSafeUObjectLive(tgt) && (worldTime - lastRepT) <= 0.45f) {
                    void* ctrl = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pawn) + 0x258);
                    repairAllSubsystems(tgt, IsSafeUObjectLive(ctrl) ? ctrl : nullptr, w, "Blowtorch");
                }
            }
        } else {
            *reinterpret_cast<float*>(wb + 0xBB0)   = it->second.timeBetweenRepairs;
            *reinterpret_cast<int32_t*>(wb + 0xBB4) = it->second.repairPerSecond;
        }
    };

    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
    if (curWeap) applyOneTorch(curWeap);

    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;
    if (pawnPropSize > 0x8D0) {
        void* const* invData = *reinterpret_cast<void* const* const*>(pb + 0x8C0);
        const int32_t invNum = *reinterpret_cast<const int32_t*>(pb + 0x8C8);
        if (IsValidAlignedPtr(invData) && invNum > 0 && invNum <= 32) {
            for (int32_t i = 0; i < invNum; ++i) {
                if (invData[i] && invData[i] != curWeap) applyOneTorch(invData[i]);
            }
        }
    }
}

// Instant Repair Station Repair (AHLLRepairStation: RepairPerSecond +0x380, RepairRadius +0x384, Team +0x2DC)
void TickFastRepairStations(void* world, void* gs, bool enabled, ULONGLONG nowMs) {
    (void)gs;
    if (!world || !IsSafeUObjectLive(world) || !g_fnRepairStationStaticClass) return;
    if ((nowMs - g_lastRepairTickMs) < 220u) return;
    g_lastRepairTickMs = nowMs;

    void* stCls   = g_fnRepairStationStaticClass();
    void* tankCls = g_fnBaseTankStaticClass ? g_fnBaseTankStaticClass() : nullptr;
    void* ahcCls  = g_fnArmourHealthStaticClass ? g_fnArmourHealthStaticClass() : nullptr;
    if (!stCls || !IsSafeUObjectLive(stCls)) return;

    const bool needScan = (world != g_lastRepairScanWorld) || ((nowMs - g_lastRepairScanMs) >= 2000u);
    if (needScan) {
        g_lastRepairScanWorld = world;
        g_lastRepairScanMs    = nowMs;
        g_cachedRepairStations.clear();
        g_cachedRepairTanks.clear();

        const int32_t numElements = *reinterpret_cast<const int32_t*>(g_gameBase + ResolveRva(kRva_GUObjectArray_NumElements));
        RawUObjectItem* const* objects = *reinterpret_cast<RawUObjectItem* const* const*>(g_gameBase + ResolveRva(kRva_GUObjectArray_Objects));
        if (objects && IsValidAlignedPtr(objects) && numElements > 0 && numElements < 4000000) {
            const int32_t numChunks = std::min<int32_t>((numElements + 0xFFFF) >> 16, 1024);
            for (int32_t ci = 0; ci < numChunks; ++ci) {
                RawUObjectItem* chunk = objects[ci];
                if (!chunk || !IsValidAlignedPtr(chunk)) continue;
                const int32_t baseIdx = ci << 16;
                const int32_t endIdx  = std::min<int32_t>(0x10000, numElements - baseIdx);
                for (int32_t wi = 0; wi < endIdx; ++wi) {
                    const RawUObjectItem& item = chunk[wi];
                    if ((item.Flags & 0x30000000L) != 0L) continue;
                    void* obj = item.Object;
                    if (!obj || !IsSafeUObjectLive(obj)) continue;
                    const uint32_t objFlags = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x08);
                    if ((objFlags & 0x10u) != 0u) continue; // skip CDOs
                    const bool isSt = IsA_Fast(obj, stCls);
                    const bool isTk = (!isSt && tankCls && IsA_Fast(obj, tankCls));
                    if (!isSt && !isTk) continue;
                    void* const* vtbl = *reinterpret_cast<void* const* const*>(obj);
                    if (!IsValidAlignedPtr(vtbl)) continue;
                    auto fnGW = reinterpret_cast<FnPtr1>(vtbl[0x150 / sizeof(void*)]);
                    if (!fnGW || fnGW(obj) != world) continue;
                    if (isSt) g_cachedRepairStations.push_back(obj);
                    else      g_cachedRepairTanks.push_back(obj);
                }
            }
        }
    }

    for (void* st : g_cachedRepairStations) {
        if (!IsSafeUObjectLive(st) || !IsA_Fast(st, stCls)) continue;
        auto* sb = reinterpret_cast<uint8_t*>(st);
        void* sCls = *reinterpret_cast<void* const*>(sb + 0x10);
        if (!IsSafeUObjectLive(sCls)) continue;
        if (*reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(sCls) + 0x58) < 0x388) continue;

        auto it = g_origRepairStationRps.find(st);
        if (it == g_origRepairStationRps.end()) {
            const int32_t origRps = *reinterpret_cast<const int32_t*>(sb + 0x380);
            it = g_origRepairStationRps.emplace(st, origRps).first;
            if (enabled) {
                LogMsg("[FAST-REPAIR] RepairStation patched (station=0x%p team=%u RepairPerSecond %d->25000 radius=%.0fm)",
                    st, static_cast<unsigned>(*(sb + 0x2DC)), origRps,
                    (*reinterpret_cast<const float*>(sb + 0x384)) * 0.01f);
            }
        }
        if (!enabled) {
            *reinterpret_cast<int32_t*>(sb + 0x380) = it->second;
            continue;
        }

        // Boost native RepairPerSecond (fits cleanly inside AHLLRepairStation's uint16 movzx read!)
        *reinterpret_cast<int32_t*>(sb + 0x380) = 25000;

        // Check native built/active gate (StructureComponent +0x298 -> byte +0x14C == 0)
        void* structComp = *reinterpret_cast<void* const*>(sb + 0x298);
        if (structComp && IsSafeUObjectLive(structComp)) {
            if (*(reinterpret_cast<const uint8_t*>(structComp) + 0x14C) != 0u) continue;
        }

        if (!g_fnArmourRepairComponent) continue;
        void* stRoot = *reinterpret_cast<void* const*>(sb + 0x130);
        if (!stRoot || !IsSafeUObjectLive(stRoot)) continue;
        const float* stPos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(stRoot) + 0x1D0);
        const uint8_t stTeam = *(sb + 0x2DC);
        const float rawRad   = *reinterpret_cast<const float*>(sb + 0x384);
        const float radius   = std::clamp(std::isfinite(rawRad) ? rawRad : 5000.0f, 1000.0f, 10000.0f);
        const float radSq    = radius * radius;

        for (void* tk : g_cachedRepairTanks) {
            if (!IsSafeUObjectLive(tk) || (tankCls && !IsA_Fast(tk, tankCls))) continue;
            auto* tb = reinterpret_cast<uint8_t*>(tk);
            void* tCls = *reinterpret_cast<void* const*>(tb + 0x10);
            if (!IsSafeUObjectLive(tCls)) continue;
            if (*reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(tCls) + 0x58) < 0x578) continue;
            const uint8_t tkTeam = *(tb + 0x570);
            if (stTeam != 0u && tkTeam != stTeam) continue;

            void* tkRoot = *reinterpret_cast<void* const*>(tb + 0x130);
            if (!tkRoot || !IsSafeUObjectLive(tkRoot)) continue;
            const float* tkPos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(tkRoot) + 0x1D0);
            const float dx = tkPos[0] - stPos[0];
            const float dy = tkPos[1] - stPos[1];
            const float dz = tkPos[2] - stPos[2];
            if (dx * dx + dy * dy + dz * dz > radSq) continue;

            void* ahc = *reinterpret_cast<void* const*>(tb + 0x520);
            if (!ahc || !IsSafeUObjectLive(ahc)) continue;
            if (ahcCls && !IsA_Fast(ahc, ahcCls)) continue;
            const auto* maxHp = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xC8);
            const auto* curHp = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xD0);
            if (curHp[0] == 0u || maxHp[0] == 0u) continue;
            uint32_t totalFixed = 0;
            for (uint8_t cat = 0; cat < 4u; ++cat) {
                if (maxHp[cat] > 0u && curHp[cat] < maxHp[cat]) {
                    totalFixed += g_fnArmourRepairComponent(ahc, 25000u, cat, nullptr, st);
                }
            }
            if (totalFixed > 0u) {
                const LONG64 n = InterlockedIncrement64(&g_fastRepairStatHits);
                if (n <= 12 || (n % 25) == 0) {
                    LogMsg("[FAST-REPAIR] RepairStation(team=%u) instant-repaired tank=0x%p(team=%u) (+%u HP across all subsystems, count=%lld)",
                        static_cast<unsigned>(stTeam), tk, static_cast<unsigned>(tkTeam),
                        static_cast<unsigned>(totalFixed), static_cast<long long>(n));
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Native 60Hz Tank Battle Blue/Red Sector Zone Capture
//   Counts living crewed combat tanks (AI + Human, excluding empty HQ props)
//   anywhere inside an active strongpoint's colored blue/red sector strip
//   (+-halfDepth along HQ-to-HQ frontAxis x full playable strip width),
//   writes live SectorPower + CaptureProgress every frame so native tick never
//   drains it back, and invokes native AShooterGameState::CaptureSector at 1.0!
// ---------------------------------------------------------------------------
void*     g_tbCapWorld           = nullptr;
float     g_tbCapProg[64][3]     = {};
uint8_t   g_tbCapLastOwner[64]   = {};
int       g_tbCapLoggedBucket[64][3] = {};
ULONGLONG g_tbCapLastRepMs       = 0;

void ResetTankBattleCapState(void* world) {
    g_tbCapWorld = world;
    std::memset(g_tbCapProg, 0, sizeof(g_tbCapProg));
    std::memset(g_tbCapLastOwner, 0xFF, sizeof(g_tbCapLastOwner));
    std::memset(g_tbCapLoggedBucket, 0, sizeof(g_tbCapLoggedBucket));
    g_tbCapLastRepMs = 0;
}

void TickTankBattleSectorCapture(void* world, void* thisGS, float deltaSeconds, ULONGLONG nowMs) {
    if (g_cfgTankBattleMode == 0 || !world || !thisGS || !IsSafeUObjectLive(thisGS)) {
        if (g_tbCapWorld != nullptr) ResetTankBattleCapState(nullptr);
        return;
    }
    if (world != g_tbCapWorld) {
        ResetTankBattleCapState(world);
    }

    auto* gs = reinterpret_cast<uint8_t*>(thisGS);
    if (*(gs + 0x3A8) == 0) return; // sectors not initialized yet
    char msName[64] = {};
    const uint32_t msIdx = *reinterpret_cast<const uint32_t*>(gs + 0x270);
    if (!ReadFNameIndexSafe(msIdx, msName, sizeof(msName)) || std::strcmp(msName, "InProgress") != 0) {
        return;
    }

    uint8_t* sectorsData = *reinterpret_cast<uint8_t**>(gs + 0x368);
    const int32_t sectorsNum = *reinterpret_cast<const int32_t*>(gs + 0x370);
    if (!sectorsData || sectorsNum <= 0 || sectorsNum > 64) return;

    const float dt = std::clamp(std::isfinite(deltaSeconds) ? deltaSeconds : 0.016f, 0.001f, 0.12f);

    // 1. Collect all living crewed combat vehicle positions (includes Tanks, Recon & SPGs in Tank Battle Mode!)
    static float t1Pos[256][3]{}, t2Pos[256][3]{};
    const int n1 = HLLTank::QueryLiveCombatTankPositions(1, t1Pos, 256, true);
    const int n2 = HLLTank::QueryLiveCombatTankPositions(2, t2Pos, 256, true);

    // 2. Compute map HQ-to-HQ frontline axis (AxisHQ -> AlliedHQ; fallback minOrder -> maxOrder)
    const uint8_t axisHQIdx   = *(gs + 0x70C);
    const uint8_t alliedHQIdx = *(gs + 0x70D);
    float axX = 0.0f, axY = 0.0f, alX = 0.0f, alY = 0.0f;
    bool hasAx = false, hasAl = false;
    uint8_t minOrd = 255, maxOrd = 0;
    float minOrdX = 0.0f, minOrdY = 0.0f, maxOrdX = 0.0f, maxOrdY = 0.0f;
    int   minOrdN = 0, maxOrdN = 0;

    for (int32_t i = 0; i < sectorsNum; ++i) {
        const uint8_t* s = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        const float wx = *reinterpret_cast<const float*>(s + 0x40);
        const float wy = *reinterpret_cast<const float*>(s + 0x44);
        if (!std::isfinite(wx) || !std::isfinite(wy) || (wx == 0.0f && wy == 0.0f)) continue;
        const uint8_t idx = s[0x00];
        if (idx == axisHQIdx)   { axX = wx; axY = wy; hasAx = true; }
        if (idx == alliedHQIdx) { alX = wx; alY = wy; hasAl = true; }
        const bool isPlayable = ((s[0x80] & 1u) != 0) || ((s[0x0D] & 3u) != 0);
        if (idx != axisHQIdx && idx != alliedHQIdx) {
            const uint8_t ord = s[0x82];
            if (ord < minOrd) { minOrd = ord; minOrdX = wx; minOrdY = wy; minOrdN = 1; }
            else if (ord == minOrd) { minOrdX += wx; minOrdY += wy; minOrdN++; }
            if (ord > maxOrd) { maxOrd = ord; maxOrdX = wx; maxOrdY = wy; maxOrdN = 1; }
            else if (ord == maxOrd) { maxOrdX += wx; maxOrdY += wy; maxOrdN++; }
            (void)isPlayable;
        }
    }

    float fx = 1.0f, fy = 0.0f;
    if (hasAx && hasAl && std::hypot(alX - axX, alY - axY) > 1000.0f) {
        const float dl = std::hypot(alX - axX, alY - axY);
        fx = (alX - axX) / dl;
        fy = (alY - axY) / dl;
    } else if (minOrdN > 0 && maxOrdN > 0 && minOrd != maxOrd) {
        const float dx = (maxOrdX / maxOrdN) - (minOrdX / minOrdN);
        const float dy = (maxOrdY / maxOrdN) - (minOrdY / minOrdN);
        const float dl = std::hypot(dx, dy);
        if (dl > 1000.0f) { fx = dx / dl; fy = dy / dl; }
    }
    const float rx = -fy, ry = fx;

    // 3. Per-Row band bounds along frontAxis & crossAxis (using ComputeSectorRowCol so all 3 columns
    //    in a Warfare/Offensive row group together into the full ~1200m-wide playable blue/red strip!)
    const uint8_t gmType = *(gs + 0x358);
    struct BandStats {
        float sumFront = 0.0f;
        float minCross = 1e30f;
        float maxCross = -1e30f;
        int   cnt      = 0;
    };
    BandStats bands[16]{};
    for (int32_t i = 0; i < sectorsNum; ++i) {
        const uint8_t* s = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        const uint8_t idx = s[0x00];
        const bool hasBoost = (*reinterpret_cast<const int32_t*>(s + 0x60)) > 0;
        const bool liveSP = ((s[0x80] & 1u) != 0) && (((s[0x0D] & 3u) != 0) || hasBoost);
        if ((idx == axisHQIdx || idx == alliedHQIdx) && !liveSP) continue;
        const float wx = *reinterpret_cast<const float*>(s + 0x40);
        const float wy = *reinterpret_cast<const float*>(s + 0x44);
        if (!std::isfinite(wx) || !std::isfinite(wy) || (wx == 0.0f && wy == 0.0f)) continue;
        int row = -1, col = -1;
        ComputeSectorRowCol(sectorsData, sectorsNum, gmType, i, row, col);
        if (row < 0 || row >= 16) continue;
        const float pf = wx * fx + wy * fy;
        const float pc = wx * rx + wy * ry;
        auto& b = bands[row];
        b.sumFront += pf;
        if (pc < b.minCross) b.minCross = pc;
        if (pc > b.maxCross) b.maxCross = pc;
        b.cnt++;
    }

    float minBandGap = 1e9f;
    for (int a = 0; a < 16; ++a) {
        if (bands[a].cnt == 0) continue;
        const float fa = bands[a].sumFront / static_cast<float>(bands[a].cnt);
        for (int b = a + 1; b < 16; ++b) {
            if (bands[b].cnt == 0) continue;
            const float fb = bands[b].sumFront / static_cast<float>(bands[b].cnt);
            const float gap = std::fabs(fa - fb);
            if (gap >= 18000.0f && gap <= 60000.0f && gap < minBandGap) minBandGap = gap;
        }
    }
    const float halfDepthCm = (minBandGap < 80000.0f)
        ? std::clamp(minBandGap * 0.5f, 15000.0f, 24000.0f) : 20000.0f;
    const float baseCapSec = (g_cfgCapture >= 1) ? std::max(12.0f, static_cast<float>(g_cfgCapture)) : 45.0f;

    bool anyActiveProg = false;
    bool flippedNow    = false;

    // 4. Evaluate EVERY active playable sector strip
    for (int32_t i = 0; i < sectorsNum; ++i) {
        uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        if ((sec[0x80] & 1u) == 0) continue; // bInPlay only
        const uint8_t secIdx = sec[0x00];
        if (secIdx >= 64u) continue;
        if (sec[0x0C] != 0u) continue; // cap protection active

        const uint8_t owner     = sec[0x01];
        const bool    canAxis   = (sec[0x0D] & 1u) != 0;
        const bool    canAllies = (sec[0x0D] & 2u) != 0;
        const bool    openNeut  = (owner == 0u && !canAxis && !canAllies);
        if (!canAxis && !canAllies && !openNeut) continue;

        if (g_tbCapLastOwner[secIdx] != owner) {
            g_tbCapLastOwner[secIdx]       = owner;
            g_tbCapProg[secIdx][1]         = 0.0f;
            g_tbCapProg[secIdx][2]         = 0.0f;
            g_tbCapLoggedBucket[secIdx][1] = 0;
            g_tbCapLoggedBucket[secIdx][2] = 0;
        }

        int secRow = -1, secCol = -1;
        ComputeSectorRowCol(sectorsData, sectorsNum, gmType, i, secRow, secCol);
        const float wx = *reinterpret_cast<const float*>(sec + 0x40);
        const float wy = *reinterpret_cast<const float*>(sec + 0x44);
        const HLLTank::FVector fourGridCenter{ wx, wy, 0.0f };
        float stripFront = wx * fx + wy * fy;
        float stripMidC  = wx * rx + wy * ry;
        float stripHalfW = 56000.0f;
        if (secRow >= 0 && secRow < 16 && bands[secRow].cnt > 0) {
            stripFront = bands[secRow].sumFront / static_cast<float>(bands[secRow].cnt);
            stripMidC  = (bands[secRow].minCross + bands[secRow].maxCross) * 0.5f;
            stripHalfW = std::clamp(((bands[secRow].maxCross - bands[secRow].minCross) * 0.5f) + halfDepthCm,
                                    halfDepthCm, 68000.0f);
        }
        const HLLTank::FVector stripCenter{
            stripFront * fx + stripMidC * rx,
            stripFront * fy + stripMidC * ry,
            0.0f
        };

        // 4-grid strongpoint block (2x2 grid squares = 400m x 400m): 3x capture weight (native HLL strongpoint rule!)
        // Outer 2-col/2-row sector strip (outside 4-grid): 1x base capture weight (still pulls cap, less than 4-grid!)
        int fg1 = 0, fg2 = 0, str1 = 0, str2 = 0;
        int w1  = 0, w2  = 0;
        for (int k = 0; k < n1; ++k) {
            const int wt = HLLTank::ComputeTankBattleCaptureWeight(
                { t1Pos[k][0], t1Pos[k][1], t1Pos[k][2] }, fourGridCenter, stripCenter, fx, fy, halfDepthCm, stripHalfW);
            if (wt >= HLLTank::kTankBattleFourGridWeight) ++fg1;
            else if (wt > 0) ++str1;
            w1 += wt;
        }
        for (int k = 0; k < n2; ++k) {
            const int wt = HLLTank::ComputeTankBattleCaptureWeight(
                { t2Pos[k][0], t2Pos[k][1], t2Pos[k][2] }, fourGridCenter, stripCenter, fx, fy, halfDepthCm, stripHalfW);
            if (wt >= HLLTank::kTankBattleFourGridWeight) ++fg2;
            else if (wt > 0) ++str2;
            w2 += wt;
        }

        // Feed exact weighted power (4-grid 3x + outer strip 1x) into FSectorData so native HUD chevrons illuminate!
        *reinterpret_cast<float*>(sec + 0x04) = static_cast<float>(w1);
        *reinterpret_cast<float*>(sec + 0x08) = static_cast<float>(w2);

        for (uint8_t team = 1; team <= 2; ++team) {
            const bool legal = (team == 1 ? canAxis : canAllies) || openNeut;
            const size_t progOff = (team == 1) ? 0x68 : 0x6C;
            if (!legal || owner == team) {
                g_tbCapProg[secIdx][team] = 0.0f;
                continue;
            }
            const int myW  = (team == 1) ? w1 : w2;
            const int opW  = (team == 1) ? w2 : w1;
            const int netW = myW - opW;
            float prog = g_tbCapProg[secIdx][team];
            if (netW > 0) {
                const float mult = std::clamp(0.85f + 0.15f * static_cast<float>(netW), 1.0f, 2.4f);
                prog = std::min(1.0f, prog + (dt / baseCapSec) * mult);
            } else if (netW < 0) {
                const float drain = std::clamp(0.85f + 0.15f * static_cast<float>(-netW), 1.0f, 2.2f);
                prog = std::max(0.0f, prog - (dt / baseCapSec) * drain);
            }
            g_tbCapProg[secIdx][team] = prog;
            *reinterpret_cast<float*>(sec + progOff) = prog;

            if (prog > 0.01f) anyActiveProg = true;
            const int bucket = static_cast<int>(prog * 4.0f);
            if (bucket >= 1 && bucket <= 3 && bucket > g_tbCapLoggedBucket[secIdx][team]) {
                g_tbCapLoggedBucket[secIdx][team] = bucket;
                char secName[96] = {};
                ReadSectorNameSafe(sec, secName, sizeof(secName));
                LogMsg("[TANK-BATTLE-CAP] sector=%u(%s) team=%u fourGrid=(%d,%d) outerStrip=(%d,%d) power=(%d,%d) strip=(+-%.0fm x +-%.0fm) prog=%.2f",
                    static_cast<unsigned>(secIdx), secName, static_cast<unsigned>(team),
                    fg1, fg2, str1, str2, w1, w2, halfDepthCm * 0.01f, stripHalfW * 0.01f, prog);
            }

            if (prog >= 1.0f && g_fnGSCaptureSector) {
                char secName[96] = {};
                ReadSectorNameSafe(sec, secName, sizeof(secName));
                g_tbCapProg[secIdx][1]         = 0.0f;
                g_tbCapProg[secIdx][2]         = 0.0f;
                g_tbCapLoggedBucket[secIdx][1] = 0;
                g_tbCapLoggedBucket[secIdx][2] = 0;
                *reinterpret_cast<float*>(sec + 0x68) = 0.0f;
                *reinterpret_cast<float*>(sec + 0x6C) = 0.0f;
                g_fnGSCaptureSector(thisGS, sec, team, 1);
                g_tbCapLastOwner[secIdx] = sec[0x01];
                if (g_fnGSOnRepSectors) g_fnGSOnRepSectors(thisGS);
                g_tbCapLastRepMs = nowMs;
                flippedNow = true;
                LogMsg("[TANK-BATTLE-FLIP] sector=%u(%s) flipped %u -> %u fourGrid=(%d,%d) outerStrip=(%d,%d) power=(%d,%d) baseCap=%.0fs",
                    static_cast<unsigned>(secIdx), secName,
                    static_cast<unsigned>(owner), static_cast<unsigned>(team),
                    fg1, fg2, str1, str2, w1, w2, baseCapSec);
                break;
            }
        }
    }

    if (anyActiveProg && !flippedNow && g_fnGSOnRepSectors && (nowMs - g_tbCapLastRepMs) >= 500u) {
        g_tbCapLastRepMs = nowMs;
        g_fnGSOnRepSectors(thisGS);
    }
}

// ---------------------------------------------------------------------------
// Test-Only Live Fast-Repair Verification (strictly inactive unless autotest_fast_repair.txt exists)
//   Damages a friendly empty HQ tank beside a built RepairStation across all 4 subsystems
//   (Hull/Engine/Tracks/Turret -> 30%) and verifies production TickFastRepairStations restores
//   100% HP across all 4 subsystems within <500ms!
// ---------------------------------------------------------------------------
struct FastRepairVerifyState {
    bool      pending   = false;
    void*     tank      = nullptr;
    uint8_t   team      = 0;
    uint16_t  before[4] = {};
    uint16_t  maxHp[4]  = {};
    ULONGLONG startMs   = 0;
};
FastRepairVerifyState g_fastRepairVerify{};
ULONGLONG             g_lastFastRepairPollMs = 0;

void PollAutoTestFastRepair(void* world, void* thisGS, ULONGLONG nowMs) {
    (void)thisGS;
    if (!world || !IsSafeUObjectLive(world) || g_autotestFastRepairPath[0] == L'\0') return;
    void* ahcCls  = g_fnArmourHealthStaticClass ? g_fnArmourHealthStaticClass() : nullptr;
    void* tankCls = g_fnBaseTankStaticClass ? g_fnBaseTankStaticClass() : nullptr;
    void* stCls   = g_fnRepairStationStaticClass ? g_fnRepairStationStaticClass() : nullptr;

    if (g_fastRepairVerify.pending) {
        const ULONGLONG elapsed = nowMs - g_fastRepairVerify.startMs;
        if (!g_fastRepairVerify.tank || !IsSafeUObjectLive(g_fastRepairVerify.tank)) {
            LogMsg("[FAST-REPAIR-VERIFY] FAIL: target tank became invalid after %llums",
                static_cast<unsigned long long>(elapsed));
            g_fastRepairVerify = FastRepairVerifyState{};
            return;
        }
        auto* tb = reinterpret_cast<uint8_t*>(g_fastRepairVerify.tank);
        void* ahc = *reinterpret_cast<void* const*>(tb + 0x520);
        if (ahc && IsSafeUObjectLive(ahc)) {
            const auto* mx  = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xC8);
            const auto* cur = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xD0);
            bool allFull = true;
            for (int c = 0; c < 4; ++c) {
                if (mx[c] > 0u && cur[c] < mx[c]) { allFull = false; break; }
            }
            if (allFull) {
                LogMsg("[FAST-REPAIR-VERIFY] RepairStation PASS: tank=0x%p team=%u before=(%u/%u,%u/%u,%u/%u,%u/%u) after=(%u/%u,%u/%u,%u/%u,%u/%u) elapsed=%llums",
                    g_fastRepairVerify.tank, static_cast<unsigned>(g_fastRepairVerify.team),
                    g_fastRepairVerify.before[0], g_fastRepairVerify.maxHp[0],
                    g_fastRepairVerify.before[1], g_fastRepairVerify.maxHp[1],
                    g_fastRepairVerify.before[2], g_fastRepairVerify.maxHp[2],
                    g_fastRepairVerify.before[3], g_fastRepairVerify.maxHp[3],
                    cur[0], mx[0], cur[1], mx[1], cur[2], mx[2], cur[3], mx[3],
                    static_cast<unsigned long long>(elapsed));
                g_fastRepairVerify = FastRepairVerifyState{};
                return;
            }
            if (elapsed >= 3000u) {
                LogMsg("[FAST-REPAIR-VERIFY] RepairStation TIMEOUT: tank=0x%p after=(%u/%u,%u/%u,%u/%u,%u/%u) elapsed=%llums",
                    g_fastRepairVerify.tank, cur[0], mx[0], cur[1], mx[1], cur[2], mx[2], cur[3], mx[3],
                    static_cast<unsigned long long>(elapsed));
                g_fastRepairVerify = FastRepairVerifyState{};
            }
        }
        return;
    }

    if ((nowMs - g_lastFastRepairPollMs) < 500u) return;
    g_lastFastRepairPollMs = nowMs;
    if (GetFileAttributesW(g_autotestFastRepairPath) == INVALID_FILE_ATTRIBUTES) return;
    if (g_cachedRepairStations.empty() || g_cachedRepairTanks.empty() || !stCls || !tankCls) return;
    DeleteFileW(g_autotestFastRepairPath);

    // Find a built RepairStation + an empty same-team tank (or any same-team tank)
    void* chosenSt = nullptr;
    void* chosenTk = nullptr;
    uint8_t chosenTeam = 0;
    float stPos3[3]{};

    for (void* st : g_cachedRepairStations) {
        if (!IsSafeUObjectLive(st) || !IsA_Fast(st, stCls)) continue;
        auto* sb = reinterpret_cast<uint8_t*>(st);
        void* sc = *reinterpret_cast<void* const*>(sb + 0x298);
        if (sc && IsSafeUObjectLive(sc) && *(reinterpret_cast<const uint8_t*>(sc) + 0x14C) != 0u) continue;
        void* stRoot = *reinterpret_cast<void* const*>(sb + 0x130);
        if (!stRoot || !IsSafeUObjectLive(stRoot)) continue;
        const uint8_t stTeam = *(sb + 0x2DC);
        const float* sp = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(stRoot) + 0x1D0);

        // Prefer an uncrewed HQ tank so active fighting AI tanks are undisturbed
        void* fallbackTk = nullptr;
        for (void* tk : g_cachedRepairTanks) {
            if (!IsSafeUObjectLive(tk) || !IsA_Fast(tk, tankCls)) continue;
            auto* tb = reinterpret_cast<uint8_t*>(tk);
            if (stTeam != 0u && *(tb + 0x570) != stTeam) continue;
            void* ahc = *reinterpret_cast<void* const*>(tb + 0x520);
            if (!ahc || !IsSafeUObjectLive(ahc) || (ahcCls && !IsA_Fast(ahc, ahcCls))) continue;
            const auto* mx = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xC8);
            const auto* curCheck = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xD0);
            if (mx[0] == 0u || curCheck[0] == 0u) continue;
            if (!HLLTank::HasLivingTankCrew(tk)) {
                chosenSt = st; chosenTk = tk; chosenTeam = *(tb + 0x570);
                stPos3[0] = sp[0]; stPos3[1] = sp[1]; stPos3[2] = sp[2];
                break;
            }
            if (!fallbackTk) fallbackTk = tk;
        }
        if (!chosenTk && fallbackTk) {
            chosenSt = st; chosenTk = fallbackTk; chosenTeam = *(reinterpret_cast<uint8_t*>(fallbackTk) + 0x570);
            stPos3[0] = sp[0]; stPos3[1] = sp[1]; stPos3[2] = sp[2];
        }
        if (chosenTk) break;
    }

    if (!chosenSt || !chosenTk) {
        LogMsg("[FAST-REPAIR-VERIFY] SKIP: no matching RepairStation+Tank found (stations=%zu tanks=%zu)",
            g_cachedRepairStations.size(), g_cachedRepairTanks.size());
        return;
    }

    // Place chosen tank 5m beside RepairStation if outside repair radius
    auto* tb = reinterpret_cast<uint8_t*>(chosenTk);
    void* tkRoot = *reinterpret_cast<void* const*>(tb + 0x130);
    if (tkRoot && IsSafeUObjectLive(tkRoot)) {
        const float* tp = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(tkRoot) + 0x1D0);
        const float d = std::hypot(tp[0] - stPos3[0], tp[1] - stPos3[1]);
        if (d > 1100.0f) {
            HLLTank::TeleportActorSimple(chosenTk, stPos3[0] + 500.0f, stPos3[1], stPos3[2] + 90.0f);
        }
    }

    // Damage all 4 subsystems (Hull, Engine, Tracks, Turret: MaxHealth +0xC8, CurHealth +0xD0) to 30%
    void* ahc = *reinterpret_cast<void* const*>(tb + 0x520);
    const auto* mx = reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(ahc) + 0xC8);
    auto* cur = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(ahc) + 0xD0);
    g_fastRepairVerify = FastRepairVerifyState{};
    g_fastRepairVerify.pending = true;
    g_fastRepairVerify.tank    = chosenTk;
    g_fastRepairVerify.team    = chosenTeam;
    g_fastRepairVerify.startMs = nowMs;
    for (int c = 0; c < 4; ++c) {
        g_fastRepairVerify.maxHp[c] = mx[c];
        if (mx[c] > 0u) {
            const uint16_t dmgHp = std::max<uint16_t>(1u, static_cast<uint16_t>((mx[c] * 30u) / 100u));
            cur[c] = dmgHp;
        }
        g_fastRepairVerify.before[c] = cur[c];
    }
    LogMsg("[FAST-REPAIR-VERIFY] Armed on tank=0x%p team=%u damaged to (%u/%u,%u/%u,%u/%u,%u/%u) beside station=0x%p",
        chosenTk, static_cast<unsigned>(chosenTeam),
        cur[0], mx[0], cur[1], mx[1], cur[2], mx[2], cur[3], mx[3], chosenSt);
}

// ---------------------------------------------------------------------------
// VTable Hook (Req 2): AShooterPlayerController::ServerSetTeam_Implementation
//   Slot 0x033B6C50 -> 0x00C0FF60. When FreeTeamSwitch=1 on ListenServer, clears
//   GS auto-balance/cooldown/max-player caps and invokes AShooterPlayerState::SetTeam
//   (0x00B6CD30) with bForce=1 so instant side switching works across all modes.
// ---------------------------------------------------------------------------
void Hook_SPC_ServerSetTeam(void* thisPC, uint8_t newTeam) {
    if (!thisPC || !IsSafeUObjectLive(thisPC) || g_matchLeavingFreeze ||
        !g_fnGetNetMode || g_fnGetNetMode(thisPC) != 2 || g_cfgFreeTeamSwitch == 0 ||
        (newTeam != 1u && newTeam != 2u)) {
        if (g_fnOrigSPCServerSetTeam) g_fnOrigSPCServerSetTeam(thisPC, newTeam);
        return;
    }

    auto* pcBytes = reinterpret_cast<uint8_t*>(thisPC);
    void* ps = *reinterpret_cast<void* const*>(pcBytes + 0x228);
    void* psCls = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
    if (!ps || !IsSafeUObjectLive(ps) || (psCls && !IsA_Fast(ps, psCls)) || !g_fnPSSetTeam) {
        if (g_fnOrigSPCServerSetTeam) g_fnOrigSPCServerSetTeam(thisPC, newTeam);
        return;
    }

    // Clear player switch cooldown and GameState balance gates immediately
    *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(ps) + 0x4A8) = 0.0f;
    void** pcVtbl = *reinterpret_cast<void***>(thisPC);
    auto fnGetWorld = IsValidAlignedPtr(pcVtbl) ? reinterpret_cast<FnPtr1>(pcVtbl[0x150 / sizeof(void*)]) : nullptr;
    void* world = fnGetWorld ? fnGetWorld(thisPC) : nullptr;
    void* gs = IsSafeUObjectLive(world)
        ? *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x130) : nullptr;
    if (IsSafeUObjectLive(gs) && (!g_fnGSStaticClass || IsA_Fast(gs, g_fnGSStaticClass()))) {
        ApplyTeamSwitchSandbox(gs, true);
    }

    g_fnPSSetTeam(ps, newTeam, 1u); // bForce=1 bypasses CanSwitchTeam & Practice mode gate
    const LONG64 n = InterlockedIncrement64(&g_freeTeamSwitchCalls);
    LogMsg("FreeTeamSwitch: forced instant switch to team=%u (pc=0x%p ps=0x%p calls=%lld)",
        static_cast<unsigned>(newTeam), thisPC, ps, static_cast<long long>(n));
}

inline bool IsSandboxNetModeActive(void* actor) {
    if (!actor || !g_fnGetNetMode) return false;
    const int32_t nm = g_fnGetNetMode(actor);
    return (nm == 2) || (nm == 3 && g_clientHostSyncValid);
}

void Hook_DispenserBase_BeginPlay(void* thisItem) {
    const bool isListen = IsSandboxNetModeActive(thisItem);
    const bool enabled  = (g_cfgInstantFreeBuild != 0);
    if (isListen) {
        ApplyDispenserBuildPolicy(thisItem, enabled, false);
        void* cls = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisItem) + 0x10);
        void* cdo = GetClassCDO(cls);
        if (cdo && cdo != thisItem) ApplyDispenserBuildPolicy(cdo, enabled, false);
    }
    g_fnOrigActorBeginPlay(thisItem);
    if (isListen) {
        ApplyDispenserBuildPolicy(thisItem, enabled, false);
    }
}

void Hook_DispenserStructure_BeginPlay(void* thisItem) {
    const bool isListen = IsSandboxNetModeActive(thisItem);
    const bool enabled  = (g_cfgInstantFreeBuild != 0);
    if (isListen) {
        ApplyDispenserBuildPolicy(thisItem, enabled, true);
        void* cls = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisItem) + 0x10);
        void* cdo = GetClassCDO(cls);
        if (cdo && cdo != thisItem) ApplyDispenserBuildPolicy(cdo, enabled, true);
    }

    g_fnOrigActorBeginPlay(thisItem);

    if (isListen) {
        ApplyDispenserBuildPolicy(thisItem, enabled, true);
        if (enabled) {
            const LONG64 n = InterlockedIncrement64(&g_freeStructCalls);
            if (n <= 10 || (n % 25) == 0) {
                LogMsg("DispenserItem_StructureBase::BeginPlay free-build applied (count=%lld, item=0x%p)",
                    static_cast<long long>(n), thisItem);
            }
        }
    }
}

enum class Disp638Kind : uint8_t { DynSpawn, StructBase, Node, Sub6, SupplyOnly };

void HandleDispenserSlot638(void* thisItem, const void* placementInfo, uint64_t errName,
                            FnDispenserApplyPlacement origFn, Disp638Kind kind) {
    const bool active = (thisItem && IsSafeUObjectLive(thisItem) && !g_matchLeavingFreeze &&
                         IsSandboxNetModeActive(thisItem) &&
                         g_cfgInstantFreeBuild != 0);
    if (active) {
        ApplyDispenserBuildPolicy(thisItem, true, true);
    }
    if (origFn) origFn(thisItem, placementInfo, errName);
    if (!active) return;

    auto* p = reinterpret_cast<uint8_t*>(thisItem);
    void* cls = *reinterpret_cast<void* const*>(p + 0x10);
    const int32_t propSize = IsSafeUObjectLive(cls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58) : 0;

    if (propSize >= 0x530) {
        *(p + 0x52C) |= 1u; // bHasEnoughSupplies = true
    }
    if (kind != Disp638Kind::SupplyOnly && propSize >= 0x558) {
        // CRITICAL: +0x554 bit 1 (0x02) is INVERSE (0=OK, 1=BLOCKED); bits 0 & 2 (0x05) must be 1!
        *(p + 0x554) = static_cast<uint8_t>((*(p + 0x554) & ~2u) | 5u);
    }
    if (kind == Disp638Kind::DynSpawn && propSize >= 0x580) {
        *(p + 0x578) |= 3u;
        *reinterpret_cast<float*>(p + 0x57C) = 0.0f; // RemainingPlacementCooldown = 0
    } else if (kind == Disp638Kind::Node && propSize >= 0x59C) {
        *reinterpret_cast<float*>(p + 0x558) = 0.0f; // MinDistanceBetweenNodes = 0
        *(p + 0x578) = 0u;                           // SectorNodeLimit = 0 (unlimited)
        *(p + 0x598) = 1u;                           // bCanPlaceNodeInSector = true
        *(p + 0x599) = 1u;                           // bUnderTeamNodeLimit = true
    } else if (kind == Disp638Kind::Sub6 && propSize >= 0x58C) {
        *(p + 0x588) &= static_cast<uint8_t>(~2u);
    }

    RefreshDispenserGhostMid(thisItem, false, false);
    InterlockedIncrement64(&g_freeBuildSlot638Count);
}

void Hook_Disp638_DynSpawn(void* thisItem, const void* info, uint64_t errName) {
    HandleDispenserSlot638(thisItem, info, errName, g_fnOrigDisp638DynSpawn, Disp638Kind::DynSpawn);
}
void Hook_Disp638_StructBase(void* thisItem, const void* info, uint64_t errName) {
    HandleDispenserSlot638(thisItem, info, errName, g_fnOrigDisp638StructBase, Disp638Kind::StructBase);
}
void Hook_Disp638_Node(void* thisItem, const void* info, uint64_t errName) {
    HandleDispenserSlot638(thisItem, info, errName, g_fnOrigDisp638Node, Disp638Kind::Node);
}
void Hook_Disp638_Sub6(void* thisItem, const void* info, uint64_t errName) {
    HandleDispenserSlot638(thisItem, info, errName, g_fnOrigDisp638Sub6, Disp638Kind::Sub6);
}
void Hook_Disp638_SupplyOnly(void* thisItem, const void* info, uint64_t errName) {
    HandleDispenserSlot638(thisItem, info, errName, g_fnOrigDisp638SupplyOnly, Disp638Kind::SupplyOnly);
}

// ---------------------------------------------------------------------------
// VTable Hooks (Req 5): AHLLDispenserItem_TimedSatchel Slots +0x630 & +0x638
//   Allows placing satchels on ANY solid surface (walls, ceilings, ground,
//   buildings, vehicles, props, trees) while preserving native vehicle attach
//   and rejecting empty sky misses.
// ---------------------------------------------------------------------------
void Hook_TimedSatchel_Slot630(void* thisItem, void* ownerPawn, float rotDelta, uint64_t errName) {
    if (!g_fnOrigTimedSatchelSlot630) return;
    if (!thisItem || !IsSafeUObjectLive(thisItem) || g_matchLeavingFreeze ||
        !IsSandboxNetModeActive(thisItem) || g_cfgFreeSatchelPlace == 0) {
        g_fnOrigTimedSatchelSlot630(thisItem, ownerPawn, rotDelta, errName);
        return;
    }

    auto* p = reinterpret_cast<uint8_t*>(thisItem);
    void* cls = *reinterpret_cast<void* const*>(p + 0x10);
    const int32_t propSize = IsSafeUObjectLive(cls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58) : 0;
    if (propSize < 0x360) {
        g_fnOrigTimedSatchelSlot630(thisItem, ownerPawn, rotDelta, errName);
        return;
    }

    const uint8_t  origAttachMode  = *(p + 0x300);
    const float    origMinNormal   = *reinterpret_cast<const float*>(p + 0x314);
    const uint8_t  origTraceChan   = *(p + 0x319);
    uint8_t        origResp[32];
    std::memcpy(origResp, p + 0x31A, sizeof(origResp));
    const int32_t  origAllowNum    = *reinterpret_cast<const int32_t*>(p + 0x348);
    const int32_t  origDisallowNum = *reinterpret_cast<const int32_t*>(p + 0x358);

    *(p + 0x300) = 1u;                             // Attach mode (bypasses team filter)
    *reinterpret_cast<float*>(p + 0x314) = 0.0f;   // Zero slope constraint
    *(p + 0x319) = 3u;                             // ECC_Visibility
    std::memset(p + 0x31A, 2, sizeof(origResp));   // ECR_Block on all 32 collision channels
    *reinterpret_cast<int32_t*>(p + 0x348) = 0;    // AllowedActorClasses.Num = 0 (allow all)
    *reinterpret_cast<int32_t*>(p + 0x358) = 0;    // DisallowedActorClasses.Num = 0 (disallow none)

    g_fnOrigTimedSatchelSlot630(thisItem, ownerPawn, rotDelta, 0ULL);

    *(p + 0x300) = origAttachMode;
    *reinterpret_cast<float*>(p + 0x314) = origMinNormal;
    *(p + 0x319) = origTraceChan;
    std::memcpy(p + 0x31A, origResp, sizeof(origResp));
    *reinterpret_cast<int32_t*>(p + 0x348) = origAllowNum;
    *reinterpret_cast<int32_t*>(p + 0x358) = origDisallowNum;
}

void Hook_TimedSatchel_Slot638(void* thisItem, const void* placementInfo, uint64_t errName) {
    if (!g_fnOrigTimedSatchelSlot638) return;
    if (!thisItem || !IsSafeUObjectLive(thisItem) || g_matchLeavingFreeze ||
        !IsSandboxNetModeActive(thisItem) || g_cfgFreeSatchelPlace == 0 ||
        !placementInfo || !IsValidAlignedPtr(placementInfo)) {
        g_fnOrigTimedSatchelSlot638(thisItem, placementInfo, errName);
        return;
    }

    const auto* infoBytes = reinterpret_cast<const uint8_t*>(placementInfo);
    const uint8_t pType   = *infoBytes;
    void* attachComp      = *reinterpret_cast<void* const*>(infoBytes + 0x20);
    const uint8_t effType = (pType == 1u && attachComp == nullptr) ? 0u : pType;
    const bool hasValidHit = (pType == 1u && attachComp != nullptr) ||
                             (pType == 2u) ||
                             (pType == 0u && errName == 0ULL);
    if (!HLLAI::ShouldAllowUnrestrictedSatchelSurface(true, effType, hasValidHit)) {
        g_fnOrigTimedSatchelSlot638(thisItem, placementInfo, errName);
        return;
    }

    g_fnOrigTimedSatchelSlot638(thisItem, placementInfo, 0ULL);

    auto* p = reinterpret_cast<uint8_t*>(thisItem);
    void* cls = *reinterpret_cast<void* const*>(p + 0x10);
    const int32_t propSize = IsSafeUObjectLive(cls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58) : 0;
    if (propSize >= 0x508) {
        *(p + 0x4F4) |= 0x03u;                          // bValidLocation | bCanAttach
        *reinterpret_cast<uint64_t*>(p + 0x4EC) = 0ULL; // Clear placement error FName
        *reinterpret_cast<uint64_t*>(p + 0x4F8) = 0ULL; // Clear secondary error FName
        *(p + 0x501) = 0u;                              // Clear overlap/obstruction block
    }
    RefreshDispenserGhostMid(thisItem, true, pType == 1u);
    const LONG64 n = InterlockedIncrement64(&g_freeSatchelPlaceCount);
    if (n == 1 || (n % 200) == 0) {
        LogMsg("FreeSatchelPlace: accepted solid surface (type=%u attach=0x%p count=%lld)",
            static_cast<unsigned>(pType), attachComp, static_cast<long long>(n));
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #11: AHLLHowitzerShell::BeginPlay & SetLifeSpan
//   AHLLHowitzerShell::Explode (0x009D6F40) skips spawning AExplosionEffect at 0x009D721D
//   whenever Role == ROLE_Authority (3). On ListenServer (NM_ListenServer == 2), Bombing Run,
//   Precision Strike, Katyusha, and Artillery shells kill enemies on Authority without spawning
//   fireballs/smoke/debris/explosion SFX. At detonation (when Explode finishes and calls
//   SetLifeSpan), we re-invoke Explode once with Role = ROLE_SimulatedProxy (2) and zeroed
//   damage/suppression so full native explosion VFX plays with zero duplicate damage.
// ---------------------------------------------------------------------------
void Hook_HowitzerShell_BeginPlay(void* thisShell) {
    if (thisShell && g_fnGetNetMode(thisShell) == 2) {
        auto* p = reinterpret_cast<uint8_t*>(thisShell);
        float& postDelay = *reinterpret_cast<float*>(p + 0x258);
        if (!std::isfinite(postDelay) || postDelay <= 0.0f) {
            postDelay = 0.05f; // Guarantee Explode() routes through SetLifeSpan (+0x390) at detonation
        }
    }
    g_fnOrigHowitzerBeginPlay(thisShell);
}

void Hook_HowitzerShell_SetLifeSpan(void* thisShell, float inLifespan) {
    if (thisShell && !g_inHowitzerVfx && g_fnGetNetMode(thisShell) == 2) {
        auto* p = reinterpret_cast<uint8_t*>(thisShell);
        const uint8_t role = *(p + 0xF0);
        const uint8_t explodedBit = *(p + 0x2C1) & 1u;
        if (role == 3 && explodedBit != 0 && g_fnHowitzerExplode) {
            g_inHowitzerVfx = true;

            const float origDmg     = *reinterpret_cast<float*>(p + 0x288);
            const float origDmgRad  = *reinterpret_cast<float*>(p + 0x28C);
            void*       origDmgType = *reinterpret_cast<void**>(p + 0x298);
            const float origSupp    = *reinterpret_cast<float*>(p + 0x2B8);
            const float origSuppRad = *reinterpret_cast<float*>(p + 0x2BC);

            // Zero damage & suppression so this simulated-proxy VFX pass deals 0 duplicate damage
            *reinterpret_cast<float*>(p + 0x288) = 0.0f;
            *reinterpret_cast<float*>(p + 0x28C) = 0.0f;
            *reinterpret_cast<void**>(p + 0x298) = nullptr;
            *reinterpret_cast<float*>(p + 0x2B8) = 0.0f;
            *reinterpret_cast<float*>(p + 0x2BC) = 0.0f;

            *(p + 0xF0) = 2; // ROLE_SimulatedProxy -> enters 0x009D722A ExplosionEffect spawn block
            g_fnHowitzerExplode(thisShell);
            *(p + 0xF0) = 3; // Restore ROLE_Authority

            *reinterpret_cast<float*>(p + 0x288) = origDmg;
            *reinterpret_cast<float*>(p + 0x28C) = origDmgRad;
            *reinterpret_cast<void**>(p + 0x298) = origDmgType;
            *reinterpret_cast<float*>(p + 0x2B8) = origSupp;
            *reinterpret_cast<float*>(p + 0x2BC) = origSuppRad;

            g_inHowitzerVfx = false;
            const LONG64 n = InterlockedIncrement64(&g_howitzerVfxCalls);
            if (n <= 8 || (n % 20) == 0) {
                LogMsg("AHLLHowitzerShell explosion VFX spawned natively on ListenServer (count=%lld, shell=0x%p)",
                    static_cast<long long>(n), thisShell);
            }
        }
    }
    g_fnOrigActorSetLifeSpan(thisShell, inLifespan);
}

// ---------------------------------------------------------------------------
// VTable Hook #12: UShooterCharacterMovement::SetMovementMode (slot 0x033B4068)
//   Prevents living AI bots from being locked into MOVE_None (0), ensuring
//   native UE4 MOVE_Walking + RVO crowd avoidance + AnimBP locomotion stay live.
// ---------------------------------------------------------------------------
FnSetMoveMode g_fnOrigSetMoveMode = nullptr;

void Hook_USCM_SetMovementMode(void* thisMove, uint8_t newMode, uint8_t newCustom) {
    if (!g_matchLeavingFreeze && newMode == 0 && HLLAI::ShouldBlockMoveNone(thisMove, newMode)) {
        newMode = 1; // Redirect MOVE_None -> MOVE_Walking for living AI bots
        newCustom = 0;
    }
    g_fnOrigSetMoveMode(thisMove, newMode, newCustom);
}

// ---------------------------------------------------------------------------
// VTable Hooks #18 & #19: UShooterCharacterMovement::GetMaxSpeed / GetMaxAcceleration
//   Scales human-only ground movement speeds (Walk, Run, Sprint, Crouch, Prone, ADS)
//   uniformly by solo.ini PlayerSpeed (50%..300%, default 100%) on ListenServer.
//   Never touches AI bots; survives respawn, stance changes, and vehicle entry/exit.
// ---------------------------------------------------------------------------
FnFloat1 g_fnOrigUSCMGetMaxSpeed = nullptr;
FnFloat1 g_fnOrigUSCMGetMaxAccel = nullptr;

bool IsHumanShooterMoveComp(void* thisMove) {
    if (!thisMove || !g_fnBotStaticClass) return false;
    void* shooterChar = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisMove) + 0x658);
    if (!shooterChar || reinterpret_cast<uintptr_t>(shooterChar) < 0x10000ULL) return false;
    if (g_fnGetNetMode && g_fnGetNetMode(shooterChar) != 2) return false; // Offline ListenServer only
    void* botCls = g_fnBotStaticClass();
    if (!botCls || IsA_Fast(shooterChar, botCls)) return false;
    return true;
}

bool IsZombieBotMoveComp(void* thisMove) {
    const uint8_t zTeam = HLLAI::GetConfig().zombieTeam;
    if ((zTeam != 1u && zTeam != 2u) || !thisMove || !g_fnBotStaticClass || !g_fnPSStaticClass) return false;
    void* shooterChar = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisMove) + 0x658);
    if (!shooterChar || reinterpret_cast<uintptr_t>(shooterChar) < 0x10000ULL) return false;
    if (g_fnGetNetMode && g_fnGetNetMode(shooterChar) != 2) return false; // ListenServer only
    void* botCls = g_fnBotStaticClass();
    if (!botCls || !IsA_Fast(shooterChar, botCls)) return false;
    void* ps = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(shooterChar) + 0x240);
    if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, g_fnPSStaticClass())) return false;
    const uint8_t team = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
    return team == zTeam;
}

float Hook_USCM_GetMaxSpeed(void* thisMove) {
    const float baseSpd = g_fnOrigUSCMGetMaxSpeed ? g_fnOrigUSCMGetMaxSpeed(thisMove) : 0.0f;
    if (baseSpd > 1.0f) {
        const auto& cfg = HLLAI::GetConfig();
        if (std::fabs(cfg.playerSpeedScale - 1.0f) > 0.005f && IsHumanShooterMoveComp(thisMove)) {
            return baseSpd * cfg.playerSpeedScale;
        }
        if (std::fabs(cfg.zombieSpeedScale - 1.0f) > 0.005f && IsZombieBotMoveComp(thisMove)) {
            return baseSpd * std::clamp(cfg.zombieSpeedScale, 0.80f, 2.00f);
        }
    }
    return baseSpd;
}

float Hook_USCM_GetMaxAccel(void* thisMove) {
    const float baseAcc = g_fnOrigUSCMGetMaxAccel ? g_fnOrigUSCMGetMaxAccel(thisMove) : 0.0f;
    if (baseAcc > 1.0f) {
        const auto& cfg = HLLAI::GetConfig();
        if (cfg.playerSpeedScale > 1.005f && IsHumanShooterMoveComp(thisMove)) {
            return baseAcc * cfg.playerSpeedScale;
        }
        if (cfg.zombieSpeedScale > 1.005f && IsZombieBotMoveComp(thisMove)) {
            return baseAcc * std::clamp(cfg.zombieSpeedScale, 0.80f, 2.00f);
        }
    }
    return baseAcc;
}

// ---------------------------------------------------------------------------
// VTable Hook #13: AShooterBot::OnMovementModeChanged (slot 0x033569E0)
//   AShooterBot CDO leaves FallDamageCurve (+0xFB0) null; landing from MOVE_Falling
//   into MOVE_Walking calls FallDamageCurve->GetFloatValue without a null check
//   (EXCEPTION_ACCESS_VIOLATION at 0x000000A8). Guard populates curve or skips fall math.
// ---------------------------------------------------------------------------
FnSetMoveMode g_fnOrigOnMoveModeChanged = nullptr;

void Hook_AShooterBot_OnMovementModeChanged(void* thisPawn, uint8_t prevMode, uint8_t prevCustom) {
    HLLAI::GuardBotOnMovementModeChanged(thisPawn);
    g_fnOrigOnMoveModeChanged(thisPawn, prevMode, prevCustom);
}

// ---------------------------------------------------------------------------
// VTable Hook #14: AHLLDynamicSpawn / AGarrison / AOutpost BeginPlay (0x00A0D080)
//   Directly-spawned System Garrisons and AI Outposts skip DispenserItem::OnConstructionFinished,
//   leaving SpawnLocations (+0x340) empty (causing OnDeployTimerExpired to silently abort) and
//   NextWaveTime (+0x2AC) == 0 (showing '0' on the deploy list and hanging on 'DEPLOYING 0').
//   Routing BeginPlay on ListenServer Authority through AHLLPrePlacedGarrison::BeginPlay (0x00A14470)
//   natively runs FindValidSpawnLocations + SetSpawnLocations + StartNextSpawnWave (5s live cycle).
// ---------------------------------------------------------------------------
void Hook_DynamicSpawn_BeginPlay(void* thisSpawn) {
    if (!thisSpawn) return;
    auto* spBytes = reinterpret_cast<uint8_t*>(thisSpawn);
    if (!g_inDynSpawnBeginPlay && g_fnPrePlacedGarrisonBeginPlay &&
        g_fnGetNetMode(thisSpawn) == 2 && *(spBytes + 0xF0) == 3) {
        g_inDynSpawnBeginPlay = true;
        *reinterpret_cast<float*>(spBytes + 0x29C) = 5.0f; // WaveIntervalSeconds = 5s before wave arming
        g_fnPrePlacedGarrisonBeginPlay(thisSpawn);

        // Guarantee non-empty SpawnLocations (+0x340) & live NextWaveTime (+0x2AC) even on tight terrain
        const int32_t locs = EnsureDynamicSpawnLocations(thisSpawn);
        if (*reinterpret_cast<const float*>(spBytes + 0x2AC) <= 0.1f) {
            void** spVtbl = *reinterpret_cast<void***>(thisSpawn);
            auto fnStartWave = reinterpret_cast<FnVoid1>(spVtbl[0x628 / sizeof(void*)]);
            if (fnStartWave) fnStartWave(thisSpawn);
        }
        g_inDynSpawnBeginPlay = false;

        const LONG64 n = InterlockedIncrement64(&g_dynSpawnInitCalls);
        if (n <= 12 || (n % 25) == 0) {
            LogMsg("DynamicSpawn::BeginPlay native spawn ring & 5s wave initialized (count=%lld, spawn=0x%p, locs=%d, nextWave=%.2f)",
                static_cast<long long>(n), thisSpawn, locs, *reinterpret_cast<const float*>(spBytes + 0x2AC));
        }
        return;
    }
    g_fnOrigDynSpawnBeginPlay(thisSpawn);
}

// ---------------------------------------------------------------------------
// VTable Hook #15: AShooterWeapon_Ballistic::GetAdjustedAim (0x00E58D50, 3 slots)
//   On ListenServer, AShooterWeapon_Ballistic::GetAdjustedAim calls base
//   AShooterWeapon::GetAdjustedAim (0x00E495A0 -> exact ControlRotation.Vector())
//   and then OVERWRITES the result with MyPawn->Mesh_1P (+0x5B8) socket transform.
//   Because bots hide Mesh_1P, its unrendered skeletal pose stays frozen at hip/T-pose,
//   deflecting every bot shot off-target. Bypass Mesh_1P for AShooterBot only!
// ---------------------------------------------------------------------------
void* Hook_BallisticWeapon_GetAdjustedAim(void* thisWeapon, void* outAimDir) {
    if (thisWeapon && outAimDir && g_fnBaseWeaponGetAdjustedAim && g_fnBotStaticClass &&
        g_fnGetNetMode && g_fnGetNetMode(thisWeapon) == 2) {
        void* myPawn = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisWeapon) + 0x3C8);
        void* botClass = g_fnBotStaticClass();
        if (myPawn && botClass && IsA_Fast(myPawn, botClass)) {
            void* res = g_fnBaseWeaponGetAdjustedAim(thisWeapon, outAimDir);
            const LONG64 n = InterlockedIncrement64(&g_botAimFixCalls);
            if (n <= 5 || (n % 500) == 0) {
                const auto* v = reinterpret_cast<const float*>(outAimDir);
                LogMsg("Bot BallisticWeapon::GetAdjustedAim bypassed hidden Mesh_1P (count=%lld, bot=0x%p, dir=(%.2f,%.2f,%.2f))",
                    static_cast<long long>(n), myPawn, v[0], v[1], v[2]);
            }
            return res;
        }
    }
    return g_fnOrigBallisticGetAdjAim(thisWeapon, outAimDir);
}

// ---------------------------------------------------------------------------
// VTable Hook #16: Universal Vehicle, Tank & Artillery Seat Access (FreeRoles)
//   Unlocks officer/commander seat restrictions (+0x7A1), tool-holding seat gates
//   (0x00C21B00), and armor/recon/artillery role checks (+0x650 IsRoleSupported)
//   on single-player ListenServer so ANY role can enter and operate ANY seat.
// ---------------------------------------------------------------------------
void* HandleSeatCanEnter(void* thisSeat, void* outReasonName, void* charPawn, FnSeatCanEnter origFn, uintptr_t callerRetAddr) {
    const int32_t seatNm = (thisSeat && g_fnGetNetMode) ? g_fnGetNetMode(thisSeat) : 0;
    const bool allowSeat = !g_matchLeavingFreeze && thisSeat &&
                           ((seatNm == 2 && g_soloSingleHumanActive) || (seatNm == 3 && g_clientHostSyncValid));
    if (allowSeat) {
        if (g_cfgFreeRoles != 0) {
            *(reinterpret_cast<uint8_t*>(thisSeat) + 0x7A1) = 0;    // Clear officer-only gate
            *(reinterpret_cast<uint8_t*>(thisSeat) + 0x7E1) |= 0x20; // Allow seat entry during match warmup
        }
        // When a human player checks or enters a seat occupied by an AI crew bot:
        // - On ListenServer (seatNm == 2) during actual entry/switch: evict the AI bot via ClearSeatOccupant!
        // - On hover prompts (both ListenServer & NM_Client): temporarily mask CurrentOccupant so the Enter prompt appears.
        void* botClass = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
        if (charPawn && botClass && !IsA_Fast(charPawn, botClass)) {
            auto** occSlot = reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(thisSeat) + 0x7B8);
            void* occ = *occSlot;
            if (occ && occ != charPawn && IsA_Fast(occ, botClass)) {
                const uintptr_t retRva = (callerRetAddr > g_gameBase) ? (callerRetAddr - g_gameBase) : 0;
                const bool isActualEnter = (seatNm == 2) && (
                    (retRva == ResolveRva(kRva_Ret_EnterSeat_CanEnter)) ||
                    (retRva == ResolveRva(kRva_Ret_SwitchSeat_CanEnter)) ||
                    (retRva == ResolveRva(kRva_Ret_EnterSeatActor_CanEnter)));
                if (isActualEnter && g_fnClearSeat) {
                    g_fnClearSeat(thisSeat, nullptr);
                    HLLTank::NotifyCrewBotEvicted(thisSeat, occ);
                    const LONG64 n = InterlockedIncrement64(&g_seatEvictCalls);
                    if (n <= 20 || (n % 20) == 0) {
                        LogMsg("Human took over AI-occupied seat (count=%lld, seat=0x%p, evictedBot=0x%p, retRva=0x%llX)",
                            static_cast<long long>(n), thisSeat, occ, static_cast<unsigned long long>(retRva));
                    }
                    return origFn(thisSeat, outReasonName, charPawn);
                }
                *occSlot = nullptr;
                void* res = origFn(thisSeat, outReasonName, charPawn);
                if (*occSlot == nullptr) *occSlot = occ;
                return res;
            }
        }
    }
    return origFn(thisSeat, outReasonName, charPawn);
}

void* Hook_Seat_CanEnter(void* thisSeat, void* outReasonName, void* charPawn) {
    const uintptr_t retAddr = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    return HandleSeatCanEnter(thisSeat, outReasonName, charPawn, g_fnOrigSeatCanEnter, retAddr);
}

void* Hook_ToolSeat_CanEnter(void* thisSeat, void* outReasonName, void* charPawn) {
    const uintptr_t retAddr = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    const int32_t seatNm = (thisSeat && g_fnGetNetMode) ? g_fnGetNetMode(thisSeat) : 0;
    const bool unlockTool = (g_cfgFreeRoles != 0) &&
                            ((seatNm == 2 && g_soloSingleHumanActive) || (seatNm == 3 && g_clientHostSyncValid));
    FnSeatCanEnter targetFn = unlockTool ? g_fnOrigSeatCanEnter : g_fnOrigToolSeatCanEnter;
    return HandleSeatCanEnter(thisSeat, outReasonName, charPawn, targetFn, retAddr);
}

uint8_t AllowSeatRoleOrCall(void* thisSeat, void* playerState, FnSeatRoleSupported origFn) {
    const int32_t seatNm = (thisSeat && g_fnGetNetMode) ? g_fnGetNetMode(thisSeat) : 0;
    if (thisSeat && playerState && g_cfgFreeRoles != 0 &&
        ((seatNm == 2 && g_soloSingleHumanActive) || (seatNm == 3 && g_clientHostSyncValid))) {
        InterlockedIncrement64(&g_seatUnlockCalls);
        return 1;
    }
    return origFn ? origFn(thisSeat, playerState) : 0;
}

uint8_t Hook_SeatRole_Tank(void* thisSeat, void* ps) { return AllowSeatRoleOrCall(thisSeat, ps, g_fnOrigSeatRoleTank); }
uint8_t Hook_SeatRole_Veh(void* thisSeat, void* ps)  { return AllowSeatRoleOrCall(thisSeat, ps, g_fnOrigSeatRoleVeh);  }
uint8_t Hook_SeatRole_Base(void* thisSeat, void* ps) { return AllowSeatRoleOrCall(thisSeat, ps, g_fnOrigSeatRoleBase); }
uint8_t Hook_SeatRole_AVeh(void* thisSeat, void* ps) { return AllowSeatRoleOrCall(thisSeat, ps, g_fnOrigSeatRoleAVeh); }

// Guards UHLLGoreComponent (+0x10B8) when DismembermentData (+0xB0) == nullptr.
// Prevents the latent vanilla 0x00B94693 / Epic 0x00B95313 (0x00000058) & 0x00B9426E crashes in
// DamageImpulse_Radial/Point on BOTH ListenServer AND NM_Client (replicated bot OnRep_LastHealthDeltaInfo -> OnFatal)
// while preserving full native EnableRagdoll and leaving valid human gore untouched.
void GuardDismembermentComponentPtr(void* dismComp, void* ownerPawn) {
    if (!dismComp) return;
    auto* db = reinterpret_cast<uint8_t*>(dismComp);
    void* dismData = *reinterpret_cast<void**>(db + 0xB0);
    float& minTime = *reinterpret_cast<float*>(db + 0x174);
    if (!dismData) {
        // Block UpdateTrail_Bleeding (+0x158/+0x15C freq <= 0 & +0x188 lastDripTime) and
        // UpdateTrail_Dismemberment (+0x120 positive epsilon -> IsWithinCameraDistance false)
        // in addition to ApplyPoint/ApplyRadial (+0x174 MinTimeBetweenDismemberments).
        *reinterpret_cast<float*>(db + 0x158) = 0.0f;
        *reinterpret_cast<float*>(db + 0x15C) = 0.0f;
        *reinterpret_cast<float*>(db + 0x188) = 1.0e30f;
        *reinterpret_cast<float*>(db + 0x120) = 1.0e-5f;
        if (minTime < 1.0e20f) {
            minTime = 1.0e30f;
            float& lastTime = *reinterpret_cast<float*>(db + 0x18C);
            if (!std::isfinite(lastTime) || lastTime < -1.0f) lastTime = 0.0f;
            const LONG64 n = InterlockedIncrement64(&g_dismemberNullGuards);
            if (n <= 10 || (n % 25) == 0) {
                LogMsg("Guarded null DismembermentData (+0xB0) on owner=0x%p dismComp=0x%p (count=%lld)",
                    ownerPawn, dismComp, static_cast<long long>(n));
            }
        }
    } else if (minTime > 1.0e20f) {
        minTime = 0.15f; // Restore vanilla constructor default (0x3E19999A) once DismembermentData populates
    }
}

void Hook_UHLLGoreComponent_SetBloodTrailState(void* thisComp, uint8_t newState) {
    if (!thisComp) return;
    if (newState != 0u) {
        const auto* db = reinterpret_cast<const uint8_t*>(thisComp);
        if (*reinterpret_cast<void* const*>(db + 0xB0) == nullptr) {
            const LONG64 n = InterlockedIncrement64(&g_bloodTrailNullGuards);
            if (n <= 10 || (n % 50) == 0) {
                LogMsg("Guarded null DismembermentData in SetBloodTrailState (count=%lld, comp=0x%p, state=%u)",
                    static_cast<long long>(n), thisComp, static_cast<unsigned>(newState));
            }
            return;
        }
    }
    if (g_fnOrigSetBloodTrailState) {
        g_fnOrigSetBloodTrailState(thisComp, newState);
    }
}

void GuardBotDismembermentComponent(void* botPawn) {
    if (!botPawn) return;
    auto* pb = reinterpret_cast<uint8_t*>(botPawn);
    void* dismComp = *reinterpret_cast<void**>(pb + 0x10B8);
    GuardDismembermentComponentPtr(dismComp, botPawn);
}

// Runs during RegisterAllComponents() BEFORE any ReceiveBunch / OnRep_LastHealthDeltaInfo / OnFatal / Tick
// on BOTH ListenServer and NM_Client, eliminating the first-replication-bunch crash window on remote LAN clients!
void Hook_UHLLGoreComponent_OnRegister(void* thisComp) {
    if (g_fnOrigGoreOnRegister) {
        g_fnOrigGoreOnRegister(thisComp);
    }
    if (!g_matchLeavingFreeze && thisComp) {
        GuardDismembermentComponentPtr(thisComp, nullptr);
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #17: AShooterBot::Tick (slot 0x03356608 -> 0x00BED030)
//   AShooterCharacter::Tick overwrites Mesh/HeadMesh bEnableUpdateRateOptimizations
//   back to true every frame beyond 50m (0x00BED691). Running PostBotTick AFTER
//   original Tick guarantees smooth 3P animation up to 145m with zero URO freeze.
// ---------------------------------------------------------------------------
void Hook_AShooterBot_Tick(void* thisBot, float deltaSeconds) {
    const int32_t netMode = (thisBot != nullptr && g_fnGetNetMode != nullptr) ? g_fnGetNetMode(thisBot) : 0;
    const bool isListenServer = (netMode == 2);
    if (!g_matchLeavingFreeze && thisBot && (netMode == 2 || netMode == 3)) {
        GuardBotDismembermentComponent(thisBot);
    }
    if (g_fnOrigBotTick) {
        if (isListenServer && g_botTickLocalSitesVerified) {
            ++t_inBotCharacterTick;
            g_fnOrigBotTick(thisBot, deltaSeconds);
            --t_inBotCharacterTick;
        } else {
            g_fnOrigBotTick(thisBot, deltaSeconds);
        }
    }
    if (!g_matchLeavingFreeze && netMode == 3 && thisBot) {
        auto* pb = reinterpret_cast<uint8_t*>(thisBot);
        void* bodyMesh = *reinterpret_cast<void* const*>(pb + 0x280);
        if (bodyMesh && IsSafeUObjectLive(bodyMesh)) {
            auto* bm = reinterpret_cast<uint8_t*>(bodyMesh);
            if (*reinterpret_cast<void* const*>(bm + 0x420) != nullptr) {
                *(bm + 0x598) &= ~0x02u; // Keep 3P animations smooth >50m on NM_Client too
            }
        }
        ObserveBotAssetsForGCPin(thisBot);
        return;
    }
    if (!g_matchLeavingFreeze && isListenServer) {
        auto* pb = reinterpret_cast<uint8_t*>(thisBot);
        const uint8_t hs = *(pb + 0xAB4);
        if (hs == 0u) {
            // Issue #2: Catch non-TakeDamage deaths (LetGo 1->0, bleedout, suicide) & keep GoreMesh on LOD0
            HLLAI::RestoreCorpseMeshForRagdoll(thisBot);
            // P0-2: Catch ALL non-TakeDamage deaths (LetGo 1->0, explosions, bleedout, suicide) on first dead tick!
            const float capSec = HLLSig::GetCorpseLifespanCap(HLLAI::GetConfig().perf.corpseMode);
            if (capSec > 0.0f && g_fnOrigActorSetLifeSpan) {
                const float curLife = *reinterpret_cast<const float*>(pb + kOff_Actor_InitialLifeSpan);
                if (!std::isfinite(curLife) || curLife <= 0.0f || curLife > capSec + 0.5f) {
                    g_fnOrigActorSetLifeSpan(thisBot, capSec);
                    InterlockedIncrement64(&g_corpseFastCleanups);
                }
            }
            return;
        }
        GuardBotDismembermentComponent(thisBot);
        if (hs == 2u) {
            ObserveBotAssetsForGCPin(thisBot);
        }
        HLLAI::PostBotTick(thisBot);
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #18: AShooterBot::TakeDamage (slot 0x03356740 -> 0x00BEC4E0)
//   1. Fixes ListenServer BodyNotifySound bug: AShooterCharacter::TakeDamage
//      (0x00BEC7F8) skips SPC::0x00C0A830 (BodyNotifySound +0x858) whenever
//      victim Role == ROLE_Authority (3), which is ALWAYS true on ListenServer!
//      Calling 0x00C0A830 for non-headshot human hits restores authentic HLL
//      fleshy body-hit feedback while keeping metallic HeadshotNotifySound clean.
//   2. Reports enemy infantry hits/kills to HLLTank for accurate HE hit confirmation
//      and Armor Balance Director combat scoring, and logs exact weapon damage data.
//   3. Guards null DismembermentData (+0xB0) on AShooterBot before Orig_TakeDamage
//      so fatal radial/point damage never crashes at 0x00B94693 (0x00000058).
// ---------------------------------------------------------------------------
float Hook_AShooterBot_TakeDamage(void* victim, float damageAmount, void* damageEvent,
                                  void* eventInstigator, void* damageCauser) {
    if (!victim || !g_fnOrigCharTakeDamage) return 0.0f;
    GuardBotDismembermentComponent(victim);
    auto* vb = reinterpret_cast<uint8_t*>(victim);
    const float hpBefore   = *reinterpret_cast<const float*>(vb + 0xAA4);
    const uint8_t hsBefore = *(vb + 0xAB4);
    const uint8_t canDmg   = *(vb + 0x59);
    const float applied = g_fnOrigCharTakeDamage(victim, damageAmount, damageEvent, eventInstigator, damageCauser);

    const bool isListenServer = (g_fnGetNetMode && g_fnGetNetMode(victim) == 2);
    // Issue #2: Restore corpse/GoreMesh LOD0 & anim refresh IMMEDIATELY on frame 0 (covers both lethal hits AND corpse hits!)
    if (isListenServer && *(vb + 0xAB4) == 0u) {
        HLLAI::RestoreCorpseMeshForRagdoll(victim);
    }

    // P0-2: Strictly respect PerfCorpse setting (no activeBotCount>50 gate, no hardcoded 3.0f, Vanilla=0 untouched!)
    const float capSec = HLLSig::GetCorpseLifespanCap(HLLAI::GetConfig().perf.corpseMode);
    if (capSec > 0.0f && isListenServer && hsBefore != 0 &&
        *(vb + 0xAB4) == 0 && g_fnOrigActorSetLifeSpan) {
        g_fnOrigActorSetLifeSpan(victim, capSec);
        InterlockedIncrement64(&g_corpseFastCleanups);
    }

    if (!g_matchLeavingFreeze && isListenServer && applied > 0.0f && hsBefore != 0) {
        const float hpAfter   = *reinterpret_cast<const float*>(vb + 0xAA4);
        const uint8_t hsAfter = *(vb + 0xAB4);

        // Notify tank engine of infantry damage/kill for HE hit detection & 150s combat score
        void* ps = *reinterpret_cast<void**>(vb + 0x240);
        void* psCls = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
        if (ps && psCls && IsA_Fast(ps, psCls)) {
            const uint8_t victimTeam = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
            void* root = *reinterpret_cast<void**>(vb + 0x130);
            if (root) {
                const float* vpos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(root) + 0x1D0);
                if (std::isfinite(vpos[0]) && std::isfinite(vpos[1]) && std::isfinite(vpos[2])) {
                    HLLTank::NotifyInfantryDamaged(victimTeam, vpos, hsAfter != 2);
                }
            }
        }

        // Play native HLL BodyNotifySound (+0x858) when local human hits an AShooterBot
        if (g_cfgHitSound != 0 && g_fnSPCPlayBodyNotify && eventInstigator &&
            eventInstigator != *reinterpret_cast<void**>(vb + 0x258) &&
            (canDmg & 0x80u) != 0 &&
            g_fnSPCStaticClass && IsA_Fast(eventInstigator, g_fnSPCStaticClass())) {
            void* seat = *reinterpret_cast<void**>(vb + 0x1058);
            const bool seatBlocks = (seat != nullptr) && ((*(reinterpret_cast<const uint8_t*>(seat) + 0x7E3) & 1u) != 0);
            if (!seatBlocks) {
                uint8_t hitZone = 0; // 0=torso, 1=head, 2=limb
                if (damageEvent && g_fnCharGetHitZone) {
                    void** evtVt = *reinterpret_cast<void***>(damageEvent);
                    auto fnTypeId  = reinterpret_cast<FnInt1>(evtVt[0x08 / sizeof(void*)]);
                    auto fnBestHit = reinterpret_cast<FnDmgEventBestHit>(evtVt[0x18 / sizeof(void*)]);
                    const int32_t evtType = fnTypeId ? fnTypeId(damageEvent) : 0;
                    if ((evtType == 1 || evtType == 2) && fnBestHit) {
                        alignas(8) uint8_t hitBuf[0x88] = {};
                        *reinterpret_cast<float*>(hitBuf + 0x08) = 1.0f; // FHitResult::Time = 1.0f
                        float impDir[3] = {};
                        fnBestHit(damageEvent, victim, damageCauser, hitBuf, impDir);
                        const uint64_t boneName = *reinterpret_cast<const uint64_t*>(hitBuf + 0x78);
                        hitZone = g_fnCharGetHitZone(victim, boneName);
                    }
                }
                if (hitZone != 1) {
                    g_fnSPCPlayBodyNotify(eventInstigator, victim);
                }
                const LONG64 n = InterlockedIncrement64(&g_bodyHitSoundCalls);
                if (n <= 30 || (n % 20) == 0) {
                    LogMsg("Human->Bot hit feedback (count=%lld, zone=%u, rawDmg=%.1f, applied=%.1f, hp=%.1f->%.1f, hs=%u->%u)",
                        static_cast<long long>(n), static_cast<unsigned>(hitZone),
                        damageAmount, applied, hpBefore, hpAfter,
                        static_cast<unsigned>(hsBefore), static_cast<unsigned>(hsAfter));
                }
            }
        }
    }
    return applied;
}

// ---------------------------------------------------------------------------
// VTable Hook #19: Bug 3 Root-Cause Fix — Distant Tank & Wheeled Vehicle 2D Audio
//   On ListenServer, AShooterBot::IsLocallyControlled (0x02767E20) returns true ->
//   IVehicleInterface::IsLocalPlayerInside (0x00A82D80) returns true even when only AI bots
//   crew a distant tank -> ABaseTank::UpdateAudioVolumes (0x00DEBA50) blasts 2D interior
//   cockpit audio at 1.0 and mutes all 3D exterior audio to 0.0 every single frame!
//   Wrapping ABaseTank::Tick & ABaseWheeledVehicle::Tick (plus subclasses) in
//   ScopedSuppressBotLocalCtrl makes AShooterBot::IsLocallyControlled return false strictly
//   inside vehicle audio/tick contexts while leaving human AShooterCharacter 100% native!
// ---------------------------------------------------------------------------
uint8_t Hook_AShooterBot_IsLocallyControlled(void* thisBot) {
    if (g_suppressBotLocalCtrl > 0) {
        InterlockedIncrement64(&g_botLocalCtrlSuppressed);
        return 0;
    }
    if (g_gameBase != 0 && (g_botAudioLocalSitesVerified || (t_inBotCharacterTick > 0 && g_botTickLocalSitesVerified))) {
        const uintptr_t retAddr = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
        if (retAddr >= g_gameBase && retAddr < g_gameBase + g_gameImageSize) {
            const uintptr_t retRva = retAddr - g_gameBase;
            // R21: Pure Vanilla 3P Bot Audio — register bot pawns & bot weapons as NotLocalPlayer in
            // LocallyControlledActorCache (0x144246550) so USoundNodeLocalPlayer selects the native 3P
            // DistanceCrossFade branch. AShooterWeapon::OnEquip (0x00E4F8AD) runs OUTSIDE Tick!
            // Human player is AShooterCharacter (separate VTable), so human 1P audio stays 100% native.
            if (g_botAudioLocalSitesVerified &&
                (retRva == ResolveRva(kRva_Ret_WeapEquip_LocalAudio) || retRva == ResolveRva(kRva_Ret_CharTick_LocalAudio))) {
                InterlockedIncrement64(&g_botAudioCache3PForced);
                InterlockedIncrement64(&g_botLocalCtrlSuppressed);
                return 0;
            }
            // P1-4: Surgical return-address suppression inside AShooterCharacter::Tick & 0x00BEE6D0 for
            // binary-verified pure local-player HUD/camera branches (including 0x00BF1E30 17-way HUD interact loop,
            // suppression post-process, and head-bob) while keeping weapon/ADS/fire branches 100% untouched!
            if (t_inBotCharacterTick > 0 && g_botTickLocalSitesVerified &&
                (retRva == ResolveRva(kRva_Ret_CharTick_LocalSpc) ||
                 retRva == ResolveRva(kRva_Ret_CharTick_LocalPC)  ||
                 retRva == ResolveRva(kRva_Ret_CharTick_LocalHud) ||
                 retRva == ResolveRva(kRva_Ret_CharTick_LocalPP)  ||
                 retRva == ResolveRva(kRva_Ret_CharTick_LocalBob))) {
                InterlockedIncrement64(&g_botLocalCtrlSuppressed);
                return 0;
            }
        }
    }
    // Item 4 root fix: seated AI bots on ListenServer MUST never report IsLocallyControlled()==true.
    // Human player is AShooterCharacter on a separate VTable, so human audio stays 100% native.
    if (thisBot && g_fnGetNetMode && g_fnGetNetMode(thisBot) == 2) {
        void* seat = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(thisBot) + 0x1058);
        if (seat != nullptr) {
            InterlockedIncrement64(&g_botLocalCtrlSuppressed);
            return 0;
        }
    }
    return g_fnOrigBotIsLocallyCtrl ? g_fnOrigBotIsLocallyCtrl(thisBot) : 0;
}

// ---------------------------------------------------------------------------
// Reqs 3, 4b, 5 Helpers: Local Human Vehicle Check, Garrison Bomb/Tank Damage
// Policy, and Player Tank/SPG/Recon Cannon Ammo Modes
// ---------------------------------------------------------------------------
bool IsHumanShooterPawn(void* pawn) {
    if (!pawn || !IsSafeUObjectLive(pawn) || !g_fnShooterCharStaticClass) return false;
    void* chrCls = g_fnShooterCharStaticClass();
    if (!chrCls || !IsA_Fast(pawn, chrCls)) return false;
    void* botCls = g_fnBotStaticClass ? g_fnBotStaticClass() : nullptr;
    if (botCls && IsA_Fast(pawn, botCls)) return false;
    return true;
}

void* ResolveLocalHumanPawnLive() {
    if (IsHumanShooterPawn(g_localHumanPawn)) return g_localHumanPawn;
    if (!g_activeMapGS || !IsSafeUObjectLive(g_activeMapGS) || !g_fnPSStaticClass || !g_fnSPCStaticClass) {
        return nullptr;
    }
    const auto* gs = reinterpret_cast<const uint8_t*>(g_activeMapGS);
    void* const* roster = *reinterpret_cast<void* const* const*>(gs + 0x238);
    const int32_t count = *reinterpret_cast<const int32_t*>(gs + 0x240);
    if (!IsValidAlignedPtr(roster) || count <= 0 || count > 16384) return nullptr;
    void* psCls  = g_fnPSStaticClass();
    void* spcCls = g_fnSPCStaticClass();
    for (int32_t i = 0; i < count; ++i) {
        void* ps = roster[i];
        if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, psCls)) continue;
        const auto* psb = reinterpret_cast<const uint8_t*>(ps);
        if ((*(psb + 0x22A) & 0x08u) != 0u) continue;
        void* pc = *reinterpret_cast<void* const*>(psb + 0xE0);
        if (!pc || !IsSafeUObjectLive(pc) || !IsA_Fast(pc, spcCls)) continue;
        void* pawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pc) + 0x250);
        if (IsHumanShooterPawn(pawn)) {
            g_localHumanPawn = pawn;
            return pawn;
        }
    }
    return nullptr;
}

bool IsLocalHumanInsideVehicle(void* veh) {
    if (!veh || !IsSafeUObjectLive(veh)) return false;
    // Check ALL live human players (Host + remote LAN/PvE clients) so host's PlayerTankGod & TankAmmo
    // apply uniformly to every human player inside a vehicle.
    if (g_activeMapGS && IsSafeUObjectLive(g_activeMapGS) && g_fnPSStaticClass && g_fnSPCStaticClass) {
        const auto* gs = reinterpret_cast<const uint8_t*>(g_activeMapGS);
        void* const* roster = *reinterpret_cast<void* const* const*>(gs + 0x238);
        const int32_t count = *reinterpret_cast<const int32_t*>(gs + 0x240);
        if (IsValidAlignedPtr(roster) && count > 0 && count <= 16384) {
            void* psCls  = g_fnPSStaticClass();
            void* spcCls = g_fnSPCStaticClass();
            for (int32_t i = 0; i < count; ++i) {
                void* ps = roster[i];
                if (!ps || !IsSafeUObjectLive(ps) || !IsA_Fast(ps, psCls)) continue;
                const auto* psb = reinterpret_cast<const uint8_t*>(ps);
                if ((*(psb + 0x22A) & 0x08u) != 0u) continue; // Skip bots
                void* pc = *reinterpret_cast<void* const*>(psb + 0xE0);
                if (!pc || !IsSafeUObjectLive(pc) || !IsA_Fast(pc, spcCls)) continue;
                void* pawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pc) + 0x250);
                if (!IsHumanShooterPawn(pawn)) continue;
                void* seat = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(pawn) + 0x1058);
                if (seat && IsSafeUObjectLive(seat) &&
                    *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(seat) + 0x948) == veh) {
                    return true;
                }
            }
        }
    }
    void* hp = ResolveLocalHumanPawnLive();
    if (!hp) return false;
    void* seat = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(hp) + 0x1058);
    if (!seat || !IsSafeUObjectLive(seat)) return false;
    void* ownerVeh = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(seat) + 0x948);
    return ownerVeh == veh;
}

bool IsPlayerTankCannonWeapon(void* weap) {
    if (!weap || !IsSafeUObjectLive(weap)) return false;
    void* projCls = g_fnArmourWeapProjStaticClass       ? g_fnArmourWeapProjStaticClass()       : nullptr;
    void* howCls  = g_fnArmourWeapMountedHowStaticClass ? g_fnArmourWeapMountedHowStaticClass() : nullptr;
    if (projCls && IsA_Fast(weap, projCls)) return true;
    if (howCls  && IsA_Fast(weap, howCls))  return true;
    return false;
}

bool IsWeaponControlledByLocalHuman(void* weap) {
    if (!weap || !IsSafeUObjectLive(weap)) return false;
    void* seat = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weap) + 0xE0);
    if (!seat || !IsSafeUObjectLive(seat)) return false;
    void* occ = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(seat) + 0x7B8);
    if (IsHumanShooterPawn(occ)) return true;
    void* veh = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(seat) + 0x948);
    return IsLocalHumanInsideVehicle(veh);
}

void TopUpPlayerTankWeaponAmmo(void* weap, int mode) {
    const int m = HLLAI::NormalizeTankAmmoMode(mode);
    if (m == 0 || !weap || !IsSafeUObjectLive(weap)) return;
    auto* wb = reinterpret_cast<uint8_t*>(weap);
    const auto& counts = *reinterpret_cast<const RawTArray16*>(wb + 0x280);
    if (!counts.data || !IsValidAlignedPtr(counts.data) ||
        counts.num <= 0 || counts.num > 8 || counts.num > counts.max) {
        return;
    }
    auto* arr = reinterpret_cast<int32_t*>(counts.data);
    const uint8_t curAmmo = *(wb + 0x278);
    for (int32_t i = 0; i < counts.num; ++i) {
        const uint64_t key = (reinterpret_cast<uintptr_t>(weap) << 4) | static_cast<uint64_t>(i & 0xF);
        int32_t& maxSeen = g_playerTankAmmoMaxSeen[key];
        if (arr[i] > maxSeen) maxSeen = arr[i];
        if (maxSeen <= 0 && static_cast<uint8_t>(i) != curAmmo) continue;
        const int32_t desired = HLLAI::ComputeTankReserveTarget(m, arr[i], maxSeen);
        if (arr[i] < desired) {
            arr[i] = desired;
        }
    }
}

void FinishPlayerTankReloadIfMode2(void* weap, int mode) {
    if (HLLAI::NormalizeTankAmmoMode(mode) != 2 || !weap || !IsSafeUObjectLive(weap)) return;
    auto* wb = reinterpret_cast<uint8_t*>(weap);
    TopUpPlayerTankWeaponAmmo(weap, 2);

    bool updated = false;
    if ((*(wb + 0x27A) & 1u) != 0u) {
        if (g_fnAmmoMgrFinishLoad) g_fnAmmoMgrFinishLoad(wb + 0x260);
        if (g_fnArmourWeapOnLoadDone) g_fnArmourWeapOnLoadDone(weap, 0);
        updated = true;
    } else if (*(wb + 0x279) == 0u && (*(wb + 0x27A) & 3u) == 0u) {
        uint8_t clipSize = 1u;
        const auto& cfgs = *reinterpret_cast<const RawTArray16*>(wb + 0x268);
        const uint8_t curAmmo = *(wb + 0x278);
        if (cfgs.data && IsValidAlignedPtr(cfgs.data) && curAmmo < static_cast<uint8_t>(cfgs.num) && cfgs.num <= 16) {
            const uint8_t c = *(reinterpret_cast<const uint8_t*>(cfgs.data) + static_cast<size_t>(curAmmo) * 0xB0 + 0x02);
            if (c > 0u) clipSize = c;
        }
        *(wb + 0x279) = clipSize;
        updated = true;
    }
    if (updated) {
        void** vt = *reinterpret_cast<void***>(weap);
        if (IsValidAlignedPtr(vt)) {
            auto fnForceNet = reinterpret_cast<FnVoid1>(vt[0x5E8 / sizeof(void*)]);
            if (fnForceNet) fnForceNet(weap);
        }
    }
}

void MaintainPlayerTankSeatWeapons(void* seat, int mode) {
    if (!seat || !IsSafeUObjectLive(seat)) return;
    const auto& weaps = *reinterpret_cast<const RawTArray16*>(reinterpret_cast<const uint8_t*>(seat) + 0x990);
    if (!weaps.data || !IsValidAlignedPtr(weaps.data) || weaps.num <= 0 || weaps.num > 16 || weaps.num > weaps.max) {
        return;
    }
    void* const* arr = reinterpret_cast<void* const*>(weaps.data);
    for (int32_t i = 0; i < weaps.num; ++i) {
        void* w = arr[i];
        if (!IsPlayerTankCannonWeapon(w)) continue;
        TopUpPlayerTankWeaponAmmo(w, mode);
        if (mode == 2) FinishPlayerTankReloadIfMode2(w, 2);
    }
}

void MaintainPlayerTankAmmoOnTick(void* veh, bool isBaseTank) {
    const int mode = HLLAI::NormalizeTankAmmoMode(g_cfgTankAmmo);
    if (mode == 0 || !veh || !IsLocalHumanInsideVehicle(veh)) return;
    void* hp = ResolveLocalHumanPawnLive();
    void* humanSeat = (hp && IsSafeUObjectLive(hp))
        ? *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(hp) + 0x1058)
        : nullptr;
    if (humanSeat) MaintainPlayerTankSeatWeapons(humanSeat, mode);
    if (isBaseTank) {
        void* gunnerSeat = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(veh) + 0x470);
        if (gunnerSeat && gunnerSeat != humanSeat) {
            MaintainPlayerTankSeatWeapons(gunnerSeat, mode);
        }
    }
}

uint8_t HandlePlayerTankFireWeapon(void* thisWeap, FnBool1 origFn) {
    if (!origFn) return 0;
    const int mode = HLLAI::NormalizeTankAmmoMode(g_cfgTankAmmo);
    if (mode == 0 || !thisWeap || !g_fnGetNetMode || g_fnGetNetMode(thisWeap) != 2 ||
        !IsWeaponControlledByLocalHuman(thisWeap)) {
        return origFn(thisWeap);
    }
    auto* wb = reinterpret_cast<uint8_t*>(thisWeap);
    TopUpPlayerTankWeaponAmmo(thisWeap, mode);

    const uint8_t prevLoaded = *(wb + 0x279);
    bool bumpedLoaded = false;
    if (mode == 2) {
        const uint8_t preLoaded = HLLAI::ComputeNoReloadPreFireLoaded(mode, prevLoaded);
        if (preLoaded != prevLoaded) {
            *(wb + 0x279) = preLoaded;
            bumpedLoaded = true;
        }
    }

    const uint8_t fired = origFn(thisWeap);

    if (bumpedLoaded) {
        if (!fired) {
            *(wb + 0x279) = prevLoaded;
        } else {
            if (*(wb + 0x279) > prevLoaded) *(wb + 0x279) = prevLoaded;
            InterlockedIncrement64(&g_playerTankAmmoNoReloadShots);
        }
    }
    TopUpPlayerTankWeaponAmmo(thisWeap, mode);
    return fired;
}

uint8_t Hook_ArmourWeapProj_FireWeapon(void* thisWeap) {
    return HandlePlayerTankFireWeapon(thisWeap, g_fnOrigArmourWeapProjFire);
}

uint8_t Hook_ArmourWeapMountedHow_FireWeapon(void* thisWeap) {
    return HandlePlayerTankFireWeapon(thisWeap, g_fnOrigArmourWeapMountedHowFire);
}

bool IsBombingOrTankShellDamage(void* damageEvent, void* damageCauser,
                                char* outDmgTypeName, size_t dtCap,
                                char* outCauserName, size_t cCap) {
    if (outDmgTypeName && dtCap > 0) outDmgTypeName[0] = '\0';
    if (outCauserName && cCap > 0) outCauserName[0] = '\0';

    void* dmgTypeCls = (damageEvent && IsValidAlignedPtr(damageEvent))
        ? *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(damageEvent) + 0x08)
        : nullptr;
    if (dmgTypeCls && IsSafeUObjectLive(dmgTypeCls) && outDmgTypeName && dtCap > 0) {
        ReadUObjectNameSafe(dmgTypeCls, outDmgTypeName, dtCap);
    }

    char causerClsName[96] = {};
    if (damageCauser && IsSafeUObjectLive(damageCauser)) {
        if (outCauserName && cCap > 0) ReadUObjectNameSafe(damageCauser, outCauserName, cCap);
        void* cCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(damageCauser) + 0x10);
        if (cCls && IsSafeUObjectLive(cCls)) ReadUObjectNameSafe(cCls, causerClsName, sizeof(causerClsName));
    }

    if ((outDmgTypeName && StrContainsCI_Local(outDmgTypeName, "smoke")) ||
        (outCauserName && StrContainsCI_Local(outCauserName, "smoke")) ||
        StrContainsCI_Local(causerClsName, "smoke")) {
        return false;
    }

    auto isTankOrStrikeClass = [&](void* obj) -> bool {
        if (!obj || !IsSafeUObjectLive(obj)) return false;
        void* howShellCls = g_fnHowitzerShellStaticClass        ? g_fnHowitzerShellStaticClass()        : nullptr;
        void* spgProjCls  = g_fnSpgProjStaticClass              ? g_fnSpgProjStaticClass()              : nullptr;
        void* tankCls     = g_fnBaseTankStaticClass             ? g_fnBaseTankStaticClass()             : nullptr;
        void* reconCls    = g_fnBaseReconStaticClass            ? g_fnBaseReconStaticClass()            : nullptr;
        void* weapProjCls = g_fnArmourWeapProjStaticClass       ? g_fnArmourWeapProjStaticClass()       : nullptr;
        void* weapHowCls  = g_fnArmourWeapMountedHowStaticClass ? g_fnArmourWeapMountedHowStaticClass() : nullptr;
        void* bombDropCls = g_fnDropBombingRunStaticClass       ? g_fnDropBombingRunStaticClass()       : nullptr;
        void* diveCls     = g_fnDiveBomberStaticClass           ? g_fnDiveBomberStaticClass()           : nullptr;
        void* projStrCls  = g_fnProjStrikeStaticClass           ? g_fnProjStrikeStaticClass()           : nullptr;
        return (howShellCls && IsA_Fast(obj, howShellCls)) ||
               (spgProjCls  && IsA_Fast(obj, spgProjCls))  ||
               (tankCls     && IsA_Fast(obj, tankCls))     ||
               (reconCls    && IsA_Fast(obj, reconCls))    ||
               (weapProjCls && IsA_Fast(obj, weapProjCls)) ||
               (weapHowCls  && IsA_Fast(obj, weapHowCls))  ||
               (bombDropCls && IsA_Fast(obj, bombDropCls)) ||
               (diveCls     && IsA_Fast(obj, diveCls))     ||
               (projStrCls  && IsA_Fast(obj, projStrCls));
    };

    bool ownerIsInfantry = false;
    if (damageCauser && IsSafeUObjectLive(damageCauser)) {
        if (isTankOrStrikeClass(damageCauser)) return true;
        void* owner = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(damageCauser) + 0xE0);
        if (owner && IsSafeUObjectLive(owner)) {
            if (isTankOrStrikeClass(owner)) return true;
            void* chrCls = g_fnShooterCharStaticClass ? g_fnShooterCharStaticClass() : nullptr;
            if (chrCls && IsA_Fast(owner, chrCls)) ownerIsInfantry = true;
        }
    }

    if (!ownerIsInfantry) {
        if ((outDmgTypeName && HLLAI::IsBombingOrTankDamageToken(outDmgTypeName)) ||
            HLLAI::IsBombingOrTankDamageToken(causerClsName) ||
            (outCauserName && HLLAI::IsBombingOrTankDamageToken(outCauserName))) {
            return true;
        }
    }
    return false;
}

bool IsGarrisonDefendingStrongpoint(void* thisSpawn, uint8_t* outGrTeam = nullptr) {
    if (outGrTeam) *outGrTeam = 0u;
    if (!thisSpawn || !IsSafeUObjectLive(thisSpawn)) return false;
    const auto* spBytes = reinterpret_cast<const uint8_t*>(thisSpawn);
    // Verified via AGarrison::IHLLTeamInterface::GetTeam (0x006F2A10): [this+0x220]+0x88 = +0x2A8
    const uint8_t grTeam = *(spBytes + 0x2A8);
    if (outGrTeam) *outGrTeam = grTeam;
    if (grTeam != 1u && grTeam != 2u) return false;

    void* rootComp = *reinterpret_cast<void* const*>(spBytes + 0x130);
    if (!IsSafeUObjectLive(rootComp)) return false;
    const float* grPos = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(rootComp) + 0x1D0);
    if (!std::isfinite(grPos[0]) || !std::isfinite(grPos[1])) return false;

    void** spVtbl = *reinterpret_cast<void***>(thisSpawn);
    auto fnGetWorld = IsValidAlignedPtr(spVtbl) ? reinterpret_cast<FnPtr1>(spVtbl[0x150 / sizeof(void*)]) : nullptr;
    void* world = fnGetWorld ? fnGetWorld(thisSpawn) : nullptr;
    void* gs = IsSafeUObjectLive(world)
        ? *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(world) + 0x130) : nullptr;
    if (!IsSafeUObjectLive(gs) || (g_fnGSStaticClass && !IsA_Fast(gs, g_fnGSStaticClass()))) return false;

    const auto* gsBytes = reinterpret_cast<const uint8_t*>(gs);
    uint8_t offAtkTeam = 0u;
    if (*(gsBytes + 0x358) == 3u) { // Offensive
        void* offComp = *reinterpret_cast<void* const*>(gsBytes + 0x3D8);
        if (IsSafeUObjectLive(offComp)) {
            // Verified via UOffensiveGameStateComponent::AttackingTeam (+0xB0, FEnumPropertyParams RVA 0x35495E0)
            const uint8_t atkTeam = *(reinterpret_cast<const uint8_t*>(offComp) + 0xB0);
            if (atkTeam == 1u || atkTeam == 2u) {
                offAtkTeam = atkTeam;
            }
        }
    }

    const uint8_t* sectorsData = *reinterpret_cast<const uint8_t* const*>(gsBytes + 0x368);
    const int32_t  sectorsNum  = *reinterpret_cast<const int32_t*>(gsBytes + 0x370);
    if (!sectorsData || !IsValidAlignedPtr(sectorsData) || sectorsNum <= 0 || sectorsNum > 64) return false;

    HLLAI::SectorStrongpointSnapshot snaps[64];
    int snapCount = 0;
    for (int32_t i = 0; i < sectorsNum && snapCount < 64; ++i) {
        const uint8_t* sec = sectorsData + static_cast<size_t>(i) * kFSectorSize;
        float pos[3] = {};
        if (!GetSectorStrongpointPos(sec, pos)) continue;
        HLLAI::SectorStrongpointSnapshot& sn = snaps[snapCount++];
        sn.inPlay         = (sec[0x80] & 1u) != 0;
        sn.owningTeam     = sec[0x01];
        sn.capturableMask = sec[0x0D];
        sn.posX           = pos[0];
        sn.posY           = pos[1];
        sn.radiusCm       = 5500.0f;
    }
    return HLLAI::IsGarrisonDefendingStrongpointBlackCircle(
        grTeam, grPos[0], grPos[1], offAtkTeam, snaps, snapCount, 1500.0f);
}

float Hook_DynamicSpawn_TakeDamage(void* thisSpawn, float damageAmount, void* damageEvent,
                                   void* eventInstigator, void* damageCauser) {
    if (!g_fnOrigDynSpawnTakeDamage) return 0.0f;
    if (!thisSpawn || !g_fnGetNetMode || g_fnGetNetMode(thisSpawn) != 2) {
        return g_fnOrigDynSpawnTakeDamage(thisSpawn, damageAmount, damageEvent, eventInstigator, damageCauser);
    }

    void* garCls = g_fnGarrisonStaticClass ? g_fnGarrisonStaticClass() : nullptr;
    const bool isGarrison = (garCls != nullptr && IsSafeUObjectLive(thisSpawn) && IsA_Fast(thisSpawn, garCls));
    if (!isGarrison) {
        return g_fnOrigDynSpawnTakeDamage(thisSpawn, damageAmount, damageEvent, eventInstigator, damageCauser);
    }

    char dtName[96] = {};
    char causerName[96] = {};
    const bool isBombOrTank = IsBombingOrTankShellDamage(damageEvent, damageCauser, dtName, sizeof(dtName), causerName, sizeof(causerName));
    auto* spBytes = reinterpret_cast<uint8_t*>(thisSpawn);
    const uint8_t curDft = *(spBytes + 0x2B5);
    uint8_t grTeam = 0u;
    const bool isDefSpGr = isBombOrTank ? IsGarrisonDefendingStrongpoint(thisSpawn, &grTeam) : true;
    const HLLAI::GarrisonDamageAction act = HLLAI::EvaluateGarrisonDamagePolicy(
        g_cfgAllowBombTankDestroyGR != 0, isGarrison, isBombOrTank, curDft, isDefSpGr);

    if (act == HLLAI::GarrisonDamageAction::Block) {
        const LONG64 n = InterlockedIncrement64(&g_grBombTankBlocks);
        if (n <= 12 || (n % 20) == 0) {
            LogMsg("GRDamagePolicy: BLOCKED bomb/tank damage (dmg=%.1f dft=%u defSpGr=%d team=%u dt=%s causer=%s blocks=%lld)",
                damageAmount, static_cast<unsigned>(curDft), isDefSpGr ? 1 : 0, static_cast<unsigned>(grTeam),
                dtName[0] ? dtName : "?", causerName[0] ? causerName : "?",
                static_cast<long long>(n));
        }
        return 0.0f;
    }

    if (act == HLLAI::GarrisonDamageAction::AllowOverrideToDft3) {
        // Temporarily set DamageFilterType (+0x2B5) = 3 (DFT_Garrison) and ensure DamageTypeCDO->EnemyMask (+0xF0)
        // includes bit 3 so bombing runs, precision strikes, artillery, tank shells, and SPG shells deal authentic
        // enemy damage strictly to defending strongpoint (black-circle) GRs while keeping friendly-fire rules intact!
        *(spBytes + 0x2B5) = 3u;

        void* dmgTypeCdo = nullptr;
        uint64_t origEnemyMask = 0;
        bool patchedEnemyMask = false;
        void* dmgTypeCls = (damageEvent && IsValidAlignedPtr(damageEvent))
            ? *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(damageEvent) + 0x08)
            : nullptr;
        if (dmgTypeCls && IsSafeUObjectLive(dmgTypeCls)) {
            void* cdo = GetClassCDO(dmgTypeCls);
            void* sdtCls = g_fnShooterDmgTypeStaticClass ? g_fnShooterDmgTypeStaticClass() : nullptr;
            if (cdo && IsSafeUObjectLive(cdo) && (!sdtCls || IsA_Fast(cdo, sdtCls))) {
                auto* maskPtr = reinterpret_cast<uint64_t*>(reinterpret_cast<uint8_t*>(cdo) + 0xF0);
                origEnemyMask = *maskPtr;
                if ((origEnemyMask & (1ULL << 3)) == 0ULL) {
                    *maskPtr = origEnemyMask | (1ULL << 3);
                    dmgTypeCdo = cdo;
                    patchedEnemyMask = true;
                }
            }
        }

        const float applied = g_fnOrigDynSpawnTakeDamage(thisSpawn, damageAmount, damageEvent, eventInstigator, damageCauser);

        if (patchedEnemyMask && dmgTypeCdo) {
            *reinterpret_cast<uint64_t*>(reinterpret_cast<uint8_t*>(dmgTypeCdo) + 0xF0) = origEnemyMask;
        }
        if (IsValidAlignedPtr(spBytes)) {
            *(spBytes + 0x2B5) = curDft;
        }
        const LONG64 n = InterlockedIncrement64(&g_grBombTankAllows);
        if (n <= 12 || (n % 20) == 0) {
            LogMsg("GRDamagePolicy: ALLOWED bomb/tank damage (dmg=%.1f applied=%.1f origDft=%u defSpGr=%d team=%u maskPatch=%d dt=%s causer=%s allows=%lld)",
                damageAmount, applied, static_cast<unsigned>(curDft), isDefSpGr ? 1 : 0, static_cast<unsigned>(grTeam),
                patchedEnemyMask ? 1 : 0, dtName[0] ? dtName : "?", causerName[0] ? causerName : "?",
                static_cast<long long>(n));
        }
        return applied;
    }

    return g_fnOrigDynSpawnTakeDamage(thisSpawn, damageAmount, damageEvent, eventInstigator, damageCauser);
}

float Hook_BaseTank_TakeDamage(void* thisTank, float damageAmount, void* damageEvent,
                               void* eventInstigator, void* damageCauser) {
    if (!g_fnOrigBaseTankTakeDamage) return 0.0f;
    if (thisTank && g_fnGetNetMode && g_fnGetNetMode(thisTank) == 2) {
        if (HLLAI::ShouldNullifyPlayerTankDamage(
                g_cfgPlayerTankGod != 0, true, IsLocalHumanInsideVehicle(thisTank))) {
            const LONG64 n = InterlockedIncrement64(&g_playerTankGodBlocks);
            if (n <= 8 || (n % 25) == 0) {
                LogMsg("PlayerTankGod: nullified %.1f damage to human-occupied tank 0x%p (blocks=%lld)",
                    damageAmount, thisTank, static_cast<long long>(n));
            }
            return 0.0f;
        }
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        return g_fnOrigBaseTankTakeDamage(thisTank, damageAmount, damageEvent, eventInstigator, damageCauser);
    }
    return g_fnOrigBaseTankTakeDamage(thisTank, damageAmount, damageEvent, eventInstigator, damageCauser);
}

float Hook_BaseWheeledVehicle_TakeDamage(void* thisVeh, float damageAmount, void* damageEvent,
                                         void* eventInstigator, void* damageCauser) {
    if (!g_fnOrigBaseWheeledTakeDamage) return 0.0f;
    if (thisVeh && g_fnGetNetMode && g_fnGetNetMode(thisVeh) == 2) {
        void* reconCls = g_fnBaseReconStaticClass ? g_fnBaseReconStaticClass() : nullptr;
        const bool isRecon = (reconCls != nullptr && IsSafeUObjectLive(thisVeh) && IsA_Fast(thisVeh, reconCls));
        if (HLLAI::ShouldNullifyPlayerTankDamage(
                g_cfgPlayerTankGod != 0, isRecon, IsLocalHumanInsideVehicle(thisVeh))) {
            const LONG64 n = InterlockedIncrement64(&g_playerTankGodBlocks);
            if (n <= 8 || (n % 25) == 0) {
                LogMsg("PlayerTankGod: nullified %.1f damage to human-occupied recon vehicle 0x%p (blocks=%lld)",
                    damageAmount, thisVeh, static_cast<long long>(n));
            }
            return 0.0f;
        }
    }
    return g_fnOrigBaseWheeledTakeDamage(thisVeh, damageAmount, damageEvent, eventInstigator, damageCauser);
}

void Hook_AShooterBot_SetLifeSpan(void* thisBot, float inLifespan) {
    if (!g_fnOrigActorSetLifeSpan) return;
    const float capSec = HLLSig::GetCorpseLifespanCap(HLLAI::GetConfig().perf.corpseMode);
    if (capSec > 0.0f && thisBot && g_fnGetNetMode && g_fnGetNetMode(thisBot) == 2 &&
        *(reinterpret_cast<const uint8_t*>(thisBot) + 0xAB4) != 2 &&
        inLifespan >= 0.5f && inLifespan > capSec && inLifespan <= 30.0f) {
        inLifespan = capSec;
        InterlockedIncrement64(&g_corpseFastCleanups);
    }
    g_fnOrigActorSetLifeSpan(thisBot, inLifespan);
}

// R22 Item 2: 1-second vehicle engine ignition clamp across ALL drivable vehicles on ListenServer.
//   Clamps EngineWarmupDuration (+0x348 on ABaseTank/ASelfPropelledArtillery, +0x2F0 on ABaseVehicle/
//   halftrack/recon/truck/jeep) to 1.0s without touching EngineShutdownDuration or sound fade-in.
inline void ClampVehicleEngineWarmup(void* veh, uintptr_t warmupOff, const char* familyTag) {
    if (!veh) return;
    float& warmup = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(veh) + warmupOff);
    if (!std::isfinite(warmup) || warmup > kVehEngineIgnitionCapSec + 0.001f) {
        const float prev = warmup;
        warmup = kVehEngineIgnitionCapSec;
        const LONG64 n = InterlockedIncrement64(&g_vehIgnitionClamps);
        if (n <= 16 || (n % 25) == 0) {
            char clsName[96] = {};
            void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(veh) + 0x10);
            if (IsSafeUObjectLive(cls)) ReadUObjectNameSafe(cls, clsName, sizeof(clsName));
            LogMsg("VehicleIgnition[%s]: clamped EngineWarmupDuration %.2fs -> %.2fs (count=%lld, cls=%s, veh=0x%p)",
                familyTag, prev, warmup, static_cast<long long>(n),
                clsName[0] ? clsName : "?", veh);
        }
    }
}

void HandleVehicleBeginPlayClamp(void* veh, FnVoid1 origFn, uintptr_t warmupOff, const char* familyTag) {
    const bool isListen = (veh != nullptr && g_fnGetNetMode && g_fnGetNetMode(veh) == 2);
    if (isListen) ClampVehicleEngineWarmup(veh, warmupOff, familyTag);
    if (origFn) origFn(veh);
    if (isListen) ClampVehicleEngineWarmup(veh, warmupOff, familyTag);
}

void Hook_BaseTank_BeginPlay(void* thisTank)    { HandleVehicleBeginPlayClamp(thisTank, g_fnOrigBaseTankBeginPlay,    kOff_BaseTank_EngineWarmup,    "Tank"); }
void Hook_BaseVehicle_BeginPlay(void* thisVeh)  { HandleVehicleBeginPlayClamp(thisVeh,  g_fnOrigBaseVehicleBeginPlay, kOff_BaseVehicle_EngineWarmup, "Vehicle"); }
void Hook_WheeledSub1_BeginPlay(void* thisVeh)  { HandleVehicleBeginPlayClamp(thisVeh,  g_fnOrigWheeledSub1BeginPlay, kOff_BaseVehicle_EngineWarmup, "Wheeled1"); }
void Hook_WheeledSub2_BeginPlay(void* thisVeh)  { HandleVehicleBeginPlayClamp(thisVeh,  g_fnOrigWheeledSub2BeginPlay, kOff_BaseVehicle_EngineWarmup, "Wheeled2"); }
void Hook_Halftrack_BeginPlay(void* thisVeh)    { HandleVehicleBeginPlayClamp(thisVeh,  g_fnOrigHalftrackBeginPlay,   kOff_BaseVehicle_EngineWarmup, "Halftrack"); }

void Hook_BaseTank_Tick(void* thisTank, float deltaSeconds) {
    if (!g_fnOrigBaseTankTick) return;
    if (thisTank && g_fnGetNetMode && g_fnGetNetMode(thisTank) == 2) {
        ClampVehicleEngineWarmup(thisTank, kOff_BaseTank_EngineWarmup, "Tank");
        MaintainPlayerTankAmmoOnTick(thisTank, true);
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigBaseTankTick(thisTank, deltaSeconds);
        return;
    }
    g_fnOrigBaseTankTick(thisTank, deltaSeconds);
}

void Hook_SPG_Tick(void* thisTank, float deltaSeconds) {
    if (!g_fnOrigSPGTick) return;
    if (thisTank && g_fnGetNetMode && g_fnGetNetMode(thisTank) == 2) {
        ClampVehicleEngineWarmup(thisTank, kOff_BaseTank_EngineWarmup, "SPG");
        MaintainPlayerTankAmmoOnTick(thisTank, true);
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigSPGTick(thisTank, deltaSeconds);
        return;
    }
    g_fnOrigSPGTick(thisTank, deltaSeconds);
}

void Hook_BaseWheeledVehicle_Tick(void* thisVeh, float deltaSeconds) {
    if (!g_fnOrigBaseWheeledTick) return;
    if (thisVeh && g_fnGetNetMode && g_fnGetNetMode(thisVeh) == 2) {
        ClampVehicleEngineWarmup(thisVeh, kOff_BaseVehicle_EngineWarmup, "Vehicle");
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigBaseWheeledTick(thisVeh, deltaSeconds);
        return;
    }
    g_fnOrigBaseWheeledTick(thisVeh, deltaSeconds);
}

void Hook_WheeledSub1_Tick(void* thisVeh, float deltaSeconds) {
    if (!g_fnOrigWheeledSub1Tick) return;
    if (thisVeh && g_fnGetNetMode && g_fnGetNetMode(thisVeh) == 2) {
        ClampVehicleEngineWarmup(thisVeh, kOff_BaseVehicle_EngineWarmup, "Wheeled1");
        MaintainPlayerTankAmmoOnTick(thisVeh, false);
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigWheeledSub1Tick(thisVeh, deltaSeconds);
        return;
    }
    g_fnOrigWheeledSub1Tick(thisVeh, deltaSeconds);
}

void Hook_WheeledSub2_Tick(void* thisVeh, float deltaSeconds) {
    if (!g_fnOrigWheeledSub2Tick) return;
    if (thisVeh && g_fnGetNetMode && g_fnGetNetMode(thisVeh) == 2) {
        ClampVehicleEngineWarmup(thisVeh, kOff_BaseVehicle_EngineWarmup, "Wheeled2");
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigWheeledSub2Tick(thisVeh, deltaSeconds);
        return;
    }
    g_fnOrigWheeledSub2Tick(thisVeh, deltaSeconds);
}

void Hook_Halftrack_Tick(void* thisVeh, float deltaSeconds) {
    if (!g_fnOrigHalftrackTick) return;
    if (thisVeh && g_fnGetNetMode && g_fnGetNetMode(thisVeh) == 2) {
        ClampVehicleEngineWarmup(thisVeh, kOff_BaseVehicle_EngineWarmup, "Halftrack");
        HLLBotFix::ScopedSuppressBotLocalCtrl guard;
        g_fnOrigHalftrackTick(thisVeh, deltaSeconds);
        return;
    }
    g_fnOrigHalftrackTick(thisVeh, deltaSeconds);
}

// VTable Hook #21: AShooterGameMode::FinishMatch (0x00B33D00, all 10 GameMode VTable +0x980 slots)
//   Root-cause fix for the vanilla HLL ESC -> Leave Server -> MainMenu crash (0x00B63892 reading 0x000007C0):
//   0x00B33D00 loops over World->ControllerList (+0x1B8, TArray<FWeakObjectPtr>) and invokes
//   Cast<AShooterPlayerState>(Ctrl->PlayerState)->0x00B63880() and ->StatsComponent->0x00BBA5F0()
//   without null checks. Filtering ControllerList to verified live controllers (human PlayerControllers
//   only on Leave/matchResult==0, or controllers with live AShooterPlayerState + StatsComponent on
//   real match end) and immediately invoking EnterLeaveMatchFreeze on Leave prevents the crash 100%
//   even if Lua pre-teardown has not executed yet.
void Hook_GameMode_FinishMatch(void* thisGM, uint8_t matchResult, const void* reason) {
    if (!thisGM || !g_fnOrigGMFinishMatch) return;
    if (!g_fnGetNetMode || g_fnGetNetMode(thisGM) != 2) {
        g_fnOrigGMFinishMatch(thisGM, matchResult, reason);
        return;
    }

    auto* gmBytes = reinterpret_cast<uint8_t*>(thisGM);
    void** gmVtbl = *reinterpret_cast<void***>(thisGM);
    void* world = nullptr;
    if (IsValidAlignedPtr(gmVtbl)) {
        auto fnGetWorld = reinterpret_cast<FnPtr1>(gmVtbl[0x150 / sizeof(void*)]);
        if (fnGetWorld) world = fnGetWorld(thisGM);
    }
    void* gs = *reinterpret_cast<void**>(gmBytes + 0x280);
    if (!gs && IsSafeUObjectLive(world)) {
        gs = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x130);
    }

    const bool isLeaving = (matchResult == 0) || PollLeavingMatchFlag(true);
    if (isLeaving) {
        EnterLeaveMatchFreeze(gs, world, "GameMode::FinishMatch(Leave)");
    }

    struct RawWeakPtrArray {
        uint64_t* Data;
        int32_t   Num;
        int32_t   Max;
    };

    RawWeakPtrArray* ctrlArr = nullptr;
    uint64_t* savedData = nullptr;
    int32_t   origNum   = 0;
    int32_t   safeNum   = 0;
    std::vector<uint64_t> savedCtrls;

    if (IsSafeUObjectLive(world) && g_fnWeakPtrGet) {
        ctrlArr = reinterpret_cast<RawWeakPtrArray*>(reinterpret_cast<uint8_t*>(world) + 0x1B8);
        if (ctrlArr->Data && ctrlArr->Num > 0 && ctrlArr->Num <= 2048 && ctrlArr->Num <= ctrlArr->Max) {
            savedData = ctrlArr->Data;
            origNum   = ctrlArr->Num;
            savedCtrls.assign(ctrlArr->Data, ctrlArr->Data + origNum);

            void* psCls  = g_fnPSStaticClass ? g_fnPSStaticClass() : nullptr;
            void* spcCls = g_fnSPCStaticClass ? g_fnSPCStaticClass() : nullptr;

            std::vector<uint64_t> safeCtrls;
            safeCtrls.reserve(static_cast<size_t>(origNum));
            for (int32_t i = 0; i < origNum; ++i) {
                uint64_t w = savedCtrls[static_cast<size_t>(i)];
                void* ctrl = g_fnWeakPtrGet(&w);
                if (!ctrl || !IsSafeUObjectLive(ctrl)) continue;
                if (isLeaving && spcCls && !IsA_Fast(ctrl, spcCls)) continue;
                void* ps = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ctrl) + 0x228);
                if (!ps || !IsSafeUObjectLive(ps)) continue;
                if (psCls && !IsA_Fast(ps, psCls)) continue;
                void* stats = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ps) + 0x448);
                if (!stats || !IsSafeUObjectLive(stats)) continue;
                safeCtrls.push_back(w);
            }

            safeNum = static_cast<int32_t>(safeCtrls.size());
            if (safeNum > 0) {
                std::memcpy(ctrlArr->Data, safeCtrls.data(), static_cast<size_t>(safeNum) * sizeof(uint64_t));
            }
            ctrlArr->Num = safeNum;
            LogMsg("[LEAVE] GameMode::FinishMatch guarded (result=%u, isLeaving=%d, controllers %d -> %d safe, skipped=%d)",
                static_cast<unsigned>(matchResult), isLeaving ? 1 : 0, origNum, safeNum, origNum - safeNum);
        }
    }

    g_fnOrigGMFinishMatch(thisGM, matchResult, reason);

    if (ctrlArr && savedData && origNum > 0 &&
        ctrlArr->Data == savedData && ctrlArr->Num == safeNum && origNum <= ctrlArr->Max) {
        std::memcpy(ctrlArr->Data, savedCtrls.data(), static_cast<size_t>(origNum) * sizeof(uint64_t));
        ctrlArr->Num = origNum;
    }

    // P0-1: Synchronously destroy any remaining AShooterAIController instances on match leave so zero leak!
    if (isLeaving && IsSafeUObjectLive(world)) {
        DestroyRemainingAiControllers(world, "FinishMatch(Leave)");
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #22: GameMode::DefaultTimer (+0x920 across 9 active GameMode vtables)
//   In vanilla HLL, AShooterGameMode::DefaultTimer (0x00B31090) early-returns at 0x00B31150
//   whenever GetNetMode() == NM_ListenServer (2), freezing RemainingTime (+0x31C) forever!
//   By calling orig(thisGM) first on ListenServer:
//     - Offensive (0x00A8FEA0) runs exact native Overtime tick (0x00A8F6E0), then base early-returns.
//     - MultiObj (0x00A7E230) / Conquest (0x00A7CFD0) run subclass pre/post logic, while base early-returns.
//   Then SoloDefaultTimerBody(thisGM) runs the vanilla decrement, warning music (OnRep_RemainingTime),
//   50% mid-match resource drop (omitting IdleKick/HighPingKick!), win/loss DetermineMatchWinner (+0x978),
//   and safe WaitingPostMatch 3-stage progression (holding at 1s instead of unsafe TravelToNextMap).
// ---------------------------------------------------------------------------
void SoloDefaultTimerBody(void* thisGM) {
    if (g_matchLeavingFreeze || !g_soloSingleHumanActive || !IsSafeUObjectLive(thisGM) || g_gameBase == 0) return;

    auto* gmBytes = reinterpret_cast<uint8_t*>(thisGM);
    void* gs = *reinterpret_cast<void**>(gmBytes + 0x280);
    if (!gs || !IsSafeUObjectLive(gs) || !g_fnGSStaticClass || !IsA_Fast(gs, g_fnGSStaticClass())) return;

    // Mirror 0x00B310D8..0x00B31125 PendingKill check via GUObjectArray
    if (g_guobjectArrayVerified) {
        const int32_t gsIdx = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(gs) + 0x0C);
        RawUObjectItem* item = GetUObjectItemSafe(gsIdx);
        if (!item || ((item->Flags >> 29) & 1L) != 0L) return;
    }

    auto* gsBytes = reinterpret_cast<uint8_t*>(gs);
    int32_t& remTime = *reinterpret_cast<int32_t*>(gsBytes + 0x31C);
    if (remTime <= 0 || *(gsBytes + 0x320) != 0u) return;

    const uint64_t matchState       = *reinterpret_cast<const uint64_t*>(gmBytes + 0x2C0);
    const uint64_t msWaitingToStart = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_MatchState_WaitingToStart));
    const uint64_t msInProgress     = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_MatchState_InProgress));
    const uint64_t msWaitingPost    = *reinterpret_cast<const uint64_t*>(g_gameBase + ResolveRva(kRva_MatchState_WaitingPostMatch));

    // Hazard A guard: hold safely at 1s in WaitingPostMatch Stage 3 — NEVER call 0x00B40290 (TravelToNextMap)!
    if (matchState == msWaitingPost && remTime <= 1) {
        remTime = 1;
        return;
    }

    --remTime;
    InterlockedIncrement64(&g_defaultTimerTicks);
    if (g_fnGSOnRepRemainingTime) {
        g_fnGSOnRepRemainingTime(gs);
    }

    void** gmVtbl = *reinterpret_cast<void***>(thisGM);
    if (!IsValidAlignedPtr(gmVtbl)) return;

    if (remTime <= 0) {
        if (matchState == msInProgress) {
            InterlockedIncrement64(&g_defaultTimerMatchEnds);
            LogMsg("DefaultTimer: RemainingTime reached 0 in InProgress -> invoking DetermineMatchWinner (gm=0x%p, gs=0x%p)",
                   thisGM, gs);
            auto fnDetermineWinner = reinterpret_cast<FnVoid1>(gmVtbl[0x978 / sizeof(void*)]);
            if (fnDetermineWinner) fnDetermineWinner(thisGM);
        } else if (matchState == msWaitingToStart) {
            LogMsg("DefaultTimer: RemainingTime reached 0 in WaitingToStart -> invoking StartMatch (gm=0x%p)", thisGM);
            auto fnStartMatch = reinterpret_cast<FnVoid1>(gmVtbl[0x820 / sizeof(void*)]);
            if (fnStartMatch) fnStartMatch(thisGM);
        }
        return;
    }

    if (matchState == msInProgress) {
        // Hazard B guard: intentionally skip CheckIdleKick (0x00B37940) & CheckHighPingKick (0x00B37670)!
        // Run vanilla 50% mid-match +100 Munitions/Manpower/Fuel drop (0x00B31219..0x00B312F5).
        if (g_fnGSCheckMidMatchDrop && g_fnGSCheckMidMatchDrop(gs) != 0 && *(gsBytes + 0x2C9) == 0u) {
            auto fnGetRoundTime = reinterpret_cast<FnInt1>(gmVtbl[0x970 / sizeof(void*)]);
            const int32_t roundTime = fnGetRoundTime ? fnGetRoundTime(thisGM) : 0;
            if (roundTime > 0 && static_cast<float>(remTime) < static_cast<float>(roundTime) * 0.5f) {
                *(gsBytes + 0x2C9) = 1u;
                if (g_fnGSAddMunitions && g_fnGSAddManpower && g_fnGSAddFuel) {
                    g_fnGSAddMunitions(gs, 2, 100, 0, 1);
                    g_fnGSAddManpower(gs, 2, 100, 0, 1);
                    g_fnGSAddFuel(gs, 2, 100, 0, 1);
                    g_fnGSAddMunitions(gs, 1, 100, 0, 1);
                    g_fnGSAddManpower(gs, 1, 100, 0, 1);
                    g_fnGSAddFuel(gs, 1, 100, 0, 1);
                }
                LogMsg("DefaultTimer: triggered vanilla 50%% mid-match +100 resource drop (rem=%ds, round=%ds)",
                       remTime, roundTime);
            }
        }
    } else if (matchState == msWaitingPost) {
        if (g_fnGMTickPostMatchStages) {
            g_fnGMTickPostMatchStages(thisGM);
        }
    }
}

void HandleGameModeDefaultTimer(void* thisGM, FnVoid1 origFn) {
    if (!thisGM) return;
    if (!g_fnGetNetMode || g_fnGetNetMode(thisGM) != 2) {
        if (origFn) origFn(thisGM);
        return;
    }
    if (origFn) origFn(thisGM);
    SoloDefaultTimerBody(thisGM);
}

void Hook_GMDefaultTimer_Base(void* thisGM)     { HandleGameModeDefaultTimer(thisGM, g_fnOrigGMDefaultTimerBase); }
void Hook_GMDefaultTimer_Offensive(void* thisGM){ HandleGameModeDefaultTimer(thisGM, g_fnOrigGMDefaultTimerOff); }
void Hook_GMDefaultTimer_MultiObj(void* thisGM) { HandleGameModeDefaultTimer(thisGM, g_fnOrigGMDefaultTimerMultiObj); }
void Hook_GMDefaultTimer_Conquest(void* thisGM) { HandleGameModeDefaultTimer(thisGM, g_fnOrigGMDefaultTimerConquest); }

// ---------------------------------------------------------------------------
// VTable Hook #23 (Layer 1): UHLLUseContext_MountWeapon::Update (slot 0x034001F0 -> 0x00D1CAF0)
//   Final zero-flicker UI render gate for the ONLY caller of Text.UseContext.DeployWeapon.
//   Allows rendering STRICTLY when curWeap != null, IsTrueMachineGunWeapon(curWeap) (7 bipod MGs
//   + Boys/PTRS AT rifles), curWeap->bSupportMounting (+0x828 bit 0) == 1, AND ctxWeap == curWeap.
//   Otherwise collapses the widget immediately and scrubs all stale pawn mount/lock state.
// ---------------------------------------------------------------------------
void Hook_MountWeaponWidget_Update(void* thisWidget, float deltaTime, const void* useContext) {
    if (!thisWidget || !g_fnOrigMountWeaponWidgetUpdate) return;
    if (g_matchLeavingFreeze || !g_fnWidgetGetOwningPlayerPawn || !g_fnShooterCharStaticClass) {
        g_fnOrigMountWeaponWidgetUpdate(thisWidget, deltaTime, useContext);
        return;
    }

    void* pawn = g_fnWidgetGetOwningPlayerPawn(thisWidget);
    void* chrCls = g_fnShooterCharStaticClass();
    if (!pawn || !IsSafeUObjectLive(pawn) || !chrCls || !IsA_Fast(pawn, chrCls) ||
        !g_fnGetNetMode || g_fnGetNetMode(pawn) != 2) {
        g_fnOrigMountWeaponWidgetUpdate(thisWidget, deltaTime, useContext);
        return;
    }

    auto* pb = reinterpret_cast<uint8_t*>(pawn);
    void* wpnCls = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
    void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
    if (curWeap && (!IsSafeUObjectLive(curWeap) || (wpnCls && !IsA_Fast(curWeap, wpnCls)))) {
        curWeap = nullptr;
    }

    void* ctxWeap = nullptr;
    if (useContext && g_fnWeakPtrGet) {
        ctxWeap = g_fnWeakPtrGet(reinterpret_cast<const uint8_t*>(useContext) + 4);
        if (ctxWeap && !IsSafeUObjectLive(ctxWeap)) ctxWeap = nullptr;
    }

    bool curSupportsMount = false;
    uint8_t curDeployState = 0u;
    if (curWeap) {
        void* wCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(curWeap) + 0x10);
        const int32_t wPropSize = IsSafeUObjectLive(wCls)
            ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(wCls) + 0x58) : 0;
        if (wPropSize > 0x828) {
            curSupportsMount = ((*(reinterpret_cast<const uint8_t*>(curWeap) + 0x828) & 0x01u) != 0u);
        }
        if (wPropSize > 0x7D0) {
            curDeployState = *(reinterpret_cast<const uint8_t*>(curWeap) + 0x7D0);
        }
    }

    if (curWeap != nullptr && IsTrueMachineGunWeapon(curWeap) && curSupportsMount && ctxWeap == curWeap) {
        // Restore thisWidget visibility before orig Update if a prior UI block collapsed the reused ActiveContextWidgets[2] instance
        if (curDeployState == 0u && *(reinterpret_cast<const uint8_t*>(thisWidget) + 0xC3) == 1u) {
            void** wVtbl = *reinterpret_cast<void***>(thisWidget);
            if (IsValidAlignedPtr(wVtbl)) {
                auto fnSetVis = reinterpret_cast<FnWidgetSetVisibility>(wVtbl[0x270 / sizeof(void*)]);
                const uint8_t restoreVis = (g_mountWidgetOrigVis <= 4u && g_mountWidgetOrigVis != 1u && g_mountWidgetOrigVis != 2u)
                    ? g_mountWidgetOrigVis : 4u;
                if (fnSetVis) fnSetVis(thisWidget, restoreVis);
            }
        }
        g_fnOrigMountWeaponWidgetUpdate(thisWidget, deltaTime, useContext);
        return;
    }

    // Capture diagnostics before scrubbing
    void* pawnCls = *reinterpret_cast<void* const*>(pb + 0x10);
    const int32_t pawnPropSize = IsSafeUObjectLive(pawnCls)
        ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pawnCls) + 0x58) : 0;
    const uint8_t rawCanDeploy = (pawnPropSize > 0x9A0) ? *(pb + 0x989) : 0u;
    const uint8_t rawLocked    = (pawnPropSize > 0x9A0) ? (*(pb + 0x988) & 0x01u) : 0u;
    const uint8_t rawUseType   = (pawnPropSize > 0x9A0) ? *(pb + 0x97C) : 0u;
    uint8_t diagDeployState    = curDeployState;
    if (!curWeap && ctxWeap) {
        void* cwCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ctxWeap) + 0x10);
        const int32_t cwPropSize = IsSafeUObjectLive(cwCls)
            ? *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cwCls) + 0x58) : 0;
        if (cwPropSize > 0x7D0) {
            diagDeployState = *(reinterpret_cast<const uint8_t*>(ctxWeap) + 0x7D0);
        }
    }

    // Capture original visible UWidget::Visibility (+0xC3) before collapsing so valid MG/AT-rifle prompts restore cleanly
    const uint8_t curVis = *(reinterpret_cast<const uint8_t*>(thisWidget) + 0xC3);
    if (curVis <= 4u && curVis != 1u && curVis != 2u) {
        g_mountWidgetOrigVis = curVis;
    }

    // Immediately collapse widget via UWidget::SetVisibility(ESlateVisibility::Collapsed == 1)
    void** wVtbl = *reinterpret_cast<void***>(thisWidget);
    if (IsValidAlignedPtr(wVtbl)) {
        auto fnSetVis = reinterpret_cast<FnWidgetSetVisibility>(wVtbl[0x270 / sizeof(void*)]);
        if (fnSetVis) fnSetVis(thisWidget, 1u);
    }

    // Force-clear pawn mount/lock state (and bSupportMounting on non-MG weapon if still set)
    if (curWeap && !IsTrueMachineGunWeapon(curWeap) && curSupportsMount) {
        int cdoClr = 0;
        ClearNonMgWeaponInstanceAndCdo(curWeap, cdoClr);
    }
    ScrubPawnMountState(pawn, false);

    const LONG64 n = InterlockedIncrement64(&g_mountUiBlocks);
    const DWORD nowMs = GetTickCount();
    if (n <= 10 || (nowMs - g_lastMountUiBlockLogMs) >= 2000u) {
        g_lastMountUiBlockLogMs = nowMs;
        char curName[96] = {};
        char ctxName[96] = {};
        if (curWeap) ReadUObjectNameSafe(curWeap, curName, sizeof(curName));
        if (ctxWeap) ReadUObjectNameSafe(ctxWeap, ctxName, sizeof(ctxName));
        LogMsg("[MOUNT][UI-BLOCK] count=%lld curWeap=%s ctxWeap=%s bSupp=%u bCanDeploy=%u bLocked=%u deployState=%u useType=%u",
            static_cast<long long>(n),
            curName[0] ? curName : "null",
            ctxName[0] ? ctxName : "null",
            static_cast<unsigned>(curSupportsMount ? 1 : 0),
            static_cast<unsigned>(rawCanDeploy),
            static_cast<unsigned>(rawLocked),
            static_cast<unsigned>(diagDeployState),
            static_cast<unsigned>(rawUseType));
    }
}

// ---------------------------------------------------------------------------
// VTable Hook #24 (Layer 2): UHLLUseContextContainer::NativeTick (slot 0x03403888 -> 0x00D26D40)
//   Pre-Slate scrub BEFORE UpdateContext (0x00D26DF0) swaps ContainerBox children:
//     1. Scrubs non-MG mount state (Type==3, bCanDeployMountable, SurfValid, bUseContextLocked).
//     2. Closes stale Watch->Binoculars Type==9 (UC_UseDispenserWeapon) leak when CurrentWeapon
//        is not an AShooterWeapon_Dispenser so ContainerBox detaches the stale child immediately.
// ---------------------------------------------------------------------------
void Hook_UseContextContainer_NativeTick(void* thisContainer, const void* myGeometry, float deltaTime) {
    if (!thisContainer || !g_fnOrigUseContextContainerNativeTick) return;
    if (!g_matchLeavingFreeze && g_fnWidgetGetOwningPlayerPawn && g_fnShooterCharStaticClass) {
        void* pawn = g_fnWidgetGetOwningPlayerPawn(thisContainer);
        void* chrCls = g_fnShooterCharStaticClass();
        if (pawn && IsSafeUObjectLive(pawn) && chrCls && IsA_Fast(pawn, chrCls) &&
            g_fnGetNetMode && g_fnGetNetMode(pawn) == 2) {
            auto* pb = reinterpret_cast<uint8_t*>(pawn);
            void* wpnCls = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
            void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
            if (curWeap && (!IsSafeUObjectLive(curWeap) || (wpnCls && !IsA_Fast(curWeap, wpnCls)))) {
                curWeap = nullptr;
            }
            if (!curWeap || !IsTrueMachineGunWeapon(curWeap)) {
                if (ScrubPawnMountState(pawn, false) > 0) {
                    InterlockedIncrement64(&g_mountContainerScrubs);
                }
            }
            if (ScrubStaleDispenserUseContext(pawn, curWeap)) {
                const LONG64 n = InterlockedIncrement64(&g_dispenserCtxScrubs);
                if (n <= 10 || (n % 25) == 0) {
                    char curName[96] = {};
                    if (curWeap) ReadUObjectNameSafe(curWeap, curName, sizeof(curName));
                    LogMsg("[MOUNT][DISP-SCRUB] Cleared stale Type=9 before Slate UpdateContext (count=%lld curWeap=%s)",
                        static_cast<long long>(n), curName[0] ? curName : "null");
                }
            }
        }
    }
    g_fnOrigUseContextContainerNativeTick(thisContainer, myGeometry, deltaTime);
}

// ---------------------------------------------------------------------------
// VTable Hook #25 (Layer 3): AShooterCharacter::Tick (slot 0x033B18B0 -> 0x00BED030)
//   Separate VTable from AShooterBot (0x03356608) -> zero cost on 100 AI bots!
//   Local-human-only fast-path (IsLocallyControlled() && Controller is AShooterPlayerController):
//     - Pre-Tick: scrub non-MG bSupportMounting/CDO + mount state BEFORE UpdateMountableDeploySurface
//       & UpdateUseContext run (blocks [F] mounting on non-MGs and eliminates tick-order race).
//     - Post-Tick: re-scrub any stale Type==3 / mount flags / cross-weapon Type==9 BEFORE Slate runs.
// ---------------------------------------------------------------------------
void Hook_AShooterCharacter_Tick(void* thisChar, float deltaSeconds) {
    if (!g_fnOrigShooterCharTick) return;
    bool isLocalHuman = false;
    if (!g_matchLeavingFreeze && thisChar && IsSafeUObjectLive(thisChar) &&
        g_fnGetNetMode && g_fnGetNetMode(thisChar) == 2 && g_fnSPCStaticClass) {
        auto* pb = reinterpret_cast<uint8_t*>(thisChar);
        void* ctrl = *reinterpret_cast<void* const*>(pb + 0x258);
        void* spcCls = g_fnSPCStaticClass();
        if (ctrl && spcCls && IsSafeUObjectLive(ctrl) && IsA_Fast(ctrl, spcCls)) {
            void** chVtbl = *reinterpret_cast<void***>(thisChar);
            auto fnIsLocalCtrl = IsValidAlignedPtr(chVtbl)
                ? reinterpret_cast<FnBool1>(chVtbl[0x6B0 / sizeof(void*)]) : nullptr;
            if (fnIsLocalCtrl && fnIsLocalCtrl(thisChar) != 0u) {
                isLocalHuman = true;
            }
        }
    }

    auto scrubHumanCharMountAndDisp = [](void* chrPawn) {
        auto* pb = reinterpret_cast<uint8_t*>(chrPawn);
        void* wpnCls = g_fnWeaponStaticClass ? g_fnWeaponStaticClass() : nullptr;
        void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
        if (curWeap && (!IsSafeUObjectLive(curWeap) || (wpnCls && !IsA_Fast(curWeap, wpnCls)))) {
            curWeap = nullptr;
        }
        int cleared = 0;
        if (!curWeap || !IsTrueMachineGunWeapon(curWeap)) {
            if (curWeap) {
                int cdoClr = 0;
                cleared += ClearNonMgWeaponInstanceAndCdo(curWeap, cdoClr) + cdoClr;
            }
            cleared += ScrubPawnMountState(chrPawn, false);
        }
        if (ScrubStaleDispenserUseContext(chrPawn, curWeap)) {
            ++cleared;
            InterlockedIncrement64(&g_dispenserCtxScrubs);
        }
        if (cleared > 0) {
            InterlockedIncrement64(&g_mountCharTickScrubs);
        }
    };

    if (isLocalHuman) {
        PreScrubHumanInventoryNonMgMountable(thisChar);
        scrubHumanCharMountAndDisp(thisChar);
    }

    g_fnOrigShooterCharTick(thisChar, deltaSeconds);

    if (isLocalHuman && !g_matchLeavingFreeze && IsSafeUObjectLive(thisChar)) {
        scrubHumanCharMountAndDisp(thisChar);
    }
}

// ---------------------------------------------------------------------------
// VTable Hooks #24a-c: USkeletalMeshComponent Parallel-Anim / Cosmetic-Swap Guard
//   Prevents NULL+0x200 AV in USkinnedMeshComponent::GetBoneTransform (0x024A1732)
//   during HLLCosmeticCharacter::SetUniformMesh / rapid skeletal mesh swaps.
// ---------------------------------------------------------------------------
thread_local int t_inSkelTransformRepair = 0;

bool IsKnownSkeletalMeshCompVTable(const void* comp) {
    if (!IsValidAlignedPtr(comp) || !g_gameBase) return false;
    const uintptr_t vt = reinterpret_cast<uintptr_t>(*reinterpret_cast<void* const*>(comp));
    for (uintptr_t rva : kRva_VTables_USkelMeshComp) {
        const uintptr_t resolved = ResolveRva(rva);
        if (resolved != 0 && vt == g_gameBase + resolved) return true;
    }
    return false;
}

void Hook_SkelMesh_CompleteParallelAnimEval(void* thisComp, uint8_t bDoPostAnimEvaluation);

void CompletePendingParallelAnimOnSkelComp(void* comp) {
    if (!comp || !IsKnownSkeletalMeshCompVTable(comp) || !g_fnTaskGraphGet || !g_fnTaskGraphWait) return;
    auto* pb = reinterpret_cast<uint8_t*>(comp);
    if (*reinterpret_cast<void* const*>(pb + 0x9D0) != nullptr) {
        void* tg = g_fnTaskGraphGet();
        if (tg) {
            g_fnTaskGraphWait(tg, pb + 0x9D0, 2); // ENamedThreads::GameThread_Local
            Hook_SkelMesh_CompleteParallelAnimEval(comp, 1);
        }
    }
}

void EnsureSkelTransformBuffersValid(void* comp, const char* sourceTag) {
    if (t_inSkelTransformRepair > 0 || g_matchLeavingFreeze || !IsSafeUObjectLive(comp)) return;
    auto* pb = reinterpret_cast<uint8_t*>(comp);
    if ((pb[0x88] & 0x01u) == 0u) return; // Not registered

    void* skelMesh = *reinterpret_cast<void* const*>(pb + 0x420);
    if (!IsSafeUObjectLive(skelMesh)) return;

    // Slave components (valid MasterPoseComponent at +0x428) intentionally keep empty CST buffers.
    void* master = g_fnWeakPtrGet ? g_fnWeakPtrGet(pb + 0x428) : nullptr;
    if (master != nullptr) return;

    const int32_t numBones = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(skelMesh) + 0x1B8);
    if (numBones <= 0 || numBones > 65536) return;

    auto* cst0 = reinterpret_cast<RawTArray16*>(pb + 0x440);
    auto* cst1 = reinterpret_cast<RawTArray16*>(pb + 0x450);
    if (cst0->data != nullptr && cst0->num == numBones &&
        cst1->data != nullptr && cst1->num == numBones) {
        return; // Both double-buffered CST arrays are valid
    }

    struct ScopedRepairGuard {
        ScopedRepairGuard()  { ++t_inSkelTransformRepair; }
        ~ScopedRepairGuard() { --t_inSkelTransformRepair; }
    } repairGuard;

    const bool isSkelComp = IsKnownSkeletalMeshCompVTable(comp);
    bool swappedFromEval = false;

    if (isSkelComp) {
        // Wait for any in-flight parallel anim task before touching CST/AnimEvaluationContext
        if (*reinterpret_cast<void* const*>(pb + 0x9D0) != nullptr && g_fnTaskGraphGet && g_fnTaskGraphWait && g_fnOrigSkelCompleteParallelAnim) {
            void* tg = g_fnTaskGraphGet();
            if (tg) {
                g_fnTaskGraphWait(tg, pb + 0x9D0, 2);
                g_fnOrigSkelCompleteParallelAnim(comp, 1);
            }
        }
        // Re-check after completing task
        if (cst0->data != nullptr && cst0->num == numBones &&
            cst1->data != nullptr && cst1->num == numBones) {
            return;
        }
        // Fast reclaim: if CompleteParallelAnimationEvaluation skipped SwapEvaluationContextWithComponent,
        // swap the orphaned CST buffer back from AnimEvaluationContext.ComponentSpaceTransforms (+0x9F8)
        // when no parallel task (+0x9D0) and no sync anim evaluation (+0x9E0) is active.
        if (*reinterpret_cast<void* const*>(pb + 0x9D0) == nullptr &&
            *reinterpret_cast<void* const*>(pb + 0x9E0) == nullptr) {
            auto* evalCst = reinterpret_cast<RawTArray16*>(pb + 0x9F8);
            if (evalCst->data != nullptr && evalCst->num == numBones) {
                if (cst0->data == nullptr && cst0->num == 0) {
                    std::swap(*cst0, *evalCst);
                    swappedFromEval = true;
                } else if (cst1->data == nullptr && cst1->num == 0) {
                    std::swap(*cst1, *evalCst);
                    swappedFromEval = true;
                }
            }
        }
    }

    bool reallocated = false;
    if ((cst0->data == nullptr || cst0->num != numBones ||
         cst1->data == nullptr || cst1->num != numBones) &&
        g_fnOrigSkelAllocateTransform) {
        int32_t& curRead = *reinterpret_cast<int32_t*>(pb + 0x484);
        const int32_t savedRead = curRead;
        if (savedRead == 0 || savedRead == 1) {
            RawTArray16* curArr = (savedRead == 0) ? cst0 : cst1;
            if (curArr->num == numBones && curArr->data != nullptr) {
                // Force USkinnedMeshComponent::AllocateTransformData (0x02497438) past its
                // CST[CurrentRead].Num() == numBones early-return so BOTH CST[0] and CST[1] allocate cleanly.
                curRead = 1 - savedRead;
            }
        }
        g_fnOrigSkelAllocateTransform(comp);
        curRead = savedRead;
        reallocated = true;
    }

    if (swappedFromEval || reallocated) {
        const LONG64 n = InterlockedIncrement64(&g_skelTransformRepairs);
        if (n <= 10 || (n % 50) == 0) {
            LogMsg("SkelMesh CST double-buffer repaired (count=%lld, src=%s, comp=0x%p, bones=%d, swap=%d, realloc=%d, read=%d, cst0=%p/%d, cst1=%p/%d)",
                   static_cast<long long>(n), sourceTag ? sourceTag : "?", comp, numBones,
                   swappedFromEval ? 1 : 0, reallocated ? 1 : 0,
                   *reinterpret_cast<const int32_t*>(pb + 0x484),
                   cst0->data, cst0->num, cst1->data, cst1->num);
        }
    }
}

void Hook_SkelMesh_CompleteParallelAnimEval(void* thisComp, uint8_t bDoPostAnimEvaluation) {
    const bool hadTask = (thisComp != nullptr) &&
        (*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(thisComp) + 0x9D0) != nullptr);
    g_fnOrigSkelCompleteParallelAnim(thisComp, bDoPostAnimEvaluation);
    if (hadTask && !g_matchLeavingFreeze) {
        EnsureSkelTransformBuffersValid(thisComp, "CompleteParallelAnim");
    }
}

uint8_t Hook_SkelMesh_AllocateTransformData(void* thisComp) {
    const uint8_t ret = g_fnOrigSkelAllocateTransform(thisComp);
    if (ret != 0u && !g_matchLeavingFreeze) {
        EnsureSkelTransformBuffersValid(thisComp, "AllocateTransformData");
    }
    return ret;
}

void Hook_SkelMesh_SetSkeletalMesh(void* thisComp, void* newMesh, uint8_t bReinitPose) {
    if (newMesh != nullptr) {
        if (!IsSafeUObjectLive(newMesh)) return;
        // Binary-verified on Steam (0x249BD4E) & Epic (0x249B0BC):
        // USkinnedMeshComponent::CreateRenderState_Concurrent reads SkeletalMesh->RenderData (+0x58)
        // and passes it directly to FSkeletalMeshRenderData::RequiresCPUSkinning (reads +0x08).
        // Guard against uninitialized/GC-released USkeletalMesh with null or empty LODRenderData!
        void* renderData = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(newMesh) + 0x58);
        if (!IsValidAlignedPtr(renderData)) {
            static volatile LONG64 s_nullRdGuards = 0;
            const LONG64 n = InterlockedIncrement64(&s_nullRdGuards);
            if (n <= 15 || (n % 50) == 0) {
                char nm[96] = {};
                ReadUObjectNameSafe(newMesh, nm, sizeof(nm));
                LogMsg("Guarded SetSkeletalMesh null RenderData (count=%lld, mesh=0x%p name=%s comp=0x%p)",
                       static_cast<long long>(n), newMesh, nm[0] ? nm : "?", thisComp);
            }
            return;
        }
        void* lodData = *reinterpret_cast<void* const*>(renderData);
        const int32_t lodCount = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(renderData) + 0x08);
        if (!IsValidAlignedPtr(lodData) || lodCount <= 0 || lodCount > 16) {
            static volatile LONG64 s_emptyLodGuards = 0;
            const LONG64 n = InterlockedIncrement64(&s_emptyLodGuards);
            if (n <= 15 || (n % 50) == 0) {
                char nm[96] = {};
                ReadUObjectNameSafe(newMesh, nm, sizeof(nm));
                LogMsg("Guarded SetSkeletalMesh empty LODRenderData=%d (count=%lld, mesh=0x%p name=%s comp=0x%p)",
                       lodCount, static_cast<long long>(n), newMesh, nm[0] ? nm : "?", thisComp);
            }
            return;
        }
        if (g_soloSingleHumanActive || g_clientHostSyncValid) {
            PinMatchAssetAgainstGC(newMesh);
        }
    }
    if (!g_matchLeavingFreeze && IsSafeUObjectLive(thisComp)) {
        auto* pb = reinterpret_cast<uint8_t*>(thisComp);
        void* master = g_fnWeakPtrGet ? g_fnWeakPtrGet(pb + 0x428) : nullptr;
        if (master && IsSafeUObjectLive(master)) {
            CompletePendingParallelAnimOnSkelComp(master);
            EnsureSkelTransformBuffersValid(master, "SetSkeletalMesh(MasterPre)");
        }
    }
    g_fnOrigSkelSetSkeletalMesh(thisComp, newMesh, bReinitPose);
    if (!g_matchLeavingFreeze && IsSafeUObjectLive(thisComp)) {
        EnsureSkelTransformBuffersValid(thisComp, "SetSkeletalMesh(SelfPost)");
    }
}

// ---------------------------------------------------------------------------
// Installation
// ---------------------------------------------------------------------------
bool InstallHooks() {
    if (g_installed) return true;

    HMODULE hGame = GetModuleHandleW(L"HLL-Win64-Shipping.exe");
    if (!hGame) hGame = GetModuleHandleW(L"HLLEpicGamesStore-Win64-Shipping.exe");
    if (!hGame) hGame = GetModuleHandleW(nullptr);
    if (!hGame) {
        LogMsg("ERROR: Failed to locate game executable module.");
        return false;
    }

    g_gameBase = reinterpret_cast<uintptr_t>(hGame);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_gameBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        LogMsg("ERROR: Invalid DOS header.");
        return false;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_gameBase + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        LogMsg("ERROR: Invalid NT header.");
        return false;
    }
    g_gameImageSize = nt->OptionalHeader.SizeOfImage;
    g_buildTarget   = HLLBuild::DetectModuleTarget(g_gameBase);
    LogMsg("Target [%s] image base=0x%llX SizeOfImage=0x%llX TimeStamp=0x%08X EP=0x%08X PID=%lu",
        HLLBuild::TargetName(g_buildTarget),
        static_cast<unsigned long long>(g_gameBase),
        static_cast<unsigned long long>(g_gameImageSize),
        static_cast<unsigned>(nt->FileHeader.TimeDateStamp),
        static_cast<unsigned>(nt->OptionalHeader.AddressOfEntryPoint),
        GetCurrentProcessId());
    if (g_buildTarget == HLLBuild::Target::Unknown) {
        LogMsg("ERROR: Unsupported game binary (neither Steam nor Epic profile matched). Refusing to patch.");
        return false;
    }

    // Strict byte verification before touching any VTable
    if (!CheckBytes(kRva_AShooterCharacter_Destroyed, kSig_Destroyed, sizeof(kSig_Destroyed)) ||
        !CheckBytes(kRva_AShooterCharacter_Destroyed_BugBlock, kSig_DestroyedBug, sizeof(kSig_DestroyedBug)) ||
        !CheckBytes(kRva_AShooterAIController_BeginInactive, kSig_BeginInactive, sizeof(kSig_BeginInactive)) ||
        !CheckBytes(kRva_AShooterGameMode_FinishRestartPlayer, kSig_FinishRestart, sizeof(kSig_FinishRestart)) ||
        !CheckBytes(kRva_AShooterGameMode_PreLogin, kSig_GMPreLogin, sizeof(kSig_GMPreLogin)) ||
        !CheckBytes(kRva_AShooterGameState_Tick, kSig_GameStateTick, sizeof(kSig_GameStateTick)) ||
        !CheckBytes(kRva_AShooterGameState_OnRep_Sectors, kSig_OnRepSectors, sizeof(kSig_OnRepSectors)) ||
        !CheckBytes(kRva_UHLLMapStateComp_SpawnSectorData, kSig_SpawnSectorData, sizeof(kSig_SpawnSectorData)) ||
        !CheckBytes(kRva_UHLLMapComponent_BeginPlay, kSig_MapCompBeginPlay, sizeof(kSig_MapCompBeginPlay)) ||
        !CheckBytes(kRva_AShooterCharacter_StaticClass, kSig_ShooterCharStaticClass, sizeof(kSig_ShooterCharStaticClass)) ||
        !CheckBytes(kRva_AShooterGameState_StaticClass, kSig_ShooterGSStaticClass, sizeof(kSig_ShooterGSStaticClass)) ||
        !CheckBytes(kRva_AHLLMapData_Player_StaticClass, kSig_MapDataPlayerStaticClass, sizeof(kSig_MapDataPlayerStaticClass)) ||
        !CheckBytes(kRva_AHLLMapData_Sector_StaticClass, kSig_MapDataSectorStaticClass, sizeof(kSig_MapDataSectorStaticClass)) ||
        !CheckBytes(kRva_AHLLMapData_Vehicle_StaticClass, kSig_MapDataVehicleStaticClass, sizeof(kSig_MapDataVehicleStaticClass)) ||
        !CheckBytes(kRva_UHLLMapIcon_Player_Update, kSig_MapIconPlayerUpdate, sizeof(kSig_MapIconPlayerUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_SeatBase_Update, kSig_MapIconSeatBaseUpdate, sizeof(kSig_MapIconSeatBaseUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_HalfTrack_Update, kSig_MapIconHalfTrackUpdate, sizeof(kSig_MapIconHalfTrackUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_SpawnBase_Update, kSig_MapIconSpawnBaseUpdate, sizeof(kSig_MapIconSpawnBaseUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_Outpost_Update, kSig_MapIconOutpostUpdate, sizeof(kSig_MapIconOutpostUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_MobileSpawn_Update, kSig_MapIconMobileSpawnUpdate, sizeof(kSig_MapIconMobileSpawnUpdate)) ||
        !CheckBytes(kRva_UHLLMapIcon_ForwardPos_Update, kSig_MapIconForwardPosUpdate, sizeof(kSig_MapIconForwardPosUpdate)) ||
        !CheckBytes(kRva_AShooterGameMode_StaticClass, kSig_ShooterGMStaticClass, sizeof(kSig_ShooterGMStaticClass)) ||
        !CheckBytes(kRva_AShooterPlayerState_StaticClass, kSig_ShooterPSStaticClass, sizeof(kSig_ShooterPSStaticClass)) ||
        !CheckBytes(kRva_AHLLDynamicSpawn_StaticClass, kSig_DynamicSpawnStaticClass, sizeof(kSig_DynamicSpawnStaticClass)) ||
        !CheckBytes(kRva_AHLLSpawnPoint_StaticClass, kSig_SpawnPointStaticClass, sizeof(kSig_SpawnPointStaticClass)) ||
        !CheckBytes(kRva_AHLLCommanderAbility_StaticClass, kSig_CommanderAbilityStaticClass, sizeof(kSig_CommanderAbilityStaticClass)) ||
        !CheckBytes(kRva_AHLLPlacementAbility_StaticClass, kSig_PlacementAbilityStaticClass, sizeof(kSig_PlacementAbilityStaticClass)) ||
        !CheckBytes(kRva_AHLLPlaneAbility_StaticClass, kSig_PlaneAbilityStaticClass, sizeof(kSig_PlaneAbilityStaticClass)) ||
        !CheckBytes(kRva_AHLLPlaneDropAbility_StaticClass, kSig_PlaneDropStaticClass, sizeof(kSig_PlaneDropStaticClass)) ||
        !CheckBytes(kRva_AHLLSpawnVehicleAbility_StaticClass, kSig_SpawnVehicleStaticClass, sizeof(kSig_SpawnVehicleStaticClass)) ||
        !CheckBytes(kRva_AShooterWeapon_StaticClass, kSig_ShooterWeaponStaticClass, sizeof(kSig_ShooterWeaponStaticClass)) ||
        !CheckBytes(kRva_SPC_ServerDeployAtSpawn, kSig_ServerDeployAtSpawn, sizeof(kSig_ServerDeployAtSpawn)) ||
        !CheckBytes(kRva_SPC_ServerDeploy, kSig_ServerDeploy, sizeof(kSig_ServerDeploy)) ||
        !CheckBytes(kRva_AHLLPlacementAbility_BeginPlay, kSig_PlacementBeginPlay, sizeof(kSig_PlacementBeginPlay)) ||
        !CheckBytes(kRva_AHLLPlaneAbility_BeginPlay, kSig_PlaneBeginPlay, sizeof(kSig_PlaneBeginPlay)) ||
        !CheckBytes(kRva_AHLLPlaneDropAbility_OnDrop, kSig_PlaneDropOnDrop, sizeof(kSig_PlaneDropOnDrop)) ||
        !CheckBytes(kRva_AActor_Tick, kSig_ActorTick, sizeof(kSig_ActorTick)) ||
        !CheckBytes(kRva_AActor_BeginPlay, kSig_ActorBeginPlay, sizeof(kSig_ActorBeginPlay)) ||
        !CheckBytes(kRva_AActor_SetLifeSpan, kSig_ActorSetLifeSpan, sizeof(kSig_ActorSetLifeSpan)) ||
        !CheckBytes(kRva_AHLLHowitzerShell_BeginPlay, kSig_HowitzerBeginPlay, sizeof(kSig_HowitzerBeginPlay)) ||
        !CheckBytes(kRva_AHLLHowitzerShell_Explode, kSig_HowitzerExplode, sizeof(kSig_HowitzerExplode)) ||
        !CheckBytes(kRva_UCMC_SetMovementMode, kSig_SetMoveMode, sizeof(kSig_SetMoveMode)) ||
        !CheckBytes(kRva_AShooterChar_OnMovementModeChanged, kSig_OnMoveModeChanged, sizeof(kSig_OnMoveModeChanged)) ||
        !CheckBytes(kRva_AHLLDynamicSpawn_BeginPlay, kSig_DynSpawnBeginPlay, sizeof(kSig_DynSpawnBeginPlay)) ||
        !CheckBytes(kRva_AHLLDynamicSpawn_SetSpawnLocs, kSig_DynSpawnSetSpawnLocs, sizeof(kSig_DynSpawnSetSpawnLocs)) ||
        !CheckBytes(kRva_AHLLDynamicSpawn_StartNextSpawnWave, kSig_DynSpawnStartWave, sizeof(kSig_DynSpawnStartWave)) ||
        !CheckBytes(kRva_AHLLPrePlacedGarrison_BeginPlay, kSig_PrePlacedGarrisonBeginPlay, sizeof(kSig_PrePlacedGarrisonBeginPlay)) ||
        !CheckBytes(kRva_AShooterPlayerState_OnPawnRestarted, kSig_PSOnPawnRestarted, sizeof(kSig_PSOnPawnRestarted)) ||
        !CheckBytes(kRva_AShooterGM_RestartPlayerAtTransform, kSig_GMRestartAtTransform, sizeof(kSig_GMRestartAtTransform)) ||
        !CheckBytes(kRva_AController_UnPossess, kSig_ControllerUnPossess, sizeof(kSig_ControllerUnPossess)) ||
        !CheckBytes(kRva_AActor_Destroy, kSig_ActorDestroy, sizeof(kSig_ActorDestroy)) ||
        !CheckBytes(kRva_AShooterBot_StaticClass, kSig_ShooterBotStaticClass, sizeof(kSig_ShooterBotStaticClass)) ||
        !CheckBytes(kRva_AShooterWeapon_GetAdjustedAim, kSig_WeaponGetAdjustedAim, sizeof(kSig_WeaponGetAdjustedAim)) ||
        !CheckBytes(kRva_AShooterWeaponBallistic_GetAdjAim, kSig_BallisticGetAdjustedAim, sizeof(kSig_BallisticGetAdjustedAim)) ||
        !CheckBytes(kRva_AShooterChar_OnRepHealthDelta, kSig_OnRepHealthDelta, sizeof(kSig_OnRepHealthDelta)) ||
        !CheckBytes(kRva_SeatRole_Tank, kSig_SeatRoleTank, sizeof(kSig_SeatRoleTank)) ||
        !CheckBytes(kRva_SeatRole_Veh, kSig_SeatRoleVeh, sizeof(kSig_SeatRoleVeh)) ||
        !CheckBytes(kRva_SeatRole_Base, kSig_SeatRoleBase, sizeof(kSig_SeatRoleBase)) ||
        !CheckBytes(kRva_SeatRole_AVeh, kSig_SeatRoleAVeh, sizeof(kSig_SeatRoleAVeh)) ||
        !CheckBytes(kRva_AShooterCharacter_Tick, kSig_ShooterCharTick, sizeof(kSig_ShooterCharTick)) ||
        !CheckBytes(kRva_AShooterChar_TakeDamage, kSig_ShooterCharTakeDamage, sizeof(kSig_ShooterCharTakeDamage)) ||
        !CheckBytes(kRva_AShooterChar_GetHitZone, kSig_ShooterCharGetHitZone, sizeof(kSig_ShooterCharGetHitZone)) ||
        !CheckBytes(kRva_SPC_PlayBodyNotifySound, kSig_SPCPlayBodyNotifySound, sizeof(kSig_SPCPlayBodyNotifySound)) ||
        !CheckBytes(kRva_FNamePool_GetCheck, kSig_NamePoolGet, sizeof(kSig_NamePoolGet)) ||
        !CheckBytes(kRva_USCM_GetMaxSpeed, kSig_USCMGetMaxSpeed, sizeof(kSig_USCMGetMaxSpeed)) ||
        !CheckBytes(kRva_USCM_GetMaxAcceleration, kSig_USCMGetMaxAccel, sizeof(kSig_USCMGetMaxAccel)) ||
        !CheckBytes(kRva_AHLLDiveBomber_StaticClass, kSig_DiveBomberStaticClass, sizeof(kSig_DiveBomberStaticClass)) ||
        !CheckBytes(kRva_AHLLStrafingRun_StaticClass, kSig_StrafingRunStaticClass, sizeof(kSig_StrafingRunStaticClass)) ||
        !CheckBytes(kRva_AHLLProjStrike_StaticClass, kSig_ProjStrikeStaticClass, sizeof(kSig_ProjStrikeStaticClass)) ||
        !CheckBytes(kRva_AHLLDropBombingRun_StaticClass, kSig_DropBombingRunStaticClass, sizeof(kSig_DropBombingRunStaticClass)) ||
        !CheckBytes(kRva_AHLLCmdAbility_Activate, kSig_CmdAbilityActivate, sizeof(kSig_CmdAbilityActivate)) ||
        !CheckBytes(kRva_AHLLPlaceAbility_SetPos, kSig_PlaceAbilitySetPos, sizeof(kSig_PlaceAbilitySetPos)) ||
        !CheckBytes(kRva_AHLLPlaceAbility_Rotate, kSig_PlaceAbilityRotate, sizeof(kSig_PlaceAbilityRotate)) ||
        !CheckBytes(kRva_AShooterChar_OnDeath_Dismember, kSig_OnDeathDismember, sizeof(kSig_OnDeathDismember)) ||
        !CheckBytes(kRva_DismemberComp_OnDeath, kSig_DismemberOnDeath, sizeof(kSig_DismemberOnDeath)) ||
        !CheckBytes(kRva_DismemberComp_CooldownGate, kSig_DismemberCooldownGate, sizeof(kSig_DismemberCooldownGate)) ||
        !CheckBytes(kRva_DismemberComp_ApplyRadial_Data, kSig_ApplyRadialDismemberData, sizeof(kSig_ApplyRadialDismemberData)) ||
        !CheckBytes(kRva_UHLLGoreComp_OnRegister, kSig_GoreCompOnRegister, sizeof(kSig_GoreCompOnRegister)) ||
        !CheckBytes(kRva_UGameplayStatics_SetGlobalTimeDilation, kSig_SetGlobalTimeDilation, sizeof(kSig_SetGlobalTimeDilation)) ||
        !CheckBytes(kRva_UWorld_GetWorldSettings, kSig_UWorldGetWorldSettings, sizeof(kSig_UWorldGetWorldSettings)) ||
        !CheckBytes(kRva_AGameState_HasMatchEnded, kSig_AGameStateHasMatchEnded, sizeof(kSig_AGameStateHasMatchEnded)) ||
        !CheckBytes(kRva_AShooterBot_IsLocallyControlled, kSig_PawnIsLocallyControlled, sizeof(kSig_PawnIsLocallyControlled)) ||
        !CheckBytes(kRva_ABaseTank_Tick, kSig_BaseTankTick, sizeof(kSig_BaseTankTick)) ||
        !CheckBytes(kRva_ABaseTank_TakeDamage, kSig_BaseTankTakeDamage, sizeof(kSig_BaseTankTakeDamage)) ||
        !CheckBytes(kRva_ABaseWheeledVehicle_Tick, kSig_BaseWheeledVehicleTick, sizeof(kSig_BaseWheeledVehicleTick)) ||
        !CheckBytes(kRva_WheeledSub1_Tick, kSig_WheeledSub1Tick, sizeof(kSig_WheeledSub1Tick)) ||
        !CheckBytes(kRva_WheeledSub2_Tick, kSig_WheeledSub2Tick, sizeof(kSig_WheeledSub2Tick)) ||
        !CheckBytes(kRva_ConsoleManager_SetupSingleton, kSig_ConsoleManagerSetup, sizeof(kSig_ConsoleManagerSetup)) ||
        !CheckBytes(kRva_Prim_SetCastShadow, kSig_PrimSetCastShadow, sizeof(kSig_PrimSetCastShadow)) ||
        !CheckBytes(kRva_Scene_SetVisibility, kSig_SceneSetVisibility, sizeof(kSig_SceneSetVisibility)) ||
        !CheckBytes(kRva_AOffensiveGM_InitSectors, kSig_OffensiveGMInitSectors, sizeof(kSig_OffensiveGMInitSectors)) ||
        !CheckBytes(kRva_AOffensiveGM_CollectDefSectors, kSig_OffensiveGMCollectDefSectors, sizeof(kSig_OffensiveGMCollectDefSectors)) ||
        !CheckBytes(kRva_AWarfareGM_InitSectors, kSig_WarfareGMInitSectors, sizeof(kSig_WarfareGMInitSectors)) ||
        !CheckBytes(kRva_AWarfareGM_ApplyCustomLayout, kSig_WarfareGMApplyCustomLayout, sizeof(kSig_WarfareGMApplyCustomLayout)) ||
        !CheckBytes(kRva_AShooterGM_MaybeReverseLayout, kSig_ShooterGMMaybeReverseLayout, sizeof(kSig_ShooterGMMaybeReverseLayout)) ||
        !CheckBytes(kRva_AShooterGS_CaptureSector, kSig_ShooterGSCaptureSector, sizeof(kSig_ShooterGSCaptureSector)) ||
        !CheckBytes(kRva_AShooterGS_UpdateCapturable, kSig_ShooterGSUpdateCapturable, sizeof(kSig_ShooterGSUpdateCapturable)) ||
        !CheckBytes(kRva_FText_ToString, kSig_FTextToString, sizeof(kSig_FTextToString)) ||
        !CheckBytes(kRva_TArrayFString_Resize, kSig_TArrayFStringResize, sizeof(kSig_TArrayFStringResize)) ||
        !CheckBytes(kRva_TArrayWchar_Resize, kSig_TArrayWcharResize, sizeof(kSig_TArrayWcharResize)) ||
        !CheckBytes(kRva_AShooterGameMode_FinishMatch, kSig_GMFinishMatch, sizeof(kSig_GMFinishMatch)) ||
        !CheckBytes(kRva_WeakObjectPtr_Get, kSig_WeakPtrGet, sizeof(kSig_WeakPtrGet)) ||
        !CheckBytes(kRva_AShooterGM_DefaultTimer, kSig_GMDefaultTimerBase, sizeof(kSig_GMDefaultTimerBase)) ||
        !CheckBytes(kRva_AShooterGM_DefaultTimer_ListenSkip, kSig_GMDefaultTimerListenSkip, sizeof(kSig_GMDefaultTimerListenSkip)) ||
        !CheckBytes(kRva_AOffensiveGM_DefaultTimer, kSig_GMDefaultTimerOff, sizeof(kSig_GMDefaultTimerOff)) ||
        !CheckBytes(kRva_AMultiObjGM_DefaultTimer, kSig_GMDefaultTimerMultiObj, sizeof(kSig_GMDefaultTimerMultiObj)) ||
        !CheckBytes(kRva_AConquestGM_DefaultTimer, kSig_GMDefaultTimerConquest, sizeof(kSig_GMDefaultTimerConquest)) ||
        !CheckBytes(kRva_AShooterGS_OnRep_RemainingTime, kSig_GSOnRepRemainingTime, sizeof(kSig_GSOnRepRemainingTime)) ||
        !CheckBytes(kRva_AShooterGM_TickPostMatchStages, kSig_GMTickPostMatchStages, sizeof(kSig_GMTickPostMatchStages)) ||
        !CheckBytes(kRva_AShooterGS_CheckMidMatchDrop, kSig_GSCheckMidMatchDrop, sizeof(kSig_GSCheckMidMatchDrop)) ||
        !CheckBytes(kRva_AShooterGS_AddMunitions, kSig_GSAddMunitions, sizeof(kSig_GSAddMunitions)) ||
        !CheckBytes(kRva_AShooterGS_AddManpower, kSig_GSAddManpower, sizeof(kSig_GSAddManpower)) ||
        !CheckBytes(kRva_AShooterGS_AddFuel, kSig_GSAddFuel, sizeof(kSig_GSAddFuel)) ||
        !CheckBytes(kRva_UHLLUseContext_MountWeapon_Update, kSig_MountWeaponWidgetUpdate, sizeof(kSig_MountWeaponWidgetUpdate)) ||
        !CheckBytes(kRva_UHLLUseContextContainer_NativeTick, kSig_UseContextContainerNativeTick, sizeof(kSig_UseContextContainerNativeTick)) ||
        !CheckBytes(kRva_UserWidget_GetOwningPlayerPawn, kSig_UserWidgetGetOwningPlayerPawn, sizeof(kSig_UserWidgetGetOwningPlayerPawn)) ||
        !CheckBytes(kRva_Widget_SetVisibility, kSig_WidgetSetVisibility, sizeof(kSig_WidgetSetVisibility)) ||
        !CheckBytes(kRva_AShooterWeapon_Dispenser_StaticClass, kSig_DispenserWeaponStaticClass, sizeof(kSig_DispenserWeaponStaticClass)) ||
        !CheckBytes(kRva_TaskGraph_Get, kSig_TaskGraphGet, sizeof(kSig_TaskGraphGet)) ||
        !CheckBytes(kRva_TaskGraph_WaitUntilTaskCompletes, kSig_TaskGraphWait, sizeof(kSig_TaskGraphWait)) ||
        !CheckBytes(kRva_USkelMeshComp_SetSkeletalMesh, kSig_SkelSetSkeletalMesh, sizeof(kSig_SkelSetSkeletalMesh)) ||
        !CheckBytes(kRva_USkelMeshComp_AllocateTransformData, kSig_SkelAllocateTransform, sizeof(kSig_SkelAllocateTransform)) ||
        !CheckBytes(kRva_USkelMeshComp_CompleteParallelAnim, kSig_SkelCompleteParallelAnim, sizeof(kSig_SkelCompleteParallelAnim)) ||
        !CheckBytes(kRva_ABaseTank_BeginPlay, kSig_BaseTankBeginPlay, sizeof(kSig_BaseTankBeginPlay)) ||
        !CheckBytes(kRva_ABaseTank_GetWarmup, kSig_BaseTankGetWarmup, sizeof(kSig_BaseTankGetWarmup)) ||
        !CheckBytes(kRva_ASPG_Tick, kSig_SPGTick, sizeof(kSig_SPGTick)) ||
        !CheckBytes(kRva_ABaseVehicle_BeginPlay, kSig_BaseVehicleBeginPlay, sizeof(kSig_BaseVehicleBeginPlay)) ||
        !CheckBytes(kRva_ABaseVehicle_GetWarmup, kSig_BaseVehicleGetWarmup, sizeof(kSig_BaseVehicleGetWarmup)) ||
        !CheckBytes(kRva_WheeledSub1_BeginPlay, kSig_WheeledSub1BeginPlay, sizeof(kSig_WheeledSub1BeginPlay)) ||
        !CheckBytes(kRva_WheeledSub2_BeginPlay, kSig_WheeledSub2BeginPlay, sizeof(kSig_WheeledSub2BeginPlay)) ||
        !CheckBytes(kRva_Halftrack_BeginPlay, kSig_HalftrackBeginPlay, sizeof(kSig_HalftrackBeginPlay)) ||
        !CheckBytes(kRva_Halftrack_Tick, kSig_HalftrackTick, sizeof(kSig_HalftrackTick)) ||
        !CheckBytes(kRva_DiveBomber_Tick, kSig_DiveBomberTick, sizeof(kSig_DiveBomberTick)) ||
        !CheckBytes(kRva_DiveBomber_DropBomb, kSig_DiveBomberDropBomb, sizeof(kSig_DiveBomberDropBomb)) ||
        !CheckBytes(kRva_StrafingRun_Tick, kSig_StrafingRunTick, sizeof(kSig_StrafingRunTick)) ||
        !CheckBytes(kRva_StrafingRun_FireBullet, kSig_StrafingRunFireBullet, sizeof(kSig_StrafingRunFireBullet)) ||
        !CheckBytes(kRva_ABaseTank_StaticClass, kSig_ABaseTankStaticClass, sizeof(kSig_ABaseTankStaticClass)) ||
        !CheckBytes(kRva_ABaseReconVehicle_StaticClass, kSig_ABaseReconStaticClass, sizeof(kSig_ABaseReconStaticClass)) ||
        !CheckBytes(kRva_AGarrison_StaticClass, kSig_AGarrisonStaticClass, sizeof(kSig_AGarrisonStaticClass)) ||
        !CheckBytes(kRva_AHLLHowitzerShell_StaticClass, kSig_AHowitzerShellStaticClass, sizeof(kSig_AHowitzerShellStaticClass)) ||
        !CheckBytes(kRva_ASpgProjectile_StaticClass, kSig_ASpgProjStaticClass, sizeof(kSig_ASpgProjStaticClass)) ||
        !CheckBytes(kRva_ArmourWeapProj_StaticClass, kSig_ArmourWeapProjStaticClass, sizeof(kSig_ArmourWeapProjStaticClass)) ||
        !CheckBytes(kRva_ArmourWeapMountedHow_StaticClass, kSig_ArmourWeapMountedHowStaticClass, sizeof(kSig_ArmourWeapMountedHowStaticClass)) ||
        !CheckBytes(kRva_UShooterDamageType_StaticClass, kSig_UShooterDmgTypeStaticClass, sizeof(kSig_UShooterDmgTypeStaticClass)) ||
        !CheckBytes(kRva_ABaseWheeledVehicle_TakeDamage, kSig_WheeledVehTakeDamage, sizeof(kSig_WheeledVehTakeDamage)) ||
        !CheckBytes(kRva_AHLLDynamicSpawn_TakeDamage, kSig_DynSpawnTakeDamage, sizeof(kSig_DynSpawnTakeDamage)) ||
        !CheckBytes(kRva_ArmourWeapProj_FireWeapon, kSig_ArmourWeapProjFire, sizeof(kSig_ArmourWeapProjFire)) ||
        !CheckBytes(kRva_ArmourWeapMountedHow_FireWeapon, kSig_ArmourWeapMountedHowFire, sizeof(kSig_ArmourWeapMountedHowFire)) ||
        !CheckBytes(kRva_AmmoMgr_FinishLoad, kSig_AmmoMgrFinishLoad, sizeof(kSig_AmmoMgrFinishLoad)) ||
        !CheckBytes(kRva_ArmourWeap_OnLoadDone, kSig_ArmourWeapOnLoadDone, sizeof(kSig_ArmourWeapOnLoadDone)) ||
        !CheckBytes(kRva_SPC_ServerSetTeam, kSig_SPCServerSetTeam, sizeof(kSig_SPCServerSetTeam)) ||
        !CheckBytes(kRva_AShooterPS_SetTeam, kSig_PSSetTeam, sizeof(kSig_PSSetTeam)) ||
        !CheckBytes(kRva_UHLLUpgradeData_StaticClass, kSig_UHLLUpgradeDataStaticClass, sizeof(kSig_UHLLUpgradeDataStaticClass)) ||
        !CheckBytes(kRva_AShooterWeapon_Hammer_StaticClass, kSig_HammerWeaponStaticClass, sizeof(kSig_HammerWeaponStaticClass)) ||
        !CheckBytes(kRva_Dispenser_UpdatePlacement, kSig_DispenserUpdatePlacement, sizeof(kSig_DispenserUpdatePlacement)) ||
        !CheckBytes(kRva_Dispenser_ApplyPlacement, kSig_DispenserApplyPlacement, sizeof(kSig_DispenserApplyPlacement)) ||
        !CheckBytes(kRva_DispenserSlot638_DynSpawn, kSig_Dispenser638DynSpawn, sizeof(kSig_Dispenser638DynSpawn)) ||
        !CheckBytes(kRva_DispenserSlot638_StructBase, kSig_Dispenser638StructBase, sizeof(kSig_Dispenser638StructBase)) ||
        !CheckBytes(kRva_DispenserSlot638_Node, kSig_Dispenser638Node, sizeof(kSig_Dispenser638Node)) ||
        !CheckBytes(kRva_DispenserSlot638_Sub6, kSig_Dispenser638Sub6, sizeof(kSig_Dispenser638Sub6)) ||
        !CheckBytes(kRva_DispenserSlot638_SupplyOnly, kSig_Dispenser638SupplyOnly, sizeof(kSig_Dispenser638SupplyOnly)) ||
        !CheckBytes(kRva_MID_SetScalarParam, kSig_MidSetScalarParam, sizeof(kSig_MidSetScalarParam)) ||
        !CheckBytes(kRva_FCrossplayAuth_Initialize, kSig_CrossplayAuthInit, sizeof(kSig_CrossplayAuthInit)) ||
        !CheckBytes(kRva_FCrossplayAuth_NotifyHandshakeBegin, kSig_CrossplayAuthBegin, sizeof(kSig_CrossplayAuthBegin)) ||
        !CheckBytes(kRva_FSteamAuth_Initialize, kSig_SteamAuthInit, sizeof(kSig_SteamAuthInit)) ||
        !CheckBytes(kRva_FSteamAuth_NotifyHandshakeBegin, kSig_SteamAuthBegin, sizeof(kSig_SteamAuthBegin)) ||
        !CheckBytes(kRva_HandlerComponent_Initialized, kSig_HandlerCompInit, sizeof(kSig_HandlerCompInit)) ||
        ResolveRva(kRva_VSlot_MountWeaponWidget_SetVis) == 0 ||
        ResolveRva(kRva_VSlot_MountWeaponWidget_SetVis) + sizeof(void*) > g_gameImageSize ||
        *reinterpret_cast<void* const*>(g_gameBase + ResolveRva(kRva_VSlot_MountWeaponWidget_SetVis)) != reinterpret_cast<void*>(g_gameBase + ResolveRva(kRva_Widget_SetVisibility))) {
        LogMsg("ERROR: Byte signature check failed (game version mismatch). Refusing to patch.");
        return false;
    }

    // Bind engine helper addresses
    g_fnGetWorldMgr            = reinterpret_cast<FnPtr1>(g_gameBase + ResolveRva(kRva_GetWorldManager));
    g_fnGetNetMode             = reinterpret_cast<FnInt1>(g_gameBase + ResolveRva(kRva_AActor_GetNetMode));
    g_fnClearSeat              = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_ClearSeatOccupant));
    g_fnDisablePostProcess     = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterCharacter_DisablePostProcess));
    g_fnOrigShooterCharDestroyed = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterCharacter_Destroyed));
    if (CheckBytes(kRva_HUDWidget_AddIndicator, kSig_HUDWidgetAddIndicator, sizeof(kSig_HUDWidgetAddIndicator)) &&
        CheckBytes(kRva_Nameplate_Disable, kSig_NameplateDisable, sizeof(kSig_NameplateDisable))) {
        g_fnHUDWidgetAddIndicator = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_HUDWidget_AddIndicator));
        g_fnNameplateDisable      = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_Nameplate_Disable));
        LogMsg("[LAN-CLIENT] Verified UHLLHUDWidget::AddIndicator (0x%llX) & Nameplate::Disable (0x%llX)",
            static_cast<unsigned long long>(ResolveRva(kRva_HUDWidget_AddIndicator)),
            static_cast<unsigned long long>(ResolveRva(kRva_Nameplate_Disable)));
    } else {
        LogMsg("[LAN-CLIENT] WARNING: HUDWidget::AddIndicator / Nameplate::Disable signature mismatch");
    }
    g_fnPawnDestroyed          = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_APawn_Destroyed));
    g_fnDestroyInventory       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterCharacter_DestroyInventory));
    g_fnSuperBeginInactive     = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AController_BeginInactive));
    g_fnHandlerCompInitialized = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_HandlerComponent_Initialized));
    g_fnOrigGoreOnRegister     = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_UHLLGoreComp_OnRegister));
    if (CheckBytes(kRva_AShooterGS_SetAllowedCheatRoles, kSig_GSSetAllowedCheatRoles, sizeof(kSig_GSSetAllowedCheatRoles))) {
        g_fnGSSetAllowedCheatRoles = reinterpret_cast<FnSetAllowedCheatRoles>(
            g_gameBase + ResolveRva(kRva_AShooterGS_SetAllowedCheatRoles));
    } else {
        LogMsg("WARNING: AShooterGameState::SetAllowedCheatRoles signature mismatch (HostSync publish disabled)");
    }
    g_fnSuperFinishRestart     = reinterpret_cast<FnVoid3>(g_gameBase + ResolveRva(kRva_AGameModeBase_FinishRestartPlayer));
    g_fnSPCStaticClass         = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterPlayerController_StaticClass));
    g_fnSPCOnRepPawn           = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterPlayerController_OnRep_Pawn));

    g_fnOrigGameStateTick      = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_AShooterGameState_Tick));
    g_fnGSOnRepSectors         = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterGameState_OnRep_Sectors));
    g_fnGSStaticClass          = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterGameState_StaticClass));
    g_fnOrigMapCompBeginPlay   = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_UHLLMapComponent_BeginPlay));
    g_fnShooterCharStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterCharacter_StaticClass));
    g_fnMapDataPlayerClass     = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLMapData_Player_StaticClass));
    g_fnMapDataSectorClass     = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLMapData_Sector_StaticClass));
    g_fnMapDataVehicleClass    = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLMapData_Vehicle_StaticClass));

    g_fnOrigMapIconPlayerUpdate      = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_Player_Update));
    g_fnOrigMapIconSeatBaseUpdate    = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_SeatBase_Update));
    g_fnOrigMapIconHalfTrackUpdate   = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_HalfTrack_Update));
    g_fnOrigMapIconSpawnBaseUpdate   = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_SpawnBase_Update));
    g_fnOrigMapIconOutpostUpdate     = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_Outpost_Update));
    g_fnOrigMapIconMobileSpawnUpdate = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_MobileSpawn_Update));
    g_fnOrigMapIconForwardPosUpdate  = reinterpret_cast<FnMapIconUpdate>(g_gameBase + ResolveRva(kRva_UHLLMapIcon_ForwardPos_Update));
    g_fnGMStaticClass           = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterGameMode_StaticClass));
    g_fnPSStaticClass           = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterPlayerState_StaticClass));
    g_fnDynSpawnStaticClass     = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLDynamicSpawn_StaticClass));
    g_fnSpawnPointStaticClass   = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLSpawnPoint_StaticClass));
    g_fnCmdAbilityStaticClass    = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLCommanderAbility_StaticClass));
    g_fnPlaceAbilityStaticClass  = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLPlacementAbility_StaticClass));
    g_fnPlaneAbilityStaticClass  = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLPlaneAbility_StaticClass));
    g_fnPlaneDropStaticClass     = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLPlaneDropAbility_StaticClass));
    g_fnSpawnVehStaticClass      = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLSpawnVehicleAbility_StaticClass));
    g_fnDiveBomberStaticClass    = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLDiveBomber_StaticClass));
    g_fnStrafingRunStaticClass   = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLStrafingRun_StaticClass));
    g_fnProjStrikeStaticClass    = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLProjStrike_StaticClass));
    g_fnDropBombingRunStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLDropBombingRun_StaticClass));
    g_fnCmdAbilityActivate       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLCmdAbility_Activate));
    g_fnPlaceAbilitySetPos       = reinterpret_cast<FnPlaceSetPos>(g_gameBase + ResolveRva(kRva_AHLLPlaceAbility_SetPos));
    g_fnPlaceAbilityRotate       = reinterpret_cast<FnPlaceRotate>(g_gameBase + ResolveRva(kRva_AHLLPlaceAbility_Rotate));
    g_fnWeaponStaticClass        = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterWeapon_StaticClass));
    g_fnOrigPlacementBeginPlay   = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLPlacementAbility_BeginPlay));
    g_fnOrigPlaneBeginPlay       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLPlaneAbility_BeginPlay));
    g_fnOrigPlaneDropOnDrop      = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLPlaneDropAbility_OnDrop));
    g_fnOrigActorTick            = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_AActor_Tick));
    g_fnOrigActorBeginPlay       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AActor_BeginPlay));
    g_fnOrigActorSetLifeSpan     = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_AActor_SetLifeSpan));
    g_fnOrigHowitzerBeginPlay    = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLHowitzerShell_BeginPlay));
    g_fnHowitzerExplode          = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLHowitzerShell_Explode));
    g_fnOrigServerDeployAtSpawn  = reinterpret_cast<FnServerDeployAtSpawn>(g_gameBase + ResolveRva(kRva_SPC_ServerDeployAtSpawn));
    g_fnOrigServerDeploy         = reinterpret_cast<FnServerDeploy>(g_gameBase + ResolveRva(kRva_SPC_ServerDeploy));
    g_fnOrigSetMoveMode          = reinterpret_cast<FnSetMoveMode>(g_gameBase + ResolveRva(kRva_UCMC_SetMovementMode));
    g_fnOrigUSCMGetMaxSpeed      = reinterpret_cast<FnFloat1>(g_gameBase + ResolveRva(kRva_USCM_GetMaxSpeed));
    g_fnOrigUSCMGetMaxAccel      = reinterpret_cast<FnFloat1>(g_gameBase + ResolveRva(kRva_USCM_GetMaxAcceleration));
    g_fnOrigOnMoveModeChanged    = reinterpret_cast<FnSetMoveMode>(g_gameBase + ResolveRva(kRva_AShooterChar_OnMovementModeChanged));
    g_fnOrigDynSpawnBeginPlay    = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLDynamicSpawn_BeginPlay));
    g_fnPrePlacedGarrisonBeginPlay = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AHLLPrePlacedGarrison_BeginPlay));
    g_fnDynSpawnSetSpawnLocs     = reinterpret_cast<FnVoid3>(g_gameBase + ResolveRva(kRva_AHLLDynamicSpawn_SetSpawnLocs));
    g_fnPSOnPawnRestarted        = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterPlayerState_OnPawnRestarted));
    g_fnControllerUnPossess      = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AController_UnPossess));
    g_fnActorDestroy             = reinterpret_cast<FnActorDestroy>(g_gameBase + ResolveRva(kRva_AActor_Destroy));
    g_fnBotStaticClass           = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterBot_StaticClass));
    g_fnBaseWeaponGetAdjustedAim = reinterpret_cast<FnGetAdjustedAim>(g_gameBase + ResolveRva(kRva_AShooterWeapon_GetAdjustedAim));
    g_fnOrigBallisticGetAdjAim   = reinterpret_cast<FnGetAdjustedAim>(g_gameBase + ResolveRva(kRva_AShooterWeaponBallistic_GetAdjAim));
    g_fnCharOnRepHealthDelta     = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_AShooterChar_OnRepHealthDelta));
    g_fnOrigSeatCanEnter         = reinterpret_cast<FnSeatCanEnter>(g_gameBase + ResolveRva(kRva_UHLLSeat_CanEnter));
    g_fnOrigToolSeatCanEnter     = reinterpret_cast<FnSeatCanEnter>(g_gameBase + ResolveRva(kRva_UHLLToolSeat_CanEnter));
    g_fnOrigSeatRoleTank         = reinterpret_cast<FnSeatRoleSupported>(g_gameBase + ResolveRva(kRva_SeatRole_Tank));
    g_fnOrigSeatRoleVeh          = reinterpret_cast<FnSeatRoleSupported>(g_gameBase + ResolveRva(kRva_SeatRole_Veh));
    g_fnOrigSeatRoleBase         = reinterpret_cast<FnSeatRoleSupported>(g_gameBase + ResolveRva(kRva_SeatRole_Base));
    g_fnOrigSeatRoleAVeh         = reinterpret_cast<FnSeatRoleSupported>(g_gameBase + ResolveRva(kRva_SeatRole_AVeh));
    g_fnOrigBotTick              = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_AShooterCharacter_Tick));
    g_fnOrigCharTakeDamage       = reinterpret_cast<FnCharTakeDamage>(g_gameBase + ResolveRva(kRva_AShooterChar_TakeDamage));
    g_fnCharGetHitZone           = reinterpret_cast<FnCharGetHitZone>(g_gameBase + ResolveRva(kRva_AShooterChar_GetHitZone));
    g_fnSPCPlayBodyNotify        = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_SPC_PlayBodyNotifySound));
    g_fnSetGlobalTimeDilation    = reinterpret_cast<FnSetGlobalTimeDilation>(g_gameBase + ResolveRva(kRva_UGameplayStatics_SetGlobalTimeDilation));
    g_fnGetWorldSettings         = reinterpret_cast<FnGetWorldSettings>(g_gameBase + ResolveRva(kRva_UWorld_GetWorldSettings));
    g_fnGSHasMatchEnded          = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_AGameState_HasMatchEnded));
    g_fnOrigBotIsLocallyCtrl     = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_AShooterBot_IsLocallyControlled));
    g_fnOrigBaseTankTick         = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_ABaseTank_Tick));
    g_fnOrigBaseTankTakeDamage   = reinterpret_cast<FnCharTakeDamage>(g_gameBase + ResolveRva(kRva_ABaseTank_TakeDamage));
    g_fnOrigBaseWheeledTick      = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_ABaseWheeledVehicle_Tick));
    g_fnOrigWheeledSub1Tick      = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_WheeledSub1_Tick));
    g_fnOrigWheeledSub2Tick      = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_WheeledSub2_Tick));
    g_fnOrigBaseTankBeginPlay    = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_ABaseTank_BeginPlay));
    g_fnOrigSPGTick              = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_ASPG_Tick));
    g_fnOrigBaseVehicleBeginPlay = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_ABaseVehicle_BeginPlay));
    g_fnOrigWheeledSub1BeginPlay = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_WheeledSub1_BeginPlay));
    g_fnOrigWheeledSub2BeginPlay = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_WheeledSub2_BeginPlay));
    g_fnOrigHalftrackBeginPlay   = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_Halftrack_BeginPlay));
    g_fnOrigHalftrackTick        = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_Halftrack_Tick));
    g_fnOrigDiveBomberTick       = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_DiveBomber_Tick));
    g_fnDiveBomberDropBomb       = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_DiveBomber_DropBomb));
    g_fnOrigStrafingRunTick      = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_StrafingRun_Tick));
    g_fnStrafingRunFireBullet    = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_StrafingRun_FireBullet));
    g_fnBaseTankStaticClass             = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ABaseTank_StaticClass));
    g_fnBaseReconStaticClass            = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ABaseReconVehicle_StaticClass));
    g_fnGarrisonStaticClass             = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AGarrison_StaticClass));
    g_fnHowitzerShellStaticClass        = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLHowitzerShell_StaticClass));
    g_fnSpgProjStaticClass              = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ASpgProjectile_StaticClass));
    g_fnArmourWeapProjStaticClass       = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ArmourWeapProj_StaticClass));
    g_fnArmourWeapMountedHowStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ArmourWeapMountedHow_StaticClass));
    g_fnShooterDmgTypeStaticClass       = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UShooterDamageType_StaticClass));
    g_fnOrigBaseWheeledTakeDamage       = reinterpret_cast<FnCharTakeDamage>(g_gameBase + ResolveRva(kRva_ABaseWheeledVehicle_TakeDamage));
    g_fnOrigDynSpawnTakeDamage          = reinterpret_cast<FnCharTakeDamage>(g_gameBase + ResolveRva(kRva_AHLLDynamicSpawn_TakeDamage));
    g_fnOrigArmourWeapProjFire          = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_ArmourWeapProj_FireWeapon));
    g_fnOrigArmourWeapMountedHowFire    = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_ArmourWeapMountedHow_FireWeapon));
    g_fnAmmoMgrFinishLoad               = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AmmoMgr_FinishLoad));
    g_fnArmourWeapOnLoadDone            = reinterpret_cast<FnSetCastShadow>(g_gameBase + ResolveRva(kRva_ArmourWeap_OnLoadDone));
    g_fnOrigSPCServerSetTeam            = reinterpret_cast<FnServerSetTeam>(g_gameBase + ResolveRva(kRva_SPC_ServerSetTeam));
    g_fnPSSetTeam                       = reinterpret_cast<FnPSSetTeam>(g_gameBase + ResolveRva(kRva_AShooterPS_SetTeam));
    g_fnUpgradeDataStaticClass          = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UHLLUpgradeData_StaticClass));
    g_fnHammerWeaponStaticClass         = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterWeapon_Hammer_StaticClass));
    if (CheckBytes(kRva_SPC_ToggleAdminCam, kSig_SPCToggleAdminCam, sizeof(kSig_SPCToggleAdminCam))) {
        g_fnSPCToggleAdminCam            = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_SPC_ToggleAdminCam));
        g_fnSPCIsDeploymentScreenVisible = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_SPC_IsDeploymentScreenVisible));
        g_fnHUDHideDeploymentScreen      = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_HUD_HideDeploymentScreen));
        g_fnHUDShowDeploymentScreen      = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_HUD_ShowDeploymentScreen));
        LogMsg("[OBS-CAM] Native ToggleAdminCam + DeployScreen hooks bound cleanly (F7 / Panel toggle ready).");
    } else {
        LogMsg("[OBS-CAM] Warning: ToggleAdminCam signature mismatch; skipping native OBS toggle.");
    }
    if (CheckBytes(kRva_ArmourHealth_RepairComponent, kSig_ArmourHealthRepairComponent, sizeof(kSig_ArmourHealthRepairComponent))) {
        g_fnArmourRepairComponent    = reinterpret_cast<FnArmourRepairComp>(g_gameBase + ResolveRva(kRva_ArmourHealth_RepairComponent));
        g_fnArmourHealthStaticClass  = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UHLLArmourHealthComponent_StaticClass));
        g_fnRepairStationStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLRepairStation_StaticClass));
        g_fnRepairWeaponStaticClass  = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterWeapon_Repair_StaticClass));
        LogMsg("[FAST-REPAIR] Native RepairComponent + Blowtorch + RepairStation hooks bound cleanly.");
    } else {
        LogMsg("[FAST-REPAIR] Warning: RepairComponent signature mismatch; skipping native instant repair.");
    }
    g_fnOrigTimedSatchelSlot630         = reinterpret_cast<FnDispenserUpdatePlacement>(g_gameBase + ResolveRva(kRva_Dispenser_UpdatePlacement));
    g_fnOrigTimedSatchelSlot638         = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_Dispenser_ApplyPlacement));
    g_fnOrigDisp638DynSpawn             = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_DispenserSlot638_DynSpawn));
    g_fnOrigDisp638StructBase           = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_DispenserSlot638_StructBase));
    g_fnOrigDisp638Node                 = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_DispenserSlot638_Node));
    g_fnOrigDisp638Sub6                 = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_DispenserSlot638_Sub6));
    g_fnOrigDisp638SupplyOnly           = reinterpret_cast<FnDispenserApplyPlacement>(g_gameBase + ResolveRva(kRva_DispenserSlot638_SupplyOnly));
    g_fnMidSetScalarParam               = reinterpret_cast<FnMidSetScalarParam>(g_gameBase + ResolveRva(kRva_MID_SetScalarParam));
    g_fnPrimSetCastShadow        = reinterpret_cast<FnSetCastShadow>(g_gameBase + ResolveRva(kRva_Prim_SetCastShadow));
    g_fnSceneSetVisibility       = reinterpret_cast<FnSetVisibility>(g_gameBase + ResolveRva(kRva_Scene_SetVisibility));
    g_fnOrigOffInitSectors       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AOffensiveGM_InitSectors));
    g_fnOffCollectDefSectors     = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AOffensiveGM_CollectDefSectors));
    g_fnOrigWarInitSectors       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AWarfareGM_InitSectors));
    g_fnWarApplyCustomLayout     = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_AWarfareGM_ApplyCustomLayout));
    g_fnGMMaybeReverseLayout     = reinterpret_cast<FnVoid2>(g_gameBase + ResolveRva(kRva_AShooterGM_MaybeReverseLayout));
    g_fnGSCaptureSector          = reinterpret_cast<FnCaptureSector>(g_gameBase + ResolveRva(kRva_AShooterGS_CaptureSector));
    g_fnGSUpdateCapturable       = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterGS_UpdateCapturable));
    g_fnFTextToString            = reinterpret_cast<FnFTextToString>(g_gameBase + ResolveRva(kRva_FText_ToString));
    g_fnTArrayFStringResize      = reinterpret_cast<FnTArrayResize>(g_gameBase + ResolveRva(kRva_TArrayFString_Resize));
    g_fnTArrayWcharResize        = reinterpret_cast<FnTArrayResize>(g_gameBase + ResolveRva(kRva_TArrayWchar_Resize));
    g_fnOrigGMFinishMatch        = reinterpret_cast<FnGMFinishMatch>(g_gameBase + ResolveRva(kRva_AShooterGameMode_FinishMatch));
    g_fnOrigGMPreLogin           = reinterpret_cast<FnGMPreLogin>(g_gameBase + ResolveRva(kRva_AShooterGameMode_PreLogin));
    g_fnWeakPtrGet               = reinterpret_cast<FnWeakPtrGet>(g_gameBase + ResolveRva(kRva_WeakObjectPtr_Get));
    g_fnOrigGMDefaultTimerBase   = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterGM_DefaultTimer));
    g_fnOrigGMDefaultTimerOff    = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AOffensiveGM_DefaultTimer));
    g_fnOrigGMDefaultTimerMultiObj = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AMultiObjGM_DefaultTimer));
    g_fnOrigGMDefaultTimerConquest = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AConquestGM_DefaultTimer));
    g_fnGSOnRepRemainingTime     = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterGS_OnRep_RemainingTime));
    g_fnGMTickPostMatchStages    = reinterpret_cast<FnVoid1>(g_gameBase + ResolveRva(kRva_AShooterGM_TickPostMatchStages));
    g_fnGSCheckMidMatchDrop      = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_AShooterGS_CheckMidMatchDrop));
    g_fnGSAddMunitions           = reinterpret_cast<FnAddTeamResource>(g_gameBase + ResolveRva(kRva_AShooterGS_AddMunitions));
    g_fnGSAddManpower            = reinterpret_cast<FnAddTeamResource>(g_gameBase + ResolveRva(kRva_AShooterGS_AddManpower));
    g_fnGSAddFuel                = reinterpret_cast<FnAddTeamResource>(g_gameBase + ResolveRva(kRva_AShooterGS_AddFuel));
    g_fnOrigMountWeaponWidgetUpdate       = reinterpret_cast<FnMountWeaponWidgetUpdate>(g_gameBase + ResolveRva(kRva_UHLLUseContext_MountWeapon_Update));
    g_fnOrigUseContextContainerNativeTick = reinterpret_cast<FnUseContextContainerNativeTick>(g_gameBase + ResolveRva(kRva_UHLLUseContextContainer_NativeTick));
    g_fnOrigShooterCharTick               = reinterpret_cast<FnTick>(g_gameBase + ResolveRva(kRva_AShooterCharacter_Tick));
    g_fnWidgetGetOwningPlayerPawn         = reinterpret_cast<FnPtr1>(g_gameBase + ResolveRva(kRva_UserWidget_GetOwningPlayerPawn));
    g_fnDispenserWeaponStaticClass        = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterWeapon_Dispenser_StaticClass));
    g_fnTaskGraphGet                      = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_TaskGraph_Get));
    g_fnTaskGraphWait                     = reinterpret_cast<FnTaskGraphWait>(g_gameBase + ResolveRva(kRva_TaskGraph_WaitUntilTaskCompletes));
    g_fnOrigSkelSetSkeletalMesh           = reinterpret_cast<FnSkelSetSkeletalMesh>(g_gameBase + ResolveRva(kRva_USkelMeshComp_SetSkeletalMesh));
    g_fnOrigSkelAllocateTransform         = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_USkelMeshComp_AllocateTransformData));
    g_fnOrigSkelCompleteParallelAnim      = reinterpret_cast<FnSkelCompleteParallelAnim>(g_gameBase + ResolveRva(kRva_USkelMeshComp_CompleteParallelAnim));

    g_guobjectArrayVerified =
        CheckBytes(kRva_WeakPtrGet_NumElementsCmp, kSig_WeakPtrGet_NumElementsCmp, sizeof(kSig_WeakPtrGet_NumElementsCmp)) &&
        CheckBytes(kRva_WeakPtrGet_ObjectsMov,     kSig_WeakPtrGet_ObjectsMov,     sizeof(kSig_WeakPtrGet_ObjectsMov));
    LogMsg("Issue #1 GUObjectArray RootSet pinning: verified=%d (Objects=0x%llX NumElements=0x%llX)",
           g_guobjectArrayVerified ? 1 : 0,
           static_cast<unsigned long long>(kRva_GUObjectArray_Objects),
           static_cast<unsigned long long>(kRva_GUObjectArray_NumElements));

    // Optional performance helper bindings (strict byte-verified before enabling)
    if (CheckBytes(kRva_Widget_IsVisible, kSig_WidgetIsVisible, sizeof(kSig_WidgetIsVisible)) &&
        CheckBytes(kRva_Widget_GetParent, kSig_WidgetGetParent, sizeof(kSig_WidgetGetParent))) {
        g_fnWidgetIsVisible = reinterpret_cast<FnBool1>(g_gameBase + ResolveRva(kRva_Widget_IsVisible));
        g_fnWidgetGetParent = reinterpret_cast<FnPtr1>(g_gameBase + ResolveRva(kRva_Widget_GetParent));
        LogMsg("PerfMapIconCull: verified UWidget::IsVisible (0x%llX) & GetParent (0x%llX)",
               static_cast<unsigned long long>(kRva_Widget_IsVisible),
               static_cast<unsigned long long>(kRva_Widget_GetParent));
    } else {
        LogMsg("WARNING: PerfMapIconCull disabled (UWidget signature mismatch)");
    }

    g_botTickLocalSitesVerified =
        CheckBytes(kRva_Call_CharTick_LocalSpc, kSig_CharTickLocalSpc, sizeof(kSig_CharTickLocalSpc)) &&
        CheckBytes(kRva_Call_CharTick_LocalPC,  kSig_CharTickLocalPC,  sizeof(kSig_CharTickLocalPC))  &&
        CheckBytes(kRva_Call_CharTick_LocalHud, kSig_CharTickLocalHud, sizeof(kSig_CharTickLocalHud)) &&
        CheckBytes(kRva_Call_CharTick_LocalPP,  kSig_CharTickLocalPP,  sizeof(kSig_CharTickLocalPP))  &&
        CheckBytes(kRva_Call_CharTick_LocalBob, kSig_CharTickLocalBob, sizeof(kSig_CharTickLocalBob));
    LogMsg("P1-4 BotTick local-branch suppression: verified=%d (5 HUD/camera/bob sites; weapon/ADS sites untouched)",
           g_botTickLocalSitesVerified ? 1 : 0);

    g_botAudioLocalSitesVerified =
        CheckBytes(kRva_Call_CharTick_LocalAudio,  kSig_CharTickLocalAudio,  sizeof(kSig_CharTickLocalAudio)) &&
        CheckBytes(kRva_Call_WeapEquip_LocalAudio, kSig_WeapEquipLocalAudio, sizeof(kSig_WeapEquipLocalAudio));
    LogMsg("R21 Vanilla 3P Bot Audio: verified=%d (CharTick=0x%llX WeapEquip=0x%llX -> LocallyControlledActorCache=false)",
           g_botAudioLocalSitesVerified ? 1 : 0,
           static_cast<unsigned long long>(kRva_Call_CharTick_LocalAudio),
           static_cast<unsigned long long>(kRva_Call_WeapEquip_LocalAudio));

    g_loadoutUnlockVerified =
        CheckBytes(kRva_UHLLTeamLoadouts_StaticClass,     kSig_TeamLoadoutsStaticClass,     sizeof(kSig_TeamLoadoutsStaticClass)) &&
        CheckBytes(kRva_FLoadout_IsUnlockedForPlayer,     kSig_FLoadoutIsUnlocked,          sizeof(kSig_FLoadoutIsUnlocked))      &&
        CheckBytes(kRva_UHLLTeamLoadouts_GetRoleLoadouts, kSig_TeamLoadoutsGetRoleLoadouts, sizeof(kSig_TeamLoadoutsGetRoleLoadouts));
    if (g_loadoutUnlockVerified) {
        g_fnTeamLoadoutsStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UHLLTeamLoadouts_StaticClass));
    }
    LogMsg("R20 Issue #4 All-Role Loadout Unlock: verified=%d (UHLLTeamLoadouts=0x%llX FLoadout::IsUnlocked=0x%llX)",
           g_loadoutUnlockVerified ? 1 : 0,
           static_cast<unsigned long long>(kRva_UHLLTeamLoadouts_StaticClass),
           static_cast<unsigned long long>(kRva_FLoadout_IsUnlockedForPlayer));

    g_tankOpticGuardVerified =
        CheckBytes(kRva_ATankSeatBase_StaticClass,               kSig_TankSeatBaseStaticClass,          sizeof(kSig_TankSeatBaseStaticClass))          &&
        CheckBytes(kRva_ATankGunnerSeat_StaticClass,             kSig_TankGunnerSeatStaticClass,        sizeof(kSig_TankGunnerSeatStaticClass))        &&
        CheckBytes(kRva_ATankCommanderSeat_StaticClass,          kSig_TankCommanderSeatStaticClass,     sizeof(kSig_TankCommanderSeatStaticClass))     &&
        CheckBytes(kRva_ATankDriverSeat_StaticClass,             kSig_TankDriverSeatStaticClass,        sizeof(kSig_TankDriverSeatStaticClass))        &&
        CheckBytes(kRva_UTankGunnerSeatUI_StaticClass,           kSig_TankGunnerSeatUIStaticClass,      sizeof(kSig_TankGunnerSeatUIStaticClass))      &&
        CheckBytes(kRva_UHLLScopeWidget_StaticClass,             kSig_HLLScopeWidgetStaticClass,        sizeof(kSig_HLLScopeWidgetStaticClass))        &&
        CheckBytes(kRva_APlayerCameraManager_StaticClass,        kSig_PlayerCameraMgrStaticClass,       sizeof(kSig_PlayerCameraMgrStaticClass))       &&
        CheckBytes(kRva_AShooterPlayerCameraManager_StaticClass, kSig_ShooterPlayerCameraMgrStaticClass, sizeof(kSig_ShooterPlayerCameraMgrStaticClass)) &&
        CheckBytes(kRva_APlayerCameraManager_StartCameraFade,    kSig_PCMStartCameraFade,               sizeof(kSig_PCMStartCameraFade))               &&
        CheckBytes(kRva_APlayerCameraManager_StopCameraFade,     kSig_PCMStopCameraFade,                sizeof(kSig_PCMStopCameraFade))                &&
        CheckBytes(kRva_APlayerCameraManager_SetManualFade,      kSig_PCMSetManualFade,                 sizeof(kSig_PCMSetManualFade))                 &&
        CheckBytes(kRva_AShooterPCM_ClearSeatBlackout,           kSig_ShooterPCMClearBlackout,          sizeof(kSig_ShooterPCMClearBlackout))          &&
        CheckBytes(kRva_AShooterPCM_SetSeatBlackout,             kSig_ShooterPCMSetBlackout,            sizeof(kSig_ShooterPCMSetBlackout));
    if (g_tankOpticGuardVerified) {
        g_fnTankSeatBaseStaticClass           = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ATankSeatBase_StaticClass));
        g_fnTankGunnerSeatStaticClass         = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ATankGunnerSeat_StaticClass));
        g_fnTankCommanderSeatStaticClass      = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ATankCommanderSeat_StaticClass));
        g_fnTankDriverSeatStaticClass         = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_ATankDriverSeat_StaticClass));
        g_fnTankGunnerSeatUIStaticClass       = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UTankGunnerSeatUI_StaticClass));
        g_fnHLLScopeWidgetStaticClass         = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_UHLLScopeWidget_StaticClass));
        g_fnPlayerCameraMgrStaticClass        = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_APlayerCameraManager_StaticClass));
        g_fnShooterPlayerCameraMgrStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AShooterPlayerCameraManager_StaticClass));
    }
    LogMsg("R20 Issue #1 Tank Seat Optic & CameraFade Guard: verified=%d (ATankGunnerSeat=0x%llX AShooterPCM=0x%llX)",
           g_tankOpticGuardVerified ? 1 : 0,
           static_cast<unsigned long long>(kRva_ATankGunnerSeat_StaticClass),
           static_cast<unsigned long long>(kRva_AShooterPlayerCameraManager_StaticClass));

    g_waterApiVerified =
        CheckBytes(kRva_AHLLWaterVolume_ContainsPoint,         kSig_WaterContainsPoint,       sizeof(kSig_WaterContainsPoint))       &&
        CheckBytes(kRva_AHLLWaterVolume_FindWaterVolume,       kSig_WaterFindVolume,          sizeof(kSig_WaterFindVolume))          &&
        CheckBytes(kRva_AHLLWaterVolume_GetWaterDepth,         kSig_WaterGetDepth,            sizeof(kSig_WaterGetDepth))            &&
        CheckBytes(kRva_AHLLWaterVolume_GetWaterPlaneHeightWS, kSig_WaterGetPlaneHeightWS,    sizeof(kSig_WaterGetPlaneHeightWS))    &&
        CheckBytes(kRva_AHLLWaterVolume_StaticClass,           kSig_WaterVolumeStaticClass,   sizeof(kSig_WaterVolumeStaticClass))   &&
        CheckBytes(kRva_APhysicsVolume_StaticClass,            kSig_PhysicsVolumeStaticClass, sizeof(kSig_PhysicsVolumeStaticClass)) &&
        CheckBytes(kRva_UWorld_LineTraceSingleByChannel,       kSig_WorldLineTraceSingle,     sizeof(kSig_WorldLineTraceSingle))     &&
        (ResolveRva(kRva_CollisionDefaultRespParam) != 0);
    if (g_waterApiVerified) {
        g_fnWaterVolumeStaticClass   = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_AHLLWaterVolume_StaticClass));
        g_fnPhysicsVolumeStaticClass = reinterpret_cast<FnPtr0>(g_gameBase + ResolveRva(kRva_APhysicsVolume_StaticClass));
        g_fnFindWaterVolume          = reinterpret_cast<FnFindWaterVolume>(g_gameBase + ResolveRva(kRva_AHLLWaterVolume_FindWaterVolume));
        g_fnWaterContainsPoint       = reinterpret_cast<FnWaterContainsPoint>(g_gameBase + ResolveRva(kRva_AHLLWaterVolume_ContainsPoint));
        g_fnWaterGetDepth            = reinterpret_cast<FnWaterGetDepth>(g_gameBase + ResolveRva(kRva_AHLLWaterVolume_GetWaterDepth));
        g_fnWaterGetPlaneHeightWS    = reinterpret_cast<FnWaterGetPlaneHeightWS>(g_gameBase + ResolveRva(kRva_AHLLWaterVolume_GetWaterPlaneHeightWS));
        g_fnWorldLineTrace           = reinterpret_cast<FnWorldLineTrace>(g_gameBase + ResolveRva(kRva_UWorld_LineTraceSingleByChannel));
        g_pDefaultRespParam          = reinterpret_cast<const void*>(g_gameBase + ResolveRva(kRva_CollisionDefaultRespParam));
    }
    LogMsg("[Water] Native Water API: verified=%d (StaticClass=0x%llX FindWaterVolume=0x%llX GetDepth=0x%llX GetPlaneZ=0x%llX)",
           g_waterApiVerified ? 1 : 0,
           static_cast<unsigned long long>(ResolveRva(kRva_AHLLWaterVolume_StaticClass)),
           static_cast<unsigned long long>(ResolveRva(kRva_AHLLWaterVolume_FindWaterVolume)),
           static_cast<unsigned long long>(ResolveRva(kRva_AHLLWaterVolume_GetWaterDepth)),
           static_cast<unsigned long long>(ResolveRva(kRva_AHLLWaterVolume_GetWaterPlaneHeightWS)));

    if (!HLLAI::Init(g_gameBase, LogMsg)) {
        LogMsg("ERROR: HLLAI::Init signature check failed. Refusing to patch.");
        return false;
    }
    if (g_waterApiVerified) {
        HLLNav::SetWaterCheckCallback(&NavWaterCheckCallback);
    }
    if (!HLLTank::Init(g_gameBase, LogMsg)) {
        LogMsg("ERROR: HLLTank::Init signature check failed. Refusing to patch.");
        return false;
    }
    if (g_waterApiVerified) {
        HLLTank::SetWaterDepthCallback([](void* world, float x, float y, float z, float& outDepthCm) -> bool {
            const WaterPointEval w = EvaluateWaterAtPointNative(world, x, y, z);
            outDepthCm = w.depthCm;
            return w.inWater;
        });
    }
    HLLFaction::Init(g_gameBase);
    LoadInitialPhase2SettingsFromIni();

    bool ok = true;
    for (size_t i = 0; i < sizeof(kRva_VSlots_ShooterChar_Destroyed) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "ShooterChar[%u]::Destroyed", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_ShooterChar_Destroyed[i],
            kRva_AShooterCharacter_Destroyed,
            reinterpret_cast<void*>(&Hook_AShooterBot_Destroyed),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterAI_BeginInactiveState,
        kRva_AShooterAIController_BeginInactive,
        reinterpret_cast<void*>(&Hook_AShooterAIController_BeginInactiveState),
        "AShooterAIController::BeginInactiveState");

    for (size_t i = 0; i < sizeof(kRva_VSlots_GameMode_FinishRestartPlayer) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "GameMode[%u]::FinishRestartPlayer", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_GameMode_FinishRestartPlayer[i],
            kRva_AShooterGameMode_FinishRestartPlayer,
            reinterpret_cast<void*>(&Hook_FinishRestartPlayer),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_GameMode_FinishMatch) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "GameMode[%u]::FinishMatch", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_GameMode_FinishMatch[i],
            kRva_AShooterGameMode_FinishMatch,
            reinterpret_cast<void*>(&Hook_GameMode_FinishMatch),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_GameMode_PreLogin) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "GameMode[%u]::PreLogin", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_GameMode_PreLogin[i],
            kRva_AShooterGameMode_PreLogin,
            reinterpret_cast<void*>(&Hook_GameMode_PreLogin),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_CrossplayAuth_Init,
        kRva_FCrossplayAuth_Initialize,
        reinterpret_cast<void*>(&Hook_CrossplayAuth_Init),
        "FCrossplayAuthHandlerComponent::Initialize");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_CrossplayAuth_Begin,
        kRva_FCrossplayAuth_NotifyHandshakeBegin,
        reinterpret_cast<void*>(&Hook_CrossplayAuth_Begin),
        "FCrossplayAuthHandlerComponent::NotifyHandshakeBegin");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_SteamAuth_Init,
        kRva_FSteamAuth_Initialize,
        reinterpret_cast<void*>(&Hook_SteamAuth_Init),
        "FSteamAuthHandlerComponent::Initialize");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_SteamAuth_Begin,
        kRva_FSteamAuth_NotifyHandshakeBegin,
        reinterpret_cast<void*>(&Hook_SteamAuth_Begin),
        "FSteamAuthHandlerComponent::NotifyHandshakeBegin");

    for (size_t i = 0; i < sizeof(kRva_VSlots_GMDefaultTimer_Base) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "GameModeBase[%u]::DefaultTimer", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_GMDefaultTimer_Base[i],
            kRva_AShooterGM_DefaultTimer,
            reinterpret_cast<void*>(&Hook_GMDefaultTimer_Base),
            label);
    }
    ok = ok && PatchVTableSlot(
        kRva_VSlot_GMDefaultTimer_Offensive,
        kRva_AOffensiveGM_DefaultTimer,
        reinterpret_cast<void*>(&Hook_GMDefaultTimer_Offensive),
        "AOffensiveWarfareGameMode::DefaultTimer");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_GMDefaultTimer_MultiObj,
        kRva_AMultiObjGM_DefaultTimer,
        reinterpret_cast<void*>(&Hook_GMDefaultTimer_MultiObj),
        "AMultiObjectiveGameMode::DefaultTimer");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_GMDefaultTimer_Conquest,
        kRva_AConquestGM_DefaultTimer,
        reinterpret_cast<void*>(&Hook_GMDefaultTimer_Conquest),
        "AMultiObjectiveConquestGameMode::DefaultTimer");

    for (size_t i = 0; i < sizeof(kRva_VSlots_GameState_Tick) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "GameState[%u]::Tick", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_GameState_Tick[i],
            kRva_AShooterGameState_Tick,
            reinterpret_cast<void*>(&Hook_GameState_Tick),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_UHLLMapComponent_BeginPlay,
        kRva_UHLLMapComponent_BeginPlay,
        reinterpret_cast<void*>(&Hook_UHLLMapComponent_BeginPlay),
        "UHLLMapComponent::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_UHLLMapIcon_Player_Update,
        kRva_UHLLMapIcon_Player_Update,
        reinterpret_cast<void*>(&Hook_MapIconPlayer_Update),
        "UHLLMapIcon_Player::Update");

    for (size_t i = 0; i < sizeof(kRva_VSlots_MapIcon_Vehicle_Update) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "MapIconVehicle[%u]::Update", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_MapIcon_Vehicle_Update[i],
            kRva_UHLLMapIcon_SeatBase_Update,
            reinterpret_cast<void*>(&Hook_MapIconVehicle_Update),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_MapIcon_HalfTrack_Update,
        kRva_UHLLMapIcon_HalfTrack_Update,
        reinterpret_cast<void*>(&Hook_MapIconHalfTrack_Update),
        "UHLLMapIcon_Vehicle_HalfTrack::Update");

    for (size_t i = 0; i < sizeof(kRva_VSlots_MapIcon_SpawnBase_Update) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "MapIconSpawnBase[%u]::Update", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_MapIcon_SpawnBase_Update[i],
            kRva_UHLLMapIcon_SpawnBase_Update,
            reinterpret_cast<void*>(&Hook_MapIconSpawnBase_Update),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_MapIcon_Outpost_Update,
        kRva_UHLLMapIcon_Outpost_Update,
        reinterpret_cast<void*>(&Hook_MapIconOutpost_Update),
        "UHLLMapIcon_Outpost::Update");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_MapIcon_MobileSpawn_Update,
        kRva_UHLLMapIcon_MobileSpawn_Update,
        reinterpret_cast<void*>(&Hook_MapIconMobileSpawn_Update),
        "UHLLMapIcon_MobileSpawn::Update");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_MapIcon_ForwardPos_Update,
        kRva_UHLLMapIcon_ForwardPos_Update,
        reinterpret_cast<void*>(&Hook_MapIconForwardPos_Update),
        "UHLLMapIcon_ForwardPosition::Update");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_PlaneDrop_BeginPlay,
        kRva_AHLLPlaneAbility_BeginPlay,
        reinterpret_cast<void*>(&Hook_PlaneDrop_BeginPlay),
        "AHLLCommanderAbility_PlaneDrop::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_Artillery_BeginPlay,
        kRva_AHLLPlacementAbility_BeginPlay,
        reinterpret_cast<void*>(&Hook_Artillery_BeginPlay),
        "AHLLCommanderAbility_Artillery::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_PlaneDrop_OnDrop,
        kRva_AHLLPlaneDropAbility_OnDrop,
        reinterpret_cast<void*>(&Hook_PlaneDrop_OnDrop),
        "AHLLCommanderAbility_PlaneDrop::OnDrop");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_DiveBomber_BeginPlay,
        kRva_AHLLPlacementAbility_BeginPlay,
        reinterpret_cast<void*>(&Hook_DiveBomber_BeginPlay),
        "AHLLCommanderAbility_DiveBomber::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_DiveBomber_Tick,
        kRva_DiveBomber_Tick,
        reinterpret_cast<void*>(&Hook_DiveBomber_Tick),
        "AHLLCommanderAbility_DiveBomber::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_StrafingRun_BeginPlay,
        kRva_AHLLPlacementAbility_BeginPlay,
        reinterpret_cast<void*>(&Hook_StrafingRun_BeginPlay),
        "AHLLCommanderAbility_StrafingRun::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_StrafingRun_Tick,
        kRva_StrafingRun_Tick,
        reinterpret_cast<void*>(&Hook_StrafingRun_Tick),
        "AHLLCommanderAbility_StrafingRun::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_SPC_Tick,
        kRva_AActor_Tick,
        reinterpret_cast<void*>(&Hook_SPC_Tick),
        "AShooterPlayerController::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_SPC_ServerDeployAtSpawn,
        kRva_SPC_ServerDeployAtSpawn,
        reinterpret_cast<void*>(&Hook_ServerDeployAtSpawn),
        "AShooterPlayerController::ServerDeployAtSpawn");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_SPC_ServerDeploy,
        kRva_SPC_ServerDeploy,
        reinterpret_cast<void*>(&Hook_ServerDeploy),
        "AShooterPlayerController::ServerDeploy");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_HowitzerShell_BeginPlay,
        kRva_AHLLHowitzerShell_BeginPlay,
        reinterpret_cast<void*>(&Hook_HowitzerShell_BeginPlay),
        "AHLLHowitzerShell::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_HowitzerShell_SetLifeSpan,
        kRva_AActor_SetLifeSpan,
        reinterpret_cast<void*>(&Hook_HowitzerShell_SetLifeSpan),
        "AHLLHowitzerShell::SetLifeSpan");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_USCM_SetMovementMode,
        kRva_UCMC_SetMovementMode,
        reinterpret_cast<void*>(&Hook_USCM_SetMovementMode),
        "UShooterCharacterMovement::SetMovementMode");

    for (size_t i = 0; i < sizeof(kRva_VSlots_USCM_GetMaxSpeed) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "USCM[%u]::GetMaxSpeed", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_USCM_GetMaxSpeed[i],
            kRva_USCM_GetMaxSpeed,
            reinterpret_cast<void*>(&Hook_USCM_GetMaxSpeed),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_USCM_GetMaxAccel) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "USCM[%u]::GetMaxAcceleration", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_USCM_GetMaxAccel[i],
            kRva_USCM_GetMaxAcceleration,
            reinterpret_cast<void*>(&Hook_USCM_GetMaxAccel),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterBot_OnMoveModeChanged,
        kRva_AShooterChar_OnMovementModeChanged,
        reinterpret_cast<void*>(&Hook_AShooterBot_OnMovementModeChanged),
        "AShooterBot::OnMovementModeChanged");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterBot_Tick,
        kRva_AShooterCharacter_Tick,
        reinterpret_cast<void*>(&Hook_AShooterBot_Tick),
        "AShooterBot::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_UHLLGoreComp_OnRegister,
        kRva_UHLLGoreComp_OnRegister,
        reinterpret_cast<void*>(&Hook_UHLLGoreComponent_OnRegister),
        "UHLLGoreComponent::OnRegister");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterBot_TakeDamage,
        kRva_AShooterChar_TakeDamage,
        reinterpret_cast<void*>(&Hook_AShooterBot_TakeDamage),
        "AShooterBot::TakeDamage");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_DispenserBase_BeginPlay,
        kRva_AActor_BeginPlay,
        reinterpret_cast<void*>(&Hook_DispenserBase_BeginPlay),
        "DispenserBase::BeginPlay");

    for (size_t i = 0; i < sizeof(kRva_VSlots_DispenserStructure_BeginPlay) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "DispenserStructure[%u]::BeginPlay", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_DispenserStructure_BeginPlay[i],
            kRva_AActor_BeginPlay,
            reinterpret_cast<void*>(&Hook_DispenserStructure_BeginPlay),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_SPC_ServerSetTeam,
        kRva_SPC_ServerSetTeam,
        reinterpret_cast<void*>(&Hook_SPC_ServerSetTeam),
        "AShooterPlayerController::ServerSetTeam");

    for (size_t i = 0; i < sizeof(kRva_VSlots_Dispenser638_DynSpawn) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "DispenserDynSpawn[%u]::Slot638", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_Dispenser638_DynSpawn[i],
            kRva_DispenserSlot638_DynSpawn,
            reinterpret_cast<void*>(&Hook_Disp638_DynSpawn),
            label);
    }
    for (size_t i = 0; i < sizeof(kRva_VSlots_Dispenser638_StructBase) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "DispenserStructBase[%u]::Slot638", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_Dispenser638_StructBase[i],
            kRva_DispenserSlot638_StructBase,
            reinterpret_cast<void*>(&Hook_Disp638_StructBase),
            label);
    }
    ok = ok && PatchVTableSlot(
        kRva_VSlot_Dispenser638_Node,
        kRva_DispenserSlot638_Node,
        reinterpret_cast<void*>(&Hook_Disp638_Node),
        "DispenserNode::Slot638");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_Dispenser638_Sub6,
        kRva_DispenserSlot638_Sub6,
        reinterpret_cast<void*>(&Hook_Disp638_Sub6),
        "DispenserSub6::Slot638");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_Dispenser638_SupplyOnly,
        kRva_DispenserSlot638_SupplyOnly,
        reinterpret_cast<void*>(&Hook_Disp638_SupplyOnly),
        "DispenserSupplyOnly::Slot638");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_TimedSatchel_Slot630,
        kRva_Dispenser_UpdatePlacement,
        reinterpret_cast<void*>(&Hook_TimedSatchel_Slot630),
        "TimedSatchel::Slot630");
    ok = ok && PatchVTableSlot(
        kRva_VSlot_TimedSatchel_Slot638,
        kRva_Dispenser_ApplyPlacement,
        reinterpret_cast<void*>(&Hook_TimedSatchel_Slot638),
        "TimedSatchel::Slot638");

    for (size_t i = 0; i < sizeof(kRva_VSlots_DynamicSpawn_BeginPlay) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "DynamicSpawn[%u]::BeginPlay", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_DynamicSpawn_BeginPlay[i],
            kRva_AHLLDynamicSpawn_BeginPlay,
            reinterpret_cast<void*>(&Hook_DynamicSpawn_BeginPlay),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_BallisticWeapon_GetAdjustedAim) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "BallisticWeapon[%u]::GetAdjustedAim", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_BallisticWeapon_GetAdjustedAim[i],
            kRva_AShooterWeaponBallistic_GetAdjAim,
            reinterpret_cast<void*>(&Hook_BallisticWeapon_GetAdjustedAim),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_Seat_CanEnter) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "Seat[%u]::CanEnter", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_Seat_CanEnter[i],
            kRva_UHLLSeat_CanEnter,
            reinterpret_cast<void*>(&Hook_Seat_CanEnter),
            label);
    }
    ok = ok && PatchVTableSlot(
        kRva_VSlot_ToolSeat_CanEnter,
        kRva_UHLLToolSeat_CanEnter,
        reinterpret_cast<void*>(&Hook_ToolSeat_CanEnter),
        "ToolSeat::CanEnter");

    for (size_t i = 0; i < sizeof(kRva_VSlots_SeatRole_Tank) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "TankSeat[%u]::IsRoleSupported", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SeatRole_Tank[i],
            kRva_SeatRole_Tank,
            reinterpret_cast<void*>(&Hook_SeatRole_Tank),
            label);
    }
    for (size_t i = 0; i < sizeof(kRva_VSlots_SeatRole_Veh) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "VehSeat[%u]::IsRoleSupported", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SeatRole_Veh[i],
            kRva_SeatRole_Veh,
            reinterpret_cast<void*>(&Hook_SeatRole_Veh),
            label);
    }
    for (size_t i = 0; i < sizeof(kRva_VSlots_SeatRole_Base) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "BaseSeat[%u]::IsRoleSupported", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SeatRole_Base[i],
            kRva_SeatRole_Base,
            reinterpret_cast<void*>(&Hook_SeatRole_Base),
            label);
    }
    ok = ok && PatchVTableSlot(
        kRva_VSlot_SeatRole_AVeh,
        kRva_SeatRole_AVeh,
        reinterpret_cast<void*>(&Hook_SeatRole_AVeh),
        "AVehicleSeat::IsRoleSupported");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterBot_IsLocallyControlled,
        kRva_AShooterBot_IsLocallyControlled,
        reinterpret_cast<void*>(&Hook_AShooterBot_IsLocallyControlled),
        "AShooterBot::IsLocallyControlled");

    for (size_t i = 0; i < sizeof(kRva_VSlots_BaseTank_Tick) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "BaseTank[%u]::Tick", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_BaseTank_Tick[i],
            kRva_ABaseTank_Tick,
            reinterpret_cast<void*>(&Hook_BaseTank_Tick),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_BaseTank_TakeDamage) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "BaseTank[%u]::TakeDamage", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_BaseTank_TakeDamage[i],
            kRva_ABaseTank_TakeDamage,
            reinterpret_cast<void*>(&Hook_BaseTank_TakeDamage),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_WheeledVehicle_TakeDamage) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "WheeledVehicle[%u]::TakeDamage", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_WheeledVehicle_TakeDamage[i],
            kRva_ABaseWheeledVehicle_TakeDamage,
            reinterpret_cast<void*>(&Hook_BaseWheeledVehicle_TakeDamage),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_DynamicSpawn_TakeDamage) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "DynamicSpawn[%u]::TakeDamage", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_DynamicSpawn_TakeDamage[i],
            kRva_AHLLDynamicSpawn_TakeDamage,
            reinterpret_cast<void*>(&Hook_DynamicSpawn_TakeDamage),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_ArmourWeapProj_FireWeapon,
        kRva_ArmourWeapProj_FireWeapon,
        reinterpret_cast<void*>(&Hook_ArmourWeapProj_FireWeapon),
        "AHLLArmourWeapon_Projectile::FireWeapon");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_ArmourWeapMountedHow_Fire,
        kRva_ArmourWeapMountedHow_FireWeapon,
        reinterpret_cast<void*>(&Hook_ArmourWeapMountedHow_FireWeapon),
        "AHLLArmourWeapon_MountedHowitzer::FireWeapon");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterBot_SetLifeSpan,
        kRva_AActor_SetLifeSpan,
        reinterpret_cast<void*>(&Hook_AShooterBot_SetLifeSpan),
        "AShooterBot::SetLifeSpan");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_BaseWheeledVehicle_Tick,
        kRva_ABaseWheeledVehicle_Tick,
        reinterpret_cast<void*>(&Hook_BaseWheeledVehicle_Tick),
        "ABaseWheeledVehicle::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_WheeledSub1_Tick,
        kRva_WheeledSub1_Tick,
        reinterpret_cast<void*>(&Hook_WheeledSub1_Tick),
        "WheeledVehicleSub1::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_WheeledSub2_Tick,
        kRva_WheeledSub2_Tick,
        reinterpret_cast<void*>(&Hook_WheeledSub2_Tick),
        "WheeledVehicleSub2::Tick");

    for (size_t i = 0; i < sizeof(kRva_VSlots_BaseTank_BeginPlay) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "BaseTank[%u]::BeginPlay", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_BaseTank_BeginPlay[i],
            kRva_ABaseTank_BeginPlay,
            reinterpret_cast<void*>(&Hook_BaseTank_BeginPlay),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_SPG_Tick,
        kRva_ASPG_Tick,
        reinterpret_cast<void*>(&Hook_SPG_Tick),
        "ASelfPropelledArtillery::Tick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_BaseVehicle_BeginPlay,
        kRva_ABaseVehicle_BeginPlay,
        reinterpret_cast<void*>(&Hook_BaseVehicle_BeginPlay),
        "ABaseVehicle::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_WheeledSub1_BeginPlay,
        kRva_WheeledSub1_BeginPlay,
        reinterpret_cast<void*>(&Hook_WheeledSub1_BeginPlay),
        "WheeledVehicleSub1::BeginPlay");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_WheeledSub2_BeginPlay,
        kRva_WheeledSub2_BeginPlay,
        reinterpret_cast<void*>(&Hook_WheeledSub2_BeginPlay),
        "WheeledVehicleSub2::BeginPlay");

    for (size_t i = 0; i < sizeof(kRva_VSlots_Halftrack_BeginPlay) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "Halftrack[%u]::BeginPlay", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_Halftrack_BeginPlay[i],
            kRva_Halftrack_BeginPlay,
            reinterpret_cast<void*>(&Hook_Halftrack_BeginPlay),
            label);
    }

    for (size_t i = 0; i < sizeof(kRva_VSlots_Halftrack_Tick) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "Halftrack[%u]::Tick", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_Halftrack_Tick[i],
            kRva_Halftrack_Tick,
            reinterpret_cast<void*>(&Hook_Halftrack_Tick),
            label);
    }

    ok = ok && PatchVTableSlot(
        kRva_VSlot_OffensiveGM_InitSectors,
        kRva_AOffensiveGM_InitSectors,
        reinterpret_cast<void*>(&Hook_Offensive_InitSectors),
        "AOffensiveWarfareGameMode::InitSectors");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_WarfareGM_InitSectors,
        kRva_AWarfareGM_InitSectors,
        reinterpret_cast<void*>(&Hook_Warfare_InitSectors),
        "AWarfareGameMode::InitSectors");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_MountWeaponWidget_Update,
        kRva_UHLLUseContext_MountWeapon_Update,
        reinterpret_cast<void*>(&Hook_MountWeaponWidget_Update),
        "UHLLUseContext_MountWeapon::Update");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_UseContextContainer_NativeTick,
        kRva_UHLLUseContextContainer_NativeTick,
        reinterpret_cast<void*>(&Hook_UseContextContainer_NativeTick),
        "UHLLUseContextContainer::NativeTick");

    ok = ok && PatchVTableSlot(
        kRva_VSlot_AShooterCharacter_Tick,
        kRva_AShooterCharacter_Tick,
        reinterpret_cast<void*>(&Hook_AShooterCharacter_Tick),
        "AShooterCharacter::Tick");

    for (size_t i = 0; i < sizeof(kRva_VSlots_SkelMesh_SetSkeletalMesh) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "USkelMesh[%u]::SetSkeletalMesh", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SkelMesh_SetSkeletalMesh[i],
            kRva_USkelMeshComp_SetSkeletalMesh,
            reinterpret_cast<void*>(&Hook_SkelMesh_SetSkeletalMesh),
            label);
    }
    for (size_t i = 0; i < sizeof(kRva_VSlots_SkelMesh_AllocateTransform) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "USkelMesh[%u]::AllocateTransformData", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SkelMesh_AllocateTransform[i],
            kRva_USkelMeshComp_AllocateTransformData,
            reinterpret_cast<void*>(&Hook_SkelMesh_AllocateTransformData),
            label);
    }
    for (size_t i = 0; i < sizeof(kRva_VSlots_SkelMesh_CompleteParallel) / sizeof(uintptr_t); ++i) {
        char label[64];
        std::snprintf(label, sizeof(label), "USkelMesh[%u]::CompleteParallelAnimEval", static_cast<unsigned>(i));
        ok = ok && PatchVTableSlot(
            kRva_VSlots_SkelMesh_CompleteParallel[i],
            kRva_USkelMeshComp_CompleteParallelAnim,
            reinterpret_cast<void*>(&Hook_SkelMesh_CompleteParallelAnimEval),
            label);
    }

    // Offline Engagement Bypass (Epic + Offline Steam: allow DirectoryService boot setup to complete normally
    // AND even if 100% offline/blocked still broadcast setup-complete via OnBackendDataRetrieved, then mark
    // DirectoryService + Xplay Auth READY on Press Any Button so neither offline Steam nor Epic's offline shim
    // ever triggers "A network error has occurred"!)
    if (CheckBytes(kRva_UDirSvcSetup_OnBackendRetrieved, kSig_OnBackendRetrieved, sizeof(kSig_OnBackendRetrieved)) &&
        CheckBytes(kRva_ClientEngage_CustomTick_DirChk,  kSig_CustomTickDirChk,   sizeof(kSig_CustomTickDirChk))   &&
        CheckBytes(kRva_ClientEngage_PreTravel_T17Guard, kSig_PreTravelT17Guard,  sizeof(kSig_PreTravelT17Guard))  &&
        CheckBytes(kRva_ClientEngage_SetupXplay,         kSig_SetupXplay,         sizeof(kSig_SetupXplay))         &&
        CheckBytes(kRva_ClientEngage_OnXplaySetupFailed, kSig_OnXplaySetupFailed, sizeof(kSig_OnXplaySetupFailed))) {
        static constexpr uint8_t kPatch_Nop2[2]        = { 0x90, 0x90 };
        static constexpr uint8_t kPatch_Nop16[16]      = {
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
            0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90,
        };
        static constexpr uint8_t kPatch_MovEcx2Nop3[8] = { 0xB9, 0x02, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90 };
        static constexpr uint8_t kPatch_XplayReady[11] = { 0xC7, 0x81, 0xD8, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0xC3 };
        static constexpr uint8_t kPatch_Status2[1]     = { 0x02 };
        const bool engOk =
            PatchCodeBytes(kRva_UDirSvcSetup_OnBackendRetrieved, 2,  kPatch_Nop2,        sizeof(kPatch_Nop2),        "UDirectoryServiceSetupSubsystem::OnBackendDataRetrieved") &&
            PatchCodeBytes(kRva_ClientEngage_CustomTick_DirChk,  10, kPatch_MovEcx2Nop3, sizeof(kPatch_MovEcx2Nop3), "FClientUserEngagementSubsystemDesktop::CustomTick(DirReady)") &&
            PatchCodeBytes(kRva_ClientEngage_PreTravel_T17Guard, 0,  kPatch_Nop16,       sizeof(kPatch_Nop16),       "FClientUserEngagementSubsystemDesktop::HandlePreClientTravelModify(EosId)") &&
            PatchCodeBytes(kRva_ClientEngage_SetupXplay,         0,  kPatch_XplayReady,  sizeof(kPatch_XplayReady),  "FClientUserEngagementSubsystemDesktop::SetupXplay") &&
            PatchCodeBytes(kRva_ClientEngage_OnXplaySetupFailed, 6,  kPatch_Status2,     sizeof(kPatch_Status2),     "FClientUserEngagementSubsystemDesktop::OnXplaySetupFailed");
        LogMsg("Offline Engagement Bypass (Epic+Steam): %s (DirRetr=0x%llX DirChk=0x%llX PreTravel=0x%llX SetupXplay=0x%llX)",
            engOk ? "OK" : "PARTIAL",
            static_cast<unsigned long long>(ResolveRva(kRva_UDirSvcSetup_OnBackendRetrieved)),
            static_cast<unsigned long long>(ResolveRva(kRva_ClientEngage_CustomTick_DirChk)),
            static_cast<unsigned long long>(ResolveRva(kRva_ClientEngage_PreTravel_T17Guard)),
            static_cast<unsigned long long>(ResolveRva(kRva_ClientEngage_SetupXplay)));
    } else {
        LogMsg("WARNING: Offline Engagement Bypass signature mismatch (skipped)");
    }

    // Full Loadout Deploy + All Cosmetics/DLC Unlock:
    // Patch ONLY the 7 exact CALL UHLLFunctionLibrary::IsRunningPlaytest sites inside UHLLCosmeticManager
    // and FLoadout (`E8 rel32` -> `B8 01 00 00 00` = `mov eax, 1`). Unlocks ALL loadouts (all 17 roles,
    // passes Server_ValidateDeployOptions with zero deploy countdown hang) AND ALL cosmetics (Uniforms,
    // Helmets, Heads, Weapon/Vehicle Skins, DLCs) while leaving Blueprint/Stats/Achievements callers intact!
    {
        struct UnlockCallSite { uintptr_t rva; const uint8_t* sig; const char* name; };
        const UnlockCallSite kSites[7] = {
            { kRva_Call_CosmCheckDLC_IsPlaytest,      kSig_CallCosmCheckDLC,      "CosmeticManager::CheckDLCEntitlement" },
            { kRva_Call_CosmQueryVis1_IsPlaytest,     kSig_CallCosmQueryVis1,     "CosmeticManager::QueryVisibility#1" },
            { kRva_Call_CosmQueryVis2_IsPlaytest,     kSig_CallCosmQueryVis2,     "CosmeticManager::QueryVisibility#2" },
            { kRva_Call_CosmMetRoleLvl_IsPlaytest,    kSig_CallCosmMetRoleLvl,    "Cosmetic::MetRoleLevelRequirements" },
            { kRva_Call_LoadoutCanUse_IsPlaytest,     kSig_CallLoadoutCanUse,     "FLoadout::CanPlayerUseItem" },
            { kRva_Call_LoadoutMetPlrLvl_IsPlaytest,  kSig_CallLoadoutMetPlrLvl,  "FLoadout::MetPlayerLevelRequirement" },
            { kRva_Call_LoadoutMetRoleLvl_IsPlaytest, kSig_CallLoadoutMetRoleLvl, "FLoadout::MetRoleLevelRequirement" },
        };
        static constexpr uint8_t kPatch_MovEax1[5] = { 0xB8, 0x01, 0x00, 0x00, 0x00 };
        int matched = 0, patched = 0;
        for (int i = 0; i < 7; ++i) {
            if (CheckBytes(kSites[i].rva, kSites[i].sig, 16)) {
                ++matched;
                if (PatchCodeBytes(kSites[i].rva, 0, kPatch_MovEax1, sizeof(kPatch_MovEax1), kSites[i].name)) {
                    ++patched;
                }
            } else {
                LogMsg("WARNING: Unlock call-site signature mismatch: %s (RVA=0x%llX)",
                    kSites[i].name, static_cast<unsigned long long>(ResolveRva(kSites[i].rva)));
            }
        }
        LogMsg("Full Loadouts & Cosmetics Unlock (7 targeted sites): %d/%d patched", patched, matched);
    }

    // OBS AdminCam RconLog NULL-pointer crash guard (Steam 0x00B08090 / Epic 0x00B080A0):
    // Prevents LeaveAdminCamera (on Leave Server / Quit / Death / Map Travel) and Server_AdminCamera (LAN client)
    // from calling EnterCriticalSection(NULL) when DedicatedServer-only FHLLRconLog is uninitialized on ListenServer!
    if (CheckBytes(kRva_RconLog_LogAdminCam, kSig_RconLogAdminCam, sizeof(kSig_RconLogAdminCam))) {
        static constexpr uint8_t kPatch_Ret[1] = { 0xC3 };
        const bool obsLogSkipOk = PatchCodeBytes(kRva_RconLog_LogAdminCam, 0,
            kPatch_Ret, sizeof(kPatch_Ret), "FHLLRconLog::LogAdminCamera(ListenServerNullGuard)");
        LogMsg("[OBS-CAM] RconLog null-crash guard: %s (RVA=0x%llX)",
            obsLogSkipOk ? "OK" : "FAILED",
            static_cast<unsigned long long>(ResolveRva(kRva_RconLog_LogAdminCam)));
    } else {
        LogMsg("[OBS-CAM] WARNING: FHLLRconLog::LogAdminCamera signature mismatch (skipped)");
    }

    // Cross-platform Steam<->Epic LAN/PvE ListenServer crash guard (Steam 0x00B30050 / Epic 0x00B30B40):
    // Prevents FUserManagerEOS::QueryUserInfo from blind-casting a joining Steam client's FUniqueNetIdSteam
    // as FUniqueNetIdEOS inside AShooterGameMode::CheckPlayerGlobalBanStatus!
    if (CheckBytes(kRva_AShooterGM_CheckGlobalBanStatus, kSig_GMCheckGlobalBanStatus,
                   sizeof(kSig_GMCheckGlobalBanStatus))) {
        static constexpr uint8_t kPatch_Ret[1] = { 0xC3 };
        const bool banSkipOk = PatchCodeBytes(kRva_AShooterGM_CheckGlobalBanStatus, 0,
            kPatch_Ret, sizeof(kPatch_Ret), "AShooterGameMode::CheckPlayerGlobalBanStatus(OfflineSkip)");
        LogMsg("Cross-platform CheckPlayerGlobalBanStatus skip: %s (RVA=0x%llX)",
            banSkipOk ? "OK" : "FAILED",
            static_cast<unsigned long long>(ResolveRva(kRva_AShooterGM_CheckGlobalBanStatus)));
    } else {
        LogMsg("WARNING: AShooterGameMode::CheckPlayerGlobalBanStatus signature mismatch (skipped)");
    }

    // ListenServer PlayerMapReplicator Activation (Steam 0x00A96BE6 / Epic 0x00A96BF6):
    // Vanilla AHLLMapData_Player::SetUsePlayerMapReplicator gates on `GetNetMode() == NM_DedicatedServer (1)`,
    // preventing remote LAN/PvE clients from receiving any friendly or enemy infantry icons on the tactical map!
    // Patching `cmp eax, 1; jne +0x83` -> `nop; test al, 3; jpe +0x83` activates PlayerMapReplicator on BOTH
    // NM_DedicatedServer (1) and NM_ListenServer (2), while skipping NM_Standalone (0) and NM_Client (3).
    if (CheckBytes(kRva_MapDataPlayer_SetUseMapRep_NetMode, kSig_MapDataPlayer_SetUseMapRep_NetMode,
                   sizeof(kSig_MapDataPlayer_SetUseMapRep_NetMode))) {
        static constexpr uint8_t kPatch_AllowListenMapRep[9] = {
            0x90, 0xA8, 0x03, 0x0F, 0x8A, 0x83, 0x00, 0x00, 0x00,
        };
        const bool repOk = PatchCodeBytes(kRva_MapDataPlayer_SetUseMapRep_NetMode, 0,
            kPatch_AllowListenMapRep, sizeof(kPatch_AllowListenMapRep),
            "AHLLMapData_Player::SetUsePlayerMapReplicator(ListenServer)");
        LogMsg("ListenServer PlayerMapReplicator patch: %s (RVA=0x%llX)",
            repOk ? "OK" : "FAILED",
            static_cast<unsigned long long>(ResolveRva(kRva_MapDataPlayer_SetUseMapRep_NetMode)));
    } else {
        LogMsg("WARNING: PlayerMapReplicator NetMode signature mismatch (skipped)");
    }

    // UHLLGoreComponent::SetBloodTrailState null DismembermentData (+0xB0) crash guard (Steam 0x00B95A30 / Epic 0x00B966B0):
    // Eliminates client-join EXCEPTION_ACCESS_VIOLATION (reading 0x00000040) in UpdateTrail_Bleeding,
    // UpdateTrail_Dismemberment, and SpawnBloodPool on replicated AShooterBot pawns while leaving human gore untouched.
    if (CheckBytes(kRva_UHLLGoreComp_SetBloodTrailState, kSig_GoreCompSetBloodTrailState,
                   sizeof(kSig_GoreCompSetBloodTrailState))) {
        const uintptr_t fnRva = ResolveRva(kRva_UHLLGoreComp_SetBloodTrailState);
        const uint8_t* fnAddr = reinterpret_cast<const uint8_t*>(g_gameBase + fnRva);
        void* tramp = VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (tramp) {
            auto* tb = reinterpret_cast<uint8_t*>(tramp);
            // Copy first 17 position-independent prologue bytes + absolute jump back to fnAddr + 17
            std::memcpy(tb, fnAddr, 17);
            tb[17] = 0xFF; tb[18] = 0x25; tb[19] = 0x00; tb[20] = 0x00; tb[21] = 0x00; tb[22] = 0x00;
            const uint64_t resumeAddr = reinterpret_cast<uint64_t>(fnAddr + 17);
            std::memcpy(tb + 23, &resumeAddr, 8);
            FlushInstructionCache(GetCurrentProcess(), tb, 32);
            g_trampSetBloodTrail       = tramp;
            g_fnOrigSetBloodTrailState = reinterpret_cast<FnSetBloodTrailState>(tramp);

            uint8_t detour[17];
            detour[0] = 0xFF; detour[1] = 0x25; detour[2] = 0x00; detour[3] = 0x00; detour[4] = 0x00; detour[5] = 0x00;
            const uint64_t hookAddr = reinterpret_cast<uint64_t>(&Hook_UHLLGoreComponent_SetBloodTrailState);
            std::memcpy(detour + 6, &hookAddr, 8);
            detour[14] = 0x90; detour[15] = 0x90; detour[16] = 0x90;
            const bool goreOk = PatchCodeBytes(kRva_UHLLGoreComp_SetBloodTrailState, 0,
                detour, sizeof(detour), "UHLLGoreComponent::SetBloodTrailState(NullGuard)");
            if (!goreOk) {
                g_fnOrigSetBloodTrailState = nullptr;
                VirtualFree(g_trampSetBloodTrail, 0, MEM_RELEASE);
                g_trampSetBloodTrail = nullptr;
            }
            LogMsg("UHLLGoreComponent::SetBloodTrailState null-data guard: %s (RVA=0x%llX)",
                goreOk ? "OK" : "FAILED", static_cast<unsigned long long>(fnRva));
        }
    } else {
        LogMsg("WARNING: UHLLGoreComponent::SetBloodTrailState signature mismatch (skipped)");
    }

    if (!ok) {
        LogMsg("ERROR: One or more VTable patches failed; rolling back.");
        RestoreAllPatches();
        return false;
    }

    g_installed = true;
    SetFixEnvFlag("1");
    LogMsg("SUCCESS: Installed %u VTable hooks + %u code patches (HLL_BOTFIX_ACTIVE=1).",
        static_cast<unsigned>(g_patchCount), static_cast<unsigned>(g_codePatchCount));
    return true;
}

} // namespace

namespace HLLBotFix {

ScopedSuppressBotLocalCtrl::ScopedSuppressBotLocalCtrl()  { ++g_suppressBotLocalCtrl; }
ScopedSuppressBotLocalCtrl::~ScopedSuppressBotLocalCtrl() { --g_suppressBotLocalCtrl; }

} // namespace HLLBotFix

// ---------------------------------------------------------------------------
// UE4SS C++ Mod Exports (start_mod / uninstall_mod)
// ---------------------------------------------------------------------------
extern "C" {

__declspec(dllexport) void* start_mod() {
    InitLogPath();
    LogMsg("start_mod() invoked by UE4SS.");

    HMODULE hUE4SS = GetModuleHandleW(L"UE4SS.dll");
    if (!hUE4SS) {
        LogMsg("ERROR: UE4SS.dll not loaded in process.");
        return nullptr;
    }

    auto fnCtor = reinterpret_cast<FnModBaseCtor>(reinterpret_cast<void*>(GetProcAddress(hUE4SS, "??0CppUserModBase@RC@@QEAA@XZ")));
    g_fnCppModDtor = reinterpret_cast<FnModBaseDtor>(reinterpret_cast<void*>(GetProcAddress(hUE4SS, "??1CppUserModBase@RC@@UEAA@XZ")));
    if (!fnCtor || !g_fnCppModDtor) {
        LogMsg("ERROR: Failed to resolve RC::CppUserModBase ctor/dtor from UE4SS.dll.");
        return nullptr;
    }

    // Allocate with generous headroom (exact sizeof(RC::CppUserModBase) == 0xC0 in UE4SS v4.0.0)
    void* modObj = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x100);
    if (!modObj) {
        LogMsg("ERROR: HeapAlloc failed for CppUserModBase.");
        return nullptr;
    }

    // Construct using UE4SS.dll's own constructor for 100% exact vtable + std::wstring ABI
    fnCtor(modObj);

    if (!InstallHooks()) {
        LogMsg("WARNING: Hooks were not installed; mod stays loaded in inert state.");
    }

    return modObj;
}

__declspec(dllexport) void uninstall_mod(void* mod) {
    const auto& ai = HLLAI::GetStats();
    const auto& tk = HLLTank::GetStats();
    LogMsg("uninstall_mod() invoked (destroyed=%lld, inactive=%lld, restart=%lld, sectorInit=%lld, sectorUpd=%lld, playerMap=%lld, espIcon=%lld, vehIcons=%lld, spawnIcons=%lld, multiDrop=%lld, freeStruct=%lld, deployRescue=%lld, howitzerVfx=%lld, botAimFix=%lld, seatEvict=%lld, bodyHitSfx=%lld, dismGuard=%lld, aiTicks=%lld, vaults=%lld/%lld, bypass=%lld, unstuck=%lld, navTiles=%d, navAgents=%d, shots=%lld, atShots=%lld, stFlips=%lld, smokes=%lld, smokeSup=%lld, moveNoneBlk=%lld, bots=%d, tankTicks=%lld, tanks=%d, tkAP=%lld(h=%lld/m=%lld), tkHE=%lld(h=%lld/m=%lld), tkBal=%lld, tkTurret=%lld, tkMaxSpd=%.0f, tkMaxRpm=%.0f).",
        static_cast<long long>(g_destroyedCalls),
        static_cast<long long>(g_inactiveCalls),
        static_cast<long long>(g_restartCalls),
        static_cast<long long>(g_sectorInitCalls),
        static_cast<long long>(g_sectorUpdateCalls),
        static_cast<long long>(g_playerMapCompCalls),
        static_cast<long long>(g_espIconCalls),
        static_cast<long long>(g_mapVehIconCalls),
        static_cast<long long>(g_mapSpawnIconCalls),
        static_cast<long long>(g_multiDropCalls),
        static_cast<long long>(g_freeStructCalls),
        static_cast<long long>(g_deployRescueCalls),
        static_cast<long long>(g_howitzerVfxCalls),
        static_cast<long long>(g_botAimFixCalls),
        static_cast<long long>(g_seatEvictCalls),
        static_cast<long long>(g_bodyHitSoundCalls),
        static_cast<long long>(g_dismemberNullGuards),
        static_cast<long long>(ai.ticks),
        static_cast<long long>(ai.nativeVaults),
        static_cast<long long>(ai.vaultStops),
        static_cast<long long>(ai.bypassTriggers),
        static_cast<long long>(ai.unstuckFixes),
        static_cast<int>(ai.navTiles),
        static_cast<int>(ai.navAgents),
        static_cast<long long>(ai.shotsTriggered),
        static_cast<long long>(ai.atShots),
        static_cast<long long>(ai.stanceFlips),
        static_cast<long long>(ai.smokesThrown),
        static_cast<long long>(ai.smokeSuppress),
        static_cast<long long>(ai.moveNoneBlocked),
        static_cast<int>(ai.lastActiveBots),
        static_cast<long long>(tk.ticks),
        static_cast<int>(tk.activeTanks),
        static_cast<long long>(tk.nativeApShots),
        static_cast<long long>(tk.apHits),
        static_cast<long long>(tk.apMisses),
        static_cast<long long>(tk.nativeHeShots),
        static_cast<long long>(tk.heHits),
        static_cast<long long>(tk.heMisses),
        static_cast<long long>(tk.balanceTriggers),
        static_cast<long long>(tk.turretUpdates),
        tk.maxFwdSpeedCms,
        tk.maxEngineRpm);
    LogMsg("HLLBotFix uninstall summary: botLocalSup=%lld botAudio3P=%lld corpseFast=%lld mapCull=%lld autoLayout=%lld autoAdvance=%lld timerTicks=%lld timerEnds=%lld pinnedAssets=%lld mountUiBlk=%lld mountCtxScrub=%lld mountCharScrub=%lld dispCtxScrub=%lld skelCstRepair=%lld loadoutsUnl=%lld tankFadeClr=%lld vehIgnClamp=%lld clearTk=%lld multiDive=%lld multiStrafe=%lld cmdMax=%d tkGodBlk=%lld grDmgBlk=%lld grDmgAlw=%lld tkNoRel=%lld teamSw=%lld upgZero=%lld hamFast=%lld disp638=%lld satFree=%lld",
        static_cast<long long>(g_botLocalCtrlSuppressed),
        static_cast<long long>(g_botAudioCache3PForced),
        static_cast<long long>(g_corpseFastCleanups),
        static_cast<long long>(g_mapIconsCulled),
        static_cast<long long>(g_autotestLayoutCalls),
        static_cast<long long>(g_autotestAdvanceCalls),
        static_cast<long long>(g_defaultTimerTicks),
        static_cast<long long>(g_defaultTimerMatchEnds),
        static_cast<long long>(g_pinnedAssetTotalCount),
        static_cast<long long>(g_mountUiBlocks),
        static_cast<long long>(g_mountContainerScrubs),
        static_cast<long long>(g_mountCharTickScrubs),
        static_cast<long long>(g_dispenserCtxScrubs),
        static_cast<long long>(g_skelTransformRepairs),
        static_cast<long long>(g_loadoutsUnlockedTotal),
        static_cast<long long>(g_tankOpticFadeClears),
        static_cast<long long>(g_vehIgnitionClamps),
        static_cast<long long>(g_clearTanksCalls),
        static_cast<long long>(g_multiDiveBombCalls),
        static_cast<long long>(g_multiStrafeCalls),
        g_cfgCmdMaxStrikes,
        static_cast<long long>(g_playerTankGodBlocks),
        static_cast<long long>(g_grBombTankBlocks),
        static_cast<long long>(g_grBombTankAllows),
        static_cast<long long>(g_playerTankAmmoNoReloadShots),
        static_cast<long long>(g_freeTeamSwitchCalls),
        static_cast<long long>(g_freeBuildUpgradeDataCount),
        static_cast<long long>(g_freeBuildHammerFastCount),
        static_cast<long long>(g_freeBuildSlot638Count),
        static_cast<long long>(g_freeSatchelPlaceCount));
    UnpinAllMatchAssets("uninstall_mod");
    HLLNav::SetWaterCheckCallback(nullptr);
    ResetWaterAndGrSiteState(true);
    HLLNav::FlushDiskCache(true);
    HLLTank::Reset();
    HLLAI::Reset();
    RestoreAllPatches();
    CloseLogFileHandle();
    if (mod) {
        if (g_fnCppModDtor) {
            g_fnCppModDtor(mod);
        }
        HeapFree(GetProcessHeap(), 0, mod);
    }
}

} // extern "C"

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_selfModule = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (lpvReserved == nullptr && g_installed) {
            RestoreAllPatches();
        }
        CloseLogFileHandle();
        if (g_logLockInit) {
            DeleteCriticalSection(&g_logLock);
            g_logLockInit = false;
        }
    }
    return TRUE;
}
