// =============================================================================
// HLLBotFix Native C++ AI Engine (UE4.25 ListenServer)
//
// Complete engine-native replacement for Lua AI:
//   - Native UShooterCharacterMovement (MOVE_Walking + RVO crowd avoidance)
//   - Native UHLLCharacterAnimInstance (velocity/sprint/crouch/prone/ADS/AimOffset)
//   - Native UVaultingComponent + UShooterCharacterMovement::StartVaulting
//     (fences, walls, hedgerows, trenches) + fast C++ deep-trench climb fallback
//   - Native C++ UWorld::LineTraceSingleByChannel (0x024096B0) physics rays
//   - Shared 4m spatial obstacle cache + budgeted local C++ A* + 8-dir steering
//   - Stable squad lanes, staggered flank approaches and timed overwatch
//   - Unified Single-Player Tactical Director:
//       * Offensive Mode: all squads assigned to the active Strongpoint
//       * Warfare Mode:   consolidate -> 1/2/3 squad probes + urgent defense recall
//       * Skirmish Mode:  multi-directional approach to one Strongpoint
//   - Native weapon fire after aim settles, full pose refresh for nearby bots
// =============================================================================

#include "ai_engine.h"
#include "binary_profile.h"
#include "ai_perf.h"
#include "ai_significance.h"
#include "ai_spatial_grid.h"
#include "nav_recast.h"
#include "tank_engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <queue>
#include <unordered_map>
#include <vector>

namespace HLLAI {

namespace {

constexpr float kPi     = 3.14159265358979323846f;
constexpr float kTwoPi  = 6.28318530717958647692f;
constexpr float kRadDeg = 57.2957795130823208768f;
constexpr float kDegRad = 0.01745329251994329577f;

// ---------------------------------------------------------------------------
// Verified RVAs in HLL-Win64-Shipping.exe (UE 4.25 Shipping, 76,779,008 bytes)
// ---------------------------------------------------------------------------
constexpr uintptr_t kRva_SetRunning            = 0x00BE9760; // AShooterCharacter::SetRunning(bool, bool)
constexpr uintptr_t kRva_SetTargeting          = 0x00BE9C80; // AShooterCharacter::SetTargeting(bool)
constexpr uintptr_t kRva_OnRep_Stance          = 0x00BDD930; // AShooterCharacter::OnRep_CharacterStance(uint8 prev)
constexpr uintptr_t kRva_SetMoveBlocked        = 0x00BE9410; // AShooterCharacter::SetMovementBlockedByAnimation(bool)
constexpr uintptr_t kRva_VaultScan             = 0x00BB2C60; // UVaultingComponent::ScanForObstacle(bool, TOptional<FVector>*)
constexpr uintptr_t kRva_VaultCan              = 0x00BB12E0; // UVaultingComponent::CanVault()
constexpr uintptr_t kRva_StartVault            = 0x00BFAC50; // UShooterCharacterMovement::StartVaulting(float thick, float h, uint8 type)
constexpr uintptr_t kRva_LineTrace             = 0x024096B0; // UWorld::LineTraceSingleByChannel
constexpr uintptr_t kRva_DefaultRespParam      = 0x0472C160; // FCollisionResponseParams::DefaultResponseParam
constexpr uintptr_t kRva_WeapStartFire         = 0x00E558B0; // AShooterWeapon::ServerStartFire_Impl
constexpr uintptr_t kRva_WeapStopFire          = 0x00E56130; // AShooterWeapon::ServerStopFire_Impl
constexpr uintptr_t kRva_WeapMeleeHitNotify    = 0x00E67CA0; // AShooterWeapon_Melee::OnMeleeAttackHitNotifyTriggered (Epic 0x00E67330)
constexpr uintptr_t kRva_WeapHandleFiring      = 0x00E4C380; // AShooterWeapon::HandleFiring
constexpr uintptr_t kRva_WeapHasAmmo           = 0x00E4C820; // AShooterWeapon::HasAmmo
constexpr uintptr_t kRva_WeapGetAmmoInClip     = 0x00E4AAD0; // AShooterWeapon::GetCurrentAmmoInClip
constexpr uintptr_t kRva_WeakObjGet            = 0x012D4130; // FWeakObjectPtr::Get()
constexpr uintptr_t kRva_BotStaticClass        = 0x00F4F830; // AShooterBot::StaticClass()
constexpr uintptr_t kRva_CharStaticClass       = 0x00F51CF0; // AShooterCharacter::StaticClass()
constexpr uintptr_t kRva_PSStaticClass         = 0x00F746B0; // AShooterPlayerState::StaticClass()
constexpr uintptr_t kRva_WeaponStaticClass     = 0x00F7AD00; // AShooterWeapon::StaticClass()
constexpr uintptr_t kRva_K2_SetActorLocation   = 0x02303350; // AActor::K2_SetActorLocation
constexpr uintptr_t kRva_GUObjectArray         = 0x0460F740; // FUObjectArray::ObjObjects.Objects
constexpr uintptr_t kRva_GUObjectCount         = 0x0460F754; // FUObjectArray::ObjObjects.NumElements
constexpr uintptr_t kRva_bNamePoolInitialized  = 0x045E3730; // FNamePool initialized flag
constexpr uintptr_t kRva_NamePoolData          = 0x045E3740; // FNamePool blocks

// Verified 16-byte function entry signatures
constexpr uint8_t kSig_SetRunning[]      = { 0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x0F, 0xB6, 0x81, 0x24, 0x06, 0x00, 0x00, 0x48, 0x8B, 0xF9 };
constexpr uint8_t kSig_SetTargeting[]    = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_OnRep_Stance[]    = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0x30, 0x03, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0x44 };
constexpr uint8_t kSig_SetMoveBlocked[]  = { 0x44, 0x8B, 0x81, 0x78, 0x08, 0x00, 0x00, 0x41, 0x83, 0xE0, 0xFE, 0x0F, 0xB6, 0xC2, 0x44, 0x0B };
constexpr uint8_t kSig_VaultScan[]       = { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8B };
constexpr uint8_t kSig_VaultCan[]        = { 0x0F, 0xB6, 0x81, 0x10, 0x01, 0x00, 0x00, 0x24, 0x01, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC };
constexpr uint8_t kSig_StartVault[]      = { 0x4C, 0x8B, 0xDC, 0x55, 0x53, 0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0x80, 0x48, 0x81, 0xEC, 0x80 };
constexpr uint8_t kSig_LineTrace[]       = { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x56, 0x57, 0x41, 0x56, 0x48 };
constexpr uint8_t kSig_WeapStartFire[]   = { 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0x0F, 0xB6, 0xF2 };
constexpr uint8_t kSig_WeapStopFire[]    = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80 };
constexpr uint8_t kSig_WeapMeleeHitNotify[] = { 0x4C, 0x8B, 0xDC, 0x55, 0x49, 0x8D, 0xAB, 0x38, 0xFF, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0xC0, 0x01 };
constexpr uint8_t kSig_WeapHandleFiring[]= { 0x40, 0x55, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB1, 0x48, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00, 0x48 };
constexpr uint8_t kSig_WeapHasAmmo[]     = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x8B, 0x89, 0xD0, 0x03, 0x00, 0x00, 0x8B };
constexpr uint8_t kSig_WeapGetAmmo[]     = { 0x48, 0x83, 0xEC, 0x28, 0xF6, 0x81, 0xD0, 0x03, 0x00, 0x00, 0x01, 0x74, 0x13, 0xE8, 0x4E, 0xFF };
constexpr uint8_t kSig_WeakObjGet[]      = { 0x44, 0x8B, 0x41, 0x04, 0x45, 0x85, 0xC0, 0x74, 0x5C, 0x8B, 0x09, 0x85, 0xC9, 0x78, 0x56, 0x3B };
constexpr uint8_t kSig_BotStaticClass[]  = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x4F, 0xA4, 0x58 };
constexpr uint8_t kSig_K2SetActorLoc[]   = { 0x48, 0x81, 0xEC, 0xF8, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x89, 0x30, 0x01, 0x00, 0x00, 0x45, 0x33 };
// AShooterBot::FaceRotation (RInterpTo actor yaw toward control rotation) - AShooterBot VTable +0x6F0
constexpr uintptr_t kRva_BotFaceRotation       = 0x009EF880;
constexpr uintptr_t kRva_VSlot_BotFaceRotation = 0x033561B8 + 0x6F0;
constexpr uint8_t kSig_BotFaceRotation[] = { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x70, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90 };
// ACharacter::FaceRotation (direct velocity-aligned yaw lock during running, zero double-lag drift)
constexpr uintptr_t kRva_CharFaceRotation      = 0x02761FF0;
constexpr uint8_t kSig_CharFaceRotation[] = { 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x44, 0x8B, 0x81, 0x28, 0x02, 0x00 };
// UShooterCharacterMovement::SetWantsToProne(bool): bWantsToCrouch(+0x388 bit4) + bWantsToProne(+0x6E4 bit2)
constexpr uintptr_t kRva_CMCSetWantsProne      = 0x00BFB320;
constexpr uint8_t kSig_CMCSetWantsProne[] = { 0x44, 0x0F, 0xB6, 0x81, 0x88, 0x03, 0x00, 0x00, 0x0F, 0xB6, 0xC2, 0xC0, 0xE0, 0x04, 0x41, 0x80 };
// UHLLCharacterAnimInstance::StaticClass, NativeInitializeAnimation, OnWeaponChanged & Vault events
constexpr uintptr_t kRva_Anim3PStaticClass     = 0x00EC4D40;
constexpr uint8_t kSig_Anim3PStaticClass[] = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0x8C, 0x60 };
constexpr uintptr_t kRva_Anim3PNativeInit      = 0x00B78770;
constexpr uint8_t kSig_Anim3PNativeInit[]  = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uintptr_t kRva_Anim3POnWeaponChanged = 0x00B78960;
constexpr uint8_t kSig_Anim3POnWeaponChanged[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x49 };
constexpr uintptr_t kRva_Anim3PStartVault      = 0x00EC54B0;
constexpr uint8_t kSig_Anim3PStartVault[]  = { 0x40, 0x53, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0x05, 0xBA, 0xE3, 0x5C, 0x03, 0x48, 0x33 };
// UHLLThirdPersonAnimInstance::OnFinishedVaulting (0x00EC5290, 0 extra args)
// Exits ABP_Rifleman_TPP_V2's Vaulting state machine cleanly back to Locomotion (0x00EC5510 was OnWeaponAttachmentStateChanged!).
constexpr uintptr_t kRva_Anim3PFinishVault     = 0x00EC5290;
constexpr uint8_t kSig_Anim3PFinishVault[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x15, 0xFF, 0x86, 0x60 };
// UShooterCharacterMovement::EndVaulting (clears bIsVaulting +0x6E8 bit0 & re-attaches Mesh3P to CapsuleComponent)
constexpr uintptr_t kRva_EndVaulting           = 0x00BF9CD0;
constexpr uint8_t kSig_EndVaulting[]       = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0xE8, 0x06, 0x00, 0x00, 0x01, 0x48, 0x8B, 0xD9 };
// Native HLL Smoke Grenades: AShooterWeapon_Grenade & AHLLGrenadeSmokeEffect
constexpr uintptr_t kRva_GrenadeWeapClass      = 0x00F7EB10;
constexpr uint8_t kSig_GrenadeWeapClass[]  = { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0x2D, 0xEE, 0x55, 0x03, 0x48, 0x85, 0xC0, 0x75, 0x1A };
constexpr uintptr_t kRva_ReleaseGrenadeThrow   = 0x00E5FE20;
constexpr uint8_t kSig_ReleaseGrenadeThrow[] = { 0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0xA0, 0x48, 0x81, 0xEC, 0x60 };
constexpr uintptr_t kRva_SmokeEffectClass      = 0x00ED9790;
constexpr uint8_t kSig_SmokeEffectClass[]  = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x55, 0x5F };
// Native weapon equip for AntiTank launcher switching (works directly on AShooterBot, unlike EquipSlot which requires SPC!):
// AShooterCharacter::EquipWeapon(AShooterWeapon* NewWeapon, bool bPlayAnim)
constexpr uintptr_t kRva_CharEquipWeapon       = 0x00BCAED0;
constexpr uint8_t kSig_CharEquipWeapon[]   = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48 };
// Round 3 RE-verified RVAs: AT projectile CDO ballistics, tank hull bounds, and AI-safe native weapon reload
constexpr uintptr_t kRva_WeapProjStaticClass      = 0x00F828D0; // AShooterWeapon_Projectile::StaticClass()
constexpr uint8_t kSig_WeapProjStaticClass[]      = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0xB8, 0x55 };
constexpr uintptr_t kRva_WeapTravelStaticClass    = 0x00F83130; // AShooterWeapon_TravelTime::StaticClass()
constexpr uint8_t kSig_WeapTravelStaticClass[]    = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0xB1, 0x55 };
constexpr uintptr_t kRva_WeapBallisticStaticClass = 0x00F7CF70; // AShooterWeapon_Ballistic::StaticClass()
constexpr uint8_t kSig_WeapBallisticStaticClass[] = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x37, 0x06, 0x56 };
constexpr uintptr_t kRva_ShooterProjStaticClass   = 0x00F774E0; // AShooterProjectile::GetPrivateStaticClass()
constexpr uint8_t kSig_ShooterProjStaticClass[]   = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x58, 0x56 };
constexpr uintptr_t kRva_ProjMoveStaticClass      = 0x02AE9140; // UProjectileMovementComponent::GetPrivateStaticClass()
constexpr uint8_t kSig_ProjMoveStaticClass[]      = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0x55, 0xC7 };
constexpr uintptr_t kRva_HllBulletStaticClass     = 0x00EF4220; // UHLLProjectile_Bullet::StaticClass()
constexpr uint8_t kSig_HllBulletStaticClass[]     = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x2F, 0xCF, 0x5D };
constexpr uintptr_t kRva_GetActorBounds           = 0x022F8D90; // AActor::GetActorBounds(bool bOnlyColliding, FVector&, FVector&, bool bIncludeChild)
constexpr uint8_t kSig_GetActorBounds[]           = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x01, 0x80, 0xF2, 0x01 };
constexpr uintptr_t kRva_WeapCanFire              = 0x00E46FE0; // AShooterWeapon::CanFire()
constexpr uint8_t kSig_WeapCanFire[]              = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x4C, 0x8D, 0x44, 0x24, 0x30, 0x48, 0x8B };
constexpr uintptr_t kRva_WeapCanReload            = 0x00E47110; // AShooterWeapon::CanReload()
constexpr uint8_t kSig_WeapCanReload[]            = { 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20 };
// NOTE: 0x00E54B00 is AShooterWeapon::SpawnReloadEject (called by UseAmmo after NULL PC crash at 0x00E56FC9).
// Real AShooterWeapon::StartReload(bool bFromReplication, bool bForced) is 0x00E55D60 (VTable +0x6A0);
// safe on AShooterAIController strictly when guarded by CanReload() == true && reserve > 0 (skips 0x00C7FF60 HUD path).
constexpr uintptr_t kRva_WeapStartReload          = 0x00E55D60; // AShooterWeapon::StartReload(bool, bool)
constexpr uint8_t kSig_WeapStartReload[]          = { 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20 };
constexpr uintptr_t kRva_WeapGetCurrentAmmo       = 0x00E4AA30; // AShooterWeapon::GetCurrentAmmo()
constexpr uint8_t kSig_WeapGetCurrentAmmo[]       = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0xD0, 0x03, 0x00, 0x00, 0x01, 0x48, 0x8B, 0xD9 };
constexpr uintptr_t kRva_WeapIsReloading          = 0x00E4D3F0; // AShooterWeapon::IsReloading()
constexpr uint8_t kSig_WeapIsReloading[]          = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0xC2, 0xFE, 0xFF, 0xFF, 0x84, 0xC0 };
constexpr uintptr_t kRva_WeapGetMuzzleLoc         = 0x00E4BB00; // AShooterWeapon::GetMuzzleLocation(FVector* out)
constexpr uint8_t kSig_WeapGetMuzzleLoc[]         = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9 };
constexpr uintptr_t kRva_MoveCompGetGravityZ      = 0x02457A30; // UMovementComponent::GetGravityZ()
constexpr uint8_t kSig_MoveCompGetGravityZ[]      = { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x01, 0xFF, 0x90, 0x30, 0x04, 0x00, 0x00, 0x48, 0x85, 0xC0 };
// Round 6 RE-verified RVAs: disable AShooterAIController::Tick (0x009EEEC0, VTable +0x450) which spams
// SetMovementMode(MOVE_None=0) every frame -> redirected to MOVE_Walking(1) -> killed 100% of vaults & zeroed fall VelZ!
constexpr uintptr_t kRva_ActorSetTickEnabled      = 0x0230BA80; // AActor::SetActorTickEnabled(bool bEnabled)
constexpr uint8_t kSig_ActorSetTickEnabled[]      = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x41, 0x32, 0x02, 0x0F, 0xB6 };
constexpr uintptr_t kRva_ActorIsTickEnabled       = 0x023021A0; // AActor::IsActorTickEnabled()
constexpr uint8_t kSig_ActorIsTickEnabled[]       = { 0x80, 0x79, 0x33, 0x00, 0x0F, 0x95, 0xC0, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC };
constexpr uintptr_t kRva_CompSetTickEnabled       = 0x024387E0; // UActorComponent::SetComponentTickEnabled(bool bEnabled) (virtual vt+0x340)
constexpr uint8_t kSig_CompSetTickEnabled[]       = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x41, 0x3A, 0x02, 0x0F, 0xB6 };
// Item 5: Native UE4.25 Render/Physics Offload RVAs (verified from HLL-Win64-Shipping.exe)
constexpr uintptr_t kRva_PrimSetCastShadow        = 0x02466A30; // UPrimitiveComponent::SetCastShadow(uint8 bCastShadow)
constexpr uint8_t kSig_PrimSetCastShadow[]        = { 0x44, 0x0F, 0xB6, 0x81, 0x0B, 0x02, 0x00, 0x00, 0x41, 0x0F, 0xB6, 0xC0, 0xC0, 0xE8, 0x03, 0x24 };
constexpr uintptr_t kRva_SkinnedSetForcedLOD      = 0x024B3330; // USkinnedMeshComponent::SetForcedLOD(int32 NewForcedLOD, 1-based)
constexpr uint8_t kSig_SkinnedSetForcedLOD[]      = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x8B, 0x89, 0x40, 0x05, 0x00, 0x00, 0x33, 0xC0, 0x48 };

// ---------------------------------------------------------------------------
// Verified UE4.25 / HLL Memory Structs & Offsets
// ---------------------------------------------------------------------------
struct FVector {
    float X = 0.0f, Y = 0.0f, Z = 0.0f;
};
struct FRotator {
    float Pitch = 0.0f, Yaw = 0.0f, Roll = 0.0f;
};
struct FOptionalVector {
    FVector Value{};
    uint8_t bIsSet = 0;
    uint8_t Pad[3]{};
};

template <typename T>
struct TArrayRaw {
    T*      Data;
    int32_t Num;
    int32_t Max;
};

struct alignas(8) FCollisionQueryParams_UE425 {
    uint64_t TraceTag = 0;                 // +0x00
    uint64_t OwnerTag = 0;                 // +0x08
    uint8_t  bTraceComplex = 0;            // +0x10
    uint8_t  bFindInitialOverlaps = 1;     // +0x11
    uint8_t  bReturnFaceIndex = 0;         // +0x12
    uint8_t  bReturnPhysicalMaterial = 0;  // +0x13
    uint8_t  bIgnoreBlocks = 0;            // +0x14
    uint8_t  bIgnoreTouches = 0;           // +0x15
    uint8_t  bSkipNarrowPhase = 0;         // +0x16
    uint8_t  Pad17 = 0;                    // +0x17
    uint32_t MobilityType = 0;             // +0x18
    uint8_t  bIgnoreMask = 0;              // +0x1C
    uint8_t  Pad1D = 0;                    // +0x1D
    uint8_t  bComponentListUnique = 1;     // +0x1E
    uint8_t  Pad1F = 0;                    // +0x1F
    uint32_t InlineComps[8]{};             // +0x20..+0x3F
    void*    CompHeapPtr = nullptr;        // +0x40
    int32_t  CompNum = 0;                  // +0x48
    int32_t  CompMax = 8;                  // +0x4C
    uint32_t InlineActors[4]{};            // +0x50..+0x5F
    void*    ActorHeapPtr = nullptr;       // +0x60
    int32_t  ActorNum = 0;                 // +0x68
    int32_t  ActorMax = 4;                 // +0x6C

    void AddIgnoredActor(const void* actor) {
        if (!actor || ActorNum >= 4) return;
        const uint32_t uid = *reinterpret_cast<const uint32_t*>(
            reinterpret_cast<const uint8_t*>(actor) + 0x0C);
        InlineActors[ActorNum++] = uid;
    }
};
static_assert(sizeof(FCollisionQueryParams_UE425) == 0x70, "FCollisionQueryParams layout mismatch");

struct alignas(8) FHitResult_UE425 {
    uint8_t  Flags = 0;          // +0x00 (bit 0 = bBlockingHit, bit 1 = bStartPenetrating)
    uint8_t  Pad01[3]{};         // +0x01
    int32_t  FaceIndex = -1;     // +0x04
    float    Time = 1.0f;        // +0x08
    float    Distance = 0.0f;    // +0x0C
    FVector  Location{};         // +0x10
    FVector  ImpactPoint{};      // +0x1C
    FVector  Normal{};           // +0x28
    FVector  ImpactNormal{};     // +0x34
    FVector  TraceStart{};       // +0x40
    FVector  TraceEnd{};         // +0x4C
    float    PenetrationDepth = 0.0f; // +0x58
    int32_t  Item = -1;          // +0x5C
    uint64_t PhysMaterial = 0;   // +0x60 (TWeakObjectPtr)
    uint64_t ActorWeak = 0;      // +0x68 (TWeakObjectPtr)
    uint64_t ComponentWeak = 0;  // +0x70 (TWeakObjectPtr)
    uint64_t BoneName = 0;       // +0x78
    uint64_t MyBoneName = 0;     // +0x80
};
static_assert(sizeof(FHitResult_UE425) == 0x88, "FHitResult layout mismatch");

// FSectorData element inside AShooterGameState::m_sectors (+0x368)
constexpr size_t kSectorDataStride = 0x88;

// Native function pointer typedefs
using FnSetRunning      = void(*)(void* pawn, bool bRun, bool bToggle);
using FnSetTargeting    = void(*)(void* pawn, bool bTarget);
using FnOnRepStance     = void(*)(void* pawn, uint8_t prevStance);
using FnSetMoveBlocked  = void(*)(void* pawn, bool bBlocked);
using FnVaultScan       = void(*)(void* vaultComp, bool bForce, const FOptionalVector* optLoc);
using FnVaultCan        = bool(*)(void* vaultComp);
using FnStartVault      = void(*)(void* moveComp, float thickness, float height, uint8_t vaultType);
using FnLineTrace       = bool(*)(void* world, FHitResult_UE425* outHit, const FVector* start, const FVector* end,
                                  uint8_t channel, const FCollisionQueryParams_UE425* params, const void* respParams);
using FnWeapStartFire   = void(*)(void* weapon, uint8_t fireMode);
using FnWeapStopFire    = void(*)(void* weapon, uint8_t fireMode, bool bCancel);
using FnWeapVoid        = void(*)(void* weapon);
using FnWeapGetAmmo     = int32_t(*)(void* weapon);
using FnWeakObjGet      = void*(*)(const uint64_t* weakPtr);
using FnStaticClass     = void*(*)();
using FnK2SetActorLoc   = bool(*)(void* actor, const FVector* newLoc, bool bSweep, FHitResult_UE425* outHit, bool bTeleport);

// Globals initialized in Init()
uintptr_t        g_base            = 0;
void           (*g_log)(const char*, ...) = nullptr;
bool             g_ready           = false;
Config           g_cfg{};
Stats            g_stats{};

FnSetRunning     g_fnSetRunning    = nullptr;
FnSetTargeting   g_fnSetTargeting  = nullptr;
FnOnRepStance    g_fnOnRepStance   = nullptr;
FnSetMoveBlocked g_fnSetMoveBlocked= nullptr;
FnVaultScan      g_fnVaultScan     = nullptr;
FnVaultCan       g_fnVaultCan      = nullptr;
FnStartVault     g_fnStartVault    = nullptr;
FnLineTrace      g_fnLineTrace     = nullptr;
const void*      g_defaultResp     = nullptr;
FnWeapStartFire  g_fnWeapStartFire = nullptr;
FnWeapStopFire   g_fnWeapStopFire  = nullptr;
FnWeapVoid       g_fnWeapMeleeHitNotify = nullptr;
FnWeapVoid       g_fnWeapHandleFiring = nullptr;
FnWeapGetAmmo    g_fnWeapGetAmmo   = nullptr;
FnWeakObjGet     g_fnWeakObjGet    = nullptr;
FnStaticClass    g_fnBotClass      = nullptr;
FnStaticClass    g_fnCharClass     = nullptr;
FnStaticClass    g_fnPSClass       = nullptr;
FnStaticClass    g_fnWeapClass     = nullptr;
FnK2SetActorLoc  g_fnSetActorLoc   = nullptr;
void*            g_fallDamageCurve = nullptr;
using FnCMCSetWantsProne = void(*)(void* moveComp, bool bProne);
using FnFaceRotation     = void(*)(void* pawn, const FRotator* rot, float dt);
using FnAnim3PNativeInit = void(*)(void* anim3P);
using FnAnim3PWeapChange = void(*)(void* anim3P, void* oldWeap, void* newWeap);
using FnAnim3PStartVault  = void(*)(void* anim3P, float thickness, float height, uint8_t vaultType);
using FnAnim3PFinishVault = void(*)(void* anim3P);
using FnEndVaulting       = void(*)(void* moveComp);
using FnReleaseGrenade    = void(*)(void* grenadeWeap, const FRotator* throwRot, const FVector* throwLoc,
                                    const FVector* throwVel, float pawnForwardSpeed);
using FnCharEquipWeapon   = void(*)(void* pawn, void* weapon, bool bPlayAnim);
using FnGetActorBounds    = void(*)(const void* actor, bool bOnlyColliding, FVector* outOrigin, FVector* outBoxExtent, bool bIncludeChildActors);
using FnWeapBool          = bool(*)(void* weapon);
using FnWeapStartReload   = void(*)(void* weapon, bool bFromReplication, bool bForced);
using FnWeapGetMuzzleLoc  = FVector*(*)(const void* weapon, FVector* out);
using FnMoveCompGetGravZ  = float(*)(const void* moveComp);
using FnActorSetTickEn    = void(*)(void* actor, bool bEnabled);
using FnActorIsTickEn     = bool(*)(const void* actor);
using FnSetCastShadow     = void(*)(void* primComp, uint8_t bCastShadow);
using FnSetForcedLOD      = void(*)(void* skelMeshComp, int32_t newForcedLod);
FnSetCastShadow     g_fnPrimSetCastShadow   = nullptr;
FnSetForcedLOD      g_fnSkinnedSetForcedLOD = nullptr;
FnCMCSetWantsProne  g_fnCMCSetWantsProne    = nullptr;
FnFaceRotation      g_fnFaceRotation        = nullptr;
FnFaceRotation      g_fnCharFaceRotation    = nullptr;
FnStaticClass       g_fnAnim3PClass         = nullptr;
FnAnim3PNativeInit  g_fnAnim3PNativeInit    = nullptr;
FnAnim3PWeapChange  g_fnAnim3PWeapChange    = nullptr;
FnAnim3PStartVault  g_fnAnim3PStartVault    = nullptr;
FnAnim3PFinishVault g_fnAnim3PFinishVault   = nullptr;
FnEndVaulting      g_fnEndVaulting         = nullptr;
FnStaticClass      g_fnGrenadeWeapClass    = nullptr;
FnReleaseGrenade   g_fnReleaseGrenadeThrow = nullptr;
FnStaticClass      g_fnSmokeEffectClass    = nullptr;
FnCharEquipWeapon  g_fnCharEquipWeapon     = nullptr;
FnStaticClass      g_fnWeapProjClass       = nullptr;
FnStaticClass      g_fnWeapTravelClass     = nullptr;
FnStaticClass      g_fnWeapBallisticClass  = nullptr;
FnStaticClass      g_fnShooterProjClass    = nullptr;
FnStaticClass      g_fnProjMoveClass       = nullptr;
FnStaticClass      g_fnHllBulletClass      = nullptr;
FnGetActorBounds   g_fnGetActorBounds      = nullptr;
FnWeapBool         g_fnWeapCanFire         = nullptr;
FnWeapBool         g_fnWeapHasAmmo         = nullptr;
FnWeapBool         g_fnWeapCanReload       = nullptr;
FnWeapStartReload  g_fnWeapStartReload     = nullptr;
FnWeapGetAmmo      g_fnWeapGetCurrentAmmo  = nullptr;
FnWeapBool         g_fnWeapIsReloading     = nullptr;
FnWeapGetMuzzleLoc g_fnWeapGetMuzzleLoc    = nullptr;
FnMoveCompGetGravZ g_fnMoveCompGetGravityZ = nullptr;
FnActorSetTickEn   g_fnActorSetTickEnabled = nullptr;
FnActorIsTickEn    g_fnActorIsTickEnabled  = nullptr;
float            g_nextDiagAt      = 0.0f;
double           g_botActiveSeconds = 0.0;

// Fast deterministic PRNG (xorshift32)
uint32_t g_rngState = 0x5A17C931u;
float Rand01() {
    uint32_t x = g_rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rngState = x;
    return static_cast<float>(x & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}
float RandSigned() { return Rand01() * 2.0f - 1.0f; }

// ---------------------------------------------------------------------------
// Safe UObject & Math Helpers
// ---------------------------------------------------------------------------
// Verified Steam -> Epic RVA & signature tables (binary-audited against HLLEpicGamesStore-Win64-Shipping.exe)
struct RvaPair { uintptr_t steam; uintptr_t epic; };
constexpr RvaPair kEpicRvaMap[] = {
    { 0x009EF880u, 0x009EF890u },
    { 0x00B78770u, 0x00B793F0u },
    { 0x00B78960u, 0x00B795E0u },
    { 0x00BB12E0u, 0x00BB1F60u },
    { 0x00BB2C60u, 0x00BB38E0u },
    { 0x00BCAED0u, 0x00BCBB50u },
    { 0x00BDD930u, 0x00BDE5B0u },
    { 0x00BE9410u, 0x00BEA090u },
    { 0x00BE9760u, 0x00BEA3E0u },
    { 0x00BE9C80u, 0x00BEA900u },
    { 0x00BF9CD0u, 0x00BFA950u },
    { 0x00BFAC50u, 0x00BFB8D0u },
    { 0x00BFB320u, 0x00BFBFA0u },
    { 0x00E46FE0u, 0x00E46670u },
    { 0x00E47110u, 0x00E467A0u },
    { 0x00E4AA30u, 0x00E4A0C0u },
    { 0x00E4AAD0u, 0x00E4A160u },
    { 0x00E4BB00u, 0x00E4B190u },
    { 0x00E4C380u, 0x00E4BA10u },
    { 0x00E4C820u, 0x00E4BEB0u },
    { 0x00E4D3F0u, 0x00E4CA80u },
    { 0x00E558B0u, 0x00E54F40u },
    { 0x00E55D60u, 0x00E553F0u },
    { 0x00E56130u, 0x00E557C0u },
    { 0x00E5FE20u, 0x00E5F4B0u },
    { 0x00E67CA0u, 0x00E67330u },
    { 0x00EC4D40u, 0x00EC4280u },
    { 0x00EC5290u, 0x00EC47D0u },
    { 0x00EC54B0u, 0x00EC49F0u },
    { 0x00ED9790u, 0x00ED8CD0u },
    { 0x00EF4220u, 0x00EF3760u },
    { 0x00F4F830u, 0x00F4EBE0u },
    { 0x00F51CF0u, 0x00F510A0u },
    { 0x00F746B0u, 0x00F73A60u },
    { 0x00F774E0u, 0x00F76890u },
    { 0x00F7AD00u, 0x00F7A0B0u },
    { 0x00F7CF70u, 0x00F7C320u },
    { 0x00F7EB10u, 0x00F7DEC0u },
    { 0x00F828D0u, 0x00F81C80u },
    { 0x00F83130u, 0x00F824E0u },
    { 0x012D4130u, 0x012D3530u },
    { 0x022F8D90u, 0x022F8100u },
    { 0x023021A0u, 0x02301510u },
    { 0x02303350u, 0x023026C0u },
    { 0x0230BA80u, 0x0230ADF0u },
    { 0x024096B0u, 0x02408A20u },
    { 0x024387E0u, 0x02437B50u },
    { 0x02457A30u, 0x02456DA0u },
    { 0x02466A30u, 0x02465DA0u },
    { 0x024B3330u, 0x024B26A0u },
    { 0x02761FF0u, 0x02761330u },
    { 0x02AE9140u, 0x02AE8480u },
    { 0x033568A8u, 0x033558C8u },
    { 0x045E3730u, 0x045E2570u },
    { 0x045E3740u, 0x045E2580u },
    { 0x0460F740u, 0x0460E580u },
    { 0x0460F754u, 0x0460E594u },
    { 0x0472C160u, 0x0472AFA0u },
};

struct EpicSigOverride { uintptr_t epicRva; uint8_t len; uint8_t bytes[40]; };
constexpr EpicSigOverride kEpicSigOverrides[] = {
    { 0x00EC4280u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0x85, 0x60 } },
    { 0x00EC47D0u, 16, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x15, 0xFF, 0x7F, 0x60 } },
    { 0x00EC49F0u, 16, { 0x40, 0x53, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0x05, 0xCA, 0xDC, 0x5C, 0x03, 0x48, 0x33 } },
    { 0x00ED8CD0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x4E, 0x5F } },
    { 0x00EF3760u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x2F, 0xC8, 0x5D } },
    { 0x00F4EBE0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x9E, 0x58 } },
    { 0x00F76890u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0x53, 0x56 } },
    { 0x00F7C320u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xC7, 0x00, 0x56 } },
    { 0x00F7DEC0u, 16, { 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0xBD, 0xE8, 0x55, 0x03, 0x48, 0x85, 0xC0, 0x75, 0x1A } },
    { 0x00F81C80u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xFF, 0xB2, 0x55 } },
    { 0x00F824E0u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x87, 0xAC, 0x55 } },
    { 0x02AE8480u, 16, { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0x50, 0xC7 } },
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

bool CheckSig(uintptr_t steamRva, const uint8_t* sig, size_t len) {
    const uintptr_t rva = ResolveRva(steamRva);
    if (rva == 0) return false;
    const uint8_t* expected = (g_buildTarget == HLLBuild::Target::Epic)
        ? LookupEpicSigBytes(rva, len) : nullptr;
    if (!expected) expected = sig;
    return std::memcmp(reinterpret_cast<const void*>(g_base + rva), expected, len) == 0;
}

bool IsValidUObject(const void* obj) {
    if (!obj || g_base == 0) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(obj);
    if (addr < 0x10000ULL || (addr & 0x7ULL) != 0) return false;
    const int32_t idx = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x0C);
    const int32_t total = *reinterpret_cast<const int32_t*>(g_base + ResolveRva(kRva_GUObjectCount));
    if (idx < 0 || idx >= total) return false;
    auto** chunks = *reinterpret_cast<uint8_t***>(g_base + ResolveRva(kRva_GUObjectArray));
    if (!chunks) return false;
    uint8_t* chunk = chunks[idx >> 16];
    if (!chunk) return false;
    uint8_t* item = chunk + static_cast<size_t>(idx & 0xFFFF) * 24ULL;
    void* listed = *reinterpret_cast<void**>(item);
    if (listed != obj) return false;
    const uint32_t flags = *reinterpret_cast<const uint32_t*>(item + 8);
    // Bit 29 = PendingKill, Bit 28 = Unreachable
    if ((flags & 0x30000000u) != 0) return false;
    return true;
}

bool IsClassChildOf(const void* clsObj, const void* targetClass) {
    if (!IsValidUObject(clsObj) || !targetClass) return false;
    const auto* cls = reinterpret_cast<const uint8_t*>(clsObj);
    const auto* tgt = reinterpret_cast<const uint8_t*>(targetClass);
    const int32_t tgtIdx = *reinterpret_cast<const int32_t*>(tgt + 0x38);
    const int32_t clsNum = *reinterpret_cast<const int32_t*>(cls + 0x38);
    if (tgtIdx < 0 || tgtIdx > clsNum) return false;
    const auto* const* arr = *reinterpret_cast<const uint8_t* const* const*>(cls + 0x30);
    return arr && arr[tgtIdx] == (tgt + 0x30);
}

bool IsA(const void* obj, const void* targetClass) {
    if (!IsValidUObject(obj) || !targetClass) return false;
    const void* cls = *reinterpret_cast<const void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
    return IsClassChildOf(cls, targetClass);
}

bool ReadFNameByIdx(uint32_t cmpIdx, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 4) return false;
    outBuf[0] = '\0';
    if (*reinterpret_cast<const uint8_t*>(g_base + ResolveRva(kRva_bNamePoolInitialized)) == 0) return false;
    const uint32_t blockIdx = cmpIdx >> 16;
    const uint32_t byteOff  = (cmpIdx & 0xFFFFu) * 2u;
    const auto* pool = reinterpret_cast<const uint8_t*>(g_base + ResolveRva(kRva_NamePoolData));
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
    if (!IsValidUObject(obj)) return false;
    const uint32_t cmpIdx = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x18);
    return ReadFNameByIdx(cmpIdx, outBuf, bufSize);
}

bool StrContainsCI(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    const size_t nlen = std::strlen(needle);
    for (const char* p = hay; *p; ++p) {
        size_t i = 0;
        while (i < nlen && p[i]) {
            char a = p[i]; if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + 32);
            char b = needle[i]; if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + 32);
            if (a != b) break;
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

void* GetActorWorld(void* actor) {
    if (!IsValidUObject(actor)) return nullptr;
    auto** vt = *reinterpret_cast<void***>(actor);
    using FnGetWorld = void*(*)(void*);
    return reinterpret_cast<FnGetWorld>(vt[0x150 / 8])(actor);
}

bool GetActorLocation(const void* actor, FVector& out) {
    if (!IsValidUObject(actor)) return false;
    const auto* root = *reinterpret_cast<const uint8_t* const*>(reinterpret_cast<const uint8_t*>(actor) + 0x130);
    if (!IsValidUObject(root)) return false;
    const float* p = reinterpret_cast<const float*>(root + 0x1D0);
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) return false;
    out = { p[0], p[1], p[2] };
    return true;
}

float GetActorYawRad(const void* actor) {
    if (!IsValidUObject(actor)) return 0.0f;
    const auto* root = *reinterpret_cast<const uint8_t* const*>(reinterpret_cast<const uint8_t*>(actor) + 0x130);
    if (!IsValidUObject(root)) return 0.0f;
    // FQuat at RootComponent + 0x1C0 (X, Y, Z, W)
    const float* q = reinterpret_cast<const float*>(root + 0x1C0);
    const float siny = 2.0f * (q[3] * q[2] + q[0] * q[1]);
    const float cosy = 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2]);
    return std::atan2(siny, cosy);
}

float WrapAngleRad(float a) {
    while (a > kPi)  a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
}

float Dist2D(const FVector& a, const FVector& b) {
    const float dx = a.X - b.X, dy = a.Y - b.Y;
    return std::sqrt(dx * dx + dy * dy);
}

float Dist3D(const FVector& a, const FVector& b) {
    const float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool LineTrace(void* world, const FVector& start, const FVector& end, uint8_t channel,
               const void* ignore1, const void* ignore2, FHitResult_UE425& outHit,
               const void* ignore3 = nullptr, const void* ignore4 = nullptr) {
    if (!world || !g_fnLineTrace || !g_defaultResp) return false;
    outHit = FHitResult_UE425{};
    // Oversized buffer: UE4.25 Shipping FCollisionQueryParams may carry a trailing TStatId
    struct alignas(16) { FCollisionQueryParams_UE425 p; uint8_t tail[32]; } qbuf{};
    FCollisionQueryParams_UE425& qp = qbuf.p;
    qp.AddIgnoredActor(ignore1);
    qp.AddIgnoredActor(ignore2);
    qp.AddIgnoredActor(ignore3);
    qp.AddIgnoredActor(ignore4);
    return g_fnLineTrace(world, &outHit, &start, &end, channel, &qp, g_defaultResp);
}

bool GroundHeightAt(void* world, const void* ignorePawn, float x, float y, float startZ, float downDist,
                    float& outZ, float& outNormalZ) {
    FHitResult_UE425 hit{};
    const FVector s{ x, y, startZ };
    const FVector e{ x, y, startZ - downDist };
    if (!LineTrace(world, s, e, 0 /*ECC_WorldStatic*/, ignorePawn, nullptr, hit)) return false;
    if ((hit.Flags & 1u) == 0) return false;
    outZ = hit.ImpactPoint.Z;
    outNormalZ = hit.ImpactNormal.Z;
    return true;
}

bool NavWorldTraceCallback(void* world, const HLLNav::Vec3& start, const HLLNav::Vec3& end, HLLNav::TraceHit& outHit) {
    FHitResult_UE425 hit{};
    const FVector s{ start.X, start.Y, start.Z };
    const FVector e{ end.X, end.Y, end.Z };
    void* charClass = g_fnCharClass ? g_fnCharClass() : nullptr;
    const void* ign[4] = { nullptr, nullptr, nullptr, nullptr };
    int nIgn = 0;
    bool ok = false;
    // Trace on ECC_Pawn (2): matches exact UCapsuleComponent movement collision (static walls, fences,
    // barbed wire, Garrison/Outpost radio tables, vehicles, crates, rocks) while skipping living characters!
    for (int pass = 0; pass < 4; ++pass) {
        ok = LineTrace(world, s, e, 2 /*ECC_Pawn*/, ign[0], ign[1], hit, ign[2], ign[3]);
        if (!ok || (hit.Flags & 1u) == 0 || !charClass || !g_fnWeakObjGet) break;
        void* hitAct = g_fnWeakObjGet(&hit.ActorWeak);
        if (!IsValidUObject(hitAct) || !IsA(hitAct, charClass) || nIgn >= 4) break;
        ign[nIgn++] = hitAct;
    }
    outHit.blocking         = ok && ((hit.Flags & 1u) != 0);
    outHit.startPenetrating = (hit.Flags & 2u) != 0;
    outHit.impactPoint      = { hit.ImpactPoint.X, hit.ImpactPoint.Y, hit.ImpactPoint.Z };
    outHit.impactNormal     = { hit.ImpactNormal.X, hit.ImpactNormal.Y, hit.ImpactNormal.Z };
    outHit.distance         = hit.Distance;
    return outHit.blocking;
}

bool NavVehicleTraceCallback(void* world, const HLLNav::Vec3& start, const HLLNav::Vec3& end, HLLNav::TraceHit& outHit) {
    FHitResult_UE425 hit{};
    const FVector s{ start.X, start.Y, start.Z };
    const FVector e{ end.X, end.Y, end.Z };
    void* charClass = g_fnCharClass ? g_fnCharClass() : nullptr;
    const void* ign[4] = { nullptr, nullptr, nullptr, nullptr };
    int nIgn = 0;
    bool ok = false;
    // Trace on ECC_Vehicle (6): catches Normandy hedgerows/bocage & vehicle-blockers invisible to ECC_Pawn!
    for (int pass = 0; pass < 4; ++pass) {
        ok = LineTrace(world, s, e, 6 /*ECC_Vehicle*/, ign[0], ign[1], hit, ign[2], ign[3]);
        if (!ok || (hit.Flags & 1u) == 0 || !charClass || !g_fnWeakObjGet) break;
        void* hitAct = g_fnWeakObjGet(&hit.ActorWeak);
        if (!IsValidUObject(hitAct) || !IsA(hitAct, charClass) || nIgn >= 4) break;
        ign[nIgn++] = hitAct;
    }
    outHit.blocking         = ok && ((hit.Flags & 1u) != 0);
    outHit.startPenetrating = (hit.Flags & 2u) != 0;
    outHit.impactPoint      = { hit.ImpactPoint.X, hit.ImpactPoint.Y, hit.ImpactPoint.Z };
    outHit.impactNormal     = { hit.ImpactNormal.X, hit.ImpactNormal.Y, hit.ImpactNormal.Z };
    outHit.distance         = hit.Distance;
    return outHit.blocking;
}

// ---------------------------------------------------------------------------
// Unified Single-Player Tactical Director (Warfare + Offensive + Skirmish)
// ---------------------------------------------------------------------------
struct SectorInfo {
    uint8_t index = 0;
    uint8_t team = 0;       // 0=Neutral, 1=Axis, 2=Allies
    uint8_t order = 0;
    int     row = -1;
    bool    inPlay = false;
    bool    unlocked = false;
    bool    canAxis = false;
    bool    canAllies = false;
    float   powerAxis = 0.0f;
    float   powerAllies = 0.0f;
    float   progAxis = 0.0f;
    float   progAllies = 0.0f;
    float   gridCenterX = 0.0f;
    float   gridCenterY = 0.0f;
    bool    hasGridCenter = false;
    FVector pos{};
};

enum class SquadRole : uint8_t { Attack = 0, Defend = 1 };
enum class Maneuver : uint8_t { Advance, Swing, Overwatch, Push };
enum class SquadTask : uint8_t {
    AtkSurge       = 0,
    AtkGather      = 1,
    AtkSuppress    = 2,
    AtkFlank       = 3,
    AtkTankEscort  = 4,
    DefCore        = 5,
    DefForward     = 6,
    DefTankScreen  = 7,
    DefCounterPush = 8,
    DefDisperse    = 9,
    AtkConsolidate = 10,
    AtkInfiltrate  = 11, // Deep red-zone / flank infiltration squad that triggers auto flank GR on arrival
};

struct DefPerimSector {
    float relAngleRad; // offset from front/approach yaw (0 = facing approach axis)
    float radiusCm;    // outward distance from strongpoint center
};

// Wide dual-ring 360-degree enemy-approach-weighted perimeter fan for outer defending squads (defIdx >= 1):
// Slots 0..8 (58..118m) preserve >=67m pairwise spacing + DefCore SL rear rim; slots 9..17 (122..152m) extend
// into a deep outer screen ring for large 10..18-squad armies without wrapping onto occupied anchors!
static constexpr int kDefPerimFanCount = 18;
static constexpr DefPerimSector kDefPerimFan[kDefPerimFanCount] = {
    // Primary ring (58..118m, >=67m pairwise apart!)
    { -0.6807f,  5800.0f }, //  0: Front-Left             (-39 deg,  58m)
    {  0.6807f,  5800.0f }, //  1: Front-Right            (+39 deg,  58m)
    { -1.7104f,  8400.0f }, //  2: Left-Flank             (-98 deg,  84m)
    {  1.7104f,  8400.0f }, //  3: Right-Flank            (+98 deg,  84m)
    {  0.0000f, 11400.0f }, //  4: Forward-Center         (  0 deg, 114m)
    { -2.4435f, 10200.0f }, //  5: Rear-Left Flank        (-140 deg, 102m)
    {  2.4435f, 10200.0f }, //  6: Rear-Right Flank       (+140 deg, 102m)
    { -1.0472f, 11800.0f }, //  7: Deep Front-Left        (-60 deg, 118m)
    {  1.0472f, 11800.0f }, //  8: Deep Front-Right       (+60 deg, 118m)
    // Extended outer deep screen ring (122..152m) for large armies (defIdx >= 10)
    { -0.3491f, 14600.0f }, //  9: Far Front-Left         (-20 deg, 146m)
    {  0.3491f, 14600.0f }, // 10: Far Front-Right        (+20 deg, 146m)
    { -1.3963f, 14800.0f }, // 11: Far Deep Left          (-80 deg, 148m)
    {  1.3963f, 14800.0f }, // 12: Far Deep Right         (+80 deg, 148m)
    { -2.0944f, 14200.0f }, // 13: Far Rear-Left          (-120 deg, 142m)
    {  2.0944f, 14200.0f }, // 14: Far Rear-Right         (+120 deg, 142m)
    {  3.1416f, 13200.0f }, // 15: Deep Rear Screen       (180 deg, 132m)
    { -0.8727f, 15200.0f }, // 16: Outer Wing-Left        (-50 deg, 152m)
    {  0.8727f, 15200.0f }, // 17: Outer Wing-Right       (+50 deg, 152m)
};

// Post-capture attacker consolidation ring (20..90m around just-captured strongpoint facing next objective)
static constexpr DefPerimSector kAtkConsolidateFan[8] = {
    {  0.0000f, 2800.0f }, // 0: close forward rim clearing (28m)
    { -0.6807f, 7600.0f }, // 1: forward-left  (-39 deg, 76m)
    {  0.6807f, 7600.0f }, // 2: forward-right (+39 deg, 76m)
    { -1.4486f, 8400.0f }, // 3: left-flank    (-83 deg, 84m)
    {  1.4486f, 8400.0f }, // 4: right-flank   (+83 deg, 84m)
    {  0.0000f, 8800.0f }, // 5: forward point (  0 deg, 88m)
    { -2.2515f, 5500.0f }, // 6: rear-left     (-129 deg, 55m)
    {  2.2515f, 5500.0f }, // 7: rear-right    (+129 deg, 55m)
};

const char* AtkPlaybookName(AtkPlaybook pb) {
    switch (pb) {
        case AtkPlaybook::MassedWave:      return "MassedWave";
        case AtkPlaybook::FireAndManeuver: return "FireAndManeuver";
        case AtkPlaybook::ArmorSpearhead:  return "ArmorSpearhead";
        case AtkPlaybook::MultiAxisPincer: return "MultiAxisPincer";
    }
    return "MassedWave";
}

const char* DefPlaybookName(DefPlaybook pb) {
    switch (pb) {
        case DefPlaybook::ForwardScreen:      return "ForwardScreen";
        case DefPlaybook::ArmorAnchorDefense: return "ArmorAnchorDefense";
        case DefPlaybook::ActiveCounterPush:  return "ActiveCounterPush";
        case DefPlaybook::DispersedElastic:   return "DispersedElastic";
    }
    return "ForwardScreen";
}

struct SquadOrder {
    SquadRole role = SquadRole::Attack;
    FVector   goal{};
    bool      hasGoal = false;
    uint8_t   sectorIndex = 255;
    int       lane = 0;           // signed approach lane, zero = main effort
    Maneuver  stage = Maneuver::Advance;
    FVector   approach{}, post{}; // feet positions, separate from the capture goal
    float     stageUntil = 0.0f;
    float     nextFlankAt = 0.0f;
    bool      postChecked = false;
    bool      postOccupied = false;
    float     defAngle = 0.0f;    // perimeter defense arc
    float     ax = 1.0f, ay = 0.0f; // own->enemy axis (smoothed enemy approach axis for Defend squads)
    float     cx = 0.0f, cy = 1.0f; // perpendicular cross axis
    bool      chargeSquad = false;  // true when attacking squad is designated for Assault Charge into black circle
    bool      isReserve = false;    // Echelon/Reserve staging squad (80-130m out when >=5 squads)
    FVector   reservePos{};
    int       forcedLane = 99;      // 99=unset; -1/0/+1 = Layer 3 self-healed connected lane override
    float     forcedLaneUntil = 0.0f;
    // Playbook & 4-layer defense assignment
    SquadTask task                = SquadTask::AtkSurge;
    bool      recalledToCircle    = false; // Per-squad recall gated by 3-tier defAlertLevel
    bool      holdForFriendlyBomb = false; // Hold outside own active bombing corridor until impactEndAt - 2.5s
    FVector   taskAnchorPos{};
    bool      hasTaskAnchor       = false;
    int       escortSide          = 1;     // +1 or -1 wing / flank side
    float     fwdLatMinCm         = -8500.0f;
    float     fwdLatMaxCm         = 8500.0f;
};

struct Breadcrumb {
    FVector pos{};
    float   yaw = 0.0f;
    float   at  = 0.0f;
};

struct SquadState {
    void*       leaderPawn = nullptr;
    FVector     leaderPos{};
    float       leaderYaw = 0.0f;
    bool        leaderAlive = false;
    FVector     leaderMoveAnchor{};
    float       leaderMoveAt = -1.0f;
    bool        leaderStalled = false;
    SquadOrder  order{};
    std::array<Breadcrumb, 24> trail{};
    int         trailCount = 0;
    int         trailHead  = 0;
    int         memberCount = 0;
    void*       members[16]{};
    void*       formation[16]{};
    FVector     lastContactPos{};
    float       lastContactAt = -99.0f;
    float       nextFragAt = 0.0f;
    // Squad Contact Drill & A/B Fireteam Bounding
    float       contactDirYaw     = 0.0f;
    FVector     contactZone{};
    void*       contactTargetPawn = nullptr;
    float       contactUntil      = -99.0f;
    bool        contactFromLeader = false;
    uint8_t     boundingGroup     = 0;
    float       boundSwapAt       = 0.0f;
    // Layer 3: rolling timestamps of bot dead-end/stall reports in this squad (15s window)
    std::array<float, 8> laneBlockTimes{};
    int                  laneBlockHead = 0;
};

struct TeamDirector {
    enum class Phase : uint8_t { Open = 0, Consolidate = 1, Counter = 2, Push = 3 };
    enum class WavePhase : uint8_t { Gather = 0, Surge = 1 };
    Phase   phase = Phase::Open;
    float   phaseAt = 0.0f;
    int     atkQuota = 5;
    bool    hasAtk = false;
    bool    hasDef = false;
    SectorInfo atk{};
    SectorInfo def{};
    FVector ownHQ{};
    FVector oppHQ{};
    bool    hasHQ = false;
    uint8_t pressureSector = 255;
    float   bestProgress = 0.0f;
    float   pressureSec = 0.0f;
    float   pressureAt = -1.0f;
    float   dispatchAt = 0.0f;
    int     nextSide = 1;
    // 3-Tier DefAlertLevel (0=Normal, 1=Contested, 2=Critical) with hold hysteresis
    bool    defGrOk = true;
    bool    defUrgent = false;       // backward-compatible external intel: (defAlertLevel >= 2)
    uint8_t defAlertLevel = 0;       // 0=Normal, 1=Contested, 2=Critical
    uint8_t defUrgReason = 0;        // bit 0: GR missing, bit 1: cap moving/progress, bit 2: enemy in circle
    uint8_t lastDefSector = 255;
    float   defSectorSince = 0.0f;
    float   prevDefEnemyProg = 0.0f;
    float   defUrgentHoldUntil = 0.0f;
    float   defContestedHoldUntil = 0.0f;
    float   defCriticalHoldUntil = 0.0f;
    float   defCalmSince = 0.0f;     // timestamp since defAlertLevel == 0 && atkInDefCircle == 0
    float   lastDefUrgentEndedAt = -99.0f;
    int32_t defInCircle = 0;
    int32_t atkInDefCircle = 0;
    // Attacker Assault Charge: push charging squads decisively inside target black circle (<=21.5m)
    bool    atkCharge = false;
    uint8_t atkChargeReason = 0;     // bit 0: few in circle, bit 1: outnumbered, bit 2: cap stalled w/ staged attackers
    uint8_t lastAtkSector = 255;
    float   prevAtkOwnProg = 0.0f;
    float   atkChargeHoldUntil = 0.0f;
    int32_t atkInAtkCircle = 0;      // living friendly attackers <=22m of td.atk.pos
    int32_t defInAtkCircle = 0;      // living enemy defenders <=25m of td.atk.pos
    int32_t atkStagedNear = 0;       // living friendly attackers staged 22..110m from td.atk.pos
    // Smoothed real-time enemy approach vector & main push lane
    float   smoothAppX = 1.0f;
    float   smoothAppY = 0.0f;
    bool    hasSmoothApp = false;
    uint8_t smoothAppSector = 255;
    FVector enemyApproachPos{};
    float   enemyApproachYawDeg = 0.0f;
    int     mainPushLane        = 0;
    // Attacker 4-Playbook Director
    AtkPlaybook atkPlaybook         = AtkPlaybook::MassedWave;
    AtkPlaybook prevAtkPlaybook     = AtkPlaybook::MultiAxisPincer;
    float       atkPlaybookSince    = 0.0f;
    float       atkPlaybookMinUntil = 0.0f;
    WavePhase   wavePhase           = WavePhase::Gather;
    float       wavePhaseSince      = 0.0f;
    float       postBombSurgeUntil  = 0.0f;
    FVector     escortTankPos{};
    float       escortTankYawDeg    = 0.0f;
    bool        hasEscortTank       = false;
    bool        wantArmorSpearhead  = false;
    // Defender 4-Playbook Director
    DefPlaybook defPlaybook         = DefPlaybook::ForwardScreen;
    DefPlaybook prevDefPlaybook     = DefPlaybook::DispersedElastic;
    float       defPlaybookSince    = 0.0f;
    float       defPlaybookMinUntil = 0.0f;
    float       disperseUntil       = 0.0f;
    float       disperseYawRad      = 0.0f;
    bool        hasDisperseStrike   = false;
    AirStrikeNotice disperseStrike{};
    FVector     defTankPos{};
    float       defTankYawDeg       = 0.0f;
    bool        hasDefTank          = false;
    bool        wantArmorDefense    = false;
    bool        playbookInitialized = false;
    // Rolling friendly death timestamps near def.pos / atk.pos for post-impact dispersal & MassedWave scoring
    std::array<float, 16> recentDefDeaths{};
    int                   recentDefDeathHead = 0;
    std::array<float, 16> recentAtkDeaths{};
    int                   recentAtkDeathHead = 0;
    float                 nextDefDistLogAt   = 0.0f;
    // Layer 3: Per-lane connectivity & blocked-path pressure (idx 0->lane -1, idx 1->lane 0, idx 2->lane +1)
    float   laneBlockPressure[3] = { 0.0f, 0.0f, 0.0f };
    bool    laneConnected[3]     = { true, true, true };
    uint8_t laneCheckSector      = 255;
    float   lastLaneDecayAt      = -1.0f;
    // Combat-zone team contact tracking (Item 8 Alert ADS Scanning)
    float   lastTeamContactAt     = -99.0f;
    // Item 9: Offensive Stalemate Auto Red-Zone Flank GR Trigger
    uint8_t flankGrSector         = 255;
    float   flankGrSectorSince    = 0.0f;
    float   atkStalemateSec       = 0.0f;
    float   atkStalemateBaseProg  = 0.0f;
    float   atkStalemateLastAt    = -1.0f;
    float   atkStalemateThreshSec = 300.0f;
    float   flankGrRetryUntil     = 0.0f;
    bool    hadActiveFlankGr      = false;
    bool    flankGrReqIssuedSec   = false;
    int     lastFlankGrSign       = 0;
    std::array<FVector, 6> initAtkGrs{};
    int     initAtkGrCount        = 0;
    // Infiltration Squad -> Auto Red-Zone Flank GR tracking (idx 0 = Left -1, idx 1 = Right +1)
    float   infilHoldSec[2]           = { 0.0f, 0.0f };
    float   infilSideCooldownUntil[2] = { 0.0f, 0.0f };
    bool    hasFlankGrSide[2]         = { false, false };
    FVector flankGrSidePos[2]{};
    // R23 Item 3: Post-Capture Attacker Consolidation Grace + Post-Loss Defender Rapid Setup Phase
    float   consolidateUntil      = 0.0f;
    float   consolidateHoldUntil  = 0.0f;
    FVector consolidatePos{};
    uint8_t consolidateSector     = 255;
    float   defSetupUntil         = 0.0f;
    // Req 4a: Strongpoint Defender Black-Circle GR Auto-Rebuild Tracker
    DefGrRespawnTracker defGrRespawn{};
};

struct RawSectorTile {
    int   row = -1;
    float x   = 0.0f;
    float y   = 0.0f;
};

struct DirectorState {
    bool isOffensive = false;
    bool isSkirmish  = false;
    uint8_t lastOwner[64]{};
    bool    hasLastOwner[64]{};
    TeamDirector teams[3]{}; // 1=Axis, 2=Allies
    float nextUpdate = 0.0f;
    std::vector<SectorInfo> sectors;
    std::vector<RawSectorTile> allTiles;
    std::unordered_map<uint64_t, SquadState> squads; // key = (team << 32) | platoonIdx
    std::array<AirStrikeNotice, 4> airStrikes{};
    int airStrikeHead = 0;
    float matchActiveAt = -1.0f;
};

DirectorState g_dir;
InfantryFireRequest g_infFireReq[3]{};
TankAtHelpRequest   g_tankAtReq[3]{};

bool IsPointInStrikeBox(const FVector& pt, const AirStrikeNotice& n, float padCm) {
    const float dx = pt.X - n.centerX;
    const float dy = pt.Y - n.centerY;
    const float c  = std::cos(n.yawRad);
    const float s  = std::sin(n.yawRad);
    const float localAlong =  dx * c + dy * s;
    const float localPerp  = -dx * s + dy * c;
    return (std::fabs(localAlong) <= (n.halfLenCm + padCm)) &&
           (std::fabs(localPerp)  <= (n.halfWidthCm + padCm));
}

bool IsInTankDangerZone(const FVector& pt, const FVector& tankPos, float tankYawRad, float minClearCm = 1550.0f) {
    const float dx = pt.X - tankPos.X;
    const float dy = pt.Y - tankPos.Y;
    if ((dx * dx + dy * dy) < (minClearCm * minClearCm)) return true;
    const float fx = std::cos(tankYawRad);
    const float fy = std::sin(tankYawRad);
    const float along = dx * fx + dy * fy;
    const float perp  = std::fabs(-dx * fy + dy * fx);
    return (along > 0.0f && along < 7000.0f && perp < minClearCm);
}

FVector ClampOutsideTankDangerZone(const FVector& pt, const FVector& tankPos, float tankYawRad,
                                   float preferSide, float minClearCm = 1600.0f) {
    if (!IsInTankDangerZone(pt, tankPos, tankYawRad, minClearCm)) return pt;
    const float fx = std::cos(tankYawRad);
    const float fy = std::sin(tankYawRad);
    const float rx = -fy;
    const float ry = fx;
    const float dx = pt.X - tankPos.X;
    const float dy = pt.Y - tankPos.Y;
    const float along = dx * fx + dy * fy;
    float perp  = dx * rx + dy * ry;
    const float side = (std::fabs(perp) > 100.0f) ? ((perp >= 0.0f) ? 1.0f : -1.0f)
                                                  : ((preferSide >= 0.0f) ? 1.0f : -1.0f);
    if (along > 0.0f && along < 7000.0f && std::fabs(perp) < minClearCm) {
        perp = side * (minClearCm + 150.0f);
    }
    if ((along * along + perp * perp) < (minClearCm * minClearCm)) {
        perp = side * (minClearCm + 200.0f);
    }
    return { tankPos.X + fx * along + rx * perp,
             tankPos.Y + fy * along + ry * perp,
             pt.Z };
}

int CountRecentTimestamps(const std::array<float, 16>& arr, float now, float windowSec) {
    int cnt = 0;
    for (float ts : arr) {
        if (ts > 0.0f && (now - ts) >= 0.0f && (now - ts) <= windowSec) cnt++;
    }
    return cnt;
}

struct SectorGroundCacheEntry {
    void* world   = nullptr;
    float groundZ = 0.0f;
    float srcX    = 0.0f;
    float srcY    = 0.0f;
    bool  valid   = false;
};
std::unordered_map<uint8_t, SectorGroundCacheEntry> g_sectorGroundCache;

uint64_t SquadKey(uint8_t team, int32_t platoonIdx) {
    return (static_cast<uint64_t>(team) << 32) | static_cast<uint32_t>(platoonIdx);
}

void ReportLaneBlockIncident(uint8_t team, int32_t platoonIdx, int lane, float weight, float now) {
    if ((team != 1 && team != 2) || lane < -1 || lane > 1) return;
    const int laneIdx = lane + 1;
    auto& td = g_dir.teams[team];
    td.laneBlockPressure[laneIdx] = std::min(20.0f, td.laneBlockPressure[laneIdx] + weight);
    auto it = g_dir.squads.find(SquadKey(team, platoonIdx));
    if (it != g_dir.squads.end()) {
        auto& sq = it->second;
        sq.laneBlockTimes[sq.laneBlockHead] = now;
        sq.laneBlockHead = (sq.laneBlockHead + 1) & 7;
    }
}

int CountRecentSquadLaneBlocks(const SquadState& sq, float now, float windowSec = 15.0f) {
    int cnt = 0;
    for (float ts : sq.laneBlockTimes) {
        if (ts > 0.0f && (now - ts) <= windowSec) cnt++;
    }
    return cnt;
}

// ---------------------------------------------------------------------------
// Per-Bot Navigation Command, 4-State Slope-Aware Locomotion FSM & Runtime State
// ---------------------------------------------------------------------------
enum class LocoState : uint8_t {
    NavFollow    = 0, // Normal DetourCrowd steering + short slope-aware climbable ledge check
    VaultOrClimb = 1, // Committed native TryNativeVault alignment & execution
    SlopeDetour  = 2, // Slope-aware corridor scan + committed contour around vertical obstacles
    LaneEscape   = 3, // Sustained stall (>=3.5s) or partial-island dead-end recovery + lane feedback
    DropDown     = 4, // Intentional controlled step-off / steep downhill descent (never yanked back up!)
};

enum class WeaponClass : uint8_t {
    MachineGun = 0, // MG42, MG34, M1919, DP-27, Lewis, Bren
    FullAuto   = 1, // PPSh-41, MP40, StG44, Thompson, BAR, FG42, M3 Grease Gun, Sten, Lanchester
    SemiAuto   = 2, // G43, SVT-40, M1 Garand, M1 Carbine, pistols
    BoltAction = 3, // Kar98k, Mosin-Nagant, Lee-Enfield, Springfield, bolt sniper
};

enum class BurstKind : uint8_t {
    None          = 0,
    MgDirect      = 1,
    MgSuppress    = 2,
    AutoDirect    = 3,
    AutoSuppress  = 4,
    SmokeSuppress = 5,
};

struct NavCommand {
    bool    wantMove   = false;
    bool    wantSprint = false;
    bool    lookAtGoal = true;
    FVector goal{};
};

struct BotRuntime {
    uint8_t team = 0;
    int32_t platoonIdx = 0;
    int32_t slotInSquad = 0;
    bool    isLeader = false;
    bool    tunedVault = false;
    bool    rvoEnabled = false;
    bool    silenced1P = false;
    void*   silencedWeapon = nullptr;
    uint8_t meshTickMode = 255;

    // Movement & navigation
    float   stuckSec = 0.0f;
    float   nextWhiskerAt = 0.0f;
    float   nextVaultAt = 0.0f;
    float   sideSign = 1.0f;
    float   smoothYaw = 0.0f;
    bool    hasSmoothYaw = false;
    float   inputScale = 0.0f;
    float   sprintSince = -1.0f;
    float   nextSprintAt = 0.0f;
    float   aimYaw = 0.0f;
    float   bodyYaw = 0.0f;
    bool    hasAimBodyInit = false;
    bool    bodyTurningInPlace = false;
    bool    vaultAligning = false;
    float   vaultAlignUntil = 0.0f;
    float   vaultTargetYaw = 0.0f;
    float   vaultThick = 0.0f;
    float   vaultHeight = 0.0f;
    uint8_t vaultType = 0;
    float   lookPitch = 0.0f;
    float   desiredYaw = 0.0f;
    float   desiredPitch = 0.0f;
    FVector patrolPoint{};
    float   patrolWaitUntil = 0.0f;
    float   patrolExpireAt = 0.0f;
    int     patrolLeg = 0;
    bool    inHoldZone = false;
    std::vector<FVector> path;

    // Combat, CQB sweep & smoke tactics
    void*   targetPawn = nullptr;
    FVector targetPos{};
    float   targetDist = 0.0f;
    float   targetSeenAt = 0.0f;
    float   engageStartAt = 0.0f;
    float   nextSightAt = 0.0f;
    float   breakOffUntil = 0.0f;
    float   lastHealth = 100.0f;
    float   bornAt = 0.0f;
    FVector spawnOrigin{};
    float   spawnBlocked = 0.0f;
    bool    leftSpawn = false;
    float   hurtAt = -99.0f;
    bool    muzzleClear = false;
    float   verifiedAimZ = 0.0f;
    FVector lastEnemyPos{};
    float   lastEnemyAt = -99.0f;
    bool    suppressingSmoke = false;
    float   nextSmokeAt = 0.0f;
    bool    cqbAdvancing = true;
    float   cqbToggleAt = 0.0f;

    // Weapon burst control
    bool    firing = false;
    float   burstToggleAt = 0.0f;
    float   aimJitterYaw = 0.0f;
    float   aimJitterPitch = 0.0f;
    float   nextJitterAt = 0.0f;

    // Native animation state tracking (anti-flicker hysteresis + post-vault recovery + live 3P AnimGraph binding)
    bool    isRunning = false;
    bool    isTargeting = false;
    bool    animVaultActive = false;
    float   postVaultKeepTickUntil = 0.0f;
    float   adsHoldUntil = 0.0f;
    float   adsReadyAt = 0.0f;
    void*   adsWeapon = nullptr;
    uint8_t stance = 0; // 0=Stand, 1=Crouch, 2=Prone
    float   stanceLockedUntil = 0.0f;
    float   stanceChangedAt = -99.0f;
    uint8_t pendingStance = 0;
    uint8_t pendingStancePrio = 0;
    bool    hasPendingStance = false;
    float   proneEnteredAt = -99.0f;
    FVector noPronePos{};
    float   noProneUntil = -99.0f;
    void*   boundAnimInst = nullptr;
    void*   boundSkelMesh = nullptr;
    void*   boundWeapon   = nullptr;

    // Recast + DetourCrowd agent & UE4 FPS Tactical State Machine
    int      crowdIdx = -1;
    uint32_t seenNavVersion = 0;
    uint8_t  tacState = 0; // 0=Advance, 1=Cover, 2=Assault, 3=Hunt, 4=Clear, 5=Smoke, 6=Swing, 7=Overwatch, 8=Push
    uint8_t  lastSector = 255;
    Maneuver lastStage = Maneuver::Advance;
    bool     holdingPost = false;
    FVector  flankPoint{};
    float    flankExpireAt = 0.0f;
    FVector  heardPos{};
    float    heardAt = -99.0f;

    // 4-State Slope-Aware Locomotion FSM, post-vault displacement check & rolling 3s/6s fleet mobility audit
    LocoState    locoState         = LocoState::NavFollow;
    float        locoStateSince    = 0.0f;
    float        locoStateUntil    = 0.0f;
    float        locoCooldownAt    = 0.0f;
    float        locoProbeAt       = 0.0f;
    FVector      locoWaypoint{};
    FVector      locoSavedGoal{};
    bool         hasLocoSavedGoal  = false;
    float        locoMoveYaw       = 0.0f;
    float        partialEndSec     = 0.0f;
    float        laneBlockReportAt = -99.0f;
    bool         vaultFromOffMesh  = false;
    bool         vaultDeepLink     = false;
    bool         hasVaultNormal    = false;
    FVector      vaultObsNormal{};
    HLLNav::Vec3 vaultObsPos{};
    float        vaultObsNormalZ   = 0.0f;
    float        vaultStandRetryAt = 0.0f;
    int          offMeshFailCount  = 0;
    float        laneEscapeStepACooldownAt = 0.0f;
    FVector      netAnchorPos{};
    float        netAnchorAt       = -1.0f;
    bool         navFailCounted    = false;
    float        fallingSince      = -1.0f;
    float        swimmingSince     = -1.0f;
    float        zDropAt           = -99.0f;
    float        nextRedeployAt    = 0.0f;
    FVector      progressAnchorPos{};
    bool         hasProgressAnchor = false;
    FVector      vaultStartPos{};
    float        vaultStartAt      = -99.0f;
    bool         vaultCheckPending = false;
    float        vaultCheckUntil   = 0.0f;
    FVector      noVaultPos{};
    float        noVaultUntil      = 0.0f;
    FVector  auditPos3s{};
    float    auditAt3s        = -1.0f;
    float    wantMoveSec3s    = 0.0f;
    bool     stalled3s        = false;
    FVector  auditPos6s{};
    float    auditAt6s        = -1.0f;
    float    wantMoveSec6s    = 0.0f;
    bool     hardStuck6s      = false;

    // Watchdogs & diagnostics
    float   vaultSince = -1.0f;
    float   floatSince = -1.0f;
    uint8_t losCode = 0;     // 0=none 1=clear 2=hitTarget 3=nearTarget 4=blocked
    float   losHitDist = 0.0f;
    float   losTotal = 0.0f;
    float   feetFixAt = 0.0f;

    // Weapon-state-aware fire controller
    float     nextShotAt = 0.0f;
    float     holdUntil = 0.0f;
    float     nextAdsAt = 0.0f;
    bool      targetIsHuman = false;
    BurstKind burstKind          = BurstKind::None;
    void*     burstWeapon        = nullptr;
    int32_t   burstStartClip     = -1;
    int32_t   burstClipPrev      = -1;
    int32_t   burstAccumRounds   = 0;
    float     burstStartedAt     = -99.0f;
    float     burstLastDrainAt   = -99.0f;
    float     burstNextKickAt    = 0.0f;
    int32_t   burstDriverKicks   = 0;
    uint32_t  burstDiagFlags3D0  = 0;
    float     burstDiagTbs       = 0.0f;
    uint8_t   burstDiagRefire    = 0;
    uint8_t   burstDiagStartState = 0;
    FVector   burstLastAimPos{};
    bool      hasBurstLastAimPos = false;
    bool      burstFollowThrough = false;

    // Cover & peek
    bool    hasCover = false;
    FVector coverPoint{};
    float   coverSearchAt = 0.0f;
    float   coverReachBy = 0.0f;
    float   coverExpireAt = 0.0f;
    float   peekUntil = 0.0f;
    float   peekCooldownUntil = 0.0f;

    // Overnight AI overhaul: Suppression meter, progressive convergence, MG support, Frags & Defender slots
    float   suppression = 0.0f;         // 0..100 suppression meter (zero extra raycasts)
    float   nextSuppAt = 0.0f;
    int     consecutiveShots = 0;
    float   firstSeenTargetAt = -1.0f;
    bool    reactRecorded = false;
    FVector mgPost{};
    bool    hasMgPost = false;
    float   mgPostSearchAt = 0.0f;
    FVector mgSweepPoint{};
    float   mgSweepAt = 0.0f;
    bool    mgSuppressing = false;
    float   mgSweepPhase = 0.0f;
    float   mgSweepAmpDeg = 4.2f;
    float   mgSweepDegPerSec = 3.2f;
    float   mgBurstStartedAt = -99.0f;
    uint8_t mgTargetPriority = 0;
    float   fragWindupAt = 0.0f;
    FVector fragGoal{};
    int     fragThrownCount = 0;
    float   nextFragAt = 0.0f;
    FVector defSlotPos{};
    bool    hasDefSlot = false;
    uint8_t defSlotSector = 255;
    uint8_t defLayer = 0;           // 0=DefCore/Urgent, 1=DefForward, 2=DefTankScreen, 3=DefCounterPush, 4=DefDisperse
    SquadTask defSlotTask = SquadTask::DefCore;
    float   defSlotBuiltAt = -99.0f;
    float   defSlotAppX = 1.0f;
    float   defSlotAppY = 0.0f;
    FVector defSlotAnchorPos{};
    bool    defSlotProjected = false;
    bool    defSlotSettled = false;
    bool    defSlotUrgent = false;
    bool    defSlotIsCoreRim = false;
    int     defSlotSeed = 0;
    FVector lastPos{};
    bool    hasLastPos = false;
    FVector atkChargeSlotPos{};
    bool    hasAtkChargeSlot = false;
    uint8_t atkChargeSlotSector = 255;
    bool    atkChargeSlotProjected = false;
    int     atkChargeSlotSeed = 0;

    // Native C++ AntiTank Rocket Launcher Fire state (Bazooka / Panzerschreck / PIAT only — NEVER AT rifles!)
    bool    atEngaging  = false;
    void*   atWeapon    = nullptr;
    uint8_t atSlot      = 0;
    void*   atTank      = nullptr;
    FVector atAimPos{};
    float   atReadyAt   = 0.0f;
    float   atUntil     = 0.0f;
    int     atShotsLeft = 0;
    float   nextAtAt    = 0.0f;
    float   atAimStableSince   = -1.0f;
    bool    atReloading        = false;
    float   atReloadStartedAt  = -99.0f;
    float   atNextLosAt        = 0.0f;
    bool    atLosClear         = true;
    float   atLosLostAt        = -1.0f;
    float   atEquipRetryAt     = 0.0f;
    float   atCanFireBlockedAt = -1.0f;
    float   atAimZOffsetCm     = 0.0f;
    float   atNextGateLogAt    = 0.0f;
    FVector atHuntGoal{};
    float   atHuntUntil        = 0.0f;

    // R18 Item 1: BotAmmo 3-mode infantry reload & dry-weapon fallback state
    bool    botReloading       = false;
    float   botReloadStartedAt = -99.0f;
    float   botCanReloadWaitAt = -99.0f;
    void*   botReloadWeapon    = nullptr;
    bool    outOfAmmo          = false;
    bool    usingSecondary     = false;
    float   drySwapUntil       = 0.0f;
    bool    meleeCharging      = false;
    float   nextMeleeSwingAt   = 0.0f;
    bool    zombieMeleeHitPending = false;
    float   zombieMeleeHitAt      = 0.0f;
    void*   zombieMeleeTarget     = nullptr;
    float   zombieWanderAt        = 0.0f;
    float   zombieWanderAngle     = 0.0f;

    // Squad Contact Drill & Full-Auto 4-Tier Suppression state
    float   sqReactAt          = -99.0f;
    float   sqSeenContactAt    = -99.0f;
    bool    autoSuppressing    = false;
    bool    squadContactAim    = false;
    float   nextAutoSuppAt     = 0.0f;
    FVector autoSuppPoint{};
    float   autoSuppUntil      = 0.0f;
    float   autoSuppPhase      = 0.0f;
    float   autoSuppAmpDeg     = 3.0f;
    float   autoSuppDegPerSec  = 3.2f;
    uint8_t autoSuppPrio       = 0;

    // Item 8: Zero Moonwalk + Combat-Zone Alert ADS Scanning
    bool    urgentRushing  = false;
    bool    alertAdsScan   = false;
    float   scanOffsetRad  = 0.0f;
    float   scanNextHoldAt = 0.0f;
    int8_t  scanDir        = 1;

    // 4-Tier Significance Manager & Staggered Time-Sliced Brain state
    uint8_t    sigTier             = 0;
    bool       sigApplied          = false;
    bool       lastSigWeaponActive = false;
    bool       throttledInventory  = false;
    float      nextSigAt           = 0.0f;
    void*      lastSigWeapon       = nullptr;
    void*      lastSigBodyMesh     = nullptr;
    int8_t     appliedBodyShadow   = -1; // -1 unknown, 0 off, 1 on
    int8_t     appliedAttachShadow = -1; // -1 unknown, 0 off, 1 on
    int32_t    appliedForcedLod    = -1; // -1 unknown, 0=auto, 1=LOD0, 2=LOD1, 3=LOD2, 4=LOD3
    int8_t     appliedPhysEnable   = -1; // -1 unknown, 0 off, 1 on
    uint32_t   appliedPerfVer      = 0;
    bool       lastSigRendered     = false;
    bool       wantBodyUro         = false;
    uint8_t    appliedHeadBucket   = 255;
    uint8_t    brainSlot           = 0;
    float      nextBrainAt         = 0.0f;
    float      lastCombatAt        = -1.0f;
    float      nextWatchdogAt      = 0.0f;
    float      nextLocoAt          = 0.0f;
    float      lastLocoAt          = -1.0f;
    float      lastSentCtrlYaw     = 1e9f;
    float      lastSentCtrlPitch   = 1e9f;
    NavCommand lastCmd{};
    bool       hasLastCmd          = false;
};

struct LivingActor {
    void*   pawn = nullptr;
    void*   ps = nullptr;
    void*   controller = nullptr;
    void*   weapon = nullptr;
    void*   moveComp = nullptr;
    FVector pos{};
    FVector vel{};
    uint8_t team = 0;
    uint8_t role = 0;
    int32_t platoonIdx = 0;
    bool    isBot = false;
    float   health = 0.0f;
    float   hh = 88.0f;     // capsule half-height (stance aware)
    uint8_t stance = 0;     // AShooterCharacter::CharacterStance (+0x144C)
};

struct ActiveFragBlast {
    FVector pos{};
    uint8_t team = 0;
    float   at = -999.0f;
};
std::array<ActiveFragBlast, 12> g_recentFrags{};
int                             g_recentFragHead = 0;

struct PendingAtShot {
    void*    tankActor    = nullptr;
    uint32_t startTotalHp = 0;
    uint32_t startHullHp  = 0;
    float    firedAt      = 0.0f;
    float    distCm       = 0.0f;
    uint8_t  team         = 0;
};
std::vector<PendingAtShot>             g_pendingAtShots;
std::unordered_map<const void*, uint8_t> g_loggedAtBallistics;

float g_humanFeetGap = 0.0f;   // human mesh-root height above capsule bottom (ground-truth reference)
bool  g_humanFiring  = false;
bool  g_botCdoMeshFixed = false;
FVector g_cachedHumanPos{};
bool    g_hasCachedHumanPos = false;
std::vector<FVector> g_cachedHumanPositions;

bool IsNearAnyHuman(const FVector& pos, float radiusCm) {
    if (!g_cachedHumanPositions.empty()) {
        for (const auto& hp : g_cachedHumanPositions) {
            if (Dist2D(pos, hp) < radiusCm) return true;
        }
        return false;
    }
    return g_hasCachedHumanPos && (Dist2D(pos, g_cachedHumanPos) < radiusCm);
}
float   g_cachedHumanCamFwdX = 1.0f;
float   g_cachedHumanCamFwdY = 0.0f;
SpatialGrid g_spatialGrid{};
uint32_t g_nextBotSlot = 0;
int32_t  g_sigTierCounts[4] = {};
int32_t  g_uroEnabledCount  = 0;
HLLSig::GovernorState g_sigGov{};

void EnsureBotCdoMeshDefault() {
    if (g_botCdoMeshFixed || !g_fnBotClass) return;
    void* bcls = g_fnBotClass();
    if (!bcls) return;
    auto* bcdo = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(bcls) + 0x118);
    if (!bcdo) return;
    auto* bmesh = *reinterpret_cast<uint8_t**>(bcdo + 0x280);
    auto* bcap  = *reinterpret_cast<uint8_t**>(bcdo + 0x290);
    if (!bmesh || !bcap) return;
    const float bhh  = *reinterpret_cast<const float*>(bcap + 0x410);
    const float curZ = *reinterpret_cast<const float*>(bmesh + 0x124);
    if (std::isfinite(bhh) && bhh > 40.0f && bhh < 140.0f && curZ > -10.0f) {
        *reinterpret_cast<float*>(bmesh + 0x124)    = -bhh;
        *reinterpret_cast<float*>(bcdo + 0x2FC + 8) = -bhh;
    }
}

// Root cause of the floating bots: ACharacter::OnStartCrouch/OnEndCrouch re-derive the mesh offset from the
// CLASS DEFAULT object's Mesh RelativeLocation.Z. The native ShooterBot CDO has 0 there, so every native
// crouch/uncrouch/vault stance change lifted the bot mesh by one capsule half-height. Fix the CDO once from
// the human faction pawn CDO (adjusted for any capsule height difference).
void FixBotClassDefaultMesh(void* humanPawn) {
    if (g_botCdoMeshFixed || !g_fnBotClass || !IsValidUObject(humanPawn)) return;
    void* hcls = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(humanPawn) + 0x10);
    void* bcls = g_fnBotClass();
    if (!hcls || !bcls) return;
    auto* hcdo = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(hcls) + 0x118);
    auto* bcdo = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(bcls) + 0x118);
    if (!hcdo || !bcdo) return;
    auto* hmesh = *reinterpret_cast<uint8_t**>(hcdo + 0x280);
    auto* bmesh = *reinterpret_cast<uint8_t**>(bcdo + 0x280);
    auto* hcap  = *reinterpret_cast<uint8_t**>(hcdo + 0x290);
    auto* bcap  = *reinterpret_cast<uint8_t**>(bcdo + 0x290);
    if (!hmesh || !bmesh || !hcap || !bcap) return;
    const float hz  = *reinterpret_cast<const float*>(hmesh + 0x124);
    const float hhh = *reinterpret_cast<const float*>(hcap + 0x410);
    const float bhh = *reinterpret_cast<const float*>(bcap + 0x410);
    g_botCdoMeshFixed = true;
    if (!std::isfinite(hz) || !std::isfinite(hhh) || !std::isfinite(bhh) || hz > -10.0f || hz < -250.0f) {
        if (g_log) g_log("HLLAI: bot CDO mesh fix skipped (humanMeshZ=%.1f hh=%.1f/%.1f)", hz, hhh, bhh);
        return;
    }
    const float oldZ = *reinterpret_cast<const float*>(bmesh + 0x124);
    const float newZ = hz + (hhh - bhh);
    *reinterpret_cast<float*>(bmesh + 0x124) = newZ;      // CDO Mesh RelativeLocation.Z
    *reinterpret_cast<float*>(bcdo + 0x2FC + 8) = newZ;   // CDO BaseTranslationOffset.Z
    if (g_log) g_log("HLLAI: ShooterBot CDO mesh Z %.1f -> %.1f (human %.1f, hh %.1f/%.1f)", oldZ, newZ, hz, hhh, bhh);
}

void* g_lastWorld         = nullptr;
void* g_lastGameState     = nullptr;
float g_simTime           = 0.0f;
float g_lastTickWorldTime = -1.0f;
bool  g_loggedFirstBots   = false;
int   g_atAbortLogs       = 0;
int   g_atEquipLogs       = 0;
int   g_atGateLogs        = 0;
int   g_atNoFireLogs      = 0;
int   g_atUnkWeapLogs     = 0;
int   g_zDropLogs         = 0;
int   g_vaultDiagLogs     = 0;
int   g_autoBurstDiagLogs = 0;
std::unordered_map<void*, BotRuntime> g_bots;
std::unordered_map<const void*, float> g_actorLastFiredAt;
std::unordered_map<const void*, uint8_t> g_weaponRoleTagCache; // 0=other, 1=mg, 2=sniper

// Item 9: Offensive Stalemate Auto Red-Zone Flank GR IPC (flank_gr_req.txt)
wchar_t  g_flankGrReqPath[MAX_PATH] = {};
uint32_t g_flankGrReqSeq            = 0;

// Req 4a: Defender Strongpoint GR Auto-Rebuild IPC (def_gr_respawn_req.txt)
wchar_t  g_defGrRespawnReqPath[MAX_PATH] = {};
uint32_t g_defGrRespawnReqSeq            = 0;

void InitFlankGrReqPath() {
    if (g_flankGrReqPath[0] != L'\0') return;
    HMODULE hMod = nullptr;
    wchar_t dllPath[MAX_PATH] = {};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&InitFlankGrReqPath), &hMod) &&
        hMod && GetModuleFileNameW(hMod, dllPath, MAX_PATH) > 0) {
        wchar_t* slash1 = std::wcsrchr(dllPath, L'\\');
        if (slash1) {
            *slash1 = L'\0';
            wchar_t* slash2 = std::wcsrchr(dllPath, L'\\');
            if (slash2 && _wcsicmp(slash2 + 1, L"dlls") == 0) {
                *slash2 = L'\0';
            }
            std::swprintf(g_flankGrReqPath, MAX_PATH, L"%ls\\flank_gr_req.txt", dllPath);
            std::swprintf(g_defGrRespawnReqPath, MAX_PATH, L"%ls\\def_gr_respawn_req.txt", dllPath);
            return;
        }
    }
    std::swprintf(g_flankGrReqPath, MAX_PATH,
                  L"F:\\Hell Let Loose\\HLL\\Binaries\\Win64\\ue4ss\\Mods\\HLLBotFix\\flank_gr_req.txt");
    std::swprintf(g_defGrRespawnReqPath, MAX_PATH,
                  L"F:\\Hell Let Loose\\HLL\\Binaries\\Win64\\ue4ss\\Mods\\HLLBotFix\\def_gr_respawn_req.txt");
}

void ClearFlankGrReqFile() {
    InitFlankGrReqPath();
    if (g_flankGrReqPath[0] != L'\0') {
        DeleteFileW(g_flankGrReqPath);
    }
}

void ClearDefGrRespawnReqFile() {
    InitFlankGrReqPath();
    if (g_defGrRespawnReqPath[0] != L'\0') {
        DeleteFileW(g_defGrRespawnReqPath);
    }
}

bool WriteDefGrRespawnReqFile(uint32_t seq, uint8_t team, uint8_t sectorKey, const FVector& goal) {
    InitFlankGrReqPath();
    if (g_defGrRespawnReqPath[0] == L'\0') return false;
    char buf[192];
    const int n = std::snprintf(buf, sizeof(buf), "%u|%u|%d|%.1f|%.1f|%.1f\n",
                                seq,
                                static_cast<unsigned>(team),
                                static_cast<int>(sectorKey),
                                goal.X, goal.Y, goal.Z);
    if (n <= 0 || n >= static_cast<int>(sizeof(buf))) return false;

    wchar_t tmpPath[MAX_PATH] = {};
    std::swprintf(tmpPath, MAX_PATH, L"%ls.tmp", g_defGrRespawnReqPath);
    HANDLE h = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(n), &wr, nullptr);
    CloseHandle(h);
    if (ok && wr == static_cast<DWORD>(n)) {
        if (MoveFileExW(tmpPath, g_defGrRespawnReqPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
    }
    DeleteFileW(tmpPath);
    return false;
}

bool WriteFlankGrReqFile(uint32_t seq, uint8_t team, uint8_t sectorKey, int flankSign,
                         const FVector& goal, float appX, float appY,
                         const char* modeTag = nullptr, const FVector* customAnchor = nullptr) {
    InitFlankGrReqPath();
    if (g_flankGrReqPath[0] == L'\0') return false;
    char buf[320];
    int n = 0;
    if (modeTag && modeTag[0] && customAnchor) {
        n = std::snprintf(buf, sizeof(buf), "%u|%u|%d|%d|%.1f|%.1f|%.1f|%.4f|%.4f|%s|%.1f|%.1f|%.1f\n",
                          seq,
                          static_cast<unsigned>(team),
                          static_cast<int>(sectorKey),
                          flankSign,
                          goal.X, goal.Y, goal.Z,
                          appX, appY,
                          modeTag,
                          customAnchor->X, customAnchor->Y, customAnchor->Z);
    } else {
        n = std::snprintf(buf, sizeof(buf), "%u|%u|%d|%d|%.1f|%.1f|%.1f|%.4f|%.4f\n",
                          seq,
                          static_cast<unsigned>(team),
                          static_cast<int>(sectorKey),
                          flankSign,
                          goal.X, goal.Y, goal.Z,
                          appX, appY);
    }
    if (n <= 0 || n >= static_cast<int>(sizeof(buf))) return false;

    wchar_t tmpPath[MAX_PATH] = {};
    std::swprintf(tmpPath, MAX_PATH, L"%ls.tmp", g_flankGrReqPath);
    HANDLE h = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(n), &wr, nullptr);
    CloseHandle(h);
    if (ok && wr == static_cast<DWORD>(n)) {
        if (MoveFileExW(tmpPath, g_flankGrReqPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
    }
    DeleteFileW(tmpPath);
    return false;
}

inline float GetHighDiffAlpha() {
    return std::clamp((g_cfg.difficulty - 1.60f) / 1.40f, 0.0f, 1.0f);
}

inline float GetSightDiffAlpha() {
    return std::clamp((g_cfg.difficulty - 1.40f) / 1.60f, 0.0f, 1.0f);
}

inline float GetBotFireRateScale() {
    return std::clamp(g_cfg.botFireRateScale, 0.25f, 3.0f);
}

inline int GetAutoBurstIntervalSec() {
    return std::clamp(g_cfg.autoBurstIntervalSec, 0, 10);
}

inline int GetOffFlankGrSec() {
    return std::clamp(g_cfg.offFlankGrSec, 30, 900);
}

inline float GetEffectiveFlankGrThresholdSec() {
    if (g_cfg.flankGrTestDelaySec > 0) {
        return static_cast<float>(g_cfg.flankGrTestDelaySec);
    }
    return static_cast<float>(GetOffFlankGrSec());
}

bool IsActorRecentlyFired(const void* pawn, float now, float windowSec = 2.5f) {
    if (!pawn) return false;
    auto it = g_actorLastFiredAt.find(pawn);
    if (it == g_actorLastFiredAt.end()) return false;
    const float age = now - it->second;
    return age >= 0.0f && age <= windowSec;
}

// ---------------------------------------------------------------------------
// Active World Smoke Cloud Tracker (player + AI AHLLGrenadeSmokeEffect actors)
// ---------------------------------------------------------------------------
struct ProvenPassage {
    FVector pos{};
    float   at = -999.0f;
};

struct SmokeCloud {
    FVector pos{};
    float   radius = 820.0f;
    float   zMin   = 0.0f;
    float   zMax   = 0.0f;
};
std::unordered_map<void*, float> g_smokeFirstSeen;
std::vector<SmokeCloud>          g_activeSmokes;
std::array<ProvenPassage, 12>    g_pendingSmokeTargets{};
int                              g_pendingSmokeHead = 0;
float                            g_nextSmokeScanAt  = 0.0f;
float                            g_teamNextSmokeAt[3] = { 0.0f, 0.0f, 0.0f };

struct LiveGarrison {
    FVector pos{};
    uint8_t team = 0;
};
std::vector<LiveGarrison>        g_activeGarrisons;
float                            g_nextGarrisonScanAt = 0.0f;

bool IsGarrisonActor(const void* sp) {
    if (!IsValidUObject(sp)) return false;
    const void* cls = *reinterpret_cast<const void* const*>(reinterpret_cast<const uint8_t*>(sp) + 0x10);
    if (!IsValidUObject(cls)) return false;
    char nm[96]{};
    if (ReadUObjectName(cls, nm, sizeof(nm)) && StrContainsCI(nm, "Garrison")) return true;
    const int32_t clsNum = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x38);
    const auto* const* chain = *reinterpret_cast<const uint8_t* const* const*>(reinterpret_cast<const uint8_t*>(cls) + 0x30);
    if (chain && clsNum >= 0 && clsNum < 32) {
        for (int32_t ci = 0; ci <= clsNum; ++ci) {
            if (!chain[ci]) continue;
            const void* anc = chain[ci] - 0x30;
            if (IsValidUObject(anc) && ReadUObjectName(anc, nm, sizeof(nm)) && StrContainsCI(nm, "Garrison")) {
                return true;
            }
        }
    }
    return false;
}

void UpdateActiveGarrisons(void* gameState, float now) {
    if (now < g_nextGarrisonScanAt) return;
    g_nextGarrisonScanAt = now + 0.50f;
    g_activeGarrisons.clear();
    if (!IsValidUObject(gameState)) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    void* const* spData = *reinterpret_cast<void* const* const*>(gs + 0x410); // AShooterGameState::RegisteredSpawns
    const int32_t spNum = *reinterpret_cast<const int32_t*>(gs + 0x418);
    if (!spData || spNum <= 0 || spNum > 4096) return;
    for (int32_t i = 0; i < spNum; ++i) {
        void* sp = spData[i];
        if (!IsGarrisonActor(sp)) continue;
        const uint8_t team = *(reinterpret_cast<const uint8_t*>(sp) + 0x2A8); // AHLLSpawnPoint::m_OwningTeam
        if (team != 1 && team != 2) continue;
        FVector pos{};
        if (!GetActorLocation(sp, pos)) continue;
        g_activeGarrisons.push_back({ pos, team });
    }
}

struct EnemyGrIntelEntry {
    FVector pos{};
    bool    valid      = false;
    bool    confirmed  = false; // directly spotted within <=42m LOS (or <=18m proximity)
    bool    suspected  = false; // inferred from >=5 enemy sightings inside 65m within 40s
    float   lastSeenAt = -999.0f;
    std::array<float, 8> sightingTimes{};
    int     sightingHead = 0;
};
constexpr int kMaxEnemyGrIntel = 16;
std::array<EnemyGrIntelEntry, kMaxEnemyGrIntel> g_enemyGrIntel[3]{}; // indexed by observer team (1=Axis, 2=Allies)

void RecordEnemySightingForGrIntel(uint8_t observerTeam, const FVector& enemyPos, float now) {
    if (observerTeam != 1 && observerTeam != 2) return;
    const uint8_t enemyTeam = static_cast<uint8_t>(3 - observerTeam);
    auto& table = g_enemyGrIntel[observerTeam];
    for (const auto& gr : g_activeGarrisons) {
        if (gr.team != enemyTeam) continue;
        if (Dist2D(enemyPos, gr.pos) > 6500.0f) continue; // 65m spawn-stream radius
        EnemyGrIntelEntry* slot = nullptr;
        for (auto& e : table) {
            if (e.valid && Dist2D(e.pos, gr.pos) < 1200.0f) { slot = &e; break; }
        }
        if (!slot) {
            for (auto& e : table) {
                if (!e.valid || (now - e.lastSeenAt) > 90.0f) { slot = &e; break; }
            }
            if (!slot) slot = &table[0];
            *slot = EnemyGrIntelEntry{};
            slot->valid = true;
            slot->pos   = gr.pos;
        }
        slot->pos = gr.pos;
        // Deduplicate rapid multi-bot sightings (<0.8s) so 5 bots seeing 1 enemy doesn't instantly confirm
        const int prevIdx = (slot->sightingHead + 7) & 7;
        if (slot->sightingTimes[prevIdx] > 0.0f && (now - slot->sightingTimes[prevIdx]) < 0.8f) {
            continue;
        }
        slot->sightingTimes[slot->sightingHead] = now;
        slot->sightingHead = (slot->sightingHead + 1) & 7;
        int recentCnt = 0;
        for (float ts : slot->sightingTimes) {
            if (ts > 0.0f && (now - ts) >= 0.0f && (now - ts) <= 40.0f) recentCnt++;
        }
        if (recentCnt >= 5) {
            slot->suspected  = true;
            slot->lastSeenAt = now;
        }
    }
}

[[maybe_unused]] void RefreshEnemyGrIntel(void* world, const std::vector<LivingActor>& actors, float now) {
    for (uint8_t team = 1; team <= 2; ++team) {
        const uint8_t enemyTeam = static_cast<uint8_t>(3 - team);
        auto& table = g_enemyGrIntel[team];

        // Expire entries older than 90s or whose underlying enemy garrison was destroyed
        for (auto& e : table) {
            if (!e.valid) continue;
            bool stillAlive = false;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team == enemyTeam && Dist2D(gr.pos, e.pos) < 1200.0f) {
                    e.pos = gr.pos;
                    stillAlive = true;
                    break;
                }
            }
            if (!stillAlive || ((e.confirmed || e.suspected) && (now - e.lastSeenAt) > 90.0f)) {
                e = EnemyGrIntelEntry{};
            }
        }

        // Visual LOS confirmation: check living friendlies within 42m of each enemy GR (cap 4 traces/team/sec)
        int losTracesLeft = 4;
        for (const auto& gr : g_activeGarrisons) {
            if (gr.team != enemyTeam) continue;
            bool spottedNow = false;
            const LivingActor* bestObs = nullptr;
            float bestObsD = 4201.0f;
            for (const auto& a : actors) {
                if (a.team != team || a.health <= 0.0f) continue;
                if (std::fabs(a.pos.Z - gr.pos.Z) > 1200.0f) continue;
                const float d = Dist2D(a.pos, gr.pos);
                if (d <= 1800.0f) {
                    spottedNow = true; // <=18m close proximity auto-spot (radio noise / direct view)
                    break;
                }
                if (d < bestObsD) {
                    bestObsD = d;
                    bestObs  = &a;
                }
            }
            if (!spottedNow && bestObs && world && losTracesLeft > 0) {
                losTracesLeft--;
                FHitResult_UE425 hit{};
                const FVector eye{ bestObs->pos.X, bestObs->pos.Y, bestObs->pos.Z + bestObs->hh * 0.72f };
                const FVector grTop{ gr.pos.X, gr.pos.Y, gr.pos.Z + 105.0f };
                if (!LineTrace(world, eye, grTop, 3 /*ECC_Visibility*/, bestObs->pawn, nullptr, hit, bestObs->weapon) ||
                    (hit.Flags & 1u) == 0 || hit.Distance >= bestObsD - 280.0f) {
                    spottedNow = true;
                }
            }
            if (!spottedNow) continue;

            EnemyGrIntelEntry* slot = nullptr;
            for (auto& e : table) {
                if (e.valid && Dist2D(e.pos, gr.pos) < 1200.0f) { slot = &e; break; }
            }
            if (!slot) {
                for (auto& e : table) {
                    if (!e.valid) { slot = &e; break; }
                }
                if (!slot) slot = &table[0];
                *slot = EnemyGrIntelEntry{};
                slot->valid = true;
            }
            slot->pos        = gr.pos;
            slot->confirmed  = true;
            slot->lastSeenAt = now;
        }
    }
}

[[maybe_unused]] bool IsEnemyGrKnown(uint8_t observerTeam, const FVector& grPos, float now) {
    if (observerTeam != 1 && observerTeam != 2) return false;
    for (const auto& e : g_enemyGrIntel[observerTeam]) {
        if (!e.valid || (!e.confirmed && !e.suspected)) continue;
        if ((now - e.lastSeenAt) > 90.0f) continue;
        if (Dist2D(e.pos, grPos) < 1200.0f) return true;
    }
    return false;
}

bool FindNearbyEnemyGarrison(uint8_t team, const FVector& pos, float maxDistCm, FVector& outPos, float& outDist) {
    if (team != 1 && team != 2) return false;
    const uint8_t enemyTeam = static_cast<uint8_t>(3 - team);
    const float maxDz = (maxDistCm > 5000.0f) ? 2200.0f : 850.0f;
    float bestD = maxDistCm + 1.0f;
    bool found = false;
    for (const auto& gr : g_activeGarrisons) {
        if (gr.team != enemyTeam) continue;
        if (std::fabs(gr.pos.Z - pos.Z) > maxDz) continue;
        const float d = Dist2D(pos, gr.pos);
        if (d > maxDistCm || d >= bestD) continue;
        bestD = d;
        outPos = gr.pos;
        found = true;
    }
    if (found) outDist = bestD;
    return found;
}

bool HasFriendlyGarrisonNear(uint8_t team, const FVector& pos, float maxDistCm) {
    if (team != 1 && team != 2) return false;
    for (const auto& gr : g_activeGarrisons) {
        if (gr.team != team) continue;
        if (Dist2D(pos, gr.pos) <= maxDistCm) return true;
    }
    return false;
}

bool IsSquadDefRecalled(uint8_t team, const SquadOrder& ord, bool isLeader = false) {
    if ((team != 1 && team != 2) || !ord.hasGoal || ord.role != SquadRole::Defend) return false;
    const auto& td = g_dir.teams[team];
    if (!td.hasDef || ord.sectorIndex != td.def.index) return false;
    if (td.defAlertLevel == 0) return false;
    // DefCore Squad Leader holds outer rim / safe flank (34..52m) unless Critical (defAlertLevel >= 2)
    if (isLeader && ord.task == SquadTask::DefCore && td.defAlertLevel < 2) return false;
    if (td.defAlertLevel == 1) {
        return (ord.task == SquadTask::DefCore) || ord.recalledToCircle;
    }
    return ord.recalledToCircle;
}

bool IsTeamDefUrgent(uint8_t team, const SquadOrder& ord, bool isLeader = false) {
    return IsSquadDefRecalled(team, ord, isLeader);
}

bool IsBotAtkCharging(uint8_t team, const SquadOrder& ord) {
    if ((team != 1 && team != 2) || !ord.hasGoal || ord.role != SquadRole::Attack) return false;
    if (ord.holdForFriendlyBomb) return false;
    if (ord.task == SquadTask::AtkSuppress || ord.task == SquadTask::AtkGather ||
        ord.task == SquadTask::AtkTankEscort || ord.task == SquadTask::AtkConsolidate) return false;
    if (!ord.chargeSquad) return false;
    const auto& td = g_dir.teams[team];
    return td.hasAtk && ord.sectorIndex == td.atk.index &&
           (td.atkCharge ||
            (td.atkPlaybook == AtkPlaybook::MassedWave && td.wavePhase == TeamDirector::WavePhase::Surge));
}

void UpdateActiveSmokes(void* world, float now) {
    if (now < g_nextSmokeScanAt) return;
    const bool hadSmokeActivity = !g_activeSmokes.empty() || !g_smokeFirstSeen.empty() || !g_pendingSmokeTargets.empty();
    g_activeSmokes.clear();
    void* smokeCls = g_fnSmokeEffectClass ? g_fnSmokeEffectClass() : nullptr;
    if (!smokeCls || !IsValidUObject(world)) {
        g_nextSmokeScanAt = now + 1.25f;
        g_stats.activeSmokes = 0;
        return;
    }
    void* level = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(world) + 0x30); // UWorld::PersistentLevel
    if (!IsValidUObject(level)) {
        g_nextSmokeScanAt = now + 1.25f;
        g_stats.activeSmokes = 0;
        return;
    }
    const auto& arr = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<uint8_t*>(level) + 0x98); // ULevel::Actors
    if (arr.Data && arr.Num > 0 && arr.Num <= 16384) {
        for (int32_t i = 0; i < arr.Num; ++i) {
            void* act = arr.Data[i];
            if (!act || !IsValidUObject(act) || !IsA(act, smokeCls)) continue;
            auto it = g_smokeFirstSeen.find(act);
            if (it == g_smokeFirstSeen.end()) {
                it = g_smokeFirstSeen.emplace(act, now).first;
            }
            const float age = now - it->second;
            if (age < 1.1f || age > 44.0f) continue; // 1.1s build-up, ~40s opaque billow
            FVector spos{};
            if (!GetActorLocation(act, spos)) continue;
            float rad = 840.0f;
            if (age < 3.8f) {
                rad = 300.0f + (age - 1.1f) * ((840.0f - 300.0f) / 2.7f);
            } else if (age > 36.0f) {
                rad = 840.0f - (age - 36.0f) * ((840.0f - 360.0f) / 8.0f);
            }
            g_activeSmokes.push_back({ spos, rad, spos.Z - 230.0f, spos.Z + 540.0f });
        }
    }
    for (auto it = g_smokeFirstSeen.begin(); it != g_smokeFirstSeen.end(); ) {
        if (!IsValidUObject(it->first) || (now - it->second) > 55.0f) it = g_smokeFirstSeen.erase(it);
        else ++it;
    }
    const bool hasSmokeActivity = !g_activeSmokes.empty() || !g_smokeFirstSeen.empty() || !g_pendingSmokeTargets.empty();
    // P1-3: Idle smoke scans drop to 0.8Hz (1.25s) when zero smokes active/pending; instant 2.86Hz (0.35s) when active!
    g_nextSmokeScanAt = now + ((hadSmokeActivity || hasSmokeActivity) ? 0.35f : 1.25f);
    g_stats.activeSmokes = static_cast<int32_t>(g_activeSmokes.size());
}

bool IsSegmentBlockedBySmoke(const FVector& p0, const FVector& p1, FVector* outSmokeEntry = nullptr) {
    if (g_activeSmokes.empty()) return false;
    const float vx = p1.X - p0.X;
    const float vy = p1.Y - p0.Y;
    const float vz = p1.Z - p0.Z;
    const float lenSq = vx * vx + vy * vy + vz * vz;
    if (lenSq < 280.0f * 280.0f) return false; // <2.8m point-blank physical collision range
    const float invLenSq = 1.0f / lenSq;
    for (const auto& sc : g_activeSmokes) {
        const float wx = sc.pos.X - p0.X;
        const float wy = sc.pos.Y - p0.Y;
        const float wz = sc.pos.Z - p0.Z;
        const float t = std::max(0.0f, std::min(1.0f, (wx * vx + wy * vy + wz * vz) * invLenSq));
        const float qx = p0.X + vx * t;
        const float qy = p0.Y + vy * t;
        const float qz = p0.Z + vz * t;
        if (qz < sc.zMin || qz > sc.zMax) continue;
        const float dx = qx - sc.pos.X;
        const float dy = qy - sc.pos.Y;
        if (dx * dx + dy * dy <= sc.radius * sc.radius) {
            if (outSmokeEntry) {
                const float entryT = std::max(0.0f, t - 0.12f);
                *outSmokeEntry = { p0.X + vx * entryT, p0.Y + vy * entryT, p0.Z + vz * entryT };
            }
            return true;
        }
    }
    return false;
}

bool HasSmokeNearPoint(const FVector& pt, float now, float radiusCm = 1150.0f) {
    for (const auto& sc : g_activeSmokes) {
        if (Dist2D(sc.pos, pt) < radiusCm) return true;
    }
    for (const auto& ps : g_pendingSmokeTargets) {
        if ((now - ps.at) < 6.5f && Dist2D(ps.pos, pt) < radiusCm) return true;
    }
    return false;
}

void* FindBotSmokeGrenadeWeapon(void* pawn) {
    if (!IsValidUObject(pawn) || !g_fnGrenadeWeapClass || !g_fnSmokeEffectClass) return nullptr;
    void* grenCls  = g_fnGrenadeWeapClass();
    void* smokeCls = g_fnSmokeEffectClass();
    if (!grenCls || !smokeCls) return nullptr;
    // AShooterCharacter::Inventory (+0x8C0): TArray<AShooterWeapon*>
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(pawn) + 0x8C0);
    if (!inv.Data || inv.Num <= 0 || inv.Num > 16) return nullptr;
    for (int32_t i = 0; i < inv.Num; ++i) {
        void* w = inv.Data[i];
        if (!IsValidUObject(w) || !IsA(w, grenCls)) continue;
        auto* wb = reinterpret_cast<uint8_t*>(w);
        void* projCls = *reinterpret_cast<void**>(wb + 0xBB0); // AShooterWeapon_Grenade::ProjectileClass
        if (!IsValidUObject(projCls)) continue;
        void* projCdo = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(projCls) + 0x118); // ClassDefaultObject
        if (!IsValidUObject(projCdo)) continue;
        void* effectCls = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(projCdo) + 0x240); // AHLLGrenade::EffectTemplate
        if (IsClassChildOf(effectCls, smokeCls)) {
            return w; // Verified Smoke Grenade (M18 / Nb39 / RDG-2 / No.77) - NEVER a Frag!
        }
    }
    return nullptr;
}

void* FindBotFragGrenadeWeapon(void* pawn) {
    if (!IsValidUObject(pawn) || !g_fnGrenadeWeapClass || !g_fnSmokeEffectClass) return nullptr;
    void* grenCls  = g_fnGrenadeWeapClass();
    void* smokeCls = g_fnSmokeEffectClass();
    if (!grenCls || !smokeCls) return nullptr;
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(pawn) + 0x8C0);
    if (!inv.Data || inv.Num <= 0 || inv.Num > 16) return nullptr;
    char wname[128]{};
    char pname[128]{};
    for (int32_t i = 0; i < inv.Num; ++i) {
        void* w = inv.Data[i];
        if (!IsValidUObject(w) || !IsA(w, grenCls)) continue;
        auto* wb = reinterpret_cast<uint8_t*>(w);
        void* projCls = *reinterpret_cast<void**>(wb + 0xBB0);
        if (!IsValidUObject(projCls)) continue;
        void* projCdo = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(projCls) + 0x118);
        if (!IsValidUObject(projCdo)) continue;
        void* effectCls = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(projCdo) + 0x240);
        if (IsClassChildOf(effectCls, smokeCls)) continue; // Exclude smoke grenades
        wname[0] = '\0'; pname[0] = '\0';
        ReadUObjectName(w, wname, sizeof(wname));
        ReadUObjectName(projCls, pname, sizeof(pname));
        auto isNonFrag = [](const char* s) {
            return StrContainsCI(s, "smoke") || StrContainsCI(s, "satchel") || StrContainsCI(s, "mine") ||
                   StrContainsCI(s, "flare") || StrContainsCI(s, "ammo") || StrContainsCI(s, "bandage") ||
                   StrContainsCI(s, "wrench") || StrContainsCI(s, "watch") || StrContainsCI(s, "torch") ||
                   StrContainsCI(s, "supply");
        };
        if (isNonFrag(wname) || isNonFrag(pname)) continue;
        return w; // Verified Lethal Frag Grenade (Mk2 / M43 / F1 / Mills)
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Native Character / Movement / Weapon Wrappers
// ---------------------------------------------------------------------------
bool IsBotOwnedWeaponInstance(const void* weapon) {
    if (!IsValidUObject(weapon) || !g_fnBotClass) return false;
    const auto* w = reinterpret_cast<const uint8_t*>(weapon);
    // NEVER mutate Class Default Objects (RF_ClassDefaultObject = 0x10)
    const uint32_t objFlags = *reinterpret_cast<const uint32_t*>(w + 0x08);
    if ((objFlags & 0x10u) != 0u) return false;
    // STRICTLY require owning MyPawn (+0x3C8) to be an AShooterBot instance (NEVER human!)
    void* ownerPawn = *reinterpret_cast<void* const*>(w + 0x3C8);
    if (!IsValidUObject(ownerPawn)) return false;
    return IsA(ownerPawn, g_fnBotClass());
}

void SetBotWantsToFirePrimary(void* pawn, bool want) {
    if (!IsValidUObject(pawn) || !g_fnBotClass) return;
    auto* p = reinterpret_cast<uint8_t*>(pawn);
    const uint32_t objFlags = *reinterpret_cast<const uint32_t*>(p + 0x08);
    if ((objFlags & 0x10u) != 0u) return;
    if (!IsA(pawn, g_fnBotClass())) return;
    // AShooterCharacter::Tick -> TickWeaponFire (0x00BCFA60 at 0x00BCFBBF..0x00BCFC04) cancels native
    // weapon refire on frame N+1 if (*(pawn + 0x624) & 0x0C) == 0 while CurrentFireMode/QueuedFireMode != 0!
    // Bit 0x04 = bWantsToFirePrimary (mirrored identically to AShooterCharacter::OnStart/StopFirePrimary).
    if (want) *(p + 0x624) |= 0x04u;
    else      *(p + 0x624) &= static_cast<uint8_t>(~0x04u);
}

void ZeroProneMicroVelocity(const LivingActor& a, float maxSpdSq = 400.0f) {
    // AShooterCharacter::CanFire (0x00BC7FD0 at 0x00BC8138..0x00BC819A) rejects prone firing whenever
    // any velocity component exceeds 1e-4 cm/s! Zero residual slope drift on stationary/firing prone bots.
    if (a.stance != 2u || !IsValidUObject(a.moveComp)) return;
    float* v = reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(a.moveComp) + 0xC4);
    if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return;
    const float v2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (v2 > 0.0f && v2 < maxSpdSq) {
        v[0] = 0.0f;
        v[1] = 0.0f;
        v[2] = 0.0f;
    }
}

void EnsureBotAdsDelayReady(const LivingActor& a, const BotRuntime& br, void* world) {
    if (!IsBotOwnedWeaponInstance(a.weapon) || !IsValidUObject(world)) return;
    if (!br.isTargeting || g_simTime < br.adsReadyAt) return;
    const auto* p = reinterpret_cast<const uint8_t*>(a.pawn);
    if ((*(p + 0x12A8) & 0x02u) == 0u) return; // bIsTargeting must already be active
    auto* w = reinterpret_cast<uint8_t*>(a.weapon);
    const uint32_t cfgFlags = *reinterpret_cast<const uint32_t*>(w + 0x3D0);
    if ((cfgFlags & 0x1000u) == 0u) return; // bOnlyFireInADS not set
    const float worldTime   = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520);
    const float adsMinDelay = *reinterpret_cast<const float*>(w + 0x3D4);
    if (!std::isfinite(worldTime) || !std::isfinite(adsMinDelay) || adsMinDelay <= 0.0f || adsMinDelay >= 5.0f) return;
    float& lastEnterAds = *reinterpret_cast<float*>(w + 0x734);
    if (!std::isfinite(lastEnterAds) || (worldTime - lastEnterAds) < adsMinDelay) {
        lastEnterAds = worldTime - adsMinDelay - 0.05f;
    }
}

void SetBotRunning(void* pawn, BotRuntime& br, bool want) {
    auto* p = reinterpret_cast<uint8_t*>(pawn);
    // A late movement decision must never cancel the same frame's shoulder request or an active burst.
    if (br.isTargeting || br.firing || (*(p + 0x12A8) & 3u)) want = false;
    if (!want) br.sprintSince = -1.0f;
    const bool hwRunning = ((*(p + 0x624)) & 0x03u) != 0;
    if (br.isRunning == want && hwRunning == want) return;
    if (br.isRunning && !want) {
        br.nextSprintAt = g_simTime + 0.85f; // prevent rapid sprint-jog-sprint arm flapping
    }
    br.isRunning = want;
    if (g_fnSetRunning) g_fnSetRunning(pawn, want, false);
}

void SetBotTargeting(void* pawn, BotRuntime& br, bool want, float now) {
    // AShooterCharacter::Tick (0x00BED0B1..0x00BED10D) runs every frame on locally-controlled
    // ListenServer pawns and compares bit0 (bWantsToTarget) against bit1 (bIsTargeting):
    //   * bit0==0 && bit1==1 -> Tick calls StopTargeting() on the VERY NEXT FRAME (stuck waist/hipfire!).
    //   * bit0==1 && bit1==0 -> Tick calls CanTarget() (0x00BC7AD0), which rejects AShooterAIController!
    //   * bit0==1 && bit1==1 -> Tick takes the equal branch (0x00BED0C4 -> 0x00BED0FD) and keeps ADS ON!
    // Setting bit0 alongside SetTargeting(true) raises the 3P rifle cleanly to the shoulder AND
    // switches AShooterWeapon::GetSpreadConfig (0x00E4AE70) from hipfire (+0x358) to ADS (+0x388)!
    auto* flags = reinterpret_cast<uint8_t*>(pawn) + 0x12A8;
    void* weapon = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(pawn) + 0x610);
    const bool targeting = (*flags & 0x02u) != 0;
    if (want && weapon) br.adsHoldUntil = now + 0.42f;
    if (weapon && (want || (br.isTargeting && now < br.adsHoldUntil))) {
        SetBotRunning(pawn, br, false);
        if (!br.isTargeting || br.adsWeapon != weapon || !targeting) {
            br.adsReadyAt = now + (0.10f - 0.04f * GetHighDiffAlpha());
            if (br.adsWeapon != weapon || !br.isTargeting) br.nextAdsAt = now;
        }
        br.adsWeapon = weapon;
        br.isTargeting = true;
        *flags |= 0x01u; // bWantsToTarget = 1
        if (!targeting && now >= br.nextAdsAt && g_fnSetTargeting) {
            br.nextAdsAt = now + 0.12f;
            g_fnSetTargeting(pawn, true);
        }
    } else {
        br.isTargeting = false;
        br.adsWeapon = nullptr;
        *flags &= ~0x01u;
        if (targeting && g_fnSetTargeting) g_fnSetTargeting(pawn, false);
    }
}

bool IsBotWeaponReloading(const LivingActor& a, const BotRuntime& br) {
    if (br.atReloading || br.botReloading) return true;
    if (!IsValidUObject(a.weapon)) return false;
    if (g_fnWeapIsReloading && g_fnWeapIsReloading(a.weapon)) return true;
    const uint8_t state = *(reinterpret_cast<const uint8_t*>(a.weapon) + 0x5E4);
    return state == 3;
}

bool IsBotInCombatZone(const LivingActor& a, const BotRuntime& br, const SquadState& sq, float now) {
    if ((now - sq.lastContactAt) < 20.0f) return true;
    if ((now - br.heardAt) < 12.0f) return true;
    if (sq.order.hasGoal && Dist2D(a.pos, sq.order.goal) <= 11500.0f) return true;
    if (a.team == 1 || a.team == 2) {
        const auto& td = g_dir.teams[a.team];
        if ((now - td.lastTeamContactAt) < 20.0f) return true;
        if (td.hasAtk && Dist2D(a.pos, td.atk.pos) <= 11500.0f) return true;
        if (td.hasDef && Dist2D(a.pos, td.def.pos) <= 11500.0f) return true;
    }
    return false;
}

float ComputePriorityEnemyYaw(const LivingActor& a, const BotRuntime& br, const SquadState& sq,
                              float now, float fallbackYaw) {
    // Priority: sq.lastContactPos > br.heardPos > Director smoothAppX/Y > fallbackYaw
    if ((now - sq.lastContactAt) < 20.0f && Dist2D(a.pos, sq.lastContactPos) > 120.0f) {
        return std::atan2(sq.lastContactPos.Y - a.pos.Y, sq.lastContactPos.X - a.pos.X);
    }
    if ((now - br.heardAt) < 12.0f && Dist2D(a.pos, br.heardPos) > 120.0f) {
        return std::atan2(br.heardPos.Y - a.pos.Y, br.heardPos.X - a.pos.X);
    }
    if (a.team == 1 || a.team == 2) {
        const auto& td = g_dir.teams[a.team];
        if (sq.order.role == SquadRole::Attack && sq.order.hasGoal && Dist2D(a.pos, sq.order.goal) > 250.0f) {
            return std::atan2(sq.order.goal.Y - a.pos.Y, sq.order.goal.X - a.pos.X);
        }
        if (td.hasSmoothApp) {
            return std::atan2(td.smoothAppY, td.smoothAppX);
        }
    }
    return fallbackYaw;
}

void ApplyAlertAdsScan(const LivingActor& a, BotRuntime& br, const SquadState& sq,
                       float now, float fallbackYaw) {
    if (br.outOfAmmo) {
        br.desiredYaw   = fallbackYaw;
        br.desiredPitch = 0.0f;
        br.alertAdsScan = false;
        SetBotTargeting(a.pawn, br, false, now);
        return;
    }
    constexpr float kMaxScanRad = 28.0f * kDegRad; // +-28 deg tactical sub-sector sweep
    if (now >= br.scanNextHoldAt) {
        br.scanNextHoldAt = now + 1.2f + Rand01() * 1.2f; // hold each sub-sector 1.2..2.4s
        const float r = Rand01();
        if (std::abs(br.scanOffsetRad) < 0.12f) {
            br.scanDir = (r < 0.5f) ? 1 : -1;
            br.scanOffsetRad = static_cast<float>(br.scanDir) * (0.24f + Rand01() * (kMaxScanRad - 0.24f));
        } else if (r < 0.38f) {
            br.scanOffsetRad = RandSigned() * 0.10f;
        } else {
            br.scanDir = (br.scanOffsetRad > 0.0f) ? -1 : 1;
            br.scanOffsetRad = static_cast<float>(br.scanDir) * (0.20f + Rand01() * (kMaxScanRad - 0.20f));
        }
    }
    const float baseYaw = ComputePriorityEnemyYaw(a, br, sq, now, fallbackYaw);
    br.desiredYaw   = WrapAngleRad(baseYaw + br.scanOffsetRad);
    br.desiredPitch = 0.0f;
    br.alertAdsScan = true;
    SetBotRunning(a.pawn, br, false);
    SetBotTargeting(a.pawn, br, true, now);
}

bool RifleReady(const LivingActor& a, const BotRuntime& br, float now) {
    const auto* p = reinterpret_cast<const uint8_t*>(a.pawn);
    return br.isTargeting && !br.isRunning && a.weapon && a.weapon == br.adsWeapon &&
           now >= br.adsReadyAt && (*(p + 0x12A8) & 3u) == 3u && !(*(p + 0x624) & 3u) &&
           std::abs(br.lookPitch - br.desiredPitch) < 9.5f;
}

// Unified Single-Point Stance Arbiter (eliminates prone/stand oscillation "仰卧起坐"):
//   Every module submits a prioritized stance request via RequestStance(); ResolveBotStance() executes
//   EXACTLY ONCE per bot per frame with minimum dwell locks on ALL transitions (including standing up!),
//   prone-eye LOS verification, 20s spot blacklisting, 3s lost-target hold, and step-down (Prone->Crouch->Stand).
constexpr uint8_t kStancePrioPatrol     = 10;
constexpr uint8_t kStancePrioMove       = 68;
constexpr uint8_t kStancePrioCombat     = 71;
constexpr uint8_t kStancePrioCoverRush  = 72;
constexpr uint8_t kStancePrioMg         = 73;
constexpr uint8_t kStancePrioHeavySupp  = 74;
constexpr uint8_t kStancePrioCloseEnemy = 85;
constexpr uint8_t kStancePrioDefRecall  = 95;
constexpr uint8_t kStancePrioVault      = 100;

void* GetShooterMove(void* pawn) {
    auto* p = reinterpret_cast<uint8_t*>(pawn);
    void* m = *reinterpret_cast<void**>(p + 0x840);
    if (!IsValidUObject(m)) m = *reinterpret_cast<void**>(p + 0x288);
    return IsValidUObject(m) ? m : nullptr;
}

void RequestStance(BotRuntime& br, uint8_t want, uint8_t prio) {
    if (!br.hasPendingStance || prio >= br.pendingStancePrio) {
        br.pendingStance     = want;
        br.pendingStancePrio = prio;
        br.hasPendingStance  = true;
    }
}

void CommitBotStanceNow(void* pawn, BotRuntime& br, uint8_t want, float now) {
    if (br.stance == want) return;
    void* m = GetShooterMove(pawn);
    if (!m || !g_fnCMCSetWantsProne) return;
    auto* mb = reinterpret_cast<uint8_t*>(m);
    const uint8_t prev = br.stance;
    if (want == 2) {
        g_fnCMCSetWantsProne(m, true);
        br.proneEnteredAt    = now;
        br.stanceLockedUntil = now + 7.8f + Rand01() * 2.4f; // 7.8..10.2s prone dwell (keeps stFlips <= 2.2/b/m)
    } else {
        g_fnCMCSetWantsProne(m, false);          // clears wants-crouch and wants-prone
        if (want == 1) *(mb + 0x388) |= 0x10u;   // bWantsToCrouch
        br.stanceLockedUntil = now + 8.0f + Rand01() * 2.5f; // 8.0..10.5s dwell keeps stFlips well below 3.0/b/m
    }
    if (prev == 2) {
        g_stats.proneExitsTotal++;
        if (br.proneEnteredAt > 0.0f && (now - br.proneEnteredAt) < 4.0f) {
            g_stats.shortProneExits++;
        }
    }
    br.stanceChangedAt = now;
    br.stance = want;
    g_stats.stanceFlips++;
}

void ResolveBotStance(void* world, const LivingActor& a, BotRuntime& br, float now, int& traceBudget) {
    if (!br.hasPendingStance) return;
    uint8_t want = br.pendingStance;
    const uint8_t prio = br.pendingStancePrio;
    br.hasPendingStance  = false;
    br.pendingStancePrio = 0;

    // 1. Lost-target grace while prone/crouch: hold posture for 4.0s after losing enemy, then step Prone->Crouch first!
    if (!br.targetPawn && !br.mgSuppressing && !br.suppressingSmoke && !br.autoSuppressing &&
        br.stance > 0 && want == 0 && prio < kStancePrioCloseEnemy) {
        const float lostFor = now - br.lastEnemyAt;
        if (lostFor >= 0.0f && lostFor < 4.0f) {
            return; // hold current stance & keep watching LKP
        }
        if (br.stance == 2 && lostFor < 6.0f) {
            want = 1; // step down Prone -> Crouch first, never snap straight to Stand
        }
    }

    // 2. Minimum dwell lock applies to ALL transitions (including standing up!),
    //    NEVER break prone (<4.1s since proneEnteredAt) except for Critical DefRecall(95) or Vault(100)!
    //    HeavySupp can only interrupt Standing(0) after >=4.5s since last flip (prevents Remagen static-duel stFlips > 3.0).
    if (want != br.stance && now < br.stanceLockedUntil) {
        const bool proneYoung = (br.stance == 2 && br.proneEnteredAt > 0.0f && (now - br.proneEnteredAt) < 4.1f);
        const bool canInterrupt =
            (prio >= kStancePrioDefRecall) ||
            (!proneYoung && prio >= kStancePrioCloseEnemy) ||
            (br.stance == 0 && prio >= kStancePrioHeavySupp && want > 0 && (now - br.stanceChangedAt) >= 4.5f);
        if (!canInterrupt) return;
    }

    // 3. Smooth step-down when leaving prone for routine movement (Prone -> Crouch -> Stand)
    if (br.stance == 2 && want == 0 && prio < kStancePrioCloseEnemy) {
        want = 1;
    }

    // 4. Prone-eye LOS pre-check BEFORE going prone (prevents dropping into grass/low-wall then immediately standing up!)
    if (want == 2 && br.stance != 2) {
        if (now < br.noProneUntil && Dist2D(a.pos, br.noPronePos) < 400.0f) {
            want = 1;
        } else if ((br.targetPawn || br.mgSuppressing) && traceBudget > 0) {
            const FVector aimPt = br.targetPawn
                ? FVector{ br.targetPos.X, br.targetPos.Y, br.verifiedAimZ != 0.0f ? br.verifiedAimZ : br.targetPos.Z + 32.0f }
                : br.mgSweepPoint;
            const float dAim = Dist2D(a.pos, aimPt);
            if (dAim > 300.0f) {
                traceBudget--;
                FHitResult_UE425 hProne{};
                const FVector proneEye{ a.pos.X, a.pos.Y, a.pos.Z - a.hh + 26.0f };
                if (LineTrace(world, proneEye, aimPt, 3 /*ECC_Visibility*/, a.pawn, br.targetPawn, hProne, a.weapon) &&
                    (hProne.Flags & 1u) != 0 && hProne.Distance < dAim - 180.0f) {
                    br.noPronePos   = a.pos;
                    br.noProneUntil = now + 20.0f;
                    want = 1; // blocked from prone -> crouch instead and blacklist spot for 20s
                }
            }
        }
    }

    if (want != br.stance) {
        CommitBotStanceNow(a.pawn, br, want, now);
    }
}

void AddBotMovementInput(void* pawn, const FVector& dir, float scale) {
    auto** vt = *reinterpret_cast<void***>(pawn);
    using FnAddInput = void(*)(void*, const FVector*, float, bool);
    reinterpret_cast<FnAddInput>(vt[0x728 / 8])(pawn, &dir, scale, true);
}

void SetBotControlRotation(void* controller, const FRotator& rot) {
    if (!IsValidUObject(controller)) return;
    auto** vt = *reinterpret_cast<void***>(controller);
    using FnSetRot = void(*)(void*, const FRotator*);
    reinterpret_cast<FnSetRot>(vt[0x668 / 8])(controller, &rot);
}

// Rotate the bot's pelvis/legs (ActorRotation) WITHOUT letting AShooterAIController::UpdateControlRotation
// force ActorRotation == ControlRotation every frame! Temporarily sets bUseControllerRotationYaw (bit 1)
// around APawn::FaceRotation (0x02761FF0), then clears bits 0..2 so ControlRotation (head/torso/rifle
// AimOffset) stays smoothly decoupled from ActorRotation (pelvis/legs).
void SetBotBodyYaw(void* pawn, float yawRad, float dt) {
    if (!g_fnCharFaceRotation || !IsValidUObject(pawn) || !std::isfinite(yawRad)) return;
    auto* p = reinterpret_cast<uint8_t*>(pawn);
    const FRotator brot{ 0.0f, yawRad * kRadDeg, 0.0f };
    *reinterpret_cast<uint32_t*>(p + 0x228) |= 2u;
    g_fnCharFaceRotation(pawn, &brot, dt);
    *reinterpret_cast<uint32_t*>(p + 0x228) &= ~7u;
}

// Handheld Anti-Tank ROCKET LAUNCHERS ONLY (Bazooka / Panzerschreck / PIAT).
// NEVER match bipod-gated AT rifles (PTRS-41 / Boys AT Rifle)!
bool IsAtRocketLauncherName(const char* nm) {
    if (!nm || !nm[0]) return false;
    return StrContainsCI(nm, "bazooka") || StrContainsCI(nm, "panzerschreck") ||
           StrContainsCI(nm, "panzershreck") || StrContainsCI(nm, "piat") ||
           StrContainsCI(nm, "m1a1rocket") || StrContainsCI(nm, "panzerfaust");
}

bool IsAtRifleName(const char* nm) {
    if (!nm || !nm[0]) return false;
    return StrContainsCI(nm, "ptrs") || StrContainsCI(nm, "boys");
}

bool IsAtWeaponName(const char* nm) {
    return IsAtRocketLauncherName(nm);
}

bool IsAtLauncherWeapon(const void* weapon) {
    if (!IsValidUObject(weapon)) return false;
    char nm[128]{};
    if (!ReadUObjectName(weapon, nm, sizeof(nm))) return false;
    return IsAtWeaponName(nm);
}

bool IsAtRifleWeapon(const void* weapon) {
    if (!IsValidUObject(weapon)) return false;
    char nm[128]{};
    if (!ReadUObjectName(weapon, nm, sizeof(nm))) return false;
    return IsAtRifleName(nm);
}

uint8_t GetCachedWeaponRoleTag(void* weapon) {
    if (!IsValidUObject(weapon)) return 0;
    const void* wcls = *reinterpret_cast<const void* const*>(reinterpret_cast<const uint8_t*>(weapon) + 0x10);
    if (!wcls) return 0;
    auto it = g_weaponRoleTagCache.find(wcls);
    if (it != g_weaponRoleTagCache.end()) return it->second;
    uint8_t tag = 0;
    char nm[96]{};
    if (ReadUObjectName(weapon, nm, sizeof(nm))) {
        if (StrContainsCI(nm, "mg42") || StrContainsCI(nm, "mg34") ||
            StrContainsCI(nm, "m1919") || StrContainsCI(nm, "browning") ||
            StrContainsCI(nm, "bren") || StrContainsCI(nm, "dp27") ||
            StrContainsCI(nm, "dp-27") || StrContainsCI(nm, "lewis") ||
            StrContainsCI(nm, "vickers")) {
            tag = 1; // MG
        } else if (StrContainsCI(nm, "sniper") || StrContainsCI(nm, "scoped") ||
                   StrContainsCI(nm, "springfield")) {
            tag = 2; // Sniper
        } else if (StrContainsCI(nm, "stg") || StrContainsCI(nm, "mp44") ||
                   StrContainsCI(nm, "m1918") || StrContainsCI(nm, "_bar") ||
                   StrContainsCI(nm, "bar_") || StrContainsCI(nm, "fg42") ||
                   StrContainsCI(nm, "avt")) {
            tag = 3; // AutoRifle (StG44, BAR, FG42, AVT)
        }
    }
    g_weaponRoleTagCache[wcls] = tag;
    return tag;
}

bool IsMachineGunWeapon(void* weapon) {
    if (!IsValidUObject(weapon)) return false;
    const uint8_t perClip = *(reinterpret_cast<const uint8_t*>(weapon) + 0x3E0);
    if (perClip >= 90u) return true; // Belt-fed MG42 / M1919 / MG34 drum-belt
    return GetCachedWeaponRoleTag(weapon) == 1u;
}

// Native 4-way weapon classification using RE-verified HLL WeaponConfig offsets:
//   *(w + 0x3D9)                  = ReloadMode (3=NoReloadRequired: melee/tools)
//   *(w + 0x3E0)                  = AmmoPerClip
//   *(w + 0x3F0)                  = EWeaponFireMode (0=Automatic, 1=SemiAutomatic, 2=Single/Bolt)
//   (*(w + 0x3D0) & 0x11) == 0x10 = manual/bolt action
WeaponClass ClassifyWeapon(void* weapon) {
    if (!IsValidUObject(weapon)) return WeaponClass::SemiAuto;
    if (IsAtLauncherWeapon(weapon)) return WeaponClass::SemiAuto;
    if (IsMachineGunWeapon(weapon)) return WeaponClass::MachineGun;
    const auto* w = reinterpret_cast<const uint8_t*>(weapon);
    const uint8_t reloadMode = *(w + 0x3D9);
    const uint8_t perClip    = *(w + 0x3E0);
    const uint8_t fireMode   = *(w + 0x3F0);
    const bool manual        = ((*reinterpret_cast<const uint32_t*>(w + 0x3D0)) & 0x11u) == 0x10u;
    if (manual || fireMode == 2u) return WeaponClass::BoltAction;
    if (reloadMode == 3u || perClip <= 1u) return WeaponClass::SemiAuto;
    if (fireMode == 0u || perClip >= 20u) return WeaponClass::FullAuto;
    return WeaponClass::SemiAuto;
}

bool IsFullAutoWeapon(void* weapon) {
    const WeaponClass wc = ClassifyWeapon(weapon);
    return wc == WeaponClass::MachineGun || wc == WeaponClass::FullAuto;
}

bool IsPrecisionRifleWeapon(void* weapon) {
    const WeaponClass wc = ClassifyWeapon(weapon);
    return wc == WeaponClass::SemiAuto || wc == WeaponClass::BoltAction;
}

bool IsAutoRifleWeapon(void* weapon) {
    if (!IsValidUObject(weapon)) return false;
    const uint8_t tag = GetCachedWeaponRoleTag(weapon);
    return tag == 1u || tag == 3u;
}

bool IsSniperRole(const LivingActor& a) {
    if (a.role == 6) return false; // HeavyMachineGunner is MG
    if (a.role == 10 || a.role == 14 || a.role == 15) return true; // Recon/Sniper role indices
    return GetCachedWeaponRoleTag(a.weapon) == 2u;
}

bool IsMachineGunRole(const LivingActor& a) {
    if (a.role == 6) return true;
    return IsMachineGunWeapon(a.weapon);
}

bool IsMachineGunOrSniperRole(const LivingActor& a) {
    return IsMachineGunRole(a) || IsSniperRole(a) || a.role == 11;
}

int32_t GetWeaponClipAmmo(void* weapon) {
    if (!IsValidUObject(weapon)) return 0;
    if (g_fnWeapGetAmmo) return g_fnWeapGetAmmo(weapon);
    return static_cast<int32_t>(*(reinterpret_cast<const uint8_t*>(weapon) + 0x5FA));
}

int32_t GetWeaponTotalAmmo(void* weapon) {
    if (!IsValidUObject(weapon)) return 0;
    if (g_fnWeapGetCurrentAmmo) return g_fnWeapGetCurrentAmmo(weapon);
    return static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(weapon) + 0x5F6));
}

bool IsNonAtFirearmWeapon(void* weapon) {
    if (!IsValidUObject(weapon)) return false;
    if (g_fnWeapBallisticClass) {
        void* ballCls = g_fnWeapBallisticClass();
        if (ballCls && !IsA(weapon, ballCls)) return false;
    } else if (g_fnWeapClass) {
        void* weapCls = g_fnWeapClass();
        if (weapCls && !IsA(weapon, weapCls)) return false;
    }
    const auto* w = reinterpret_cast<const uint8_t*>(weapon);
    if (*(w + 0x3D9) == 3u || *(w + 0x3E0) == 0u) return false; // ReloadMode==NoReloadRequired or AmmoPerClip==0
    if (IsAtLauncherWeapon(weapon) || IsAtRifleWeapon(weapon)) return false;
    return true;
}

bool IsMeleeWeapon(void* weapon) {
    if (!IsValidUObject(weapon) || !g_fnWeapClass) return false;
    void* weapCls = g_fnWeapClass();
    if (!weapCls || !IsA(weapon, weapCls)) return false;
    const auto* w = reinterpret_cast<const uint8_t*>(weapon);
    // Verified AShooterWeapon_Melee PostInitProperties (0x00E68CF0): ReloadMode(+0x3D9)=3, AmmoPerClip(+0x3E0)=1 (or 0)
    if (*(w + 0x3D9) != 3u || *(w + 0x3E0) > 1u) return false;
    char nm[128]{};
    if (!ReadUObjectName(weapon, nm, sizeof(nm))) return false;
    return StrContainsCI(nm, "knife") || StrContainsCI(nm, "spade") ||
           StrContainsCI(nm, "feldspaten") || StrContainsCI(nm, "fairbairn") ||
           StrContainsCI(nm, "shovel") || StrContainsCI(nm, "melee");
}

void* FindLoadedFirearmInInventory(void* pawn, void* excludeWeap, bool preferPrimary) {
    if (!IsValidUObject(pawn)) return nullptr;
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(pawn) + 0x8C0);
    if (!inv.Data || inv.Num <= 0 || inv.Num > 16) return nullptr;
    if (preferPrimary && IsValidUObject(inv.Data[0]) && inv.Data[0] != excludeWeap &&
        IsNonAtFirearmWeapon(inv.Data[0]) && GetWeaponTotalAmmo(inv.Data[0]) > 0) {
        return inv.Data[0];
    }
    for (int32_t i = 0; i < inv.Num; ++i) {
        void* w = inv.Data[i];
        if (!IsValidUObject(w) || w == excludeWeap) continue;
        if (IsNonAtFirearmWeapon(w) && GetWeaponTotalAmmo(w) > 0) {
            return w;
        }
    }
    return nullptr;
}

void* FindMeleeWeaponInInventory(void* pawn) {
    if (!IsValidUObject(pawn)) return nullptr;
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(pawn) + 0x8C0);
    if (!inv.Data || inv.Num <= 0 || inv.Num > 16) return nullptr;
    for (int32_t i = 0; i < inv.Num; ++i) {
        void* w = inv.Data[i];
        if (IsMeleeWeapon(w)) return w;
    }
    return nullptr;
}

void InvokeWeaponStopReload(void* weapon) {
    if (!IsValidUObject(weapon)) return;
    auto** vt = *reinterpret_cast<void***>(weapon);
    if (!vt) return;
    // Verified AShooterWeapon::StopReload(bool bForced) @ 0x00E561E0 (VTable +0x6A8, AI-safe)
    using FnStopReload = void(*)(void*, bool);
    reinterpret_cast<FnStopReload>(vt[0x6A8 / 8])(weapon, true);
}

void SanitizeBotAutoWeaponFlags(void* weapon) {
    // STRICTLY bot-owned MG / FullAuto weapon instances ONLY (never CDO, never human!).
    // Clears ONLY the 4 verified non-audio/non-bolt firing-cancellation bits in WeaponConfig (+0x3D0):
    //   0x00002000 = bOnlyFireWhenDeployed (checked solely by CheckCanFire 0x00E4A8AB)
    //   0x00008000 = bStopFireOnProne      (checked solely by 0x00E4FE80 StopFire callback)
    //   0x00010000 = bStopFireOnStance     (checked solely by 0x00E4E6D0 -> 0x00E52C90 on ListenServer)
    //   0x00020000 = bStopFireOnJump       (checked solely by 0x00E4FE30 StopFire callback)
    // NEVER touches bits 0x0001..0x0800 (ammo/clip/bolt/reload/looped audio) or TimeBetweenShots (+0x3E8)!
    if (!IsBotOwnedWeaponInstance(weapon) || !IsFullAutoWeapon(weapon)) return;
    auto* w = reinterpret_cast<uint8_t*>(weapon);
    *reinterpret_cast<uint32_t*>(w + 0x3D0) &= ~0x0003A000u;
}

void TopUpBotAmmo(void* weapon) {
    if (!IsValidUObject(weapon)) return;
    auto* w = reinterpret_cast<uint8_t*>(weapon);
    // Guarantee fallback-equipped bot weapons report bIsEquipped (bit 0) once not pending equip (bit 2)
    if ((*(w + 0x5D4) & 0x05u) == 0) {
        *(w + 0x5D4) |= 0x01u;
    }
    // CRITICAL CRASH GUARD (UNCONDITIONAL IN ALL 3 MODES):
    // Clear bAutoReload (+0x5B8 bit 0) on ALL bot-owned weapons!
    // AShooterWeapon::UseAmmo (0x00E56DA0) casts MyPawn->Controller to APlayerController (r14=NULL on AI!)
    // and dereferences [r14] without a NULL check at 0x00E56FC9 whenever bit 0 of +0x5B8 is set and
    // CurrentAmmoInClip reaches 0.
    *(w + 0x5B8) &= ~1u;

    // Bot-owned instance protections (STRICTLY non-CDO && AShooterBot owner — NEVER CDO, NEVER human!):
    if (IsBotOwnedWeaponInstance(weapon)) {
        // Bot MG reload unlock: clear bCanOnlyReloadDeployed (+0x828 bit 2) so MG42/MG34/M1919/DP-27/Lewis/Bren
        // can reload natively in BotAmmo modes 0 & 1.
        if (((*(w + 0x828)) & 0x04u) != 0u) {
            *(w + 0x828) &= ~0x04u;
        }
        // Clear barrel overheat on AI MG / overheat-capable instances in ALL BotAmmo modes (0, 1, 2)
        // so AI MG42s NEVER overheat-lock mid-belt or throttle native TimeBetweenShots!
        if (((*(w + 0x790) & 0x01u) != 0u) || IsMachineGunWeapon(weapon)) {
            *reinterpret_cast<float*>(w + 0x780) = 0.0f; // OverheatRatio
            *(w + 0x784) &= ~0x01u;                      // bOverheatLocked = false
        }
        // Clear stance/deploy StopFire flags on bot MG/FullAuto instances ONLY
        SanitizeBotAutoWeaponFlags(weapon);
    }

    uint16_t& totalAmmo      = *reinterpret_cast<uint16_t*>(w + 0x5F6);
    uint8_t&  clipAmmo       = *(w + 0x5FA);
    const uint8_t reloadMode = *(w + 0x3D9); // 0=Clips, 1=SingleRounds, 2=Stripper, 3=NoReloadRequired (Melee/Tools)
    const uint8_t perClip    = *(w + 0x3E0); // uint8_t up to 255 (MG42/M1919 = 250!)
    const uint8_t maxClips   = *(w + 0x5F4);

    // AT launchers remain governed independently by config.atAmmoMode (0=finite, 1=reserve+reload, 2=infinite clip)
    if (IsAtLauncherWeapon(weapon)) {
        const int mode = std::clamp(g_cfg.atAmmoMode, 0, 2);
        if (mode == 0) {
            return;
        }
        if (mode == 1) {
            const uint16_t minReserve = static_cast<uint16_t>(std::max<int>(8, static_cast<int>(perClip) + 6));
            if (totalAmmo < minReserve) {
                totalAmmo = static_cast<uint16_t>(minReserve + 8);
                *(w + 0x5F8) = static_cast<uint8_t>((*(w + 0x5F8) + 1u) & 0x0Fu);
            }
            return;
        }
        // mode == 2: legacy infinite clip for AT launcher
        if (totalAmmo < 120) totalAmmo = 240;
        const uint8_t targetClip = (perClip >= 2u) ? perClip : static_cast<uint8_t>(2);
        if (clipAmmo > targetClip) clipAmmo = targetClip;
        if (clipAmmo < 2u) clipAmmo = targetClip;
        return;
    }

    // All non-AT firearms (reloadMode != 3 && perClip > 0, supporting full uint8_t perClip up to 255 incl. MG42/M1919 250-rd belts!)
    if (reloadMode == 3u || perClip == 0u) return;

    const int botMode = std::clamp(g_cfg.botAmmoMode, 0, 2);
    if (botMode == 0) {
        // Mode 0 (Finite Vanilla): touch NEITHER totalAmmo (+0x5F6) NOR clipAmmo (+0x5FA)
        return;
    }

    if (botMode == 1) {
        // Mode 1 (Infinite Reserve + Native Reload, Default):
        // Top up ONLY totalAmmo (+0x5F6) and bump Counter (+0x5F8 mod 16);
        // NEVER touch clipAmmo (+0x5FA) or bChambered (+0x5FB)!
        const uint32_t byMaxClips = static_cast<uint32_t>(maxClips) * static_cast<uint32_t>(perClip);
        const uint32_t byFloor    = std::max<uint32_t>(240u, static_cast<uint32_t>(perClip) * 3u);
        const uint32_t byMinNeed  = static_cast<uint32_t>(clipAmmo) + static_cast<uint32_t>(perClip);
        const uint32_t desired32  = std::min<uint32_t>(2000u, std::max({ byMaxClips, byFloor, byMinNeed }));
        const uint16_t desired    = static_cast<uint16_t>(desired32);
        if (totalAmmo < desired) {
            totalAmmo = desired;
            *(w + 0x5F8) = static_cast<uint8_t>((*(w + 0x5F8) + 1u) & 0x0Fu);
        }
        return;
    }

    // Mode 2 (Infinite Ammo, No Reload):
    // NEVER mutate low bits of WeaponConfig (+0x3D0) so bolt cycling, Garand audio & looped MG audio remain authentic!
    const uint8_t targetClip = std::max<uint8_t>(static_cast<uint8_t>(2), perClip);
    const uint32_t desiredTotal32 = std::min<uint32_t>(2000u, std::max<uint32_t>(240u, static_cast<uint32_t>(targetClip) * 2u));
    const uint16_t desiredTotal = static_cast<uint16_t>(desiredTotal32);
    if (totalAmmo < desiredTotal) {
        totalAmmo = desiredTotal;
        *(w + 0x5F8) = static_cast<uint8_t>((*(w + 0x5F8) + 1u) & 0x0Fu);
    }
    const uint8_t lowWater = (perClip >= 45u) ? static_cast<uint8_t>(25)
                           : ((perClip >= 8u) ? static_cast<uint8_t>(perClip / 2u) : static_cast<uint8_t>(2));
    if (clipAmmo > targetClip) clipAmmo = targetClip;
    if (clipAmmo < lowWater) clipAmmo = targetClip;
}

// R21: Pure Vanilla 3P Bot Audio — never modify gunfire SoundCues, MuzzleAudio/MuzzleAudioTails,
// VolumeMultiplier, spatialization bits, or audio component positions! Native USoundNodeLocalPlayer
// routes bot weapons/pawns to 3P NotLocalPlayer + USoundNodeHLLDistanceCrossFade automatically via
// dllmain.cpp Hook_AShooterBot_IsLocallyControlled (0x00BEE077 & 0x00E4F8AD).
// Keep ONLY non-gunfire 1P weapon foley/click stripping once per bot-owned weapon instance.
void SilenceBot1PWeaponFoley(void* weapon, BotRuntime& br) {
    if (!IsBotOwnedWeaponInstance(weapon)) return;
    if (br.silencedWeapon == weapon) return;
    br.silencedWeapon = weapon;
    auto* w = reinterpret_cast<uint8_t*>(weapon);
    *reinterpret_cast<void**>(w + 0x4E0) = nullptr; // OutOfAmmoSound
    *reinterpret_cast<void**>(w + 0x4E8) = nullptr; // JammedSound
    *reinterpret_cast<void**>(w + 0x4F0) = nullptr; // EquipSound
    *reinterpret_cast<void**>(w + 0x4F8) = nullptr; // EnterADSSound
    *reinterpret_cast<void**>(w + 0x500) = nullptr; // ExitADSSound
    *reinterpret_cast<void**>(w + 0x548) = nullptr; // Cached OutOfAmmoSound
    *reinterpret_cast<void**>(w + 0x558) = nullptr; // Cached JammedSound
    *reinterpret_cast<void**>(w + 0x560) = nullptr; // Cached EquipSound
    *reinterpret_cast<void**>(w + 0x568) = nullptr; // Cached EnterADSSound
    *reinterpret_cast<void**>(w + 0x570) = nullptr; // Cached ExitADSSound
}

void SampleBurstClipDrain(void* weapon, BotRuntime& br, float now = -1.0f) {
    if (!br.firing || !IsValidUObject(weapon) || weapon != br.burstWeapon) return;
    const int32_t curClip = GetWeaponClipAmmo(weapon);
    if (br.burstClipPrev >= 0 && curClip < br.burstClipPrev) {
        br.burstAccumRounds += (br.burstClipPrev - curClip);
        const float sampleT = (now >= 0.0f) ? now : g_simTime;
        br.burstLastDrainAt = sampleT;
        const float tbs = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(weapon) + 0x3E8);
        const float safeTbs = (std::isfinite(tbs) && tbs >= 0.035f && tbs <= 0.25f) ? tbs : 0.095f;
        br.burstNextKickAt = std::max(br.burstNextKickAt, sampleT + safeTbs);
    }
    br.burstClipPrev = curClip;
}

void SyncBurstClipAfterTopUp(void* weapon, BotRuntime& br) {
    if (!br.firing || !IsValidUObject(weapon) || weapon != br.burstWeapon) return;
    const int32_t curClip = GetWeaponClipAmmo(weapon);
    if (curClip > br.burstClipPrev) {
        br.burstClipPrev = curClip;
    }
}

void StopBotFire(void* weapon, BotRuntime& br, const FVector* botPos = nullptr,
                 bool isMg = false, void* botPawn = nullptr) {
    if (!br.firing) {
        if (IsValidUObject(botPawn)) SetBotWantsToFirePrimary(botPawn, false);
        return;
    }
    void* stopW = IsValidUObject(weapon) ? weapon : (IsValidUObject(br.burstWeapon) ? br.burstWeapon : nullptr);
    SampleBurstClipDrain(stopW, br, g_simTime);

    // Record real clip-drain telemetry for MG / FullAuto bursts
    const BurstKind endedKind = br.burstKind;
    int32_t drained = br.burstAccumRounds;
    if (drained <= 0 && br.burstStartClip >= 0 && IsValidUObject(stopW) && stopW == br.burstWeapon) {
        const int32_t endClip = GetWeaponClipAmmo(stopW);
        if (endClip >= 0 && endClip < br.burstStartClip) {
            drained = br.burstStartClip - endClip;
        }
    }
    const bool isMgBurst = (endedKind == BurstKind::MgDirect || endedKind == BurstKind::MgSuppress ||
                            (endedKind == BurstKind::SmokeSuppress && IsMachineGunWeapon(stopW)));
    const bool isAutoBurst = (endedKind == BurstKind::AutoDirect || endedKind == BurstKind::AutoSuppress ||
                              (endedKind == BurstKind::SmokeSuppress && !isMgBurst));
    if (drained > 0) {
        if (isMgBurst) {
            g_stats.mgBurstCount++;
            g_stats.mgBurstRounds += static_cast<int64_t>(drained);
        } else if (isAutoBurst) {
            g_stats.autoBurstCount++;
            g_stats.autoBurstRounds += static_cast<int64_t>(drained);
        }
    }

    // R20 Diagnostics: log the first 12 bot full-auto bursts per match with native weapon config & clipDelta proof
    if ((isMgBurst || isAutoBurst) && g_log && g_autoBurstDiagLogs < 12) {
        char wname[96]{};
        if (!IsValidUObject(stopW) || !ReadUObjectName(stopW, wname, sizeof(wname))) {
            std::snprintf(wname, sizeof(wname), "unknown");
        }
        const uint8_t endState = IsValidUObject(stopW)
            ? *(reinterpret_cast<const uint8_t*>(stopW) + 0x5E4) : 255u;
        const float dur = (br.burstStartedAt > 0.0f) ? std::max(0.0f, g_simTime - br.burstStartedAt) : 0.0f;
        ++g_autoBurstDiagLogs;
        g_log("HLLAI autoBurst #%d: weapon=%s kind=%u dur=%.2fs flags=0x%08X tbs=%.4f refire=%u state=%u->%u clipDelta=%d driverKicks=%d",
              g_autoBurstDiagLogs, wname, static_cast<unsigned>(endedKind), dur,
              br.burstDiagFlags3D0, br.burstDiagTbs, static_cast<unsigned>(br.burstDiagRefire),
              static_cast<unsigned>(br.burstDiagStartState), static_cast<unsigned>(endState),
              drained, br.burstDriverKicks);
    }

    // Early-abort cooldown recovery:
    //   * Sustained mode (autoBurstIntervalSec==0) or semi/bolt: brief recovery after friendly-crossing/yaw abort.
    //   * Tactical burst mode (autoBurstIntervalSec>=1): if a real MG/FullAuto burst already fired (>=3 rds or >=0.25s),
    //     PRESERVE the configured burst pause anchored from g_simTime so early aborts never degenerate into constant spray!
    if (g_simTime < br.holdUntil - 0.02f) {
        const float rate = GetBotFireRateScale();
        const int burstInterval = GetAutoBurstIntervalSec();
        if (burstInterval >= 1 && (isMgBurst || isAutoBurst)) {
            const float elapsed = (br.burstStartedAt > 0.0f) ? std::max(0.0f, g_simTime - br.burstStartedAt) : 0.0f;
            if (drained >= 3 || elapsed >= 0.25f) {
                const float origPause = std::max(0.6f, br.nextShotAt - br.holdUntil);
                br.nextShotAt = g_simTime + origPause;
            } else {
                const float falseStartCd = std::clamp(0.70f / std::sqrt(rate), 0.35f, 1.50f);
                br.nextShotAt = std::min(br.nextShotAt, g_simTime + falseStartCd);
            }
        } else {
            float shortRecovery = 0.18f / rate;
            if (isMgBurst) {
                shortRecovery = std::clamp(0.15f / rate, 0.08f, 0.45f);
            } else if (isAutoBurst) {
                shortRecovery = std::clamp(0.25f / rate, 0.12f, 0.60f);
            } else {
                shortRecovery = std::clamp(0.18f / rate, 0.08f, 0.45f);
            }
            br.nextShotAt = std::min(br.nextShotAt, g_simTime + shortRecovery);
        }
        br.holdUntil = g_simTime;
    }

    br.firing              = false;
    br.burstKind           = BurstKind::None;
    br.burstWeapon         = nullptr;
    br.burstStartClip      = -1;
    br.burstClipPrev       = -1;
    br.burstAccumRounds    = 0;
    br.burstStartedAt      = -99.0f;
    br.burstLastDrainAt    = -99.0f;
    br.burstNextKickAt     = 0.0f;
    br.burstDriverKicks    = 0;
    br.burstDiagFlags3D0   = 0;
    br.burstDiagTbs        = 0.0f;
    br.burstDiagRefire     = 0;
    br.burstDiagStartState = 0;
    br.burstFollowThrough  = false;

    // Clear AShooterCharacter::bWantsToFirePrimary (+0x624 bit 0x04) BEFORE StopFire (matches 0x00BE0B60!)
    void* ownerPawn = IsValidUObject(botPawn) ? botPawn : nullptr;
    if (!ownerPawn && IsValidUObject(stopW)) {
        ownerPawn = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(stopW) + 0x3C8);
    }
    if (IsValidUObject(ownerPawn)) {
        SetBotWantsToFirePrimary(ownerPawn, false);
    }

    if (IsValidUObject(stopW) && g_fnWeapStopFire) {
        // Pass bReleaseTrigger=true (matches AShooterCharacter::OnStopFirePrimary 0x00BE0B91)
        // so bNewTriggerPull (+0xAD0 bit 1) is cleanly re-armed for semi-auto/bolt weapons.
        // R21: Leave StopFireSound (+0x4D8) 100% pure vanilla 3P (no manual far-mute nulling).
        g_fnWeapStopFire(stopW, 1, true);
    }
}

void TuneBotPhysicsAndLOD(const LivingActor& a, BotRuntime& br, const FVector* humanPos, bool updateAudio) {
    auto* p = reinterpret_cast<uint8_t*>(a.pawn);
    auto* m = reinterpret_cast<uint8_t*>(a.moveComp);

    // Decouple ControlRotation (head/torso/rifle AimOffset) from ActorRotation (pelvis/legs) so
    // AShooterAIController::UpdateControlRotation does NOT snap ActorRotation == ControlRotation every tick.
    // SetBotBodyYaw() temporarily toggles bit 1 only when smoothly pivoting the pelvis/legs.
    *reinterpret_cast<uint32_t*>(p + 0x228) &= ~7u; // bUseControllerRotationPitch/Yaw/Roll = false

    // Populate FallDamageCurve (+0xFB0) from human pawn if missing on AShooterBot CDO
    if (*reinterpret_cast<void**>(p + 0xFB0) == nullptr && IsValidUObject(g_fallDamageCurve)) {
        *reinterpret_cast<void**>(p + 0xFB0) = g_fallDamageCurve;
    }

    // Silence 1P non-spatialized character sounds & 2D hurt/pain/breath audio on bots ONLY
    // (prevents 50 bots' crouch/prone/turn/pain/breath SFX from playing in the human player's ears!).
    // All 6 call sites reading +0xD30 in HLL-Win64-Shipping.exe are verified null-checked;
    // +0xD90 (MinTimeBetweenImpactSounds) & +0xD38 (MinTimeBetweenBreaths) gate OnDamageTaken/breath cues.
    if (!br.silenced1P) {
        br.silenced1P = true;
        *reinterpret_cast<void**>(p + 0x7B8)  = nullptr; // DiveToProneSound_GroundImpact
        *reinterpret_cast<void**>(p + 0x7C0)  = nullptr; // DiveToProneSound_Start
        *reinterpret_cast<void**>(p + 0x918)  = nullptr; // SuppressionLocalSound
        *reinterpret_cast<void**>(p + 0xD30)  = nullptr; // Vocal/Pain SoundData (null-checked at all 6 sites)
        *reinterpret_cast<float*>(p + 0xD38)  = 1e9f;    // MinTimeBetweenBreaths
        *reinterpret_cast<float*>(p + 0xD90)  = 1e9f;    // MinTimeBetweenImpactSounds (mutes 2D DamageSounds on bots)
        *reinterpret_cast<void**>(p + 0x1030) = nullptr; // StartCrouchSound
        *reinterpret_cast<void**>(p + 0x1038) = nullptr; // StartUncrouchSound
        *reinterpret_cast<void**>(p + 0x1040) = nullptr; // StartProneSound
        *reinterpret_cast<void**>(p + 0x1048) = nullptr; // StartUnproneSound
        *reinterpret_cast<void**>(p + 0x10A8) = nullptr; // TurnInPlaceSound
        *reinterpret_cast<void**>(p + 0x10B0) = nullptr; // TurnInPlaceStopSound
    }

    // R21: Strip only non-gunfire 1P weapon foley/click cues once per bot weapon swap;
    // gunfire volume, distance crossfade & spatialization stay 100% pure vanilla 3P.
    if (a.weapon != br.silencedWeapon) {
        SilenceBot1PWeaponFoley(a.weapon, br);
    }

    // CRITICAL RE FIX (AShooterAIController::Tick 0x009EEEC0, VTable +0x450):
    //   Vanilla AShooterAIController::Tick does NOT call Super::Tick — its entire body reads a leftover
    //   debug enum (+0x338, always 0) and calls CharacterMovement->SetMovementMode(MOVE_None=0) EVERY TICK!
    //   Hook_USCM_SetMovementMode redirected 0->1 (MOVE_Walking), which triggered USCM::OnMovementModeChanged(prev=6)
    //   -> EndVaulting() on Tick 1 BEFORE PhysVaulting could run a single frame (100% vault failure on all 45 maps!)
    //   AND zeroed Velocity.Z every tick on 45+ deg slopes (causing the -144 cm/s Mary-Poppins zDrop loop!).
    if (updateAudio && IsValidUObject(a.controller) && g_fnActorSetTickEnabled && g_fnActorIsTickEnabled &&
        g_fnActorIsTickEnabled(a.controller)) {
        g_fnActorSetTickEnabled(a.controller, false);
    }

    if (m) {
        // Ensure MovementMode is NEVER stuck in MOVE_None (0)
        const uint8_t mode = *(m + 0x168);
        if (mode == 0) {
            auto** mvt = *reinterpret_cast<void***>(a.moveComp);
            using FnSetMode = void(*)(void*, uint8_t, uint8_t);
            reinterpret_cast<FnSetMode>(mvt[0x590 / 8])(a.moveComp, 1 /*MOVE_Walking*/, 0);
        }
        // When steered by DetourCrowd (dtCrowd), disable UE4's basic RVO so the two solvers don't fight;
        // keep UE4 RVO only as a brief fallback before the bot's Recast tile finishes streaming in.
        if (br.crowdIdx >= 0) {
            *(m + 0x389) &= ~0x10u;
            br.rvoEnabled = false;
        } else if (!br.rvoEnabled) {
            br.rvoEnabled = true;
            *(m + 0x389) |= 0x10u; // bUseRVOAvoidance = true
            *reinterpret_cast<float*>(m + 0x39C) = 210.0f; // AvoidanceConsiderationRadius = 2.1m
            *reinterpret_cast<float*>(m + 0x3BC) = 0.5f;   // AvoidanceWeight
        }
        if (!br.silenced1P && g_fnSetMoveBlocked) {
            g_fnSetMoveBlocked(a.pawn, false);
        }
    }

    // Tune native UVaultingComponent + AShooterCharacterMovement vault physics once per pawn.
    // CRITICAL RE FINDING (AShooterCharacterMovement ctor 0x00BF4C40..0x00BF4E58):
    //   AShooterBot inherits directly from C++ AShooterCharacter (NOT BP_Infantry_C!), leaving
    //   VaultingHorizontalSpeed (+0x650) = 0.0f and ExitVaultVelocityForward (+0x680) = 0.0f with
    //   bOverrideEndXY (+0x6A7) = 1! In PhysVaulting (0x00BF725A), the moment CurPos.Z > TargetPos.Z
    //   (frame 0 for low obstacles or apex of every vault), speed drops to 0.0f -> progressSpeed < 50cm/s
    //   abort (0x00BF7A56) and ExitVaultVelocityForward zeroes forward carry across the fence!
    if (!br.tunedVault) {
        void* vaultComp = *reinterpret_cast<void**>(p + 0x1258);
        if (IsValidUObject(vaultComp)) {
            br.tunedVault = true;
            auto* vc = reinterpret_cast<uint8_t*>(vaultComp);
            // Near-vanilla UVaultingComponent bounds (C++ ctor 0x00BB1190: 60/120/50/80/20/60/80/100):
            // Keep MinObstacleHeight >= 52cm & MinOpeningHeight = 80cm so TargetPos.Z > CurPos.Z at start,
            // and keep thickness <= 68cm & angle <= 32deg so PhysVaulting never slams sideways into 1.6m walls!
            *reinterpret_cast<float*>(vc + 0xB0) = 52.0f;  // MinObstacleHeight (vanilla 60cm)
            *reinterpret_cast<float*>(vc + 0xB4) = 155.0f; // MaxObstacleHeight (vanilla 120cm; fences/walls/trenches)
            *reinterpret_cast<float*>(vc + 0xB8) = 68.0f;  // MaxObstacleThicknessToVaultOver (vanilla 50cm)
            *reinterpret_cast<float*>(vc + 0xBC) = 85.0f;  // MaxDistanceToObstacle (vanilla 80cm)
            *reinterpret_cast<float*>(vc + 0xC0) = 32.0f;  // MaxAllowedAngleFromFacingObstacleStraight (vanilla 20deg)
            *reinterpret_cast<float*>(vc + 0xC4) = 58.0f;  // MinOpeningWidthForVaulting (vanilla 60cm)
            *reinterpret_cast<float*>(vc + 0xC8) = 80.0f;  // MinOpeningHeightForVaulting (vanilla 80cm -> hh=40cm)
            *reinterpret_cast<float*>(vc + 0xCC) = 105.0f; // MaxClimbableObstacleHeightStillClassifiedAsVault (vanilla 100cm)
            if (m) {
                float& vaultSpd    = *reinterpret_cast<float*>(m + 0x64C); // VaultingSpeed
                float& vaultHoriz  = *reinterpret_cast<float*>(m + 0x650); // VaultingHorizontalSpeed (0 in C++ ctor!)
                float& climbSpd    = *reinterpret_cast<float*>(m + 0x654); // ClimbingSpeed
                float& exitVelZ    = *reinterpret_cast<float*>(m + 0x67C); // ExitVaultVelocityZ
                float& exitVelFwd  = *reinterpret_cast<float*>(m + 0x680); // ExitVaultVelocityForward (0 in C++ ctor!)
                float& maxVaultSec = *reinterpret_cast<float*>(m + 0x6B0); // MaximumVaultTime
                if (!std::isfinite(vaultSpd)   || vaultSpd   < 420.0f) vaultSpd   = 500.0f;
                if (!std::isfinite(vaultHoriz) || vaultHoriz < 250.0f) vaultHoriz = 420.0f;
                if (!std::isfinite(climbSpd)   || climbSpd   < 380.0f) climbSpd   = 460.0f;
                if (!std::isfinite(exitVelZ)   || std::fabs(exitVelZ) < 1.0f) exitVelZ = 85.0f;
                if (!std::isfinite(exitVelFwd) || exitVelFwd < 180.0f) exitVelFwd = 310.0f;
                if (!std::isfinite(maxVaultSec)|| maxVaultSec < 2.2f)  maxVaultSec = 3.0f;
                *(m + 0x6A5) = 0; // bUseMomentumVault = false (deterministic VaultingSpeed even from standing start)
            }
        }
    }

    // Ensure character animation is NEVER flagged paused on living bots (AShooterCharacter +0x132C bit 0)
    *reinterpret_cast<uint32_t*>(p + 0x132C) &= ~1u;

    // Re-bind UHLLCharacterAnimInstance (0x00B78770 / 0x00B78960) whenever Mesh, AnimInstance, or Weapon
    // changes, and keep CharacterMovementMode (+0x2D0/+0x2D1) synced every tick.
    // VisibilityBasedAnimTickOption (+0x594) and TickInterval (+0x3C/+0x34) are owned by HLLSig::ApplyBotTier!
    void* bodyMesh = *reinterpret_cast<void**>(p + 0x280);
    if (IsValidUObject(bodyMesh)) {
        auto* bm = reinterpret_cast<uint8_t*>(bodyMesh);
        if (br.wantBodyUro && g_cfg.perf.animRate >= 1) {
            *(bm + 0x598) |= 0x02u;       // Re-enable native UE4 URO for distant bots when PerfAnimRate >= 1
        } else {
            *(bm + 0x598) &= ~0x02u;      // Keep URO off <65m or on PerfAnimRate==0 for 60Hz smooth visible anim
        }
        *(bm + 0x70B) &= ~(0x80u | 0x40u);// bPauseAnims = false, bNoSkeletonUpdate = false

        void* skelMesh = *reinterpret_cast<void**>(bm + 0x420); // USkinnedMeshComponent::SkeletalMesh
        void* animInst = *reinterpret_cast<void**>(bm + 0x640); // USkeletalMeshComponent::AnimScriptInstance
        if (IsValidUObject(animInst) && g_fnAnim3PClass && g_fnWeakObjGet && IsA(animInst, g_fnAnim3PClass())) {
            auto* ab = reinterpret_cast<uint8_t*>(animInst);
            void* curOwner = g_fnWeakObjGet(reinterpret_cast<const uint64_t*>(ab + 0x270));
            void* curWeap  = g_fnWeakObjGet(reinterpret_cast<const uint64_t*>(ab + 0x278));
            void* curMove  = *reinterpret_cast<void**>(ab + 0x280);

            if (curOwner != a.pawn || curMove != a.moveComp ||
                br.boundAnimInst != animInst || br.boundSkelMesh != skelMesh) {
                if (g_fnAnim3PNativeInit && !br.animVaultActive) {
                    g_fnAnim3PNativeInit(animInst);
                    g_stats.animRebinds++;
                }
                if (a.weapon && g_fnAnim3PWeapChange) {
                    g_fnAnim3PWeapChange(animInst, nullptr, a.weapon);
                }
                br.boundAnimInst = animInst;
                br.boundSkelMesh = skelMesh;
                br.boundWeapon   = a.weapon;
            } else if (a.weapon && (curWeap != a.weapon || br.boundWeapon != a.weapon)) {
                if (g_fnAnim3PWeapChange) {
                    g_fnAnim3PWeapChange(animInst, nullptr, a.weapon);
                    g_stats.animRebinds++;
                }
                br.boundWeapon = a.weapon;
            }

            if (m) {
                *(ab + 0x2D0) = *(m + 0x168); // CharacterMovementMode (1 = MOVE_Walking)
                *(ab + 0x2D1) = *(m + 0x169); // CharacterCustomMovementMode
            }
        }
    }
}

void ApplyBotSignificanceAndOffload(const LivingActor& a, BotRuntime& br, float now,
                                    uint8_t newTier, bool recentlyRendered, bool hasHumanPos, float distCm,
                                    const HLLSig::PerfSettings& ps, uint32_t perfVer,
                                    const HLLSig::EffectiveBudget& budget, void* weapClass) {
    auto* p = reinterpret_cast<uint8_t*>(a.pawn);
    auto* m = reinterpret_cast<uint8_t*>(a.moveComp);

    const bool vaultNow = ((m != nullptr) && ((*(m + 0x168) == 6) || ((*(m + 0x6E8) & 1u) != 0))) ||
                          br.animVaultActive || (now < br.postVaultKeepTickUntil);
    const bool weaponActiveNow = br.firing || br.atEngaging || br.atReloading ||
                                 br.botReloading || (br.botCanReloadWaitAt > 0.0f) || (br.fragWindupAt > 0.0f);
    const bool weaponChanged = (a.weapon != br.lastSigWeapon);
    const bool activeFlipped = (weaponActiveNow != br.lastSigWeaponActive);
    const bool perfChanged   = (br.appliedPerfVer != perfVer);
    const bool visT3Flipped  = (newTier == 3u && recentlyRendered != br.lastSigRendered);
    const bool tierChanged   = (!br.sigApplied) || (newTier != br.sigTier) || perfChanged || visT3Flipped;

    const HLLSig::TierParams tp = HLLSig::ResolveTierParams(ps, newTier, recentlyRendered, distCm);
    const auto& aiSpec = HLLSig::GetAiThinkSpec(ps.aiThink);
    const uint8_t headBucket = HLLSig::ComputeHeadDistBucket(distCm, recentlyRendered);
    const bool uroFlipped  = (tp.enableBodyUro != br.wantBodyUro);
    const bool headFlipped = (headBucket != br.appliedHeadBucket);

    void* bodyMesh = *reinterpret_cast<void**>(p + 0x280);
    if (!IsValidUObject(bodyMesh)) bodyMesh = nullptr;
    void* headMesh = *reinterpret_cast<void**>(p + 0x5C0);
    if (!IsValidUObject(headMesh)) headMesh = nullptr;
    void* gunMesh1P = nullptr;
    void* gunMesh3P = nullptr;
    if (IsValidUObject(a.weapon)) {
        auto* wp = reinterpret_cast<uint8_t*>(a.weapon);
        void* gm1 = *reinterpret_cast<void**>(wp + 0x3F8);
        void* gm3 = *reinterpret_cast<void**>(wp + 0x400);
        if (IsValidUObject(gm1)) gunMesh1P = gm1;
        if (IsValidUObject(gm3)) gunMesh3P = gm3;
    }

    if (bodyMesh != br.lastSigBodyMesh) {
        br.lastSigBodyMesh     = bodyMesh;
        br.appliedBodyShadow   = -1;
        br.appliedAttachShadow = -1;
        br.appliedForcedLod    = -1;
    }

    if (tierChanged || weaponChanged || activeFlipped || uroFlipped || headFlipped) {
        br.lastSigWeapon       = a.weapon;
        br.lastSigWeaponActive = weaponActiveNow;
        br.lastSigRendered     = recentlyRendered;
        br.appliedPerfVer      = perfVer;
        br.sigTier             = newTier;
        br.sigApplied          = true;
        br.meshTickMode        = tp.meshVisOpt;
        br.wantBodyUro         = tp.enableBodyUro;
        br.appliedHeadBucket   = headBucket;
        HLLSig::ApplyBotTier(a.pawn, a.moveComp, bodyMesh, headMesh, gunMesh3P, tp);
        if (IsValidUObject(a.weapon)) {
            HLLSig::ApplyBotWeaponTier(a.weapon, gunMesh1P, gunMesh3P, tp, weaponActiveNow,
                                       aiSpec.cullHidden1PMesh, g_fnActorSetTickEnabled);
        }

        if (tierChanged) {
            void* mesh1P = *reinterpret_cast<void**>(p + 0x5B8);
            if (!IsValidUObject(mesh1P)) mesh1P = nullptr;
            void* faceAnim = *reinterpret_cast<void**>(p + 0x5A8);
            if (!IsValidUObject(faceAnim)) faceAnim = nullptr;
            void* mapComp = *reinterpret_cast<void**>(p + 0x8D8);
            if (!IsValidUObject(mapComp)) mapComp = nullptr;
            void* mapData = mapComp ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(mapComp) + 0xC0) : nullptr;
            if (!IsValidUObject(mapData)) mapData = nullptr;
            void* voiceAc = *reinterpret_cast<void**>(p + 0xD20);
            if (!IsValidUObject(voiceAc)) voiceAc = nullptr;
            void* breathAc = *reinterpret_cast<void**>(p + 0xD28);
            if (!IsValidUObject(breathAc)) breathAc = nullptr;
            void* dismComp = *reinterpret_cast<void**>(p + 0x10B8);
            if (!IsValidUObject(dismComp)) dismComp = nullptr;
            void* vaultComp = *reinterpret_cast<void**>(p + 0x1258);
            if (!IsValidUObject(vaultComp)) vaultComp = nullptr;

            void* pfComp = nullptr;
            void* brComp = nullptr;
            void* pcComp = nullptr;
            void* bbComp = nullptr;
            void* btComp = nullptr;
            if (IsValidUObject(a.controller)) {
                auto* cb = reinterpret_cast<uint8_t*>(a.controller);
                void* pf = *reinterpret_cast<void**>(cb + 0x2D8);
                void* brC = *reinterpret_cast<void**>(cb + 0x2E0);
                void* pcC = *reinterpret_cast<void**>(cb + 0x2E8);
                void* bb = *reinterpret_cast<void**>(cb + 0x328);
                void* bt = *reinterpret_cast<void**>(cb + 0x330);
                if (IsValidUObject(pf))  pfComp = pf;
                if (IsValidUObject(brC)) brComp = brC;
                if (IsValidUObject(pcC)) pcComp = pcC;
                if (IsValidUObject(bb))  bbComp = bb;
                if (IsValidUObject(bt))  btComp = bt;
            }

            HLLSig::ApplyBotAuxTiers(a.controller, a.ps, mesh1P, faceAnim, mapComp, mapData,
                                     voiceAc, breathAc, dismComp, vaultComp,
                                     pfComp, brComp, pcComp, bbComp, btComp,
                                     tp, vaultNow, aiSpec.cullHidden1PMesh);
        }

        if ((!br.throttledInventory || weaponChanged || perfChanged) && weapClass) {
            const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(p + 0x8C0);
            if (inv.Data && inv.Num > 0 && inv.Num <= 16) {
                br.throttledInventory = true;
                for (int32_t i = 0; i < inv.Num; ++i) {
                    void* w = inv.Data[i];
                    if (!w || w == a.weapon || !IsValidUObject(w) || !IsA(w, weapClass)) continue;
                    auto* wb = reinterpret_cast<uint8_t*>(w);
                    void* wm1 = *reinterpret_cast<void**>(wb + 0x3F8);
                    void* wm3 = *reinterpret_cast<void**>(wb + 0x400);
                    HLLSig::ApplyHolsteredWeaponPolicy(w, IsValidUObject(wm1) ? wm1 : nullptr,
                                                       IsValidUObject(wm3) ? wm3 : nullptr,
                                                       aiSpec.cullHidden1PMesh,
                                                       g_fnActorSetTickEnabled);
                }
            }
        }
    } else if (m) {
        *reinterpret_cast<float*>(m + HLLSig::kOff_CMC_MaxSimTimeStep)     = tp.cmcMaxSimTimeStep;
        *reinterpret_cast<int32_t*>(m + HLLSig::kOff_CMC_MaxSimIterations) = tp.cmcMaxSimIter;
    }

    // Native UE4 render offload (strictly on AI bots, state-tracked: call ONLY on change!)
    if (a.isBot && g_fnPrimSetCastShadow) {
        int8_t wantBodyShadow = 0;
        if (budget.bodyShadowMaxDistCm >= 900000.0f) {
            wantBodyShadow = 1;
        } else if (budget.bodyShadowMaxDistCm > 0.0f) {
            wantBodyShadow = (hasHumanPos && newTier <= budget.bodyShadowMaxTier && distCm < budget.bodyShadowMaxDistCm) ? 1 : 0;
        }
        if (bodyMesh && br.appliedBodyShadow != wantBodyShadow) {
            g_fnPrimSetCastShadow(bodyMesh, static_cast<uint8_t>(wantBodyShadow));
            br.appliedBodyShadow = wantBodyShadow;
        }

        int8_t wantAttachShadow = 0;
        if (budget.attachShadowMaxDistCm >= 900000.0f) {
            wantAttachShadow = 1;
        } else if (budget.attachShadowMaxDistCm > 0.0f) {
            wantAttachShadow = (hasHumanPos && newTier == 0u && distCm <= budget.attachShadowMaxDistCm) ? 1 : 0;
        }
        if (br.appliedAttachShadow != wantAttachShadow || weaponChanged) {
            if (headMesh)  g_fnPrimSetCastShadow(headMesh, static_cast<uint8_t>(wantAttachShadow));
            if (gunMesh3P) g_fnPrimSetCastShadow(gunMesh3P, static_cast<uint8_t>(wantAttachShadow));
            br.appliedAttachShadow = wantAttachShadow;
        }
    }

    if (a.isBot && g_fnSkinnedSetForcedLOD) {
        uint8_t lodTier = (newTier <= 3u) ? newTier : 3u;
        if (ps.animRate == 0) {
            // Allow distance-based Bot LOD even when animation rate is locked at 60Hz vanilla!
            lodTier = (!hasHumanPos) ? 2u :
                      (distCm < 4500.0f ? 0u : (distCm < 11000.0f ? 1u : (distCm < 22000.0f ? 2u : 3u)));
        }
        const int32_t wantForcedLod = budget.forcedLod[lodTier];
        if (br.appliedForcedLod != wantForcedLod) {
            if (bodyMesh) g_fnSkinnedSetForcedLOD(bodyMesh, wantForcedLod);
            if (headMesh) g_fnSkinnedSetForcedLOD(headMesh, wantForcedLod);
            br.appliedForcedLod = wantForcedLod;
        }
    }
}

// ---------------------------------------------------------------------------
// Native HLL Vaulting + Deep-Trench Climb Fallback
// ---------------------------------------------------------------------------
bool IsNativelyVaulting(const void* moveComp) {
    if (!IsValidUObject(moveComp)) return false;
    const auto* m = reinterpret_cast<const uint8_t*>(moveComp);
    return (*(m + 0x168) == 6 /*MOVE_Custom*/) || ((*(m + 0x6E8) & 1u) != 0);
}

void SetMoveMode(void* moveComp, uint8_t mode) {
    if (!IsValidUObject(moveComp)) return;
    auto** mvt = *reinterpret_cast<void***>(moveComp);
    using FnSetMode = void(*)(void*, uint8_t, uint8_t);
    reinterpret_cast<FnSetMode>(mvt[0x590 / 8])(moveComp, mode, 0);
}

FVector GetMoveVelocity(const void* moveComp) {
    if (!IsValidUObject(moveComp)) return {};
    const float* v = reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(moveComp) + 0xC4);
    if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return {};
    return { v[0], v[1], v[2] };
}

float TurnToward(float current, float goal, float maxRate, float response, float dt) {
    const float step = WrapAngleRad(goal - current) * (1.0f - std::exp(-response * dt));
    return WrapAngleRad(current + std::clamp(step, -maxRate * dt, maxRate * dt));
}

void ApplyBotRotation(const LivingActor& a, BotRuntime& br, float dt) {
    if (!std::isfinite(br.desiredYaw) || !std::isfinite(br.desiredPitch)) return;
    if (IsNativelyVaulting(a.moveComp)) return; // keep vault-aligned body orientation during vault montage

    const float curBodyYaw = GetActorYawRad(a.pawn);
    if (!br.hasAimBodyInit) {
        br.aimYaw  = curBodyYaw;
        br.bodyYaw = curBodyYaw;
        br.hasAimBodyInit = true;
    } else {
        // Keep bodyYaw synced to actual root orientation in case a vault or teleport changed it
        br.bodyYaw = curBodyYaw;
    }

    // Smooth pre-vault alignment: pivot head and pelvis briskly to meet the obstacle squarely over ~0.12s
    if (br.vaultAligning) {
        br.aimYaw  = TurnToward(br.aimYaw,  br.vaultTargetYaw, 9.5f, 24.0f, dt);
        br.bodyYaw = TurnToward(br.bodyYaw, br.vaultTargetYaw, 9.0f, 22.0f, dt);
        br.lookPitch += std::clamp((0.0f - br.lookPitch) * (1.0f - std::exp(-18.0f * dt)), -160.0f * dt, 160.0f * dt);
        SetBotControlRotation(a.controller, { br.lookPitch, br.aimYaw * kRadDeg, 0.0f });
        SetBotBodyYaw(a.pawn, br.bodyYaw, dt);
        return;
    }

    const float hiDiff = GetHighDiffAlpha();
    const bool activelyShooting = br.firing || br.isTargeting || br.burstFollowThrough ||
                                  br.atEngaging || br.mgSuppressing || br.autoSuppressing || br.suppressingSmoke;
    const bool activeAiming = (br.targetPawn != nullptr) || activelyShooting || br.squadContactAim;
    const bool aiming = activeAiming || br.alertAdsScan;
    const FVector vel = GetMoveVelocity(a.moveComp);
    const float speed = std::hypot(vel.X, vel.Y);
    // Use actual velocity direction when moving briskly; blend with br.smoothYaw during acceleration
    // so pelvis & face immediately match intended forward heading with zero double-lag!
    const float velYaw = (speed > 45.0f) ? std::atan2(vel.Y, vel.X) : br.bodyYaw;
    const float travelYaw = (speed > 95.0f)
        ? velYaw
        : ((speed > 45.0f && br.hasSmoothYaw)
            ? WrapAngleRad(velYaw + 0.35f * WrapAngleRad(br.smoothYaw - velYaw))
            : velYaw);
    const bool fightingCloseThreat = !br.urgentRushing && (br.targetPawn != nullptr) && (br.targetDist < 3500.0f);
    const bool tacticalCombatMove  = !br.isRunning && activelyShooting && (speed <= 145.0f);

    // 1. Upper-body / Head / Rifle AimYaw (ControlRotation) + Pelvis / Legs BodyYaw (ActorRotation):
    //    Whenever sprinting OR jogging/advancing (>135 cm/s without slow tactical ADS), BOTH legs and face
    //    align tightly with movement direction so running movement and facing direction ALWAYS match!
    float aimGoal = br.desiredYaw;
    bool forceForwardAlign = false;
    if (speed > 45.0f) {
        const float desiredVelDiff = std::abs(WrapAngleRad(aimGoal - travelYaw));
        const float curVelDiff     = std::abs(WrapAngleRad(br.aimYaw - travelYaw));
        if (br.isRunning) {
            forceForwardAlign = true;
            aimGoal = travelYaw;
        } else if (!activelyShooting && (speed > 125.0f || desiredVelDiff > 0.45f)) {
            // Jogging / advancing without actively firing or ADS -> ALWAYS look straight where you run!
            forceForwardAlign = true;
            aimGoal = travelYaw;
        } else if (speed > 145.0f) {
            // Moving too fast to shoot sideways -> pull aim forward until bot decelerates into tactical walk
            forceForwardAlign = true;
            const float rel = WrapAngleRad(aimGoal - travelYaw);
            aimGoal = WrapAngleRad(travelYaw + std::clamp(rel, -0.35f, 0.35f));
        } else if (desiredVelDiff > 0.95f || curVelDiff > 0.95f) {
            if (!fightingCloseThreat) {
                forceForwardAlign = true;
                aimGoal = travelYaw;
            } else {
                const float rel = WrapAngleRad(aimGoal - travelYaw);
                aimGoal = WrapAngleRad(travelYaw + std::clamp(rel, -0.84f, 0.84f));
            }
        }
    }
    if (!aiming && !forceForwardAlign && speed > 55.0f && speed <= 125.0f && !br.isRunning) {
        // Subtle +-12 deg neck glance only during slow cautious walking (never during jog/sprint!)
        const bool hasGlance = (g_simTime - br.lastEnemyAt) < 3.0f && Dist2D(a.pos, br.lastEnemyPos) < 3800.0f;
        const bool hasHeard  = !hasGlance && (g_simTime - br.heardAt) < 2.0f && Dist2D(a.pos, br.heardPos) < 2800.0f;
        if (hasGlance || hasHeard) {
            const FVector& pt = hasGlance ? br.lastEnemyPos : br.heardPos;
            const float threatYaw = std::atan2(pt.Y - a.pos.Y, pt.X - a.pos.X);
            const float rel = WrapAngleRad(threatYaw - travelYaw);
            if (std::abs(rel) < 0.75f) {
                aimGoal = WrapAngleRad(travelYaw + std::clamp(rel, -0.20f, 0.20f));
            }
        }
    }
    const float aimBoost    = 1.0f + hiDiff; // 1.0x at <=160%, up to 2.0x at 300%
    const float aimMaxRate  = br.atEngaging ? 10.5f :
                              (forceForwardAlign ? 13.5f :
                              (activeAiming ? (8.4f * aimBoost) :
                              (br.alertAdsScan ? 2.8f : 6.5f)));
    const float aimResponse = br.atEngaging ? 32.0f :
                              (forceForwardAlign ? 30.0f :
                              (activeAiming ? (24.0f * aimBoost) :
                              (br.alertAdsScan ? 6.8f : 16.0f)));
    br.aimYaw = TurnToward(br.aimYaw, aimGoal, aimMaxRate, aimResponse, dt);

    const float pitchResp = br.atEngaging ? 24.0f : (activeAiming ? (16.0f * (1.0f + 0.75f * hiDiff)) : 16.0f);
    const float pitchMax  = activeAiming ? (150.0f * aimBoost) : 150.0f;
    br.lookPitch += std::clamp((br.desiredPitch - br.lookPitch) * (1.0f - std::exp(-pitchResp * dt)),
                               -pitchMax * dt, pitchMax * dt);

    // 2. Pelvis / Legs BodyYaw (ActorRotation) + hard alignment clamp when moving
    if (speed > 45.0f) {
        br.bodyTurningInPlace = false;
        if (br.isRunning || forceForwardAlign || !tacticalCombatMove) {
            // Sprinting / Jogging / Advancing: briskly track travelYaw and lock legs+face forward!
            const float bodyRate = br.isRunning ? 12.5f : 10.5f;
            const float bodyResp = br.isRunning ? 28.0f : 24.0f;
            br.bodyYaw = TurnToward(br.bodyYaw, travelYaw, bodyRate, bodyResp, dt);
        } else {
            // Slow deliberate tactical combat walk (<= 145 cm/s, actively firing/ADS)
            br.bodyYaw = TurnToward(br.bodyYaw, br.aimYaw, 6.2f, 16.0f, dt);
        }
        const BotMovingAlignmentOut aligned = ClampBotMovingFacing(
            travelYaw, br.isRunning, speed, tacticalCombatMove, br.bodyYaw, br.aimYaw);
        br.bodyYaw = aligned.bodyYawRad;
        br.aimYaw  = aligned.aimYawRad;
    } else {
        // Standing / Crouching / Prone: keep boots planted within +-38 deg so head & rifle sweep via native AimOffset!
        // Only pivot the pelvis once yaw offset exceeds 40 deg (hysteresis back to 8 deg).
        const float twist = WrapAngleRad(br.aimYaw - br.bodyYaw);
        const float absTwist = std::abs(twist);
        if (!br.bodyTurningInPlace) {
            if (absTwist >= 0.70f) br.bodyTurningInPlace = true; // 40 deg trigger
        } else {
            br.bodyYaw = TurnToward(br.bodyYaw, br.aimYaw, 3.6f, 9.5f, dt);
            if (std::abs(WrapAngleRad(br.aimYaw - br.bodyYaw)) <= 0.14f) {
                br.bodyTurningInPlace = false;
            }
        }
        // Hard physiological cap: never twist torso beyond +-48 deg
        const float finalTwist = WrapAngleRad(br.aimYaw - br.bodyYaw);
        if (std::abs(finalTwist) > 0.84f) {
            br.bodyYaw = WrapAngleRad(br.aimYaw - std::clamp(finalTwist, -0.84f, 0.84f));
        }
    }

    // KPI Moonwalk audit: count any tick moving > 130 cm/s while facing > 105 deg (1.83 rad) away from velocity
    if (speed > 130.0f && std::abs(WrapAngleRad(br.aimYaw - travelYaw)) > 1.83f) {
        g_stats.moonwalkTicks++;
    }

    const float aimYawDeg = br.aimYaw * kRadDeg;
    if (std::fabs(aimYawDeg - br.lastSentCtrlYaw) > 0.15f ||
        std::fabs(br.lookPitch - br.lastSentCtrlPitch) > 0.15f) {
        br.lastSentCtrlYaw   = aimYawDeg;
        br.lastSentCtrlPitch = br.lookPitch;
        const FRotator aimRot{ br.lookPitch, aimYawDeg, 0.0f };
        SetBotControlRotation(a.controller, aimRot);
    }
    if (std::abs(WrapAngleRad(br.bodyYaw - curBodyYaw)) > 0.008f) {
        SetBotBodyYaw(a.pawn, br.bodyYaw, dt);
    }
}

// Mesh feet fix: after native vaults (and with ShooterBot's own capsule) the bot mesh root can end up
// ~one capsule-half-height above the capsule bottom (diag feetGap=88 vs human 0) -> visibly floating.
// Re-plant it against the human ground-truth: mesh RelativeLocation.Z (+0x11C+8) and
// ACharacter::BaseTranslationOffset.Z (+0x2FC+8, used by native crouch/uncrouch mesh offsets).
float FeetGap(const LivingActor& x) {
    auto* p = reinterpret_cast<uint8_t*>(x.pawn);
    void* cap  = *reinterpret_cast<void**>(p + 0x290);
    void* mesh = *reinterpret_cast<void**>(p + 0x280);
    if (!IsValidUObject(cap) || !IsValidUObject(mesh)) return -999.0f;
    const float hh = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410);
    const float mz = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(mesh) + 0x1D8);
    return mz - (x.pos.Z - hh);
}

void FixBotFeet(const LivingActor& a, BotRuntime& br, float now) {
    if (now < br.feetFixAt) return;
    br.feetFixAt = now + 0.5f;
    auto* p = reinterpret_cast<uint8_t*>(a.pawn);
    auto* m = reinterpret_cast<uint8_t*>(a.moveComp);
    if (!m || *(m + 0x168) != 1 || IsNativelyVaulting(a.moveComp)) return;
    if (a.stance != 0 || (*(p + 0x330) & 1u) != 0) return;      // only while standing
    const float gap = FeetGap(a);
    if (gap < -500.0f) return;
    const float delta = gap - g_humanFeetGap;
    if (!std::isfinite(delta) || std::fabs(delta) < 4.0f || std::fabs(delta) > 150.0f) return;
    auto* mesh = reinterpret_cast<uint8_t*>(*reinterpret_cast<void**>(p + 0x280));
    *reinterpret_cast<float*>(mesh + 0x11C + 8) -= delta;     // USceneComponent::RelativeLocation.Z
    *reinterpret_cast<float*>(p + 0x2FC + 8)    -= delta;     // ACharacter::BaseTranslationOffset.Z
    *reinterpret_cast<float*>(mesh + 0x1D8)     -= delta;     // ComponentToWorld.Z (immediate)
    g_stats.feetFixes++;
}

// Complete 3P vault exit handler:
//   AShooterCharacter::OnFinishedVaulting (0x00BE1B10) checks `Role == ROLE_SimulatedProxy || IsFirstPerson()`,
//   which skips UHLLThirdPersonAnimInstance::OnFinishedVaulting (0x00EC5290) on every ListenServer AShooterBot!
//   Without calling 0x00EC5290 when MOVE_Custom/bIsVaulting ends, ABP_Rifleman_TPP_V2 stays permanently locked
//   in the Vaulting end-frame (footSpanCm=0.0, maxLiftCm=0.7/1.7) and glides without leg animation until death!
void FinishBotVaultIfEnded(const LivingActor& a, BotRuntime& br, float now) {
    bool vaultNow = IsNativelyVaulting(a.moveComp);
    bool timedOut = false;
    if (vaultNow) {
        if (br.vaultSince < 0.0f) br.vaultSince = now;
        if (now - br.vaultSince > 2.65f) {
            // Safely end hung vault & re-attach Mesh3P to CapsuleComponent via native EndVaulting (0x00BF9CD0)
            if (g_fnEndVaulting) g_fnEndVaulting(a.moveComp);
            SetMoveMode(a.moveComp, 3 /*MOVE_Falling*/);
            br.vaultSince = -1.0f;
            vaultNow = false;
            timedOut = true;
        }
    } else {
        br.vaultSince = -1.0f;
    }

    if (!vaultNow && br.animVaultActive) {
        br.animVaultActive = false;
        br.postVaultKeepTickUntil = now + 0.70f;

        auto* p = reinterpret_cast<uint8_t*>(a.pawn);
        void* bodyMesh = *reinterpret_cast<void**>(p + 0x280);
        if (IsValidUObject(bodyMesh)) {
            auto* bm = reinterpret_cast<uint8_t*>(bodyMesh);
            *(bm + 0x70B) &= ~0x80u; // bPauseAnims = false
            *(bm + 0x594) = 0;       // AlwaysTickPoseAndRefreshBones so state machine transitions immediately
            *reinterpret_cast<float*>(bm + HLLSig::kOff_Comp_TickInterval) = 0.0f;
            br.meshTickMode = 0;
            br.sigTier = 0;
            br.sigApplied = true;
            if (g_fnAnim3PClass && g_fnAnim3PFinishVault) {
                void* animInst = *reinterpret_cast<void**>(bm + 0x640);
                if (IsValidUObject(animInst) && IsA(animInst, g_fnAnim3PClass())) {
                    g_fnAnim3PFinishVault(animInst);
                }
            }
        }
        if (g_fnSetMoveBlocked) g_fnSetMoveBlocked(a.pawn, false);
        br.isRunning = false; // force SetBotRunning to re-apply sprint/locomotion speed cleanly
        br.feetFixAt = 0.0f;
        FixBotFeet(a, br, now);
        g_stats.vaultStops++;

        // Native PhysVaulting (0x00BF764D..0x00BF7761) lifts the bot to TargetPos.Z (top of fence, often only
        // 30..65cm horizontally!) and THEN transitions to MOVE_Falling (3) with forward velocity to arc across
        // and land on the far side! Evaluate displacement AFTER landing (or 0.70s timeout) instead of at the apex!
        const float vaultDur = (br.vaultStartAt > 0.0f) ? (now - br.vaultStartAt) : 0.0f;
        if (timedOut) {
            g_stats.vaultFails++;
            br.vaultCheckPending = false;
            br.noVaultPos        = a.pos;
            br.noVaultUntil      = now + 15.0f;
            br.stuckSec         += 0.35f;
            br.locoState         = LocoState::NavFollow;
            br.vaultAligning     = false;
            const float fy       = GetActorYawRad(a.pawn);
            const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };
            const HLLNav::Vec3 obs{ a.pos.X + std::cos(fy) * 105.0f, a.pos.Y + std::sin(fy) * 105.0f, feet.Z };
            HLLNav::ReportObstacle(feet, obs, br.crowdIdx, 0.0f);
            if (g_log && ++g_vaultDiagLogs <= 12) {
                const auto* mb = reinterpret_cast<const uint8_t*>(a.moveComp);
                g_log("HLLAI vaultCheck: ok=0 timedOut=1 dur=%.2fs d2D=%.0fcm dZ=%.0fcm mode=%u h=%.0f d=%.0f vt=%u hSpd=%.0f exF=%.0f",
                    vaultDur, Dist2D(a.pos, br.vaultStartPos), a.pos.Z - br.vaultStartPos.Z,
                    static_cast<unsigned>(*(mb + 0x168)), br.vaultHeight, br.vaultThick,
                    static_cast<unsigned>(br.vaultType),
                    *reinterpret_cast<const float*>(mb + 0x650), *reinterpret_cast<const float*>(mb + 0x680));
            }
        } else {
            br.vaultCheckPending = true;
            br.vaultCheckUntil   = now + 1.15f;
            br.locoState         = LocoState::NavFollow;
            br.vaultAligning     = false;
        }
    }

    // Complete deferred post-vault landing verification once bot touches ground (MOVE_Walking=1) or 0.70s elapses
    if (br.vaultCheckPending && !vaultNow) {
        const uint8_t curMode = *(reinterpret_cast<const uint8_t*>(a.moveComp) + 0x168);
        if (curMode == 1 || now >= br.vaultCheckUntil) {
            br.vaultCheckPending = false;
            const float d2D = Dist2D(a.pos, br.vaultStartPos);
            const float dZ  = a.pos.Z - br.vaultStartPos.Z;
            const float d3D = Dist3D(a.pos, br.vaultStartPos);
            // Ignore respawn/teleport jumps (>4.2m in <1s) so they never falsely score ok=1 or ok=0
            if (d3D > 420.0f) return;
            const float dur = (br.vaultStartAt > 0.0f) ? (now - br.vaultStartAt) : 0.0f;
            const bool vaultOk = (d2D >= 60.0f) || (dZ >= 45.0f) || (d3D >= 80.0f);
            if (g_log && ++g_vaultDiagLogs <= 12) {
                const auto* mb = reinterpret_cast<const uint8_t*>(a.moveComp);
                g_log("HLLAI vaultCheck: ok=%d timedOut=0 dur=%.2fs d2D=%.0fcm dZ=%.0fcm mode=%u h=%.0f d=%.0f vt=%u hSpd=%.0f exF=%.0f",
                    vaultOk ? 1 : 0, dur, d2D, dZ, static_cast<unsigned>(curMode),
                    br.vaultHeight, br.vaultThick, static_cast<unsigned>(br.vaultType),
                    *reinterpret_cast<const float*>(mb + 0x650), *reinterpret_cast<const float*>(mb + 0x680));
            }
            if (vaultOk) {
                br.progressAnchorPos = a.pos;
                br.hasProgressAnchor = true;
                br.stuckSec          = 0.0f;
                br.partialEndSec     = 0.0f;
                br.offMeshFailCount  = 0;
            } else {
                g_stats.vaultFails++;
                br.noVaultPos   = a.pos;
                br.noVaultUntil = now + 15.0f;
                br.stuckSec    += 0.35f;
                const float fy  = GetActorYawRad(a.pawn);
                const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };
                const HLLNav::Vec3 obs{ a.pos.X + std::cos(fy) * 105.0f, a.pos.Y + std::sin(fy) * 105.0f, feet.Z };
                HLLNav::ReportObstacle(feet, obs, br.crowdIdx, 0.0f);
            }
        }
    }
}

// Ground/vault watchdog: never let a bot hang in MOVE_Custom (vault) or hover in MOVE_Walking.
// Tracks genuine zDrop anomalies (MOVE_Swimming=4 drowning, sustained free-fall, rock-perched falling trap,
// or void fall) and cleanly recovers bots back onto nearby walkable NavMesh ground.
void GroundWatchdog(const LivingActor& a, BotRuntime& br, float now) {
    auto* m = reinterpret_cast<uint8_t*>(a.moveComp);
    if (!m) return;
    // Ensure bots can ALWAYS walk/drop off ledges and steep downhill rims (UE4 UCharacterMovementComponent
    // +0x1F1 bit 5 = bCanWalkOffLedges, bit 6 = bCanWalkOffLedgesWhenCrouching; verified in Epic PDB!)
    *(m + 0x1F1) |= (0x20u | 0x40u);
    FixBotFeet(a, br, now);
    const uint8_t mode = *(m + 0x168);
    if (mode == 3) {
        if (br.fallingSince < 0.0f) br.fallingSince = now;
    } else {
        br.fallingSince = -1.0f;
    }
    if (mode == 4) {
        if (br.swimmingSince < 0.0f) br.swimmingSince = now;
    } else {
        br.swimmingSince = -1.0f;
    }
    const float fallDur = (mode == 3 && br.fallingSince >= 0.0f) ? (now - br.fallingSince) : 0.0f;
    const float swimDur = (mode == 4 && br.swimmingSince >= 0.0f) ? (now - br.swimmingSince) : 0.0f;
    const bool swimming      = (mode == 4); // EMovementMode::MOVE_Swimming (deep river/water)
    const bool earlyFallSave = (mode == 3) && (fallDur > 1.35f) && (a.vel.Z < -400.0f);
    const bool longFall      = (mode == 3) && (fallDur > 2.2f) && (a.vel.Z < -500.0f);
    const bool stuckAirborne = (mode == 3) && (fallDur > 3.5f); // rock/cliff-perched falling trap
    const bool perchedSlope  = (mode == 3) && (fallDur > 1.55f) && (a.vel.Z > -420.0f); // early slow-slide rock/cliff rescue
    const bool belowVoid     = (a.pos.Z < -15000.0f);           // true fall-through-map (Omaha Beach is -4306!)

    auto recoverToWalkableNav = [&](float minMoveCm = 220.0f) -> bool {
        void* world = GetActorWorld(a.pawn);
        FVector bestPos{};
        bool found = false;
        auto acceptSpot = [&](float x, float y, float refZ, float downDist = 900.0f) -> bool {
            if (!IsValidUObject(world)) {
                bestPos = { x, y, refZ + a.hh + 6.0f };
                return true;
            }
            float gz = 0.0f, nz = 0.0f;
            if (!GroundHeightAt(world, a.pawn, x, y, refZ + 320.0f, downDist, gz, nz)) return false;
            if (nz < 0.76f) return false; // strictly walkable flat ground (well inside UE4 44.7 deg / 0.710!)
            bestPos = { x, y, gz + a.hh + 6.0f };
            return true;
        };
        HLLNav::Vec3 safeNav{};
        if (HLLNav::ProjectToNavMesh({ a.pos.X, a.pos.Y, a.pos.Z }, 1800.0f, 2200.0f, safeNav) &&
            Dist2D({ safeNav.X, safeNav.Y, safeNav.Z }, a.pos) >= minMoveCm &&
            acceptSpot(safeNav.X, safeNav.Y, safeNav.Z)) {
            found = true;
        }
        if (!found) {
            // When intentionally descending (DropDown or goal below us), search downhill/waypoint direction FIRST
            // so bots sliding on a steep slope land cleanly at the bottom instead of getting yanked back UP!
            const bool preferDownhill = (br.locoState == LocoState::DropDown) ||
                                        (br.hasLocoSavedGoal && br.locoSavedGoal.Z < a.pos.Z - 60.0f);
            if (preferDownhill && IsValidUObject(world)) {
                const FVector& dlGoal = (br.locoState == LocoState::DropDown) ? br.locoWaypoint : br.locoSavedGoal;
                const float dlAng = std::atan2(dlGoal.Y - a.pos.Y, dlGoal.X - a.pos.X);
                if (br.locoState == LocoState::DropDown &&
                    acceptSpot(br.locoWaypoint.X, br.locoWaypoint.Y, br.locoWaypoint.Z, 450.0f)) {
                    found = true;
                }
                if (!found) {
                    static constexpr float kDownR[3] = { 180.0f, 340.0f, 520.0f };
                    static constexpr float kDownA[3] = { 0.0f, 0.45f, -0.45f };
                    for (float r : kDownR) {
                        for (float ao : kDownA) {
                            const float ang = dlAng + ao;
                            const float px = a.pos.X + std::cos(ang) * r;
                            const float py = a.pos.Y + std::sin(ang) * r;
                            float gz = 0.0f, nz = 0.0f;
                            if (GroundHeightAt(world, a.pawn, px, py, a.pos.Z + 80.0f, 420.0f, gz, nz) &&
                                nz >= 0.74f && gz <= a.pos.Z - a.hh - 25.0f &&
                                !HLLNav::IsPointInDeepWater({ px, py, gz })) {
                                bestPos = { px, py, gz + a.hh + 6.0f };
                                found = true;
                                break;
                            }
                        }
                        if (found) break;
                    }
                }
            }
        }
        if (!found) {
            // Search outward toward last progress anchor / spawnOrigin to pull bot back off cliff lips!
            const FVector& refPt = br.hasProgressAnchor ? br.progressAnchorPos : br.spawnOrigin;
            const float baseAng = std::atan2(refPt.Y - a.pos.Y, refPt.X - a.pos.X);
            static constexpr float kRadii[3] = { 450.0f, 950.0f, 1550.0f };
            static constexpr float kAngs[5]  = { 0.0f, 0.75f, -0.75f, 1.55f, -1.55f };
            for (float r : kRadii) {
                for (float ao : kAngs) {
                    const float ang = baseAng + ao;
                    const HLLNav::Vec3 probe{ a.pos.X + std::cos(ang) * r, a.pos.Y + std::sin(ang) * r, a.pos.Z };
                    if (HLLNav::ProjectToNavMesh(probe, 550.0f, 1200.0f, safeNav) &&
                        Dist2D({ safeNav.X, safeNav.Y, safeNav.Z }, a.pos) >= minMoveCm &&
                        acceptSpot(safeNav.X, safeNav.Y, safeNav.Z)) {
                        found = true;
                        break;
                    }
                }
                if (found) break;
            }
        }
        if (!found && minMoveCm > 80.0f) {
            // Tight urban courtyard fallback (e.g. Carentan rubble/balcony drop)
            if (HLLNav::ProjectToNavMesh({ a.pos.X, a.pos.Y, a.pos.Z }, 1200.0f, 2200.0f, safeNav) &&
                acceptSpot(safeNav.X, safeNav.Y, safeNav.Z)) {
                found = true;
            }
        }
        if (!found && IsValidUObject(world)) {
            // Direct physics GroundHeightAt radial fallback when Recast tile is still unbaked
            // (fixes Carentan rubble/balcony/belltower drops on fresh tiles!)
            const FVector& refPt = br.hasProgressAnchor ? br.progressAnchorPos : br.spawnOrigin;
            const float baseAng  = std::atan2(refPt.Y - a.pos.Y, refPt.X - a.pos.X);
            const float downSpan = (a.vel.Z < -300.0f) ? 3500.0f : 1600.0f;
            static constexpr float kPhysR[4] = { 260.0f, 520.0f, 900.0f, 1400.0f };
            static constexpr float kPhysA[7] = { 0.0f, 0.72f, -0.72f, 1.45f, -1.45f, 2.35f, 3.14f };
            for (float r : kPhysR) {
                for (float ao : kPhysA) {
                    const float ang = baseAng + ao;
                    const float px = a.pos.X + std::cos(ang) * r;
                    const float py = a.pos.Y + std::sin(ang) * r;
                    if (acceptSpot(px, py, a.pos.Z, downSpan)) {
                        found = true;
                        break;
                    }
                }
                if (found) break;
            }
            if (!found && acceptSpot(a.pos.X, a.pos.Y, a.pos.Z, 3800.0f)) {
                found = true;
            }
            if (!found && (br.spawnOrigin.X != 0.0f || br.spawnOrigin.Y != 0.0f) &&
                acceptSpot(br.spawnOrigin.X, br.spawnOrigin.Y, br.spawnOrigin.Z, 1800.0f)) {
                found = true;
            }
        }
        if (!found) return false;
        FHitResult_UE425 dummy{};
        if (g_fnSetActorLoc) g_fnSetActorLoc(a.pawn, &bestPos, false, &dummy, true);
        *reinterpret_cast<float*>(m + 0xC4) = 0.0f;
        *reinterpret_cast<float*>(m + 0xC8) = 0.0f;
        *reinterpret_cast<float*>(m + 0xCC) = 0.0f;
        SetMoveMode(a.moveComp, 1 /*MOVE_Walking*/);
        br.fallingSince = -1.0f;
        br.swimmingSince = -1.0f;
        br.stuckSec = 0.0f;
        br.hasProgressAnchor = false;
        return true;
    };

    // Rescue bots perched, slow-sliding, or dropping off urban ledges/cliffs early BEFORE 2.2s zDrop!
    // Never abort an active intentional LocoState::DropDown during the first 2.2s of descent so gravity lands it cleanly!
    const bool intentionalDrop = (br.locoState == LocoState::DropDown) && (fallDur < 2.2f);
    if ((perchedSlope || earlyFallSave) && !intentionalDrop && !swimming && !longFall && !belowVoid) {
        if (recoverToWalkableNav(220.0f)) return;
    }

    if ((swimming || longFall || stuckAirborne || belowVoid) && (now - br.zDropAt) > 10.0f) {
        br.zDropAt = now;
        g_stats.zDrops++;
        if (g_log && ++g_zDropLogs <= 15) {
            g_log("HLLAI zDrop: team=%u mode=%u pos=(%.0f,%.0f,%.0f) velZ=%.0f fall=%.1fs total=%lld",
                a.team, static_cast<unsigned>(mode), a.pos.X, a.pos.Y, a.pos.Z, a.vel.Z, fallDur,
                static_cast<long long>(g_stats.zDrops));
        }
    }
    // Recover bots genuinely trapped in deep water (>0.8s), perched airborne (>3.5s), or falling off map/cliff
    if ((swimming && swimDur > 0.8f) || stuckAirborne || longFall || belowVoid) {
        if (recoverToWalkableNav()) return;
    }
    if (mode == 1) {
        const uint8_t floorFlags = *(m + 0x2F0);
        const float floorDist = *reinterpret_cast<const float*>(m + 0x2F4);
        const bool hovering = ((floorFlags & 1u) == 0) || (std::isfinite(floorDist) && floorDist > 25.0f);
        if (hovering) {
            if (br.floatSince < 0.0f) br.floatSince = now;
            if (now - br.floatSince > 0.5f) {
                SetMoveMode(a.moveComp, 3 /*MOVE_Falling*/);   // let gravity land it natively
                *(m + 0x1F1) |= 0x08u;                         // bForceNextFloorCheck
                br.floatSince = -1.0f;
            }
        } else {
            br.floatSince = -1.0f;
        }
    } else {
        br.floatSince = -1.0f;
    }
}

void StartNativeVaultWith3PAnim(const LivingActor& a, BotRuntime& br,
                                float thickness, float height, uint8_t vtype,
                                float faceYaw, float now) {
    StopBotFire(a.weapon, br);
    br.adsHoldUntil = 0.0f;
    SetBotTargeting(a.pawn, br, false, now);
    SetBotRunning(a.pawn, br, false);
    if (br.stance > 0) CommitBotStanceNow(a.pawn, br, 0, now);
    if (g_fnSetMoveBlocked) g_fnSetMoveBlocked(a.pawn, false);

    // Face squarely into the obstacle so hands/pelvis align with the fence or trench lip
    const FRotator vrot{ 0.0f, faceYaw * kRadDeg, 0.0f };
    SetBotControlRotation(a.controller, vrot);
    SetBotBodyYaw(a.pawn, faceYaw, 0.016f);
    br.aimYaw = faceYaw;
    br.bodyYaw = faceYaw;
    br.hasAimBodyInit = true;
    br.bodyTurningInPlace = false;
    br.vaultAligning = false;
    br.smoothYaw = faceYaw;
    br.inputScale = 0.0f;
    br.lookPitch = 0.0f;
    br.desiredYaw = faceYaw;
    br.desiredPitch = 0.0f;

    // Force Tier-0 (60Hz Mesh/CMC/Actor) immediately for the vault montage
    auto* p = reinterpret_cast<uint8_t*>(a.pawn);
    void* bodyMesh = *reinterpret_cast<void**>(p + 0x280);
    if (!IsValidUObject(bodyMesh)) bodyMesh = nullptr;
    void* headMesh = *reinterpret_cast<void**>(p + 0x5C0);
    if (!IsValidUObject(headMesh)) headMesh = nullptr;
    void* gunMesh = nullptr;
    if (IsValidUObject(a.weapon)) {
        void* gm = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(a.weapon) + 0x400);
        if (IsValidUObject(gm)) gunMesh = gm;
    }
    HLLSig::TierParams vaultTp = HLLSig::ResolveTierParams(g_cfg.perf, 0u, true, 0.0f);
    vaultTp.meshVisOpt = 0u;
    vaultTp.meshTickInterval = 0.0f;
    vaultTp.enableBodyUro = false;
    vaultTp.enableAttachUro = false;
    vaultTp.cmcTickInterval = 0.0f;
    vaultTp.actorTickInterval = 0.0f;
    HLLSig::ApplyBotTier(a.pawn, a.moveComp, bodyMesh, headMesh, gunMesh, vaultTp);
    br.sigTier = 0u;
    br.sigApplied = true;
    br.meshTickMode = 0u;
    br.wantBodyUro = false;

    // 1. Trigger native Spacebar vaulting physics (MOVE_Custom = 6)
    g_fnStartVault(a.moveComp, thickness, height, vtype);
    if (!IsNativelyVaulting(a.moveComp)) {
        // StartVaulting rejected internally -> do NOT enter 3P Vault AnimGraph state!
        return;
    }

    // 2. Trigger UHLLThirdPersonAnimInstance::OnStartVaulting (0x00EC54B0) on Mesh3P->AnimScriptInstance (+0x640),
    //    paired with FinishBotVaultIfEnded -> OnStopVaulting (0x00EC5510) so running pose ALWAYS resumes!
    if (IsValidUObject(bodyMesh) && g_fnAnim3PClass && g_fnAnim3PStartVault) {
        void* animInst = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(bodyMesh) + 0x640);
        if (IsValidUObject(animInst) && IsA(animInst, g_fnAnim3PClass())) {
            g_fnAnim3PStartVault(animInst, thickness, height, vtype);
        }
    }

    br.animVaultActive   = true;
    br.vaultSince        = now;
    br.vaultStartAt      = now;
    br.vaultStartPos     = a.pos;
    br.vaultThick        = thickness;
    br.vaultHeight       = height;
    br.vaultType         = vtype;
    br.vaultCheckPending = false;
    br.postVaultKeepTickUntil = now + 2.4f;
    br.locoState   = LocoState::VaultOrClimb;
    br.nextVaultAt = now + 2.80f;
    // NOTE: Do NOT zero br.stuckSec here! FinishBotVaultIfEnded zeroes stuckSec ONLY if vaultOk!
    g_stats.nativeVaults++;
}

bool TryNativeVault(const LivingActor& a, BotRuntime& br, float now, const FVector* hitNormal = nullptr) {
    if (now < br.nextVaultAt || IsNativelyVaulting(a.moveComp) || br.vaultAligning) return false;
    // Never repeat a failed in-place vault within 2.8m of a geometry trap!
    if (now < br.noVaultUntil && Dist2D(a.pos, br.noVaultPos) < 280.0f) return false;
    // Vaulting requires full standing CapsuleHalfHeight (88cm): stand up cleanly first if crouched or prone!
    if (a.stance == 2 || br.stance == 2) return false;
    if (a.stance == 1 || br.stance == 1) {
        CommitBotStanceNow(a.pawn, br, 0, now);
        return false; // let UnCrouch restore full 88cm capsule on next tick before calling StartVault
    }

    void* vaultComp = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(a.pawn) + 0x1258);
    if (!IsValidUObject(vaultComp) || !g_fnVaultScan || !g_fnVaultCan || !g_fnStartVault) return false;

    br.nextVaultAt = now + 1.15f;
    const float origYaw = GetActorYawRad(a.pawn);
    float vaultYaw = origYaw;

    FOptionalVector optEmpty{};
    g_fnVaultScan(vaultComp, true, &optEmpty);
    bool canVault = g_fnVaultCan(vaultComp);

    // If the bot approached a fence / trench wall at an oblique angle, temporarily orient to -ImpactNormal for
    // UVaultingComponent's geometry check, then restore origYaw so the visual turn plays smoothly over ~0.12s!
    if (!canVault && hitNormal) {
        const float n2 = hitNormal->X * hitNormal->X + hitNormal->Y * hitNormal->Y;
        if (n2 > 0.16f && g_fnCharFaceRotation) {
            const float perpYaw = std::atan2(-hitNormal->Y, -hitNormal->X);
            SetBotBodyYaw(a.pawn, perpYaw, 0.016f);
            g_fnVaultScan(vaultComp, true, &optEmpty);
            canVault = g_fnVaultCan(vaultComp);
            SetBotBodyYaw(a.pawn, origYaw, 0.016f);
            if (canVault) {
                vaultYaw = perpYaw;
            }
        }
    }
    if (!canVault) return false;

    const auto* vc = reinterpret_cast<const uint8_t*>(vaultComp);
    const float height    = *reinterpret_cast<const float*>(vc + 0xD8);
    const float thickness = *reinterpret_cast<const float*>(vc + 0xDC);
    const uint8_t vtype   = *(vc + 0xE4);

    if (!std::isfinite(height) || !std::isfinite(thickness) || height < 46.0f || height > 165.0f) {
        return false;
    }

    // If oblique (>20 deg off obstacle normal), smoothly turn body over ~0.12s then re-scan before StartVault
    if (std::abs(WrapAngleRad(vaultYaw - origYaw)) > 0.35f) {
        StopBotFire(a.weapon, br);
        br.adsHoldUntil = 0.0f;
        SetBotTargeting(a.pawn, br, false, now);
        SetBotRunning(a.pawn, br, false);
        br.vaultAligning   = true;
        br.vaultAlignUntil = now + 0.22f;
        br.vaultTargetYaw  = vaultYaw;
        br.vaultThick      = thickness;
        br.vaultHeight     = height;
        br.vaultType       = vtype;
        br.desiredYaw      = vaultYaw;
        br.desiredPitch    = 0.0f;
        br.inputScale      = 0.0f;
        return true;
    }

    // Re-scan at exact vaultYaw if vaultYaw differed slightly from origYaw so [vc+0xE0/+0x100] match UpdatedComponent!
    if (std::abs(WrapAngleRad(vaultYaw - origYaw)) > 0.04f) {
        SetBotBodyYaw(a.pawn, vaultYaw, 0.016f);
        g_fnVaultScan(vaultComp, true, &optEmpty);
        if (!g_fnVaultCan(vaultComp)) return false;
    }
    StartNativeVaultWith3PAnim(a, br, *reinterpret_cast<const float*>(vc + 0xDC),
                               *reinterpret_cast<const float*>(vc + 0xD8), *(vc + 0xE4), vaultYaw, now);
    return br.animVaultActive;
}

// ---------------------------------------------------------------------------
// Unified Single-Player Tactical Director Update (1.0 Hz)
// ---------------------------------------------------------------------------
FVector OffsetFromGoal(const SquadOrder& order, float along, float across, float z) {
    return { order.goal.X + order.ax * along + order.cx * across,
             order.goal.Y + order.ay * along + order.cy * across, z };
}

FVector ProjectOrderPoint(const FVector& p, float radius) {
    HLLNav::Vec3 snapped{};
    if (HLLNav::ProjectToNavMesh({p.X, p.Y, p.Z}, radius, 650.0f, snapped))
        return {snapped.X, snapped.Y, snapped.Z};
    return p; // pending streamed tile, SetAgentTarget will route to its frontier
}

// Refine the position once local navigation has streamed. Prefer a firing lane
// over the point, with low cover if available. At most ten traces per assignment.
bool SelectOverwatchPost(SquadState& sq) {
    auto& o = sq.order;
    float bestScore = -1e9f;
    FVector best = o.post;
    HLLNav::Vec3 center{};
    const bool onMesh = HLLNav::ProjectToNavMesh({o.goal.X, o.goal.Y, o.post.Z}, 800, 1100, center);
    const FVector target{o.goal.X, o.goal.Y, (onMesh ? center.Z : o.post.Z) + 130.0f};
    for (float offset : {0.0f, 650.0f, -650.0f, 1200.0f, -1200.0f}) {
        HLLNav::Vec3 nav{};
        if (!HLLNav::ProjectToNavMesh({o.post.X + offset * o.ax, o.post.Y + offset * o.ay,
                                       sq.leaderPos.Z - 88.0f}, 480, 750, nav)) continue;
        FHitResult_UE425 high{}, low{};
        const bool blocked = LineTrace(g_lastWorld, {nav.X, nav.Y, nav.Z + 148.0f}, target, 3,
                                       sq.leaderPawn, nullptr, high) && (high.Flags & 1u);
        const bool cover = !blocked && LineTrace(g_lastWorld, {nav.X, nav.Y, nav.Z + 74.0f}, target, 3,
                                                  sq.leaderPawn, nullptr, low) && (low.Flags & 1u) && low.Distance < 400.0f;
        const float score = (blocked ? -3000.0f : 0.0f) + (cover ? 1300.0f : 0.0f) - std::abs(offset);
        if (score > bestScore) {
            bestScore = score;
            best = {nav.X, nav.Y, nav.Z};
        }
    }
    if (bestScore < -1e8f) return false;
    o.post = best;
    return true;
}

void UpdateManeuvers(uint8_t team, const std::vector<int32_t>& units, float now) {
    auto& td = g_dir.teams[team];
    const int count = std::min(td.atkQuota, static_cast<int>(units.size()));
    const float elapsed = td.pressureAt < 0 ? 0.0f : std::clamp(now - td.pressureAt, 0.0f, 2.0f);
    td.pressureAt = now;
    const float raw = team == 1 ? td.atk.progAxis : td.atk.progAllies;
    const float capture = std::isfinite(raw) ? raw : 0.0f;
    if (!td.hasAtk || count < 2 || td.pressureSector != td.atk.index) {
        td.pressureSector = td.hasAtk ? td.atk.index : 255;
        td.bestProgress = capture;
        td.pressureSec = 0.0f;
        td.dispatchAt = now;
        td.nextSide = team == 1 ? 1 : -1;
    }
    const float enemyPower = team == 1 ? td.atk.powerAllies : td.atk.powerAxis;
    bool contested = false;
    bool leftBusy = false, rightBusy = false;
    int deployed = 0, onPoint = 0;
    for (int i = 0; i < count; ++i) {
        auto& sq = g_dir.squads.at(SquadKey(team, units[i]));
        auto& o = sq.order;
        const auto before = o.stage;
        const float distance = Dist2D(sq.leaderPos, o.goal);
        if (distance < 2000.0f && o.stage == Maneuver::Advance) ++onPoint;
        if (distance < 11500.0f && (enemyPower > 0.0f || now - sq.lastContactAt < 5.0f))
            contested = true;
        if (count < 2 || i == 0 || (g_dir.isOffensive && o.lane == 0)) o.stage = Maneuver::Advance;
        // Playbook-managed staging / base-of-fire / tank-escort / consolidation / GR-hunt squads keep Maneuver::Advance
        const bool playbookOwned = o.holdForFriendlyBomb ||
            o.task == SquadTask::AtkGather ||
            o.task == SquadTask::AtkSuppress ||
            o.task == SquadTask::AtkTankEscort ||
            o.task == SquadTask::AtkConsolidate ||
            (td.atkPlaybook == AtkPlaybook::MultiAxisPincer && o.hasTaskAnchor);
        if (playbookOwned) {
            o.stage = Maneuver::Advance;
        }
        // Assault Charge squads must push directly into the black circle — never stall in Swing/Overwatch!
        if (!playbookOwned && o.chargeSquad && (o.stage == Maneuver::Swing || o.stage == Maneuver::Overwatch)) {
            o.stage = Maneuver::Push;
            o.stageUntil = now + 18.0f;
        }
        if (o.stage == Maneuver::Swing) {
            if (g_dir.isOffensive) {
                // Offensive attackers skip Overwatch completely and Push straight into the point!
                if (Dist2D(sq.leaderPos, o.approach) < 950.0f || now >= o.stageUntil) {
                    o.stage = Maneuver::Push;
                    o.stageUntil = now + 20.0f;
                }
            } else {
                if (Dist2D(sq.leaderPos, o.approach) < 950.0f) {
                    o.stage = Maneuver::Overwatch;
                    o.stageUntil = now + 10.0f; // brief overwatch check, never stall flankers
                    o.postChecked = o.postOccupied = false;
                } else if (now >= o.stageUntil) {
                    o.stage = Maneuver::Push;
                    o.stageUntil = now + 20.0f;
                }
            }
        }
        if (o.stage == Maneuver::Overwatch) {
            if (g_dir.isOffensive) {
                o.stage = Maneuver::Push;
                o.stageUntil = now + 20.0f;
            } else {
                if (!o.postChecked && Dist2D(sq.leaderPos, o.post) < 3900.0f)
                    o.postChecked = SelectOverwatchPost(sq);
                if (!o.postOccupied && Dist2D(sq.leaderPos, o.post) < 520.0f) {
                    o.postOccupied = true;
                    o.stageUntil = now + 5.5f;
                }
                if (now >= o.stageUntil || distance < 1650.0f) {
                    o.stage = Maneuver::Push;
                    o.stageUntil = now + 22.0f;
                }
            }
        }
        if (o.stage == Maneuver::Push && (now >= o.stageUntil || distance < 1650.0f)) {
            o.stage = Maneuver::Advance;
            o.nextFlankAt = now + (g_dir.isOffensive ? 12.0f : 32.0f);
        }
        if (o.stage == Maneuver::Swing || o.stage == Maneuver::Overwatch) {
            deployed++;
            if (o.lane < 0) leftBusy = true;
            else rightBusy = true;
        }
        if (before != o.stage && g_log)
            g_log("Director route team=%u squad=%d sector=%u stage=%u lane=%d",
                  team, units[i], o.sectorIndex, static_cast<unsigned>(o.stage), o.lane);
    }
    if (!td.hasAtk || count < 2) return;
    // Accumulate pressure only with enemy presence, never on an uneventful march.
    if (capture > td.bestProgress + 0.015f) {
        td.pressureSec = 0.0f;
        td.bestProgress = capture;
    } else {
        td.bestProgress = std::min(td.bestProgress, capture);
        td.pressureSec = std::clamp(td.pressureSec + (contested ? elapsed : -2.0f * elapsed), 0.0f, 60.0f);
    }

    // Offensive attackers: remove 16s pressure accumulation gate and push all 3 lanes (center, left, right)
    // simultaneously with shortened 8-10s Swing timeout and zero Overwatch stall!
    if (g_dir.isOffensive) {
        for (int wantSide : { -1, 1 }) {
            if (wantSide < 0 ? leftBusy : rightBusy) continue;
            int chosen = -1;
            float best = -1e9f;
            for (int i = 1; i < count; ++i) {
                auto& sq = g_dir.squads.at(SquadKey(team, units[i]));
                const auto& o = sq.order;
                if (o.lane == 0 || o.chargeSquad || o.holdForFriendlyBomb ||
                    o.task == SquadTask::AtkGather || o.task == SquadTask::AtkSuppress ||
                    o.task == SquadTask::AtkTankEscort || o.task == SquadTask::AtkConsolidate ||
                    (td.atkPlaybook == AtkPlaybook::MultiAxisPincer && o.hasTaskAnchor)) continue; // playbook/center/charge squads press directly
                const int side = o.lane < 0 ? -1 : 1;
                if (side != wantSide) continue;
                const float d = Dist2D(sq.leaderPos, o.goal);
                if (sq.memberCount < 1 || o.stage != Maneuver::Advance || now < o.nextFlankAt ||
                    d < 2200.0f || d > 22000.0f) continue;
                const float score = static_cast<float>(sq.memberCount) * 600.0f - d * 0.25f;
                if (score > best) { chosen = i; best = score; }
            }
            if (chosen < 0) continue;
            auto& sq = g_dir.squads.at(SquadKey(team, units[chosen]));
            auto& o = sq.order;
            const float z = sq.leaderPos.Z - 88.0f;
            const float along = (sq.leaderPos.X - o.goal.X) * o.ax + (sq.leaderPos.Y - o.goal.Y) * o.ay;
            constexpr float kOffFlankWidth = 4200.0f;
            o.approach = ProjectOrderPoint(OffsetFromGoal(o, std::clamp(along + 1800.0f, -3200.0f, 200.0f),
                                                          static_cast<float>(wantSide) * kOffFlankWidth, z), 680.0f);
            o.post = o.goal;
            o.stage = Maneuver::Swing;
            o.stageUntil = now + 8.0f + Rand01() * 2.0f; // 8-10s Swing timeout -> Push directly!
            if (wantSide < 0) leftBusy = true;
            else rightBusy = true;
            if (g_log) g_log("Director offFlank team=%u squad=%d sector=%u lane=%d entry=(%.0f,%.0f)",
                             team, units[chosen], o.sectorIndex, o.lane, o.approach.X, o.approach.Y);
        }
        return;
    }

    if (!contested || td.pressureSec < 16.0f || now < td.dispatchAt || deployed >= std::min(2, count / 2)) return;
    // Keep the central squad on the point. Prefer a full squad already near the
    // desired side to avoid crossing friendly lines. Stagger the opposite flank.
    int chosen = -1;
    float best = -1e9f;
    for (int i = 1; i < count; ++i) {
        auto& sq = g_dir.squads.at(SquadKey(team, units[i]));
        const auto& o = sq.order;
        const int side = o.lane < 0 ? -1 : 1;
        const float d = Dist2D(sq.leaderPos, o.goal);
        if (o.chargeSquad || o.holdForFriendlyBomb ||
            o.task == SquadTask::AtkGather || o.task == SquadTask::AtkSuppress ||
            o.task == SquadTask::AtkTankEscort || o.task == SquadTask::AtkConsolidate ||
            (td.atkPlaybook == AtkPlaybook::MultiAxisPincer && o.hasTaskAnchor) ||
            sq.memberCount < 2 || o.stage != Maneuver::Advance || now < o.nextFlankAt ||
            (side < 0 ? leftBusy : rightBusy) || (d < 2000.0f && onPoint < 3) || d > 17000.0f) continue;
        const float cross = (sq.leaderPos.X - o.goal.X) * o.cx + (sq.leaderPos.Y - o.goal.Y) * o.cy;
        const float score = std::clamp(cross * side, -5500.0f, 5500.0f) + sq.memberCount * 600.0f
                            + (side == td.nextSide ? 1800.0f : 0.0f) - d * 0.22f - (d < 2000.0f ? 5000.0f : 0.0f);
        if (score > best) { chosen = i; best = score; }
    }
    if (chosen < 0) return;
    auto& sq = g_dir.squads.at(SquadKey(team, units[chosen]));
    auto& o = sq.order;
    const int side = o.lane < 0 ? -1 : 1;
    const float z = sq.leaderPos.Z - 88.0f;
    const float along = (sq.leaderPos.X - o.goal.X) * o.ax + (sq.leaderPos.Y - o.goal.Y) * o.ay;
    const float width = g_dir.isSkirmish ? 5400.0f : 7200.0f;
    o.approach = ProjectOrderPoint(OffsetFromGoal(o, std::clamp(along + 1500.0f, -3600.0f, 300.0f),
                                                  side * width, z), 680.0f);
    o.post = OffsetFromGoal(o, 650.0f, side * width * 0.66f, z);
    o.stage = Maneuver::Swing;
    o.stageUntil = now + 16.0f + Dist2D(sq.leaderPos, o.approach) / 245.0f;
    td.nextSide = -side;
    td.dispatchAt = now + 13.0f;
    if (g_log) g_log("Director flank team=%u squad=%d sector=%u lane=%d pressure=%.1f entry=(%.0f,%.0f) post=(%.0f,%.0f)",
                     team, units[chosen], o.sectorIndex, o.lane, td.pressureSec, o.approach.X, o.approach.Y, o.post.X, o.post.Y);
}

void UpdateDirector(void* world, void* gameState, const std::vector<LivingActor>& actors, float now) {
    if (now < g_dir.nextUpdate) return;
    g_dir.nextUpdate = now + 1.0f;

    auto* gs = reinterpret_cast<uint8_t*>(gameState);
    const uint8_t gameModeType = *(gs + 0x358);
    const uint8_t axisHQIdx    = *(gs + 0x70C);
    const uint8_t alliedHQIdx  = *(gs + 0x70D);

    const auto& secArr = *reinterpret_cast<const TArrayRaw<uint8_t>*>(gs + 0x368);
    g_dir.sectors.clear();
    g_dir.allTiles.clear();

    FVector axisHQPos{}, alliedHQPos{};
    bool hasAxisHQ = false, hasAlliedHQ = false;

    const bool isSkirmishMode = (gameModeType == 7 || gameModeType == 8);
    std::vector<SectorInfo> skirmishBoosted;
    std::vector<SectorInfo> skirmishNeutral;

    if (secArr.Data && secArr.Num > 0 && secArr.Num <= 64) {
        for (int32_t i = 0; i < secArr.Num; ++i) {
            const uint8_t* s = secArr.Data + static_cast<size_t>(i) * kSectorDataStride;
            SectorInfo si{};
            si.index      = *(s + 0x00);
            si.team       = *(s + 0x01);
            si.powerAxis  = *reinterpret_cast<const float*>(s + 0x04);
            si.powerAllies= *reinterpret_cast<const float*>(s + 0x08);
            const uint8_t protSec = *(s + 0x0C);
            const uint8_t capBits = *(s + 0x0D);
            si.canAxis    = (capBits & 0x01u) != 0;
            si.canAllies  = (capBits & 0x02u) != 0;
            si.pos.X      = *reinterpret_cast<const float*>(s + 0x40);
            si.pos.Y      = *reinterpret_cast<const float*>(s + 0x44);
            si.pos.Z      = 0.0f;
            if (std::isfinite(si.pos.X) && std::isfinite(si.pos.Y) &&
                (si.pos.X != 0.0f || si.pos.Y != 0.0f)) {
                si.gridCenterX   = si.pos.X;
                si.gridCenterY   = si.pos.Y;
                si.hasGridCenter = true;
            }
            bool hasBooster = false;
            void* boosterActor = nullptr;
            {
                // FSectorData::CaptureBoosters (+0x58) / CaptureBoosterWorldLocation (+0x4C):
                // the black-circle strongpoint is NOT always at the grid-sector centre.
                const auto& boosters = *reinterpret_cast<const TArrayRaw<void*>*>(s + 0x58);
                if (boosters.Data && boosters.Num > 0 && boosters.Num < 16) {
                    hasBooster = true;
                    FVector bl{};
                    if (GetActorLocation(boosters.Data[0], bl)) {
                        si.pos = bl;
                        boosterActor = boosters.Data[0];
                    } else {
                        const float bx = *reinterpret_cast<const float*>(s + 0x4C);
                        const float by = *reinterpret_cast<const float*>(s + 0x50);
                        if (std::isfinite(bx) && std::isfinite(by) && (bx != 0.0f || by != 0.0f)) {
                            si.pos.X = bx; si.pos.Y = by;
                        }
                    }
                }
            }
            if (world && std::isfinite(si.pos.X) && std::isfinite(si.pos.Y) && std::isfinite(si.pos.Z) &&
                (si.pos.X != 0.0f || si.pos.Y != 0.0f)) {
                auto& cache = g_sectorGroundCache[si.index];
                if (cache.valid && cache.world == world &&
                    std::fabs(cache.srcX - si.pos.X) < 10.0f &&
                    std::fabs(cache.srcY - si.pos.Y) < 10.0f) {
                    si.pos.Z = cache.groundZ;
                } else {
                    const float rawZ = si.pos.Z;
                    FHitResult_UE425 gh{};
                    const FVector ts{ si.pos.X, si.pos.Y, rawZ + 3000.0f };
                    const FVector te{ si.pos.X, si.pos.Y, rawZ - 3500.0f };
                    if (LineTrace(world, ts, te, 0 /*ECC_WorldStatic*/, boosterActor, nullptr, gh) &&
                        (gh.Flags & 1u) != 0 && (gh.Flags & 2u) == 0 &&
                        gh.ImpactNormal.Z >= 0.55f && std::isfinite(gh.ImpactPoint.Z)) {
                        cache.world   = world;
                        cache.groundZ = gh.ImpactPoint.Z;
                        cache.srcX    = si.pos.X;
                        cache.srcY    = si.pos.Y;
                        cache.valid   = true;
                        si.pos.Z      = gh.ImpactPoint.Z;
                        if (g_log && std::fabs(rawZ - gh.ImpactPoint.Z) > 100.0f) {
                            g_log("HLLAI: Sector %u strongpoint Z ground-snapped %.0f -> %.0f (normZ=%.2f)",
                                  static_cast<unsigned>(si.index), rawZ, gh.ImpactPoint.Z, gh.ImpactNormal.Z);
                        }
                    }
                }
            }
            si.progAxis   = *reinterpret_cast<const float*>(s + 0x68);
            si.progAllies = *reinterpret_cast<const float*>(s + 0x6C);
            si.inPlay     = ((*(s + 0x80)) & 0x01u) != 0;
            si.order      = *(s + 0x82);
            si.unlocked   = (protSec == 0);

            // Exact sector row index matching ComputeSectorRowCol:
            //   Offensive (gameModeType == 3): FrontlineIndex (+0x83)
            //   Warfare: master sector's Order (+0x82) via MasterSectorIndex (+0x81)
            si.row = -1;
            if (gameModeType == 3) {
                const int r = static_cast<int>(*(s + 0x83));
                if (r >= 0 && r < 16) si.row = r;
            }
            if (si.row < 0) {
                const uint8_t masterIdx = *(s + 0x81);
                for (int32_t j = 0; j < secArr.Num; ++j) {
                    const uint8_t* m = secArr.Data + static_cast<size_t>(j) * kSectorDataStride;
                    if (m[0x00] == masterIdx) {
                        si.row = static_cast<int>(m[0x82]);
                        break;
                    }
                }
                if (si.row < 0) si.row = static_cast<int>(*(s + 0x83));
            }

            if (!std::isfinite(si.pos.X) || !std::isfinite(si.pos.Y)) continue;

            // In Offensive mode (e.g. stmereeglise_offensive_ger), Sector I shares Axis/AlliedHQSectorIndex
            // while still being a live, capturable Strongpoint with CaptureBoosters! Only exclude non-playable HQs.
            const bool isPlayableStrongpoint = si.inPlay && (si.canAxis || si.canAllies || hasBooster);
            if (si.index == axisHQIdx) {
                axisHQPos = si.pos; hasAxisHQ = true;
                if (!isPlayableStrongpoint) continue;
            }
            if (si.index == alliedHQIdx) {
                alliedHQPos = si.pos; hasAlliedHQ = true;
                if (!isPlayableStrongpoint) continue;
            }
            if (si.hasGridCenter && si.row >= 0) {
                g_dir.allTiles.push_back({ si.row, si.gridCenterX, si.gridCenterY });
            }
            if (si.inPlay) {
                if (isSkirmishMode) {
                    if (hasBooster || si.canAxis || si.canAllies) {
                        skirmishBoosted.push_back(si);
                    } else if (si.team == 0) {
                        skirmishNeutral.push_back(si);
                    }
                } else {
                    g_dir.sectors.push_back(si);
                }
            }
        }
    }
    if (isSkirmishMode) {
        if (!skirmishBoosted.empty()) {
            g_dir.sectors = skirmishBoosted;
        } else if (!skirmishNeutral.empty()) {
            g_dir.sectors.push_back(skirmishNeutral[skirmishNeutral.size() / 2]);
        }
    }

    if (g_dir.sectors.empty()) {
        for (auto& entry : g_dir.squads) entry.second.order = SquadOrder{};
        for (auto& td : g_dir.teams) td = TeamDirector{};
        return;
    }

    // Select active Attack & Defend Strongpoint per team (compute isOffensive BEFORE flip timers!)
    auto pickAttack = [&](uint8_t team, const FVector& refPos, bool hasRef, SectorInfo& out) -> bool {
        bool found = false;
        float bestScore = 1e30f;
        for (const auto& s : g_dir.sectors) {
            if (s.team == team) continue;
            const bool canMe = (team == 1) ? s.canAxis : s.canAllies;
            const bool live = canMe && s.unlocked;
            const bool openNeutral = (s.team == 0 && s.unlocked && !s.canAxis && !s.canAllies);
            if (!live && !openNeutral) continue;
            const float d = hasRef ? Dist2D(refPos, s.pos) : 0.0f;
            const float score = d + (live ? 0.0f : 1e6f) + (s.team == 0 ? 0.0f : 3e5f);
            if (!found || score < bestScore) { found = true; bestScore = score; out = s; }
        }
        return found;
    };

    auto pickDefend = [&](uint8_t team, const FVector& refPos, bool hasRef, SectorInfo& out) -> bool {
        bool found = false;
        float bestScore = 1e30f;
        for (const auto& s : g_dir.sectors) {
            if (s.team != team) continue;
            const bool canEnemy = (team == 1) ? s.canAllies : s.canAxis;
            const bool active = canEnemy && s.unlocked;
            const float eProg = (team == 1) ? s.progAllies : s.progAxis;
            const float ePow  = (team == 1) ? s.powerAllies : s.powerAxis;
            const bool losing = (eProg > 0.02f) || (ePow > 0.0f);
            const float d = hasRef ? Dist2D(refPos, s.pos) : 0.0f;
            const float score = (losing ? -2e6f : 0.0f) + (active ? 0.0f : 5e5f) + d;
            if (!found || score < bestScore) { found = true; bestScore = score; out = s; }
        }
        return found;
    };

    bool teamHasAtk[3] = { false, false, false };
    for (uint8_t t = 1; t <= 2; ++t) {
        auto& td = g_dir.teams[t];
        td.ownHQ = (t == 1) ? axisHQPos : alliedHQPos;
        td.oppHQ = (t == 1) ? alliedHQPos : axisHQPos;
        td.hasHQ = hasAxisHQ && hasAlliedHQ;
        td.hasAtk = pickAttack(t, td.ownHQ, td.hasHQ, td.atk);
        td.hasDef = pickDefend(t, td.hasAtk ? td.atk.pos : td.oppHQ, td.hasAtk || td.hasHQ, td.def);
        teamHasAtk[t] = td.hasAtk;
    }

    // Detect Skirmish vs Offensive mode (never misclassify Offensive/asymmetric single-sector states as Skirmish)
    const bool isOffensiveMode = (gameModeType == 3);
    g_dir.isSkirmish  = isSkirmishMode || (!isOffensiveMode && g_dir.sectors.size() == 1 && (teamHasAtk[1] == teamHasAtk[2]));
    g_dir.isOffensive = !g_dir.isSkirmish && (isOffensiveMode || (teamHasAtk[1] != teamHasAtk[2]));
    if (g_dir.isSkirmish && !g_dir.sectors.empty()) {
        for (uint8_t t = 1; t <= 2; ++t) {
            auto& td = g_dir.teams[t];
            if (!td.hasAtk && !td.hasDef) {
                td.hasAtk = true;
                td.atk    = g_dir.sectors[0];
            }
        }
    }

    // Track Strongpoint captures/losses -> Attacker consolidation grace + Defender rapid setup phase
    for (const auto& s : g_dir.sectors) {
        if (s.index < 64) {
            if (g_dir.hasLastOwner[s.index] && g_dir.lastOwner[s.index] != s.team) {
                const uint8_t prev = g_dir.lastOwner[s.index];
                g_stats.sectorFlips++;
                if (s.team == 1 || s.team == 2) {
                    auto& winTd = g_dir.teams[s.team];
                    const float holdDur  = g_dir.isOffensive ? 18.0f : 16.0f;
                    const float totalDur = g_dir.isOffensive ? 28.0f : 25.0f;
                    winTd.phase                = TeamDirector::Phase::Consolidate;
                    winTd.phaseAt              = now;
                    winTd.consolidateHoldUntil = now + holdDur;
                    winTd.consolidateUntil     = now + totalDur;
                    winTd.consolidatePos       = s.pos;
                    winTd.consolidateSector    = s.index;
                    if (prev == 1 || prev == 2) {
                        auto& loseTd = g_dir.teams[prev];
                        loseTd.phase         = TeamDirector::Phase::Counter;
                        loseTd.phaseAt       = now;
                        loseTd.defSetupUntil = now + 25.0f;
                        if (loseTd.consolidateSector == s.index) {
                            loseTd.consolidateUntil     = 0.0f;
                            loseTd.consolidateHoldUntil = 0.0f;
                            loseTd.consolidateSector    = 255;
                        }
                    }
                    if (g_log) {
                        g_log("C++ Director: Sector %u flipped %u -> %u (consolidate=%.0f/%.0fs defSetup=25s)",
                              s.index, prev, s.team, holdDur, totalDur);
                    }
                }
            }
            g_dir.lastOwner[s.index] = s.team;
            g_dir.hasLastOwner[s.index] = true;
        }
    }

    // Evaluate 3-Tier Defender Alert Level (0=Normal, 1=Contested, 2=Critical) per team with hysteresis:
    //   0 = Normal:    grOk && curProg < 0.03 && atkIn < 3 && (ePow <= 0 || ePow < oPow)
    //   1 = Contested: defLive && (atkIn >= 3 || (0.03 <= curProg < 0.28) || (ePow > 0 && ePow >= oPow && curProg < 0.28))
    //   2 = Critical:  grMissing || (defLive && (curProg >= 0.28 || (atkIn >= 5 && atkIn >= defIn + 3) || (atkIn >= 3 && defIn < 3)))
    //   Hold hysteresis: Contested holds 4s, Critical holds 6s before stepping down.
    bool defSectorChanged[3] = { false, false, false };
    for (uint8_t t = 1; t <= 2; ++t) {
        auto& td = g_dir.teams[t];
        if (!td.hasDef) {
            td.defGrOk = true;
            td.defUrgent = false;
            td.defAlertLevel = 0;
            td.defUrgReason = 0;
            td.defInCircle = 0;
            td.atkInDefCircle = 0;
            td.defGrRespawn.Reset();
            continue;
        }
        const float eProg = (t == 1) ? td.def.progAllies : td.def.progAxis;
        const float ePow  = (t == 1) ? td.def.powerAllies : td.def.powerAxis;
        const float oPow  = (t == 1) ? td.def.powerAxis : td.def.powerAllies;
        const float curProg = std::isfinite(eProg) ? eProg : 0.0f;
        if (td.def.index != td.lastDefSector) {
            defSectorChanged[t]      = true;
            td.lastDefSector         = td.def.index;
            td.defSectorSince        = now;
            td.defSetupUntil         = now + 25.0f;
            td.prevDefEnemyProg      = curProg;
            td.defUrgentHoldUntil    = 0.0f;
            td.defContestedHoldUntil = 0.0f;
            td.defCriticalHoldUntil  = 0.0f;
            td.defAlertLevel         = 0;
            td.defCalmSince          = now;
            td.disperseUntil         = 0.0f;
            td.hasDisperseStrike     = false;
            td.recentDefDeaths.fill(0.0f);
        }
        td.defGrOk = HasFriendlyGarrisonNear(t, td.def.pos, 4000.0f);
        int32_t defIn = 0, atkIn = 0;
        const uint8_t enemyTeam = static_cast<uint8_t>(3 - t);
        for (const auto& a : actors) {
            if (a.health <= 0.0f) continue;
            const float dDef = Dist2D(a.pos, td.def.pos);
            if (a.team == t && dDef <= 2200.0f) defIn++;
            else if (a.team == enemyTeam && dDef <= 2500.0f) atkIn++;
        }
        td.defInCircle    = defIn;
        td.atkInDefCircle = atkIn;

        const bool canEnemy  = (t == 1) ? td.def.canAllies : td.def.canAxis;
        const bool isOffDef  = g_dir.isOffensive && !td.hasAtk;
        const bool defLive   = td.def.unlocked && (canEnemy || isOffDef);
        const bool grSettled = (now >= 30.0f) && ((now - td.defSectorSince) >= 10.0f);
        const bool grMissing = !td.defGrOk && grSettled &&
                               (isOffDef || (defLive && (curProg > 0.01f || ePow > 0.0f || atkIn > 0)));
        bool grPressured = false;
        for (const auto& gr : g_activeGarrisons) {
            if (gr.team != t || Dist2D(gr.pos, td.def.pos) > 4500.0f) continue;
            for (const auto& a : actors) {
                if (a.health > 0.0f && a.team == enemyTeam && Dist2D(a.pos, gr.pos) <= 2500.0f) {
                    grPressured = true;
                    break;
                }
            }
            if (grPressured) break;
        }

        const bool critCond = grMissing ||
            (defLive && (curProg >= 0.28f ||
                         (atkIn >= 2 && defIn == 0) ||
                         (atkIn >= 5 && atkIn >= defIn + 3) ||
                         (atkIn >= 3 && defIn < 3)));
        const bool contCond = defLive &&
            (atkIn >= 2 || grPressured ||
             (curProg >= 0.03f && curProg < 0.28f) ||
             (ePow > 0.0f && ePow >= oPow && curProg < 0.28f));

        uint8_t rawLevel = 0;
        if (critCond) rawLevel = 2;
        else if (contCond) rawLevel = 1;

        if (rawLevel >= 2) {
            td.defCriticalHoldUntil  = now + 6.0f;
            td.defContestedHoldUntil = now + 4.0f;
        } else if (rawLevel == 1) {
            td.defContestedHoldUntil = now + 4.0f;
        }

        uint8_t nextLevel = rawLevel;
        if (nextLevel < 2 && now < td.defCriticalHoldUntil) {
            nextLevel = 2;
        } else if (nextLevel < 1 && now < td.defContestedHoldUntil) {
            nextLevel = 1;
        }

        const uint8_t reason = (grMissing ? 1u : 0u) |
                               ((curProg >= 0.03f || (ePow > 0.0f && ePow >= oPow)) ? 2u : 0u) |
                               ((atkIn >= 2 || grPressured) ? 4u : 0u);
        const bool nextUrgent = (nextLevel >= 2);
        if (nextLevel != td.defAlertLevel && g_log) {
            g_log("C++ Director: team=%u defAlert=%u->%u (reason=0x%x grOk=%d eProg=%.2f ePow=%.0f/%.0f defIn=%d atkIn=%d sec=%u)",
                static_cast<unsigned>(t), static_cast<unsigned>(td.defAlertLevel), static_cast<unsigned>(nextLevel),
                static_cast<unsigned>(reason), td.defGrOk ? 1 : 0, curProg, ePow, oPow, defIn, atkIn,
                static_cast<unsigned>(td.def.index));
        }
        if (!nextUrgent && td.defUrgent) td.lastDefUrgentEndedAt = now;
        // Req 4a: Evaluate Defender Strongpoint Black-Circle GR Auto-Rebuild BEFORE overwriting prevDefEnemyProg
        {
            const bool wasLostPending = td.defGrRespawn.grLostPending;
            DefGrRespawnInput rIn{};
            rIn.enabled         = g_cfg.enableDefSpGrRespawn;
            rIn.windowSec       = static_cast<float>(std::clamp(g_cfg.defSpGrRespawnSec, 30, 900));
            rIn.defSector       = td.def.index;
            rIn.hasDefSector    = true;
            rIn.defSectorAgeSec = now - td.defSectorSince;
            rIn.hasDefCircleGr  = HasFriendlyGarrisonNear(t, td.def.pos, 4500.0f);
            rIn.defInCircle     = defIn;
            rIn.atkInDefCircle  = atkIn;
            rIn.ownPower        = std::isfinite(oPow) ? oPow : 0.0f;
            rIn.enemyPower      = std::isfinite(ePow) ? ePow : 0.0f;
            rIn.enemyProg       = curProg;
            rIn.prevEnemyProg   = td.prevDefEnemyProg;
            rIn.now             = now;
            const bool fireRebuild = td.defGrRespawn.Step(rIn);
            if (!wasLostPending && td.defGrRespawn.grLostPending && g_log) {
                g_log("[DIR][DEF_GR_RESPAWN] lost team=%u sec=%u window=%.0fs",
                    static_cast<unsigned>(t), static_cast<unsigned>(td.def.index), rIn.windowSec);
            }
            if (fireRebuild) {
                const uint32_t seq = ++g_defGrRespawnReqSeq;
                const bool wrote = WriteDefGrRespawnReqFile(seq, t, td.def.index, td.def.pos);
                if (g_log) {
                    g_log("[DIR][DEF_GR_RESPAWN] trigger seq=%u team=%u sec=%u elapsed=%.0fs defIn=%d atkIn=%d oPow=%.0f ePow=%.0f eProg=%.2f wrote=%d",
                        seq, static_cast<unsigned>(t), static_cast<unsigned>(td.def.index),
                        now - td.defGrRespawn.grLostAt, defIn, atkIn, rIn.ownPower, rIn.enemyPower, curProg,
                        wrote ? 1 : 0);
                }
            }
        }
        td.defAlertLevel    = nextLevel;
        td.defUrgent        = nextUrgent;
        td.defUrgReason     = (nextLevel > 0) ? reason : 0u;
        td.prevDefEnemyProg = curProg;
        if (nextLevel > 0 || atkIn > 0) {
            td.defCalmSince = now;
        } else if (td.defCalmSince <= 0.0f) {
            td.defCalmSince = now;
        }
    }

    // Round 4: All Fog-of-War removed; AI Director has instant global intel on all active enemy GRs.
    (void)world;

    // Group active infantry squads per team
    std::vector<int32_t> teamSquads[3];
    for (const auto& a : actors) {
        if (!a.isBot || (a.team != 1 && a.team != 2)) continue;
        auto& vec = teamSquads[a.team];
        if (std::find(vec.begin(), vec.end(), a.platoonIdx) == vec.end()) {
            vec.push_back(a.platoonIdx);
        }
    }

    for (uint8_t t = 1; t <= 2; ++t) {
        auto& units = teamSquads[t];
        std::sort(units.begin(), units.end());
        const int nSq = static_cast<int>(units.size());
        auto& td = g_dir.teams[t];
        const uint8_t enemyTeam = static_cast<uint8_t>(3 - t);

        // Use the actual line between active points on diagonal fronts.
        float ax = 1.0f, ay = 0.0f, cx = 0.0f, cy = 1.0f;
        bool hasAxis = false;
        auto trySetAxis = [&](float dx, float dy) -> bool {
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len > 100.0f) {
                ax = dx / len; ay = dy / len;
                cx = -ay;      cy = ax;
                hasAxis = true;
                return true;
            }
            return false;
        };
        if (td.hasAtk && td.hasDef && Dist2D(td.atk.pos, td.def.pos) > 100.0f) {
            trySetAxis(td.atk.pos.X - td.def.pos.X, td.atk.pos.Y - td.def.pos.Y);
        } else if (td.hasHQ) {
            trySetAxis(td.oppHQ.X - td.ownHQ.X, td.oppHQ.Y - td.ownHQ.Y);
        }
        if (!hasAxis && td.hasAtk) {
            // Offensive Sector 1 fallback (when td.hasDef==false && td.hasHQ==false, e.g. North-South maps like Kursk):
            //   (a) Initial/friendly garrison centroid -> td.atk.pos
            //   (b) td.atk.pos -> centroid of other enemy sectors (down-map front direction)
            //   (c) Living friendly bots centroid -> td.atk.pos
            float sumX = 0.0f, sumY = 0.0f;
            int cnt = 0;
            if (td.flankGrSector == td.atk.index && td.initAtkGrCount > 0) {
                for (int ig = 0; ig < td.initAtkGrCount; ++ig) {
                    sumX += td.initAtkGrs[static_cast<size_t>(ig)].X;
                    sumY += td.initAtkGrs[static_cast<size_t>(ig)].Y;
                    cnt++;
                }
            }
            if (cnt == 0) {
                for (const auto& gr : g_activeGarrisons) {
                    if (gr.team != t) continue;
                    if (Dist2D(gr.pos, td.atk.pos) > 55000.0f) continue;
                    sumX += gr.pos.X;
                    sumY += gr.pos.Y;
                    cnt++;
                }
            }
            if (cnt > 0) {
                trySetAxis(td.atk.pos.X - (sumX / static_cast<float>(cnt)),
                           td.atk.pos.Y - (sumY / static_cast<float>(cnt)));
            }
            if (!hasAxis) {
                sumX = 0.0f; sumY = 0.0f; cnt = 0;
                for (const auto& s : g_dir.sectors) {
                    if (s.team == enemyTeam && s.index != td.atk.index) {
                        sumX += s.pos.X;
                        sumY += s.pos.Y;
                        cnt++;
                    }
                }
                if (cnt > 0) {
                    trySetAxis((sumX / static_cast<float>(cnt)) - td.atk.pos.X,
                               (sumY / static_cast<float>(cnt)) - td.atk.pos.Y);
                }
            }
            if (!hasAxis) {
                sumX = 0.0f; sumY = 0.0f; cnt = 0;
                for (const auto& a : actors) {
                    if (a.isBot && a.team == t && a.health > 0.0f) {
                        sumX += a.pos.X;
                        sumY += a.pos.Y;
                        cnt++;
                    }
                }
                if (cnt > 0) {
                    trySetAxis(td.atk.pos.X - (sumX / static_cast<float>(cnt)),
                               td.atk.pos.Y - (sumY / static_cast<float>(cnt)));
                }
            }
        }

        int atkQuota = 0;
        if (g_dir.isOffensive) {
            // OFFENSIVE MODE RULE: 100% ALL-IN attack OR 100% ALL-IN defend the single active objective!
            // Never leave any squad behind defending a rear Strongpoint!
            atkQuota = td.hasAtk ? nSq : 0;
        } else if (g_dir.isSkirmish || !td.hasDef || (td.hasAtk && td.atk.team == 0)) {
            atkQuota = td.hasAtk ? nSq : 0;
        } else if (!td.hasAtk) {
            atkQuota = 0;
        } else {
            // Warfare dynamic proportional tactical director (scales smoothly from 5-squad skirmish to 18-squad armies!)
            const float eProg = (t == 1) ? td.def.progAllies : td.def.progAxis;
            const float ePow  = (t == 1) ? td.def.powerAllies : td.def.powerAxis;
            const float oPow  = (t == 1) ? td.def.powerAxis : td.def.powerAllies;
            const bool losing   = (eProg > 0.02f) || (ePow > 0.0f && ePow >= oPow);
            const bool critical = (eProg > 0.24f) || (ePow >= oPow + 3.0f);

            const int minDefKeep = (nSq >= 4) ? 2 : 1;
            const int maxAtkCap  = std::max(1, nSq - minDefKeep);
            auto pctQuota = [&](int pct) -> int {
                return std::clamp((nSq * pct + 50) / 100, 1, maxAtkCap);
            };

            if (critical) {
                atkQuota = std::clamp((nSq * 18 + 50) / 100, 1, std::max(1, nSq - 2));
            } else if (losing) {
                atkQuota = std::clamp((nSq * 35 + 50) / 100, 1, std::max(1, nSq - 2));
            } else if (td.phase == TeamDirector::Phase::Consolidate) {
                const float el = now - td.phaseAt;
                if (el < 18.0f)      atkQuota = pctQuota(20);
                else if (el < 38.0f) atkQuota = pctQuota(40);
                else {
                    td.phase = TeamDirector::Phase::Push;
                    atkQuota = pctQuota(55);
                }
            } else if (td.phase == TeamDirector::Phase::Counter) {
                const float el = now - td.phaseAt;
                if (el < 25.0f) atkQuota = pctQuota(65);
                else {
                    td.phase = TeamDirector::Phase::Push;
                    atkQuota = pctQuota(55);
                }
            } else {
                atkQuota = pctQuota(55);
            }
        }
        td.atkQuota = std::min(nSq, atkQuota);
        int nAtkSq = 0;
        int nDefSq = 0;
        for (int i = 0; i < nSq; ++i) {
            if (td.hasAtk && (i < td.atkQuota || !td.hasDef)) nAtkSq++;
            else if (td.hasDef) nDefSq++;
        }

        // R23 Item 3: Post-Capture Attacker Consolidation Grace (Hold 0..18s Off / 0..16s War -> Stage 18..28s / 16..25s)
        const bool inConsolidateHold  = td.hasAtk && (td.consolidateHoldUntil > 0.0f) &&
                                        (now < td.consolidateHoldUntil) &&
                                        (td.consolidateSector != td.atk.index);
        const bool inConsolidateStage = td.hasAtk && !inConsolidateHold &&
                                        (td.consolidateUntil > 0.0f) &&
                                        (now < td.consolidateUntil) &&
                                        (td.consolidateSector != td.atk.index);

        // Evaluate Attacker Assault Charge (atkCharge) for BOTH Offensive & Warfare modes:
        bool atkSectorChanged = false;
        bool atkLiveForFlank  = false;
        float curOwnProgForFlank  = 0.0f;
        float prevOwnProgForFlank = 0.0f;
        int32_t atkTotalLiving = 0, atkWithin125m = 0, enemyForwardNearAtk = 0;
        if (td.hasAtk && nAtkSq > 0) {
            const float rawOwnProg = (t == 1) ? td.atk.progAxis : td.atk.progAllies;
            const float curOwnProg = std::isfinite(rawOwnProg) ? rawOwnProg : 0.0f;
            if (td.atk.index != td.lastAtkSector) {
                atkSectorChanged      = true;
                td.lastAtkSector      = td.atk.index;
                td.prevAtkOwnProg     = curOwnProg;
                td.atkChargeHoldUntil = 0.0f;
                td.postBombSurgeUntil = 0.0f;
                td.recentAtkDeaths.fill(0.0f);
            }
            prevOwnProgForFlank = td.prevAtkOwnProg;
            curOwnProgForFlank  = curOwnProg;
            int32_t atkIn = 0, defIn = 0, atkStaged = 0;
            for (const auto& a : actors) {
                if (a.health <= 0.0f) continue;
                const float dAtk = Dist2D(a.pos, td.atk.pos);
                if (a.team == t) {
                    if (a.isBot) {
                        atkTotalLiving++;
                        if (dAtk <= 12500.0f) atkWithin125m++;
                    }
                    if (dAtk <= 2200.0f) atkIn++;
                    else if (dAtk <= 11000.0f) atkStaged++;
                } else if (a.team == enemyTeam) {
                    if (dAtk <= 2500.0f) defIn++;
                    else if (dAtk >= 3500.0f && dAtk <= 12500.0f) enemyForwardNearAtk++;
                }
            }
            td.atkInAtkCircle = atkIn;
            td.defInAtkCircle = defIn;
            td.atkStagedNear  = atkStaged;

            const bool canMe = (t == 1) ? td.atk.canAxis : td.atk.canAllies;
            const bool atkLive = td.atk.unlocked && (canMe || td.atk.team == 0);
            atkLiveForFlank = atkLive;
            if (inConsolidateHold || inConsolidateStage) {
                // Suppress atkCharge during post-capture consolidation hold & staging so attackers regroup cleanly
                // and defenders get a 25-28s reaction window before the next full assault hits!
                td.atkChargeHoldUntil = 0.0f;
                td.atkChargeReason    = 0u;
                if (td.atkCharge && g_log) {
                    g_log("C++ Director: team=%u atkCharge=0 (%s sec=%u)",
                          static_cast<unsigned>(t),
                          inConsolidateHold ? "consolidateHold" : "consolidateStage",
                          static_cast<unsigned>(td.atk.index));
                }
                td.atkCharge      = false;
                td.prevAtkOwnProg = curOwnProg;
            } else {
                const int32_t minInCircle = g_dir.isOffensive ? 8 : 6;
                const bool fewInCircle = atkLive && (now >= 12.0f) && (atkIn < minInCircle);
                const bool outnumbered = atkLive && (defIn > 0 && defIn >= atkIn);
                const bool capStalled  = atkLive && (now >= 15.0f) && (curOwnProg <= td.prevAtkOwnProg + 0.001f) && (atkStaged > 0);
                const uint8_t reason = (fewInCircle ? 1u : 0u) | (outnumbered ? 2u : 0u) | (capStalled ? 4u : 0u);
                if (reason != 0u) {
                    td.atkChargeHoldUntil = now + 5.0f;
                    td.atkChargeReason    = reason;
                }
                const bool nextCharge = (reason != 0u) || (now < td.atkChargeHoldUntil);
                if (!nextCharge) td.atkChargeReason = 0u;
                if (nextCharge != td.atkCharge && g_log) {
                    g_log("C++ Director: team=%u atkCharge=%d (reason=0x%x ownProg=%.2f atkIn=%d defIn=%d staged=%d sec=%u)",
                        static_cast<unsigned>(t), nextCharge ? 1 : 0, static_cast<unsigned>(td.atkChargeReason),
                        curOwnProg, atkIn, defIn, atkStaged, static_cast<unsigned>(td.atk.index));
                }
                td.atkCharge      = nextCharge;
                td.prevAtkOwnProg = curOwnProg;
            }
        } else {
            if (td.atkCharge && g_log) {
                g_log("C++ Director: team=%u atkCharge=0 (noAtk)", static_cast<unsigned>(t));
            }
            td.atkCharge      = false;
            td.atkChargeReason= 0;
            td.atkInAtkCircle = 0;
            td.defInAtkCircle = 0;
            td.atkStagedNear  = 0;
        }

        // Layer 3: Decay per-lane blocked-path pressure over ~20s & probe NavMesh lane connectivity
        if (td.hasAtk) {
            if (td.laneCheckSector != td.atk.index) {
                td.laneCheckSector = td.atk.index;
                for (int k = 0; k < 3; ++k) {
                    td.laneBlockPressure[k] = 0.0f;
                    td.laneConnected[k]     = true;
                }
                for (int32_t uIdx : units) {
                    auto& sq = g_dir.squads[SquadKey(t, uIdx)];
                    sq.order.forcedLane      = 99;
                    sq.order.forcedLaneUntil = 0.0f;
                    sq.laneBlockTimes.fill(0.0f);
                }
            }
            const float decayDt = (td.lastLaneDecayAt < 0.0f) ? 1.0f : std::clamp(now - td.lastLaneDecayAt, 0.0f, 3.0f);
            td.lastLaneDecayAt = now;
            for (int k = 0; k < 3; ++k) {
                td.laneBlockPressure[k] = std::max(0.0f, td.laneBlockPressure[k] * std::exp(-decayDt / 14.0f) - 0.04f * decayDt);
            }

            HLLNav::Vec3 goalNav{};
            const bool goalOnNav = HLLNav::ProjectToNavMesh({ td.atk.pos.X, td.atk.pos.Y, td.atk.pos.Z }, 1000.0f, 1600.0f, goalNav);
            static constexpr float kProbeDepths[3] = { 4200.0f, 6800.0f, 9600.0f };
            for (int k = 0; k < 3; ++k) {
                const int laneVal = k - 1; // -1, 0, +1
                const float latDist = static_cast<float>(laneVal) * (g_dir.isOffensive ? 5800.0f : 6800.0f);
                if (!goalOnNav) {
                    td.laneConnected[k] = true;
                    continue;
                }
                int projHits = 0;
                bool anyConn = false;
                for (float pDepth : kProbeDepths) {
                    const HLLNav::Vec3 stageRaw{
                        td.atk.pos.X - ax * pDepth + cx * latDist,
                        td.atk.pos.Y - ay * pDepth + cy * latDist,
                        td.atk.pos.Z
                    };
                    HLLNav::Vec3 stageNav{};
                    if (HLLNav::ProjectToNavMesh(stageRaw, 1200.0f, 3600.0f, stageNav)) {
                        projHits++;
                        if (HLLNav::HasConnectedPath(stageNav, goalNav, true)) {
                            anyConn = true;
                            break;
                        }
                    }
                }
                td.laneConnected[k] = (projHits == 0) ? true : anyConn;
            }
        }

        // Item 9 + R23 Item 4 + Infiltration Flank GRs (supports dual Left/Right flank GRs in Offensive & Warfare!)
        bool    hasLateralAtkGr   = false;
        FVector lateralAtkGrPos{};
        td.hasFlankGrSide[0] = false;
        td.hasFlankGrSide[1] = false;
        if (td.hasAtk) {
            const float effThresh      = GetEffectiveFlankGrThresholdSec();
            const float retryCd        = std::clamp(effThresh * 0.5f, 30.0f, 180.0f);
            const float initSnapWindow = std::min(12.0f, effThresh * 0.4f);

            if (td.flankGrSector != 255 && td.flankGrSector != td.atk.index) {
                ClearFlankGrReqFile();
                td.flankGrSector       = 255;
                td.atkStalemateSec     = 0.0f;
                td.hadActiveFlankGr    = false;
                td.flankGrReqIssuedSec = false;
                td.initAtkGrCount      = 0;
                td.infilHoldSec[0]     = 0.0f;
                td.infilHoldSec[1]     = 0.0f;
                td.infilSideCooldownUntil[0] = 0.0f;
                td.infilSideCooldownUntil[1] = 0.0f;
            }
            if (td.flankGrSector != td.atk.index) {
                td.flankGrSector         = td.atk.index;
                td.flankGrSectorSince    = now;
                td.atkStalemateSec       = 0.0f;
                td.atkStalemateBaseProg  = curOwnProgForFlank;
                td.atkStalemateLastAt    = now;
                td.atkStalemateThreshSec = effThresh;
                td.flankGrRetryUntil     = 0.0f;
                td.hadActiveFlankGr      = false;
                td.flankGrReqIssuedSec   = false;
                td.initAtkGrCount        = 0;
                td.infilHoldSec[0]       = 0.0f;
                td.infilHoldSec[1]       = 0.0f;
                td.infilSideCooldownUntil[0] = 0.0f;
                td.infilSideCooldownUntil[1] = 0.0f;
            } else {
                // Keep live threshold synced every 1Hz tick so in-match trainer updates take effect immediately!
                td.atkStalemateThreshSec = effThresh;
            }

            // Snapshot initial frontal SystemGRs (atk1/atk2/atk3) spawned during the first ~12s of a sector
            // so diagonal-sector frontal GRs can NEVER falsely block [DIR][FLANK_GR]!
            if (!td.flankGrReqIssuedSec && (now - td.flankGrSectorSince) <= initSnapWindow) {
                for (const auto& gr : g_activeGarrisons) {
                    if (gr.team != t || Dist2D(gr.pos, td.atk.pos) > 35000.0f) continue;
                    bool already = false;
                    for (int ig = 0; ig < td.initAtkGrCount; ++ig) {
                        if (Dist2D(td.initAtkGrs[static_cast<size_t>(ig)], gr.pos) < 1500.0f) {
                            already = true;
                            break;
                        }
                    }
                    if (!already && td.initAtkGrCount < static_cast<int>(td.initAtkGrs.size())) {
                        td.initAtkGrs[static_cast<size_t>(td.initAtkGrCount++)] = gr.pos;
                    }
                }
            }

            auto isInitialSectorGr = [&](const FVector& grPos) -> bool {
                for (int ig = 0; ig < td.initAtkGrCount; ++ig) {
                    if (Dist2D(td.initAtkGrs[static_cast<size_t>(ig)], grPos) < 2000.0f) {
                        return true;
                    }
                }
                return false;
            };

            bool hasActiveFlankGr = false;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != t) continue;
                const float dGoal = Dist2D(gr.pos, td.atk.pos);
                // Detect lateral red-zone / flank GRs (115..235m laterally off strongpoint)
                if (dGoal < 11500.0f || dGoal > 24500.0f) continue;
                const float along     = (gr.pos.X - td.atk.pos.X) * ax + (gr.pos.Y - td.atk.pos.Y) * ay;
                const float across    = (gr.pos.X - td.atk.pos.X) * cx + (gr.pos.Y - td.atk.pos.Y) * cy;
                const float absAcross = std::fabs(across);
                if (absAcross < 11000.0f || absAcross > 23500.0f) continue;
                if (along < -9500.0f || along > 11000.0f) continue;
                if (std::fabs(along) > absAcross * 0.80f) continue;
                if (isInitialSectorGr(gr.pos)) continue;

                hasActiveFlankGr = true;
                const int sIdx = (across < 0.0f) ? 0 : 1;
                td.hasFlankGrSide[sIdx] = true;
                td.flankGrSidePos[sIdx] = gr.pos;
                if (absAcross >= 11500.0f && absAcross <= 23500.0f && !hasLateralAtkGr) {
                    hasLateralAtkGr  = true;
                    lateralAtkGrPos  = gr.pos;
                }
            }

            if (g_dir.isOffensive && g_cfg.enableOffFlankGR && nAtkSq > 0) {
                const float stDt = (td.atkStalemateLastAt < 0.0f) ? 1.0f : std::clamp(now - td.atkStalemateLastAt, 0.0f, 3.0f);
                td.atkStalemateLastAt = now;

                if (curOwnProgForFlank >= td.atkStalemateBaseProg + 0.04f) {
                    td.atkStalemateSec      = 0.0f;
                    td.atkStalemateBaseProg = curOwnProgForFlank;
                } else {
                    td.atkStalemateBaseProg = std::min(td.atkStalemateBaseProg, curOwnProgForFlank);
                }

                const bool progStalled  = (curOwnProgForFlank <= prevOwnProgForFlank + 0.005f);
                const bool matchRunning = (g_dir.matchActiveAt >= 0.0f) || (atkTotalLiving > 0);
                const bool skipConHold  = inConsolidateHold && (g_cfg.flankGrTestDelaySec <= 0);
                if (atkLiveForFlank && matchRunning && progStalled && !skipConHold && td.atkInAtkCircle < 3) {
                    td.atkStalemateSec += stDt;
                }

                // If an active flank GR was just dismantled, apply retry cooldown before issuing a new request
                if (td.hadActiveFlankGr && !hasActiveFlankGr) {
                    td.flankGrRetryUntil = std::max(td.flankGrRetryUntil, now + retryCd);
                }
                td.hadActiveFlankGr = hasActiveFlankGr;

                if (td.atkStalemateSec >= effThresh && !hasActiveFlankGr && now >= td.flankGrRetryUntil) {
                    // Pick the weaker flank side (-1 left or +1 right) using laneBlockPressure & enemy density
                    float leftRes  = td.laneBlockPressure[0] * 2.5f + (td.laneConnected[0] ? 0.0f : 6.0f);
                    float rightRes = td.laneBlockPressure[2] * 2.5f + (td.laneConnected[2] ? 0.0f : 6.0f);
                    for (const auto& e : actors) {
                        if (e.team != enemyTeam || e.health <= 0.0f) continue;
                        if (Dist2D(e.pos, td.atk.pos) > 26000.0f) continue;
                        const float across = (e.pos.X - td.atk.pos.X) * cx + (e.pos.Y - td.atk.pos.Y) * cy;
                        if (across < -3000.0f)      leftRes  += 1.0f;
                        else if (across > 3000.0f)  rightRes += 1.0f;
                    }
                    for (const auto& gr : g_activeGarrisons) {
                        if (gr.team != enemyTeam) continue;
                        if (Dist2D(gr.pos, td.atk.pos) > 26000.0f) continue;
                        const float across = (gr.pos.X - td.atk.pos.X) * cx + (gr.pos.Y - td.atk.pos.Y) * cy;
                        if (across < -3000.0f)      leftRes  += 3.0f;
                        else if (across > 3000.0f)  rightRes += 3.0f;
                    }
                    const int chosenFlankSign = (leftRes < rightRes - 0.5f) ? -1
                                              : ((rightRes < leftRes - 0.5f) ? 1
                                              : ((td.lastFlankGrSign != 0) ? -td.lastFlankGrSign
                                              : ((Rand01() < 0.5f) ? -1 : 1)));

                    const uint32_t seq = ++g_flankGrReqSeq;
                    const bool wrote = WriteFlankGrReqFile(seq, t, td.atk.index, chosenFlankSign,
                                                           td.atk.pos, ax, ay);
                    td.flankGrReqIssuedSec = true;
                    td.lastFlankGrSign     = chosenFlankSign;
                    td.flankGrRetryUntil   = now + retryCd;
                    if (g_log) {
                        g_log("[DIR][FLANK_GR] req seq=%u team=%u sec=%u flank=%d stalemate=%.0fs/%.0fs atkIn=%d leftRes=%.1f rightRes=%.1f goal=(%.0f,%.0f,%.0f) app=(%.3f,%.3f) wrote=%d",
                              seq, static_cast<unsigned>(t), static_cast<unsigned>(td.atk.index),
                              chosenFlankSign, td.atkStalemateSec, effThresh, td.atkInAtkCircle,
                              leftRes, rightRes, td.atk.pos.X, td.atk.pos.Y, td.atk.pos.Z,
                              ax, ay, wrote ? 1 : 0);
                    }
                }
            }
        } else if (td.flankGrSector != 255) {
            ClearFlankGrReqFile();
            td.flankGrSector       = 255;
            td.atkStalemateSec     = 0.0f;
            td.hadActiveFlankGr    = false;
            td.flankGrReqIssuedSec = false;
            td.initAtkGrCount      = 0;
        }

        // 3-lane tactical distribution (Center=0, Left=-1, Right=+1) with wide flank dispersion.
        std::vector<int> lanes(td.atkQuota, 0);
        static constexpr int kThreeLanes[3] = { 0, -1, 1 };
        if (g_dir.isOffensive) {
            for (int i = 0; i < td.atkQuota; ++i) {
                lanes[i] = kThreeLanes[i % 3];
            }
        } else {
            int laneCounts[3] = { 0, 0, 0 }; // idx: 0->lane -1, 1->lane 0, 2->lane +1
            for (int i = 0; i < td.atkQuota; ++i) {
                if (i == 0) {
                    lanes[i] = 0;
                    laneCounts[1]++;
                    continue;
                }
                const auto& prev = g_dir.squads[SquadKey(t, units[i])].order;
                if (prev.hasGoal && prev.sectorIndex == td.atk.index &&
                    prev.lane >= -1 && prev.lane <= 1 &&
                    laneCounts[prev.lane + 1] <= (i / 3)) {
                    lanes[i] = prev.lane;
                    laneCounts[prev.lane + 1]++;
                } else {
                    int bestLane = kThreeLanes[i % 3];
                    int bestCnt  = laneCounts[bestLane + 1];
                    for (int cand : kThreeLanes) {
                        if (laneCounts[cand + 1] < bestCnt) {
                            bestCnt = laneCounts[cand + 1];
                            bestLane = cand;
                        }
                    }
                    lanes[i] = bestLane;
                    laneCounts[bestLane + 1]++;
                }
            }
        }

        // Layer 3: Squad lane-connectivity self-healing (hardened against conn=0/0/0 storm & mass convergence!)
        if (td.hasAtk && td.atkQuota > 0) {
            const bool anyLaneConnected = td.laneConnected[0] || td.laneConnected[1] || td.laneConnected[2];
            int assignedPerLane[3] = { 0, 0, 0 };
            for (int i = 0; i < td.atkQuota; ++i) {
                const auto& prev = g_dir.squads[SquadKey(t, units[i])].order;
                if (prev.hasGoal && prev.sectorIndex == td.atk.index &&
                    now < prev.forcedLaneUntil && prev.forcedLane >= -1 && prev.forcedLane <= 1) {
                    const int fIdx = prev.forcedLane + 1;
                    // Preserve active forcedLane regardless of momentary tile-connectivity flicker unless blocked!
                    if (td.laneBlockPressure[fIdx] < 4.5f) {
                        lanes[i] = prev.forcedLane;
                    }
                }
                assignedPerLane[lanes[i] + 1]++;
            }

            // Skip laneHeal completely when conn=0/0/0 (goal tile unbuilt/island artifact) so squads stay spread across 3 lanes!
            if (anyLaneConnected) {
                const int maxPerLane = std::max(2, (td.atkQuota * 45 + 99) / 100);
                int rotatedThisTick = 0;

                auto pickHealthyLane = [&](int excludeLane) -> int {
                    int bestLane = excludeLane;
                    float bestScore = -1e30f;
                    for (int cand : kThreeLanes) {
                        if (cand == excludeLane) continue;
                        const int cIdx = cand + 1;
                        if (assignedPerLane[cIdx] >= maxPerLane) continue;
                        const float press = td.laneBlockPressure[cIdx];
                        const bool  conn  = td.laneConnected[cIdx];
                        if (!conn && press >= 3.0f) continue;
                        const float sc = (conn ? 500.0f : -200.0f) - press * 85.0f - static_cast<float>(assignedPerLane[cIdx]) * 55.0f;
                        if (sc > bestScore) {
                            bestScore = sc;
                            bestLane  = cand;
                        }
                    }
                    return bestLane;
                };

                for (int i = 0; i < td.atkQuota && rotatedThisTick < 2; ++i) {
                    auto& sq = g_dir.squads[SquadKey(t, units[i])];
                    auto& ord = sq.order;
                    if (now < ord.forcedLaneUntil) continue; // respect active cooldown before rotating again
                    const int curLane = lanes[i];
                    const int curIdx  = curLane + 1;
                    const int sqBlocks = CountRecentSquadLaneBlocks(sq, now, 15.0f);
                    const float lanePress = td.laneBlockPressure[curIdx];
                    const bool laneDisconn = !td.laneConnected[curIdx];

                    const bool needRotate =
                        (sqBlocks >= 4) ||
                        (lanePress >= 4.5f && sqBlocks >= 2) ||
                        (laneDisconn && (sqBlocks >= 2 || lanePress >= 2.5f));

                    if (needRotate) {
                        const int altLane = pickHealthyLane(curLane);
                        if (altLane != curLane) {
                            const int altIdx = altLane + 1;
                            const bool altHealthy = (td.laneConnected[altIdx] && td.laneBlockPressure[altIdx] < 3.5f) ||
                                                    (td.laneBlockPressure[altIdx] + 2.0f < lanePress) ||
                                                    (laneDisconn && td.laneConnected[altIdx]);
                            if (altHealthy) {
                                assignedPerLane[curIdx] = std::max(0, assignedPerLane[curIdx] - 1);
                                assignedPerLane[altIdx]++;
                                lanes[i]            = altLane;
                                ord.forcedLane      = altLane;
                                ord.forcedLaneUntil = now + 35.0f;
                                sq.laneBlockTimes.fill(0.0f);
                                rotatedThisTick++;
                                if (g_log) {
                                    g_log("Director laneHeal: team=%u squad=%d sector=%u lane %d -> %d (sqBlk=%d press=%.1f/%.1f/%.1f conn=%d/%d/%d)",
                                        static_cast<unsigned>(t), units[i], static_cast<unsigned>(td.atk.index),
                                        curLane, altLane, sqBlocks,
                                        td.laneBlockPressure[0], td.laneBlockPressure[1], td.laneBlockPressure[2],
                                        td.laneConnected[0] ? 1 : 0, td.laneConnected[1] ? 1 : 0, td.laneConnected[2] ? 1 : 0);
                                }
                            }
                        }
                    }
                }
            }
        }

        // Active lateral attacking garrisons (Left & Right Red-Zone / Flank GRs 115..235m off strongpoint):
        // Allow squads spawning/operating near either flank GR to push inward cleanly from that flank!
        std::vector<bool> isFlankGrSquad(static_cast<size_t>(std::max(0, td.atkQuota)), false);
        if ((td.hasFlankGrSide[0] || td.hasFlankGrSide[1]) && td.hasAtk && td.atkQuota > 0) {
            for (int i = 0; i < td.atkQuota; ++i) {
                const auto& sq = g_dir.squads[SquadKey(t, units[i])];
                if (!sq.leaderAlive) continue;
                const float ldrAlong  = (sq.leaderPos.X - td.atk.pos.X) * ax + (sq.leaderPos.Y - td.atk.pos.Y) * ay;
                const float ldrAcross = (sq.leaderPos.X - td.atk.pos.X) * cx + (sq.leaderPos.Y - td.atk.pos.Y) * cy;
                for (int sIdx = 0; sIdx < 2; ++sIdx) {
                    if (!td.hasFlankGrSide[sIdx]) continue;
                    const int sideSign = (sIdx == 0) ? -1 : 1;
                    const float dGr = Dist2D(sq.leaderPos, td.flankGrSidePos[sIdx]);
                    const bool nearSideGr = (dGr <= 9500.0f) ||
                        (ldrAcross * static_cast<float>(sideSign) >= 10000.0f && ldrAlong >= -14000.0f);
                    if (nearSideGr) {
                        lanes[i] = sideSign;
                        isFlankGrSquad[static_cast<size_t>(i)] = true;
                        break;
                    }
                }
            }
        }

        // Compute Smoothed Real-Time Enemy Approach Direction (td.smoothAppX, td.smoothAppY):
        //   0.40 active enemy garrisons + 0.35 enemy infantry clusters + 0.15 recent squad combat contact + 0.10 sector/HQ axis
        //   Exponentially smoothed (alpha=0.25f at 1Hz); reset instantly on sector flip!
        InfantryCluster eClusters[16]{};
        const int nEnemyCl = g_spatialGrid.ExtractClusters(enemyTeam, eClusters, 16);
        {
            const FVector refPos = td.hasDef ? td.def.pos : td.atk.pos;
            const uint8_t refSector = td.hasDef ? td.def.index : (td.hasAtk ? td.atk.index : 255);
            float blendX = 0.0f, blendY = 0.0f, totalW = 0.0f;

            // 1. Active enemy garrisons (0.40 — global AI Director intel, zero Fog-of-War)
            float gx = 0.0f, gy = 0.0f, gw = 0.0f;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != enemyTeam) continue;
                const float dx = gr.pos.X - refPos.X;
                const float dy = gr.pos.Y - refPos.Y;
                const float d  = std::hypot(dx, dy);
                if (d > 500.0f && d < 65000.0f) {
                    const float w = 1.0f / (1.0f + d * 0.00005f);
                    gx += (dx / d) * w;
                    gy += (dy / d) * w;
                    gw += w;
                }
            }
            if (gw > 0.0f) {
                const float gl = std::hypot(gx, gy);
                if (gl > 0.01f) {
                    blendX += (gx / gl) * 0.40f;
                    blendY += (gy / gl) * 0.40f;
                    totalW += 0.40f;
                }
            }

            // 2. Enemy infantry clusters (0.35)
            if (nEnemyCl > 0) {
                float cxSum = 0.0f, cySum = 0.0f, cwSum = 0.0f;
                for (int ci = 0; ci < nEnemyCl; ++ci) {
                    const float dx = eClusters[ci].x - refPos.X;
                    const float dy = eClusters[ci].y - refPos.Y;
                    const float d  = std::hypot(dx, dy);
                    if (d < 500.0f || d > 55000.0f) continue;
                    const float w = static_cast<float>(std::max(1, eClusters[ci].count)) / (1.0f + d * 0.00005f);
                    cxSum += (dx / d) * w;
                    cySum += (dy / d) * w;
                    cwSum += w;
                }
                if (cwSum > 0.0f) {
                    const float cl = std::hypot(cxSum, cySum);
                    if (cl > 0.01f) {
                        blendX += (cxSum / cl) * 0.35f;
                        blendY += (cySum / cl) * 0.35f;
                        totalW += 0.35f;
                    }
                }
            }

            // 3. Recent squad combat contact centroid (0.15)
            float kx = 0.0f, ky = 0.0f, kw = 0.0f;
            for (int32_t uIdx : units) {
                auto itSq = g_dir.squads.find(SquadKey(t, uIdx));
                if (itSq == g_dir.squads.end()) continue;
                const auto& sq = itSq->second;
                if (!sq.leaderAlive || (now - sq.lastContactAt) > 20.0f) continue;
                const float dx = sq.lastContactPos.X - refPos.X;
                const float dy = sq.lastContactPos.Y - refPos.Y;
                const float d  = std::hypot(dx, dy);
                if (d > 500.0f && d < 35000.0f) {
                    const float rec = std::clamp(1.0f - (now - sq.lastContactAt) / 20.0f, 0.2f, 1.0f);
                    kx += (dx / d) * rec;
                    ky += (dy / d) * rec;
                    kw += rec;
                }
            }
            if (kw > 0.0f) {
                const float kl = std::hypot(kx, ky);
                if (kl > 0.01f) {
                    blendX += (kx / kl) * 0.15f;
                    blendY += (ky / kl) * 0.15f;
                    totalW += 0.15f;
                }
            }

            // 4. Strongpoint -> enemy HQ / next enemy sector vector (0.10)
            float sx = 0.0f, sy = 0.0f;
            if (td.hasAtk && td.hasDef && Dist2D(td.atk.pos, td.def.pos) > 500.0f) {
                sx = td.atk.pos.X - refPos.X;
                sy = td.atk.pos.Y - refPos.Y;
            } else if (td.hasHQ) {
                sx = td.oppHQ.X - refPos.X;
                sy = td.oppHQ.Y - refPos.Y;
            }
            const float sl = std::hypot(sx, sy);
            if (sl > 500.0f) {
                blendX += (sx / sl) * 0.10f;
                blendY += (sy / sl) * 0.10f;
                totalW += 0.10f;
            }

            float rawDirX = ax, rawDirY = ay;
            if (totalW > 0.01f) {
                const float bl = std::hypot(blendX, blendY);
                if (bl > 0.01f) {
                    rawDirX = blendX / bl;
                    rawDirY = blendY / bl;
                }
            }
            if (!td.hasSmoothApp || td.smoothAppSector != refSector) {
                td.smoothAppX      = rawDirX;
                td.smoothAppY      = rawDirY;
                td.hasSmoothApp    = true;
                td.smoothAppSector = refSector;
            } else {
                constexpr float kAlpha = 0.25f;
                const float smX = td.smoothAppX * (1.0f - kAlpha) + rawDirX * kAlpha;
                const float smY = td.smoothAppY * (1.0f - kAlpha) + rawDirY * kAlpha;
                const float smL = std::hypot(smX, smY);
                if (smL > 0.01f) {
                    td.smoothAppX = smX / smL;
                    td.smoothAppY = smY / smL;
                } else {
                    td.smoothAppX = rawDirX;
                    td.smoothAppY = rawDirY;
                }
            }
            td.enemyApproachPos    = { refPos.X + td.smoothAppX * 25000.0f, refPos.Y + td.smoothAppY * 25000.0f, refPos.Z };
            td.enemyApproachYawDeg = std::atan2(td.smoothAppY, td.smoothAppX) * kRadDeg;
        }

        // Query live friendly armor once per 1Hz tick for ArmorSpearhead (<=165m atk) & ArmorAnchorDefense (35..200m def)
        HLLTank::FriendlyTankInfo fTanks[8]{};
        const int nFTanks = HLLTank::QueryFriendlyArmorState(t, fTanks, 8);
        td.hasEscortTank = false;
        bool escortTankMoving = false;
        if (td.hasAtk && nFTanks > 0) {
            float bestD = 16501.0f;
            for (int ti = 0; ti < nFTanks; ++ti) {
                const auto& tk = fTanks[ti];
                if (!tk.isCombatReady || !tk.hasMainCannon || tk.stallSec >= 14.0f) continue;
                const FVector tp{ tk.pos[0], tk.pos[1], tk.pos[2] };
                const float d = Dist2D(tp, td.atk.pos);
                if (d <= 16500.0f && d < bestD) {
                    bestD               = d;
                    td.hasEscortTank    = true;
                    td.escortTankPos    = tp;
                    td.escortTankYawDeg = tk.hullYawDeg;
                    escortTankMoving    = (tk.crewState == 0 /*Transit*/ && std::fabs(tk.fwdSpeedCms) > 40.0f);
                }
            }
        }
        td.hasDefTank = false;
        if (td.hasDef && nFTanks > 0) {
            float bestD = 20001.0f;
            for (int ti = 0; ti < nFTanks; ++ti) {
                const auto& tk = fTanks[ti];
                if (!tk.isCombatReady || !tk.hasMainCannon || tk.stallSec >= 16.0f) continue;
                const FVector tp{ tk.pos[0], tk.pos[1], tk.pos[2] };
                const float d = Dist2D(tp, td.def.pos);
                // Require defending tank to be outside the 35m black circle so DefTankScreen never pulls infantry into the circle!
                if (d >= 3500.0f && d <= 20000.0f && d < bestD) {
                    bestD            = d;
                    td.hasDefTank    = true;
                    td.defTankPos    = tp;
                    td.defTankYawDeg = tk.hullYawDeg;
                }
            }
        }

        // AirStrike Synchronization:
        //   A. Own team active BombingRun(1) / ArtilleryBarrage(2) near atk.pos (<=120m):
        //      - During [orderedAt, impactEndAt - 2.5s]: hold outside blast corridor (holdForFriendlyBomb)
        //      - At impactEndAt - 2.5s..impactEndAt + 28s: trigger synchronized MassedWave::Surge!
        //   B. Enemy live post-impact strike near def.pos (<=130m) ONLY when now >= impactStartAt - 1.5s && now <= impactEndAt + 4s
        //      OR >= 5 friendly deaths near def.pos within 8s -> DispersedElastic!
        bool hasOwnBombHold = false;
        AirStrikeNotice ownBombNotice{};
        bool triggerPostBombSurge = false;
        bool enemyStrikeLive = false;
        AirStrikeNotice liveEnemyStrike{};
        for (const auto& n : g_dir.airStrikes) {
            if (n.team != 1 && n.team != 2) continue;
            if (td.hasAtk && n.team == t && (n.strikeKind == 1 || n.strikeKind == 2)) {
                const float dAtk = Dist2D(FVector{ n.centerX, n.centerY, td.atk.pos.Z }, td.atk.pos);
                if (dAtk <= 12000.0f) {
                    if (now >= n.orderedAt && now < n.impactEndAt - 2.5f) {
                        hasOwnBombHold = true;
                        ownBombNotice  = n;
                    } else if (now >= n.impactEndAt - 2.5f && now <= n.impactEndAt + 28.0f) {
                        if (td.postBombSurgeUntil < n.impactEndAt + 27.0f) {
                            td.postBombSurgeUntil = n.impactEndAt + 28.0f;
                            triggerPostBombSurge  = true;
                        }
                    }
                }
            }
            if (td.hasDef && n.team == enemyTeam) {
                const float dDef = Dist2D(FVector{ n.centerX, n.centerY, td.def.pos.Z }, td.def.pos);
                if (dDef <= 13000.0f && now >= n.impactStartAt - 1.5f && now <= n.impactEndAt + 4.0f) {
                    enemyStrikeLive = true;
                    liveEnemyStrike = n;
                }
            }
        }

        const AtkPlaybook prevLoggedAtkPb    = td.atkPlaybook;
        const TeamDirector::WavePhase prevWp = td.wavePhase;
        const DefPlaybook prevLoggedDefPb    = td.defPlaybook;

        // Attacker 4-Playbook Selector
        if (td.hasAtk && nAtkSq > 0) {
            if (inConsolidateHold) {
                if (td.atkPlaybook != AtkPlaybook::MassedWave) td.prevAtkPlaybook = td.atkPlaybook;
                td.atkPlaybook         = AtkPlaybook::MassedWave;
                td.atkPlaybookSince    = now;
                td.atkPlaybookMinUntil = td.consolidateUntil + 32.0f;
                td.wavePhase           = TeamDirector::WavePhase::Gather;
                td.wavePhaseSince      = now;
            } else if (inConsolidateStage) {
                if (td.atkPlaybook != AtkPlaybook::MassedWave) td.prevAtkPlaybook = td.atkPlaybook;
                td.atkPlaybook         = AtkPlaybook::MassedWave;
                td.atkPlaybookMinUntil = std::max(td.atkPlaybookMinUntil, td.consolidateUntil + 32.0f);
                td.wavePhase           = TeamDirector::WavePhase::Gather;
            } else if (triggerPostBombSurge) {
                if (td.atkPlaybook != AtkPlaybook::MassedWave) td.prevAtkPlaybook = td.atkPlaybook;
                td.atkPlaybook         = AtkPlaybook::MassedWave;
                td.atkPlaybookSince    = now;
                td.atkPlaybookMinUntil = td.postBombSurgeUntil;
                td.wavePhase           = TeamDirector::WavePhase::Surge;
                td.wavePhaseSince      = now;
                if (g_log) {
                    g_log("Director airSync: team=%u post-bomb SURGE triggered!", static_cast<unsigned>(t));
                }
            } else if (now < td.postBombSurgeUntil) {
                td.atkPlaybook = AtkPlaybook::MassedWave;
                td.wavePhase   = TeamDirector::WavePhase::Surge;
            } else {
                const bool armorLost = (td.atkPlaybook == AtkPlaybook::ArmorSpearhead && !td.hasEscortTank);
                const bool surgeDone = (td.atkPlaybook == AtkPlaybook::MassedWave &&
                                        td.wavePhase == TeamDirector::WavePhase::Surge &&
                                        (now - td.wavePhaseSince) >= 32.0f);
                const bool needAtkSelect = atkSectorChanged ||
                                           (td.atkPlaybookMinUntil <= 0.0f) ||
                                           (now >= td.atkPlaybookMinUntil) ||
                                           armorLost ||
                                           surgeDone ||
                                           (hasOwnBombHold && td.atkPlaybook != AtkPlaybook::MassedWave);
                if (needAtkSelect) {
                    const int recentAtkCas = CountRecentTimestamps(td.recentAtkDeaths, now, 16.0f);
                    const bool dispersed   = (atkTotalLiving > 0) &&
                        (static_cast<float>(atkWithin125m) < 0.55f * static_cast<float>(atkTotalLiving));
                    const bool stalled     = (td.pressureSec >= 12.0f) || ((td.atkChargeReason & 4u) != 0u);
                    const bool mainBlocked = (!td.laneConnected[1]) || (td.laneBlockPressure[1] >= 2.5f);

                    // Offensive 4-phase assault rhythm bonuses:
                    //   Phase 1 (ReconInfil): first 22s on fresh sector without flank GR -> probe wings/flanks
                    //   Phase 2 (PrepFire):   dense defense or stalled -> armor spearhead & fire-and-maneuver
                    //   Phase 3 (FullSurge):  active flank GR or gathered troops -> coordinated multi-lane surge
                    //   (Phase 4 Consolidate handled explicitly above!)
                    const float offSectorAge = (g_dir.isOffensive && td.flankGrSector == td.atk.index && td.flankGrSectorSince > 0.0f)
                        ? std::max(0.0f, now - td.flankGrSectorSince) : 999.0f;
                    const bool hasAnyFlankGr = td.hasFlankGrSide[0] || td.hasFlankGrSide[1] || td.hadActiveFlankGr;
                    const bool offPhaseRecon = g_dir.isOffensive && offSectorAge < 22.0f && !hasAnyFlankGr;
                    const bool offPhasePrep  = g_dir.isOffensive && !offPhaseRecon && (enemyForwardNearAtk >= 6 || stalled);
                    const bool offPhaseSurge = g_dir.isOffensive && (hasAnyFlankGr || (!dispersed && atkWithin125m >= 8));

                    float sc[4] = {};
                    sc[static_cast<int>(AtkPlaybook::MassedWave)] =
                        52.0f + (atkSectorChanged ? 24.0f : 0.0f) + (recentAtkCas >= 4 ? 24.0f : 0.0f) +
                        (dispersed ? 20.0f : 0.0f) + (hasOwnBombHold ? 55.0f : 0.0f) +
                        (offPhaseSurge ? 26.0f : 0.0f) + (offPhaseRecon ? -18.0f : 0.0f) + Rand01() * 12.0f;
                    sc[static_cast<int>(AtkPlaybook::FireAndManeuver)] =
                        50.0f + (stalled ? 26.0f : 0.0f) + (enemyForwardNearAtk >= 5 ? 24.0f : 0.0f) +
                        (offPhaseRecon ? 18.0f : 0.0f) + (offPhasePrep ? 18.0f : 0.0f) +
                        (nAtkSq >= 3 ? 10.0f : -15.0f) + Rand01() * 12.0f;
                    sc[static_cast<int>(AtkPlaybook::ArmorSpearhead)] = td.hasEscortTank
                        ? (74.0f + (Dist2D(td.escortTankPos, td.atk.pos) < 18000.0f ? 18.0f : 0.0f) +
                           (offPhasePrep ? 18.0f : 0.0f) + Rand01() * 10.0f)
                        : -999.0f;
                    sc[static_cast<int>(AtkPlaybook::MultiAxisPincer)] =
                        54.0f + (!td.hasEscortTank ? 18.0f : 0.0f) + (mainBlocked ? 26.0f : 0.0f) +
                        (offPhaseRecon ? 28.0f : 0.0f) + (hasAnyFlankGr ? 16.0f : 0.0f) +
                        (nAtkSq >= 3 ? 10.0f : -10.0f) + Rand01() * 12.0f;

                    if (!hasOwnBombHold) {
                        sc[static_cast<int>(td.prevAtkPlaybook)] -= 35.0f;
                        if (!atkSectorChanged && td.atkPlaybookMinUntil > 0.0f) {
                            sc[static_cast<int>(td.atkPlaybook)] -= 18.0f;
                        }
                    }

                    int bestIdx = 0;
                    for (int k = 1; k < 4; ++k) {
                        if (sc[k] > sc[bestIdx]) bestIdx = k;
                    }
                    const AtkPlaybook nextPb = static_cast<AtkPlaybook>(bestIdx);
                    if (nextPb != td.atkPlaybook) td.prevAtkPlaybook = td.atkPlaybook;
                    td.atkPlaybook         = nextPb;
                    td.atkPlaybookSince    = now;
                    td.atkPlaybookMinUntil = now + 32.0f + Rand01() * 13.0f;
                    if (nextPb == AtkPlaybook::MassedWave) {
                        const bool alreadyGathered = !hasOwnBombHold && (atkTotalLiving > 0) &&
                            (static_cast<float>(atkWithin125m) >= 0.58f * static_cast<float>(atkTotalLiving));
                        td.wavePhase      = alreadyGathered ? TeamDirector::WavePhase::Surge : TeamDirector::WavePhase::Gather;
                        td.wavePhaseSince = now;
                    }
                }
                // Stage A Gather -> Stage B Surge transition (brisk 8.5s max timeout OR >=45% within 125m)
                if (td.atkPlaybook == AtkPlaybook::MassedWave && td.wavePhase == TeamDirector::WavePhase::Gather) {
                    const bool gatheredPct = (atkTotalLiving > 0) &&
                        (static_cast<float>(atkWithin125m) >= 0.45f * static_cast<float>(atkTotalLiving));
                    if (!hasOwnBombHold && ((now - td.wavePhaseSince) >= 8.5f || gatheredPct)) {
                        td.wavePhase           = TeamDirector::WavePhase::Surge;
                        td.wavePhaseSince      = now;
                        td.atkPlaybookMinUntil = std::max(td.atkPlaybookMinUntil, now + 32.0f + Rand01() * 6.0f);
                    }
                }
            }
            td.wantArmorSpearhead = (td.atkPlaybook == AtkPlaybook::ArmorSpearhead);
        } else {
            td.wantArmorSpearhead = false;
        }

        // Detect exposed enemy attack GR within 180m of def.pos (global AI Director intel, zero Fog-of-War)
        FVector exposedDefEnemyGr{};
        bool hasExposedDefEnemyGr = false;
        if (td.hasDef) {
            float bestD = 18001.0f;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != enemyTeam) continue;
                const float d = Dist2D(gr.pos, td.def.pos);
                if (d <= 18000.0f && d < bestD) {
                    bestD = d;
                    exposedDefEnemyGr = gr.pos;
                    hasExposedDefEnemyGr = true;
                }
            }
        }

        // Defender 4-Playbook Selector
        // NEVER allow DispersedElastic or ActiveCounterPush to pull defenders outward while
        // defAlertLevel > 0 || atkInDefCircle > 0 — immediately preempt them when enemy enters circle!
        // During first 25s on a new defending sector (inDefSetup, atkInDefCircle == 0): force ForwardScreen!
        const bool defThreatInCircle = (td.defAlertLevel > 0 || td.atkInDefCircle > 0);
        const bool inDefSetup        = td.hasDef && (td.defSetupUntil > 0.0f) && (now < td.defSetupUntil) &&
                                       (td.atkInDefCircle == 0);
        if (td.hasDef && nDefSq > 0) {
            const int recentDefCas = CountRecentTimestamps(td.recentDefDeaths, now, 3.5f);
            const bool casualtyBurst = (recentDefCas >= 6);
            if (inDefSetup) {
                if (td.defPlaybook != DefPlaybook::ForwardScreen) {
                    td.prevDefPlaybook  = td.defPlaybook;
                    td.defPlaybook      = DefPlaybook::ForwardScreen;
                    td.defPlaybookSince = now;
                } else if (defSectorChanged[t]) {
                    td.defPlaybookSince = now;
                }
                td.defPlaybookMinUntil = td.defSetupUntil;
                td.disperseUntil       = 0.0f;
                td.hasDisperseStrike   = false;
            } else if (!defThreatInCircle && (enemyStrikeLive || casualtyBurst)) {
                if (td.defPlaybook != DefPlaybook::DispersedElastic) {
                    td.prevDefPlaybook = td.defPlaybook;
                }
                td.defPlaybook         = DefPlaybook::DispersedElastic;
                td.defPlaybookSince    = now;
                td.disperseUntil       = enemyStrikeLive
                    ? std::max(td.disperseUntil, std::clamp(liveEnemyStrike.impactEndAt + 6.0f, now + 14.0f, now + 18.0f))
                    : (now + 15.0f + Rand01() * 3.0f);
                td.defPlaybookMinUntil = td.disperseUntil;
                if (enemyStrikeLive) {
                    td.hasDisperseStrike = true;
                    td.disperseStrike    = liveEnemyStrike;
                    td.disperseYawRad    = liveEnemyStrike.yawRad;
                } else {
                    td.hasDisperseStrike = false;
                    td.disperseYawRad    = std::atan2(td.smoothAppY, td.smoothAppX);
                    td.recentDefDeaths.fill(0.0f);
                }
            } else if (td.defPlaybook == DefPlaybook::DispersedElastic && now < td.disperseUntil &&
                       !defSectorChanged[t] && !defThreatInCircle) {
                // Hold lateral dispersal until timer expires, then snap cleanly back!
            } else {
                const bool defTankLost    = (td.defPlaybook == DefPlaybook::ArmorAnchorDefense && !td.hasDefTank);
                const bool counterExpired = (td.defPlaybook == DefPlaybook::ActiveCounterPush &&
                                             ((now - td.defPlaybookSince) >= 40.0f || defThreatInCircle));
                const bool disperseDone   = (td.defPlaybook == DefPlaybook::DispersedElastic &&
                                             (now >= td.disperseUntil || defThreatInCircle));
                const bool critPreempt    = (defThreatInCircle &&
                                             (td.defPlaybook == DefPlaybook::ActiveCounterPush ||
                                              td.defPlaybook == DefPlaybook::DispersedElastic));
                const bool needDefSelect  = defSectorChanged[t] ||
                                            (td.defPlaybookMinUntil <= 0.0f) ||
                                            (now >= td.defPlaybookMinUntil) ||
                                            defTankLost || counterExpired || disperseDone || critPreempt;
                if (needDefSelect) {
                    td.hasDisperseStrike = false;
                    if (defThreatInCircle) td.disperseUntil = 0.0f;
                    const bool counterEligible = !defThreatInCircle &&
                        ((now - td.defSectorSince) >= 35.0f) &&
                        (((now - td.defCalmSince) >= 18.0f) || hasExposedDefEnemyGr);

                    float dsc[4] = { -999.0f, -999.0f, -999.0f, -999.0f };
                    dsc[static_cast<int>(DefPlaybook::ForwardScreen)] =
                        64.0f + (td.defAlertLevel >= 1 ? 22.0f : 0.0f) + Rand01() * 10.0f;
                    if (td.hasDefTank) {
                        dsc[static_cast<int>(DefPlaybook::ArmorAnchorDefense)] =
                            76.0f + (Dist2D(td.defTankPos, td.def.pos) < 15000.0f ? 14.0f : 0.0f) + Rand01() * 10.0f;
                    }
                    if (counterEligible) {
                        dsc[static_cast<int>(DefPlaybook::ActiveCounterPush)] =
                            64.0f + (hasExposedDefEnemyGr ? 28.0f : 0.0f) +
                            ((now - td.defCalmSince) >= 24.0f ? 16.0f : 0.0f) + Rand01() * 10.0f;
                    }
                    if (td.prevDefPlaybook != DefPlaybook::ForwardScreen &&
                        td.prevDefPlaybook != DefPlaybook::DispersedElastic) {
                        dsc[static_cast<int>(td.prevDefPlaybook)] -= 28.0f;
                    }

                    int bestDef = 0;
                    for (int k = 1; k < 3; ++k) {
                        if (dsc[k] > dsc[bestDef]) bestDef = k;
                    }
                    const DefPlaybook nextDefPb = static_cast<DefPlaybook>(bestDef);
                    if (nextDefPb != td.defPlaybook) td.prevDefPlaybook = td.defPlaybook;
                    td.defPlaybook         = nextDefPb;
                    td.defPlaybookSince    = now;
                    const float dwell      = (nextDefPb == DefPlaybook::ActiveCounterPush)
                        ? std::min(40.0f, 32.0f + Rand01() * 8.0f)
                        : (32.0f + Rand01() * 13.0f);
                    td.defPlaybookMinUntil = now + dwell;
                }
            }
            td.wantArmorDefense = (td.defPlaybook == DefPlaybook::ArmorAnchorDefense);
        } else {
            td.wantArmorDefense = false;
        }

        // Emit playbook transition telemetry log
        const bool pbChanged = (!td.playbookInitialized && (td.hasAtk || td.hasDef)) ||
                               (td.atkPlaybook != prevLoggedAtkPb) ||
                               (td.atkPlaybook == AtkPlaybook::MassedWave && td.wavePhase != prevWp) ||
                               (td.defPlaybook != prevLoggedDefPb);
        if (pbChanged && (td.hasAtk || td.hasDef)) {
            td.playbookInitialized = true;
            if (g_log) {
                const char* atkPhaseStr = (td.atkPlaybook == AtkPlaybook::MassedWave)
                    ? (td.wavePhase == TeamDirector::WavePhase::Gather ? "Gather" : "Surge")
                    : "-";
                g_log("Director playbook: team=%u atk=%s(%s) def=%s alert=%u tankAtk=%d tankDef=%d",
                      static_cast<unsigned>(t),
                      AtkPlaybookName(td.atkPlaybook), atkPhaseStr,
                      DefPlaybookName(td.defPlaybook),
                      static_cast<unsigned>(td.defAlertLevel),
                      td.hasEscortTank ? 1 : 0,
                      td.hasDefTank ? 1 : 0);
            }
        }

        // Precompute attacker squad lists & special assignments (AtkSuppress, AtkTankEscort, MultiAxisPincer GR-hunt)
        std::vector<int> atkUnitIdx;
        std::vector<int> defUnitIdx;
        atkUnitIdx.reserve(nSq);
        defUnitIdx.reserve(nSq);
        for (int i = 0; i < nSq; ++i) {
            if (td.hasAtk && (i < td.atkQuota || !td.hasDef)) atkUnitIdx.push_back(i);
            else if (td.hasDef) defUnitIdx.push_back(i);
        }

        // Best connected lane for MassedWave Gather staging
        int bestConnLane = 0;
        {
            float bestLaneSc = -1e30f;
            for (int cand : kThreeLanes) {
                const int idx = cand + 1;
                const float sc = (td.laneConnected[idx] ? 500.0f : -200.0f) - td.laneBlockPressure[idx] * 80.0f - (cand == 0 ? 0.0f : 15.0f);
                if (sc > bestLaneSc) { bestLaneSc = sc; bestConnLane = cand; }
            }
        }

        // Always reserve 25%..35% base-of-fire / MG / high-auto squads exempt from atkChg suicide sprint
        // across ALL attack playbooks (maintaining 45..135m overwatch suppression while assault squads push 3 lanes)!
        std::vector<bool> isAtkSuppressSq(atkUnitIdx.size(), false);
        if (td.hasAtk && atkUnitIdx.size() >= 2) {
            const int nAtkCount = static_cast<int>(atkUnitIdx.size());
            int wantSupp = 0;
            if (nAtkCount >= 3) {
                wantSupp = std::clamp((nAtkCount * 30 + 35) / 100, 1, std::max(1, nAtkCount - 2));
            } else if (td.atkPlaybook == AtkPlaybook::FireAndManeuver) {
                wantSupp = 1;
            }
            if (wantSupp > 0) {
                std::vector<std::pair<int, int>> suppScores; // (score, localAtkIdx)
                suppScores.reserve(atkUnitIdx.size());
                for (size_t ai = 0; ai < atkUnitIdx.size(); ++ai) {
                    const int uGlobalIdx = atkUnitIdx[ai];
                    // Keep flank-GR squads driving their flank lane
                    if (static_cast<size_t>(uGlobalIdx) < isFlankGrSquad.size() &&
                        isFlankGrSquad[static_cast<size_t>(uGlobalIdx)]) {
                        continue;
                    }
                    const int32_t plat = units[uGlobalIdx];
                    int wScore = 0;
                    for (const auto& a : actors) {
                        if (!a.isBot || a.team != t || a.platoonIdx != plat) continue;
                        if (a.role == 6 || IsMachineGunWeapon(a.weapon)) wScore += 5; // HeavyMachineGunner
                        else if (IsFullAutoWeapon(a.weapon)) wScore += 2;             // Full-auto / AR / SMG
                    }
                    suppScores.push_back({ wScore, static_cast<int>(ai) });
                }
                std::sort(suppScores.begin(), suppScores.end(), [](const auto& a, const auto& b) {
                    return (a.first != b.first) ? (a.first > b.first) : (a.second < b.second);
                });
                for (int k = 0; k < wantSupp && k < static_cast<int>(suppScores.size()); ++k) {
                    isAtkSuppressSq[static_cast<size_t>(suppScores[static_cast<size_t>(k)].second)] = true;
                }
            }
        }

        // Pick 1 squad (2 only when >=5 attacking squads) closest to td.escortTankPos for ArmorSpearhead AtkTankEscort
        std::vector<int> atkEscortSide(atkUnitIdx.size(), 0); // 0=not escort, +1=right wing, -1=left wing
        if (td.hasAtk && td.atkPlaybook == AtkPlaybook::ArmorSpearhead && td.hasEscortTank && atkUnitIdx.size() >= 2) {
            const int wantEsc = (static_cast<int>(atkUnitIdx.size()) >= 5) ? 2 : 1;
            std::vector<std::pair<float, int>> distList;
            distList.reserve(atkUnitIdx.size());
            for (size_t ai = 0; ai < atkUnitIdx.size(); ++ai) {
                const auto& sq = g_dir.squads[SquadKey(t, units[atkUnitIdx[ai]])];
                distList.push_back({ Dist2D(sq.leaderPos, td.escortTankPos), static_cast<int>(ai) });
            }
            std::sort(distList.begin(), distList.end());
            for (int k = 0; k < wantEsc && k < static_cast<int>(distList.size()); ++k) {
                atkEscortSide[static_cast<size_t>(distList[static_cast<size_t>(k)].second)] = (k == 0) ? 1 : -1;
            }
        }

        // Detect enemy GR near atk.pos (<=180m) for MultiAxisPincer GR-hunt squad (global AI Director intel, zero Fog-of-War)
        int pincerGrHuntAtkIdx = -1;
        FVector pincerEnemyGrPos{};
        if (td.hasAtk && td.atkPlaybook == AtkPlaybook::MultiAxisPincer && !atkUnitIdx.empty()) {
            float bestGrD = 18001.0f;
            bool gotGr = false;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != enemyTeam) continue;
                const float d = Dist2D(gr.pos, td.atk.pos);
                if (d <= 18000.0f && d < bestGrD) {
                    bestGrD = d;
                    pincerEnemyGrPos = gr.pos;
                    gotGr = true;
                }
            }
            if (gotGr) {
                float bestSqD = 1e30f;
                const size_t startAi = (atkUnitIdx.size() >= 2) ? 1 : 0;
                for (size_t ai = startAi; ai < atkUnitIdx.size(); ++ai) {
                    const auto& sq = g_dir.squads[SquadKey(t, units[atkUnitIdx[ai]])];
                    const float d = Dist2D(sq.leaderPos, pincerEnemyGrPos);
                    if (d < bestSqD) { bestSqD = d; pincerGrHuntAtkIdx = static_cast<int>(ai); }
                }
            }
        }

        // Infiltration Squad Assignment (BOTH Offensive & Warfare!):
        //   When nAtkSq >= 4 (1 squad) or >= 10 (2 squads: Left -1 & Right +1) and that flank has no active flank GR,
        //   route infiltration squad deep into enemy red-zone / black-circle flank (140..180m laterally).
        //   Once >=2 members survive in the flank zone >= 4.0s, Director auto-builds a Red-Zone Flank GR right there!
        std::vector<int> atkInfilSide(atkUnitIdx.size(), 0); // 0=none, -1=left flank, +1=right flank
        FVector infilAnchorBySide[2]{};
        if (td.hasAtk && g_cfg.enableOffFlankGR && !inConsolidateHold && !inConsolidateStage &&
            atkUnitIdx.size() >= 4 && !g_dir.isSkirmish) {
            const int maxInfilSquads = (atkUnitIdx.size() >= 10) ? 2 : 1;
            int assignedInfil = 0;
            // Choose sides needing a flank GR (alternate primary side based on lastFlankGrSign / lower lane pressure)
            int prefOrder[2] = { -1, 1 };
            if (td.laneBlockPressure[2] + 0.5f < td.laneBlockPressure[0] || td.lastFlankGrSign == -1) {
                prefOrder[0] = 1; prefOrder[1] = -1;
            }
            for (int pi = 0; pi < 2 && assignedInfil < maxInfilSquads; ++pi) {
                const int wantSide = prefOrder[pi];
                const int sIdx     = (wantSide < 0) ? 0 : 1;
                if (td.hasFlankGrSide[sIdx]) {
                    td.infilHoldSec[sIdx] = 0.0f;
                    continue;
                }
                // Pick an eligible attacking squad (prefer one already on that wing or with >=2 members, not Suppress/Escort/PincerHunt)
                int bestAi = -1;
                float bestSc = -1e30f;
                const FVector rawAnchor{
                    td.atk.pos.X + ax * 1500.0f + cx * (static_cast<float>(wantSide) * 15800.0f),
                    td.atk.pos.Y + ay * 1500.0f + cy * (static_cast<float>(wantSide) * 15800.0f),
                    td.atk.pos.Z
                };
                infilAnchorBySide[sIdx] = ProjectOrderPoint(rawAnchor, 1200.0f);
                for (size_t ai = 1; ai < atkUnitIdx.size(); ++ai) {
                    if (atkInfilSide[ai] != 0) continue;
                    if (isAtkSuppressSq[ai] || atkEscortSide[ai] != 0 || static_cast<int>(ai) == pincerGrHuntAtkIdx) continue;
                    const int uGlobal = atkUnitIdx[ai];
                    if (static_cast<size_t>(uGlobal) < isFlankGrSquad.size() && isFlankGrSquad[static_cast<size_t>(uGlobal)]) continue;
                    const auto& sq = g_dir.squads[SquadKey(t, units[uGlobal])];
                    if (sq.memberCount < 2) continue;
                    const bool keepExisting = (sq.order.task == SquadTask::AtkInfiltrate && sq.order.escortSide == wantSide);
                    const float dAnc = Dist2D(sq.leaderPos, infilAnchorBySide[sIdx]);
                    const float sc = (keepExisting ? 6500.0f : 0.0f) + static_cast<float>(sq.memberCount) * 450.0f - dAnc * 0.25f;
                    if (sc > bestSc) { bestSc = sc; bestAi = static_cast<int>(ai); }
                }
                if (bestAi >= 0) {
                    atkInfilSide[static_cast<size_t>(bestAi)] = wantSide;
                    assignedInfil++;
                    const int32_t infilPlat = units[atkUnitIdx[static_cast<size_t>(bestAi)]];
                    // Check live infiltration presence in the flank zone!
                    int membersInZone = 0;
                    float sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
                    for (const auto& a : actors) {
                        if (!a.isBot || a.team != t || a.platoonIdx != infilPlat || a.health <= 0.0f) continue;
                        const float along  = (a.pos.X - td.atk.pos.X) * ax + (a.pos.Y - td.atk.pos.Y) * ay;
                        const float across = (a.pos.X - td.atk.pos.X) * cx + (a.pos.Y - td.atk.pos.Y) * cy;
                        if (across * static_cast<float>(wantSide) >= 10500.0f &&
                            along >= -7000.0f && along <= 10500.0f &&
                            Dist2D(a.pos, infilAnchorBySide[sIdx]) <= 5500.0f) {
                            membersInZone++;
                            sumX += a.pos.X; sumY += a.pos.Y; sumZ += a.pos.Z;
                        }
                    }
                    if (membersInZone >= 2) {
                        td.infilHoldSec[sIdx] += 1.0f;
                        if (td.infilHoldSec[sIdx] >= 4.0f && now >= td.infilSideCooldownUntil[sIdx]) {
                            const FVector infilPos{
                                sumX / static_cast<float>(membersInZone),
                                sumY / static_cast<float>(membersInZone),
                                sumZ / static_cast<float>(membersInZone)
                            };
                            // Ensure >=100m away from any existing friendly GR
                            if (!HasFriendlyGarrisonNear(t, infilPos, 10000.0f)) {
                                const uint32_t seq = ++g_flankGrReqSeq;
                                const bool wrote = WriteFlankGrReqFile(seq, t, td.atk.index, wantSide,
                                                                       td.atk.pos, ax, ay, "infil", &infilPos);
                                td.flankGrReqIssuedSec = true;
                                td.lastFlankGrSign     = wantSide;
                                td.infilSideCooldownUntil[sIdx] = now + 45.0f;
                                td.infilHoldSec[sIdx]  = 0.0f;
                                if (g_log) {
                                    g_log("[DIR][INFIL_GR] req seq=%u team=%u sec=%u side=%d squad=%d members=%d pos=(%.0f,%.0f,%.0f) wrote=%d",
                                          seq, static_cast<unsigned>(t), static_cast<unsigned>(td.atk.index),
                                          wantSide, infilPlat, membersInZone,
                                          infilPos.X, infilPos.Y, infilPos.Z, wrote ? 1 : 0);
                                }
                            }
                        }
                    } else {
                        td.infilHoldSec[sIdx] = std::max(0.0f, td.infilHoldSec[sIdx] - 0.5f);
                    }
                }
            }
        }

        // Compute defender smoothed approach axis & 4-layer task assignments
        const float defAx = td.hasSmoothApp ? td.smoothAppX : ax;
        const float defAy = td.hasSmoothApp ? td.smoothAppY : ay;
        const float defCx = -defAy;
        const float defCy =  defAx;
        const float defFrontYaw = std::atan2(defAy, defAx);

        float conAx = ax, conAy = ay;
        if (inConsolidateHold && td.hasAtk && Dist2D(td.atk.pos, td.consolidatePos) > 500.0f) {
            const float cdx = td.atk.pos.X - td.consolidatePos.X;
            const float cdy = td.atk.pos.Y - td.consolidatePos.Y;
            const float cl  = std::hypot(cdx, cdy);
            conAx = cdx / cl;
            conAy = cdy / cl;
        }
        const float conFrontYaw = std::atan2(conAy, conAx);

        std::vector<SquadTask> defTasks(defUnitIdx.size(), SquadTask::DefCore);
        std::vector<bool>      defRecalled(defUnitIdx.size(), false);
        const int nDef = static_cast<int>(defUnitIdx.size());
        if (nDef > 0) {
            defTasks[0] = SquadTask::DefCore;
            if (inDefSetup) {
                // Rapid setup phase (first 25s, atkInDefCircle == 0): keep DefCore strictly limited to 1 squad
                // and push ALL other defending squads rapidly outward along distinct perimeter fan sectors!
                for (int di = 1; di < nDef; ++di) {
                    defTasks[static_cast<size_t>(di)] = SquadTask::DefForward;
                }
            } else if (nDef == 2) {
                if (!defThreatInCircle && td.defPlaybook == DefPlaybook::ActiveCounterPush) defTasks[1] = SquadTask::DefCounterPush;
                else if (td.defPlaybook == DefPlaybook::ArmorAnchorDefense && td.hasDefTank) defTasks[1] = SquadTask::DefTankScreen;
                else defTasks[1] = SquadTask::DefForward;
            } else if (nDef == 3) {
                defTasks[1] = SquadTask::DefForward;
                if (!defThreatInCircle && td.defPlaybook == DefPlaybook::ActiveCounterPush) defTasks[2] = SquadTask::DefCounterPush;
                else defTasks[2] = SquadTask::DefTankScreen;
            } else if (nDef >= 4) {
                const int nCounter = defThreatInCircle ? 0
                    : ((td.defPlaybook == DefPlaybook::ActiveCounterPush) ? std::min(2, std::max(1, nDef - 2)) : 1);
                const int nTankScr = (nDef - 1 - nCounter >= 2 || td.defPlaybook == DefPlaybook::ArmorAnchorDefense) ? 1 : 0;
                const int nFwd     = std::max(0, nDef - 1 - nTankScr - nCounter);
                int cursor = 1;
                for (int k = 0; k < nFwd && cursor < nDef; ++k)     defTasks[static_cast<size_t>(cursor++)] = SquadTask::DefForward;
                for (int k = 0; k < nTankScr && cursor < nDef; ++k) defTasks[static_cast<size_t>(cursor++)] = SquadTask::DefTankScreen;
                for (int k = 0; k < nCounter && cursor < nDef; ++k) defTasks[static_cast<size_t>(cursor++)] = SquadTask::DefCounterPush;
            }

            // Anti-bombing lateral dispersal override during DispersedElastic (NEVER affects DefCore or when enemy is in circle!)
            if (!defThreatInCircle && td.defPlaybook == DefPlaybook::DispersedElastic && now < td.disperseUntil) {
                for (int di = 1; di < nDef; ++di) {
                    const auto& sq = g_dir.squads[SquadKey(t, units[defUnitIdx[static_cast<size_t>(di)]])];
                    const bool inDanger = td.hasDisperseStrike
                        ? (IsPointInStrikeBox(sq.leaderPos, td.disperseStrike, 1500.0f) ||
                           Dist2D(sq.leaderPos, FVector{ td.disperseStrike.centerX, td.disperseStrike.centerY, td.def.pos.Z }) < 5500.0f)
                        : (Dist2D(sq.leaderPos, td.def.pos) < 7500.0f);
                    if (inDanger) {
                        defTasks[static_cast<size_t>(di)] = SquadTask::DefDisperse;
                    }
                }
            }

            // Per-squad recall gating by 3-Tier DefAlertLevel:
            //   0=Normal:    none recalled (full 4-layer forward deployment!)
            //   1=Contested: DefCore + at most 1 nearest Flank/Counter squad (>=60% stay on outer screen!)
            //   2=Critical:  ~70% recalled, ALWAYS keeping >=1 outer screening squad outside circle!
            if (td.defAlertLevel == 1) {
                defRecalled[0] = true; // DefCore
                const int maxRecall = std::min(2, std::max(1, (nDef * 40) / 100));
                if (maxRecall > 1) {
                    int bestExtra = -1;
                    float bestScore = 1e30f;
                    for (int di = 1; di < nDef; ++di) {
                        if (defTasks[static_cast<size_t>(di)] == SquadTask::DefDisperse) continue;
                        const auto& sq = g_dir.squads[SquadKey(t, units[defUnitIdx[static_cast<size_t>(di)]])];
                        float d = Dist2D(sq.leaderPos, td.def.pos);
                        // Prefer recalling a Flank/Counter squad over a core Forward screen squad
                        if (defTasks[static_cast<size_t>(di)] == SquadTask::DefForward) d += 3500.0f;
                        if (d < bestScore) { bestScore = d; bestExtra = di; }
                    }
                    if (bestExtra >= 1) defRecalled[static_cast<size_t>(bestExtra)] = true;
                }
            } else if (td.defAlertLevel >= 2) {
                defRecalled[0] = true;
                const int maxRecall = (nDef == 1) ? 1 : std::min(nDef - 1, std::max(1, (nDef * 70 + 49) / 100));
                std::vector<std::pair<float, int>> cands;
                cands.reserve(static_cast<size_t>(nDef));
                for (int di = 1; di < nDef; ++di) {
                    const auto& sq = g_dir.squads[SquadKey(t, units[defUnitIdx[static_cast<size_t>(di)]])];
                    float score = Dist2D(sq.leaderPos, td.def.pos);
                    if (defTasks[static_cast<size_t>(di)] == SquadTask::DefDisperse) score += 20000.0f;
                    cands.push_back({ score, di });
                }
                std::sort(cands.begin(), cands.end());
                int recalledCnt = 1;
                for (const auto& c : cands) {
                    if (recalledCnt >= maxRecall) break;
                    defRecalled[static_cast<size_t>(c.second)] = true;
                    recalledCnt++;
                }
            }
        }

        // Count DefForward squads to partition [-85m, +85m] lateral front cleanly without overlap
        int totalFwdSq = 0;
        for (SquadTask dtTask : defTasks) {
            if (dtTask == SquadTask::DefForward) totalFwdSq++;
        }

        // Find best enemy staging cluster 75..180m from def.pos for DefCounterPush
        FVector counterStageTarget{};
        bool hasCounterStageTarget = false;
        if (td.hasDef && nEnemyCl > 0) {
            int bestCnt = 0;
            for (int ci = 0; ci < nEnemyCl; ++ci) {
                const FVector cp{ eClusters[ci].x, eClusters[ci].y, eClusters[ci].z };
                const float d = Dist2D(cp, td.def.pos);
                if (d >= 7500.0f && d <= 18000.0f && eClusters[ci].count > bestCnt) {
                    bestCnt = eClusters[ci].count;
                    counterStageTarget = cp;
                    hasCounterStageTarget = true;
                }
            }
        }

        // Echelon / Reserve staging (only when MultiAxisPincer/FireAndManeuver, not charging/urgent)
        const int wantReserve = (!td.atkCharge && td.defAlertLevel == 0 && td.hasAtk &&
                                 td.atkPlaybook == AtkPlaybook::MultiAxisPincer &&
                                 nSq >= 5 && nAtkSq >= 4)
            ? ((nSq >= 7 && nAtkSq >= 5) ? 2 : 1) : 0;
        int laneSquadWeight[3] = { 0, 0, 0 }; // idx: 0->-1, 1->0, 2->+1
        int defIdx = 0;
        int atkIdx = 0;
        int fwdSeen = 0;
        int counterSeen = 0;
        int suppSeen = 0;
        int reserveAssigned = 0;
        const bool allAtkCharge = td.atkCharge && ((td.atkInAtkCircle < (g_dir.isOffensive ? 6 : 4)) || (nAtkSq < 4));

        for (int i = 0; i < nSq; ++i) {
            auto& sq = g_dir.squads[SquadKey(t, units[i])];
            auto& ord = sq.order;
            const bool attack = td.hasAtk && (i < td.atkQuota || !td.hasDef);
            const auto& sector = attack ? td.atk : td.def;
            const SquadRole role = attack ? SquadRole::Attack : SquadRole::Defend;
            const int lane = i < td.atkQuota ? lanes[i] : 0;
            if (!ord.hasGoal || ord.sectorIndex != sector.index || ord.role != role) {
                ord = SquadOrder{};
                sq.lastContactAt = -99.0f;
            }
            if (ord.lane != lane && ord.stage != Maneuver::Advance) {
                ord.stage = Maneuver::Advance;
                ord.nextFlankAt = now + 5.0f;
            }
            const SquadTask prevTask          = ord.task;
            const bool      prevHoldBomb      = ord.holdForFriendlyBomb;
            const bool      prevHasTaskAnchor = ord.hasTaskAnchor;
            const FVector   prevTaskAnchor    = ord.taskAnchorPos;

            ord.role = role;
            ord.hasGoal = attack || td.hasDef;
            ord.goal = sector.pos;
            ord.sectorIndex = sector.index;
            ord.lane = lane;
            ord.isReserve = false;
            ord.holdForFriendlyBomb = false;
            ord.recalledToCircle = false;
            ord.hasTaskAnchor = false;

            if (attack) {
                ord.ax = ax; ord.ay = ay; ord.cx = cx; ord.cy = cy;
                laneSquadWeight[lane + 1] += std::max(1, sq.memberCount);

                // Own-team bombing hold: squads NOT inside blast box hold 18..28m outside corridor until impactEndAt - 2.5s!
                if (hasOwnBombHold && !IsPointInStrikeBox(sq.leaderPos, ownBombNotice, 200.0f)) {
                    ord.holdForFriendlyBomb = true;
                    ord.task                = SquadTask::AtkGather;
                    ord.chargeSquad         = false;
                    if (prevHoldBomb && prevHasTaskAnchor &&
                        !IsPointInStrikeBox(prevTaskAnchor, ownBombNotice, 1600.0f)) {
                        ord.taskAnchorPos = prevTaskAnchor;
                        ord.hasTaskAnchor = true;
                    } else {
                        const float dx = sq.leaderPos.X - ownBombNotice.centerX;
                        const float dy = sq.leaderPos.Y - ownBombNotice.centerY;
                        const float c  = std::cos(ownBombNotice.yawRad);
                        const float s  = std::sin(ownBombNotice.yawRad);
                        const float u  =  dx * c + dy * s;
                        const float v  = -dx * s + dy * c;
                        const float pad = 2300.0f + static_cast<float>(atkIdx % 3) * 250.0f; // 23..28m outside box
                        float safeU = u, safeV = v;
                        if (std::fabs(v) >= std::fabs(u) * 0.35f) {
                            const float vSign = (v >= 0.0f) ? 1.0f : -1.0f;
                            safeV = vSign * std::max(std::fabs(v), ownBombNotice.halfWidthCm + pad);
                            safeU = std::clamp(u, -ownBombNotice.halfLenCm * 0.8f, ownBombNotice.halfLenCm * 0.8f);
                        } else {
                            const float uSign = (u >= 0.0f) ? 1.0f : -1.0f;
                            safeU = uSign * std::max(std::fabs(u), ownBombNotice.halfLenCm + pad);
                            safeV = std::clamp(v, -ownBombNotice.halfWidthCm * 0.9f, ownBombNotice.halfWidthCm * 0.9f);
                        }
                        const FVector rawSafe{
                            ownBombNotice.centerX + safeU * c - safeV * s,
                            ownBombNotice.centerY + safeU * s + safeV * c,
                            sector.pos.Z
                        };
                        ord.taskAnchorPos = ProjectOrderPoint(rawSafe, 900.0f);
                        ord.hasTaskAnchor = true;
                    }
                } else if (inConsolidateHold) {
                    // Post-capture consolidation hold (0..18s Offensive / 0..16s Warfare):
                    // Clear stragglers & regroup 20..90m around td.consolidatePos facing next objective axis,
                    // letting Lua Squad Leaders drop dispersed forward consolidating OPs!
                    ord.task        = SquadTask::AtkConsolidate;
                    ord.chargeSquad = false;
                    const auto& cf  = kAtkConsolidateFan[atkIdx % 8];
                    const float ang = conFrontYaw + cf.relAngleRad;
                    ord.taskAnchorPos = ProjectOrderPoint(
                        FVector{ td.consolidatePos.X + std::cos(ang) * cf.radiusCm,
                                 td.consolidatePos.Y + std::sin(ang) * cf.radiusCm,
                                 td.consolidatePos.Z }, 900.0f);
                    ord.hasTaskAnchor = true;
                } else if (inConsolidateStage) {
                    // Post-capture multi-lane staging (18..28s Offensive / 16..25s Warfare):
                    // Stage 78..106m outside next td.atk across all 3 lanes (-1, 0, +1) before Surge!
                    ord.task        = SquadTask::AtkGather;
                    ord.chargeSquad = false;
                    const float stageDepth = 7800.0f + static_cast<float>(atkIdx % 3) * 1400.0f; // 78..106m
                    const float laneCenter = static_cast<float>(lane) * 5600.0f;
                    const float sqOffset   = (static_cast<float>(atkIdx / 3) - 0.5f) * 1800.0f;
                    ord.taskAnchorPos = ProjectOrderPoint(
                        FVector{ sector.pos.X - ax * stageDepth + cx * (laneCenter + sqOffset),
                                 sector.pos.Y - ay * stageDepth + cy * (laneCenter + sqOffset),
                                 sector.pos.Z }, 900.0f);
                    ord.hasTaskAnchor = true;
                } else if (static_cast<size_t>(atkIdx) < atkInfilSide.size() &&
                           atkInfilSide[static_cast<size_t>(atkIdx)] != 0) {
                    // Deep Red-Zone / Black-Circle Flank Infiltration Squad: bypass frontal fire to reach flank GR site!
                    const int iSide   = atkInfilSide[static_cast<size_t>(atkIdx)];
                    const int sIdx    = (iSide < 0) ? 0 : 1;
                    ord.task          = SquadTask::AtkInfiltrate;
                    ord.escortSide    = iSide;
                    ord.lane          = iSide;
                    ord.chargeSquad   = false;
                    ord.taskAnchorPos = infilAnchorBySide[sIdx];
                    ord.hasTaskAnchor = true;
                } else if (static_cast<size_t>(i) < isFlankGrSquad.size() &&
                           isFlankGrSquad[static_cast<size_t>(i)]) {
                    // Squad spawned near lateral Red-Zone flank GR: drive flank lane cleanly instead of pulling back to rear staging!
                    ord.task        = SquadTask::AtkFlank;
                    ord.chargeSquad = td.atkCharge ||
                                      (td.atkPlaybook == AtkPlaybook::MassedWave &&
                                       td.wavePhase == TeamDirector::WavePhase::Surge);
                } else if (static_cast<size_t>(atkIdx) < isAtkSuppressSq.size() &&
                           isAtkSuppressSq[static_cast<size_t>(atkIdx)] &&
                           !(td.atkPlaybook == AtkPlaybook::MassedWave && td.wavePhase == TeamDirector::WavePhase::Gather)) {
                    // Reserved 25%..35% base-of-fire / MG / high-auto overwatch squad: ALWAYS exempt from atkChg suicide sprint!
                    // Holds 45..135m vantage delivering sustained suppression while assault squads advance across 3 lanes!
                    ord.task        = SquadTask::AtkSuppress;
                    ord.chargeSquad = false;
                    const float suppDepth = 6000.0f + static_cast<float>(suppSeen % 3) * 1600.0f; // 60..92m overwatch
                    const float suppSide  = (suppSeen % 2 == 0) ? 1.0f : -1.0f;
                    const float suppLat   = suppSide * (2400.0f + static_cast<float>(suppSeen) * 1000.0f);
                    ord.taskAnchorPos = ProjectOrderPoint(
                        FVector{ sector.pos.X - ax * suppDepth + cx * suppLat,
                                 sector.pos.Y - ay * suppDepth + cy * suppLat,
                                 sector.pos.Z }, 900.0f);
                    ord.hasTaskAnchor = true;
                    suppSeen++;
                } else if (td.atkPlaybook == AtkPlaybook::MassedWave) {
                    if (td.wavePhase == TeamDirector::WavePhase::Gather) {
                        // 3-lane multi-axis rally (NEVER cram all squads onto one single bestConnLane!)
                        ord.task        = SquadTask::AtkGather;
                        ord.chargeSquad = false;
                        const int gatherLane    = td.laneConnected[lane + 1] ? lane : bestConnLane;
                        const float gatherDepth = 5600.0f + static_cast<float>(atkIdx % 3) * 1400.0f; // 56..84m
                        const float sqSub       = (static_cast<float>(atkIdx / 3) - 1.0f) * 2400.0f;
                        const float gatherLat   = static_cast<float>(gatherLane) * 5600.0f + sqSub;
                        ord.taskAnchorPos = ProjectOrderPoint(
                            FVector{ sector.pos.X - ax * gatherDepth + cx * gatherLat,
                                     sector.pos.Y - ay * gatherDepth + cy * gatherLat,
                                     sector.pos.Z }, 900.0f);
                        ord.hasTaskAnchor = true;
                    } else {
                        ord.task        = SquadTask::AtkSurge;
                        ord.chargeSquad = true;
                    }
                } else if (td.atkPlaybook == AtkPlaybook::FireAndManeuver) {
                    ord.task        = (lane != 0) ? SquadTask::AtkFlank : SquadTask::AtkSurge;
                    ord.chargeSquad = td.atkCharge;
                } else if (td.atkPlaybook == AtkPlaybook::ArmorSpearhead) {
                    const int eSide = (static_cast<size_t>(atkIdx) < atkEscortSide.size())
                        ? atkEscortSide[static_cast<size_t>(atkIdx)] : 0;
                    const bool tankLeadingTransit = td.hasEscortTank && escortTankMoving &&
                                                    (Dist2D(td.escortTankPos, sector.pos) >= 8500.0f);
                    if (eSide != 0 && tankLeadingTransit) {
                        ord.task          = SquadTask::AtkTankEscort;
                        ord.escortSide    = eSide;
                        ord.chargeSquad   = false;
                        ord.taskAnchorPos = td.escortTankPos;
                        ord.hasTaskAnchor = true;
                    } else {
                        // Once tank reaches <85m or anchors to fire HE, escort squad charges past its flanks into the black circle!
                        ord.task        = (lane != 0) ? SquadTask::AtkFlank : SquadTask::AtkSurge;
                        ord.chargeSquad = true;
                    }
                } else {
                    // MultiAxisPincer
                    ord.task        = (lane != 0) ? SquadTask::AtkFlank : SquadTask::AtkSurge;
                    ord.chargeSquad = td.atkCharge && (allAtkCharge || (atkIdx < nAtkSq - 1));
                    if (atkIdx == pincerGrHuntAtkIdx) {
                        ord.task          = SquadTask::AtkFlank;
                        ord.chargeSquad   = false;
                        ord.taskAnchorPos = pincerEnemyGrPos;
                        ord.hasTaskAnchor = true;
                    } else if (wantReserve > 0 && !ord.chargeSquad && atkIdx >= nAtkSq - wantReserve) {
                        ord.isReserve = true;
                        const float backDist = 10500.0f + static_cast<float>(reserveAssigned) * 1500.0f;
                        const float sideOff  = (reserveAssigned == 0 ? 1.0f : -1.0f) * 3500.0f;
                        ord.reservePos = ProjectOrderPoint(
                            FVector{ sector.pos.X - ax * backDist + cx * sideOff,
                                     sector.pos.Y - ay * backDist + cy * sideOff,
                                     sector.pos.Z }, 900.0f);
                        reserveAssigned++;
                    }
                }
                atkIdx++;
            } else {
                // Defender squad (BOTH Offensive AND Warfare defense!)
                ord.ax = defAx; ord.ay = defAy; ord.cx = defCx; ord.cy = defCy;
                ord.chargeSquad = false;
                if (defIdx == 0) {
                    ord.defAngle = WrapAngleRad(defFrontYaw + kPi); // DefCore SL safe rear rim
                } else {
                    const auto& fan = kDefPerimFan[(defIdx - 1) % kDefPerimFanCount];
                    ord.defAngle    = WrapAngleRad(defFrontYaw + fan.relAngleRad);
                }
                if (defIdx < nDef) {
                    ord.task             = defTasks[static_cast<size_t>(defIdx)];
                    ord.recalledToCircle = defRecalled[static_cast<size_t>(defIdx)];
                } else {
                    ord.task             = SquadTask::DefForward;
                    ord.recalledToCircle = false;
                }

                auto computePerimAnchor = [&](int outerIdx, float radOverride) -> FVector {
                    const auto& fan = kDefPerimFan[outerIdx % kDefPerimFanCount];
                    const float ang = defFrontYaw + fan.relAngleRad;
                    const float rad = (radOverride > 0.0f) ? radOverride : fan.radiusCm;
                    return ProjectOrderPoint(
                        FVector{ sector.pos.X + std::cos(ang) * rad,
                                 sector.pos.Y + std::sin(ang) * rad,
                                 sector.pos.Z }, 900.0f);
                };

                if (ord.task == SquadTask::DefForward) {
                    // Wide perimeter fan spread (58..118m across front-left, front-right, flanks, rear-flanks)
                    // so sibling Squad Leaders naturally hold distinct sectors >= 67m apart!
                    const int outerIdx = std::max(0, defIdx - 1);
                    ord.taskAnchorPos  = computePerimAnchor(outerIdx, 0.0f);
                    ord.hasTaskAnchor  = true;
                    if (totalFwdSq <= 1) {
                        ord.fwdLatMinCm = -6500.0f;
                        ord.fwdLatMaxCm =  6500.0f;
                    } else {
                        const float span = 15000.0f / static_cast<float>(totalFwdSq);
                        ord.fwdLatMinCm  = -7500.0f + span * static_cast<float>(fwdSeen);
                        ord.fwdLatMaxCm  = ord.fwdLatMinCm + span;
                    }
                    fwdSeen++;
                } else if (ord.task == SquadTask::DefTankScreen) {
                    ord.escortSide = (defIdx % 2 == 0) ? 1 : -1;
                    if (td.defPlaybook == DefPlaybook::ArmorAnchorDefense && td.hasDefTank) {
                        ord.taskAnchorPos = td.defTankPos;
                        ord.hasTaskAnchor = true;
                    } else {
                        const int outerIdx = std::max(0, defIdx - 1);
                        ord.taskAnchorPos  = computePerimAnchor(outerIdx, 0.0f);
                        ord.hasTaskAnchor  = true;
                    }
                } else if (ord.task == SquadTask::DefCounterPush) {
                    // Push 75..118m outward toward exposed enemy attack GR, staging cluster, or own perimeter fan sector!
                    const float sideSign = (counterSeen % 2 == 0) ? 1.0f : -1.0f;
                    FVector rawCp{};
                    if (hasExposedDefEnemyGr && counterSeen == 0) {
                        const float dx = exposedDefEnemyGr.X - sector.pos.X;
                        const float dy = exposedDefEnemyGr.Y - sector.pos.Y;
                        const float d  = std::max(1.0f, std::hypot(dx, dy));
                        const float pushD = std::clamp(d, 7000.0f, 11500.0f);
                        rawCp = { sector.pos.X + (dx / d) * pushD, sector.pos.Y + (dy / d) * pushD, sector.pos.Z };
                    } else if (hasCounterStageTarget) {
                        const float dx = counterStageTarget.X - sector.pos.X;
                        const float dy = counterStageTarget.Y - sector.pos.Y;
                        const float d  = std::max(1.0f, std::hypot(dx, dy));
                        const float pushD = std::clamp(d * 0.80f, 7000.0f, 11500.0f);
                        rawCp = { sector.pos.X + (dx / d) * pushD + defCx * (sideSign * 1800.0f * static_cast<float>(counterSeen)),
                                  sector.pos.Y + (dy / d) * pushD + defCy * (sideSign * 1800.0f * static_cast<float>(counterSeen)),
                                  sector.pos.Z };
                    } else {
                        const int outerIdx = std::max(0, defIdx - 1);
                        const auto& fan = kDefPerimFan[outerIdx % kDefPerimFanCount];
                        const float pushD = std::clamp(fan.radiusCm + 1200.0f, 8200.0f, 14800.0f);
                        const float ang = defFrontYaw + fan.relAngleRad;
                        rawCp = { sector.pos.X + std::cos(ang) * pushD,
                                  sector.pos.Y + std::sin(ang) * pushD,
                                  sector.pos.Z };
                    }
                    ord.taskAnchorPos = ProjectOrderPoint(rawCp, 900.0f);
                    ord.hasTaskAnchor = true;
                    counterSeen++;
                } else if (ord.task == SquadTask::DefDisperse) {
                    // Shift 35..55m perpendicular to strike yaw out of the blast corridor (keep anchor steady across 1Hz ticks)
                    if (prevTask == SquadTask::DefDisperse && prevHasTaskAnchor &&
                        (!td.hasDisperseStrike || !IsPointInStrikeBox(prevTaskAnchor, td.disperseStrike, 600.0f))) {
                        ord.taskAnchorPos = prevTaskAnchor;
                        ord.hasTaskAnchor = true;
                    } else {
                        const float pX = -std::sin(td.disperseYawRad);
                        const float pY =  std::cos(td.disperseYawRad);
                        float side = (defIdx % 2 == 0) ? 1.0f : -1.0f;
                        if (td.hasDisperseStrike) {
                            const float rx = sq.leaderPos.X - td.disperseStrike.centerX;
                            const float ry = sq.leaderPos.Y - td.disperseStrike.centerY;
                            const float proj = rx * pX + ry * pY;
                            if (std::fabs(proj) > 300.0f) side = (proj >= 0.0f) ? 1.0f : -1.0f;
                        }
                        const float shiftCm = 4200.0f + static_cast<float>(defIdx % 3) * 600.0f; // 42..54m
                        const FVector basePt = (Dist2D(sq.leaderPos, sector.pos) < 12000.0f) ? sq.leaderPos : sector.pos;
                        FVector dispPt{ basePt.X + pX * side * shiftCm, basePt.Y + pY * side * shiftCm, sector.pos.Z };
                        if (td.hasDisperseStrike && IsPointInStrikeBox(dispPt, td.disperseStrike, 800.0f)) {
                            dispPt.X += pX * side * 2200.0f;
                            dispPt.Y += pY * side * 2200.0f;
                        }
                        ord.taskAnchorPos = ProjectOrderPoint(dispPt, 900.0f);
                        ord.hasTaskAnchor = true;
                    }
                }
                defIdx++;
            }
        }

        // Main push lane = lane (-1, 0, +1) carrying the largest attacking force (default Center 0)
        int mainLane = 0;
        int bestWeight = laneSquadWeight[1];
        if (laneSquadWeight[0] > bestWeight) { bestWeight = laneSquadWeight[0]; mainLane = -1; }
        if (laneSquadWeight[2] > bestWeight) { mainLane = 1; }
        td.mainPushLane = mainLane;

        // Bidirectional Combined-Arms Blackboard (runs regardless of TankIgnoreArmor!):
        //   1. Infantry -> Tank HE Fire Support Request: pinned/high-suppression squad in contact requests HE
        {
            float bestReqPrio = 0.0f;
            FVector bestReqPos{};
            for (const int plat : units) {
                auto sqIt = g_dir.squads.find(SquadKey(t, plat));
                if (sqIt == g_dir.squads.end()) continue;
                const auto& sq = sqIt->second;
                if (now >= sq.contactUntil) continue;
                float avgSupp = 0.0f;
                int suppN = 0;
                for (const auto& a : actors) {
                    if (a.team != t || !a.isBot || a.platoonIdx != plat) continue;
                    auto bit = g_bots.find(a.pawn);
                    if (bit != g_bots.end()) { avgSupp += bit->second.suppression; suppN++; }
                }
                if (suppN > 0) avgSupp /= static_cast<float>(suppN);
                if (avgSupp >= 18.0f || td.pressureSec >= 6.0f || sq.order.task == SquadTask::AtkSuppress) {
                    const float dObj = td.hasAtk ? Dist2D(sq.contactZone, td.atk.pos) : 12000.0f;
                    const float prio = avgSupp * 2.0f + static_cast<float>(suppN) * 6.0f +
                                       std::max(0.0f, 18000.0f - dObj) * 0.004f;
                    if (prio > bestReqPrio) {
                        bestReqPrio = prio;
                        bestReqPos  = sq.contactZone;
                    }
                }
            }
            if (bestReqPrio > 0.0f) {
                g_infFireReq[t].active    = true;
                g_infFireReq[t].pos[0]    = bestReqPos.X;
                g_infFireReq[t].pos[1]    = bestReqPos.Y;
                g_infFireReq[t].pos[2]    = bestReqPos.Z;
                g_infFireReq[t].priority  = bestReqPrio;
                g_infFireReq[t].expiresAt = now + 14.0f;
            } else if (now >= g_infFireReq[t].expiresAt) {
                g_infFireReq[t].active = false;
            }
        }
        //   2. Tank -> Infantry AT Threat Help Request: nearest eligible squad sweeps AT threat off friendly tank
        if (g_tankAtReq[t].active && now < g_tankAtReq[t].expiresAt) {
            const FVector tPos{ g_tankAtReq[t].tankPos[0], g_tankAtReq[t].tankPos[1], g_tankAtReq[t].tankPos[2] };
            const FVector hPos{ g_tankAtReq[t].threatPos[0], g_tankAtReq[t].threatPos[1], g_tankAtReq[t].threatPos[2] };
            SquadState* bestEscortSq = nullptr;
            float bestEscortDist = 17500.0f; // within 175m of damaged tank
            for (const int plat : units) {
                auto sqIt = g_dir.squads.find(SquadKey(t, plat));
                if (sqIt == g_dir.squads.end()) continue;
                auto& sq = sqIt->second;
                if (sq.order.task == SquadTask::DefCore ||
                    sq.order.task == SquadTask::DefDisperse ||
                    sq.order.task == SquadTask::AtkInfiltrate ||
                    sq.order.holdForFriendlyBomb) continue;
                const float d = Dist2D(sq.leaderPos, tPos);
                if (d < bestEscortDist) {
                    bestEscortDist = d;
                    bestEscortSq   = &sq;
                }
            }
            if (bestEscortSq) {
                bestEscortSq->order.taskAnchorPos = ProjectOrderPoint(hPos, 900.0f);
                bestEscortSq->order.hasTaskAnchor = true;
                bestEscortSq->contactZone         = hPos;
                bestEscortSq->contactUntil        = std::max(bestEscortSq->contactUntil, now + 8.0f);
            }
        } else if (g_tankAtReq[t].active && now >= g_tankAtReq[t].expiresAt) {
            g_tankAtReq[t].active = false;
        }

        UpdateManeuvers(t, units, now);

        // Track first post-freeze active movement tick so Pre-Match frozen waves never contaminate defDist telemetry
        if (g_dir.matchActiveAt < 0.0f) {
            int activeMovers = 0;
            for (const auto& a : actors) {
                if (a.isBot && a.health > 0.0f && std::hypot(a.vel.X, a.vel.Y) > 65.0f) {
                    if (++activeMovers >= 4) {
                        g_dir.matchActiveAt = now;
                        break;
                    }
                }
            }
        }

        // Automated 45-Map QA Telemetry: emit compact steady-state defense-distribution summary every ~10s
        // (skip Pre-Match freeze & first 14s spawn ramp so settledOut & gr10mMax measure true deployed posture!)
        if (td.hasDef && g_dir.matchActiveAt >= 0.0f && (now - g_dir.matchActiveAt) >= 14.0f &&
            now >= td.nextDefDistLogAt && g_log) {
            int defTotal = 0, defInCirc = 0, defOuter = 0, defFar = 0;
            int settledTot = 0, settledOut = 0;
            for (const auto& a : actors) {
                if (!a.isBot || a.team != t || a.health <= 0.0f) continue;
                auto sqIt = g_dir.squads.find(SquadKey(t, a.platoonIdx));
                if (sqIt == g_dir.squads.end() || sqIt->second.order.role != SquadRole::Defend) continue;
                defTotal++;
                const float d = Dist2D(a.pos, td.def.pos);
                if (d <= 2200.0f) defInCirc++;
                else if (d >= 3500.0f && d <= 12000.0f) defOuter++;
                else if (d > 12000.0f) defFar++;
                auto bit = g_bots.find(a.pawn);
                if (bit != g_bots.end() && (now - bit->second.bornAt) >= 14.0f) {
                    settledTot++;
                    if (d >= 3500.0f) settledOut++;
                }
            }
            if (defTotal >= 6 && settledTot >= 6) {
                td.nextDefDistLogAt = now + 10.0f;
                int gr10mMax = 0;
                for (const auto& gr : g_activeGarrisons) {
                    if (gr.team != t || Dist2D(gr.pos, td.def.pos) > 4500.0f) continue;
                    int cnt = 0;
                    for (const auto& a : actors) {
                        if (!a.isBot || a.team != t || a.health <= 0.0f) continue;
                        auto bit = g_bots.find(a.pawn);
                        if (bit != g_bots.end() && (now - bit->second.bornAt) < 6.0f) continue; // ignore fresh spawn wave ring
                        if (Dist2D(a.pos, gr.pos) <= 1050.0f) cnt++;
                    }
                    if (cnt > gr10mMax) gr10mMax = cnt;
                }
                const float settledPct = 100.0f * static_cast<float>(settledOut) / static_cast<float>(settledTot);
                g_log("Director defDist: team=%u total=%d inCircle=%d outer35_120=%d far120=%d gr10mMax=%d settledOut=%.1f%% alert=%u defPb=%s",
                      static_cast<unsigned>(t), defTotal, defInCirc, defOuter, defFar, gr10mMax, settledPct,
                      static_cast<unsigned>(td.defAlertLevel), DefPlaybookName(td.defPlaybook));
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Combat: 220m-280m Sighting + Suppressive Native Weapon Fire
// ---------------------------------------------------------------------------
void PressBotTrigger(const LivingActor& a, BotRuntime& br, const FVector* humanPos) {
    (void)humanPos;
    // Mirror AShooterCharacter::OnStartFirePrimary: set bWantsToFirePrimary (+0x624 bit 0x04) on bot pawn
    // BEFORE ServerStartFire_Impl so AShooterCharacter::Tick -> TickWeaponFire (0x00BCFA60) does NOT kill
    // native continuous refire on frame N+1! Also clear prone micro-drift and bot-only StopFire flags.
    SetBotWantsToFirePrimary(a.pawn, true);
    ZeroProneMicroVelocity(a, 900.0f);
    SanitizeBotAutoWeaponFlags(a.weapon);
    if (IsValidUObject(g_lastWorld)) {
        EnsureBotAdsDelayReady(a, br, g_lastWorld);
    }

    // R21: Pure vanilla 3P gunfire audio — never null/restore fire cues or mutate MuzzleAudio volumes.
    SilenceBot1PWeaponFoley(a.weapon, br);
    g_fnWeapStartFire(a.weapon, 1);
    g_actorLastFiredAt[a.pawn] = g_simTime;
}

float GetWeaponShotIntervalSec(void* weapon) {
    if (!IsValidUObject(weapon)) return 0.095f;
    // Verified AShooterWeapon::TimeBetweenShots at +0x3E8 (+0x3E4 was InitialClips!); MG42 = 0.050s (1200 RPM)
    const float tbs = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(weapon) + 0x3E8);
    if (std::isfinite(tbs) && tbs >= 0.035f && tbs <= 0.25f) return tbs;
    return 0.095f;
}

void ReleaseBotTrigger(const LivingActor& a, BotRuntime& br) {
    if (br.firing) StopBotFire(a.weapon, br, &a.pos, IsMachineGunRole(a), a.pawn);
    else           SetBotWantsToFirePrimary(a.pawn, false);
}

// Bulletproof C++ continuous-fire refire driver for active MachineGun / FullAuto bursts:
//   * Keeps bWantsToFirePrimary (+0x624 bit 0x04) held, zeros prone micro-velocity, refreshes firing timestamp.
//   * Under normal operation, native TimerHandle_HandleFiring (+0x648) drains rounds every TimeBetweenShots (+0x3E8)
//     and this function does zero extra kicks (driverKicks == 0).
//   * If native refire EVER stalls (CurrentState != 1 OR no clip drain within max(0.075f, 1.5f * TimeBetweenShots)
//     while HasAmmo && !reloading), directly drives continuous shots at exact native TimeBetweenShots (+0x3E8) cadence
//     via HandleFiring (0x00E4C380) / ServerStartFire_Impl WITHOUT mutating +0x3E8 and preserving smooth looped 3D audio!
void DriveContinuousAutoFire(const LivingActor& a, BotRuntime& br, float now, const FVector* humanPos) {
    if (!br.firing || !IsValidUObject(a.weapon) || a.weapon != br.burstWeapon) return;
    if (!IsBotOwnedWeaponInstance(a.weapon)) return;

    auto* wb = reinterpret_cast<uint8_t*>(a.weapon);
    SetBotWantsToFirePrimary(a.pawn, true);
    ZeroProneMicroVelocity(a, 900.0f);
    g_actorLastFiredAt[a.pawn] = now;

    const int botMode = std::clamp(g_cfg.botAmmoMode, 0, 2);
    const int32_t curClip = GetWeaponClipAmmo(a.weapon);
    const bool hasAmmo = g_fnWeapHasAmmo ? g_fnWeapHasAmmo(a.weapon) : (curClip > 0);
    const bool overheated = ((*(wb + 0x790) & 0x01u) != 0u) && ((*(wb + 0x784) & 0x01u) != 0u);
    if (!hasAmmo || IsBotWeaponReloading(a, br) || br.outOfAmmo || overheated ||
        (botMode != 2 && curClip <= 0)) {
        ReleaseBotTrigger(a, br);
        return;
    }

    const uint8_t curState = *(wb + 0x5E4); // 1 = Firing
    const float tbs = GetWeaponShotIntervalSec(a.weapon);
    const float stallThresh = std::max(0.075f, 1.5f * tbs);
    const bool stalled = (curState != 1u) || ((now - br.burstLastDrainAt) >= stallThresh);
    if (!stalled || now < br.burstNextKickAt) return;

    // Clear spread bloom and ensure bot-only state guards are intact before driving the stalled shot
    *reinterpret_cast<float*>(wb + 0x3B8) = 0.0f;
    if ((*(wb + 0x5D4) & 0x05u) == 0u) *(wb + 0x5D4) |= 0x01u;
    if (curClip > 0 && *(wb + 0x5FB) == 0u && (*(wb + 0x71C) & 2u) == 0u) *(wb + 0x5FB) = 1u;
    SanitizeBotAutoWeaponFlags(a.weapon);
    if (IsValidUObject(g_lastWorld)) {
        EnsureBotAdsDelayReady(a, br, g_lastWorld);
    }

    (void)humanPos;
    SilenceBot1PWeaponFoley(a.weapon, br);
    const int32_t clipPre = GetWeaponClipAmmo(a.weapon);
    if (curState == 1u && *(wb + 0x5D0) != 0u && g_fnWeapHandleFiring) {
        // Already in Firing state: invoke HandleFiring directly so looped MG42/SMG audio stays 100% seamless!
        g_fnWeapHandleFiring(a.weapon);
    } else if (g_fnWeapStartFire) {
        g_fnWeapStartFire(a.weapon, 1);
        if (GetWeaponClipAmmo(a.weapon) >= clipPre && *(wb + 0x5E4) == 1u &&
            *(wb + 0x5D0) != 0u && g_fnWeapHandleFiring) {
            g_fnWeapHandleFiring(a.weapon);
        }
    }

    SampleBurstClipDrain(a.weapon, br, now);
    br.burstNextKickAt = now + tbs;
    br.burstDriverKicks++;
}

// Compute burst hold duration & inter-burst pause bounds for MG / FullAuto weapons based on
// `g_cfg.autoBurstIntervalSec` (0 = sustained continuous fire; 1..10 = tactical burst-fire centered on N sec, default 4 -> 3.0..5.0s).
struct AutoBurstTiming {
    float holdMin  = 0.35f;
    float holdMax  = 0.75f;
    float pauseMin = 3.0f;
    float pauseMax = 5.0f;
};

AutoBurstTiming ComputeAutoBurstTiming(WeaponClass wc, bool suppressive, float targetDistM,
                                       float shotIntervalSec, int burstIntervalSec, float fireRateScale) {
    const float rate = std::clamp(fireRateScale, 0.25f, 3.0f);
    const int   ival = std::clamp(burstIntervalSec, 0, 10);
    const float tbs  = std::clamp(shotIntervalSec, 0.035f, 0.25f);
    AutoBurstTiming out{};

    if (ival == 0) {
        // Sustained / continuous fire mode (legacy intense auto/MG fire):
        //   MG: 4.0..8.0s hold / 0.15..0.35s pause; SMG/AR: 1.2..2.2s hold / 0.30..0.60s pause
        const float burstLenScale = std::clamp(0.75f + 0.25f * rate, 0.80f, 1.35f);
        if (wc == WeaponClass::MachineGun) {
            out.holdMin  = std::clamp(4.0f * burstLenScale, 3.5f, 10.0f);
            out.holdMax  = std::clamp(8.0f * burstLenScale, 6.0f, 12.0f);
            out.pauseMin = std::clamp(0.15f / rate, 0.06f, 0.75f);
            out.pauseMax = std::clamp(0.35f / rate, 0.12f, 1.50f);
        } else if (suppressive) {
            const float hMin = std::clamp(12.0f * tbs, 1.20f, 1.80f);
            const float hMax = std::clamp(22.0f * tbs, 1.80f, 2.20f);
            out.holdMin  = std::clamp(hMin * burstLenScale, 1.00f, 2.40f);
            out.holdMax  = std::clamp(hMax * burstLenScale, out.holdMin + 0.15f, 2.80f);
            out.pauseMin = std::clamp(0.35f / rate, 0.12f, 1.80f);
            out.pauseMax = std::clamp(0.65f / rate, 0.22f, 3.00f);
        } else {
            const float hMin = std::clamp(((targetDistM < 25.0f) ? 14.0f : 12.0f) * tbs, 1.20f, 1.80f);
            const float hMax = std::clamp(((targetDistM < 25.0f) ? 24.0f : 20.0f) * tbs, 1.80f, 2.20f);
            out.holdMin  = std::clamp(hMin * burstLenScale, 1.00f, 2.40f);
            out.holdMax  = std::clamp(hMax * burstLenScale, out.holdMin + 0.15f, 2.80f);
            out.pauseMin = std::clamp(0.30f / rate, 0.10f, 1.60f);
            out.pauseMax = std::clamp(0.60f / rate, 0.20f, 2.80f);
        }
        return out;
    }

    // Crisp tactical burst-fire mode (AutoBurstInterval = 1..10, default 4 -> exact 3.0..5.0s pause at BotFireRate=100%):
    const float burstLenMild = std::clamp(0.85f + 0.15f * rate, 0.85f, 1.20f);
    const float burstRateDiv = std::sqrt(rate);
    const float basePauseMin = std::max(0.6f, static_cast<float>(ival) - 1.0f);
    const float basePauseMax = static_cast<float>(ival) + 1.0f;

    if (wc == WeaponClass::MachineGun) {
        // Short controlled belt burst (~0.55..1.25s, ~11..25 rds on MG42) + [max(0.6, N-1)..N+1] / sqrt(rate) pause
        out.holdMin = std::clamp(0.55f * burstLenMild, 0.45f, 1.30f);
        out.holdMax = std::clamp(1.25f * burstLenMild, out.holdMin + 0.15f, 1.50f);
        const float cqbScale = (!suppressive && targetDistM < 18.0f) ? 0.65f : 1.0f;
        out.pauseMin = std::clamp((basePauseMin * cqbScale) / burstRateDiv, 0.40f, 20.0f);
        out.pauseMax = std::clamp((basePauseMax * cqbScale) / burstRateDiv, out.pauseMin + 0.20f, 22.0f);
    } else if (suppressive) {
        // Crisp SMG/AR suppressive burst (~0.35..0.75s, ~4..10 rds) + configured burst pause
        const float hMin = std::clamp(4.0f * tbs, 0.35f, 0.55f);
        const float hMax = std::clamp(10.0f * tbs, 0.55f, 0.75f);
        out.holdMin  = std::clamp(hMin * burstLenMild, 0.30f, 0.80f);
        out.holdMax  = std::clamp(hMax * burstLenMild, out.holdMin + 0.10f, 0.90f);
        out.pauseMin = std::clamp(basePauseMin / burstRateDiv, 0.40f, 20.0f);
        out.pauseMax = std::clamp(basePauseMax / burstRateDiv, out.pauseMin + 0.20f, 22.0f);
    } else {
        // Crisp SMG/AR direct burst (~0.30..0.75s, CQB <20m ~0.40..0.85s); emergency CQB <18m uses 0.55x pause
        const bool isCqbHold = (targetDistM < 20.0f);
        const float minFloor = isCqbHold ? 0.40f : 0.30f;
        const float maxCeil  = isCqbHold ? 0.85f : 0.75f;
        const float hMin = std::clamp((isCqbHold ? 6.0f : 4.0f) * tbs, minFloor, maxCeil - 0.15f);
        const float hMax = std::clamp((isCqbHold ? 11.0f : 10.0f) * tbs, hMin + 0.15f, maxCeil);
        out.holdMin  = std::clamp(hMin * burstLenMild, minFloor * 0.85f, maxCeil);
        out.holdMax  = std::clamp(hMax * burstLenMild, out.holdMin + 0.10f, maxCeil * 1.15f);
        const float cqbScale = (targetDistM < 18.0f) ? 0.55f : 1.0f;
        out.pauseMin = std::clamp((basePauseMin * cqbScale) / burstRateDiv, 0.35f, 20.0f);
        out.pauseMax = std::clamp((basePauseMax * cqbScale) / burstRateDiv, out.pauseMin + 0.20f, 22.0f);
    }
    return out;
}

// Weapon-state-aware trigger discipline (NEVER mutates native TimeBetweenShots +0x3E8; scales trigger cadence/pause):
//   * bolt/manual weapons (+0x3D0 & 0x11 == 0x10) need a trigger pulse to chamber (+0x5FB) before each shot
//   * AutoBurstInterval == 0: sustained/continuous MG (4..8s hold / 0.15..0.35s pause) & SMG/AR (1.2..2.2s / 0.3..0.6s)
//   * AutoBurstInterval 1..10 (default 4): crisp tactical MG (0.55..1.25s) & SMG/AR (0.30..0.75s; CQB <20m 0.40..0.85s)
//     bursts followed by [max(0.6, N-1)..N+1] / sqrt(BotFireRate) pause (default 3.0..5.0s; 0.55x in emergency CQB <18m)
//   * Semi/Bolt: crisp single pulse, follow-up interval scaled by 1.0 / rate
bool FireController(const LivingActor& a, BotRuntime& br, float now, const FVector* humanPos,
                    bool mgSustained = false, float yawErrDeg = 99.0f,
                    bool autoAreaSupp = false, bool smokeSupp = false) {
    if (!IsValidUObject(a.weapon) || !g_fnWeapStartFire || !g_fnWeapStopFire) return false;
    auto* w = reinterpret_cast<uint8_t*>(a.weapon);
    // Sample clip drain BEFORE TopUpBotAmmo so Mode 2 auto-refills never mask burst rounds!
    SampleBurstClipDrain(a.weapon, br, now);
    TopUpBotAmmo(a.weapon);
    SyncBurstClipAfterTopUp(a.weapon, br);

    // Never fire while reloading, out of ammo, empty clip (BotAmmo != 2), barrel overheated, or forbidden AT weapon!
    const bool isAtWeap  = IsAtLauncherWeapon(a.weapon);
    const bool isAtRifle = IsAtRifleWeapon(a.weapon);
    if (ShouldBlockBotAtWeapon(g_cfg.forbidAiAtWeapons, isAtWeap, isAtRifle)) {
        ReleaseBotTrigger(a, br);
        return false;
    }
    const int botMode = std::clamp(g_cfg.botAmmoMode, 0, 2);
    const int32_t curClip = GetWeaponClipAmmo(a.weapon);
    const bool overheated = ((*(w + 0x790) & 0x01u) != 0u) && ((*(w + 0x784) & 0x01u) != 0u);
    if (IsBotWeaponReloading(a, br) || br.outOfAmmo ||
        (!isAtWeap && botMode != 2 && curClip <= 0) || overheated) {
        ReleaseBotTrigger(a, br);
        return false;
    }

    const WeaponClass wc = ClassifyWeapon(a.weapon);
    if (br.firing) {
        if (now >= br.holdUntil) {
            StopBotFire(a.weapon, br, &a.pos, IsMachineGunRole(a), a.pawn);
        } else if (wc == WeaponClass::MachineGun || wc == WeaponClass::FullAuto) {
            DriveContinuousAutoFire(a, br, now, humanPos);
        }
        return false;
    }
    if (now < br.nextShotAt) return false;
    const bool manual      = ((*reinterpret_cast<const uint32_t*>(w + 0x3D0)) & 0x11u) == 0x10u;
    const bool chambered   = *(w + 0x5FB) != 0;
    const bool chamberBusy = (*(w + 0x71C) & 2u) != 0;
    const uint8_t state    = *(w + 0x5E4);
    if (manual && !chambered) {
        if (!chamberBusy && state != 3) {
            g_fnWeapStartFire(a.weapon, 1);        // native chamber/bolt cycle (0x00E55530 path)
            g_fnWeapStopFire(a.weapon, 1, true);
        }
        br.nextShotAt = now + 0.10f;
        return false;
    }
    if (state >= 2) { br.nextShotAt = now + 0.08f; return false; } // chambering / reloading / equipping
    // Reset accumulated weapon spread bloom (+0x3B8) before each trigger pull so native ADS spread
    // stays crisp instead of saturating to max cone across prolonged firefights.
    *reinterpret_cast<float*>(w + 0x3B8) = 0.0f;

    const float shotInterval = GetWeaponShotIntervalSec(a.weapon);
    const uint32_t diagFlags3D0 = *reinterpret_cast<const uint32_t*>(w + 0x3D0);
    const float    diagTbs      = *reinterpret_cast<const float*>(w + 0x3E8);
    const uint8_t  diagRefire   = *(w + 0x3F0);
    const int32_t  clipBefore   = GetWeaponClipAmmo(a.weapon);

    PressBotTrigger(a, br, humanPos);
    br.firing              = true;
    br.burstWeapon         = a.weapon;
    br.burstStartClip      = clipBefore;
    br.burstClipPrev       = clipBefore;
    br.burstAccumRounds    = 0;
    br.burstStartedAt      = now;
    br.burstLastDrainAt    = now;
    br.burstNextKickAt     = now + shotInterval;
    br.burstDriverKicks    = 0;
    br.burstDiagFlags3D0   = diagFlags3D0;
    br.burstDiagTbs        = diagTbs;
    br.burstDiagRefire     = diagRefire;
    br.burstDiagStartState = *(w + 0x5E4);
    br.burstFollowThrough  = false;
    SampleBurstClipDrain(a.weapon, br, now);

    br.consecutiveShots = std::min(8, br.consecutiveShots + 1);
    const float dm = br.targetDist * 0.01f;
    const float diffScale = std::clamp(g_cfg.difficulty, 0.4f, 3.0f);
    const float hiDiff = GetHighDiffAlpha();
    const float rate = GetBotFireRateScale();
    const int burstInterval = GetAutoBurstIntervalSec();

    if (br.consecutiveShots == 2 && hiDiff > 0.0f && (wc == WeaponClass::MachineGun || wc == WeaponClass::FullAuto)) {
        br.nextJitterAt = now;
    }

    if (mgSustained || wc == WeaponClass::MachineGun) {
        const bool isSupp = mgSustained || autoAreaSupp || smokeSupp;
        const AutoBurstTiming bt = ComputeAutoBurstTiming(WeaponClass::MachineGun, isSupp, dm, shotInterval, burstInterval, rate);
        const float holdDur  = bt.holdMin + Rand01() * (bt.holdMax - bt.holdMin);
        const float pauseDur = bt.pauseMin + Rand01() * (bt.pauseMax - bt.pauseMin);
        if (smokeSupp)       br.burstKind = BurstKind::SmokeSuppress;
        else if (mgSustained || autoAreaSupp) br.burstKind = BurstKind::MgSuppress;
        else                 br.burstKind = BurstKind::MgDirect;
        br.holdUntil        = now + holdDur;
        br.nextShotAt       = br.holdUntil + pauseDur;
        br.mgBurstStartedAt = now;
    } else if (autoAreaSupp || smokeSupp) {
        const AutoBurstTiming bt = ComputeAutoBurstTiming(WeaponClass::FullAuto, true, dm, shotInterval, burstInterval, rate);
        const float holdDur  = bt.holdMin + Rand01() * (bt.holdMax - bt.holdMin);
        const float pauseDur = bt.pauseMin + Rand01() * (bt.pauseMax - bt.pauseMin);
        br.burstKind  = smokeSupp ? BurstKind::SmokeSuppress : BurstKind::AutoSuppress;
        br.holdUntil  = now + holdDur;
        br.nextShotAt = br.holdUntil + pauseDur;
        if (autoAreaSupp && !smokeSupp) g_stats.autoSuppShots++;
    } else if (wc == WeaponClass::FullAuto) {
        const AutoBurstTiming bt = ComputeAutoBurstTiming(WeaponClass::FullAuto, false, dm, shotInterval, burstInterval, rate);
        const float holdDur  = bt.holdMin + Rand01() * (bt.holdMax - bt.holdMin);
        const float pauseDur = bt.pauseMin + Rand01() * (bt.pauseMax - bt.pauseMin);
        br.burstKind  = BurstKind::AutoDirect;
        br.holdUntil  = now + holdDur;
        br.nextShotAt = br.holdUntil + pauseDur;
    } else {
        // Semi-auto & bolt-action marksman: crisp single trigger pulse; follow-up interval scaled by 1.0 / rate
        const float legacyBase = (dm < 15.0f ? 0.14f : (dm < 40.0f ? 0.24f : (dm < 120.0f ? 0.42f : 0.68f))) /
                                 std::sqrt(std::min(diffScale, 1.6f));
        const float legacyRec  = legacyBase + Rand01() * (legacyBase * 0.60f);
        const float hiRec      = (dm < 80.0f ? 0.12f : (dm < 150.0f ? 0.16f : 0.20f)) + Rand01() * 0.06f;
        const float rawRec     = legacyRec + (hiRec - legacyRec) * hiDiff;
        const float pauseDur   = std::clamp(rawRec / rate, 0.06f, 3.50f);
        br.burstKind  = BurstKind::None;
        br.holdUntil  = now + 0.06f + Rand01() * 0.04f;
        br.nextShotAt = br.holdUntil + pauseDur;
    }

    if (wc == WeaponClass::MachineGun || wc == WeaponClass::FullAuto) g_stats.autoShots++;
    else g_stats.semiShots++;
    if (!br.reactRecorded && br.firstSeenTargetAt > 0.0f && !mgSustained && !autoAreaSupp && !smokeSupp) {
        const float rlat = now - br.firstSeenTargetAt;
        if (rlat >= 0.0f && rlat < 5.0f) {
            g_stats.reactSamples++;
            g_stats.reactSumSec += static_cast<double>(rlat);
        }
        br.reactRecorded = true;
    }
    if (br.targetIsHuman && !mgSustained && !autoAreaSupp && !smokeSupp) {
        const float distCm = std::max(150.0f, br.targetDist);
        const float lateralErrCm = std::sin(std::min(45.0f, yawErrDeg) * kDegRad) * distCm;
        if (yawErrDeg < 2.2f || lateralErrCm < 42.0f) {
            g_stats.humanNearHits++;
        }
    }
    g_stats.shotsTriggered++;
    return true;
}

float EyeZ(const LivingActor& x)    { return x.stance == 2 ? x.pos.Z - 8.0f  : x.pos.Z + x.hh * 0.72f; }
float MuzzleZ(const LivingActor& x) { return x.stance == 2 ? x.pos.Z - 10.0f : x.pos.Z + x.hh * 0.56f; }
float ChestZ(const LivingActor& x)  { return x.stance == 2 ? x.pos.Z - 12.0f : x.pos.Z + x.hh * 0.44f; }

// ---------------------------------------------------------------------------
// Open-Source UE4 FPS Tactical AI (ShooterGame + mtrebi/AI_FPS + EQS on Recast/Detour)
//   * No 200-300m open-field plinking: weapon-role FPS sight ranges (78m SMG / 105m Rifle / 145m MG)
//   * Multi-sense UAIPerception model: 110-deg FOV vision + 85m gunshot hearing + 360-deg damage reaction
//   * EQS NavMesh Tactical Cover & Flank scoring via dtNavMeshQuery (HLLNav::SampleTacticalPoints)
//   * 6-State Tactical FSM driven by DetourCrowd (dtCrowd):
//       0 = Advance, 1 = EngageCover, 2 = AssaultFlank, 3 = HuntLKP, 4 = ClearStrongpoint, 5 = SuppressSmoke
// ---------------------------------------------------------------------------
bool IsCloseAssaultRole(const LivingActor& a) {
    // PlayerRole values match the infantry roster created in main.lua.
    if (a.role == 6) return false; // HeavyMachineGunner
    if (a.role == 1 || a.role == 2 || a.role == 8) return true;
    return ClassifyWeapon(a.weapon) == WeaponClass::FullAuto;
}

float GetBotSightRangeCm(const LivingActor& a, const BotRuntime& br, bool underFire) {
    // Interpolate cleanly from 140% baseline up to 300% weapon-role base sight ranges:
    //   At 300%: SMG/Assault 120m, Rifle/Officer 175m, MG 230m, Sniper 260m.
    const float sightAlpha = GetSightDiffAlpha();
    if (IsSniperRole(a)) {
        const float base140 = (br.inHoldZone || underFire) ? 14800.0f : 13200.0f;
        return base140 + (26000.0f - base140) * sightAlpha;
    }
    if (IsMachineGunRole(a)) {
        const float base140 = (br.inHoldZone || underFire) ? 14800.0f : 13200.0f;
        return base140 + (23000.0f - base140) * sightAlpha;
    }
    if (IsCloseAssaultRole(a) && !IsAutoRifleWeapon(a.weapon)) {
        const float base140 = (br.inHoldZone || underFire) ? 9600.0f : 7800.0f;
        return base140 + (12000.0f - base140) * sightAlpha;
    }
    const float base140 = (br.inHoldZone || underFire) ? g_cfg.sightRangeDefendCm : g_cfg.sightRangeMarchCm;
    return base140 + (17500.0f - base140) * sightAlpha;
}

// EQS-style Tactical Cover Search on live Recast/Detour NavMesh (inspired by mtrebi/AI_FPS):
// Samples reachable walkable dtNavMesh points 2.8m-7.5m around the bot and scores each candidate on:
//   1. Low crouch-height occlusion toward the threat (sandbags, low walls, window sills, trench lips)
//   2. Standing peek-height line-of-fire to the threat (true peekable cover!)
//   3. Spacing away from squadmates' claimed cover spots (no stacking!)
void TryFindCover(void* world, const LivingActor& a, BotRuntime& br, const LivingActor& t,
                  const std::vector<LivingActor>& actors, float now, int& traceBudget,
                  bool underFire, float lodCooldownScale = 1.0f, float maxSearchRadCm = 850.0f) {
    if (br.hasCover) {
        const float dc = Dist2D(br.coverPoint, a.pos);
        const bool reached = dc < 185.0f;
        if (now > br.coverExpireAt || dc > 1800.0f || (!reached && now > br.coverReachBy)) {
            br.hasCover = false;
        } else {
            return;
        }
    }
    if (now < br.coverSearchAt || traceBudget < 4) return;
    if (br.targetDist < 800.0f) return; // <8m point-blank CQB: fight/flank instead of hiding
    if (!underFire && br.suppression <= 30.0f && (now - br.engageStartAt) < 0.25f) return;
    br.coverSearchAt = now + (1.0f + Rand01() * 0.65f) * lodCooldownScale;

    // 1. Test current spot FIRST (already behind a wall/hedgerow/sandbag!) plus up to 6 NavMesh tactical points
    HLLNav::Vec3 navPts[7]{};
    const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };
    navPts[0] = feet;
    const float searchRad = std::clamp(maxSearchRadCm, 350.0f, 850.0f);
    int nNav = HLLNav::SampleTacticalPoints(feet, 200.0f, searchRad, g_rngState, navPts + 1, 6);
    int nCand = 1 + nNav;
    if (nNav == 0) {
        const float toT = std::atan2(t.pos.Y - a.pos.Y, t.pos.X - a.pos.X);
        static constexpr float kAng[4] = { 0.55f, -0.55f, 1.25f, -1.25f };
        for (int i = 0; i < 4; ++i) {
            const float ang = toT + kAng[i] * br.sideSign;
            navPts[nCand++] = { a.pos.X + std::cos(ang) * 420.0f, a.pos.Y + std::sin(ang) * 420.0f, feet.Z };
        }
    }

    const FVector tgtChest{ t.pos.X, t.pos.Y, ChestZ(t) };
    float bestScore = -1e9f;
    FVector bestPt{};
    bool foundBest = false;

    const float coverSepCm = (g_cfg.enableDispersion && a.team != 0 &&
        g_dir.squads[SquadKey(a.team, a.platoonIdx)].order.role == SquadRole::Defend) ? 620.0f : 480.0f;
    int tested = 0;
    for (int i = 0; i < nCand && traceBudget >= 2 && tested < 5; ++i) {
        const FVector candFloor{ navPts[i].X, navPts[i].Y, navPts[i].Z };
        // Reject cover spots already occupied OR claimed as coverPoint by a friendly teammate (prevents corner stacking!)
        bool occupied = false;
        if (i > 0) {
            for (const auto& f : actors) {
                if (f.team != a.team || f.pawn == a.pawn) continue;
                if (Dist2D(f.pos, candFloor) < coverSepCm) {
                    occupied = true;
                    break;
                }
                auto fit = g_bots.find(f.pawn);
                if (fit != g_bots.end() && fit->second.hasCover &&
                    Dist2D(fit->second.coverPoint, candFloor) < coverSepCm) {
                    occupied = true;
                    break;
                }
            }
        }
        if (occupied) continue;

        tested++;
        traceBudget--;
        FHitResult_UE425 hLow{};
        const FVector crouchEye{ candFloor.X, candFloor.Y, candFloor.Z + 92.0f }; // crouched eye above floor
        const bool lowBlocked = LineTrace(world, crouchEye, tgtChest, 3 /*ECC_Visibility*/,
                                          a.pawn, t.pawn, hLow, a.weapon, t.weapon) &&
                                ((hLow.Flags & 1u) != 0) && hLow.Distance < 480.0f;
        if (!lowBlocked) continue; // Not behind local cover!

        float score = 45.0f - Dist2D(a.pos, candFloor) * 0.025f;

        // Bonus if standing up at this cover spot gives a clear peek shot at the threat!
        if (traceBudget > 0) {
            traceBudget--;
            FHitResult_UE425 hHigh{};
            const FVector standEye{ candFloor.X, candFloor.Y, candFloor.Z + 156.0f };
            const bool highBlocked = LineTrace(world, standEye, tgtChest, 3 /*ECC_Visibility*/,
                                               a.pawn, t.pawn, hHigh, a.weapon, t.weapon) &&
                                     ((hHigh.Flags & 1u) != 0) && hHigh.Distance < br.targetDist - 120.0f;
            if (!highBlocked) score += 35.0f; // Ideal low sandbag / window / trench parapet!
            else score += (underFire || br.suppression > 35.0f) ? 20.0f : 10.0f; // Wall/hedgerow corner cover
        }

        if (score > bestScore) {
            bestScore = score;
            bestPt = { candFloor.X, candFloor.Y, candFloor.Z + a.hh };
            foundBest = true;
        }
    }

    if (foundBest) {
        br.coverPoint    = bestPt;
        br.hasCover      = true;
        br.coverReachBy  = now + 7.5f;
        br.coverExpireAt = now + 18.0f;
        g_stats.coverFound++;
    }
}

bool IsTraceHitOnTarget(const FHitResult_UE425& hit, bool blocked, const LivingActor& target) {
    if (!blocked || (hit.Flags & 1u) == 0) return true;
    void* hitAct = (g_fnWeakObjGet && hit.ActorWeak != 0) ? g_fnWeakObjGet(&hit.ActorWeak) : nullptr;
    if (hitAct && (hitAct == target.pawn || hitAct == target.weapon)) return true;
    void* hitComp = (g_fnWeakObjGet && hit.ComponentWeak != 0) ? g_fnWeakObjGet(&hit.ComponentWeak) : nullptr;
    if (IsValidUObject(hitComp)) {
        // UActorComponent::OwnerPrivate (+0xA0)
        void* owner = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(hitComp) + 0xA0);
        if (owner && (owner == target.pawn || owner == target.weapon)) return true;
    }
    return false;
}

bool HasFriendlyInFireCorridor(const LivingActor& a, const std::vector<LivingActor>& actors,
                               float fx, float fy, float maxDist, float halfWidthCm) {
    for (const auto& f : actors) {
        if (f.team != a.team || f.pawn == a.pawn) continue;
        const float fdx = f.pos.X - a.pos.X;
        const float fdy = f.pos.Y - a.pos.Y;
        const float along = fdx * fx + fdy * fy;
        if (along > 30.0f && along < maxDist) {
            const float perp = std::abs(fdx * (-fy) + fdy * fx);
            if (perp < halfWidthCm) return true;
        }
    }
    return false;
}

void TryThrowTacticalSmoke(void* world, const LivingActor& a, BotRuntime& br, SquadState& sq,
                           bool underFire, float now, int& traceBudget) {
    if (!g_fnReleaseGrenadeThrow || now < br.nextSmokeAt || IsNativelyVaulting(a.moveComp)) return;
    if (a.team != 1 && a.team != 2) return;
    if (now < g_teamNextSmokeAt[a.team]) return;
    if (g_activeSmokes.size() >= 6 || traceBudget <= 0) return;

    // Select tactical smoke target: screen an assault on Strongpoint OR blind an active enemy firing line
    // Charging attackers crossing open ground 25..65m from target black circle eagerly pop smoke forward!
    FVector smokeGoal{};
    bool wantSmoke = false;
    if (IsBotAtkCharging(a.team, sq.order)) {
        const float dg = Dist2D(a.pos, sq.order.goal);
        if (dg >= 2500.0f && dg <= (g_dir.isOffensive ? 12500.0f : 6500.0f)) {
            smokeGoal = sq.order.goal;
            wantSmoke = true;
        }
    }
    if (!wantSmoke && br.targetPawn && (underFire || br.targetDist > 2000.0f) && br.targetDist <= 7200.0f) {
        smokeGoal = br.targetPos;
        wantSmoke = true;
    } else if (!wantSmoke && (now - br.lastEnemyAt) < 5.5f) {
        const float d = Dist2D(a.pos, br.lastEnemyPos);
        if (d >= 1600.0f && d <= 6800.0f) { smokeGoal = br.lastEnemyPos; wantSmoke = true; }
    } else if (!wantSmoke && (now - sq.lastContactAt) < 6.0f) {
        const float d = Dist2D(a.pos, sq.lastContactPos);
        if (d >= 1800.0f && d <= 6800.0f) { smokeGoal = sq.lastContactPos; wantSmoke = true; }
    } else if (!wantSmoke && sq.order.hasGoal && sq.order.role == SquadRole::Attack) {
        const float dg = Dist2D(a.pos, sq.order.goal);
        if (dg >= 1800.0f && dg <= 6500.0f) { smokeGoal = sq.order.goal; wantSmoke = true; }
    }
    if (!wantSmoke) return;

    void* gWeap = FindBotSmokeGrenadeWeapon(a.pawn);
    if (!gWeap) {
        br.nextSmokeAt = now + 20.0f; // loadout has no smoke grenade
        return;
    }

    const float dx = smokeGoal.X - a.pos.X;
    const float dy = smokeGoal.Y - a.pos.Y;
    const float dist = std::sqrt(dx * dx + dy * dy);
    if (dist < 1200.0f) return;
    const float nx = dx / dist, ny = dy / dist;
    // Land the smoke screen ~65% of the way toward the enemy / strongpoint edge (18m..38m throw)
    const float throwDist = std::max(1600.0f, std::min(3800.0f, dist * 0.68f));
    const FVector landSpot{ a.pos.X + nx * throwDist, a.pos.Y + ny * throwDist, a.pos.Z };
    if (HasSmokeNearPoint(landSpot, now, 1150.0f)) {
        br.nextSmokeAt = now + 5.0f;
        return;
    }

    // Verify overhead throw arc isn't blocked by an indoor ceiling or doorway lintel
    const FVector throwLoc{ a.pos.X + nx * 58.0f, a.pos.Y + ny * 58.0f, EyeZ(a) + 18.0f };
    traceBudget--;
    FHitResult_UE425 arcHit{};
    const FVector arcCheck{ throwLoc.X + nx * 420.0f, throwLoc.Y + ny * 420.0f, throwLoc.Z + 185.0f };
    if (LineTrace(world, throwLoc, arcCheck, 0 /*ECC_WorldStatic*/, a.pawn, nullptr, arcHit) &&
        (arcHit.Flags & 1u) != 0) {
        br.nextSmokeAt = now + 4.0f;
        return;
    }

    // Keep grenade weapon ammo topped up & ensure MyPawn (+0x3C8) is valid
    auto* gw = reinterpret_cast<uint8_t*>(gWeap);
    if (*reinterpret_cast<void**>(gw + 0x3C8) == nullptr) {
        *reinterpret_cast<void**>(gw + 0x3C8) = a.pawn;
    }
    if (*reinterpret_cast<uint16_t*>(gw + 0x5F6) < 2) *reinterpret_cast<uint16_t*>(gw + 0x5F6) = 4;
    if (*(gw + 0x5FA) < 1) *(gw + 0x5FA) = 1;

    const float cfgSpeed = *reinterpret_cast<const float*>(gw + 0xBB8);
    const float maxSpeed = (std::isfinite(cfgSpeed) && cfgSpeed > 900.0f && cfgSpeed < 3200.0f) ? cfgSpeed : 2050.0f;
    // Ballistic lob at 28 deg pitch (sin(56 deg) = 0.829, UE4 gravity = 980 cm/s^2)
    constexpr float kPitchRad = 28.0f * kDegRad;
    const float reqSpeed = std::sqrt((throwDist * 980.0f) / 0.8290376f);
    const float launchSpeed = std::max(1050.0f, std::min(maxSpeed, reqSpeed));
    const float cosP = std::cos(kPitchRad), sinP = std::sin(kPitchRad);
    const FVector throwVel{ nx * cosP * launchSpeed, ny * cosP * launchSpeed, sinP * launchSpeed };
    const FRotator throwRot{ 28.0f, std::atan2(ny, nx) * kRadDeg, 0.0f };

    g_fnReleaseGrenadeThrow(gWeap, &throwRot, &throwLoc, &throwVel, 0.0f);
    g_pendingSmokeTargets[g_pendingSmokeHead] = { landSpot, now };
    g_pendingSmokeHead = (g_pendingSmokeHead + 1) % static_cast<int>(g_pendingSmokeTargets.size());
    g_teamNextSmokeAt[a.team] = now + 9.5f + Rand01() * 4.0f;
    br.nextSmokeAt = now + 30.0f + Rand01() * 14.0f;
    g_stats.smokesThrown++;
}

// Close-range tactical Frag Grenade (8m..30m):
//   * Uses native ReleaseGrenadeThrow (0x00E5FE20) with strict 8.5m friendly safety radius
//   * 0.55s pin-pull windup facing target, max 2 frags/life, 25..35s bot / 8s squad cooldown
bool TryThrowTacticalFrag(void* world, const LivingActor& a, BotRuntime& br, SquadState& sq,
                          const std::vector<LivingActor>& actors, float now, int& traceBudget) {
    if (!g_cfg.enableFragGrenades || !g_fnReleaseGrenadeThrow || IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
        br.fragWindupAt = 0.0f;
        return false;
    }

    // Phase 2: Complete 0.55s pin-pull windup -> re-verify friendly safety & throw!
    if (br.fragWindupAt > 0.0f) {
        const float dx = br.fragGoal.X - a.pos.X;
        const float dy = br.fragGoal.Y - a.pos.Y;
        const float dist = std::hypot(dx, dy);
        SetBotRunning(a.pawn, br, false);
        ReleaseBotTrigger(a, br);
        br.desiredYaw = std::atan2(dy, dx);
        br.desiredPitch = 18.0f;
        if (now < br.fragWindupAt) return true;
        br.fragWindupAt = 0.0f;

        if (dist < 1050.0f || dist > 3000.0f || traceBudget <= 0) return false;
        // Re-verify NO friendly within 13.5m (or within 16.5m and running toward blast!) to guarantee 0 fragTK!
        for (const auto& f : actors) {
            if (f.team != a.team) continue;
            const float df = Dist2D(f.pos, br.fragGoal);
            if (df < 1350.0f) return false;
            if (df < 1650.0f) {
                const float toward = ((br.fragGoal.X - f.pos.X) * f.vel.X + (br.fragGoal.Y - f.pos.Y) * f.vel.Y) / std::max(1.0f, df);
                if (toward > 40.0f) return false;
            }
        }
        void* gWeap = FindBotFragGrenadeWeapon(a.pawn);
        if (!gWeap) return false;

        const float nx = dx / dist, ny = dy / dist;
        const FVector throwLoc{ a.pos.X + nx * 56.0f, a.pos.Y + ny * 56.0f, EyeZ(a) + 18.0f };
        traceBudget--;
        FHitResult_UE425 arcHit{};
        const FVector arcCheck{ throwLoc.X + nx * 400.0f, throwLoc.Y + ny * 400.0f, throwLoc.Z + 180.0f };
        if (LineTrace(world, throwLoc, arcCheck, 0 /*ECC_WorldStatic*/, a.pawn, nullptr, arcHit) &&
            (arcHit.Flags & 1u) != 0) {
            br.nextFragAt = now + 4.0f;
            return false;
        }

        auto* gw = reinterpret_cast<uint8_t*>(gWeap);
        if (*reinterpret_cast<void**>(gw + 0x3C8) == nullptr) *reinterpret_cast<void**>(gw + 0x3C8) = a.pawn;
        if (*reinterpret_cast<uint16_t*>(gw + 0x5F6) < 2) *reinterpret_cast<uint16_t*>(gw + 0x5F6) = 2;
        if (*(gw + 0x5FA) < 1) *(gw + 0x5FA) = 1;

        const float cfgSpeed = *reinterpret_cast<const float*>(gw + 0xBB8);
        const float maxSpeed = (std::isfinite(cfgSpeed) && cfgSpeed > 900.0f && cfgSpeed < 3000.0f) ? cfgSpeed : 1900.0f;
        constexpr float kPitchRad = 28.0f * kDegRad;
        const float reqSpeed = std::sqrt((dist * 980.0f) / 0.8290376f);
        const float launchSpeed = std::clamp(reqSpeed, 920.0f, maxSpeed);
        const float cosP = std::cos(kPitchRad), sinP = std::sin(kPitchRad);
        const FVector throwVel{ nx * cosP * launchSpeed, ny * cosP * launchSpeed, sinP * launchSpeed };
        const FRotator throwRot{ 28.0f, std::atan2(ny, nx) * kRadDeg, 0.0f };

        g_fnReleaseGrenadeThrow(gWeap, &throwRot, &throwLoc, &throwVel, 0.0f);
        br.fragThrownCount++;
        br.nextFragAt = now + 25.0f + Rand01() * 10.0f;
        sq.nextFragAt = now + 8.0f;
        g_recentFrags[g_recentFragHead] = { br.fragGoal, a.team, now };
        g_recentFragHead = (g_recentFragHead + 1) % static_cast<int>(g_recentFrags.size());
        g_stats.fragsThrown++;
        return true;
    }

    // Phase 1: Check trigger conditions (8..30m enemy behind cover, >=2 clustered enemies, or strongpoint sweep)
    if (br.fragThrownCount >= 2 || now < br.nextFragAt || now < sq.nextFragAt || traceBudget < 2) return false;
    void* gWeap = FindBotFragGrenadeWeapon(a.pawn);
    if (!gWeap) {
        br.nextFragAt = now + 35.0f; // role has no frag grenade
        return false;
    }

    FVector candGoal{};
    bool foundGoal = false;

    // Trigger A: Enemy ducked behind cover/wall (LKP < 4.5s, 9.5m..30m)
    if (!br.muzzleClear && (now - br.lastEnemyAt) < 4.5f) {
        const float d = Dist2D(a.pos, br.lastEnemyPos);
        if (d >= 950.0f && d <= 3000.0f) {
            candGoal = br.lastEnemyPos;
            foundGoal = true;
        }
    }
    // Trigger B: >=2 enemies clustered within 5m of each other (9.5m..30m)
    if (!foundGoal) {
        for (const auto& e1 : actors) {
            if (e1.team == a.team || e1.team == 0 || e1.health <= 0.0f) continue;
            const float d1 = Dist2D(a.pos, e1.pos);
            if (d1 < 950.0f || d1 > 3000.0f) continue;
            int cluster = 1;
            for (const auto& e2 : actors) {
                if (e2.pawn == e1.pawn || e2.team == a.team || e2.team == 0 || e2.health <= 0.0f) continue;
                if (Dist2D(e1.pos, e2.pos) <= 500.0f) cluster++;
            }
            if (cluster >= 2) {
                candGoal = e1.pos;
                foundGoal = true;
                break;
            }
        }
    }
    // Trigger C: Clearing strongpoint interior against recent enemy contact (9.5m..26m)
    if (!foundGoal && br.inHoldZone && (now - sq.lastContactAt) < 4.5f) {
        const float d = Dist2D(a.pos, sq.lastContactPos);
        if (d >= 950.0f && d <= 2600.0f) {
            candGoal = sq.lastContactPos;
            foundGoal = true;
        }
    }
    if (!foundGoal) return false;

    // Strict friendly blast clearance (>= 13.5m for ALL friendlies, >= 16.5m if rushing in, >= 10.5m for self)
    if (Dist2D(a.pos, candGoal) < 1050.0f) return false;
    for (const auto& f : actors) {
        if (f.team != a.team) continue;
        const float df = Dist2D(f.pos, candGoal);
        if (df < 1350.0f) return false;
        if (df < 1650.0f) {
            const float toward = ((candGoal.X - f.pos.X) * f.vel.X + (candGoal.Y - f.pos.Y) * f.vel.Y) / std::max(1.0f, df);
            if (toward > 40.0f) return false;
        }
    }

    // Begin 0.55s pin-pull windup
    br.fragGoal = candGoal;
    br.fragWindupAt = now + 0.55f;
    SetBotRunning(a.pawn, br, false);
    ReleaseBotTrigger(a, br);
    br.desiredYaw = std::atan2(candGoal.Y - a.pos.Y, candGoal.X - a.pos.X);
    br.desiredPitch = 18.0f;
    return true;
}

// AI Machine Gunner Tactical Director (STATE_MG_SUPPORT, tacState=9):
//   * Active for BOTH Defending (45..135m forward/flanking overwatch facing enemyApproachYaw; pulls into circle
//     ONLY when defAlertLevel==2 AND enemies actively capping inside) AND Attacking MGs (45..155m base-of-fire
//     overwatch exempt from atkCharge sprint-override, advancing when >155m or sector flips).
//   * 5-Tier Suppressive Target Queue (<0.03ms/frame across all MGs):
//       P1 Visible enemy / cluster -> sustained lethal rip burst (+ slight rake if >=2 clustered)
//       P2 Behind-cover / recently-seen (br.lastEnemyAt<10s or sq.lastContactAt<12s, 30..175m) -> rake +55..85cm over lip
//       P3 Enemy firing origin / cluster (br.heardAt<8s, firing SpatialGrid, or ExtractClusters, 45..175m)
//       P4 Active smoke screen edge (g_activeSmokes, 35..140m along enemy axis)
//       P5 Active strongpoint perimeter / enemy approach / known garrison (45..160m) when team combat is hot (<20s)
//   * Smooth Horizontal Traverse Sweep (+-3.0..6.0 deg at 2.5..4.0 deg/s) during active 1.5..3.2s buzzsaw rip bursts
//   * Strict CQB exit (<15m) & friendly corridor halt (+-2.4m); requests Prone with ResolveBotStance auto-Crouch.
bool UpdateMgSupport(void* world, const LivingActor& a, BotRuntime& br, SquadState& sq,
                     const std::vector<LivingActor>& actors, float now, int& traceBudget,
                     const FVector* humanPos) {
    const uint8_t prevMgPrio = br.mgTargetPriority;
    br.mgSuppressing = false;
    if (!g_cfg.enableMgSupport || (!IsMachineGunRole(a) && !IsMachineGunWeapon(a.weapon)) ||
        br.outOfAmmo || br.usingSecondary ||
        IsBotWeaponReloading(a, br) || !IsMachineGunWeapon(a.weapon) ||
        IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
        br.hasMgPost = false;
        br.mgTargetPriority = 0;
        return false;
    }
    if (a.team != 1 && a.team != 2) {
        br.hasMgPost = false;
        br.mgTargetPriority = 0;
        return false;
    }

    const auto& td = g_dir.teams[a.team];
    const uint8_t enemyTeam = static_cast<uint8_t>(3u - a.team);
    const bool isDefending = (sq.order.role == SquadRole::Defend);

    const bool hasObj = isDefending ? (td.hasDef || sq.order.hasGoal) : (td.hasAtk || sq.order.hasGoal);
    if (!hasObj) { br.mgTargetPriority = 0; return false; }
    const FVector objPos = isDefending
        ? (td.hasDef ? td.def.pos : sq.order.goal)
        : (td.hasAtk ? td.atk.pos : sq.order.goal);
    const float distObj = Dist2D(a.pos, objPos);

    // Compute forward watch axis FIRST so flanked-from-behind detection works cleanly
    float watchAx = sq.order.ax;
    float watchAy = sq.order.ay;
    if (isDefending && td.hasSmoothApp) {
        watchAx = td.smoothAppX;
        watchAy = td.smoothAppY;
    } else if (!isDefending && distObj > 200.0f) {
        watchAx = (objPos.X - a.pos.X) / distObj;
        watchAy = (objPos.Y - a.pos.Y) / distObj;
    }
    const float wLen = std::hypot(watchAx, watchAy);
    if (wLen > 0.01f) { watchAx /= wLen; watchAy /= wLen; }
    else { watchAx = 1.0f; watchAy = 0.0f; }
    const float watchCx = -watchAy;
    const float watchCy =  watchAx;

    // Immediate CQB exit (<15m) + flanked-from-behind check (<30m behind watch axis) via fast SpatialGrid query
    bool enemyCloseCqb = false;
    bool flankedFromBehind = false;
    g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, [&](const SpatialGrid::Entry& ge) {
        if (ge.team != enemyTeam) return;
        const LivingActor& e = actors[ge.actorIdx];
        if (e.health <= 0.0f) return;
        const float dx = e.pos.X - a.pos.X;
        const float dy = e.pos.Y - a.pos.Y;
        const float d  = std::hypot(dx, dy);
        if (d < 1500.0f) {
            enemyCloseCqb = true;
        } else if (d < 3000.0f) {
            const float dotWatch = (dx * watchAx + dy * watchAy) / d;
            if (dotWatch < -0.25f) flankedFromBehind = true;
        }
    });
    if (enemyCloseCqb) {
        br.mgTargetPriority = 0;
        return false;
    }

    // Defending MG during Critical (defAlertLevel>=2): KEEP overwatch post while actively laying P1/P2/P3 fire
    // on the assault! Only pull back into the circle if its fire lane is dead OR flanked from behind!
    if (isDefending && td.defAlertLevel >= 2 && td.atkInDefCircle > 0 &&
        sq.order.hasGoal && Dist2D(a.pos, sq.order.goal) > 2200.0f) {
        const bool hasHotP123 =
            (br.targetPawn != nullptr && br.muzzleClear) ||
            (prevMgPrio >= 1u && prevMgPrio <= 3u && (br.firing || now < br.mgSweepAt + 2.0f)) ||
            (br.lastEnemyAt > 0.0f && (now - br.lastEnemyAt) < 8.0f &&
             Dist2D(a.pos, br.lastEnemyPos) >= 1800.0f && Dist2D(a.pos, br.lastEnemyPos) <= 16500.0f) ||
            (br.heardAt > 0.0f && (now - br.heardAt) < 6.0f &&
             Dist2D(a.pos, br.heardPos) >= 2000.0f && Dist2D(a.pos, br.heardPos) <= 16500.0f);
        if (flankedFromBehind || !hasHotP123) {
            br.hasMgPost = false;
            br.mgTargetPriority = 0;
            return false;
        }
    }

    // Keep UpdateMgSupport alive across 20..165m for BOTH Attacking & Defending MGs!
    // During post-capture consolidation hold, keep attacking MGs consolidating with their squad.
    const float maxEngageObjDist = 16500.0f;
    if (distObj > maxEngageObjDist || sq.order.task == SquadTask::AtkConsolidate) {
        br.hasMgPost = false;
        br.mgTargetPriority = 0;
        return false;
    }

    const float feetZ = a.pos.Z - a.hh;
    const float minBandCm = 2000.0f;
    const float maxBandCm = 16500.0f;
    const FVector laneRef = isDefending
        ? FVector{ objPos.X + watchAx * 12500.0f, objPos.Y + watchAy * 12500.0f, feetZ + 145.0f }
        : FVector{ objPos.X, objPos.Y, objPos.Z + 125.0f };

    // Validate existing overwatch post against current sector & valid 20..165m standoff band
    if (br.hasMgPost) {
        const float dPostObj = Dist2D(br.mgPost, objPos);
        if (dPostObj < 1900.0f || dPostObj > maxBandCm + 800.0f) {
            br.hasMgPost = false;
        } else if (isDefending) {
            const float postAlong = (br.mgPost.X - objPos.X) * watchAx + (br.mgPost.Y - objPos.Y) * watchAy;
            if (postAlong < 800.0f) br.hasMgPost = false; // enemy approach swung behind post
        }
    }

    // 1. Score CURRENT position FIRST: if already in 20..165m with clear fire lane, deploy immediately!
    if (!br.hasMgPost) {
        bool curInGoodBand = (distObj >= minBandCm && distObj <= maxBandCm);
        if (curInGoodBand && isDefending) {
            const float curAlong = (a.pos.X - objPos.X) * watchAx + (a.pos.Y - objPos.Y) * watchAy;
            if (curAlong < 1000.0f && distObj > 3500.0f) curInGoodBand = false;
            if (curInGoodBand && HasFriendlyGarrisonNear(a.team, a.pos, 1050.0f)) curInGoodBand = false;
        }
        if (curInGoodBand && traceBudget >= 1) {
            const float dRef = Dist2D(a.pos, laneRef);
            const float probeLen = std::min(std::max(1800.0f, dRef - 450.0f), 8500.0f);
            const float rdx = (laneRef.X - a.pos.X) / std::max(1.0f, dRef);
            const float rdy = (laneRef.Y - a.pos.Y) / std::max(1.0f, dRef);
            const FVector probeEnd{ a.pos.X + rdx * probeLen, a.pos.Y + rdy * probeLen, laneRef.Z };
            traceBudget--;
            FHitResult_UE425 hCur{};
            const bool blocked = LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 88.0f }, probeEnd, 3 /*ECC_Visibility*/,
                                           a.pawn, nullptr, hCur, a.weapon) &&
                                 ((hCur.Flags & 1u) != 0) && hCur.Distance < std::min(probeLen * 0.65f, 3600.0f);
            if (!blocked) {
                br.mgPost    = { a.pos.X, a.pos.Y, feetZ };
                br.hasMgPost = true;
            }
        }
    }

    // 2. Re-search MG overwatch post every 4.5..6.0s (STRICTLY bounded to <= 4 traces per search!)
    if (!br.hasMgPost && now >= br.mgPostSearchAt && traceBudget >= 2) {
        br.mgPostSearchAt = now + 4.5f + Rand01() * 1.5f;
        const float side = (a.platoonIdx % 2 == 0) ? 1.0f : -1.0f;
        float bestScore = -1e9f;
        FVector bestPt{};
        bool gotPost = false;

        // 4 candidate coordinates: slight lateral flank offset along forward/attack corridor
        float candAlong[4]{};
        float candLat[4]{};
        if (isDefending) {
            const float latCenter = 0.5f * (sq.order.fwdLatMinCm + sq.order.fwdLatMaxCm);
            const float baseLat   = (std::fabs(latCenter) > 1500.0f) ? latCenter : (side * 3400.0f);
            candAlong[0] = 6200.0f;  candLat[0] = baseLat;
            candAlong[1] = 8800.0f;  candLat[1] = baseLat * 0.65f;
            candAlong[2] = 7400.0f;  candLat[2] = -baseLat * 0.75f;
            candAlong[3] = 10800.0f; candLat[3] = baseLat * 1.15f;
        } else {
            const bool isAtkSuppressTask = (sq.order.task == SquadTask::AtkSuppress);
            candAlong[0] = isAtkSuppressTask ? -8200.0f  : -6200.0f; candLat[0] = side * 2600.0f;
            candAlong[1] = isAtkSuppressTask ? -10200.0f : -7800.0f; candLat[1] = side * 4200.0f;
            candAlong[2] = isAtkSuppressTask ? -6800.0f  : -5200.0f; candLat[2] = -side * 2800.0f;
            candAlong[3] = isAtkSuppressTask ? -12000.0f : -9800.0f; candLat[3] = side * 3200.0f;
        }

        int tracesUsed = 0;
        for (int ci = 0; ci < 4 && tracesUsed < 4 && traceBudget >= 1; ++ci) {
            const float rx = objPos.X + watchAx * candAlong[ci] + watchCx * candLat[ci];
            const float ry = objPos.Y + watchAy * candAlong[ci] + watchCy * candLat[ci];
            HLLNav::Vec3 nav{};
            if (!HLLNav::ProjectToNavMesh({ rx, ry, feetZ }, 750.0f, 900.0f, nav)) continue;
            const FVector cand{ nav.X, nav.Y, nav.Z };
            const float dCandObj = Dist2D(cand, objPos);
            if (dCandObj < minBandCm || dCandObj > maxBandCm) continue;
            if (isDefending && HasFriendlyGarrisonNear(a.team, cand, 1050.0f)) continue;

            const float dRef = Dist2D(cand, laneRef);
            const float probeLen = std::min(std::max(1800.0f, dRef - 450.0f), 8500.0f);
            const float rdx = (laneRef.X - cand.X) / std::max(1.0f, dRef);
            const float rdy = (laneRef.Y - cand.Y) / std::max(1.0f, dRef);
            const FVector probeEnd{ cand.X + rdx * probeLen, cand.Y + rdy * probeLen, laneRef.Z };
            traceBudget--;
            tracesUsed++;
            FHitResult_UE425 hLane{};
            const bool blocked = LineTrace(world, { cand.X, cand.Y, cand.Z + 88.0f }, probeEnd, 3 /*ECC_Visibility*/,
                                           a.pawn, nullptr, hLane, a.weapon) &&
                                 ((hLane.Flags & 1u) != 0) && hLane.Distance < std::min(probeLen * 0.65f, 3600.0f);
            if (blocked) continue;

            // Prefer slight +Z elevation vantage, close walk distance, and dispersion away from other MGs
            const float elevBonus = std::clamp((cand.Z - feetZ) * 1.2f, -300.0f, 650.0f);
            float score = 2000.0f + elevBonus - Dist2D(a.pos, cand) * 0.22f;
            for (const auto& f : actors) {
                if (f.team == a.team && (f.role == 6 || IsMachineGunWeapon(f.weapon)) && f.pawn != a.pawn && Dist2D(f.pos, cand) < 1600.0f) {
                    score -= 1200.0f;
                    break;
                }
            }
            if (score > bestScore) {
                bestScore = score;
                bestPt    = cand;
                gotPost   = true;
            }
        }
        if (gotPost) {
            br.mgPost    = bestPt;
            br.hasMgPost = true;
        } else {
            // Fallback anchor while distant NavMesh tiles stream in
            const float fbAlong = isDefending ? 7000.0f : -6800.0f;
            const float fbLat   = side * 3000.0f;
            br.mgPost    = { objPos.X + watchAx * fbAlong + watchCx * fbLat,
                             objPos.Y + watchAy * fbAlong + watchCy * fbLat, feetZ };
            br.hasMgPost = true;
        }
    }

    const bool inBand = (distObj >= 2000.0f && distObj <= maxBandCm);
    const bool hasCombatContact = (br.targetPawn != nullptr) ||
                                  ((now - sq.lastContactAt) < 25.0f) ||
                                  ((now - br.heardAt) < 15.0f) ||
                                  ((now - td.lastTeamContactAt) < 35.0f) ||
                                  (td.defAlertLevel >= 1) ||
                                  (br.firing && now < br.holdUntil);
    const bool atPost = (br.hasMgPost && Dist2D(a.pos, br.mgPost) < 360.0f) ||
                        (inBand && hasCombatContact);
    if (!atPost) { br.mgTargetPriority = 0; return false; }

    // 3. 5-Tier Suppressive Target Queue (zero extra raycast bloat; reuses SpatialGrid, Smokes, Garrisons & LKP!)
    FVector fireTarget{};
    bool hasTarget     = false;
    bool visibleTarget = false;
    uint8_t prio       = 0;

    // P1: Visible Enemy / Cluster -> immediate lethal sustained rip burst (+ subtle +-2.5 deg rake if >=2 clustered)
    if (br.targetPawn && br.muzzleClear) {
        fireTarget    = { br.targetPos.X, br.targetPos.Y,
                          br.verifiedAimZ != 0.0f ? br.verifiedAimZ : (br.targetPos.Z + 32.0f) };
        visibleTarget = true;
        hasTarget     = true;
        prio          = 1;
        int clusterCnt = 1;
        g_spatialGrid.Query3x3(br.targetPos.X, br.targetPos.Y, [&](const SpatialGrid::Entry& ge) {
            if (ge.team != enemyTeam) return;
            const LivingActor& e = actors[ge.actorIdx];
            if (e.pawn != br.targetPawn && e.health > 0.0f && Dist2D(e.pos, br.targetPos) <= 650.0f) {
                clusterCnt++;
            }
        });
        br.mgSweepAmpDeg    = (clusterCnt >= 2) ? 2.5f : 0.0f;
        br.mgSweepDegPerSec = 3.0f;
    } else {
        // Refresh non-visible suppressive target between bursts (scaled by sqrt(botFireRateScale))
        const bool needRefresh = (prevMgPrio == 0u || prevMgPrio == 1u) || (!br.firing && now >= br.mgSweepAt);
        if (needRefresh) {
            FVector candTarget{};
            uint8_t candPrio = 0;

            // P2: Behind-cover / recently-seen enemy (br.lastEnemyAt < 16s or sq.lastContactAt < 20s, 15..185m)
            const bool ownLkpValid = (br.lastEnemyAt > 0.0f) && ((now - br.lastEnemyAt) < 16.0f) &&
                                     (Dist2D(a.pos, br.lastEnemyPos) >= 1500.0f && Dist2D(a.pos, br.lastEnemyPos) <= 18500.0f);
            const bool sqLkpValid  = (sq.lastContactAt > 0.0f) && ((now - sq.lastContactAt) < 20.0f) &&
                                     (Dist2D(a.pos, sq.lastContactPos) >= 1500.0f && Dist2D(a.pos, sq.lastContactPos) <= 18500.0f);
            if (ownLkpValid || sqLkpValid) {
                const FVector base = ownLkpValid ? br.lastEnemyPos : sq.lastContactPos;
                candTarget = { base.X, base.Y, base.Z + 55.0f + Rand01() * 30.0f }; // +55..85cm over cover lip
                candPrio   = 2;
            }

            // P3: Enemy firing origin / cluster (br.heardAt < 12s, firing SpatialGrid, or ExtractClusters, 18..185m)
            if (candPrio == 0) {
                if (br.heardAt > 0.0f && (now - br.heardAt) < 12.0f) {
                    const float dH = Dist2D(a.pos, br.heardPos);
                    if (dH >= 1800.0f && dH <= 18500.0f) {
                        candTarget = { br.heardPos.X, br.heardPos.Y, br.heardPos.Z + 55.0f + Rand01() * 30.0f };
                        candPrio   = 3;
                    }
                }
                if (candPrio == 0) {
                    float bestFireD = 18501.0f;
                    FVector bestFirePos{};
                    g_spatialGrid.ForEachFiringOnTeam(enemyTeam, [&](const SpatialGrid::Entry& fe) {
                        const LivingActor& fo = actors[fe.actorIdx];
                        if (fo.health <= 0.0f) return;
                        const float d = Dist2D(a.pos, fo.pos);
                        if (d >= 1800.0f && d <= 18500.0f && d < bestFireD) {
                            bestFireD   = d;
                            bestFirePos = fo.pos;
                        }
                    });
                    if (bestFireD <= 18500.0f) {
                        candTarget = { bestFirePos.X, bestFirePos.Y, bestFirePos.Z + 55.0f + Rand01() * 30.0f };
                        candPrio   = 3;
                    }
                }
                if (candPrio == 0 && ((now - td.lastTeamContactAt) < 40.0f || (now - sq.lastContactAt) < 30.0f)) {
                    InfantryCluster clusters[8]{};
                    const int nCl = g_spatialGrid.ExtractClusters(enemyTeam, clusters, 8);
                    float bestClScore = -1e9f;
                    for (int i = 0; i < nCl; ++i) {
                        if (clusters[i].count < 2) continue;
                        const FVector cp{ clusters[i].x, clusters[i].y, clusters[i].z };
                        const float d = Dist2D(a.pos, cp);
                        if (d < 1800.0f || d > 18500.0f) continue;
                        const float sc = static_cast<float>(clusters[i].count) * 2500.0f - d;
                        if (sc > bestClScore) {
                            bestClScore = sc;
                            candTarget  = { cp.X, cp.Y, cp.Z + 60.0f + Rand01() * 25.0f };
                            candPrio    = 3;
                        }
                    }
                }
            }

            // P4: Active smoke screen edge (g_activeSmokes, 18..140m along enemy axis)
            if (candPrio == 0 && !g_activeSmokes.empty()) {
                float bestSmD = 14001.0f;
                FVector bestSmPos{};
                for (const auto& sc : g_activeSmokes) {
                    const float d = Dist2D(a.pos, sc.pos);
                    if (d < 1800.0f || d > 14000.0f) continue;
                    const float dot = ((sc.pos.X - a.pos.X) * watchAx + (sc.pos.Y - a.pos.Y) * watchAy) / std::max(1.0f, d);
                    if (dot < 0.30f) continue;
                    if (d < bestSmD) {
                        bestSmD   = d;
                        bestSmPos = sc.pos;
                    }
                }
                if (bestSmD <= 14000.0f) {
                    candTarget = { bestSmPos.X + watchCx * (RandSigned() * 380.0f),
                                   bestSmPos.Y + watchCy * (RandSigned() * 380.0f),
                                   bestSmPos.Z + 65.0f };
                    candPrio   = 4;
                }
            }

            // P5: Active strongpoint perimeter / enemy approach / known garrison (20..175m) whenever combat/contact is active
            if (candPrio == 0 && ((now - td.lastTeamContactAt) < 45.0f || (now - sq.lastContactAt) < 30.0f ||
                                  td.defAlertLevel >= 1 || td.atkCharge)) {
                FVector grPos{};
                float dGr = 0.0f;
                if (FindNearbyEnemyGarrison(a.team, a.pos, 17500.0f, grPos, dGr) && dGr >= 2000.0f) {
                    candTarget = { grPos.X, grPos.Y, grPos.Z + 65.0f };
                    candPrio   = 5;
                } else if (!isDefending && distObj >= 2000.0f && distObj <= 17500.0f) {
                    const float latOff = RandSigned() * 1100.0f;
                    const float depOff = RandSigned() * 450.0f;
                    candTarget = { objPos.X + watchCx * latOff + watchAx * depOff,
                                   objPos.Y + watchCy * latOff + watchAy * depOff,
                                   objPos.Z + 65.0f + Rand01() * 20.0f };
                    candPrio   = 5;
                } else if (isDefending) {
                    FVector appPt = td.enemyApproachPos;
                    float dApp = Dist2D(a.pos, appPt);
                    if (dApp < 2000.0f || dApp > 17500.0f) {
                        appPt = { a.pos.X + watchAx * 9000.0f + watchCx * (RandSigned() * 1400.0f),
                                  a.pos.Y + watchAy * 9000.0f + watchCy * (RandSigned() * 1400.0f),
                                  feetZ + 70.0f };
                    } else {
                        appPt.Z += 65.0f + Rand01() * 20.0f;
                    }
                    candTarget = appPt;
                    candPrio   = 5;
                }
            }

            const float sweepRateDiv = std::sqrt(GetBotFireRateScale());
            if (candPrio > 0) {
                // Single muzzle-clearance trace per sweep target (<0.03ms/frame across all MGs!)
                bool muzzleClearSweep = true;
                if (traceBudget > 0) {
                    traceBudget--;
                    FHitResult_UE425 hWall{};
                    const FVector muz{ a.pos.X, a.pos.Y, MuzzleZ(a) };
                    const float hdistCand = std::max(100.0f, Dist2D(a.pos, candTarget));
                    if (LineTrace(world, muz, candTarget, 3 /*ECC_Visibility*/, a.pawn, nullptr, hWall, a.weapon) &&
                        (hWall.Flags & 1u) != 0) {
                        if (hWall.Distance < 600.0f && (a.stance == 2 || br.stance == 2)) {
                            // Grass/low wall right in front of prone barrel -> step up to Crouch cleanly!
                            br.noPronePos   = a.pos;
                            br.noProneUntil = now + 20.0f;
                            RequestStance(br, 1, kStancePrioMg);
                            muzzleClearSweep = false;
                        } else if (hWall.Distance < std::min(hdistCand * 0.55f, 3200.0f)) {
                            muzzleClearSweep = false;
                        }
                    }
                }
                if (muzzleClearSweep) {
                    br.mgSweepPoint     = candTarget;
                    br.mgTargetPriority = candPrio;
                    br.mgSweepAt        = now + (4.0f + Rand01() * 2.5f) / sweepRateDiv;
                    br.mgSweepAmpDeg    = 4.0f + Rand01() * 3.0f; // +-4.0..+-7.0 deg horizontal traverse
                    br.mgSweepDegPerSec = 3.0f + Rand01() * 1.5f; // 3.0..4.5 deg/s smooth rake
                    br.mgSweepPhase     = Rand01();
                } else {
                    br.mgTargetPriority = 0;
                    br.mgSweepAt        = now + 1.0f / sweepRateDiv;
                }
            } else {
                br.mgTargetPriority = 0;
                br.mgSweepAt        = now + 0.8f / sweepRateDiv;
            }
        } else {
            br.mgTargetPriority = prevMgPrio;
        }
        if (br.mgTargetPriority > 0) {
            fireTarget = br.mgSweepPoint;
            hasTarget  = true;
            prio       = br.mgTargetPriority;
        } else if (br.firing && (now < br.holdUntil) && br.hasBurstLastAimPos) {
            // Keep active MG belt-dump pouring across last kill/suppression sector instead of chopping!
            fireTarget = br.burstLastAimPos;
            hasTarget  = true;
            prio       = 2;
        }
    }

    // Deployed at MG support position: hold overwatch prone (ResolveBotStance steps to Crouch if prone LOS blocked!)
    br.mgSuppressing    = true;
    br.mgTargetPriority = prio;
    br.tacState         = 9;
    SetBotRunning(a.pawn, br, false);
    if (!hasTarget) {
        br.mgSweepPoint = laneRef; // keep ResolveBotStance prone-eye LOS check pointed down watch lane
    }
    RequestStance(br, 2, kStancePrioMg);

    // Quiet lull with no active P1..P5 target: stay deployed on overwatch scanning watch lane without blind-firing
    if (!hasTarget) {
        ReleaseBotTrigger(a, br);
        const float watchYaw = std::atan2(watchAy, watchAx);
        if (IsBotInCombatZone(a, br, sq, now)) {
            ApplyAlertAdsScan(a, br, sq, now, watchYaw);
        } else {
            br.desiredYaw   = watchYaw;
            br.desiredPitch = 0.0f;
            SetBotTargeting(a.pawn, br, false, now);
        }
        return true;
    }

    SetBotTargeting(a.pawn, br, true, now);
    br.burstLastAimPos    = fireTarget;
    br.hasBurstLastAimPos = true;

    const float dx = fireTarget.X - a.pos.X;
    const float dy = fireTarget.Y - a.pos.Y;
    const float hdist = std::max(100.0f, std::hypot(dx, dy));
    const float mgFlightT = std::min(0.45f, hdist / 76000.0f);
    const float mgDropCm  = std::clamp(0.5f * 980.0f * mgFlightT * mgFlightT, 0.0f, 180.0f);
    const float dz = (fireTarget.Z + mgDropCm) - MuzzleZ(a);
    br.targetDist = hdist;

    // Controlled Horizontal Traverse Sweep (+-3.0..+-6.0 deg triangle rake at ~2.5..4.0 deg/s)
    // with tight vertical pitch (+-0.8 deg) so tracers rake cover lips & trigger native HLL flyby suppression!
    float traverseYawDeg = 0.0f;
    if (br.mgSweepAmpDeg > 0.1f) {
        const float halfPeriod = std::max(0.75f, (2.0f * br.mgSweepAmpDeg) / std::max(2.5f, br.mgSweepDegPerSec));
        const float cyc = std::fmod(std::max(0.0f, now / (2.0f * halfPeriod) + br.mgSweepPhase), 1.0f);
        const float tri = (cyc < 0.5f) ? (-1.0f + 4.0f * cyc) : (3.0f - 4.0f * cyc);
        traverseYawDeg  = tri * br.mgSweepAmpDeg;
    }

    if (now >= br.nextJitterAt) {
        br.nextJitterAt = now + 0.16f + Rand01() * 0.14f;
        const float hiDiff = GetHighDiffAlpha();
        const float dm = hdist * 0.01f;
        const float rifleSpread = (0.15f + dm * 0.009f) * g_cfg.spreadScale / std::max(0.5f, g_cfg.difficulty);
        if (visibleTarget) {
            const float minFloor = 0.24f - 0.10f * hiDiff;
            const float mgSpread = std::max(minFloor, rifleSpread * (1.45f - 0.35f * hiDiff));
            br.aimJitterYaw   = RandSigned() * mgSpread;
            br.aimJitterPitch = RandSigned() * std::min(0.8f, mgSpread * 0.55f);
        } else {
            br.aimJitterYaw   = RandSigned() * std::clamp(rifleSpread * 1.15f, 0.35f, 1.25f);
            br.aimJitterPitch = RandSigned() * 0.8f; // tight +-0.8 deg vertical dispersion along cover lip
        }
    }
    const float exactYawDeg   = std::atan2(dy, dx) * kRadDeg;
    const float exactPitchDeg = std::atan2(dz, hdist) * kRadDeg;
    br.desiredYaw   = WrapAngleRad((exactYawDeg + traverseYawDeg + br.aimJitterYaw) * kDegRad);
    br.desiredPitch = std::clamp(exactPitchDeg + br.aimJitterPitch, -45.0f, 45.0f);

    const float curAimYaw = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
    const float sweepMaxDist = hdist + 500.0f;
    // Strict friendly-fire corridor halt (+-2.4m) along center, swept desiredYaw, AND live curAimYaw rays!
    if (HasFriendlyInFireCorridor(a, actors, dx / hdist, dy / hdist, sweepMaxDist, 240.0f) ||
        HasFriendlyInFireCorridor(a, actors, std::cos(br.desiredYaw), std::sin(br.desiredYaw), sweepMaxDist, 240.0f) ||
        (br.firing && HasFriendlyInFireCorridor(a, actors, std::cos(curAimYaw), std::sin(curAimYaw), sweepMaxDist, 240.0f))) {
        ReleaseBotTrigger(a, br);
        return true;
    }

    const float yawErrDeg = std::abs(WrapAngleRad(br.desiredYaw - curAimYaw)) * kRadDeg;
    // Committed MG belt-dump hysteresis: start <= 14.0 deg (RifleReady), hold <= 28.0 deg until holdUntil!
    const bool inCommittedMgBurst = br.firing && (now < br.holdUntil);
    if (inCommittedMgBurst) {
        if (yawErrDeg <= 28.0f) {
            FireController(a, br, now, humanPos, !visibleTarget, yawErrDeg);
        } else {
            ReleaseBotTrigger(a, br);
        }
    } else if (yawErrDeg < 14.0f && RifleReady(a, br, now)) {
        if (FireController(a, br, now, humanPos, !visibleTarget, yawErrDeg)) {
            if (!visibleTarget) g_stats.mgSuppShots++;
        }
    } else {
        ReleaseBotTrigger(a, br);
    }
    return true;
}

// Read live tank hull, total, and max total HP via RE-verified ABaseTank::ArmourHealth (+0x520)
// MaxHealth[4] (+0xC8..+0xCE), CurrentHealth[4] (+0xD0..+0xD6)
bool ReadTankHealthForAT(const void* tank, uint32_t& outHullHp, uint32_t& outTotalHp, uint32_t* outMaxTotalHp = nullptr) {
    outHullHp = 0; outTotalHp = 0;
    if (outMaxTotalHp) *outMaxTotalHp = 0;
    if (!IsValidUObject(tank)) return false;
    void* ah = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x520);
    if (!IsValidUObject(ah)) return false;
    const auto* ahb = reinterpret_cast<const uint8_t*>(ah);
    const uint16_t m0 = *reinterpret_cast<const uint16_t*>(ahb + 0xC8);
    if (m0 == 0) return false;
    const uint16_t m1 = *reinterpret_cast<const uint16_t*>(ahb + 0xCA);
    const uint16_t m2 = *reinterpret_cast<const uint16_t*>(ahb + 0xCC);
    const uint16_t m3 = *reinterpret_cast<const uint16_t*>(ahb + 0xCE);
    const uint16_t h0 = *reinterpret_cast<const uint16_t*>(ahb + 0xD0);
    const uint16_t h1 = *reinterpret_cast<const uint16_t*>(ahb + 0xD2);
    const uint16_t h2 = *reinterpret_cast<const uint16_t*>(ahb + 0xD4);
    const uint16_t h3 = *reinterpret_cast<const uint16_t*>(ahb + 0xD6);
    outHullHp  = h0;
    outTotalHp = static_cast<uint32_t>(h0) + h1 + h2 + h3;
    if (outMaxTotalHp) *outMaxTotalHp = static_cast<uint32_t>(m0) + m1 + m2 + m3;
    return true;
}

void UpdatePendingAtShots(float now) {
    for (auto it = g_pendingAtShots.begin(); it != g_pendingAtShots.end(); ) {
        bool resolved = false;
        bool isHit = false;
        uint32_t curHull = 0, curTotal = 0;
        if (!IsValidUObject(it->tankActor)) {
            resolved = true;
            isHit = true; // target tank destroyed within flight window
        } else if (ReadTankHealthForAT(it->tankActor, curHull, curTotal)) {
            if (curTotal < it->startTotalHp || (it->startHullHp > 0 && curHull == 0)) {
                resolved = true;
                isHit = true;
            }
        }
        if (!resolved && (now - it->firedAt) >= 3.0f) {
            resolved = true;
            isHit = false;
        }
        if (resolved) {
            if (isHit) g_stats.atHits++;
            else g_stats.atMisses++;
            const int64_t totalRes = g_stats.atHits + g_stats.atMisses;
            if (g_log && (totalRes <= 24 || (totalRes % 10) == 0)) {
                g_log("HLLAI nativeAT %s: team=%u dist=%.0fm hp=%u->%u atHit=%.0f%%/%lld",
                    isHit ? "HIT" : "MISS", it->team, it->distCm * 0.01f,
                    it->startTotalHp, curTotal,
                    totalRes > 0 ? (100.0 * static_cast<double>(g_stats.atHits) / static_cast<double>(totalRes)) : 0.0,
                    static_cast<long long>(totalRes));
            }
            it = g_pendingAtShots.erase(it);
        } else {
            ++it;
        }
    }
}

// Virtual AActor::GetVelocity() via RE-verified VTable slot +0x2F0 (reads live PhysX linear velocity on ABaseTank!)
FVector GetActorVelocity(const void* actor) {
    FVector vel{};
    if (!IsValidUObject(actor)) return vel;
    auto** vt = *reinterpret_cast<void***>(const_cast<void*>(actor));
    using FnGetVel = FVector*(*)(const void*, FVector*);
    auto fn = reinterpret_cast<FnGetVel>(vt[0x2F0 / sizeof(void*)]);
    if (fn) {
        fn(actor, &vel);
        if (!std::isfinite(vel.X) || !std::isfinite(vel.Y) || !std::isfinite(vel.Z)) vel = {};
    }
    return vel;
}

// Compute exact enemy tank hull bounding-box center (NOT lt.pos.Z + 120!):
//   1. Prefer ABaseTank::ArmourCollision_Body (+0x328) -> USceneComponent::Bounds.Origin (+0x100)
//   2. Fallback to RE-verified AActor::GetActorBounds(tank, bOnlyColliding=true, &origin, &extent, false) (0x022F8D90)
//   3. Final fallback: tankLoc + (0, 0, +25cm)
bool GetTankHullCenter(const void* tankActor, FVector& outCenter, FVector* outExtent = nullptr) {
    FVector tankLoc{};
    if (!GetActorLocation(tankActor, tankLoc)) return false;
    const auto* tb = reinterpret_cast<const uint8_t*>(tankActor);

    // 1. Hull armor body collision component bounds (excludes turret roof / gun barrel skew)
    void* bodyComp = *reinterpret_cast<void* const*>(tb + 0x328); // ABaseTank::ArmourCollision_Body
    if (IsValidUObject(bodyComp)) {
        const auto* cb = reinterpret_cast<const uint8_t*>(bodyComp);
        if ((*(cb + 0x88) & 1u) != 0) { // bRegistered
            const float* org = reinterpret_cast<const float*>(cb + 0x100); // USceneComponent::Bounds.Origin
            const float* ext = reinterpret_cast<const float*>(cb + 0x10C); // USceneComponent::Bounds.BoxExtent
            if (std::isfinite(org[0]) && std::isfinite(org[1]) && std::isfinite(org[2]) &&
                std::isfinite(ext[2]) && ext[2] > 20.0f && ext[2] < 350.0f) {
                const FVector c{ org[0], org[1], org[2] };
                if (Dist2D(c, tankLoc) < 400.0f) {
                    outCenter = c;
                    if (outExtent) *outExtent = { ext[0], ext[1], ext[2] };
                    return true;
                }
            }
        }
    }

    // 2. Native AActor::GetActorBounds(bOnlyCollidingComponents = true)
    if (g_fnGetActorBounds) {
        FVector org{}, ext{};
        g_fnGetActorBounds(tankActor, true, &org, &ext, false);
        if (std::isfinite(org.X) && std::isfinite(org.Y) && std::isfinite(org.Z) &&
            std::isfinite(ext.Z) && ext.Z > 20.0f && ext.Z < 450.0f && Dist2D(org, tankLoc) < 500.0f) {
            outCenter = org;
            if (outExtent) *outExtent = ext;
            return true;
        }
    }

    outCenter = { tankLoc.X, tankLoc.Y, tankLoc.Z + 25.0f };
    if (outExtent) *outExtent = { 260.0f, 150.0f, 95.0f };
    return true;
}

// Read live world gravity magnitude (cm/s^2) via RE-verified UMovementComponent::GetGravityZ (0x02457A30)
float GetWorldGravityMag(const void* moveComp) {
    if (g_fnMoveCompGetGravityZ && IsValidUObject(moveComp)) {
        const float gz = g_fnMoveCompGetGravityZ(moveComp);
        if (std::isfinite(gz) && std::fabs(gz) >= 100.0f && std::fabs(gz) <= 5000.0f) {
            return std::fabs(gz);
        }
    }
    return 980.0f;
}

// Read exact 3D rocket launch origin from Mesh3P "Muzzle" socket via AShooterWeapon::GetMuzzleLocation (0x00E4BB00)
FVector GetAtLaunchOrigin(const LivingActor& a, void* launcher) {
    const FVector fallback{ a.pos.X, a.pos.Y, 0.5f * (EyeZ(a) + MuzzleZ(a)) };
    if (!g_fnWeapGetMuzzleLoc || !IsValidUObject(launcher)) return fallback;
    const auto* wb = reinterpret_cast<const uint8_t*>(launcher);
    void* mesh3p = *reinterpret_cast<void* const*>(wb + 0x400);
    if (!IsValidUObject(mesh3p)) return fallback;
    FVector mloc{};
    g_fnWeapGetMuzzleLoc(launcher, &mloc);
    if (std::isfinite(mloc.X) && std::isfinite(mloc.Y) && std::isfinite(mloc.Z) &&
        Dist3D(mloc, fallback) < 250.0f) {
        return mloc;
    }
    return fallback;
}

// Validate projectile path clearance on exact weapon channel (ECC_14, matching AShooterWeapon::WeaponTrace 0x00E57070)
// plus mid-arc WorldStatic crest check for arched >45m shots so fences/hedges/roofs/trees don't intercept rockets.
// Checks hull center first; if blocked by a low berm/fence, retries upper hull (+55cm) and reports outAimZOffsetCm.
bool CheckAtProjectileClearance(void* world, const LivingActor& a, void* tankActor,
                                const FVector& startPos, const FVector& targetPos,
                                float dropCompCm, int& traceBudget, float* outAimZOffsetCm = nullptr) {
    if (outAimZOffsetCm) *outAimZOffsetCm = 0.0f;
    auto checkPoint = [&](const FVector& aimPt) -> bool {
        if (traceBudget <= 0) return false;
        traceBudget--;
        const float segD = Dist3D(startPos, aimPt);
        FHitResult_UE425 hDir{};
        const bool blkDir = LineTrace(world, startPos, aimPt, 14 /*ECC_Weapon*/, a.pawn, a.weapon, hDir);
        if (blkDir && (hDir.Flags & 1u) != 0) {
            void* hitAct = (g_fnWeakObjGet && hDir.ActorWeak) ? g_fnWeakObjGet(&hDir.ActorWeak) : nullptr;
            // Tank hulls are 5.5..7.5m long (half-length ~260..375cm); 240cm margin avoids self-rejecting turret/track/bumper hits
            if (hitAct != tankActor && hDir.Distance < segD - 240.0f) {
                return false;
            }
        }
        if (dropCompCm > 60.0f && traceBudget >= 2) {
            const FVector midArc{
                0.5f * (startPos.X + aimPt.X),
                0.5f * (startPos.Y + aimPt.Y),
                0.5f * (startPos.Z + aimPt.Z) + 0.25f * dropCompCm
            };
            traceBudget -= 2;
            FHitResult_UE425 h1{}, h2{};
            const float d1 = Dist3D(startPos, midArc);
            if (LineTrace(world, startPos, midArc, 0 /*ECC_WorldStatic*/, a.pawn, tankActor, h1, a.weapon) &&
                (h1.Flags & 1u) != 0 && h1.Distance < d1 - 120.0f) {
                return false;
            }
            const float d2 = Dist3D(midArc, aimPt);
            if (LineTrace(world, midArc, aimPt, 0 /*ECC_WorldStatic*/, a.pawn, tankActor, h2, a.weapon) &&
                (h2.Flags & 1u) != 0 && h2.Distance < d2 - 220.0f) {
                return false;
            }
        }
        return true;
    };

    if (checkPoint(targetPos)) {
        if (outAimZOffsetCm) *outAimZOffsetCm = 0.0f;
        return true;
    }
    // Low berm/sandbag/fence obscuring lower hull -> try upper hull/turret ring (+55cm)
    if (traceBudget >= 1) {
        const FVector upperAim{ targetPos.X, targetPos.Y, targetPos.Z + 55.0f };
        if (checkPoint(upperAim)) {
            if (outAimZOffsetCm) *outAimZOffsetCm = 55.0f;
            return true;
        }
    }
    return false;
}

// Read native AT rocket InitialSpeed (cm/s) and ProjectileGravityScale from launcher's ProjectileClass CDO:
//   * Bazooka / Panzerschreck / PIAT: AShooterWeapon_Projectile/TravelTime (+0xBB0 ProjectileClass)
//       -> ClassDefaultObject (+0x118) -> AShooterProjectile::MovementComp (+0x250)
//       -> UProjectileMovementComponent::InitialSpeed (+0xF0), MaxSpeed (+0xF4), ProjectileGravityScale (+0x10C)
void ReadAtBallistics(void* weapon, const char* wname, float worldGravMag, float& outSpeedCms, float& outGravScale) {
    outSpeedCms  = 10973.0f;
    outGravScale = 1.0f;
    if (StrContainsCI(wname, "piat")) outSpeedCms = 6500.0f;
    else if (StrContainsCI(wname, "bazooka")) outSpeedCms = 10973.0f;

    if (!IsValidUObject(weapon)) return;
    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    const char* srcTag = "fallback";
    bool readOk = false;
    float maxSpd = 0.0f;
    float projLife = 0.0f;

    void* projWeapCls   = g_fnWeapProjClass      ? g_fnWeapProjClass()      : nullptr;
    void* travelWeapCls = g_fnWeapTravelClass    ? g_fnWeapTravelClass()    : nullptr;
    void* ballWeapCls   = g_fnWeapBallisticClass ? g_fnWeapBallisticClass() : nullptr;
    void* shooterProjCls= g_fnShooterProjClass   ? g_fnShooterProjClass()   : nullptr;
    void* projMoveCls   = g_fnProjMoveClass      ? g_fnProjMoveClass()      : nullptr;
    void* hllBulletCls  = g_fnHllBulletClass     ? g_fnHllBulletClass()     : nullptr;

    if ((projWeapCls && IsA(weapon, projWeapCls)) || (travelWeapCls && IsA(weapon, travelWeapCls))) {
        void* projCls = *reinterpret_cast<void* const*>(wb + 0xBB0); // ProjectileClass
        if (IsValidUObject(projCls)) {
            void* projCdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(projCls) + 0x118);
            if (IsValidUObject(projCdo) && (!shooterProjCls || IsA(projCdo, shooterProjCls))) {
                projLife = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(projCdo) + 0x294);
                void* mc = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(projCdo) + 0x250); // MovementComp
                if (IsValidUObject(mc) && (!projMoveCls || IsA(mc, projMoveCls))) {
                    const float spd  = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(mc) + 0x0F0); // InitialSpeed
                    maxSpd           = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(mc) + 0x0F4); // MaxSpeed
                    const float grav = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(mc) + 0x10C); // ProjectileGravityScale
                    if (std::isfinite(spd) && spd >= 500.0f && spd <= 300000.0f) {
                        outSpeedCms = (std::isfinite(maxSpd) && maxSpd >= 500.0f && maxSpd < spd) ? maxSpd : spd;
                        readOk = true;
                        srcTag = "ProjMoveCDO";
                    }
                    if (std::isfinite(grav) && grav >= 0.0f && grav <= 10.0f) {
                        outGravScale = grav;
                    }
                }
            }
        }
    } else if (ballWeapCls && IsA(weapon, ballWeapCls)) {
        void* bc = *reinterpret_cast<void* const*>(wb + 0xBB0); // BallisticsComponent
        if (IsValidUObject(bc)) {
            void* bulletCls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(bc) + 0x0B0);
            if (IsValidUObject(bulletCls)) {
                void* bulletCdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(bulletCls) + 0x118);
                if (IsValidUObject(bulletCdo) && (!hllBulletCls || IsA(bulletCdo, hllBulletCls))) {
                    const float spd  = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(bulletCdo) + 0x13C); // MuzzleVelocity
                    const float grav = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(bulletCdo) + 0x140); // GravityScale
                    if (std::isfinite(spd) && spd >= 500.0f && spd <= 300000.0f) {
                        outSpeedCms = spd;
                        readOk = true;
                        srcTag = "BulletCDO";
                    }
                    if (std::isfinite(grav) && grav >= 0.0f && grav <= 10.0f) {
                        outGravScale = grav;
                    }
                }
            }
        }
    }

    const void* wcls = *reinterpret_cast<const void* const*>(wb + 0x10);
    if (g_log && wcls && g_loggedAtBallistics.find(wcls) == g_loggedAtBallistics.end()) {
        g_loggedAtBallistics[wcls] = 1;
        const float adsSpr = *reinterpret_cast<const float*>(wb + 0x3AC); // RecoilAndSpread_ADS.BaseSpread
        const float hipSpr = *reinterpret_cast<const float*>(wb + 0x37C); // RecoilAndSpread.BaseSpread
        const uint8_t useMuz = *(wb + 0x669);
        g_log("HLLAI nativeAT ballistics: weapon=%s speed=%.0fcm/s maxSpd=%.0f grav=%.3f worldG=%.0f adsSpr=%.2f hipSpr=%.2f useMuz=%u life=%.1f ok=%d src=%s",
            wname ? wname : "?", outSpeedCms, maxSpd, outGravScale, worldGravMag,
            std::isfinite(adsSpr) ? adsSpr : -1.0f, std::isfinite(hipSpr) ? hipSpr : -1.0f,
            static_cast<unsigned>(useMuz), std::isfinite(projLife) ? projLife : -1.0f,
            readOk ? 1 : 0, srcTag);
    }
}

// Native C++ AntiTank Rocket Launcher Engagement (Bazooka / Panzerschreck / PIAT ONLY — NEVER PTRS / Boys AT rifles!):
//   * Reads native rocket InitialSpeed & ProjectileGravityScale from ProjectileClass CDO
//   * Aims at target tank hull bounding-box center (+ optional upper-hull offset over low berms) + moving-target lead (cap 8m)
//   * Fires when ADS active, CanFire ready (with ADS delay & chamber guards), yaw & pitch err <= 1.5 deg, stable >= 0.22s,
//     projectile/arc LOS clear, range 12..125m (PIAT 12..95m)
//   * Respects config.atAmmoMode (0=finite, 1=infinite reserve + native reload, 2=infinite clip)
//   * Triggers RE-verified AI-safe native AShooterWeapon::StartReload (0x00E55D60) guarded by CanReload (0x00E47110)
void* FindBotAtLauncherWeapon(void* pawn, uint8_t& outSlot, char* outName = nullptr, size_t outNameSz = 0) {
    if (!IsValidUObject(pawn) || !g_fnWeapClass) return nullptr;
    void* weapCls = g_fnWeapClass();
    if (!weapCls) return nullptr;
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(pawn) + 0x8C0);
    if (!inv.Data || inv.Num <= 0 || inv.Num > 16) return nullptr;
    char nm[128]{};
    for (int32_t i = 0; i < inv.Num; ++i) {
        void* w = inv.Data[i];
        if (!IsValidUObject(w) || !IsA(w, weapCls)) continue;
        nm[0] = '\0';
        if (!ReadUObjectName(w, nm, sizeof(nm))) continue;
        if (IsAtRocketLauncherName(nm)) {
            outSlot = static_cast<uint8_t>(i);
            if (outName && outNameSz > 0) {
                std::snprintf(outName, outNameSz, "%s", nm);
            }
            return w;
        }
    }
    return nullptr;
}

bool UpdateAntiTank(void* world, const LivingActor& a, BotRuntime& br,
                    const std::vector<LivingActor>& actors, float now, int& traceBudget,
                    const FVector* humanPos) {
    if (a.role != 7 || !g_fnCharEquipWeapon || !g_fnWeapStartFire || !g_fnWeapStopFire) {
        br.atEngaging  = false;
        br.atReloading = false;
        return false;
    }

    auto equipPrimary = [&]() {
        // Prefer a loaded non-AT ballistic firearm (slot 0 primary first, else loaded secondary sidearm) over an empty slot 0!
        void* best = FindLoadedFirearmInInventory(a.pawn, br.atWeapon, true);
        const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(a.pawn) + 0x8C0);
        const bool invValid = (inv.Data && inv.Num > 0 && inv.Num <= 16);
        if (best) {
            g_fnCharEquipWeapon(a.pawn, best, true);
            br.usingSecondary = (invValid && best != inv.Data[0]);
            return;
        }
        if (invValid && IsValidUObject(inv.Data[0]) && inv.Data[0] != br.atWeapon && !IsAtRifleWeapon(inv.Data[0])) {
            g_fnCharEquipWeapon(a.pawn, inv.Data[0], true);
        }
    };

    auto abortAt = [&](float cdSec, const char* reason = "done") {
        if (g_log && br.atEngaging && ++g_atAbortLogs <= 24) {
            g_log("HLLAI nativeAT abort: team=%u reason=%s left=%d reload=%d",
                a.team, reason ? reason : "?", br.atShotsLeft, br.atReloading ? 1 : 0);
        }
        ReleaseBotTrigger(a, br);
        if (br.atWeapon && a.weapon == br.atWeapon) {
            equipPrimary();
        }
        br.atEngaging         = false;
        br.atReloading        = false;
        br.atTank             = nullptr;
        br.atWeapon           = nullptr;
        br.atShotsLeft        = 0;
        br.atAimStableSince   = -1.0f;
        br.atReloadStartedAt  = -99.0f;
        br.atLosLostAt        = -1.0f;
        br.atEquipRetryAt     = 0.0f;
        br.atCanFireBlockedAt = -1.0f;
        br.atAimZOffsetCm     = 0.0f;
        br.nextAtAt           = now + cdSec;
    };

    // Req 2: Forbid AI AT rocket launchers (immediate abort + suppress tank-hunter flank!)
    if (g_cfg.forbidAiAtWeapons) {
        if (br.atEngaging) abortAt(2.0f, "forbidAt");
        br.atHuntUntil = 0.0f;
        return false;
    }

    // Abort AT immediately if vaulting or enemy infantry closes within 7.5m (CQB rifle defense!)
    if (IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
        if (br.atEngaging) abortAt(2.5f, "vault");
        return false;
    }
    for (const auto& e : actors) {
        if (e.team != a.team && e.team != 0 && e.health > 0.0f && Dist2D(a.pos, e.pos) < 750.0f) {
            if (br.atEngaging) abortAt(3.0f, "closeInf");
            return false;
        }
    }

    const float myPos3[3] = { a.pos.X, a.pos.Y, a.pos.Z };
    void* tankActor = nullptr;
    float aimArr[3] = {};
    float tankDist  = 0.0f;
    const int ammoMode = std::clamp(g_cfg.atAmmoMode, 0, 2);

    if (!br.atEngaging) {
        if (now < br.nextAtAt || traceBudget < 2) return false;
        br.nextAtAt = now + 0.50f;
        uint8_t slot = 0;
        char lname[96]{};
        void* launcher = FindBotAtLauncherWeapon(a.pawn, slot, lname, sizeof(lname));
        if (!launcher) {
            // Log AT-role loadouts missing a rocket launcher (capped per map) so multi-faction sweeps spot gaps!
            if (g_log && g_atUnkWeapLogs < 8) {
                void* weapCls = g_fnWeapClass ? g_fnWeapClass() : nullptr;
                const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(a.pawn) + 0x8C0);
                if (weapCls && inv.Data && inv.Num > 0 && inv.Num <= 16) {
                    char listBuf[384]{};
                    size_t pos = 0;
                    for (int32_t i = 0; i < inv.Num && pos + 8 < sizeof(listBuf); ++i) {
                        void* w = inv.Data[i];
                        if (!IsValidUObject(w) || !IsA(w, weapCls)) continue;
                        char wn[96]{};
                        if (!ReadUObjectName(w, wn, sizeof(wn))) continue;
                        pos += static_cast<size_t>(std::snprintf(listBuf + pos, sizeof(listBuf) - pos, "%s%s", pos ? "," : "", wn));
                    }
                    if (pos > 0) {
                        g_atUnkWeapLogs++;
                        g_log("HLLAI nativeAT unknown: team=%u role=%u inv=[%s]",
                            a.team, static_cast<unsigned>(a.role), listBuf);
                    }
                }
            }
            return false;
        }
        // Always log CDO ballistics once per launcher class per map (even before enemy tanks enter 180m!)
        const float worldGravMag = GetWorldGravityMag(a.moveComp);
        float initSpd = 10973.0f, initGrav = 1.0f;
        ReadAtBallistics(launcher, lname, worldGravMag, initSpd, initGrav);
        // Always keep bAutoReload cleared & respect atAmmoMode before checking ammo availability
        TopUpBotAmmo(launcher);
        if (ammoMode == 0) {
            const int32_t curTotal = g_fnWeapGetCurrentAmmo
                ? g_fnWeapGetCurrentAmmo(launcher)
                : static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(launcher) + 0x5F6));
            if (curTotal <= 0) {
                br.nextAtAt = now + 15.0f; // finite vanilla rockets expended
                br.atHuntUntil = 0.0f;
                return false;
            }
        }
        // Detect any living enemy tank within 180m (engage directly at 12..125m [PIAT 12..95m], or flank/hunt into LOS!)
        void* anyTank = nullptr;
        float anyAim[3] = {};
        float anyDist = 0.0f;
        if (!HLLTank::QueryEnemyTankForAT(a.team, myPos3, 400.0f, 18000.0f, &anyTank, anyAim, &anyDist) || !anyTank) {
            br.atHuntUntil = 0.0f;
            return false;
        }
        FVector hullCenter{};
        if (!GetTankHullCenter(anyTank, hullCenter)) {
            hullCenter = { anyAim[0], anyAim[1], anyAim[2] - 95.0f };
        }

        const bool isPiat    = StrContainsCI(lname, "piat");
        const bool isBazooka = StrContainsCI(lname, "bazooka");
        const float maxEngageCm = isPiat ? 9500.0f : 12500.0f;
        const float minEngageCm = 1200.0f;

        uint32_t curHull = 0, curTot = 0, maxTotHp = 0;
        ReadTankHealthForAT(anyTank, curHull, curTot, &maxTotHp);
        const FVector tankVel = GetActorVelocity(anyTank);
        const float tankSpd2D = std::hypot(tankVel.X, tankVel.Y);
        const bool tankFalling = std::fabs(tankVel.Z) > 85.0f;
        const float tankYaw = GetActorYawRad(anyTank);
        const float rawToBotLen = std::max(1.0f, Dist2D(a.pos, hullCenter));
        const float frontDot = std::cos(tankYaw) * ((a.pos.X - hullCenter.X) / rawToBotLen) +
                               std::sin(tankYaw) * ((a.pos.Y - hullCenter.Y) / rawToBotLen);
        // Avoid guaranteed ricochets into Heavy front glacis (maxTotHp >= 3200) or Bazooka vs Medium/Heavy front (maxTotHp >= 2000);
        // Panzerschreck & PIAT penetrate Medium fronts cleanly!
        const bool badFrontAngle =
            (frontDot > 0.78f && (maxTotHp >= 3200u || (isBazooka && maxTotHp >= 2000u)));
        const bool riskyLongMoving = (anyDist > 9500.0f && tankSpd2D > 300.0f);

        bool losOk = false;
        float aimZOff = 0.0f;
        if (anyDist >= minEngageCm && anyDist <= maxEngageCm && !badFrontAngle && !riskyLongMoving && !tankFalling) {
            const FVector shoulder{ a.pos.X, a.pos.Y, EyeZ(a) };
            const float estTof = rawToBotLen / std::max(500.0f, initSpd);
            const float estDrop = 0.5f * worldGravMag * initGrav * estTof * estTof;
            losOk = CheckAtProjectileClearance(world, a, anyTank, shoulder, hullCenter, estDrop, traceBudget, &aimZOff);
        }
        if (!losOk) {
            // Active AT tank-hunter maneuver: flank around to side/rear armor, dodge hedgerows, or close to 35..65m!
            if (now >= br.atHuntUntil || Dist2D(a.pos, br.atHuntGoal) < 220.0f) {
                const float toTankYaw = std::atan2(hullCenter.Y - a.pos.Y, hullCenter.X - a.pos.X);
                const float feetZ = a.pos.Z - a.hh;
                HLLNav::Vec3 rawGoal{ a.pos.X, a.pos.Y, feetZ };
                if (anyDist < minEngageCm) {
                    // Too close (<12m): back off to ~28m along clear angle
                    const float backYaw = toTankYaw + kPi + 0.35f * br.sideSign;
                    rawGoal.X = hullCenter.X + std::cos(backYaw) * 2800.0f;
                    rawGoal.Y = hullCenter.Y + std::sin(backYaw) * 2800.0f;
                } else if (badFrontAngle) {
                    // Flank laterally around to side/rear armor (45..58m) for clean penetrating shots!
                    const float flankAng = tankYaw + (kPi * 0.66f) * br.sideSign;
                    const float flankRad = 4500.0f + Rand01() * 1300.0f;
                    rawGoal.X = hullCenter.X + std::cos(flankAng) * flankRad;
                    rawGoal.Y = hullCenter.Y + std::sin(flankAng) * flankRad;
                } else if (anyDist > maxEngageCm - 500.0f || riskyLongMoving) {
                    // Beyond max range or fast distant tank: close in toward ~55m flank firing spot
                    const float apprYaw = toTankYaw + kPi + 0.45f * br.sideSign;
                    rawGoal.X = hullCenter.X + std::cos(apprYaw) * 5500.0f;
                    rawGoal.Y = hullCenter.Y + std::sin(apprYaw) * 5500.0f;
                } else {
                    // In range but blocked by hedgerow/fence/roof: sidestep 14..22m laterally to clear LOS!
                    br.sideSign = -br.sideSign;
                    const float flankYaw = toTankYaw + (kPi * 0.45f) * br.sideSign;
                    const float step = 1400.0f + Rand01() * 800.0f;
                    rawGoal.X = a.pos.X + std::cos(flankYaw) * step;
                    rawGoal.Y = a.pos.Y + std::sin(flankYaw) * step;
                }
                HLLNav::Vec3 nav{};
                if (HLLNav::ProjectToNavMesh(rawGoal, 650.0f, 750.0f, nav)) {
                    br.atHuntGoal = { nav.X, nav.Y, nav.Z };
                } else {
                    br.atHuntGoal = { rawGoal.X, rawGoal.Y, rawGoal.Z };
                }
                br.atHuntUntil = now + 5.5f;
            }
            return false;
        }
        tankActor = anyTank;
        tankDist  = anyDist;
        br.atHuntUntil = 0.0f;
        // Cancel any active rifle reload / ADS / trigger before switching natively to rocket launcher!
        ReleaseBotTrigger(a, br);
        SetBotRunning(a.pawn, br, false);
        SetBotTargeting(a.pawn, br, false, now);
        if (IsValidUObject(a.weapon) && a.weapon != launcher && IsBotWeaponReloading(a, br)) {
            InvokeWeaponStopReload(a.weapon);
            br.botReloading       = false;
            br.botReloadStartedAt = -99.0f;
            br.botCanReloadWaitAt = -99.0f;
            br.botReloadWeapon    = nullptr;
        }
        if (a.weapon != launcher) {
            g_fnCharEquipWeapon(a.pawn, launcher, true);
        }
        br.atEngaging         = true;
        br.atReloading        = false;
        br.atWeapon           = launcher;
        br.atSlot             = slot;
        br.atTank             = tankActor;
        br.atAimPos           = hullCenter;
        br.atReadyAt          = now + 0.45f;
        br.atEquipRetryAt     = now + 0.90f;
        br.atUntil            = now + 22.0f;
        br.atShotsLeft        = 3;
        br.atAimStableSince   = -1.0f;
        br.atReloadStartedAt  = -99.0f;
        br.atNextLosAt        = now + 0.30f;
        br.atLosClear         = true;
        br.atLosLostAt        = -1.0f;
        br.atCanFireBlockedAt = -1.0f;
        br.atAimZOffsetCm     = aimZOff;
        br.atNextGateLogAt    = now + 1.6f;
        if (g_log && ++g_atEquipLogs <= 20) {
            g_log("HLLAI nativeAT equip: team=%u dist=%.0fm slot=%u mode=%d weapon=%s",
                a.team, tankDist * 0.01f, static_cast<unsigned>(slot), ammoMode, lname);
        }
        return true;
    }

    // Active AT engagement: validate launcher
    if (!IsValidUObject(br.atWeapon)) {
        abortAt(4.0f, "invalidWeap");
        return false;
    }

    auto* wb = reinterpret_cast<uint8_t*>(br.atWeapon);
    // CRITICAL CRASH GUARD: keep bAutoReload (+0x5B8 bit 0) cleared and respect atAmmoMode every frame!
    TopUpBotAmmo(br.atWeapon);

    // Ensure launcher finishes equipping WITHOUT spamming CharEquipWeapon(bPlayAnim=true) every single frame!
    if (a.weapon != br.atWeapon) {
        if (now > br.atReadyAt + 3.05f) {
            abortAt(4.0f, "equipFail");
            return false;
        }
        SetBotRunning(a.pawn, br, false);
        SetBotTargeting(a.pawn, br, false, now);
        if (now >= br.atEquipRetryAt) {
            if (IsValidUObject(a.weapon) && IsBotWeaponReloading(a, br)) {
                InvokeWeaponStopReload(a.weapon);
                br.botReloading = false;
            }
            const bool playAnim = (now < br.atReadyAt + 1.35f);
            g_fnCharEquipWeapon(a.pawn, br.atWeapon, playAnim);
            br.atEquipRetryAt = now + 0.90f;
        }
        return true;
    }

    const uint8_t weapState = *(wb + 0x5E4);
    const bool nativeReloading = (g_fnWeapIsReloading && g_fnWeapIsReloading(br.atWeapon)) || (weapState == 3);
    const int32_t curClip = g_fnWeapGetAmmo
        ? g_fnWeapGetAmmo(br.atWeapon)
        : static_cast<int32_t>(*(wb + 0x5FA));
    const int32_t curTotal = g_fnWeapGetCurrentAmmo
        ? g_fnWeapGetCurrentAmmo(br.atWeapon)
        : static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(wb + 0x5F6));
    const int32_t curReserve = std::max<int32_t>(0, curTotal - curClip);

    // 1. Handle active trigger release first (pass bReleaseTrigger=true so +0xAD0 bit 1 re-arms single-shot launchers!)
    if (br.firing) {
        if (now >= br.holdUntil) {
            SetBotWantsToFirePrimary(a.pawn, false);
            if (g_fnWeapStopFire) g_fnWeapStopFire(br.atWeapon, 1, true);
            br.firing      = false;
            br.burstWeapon = nullptr;
            br.burstKind   = BurstKind::None;
            // Only abort immediately if in legacy mode 2 with no shots left, or out of all ammo
            if (br.atShotsLeft <= 0 && (ammoMode == 2 || (curClip <= 0 && curReserve <= 0))) {
                abortAt(4.5f + Rand01() * 2.0f, "shotsDone");
                return false;
            }
        }
        SetBotRunning(a.pawn, br, false);
        return true;
    }
    // Clear any stale bWantsToFire (+0x5D0) or un-released trigger (+0xAD0 bit 1) so StartFire never self-rejects at 0x00E47364
    if (*(wb + 0x5D0) != 0 && g_fnWeapStopFire) {
        SetBotWantsToFirePrimary(a.pawn, false);
        g_fnWeapStopFire(br.atWeapon, 1, true);
    }

    // 2. While WeaponState == Reloading: do NOT fire, lower ADS, stay crouched or seek nearby cover!
    if (nativeReloading) {
        br.atReloading        = true;
        br.atAimStableSince   = -1.0f;
        br.atLosLostAt        = -1.0f;
        br.atCanFireBlockedAt = -1.0f;
        if (br.atReloadStartedAt < 0.0f) br.atReloadStartedAt = now;
        ReleaseBotTrigger(a, br);
        SetBotRunning(a.pawn, br, false);
        SetBotTargeting(a.pawn, br, false, now);
        RequestStance(br, 1, kStancePrioCombat); // crouch while reloading
        br.atUntil = std::max(br.atUntil, now + 6.5f);
        if ((now - br.atReloadStartedAt) > 9.5f) {
            abortAt(5.0f, "reloadTimeout"); // reload watchdog fallback
            return false;
        }
        return true;
    }
    if (br.atReloading) {
        // Reload just finished!
        br.atReloading        = false;
        br.atReloadStartedAt  = -99.0f;
        br.atAimStableSince   = -1.0f;
        br.atCanFireBlockedAt = -1.0f;
        br.atReadyAt          = now + 0.20f;
        br.atNextLosAt        = now; // re-verify LOS immediately after reload
        if (br.atShotsLeft <= 0) {
            abortAt(4.5f + Rand01() * 2.0f, "reloadDone");
            return false;
        }
    }

    // 3. Modes 0 & 1: when clip reaches 0, trigger RE-verified AI-safe native StartReload (0x00E55D60)!
    if (ammoMode != 2 && curClip <= 0) {
        if (curReserve <= 0) {
            abortAt(12.0f, "noAmmo"); // finite ammo exhausted -> return to rifle
            return false;
        }
        ReleaseBotTrigger(a, br);
        SetBotRunning(a.pawn, br, false);
        SetBotTargeting(a.pawn, br, false, now);
        RequestStance(br, 1, kStancePrioCombat);
        br.atAimStableSince = -1.0f;
        if (br.atReloadStartedAt < 0.0f) br.atReloadStartedAt = now;
        // CRITICAL SAFETY GUARD: ONLY invoke StartReload (0x00E55D60) when CanReload (0x00E47110) returns true
        // AND reserve > 0 so 0x00E55DFB (HUD path 0x00C7FF60) is mathematically unreachable on AShooterAIController!
        if (g_fnWeapCanReload && g_fnWeapStartReload && g_fnWeapCanReload(br.atWeapon)) {
            char wname[96]{};
            ReadUObjectName(br.atWeapon, wname, sizeof(wname));
            g_fnWeapStartReload(br.atWeapon, false, false);
            const uint8_t postState = *(wb + 0x5E4);
            const bool started = (g_fnWeapIsReloading && g_fnWeapIsReloading(br.atWeapon)) ||
                                 (postState == 3) ||
                                 ((g_fnWeapGetAmmo ? g_fnWeapGetAmmo(br.atWeapon) : static_cast<int32_t>(*(wb + 0x5FA))) > 0);
            if (started) {
                g_stats.atReloads++;
                br.atReloading       = true;
                br.atReloadStartedAt = now;
                br.atUntil           = std::max(br.atUntil, now + 10.5f);
                if (g_log && (g_stats.atReloads <= 20 || (g_stats.atReloads % 10) == 0)) {
                    g_log("HLLAI nativeAT reload: team=%u weapon=%s mode=%d clip=%d res=%d state=%u total=%lld",
                        a.team, wname, ammoMode, curClip, curReserve,
                        static_cast<unsigned>(postState), static_cast<long long>(g_stats.atReloads));
                }
            }
        } else if ((now - br.atReloadStartedAt) > 3.5f) {
            if (g_log) {
                g_log("HLLAI nativeAT canReload timeout: state=%u lock=%u eqFlags=0x%x clip=%d res=%d",
                    static_cast<unsigned>(weapState), static_cast<unsigned>(*(wb + 0x668)),
                    *reinterpret_cast<const uint32_t*>(wb + 0x5D4), curClip, curReserve);
            }
            abortAt(5.0f, "canReloadTimeout");
            return false;
        }
        return true;
    }

    // 4. Refresh live enemy tank target (10.5..130m [PIAT 10.5..100m]) & check engagement timeout / shots remaining
    char wname[96]{};
    ReadUObjectName(br.atWeapon, wname, sizeof(wname));
    const bool isPiatNow = StrContainsCI(wname, "piat");
    const float maxRangeCm = isPiatNow ? 9500.0f : 12500.0f;

    if (now > br.atUntil || br.atShotsLeft <= 0) {
        abortAt(4.0f + Rand01() * 2.0f, now > br.atUntil ? "timeout" : "shotsLeft0");
        return false;
    }
    if (!HLLTank::QueryEnemyTankForAT(a.team, myPos3, 1050.0f, maxRangeCm + 500.0f, &tankActor, aimArr, &tankDist) || !tankActor) {
        abortAt(3.0f, "lostTank");
        return false;
    }
    br.atTank = tankActor;

    FVector hullCenter{};
    if (!GetTankHullCenter(tankActor, hullCenter)) {
        hullCenter = { aimArr[0], aimArr[1], aimArr[2] - 95.0f };
    }
    br.atAimPos = hullCenter;

    // 5. Native CDO ballistic solver + live World GravityZ + exact Mesh3P MuzzleLocation + moving-target lead (cap 8m)
    const float worldGravMag = GetWorldGravityMag(a.moveComp);
    float rocketSpeedCms = 10973.0f;
    float gravScale      = 1.0f;
    ReadAtBallistics(br.atWeapon, wname, worldGravMag, rocketSpeedCms, gravScale);

    const FVector launchOrigin = GetAtLaunchOrigin(a, br.atWeapon);
    FVector tankVel = GetActorVelocity(tankActor);
    const bool tankFalling = std::fabs(tankVel.Z) > 85.0f;
    // Suppress tiny PhysX idle chassis micro-jitter (<35 cm/s) on stationary tanks so stability timer doesn't flutter
    if (std::hypot(tankVel.X, tankVel.Y) < 35.0f) {
        tankVel.X = 0.0f;
        tankVel.Y = 0.0f;
        if (!tankFalling) tankVel.Z = 0.0f;
    }
    const FVector aimBase{ hullCenter.X, hullCenter.Y, hullCenter.Z + br.atAimZOffsetCm };
    const float rawDx = aimBase.X - launchOrigin.X;
    const float rawDy = aimBase.Y - launchOrigin.Y;
    const float rawHoriz = std::max(100.0f, std::hypot(rawDx, rawDy));
    float tof = rawHoriz / std::max(500.0f, rocketSpeedCms);

    // 2-step iterative lead + gravity drop solver from exact Mesh3P MuzzleLocation
    const float gEff = worldGravMag * gravScale;
    FVector aimLeadPos = aimBase;
    float desiredPitchDeg = 0.0f;
    float horiz = rawHoriz;
    float finalDropComp = 0.0f;
    for (int iter = 0; iter < 2; ++iter) {
        float lx = tankVel.X * tof;
        float ly = tankVel.Y * tof;
        float lz = tankVel.Z * tof * 0.5f;
        const float lmag = std::sqrt(lx * lx + ly * ly + lz * lz);
        if (lmag > 800.0f) { // cap lead at 8m (800cm)
            const float sc = 800.0f / lmag;
            lx *= sc; ly *= sc; lz *= sc;
        }
        aimLeadPos = { aimBase.X + lx, aimBase.Y + ly, aimBase.Z + lz };
        const float dx = aimLeadPos.X - launchOrigin.X;
        const float dy = aimLeadPos.Y - launchOrigin.Y;
        const float dz = aimLeadPos.Z - launchOrigin.Z;
        horiz = std::max(100.0f, std::hypot(dx, dy));
        finalDropComp = 0.5f * gEff * tof * tof;
        const float pitchRad = std::atan2(dz + finalDropComp, horiz);
        desiredPitchDeg = std::clamp(pitchRad * kRadDeg, -35.0f, 35.0f);
        const float cosP = std::max(0.55f, std::cos(desiredPitchDeg * kDegRad));
        tof = horiz / std::max(500.0f, rocketSpeedCms * cosP);
    }

    // Periodic projectile-channel + mid-arc LOS validation (4Hz) with upper-hull fallback
    if (now >= br.atNextLosAt && traceBudget >= 3) {
        br.atNextLosAt = now + 0.25f;
        float newOff = 0.0f;
        br.atLosClear = CheckAtProjectileClearance(world, a, tankActor, launchOrigin, hullCenter, finalDropComp, traceBudget, &newOff);
        if (br.atLosClear) {
            br.atAimZOffsetCm = newOff;
            br.atLosLostAt    = -1.0f;
        } else if (br.atLosLostAt < 0.0f) {
            br.atLosLostAt = now;
        }
    }

    // If tank moved behind cover/wall for >= 2.5s while AT bot is frozen aiming, abort cleanly & immediately flank-reposition!
    if (!br.atLosClear && br.atLosLostAt > 0.0f && (now - br.atLosLostAt) >= 2.5f) {
        const float toTankYaw = std::atan2(hullCenter.Y - a.pos.Y, hullCenter.X - a.pos.X);
        br.sideSign = -br.sideSign;
        const float flankYaw = toTankYaw + (kPi * 0.45f) * br.sideSign;
        const float step = 1400.0f + Rand01() * 800.0f;
        const HLLNav::Vec3 rawGoal{ a.pos.X + std::cos(flankYaw) * step, a.pos.Y + std::sin(flankYaw) * step, a.pos.Z - a.hh };
        HLLNav::Vec3 nav{};
        if (HLLNav::ProjectToNavMesh(rawGoal, 650.0f, 750.0f, nav)) {
            br.atHuntGoal = { nav.X, nav.Y, nav.Z };
        } else {
            br.atHuntGoal = { rawGoal.X, rawGoal.Y, rawGoal.Z };
        }
        br.atHuntUntil = now + 5.0f;
        abortAt(0.8f, "losLostReposition");
        return false;
    }

    SetBotRunning(a.pawn, br, false);
    SetBotTargeting(a.pawn, br, true, now);
    // CRITICAL FIX: Do NOT force crouching during AT aiming! Stay upright (0) if prone or if crouched LOS is blocked!
    if (!br.atLosClear && a.stance > 0) {
        RequestStance(br, 0, kStancePrioCloseEnemy);
    } else if (a.stance == 2) {
        RequestStance(br, 0, kStancePrioCloseEnemy);
    }

    const float dx = aimLeadPos.X - launchOrigin.X;
    const float dy = aimLeadPos.Y - launchOrigin.Y;
    br.desiredYaw   = std::atan2(dy, dx);
    br.desiredPitch = desiredPitchDeg;

    if (now < br.atReadyAt) {
        br.atAimStableSince = -1.0f;
        return true;
    }

    // 6. Ensure ADS delay & chamber state are ready BEFORE native CanFire() check (fixes post-reload canF=0!)
    if (IsValidUObject(g_lastWorld)) {
        EnsureBotAdsDelayReady(a, br, g_lastWorld);
    }
    if (curClip > 0 && *(wb + 0x5FB) == 0 && (*(wb + 0x71C) & 2u) == 0) {
        *(wb + 0x5FB) = 1;
    }

    // Fire gate: range 12..125m (PIAT 12..95m), ADS active, native CanFire(), yawErr & pitchErr <= 1.5 deg,
    // stable >= 0.22s, projectile/arc LOS clear
    const bool inRange       = (tankDist >= 1150.0f && tankDist <= maxRangeCm);
    const bool adsReady      = RifleReady(a, br, now);
    const bool canFireNative = (!g_fnWeapCanFire || g_fnWeapCanFire(br.atWeapon));
    const uint32_t pendEq    = *reinterpret_cast<const uint32_t*>(wb + 0x5DC);
    const float curAimYaw    = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
    const float yawErrDeg    = std::abs(WrapAngleRad(br.desiredYaw - curAimYaw)) * kRadDeg;
    const float pitchErrDeg  = std::abs(br.desiredPitch - br.lookPitch);

    if (!canFireNative && pendEq == 0u && weapState < 2u && adsReady) {
        if (br.atCanFireBlockedAt < 0.0f) br.atCanFireBlockedAt = now;
        if (a.stance > 0 && (now - br.atCanFireBlockedAt) >= 0.8f) {
            RequestStance(br, 0, kStancePrioCloseEnemy);
        } else if ((now - br.atCanFireBlockedAt) >= 3.5f) {
            abortAt(3.0f, "canFireBlocked");
            return false;
        }
    } else {
        br.atCanFireBlockedAt = -1.0f;
    }

    const bool gateOk = inRange && adsReady && canFireNative && weapState < 2 && !tankFalling &&
                        yawErrDeg <= 1.5f && pitchErrDeg <= 1.5f && br.atLosClear;
    if (gateOk) {
        if (br.atAimStableSince < 0.0f) br.atAimStableSince = now;
    } else {
        br.atAimStableSince = -1.0f;
        if (g_log && now >= br.atNextGateLogAt && ++g_atGateLogs <= 30) {
            br.atNextGateLogAt = now + 1.5f;
            const auto* pb = reinterpret_cast<const uint8_t*>(a.pawn);
            g_log("HLLAI nativeAT gate: team=%u dist=%.1fm st=%u canF=%d eq=0x%x pend=%u clip=%d res=%d ads=%d(f=%u) yErr=%.2f pErr=%.2f los=%d fall=%d stance=%u",
                a.team, tankDist * 0.01f, static_cast<unsigned>(weapState), canFireNative ? 1 : 0,
                *reinterpret_cast<const uint32_t*>(wb + 0x5D4), pendEq,
                curClip, curReserve, adsReady ? 1 : 0, static_cast<unsigned>(*(pb + 0x12A8) & 3u),
                yawErrDeg, pitchErrDeg, br.atLosClear ? 1 : 0, tankFalling ? 1 : 0, static_cast<unsigned>(a.stance));
        }
        return true;
    }

    if ((now - br.atAimStableSince) < 0.22f) return true;

    // Backblast safety (4m behind launcher) & 3.5m front clearance check for friendlies
    const float nx = dx / horiz, ny = dy / horiz;
    for (const auto& f : actors) {
        if (f.team != a.team || f.pawn == a.pawn) continue;
        const float fdx = f.pos.X - a.pos.X, fdy = f.pos.Y - a.pos.Y;
        const float along = fdx * nx + fdy * ny;
        const float perp  = std::abs(fdx * (-ny) + fdy * nx);
        if (along > 10.0f && along < 350.0f && perp < 110.0f) return true;
        if (along < -10.0f && along > -400.0f && perp < 130.0f) return true;
    }

    // Final fresh projectile-channel & parabolic mid-arc LOS check right at fire instant!
    if (traceBudget >= 3) {
        float finalOff = br.atAimZOffsetCm;
        if (!CheckAtProjectileClearance(world, a, tankActor, launchOrigin, hullCenter, finalDropComp, traceBudget, &finalOff)) {
            br.atLosClear       = false;
            br.atLosLostAt      = now;
            br.atAimStableSince = -1.0f;
            return true;
        }
        br.atAimZOffsetCm = finalOff;
    }

    // Fire ONE real native rocket via ServerStartFire_Impl!
    // Never touch clip (+0x5FA) in modes 0/1; only ensure bChambered if loaded and not chambering.
    TopUpBotAmmo(br.atWeapon);
    if (curClip > 0 && *(wb + 0x5FB) == 0 && (*(wb + 0x71C) & 2u) == 0) {
        *(wb + 0x5FB) = 1;
    }
    *reinterpret_cast<float*>(wb + 0x3B8) = 0.0f;

    uint32_t startHullHp = 0, startTotalHp = 0, maxTotalHp = 0;
    ReadTankHealthForAT(tankActor, startHullHp, startTotalHp, &maxTotalHp);
    const uint8_t  clipBefore = *(wb + 0x5FA);
    const uint16_t ammoBefore = *reinterpret_cast<uint16_t*>(wb + 0x5F6);

    PressBotTrigger(a, br, humanPos);

    const uint8_t  clipAfter  = *(wb + 0x5FA);
    const uint16_t ammoAfter  = *reinterpret_cast<uint16_t*>(wb + 0x5F6);
    // CRITICAL ACCOUNTING & TRIGGER-UNJAM FIX: only count a shot & enqueue PendingAtShot if the launcher ACTUALLY discharged!
    // If StartFire did not discharge synchronously, UNCONDITIONALLY call StopFire(weapon, 1, true) (NOT ReleaseBotTrigger,
    // because br.firing is still false!) so bWantsToFire (+0x5D0) never jams at 1 and +0xAD0 bit 1 is restored.
    if (clipAfter >= clipBefore && ammoAfter >= ammoBefore) {
        SetBotWantsToFirePrimary(a.pawn, false);
        if (g_fnWeapStopFire) g_fnWeapStopFire(br.atWeapon, 1, true);
        br.firing      = false;
        br.burstWeapon = nullptr;
        br.burstKind   = BurstKind::None;
        if (g_log && ++g_atNoFireLogs <= 20) {
            g_log("HLLAI nativeAT noFire: team=%u dist=%.0fm weapon=%s st=%u canF=%d eq=0x%x pend=%u wtf=%u ch=%u lock=%u trig=0x%x clip=%u res=%u",
                a.team, horiz * 0.01f, wname, static_cast<unsigned>(*(wb + 0x5E4)),
                (g_fnWeapCanFire && g_fnWeapCanFire(br.atWeapon)) ? 1 : 0,
                *reinterpret_cast<const uint32_t*>(wb + 0x5D4), *reinterpret_cast<const uint32_t*>(wb + 0x5DC),
                static_cast<unsigned>(*(wb + 0x5D0)), static_cast<unsigned>(*(wb + 0x5FB)),
                static_cast<unsigned>(*(wb + 0x668)), static_cast<unsigned>(*(wb + 0xAD0)),
                static_cast<unsigned>(clipAfter), static_cast<unsigned>(ammoAfter));
        }
        br.atReadyAt = now + 0.30f;
        return true;
    }

    br.firing           = true;
    br.burstWeapon      = br.atWeapon;
    br.burstKind        = BurstKind::None;
    br.holdUntil        = now + 0.14f;
    br.atReadyAt        = now + ((ammoMode == 2) ? 3.4f : 0.65f);
    br.atAimStableSince = -1.0f;
    br.atShotsLeft--;
    g_stats.atShots++;

    // Record pending shot for 3s HP-drop hit confirmation (persists even if AT bot dies!)
    if (g_pendingAtShots.size() < 64) {
        g_pendingAtShots.push_back({ tankActor, startTotalHp, startHullHp, now, horiz, a.team });
    }

    if (g_log && (g_stats.atShots <= 25 || (g_stats.atShots % 10) == 0)) {
        FVector tloc{};
        GetActorLocation(tankActor, tloc);
        const float tyaw = GetActorYawRad(tankActor);
        const float rlen = std::max(1.0f, Dist2D(a.pos, hullCenter));
        const float fDot = std::cos(tyaw) * ((a.pos.X - hullCenter.X) / rlen) +
                           std::sin(tyaw) * ((a.pos.Y - hullCenter.Y) / rlen);
        g_log("HLLAI nativeAT: team=%u dist=%.0fm weapon=%s spd=%.0f grav=%.2f worldG=%.0f pitch=%.1f err=%.2f/%.2f fDot=%.2f maxHp=%u muzZ=%.0f hullZ=%.0f(locZ=%.0f) clip=%u->%u res=%u->%u left=%d total=%lld",
            a.team, horiz * 0.01f, wname, rocketSpeedCms, gravScale, worldGravMag, desiredPitchDeg, yawErrDeg, pitchErrDeg,
            fDot, maxTotalHp, launchOrigin.Z, hullCenter.Z, tloc.Z,
            static_cast<unsigned>(clipBefore), static_cast<unsigned>(clipAfter),
            static_cast<unsigned>(ammoBefore), static_cast<unsigned>(ammoAfter),
            br.atShotsLeft, static_cast<long long>(g_stats.atShots));
    }
    return true;
}

void BroadcastSquadContact(SquadState& sq, const LivingActor& a, const BotRuntime& br,
                           const FVector& enemyPos, void* enemyPawn, float now) {
    sq.lastContactPos = enemyPos;
    sq.lastContactAt  = now;
    if (a.team == 1 || a.team == 2) {
        g_dir.teams[a.team].lastTeamContactAt = now;
    }
    if (br.isLeader || now > sq.contactUntil || !sq.contactFromLeader) {
        sq.contactZone       = enemyPos;
        sq.contactDirYaw     = std::atan2(enemyPos.Y - a.pos.Y, enemyPos.X - a.pos.X);
        sq.contactTargetPawn = enemyPawn;
        sq.contactUntil      = now + 8.0f;
        sq.contactFromLeader = br.isLeader;
    }
}

// R18 Item 1: AI-Safe Native Infantry Reload Controller (BotAmmo Modes 0 & 1)
//   * Calls g_fnWeapStartReload(w, false, false) STRICTLY guarded by g_fnWeapCanReload(w) && curReserve > 0
//     (making the 0x00E55DFB AIController HUD NULL-deref path mathematically unreachable!)
//   * Triggers on empty clip (curClip == 0) AND opportunistic tactical reload between fights
//     (!locked && now - targetSeenAt > 2.5s && !urgentRushing && curClip <= perClip/4 && !(flags_3D0 & 0x20),
//      respecting M1 Garand bCanOnlyReloadWhenEmpty!)
//   * While reloading: lowers ADS, stops sprint, releases trigger, halts prone movement (prevents prone-crawl abort),
//     steps to nearby cover if upright; 10.5s StopReload (VT+0x6A8) watchdog + 3.5s canReloadTimeout safety recovery.
bool UpdateBotWeaponReload(void* world, const LivingActor& a, BotRuntime& br,
                           const LivingActor* locked, const std::vector<LivingActor>& actors,
                           float now, int& traceBudget, bool underFire, float lodCooldownScale) {
    if (!IsValidUObject(a.weapon) || IsAtLauncherWeapon(a.weapon) ||
        ShouldBlockBotAtWeapon(g_cfg.forbidAiAtWeapons, false, IsAtRifleWeapon(a.weapon)) ||
        IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
        br.botCanReloadWaitAt = -99.0f;
        if (br.botReloading && (!IsValidUObject(a.weapon) || IsAtLauncherWeapon(a.weapon) ||
            (!(g_fnWeapIsReloading && g_fnWeapIsReloading(a.weapon)) &&
             *(reinterpret_cast<const uint8_t*>(a.weapon) + 0x5E4) != 3u))) {
            br.botReloading       = false;
            br.botReloadStartedAt = -99.0f;
            br.botReloadWeapon    = nullptr;
        }
        return false;
    }

    // Sample clip drain BEFORE TopUpBotAmmo so Mode 2 auto-refill never obscures burst round accounting!
    SampleBurstClipDrain(a.weapon, br, now);
    // Ensure bAutoReload (+0x5B8 bit 0) is cleared, bot MG bCanOnlyReloadDeployed (+0x828 bit 2) is cleared,
    // and Mode 1 reserve / Mode 2 clip are up to date BEFORE checking ammo/CanReload!
    TopUpBotAmmo(a.weapon);
    SyncBurstClipAfterTopUp(a.weapon, br);

    auto* wb = reinterpret_cast<uint8_t*>(a.weapon);
    const uint8_t reloadMode = *(wb + 0x3D9);
    const uint8_t perClip    = *(wb + 0x3E0);
    if (reloadMode == 3u || perClip == 0u || !IsNonAtFirearmWeapon(a.weapon)) {
        br.botReloading       = false;
        br.botReloadStartedAt = -99.0f;
        br.botCanReloadWaitAt = -99.0f;
        br.botReloadWeapon    = nullptr;
        return false;
    }

    const int botMode         = std::clamp(g_cfg.botAmmoMode, 0, 2);
    const uint8_t weapState   = *(wb + 0x5E4);
    const bool nativeReloading = (g_fnWeapIsReloading && g_fnWeapIsReloading(a.weapon)) || (weapState == 3u);
    const int32_t curClip     = GetWeaponClipAmmo(a.weapon);
    const int32_t curTotal    = GetWeaponTotalAmmo(a.weapon);
    const int32_t curReserve  = std::max<int32_t>(0, curTotal - curClip);

    // 1. Active native reload in progress
    if (nativeReloading) {
        if (!br.botReloading || br.botReloadWeapon != a.weapon) {
            br.botReloading       = true;
            br.botReloadStartedAt = now;
            br.botReloadWeapon    = a.weapon;
        }
        br.botCanReloadWaitAt = -99.0f;
        br.mgSuppressing      = false;
        br.autoSuppressing    = false;
        br.suppressingSmoke   = false;
        br.alertAdsScan       = false;
        br.adsHoldUntil       = 0.0f;
        ReleaseBotTrigger(a, br);
        SetBotRunning(a.pawn, br, false);
        SetBotTargeting(a.pawn, br, false, now);

        // If upright in a fight without cover, seek nearby cover (<6m) while reloading!
        if (a.stance != 2 && locked && !br.hasCover && traceBudget >= 4) {
            TryFindCover(world, a, br, *locked, actors, now, traceBudget, underFire || br.suppression > 35.0f, lodCooldownScale);
        }
        if (a.stance != 2 && br.hasCover && Dist2D(a.pos, br.coverPoint) < 220.0f) {
            RequestStance(br, 1, kStancePrioCombat);
        }

        // 10.5s StopReload (VT+0x6A8) watchdog: prevent any stalled reload montage/timer from hanging forever
        if ((now - br.botReloadStartedAt) > 10.5f) {
            InvokeWeaponStopReload(a.weapon);
            br.botReloading       = false;
            br.botReloadStartedAt = -99.0f;
            br.botCanReloadWaitAt = -99.0f;
            br.botReloadWeapon    = nullptr;
            // Last-resort recovery if clip stayed empty after watchdog reset
            const int32_t postClip  = GetWeaponClipAmmo(a.weapon);
            const int32_t postTotal = GetWeaponTotalAmmo(a.weapon);
            if (postClip <= 0 && postTotal > 0) {
                const uint8_t take = static_cast<uint8_t>(std::min<int32_t>(static_cast<int32_t>(perClip), postTotal));
                *(wb + 0x5FA) = take;
                *(wb + 0x5FB) = 1u;
            }
            return false;
        }
        return true;
    }

    // Reload just completed cleanly!
    if (br.botReloading) {
        br.botReloading       = false;
        br.botReloadStartedAt = -99.0f;
        br.botCanReloadWaitAt = -99.0f;
        br.botReloadWeapon    = nullptr;
        br.nextShotAt         = std::max(br.nextShotAt, now + 0.14f);
    }

    // Mode 2 (Infinite Ammo, No Reload): never trigger native reloads
    if (botMode == 2) {
        br.botCanReloadWaitAt = -99.0f;
        return false;
    }

    // Completely dry weapon -> hand off to HandleBotOutOfAmmo
    if (curClip <= 0 && curReserve <= 0) {
        br.botCanReloadWaitAt = -99.0f;
        return false;
    }

    const uint32_t cfgFlags   = *reinterpret_cast<const uint32_t*>(wb + 0x3D0);
    const bool onlyWhenEmpty  = (cfgFlags & 0x20u) != 0u; // M1 Garand bCanOnlyReloadWhenEmpty
    const bool needEmptyReload = (curClip <= 0 && curReserve > 0);
    const int32_t tacThresh   = std::max<int32_t>(1, static_cast<int32_t>(perClip) / 4);
    const bool wantTacticalReload =
        !needEmptyReload &&
        (curReserve > 0) &&
        (curClip > 0) &&
        (curClip <= tacThresh) &&
        !onlyWhenEmpty &&
        (locked == nullptr) &&
        ((now - br.targetSeenAt) > 2.5f) &&
        ((now - br.hurtAt) > 2.5f) &&
        !br.urgentRushing &&
        !br.firing &&
        (br.mgTargetPriority != 1u);

    if (!needEmptyReload && !wantTacticalReload) {
        br.botCanReloadWaitAt = -99.0f;
        return false;
    }

    // Don't start optional tactical reload while crawling prone with velocity
    if (wantTacticalReload && a.stance == 2 && std::hypot(a.vel.X, a.vel.Y) > 15.0f) {
        return false;
    }

    // Lower ADS, stop sprint, release trigger (and clear stale bWantsToFire so CanReload succeeds!)
    ReleaseBotTrigger(a, br);
    if (*(wb + 0x5D0) != 0u && g_fnWeapStopFire) {
        SetBotWantsToFirePrimary(a.pawn, false);
        g_fnWeapStopFire(a.weapon, 1, true);
    }
    SetBotRunning(a.pawn, br, false);
    SetBotTargeting(a.pawn, br, false, now);
    br.adsHoldUntil     = 0.0f;
    br.alertAdsScan     = false;
    br.mgSuppressing    = false;
    br.autoSuppressing  = false;
    br.suppressingSmoke = false;

    if (br.botCanReloadWaitAt < 0.0f) {
        br.botCanReloadWaitAt = now;
    }

    // STRICT AI CRASH GUARD: invoke StartReload(w, false, false) ONLY when CanReload(w) == true AND curReserve > 0
    // (AND GetWeaponTotalAmmo(w) > 0), making 0x00E55DFB HUD NULL-deref mathematically unreachable!
    if (g_fnWeapCanReload && g_fnWeapStartReload && curReserve > 0 &&
        GetWeaponTotalAmmo(a.weapon) > 0 && g_fnWeapCanReload(a.weapon)) {
        g_fnWeapStartReload(a.weapon, false, false);
        const uint8_t postState = *(wb + 0x5E4);
        const bool started = (g_fnWeapIsReloading && g_fnWeapIsReloading(a.weapon)) ||
                             (postState == 3u) ||
                             (GetWeaponClipAmmo(a.weapon) > curClip);
        if (started) {
            g_stats.botReloads++;
            br.botReloading       = true;
            br.botReloadStartedAt = now;
            br.botCanReloadWaitAt = -99.0f;
            br.botReloadWeapon    = a.weapon;
            if (a.stance != 2 && locked && !br.hasCover && traceBudget >= 4) {
                TryFindCover(world, a, br, *locked, actors, now, traceBudget, underFire || br.suppression > 35.0f, lodCooldownScale);
            }
            return true;
        }
    }

    // 3.5s canReloadTimeout safety recovery (never freeze on an empty weapon when reserve > 0!)
    if (needEmptyReload) {
        if ((now - br.botCanReloadWaitAt) > 3.5f) {
            *(wb + 0x5B8) &= ~1u;
            *(wb + 0x828) &= ~0x04u;
            if ((*(wb + 0x5D4) & 0x05u) == 0u) *(wb + 0x5D4) |= 0x01u;
            if (a.stance == 2) RequestStance(br, 1, kStancePrioCombat);
            const int32_t latestTotal = GetWeaponTotalAmmo(a.weapon);
            if (latestTotal > 0) {
                // Transfer existing reserve into clip without creating free bullets (respects Mode 0 totalAmmo!)
                const uint8_t take = static_cast<uint8_t>(std::min<int32_t>(static_cast<int32_t>(perClip), latestTotal));
                *(wb + 0x5FA) = take;
                *(wb + 0x5FB) = 1u;
            }
            br.botCanReloadWaitAt = -99.0f;
            return false;
        }
        return true; // Hold fire & halt prone crawl while waiting for CanReload to become true
    }

    // Optional tactical reload couldn't start immediately: abandon quietly after 1.2s
    if ((now - br.botCanReloadWaitAt) > 1.2f) {
        br.botCanReloadWaitAt = -99.0f;
    }
    return false;
}

// R18 Item 1: BotAmmo Mode 0 Graceful 3-Tier Out-of-Ammo Handler
//   Tier 1: Swap to any loaded secondary sidearm in pawn->Inventory (+0x8C0) via g_fnCharEquipWeapon
//           (and auto-re-equip primary if resupplied via player Ammo Box!)
//   Tier 2: If ALL firearms are dry and enemy < 12m: equip melee (knife/spade/feldspaten/fairbairn),
//           lower ADS, charge < 2.1m, pulse StartFire/StopFire!
//   Tier 3: If >= 12m dry: set br.outOfAmmo = true, release trigger/ADS, skip firing/MG/smoke suppression
//           so bot NEVER freezes aiming an empty gun; still advances into cap circles, takes cover, throws
//           smoke/frags, and auto-recovers when resupplied!
bool HandleBotOutOfAmmo(const LivingActor& a, BotRuntime& br, const LivingActor* locked,
                        const std::vector<LivingActor>& actors, float now) {
    const int botMode = std::clamp(g_cfg.botAmmoMode, 0, 2);
    const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(a.pawn) + 0x8C0);
    const bool invValid = (inv.Data && inv.Num > 0 && inv.Num <= 16);

    // Live F8 switch from Mode 0 -> Mode 1/2: auto-recover any dry/melee/secondary bot back to primary firearm!
    if (botMode != 0) {
        const bool holdingMelee = IsMeleeWeapon(a.weapon);
        const bool needRecover  = br.outOfAmmo || br.meleeCharging || br.usingSecondary || holdingMelee;
        br.outOfAmmo     = false;
        br.meleeCharging = false;
        if (needRecover && g_fnCharEquipWeapon && invValid && IsValidUObject(inv.Data[0]) &&
            IsNonAtFirearmWeapon(inv.Data[0])) {
            TopUpBotAmmo(inv.Data[0]);
            if (a.weapon != inv.Data[0]) {
                if (now >= br.drySwapUntil) {
                    ReleaseBotTrigger(a, br);
                    SetBotTargeting(a.pawn, br, false, now);
                    br.adsHoldUntil = 0.0f;
                    g_fnCharEquipWeapon(a.pawn, inv.Data[0], true);
                    br.drySwapUntil = now + 0.8f;
                }
                // Keep usingSecondary set until a.weapon actually becomes inv.Data[0] so retries succeed!
                br.usingSecondary = true;
                ReleaseBotTrigger(a, br);
                SetBotTargeting(a.pawn, br, false, now);
                return true; // Never fall through to rifle FireController while swapping off pistol/melee!
            }
            br.usingSecondary = false;
        } else if (holdingMelee) {
            ReleaseBotTrigger(a, br);
            SetBotTargeting(a.pawn, br, false, now);
            return true;
        } else {
            br.usingSecondary = false;
        }
        return false;
    }

    // Mode 0: check if currently holding a loaded non-AT firearm
    if (IsNonAtFirearmWeapon(a.weapon) && GetWeaponTotalAmmo(a.weapon) > 0) {
        br.outOfAmmo     = false;
        br.meleeCharging = false;
        if (invValid && a.weapon == inv.Data[0]) {
            br.usingSecondary = false;
        }
        // If fighting with secondary sidearm and primary slot 0 was resupplied via Ammo Box, swap back to primary!
        if (br.usingSecondary && !br.firing && !IsBotWeaponReloading(a, br) && now >= br.drySwapUntil &&
            g_fnCharEquipWeapon && invValid && IsValidUObject(inv.Data[0]) &&
            inv.Data[0] != a.weapon && IsNonAtFirearmWeapon(inv.Data[0]) && GetWeaponTotalAmmo(inv.Data[0]) > 0) {
            ReleaseBotTrigger(a, br);
            SetBotTargeting(a.pawn, br, false, now);
            br.adsHoldUntil = 0.0f;
            g_fnCharEquipWeapon(a.pawn, inv.Data[0], true);
            br.drySwapUntil = now + 1.0f;
            return true; // Keep usingSecondary until a.weapon == inv.Data[0] on next tick
        }
        return false;
    }

    // Current weapon is empty (or melee): check Inventory for ANY loaded non-AT firearm
    // (prefers primary slot 0 if resupplied via Ammo Box, else Tier 1 swaps to loaded secondary sidearm!)
    void* loadedWeap = FindLoadedFirearmInInventory(a.pawn, a.weapon, true);
    if (loadedWeap && g_fnCharEquipWeapon) {
        br.outOfAmmo     = false;
        br.meleeCharging = false;
        if (now >= br.drySwapUntil) {
            const bool isSecondary = (invValid && loadedWeap != inv.Data[0]);
            ReleaseBotTrigger(a, br);
            SetBotTargeting(a.pawn, br, false, now);
            br.adsHoldUntil = 0.0f;
            g_fnCharEquipWeapon(a.pawn, loadedWeap, true);
            if (isSecondary && !br.usingSecondary) {
                g_stats.botDrySwaps++;
            }
            br.usingSecondary = isSecondary;
            br.drySwapUntil   = now + 1.1f;
        }
        return true;
    }

    // ALL firearms in Inventory are dry! Check for enemy within 12m (1200cm) for Tier 2 Melee Charge
    const uint8_t enemyTeam = (a.team == 1u) ? 2u : 1u;
    const LivingActor* meleeTarget = nullptr;
    float bestMeleeDist = 1200.0f;
    if (locked && locked->health > 0.0f) {
        const float d = Dist2D(a.pos, locked->pos);
        if (d < bestMeleeDist && std::fabs(locked->pos.Z - a.pos.Z) < 350.0f) {
            bestMeleeDist = d;
            meleeTarget   = locked;
        }
    }
    if (!meleeTarget) {
        g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, [&](const SpatialGrid::Entry& ge) {
            if (ge.team != enemyTeam) return;
            const LivingActor& e = actors[ge.actorIdx];
            if (e.health <= 0.0f || std::fabs(e.pos.Z - a.pos.Z) > 350.0f) return;
            const float d = Dist2D(a.pos, e.pos);
            if (d < bestMeleeDist) {
                bestMeleeDist = d;
                meleeTarget   = &e;
            }
        });
    }

    void* meleeWeap = FindMeleeWeaponInInventory(a.pawn);
    if (meleeTarget && meleeWeap && !IsNativelyVaulting(a.moveComp) && !br.vaultAligning) {
        // Tier 2: Close Melee Charge (< 12m)!
        br.outOfAmmo        = true;
        br.meleeCharging    = true;
        br.mgSuppressing    = false;
        br.autoSuppressing  = false;
        br.suppressingSmoke = false;
        br.squadContactAim  = false;
        br.alertAdsScan     = false;
        br.adsHoldUntil     = 0.0f;
        br.targetPawn       = meleeTarget->pawn;
        br.targetPos        = meleeTarget->pos;
        br.targetDist       = bestMeleeDist;
        SetBotTargeting(a.pawn, br, false, now);
        RequestStance(br, 0, kStancePrioCloseEnemy);

        if (a.weapon != meleeWeap && g_fnCharEquipWeapon) {
            if (now >= br.drySwapUntil) {
                ReleaseBotTrigger(a, br);
                g_fnCharEquipWeapon(a.pawn, meleeWeap, true);
                br.drySwapUntil = now + 0.9f;
                g_stats.botDrySwaps++;
            }
            return true;
        }

        const float dx = meleeTarget->pos.X - a.pos.X;
        const float dy = meleeTarget->pos.Y - a.pos.Y;
        br.desiredYaw   = std::atan2(dy, dx);
        br.desiredPitch = std::clamp(std::atan2(ChestZ(*meleeTarget) - EyeZ(a), std::max(50.0f, bestMeleeDist)) * kRadDeg, -40.0f, 40.0f);

        // Pulse native melee StartFire/StopFire when within 2.1m (210cm)!
        if (br.firing && now >= br.holdUntil) {
            br.firing      = false;
            br.burstWeapon = nullptr;
            br.burstKind   = BurstKind::None;
            SetBotWantsToFirePrimary(a.pawn, false);
            if (g_fnWeapStopFire && IsValidUObject(a.weapon)) {
                g_fnWeapStopFire(a.weapon, 1, true);
            }
        }
        if (bestMeleeDist < 210.0f && a.weapon == meleeWeap) {
            if (!br.firing && now >= br.nextMeleeSwingAt && g_fnWeapStartFire) {
                g_fnWeapStartFire(a.weapon, 1);
                br.firing           = true;
                br.burstWeapon      = a.weapon;
                br.burstKind        = BurstKind::None;
                br.holdUntil        = now + 0.12f;
                br.nextMeleeSwingAt = now + 0.65f;
            }
        } else {
            ReleaseBotTrigger(a, br);
        }
        return true;
    }

    // Tier 3: Dry >= 12m (or no melee weapon) — NEVER freeze aiming an empty gun!
    // Bot stays mobile: advances into cap circles, takes cover when shot, throws smoke/frags,
    // and auto-recovers the instant resupplied by an Ammo Box!
    br.outOfAmmo        = true;
    br.meleeCharging    = false;
    br.mgSuppressing    = false;
    br.autoSuppressing  = false;
    br.suppressingSmoke = false;
    br.squadContactAim  = false;
    br.alertAdsScan     = false;
    br.adsHoldUntil     = 0.0f;
    br.targetPawn       = nullptr;
    ReleaseBotTrigger(a, br);
    SetBotTargeting(a.pawn, br, false, now);
    if ((now - br.hurtAt) < 3.0f || br.suppression > 55.0f) {
        RequestStance(br, 1, kStancePrioCombat);
    }
    return true;
}

// ===========================================================================
// Zombie Mod — Dedicated Simple Horde Charge & Native Lethal Melee Combat
//   * Melee-only (auto-equips faction shovel/knife, never fires guns/grenades/AT)
//   * Brainless relentless sprint straight toward the active strongpoint black circle
//   * Wide multi-lane fan + encircling black-circle spread + individual repulsion
//   * Distributed target aggro (avoids piling all zombies onto 1 human)
//   * Native AShooterWeapon_Melee swing + OnMeleeAttackHitNotifyTriggered hit/kill
// ===========================================================================
std::unordered_map<void*, int> g_zombieTargetClaims;
int64_t g_zombieKillLogs = 0;

NavCommand UpdateZombieCombatAndGoal(const LivingActor& a, BotRuntime& br,
                                     const std::vector<LivingActor>& actors,
                                     float now) {
    NavCommand cmd{};
    // Always upright, never ADS, never suppress/grenade/AT/cover
    br.outOfAmmo          = false;
    br.usingSecondary     = false;
    br.botReloading       = false;
    br.botCanReloadWaitAt = -99.0f;
    br.atEngaging         = false;
    br.atReloading        = false;
    br.mgSuppressing      = false;
    br.autoSuppressing    = false;
    br.suppressingSmoke   = false;
    br.squadContactAim    = false;
    br.alertAdsScan       = false;
    br.hasCover           = false;
    br.burstFollowThrough = false;
    br.adsHoldUntil       = 0.0f;
    br.urgentRushing      = true;
    SetBotTargeting(a.pawn, br, false, now);
    RequestStance(br, 0, kStancePrioCloseEnemy);

    if (a.health < br.lastHealth - 0.5f) {
        br.hurtAt = now;
        g_stats.damageHits++;
    }
    br.lastHealth = a.health;

    // 1. Guarantee melee weapon is equipped & has clean bot melee reach (215cm * 1.1 = 236cm <= 300cm native cap)
    void* activeMelee = IsMeleeWeapon(a.weapon) ? a.weapon : nullptr;
    if (!activeMelee) {
        void* invMelee = FindMeleeWeaponInInventory(a.pawn);
        if (invMelee && g_fnCharEquipWeapon && now >= br.drySwapUntil) {
            ReleaseBotTrigger(a, br);
            g_fnCharEquipWeapon(a.pawn, invMelee, true);
            br.drySwapUntil = now + 0.55f;
        }
    } else if (IsBotOwnedWeaponInstance(activeMelee)) {
        auto* mw = reinterpret_cast<uint8_t*>(activeMelee);
        float& mRange = *reinterpret_cast<float*>(mw + 0xBB0);
        if (std::isfinite(mRange) && mRange > 10.0f && mRange < 215.0f) {
            mRange = 215.0f;
        }
    }

    // 2. Finish prior melee trigger pulse cleanly (bCancel=false preserves swing montage!)
    if (br.firing && now >= br.holdUntil) {
        br.firing      = false;
        br.burstWeapon = nullptr;
        br.burstKind   = BurstKind::None;
        SetBotWantsToFirePrimary(a.pawn, false);
        if (g_fnWeapStopFire && IsValidUObject(a.weapon)) {
            g_fnWeapStopFire(a.weapon, 1, false);
        }
    }

    // 3. Resolve pending native melee hit trace at the apex of the swing (~0.22s after StartFire)
    const uint8_t enemyTeam = (a.team == 1u) ? 2u : 1u;
    if (br.zombieMeleeHitPending && now >= br.zombieMeleeHitAt) {
        br.zombieMeleeHitPending = false;
        const LivingActor* hitVictim = nullptr;
        float hitVictimDist = 275.0f;
        for (const auto& e : actors) {
            if (e.team != enemyTeam || e.health <= 0.0f) continue;
            const float d = Dist2D(a.pos, e.pos);
            const float dz = std::fabs(e.pos.Z - a.pos.Z);
            if (dz > 200.0f) continue;
            if (e.pawn == br.zombieMeleeTarget && d <= 285.0f) {
                hitVictim = &e;
                hitVictimDist = d;
                break;
            }
            if (d < hitVictimDist) {
                hitVictim = &e;
                hitVictimDist = d;
            }
        }
        if (hitVictim && activeMelee && g_fnWeapMeleeHitNotify && IsValidUObject(hitVictim->pawn)) {
            const float dx = hitVictim->pos.X - a.pos.X;
            const float dy = hitVictim->pos.Y - a.pos.Y;
            const float aimYaw = std::atan2(dy, dx);
            const float targetZ = (hitVictim->stance == 2) ? (hitVictim->pos.Z - 14.0f) : ChestZ(*hitVictim);
            const float aimPitch = std::clamp(
                std::atan2(targetZ - EyeZ(a), std::max(35.0f, hitVictimDist)) * kRadDeg, -55.0f, 45.0f);
            br.desiredYaw   = aimYaw;
            br.desiredPitch = aimPitch;
            br.aimYaw       = aimYaw;
            br.lookPitch    = aimPitch;
            br.hasAimBodyInit = true;
            SetBotControlRotation(a.controller, { aimPitch, aimYaw * kRadDeg, 0.0f });
            SetBotBodyYaw(a.pawn, aimYaw, 0.06f);

            const auto* vp = reinterpret_cast<const uint8_t*>(hitVictim->pawn);
            const float hpBefore = *reinterpret_cast<const float*>(vp + 0xAA4);
            const uint8_t hsBefore = *(vp + 0xAB4);

            g_fnWeapMeleeHitNotify(activeMelee);

            const float hpAfter = *reinterpret_cast<const float*>(vp + 0xAA4);
            const uint8_t hsAfter = *(vp + 0xAB4);
            if (hpAfter < hpBefore - 0.5f || (hsBefore == 2 && hsAfter != 2)) {
                g_stats.zombieMeleeHits++;
                if (hpAfter <= 0.0f || hsAfter != 2) {
                    g_stats.zombieMeleeKills++;
                    g_zombieKillLogs++;
                    if (g_log && (g_zombieKillLogs <= 12 || (g_zombieKillLogs % 10) == 0)) {
                        char wnm[96]{};
                        ReadUObjectName(activeMelee, wnm, sizeof(wnm));
                        g_log("[ZOMBIE-KILL] #%lld zombieTeam=%u killer=0x%p victim=0x%p(bot=%d) dist=%.0fcm weap=%s hp=%.0f->%.0f",
                              static_cast<long long>(g_stats.zombieMeleeKills),
                              static_cast<unsigned>(a.team), a.pawn, hitVictim->pawn,
                              hitVictim->isBot ? 1 : 0, hitVictimDist, wnm[0] ? wnm : "melee",
                              hpBefore, hpAfter);
                    }
                }
            }
        }
        br.zombieMeleeTarget = nullptr;
    }

    // 4. Determine active strongpoint black circle to swarm
    const auto& tp = g_dir.teams[a.team];
    bool hasSp = false;
    FVector spPos{};
    if (tp.hasAtk && tp.hasDef) {
        // Warfare: 75% rush enemy strongpoint; 25% (or 40% if own point is contested) rush to clear own strongpoint
        const bool swarmOwn = (tp.defUrgent && ((br.brainSlot % 5u) < 2u)) || ((br.brainSlot % 4u) == 0u);
        spPos = swarmOwn ? tp.def.pos : tp.atk.pos;
        hasSp = true;
    } else if (tp.hasAtk) {
        spPos = tp.atk.pos;
        hasSp = true;
    } else if (tp.hasDef) {
        spPos = tp.def.pos;
        hasSp = true;
    }

    const float distToSp = hasSp ? Dist2D(a.pos, spPos) : 999999.0f;

    // 5. Pick closest distributed living human/enemy within aggro chase radius
    const bool recentlyHurt = (now - br.hurtAt) < 5.0f;
    const float chaseRadiusCm = recentlyHurt ? 14000.0f : (distToSp < 5500.0f ? 11500.0f : 7800.0f);
    const LivingActor* chaseTarget = nullptr;
    float bestScore = 1e30f;
    float bestDist  = 1e30f;

    for (const auto& e : actors) {
        if (e.team != enemyTeam || e.health <= 0.0f) continue;
        if (std::fabs(e.pos.Z - a.pos.Z) > 900.0f) continue;
        const float d = Dist2D(a.pos, e.pos);
        if (d > chaseRadiusCm) continue;
        const int claimers = g_zombieTargetClaims[e.pawn];
        float score = ComputeZombieTargetScore(d, claimers);
        if (hasSp && Dist2D(e.pos, spPos) < 4800.0f) score -= 1200.0f; // Prioritize humans inside/near black circle
        if (e.pawn == br.targetPawn) score -= 850.0f;                  // Mild target stickiness
        if (score < bestScore) {
            bestScore   = score;
            bestDist    = d;
            chaseTarget = &e;
        }
    }

    if (chaseTarget) {
        g_zombieTargetClaims[chaseTarget->pawn]++;
        br.meleeCharging = true;
        br.targetPawn    = chaseTarget->pawn;
        br.targetPos     = chaseTarget->pos;
        br.targetDist    = bestDist;
        br.targetSeenAt  = now;
        br.tacState      = 2;

        const float dx = chaseTarget->pos.X - a.pos.X;
        const float dy = chaseTarget->pos.Y - a.pos.Y;
        const float targetZ = (chaseTarget->stance == 2) ? (chaseTarget->pos.Z - 14.0f) : ChestZ(*chaseTarget);
        br.desiredYaw   = std::atan2(dy, dx);
        br.desiredPitch = std::clamp(std::atan2(targetZ - EyeZ(a), std::max(40.0f, bestDist)) * kRadDeg, -55.0f, 45.0f);

        cmd.wantMove   = (bestDist > 115.0f);
        // Drop sprint at <= 320cm so bIsRunning is cleanly false when entering 230cm melee swing range!
        cmd.wantSprint = (bestDist > 320.0f) && !br.firing && !br.zombieMeleeHitPending;
        cmd.lookAtGoal = (bestDist > 340.0f);
        cmd.goal       = { chaseTarget->pos.X, chaseTarget->pos.Y, chaseTarget->pos.Z - a.hh };

        if (bestDist <= 320.0f) {
            SetBotRunning(a.pawn, br, false);
        }

        // Trigger native melee swing when within 230cm!
        if (bestDist <= 230.0f && std::fabs(chaseTarget->pos.Z - a.pos.Z) <= 185.0f &&
            activeMelee && !IsNativelyVaulting(a.moveComp) && !br.vaultAligning) {
            if (!br.firing && !br.zombieMeleeHitPending && now >= br.nextMeleeSwingAt && g_fnWeapStartFire) {
                SetBotRunning(a.pawn, br, false);
                SetBotControlRotation(a.controller, { br.desiredPitch, br.desiredYaw * kRadDeg, 0.0f });
                SetBotWantsToFirePrimary(a.pawn, true);
                g_fnWeapStartFire(activeMelee, 1);
                br.firing                = true;
                br.burstWeapon           = activeMelee;
                br.burstKind             = BurstKind::None;
                br.holdUntil             = now + 0.12f;
                br.zombieMeleeHitPending = true;
                br.zombieMeleeHitAt      = now + 0.22f;
                br.zombieMeleeTarget     = chaseTarget->pawn;
                br.nextMeleeSwingAt      = now + 0.72f;
                g_stats.zombieSwings++;
            }
        }
        return cmd;
    }

    // 6. No human in immediate chase range -> relentless spread-out horde rush into the black circle!
    br.meleeCharging = false;
    br.targetPawn    = nullptr;
    br.targetDist    = 0.0f;
    br.tacState      = 1;

    if (hasSp) {
        if (now >= br.zombieWanderAt) {
            br.zombieWanderAt    = now + 7.0f + static_cast<float>(br.brainSlot % 7u);
            br.zombieWanderAngle = static_cast<float>(br.brainSlot) * 2.399963f + Rand01() * 1.1f;
        }
        FVector goal = spPos;
        if (distToSp > 3400.0f) {
            // Wide multi-lane fan while charging toward the black circle
            const float invD = 1.0f / std::max(1.0f, distToSp);
            const float dirX = (spPos.X - a.pos.X) * invD;
            const float dirY = (spPos.Y - a.pos.Y) * invD;
            const float lat  = ComputeZombieLaneOffsetCm(br.brainSlot, distToSp);
            // Aim at an encircling point on the black circle rim plus lateral lane offset
            const float rimAng = static_cast<float>(br.brainSlot) * 2.399963f;
            const float rimR   = 900.0f + static_cast<float>(br.brainSlot % 5u) * 450.0f;
            goal.X = spPos.X + std::cos(rimAng) * rimR - dirY * lat;
            goal.Y = spPos.Y + std::sin(rimAng) * rimR + dirX * lat;
        } else {
            // Inside/around black circle: fan out and sweep across the entire capture zone (8m..34m)
            const float r = 800.0f + static_cast<float>(br.brainSlot % 7u) * 420.0f;
            goal.X = spPos.X + std::cos(br.zombieWanderAngle) * r;
            goal.Y = spPos.Y + std::sin(br.zombieWanderAngle) * r;
        }
        HLLNav::Vec3 snapped{};
        if (HLLNav::ProjectToNavMesh({ goal.X, goal.Y, goal.Z }, 450.0f, 600.0f, snapped)) {
            goal = { snapped.X, snapped.Y, snapped.Z };
        }
        cmd.wantMove   = (Dist2D(a.pos, goal) > 180.0f);
        cmd.wantSprint = true;
        cmd.lookAtGoal = true;
        cmd.goal       = goal;
    } else {
        cmd.wantMove   = false;
        cmd.wantSprint = false;
        cmd.lookAtGoal = false;
    }
    return cmd;
}

void UpdateCombat(void* world, const LivingActor& a, BotRuntime& br, SquadState& sq,
                  const std::vector<LivingActor>& actors, float now, float dt,
                  int& traceBudget, bool nearHuman, const FVector* humanPos,
                  float lodCooldownScale = 1.0f) {
    br.autoSuppressing = false;
    br.squadContactAim = false;
    // Detect fresh damage -> immediate combat alertness, squad contact alert, suppression spike & KPI hit accounting
    if (a.health < br.lastHealth - 0.5f) {
        br.hurtAt = now;
        br.breakOffUntil = 0.0f;
        br.suppression = std::min(100.0f, br.suppression + 45.0f);
        g_stats.damageHits++;
        if ((now - br.heardAt) < 4.0f && Dist2D(a.pos, br.heardPos) < 12000.0f) {
            BroadcastSquadContact(sq, a, br, br.heardPos, nullptr, now);
        } else if ((now - br.lastEnemyAt) < 6.0f) {
            BroadcastSquadContact(sq, a, br, br.lastEnemyPos, br.targetPawn, now);
        }
        // Audit friendly frag TK (if a same-team frag landed within 9m in the last 6s)
        for (const auto& rf : g_recentFrags) {
            if (rf.team == a.team && (now - rf.at) > 0.4f && (now - rf.at) < 6.5f &&
                Dist2D(a.pos, rf.pos) < 920.0f) {
                g_stats.fragFriendlyHits++;
                break;
            }
        }
    }
    br.lastHealth = a.health;
    const bool underFire = (now - br.hurtAt) < 4.0f;
    br.suppressingSmoke = false;

    // Maintain live clip-drain accounting & enforce hard aborts (weapon swap / vault / burst complete) every combat tick
    // (Skip AT & melee firing here: UpdateAntiTank owns bReleaseTrigger=true re-arm & atShotsLeft, HandleBotOutOfAmmo owns melee swing!)
    if (br.firing && !br.atEngaging && !br.meleeCharging) {
        SampleBurstClipDrain(a.weapon, br, now);
        if ((br.burstWeapon != nullptr && a.weapon != br.burstWeapon) || IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
            StopBotFire(br.burstWeapon ? br.burstWeapon : a.weapon, br, &a.pos, IsMachineGunRole(a), a.pawn);
        } else if (now >= br.holdUntil) {
            ReleaseBotTrigger(a, br);
        }
    }

    // Staggered 0.3..0.8s squad reaction when squad enters contact; accelerates sight scan (NEVER bypasses LOS/smoke!)
    if (now < sq.contactUntil) {
        if (br.sqSeenContactAt < sq.contactUntil - 8.2f) {
            br.sqSeenContactAt = now;
            br.sqReactAt       = now + 0.30f + Rand01() * 0.50f;
            if (br.nextSightAt > br.sqReactAt) br.nextSightAt = br.sqReactAt;
        }
    }

    // Two-Way Suppression Meter (ZERO extra raycasts, O(F) via SpatialGrid firing list):
    //   -18/s natural decay; MG: +12/0.1s out to 165m (+-6.5 deg); FullAuto: +9/0.1s out to 115m (+-5.5 deg); Semi/Bolt: +6/0.1s out to 80m (+-4.5 deg)
    br.suppression = std::max(0.0f, br.suppression - 18.0f * dt);
    const uint8_t enemyTeam = (a.team == 1u) ? 2u : 1u;
    if (now >= br.nextSuppAt) {
        br.nextSuppAt = now + 0.10f;
        bool suppHit = false;
        g_spatialGrid.ForEachFiringOnTeam(enemyTeam, [&](const SpatialGrid::Entry& e) {
            if (suppHit) return;
            const LivingActor& o = actors[e.actorIdx];
            if (o.health <= 0.0f) return;
            const bool shooterIsMg   = IsMachineGunWeapon(o.weapon) || (o.isBot && IsMachineGunRole(o));
            const bool shooterIsAuto = !shooterIsMg && IsFullAutoWeapon(o.weapon);
            const float maxSuppRange = shooterIsMg ? 16500.0f : (shooterIsAuto ? 11500.0f : 8000.0f);
            const float dx = a.pos.X - o.pos.X;
            const float dy = a.pos.Y - o.pos.Y;
            const float d2 = dx * dx + dy * dy;
            if (d2 < 25.0f || d2 > maxSuppRange * maxSuppRange) return;
            bool nearShot = false;
            const float coneCos = shooterIsMg ? 0.9935f : (shooterIsAuto ? 0.9954f : 0.9968f); // +-6.5 / +-5.5 / +-4.5 deg
            if (o.isBot) {
                auto oit = g_bots.find(o.pawn);
                if (oit != g_bots.end()) {
                    if (oit->second.targetPawn == a.pawn) {
                        nearShot = true;
                    } else {
                        const float oy = oit->second.hasAimBodyInit ? oit->second.aimYaw : GetActorYawRad(o.pawn);
                        const float invD = 1.0f / std::sqrt(d2);
                        if ((dx * std::cos(oy) + dy * std::sin(oy)) * invD > coneCos) nearShot = true;
                    }
                }
            } else {
                const float oy = GetActorYawRad(o.pawn);
                const float invD = 1.0f / std::sqrt(d2);
                if ((dx * std::cos(oy) + dy * std::sin(oy)) * invD > coneCos) nearShot = true;
            }
            if (nearShot) {
                const float suppAdd = shooterIsMg ? 12.0f : (shooterIsAuto ? 9.0f : 6.0f);
                br.suppression = std::min(100.0f, br.suppression + suppAdd);
                suppHit = true;
            }
        });
    }

    const WeaponClass wcNow       = ClassifyWeapon(a.weapon);
    const bool isFullAutoNow      = (wcNow == WeaponClass::MachineGun || wcNow == WeaponClass::FullAuto);
    const bool isPrecisionRifle   = (wcNow == WeaponClass::SemiAuto || wcNow == WeaponClass::BoltAction);
    const bool isAutoRifleNow     = IsAutoRifleWeapon(a.weapon) || (a.role == 2 && isFullAutoNow);

    // Guarantee exact-frame trigger release when a non-AT burst expires (MG42/SMG/AR stops cleanly after holdUntil!)
    if (br.firing && !br.atEngaging && now >= br.holdUntil) {
        ReleaseBotTrigger(a, br);
    }

    // Validate existing target in O(1) via SpatialGrid & enforce instant anti-wallhack smoke occlusion EVERY frame!
    const LivingActor* locked = nullptr;
    if (br.targetPawn) {
        const int32_t lockedIdx = g_spatialGrid.FindActorIndex(br.targetPawn);
        if (lockedIdx >= 0 && lockedIdx < static_cast<int32_t>(actors.size())) {
            const LivingActor& cand = actors[lockedIdx];
            if (cand.team != a.team && cand.health > 0.0f) {
                locked = &cand;
            }
        }
        if (locked) {
            const FVector eyeNow{ a.pos.X, a.pos.Y, EyeZ(a) };
            const FVector tgtChest{ locked->pos.X, locked->pos.Y, ChestZ(*locked) };
            if (IsSegmentBlockedBySmoke(eyeNow, tgtChest)) {
                // Smoke billowed across sightline: immediately lose precision lock (remember last position only!)
                br.lastEnemyPos = locked->pos;
                br.lastEnemyAt = now;
                sq.lastContactPos = locked->pos;
                sq.lastContactAt = now;
                br.targetPawn = nullptr;
                br.muzzleClear = false;
                locked = nullptr;
                if (br.firing && now < br.holdUntil && isFullAutoNow &&
                    (br.burstKind == BurstKind::MgDirect || br.burstKind == BurstKind::AutoDirect)) {
                    // Follow-through remainder of committed full-auto/MG burst onto lastEnemyPos + cover lip
                    br.burstLastAimPos    = { br.lastEnemyPos.X, br.lastEnemyPos.Y, br.lastEnemyPos.Z + 55.0f + Rand01() * 25.0f };
                    br.hasBurstLastAimPos = true;
                    br.burstFollowThrough = true;
                } else {
                    ReleaseBotTrigger(a, br);
                }
            }
        }
        if (!locked) {
            br.targetPawn = nullptr;
            br.hasCover = false;
            br.muzzleClear = false;
            if (br.firing && (now < br.holdUntil) && isFullAutoNow &&
                (br.burstKind == BurstKind::MgDirect || br.burstKind == BurstKind::AutoDirect) &&
                br.hasBurstLastAimPos) {
                // Enemy died or vanished mid-burst: keep pouring continuous fire across the kill zone / cover lip!
                br.burstLastAimPos    = { br.burstLastAimPos.X, br.burstLastAimPos.Y, br.burstLastAimPos.Z + 18.0f };
                br.burstFollowThrough = true;
            }
            const bool keepSuppressOrFollow = br.firing && (now < br.holdUntil) &&
                (br.burstKind == BurstKind::MgSuppress || br.burstKind == BurstKind::AutoSuppress ||
                 br.burstKind == BurstKind::SmokeSuppress || br.burstFollowThrough);
            if (!keepSuppressOrFollow && !br.atEngaging && !br.meleeCharging) {
                ReleaseBotTrigger(a, br);
            }
        }
    }

    // Fire-and-maneuver: break off stale >65m bot-vs-bot duels after 4.5s so squads push into close FPS combat!
    const float distToGoalNow     = sq.order.hasGoal ? Dist2D(a.pos, sq.order.goal) : 0.0f;
    const bool isHoldingAtkTask   = (sq.order.role == SquadRole::Attack) &&
                                    (sq.order.task == SquadTask::AtkSuppress ||
                                     sq.order.task == SquadTask::AtkGather ||
                                     sq.order.task == SquadTask::AtkConsolidate ||
                                     sq.order.holdForFriendlyBomb);
    const bool offAtkFar          = !isHoldingAtkTask && g_dir.isOffensive && sq.order.hasGoal && sq.order.role == SquadRole::Attack && distToGoalNow > 6000.0f;
    const bool offAtkAssault      = !isHoldingAtkTask && g_dir.isOffensive && sq.order.hasGoal && sq.order.role == SquadRole::Attack && !br.inHoldZone && distToGoalNow <= 6000.0f;
    const bool offAtkPush         = offAtkFar || offAtkAssault;
    const bool teamDefUrgent      = IsTeamDefUrgent(a.team, sq.order, br.isLeader);
    const bool mgRoleActive       = g_cfg.enableMgSupport && !br.outOfAmmo && !br.usingSecondary && IsMachineGunWeapon(a.weapon);
    const bool mgHasHotDefLane    = br.mgSuppressing && (br.mgTargetPriority >= 1u && br.mgTargetPriority <= 3u);
    const bool mgDefPullback      = (a.team == 1 || a.team == 2) &&
                                    (g_dir.teams[a.team].defAlertLevel >= 2 && g_dir.teams[a.team].atkInDefCircle > 0) &&
                                    !mgHasHotDefLane;
    const bool defUrgentOutside   = teamDefUrgent && distToGoalNow > 2200.0f && (!mgRoleActive || mgDefPullback);
    const bool defCritRecall      = defUrgentOutside && (a.team == 1 || a.team == 2) &&
                                    (g_dir.teams[a.team].defAlertLevel >= 2);
    const bool atkCharging        = IsBotAtkCharging(a.team, sq.order);
    // Exempt Attacking HeavyMachineGunner (role==6) from atkCharge sprint-override across 20..165m!
    const bool mgAtkOverwatchBand = mgRoleActive && (sq.order.role == SquadRole::Attack) &&
                                    (distToGoalNow >= 2000.0f && distToGoalNow <= 16500.0f);
    const bool atkChargingOutside = atkCharging && distToGoalNow > 2200.0f && !mgAtkOverwatchBand;
    const bool urgentRushOutside  = defUrgentOutside || atkChargingOutside;
    const float hiDiff            = GetHighDiffAlpha();
    const float sightAlpha        = GetSightDiffAlpha();
    bool defNearFriendlyGrCombat = false;
    if (!teamDefUrgent && sq.order.hasGoal && sq.order.role == SquadRole::Defend) {
        for (const auto& gr : g_activeGarrisons) {
            if (gr.team == a.team && Dist2D(gr.pos, sq.order.goal) <= 4500.0f &&
                Dist2D(a.pos, gr.pos) < 1050.0f) {
                defNearFriendlyGrCombat = true;
                break;
            }
        }
    }
    const bool mgDeployedDef      = mgRoleActive && (sq.order.role == SquadRole::Defend) &&
                                    br.hasMgPost && !defNearFriendlyGrCombat && Dist2D(a.pos, br.mgPost) < 420.0f;
    const bool inDefSetupCombat   = (a.team == 1 || a.team == 2) &&
                                    (g_dir.teams[a.team].defSetupUntil > 0.0f) &&
                                    (now < g_dir.teams[a.team].defSetupUntil) &&
                                    (g_dir.teams[a.team].atkInDefCircle == 0);
    const bool defLayerFanout     = !mgDeployedDef && !teamDefUrgent && sq.order.hasGoal &&
                                    sq.order.role == SquadRole::Defend && br.hasDefSlot &&
                                    br.defSlotSector == sq.order.sectorIndex &&
                                    ((br.defLayer > 0 && (distToGoalNow < 4800.0f || inDefSetupCombat) && Dist2D(a.pos, br.defSlotPos) > 1000.0f) ||
                                     (defNearFriendlyGrCombat && Dist2D(a.pos, br.defSlotPos) > 350.0f) ||
                                     (sq.order.task == SquadTask::DefDisperse && !br.defSlotSettled));
    br.urgentRushing = urgentRushOutside || defLayerFanout;
    const bool onFlank = sq.order.stage == Maneuver::Swing || sq.order.stage == Maneuver::Overwatch;
    // P2: Unshackle single-soldier EQS cover & A/B fireteam bounding for attackers >24m from strongpoint:
    // suppressed (>16), under fire, precision marksmen, AtkSuppress, OR the Base-of-Fire half during mid-range bounding!
    const bool isBoundingBaseOfFire = !atkCharging && (distToGoalNow > 2400.0f) &&
                                      (br.targetDist >= 1600.0f || now < sq.contactUntil) &&
                                      ((br.slotInSquad % 2) == sq.boundingGroup);
    const bool allowAttackerCover = (sq.order.role == SquadRole::Attack) &&
                                    (distToGoalNow > 2400.0f) &&
                                    !defCritRecall &&
                                    (br.suppression > 16.0f || underFire || isPrecisionRifle ||
                                     sq.order.task == SquadTask::AtkSuppress || isBoundingBaseOfFire);
    if ((urgentRushOutside || defLayerFanout) && locked && !allowAttackerCover) {
        // Critical (alert=2) recall tightens mid-run halt-to-fight distance to <18m!
        const float maxUrgDist = defCritRecall ? 1800.0f
            : (defLayerFanout ? 2600.0f : (locked->isBot ? 3200.0f : 3600.0f));
        if (Dist2D(a.pos, locked->pos) > maxUrgDist) {
            br.targetPawn = nullptr;
            br.hasCover = false;
            br.muzzleClear = false;
            locked = nullptr;
            if (!br.atEngaging && !br.meleeCharging) ReleaseBotTrigger(a, br);
        }
    }
    const bool offDistantUnderFire = offAtkPush && !allowAttackerCover && br.targetDist > 4000.0f && (now - br.engageStartAt) > 2.1f;
    const float botDuelBreakDist = 6500.0f + hiDiff * 4500.0f; // 65m at <=160%, 110m at 300%
    const bool mgCommittedNow    = (wcNow == WeaponClass::MachineGun) && br.firing && (now < br.holdUntil);
    if (locked && locked->isBot && sq.order.stage != Maneuver::Overwatch && !allowAttackerCover && !mgCommittedNow &&
        (offDistantUnderFire ||
         (!underFire &&
          ((offAtkFar && br.targetDist > 2400.0f && now - br.engageStartAt > 1.2f) ||
           (offAtkAssault && br.targetDist > 2600.0f && now - br.engageStartAt > 1.8f) ||
           (sq.order.stage == Maneuver::Swing && br.targetDist > 2300.0f && now - br.engageStartAt > 1.6f) ||
           (!offAtkPush && !br.inHoldZone && br.targetDist > botDuelBreakDist && now - br.engageStartAt > 4.5f))))) {
        br.targetPawn = nullptr;
        br.hasCover = false;
        br.muzzleClear = false;
        br.breakOffUntil = now + (offAtkPush ? 3.2f : 2.2f);
        locked = nullptr;
        if (!br.atEngaging && !br.meleeCharging) ReleaseBotTrigger(a, br);
    }

    // Tactical native smoke grenade throw (assaulting Strongpoints or screening enemy fire lanes)
    if (!onFlank && !IsBotWeaponReloading(a, br)) TryThrowTacticalSmoke(world, a, br, sq, underFire, now, traceBudget);

    // Weapon-role FPS Perception + 110m Hearing + Strict Dual-Ray LOS + Top-3 Candidate Scan!
    const float maxRange = GetBotSightRangeCm(a, br, underFire || br.suppression > 35.0f);

    if (now >= br.nextSightAt && now >= br.breakOffUntil && traceBudget > 0) {
        const float diffScan   = std::clamp(g_cfg.difficulty, 0.7f, 3.0f);
        const float minSightCd = 0.07f - 0.02f * hiDiff; // 0.07s at <=160%, down to 0.05s at 300%
        const float cdJitter   = (0.03f - 0.02f * hiDiff) * Rand01();
        const float baseSightCd = std::max(minSightCd, (nearHuman ? 0.10f : (0.20f - 0.04f * hiDiff)) / diffScan) + cdJitter;
        br.nextSightAt = now + baseSightCd * lodCooldownScale;

        const float yaw = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
        const float fx = std::cos(yaw), fy = std::sin(yaw);
        const FVector eye{ a.pos.X, a.pos.Y, EyeZ(a) };
        const FVector muzzle{ a.pos.X, a.pos.Y, MuzzleZ(a) };

        const LivingActor* cands[3] = { nullptr, nullptr, nullptr };
        float candScore[3] = { 1e30f, 1e30f, 1e30f };

        // AISense_Hearing (O(F) over actively firing enemies): detect unsuppressed enemy gunfire within 110m (human 120m)
        g_spatialGrid.ForEachFiringOnTeam(enemyTeam, [&](const SpatialGrid::Entry& fe) {
            const LivingActor& fo = actors[fe.actorIdx];
            if (fo.health <= 0.0f) return;
            const float dx = fo.pos.X - a.pos.X;
            const float dy = fo.pos.Y - a.pos.Y;
            const float dz = fo.pos.Z - a.pos.Z;
            if (std::abs(dz) > 3800.0f) return;
            const float d2 = dx * dx + dy * dy;
            const float maxHear = (!fo.isBot && g_humanFiring) ? 12000.0f : 11000.0f;
            if (d2 >= 25.0f && d2 < maxHear * maxHear) {
                br.heardPos = fo.pos;
                br.heardAt  = now;
            }
        });

        // Pre-filtered SpatialGrid cell scan (nearby cells <=64m first, distant cells beyond max exposure sight skipped!)
        const float maxExposureSight = maxRange * (1.0f + 0.15f * sightAlpha);
        const float searchRange = defCritRecall
            ? std::min(maxExposureSight, 1800.0f)
            : (((urgentRushOutside || defLayerFanout) && !allowAttackerCover)
                ? std::min(maxExposureSight, 3400.0f)
                : ((offAtkFar && !underFire && !allowAttackerCover) ? std::min(maxExposureSight, 6500.0f) : maxExposureSight));
        const bool squadAlert = (now < sq.contactUntil) && (now >= br.sqReactAt);
        const bool wantPrecisionPrio = isPrecisionRifle || IsSniperRole(a);
        g_spatialGrid.QueryTeamCellsNearFirst(enemyTeam, a.pos.X, a.pos.Y, searchRange, [&](const SpatialGrid::Entry& ge) {
            const LivingActor& o = actors[ge.actorIdx];
            if (o.health <= 0.0f) return;
            const float dx = o.pos.X - a.pos.X;
            const float dy = o.pos.Y - a.pos.Y;
            const float dz = o.pos.Z - a.pos.Z;
            if (std::abs(dz) > 3800.0f) return;
            const float d2 = dx * dx + dy * dy;
            if (d2 < 25.0f) return;
            const float d = std::sqrt(d2);

            const bool enemyFiring   = (ge.isFiring != 0u);
            const bool recentlyFired = enemyFiring || (!o.isBot && g_humanFiring) ||
                                       IsActorRecentlyFired(o.pawn, now, 2.5f);
            const bool heardShot     = (enemyFiring && d < 11000.0f) || (!o.isBot && g_humanFiring && d < 12000.0f);
            const float targetSpd    = std::hypot(o.vel.X, o.vel.Y);

            float exposureMult = 1.0f;
            if (o.stance == 0 || targetSpd > 180.0f || recentlyFired) {
                exposureMult = 1.0f + 0.15f * sightAlpha;
            } else if (o.stance == 2 && targetSpd < 60.0f) {
                exposureMult = (o.pawn == br.targetPawn) ? 0.65f : 0.55f;
            } else if (o.stance == 1 && targetSpd < 80.0f) {
                exposureMult = (o.pawn == br.targetPawn) ? 0.85f : 0.78f;
            } else if (o.stance == 2) {
                exposureMult = 0.72f; // crawling prone (60..180 cm/s)
            }
            float effMaxRange = maxRange * exposureMult;
            if (defCritRecall) {
                effMaxRange = std::min(effMaxRange, 1800.0f);
            } else if ((urgentRushOutside || defLayerFanout) && !allowAttackerCover) {
                effMaxRange = std::min(effMaxRange, o.isBot ? 3200.0f : 3600.0f);
            }
            if (d > effMaxRange) return;

            // AISense_Sight: ~220-deg peripheral cone <38m, ~157-deg beyond 38m (360-deg if hurt/heard/suppressed/squad-alert)
            if (!underFire && !heardShot && !squadAlert && br.suppression <= 25.0f && d > 2000.0f) {
                const float dot = (dx * fx + dy * fy) / d;
                const float minDot = (d < 3800.0f) ? -0.34f : 0.20f;
                if (dot < minDot) return;
            }
            const bool isSquadHint = (squadAlert && sq.contactTargetPawn && o.pawn == sq.contactTargetPawn);
            // Stronger hysteresis for active target while mid-burst so Top-3 jitter doesn't chop sustained bursts!
            const float lockHyst = (o.pawn == br.targetPawn) ? (br.firing ? 0.35f : 0.68f) : 1.0f;
            float prioMult = 1.0f;
            if (wantPrecisionPrio) {
                if (o.role == 6 || IsMachineGunWeapon(o.weapon)) prioMult *= 0.58f; // High-value enemy MG
                else if (IsSniperRole(o))                        prioMult *= 0.65f; // Enemy sniper
                if (enemyFiring)                                 prioMult *= 0.78f; // Actively firing shooter
                if (o.stance == 0)                               prioMult *= 0.88f; // Standing exposed target
            }
            const float score = d2 * (o.isBot ? 1.0f : 0.45f) * lockHyst *
                                (isSquadHint ? 0.55f : 1.0f) * prioMult;
            if (score < candScore[0]) {
                candScore[2] = candScore[1]; cands[2] = cands[1];
                candScore[1] = candScore[0]; cands[1] = cands[0];
                candScore[0] = score;        cands[0] = &o;
            } else if (score < candScore[1]) {
                candScore[2] = candScore[1]; cands[2] = cands[1];
                candScore[1] = score;        cands[1] = &o;
            } else if (score < candScore[2]) {
                candScore[2] = score;        cands[2] = &o;
            }
        });

        const LivingActor* found = nullptr;
        bool foundMuzzleClear = false;
        float foundAimZ = 0.0f;

        for (int k = 0; k < 3 && cands[k] && traceBudget > 0; ++k) {
            const LivingActor* c = cands[k];
            // STRICT Dual-Ray LOS at ALL distances (even <9m across house walls/windows!)
            // Chest first, then head (low walls / sandbags / window sills)
            const float aimZs[2] = { ChestZ(*c), EyeZ(*c) };
            for (int z = 0; z < 2 && traceBudget > 0 && !found; ++z) {
                const FVector aimPt{ c->pos.X, c->pos.Y, aimZs[z] };
                const float segLen = Dist3D(eye, aimPt);
                br.losTotal = segLen;

                // 1. Smoke screen check: bots CANNOT see or lock onto enemies through smoke!
                if (IsSegmentBlockedBySmoke(eye, aimPt)) {
                    br.losCode = 5;
                    continue;
                }

                // 2. Eye-to-Target physics raycast (no 1.5m wall-forgiveness!)
                traceBudget--;
                FHitResult_UE425 hitEye{};
                const bool blkEye = LineTrace(world, eye, aimPt, 3 /*ECC_Visibility*/, a.pawn, c->pawn, hitEye,
                                              a.weapon, c->weapon);
                if (!IsTraceHitOnTarget(hitEye, blkEye, *c)) {
                    br.losHitDist = hitEye.Distance;
                    br.losCode = 4; // Blocked by house wall / roof / terrain
                    continue;
                }

                // 3. Muzzle-to-Target physics raycast: ensures barrel isn't firing into a window sill / low wall!
                if (traceBudget > 0) {
                    traceBudget--;
                    FHitResult_UE425 hitMuz{};
                    const bool blkMuz = LineTrace(world, muzzle, aimPt, 3 /*ECC_Visibility*/, a.pawn, c->pawn, hitMuz,
                                                  a.weapon, c->weapon);
                    if (IsTraceHitOnTarget(hitMuz, blkMuz, *c)) {
                        found = c;
                        foundMuzzleClear = true;
                        foundAimZ = aimZs[z];
                        br.losCode = (!blkEye || (hitEye.Flags & 1u) == 0) ? 1 : 2;
                        break;
                    } else {
                        // Eyes see enemy over wall/window sill, but barrel is blocked! Remember contact & stand/reposition!
                        br.lastEnemyPos = c->pos;
                        br.lastEnemyAt = now;
                        sq.lastContactPos = c->pos;
                        sq.lastContactAt = now;
                        br.losHitDist = hitMuz.Distance;
                        br.losCode = 6;
                        if (a.stance == 2 || br.stance == 2) {
                            br.noPronePos   = a.pos;
                            br.noProneUntil = now + 20.0f;
                            RequestStance(br, 1, kStancePrioCombat); // step prone -> crouch cleanly, never rapid stand-flap
                        } else if (a.stance == 1) {
                            RequestStance(br, 0, kStancePrioCombat);
                        }
                    }
                }
            }
            if (found) break;
        }

        if (found && foundMuzzleClear) {
            if (br.targetPawn != found->pawn) {
                const float curAimYawNow = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
                const float newTgtYaw    = std::atan2(found->pos.Y - a.pos.Y, found->pos.X - a.pos.X);
                const float switchErrDeg = std::abs(WrapAngleRad(newTgtYaw - curAimYawNow)) * kRadDeg;
                const float holdTolSwitch = (wcNow == WeaponClass::MachineGun) ? 28.0f : 18.0f;
                const bool smoothTraverseBurst = br.firing && (now < br.holdUntil) && isFullAutoNow &&
                                                 (switchErrDeg <= holdTolSwitch);

                br.targetPawn = found->pawn;
                br.engageStartAt = now;
                br.firstSeenTargetAt = now;
                br.reactRecorded = false;
                br.consecutiveShots = 0;
                // Keep existing cover if we are already close to it!
                if (br.hasCover && Dist2D(a.pos, br.coverPoint) > 450.0f) br.hasCover = false;

                if (smoothTraverseBurst) {
                    // Walk sustained MG/FullAuto fire smoothly onto the adjacent enemy without chopping the current burst!
                    if (br.burstKind == BurstKind::MgSuppress) br.burstKind = BurstKind::MgDirect;
                    else if (br.burstKind == BurstKind::AutoSuppress || br.burstKind == BurstKind::SmokeSuppress) {
                        br.burstKind = BurstKind::AutoDirect;
                    }
                    // Only extend MG holdUntil in sustained/continuous mode (AutoBurstInterval == 0);
                    // in tactical burst mode (>= 1), finish the current crisp burst and take the full pause!
                    if (wcNow == WeaponClass::MachineGun && GetAutoBurstIntervalSec() == 0) {
                        br.holdUntil = std::max(br.holdUntil, now + 2.5f);
                    }
                } else {
                    // Distance-graded reaction time (scaled slightly by sqrt(botFireRateScale))
                    const float acqDistM = Dist2D(a.pos, found->pos) * 0.01f;
                    const float legacyReact = std::clamp(
                        (0.09f + Rand01() * 0.13f) / std::max(0.45f, std::min(g_cfg.difficulty, 1.6f)),
                        0.05f, 0.35f);
                    float hiReact = legacyReact;
                    if (acqDistM <= 80.0f) {
                        hiReact = 0.07f + Rand01() * 0.05f;
                    } else if (acqDistM <= 150.0f) {
                        hiReact = 0.10f + Rand01() * 0.08f;
                    } else {
                        hiReact = 0.18f + Rand01() * 0.10f;
                    }
                    const float reactScaled = std::clamp(
                        (legacyReact + (hiReact - legacyReact) * hiDiff) / std::sqrt(GetBotFireRateScale()),
                        0.04f, 0.50f);
                    if (isFullAutoNow && GetAutoBurstIntervalSec() >= 1) {
                        // Preserve pending tactical burst pause across target switches; cap only for sudden CQB <18m threats!
                        const float pending = std::max(br.nextShotAt, now + reactScaled);
                        br.nextShotAt = (acqDistM < 18.0f) ? std::min(pending, now + std::max(reactScaled, 0.85f)) : pending;
                    } else {
                        br.nextShotAt = now + reactScaled;
                    }
                    if (!br.atEngaging && !br.meleeCharging) ReleaseBotTrigger(a, br);
                }
            }
            br.targetSeenAt       = now;
            br.muzzleClear        = true;
            br.verifiedAimZ       = foundAimZ;
            br.lastEnemyPos       = found->pos;
            br.lastEnemyAt        = now;
            br.burstLastAimPos    = { found->pos.X, found->pos.Y, foundAimZ + 25.0f };
            br.hasBurstLastAimPos = true;
            br.burstFollowThrough = false;
            RecordEnemySightingForGrIntel(a.team, found->pos, now);
            BroadcastSquadContact(sq, a, br, found->pos, found->pawn, now);
            locked = found;
        } else {
            // BUG #1 FIX: NEVER kill an active MgSuppress/AutoSuppress/SmokeSuppress or committed MG/FullAuto burst
            // just because the 50ms sight scan didn't see a P1 direct target!
            br.muzzleClear = false;
            const bool inSuppressBurst = br.firing && (now < br.holdUntil) &&
                (br.burstKind == BurstKind::MgSuppress ||
                 br.burstKind == BurstKind::AutoSuppress ||
                 br.burstKind == BurstKind::SmokeSuppress);
            const bool inCommittedAutoDirect = br.firing && (now < br.holdUntil) && isFullAutoNow &&
                (br.burstKind == BurstKind::MgDirect || br.burstKind == BurstKind::AutoDirect);

            if (inSuppressBurst) {
                // Keep suppression burst running; UpdateMgSupport / AutoSuppress / SmokeSuppress owns trigger release!
            } else if (inCommittedAutoDirect) {
                // Target ducked behind cover or flickered out of LOS mid-burst -> follow-through onto cover lip (+55..80cm)!
                if (locked) {
                    br.lastEnemyPos = locked->pos;
                    br.lastEnemyAt  = now;
                }
                if (!br.burstFollowThrough) {
                    const FVector basePt = (br.lastEnemyAt > 0.0f && (now - br.lastEnemyAt) < 5.0f)
                        ? br.lastEnemyPos : br.burstLastAimPos;
                    br.burstLastAimPos    = { basePt.X, basePt.Y, basePt.Z + 55.0f + Rand01() * 25.0f };
                    br.hasBurstLastAimPos = true;
                    br.burstFollowThrough = true;
                }
            } else if (!br.atEngaging && !br.meleeCharging) {
                ReleaseBotTrigger(a, br);
            }

            // When ducking behind cover, keep locked target memory briefly (2.4s) so the bot holds cover & peeks!
            const bool holdingCover = br.hasCover && (Dist2D(a.pos, br.coverPoint) < 220.0f || now < br.coverReachBy);
            const float loseGrace = holdingCover ? 2.40f : 0.45f;
            if (locked && (now - br.targetSeenAt) > loseGrace) {
                br.lastEnemyPos = locked->pos;
                br.lastEnemyAt = now;
                br.targetPawn = nullptr;
                if (!holdingCover || now > br.coverExpireAt) br.hasCover = false;
                locked = nullptr;
            }
        }
    }

    // Native C++ AntiTank Rocket Launcher Engagement (role==7, Bazooka/Panzerschreck/PIAT ONLY vs live enemy tanks)
    if (UpdateAntiTank(world, a, br, actors, now, traceBudget, humanPos)) {
        return;
    }

    // Req 2: If ForbidAiAtWeapons is ON and bot is holding an AT rocket launcher or AT rifle (PTRS-41 / Boys),
    // immediately cease fire and swap to a non-AT firearm (or melee) so neither rockets nor AT rifles are ever fired.
    if (ShouldBlockBotAtWeapon(g_cfg.forbidAiAtWeapons, IsAtLauncherWeapon(a.weapon), IsAtRifleWeapon(a.weapon))) {
        ReleaseBotTrigger(a, br);
        SetBotTargeting(a.pawn, br, false, now);
        br.adsHoldUntil     = 0.0f;
        br.mgSuppressing    = false;
        br.autoSuppressing  = false;
        br.suppressingSmoke = false;
        if (g_fnCharEquipWeapon && now >= br.drySwapUntil) {
            void* swapWeap = FindLoadedFirearmInInventory(a.pawn, a.weapon, false);
            if (!swapWeap) {
                const auto& inv = *reinterpret_cast<const TArrayRaw<void*>*>(reinterpret_cast<const uint8_t*>(a.pawn) + 0x8C0);
                if (inv.Data && inv.Num > 0 && inv.Num <= 16) {
                    for (int32_t i = 0; i < inv.Num; ++i) {
                        void* w = inv.Data[i];
                        if (w && w != a.weapon && IsNonAtFirearmWeapon(w)) { swapWeap = w; break; }
                    }
                }
            }
            if (!swapWeap) swapWeap = FindMeleeWeaponInInventory(a.pawn);
            if (swapWeap) {
                g_fnCharEquipWeapon(a.pawn, swapWeap, true);
                br.drySwapUntil = now + 0.8f;
            }
        }
        return;
    }

    // R18 Item 1: Native Infantry Weapon Reload (BotAmmo Modes 0 & 1)
    if (UpdateBotWeaponReload(world, a, br, locked, actors, now, traceBudget, underFire, lodCooldownScale)) {
        return;
    }

    // Close-range tactical Frag Grenade (takes priority over rifle fire during 0.55s pin-pull windup;
    // allowed even when firearm is dry in Mode 0; skip far rear windups >30m when urgently rushing!)
    if ((!urgentRushOutside || distToGoalNow <= 3000.0f) &&
        TryThrowTacticalFrag(world, a, br, sq, actors, now, traceBudget)) {
        return;
    }

    // R18 Item 1: Mode 0 Graceful 3-Tier Out-of-Ammo Handler (Sidearm Swap -> <12m Melee Charge -> Dry Objective Fallback)
    if (HandleBotOutOfAmmo(a, br, locked, actors, now)) {
        return;
    }

    // Dedicated Machine Gunner Tactical Director (Defend & Attack overwatch 20..165m + 5-tier suppression + traverse sweep)
    if (UpdateMgSupport(world, a, br, sq, actors, now, traceBudget, humanPos)) {
        return;
    }

    // Committed MG / FullAuto Direct-Burst Follow-Through (runs BEFORE P2/P3/P4 search so a mid-burst
    // target ducking behind cover finishes smoothly onto lastEnemyPos + 55..80cm without jumping to another bearing!):
    if (!locked && !IsNativelyVaulting(a.moveComp) && !br.vaultAligning &&
        br.firing && (now < br.holdUntil) && br.hasBurstLastAimPos && isFullAutoNow &&
        (br.burstKind == BurstKind::MgDirect || br.burstKind == BurstKind::AutoDirect)) {
        const float fdx = br.burstLastAimPos.X - a.pos.X;
        const float fdy = br.burstLastAimPos.Y - a.pos.Y;
        const float fhd = std::max(100.0f, std::hypot(fdx, fdy));
        const float travAmp = (wcNow == WeaponClass::MachineGun) ? 2.5f : 2.0f;
        const float cyc = std::fmod(std::max(0.0f, now * 0.65f + br.autoSuppPhase), 1.0f);
        const float tri = (cyc < 0.5f) ? (-1.0f + 4.0f * cyc) : (3.0f - 4.0f * cyc);
        const float fYawDeg   = std::atan2(fdy, fdx) * kRadDeg + tri * travAmp;
        const float fPitchDeg = std::atan2(br.burstLastAimPos.Z - MuzzleZ(a), fhd) * kRadDeg;
        br.desiredYaw   = WrapAngleRad(fYawDeg * kDegRad);
        br.desiredPitch = std::clamp(fPitchDeg, -45.0f, 45.0f);
        const float curAimYaw = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
        const float yawErrDeg = std::abs(WrapAngleRad(br.desiredYaw - curAimYaw)) * kRadDeg;
        const float holdTol   = (wcNow == WeaponClass::MachineGun) ? 28.0f : 18.0f;
        const bool friendlyInWay =
            HasFriendlyInFireCorridor(a, actors, fdx / fhd, fdy / fhd, fhd + 350.0f, 180.0f) ||
            HasFriendlyInFireCorridor(a, actors, std::cos(curAimYaw), std::sin(curAimYaw), fhd + 350.0f, 180.0f);
        if (friendlyInWay || yawErrDeg > holdTol) {
            ReleaseBotTrigger(a, br);
        } else {
            br.autoSuppressing    = true;
            br.burstFollowThrough = true;
            SetBotRunning(a.pawn, br, false);
            SetBotTargeting(a.pawn, br, true, now);
            FireController(a, br, now, humanPos, false, yawErrDeg);
            return;
        }
    }

    // Full-Auto 4-Tier Suppression & Intra-Squad Fireteam Role Split:
    //   * FullAuto/MG squadmates form the base-of-fire fireteam:
    //       P1: Visible sustained burst (handled in direct-fire block below)
    //       P2: Behind-cover / LKP (<7s) cover-lip rake (+50..75cm)
    //       P3: Squad-contact / enemy firing origin (SMG 15..95m, AR/BAR/Bren/FG42 20..145m) with +-2..4 deg traverse sweep
    //       P4: Smoke-edge suppression (12..65m)
    //     NOT globally killed under atkChg when in base-of-fire (AtkSuppress / fireteam base) or suppressed (>30)!
    //   * Semi-Auto / Bolt-Action marksmen NEVER blind-fire into contact zones or smoke: hold ADS on smoke edge/contact!
    const bool defFanningOutCombat = defLayerFanout || (sq.order.role == SquadRole::Defend && !teamDefUrgent &&
        ((sq.order.task == SquadTask::DefDisperse && !br.defSlotSettled) ||
         (br.hasDefSlot && br.defSlotSector == sq.order.sectorIndex && !br.defSlotSettled &&
          Dist2D(a.pos, br.defSlotPos) > 1000.0f)));
    const bool inCommittedAutoSupp = br.firing && (now < br.holdUntil) && isFullAutoNow &&
                                     (br.burstKind == BurstKind::AutoSuppress || br.burstKind == BurstKind::SmokeSuppress);
    const bool isFireteamBase = (sq.order.task == SquadTask::AtkSuppress) ||
                                (isFullAutoNow && (sq.order.role == SquadRole::Defend || isAutoRifleNow || ((br.slotInSquad % 2) == sq.boundingGroup))) ||
                                (!isFullAutoNow && (sq.order.role == SquadRole::Defend || ((br.slotInSquad % 2) == sq.boundingGroup)));
    const bool allowFullAutoSupp = isFullAutoNow && !locked && !defCritRecall && !defFanningOutCombat &&
                                   !IsNativelyVaulting(a.moveComp) && !br.vaultAligning && !br.outOfAmmo &&
                                   (inCommittedAutoSupp || !urgentRushOutside ||
                                    sq.order.task == SquadTask::AtkSuppress || br.suppression > 30.0f ||
                                    (isFireteamBase && !offAtkFar));

    if (allowFullAutoSupp) {
        const float minP2Cm = isAutoRifleNow ? 1500.0f : 1200.0f;
        const float minP3Cm = isAutoRifleNow ? 2000.0f : 1500.0f;
        const float maxSuppCm = isAutoRifleNow ? 14500.0f : 9500.0f;
        const float rateDiv = std::sqrt(GetBotFireRateScale());

        bool haveSuppTarget = false;
        uint8_t suppPrio = 0;

        if (inCommittedAutoSupp && br.autoSuppPrio > 0u) {
            haveSuppTarget = true;
            suppPrio       = br.autoSuppPrio;
        } else if (br.autoSuppPrio > 0u && now < br.autoSuppUntil && !br.firing) {
            haveSuppTarget = true;
            suppPrio       = br.autoSuppPrio;
        } else {
            FVector candPt{};
            uint8_t candPrio = 0;
            const bool squadAlert = (now < sq.contactUntil) && (now >= br.sqReactAt);

            // P2: Behind-cover / recent LKP (<7.0s) -> cover-lip rake (+50..75cm)
            const bool ownLkpOk = (br.lastEnemyAt > 0.0f) && ((now - br.lastEnemyAt) < 7.0f) &&
                                  (Dist2D(a.pos, br.lastEnemyPos) >= minP2Cm && Dist2D(a.pos, br.lastEnemyPos) <= maxSuppCm);
            const bool sqLkpOk  = (sq.lastContactAt > 0.0f) && ((now - sq.lastContactAt) < 7.0f) &&
                                  (Dist2D(a.pos, sq.lastContactPos) >= minP2Cm && Dist2D(a.pos, sq.lastContactPos) <= maxSuppCm);
            if (ownLkpOk || sqLkpOk) {
                const FVector base = ownLkpOk ? br.lastEnemyPos : sq.lastContactPos;
                const FVector eye{ a.pos.X, a.pos.Y, EyeZ(a) };
                const FVector aimChk{ base.X, base.Y, base.Z + 45.0f };
                if (!IsSegmentBlockedBySmoke(eye, aimChk)) {
                    candPt   = { base.X, base.Y, base.Z + 50.0f + Rand01() * 25.0f };
                    candPrio = 2;
                }
            }

            // P3: Squad-contact / enemy firing origin (SMG 15..95m, AR/BAR/Bren/FG42 20..145m)
            if (candPrio == 0 && sq.order.stage != Maneuver::Swing) {
                if (squadAlert) {
                    const float dC = Dist2D(a.pos, sq.contactZone);
                    const float dL = sq.leaderAlive ? Dist2D(a.pos, sq.leaderPos) : 0.0f;
                    if (dC >= minP3Cm && dC <= maxSuppCm && dL <= 7500.0f) {
                        const FVector eye{ a.pos.X, a.pos.Y, EyeZ(a) };
                        const FVector aimChk{ sq.contactZone.X, sq.contactZone.Y, sq.contactZone.Z + 45.0f };
                        if (!IsSegmentBlockedBySmoke(eye, aimChk)) {
                            candPt   = { sq.contactZone.X, sq.contactZone.Y, sq.contactZone.Z + 50.0f + Rand01() * 25.0f };
                            candPrio = 3;
                        }
                    }
                }
                if (candPrio == 0 && br.heardAt > 0.0f && (now - br.heardAt) < 6.0f) {
                    const float dH = Dist2D(a.pos, br.heardPos);
                    if (dH >= minP3Cm && dH <= maxSuppCm) {
                        candPt   = { br.heardPos.X, br.heardPos.Y, br.heardPos.Z + 50.0f + Rand01() * 25.0f };
                        candPrio = 3;
                    }
                }
                if (candPrio == 0 && (isFireteamBase || br.suppression > 30.0f)) {
                    float bestFD = maxSuppCm + 1.0f;
                    FVector bestFP{};
                    g_spatialGrid.ForEachFiringOnTeam(enemyTeam, [&](const SpatialGrid::Entry& fe) {
                        const LivingActor& fo = actors[fe.actorIdx];
                        if (fo.health <= 0.0f) return;
                        const float d = Dist2D(a.pos, fo.pos);
                        if (d >= minP3Cm && d <= maxSuppCm && d < bestFD) {
                            bestFD = d;
                            bestFP = fo.pos;
                        }
                    });
                    if (bestFD <= maxSuppCm) {
                        candPt   = { bestFP.X, bestFP.Y, bestFP.Z + 50.0f + Rand01() * 25.0f };
                        candPrio = 3;
                    }
                }
            }

            // P4: Smoke-edge suppression (12..65m) along fresh contact/enemy axis
            if (candPrio == 0 && !onFlank && !g_activeSmokes.empty()) {
                const bool hasOwnMem = (now - br.lastEnemyAt) < 6.0f;
                const bool hasSqMem  = (now - sq.lastContactAt) < 6.0f;
                if (hasOwnMem || hasSqMem) {
                    const FVector memPos = hasOwnMem ? br.lastEnemyPos : sq.lastContactPos;
                    const float dSm = Dist2D(a.pos, memPos);
                    if (dSm >= 1200.0f && dSm <= 6500.0f) {
                        const FVector eye{ a.pos.X, a.pos.Y, EyeZ(a) };
                        const FVector memAim{ memPos.X, memPos.Y, memPos.Z + 40.0f };
                        FVector smokeEntry{};
                        if (IsSegmentBlockedBySmoke(eye, memAim, &smokeEntry)) {
                            candPt   = { memPos.X, memPos.Y, memPos.Z + 42.0f };
                            candPrio = 4;
                        }
                    }
                }
            }

            if (candPrio > 0u) {
                const float cDx = candPt.X - a.pos.X;
                const float cDy = candPt.Y - a.pos.Y;
                const float cDist = std::max(100.0f, std::hypot(cDx, cDy));
                bool wallClear = true;
                if (traceBudget > 0) {
                    traceBudget--;
                    FHitResult_UE425 hWall{};
                    const FVector muz{ a.pos.X, a.pos.Y, MuzzleZ(a) };
                    const float probeDist = std::min(cDist * 0.65f, 2200.0f);
                    const FVector probeEnd{ muz.X + (cDx / cDist) * probeDist, muz.Y + (cDy / cDist) * probeDist, muz.Z + 14.0f };
                    if (LineTrace(world, muz, probeEnd, 3 /*ECC_Visibility*/, a.pawn, nullptr, hWall, a.weapon) &&
                        (hWall.Flags & 1u) != 0) {
                        wallClear = false;
                    }
                }
                if (wallClear) {
                    br.autoSuppPoint     = candPt;
                    br.autoSuppPrio      = candPrio;
                    br.autoSuppUntil     = now + (2.4f + Rand01() * 1.6f) / rateDiv;
                    br.autoSuppAmpDeg    = 2.0f + Rand01() * 2.0f; // +-2.0..+-4.0 deg smooth horizontal traverse
                    br.autoSuppDegPerSec = 2.6f + Rand01() * 1.4f;
                    br.autoSuppPhase     = Rand01();
                    haveSuppTarget       = true;
                    suppPrio             = candPrio;
                } else {
                    br.autoSuppPrio  = 0;
                    br.autoSuppUntil = now + 0.9f / rateDiv;
                }
            } else {
                br.autoSuppPrio = 0;
            }
        }

        if (haveSuppTarget) {
            const float sDx = br.autoSuppPoint.X - a.pos.X;
            const float sDy = br.autoSuppPoint.Y - a.pos.Y;
            const float sDist = std::max(100.0f, std::hypot(sDx, sDy));
            const float sNx = sDx / sDist, sNy = sDy / sDist;

            // Smooth horizontal triangle traverse (+-2.0..+-4.0 deg) across cover lip / contact zone
            const float halfPer = std::max(0.65f, (2.0f * br.autoSuppAmpDeg) / std::max(2.5f, br.autoSuppDegPerSec));
            const float cyc = std::fmod(std::max(0.0f, now / (2.0f * halfPer) + br.autoSuppPhase), 1.0f);
            const float tri = (cyc < 0.5f) ? (-1.0f + 4.0f * cyc) : (3.0f - 4.0f * cyc);
            const float travDeg = tri * br.autoSuppAmpDeg;

            if (now >= br.nextJitterAt) {
                br.nextJitterAt = now + 0.14f + Rand01() * 0.14f;
                br.aimJitterYaw   = RandSigned() * (suppPrio == 4u ? 2.4f : 1.35f);
                br.aimJitterPitch = RandSigned() * 0.95f;
            }
            const float muzVelS  = isAutoRifleNow ? 68000.0f : 38000.0f;
            const float fltS     = std::min(0.45f, sDist / muzVelS);
            const float dropSCm  = std::clamp(0.5f * 980.0f * fltS * fltS, 0.0f, 180.0f);
            const float baseYawDeg   = std::atan2(sDy, sDx) * kRadDeg;
            const float basePitchDeg = std::atan2((br.autoSuppPoint.Z + dropSCm) - MuzzleZ(a), sDist) * kRadDeg;
            br.desiredYaw   = WrapAngleRad((baseYawDeg + travDeg + br.aimJitterYaw) * kDegRad);
            br.desiredPitch = std::clamp(basePitchDeg + br.aimJitterPitch, -42.0f, 42.0f);

            const float curAimYaw = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
            const bool friendlyBlocking =
                HasFriendlyInFireCorridor(a, actors, sNx, sNy, sDist + 450.0f, 220.0f) ||
                HasFriendlyInFireCorridor(a, actors, std::cos(br.desiredYaw), std::sin(br.desiredYaw), sDist + 450.0f, 220.0f) ||
                (br.firing && HasFriendlyInFireCorridor(a, actors, std::cos(curAimYaw), std::sin(curAimYaw), sDist + 450.0f, 220.0f));

            if (!friendlyBlocking) {
                const bool isSmokeP4 = (suppPrio == 4u);
                br.autoSuppressing  = !isSmokeP4;
                br.suppressingSmoke = isSmokeP4;
                br.squadContactAim  = true;
                br.targetDist       = sDist;
                if (isSmokeP4) br.tacState = 5;
                SetBotRunning(a.pawn, br, false);
                SetBotTargeting(a.pawn, br, true, now);
                RequestStance(br, (sDist > 2600.0f) ? 1 : 0, kStancePrioCombat);

                const float yawErrDeg = std::abs(WrapAngleRad(br.desiredYaw - curAimYaw)) * kRadDeg;
                const float suppHoldTol  = (wcNow == WeaponClass::MachineGun) ? 28.0f : 18.0f;
                const float suppStartTol = (wcNow == WeaponClass::MachineGun) ? 14.0f : 11.0f;
                const bool holdAutoBurst = br.firing && (now < br.holdUntil);
                if (holdAutoBurst) {
                    if (yawErrDeg <= suppHoldTol) {
                        FireController(a, br, now, humanPos, false, yawErrDeg, !isSmokeP4, isSmokeP4);
                    } else {
                        ReleaseBotTrigger(a, br);
                    }
                } else if (yawErrDeg < suppStartTol && RifleReady(a, br, now)) {
                    const int64_t prevShots = g_stats.shotsTriggered;
                    FireController(a, br, now, humanPos, false, yawErrDeg, !isSmokeP4, isSmokeP4);
                    if (isSmokeP4 && g_stats.shotsTriggered > prevShots) g_stats.smokeSuppress++;
                } else {
                    ReleaseBotTrigger(a, br);
                }
                return;
            }
            ReleaseBotTrigger(a, br);
        }
    }

    // Semi-Auto & Bolt-Action Non-Locked Discipline:
    //   * NEVER blind-fire into smoke or contact zones!
    //   * Hold steady ADS watching smoke edges (10..65m) or squad contact zone to precision-kill peekers!
    if (isPrecisionRifle && !urgentRushOutside && !defFanningOutCombat && !locked &&
        !IsNativelyVaulting(a.moveComp) && !br.vaultAligning && !br.outOfAmmo) {
        // 1. Smoke-edge ADS watch (replaces blind smoke shooting for semi/bolt riflemen!)
        if (!onFlank && !g_activeSmokes.empty()) {
            const bool hasOwnMem = (now - br.lastEnemyAt) < 4.5f;
            const bool hasSqMem  = (now - sq.lastContactAt) < 4.0f;
            if (hasOwnMem || hasSqMem) {
                const FVector memPos = hasOwnMem ? br.lastEnemyPos : sq.lastContactPos;
                const float dSm = Dist2D(a.pos, memPos);
                if (dSm >= 1000.0f && dSm <= 6500.0f) {
                    const FVector eye{ a.pos.X, a.pos.Y, EyeZ(a) };
                    const FVector memAim{ memPos.X, memPos.Y, memPos.Z + 38.0f };
                    FVector smokeEntry{};
                    if (IsSegmentBlockedBySmoke(eye, memAim, &smokeEntry)) {
                        ReleaseBotTrigger(a, br);
                        const FVector watchPt{ smokeEntry.X, smokeEntry.Y, memPos.Z + 40.0f };
                        const float sdx = watchPt.X - a.pos.X, sdy = watchPt.Y - a.pos.Y;
                        const float shd = std::max(100.0f, std::hypot(sdx, sdy));
                        br.squadContactAim = true;
                        br.desiredYaw      = std::atan2(sdy, sdx);
                        br.desiredPitch    = std::clamp(std::atan2(watchPt.Z - EyeZ(a), shd) * kRadDeg, -35.0f, 35.0f);
                        SetBotRunning(a.pawn, br, false);
                        SetBotTargeting(a.pawn, br, true, now);
                        RequestStance(br, (shd > 2400.0f) ? 1 : 0, kStancePrioCombat);
                        return;
                    }
                }
            }
        }
        // 2. Squad contact zone ADS watch (precision marksman waits for exposed head/MG to peek!)
        if (sq.order.stage != Maneuver::Swing && now < sq.contactUntil && now >= br.sqReactAt) {
            const float dContact = Dist2D(a.pos, sq.contactZone);
            const float dLeader  = sq.leaderAlive ? Dist2D(a.pos, sq.leaderPos) : 0.0f;
            if (dContact >= 1200.0f && dContact <= 14000.0f && dLeader <= 7500.0f) {
                ReleaseBotTrigger(a, br);
                const float baseYaw = std::atan2(sq.contactZone.Y - a.pos.Y, sq.contactZone.X - a.pos.X);
                const float slotFan = static_cast<float>((br.slotInSquad % 5) - 2) * 0.075f;
                br.squadContactAim = true;
                if (isFireteamBase && !IsBotWeaponReloading(a, br)) {
                    ApplyAlertAdsScan(a, br, sq, now, WrapAngleRad(baseYaw + slotFan));
                    br.desiredPitch = std::clamp(std::atan2((sq.contactZone.Z + 38.0f) - EyeZ(a), dContact) * kRadDeg, -35.0f, 35.0f);
                    return;
                }
                br.desiredYaw   = WrapAngleRad(baseYaw + slotFan);
                br.desiredPitch = std::clamp(std::atan2((sq.contactZone.Z + 38.0f) - EyeZ(a), dContact) * kRadDeg, -35.0f, 35.0f);
                SetBotTargeting(a.pawn, br, false, now);
                return;
            }
        }
    }

    if (!locked || IsNativelyVaulting(a.moveComp) || br.vaultAligning) {
        ReleaseBotTrigger(a, br);
        const bool vaulting = IsNativelyVaulting(a.moveComp) || br.vaultAligning;
        if (vaulting) br.adsHoldUntil = 0.0f;
        const bool justLostTarget = (br.targetSeenAt > 0.0f) && ((now - br.targetSeenAt) < 1.0f);
        const bool freshHit       = (now - br.hurtAt) < 1.4f;
        const bool keepAlertAds   = br.alertAdsScan && !br.isRunning && !IsBotWeaponReloading(a, br);
        SetBotTargeting(a.pawn, br, !vaulting && !urgentRushOutside && (justLostTarget || freshHit || keepAlertAds), now);
        return;
    }

    br.targetPos = locked->pos;
    br.targetDist = Dist2D(a.pos, locked->pos);
    br.targetIsHuman = !locked->isBot;

    // Stop sprinting & shoulder the weapon (ADS) cleanly
    SetBotRunning(a.pawn, br, false);
    SetBotTargeting(a.pawn, br, true, now);

    // Suppression-driven Cover, Crouch, Prone & Peek Decision Table:
    // P2: Unshackled EQS cover (3..8.5m) for suppressed, precision, overwatch & A/B fireteam base-of-fire attackers!
    const bool heavySupp = br.suppression > 60.0f;
    const bool lockedProne = (br.stance == 2 && now < br.stanceLockedUntil && br.targetDist >= 1000.0f && !defCritRecall);
    const bool offAtkKeepPushing = offAtkPush && !allowAttackerCover && br.targetDist > 2000.0f;
    const bool wantCloseFlank = (urgentRushOutside && !allowAttackerCover) || defLayerFanout || offAtkKeepPushing ||
        (!heavySupp && !lockedProne && !isPrecisionRifle && !allowAttackerCover && (br.targetDist < 1200.0f ||
        (offAtkPush && !allowAttackerCover && br.targetDist > 1800.0f) ||
        (sq.order.stage != Maneuver::Overwatch && IsCloseAssaultRole(a) && br.targetDist < 2200.0f)));
    if (!wantCloseFlank && !lockedProne) {
        if ((heavySupp || (allowAttackerCover && (br.suppression > 16.0f || underFire))) && !br.hasCover && now >= br.coverSearchAt - 1.2f) {
            br.coverSearchAt = now;
        }
        const float coverRad = allowAttackerCover ? 850.0f : 950.0f;
        TryFindCover(world, a, br, *locked, actors, now, traceBudget, underFire || heavySupp || br.suppression > 16.0f, lodCooldownScale, coverRad);
    } else if (wantCloseFlank) {
        br.hasCover = false;
    }
    const bool inCover = br.hasCover && Dist2D(a.pos, br.coverPoint) < 225.0f;
    const bool movingToCover = br.hasCover && !inCover && !lockedProne;
    const bool losFresh = br.muzzleClear && ((now - br.targetSeenAt) < 0.55f);

    // While dashing to a newly found cover spot (>2.2m away), lower ADS so the bot sprints cleanly into cover!
    if (movingToCover && Dist2D(a.pos, br.coverPoint) > 220.0f) {
        SetBotTargeting(a.pawn, br, false, now);
    }

    uint8_t wantStance = br.stance;
    uint8_t stancePrio = kStancePrioCombat;
    if (defCritRecall) {
        // Critical (alert=2) recall: IMMEDIATELY break 4.1s prone lock and sprint back into the cap circle!
        wantStance = 0;
        stancePrio = kStancePrioDefRecall;
    } else if (br.targetDist < 1000.0f) {
        wantStance = 0; // <10m CQB close enemy: stand/fight (urgent, can break prone!)
        stancePrio = kStancePrioCloseEnemy;
    } else if (urgentRushOutside && !(allowAttackerCover && (inCover || movingToCover))) {
        wantStance = 0;
        stancePrio = (br.stance == 2 && br.proneEnteredAt > 0.0f && (now - br.proneEnteredAt) >= 4.1f)
            ? kStancePrioCloseEnemy : kStancePrioMove;
    } else if (offAtkPush && !allowAttackerCover && br.targetDist > 2000.0f) {
        wantStance = 0;
        stancePrio = kStancePrioMove;
    } else if (heavySupp) {
        if (inCover) {
            wantStance = 1; // stay crouched in cover until suppression decays < 30
            stancePrio = kStancePrioHeavySupp;
        } else if (movingToCover && Dist2D(a.pos, br.coverPoint) < 750.0f) {
            wantStance = 0; // rush nearby cover (<7.5m)
            stancePrio = kStancePrioCoverRush;
        } else if (br.targetDist > 3000.0f && !offAtkPush) {
            wantStance = 2; // open ground >30m under heavy fire -> hit the dirt (Prone)!
            stancePrio = kStancePrioHeavySupp;
        } else {
            wantStance = 1; // <30m suppressed -> crouch & return fire
            stancePrio = kStancePrioHeavySupp;
        }
    } else if (movingToCover) {
        wantStance = 0;
        stancePrio = kStancePrioCoverRush;
    } else if (inCover) {
        if (br.suppression > 30.0f) {
            wantStance = 1; // stay ducked until suppression < 30
        } else if (now < br.peekUntil) {
            wantStance = 0; // timed peek over cover
        } else if (now >= br.peekCooldownUntil && now >= br.stanceLockedUntil) {
            br.peekUntil = now + 4.8f + Rand01() * 1.4f;
            br.peekCooldownUntil = br.peekUntil + 4.8f + Rand01() * 1.4f;
            wantStance = 0;
        } else {
            wantStance = 1;
        }
    } else {
        // Distance hysteresis bands (prevents boundary oscillation):
        //   Prone:  enter > 42m, exit < 30m
        //   Crouch: enter 16.5..41m (or >25m precision rifleman steady crouch), exit < 12m
        const bool proneCandidate = !offAtkPush && (IsMachineGunOrSniperRole(a) || ((a.platoonIdx + br.slotInSquad) % 3 == 0));
        if (br.stance == 2) {
            wantStance = (br.targetDist < 3000.0f) ? 1 : 2;
        } else if (br.stance == 1) {
            if (br.targetDist < 1200.0f) wantStance = 0;
            else if (proneCandidate && br.targetDist > 4200.0f) wantStance = 2;
            else wantStance = 1;
        } else {
            if (proneCandidate && br.targetDist > 4200.0f) wantStance = 2;
            else if (br.targetDist >= 1650.0f || (isPrecisionRifle && br.targetDist > 2500.0f)) wantStance = 1;
            else wantStance = 0;
        }
    }
    RequestStance(br, wantStance, stancePrio);

    // Weapon-Class Differentiated Aim Spread Curve:
    //   * Semi-Auto & Bolt-Action: dedicated tight precision curve across ALL difficulties, ZERO 150-220m warning misses!
    //       At 300%: 0-80m 0.04..0.07 deg, 80-150m 0.06..0.11 deg, 150-220m+ 0.09..0.15 deg; crouch x0.82, prone x0.68.
    //   * MG & Full-Auto: authentic automatic cone (sustained bursts suppress & shred close/clustered targets).
    if (now >= br.nextJitterAt) {
        br.nextJitterAt = now + (0.11f - 0.03f * hiDiff) + Rand01() * (0.13f - 0.05f * hiDiff);
        const float dm = br.targetDist * 0.01f;
        const float tgtSpd = std::hypot(locked->vel.X, locked->vel.Y);

        float spread = 0.20f;
        if (isPrecisionRifle) {
            // Low/mid difficulty precision curve (noticeably tighter than full-auto, zero artificial warning misses)
            float legacyPrec = 0.08f + dm * 0.0042f;
            const float settle = now - br.engageStartAt;
            if (settle < 0.20f) legacyPrec *= 1.0f + (0.20f - settle) * 0.60f;
            const float conv = std::max(0.62f, 1.0f - static_cast<float>(br.consecutiveShots) * 0.07f);
            legacyPrec *= conv;
            if (underFire || br.suppression > 50.0f) legacyPrec *= 1.18f;
            if (tgtSpd > 110.0f) legacyPrec *= 1.12f;
            if (a.stance == 2) legacyPrec *= 0.68f;
            else if (a.stance == 1) legacyPrec *= 0.82f;
            if (IsSniperRole(a)) legacyPrec *= 0.80f;
            legacyPrec *= g_cfg.spreadScale / std::max(0.45f, std::min(g_cfg.difficulty, 1.6f));
            legacyPrec = std::max(0.05f, legacyPrec);

            float hiPrec = legacyPrec;
            if (hiDiff > 0.0f) {
                if (dm <= 80.0f) {
                    hiPrec = 0.04f + (dm / 80.0f) * 0.03f; // 0.04..0.07 deg
                } else if (dm <= 150.0f) {
                    hiPrec = 0.06f + ((dm - 80.0f) / 70.0f) * 0.05f; // 0.06..0.11 deg
                } else {
                    const float farT = std::clamp((dm - 150.0f) / 70.0f, 0.0f, 1.0f);
                    hiPrec = 0.09f + farT * 0.06f; // 0.09..0.15 deg (first shot directly lethal!)
                }
                if (underFire || br.suppression > 60.0f) hiPrec *= 1.12f;
                if (a.stance == 2) hiPrec *= 0.68f;
                else if (a.stance == 1) hiPrec *= 0.82f;
                if (IsSniperRole(a)) hiPrec *= 0.80f;
                hiPrec *= g_cfg.spreadScale;
                hiPrec = std::max(0.035f, hiPrec);
            }
            spread = legacyPrec + (hiPrec - legacyPrec) * hiDiff;
        } else {
            // FullAuto / MG direct fire spread
            float legacyAuto = 0.17f + dm * 0.0092f;
            const float settle = now - br.engageStartAt;
            if (settle < 0.30f) legacyAuto *= 1.0f + (0.30f - settle) * 0.90f;
            const float conv = std::max(0.60f, 1.0f - static_cast<float>(br.consecutiveShots) * 0.07f);
            legacyAuto *= conv;
            if (underFire || br.suppression > 50.0f) legacyAuto *= 1.24f;
            if (tgtSpd > 90.0f) legacyAuto *= 1.18f;
            if (a.stance == 2) legacyAuto *= 0.74f;
            else if (a.stance == 1) legacyAuto *= 0.86f;
            legacyAuto *= g_cfg.spreadScale / std::max(0.45f, std::min(g_cfg.difficulty, 1.6f));
            legacyAuto = std::max(0.14f, legacyAuto);

            float hiAuto = legacyAuto;
            if (hiDiff > 0.0f) {
                const float baseHi = (wcNow == WeaponClass::MachineGun)
                    ? (0.22f + std::clamp(dm / 180.0f, 0.0f, 1.0f) * 0.20f)
                    : (0.15f + std::clamp(dm / 150.0f, 0.0f, 1.0f) * 0.17f);
                hiAuto = baseHi;
                if (underFire || br.suppression > 60.0f) hiAuto *= 1.16f;
                if (a.stance == 2) hiAuto *= 0.82f;
                else if (a.stance == 1) hiAuto *= 0.90f;
                hiAuto *= g_cfg.spreadScale;
                hiAuto = std::max(0.12f, hiAuto);
            }
            spread = legacyAuto + (hiAuto - legacyAuto) * hiDiff;
        }
        br.aimJitterYaw   = RandSigned() * spread;
        br.aimJitterPitch = RandSigned() * spread * (isPrecisionRifle ? 0.58f : 0.65f);
    }

    // If committed MG/FullAuto burst lost LOS briefly inside loseGrace, follow-through onto cover lip (+55..80cm)!
    const bool followThroughOnLocked = !losFresh && br.firing && (now < br.holdUntil) && isFullAutoNow &&
                                       br.hasBurstLastAimPos &&
                                       (br.burstKind == BurstKind::MgDirect || br.burstKind == BurstKind::AutoDirect);

    float dx = 0.0f, dy = 0.0f, dz = 0.0f, hdist = 100.0f;
    float clusterRakeDeg = 0.0f;

    if (followThroughOnLocked) {
        dx = br.burstLastAimPos.X - a.pos.X;
        dy = br.burstLastAimPos.Y - a.pos.Y;
        hdist = std::max(10.0f, std::hypot(dx, dy));
        const float ftVel = (wcNow == WeaponClass::MachineGun) ? 76000.0f : (isAutoRifleNow ? 68000.0f : 38000.0f);
        const float ftT   = std::min(0.45f, hdist / ftVel);
        const float ftDrop = std::clamp(0.5f * 980.0f * ftT * ftT, 0.0f, 220.0f);
        dz = (br.burstLastAimPos.Z + ftDrop) - MuzzleZ(a);
        const float rakeAmp = (wcNow == WeaponClass::MachineGun) ? 2.5f : 2.0f;
        const float cyc = std::fmod(std::max(0.0f, now * 0.65f + br.autoSuppPhase), 1.0f);
        const float tri = (cyc < 0.5f) ? (-1.0f + 4.0f * cyc) : (3.0f - 4.0f * cyc);
        clusterRakeDeg = tri * rakeAmp;
    } else {
        float aimTargetZ = (br.verifiedAimZ != 0.0f) ? br.verifiedAimZ : ChestZ(*locked);
        const float tgtSpdNow = std::hypot(locked->vel.X, locked->vel.Y);
        // Upper-chest/head aim bias at 60-200m for precision SemiAuto/BoltAction marksmen
        // (stronger against stationary, prone, or enemy MG/sniper targets!)
        if (isPrecisionRifle && br.targetDist >= 6000.0f && br.targetDist <= 20000.0f) {
            const float eyeZVal = EyeZ(*locked);
            if (aimTargetZ < eyeZVal) {
                const bool highValOrStill = (tgtSpdNow < 45.0f) || (locked->stance == 2) ||
                                            IsMachineGunOrSniperRole(*locked);
                const float bias = highValOrStill
                    ? (0.62f + 0.28f * hiDiff)
                    : (0.38f + 0.27f * hiDiff);
                aimTargetZ += (eyeZVal - aimTargetZ) * bias;
            }
        } else if (hiDiff > 0.0f && br.targetDist >= 8000.0f && br.targetDist <= 15000.0f) {
            const float eyeZVal = EyeZ(*locked);
            if (aimTargetZ < eyeZVal) {
                aimTargetZ += (eyeZVal - aimTargetZ) * (0.35f * hiDiff);
            }
        }

        const float rawDx = locked->pos.X - a.pos.X;
        const float rawDy = locked->pos.Y - a.pos.Y;
        const float rawHdist = std::max(10.0f, std::sqrt(rawDx * rawDx + rawDy * rawDy));

        // Velocity lead active across ALL difficulties (78000 cm/s for precision rifles) + accurate quadratic gravity drop!
        const float diffLeadAlpha = std::clamp((g_cfg.difficulty - 0.40f) / 2.60f, 0.0f, 1.0f);
        const float leadScale = isPrecisionRifle
            ? (0.55f + 0.45f * diffLeadAlpha)
            : (0.35f + 0.55f * diffLeadAlpha);
        const float muzzleVelCm = isPrecisionRifle ? 78000.0f
            : (wcNow == WeaponClass::MachineGun ? 76000.0f
            : (isAutoRifleNow ? 68000.0f : 38000.0f));
        const float flightTime = std::min(0.45f, rawHdist / muzzleVelCm);
        const float leadTime   = flightTime * leadScale;
        const float leadX = locked->pos.X + locked->vel.X * leadTime;
        const float leadY = locked->pos.Y + locked->vel.Y * leadTime;
        const float leadZ = aimTargetZ    + locked->vel.Z * leadTime * 0.5f;

        const float gravMag = std::clamp(GetWorldGravityMag(a.moveComp), 700.0f, 1200.0f);
        const float dropCm  = std::clamp(0.5f * gravMag * flightTime * flightTime, 0.0f, 220.0f);

        dx = leadX - a.pos.X;
        dy = leadY - a.pos.Y;
        dz = (leadZ + dropCm) - MuzzleZ(a);
        hdist = std::max(10.0f, std::sqrt(dx * dx + dy * dy));

        // Subtle horizontal micro-rake on MgDirect (+-2.5 deg) & AutoDirect (+-1.8 deg) when >=2 enemies are clustered!
        if (isFullAutoNow && br.firing) {
            int clCnt = 1;
            g_spatialGrid.Query3x3(locked->pos.X, locked->pos.Y, [&](const SpatialGrid::Entry& ge) {
                if (ge.team != enemyTeam || clCnt >= 2) return;
                const LivingActor& e = actors[ge.actorIdx];
                if (e.pawn != locked->pawn && e.health > 0.0f && Dist2D(e.pos, locked->pos) <= 650.0f) {
                    clCnt++;
                }
            });
            if (clCnt >= 2) {
                const float rakeAmp = (wcNow == WeaponClass::MachineGun) ? 2.5f : 1.8f;
                const float cyc = std::fmod(std::max(0.0f, now * 0.70f + br.mgSweepPhase), 1.0f);
                const float tri = (cyc < 0.5f) ? (-1.0f + 4.0f * cyc) : (3.0f - 4.0f * cyc);
                clusterRakeDeg = tri * rakeAmp;
            }
        }
    }

    const float exactYawDeg   = std::atan2(dy, dx) * kRadDeg;
    const float exactPitchDeg = std::atan2(dz, hdist) * kRadDeg;
    br.desiredYaw   = WrapAngleRad((exactYawDeg + clusterRakeDeg + br.aimJitterYaw) * kDegRad);
    br.desiredPitch = std::max(-60.0f, std::min(60.0f, exactPitchDeg + br.aimJitterPitch));

    // Weapon-Class Start & Mid-Burst Hold Tolerances:
    //   * MG:        start 13.5 deg (CQB <20m 16.0), hold 28.0 deg (non-stop belt-dump!)
    //   * FullAuto:  start 8.5 deg  (CQB <20m 12.0), hold 18.0 deg
    //   * Semi/Bolt: crisp 1.8..3.2 deg (>80m 1.8..2.6, 20..80m 2.2..3.2, CQB <20m 4.0..5.5)
    const float curAimYaw  = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
    const float yawErrDeg  = std::abs(WrapAngleRad(br.desiredYaw - curAimYaw)) * kRadDeg;
    const float torsoTwist = std::abs(WrapAngleRad(curAimYaw - GetActorYawRad(a.pawn))) * kRadDeg;

    float startTol = 3.0f;
    float holdTol  = 3.0f;
    if (wcNow == WeaponClass::MachineGun) {
        startTol = (br.targetDist < 2000.0f) ? 16.0f : 13.5f;
        holdTol  = 28.0f;
    } else if (wcNow == WeaponClass::FullAuto) {
        startTol = (br.targetDist < 2000.0f) ? 12.0f : 8.5f;
        holdTol  = 18.0f;
    } else {
        startTol = (br.targetDist < 2000.0f)
            ? (5.5f - 1.5f * hiDiff)
            : (br.targetDist < 8000.0f ? (3.2f - 1.0f * hiDiff) : (2.6f - 0.8f * hiDiff));
        holdTol  = startTol;
    }

    const bool committedAutoBurst = br.firing && (now < br.holdUntil) && isFullAutoNow;
    const float activeTol = committedAutoBurst ? holdTol : startTol;
    const bool friendlyInFront = (yawErrDeg <= activeTol) &&
        (HasFriendlyInFireCorridor(a, actors, dx / hdist, dy / hdist, hdist - 90.0f, 96.0f) ||
         (committedAutoBurst && HasFriendlyInFireCorridor(a, actors, std::cos(curAimYaw), std::sin(curAimYaw), hdist - 90.0f, 96.0f)));

    if (committedAutoBurst) {
        // Hard-abort whitelist for committed MG/FullAuto burst: ONLY friendly corridor, yawErr > holdTol, extreme twist,
        // or empty clip/overheat (checked inside FireController)! NEVER chop on brief grass flicker or jitter!
        const float maxTwist = (wcNow == WeaponClass::MachineGun) ? 72.0f : 62.0f;
        if (friendlyInFront || yawErrDeg > holdTol || torsoTwist > maxTwist) {
            ReleaseBotTrigger(a, br);
            return;
        }
        FireController(a, br, now, humanPos, false, yawErrDeg);
        return;
    }

    const bool adsReady = RifleReady(a, br, now);
    if (friendlyInFront || yawErrDeg > startTol || torsoTwist > 52.0f || !adsReady || !losFresh || (movingToCover && br.targetDist > 2500.0f)) {
        ReleaseBotTrigger(a, br);
        return;
    }
    FireController(a, br, now, humanPos, false, yawErrDeg);
}

// ---------------------------------------------------------------------------
// Recast + Detour + DetourCrowd 3D Navigation & 6-State UE4 FPS Tactical FSM
// ---------------------------------------------------------------------------

float SlotSpread(int slot, bool combat = false) {
    if (slot == 0) return 0.0f;
    const float base = (slot % 2 ? 1.0f : -1.0f) * (620.0f + 360.0f * ((slot - 1) / 2));
    return combat ? (base * 1.25f) : base;
}

FVector ApproachGoal(const SquadOrder& o, const FVector& pos, int slot, float feetZ, bool combat = false, int platoonIdx = 0) {
    const float depth = (o.goal.X - pos.X) * o.ax + (o.goal.Y - pos.Y) * o.ay;
    const float flank = (o.lane < 0 ? -1.0f : 1.0f);
    // 3 wide tactical lanes: Left (-1) ~65-95m, Center (0), Right (+1) ~65-95m, with per-squad sub-corridor
    // offset (subLat / subDepth) that smoothly tapers to 0 near the strongpoint so squads advance in parallel echelons!
    const float stride = std::clamp((depth - 1800.0f) / 7200.0f, 0.0f, 1.0f);
    const float width = g_dir.isOffensive
        ? std::min(8200.0f, 6800.0f * static_cast<float>(std::abs(o.lane)))
        : std::min(10500.0f, 8400.0f * static_cast<float>(std::abs(o.lane)));
    const float edge = std::min(1650.0f, 850.0f * static_cast<float>(std::abs(o.lane)));
    const int sqSubBucket = std::abs(platoonIdx) % 5; // 5 distinct sub-corridors per lane (-24..-12..0..+12..+24m)
    const float subLat    = (static_cast<float>(sqSubBucket) - 2.0f) * 1200.0f * stride;
    const float subDepth  = (static_cast<float>((std::abs(platoonIdx) * 3) % 5) - 2.0f) * 550.0f * stride;
    const float botAcross = (pos.X - o.goal.X) * o.cx + (pos.Y - o.goal.Y) * o.cy;
    if (o.lane != 0 && botAcross * flank > 6500.0f && depth < 5500.0f) {
        // Approaching directly from a lateral flank garrison (115..235m off strongpoint):
        // fan out along the strongpoint axis and drive straight inward on the flank!
        const float alongSpread = std::clamp(SlotSpread(slot, combat) * 0.85f + subDepth, -2400.0f, 2400.0f);
        const float nextAcross  = std::max(edge, botAcross * flank - 5600.0f) * flank;
        return OffsetFromGoal(o, alongSpread, nextAcross, feetZ);
    }
    const float lateral = flank * (edge + (width - edge) * stride) + subLat + SlotSpread(slot, combat) * (0.60f + 0.45f * stride);
    return OffsetFromGoal(o, std::min(0.0f, 5600.0f - depth + subDepth), lateral, feetZ);
}

NavCommand PlanFlank(const LivingActor& a, BotRuntime& br, const SquadState& sq, float now) {
    const auto& o = sq.order;
    const bool guarding = o.stage == Maneuver::Overwatch;
    const FVector center = guarding ? o.post : o.approach;
    const float spread = SlotSpread(br.slotInSquad);
    const float side = o.lane < 0 ? -1.0f : 1.0f;
    // Form a loose line facing inward. Never put the whole squad on one polygon.
    const float back = br.slotInSquad == 0 ? 0.0f : (br.slotInSquad <= 2 ? 210.0f : 430.0f);
    const FVector slot{center.X + spread * o.ax + side * back * o.cx,
                       center.Y + spread * o.ay + side * back * o.cy, center.Z};
    NavCommand cmd{};
    cmd.goal = ProjectOrderPoint(slot, 370.0f);
    const float range = Dist2D(a.pos, cmd.goal);
    br.tacState = guarding ? 7 : 6;
    br.inHoldZone = false;
    br.holdingPost = range < (br.holdingPost ? 330.0f : 190.0f);
    if (!br.holdingPost) {
        RequestStance(br, 0, kStancePrioMove);
        cmd.wantMove = true;
        cmd.wantSprint = range > 1200.0f;
        return cmd;
    }
    RequestStance(br, guarding && (br.slotInSquad % 2 == 0) ? 1 : 0, kStancePrioPatrol);
    const bool fresh = now - sq.lastContactAt < 5.0f;
    const FVector watch = fresh ? sq.lastContactPos : o.goal;
    const float fallbackYaw = std::atan2(watch.Y - a.pos.Y, watch.X - a.pos.X);
    if (guarding && IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
        ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
    } else {
        br.desiredYaw   = fallbackYaw + (fresh ? 0.0f : spread * 0.00043f);
        br.desiredPitch = 0.0f;
    }
    cmd.lookAtGoal = false;
    return cmd;
}

NavCommand PlanBotTacticalGoal(const LivingActor& a, BotRuntime& br, SquadState& sq,
                               const std::vector<LivingActor>& actors, float now) {
    NavCommand cmd{};
    br.alertAdsScan = false;
    if (IsNativelyVaulting(a.moveComp)) {
        return cmd;
    }

    const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };

    // Hold still during 0.55s Frag grenade pin-pull windup, native AT rocket aim, or full-auto suppression base-of-fire.
    // While actively reloading an AT launcher, keep bot crouched or stepping into nearby cover (<6m), never sprinting!
    if (br.atEngaging && br.atReloading) {
        cmd.lookAtGoal = false;
        if (br.hasCover) {
            const float dc = Dist2D(a.pos, br.coverPoint);
            if (dc > 120.0f && dc < 600.0f) {
                cmd.wantMove   = true;
                cmd.wantSprint = false;
                cmd.goal       = { br.coverPoint.X, br.coverPoint.Y, br.coverPoint.Z - a.hh };
                return cmd;
            }
        }
        return cmd;
    }
    // R18 Item 1: Active infantry weapon reload movement guard:
    //   * Prone (stance == 2): HALT movement completely (prevents AShooterCharacter::CanReload prone-crawl abort!)
    //   * Upright: NEVER sprint; step into nearby cover (<6m) if available!
    if (br.botReloading || br.botCanReloadWaitAt > 0.0f) {
        SetBotRunning(a.pawn, br, false);
        if (a.stance == 2) {
            cmd.wantMove   = false;
            cmd.wantSprint = false;
            cmd.lookAtGoal = false;
            return cmd;
        }
        if (br.hasCover) {
            const float dc = Dist2D(a.pos, br.coverPoint);
            if (dc > 120.0f && dc < 600.0f) {
                cmd.wantMove   = true;
                cmd.wantSprint = false;
                cmd.lookAtGoal = false;
                cmd.goal       = { br.coverPoint.X, br.coverPoint.Y, br.coverPoint.Z - a.hh };
                return cmd;
            }
        }
        if (br.targetPawn && !br.urgentRushing) {
            cmd.wantMove   = false;
            cmd.wantSprint = false;
            cmd.lookAtGoal = false;
            return cmd;
        }
    }
    // R18 Item 1: Mode 0 Tier-2 Melee Charge (<12m when all firearms are dry)
    if (br.meleeCharging && br.targetPawn) {
        br.tacState = 2;
        RequestStance(br, 0, kStancePrioCloseEnemy);
        const float dM = Dist2D(a.pos, br.targetPos);
        cmd.wantMove   = (dM > 135.0f);
        cmd.wantSprint = (dM > 260.0f);
        cmd.lookAtGoal = false;
        cmd.goal       = { br.targetPos.X, br.targetPos.Y, br.targetPos.Z - a.hh };
        return cmd;
    }
    if (br.fragWindupAt > 0.0f || br.atEngaging || br.autoSuppressing) {
        cmd.lookAtGoal = false;
        return cmd;
    }
    // AT Tank-Hunter Maneuver: when an enemy tank is nearby (<165m) without clear LOS, AT bot actively flanks/moves
    // into a clear 25..95m firing lane (ignoring distant rifle duels >16m)!
    if (!g_cfg.forbidAiAtWeapons && a.role == 7 && now < br.atHuntUntil && (!br.targetPawn || br.targetDist > 1600.0f)) {
        const float dHunt = Dist2D(a.pos, br.atHuntGoal);
        if (dHunt > 200.0f) {
            br.tacState = 2;
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dHunt > 900.0f && !br.targetPawn);
            cmd.lookAtGoal = !br.targetPawn;
            cmd.goal       = br.atHuntGoal;
            return cmd;
        }
        br.atHuntUntil = 0.0f;
    }
    // Squad Contact A/B Fireteam Bounding:
    //   Base-of-fire group holds position scanning contact while the bounding group pushes 8..15m forward!
    //   Offensive attackers >60m outside black circle, urgent defenders >22m, AND Assault Charge attackers >22m NEVER freeze!
    const float planGoalDist      = sq.order.hasGoal ? Dist2D(a.pos, sq.order.goal) : 0.0f;
    const bool isHoldingAtkPlan   = (sq.order.role == SquadRole::Attack) &&
                                    (sq.order.task == SquadTask::AtkSuppress ||
                                     sq.order.task == SquadTask::AtkGather ||
                                     sq.order.task == SquadTask::AtkConsolidate ||
                                     sq.order.holdForFriendlyBomb);
    const bool offAtkFarPlan      = !isHoldingAtkPlan && g_dir.isOffensive && sq.order.hasGoal && sq.order.role == SquadRole::Attack && planGoalDist > 6000.0f;
    const bool offAtkAssaultPlan  = !isHoldingAtkPlan && g_dir.isOffensive && sq.order.hasGoal && sq.order.role == SquadRole::Attack && !br.inHoldZone && planGoalDist <= 6000.0f;
    const bool teamDefUrgent      = IsTeamDefUrgent(a.team, sq.order, br.isLeader);
    const bool mgRoleActivePlan   = g_cfg.enableMgSupport && !br.outOfAmmo && !br.usingSecondary && IsMachineGunWeapon(a.weapon);
    const bool mgHasHotDefPlan    = br.mgSuppressing && (br.mgTargetPriority >= 1u && br.mgTargetPriority <= 3u);
    const bool mgDefPullbackPlan  = (a.team == 1 || a.team == 2) &&
                                    (g_dir.teams[a.team].defAlertLevel >= 2 && g_dir.teams[a.team].atkInDefCircle > 0) &&
                                    !mgHasHotDefPlan;
    const bool defUrgentOutside   = teamDefUrgent && planGoalDist > 2200.0f && (!mgRoleActivePlan || mgDefPullbackPlan);
    const bool defCritRecallPlan  = defUrgentOutside && (a.team == 1 || a.team == 2) &&
                                    (g_dir.teams[a.team].defAlertLevel >= 2);
    const bool atkCharging        = IsBotAtkCharging(a.team, sq.order);
    const bool mgAtkOverwatchPlan = mgRoleActivePlan && (sq.order.role == SquadRole::Attack) &&
                                    (planGoalDist >= 2000.0f && planGoalDist <= 16500.0f);
    const bool atkChargingOutside = atkCharging && planGoalDist > 2200.0f && !mgAtkOverwatchPlan;
    const bool urgentRushOutside  = defUrgentOutside || atkChargingOutside;
    const bool defFanningOutPlan  = (sq.order.role == SquadRole::Defend && !teamDefUrgent &&
        ((sq.order.task == SquadTask::DefDisperse && !br.defSlotSettled) ||
         (br.hasDefSlot && br.defSlotSector == sq.order.sectorIndex && !br.defSlotSettled &&
          Dist2D(a.pos, br.defSlotPos) > 1000.0f)));
    const bool isPrecisionPlan    = IsPrecisionRifleWeapon(a.weapon);
    const bool isBoundingBasePlan = !atkCharging && (planGoalDist > 2400.0f) &&
                                    (br.targetDist >= 1600.0f || now < sq.contactUntil) &&
                                    ((br.slotInSquad % 2) == sq.boundingGroup);
    const bool allowAttackerCoverPlan = (sq.order.role == SquadRole::Attack) &&
                                        (planGoalDist > 2400.0f) &&
                                        !defCritRecallPlan &&
                                        (br.suppression > 16.0f || isPrecisionPlan ||
                                         sq.order.task == SquadTask::AtkSuppress || isBoundingBasePlan);

    // Active MachineGun belt-dump or FullAuto suppression/follow-through: plant feet and deliver the burst!
    if ((br.autoSuppressing || br.burstFollowThrough ||
         (br.firing && (now < br.holdUntil) && IsMachineGunWeapon(a.weapon))) && !defCritRecallPlan) {
        br.tacState    = IsMachineGunWeapon(a.weapon) ? 9 : 7;
        cmd.lookAtGoal = false;
        return cmd;
    }

    if (!urgentRushOutside && !defFanningOutPlan &&
        (!offAtkFarPlan || isBoundingBasePlan) &&
        (!offAtkAssaultPlan || (br.slotInSquad % 3 == 0)) &&
        !br.targetPawn && br.squadContactAim && now < sq.contactUntil && now >= br.sqReactAt) {
        // Intra-squad fireteam role split: FullAuto/MG hold base-of-fire; Semi/Bolt & assault flankers bound/engage
        const bool isBaseOfFire = (sq.order.task == SquadTask::AtkSuppress) ||
                                  IsFullAutoWeapon(a.weapon) ||
                                  (sq.order.role == SquadRole::Defend) ||
                                  ((br.slotInSquad % 2) == sq.boundingGroup);
        if (isBaseOfFire) {
            cmd.lookAtGoal = false;
            return cmd;
        }
    }

    // STATE 9: MG Suppression Support — hold firing post when deployed, or move to selected MG overwatch post!
    if (br.mgSuppressing && !urgentRushOutside) {
        br.tacState = 9;
        cmd.lookAtGoal = false;
        return cmd;
    }
    if (!urgentRushOutside && mgRoleActivePlan && br.hasMgPost && !br.targetPawn) {
        const float dPost = Dist2D(a.pos, br.mgPost);
        if (dPost >= 240.0f && dPost < 16500.0f) {
            br.tacState = 9;
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove = true;
            cmd.wantSprint = (dPost > 1400.0f);
            cmd.goal = br.mgPost;
            return cmd;
        }
    }

    // Drop obstructed micro-targets immediately if physically stalled so bots never fixate on an unreachable spot!
    if (br.stuckSec >= 0.72f) {
        if (br.hasCover) {
            br.hasCover = false;
            br.coverSearchAt = now + 1.6f;
        }
        br.flankExpireAt  = 0.0f;
        br.patrolExpireAt = 0.0f;
    }

    // Locomotion FSM active overrides (mutually exclusive: VaultOrClimb / DropDown / LaneEscape / SlopeDetour)
    if (br.locoState == LocoState::VaultOrClimb) {
        cmd.lookAtGoal = false;
        return cmd;
    }
    if (br.locoState == LocoState::DropDown && now < br.locoStateUntil && !br.suppressingSmoke) {
        const uint8_t curMode = a.moveComp ? *(reinterpret_cast<const uint8_t*>(a.moveComp) + 0x168) : 1u;
        const bool landedAtBottom = (curMode == 1u) && (feet.Z <= br.locoWaypoint.Z + 55.0f) &&
                                    (Dist2D(a.pos, br.locoWaypoint) < 125.0f);
        if (!landedAtBottom) {
            cmd.wantMove   = true;
            cmd.wantSprint = false;
            cmd.lookAtGoal = (br.targetPawn == nullptr);
            cmd.goal       = br.locoWaypoint;
            return cmd;
        }
        br.locoState         = LocoState::NavFollow;
        br.progressAnchorPos = a.pos;
        br.hasProgressAnchor = true;
        br.stuckSec          = 0.0f;
    }
    if (br.locoState == LocoState::LaneEscape && now < br.locoStateUntil && !br.suppressingSmoke) {
        if (Dist2D(a.pos, br.locoWaypoint) > 140.0f) {
            cmd.wantMove   = true;
            cmd.wantSprint = (br.targetPawn == nullptr);
            cmd.lookAtGoal = (br.targetPawn == nullptr);
            cmd.goal       = br.locoWaypoint;
            return cmd;
        }
        br.locoState = LocoState::NavFollow;
    }
    if (br.locoState == LocoState::SlopeDetour && now < br.locoStateUntil && !br.suppressingSmoke) {
        if (Dist2D(a.pos, br.locoWaypoint) > 115.0f) {
            cmd.wantMove   = true;
            cmd.wantSprint = (br.targetPawn == nullptr);
            cmd.lookAtGoal = (br.targetPawn == nullptr);
            cmd.goal       = br.locoWaypoint;
            return cmd;
        }
        br.locoState = LocoState::NavFollow;
    }

    // STATE 5: Suppressing Smoke — slow tactical strafe, keep aiming at smoke
    if (br.suppressingSmoke) {
        br.tacState = 5;
        cmd.lookAtGoal = false;
        if (a.stance == 0) {
            const float strafeYaw = br.desiredYaw + (kPi * 0.5f) * br.sideSign;
            cmd.wantMove = true;
            cmd.goal = { a.pos.X + std::cos(strafeYaw) * 240.0f, a.pos.Y + std::sin(strafeYaw) * 240.0f, feet.Z };
        }
        return cmd;
    }

    // STATE 1 & 2: Engaged in Active Combat (Prioritize Objective Rush / Attacker Push / Defender Fan-Out BEFORE EQS Cover!)
    if (br.targetPawn) {
        cmd.lookAtGoal = false; // Combat controller owns desiredYaw / desiredPitch!
        br.tacState = 1;
        // Enemy Garrison Dismantle Pull (combat): unlocked for Attackers AND non-recalled Defenders!
        //   - DefCounterPush / MultiAxisPincer GR-hunt: 110m (11000cm)
        //   - DefForward / DefTankScreen: 42m (4200cm)
        //   - Attackers: 42m Offensive / 36m Warfare
        const bool isPincerGrHuntCombat = (sq.order.role == SquadRole::Attack &&
            (a.team == 1 || a.team == 2) &&
            g_dir.teams[a.team].atkPlaybook == AtkPlaybook::MultiAxisPincer &&
            sq.order.hasTaskAnchor);
        const bool allowGrPullCombat = (sq.order.role == SquadRole::Attack && !sq.order.holdForFriendlyBomb) ||
            (sq.order.role == SquadRole::Defend && !teamDefUrgent &&
             (sq.order.task == SquadTask::DefCounterPush ||
              sq.order.task == SquadTask::DefForward ||
              sq.order.task == SquadTask::DefTankScreen));
        if (allowGrPullCombat && br.stuckSec < 1.8f && br.stance != 2) {
            const float grPullRad = (sq.order.role == SquadRole::Attack)
                ? (isPincerGrHuntCombat ? 11000.0f : (g_dir.isOffensive ? 4200.0f : 3600.0f))
                : ((sq.order.task == SquadTask::DefCounterPush) ? 11000.0f : 4200.0f);
            FVector grPos{};
            float dGr = 0.0f;
            if (FindNearbyEnemyGarrison(a.team, a.pos, grPullRad, grPos, dGr)) {
                if (dGr <= 520.0f) {
                    return cmd; // Hold inside 10m dismantle radius while engaging defenders
                }
                if (br.targetDist > 1200.0f) {
                    const float ang = static_cast<float>(br.slotInSquad) * 1.15f;
                    const HLLNav::Vec3 raw{ grPos.X + std::cos(ang) * 320.0f, grPos.Y + std::sin(ang) * 320.0f, feet.Z };
                    HLLNav::Vec3 nav{};
                    br.hasCover    = false;
                    cmd.wantMove   = true;
                    cmd.wantSprint = false;
                    cmd.lookAtGoal = false;
                    cmd.goal = HLLNav::ProjectToNavMesh(raw, 400.0f, 500.0f, nav)
                        ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    return cmd;
                }
            }
        }
        if (sq.order.stage == Maneuver::Overwatch && br.targetDist >= 1400.0f) return cmd;
        // Urgent defenders & Assault Charge attackers outside the black circle (>22m) who encounter an enemy:
        //   * Critical (alert=2) recalled defenders break prone lock immediately and sprint if target >18m!
        //   * Suppressed/precision attackers >30m out with nearby 3..7m EQS cover may use it before bounding forward!
        const bool keepNearAtkCover = allowAttackerCoverPlan && br.hasCover && Dist2D(a.pos, br.coverPoint) <= 750.0f;
        if (urgentRushOutside && !keepNearAtkCover &&
            ((defCritRecallPlan && br.targetDist > 1800.0f) || (!defCritRecallPlan && br.targetDist > 1200.0f && br.stance != 2))) {
            br.tacState    = 0;
            br.hasCover    = false;
            if (defCritRecallPlan) RequestStance(br, 0, kStancePrioDefRecall);
            cmd.wantMove   = true;
            cmd.wantSprint = defCritRecallPlan ? (br.targetDist > 1800.0f) : (br.targetDist > 3000.0f);
            cmd.lookAtGoal = cmd.wantSprint;
            if (defUrgentOutside) {
                cmd.goal = (br.hasDefSlot && br.defSlotSector == sq.order.sectorIndex && br.defSlotUrgent)
                    ? br.defSlotPos
                    : FVector{ sq.order.goal.X, sq.order.goal.Y, feet.Z };
            } else {
                cmd.goal = (br.hasAtkChargeSlot && br.atkChargeSlotSector == sq.order.sectorIndex && planGoalDist <= 7500.0f)
                    ? br.atkChargeSlotPos
                    : ((planGoalDist > 7500.0f)
                        ? ApproachGoal(sq.order, a.pos, br.slotInSquad, feet.Z, true)
                        : FVector{ sq.order.goal.X, sq.order.goal.Y, feet.Z });
            }
            return cmd;
        }
        // Offensive attackers outside black circle (far >60m OR assaulting 17..60m) do NOT freeze in hedgerow duels,
        // EXCEPT suppressed (>30) or precision marksmen >30m out stepping into nearby 3..7m EQS cover!
        if ((offAtkFarPlan || offAtkAssaultPlan) && !keepNearAtkCover && br.targetDist > 1800.0f && br.stance != 2) {
            br.tacState    = 0;
            br.hasCover    = false;
            cmd.wantMove   = true;
            cmd.wantSprint = (offAtkFarPlan && br.targetDist > 3400.0f);
            cmd.lookAtGoal = cmd.wantSprint;
            cmd.goal       = offAtkFarPlan
                ? ApproachGoal(sq.order, a.pos, br.slotInSquad, feet.Z, true)
                : FVector{ sq.order.goal.X + SlotSpread(br.slotInSquad, true) * sq.order.cx * 0.45f,
                           sq.order.goal.Y + SlotSpread(br.slotInSquad, true) * sq.order.cy * 0.45f, feet.Z };
            return cmd;
        }
        // BOTH Offensive AND Warfare defenders who haven't reached their assigned 4-layer slot yet (or are still
        // sitting near a friendly spawn GR / dispersing from an active bombing run) MUST move out to defSlotPos!
        if (g_cfg.enableDispersion && sq.order.role == SquadRole::Defend &&
            !teamDefUrgent && br.hasDefSlot && br.defSlotSector == sq.order.sectorIndex && br.stance != 2) {
            const float dSlotNow = Dist2D(a.pos, br.defSlotPos);
            const bool outerStillInCircle = (br.defLayer > 0) && (planGoalDist < 4800.0f) && (dSlotNow > 1000.0f);
            const bool dispersingNow      = (sq.order.task == SquadTask::DefDisperse) && (dSlotNow > 400.0f);
            bool nearFriendlyGr = false;
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team == a.team && Dist2D(gr.pos, sq.order.goal) <= 4500.0f &&
                    Dist2D(a.pos, gr.pos) < 1050.0f) {
                    nearFriendlyGr = true;
                    break;
                }
            }
            bool clumpedNow = false;
            for (const auto& f : actors) {
                if (f.team == a.team && f.isBot && f.pawn != a.pawn && Dist2D(a.pos, f.pos) < 820.0f) {
                    clumpedNow = true;
                    break;
                }
            }
            if ((dispersingNow && br.targetDist > 1100.0f) ||
                (outerStillInCircle && br.targetDist > 1200.0f) ||
                (nearFriendlyGr && dSlotNow > 300.0f && br.targetDist > 1200.0f) ||
                (dSlotNow > 1200.0f && br.targetDist > 1800.0f) ||
                (clumpedNow && dSlotNow > 280.0f)) {
                br.hasCover    = false;
                cmd.wantMove   = true;
                cmd.wantSprint = (dispersingNow || outerStillInCircle || nearFriendlyGr) && br.targetDist > 2200.0f;
                cmd.lookAtGoal = cmd.wantSprint;
                cmd.goal       = br.defSlotPos;
                return cmd;
            }
        }
        // EQS Cover for settled defenders and mid/close engagements (runs AFTER objective push & defender fan-out!)
        if (br.hasCover) {
            br.tacState = 1; // STATE_ENGAGE_COVER
            const float dc = Dist2D(a.pos, br.coverPoint);
            if (dc > 110.0f) {
                cmd.wantMove = true;
                if (dc > 220.0f) {
                    cmd.lookAtGoal = true; // dash face-first into cover at full speed!
                    cmd.wantSprint = (dc > 320.0f);
                }
                cmd.goal = { br.coverPoint.X, br.coverPoint.Y, br.coverPoint.Z - a.hh };
            }
            return cmd;
        }
        // Precision Semi-Auto / Bolt-Action marksman: pause briefly to steady shot at >25m when not urgently rushing!
        if (isPrecisionPlan && !urgentRushOutside && !defFanningOutPlan && !offAtkFarPlan &&
            br.targetDist > 2500.0f && br.muzzleClear && (now - br.targetSeenAt) < 0.8f) {
            cmd.wantMove   = false;
            cmd.lookAtGoal = false;
            return cmd;
        }
        const bool aggressiveFlank = !sq.order.holdForFriendlyBomb && !isPrecisionPlan &&
                                     ((br.targetDist < 2200.0f) ||
                                      (IsCloseAssaultRole(a) && br.targetDist < 3600.0f && br.stance != 2) ||
                                      (!br.muzzleClear && br.stance != 2));
        if (aggressiveFlank) {
            br.tacState = 2; // STATE_ASSAULT_FLANK (ShooterGame / AI_FPS flanker)
            if (now >= br.cqbToggleAt) {
                br.cqbAdvancing = !br.cqbAdvancing;
                br.cqbToggleAt  = now + (br.cqbAdvancing ? (1.25f + Rand01() * 0.85f) : (0.45f + Rand01() * 0.30f));
                if (Rand01() < 0.35f) br.sideSign = -br.sideSign;
            }
            if (br.cqbAdvancing || !br.muzzleClear) {
                if (now >= br.flankExpireAt || Dist2D(a.pos, br.flankPoint) < 160.0f) {
                    const float toEnemy = std::atan2(br.targetPos.Y - a.pos.Y, br.targetPos.X - a.pos.X);
                    const float flankAng = toEnemy + ((br.targetDist > 750.0f) ? 0.65f : 1.35f) * br.sideSign;
                    const float stepDist = std::min(1100.0f, std::max(450.0f, br.targetDist * 0.45f));
                    const HLLNav::Vec3 rawFlank{
                        a.pos.X + std::cos(flankAng) * stepDist,
                        a.pos.Y + std::sin(flankAng) * stepDist,
                        feet.Z
                    };
                    HLLNav::Vec3 snapped{};
                    if (HLLNav::ProjectToNavMesh(rawFlank, 420.0f, 500.0f, snapped)) {
                        br.flankPoint = { snapped.X, snapped.Y, snapped.Z };
                    } else {
                        br.flankPoint = { rawFlank.X, rawFlank.Y, rawFlank.Z };
                    }
                    br.flankExpireAt = now + 2.2f;
                }
                RequestStance(br, 0, (br.targetDist < 1200.0f) ? kStancePrioCloseEnemy : kStancePrioMove);
                cmd.wantMove = true;
                cmd.goal = br.flankPoint;
            }
            return cmd;
        }
        return cmd;
    }

    // Enemy Garrison Dismantle Pull (non-combat): unlocked for Attackers AND non-recalled Defenders!
    //   - DefCounterPush / MultiAxisPincer GR-hunt: 110m (11000cm)
    //   - DefForward / DefTankScreen: 42m (4200cm)
    //   - Attackers: 42m Offensive / 36m Warfare
    const bool isPincerGrHunt = (sq.order.role == SquadRole::Attack &&
        (a.team == 1 || a.team == 2) &&
        g_dir.teams[a.team].atkPlaybook == AtkPlaybook::MultiAxisPincer &&
        sq.order.hasTaskAnchor);
    const bool allowGrPull = (sq.order.role == SquadRole::Attack && !sq.order.holdForFriendlyBomb) ||
        (sq.order.role == SquadRole::Defend && !teamDefUrgent &&
         (sq.order.task == SquadTask::DefCounterPush ||
          sq.order.task == SquadTask::DefForward ||
          sq.order.task == SquadTask::DefTankScreen));
    if (allowGrPull && br.stuckSec < 1.8f) {
        const float grPullRad = (sq.order.role == SquadRole::Attack)
            ? (isPincerGrHunt ? 11000.0f : (g_dir.isOffensive ? 4200.0f : 3600.0f))
            : ((sq.order.task == SquadTask::DefCounterPush) ? 11000.0f : 4200.0f);
        FVector grPos{};
        float dGr = 0.0f;
        if (FindNearbyEnemyGarrison(a.team, a.pos, grPullRad, grPos, dGr)) {
            br.tacState = 2;
            if (dGr > 480.0f) {
                const float ang = static_cast<float>(br.slotInSquad) * 1.15f;
                const HLLNav::Vec3 raw{ grPos.X + std::cos(ang) * 300.0f, grPos.Y + std::sin(ang) * 300.0f, feet.Z };
                HLLNav::Vec3 nav{};
                RequestStance(br, 0, kStancePrioMove);
                cmd.wantMove   = true;
                cmd.wantSprint = (dGr > 1100.0f);
                cmd.goal = HLLNav::ProjectToNavMesh(raw, 400.0f, 500.0f, nav)
                    ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                return cmd;
            }
            // Hold guard right beside the enemy Garrison until 2.0s proximity dismantle removes it
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, 1, kStancePrioPatrol);
            br.desiredYaw = std::atan2(a.pos.Y - grPos.Y, a.pos.X - grPos.X) +
                            0.25f * std::sin(now * 0.9f + static_cast<float>(br.slotInSquad));
            br.desiredPitch = 0.0f;
            cmd.lookAtGoal  = false;
            return cmd;
        }
    }

    // A verified contact can interrupt a maneuver. A distant shot cannot
    // pull the whole flank or a defending squad away from its assignment.
    if (sq.order.hasGoal && (sq.order.stage == Maneuver::Swing || sq.order.stage == Maneuver::Overwatch))
        return PlanFlank(a, br, sq, now);

    // STATE 3: Hunt Last Known Position / Gunshot Stimulus (ShooterGame LOSLost / AISense_Hearing)
    // When an enemy ducks behind a building or fires nearby (<65m), route via Detour NavMesh around the corner!
    // Skip sideways LKP hunts while urgentRushOutside (>22m from black circle) — sprint into the circle first!
    const bool recentEnemyLKP = ((now - br.lastEnemyAt) < 6.8f) && (Dist2D(a.pos, br.lastEnemyPos) < 5800.0f);
    const bool recentGunshot  = ((now - br.heardAt) < 4.5f) && (Dist2D(a.pos, br.heardPos) < 6200.0f) &&
                                (IsCloseAssaultRole(a) || br.inHoldZone);
    if (!urgentRushOutside && !defFanningOutPlan && !sq.order.holdForFriendlyBomb &&
        sq.order.task != SquadTask::DefDisperse && (recentEnemyLKP || recentGunshot) && sq.order.stage != Maneuver::Push) {
        const FVector huntTarget = recentEnemyLKP ? br.lastEnemyPos : br.heardPos;
        const float dHunt = Dist2D(a.pos, huntTarget);
        const bool scout = br.slotInSquad == 1 || br.slotInSquad == 2;
        const bool defHoldSlot = (sq.order.role == SquadRole::Defend) && br.hasDefSlot;
        const bool withinOrder = !sq.order.hasGoal ||
            (defHoldSlot
                ? (Dist2D(huntTarget, br.defSlotPos) < 1500.0f)
                : (Dist2D(huntTarget, sq.order.goal) < (sq.order.role == SquadRole::Defend ? 2300.0f : 4600.0f)));
        if (dHunt > 320.0f && (dHunt < 1050.0f || (scout && withinOrder && dHunt < 3200.0f))) {
            br.tacState = 3; // STATE_HUNT_LKP
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dHunt > 1800.0f);
            const float ang = std::atan2(huntTarget.Y - a.pos.Y, huntTarget.X - a.pos.X);
            const float offset = std::clamp(SlotSpread(br.slotInSquad) + sq.order.lane * 220.0f,
                                            -dHunt * 0.45f, dHunt * 0.45f);
            const HLLNav::Vec3 probe{
                huntTarget.X - std::cos(ang) * 215.0f - std::sin(ang) * offset,
                huntTarget.Y - std::sin(ang) * 215.0f + std::cos(ang) * offset,
                huntTarget.Z - a.hh
            };
            HLLNav::Vec3 navGoal{};
            if (HLLNav::ProjectToNavMesh(probe, 500.0f, 600.0f, navGoal)) {
                cmd.goal = { navGoal.X, navGoal.Y, navGoal.Z };
            } else {
                cmd.goal = { probe.X, probe.Y, feet.Z };
            }
            return cmd;
        }
    }

    if (!sq.order.hasGoal) {
        SetBotRunning(a.pawn, br, false);
        return cmd;
    }

    const FVector& goalPos = sq.order.goal;
    const float distGoal = Dist2D(a.pos, goalPos);

    // Record Squad Leader breadcrumbs
    if (br.isLeader) {
        sq.leaderPos = a.pos;
        sq.leaderYaw = GetActorYawRad(a.pawn);
        sq.leaderAlive = true;
        const bool needCrumb = (sq.trailCount == 0) ||
            Dist2D(a.pos, sq.trail[(sq.trailHead + 23) % 24].pos) >= 220.0f;
        if (needCrumb) {
            sq.trail[sq.trailHead] = { a.pos, sq.leaderYaw, now };
            sq.trailHead = (sq.trailHead + 1) % 24;
            if (sq.trailCount < 24) sq.trailCount++;
        }
    }

    // Reset urgent inner slot when recall ends so squads smoothly return to their 4-layer forward deployment
    if (sq.order.role == SquadRole::Defend && !teamDefUrgent && br.defSlotUrgent) {
        br.hasDefSlot       = false;
        br.defSlotUrgent    = false;
        br.defSlotIsCoreRim = false;
        br.defSlotProjected = false;
        br.defSlotSettled   = false;
    }

    // Unified 4-Layer Squad-Assigned Defense (BOTH Offensive Defense AND Warfare Defense!) + Per-Squad Recall:
    //   - Recalled squads (IsSquadDefRecalled == true): concentric black-circle rings (<=21.5m), anti-GR clump aware
    //   - DefCore:        members (slot>=1) strictly inside 8..20m cap circle; SL holds safe outer rim 34..52m (unless alert>=2)
    //   - DefForward:     wide 360-degree enemy-weighted perimeter fan (45..120m, sibling SLs >= 65m apart for dispersed OPs!)
    //   - DefTankScreen:  25..55m on friendly tank forward-flanks (+-34..74 deg, >=15.5m clear of barrel cone!) or own perimeter fan sector
    //   - DefCounterPush: 75..118m outward toward enemy GR / staging cluster / own perimeter fan sector
    //   - DefDisperse:    35..55m perpendicular outside live post-impact strike corridor
    if (sq.order.role == SquadRole::Defend && (g_cfg.enableDispersion || teamDefUrgent)) {
        const auto& tdDef           = g_dir.teams[a.team];
        const bool tankAnchorActive = (tdDef.defPlaybook == DefPlaybook::ArmorAnchorDefense && tdDef.hasDefTank);
        const float defTankYawRad   = tdDef.defTankYawDeg * kDegRad;
        const bool defCoreLeaderRim = (!teamDefUrgent && sq.order.task == SquadTask::DefCore &&
                                       br.isLeader && tdDef.defAlertLevel < 2);
        const bool inDefSetupNow    = (tdDef.defSetupUntil > 0.0f) && (now < tdDef.defSetupUntil) &&
                                      (tdDef.atkInDefCircle == 0);

        auto minDistToDefenders = [&](const FVector& cand) -> float {
            float bestD = 1e30f;
            for (const auto& f : actors) {
                if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                auto fit = g_bots.find(f.pawn);
                const FVector& ref = (fit != g_bots.end() && fit->second.hasDefSlot &&
                                      fit->second.defSlotSector == sq.order.sectorIndex)
                    ? fit->second.defSlotPos : f.pos;
                const float d = Dist2D(cand, ref);
                if (d < bestD) bestD = d;
            }
            return bestD;
        };

        auto minDistToSiblingDefLeaders = [&](const FVector& cand) -> float {
            float bestD = 1e30f;
            for (const auto& f : actors) {
                if (f.team != a.team || !f.isBot || f.pawn == a.pawn || f.platoonIdx == a.platoonIdx) continue;
                auto fit = g_bots.find(f.pawn);
                if (fit == g_bots.end() || !fit->second.isLeader) continue;
                auto fsq = g_dir.squads.find(SquadKey(f.team, f.platoonIdx));
                if (fsq == g_dir.squads.end() || fsq->second.order.role != SquadRole::Defend) continue;
                if (fit->second.hasDefSlot && fit->second.defSlotSector == sq.order.sectorIndex) {
                    const float d = Dist2D(cand, fit->second.defSlotPos);
                    if (d < bestD) bestD = d;
                } else if (fsq->second.order.hasTaskAnchor) {
                    const float d = Dist2D(cand, fsq->second.order.taskAnchorPos);
                    if (d < bestD) bestD = d;
                }
            }
            return bestD;
        };

        auto nearFriendlyGrOpSpace = [&](const FVector& cand, float minGrSepCm) -> bool {
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != a.team) continue;
                if (Dist2D(cand, gr.pos) < minGrSepCm) return true;
            }
            return false;
        };

        auto isTooCloseToDefender = [&](const FVector& cand, float minSepCm) -> bool {
            return minDistToDefenders(cand) < minSepCm;
        };

        // HARD anti-GR clump rule: reject any slot within 1050cm of a friendly GR (within 45m of strongpoint)
        // once >=2 friendly bots are already within 1050cm of that GR!
        auto violatesFriendlyGr = [&](const FVector& cand) -> bool {
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != a.team) continue;
                if (Dist2D(gr.pos, goalPos) > 4500.0f) continue;
                if (Dist2D(cand, gr.pos) >= 1050.0f) continue;
                int nearGr = 0;
                for (const auto& f : actors) {
                    if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                    auto fit = g_bots.find(f.pawn);
                    const FVector& ref = (fit != g_bots.end() && fit->second.hasDefSlot &&
                                          fit->second.defSlotSector == sq.order.sectorIndex)
                        ? fit->second.defSlotPos : f.pos;
                    if (Dist2D(ref, gr.pos) < 1050.0f) {
                        nearGr++;
                        if (nearGr >= 2) return true;
                    }
                }
            }
            return false;
        };

        auto repelFromFriendlyGr = [&](FVector pt, bool clampInsideCircle) -> FVector {
            for (const auto& gr : g_activeGarrisons) {
                if (gr.team != a.team || Dist2D(gr.pos, goalPos) > 4500.0f) continue;
                if (Dist2D(pt, gr.pos) >= 1050.0f) continue;
                int nearGr = 0;
                for (const auto& f : actors) {
                    if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                    auto fit = g_bots.find(f.pawn);
                    const FVector& ref = (fit != g_bots.end() && fit->second.hasDefSlot &&
                                          fit->second.defSlotSector == sq.order.sectorIndex)
                        ? fit->second.defSlotPos : f.pos;
                    if (Dist2D(ref, gr.pos) < 1050.0f) nearGr++;
                }
                if (nearGr >= 2) {
                    float rx = pt.X - gr.pos.X;
                    float ry = pt.Y - gr.pos.Y;
                    float rl = std::hypot(rx, ry);
                    if (rl < 50.0f) {
                        const float ang = static_cast<float>(std::abs(a.platoonIdx * 5 + br.slotInSquad * 3)) * 2.399963f;
                        rx = std::cos(ang); ry = std::sin(ang); rl = 1.0f;
                    }
                    FVector pushed{ gr.pos.X + (rx / rl) * 1300.0f, gr.pos.Y + (ry / rl) * 1300.0f, pt.Z };
                    if (clampInsideCircle && Dist2D(pushed, goalPos) > 2120.0f) {
                        // Push toward opposite side of strongpoint circle from the GR
                        const float gx = goalPos.X - gr.pos.X;
                        const float gy = goalPos.Y - gr.pos.Y;
                        const float gl = std::max(1.0f, std::hypot(gx, gy));
                        pushed = { goalPos.X + (gx / gl) * 1500.0f, goalPos.Y + (gy / gl) * 1500.0f, pt.Z };
                    }
                    HLLNav::Vec3 nav{};
                    if (HLLNav::ProjectToNavMesh({ pushed.X, pushed.Y, feet.Z }, 450.0f, 650.0f, nav)) {
                        pt = { nav.X, nav.Y, nav.Z };
                    } else {
                        pt = pushed;
                    }
                }
            }
            return pt;
        };

        // Invalidate stale slot on recall change, squad task switch, Core SL rim toggle, bombing box overlap, tank movement, or approach swing
        if (br.hasDefSlot && br.defSlotSector == sq.order.sectorIndex) {
            bool needRebuild = false;
            if (teamDefUrgent && (!br.defSlotUrgent || Dist2D(br.defSlotPos, goalPos) > 2150.0f)) {
                needRebuild = true;
            } else if (!teamDefUrgent && br.defSlotIsCoreRim != defCoreLeaderRim) {
                needRebuild = true;
            } else if (!teamDefUrgent && br.defSlotTask != sq.order.task) {
                needRebuild = true;
            } else if (!teamDefUrgent && br.defLayer == 0u && !defCoreLeaderRim && Dist2D(br.defSlotPos, goalPos) > 2100.0f) {
                // Keep DefCore members strictly inside 22m capture circle!
                needRebuild = true;
            } else if (!teamDefUrgent && defCoreLeaderRim &&
                       (Dist2D(br.defSlotPos, goalPos) < 3350.0f || Dist2D(br.defSlotPos, goalPos) > 5300.0f)) {
                // Keep DefCore SL cleanly on 34..52m outer rim / safe flank!
                needRebuild = true;
            } else if (!teamDefUrgent && sq.order.task == SquadTask::DefDisperse &&
                       tdDef.hasDisperseStrike && IsPointInStrikeBox(br.defSlotPos, tdDef.disperseStrike, 600.0f)) {
                needRebuild = true;
            } else if (!teamDefUrgent && sq.order.task == SquadTask::DefTankScreen && tankAnchorActive &&
                       (now - br.defSlotBuiltAt) >= 6.0f &&
                       (Dist2D(tdDef.defTankPos, br.defSlotAnchorPos) > 2500.0f ||
                        IsInTankDangerZone(br.defSlotPos, tdDef.defTankPos, defTankYawRad, 1500.0f))) {
                needRebuild = true;
            } else if (!teamDefUrgent &&
                       (sq.order.task == SquadTask::DefForward ||
                        sq.order.task == SquadTask::DefCounterPush ||
                        (sq.order.task == SquadTask::DefTankScreen && !tankAnchorActive)) &&
                       (now - br.defSlotBuiltAt) >= 14.0f) {
                const float appDot = sq.order.ax * br.defSlotAppX + sq.order.ay * br.defSlotAppY;
                if (appDot < 0.86f ||
                    (sq.order.hasTaskAnchor && Dist2D(sq.order.taskAnchorPos, br.defSlotAnchorPos) > 3000.0f)) {
                    needRebuild = true;
                }
            } else if (br.stuckSec >= 2.2f && !br.defSlotSettled) {
                needRebuild = true;
                br.defSlotSeed++;
            } else if (!br.defSlotSettled && violatesFriendlyGr(br.defSlotPos)) {
                needRebuild = true;
                br.defSlotSeed++;
            }

            if (needRebuild) {
                br.hasDefSlot       = false;
                br.defSlotUrgent    = false;
                br.defSlotIsCoreRim = false;
                br.defSlotProjected = false;
                br.defSlotSettled   = false;
            } else if (!br.defSlotProjected) {
                HLLNav::Vec3 nav{};
                if (HLLNav::ProjectToNavMesh({ br.defSlotPos.X, br.defSlotPos.Y, feet.Z }, 550.0f, 700.0f, nav)) {
                    const FVector snapped{ nav.X, nav.Y, nav.Z };
                    const float minSnapSep = teamDefUrgent ? 550.0f : 750.0f;
                    const float snapDist   = Dist2D(snapped, goalPos);
                    const bool badCoreRim  = defCoreLeaderRim && (snapDist < 3400.0f || snapDist > 5200.0f);
                    if (isTooCloseToDefender(snapped, minSnapSep) ||
                        violatesFriendlyGr(snapped) ||
                        badCoreRim ||
                        (teamDefUrgent && snapDist > 2180.0f)) {
                        br.hasDefSlot       = false;
                        br.defSlotProjected = false;
                        br.defSlotSeed++;
                    } else {
                        br.defSlotPos       = snapped;
                        br.defSlotProjected = true;
                    }
                }
            }
        }

        if (!br.hasDefSlot || br.defSlotSector != sq.order.sectorIndex) {
            const float ax = sq.order.ax, ay = sq.order.ay;
            const int hashId = std::abs(a.platoonIdx * 7 + br.slotInSquad * 3 + br.defSlotSeed * 5);
            bool picked = false;
            bool projected = false;
            FVector chosen{};

            if (teamDefUrgent) {
                // Recalled squad: enforce hard black-circle cap (<=18 defenders inside 21.5m!)
                // Excess recalled defenders automatically form a tight 25..46m outer defensive collar facing enemy approach!
                int existingCircleSlots = 0;
                for (const auto& f : actors) {
                    if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                    auto fit = g_bots.find(f.pawn);
                    if (fit != g_bots.end() && fit->second.hasDefSlot &&
                        fit->second.defSlotSector == sq.order.sectorIndex &&
                        Dist2D(fit->second.defSlotPos, goalPos) <= 2150.0f) {
                        existingCircleSlots++;
                    }
                }
                const bool overflowOuterCollar = (existingCircleSlots >= 18);
                br.defLayer = overflowOuterCollar ? 1u : 0u;
                for (int pass = 0; pass < 2 && !picked; ++pass) {
                    const float minSep = overflowOuterCollar ? ((pass == 0) ? 1050.0f : 720.0f)
                                                             : ((pass == 0) ? 850.0f  : 580.0f);
                    for (int tries = 0; tries < 16 && !picked; ++tries) {
                        const int idx = hashId + tries * 3;
                        float rad = 1900.0f;
                        float ang = sq.order.defAngle + static_cast<float>(idx) * 2.399963f;
                        if (overflowOuterCollar) {
                            // 25..46m defensive collar biased toward enemy approach hemisphere
                            const float frontYaw = std::atan2(ay, ax);
                            const float spreadIdx = static_cast<float>(idx % 24) - 11.5f;
                            ang = frontYaw + spreadIdx * 0.24f + static_cast<float>(tries) * 0.19f;
                            rad = 2500.0f + static_cast<float>((idx + tries * 2) % 7) * 350.0f; // 25..46m
                        } else {
                            const int ringSel = idx % 24;
                            if (ringSel < 15) {
                                rad = 1700.0f + static_cast<float>(ringSel % 4) * 115.0f;
                                ang = sq.order.defAngle + static_cast<float>(ringSel) * (2.0f * kPi / 15.0f) +
                                      static_cast<float>(tries) * 0.22f;
                            } else if (ringSel < 22) {
                                rad = 900.0f + static_cast<float>((ringSel - 15) % 3) * 165.0f;
                                ang = sq.order.defAngle + static_cast<float>(ringSel - 15) * (2.0f * kPi / 7.0f) +
                                      0.45f + static_cast<float>(tries) * 0.35f;
                            } else {
                                rad = static_cast<float>(tries % 3) * 140.0f;
                            }
                        }
                        const HLLNav::Vec3 raw{ goalPos.X + std::cos(ang) * rad,
                                                goalPos.Y + std::sin(ang) * rad, feet.Z };
                        HLLNav::Vec3 nav{};
                        const bool onNav = HLLNav::ProjectToNavMesh(raw, 450.0f, 650.0f, nav);
                        const FVector cand = onNav ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                        const float candD  = Dist2D(cand, goalPos);
                        if (overflowOuterCollar) {
                            if (candD < 2350.0f || candD > 4800.0f) continue;
                        } else {
                            if (candD > 2150.0f) continue;
                        }
                        if (violatesFriendlyGr(cand)) continue;
                        if (isTooCloseToDefender(cand, minSep)) continue;
                        chosen    = cand;
                        projected = onNav;
                        picked    = true;
                    }
                }
                if (!picked) {
                    const float fallbackAng = static_cast<float>(hashId) * 2.399963f;
                    const float fallbackRad = overflowOuterCollar
                        ? (2700.0f + static_cast<float>(hashId % 5) * 400.0f)
                        : (700.0f + static_cast<float>(hashId % 5) * 300.0f);
                    HLLNav::Vec3 raw{ goalPos.X + std::cos(fallbackAng) * fallbackRad,
                                      goalPos.Y + std::sin(fallbackAng) * fallbackRad, feet.Z };
                    HLLNav::Vec3 nav{};
                    projected = HLLNav::ProjectToNavMesh(raw, 450.0f, 650.0f, nav);
                    const float navD = projected ? Dist2D({ nav.X, nav.Y, nav.Z }, goalPos) : 0.0f;
                    const bool okRange = overflowOuterCollar ? (navD >= 2350.0f && navD <= 4800.0f) : (navD <= 2150.0f);
                    chosen = (projected && okRange)
                        ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    chosen = repelFromFriendlyGr(chosen, !overflowOuterCollar);
                }
                br.defSlotUrgent    = true;
                br.defSlotIsCoreRim = false;
            } else {
                // DefCore: keep members (slotInSquad 1..5) strictly inside 8..20m black cap circle,
                // while DefCore SL (br.isLeader) holds safe outer rim 34..52m (when defAlertLevel < 2)
                // so even the core defending squad can drop a nearby flank OP!
                // Excess members (slotInSquad >= 6) push out onto the perimeter fan!
                const SquadTask dTask = (!defCoreLeaderRim && sq.order.task == SquadTask::DefCore && br.slotInSquad >= 6)
                    ? SquadTask::DefForward : sq.order.task;
                br.defLayer = defCoreLeaderRim ? 1u :
                              (dTask == SquadTask::DefCore) ? 0u :
                              (dTask == SquadTask::DefForward) ? 1u :
                              (dTask == SquadTask::DefTankScreen) ? 2u :
                              (dTask == SquadTask::DefCounterPush) ? 3u : 4u;

                const float seps[3] = {
                    (!defCoreLeaderRim && dTask == SquadTask::DefCore) ? 1050.0f : ((dTask == SquadTask::DefForward || dTask == SquadTask::DefTankScreen || dTask == SquadTask::DefCounterPush) ? 1500.0f : 1420.0f),
                    (!defCoreLeaderRim && dTask == SquadTask::DefCore) ? 800.0f  : ((dTask == SquadTask::DefForward || dTask == SquadTask::DefCounterPush) ? 1250.0f : 1120.0f),
                    (!defCoreLeaderRim && dTask == SquadTask::DefCore) ? 600.0f  : ((dTask == SquadTask::DefForward) ? 1000.0f : 860.0f)
                };
                float bestFallbackSep = -1.0f;
                FVector bestFallbackPos{};
                bool bestFallbackProj = false;

                auto computeOuterPerimBase = [&]() -> FVector {
                    if (sq.order.hasTaskAnchor) return sq.order.taskAnchorPos;
                    const auto& fan = kDefPerimFan[hashId % kDefPerimFanCount];
                    const float ang = std::atan2(ay, ax) + fan.relAngleRad;
                    return { goalPos.X + std::cos(ang) * fan.radiusCm,
                             goalPos.Y + std::sin(ang) * fan.radiusCm, feet.Z };
                };

                auto clampRadialBand = [&](float x, float y, float minR, float maxR) -> FVector {
                    const float dx = x - goalPos.X;
                    const float dy = y - goalPos.Y;
                    const float r  = std::hypot(dx, dy);
                    if (r < 1.0f) {
                        const float ang = sq.order.defAngle;
                        return { goalPos.X + std::cos(ang) * minR, goalPos.Y + std::sin(ang) * minR, feet.Z };
                    }
                    const float clampedR = std::clamp(r, minR, maxR);
                    return { goalPos.X + (dx / r) * clampedR, goalPos.Y + (dy / r) * clampedR, feet.Z };
                };

                for (int pass = 0; pass < 3 && !picked; ++pass) {
                    const float minSep = seps[pass];
                    for (int tries = 0; tries < 14 && !picked; ++tries) {
                        HLLNav::Vec3 raw{ goalPos.X, goalPos.Y, feet.Z };
                        if (defCoreLeaderRim) {
                            // Safe outer rim / rear-flank (34..52m) so DefCore SL can drop a nearby flank OP
                            static constexpr float kRimAngOff[9] = { 0.0f, 0.35f, -0.35f, 0.72f, -0.72f, 1.15f, -1.15f, 1.55f, -1.55f };
                            static constexpr float kRimRad[5]    = { 4200.0f, 4600.0f, 3800.0f, 5000.0f, 3550.0f };
                            const float ang = sq.order.defAngle + kRimAngOff[(tries + br.defSlotSeed) % 9];
                            const float rad = kRimRad[(tries + pass) % 5];
                            raw.X = goalPos.X + std::cos(ang) * rad;
                            raw.Y = goalPos.Y + std::sin(ang) * rad;
                        } else if (dTask == SquadTask::DefCore) {
                            // Strictly inside 22m capture circle (8..20m) + HARD anti-GR clump rule!
                            const float ang = sq.order.defAngle + static_cast<float>(hashId + tries) * 2.399963f;
                            const float rad = 800.0f + static_cast<float>((hashId + tries * 3) % 7) * 200.0f; // 8..20m
                            raw.X = goalPos.X + std::cos(ang) * rad;
                            raw.Y = goalPos.Y + std::sin(ang) * rad;
                        } else if (dTask == SquadTask::DefForward || (dTask == SquadTask::DefTankScreen && !tankAnchorActive)) {
                            // Wide 360-degree enemy-approach-weighted perimeter fan (45..120m):
                            // SLs anchor tightly on their squad's distinct fan point (>=65m apart from sibling SLs);
                            // members fan 12..28m around the squad's sector anchor!
                            const FVector baseAnchor = computeOuterPerimBase();
                            if (br.isLeader) {
                                const float rad = (tries == 0) ? 0.0f : (350.0f + static_cast<float>((tries - 1) % 4) * 180.0f);
                                const float ang = static_cast<float>(hashId + tries * 2) * 2.399963f;
                                const FVector clamped = clampRadialBand(
                                    baseAnchor.X + std::cos(ang) * rad,
                                    baseAnchor.Y + std::sin(ang) * rad, 4600.0f, 14800.0f);
                                raw.X = clamped.X;
                                raw.Y = clamped.Y;
                            } else {
                                const float ang = static_cast<float>(hashId + tries * 3) * 2.399963f;
                                const float rad = 1200.0f + static_cast<float>((hashId + tries * 2) % 5) * 420.0f; // 12..29m
                                const FVector clamped = clampRadialBand(
                                    baseAnchor.X + std::cos(ang) * rad,
                                    baseAnchor.Y + std::sin(ang) * rad, 4600.0f, 15200.0f);
                                raw.X = clamped.X;
                                raw.Y = clamped.Y;
                            }
                        } else if (dTask == SquadTask::DefTankScreen) {
                            // Friendly defending tank forward-flanks 25..55m (+-34..74 deg off tank watch yaw), >=15.5m clear of barrel cone!
                            const float side   = (((br.slotInSquad + tries) % 2) == 0) ? 1.0f : -1.0f;
                            const float relDeg = 34.0f + static_cast<float>((hashId + tries * 3) % 9) * 5.0f; // 34..74 deg
                            const float rad    = 2500.0f + static_cast<float>((hashId + tries * 2) % 7) * 500.0f; // 25..55m
                            const float ang    = defTankYawRad + side * relDeg * kDegRad;
                            raw.X = tdDef.defTankPos.X + std::cos(ang) * rad;
                            raw.Y = tdDef.defTankPos.Y + std::sin(ang) * rad;
                        } else if (dTask == SquadTask::DefCounterPush) {
                            // 75..118m outward around taskAnchorPos (enemy GR / staging / own perimeter fan angle)
                            const FVector baseAnchor = sq.order.hasTaskAnchor
                                ? sq.order.taskAnchorPos
                                : FVector{ goalPos.X + ax * 8500.0f, goalPos.Y + ay * 8500.0f, feet.Z };
                            const float ang = static_cast<float>(hashId + tries * 2) * 2.399963f;
                            const float rad = br.isLeader
                                ? ((tries == 0) ? 0.0f : (350.0f + static_cast<float>((tries - 1) % 4) * 180.0f))
                                : (1000.0f + static_cast<float>((hashId + tries * 3) % 4) * 450.0f);
                            raw.X = baseAnchor.X + std::cos(ang) * rad;
                            raw.Y = baseAnchor.Y + std::sin(ang) * rad;
                        } else {
                            // DefDisperse: spread 10..24m around perpendicular dispersal anchor outside strike corridor
                            const FVector baseAnchor = sq.order.hasTaskAnchor ? sq.order.taskAnchorPos : a.pos;
                            const float ang = static_cast<float>(hashId + tries * 2) * 2.399963f;
                            const float rad = 1000.0f + static_cast<float>((hashId + tries) % 5) * 350.0f;
                            raw.X = baseAnchor.X + std::cos(ang) * rad;
                            raw.Y = baseAnchor.Y + std::sin(ang) * rad;
                        }

                        HLLNav::Vec3 nav{};
                        const bool onNav = HLLNav::ProjectToNavMesh(raw, 650.0f, 900.0f, nav);
                        const FVector cand = onNav ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };

                        if (violatesFriendlyGr(cand)) continue;
                        const float candGoalD = Dist2D(cand, goalPos);
                        if (defCoreLeaderRim) {
                            if (candGoalD < 3400.0f || candGoalD > 5200.0f) continue; // Strictly 34..52m outer rim!
                        } else if (dTask == SquadTask::DefCore) {
                            if (candGoalD > 2080.0f) continue; // Strictly inside 22m cap circle!
                        } else if (dTask != SquadTask::DefDisperse) {
                            if (candGoalD < 4400.0f) continue; // Keep outer layers strictly outside 44m!
                            if ((dTask == SquadTask::DefForward || (dTask == SquadTask::DefTankScreen && !tankAnchorActive)) &&
                                candGoalD > 15500.0f) continue; // Keep dual-ring perimeter fan within 45..155m!
                        }
                        if (dTask == SquadTask::DefTankScreen && tankAnchorActive &&
                            IsInTankDangerZone(cand, tdDef.defTankPos, defTankYawRad, 1550.0f)) continue;
                        if (dTask == SquadTask::DefDisperse && tdDef.hasDisperseStrike &&
                            IsPointInStrikeBox(cand, tdDef.disperseStrike, 600.0f)) continue;

                        // On pass 0, enforce OP-friendly spacing for defending Squad Leaders (>=65m from sibling SLs, >=36m from friendly GRs)
                        if (pass == 0 && br.isLeader && dTask != SquadTask::DefDisperse) {
                            if (minDistToSiblingDefLeaders(cand) < 6500.0f) continue;
                            if (nearFriendlyGrOpSpace(cand, 3600.0f)) continue;
                        }

                        const float sep = minDistToDefenders(cand);
                        if (sep > bestFallbackSep) {
                            bestFallbackSep  = sep;
                            bestFallbackPos  = cand;
                            bestFallbackProj = onNav;
                        }
                        if (sep < minSep) continue;
                        chosen    = cand;
                        projected = onNav;
                        picked    = true;
                    }
                }
                if (!picked) {
                    if (bestFallbackSep > 0.0f) {
                        chosen    = bestFallbackPos;
                        projected = bestFallbackProj;
                    } else if (defCoreLeaderRim) {
                        const float fallbackAng = sq.order.defAngle;
                        HLLNav::Vec3 raw{ goalPos.X + std::cos(fallbackAng) * 4200.0f,
                                          goalPos.Y + std::sin(fallbackAng) * 4200.0f, feet.Z };
                        HLLNav::Vec3 nav{};
                        projected = HLLNav::ProjectToNavMesh(raw, 700.0f, 900.0f, nav);
                        const float navD = projected ? Dist2D({ nav.X, nav.Y, nav.Z }, goalPos) : 0.0f;
                        chosen = (projected && navD >= 3400.0f && navD <= 5200.0f)
                            ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    } else {
                        const float fallbackAng = (dTask == SquadTask::DefCore)
                            ? (static_cast<float>(hashId) * 2.399963f) : sq.order.defAngle;
                        const float fallbackRad = (dTask == SquadTask::DefCore) ? 1400.0f : 6500.0f;
                        HLLNav::Vec3 raw{ goalPos.X + std::cos(fallbackAng) * fallbackRad,
                                          goalPos.Y + std::sin(fallbackAng) * fallbackRad, feet.Z };
                        HLLNav::Vec3 nav{};
                        projected = HLLNav::ProjectToNavMesh(raw, 700.0f, 900.0f, nav);
                        chosen = (projected && (dTask != SquadTask::DefCore || Dist2D({ nav.X, nav.Y, nav.Z }, goalPos) <= 2080.0f))
                            ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    }
                    if (dTask == SquadTask::DefTankScreen && tankAnchorActive) {
                        chosen = ClampOutsideTankDangerZone(chosen, tdDef.defTankPos, defTankYawRad,
                                                            static_cast<float>(sq.order.escortSide), 1600.0f);
                    }
                    chosen = repelFromFriendlyGr(chosen, !defCoreLeaderRim && dTask == SquadTask::DefCore);
                }
                br.defSlotUrgent    = false;
                br.defSlotIsCoreRim = defCoreLeaderRim;
            }
            br.defSlotPos       = chosen;
            br.hasDefSlot       = true;
            br.defSlotSector    = sq.order.sectorIndex;
            br.defSlotTask      = sq.order.task;
            br.defSlotBuiltAt   = now;
            br.defSlotAppX      = ax;
            br.defSlotAppY      = ay;
            br.defSlotAnchorPos = (sq.order.task == SquadTask::DefTankScreen && tankAnchorActive)
                ? tdDef.defTankPos : sq.order.taskAnchorPos;
            br.defSlotProjected = projected;
            br.defSlotSettled   = false;
        }

        const float dSlot = Dist2D(a.pos, br.defSlotPos);
        br.defSlotSettled = (dSlot < (br.defSlotSettled ? 280.0f : 210.0f));
        br.inHoldZone     = br.defSlotSettled || (distGoal <= std::max(1700.0f, g_cfg.holdRadiusCm));
        br.tacState       = (defUrgentOutside || sq.order.task == SquadTask::DefDisperse) ? 0 : 4;
        if (!br.defSlotSettled) {
            const uint8_t standPrio = defCritRecallPlan
                ? kStancePrioDefRecall
                : (((defUrgentOutside || sq.order.task == SquadTask::DefDisperse) &&
                    br.stance == 2 && br.proneEnteredAt > 0.0f &&
                    (now - br.proneEnteredAt) >= 4.1f)
                    ? kStancePrioCloseEnemy : kStancePrioMove);
            RequestStance(br, 0, standPrio);
            cmd.wantMove   = true;
            cmd.wantSprint = defUrgentOutside || (sq.order.task == SquadTask::DefDisperse) ||
                             (inDefSetupNow && br.defLayer > 0 && dSlot > 350.0f) ||
                             (br.defLayer > 0 && dSlot > 500.0f) || (dSlot > 850.0f);
            cmd.goal       = br.defSlotPos;
            return cmd;
        }
        SetBotRunning(a.pawn, br, false);
        RequestStance(br, (!teamDefUrgent && IsMachineGunOrSniperRole(a)) ? 2 : 1, kStancePrioPatrol);
        const float watchYaw = ((now - sq.lastContactAt) < 12.0f)
            ? std::atan2(sq.lastContactPos.Y - a.pos.Y, sq.lastContactPos.X - a.pos.X)
            : ((sq.order.task == SquadTask::DefTankScreen && tankAnchorActive)
                ? defTankYawRad
                : std::atan2(br.defSlotPos.Y - goalPos.Y, br.defSlotPos.X - goalPos.X));
        if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
            ApplyAlertAdsScan(a, br, sq, now, watchYaw);
        } else {
            br.desiredYaw   = watchYaw;
            br.desiredPitch = 0.0f;
        }
        cmd.lookAtGoal  = false;
        return cmd;
    }

    // Attacker Own-Team Bombing Hold: stage 18..28m outside friendly blast box until impactEndAt - 2.5s!
    if (sq.order.role == SquadRole::Attack && sq.order.holdForFriendlyBomb && sq.order.hasTaskAnchor) {
        const float spread = SlotSpread(br.slotInSquad, false);
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + spread * sq.order.cx,
                     sq.order.taskAnchorPos.Y + spread * sq.order.cy,
                     feet.Z }, 450.0f);
        const float dHold = Dist2D(a.pos, slot);
        br.tacState = 7;
        br.inHoldZone = false;
        if (dHold > 650.0f) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dHold > 1600.0f);
            cmd.goal       = slot;
        } else {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, 1, kStancePrioPatrol);
            cmd.wantMove   = false;
            cmd.lookAtGoal = false;
            const float fallbackYaw = std::atan2(goalPos.Y - a.pos.Y, goalPos.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Attacker ArmorSpearhead Escort: follow friendly tank's left/right rear-flank wings (+-105..145 deg while transiting,
    // shifting to +-55..95 deg flank assault once tank < 95m from atk.pos), ALWAYS >=15m clear of tank barrel cone!
    if (sq.order.role == SquadRole::Attack && sq.order.task == SquadTask::AtkTankEscort &&
        (a.team == 1 || a.team == 2) && g_dir.teams[a.team].hasEscortTank) {
        const auto& tdAtk = g_dir.teams[a.team];
        const float tankToAtk = Dist2D(tdAtk.escortTankPos, goalPos);
        if (tankToAtk >= 4000.0f) {
            const float tankYawRad = tdAtk.escortTankYawDeg * kDegRad;
            const float side       = (sq.order.escortSide >= 0) ? 1.0f : -1.0f;
            const float relDeg     = (tankToAtk >= 9500.0f)
                ? (105.0f + static_cast<float>(br.slotInSquad % 5) * 10.0f) // +-105..145 deg rear-flank transit
                : (55.0f  + static_cast<float>(br.slotInSquad % 5) * 10.0f); // +-55..95 deg flank assault
            const float rad        = 1800.0f + static_cast<float>((br.slotInSquad * 3) % 5) * 550.0f; // 18..40m
            const float ang        = tankYawRad + side * relDeg * kDegRad;
            FVector rawSlot{
                tdAtk.escortTankPos.X + std::cos(ang) * rad,
                tdAtk.escortTankPos.Y + std::sin(ang) * rad,
                feet.Z
            };
            rawSlot = ClampOutsideTankDangerZone(rawSlot, tdAtk.escortTankPos, tankYawRad, side, 1600.0f);
            HLLNav::Vec3 nav{};
            FVector slot = HLLNav::ProjectToNavMesh({ rawSlot.X, rawSlot.Y, feet.Z }, 450.0f, 650.0f, nav)
                ? FVector{ nav.X, nav.Y, nav.Z } : rawSlot;
            slot = ClampOutsideTankDangerZone(slot, tdAtk.escortTankPos, tankYawRad, side, 1600.0f);
            const float dEsc = Dist2D(a.pos, slot);
            br.tacState   = 0;
            br.inHoldZone = false;
            if (dEsc > 350.0f) {
                RequestStance(br, 0, kStancePrioMove);
                cmd.wantMove   = true;
                cmd.wantSprint = (dEsc > 950.0f);
                cmd.goal       = slot;
            } else {
                SetBotRunning(a.pawn, br, false);
                RequestStance(br, 1, kStancePrioPatrol);
                cmd.wantMove    = false;
                cmd.lookAtGoal  = false;
                const float fallbackYaw = WrapAngleRad(tankYawRad + side * 0.25f);
                if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                    ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
                } else {
                    br.desiredYaw   = fallbackYaw;
                    br.desiredPitch = 0.0f;
                }
            }
            return cmd;
        }
    }

    // Attacker Base-of-Fire Overwatch (AtkSuppress): 45..135m vantage delivering sustained suppression!
    if (sq.order.role == SquadRole::Attack && sq.order.task == SquadTask::AtkSuppress && sq.order.hasTaskAnchor) {
        const float spread = SlotSpread(br.slotInSquad, false);
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + spread * sq.order.cx,
                     sq.order.taskAnchorPos.Y + spread * sq.order.cy,
                     feet.Z }, 500.0f);
        const float dSup = Dist2D(a.pos, slot);
        br.tacState   = 7;
        br.inHoldZone = false;
        const bool inVantageBand = (distGoal >= 4500.0f && distGoal <= 13500.0f && dSup <= 1600.0f);
        if (dSup > 550.0f && !inVantageBand) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dSup > 1500.0f);
            cmd.goal       = slot;
        } else {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, IsMachineGunOrSniperRole(a) ? 2 : 1, kStancePrioPatrol);
            cmd.wantMove   = false;
            cmd.lookAtGoal = false;
            const FVector watchPt = ((now - sq.lastContactAt) < 12.0f) ? sq.lastContactPos : goalPos;
            const float fallbackYaw = std::atan2(watchPt.Y - a.pos.Y, watchPt.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Attacker Post-Capture Consolidation Hold (0..18s Offensive / 0..16s Warfare):
    // Clear stragglers & regroup 20..90m around td.consolidatePos facing next objective axis!
    if (sq.order.role == SquadRole::Attack && sq.order.task == SquadTask::AtkConsolidate && sq.order.hasTaskAnchor) {
        const float lat  = SlotSpread(br.slotInSquad, false);
        const float back = (br.slotInSquad == 0) ? 0.0f : (-260.0f * static_cast<float>((br.slotInSquad + 1) / 2));
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + back * sq.order.ax + lat * sq.order.cx,
                     sq.order.taskAnchorPos.Y + back * sq.order.ay + lat * sq.order.cy,
                     feet.Z }, 500.0f);
        const float dCon = Dist2D(a.pos, slot);
        br.tacState   = 4;
        br.inHoldZone = (dCon <= 650.0f);
        if (dCon > 550.0f) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dCon > 1600.0f);
            cmd.goal       = slot;
        } else {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, IsMachineGunOrSniperRole(a) ? 2 : 1, kStancePrioPatrol);
            cmd.wantMove    = false;
            cmd.lookAtGoal  = false;
            const FVector watchPt = ((now - sq.lastContactAt) < 12.0f) ? sq.lastContactPos : goalPos;
            const float fallbackYaw = std::atan2(watchPt.Y - a.pos.Y, watchPt.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Attacker MassedWave Stage A (AtkGather): gather 75..115m out on best connected lane (max 14s) before Surge!
    if (sq.order.role == SquadRole::Attack && sq.order.task == SquadTask::AtkGather &&
        sq.order.hasTaskAnchor && distGoal >= 4800.0f) {
        const float spread = SlotSpread(br.slotInSquad, false);
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + spread * sq.order.cx,
                     sq.order.taskAnchorPos.Y + spread * sq.order.cy,
                     feet.Z }, 500.0f);
        const float dGath = Dist2D(a.pos, slot);
        br.tacState   = 7;
        br.inHoldZone = false;
        if (dGath > 800.0f) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dGath > 1500.0f);
            cmd.goal       = slot;
        } else {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, 1, kStancePrioPatrol);
            cmd.wantMove    = false;
            cmd.lookAtGoal  = false;
            const float fallbackYaw = std::atan2(goalPos.Y - a.pos.Y, goalPos.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Attacker Deep Red-Zone / Flank Infiltration Squad (AtkInfiltrate):
    // Push wide around the enemy strongpoint to the red-zone flank anchor (140..180m laterally) and hold security
    // so AI Director can automatically establish a Red-Zone Flank GR there!
    if (sq.order.role == SquadRole::Attack && sq.order.task == SquadTask::AtkInfiltrate && sq.order.hasTaskAnchor) {
        const float lat  = SlotSpread(br.slotInSquad, false) * 0.95f;
        const float back = (br.slotInSquad == 0) ? 0.0f : (-260.0f * static_cast<float>((br.slotInSquad + 1) / 2));
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + back * sq.order.ax + lat * sq.order.cx,
                     sq.order.taskAnchorPos.Y + back * sq.order.ay + lat * sq.order.cy,
                     feet.Z }, 700.0f);
        const float dInf = Dist2D(a.pos, slot);
        br.tacState   = 6; // Swing / Infiltrate
        br.inHoldZone = false;
        if (dInf > 750.0f) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dInf > 1800.0f);
            cmd.goal       = slot;
        } else {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, 1, kStancePrioPatrol);
            cmd.wantMove   = false;
            cmd.lookAtGoal = false;
            const float fallbackYaw = std::atan2(goalPos.Y - a.pos.Y, goalPos.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Attacker MultiAxisPincer Enemy GR-Hunt Squad: route directly toward detected enemy GR near atk.pos!
    if (isPincerGrHunt && Dist2D(a.pos, sq.order.taskAnchorPos) > 480.0f) {
        const float spread = SlotSpread(br.slotInSquad, false) * 0.6f;
        const FVector slot = ProjectOrderPoint(
            FVector{ sq.order.taskAnchorPos.X + spread * sq.order.cx,
                     sq.order.taskAnchorPos.Y + spread * sq.order.cy,
                     feet.Z }, 500.0f);
        br.tacState   = 2;
        br.inHoldZone = false;
        RequestStance(br, 0, kStancePrioMove);
        cmd.wantMove   = true;
        cmd.wantSprint = (Dist2D(a.pos, slot) > 1200.0f);
        cmd.goal       = slot;
        return cmd;
    }

    // Strongpoint CQB Zone (17.0m radius inside black circle; 21.5m for Assault Charge attackers entering concentric slots!)
    const float cqbZoneRad = atkCharging ? 2150.0f : std::max(1700.0f, g_cfg.holdRadiusCm);
    if (!br.inHoldZone && distGoal <= cqbZoneRad) {
        br.inHoldZone = true;
        br.patrolWaitUntil = now + 0.25f + Rand01() * 0.30f;
        br.patrolPoint = a.pos;
    } else if (br.inHoldZone && distGoal > cqbZoneRad + 400.0f) {
        br.inHoldZone = false;
    }

    // Attacker Assault Charge concentric black-circle slot allocator (strictly INSIDE <=21.5m!):
    //   - Within 22..75m: converge from all lanes straight onto well-spaced NavMesh-projected inner slots at full sprint!
    //   - Beyond 75m: fall through to 3-lane ApproachGoal at full sprint (zero rear suppression stops!)
    if (atkCharging && !br.inHoldZone) {
        if (br.hasAtkChargeSlot && br.atkChargeSlotSector == sq.order.sectorIndex) {
            if (br.stuckSec >= 2.2f) {
                br.hasAtkChargeSlot       = false;
                br.atkChargeSlotProjected = false;
                br.atkChargeSlotSeed++;
            } else if (!br.atkChargeSlotProjected) {
                HLLNav::Vec3 nav{};
                if (HLLNav::ProjectToNavMesh({ br.atkChargeSlotPos.X, br.atkChargeSlotPos.Y, feet.Z }, 450.0f, 650.0f, nav)) {
                    const FVector snapped{ nav.X, nav.Y, nav.Z };
                    if (Dist2D(snapped, goalPos) <= 2150.0f) {
                        br.atkChargeSlotPos       = snapped;
                        br.atkChargeSlotProjected = true;
                    } else {
                        br.hasAtkChargeSlot = false;
                        br.atkChargeSlotSeed++;
                    }
                }
            }
        }
        if (!br.hasAtkChargeSlot || br.atkChargeSlotSector != sq.order.sectorIndex) {
            auto isTooCloseToCharger = [&](const FVector& cand, float minSepCm) -> bool {
                for (const auto& f : actors) {
                    if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                    auto fit = g_bots.find(f.pawn);
                    const FVector& ref = (fit != g_bots.end() && fit->second.hasAtkChargeSlot &&
                                          fit->second.atkChargeSlotSector == sq.order.sectorIndex)
                        ? fit->second.atkChargeSlotPos : f.pos;
                    if (Dist2D(cand, ref) < minSepCm) return true;
                }
                return false;
            };
            const float approachAng = std::atan2(-sq.order.ay, -sq.order.ax);
            const int hashId = std::abs(a.platoonIdx * 7 + br.slotInSquad * 3 + br.atkChargeSlotSeed * 5);
            // Count how many charging attackers already claimed slots inside 21.5m; overflow wraps 22..29m assault collar!
            int innerChargeCount = 0;
            for (const auto& f : actors) {
                if (f.team != a.team || !f.isBot || f.pawn == a.pawn) continue;
                auto fit = g_bots.find(f.pawn);
                if (fit != g_bots.end() && fit->second.hasAtkChargeSlot &&
                    fit->second.atkChargeSlotSector == sq.order.sectorIndex &&
                    Dist2D(fit->second.atkChargeSlotPos, goalPos) <= 2150.0f) {
                    innerChargeCount++;
                }
            }
            const bool outerAssltRing = (innerChargeCount >= 18);
            const float maxAllowedR   = outerAssltRing ? 2950.0f : 2150.0f;
            bool picked = false, projected = false;
            FVector chosen{};
            for (int pass = 0; pass < 2 && !picked; ++pass) {
                const float minSep = (pass == 0) ? 750.0f : 520.0f;
                for (int tries = 0; tries < 16 && !picked; ++tries) {
                    const int idx = hashId + tries * 3;
                    const int ringSel = idx % 32;
                    float rad = 1800.0f;
                    float ang = approachAng + static_cast<float>(idx) * 2.399963f;
                    if (outerAssltRing) {
                        rad = 2200.0f + static_cast<float>(ringSel % 5) * 175.0f; // 22..29m outer assault ring
                        ang = approachAng + static_cast<float>(ringSel) * (2.0f * kPi / 32.0f) +
                              static_cast<float>(tries) * 0.21f;
                    } else if (ringSel < 20) {
                        // Outer-inside ring: 15.5..20.5m strictly inside black circle (20 slots)
                        rad = 1550.0f + static_cast<float>(ringSel % 5) * 125.0f;
                        ang = approachAng + static_cast<float>(ringSel) * (2.0f * kPi / 20.0f) +
                              static_cast<float>(tries) * 0.23f;
                    } else if (ringSel < 29) {
                        // Mid-inside ring: 8.0..13.0m (9 slots)
                        rad = 800.0f + static_cast<float>((ringSel - 20) % 4) * 160.0f;
                        ang = approachAng + static_cast<float>(ringSel - 20) * (2.0f * kPi / 9.0f) +
                              0.40f + static_cast<float>(tries) * 0.35f;
                    } else {
                        // Center core: 0..4.0m (3 slots)
                        rad = static_cast<float>(tries % 3) * 160.0f;
                    }
                    const HLLNav::Vec3 raw{ goalPos.X + std::cos(ang) * rad,
                                            goalPos.Y + std::sin(ang) * rad, feet.Z };
                    HLLNav::Vec3 nav{};
                    const bool onNav = HLLNav::ProjectToNavMesh(raw, 450.0f, 650.0f, nav);
                    const FVector cand = onNav ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    if (Dist2D(cand, goalPos) > maxAllowedR) continue;
                    if (isTooCloseToCharger(cand, minSep)) continue;
                    chosen = cand;
                    projected = onNav;
                    picked = true;
                }
            }
            if (!picked) {
                const float fallbackAng = approachAng + static_cast<float>(hashId) * 2.399963f;
                const float fallbackRad = outerAssltRing
                    ? (2300.0f + static_cast<float>(hashId % 4) * 150.0f)
                    : (650.0f + static_cast<float>(hashId % 5) * 280.0f);
                HLLNav::Vec3 raw{ goalPos.X + std::cos(fallbackAng) * fallbackRad,
                                  goalPos.Y + std::sin(fallbackAng) * fallbackRad, feet.Z };
                HLLNav::Vec3 nav{};
                projected = HLLNav::ProjectToNavMesh(raw, 450.0f, 650.0f, nav);
                chosen = (projected && Dist2D({ nav.X, nav.Y, nav.Z }, goalPos) <= maxAllowedR)
                    ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
            }
            br.atkChargeSlotPos       = chosen;
            br.hasAtkChargeSlot       = true;
            br.atkChargeSlotSector    = sq.order.sectorIndex;
            br.atkChargeSlotProjected = projected;
        }
        if (distGoal <= 7500.0f) {
            br.tacState = 8; // Push/Assault Charge straight into black circle!
            const uint8_t standPrio = (br.stance == 2 && br.proneEnteredAt > 0.0f &&
                                       (now - br.proneEnteredAt) >= 4.1f)
                ? kStancePrioCloseEnemy : kStancePrioMove;
            RequestStance(br, 0, standPrio);
            cmd.wantMove   = true;
            cmd.wantSprint = true;
            cmd.goal       = br.atkChargeSlotPos;
            return cmd;
        }
    }

    // STATE 4: Clear & Sweep Strongpoint on Verified Walkable dtNavMesh Polygons!
    if (br.inHoldZone) {
        br.tacState = 4;
        const bool hotZone = (sq.order.role == SquadRole::Attack) ||
                             ((now - sq.lastContactAt) < 14.0f) ||
                             ((now - br.lastEnemyAt) < 12.0f);

        // Defenders inside Strongpoint spread to individual 10..22m perimeter cover slots (>=6m apart, 1 bot/slot)!
        if (g_cfg.enableDispersion && sq.order.role == SquadRole::Defend) {
            if (!br.hasDefSlot || br.defSlotSector != sq.order.sectorIndex) {
                const float baseAng = sq.order.defAngle + (static_cast<float>(br.slotInSquad) - 2.5f) * 0.42f;
                bool picked = false;
                for (int tries = 0; tries < 6 && !picked; ++tries) {
                    const float ang = baseAng + static_cast<float>(tries) * 0.48f * ((tries % 2) ? 1.0f : -1.0f);
                    const float rad = 1050.0f + static_cast<float>((br.slotInSquad * 3 + tries) % 5) * 270.0f; // 10.5..21.3m
                    HLLNav::Vec3 raw{ goalPos.X + std::cos(ang) * rad, goalPos.Y + std::sin(ang) * rad, feet.Z };
                    HLLNav::Vec3 nav{};
                    FVector cand = HLLNav::ProjectToNavMesh(raw, 420.0f, 600.0f, nav)
                        ? FVector{ nav.X, nav.Y, nav.Z } : FVector{ raw.X, raw.Y, raw.Z };
                    bool crowded = false;
                    for (const auto& f : actors) {
                        if (f.team == a.team && f.pawn != a.pawn) {
                            auto fit = g_bots.find(f.pawn);
                            const FVector& ref = (fit != g_bots.end() && fit->second.hasDefSlot &&
                                                  fit->second.defSlotSector == sq.order.sectorIndex)
                                ? fit->second.defSlotPos : f.pos;
                            if (Dist2D(cand, ref) < 600.0f) { crowded = true; break; }
                        }
                    }
                    if (!crowded) {
                        br.defSlotPos = cand;
                        br.hasDefSlot = true;
                        br.defSlotSector = sq.order.sectorIndex;
                        picked = true;
                    }
                }
                if (!picked) {
                    br.defSlotPos = { goalPos.X + std::cos(baseAng) * 1450.0f,
                                      goalPos.Y + std::sin(baseAng) * 1450.0f, feet.Z };
                    br.hasDefSlot = true;
                    br.defSlotSector = sq.order.sectorIndex;
                }
            }
            const float dSlot = Dist2D(a.pos, br.defSlotPos);
            if (dSlot > 180.0f) {
                RequestStance(br, 0, kStancePrioMove);
                cmd.wantMove = true;
                cmd.wantSprint = (dSlot > 1100.0f);
                cmd.goal = br.defSlotPos;
                return cmd;
            }
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, IsMachineGunOrSniperRole(a) ? 2 : 1, kStancePrioPatrol);
            const float watchYaw = ((now - sq.lastContactAt) < 12.0f)
                ? std::atan2(sq.lastContactPos.Y - a.pos.Y, sq.lastContactPos.X - a.pos.X)
                : std::atan2(br.defSlotPos.Y - goalPos.Y, br.defSlotPos.X - goalPos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, watchYaw);
            } else {
                br.desiredYaw   = watchYaw;
                br.desiredPitch = 0.0f;
            }
            cmd.lookAtGoal = false;
            return cmd;
        }
        if (now < br.patrolWaitUntil) {
            SetBotRunning(a.pawn, br, false);
            RequestStance(br, hotZone ? 0 : (IsMachineGunOrSniperRole(a) ? 2 : 1), kStancePrioPatrol);
            const float watchYaw = ((now - sq.lastContactAt) < 12.0f)
                ? std::atan2(sq.lastContactPos.Y - a.pos.Y, sq.lastContactPos.X - a.pos.X)
                : (std::atan2(sq.order.ay, sq.order.ax) + (br.slotInSquad - 2) * 0.42f);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, watchYaw);
            } else {
                br.desiredYaw   = watchYaw;
                br.desiredPitch = 0.0f;
            }
            cmd.lookAtGoal = false;
            return cmd;
        }
        if (Dist2D(a.pos, br.patrolPoint) < 165.0f || now >= br.patrolExpireAt) {
            const HLLNav::Vec3 sweepCenter = ((now - sq.lastContactAt) < 10.0f &&
                                              Dist2D(sq.lastContactPos, goalPos) < cqbZoneRad + 1000.0f)
                ? HLLNav::Vec3{ sq.lastContactPos.X, sq.lastContactPos.Y, feet.Z }
                : HLLNav::Vec3{ goalPos.X, goalPos.Y, feet.Z };

            HLLNav::Vec3 samples[4]{};
            const int got = HLLNav::SampleTacticalPoints(sweepCenter, 350.0f, cqbZoneRad, g_rngState, samples, 4);
            if (got > 0) {
                const auto& pick = samples[(br.patrolLeg + br.slotInSquad) % got];
                br.patrolPoint = { pick.X, pick.Y, pick.Z };
            } else {
                const float ang = std::atan2(sq.order.ay, sq.order.ax) + br.slotInSquad * 1.05f +
                                  static_cast<float>(br.patrolLeg) * 2.39996f;
                const float rad = cqbZoneRad * (0.35f + 0.15f * static_cast<float>((br.patrolLeg + br.slotInSquad) % 4));
                br.patrolPoint = { goalPos.X + std::cos(ang) * rad, goalPos.Y + std::sin(ang) * rad, feet.Z };
            }
            br.patrolExpireAt  = now + (hotZone ? 5.0f : 7.5f);
            br.patrolWaitUntil = now + (hotZone ? (0.25f + Rand01() * 0.35f) : (0.9f + Rand01() * 1.0f));
            br.patrolLeg++;
            SetBotRunning(a.pawn, br, false);
            return cmd;
        }
        RequestStance(br, 0, kStancePrioMove);
        cmd.wantMove   = true;
        cmd.wantSprint = hotZone && (Dist2D(a.pos, br.patrolPoint) > 620.0f);
        cmd.goal       = br.patrolPoint;
        return cmd;
    }

    // STATE 0: Tactical Squad Advance via Recast/DetourCrowd
    br.tacState = (sq.order.stage == Maneuver::Push || atkCharging) ? 8 : 0;
    const uint8_t advStandPrio = (atkChargingOutside && br.stance == 2 && br.proneEnteredAt > 0.0f &&
                                  (now - br.proneEnteredAt) >= 4.1f)
        ? kStancePrioCloseEnemy : kStancePrioMove;
    RequestStance(br, 0, advStandPrio);

    // Followers follow moving Squad Leader, BUT if Leader is stalled (<1.1m in 1.4s) or fighting/blocked,
    // followers NEVER freeze behind the leader — they detach and flank directly toward the objective!
    if (!br.isLeader && sq.leaderAlive && !sq.leaderStalled && distGoal > 4400.0f &&
        now - sq.lastContactAt > 3.0f && Dist2D(a.pos, sq.leaderPos) < 4800.0f) {
        const float side = (br.slotInSquad % 2 == 1) ? 1.0f : -1.0f;
        const int   rank = (br.slotInSquad + 1) / 2;
        const float lat  = 640.0f + static_cast<float>(rank - 1) * 340.0f; // 6.4m..13.2m wedge dispersion
        const float back = 360.0f * static_cast<float>(rank);
        const float hy = sq.order.role == SquadRole::Attack ? std::atan2(sq.order.ay, sq.order.ax) : sq.leaderYaw;
        // Project slot slightly forward along march direction while far from objective so followers never pause mid-field!
        const float leadPush = (distGoal > cqbZoneRad + 500.0f) ? 380.0f : 0.0f;
        const HLLNav::Vec3 leaderFeet{ sq.leaderPos.X, sq.leaderPos.Y, sq.leaderPos.Z - a.hh };
        HLLNav::Vec3 rawSlot{
            sq.leaderPos.X + std::cos(hy) * (leadPush - back) - std::sin(hy) * side * lat,
            sq.leaderPos.Y + std::sin(hy) * (leadPush - back) + std::cos(hy) * side * lat,
            sq.leaderPos.Z - a.hh
        };
        // Ensure formation slot is NOT placed across a wall/hedgerow from the Squad Leader!
        float hitFrac = 1.0f;
        if (HLLNav::NavMeshRaycast(leaderFeet, rawSlot, hitFrac) && hitFrac < 0.92f) {
            const float safeT = std::max(0.15f, hitFrac * 0.75f);
            rawSlot.X = leaderFeet.X + (rawSlot.X - leaderFeet.X) * safeT;
            rawSlot.Y = leaderFeet.Y + (rawSlot.Y - leaderFeet.Y) * safeT;
        }
        HLLNav::Vec3 navSlot{};
        if (HLLNav::ProjectToNavMesh(rawSlot, 420.0f, 500.0f, navSlot)) {
            cmd.goal = { navSlot.X, navSlot.Y, navSlot.Z };
        } else {
            cmd.goal = { rawSlot.X, rawSlot.Y, rawSlot.Z };
        }
        const float dSlot = Dist2D(a.pos, cmd.goal);
        const float ahead = (cmd.goal.X - a.pos.X) * std::cos(hy) + (cmd.goal.Y - a.pos.Y) * std::sin(hy);
        if (dSlot >= 350.0f && ahead > 50.0f) {
            cmd.wantMove   = true;
            cmd.wantSprint = (dSlot > 250.0f) || (Dist2D(a.pos, sq.leaderPos) > 680.0f);
            return cmd;
        }
    }

    // Echelon / Reserve staging: hold 80-130m behind the assault axis when >=5 squads and not urgent/charging.
    if (sq.order.hasGoal && sq.order.role == SquadRole::Attack && sq.order.isReserve &&
        !urgentRushOutside && !atkCharging && distGoal > 6000.0f) {
        const float spread = SlotSpread(br.slotInSquad, false);
        const FVector slot{ sq.order.reservePos.X + spread * sq.order.cx,
                            sq.order.reservePos.Y + spread * sq.order.cy,
                            sq.order.reservePos.Z };
        const float dRes = Dist2D(a.pos, slot);
        br.tacState = 7; // Overwatch / Echelon reserve
        cmd.goal = slot;
        if (dRes > 900.0f) {
            RequestStance(br, 0, kStancePrioMove);
            cmd.wantMove   = true;
            cmd.wantSprint = (dRes > 2200.0f);
        } else {
            RequestStance(br, (br.slotInSquad % 2 == 0) ? 1 : 0, kStancePrioPatrol);
            cmd.wantMove   = false;
            cmd.lookAtGoal = false;
            const float fallbackYaw = std::atan2(goalPos.Y - a.pos.Y, goalPos.X - a.pos.X);
            if (IsBotInCombatZone(a, br, sq, now) && !IsBotWeaponReloading(a, br)) {
                ApplyAlertAdsScan(a, br, sq, now, fallbackYaw);
            } else {
                br.desiredYaw   = fallbackYaw;
                br.desiredPitch = 0.0f;
            }
        }
        return cmd;
    }

    // Keep approach lanes independent of temporary crowd repulsion. A 38 m
    // repulsion vector could push leaders past the edge of the capture zone.
    const bool inFight = (now - sq.lastContactAt) < 6.0f || (now - br.lastEnemyAt) < 6.0f;
    FVector target = ApproachGoal(sq.order, a.pos, br.slotInSquad, feet.Z, inFight, a.platoonIdx);
    if (sq.order.role == SquadRole::Defend) {
        const float angle = sq.order.defAngle + (static_cast<float>(br.slotInSquad) - 2.5f) * 0.42f;
        const float rad = 1150.0f + static_cast<float>(br.slotInSquad % 3) * 350.0f;
        target = { goalPos.X + std::cos(angle) * rad, goalPos.Y + std::sin(angle) * rad, feet.Z };
    }
    cmd.wantMove   = true;
    cmd.wantSprint = (distGoal > 1800.0f);
    cmd.goal       = target;
    return cmd;
}

void ResetBotLocoFsm(BotRuntime& br) {
    br.locoState         = LocoState::NavFollow;
    br.locoStateSince    = 0.0f;
    br.locoStateUntil    = 0.0f;
    br.hasLocoSavedGoal  = false;
    br.partialEndSec     = 0.0f;
    br.vaultAligning     = false;
    br.vaultFromOffMesh  = false;
    br.vaultDeepLink     = false;
    br.hasVaultNormal    = false;
    br.vaultStandRetryAt = 0.0f;
}

bool FindClosestFriendlySpawnLocation(void* world, void* gameState, const LivingActor& a, const FVector& goalPos, FVector& outSpawnLoc) {
    if (!IsValidUObject(gameState)) return false;
    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    void* const* spData = *reinterpret_cast<void* const* const*>(gs + 0x410); // AShooterGameState::RegisteredSpawns
    const int32_t spNum = *reinterpret_cast<const int32_t*>(gs + 0x418);
    if (!spData || spNum <= 0 || spNum > 4096) return false;

    float bestGoalDist = 1e30f;
    bool  found = false;
    for (int32_t i = 0; i < spNum; ++i) {
        void* sp = spData[i];
        if (!IsValidUObject(sp)) continue;
        const auto* sb = reinterpret_cast<const uint8_t*>(sp);
        if (*(sb + 0x2A8) != a.team) continue; // AHLLSpawnPoint::m_OwningTeam (+0x2A8)
        FVector spPos{};
        if (!GetActorLocation(sp, spPos)) continue;
        // Ground-snap spawn actor Z (HQ/spawn markers on El Alamein can sit >25m above desert floor!)
        if (IsValidUObject(world)) {
            float gz = 0.0f, nz = 0.0f;
            if (!GroundHeightAt(world, a.pawn, spPos.X, spPos.Y, spPos.Z + 1500.0f, 9000.0f, gz, nz) || nz < 0.72f) {
                // Try a 2.5m offset in case the spawn marker sits on top of a tent/radio table
                if (!GroundHeightAt(world, a.pawn, spPos.X + 250.0f, spPos.Y, spPos.Z + 1500.0f, 9000.0f, gz, nz) || nz < 0.72f) {
                    continue;
                }
            }
            spPos.Z = gz;
        }
        // Prefer a spawn point at least 9m away from the trap spot where the bot got stuck
        const float fromBot = Dist2D(spPos, a.pos);
        const float toGoal  = Dist2D(spPos, goalPos) + ((fromBot < 900.0f) ? 3500.0f : 0.0f);
        if (toGoal < bestGoalDist) {
            bestGoalDist = toGoal;
            outSpawnLoc  = spPos;
            found        = true;
        }
    }
    return found;
}

bool HitInfantry(const FHitResult_UE425& hit) {
    if (!g_fnCharClass || !g_fnWeakObjGet || !hit.ActorWeak) return false;
    void* actor = g_fnWeakObjGet(&hit.ActorWeak);
    return actor && IsA(actor, g_fnCharClass());
}

// Short slope-aware forward ledge/wall probe used by State 0 (NavFollow).
// Strictly ignores walkable slopes (ImpactNormal.Z >= 0.70f, matching UE4 44.7 deg) and living infantry!
enum class ForwardProbeKind : uint8_t {
    Clear          = 0,
    ClimbableLedge = 1, // vertical/steep face (nz < 0.70) with flat walkable top (nz >= 0.72) at +45..155cm
    DeepClimbLedge = 2, // deep Kursk trench lip (155..195cm) -> handled by TryDeepTrenchClimbFallback!
    BlockingWall   = 3, // tall/sheer vertical barrier (nz < 0.70) not directly climbable
};

struct ForwardProbeResult {
    ForwardProbeKind kind = ForwardProbeKind::Clear;
    FHitResult_UE425 hit{};
    FVector          topLanding{};
    bool             hasTopLanding = false;
};

ForwardProbeResult ProbeSlopeAwareForwardLedge(void* world, const LivingActor& a, float feetZ,
                                               float dirX, float dirY, int& traceBudget) {
    ForwardProbeResult out{};
    if (traceBudget < 2) return out;

    FHitResult_UE425 hit{};
    bool gotWall = false;

    // Ray 1: knee-height (48cm) short check (135cm) — hits vertical fences & steep 45-90 deg trench walls (nz < 0.70)!
    traceBudget--;
    const FVector p0{ a.pos.X, a.pos.Y, feetZ + 48.0f };
    const FVector p1{ a.pos.X + dirX * 135.0f, a.pos.Y + dirY * 135.0f, feetZ + 48.0f };
    if (LineTrace(world, p0, p1, 2 /*ECC_Pawn*/, a.pawn, a.weapon, hit) &&
        (hit.Flags & 1u) != 0 && !HitInfantry(hit) && hit.ImpactNormal.Z < 0.70f) {
        gotWall = true;
    }

    // Ray 2 (if Ray 1 hit walkable slope or air): slope-parallel waist check for fences/walls/trench lips on slopes!
    if (!gotWall && traceBudget >= 2) {
        float gz120 = feetZ, nz120 = 0.0f;
        traceBudget--;
        const bool ok120 = GroundHeightAt(world, a.pawn, a.pos.X + dirX * 120.0f, a.pos.Y + dirY * 120.0f,
                                          feetZ + 240.0f, 480.0f, gz120, nz120);
        const float slopeEndZ = (ok120 && nz120 >= 0.72f)
            ? std::clamp(gz120, feetZ - 120.0f, feetZ + 115.0f)
            : feetZ;
        traceBudget--;
        FHitResult_UE425 hit2{};
        if (LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 72.0f },
                      { a.pos.X + dirX * 135.0f, a.pos.Y + dirY * 135.0f, slopeEndZ + 72.0f },
                      2 /*ECC_Pawn*/, a.pawn, a.weapon, hit2) &&
            (hit2.Flags & 1u) != 0 && !HitInfantry(hit2) && hit2.ImpactNormal.Z < 0.70f) {
            hit = hit2;
            gotWall = true;
        }
    }

    if (!gotWall) return out;
    out.hit = hit;

    // Sample top landing perpendicular into the wall (-hit.ImpactNormal * 55cm, fallback dir * 55cm)
    // so oblique approaches to a Kursk trench wall still find the flat rim!
    if (traceBudget >= 1) {
        traceBudget--;
        float inX = dirX, inY = dirY;
        const float nLen = std::hypot(hit.ImpactNormal.X, hit.ImpactNormal.Y);
        if (nLen > 0.35f) {
            inX = -hit.ImpactNormal.X / nLen;
            inY = -hit.ImpactNormal.Y / nLen;
        }
        float topZ = 0.0f, topNz = 0.0f;
        const float topX = hit.ImpactPoint.X + inX * 62.0f;
        const float topY = hit.ImpactPoint.Y + inY * 62.0f;
        const bool topOk = GroundHeightAt(world, a.pawn, topX, topY, feetZ + 225.0f, 250.0f, topZ, topNz);
        const float ledgeH = topZ - feetZ;
        if (topOk && topNz >= 0.72f && ledgeH >= 44.0f && ledgeH <= 195.0f) {
            out.topLanding    = { topX, topY, topZ };
            out.hasTopLanding = true;
            out.kind = (ledgeH <= 155.0f) ? ForwardProbeKind::ClimbableLedge : ForwardProbeKind::DeepClimbLedge;
            return out;
        }
    }

    out.kind = ForwardProbeKind::BlockingWall;
    return out;
}

// Verified climb-out helper for deep Kursk trenches (155..195cm) or steep earth lips rejected by UVaultingComponent.
// Strictly verifies walkable top rim (nz >= 0.72, dz in [40, 198]cm), standing headroom (185cm), and open crest!
bool TryDeepTrenchClimbFallback(void* world, const LivingActor& a, BotRuntime& br,
                                const FVector& targetHint, float now, int& traceBudget) {
    if (!world || !g_fnSetActorLoc || now < br.nextVaultAt || traceBudget < 3) return false;
    if (a.stance == 2 || br.stance == 2) return false;
    const float feetZ = a.pos.Z - a.hh;

    float topZ = 0.0f, topNz = 0.0f;
    traceBudget--;
    if (!GroundHeightAt(world, a.pawn, targetHint.X, targetHint.Y, feetZ + 240.0f, 340.0f, topZ, topNz)) {
        return false;
    }
    const float dz = topZ - feetZ;
    if (topNz < 0.72f || dz < 40.0f || dz > 198.0f) return false;

    // Verify clear standing headroom on top landing + clear arc over the trench lip
    FHitResult_UE425 hHead{}, hArc{};
    traceBudget -= 2;
    if (LineTrace(world, { targetHint.X, targetHint.Y, topZ + 18.0f },
                  { targetHint.X, targetHint.Y, topZ + a.hh * 2.0f + 12.0f },
                  0 /*ECC_WorldStatic*/, a.pawn, nullptr, hHead) && (hHead.Flags & 1u) != 0) {
        return false;
    }
    const float arcZ = topZ + 45.0f;
    if (LineTrace(world, { a.pos.X, a.pos.Y, arcZ }, { targetHint.X, targetHint.Y, arcZ },
                  0 /*ECC_WorldStatic*/, a.pawn, nullptr, hArc) && (hArc.Flags & 1u) != 0) {
        return false;
    }

    if (br.stance > 0) CommitBotStanceNow(a.pawn, br, 0, now);
    const FVector landPos{ targetHint.X, targetHint.Y, topZ + a.hh + 6.0f };
    FHitResult_UE425 dummy{};
    if (!g_fnSetActorLoc(a.pawn, &landPos, false, &dummy, true)) return false;

    br.progressAnchorPos = landPos;
    br.hasProgressAnchor = true;
    br.netAnchorPos      = landPos;
    br.netAnchorAt       = now;
    br.stuckSec          = 0.0f;
    br.offMeshFailCount  = 0;
    br.nextVaultAt       = now + 2.20f;
    br.locoState         = LocoState::NavFollow;
    if (br.crowdIdx >= 0) {
        HLLNav::SyncAgentTransform(br.crowdIdx, { landPos.X, landPos.Y, topZ }, { 0.0f, 0.0f, 0.0f }, 360.0f);
    }
    g_stats.fallbackClimbs++;
    return true;
}

// Layer 2 Slope-Aware Corridor Scanner (replaces legacy flat-ray FindOpenBypassCorridor + FenceExit + Stage 1/2):
//   * Tests 0 deg straight toward goal FIRST, then +-25, +-55, +-90, +-125 deg.
//   * First samples GroundHeightAt at 2.0m & 4.2m along each ray to verify walkable slope (nz >= 0.72, <= tan(43 deg)).
//   * Casts knee (+50cm) & chest (+118cm) rays PARALLEL to the real ground slope, ignoring ImpactNormal.Z >= 0.62f!
//   * Scores open uphill paths toward the objective highest so bots walk straight up 20-40 deg desert slopes!
struct SlopeCorridorResult {
    bool    found        = false;
    float   yaw          = 0.0f;
    FVector waypoint{};
    bool    hitWallFwd   = false;
    FVector fwdWallPt{};
    float   fwdWallNormZ = 1.0f;
};

SlopeCorridorResult ScanSlopeAwareCorridor(void* world, const LivingActor& a,
                                           const FVector& goal, float preferredSide,
                                           bool hasBlockedYaw, float blockedYaw,
                                           bool allowReverse, int& traceBudget) {
    SlopeCorridorResult res{};
    const float feetZ     = a.pos.Z - a.hh;
    const float toGoalX   = goal.X - a.pos.X;
    const float toGoalY   = goal.Y - a.pos.Y;
    const float toGoalLen = std::max(1.0f, std::hypot(toGoalX, toGoalY));
    const float gx        = toGoalX / toGoalLen;
    const float gy        = toGoalY / toGoalLen;
    const float goalYaw   = std::atan2(gy, gx);

    constexpr float kMaxSlopeTan = 0.932515f; // tan(43 deg), safely inside UE4 44.7 deg WalkableFloorAngle
    static constexpr float kAnglesDeg[9] = {
          0.0f,
         25.0f,  -25.0f,
         55.0f,  -55.0f,
         90.0f,  -90.0f,
        125.0f, -125.0f
    };
    const int maxCands = allowReverse ? 9 : 7;

    float bestScore    = -1e30f;
    float bestAng      = WrapAngleRad(goalYaw + 0.95f * preferredSide);
    float bestClear    = 180.0f;
    float bestProbeLen = 200.0f;
    float bestEndGz    = feetZ;

    for (int i = 0; i < maxCands; ++i) {
        if (traceBudget < 4) break;
        const float offRad = (kAnglesDeg[i] * kDegRad) * ((i == 0) ? 1.0f : preferredSide);
        const float ang    = WrapAngleRad(goalYaw + offRad);
        const float dx     = std::cos(ang);
        const float dy     = std::sin(ang);

        // 1. Sample GroundHeightAt at 1.0m (catches 1.3-1.8m Kursk trenches before jumping over them!), 2.0m, and 4.2m
        float gzMid = feetZ, nzMid = 0.0f;
        traceBudget--;
        const bool okMid = GroundHeightAt(world, a.pawn, a.pos.X + dx * 100.0f, a.pos.Y + dy * 100.0f,
                                          feetZ + 220.0f, 520.0f, gzMid, nzMid);
        const float dzMid = gzMid - feetZ;
        const bool midWalkable = okMid && nzMid >= 0.72f && dzMid <= 100.0f * kMaxSlopeTan && dzMid >= -160.0f;

        float gz1 = feetZ, nz1 = 0.0f;
        bool seg1Walkable = false;
        if (midWalkable && traceBudget >= 2) {
            traceBudget--;
            const bool ok1 = GroundHeightAt(world, a.pawn, a.pos.X + dx * 200.0f, a.pos.Y + dy * 200.0f,
                                            std::max(feetZ, gzMid) + 280.0f, 620.0f, gz1, nz1);
            const float dz1 = gz1 - gzMid;
            seg1Walkable = ok1 && nz1 >= 0.72f && dz1 <= 100.0f * kMaxSlopeTan && dz1 >= -180.0f;
        }

        float gz2 = gz1, nz2 = 0.0f;
        bool seg2Walkable = false;
        if (seg1Walkable && traceBudget >= 3) {
            traceBudget--;
            const bool ok2 = GroundHeightAt(world, a.pawn, a.pos.X + dx * 420.0f, a.pos.Y + dy * 420.0f,
                                            std::max(feetZ, gz1) + 380.0f, 800.0f, gz2, nz2);
            const float dz2 = gz2 - gz1;
            seg2Walkable = ok2 && nz2 >= 0.72f && dz2 <= 220.0f * kMaxSlopeTan && dz2 >= -240.0f;
        }

        if (!seg1Walkable) {
            // On 0 deg straight toward goal, detect real vertical cliff/wall/trench face so caller can ReportObstacle
            if (i == 0 && traceBudget >= 1) {
                traceBudget--;
                FHitResult_UE425 hw{};
                if (LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 60.0f },
                              { a.pos.X + dx * 180.0f, a.pos.Y + dy * 180.0f, feetZ + 60.0f },
                              2 /*ECC_Pawn*/, a.pawn, a.weapon, hw) &&
                    (hw.Flags & 1u) != 0 && hw.ImpactNormal.Z < 0.70f && !HitInfantry(hw)) {
                    res.hitWallFwd   = true;
                    res.fwdWallPt    = hw.ImpactPoint;
                    res.fwdWallNormZ = hw.ImpactNormal.Z;
                }
            }
            continue;
        }

        // Stop at 2.0m crest if terrain is strongly convex; else trace full 4.2m parallel to real ground slope
        const float midExpectedZ = feetZ + (gz2 - feetZ) * (200.0f / 420.0f);
        const bool  useFull420   = seg2Walkable && (gz1 <= midExpectedZ + 38.0f);
        const float probeLen     = useFull420 ? 420.0f : 200.0f;
        const float endGroundZ   = useFull420 ? gz2    : gz1;

        // 2. Cast knee (+50cm) & chest (+118cm) rays PARALLEL to real ground slope!
        //    Ignore any hit with ImpactNormal.Z >= 0.70f (walkable ground) or living infantry!
        float clearCm = probeLen;
        const float ex = a.pos.X + dx * probeLen;
        const float ey = a.pos.Y + dy * probeLen;

        if (traceBudget >= 2) {
            traceBudget -= 2;
            FHitResult_UE425 hk{}, hc{};
            if (LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 50.0f },
                          { ex, ey, endGroundZ + 50.0f },
                          2 /*ECC_Pawn*/, a.pawn, a.weapon, hk) &&
                (hk.Flags & 1u) != 0 && hk.ImpactNormal.Z < 0.70f && !HitInfantry(hk)) {
                clearCm = std::min(clearCm, hk.Distance);
                if (i == 0 && hk.ImpactNormal.Z < 0.68f && hk.Distance < 180.0f) {
                    res.hitWallFwd   = true;
                    res.fwdWallPt    = hk.ImpactPoint;
                    res.fwdWallNormZ = hk.ImpactNormal.Z;
                }
            }
            if (LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 118.0f },
                          { ex, ey, endGroundZ + 118.0f },
                          2 /*ECC_Pawn*/, a.pawn, a.weapon, hc) &&
                (hc.Flags & 1u) != 0 && hc.ImpactNormal.Z < 0.70f && !HitInfantry(hc)) {
                clearCm = std::min(clearCm, hc.Distance);
                if (i == 0 && !res.hitWallFwd && hc.ImpactNormal.Z < 0.68f && hc.Distance < 180.0f) {
                    res.hitWallFwd   = true;
                    res.fwdWallPt    = hc.ImpactPoint;
                    res.fwdWallNormZ = hc.ImpactNormal.Z;
                }
            }
        }

        // If candidate closely matches the direction that just snagged, add 1 low-shin (+26cm) slope-parallel probe
        const bool nearBlockedDir = hasBlockedYaw && (std::abs(WrapAngleRad(ang - blockedYaw)) < 0.28f);
        if (nearBlockedDir && clearCm >= 150.0f && traceBudget >= 1) {
            traceBudget--;
            const float shinEndZ = feetZ + (endGroundZ - feetZ) * (140.0f / probeLen);
            FHitResult_UE425 hs{};
            if (LineTrace(world, { a.pos.X, a.pos.Y, feetZ + 26.0f },
                          { a.pos.X + dx * 140.0f, a.pos.Y + dy * 140.0f, shinEndZ + 26.0f },
                          2 /*ECC_Pawn*/, a.pawn, a.weapon, hs) &&
                (hs.Flags & 1u) != 0 && hs.ImpactNormal.Z < 0.70f && !HitInfantry(hs)) {
                clearCm = std::min(clearCm, hs.Distance);
            }
        }

        if (clearCm < 150.0f) continue;

        // Score open uphill paths toward the objective highest!
        const float goalAlign   = dx * gx + dy * gy; // [+1 straight to goal, -1 away]
        const float uphillBonus = (endGroundZ > feetZ + 25.0f && goalAlign > 0.50f) ? 85.0f : 0.0f;
        const float depthBonus  = seg2Walkable ? 120.0f : 0.0f;
        const float sideBonus   = (offRad * preferredSide > 0.0f) ? 30.0f : 0.0f;
        float score = clearCm + goalAlign * 340.0f + uphillBonus + depthBonus + sideBonus;
        if (nearBlockedDir) score -= 220.0f;

        if (score > bestScore) {
            bestScore    = score;
            bestAng      = ang;
            bestClear    = clearCm;
            bestProbeLen = probeLen;
            bestEndGz    = endGroundZ;
            res.found    = true;
        }

        // Fast exit: open 4.2m walkable slope straight toward goal (0 deg) costs only 4 rays!
        if (i == 0 && !nearBlockedDir && seg2Walkable && clearCm >= 380.0f) {
            break;
        }
    }

    if (!res.found && allowReverse) {
        bestAng      = WrapAngleRad(goalYaw + kPi * 0.85f * preferredSide);
        bestClear    = 300.0f;
        bestProbeLen = 300.0f;
        bestEndGz    = feetZ;
    }

    res.yaw = bestAng;
    const float step = std::clamp(bestClear * 0.82f, 180.0f, 380.0f);
    const float wpZ  = feetZ + (bestEndGz - feetZ) * (step / std::max(1.0f, bestProbeLen));
    const HLLNav::Vec3 rawWp{ a.pos.X + std::cos(bestAng) * step,
                              a.pos.Y + std::sin(bestAng) * step,
                              wpZ };
    HLLNav::Vec3 navWp{};
    // Accept NavMesh projection ONLY if it stays ON the verified corridor (never snap back to slope foot!)
    if (HLLNav::ProjectToNavMesh(rawWp, 160.0f, 220.0f, navWp) &&
        Dist2D({ navWp.X, navWp.Y, navWp.Z }, { rawWp.X, rawWp.Y, rawWp.Z }) <= 140.0f &&
        std::fabs(navWp.Z - wpZ) <= 150.0f) {
        res.waypoint = { navWp.X, navWp.Y, navWp.Z };
    } else {
        res.waypoint = { rawWp.X, rawWp.Y, rawWp.Z };
    }
    return res;
}

// Clean, Mutually Exclusive 4-State Slope-Aware Locomotion FSM:
//   State 0 NavFollow    : DetourCrowd steer + short slope-aware climbable ledge check
//   State 1 VaultOrClimb : Native TryNativeVault alignment/execution; blacklist + SlopeDetour on reject
//   State 2 SlopeDetour  : Slope-aware corridor scan (0, +-25, +-55, +-90, +-125 deg) parallel to real terrain
//   State 3 LaneEscape   : Sustained stall (>=3.5s) or partial-island dead-end -> NavMesh ramp, lane pressure,
//                          and clean out-of-combat step-over/redeploy (>=5.2s, zDrop == 0)
void ExecuteBotLocomotion(void* world, void* gameState, const LivingActor& a, BotRuntime& br,
                          const FVector& squadTargetPos, const NavCommand& cmd,
                          float now, float dt, int& traceBudget) {
    // 1. Update rolling 3s & 6s fleet mobility audit windows EVERY frame
    if (br.auditAt3s < 0.0f) {
        br.auditPos3s = a.pos; br.auditAt3s = now; br.wantMoveSec3s = 0.0f;
        br.auditPos6s = a.pos; br.auditAt6s = now; br.wantMoveSec6s = 0.0f;
    } else {
        if (cmd.wantMove && !br.targetPawn && !br.suppressingSmoke) {
            br.wantMoveSec3s += dt;
            br.wantMoveSec6s += dt;
        }
        if (now - br.auditAt3s >= 3.0f) {
            br.stalled3s     = (br.wantMoveSec3s >= 2.4f) && (Dist2D(a.pos, br.auditPos3s) < 85.0f);
            br.auditPos3s    = a.pos;
            br.auditAt3s     = now;
            br.wantMoveSec3s = 0.0f;
        }
        if (now - br.auditAt6s >= 6.0f) {
            br.hardStuck6s   = (br.wantMoveSec6s >= 4.8f) && (Dist2D(a.pos, br.auditPos6s) < 110.0f);
            br.auditPos6s    = a.pos;
            br.auditAt6s     = now;
            br.wantMoveSec6s = 0.0f;
        }
    }

    if (IsNativelyVaulting(a.moveComp)) return;

    const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };

    // Preserve the true tactical goal (not an overwritten detour waypoint!) for re-scans & LaneEscape scoring
    if (br.locoState == LocoState::NavFollow) {
        br.locoSavedGoal    = cmd.goal;
        br.hasLocoSavedGoal = true;
    }
    const FVector& trueGoal = br.hasLocoSavedGoal ? br.locoSavedGoal : squadTargetPos;

    // Helper: enter State 2 SlopeDetour via slope-aware corridor scanner
    auto enterSlopeDetour = [&](bool hasBlocked, float blockedYaw, bool allowRev) {
        const SlopeCorridorResult scan = ScanSlopeAwareCorridor(
            world, a, trueGoal, br.sideSign, hasBlocked, blockedYaw, allowRev, traceBudget);
        if (scan.hitWallFwd && scan.fwdWallNormZ < 0.55f) {
            HLLNav::ReportObstacle(feet, { scan.fwdWallPt.X, scan.fwdWallPt.Y, feet.Z }, br.crowdIdx, scan.fwdWallNormZ);
        }
        br.locoState      = LocoState::SlopeDetour;
        br.locoMoveYaw    = scan.yaw;
        br.locoWaypoint   = scan.waypoint;
        br.locoStateSince = now;
        br.locoStateUntil = now + std::clamp(Dist2D(a.pos, scan.waypoint) / 195.0f, 1.35f, 2.35f);
        br.locoCooldownAt = now + 1.50f;
        br.vaultAligning  = false;
        g_stats.bypassTriggers++;
    };

    // Helper: try or complete State 1 VaultOrClimb; returns true if bot stays in VaultOrClimb this tick
    auto stepVaultOrClimb = [&]() -> bool {
        if (IsNativelyVaulting(a.moveComp)) return true;

        // Deep trench climb link (155..195cm) -> directly use verified deep climb fallback without poisoning links!
        if (br.vaultDeepLink) {
            const FVector deepTarget{ br.vaultObsPos.X, br.vaultObsPos.Y, br.vaultObsPos.Z };
            br.vaultDeepLink = false;
            if (TryDeepTrenchClimbFallback(world, a, br, deepTarget, now, traceBudget)) {
                return true;
            }
            const float obsYaw = std::atan2(br.vaultObsPos.Y - a.pos.Y, br.vaultObsPos.X - a.pos.X);
            enterSlopeDetour(true, obsYaw, true);
            return false;
        }

        // Complete smooth pre-vault body alignment (~0.12-0.22s) and re-scan at aligned yaw
        if (br.vaultAligning) {
            SetBotRunning(a.pawn, br, false);
            br.inputScale = 0.0f;
            const float alignErr = std::abs(WrapAngleRad(br.vaultTargetYaw - GetActorYawRad(a.pawn)));
            if (alignErr >= 0.24f && now < br.vaultAlignUntil) {
                return true;
            }
            br.vaultAligning = false;
            void* vaultComp = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(a.pawn) + 0x1258);
            if (IsValidUObject(vaultComp) && g_fnVaultScan && g_fnVaultCan && a.stance == 0 && br.stance == 0) {
                SetBotBodyYaw(a.pawn, br.vaultTargetYaw, 0.016f);
                FOptionalVector optEmpty{};
                g_fnVaultScan(vaultComp, true, &optEmpty);
                if (g_fnVaultCan(vaultComp)) {
                    const auto* vc = reinterpret_cast<const uint8_t*>(vaultComp);
                    const float freshH = *reinterpret_cast<const float*>(vc + 0xD8);
                    const float freshD = *reinterpret_cast<const float*>(vc + 0xDC);
                    const uint8_t freshT = *(vc + 0xE4);
                    if (std::isfinite(freshH) && std::isfinite(freshD) && freshH >= 46.0f && freshH <= 165.0f) {
                        StartNativeVaultWith3PAnim(a, br, freshD, freshH, freshT, br.vaultTargetYaw, now);
                        if (br.animVaultActive) return true;
                    }
                }
            }
            // Native vault rejected after alignment -> try deep trench climb if there is a valid flat rim 44..195cm up!
            const FVector rimHint{
                a.pos.X + std::cos(br.vaultTargetYaw) * 115.0f,
                a.pos.Y + std::sin(br.vaultTargetYaw) * 115.0f,
                feet.Z
            };
            if (TryDeepTrenchClimbFallback(world, a, br, rimHint, now, traceBudget)) {
                return true;
            }
            // Still rejected -> blacklist obstacle & transition cleanly to SlopeDetour!
            if (br.vaultObsNormalZ < 0.70f) {
                HLLNav::ReportObstacle(feet, br.vaultObsPos, br.crowdIdx, br.vaultObsNormalZ);
            }
            br.noVaultPos   = a.pos;
            br.noVaultUntil = now + 10.0f;
            enterSlopeDetour(true, br.vaultTargetYaw, true);
            return false;
        }

        // Waiting 1-2 ticks for UnCrouch capsule expansion (88cm) before calling StartVault
        if (br.vaultStandRetryAt > 0.0f) {
            if (a.stance != 0 && now < br.vaultStandRetryAt) {
                SetBotRunning(a.pawn, br, false);
                br.inputScale = 0.0f;
                return true;
            }
            br.vaultStandRetryAt = 0.0f;
        }

        // CRITICAL FIX: NEVER blacklist/ReportObstacle during vault cooldown! Simply return to NavFollow and keep walking!
        if (now < br.nextVaultAt) {
            br.locoState = LocoState::NavFollow;
            return false;
        }

        const bool wasCrouched = (a.stance == 1 || br.stance == 1);
        if (TryNativeVault(a, br, now, br.hasVaultNormal ? &br.vaultObsNormal : nullptr)) {
            br.offMeshFailCount = 0;
            return true;
        }
        // TryNativeVault stood us up from crouch -> allow 0.25s for full capsule before retrying once
        if (wasCrouched && br.stance == 0 && br.vaultStandRetryAt == 0.0f) {
            br.vaultStandRetryAt = now + 0.25f;
            SetBotRunning(a.pawn, br, false);
            br.inputScale = 0.0f;
            return true;
        }

        // Before blacklisting an off-mesh trench/wall link, try deep-climb fallback toward off-mesh end (if <=195cm)
        if (br.vaultFromOffMesh) {
            const FVector endHint{ br.vaultObsPos.X, br.vaultObsPos.Y, br.vaultObsPos.Z };
            if (Dist2D(a.pos, endHint) <= 260.0f &&
                TryDeepTrenchClimbFallback(world, a, br, endHint, now, traceBudget)) {
                br.offMeshFailCount = 0;
                return true;
            }
            if (br.offMeshFailCount < 2 && br.stuckSec < 1.2f) {
                br.offMeshFailCount++;
                br.locoState = LocoState::NavFollow;
                return false;
            }
        }
        if (br.vaultObsNormalZ < 0.70f) {
            HLLNav::ReportObstacle(feet, br.vaultObsPos, br.crowdIdx, br.vaultObsNormalZ);
        }
        br.offMeshFailCount = 0;
        const float obsYaw = std::atan2(br.vaultObsPos.Y - a.pos.Y, br.vaultObsPos.X - a.pos.X);
        enterSlopeDetour(true, obsYaw, true);
        return false;
    };

    // If currently committed to VaultOrClimb (pre-vault alignment or stand-up retry), handle it first!
    if (br.locoState == LocoState::VaultOrClimb) {
        if (stepVaultOrClimb()) return;
    }

    // Track spawn-area blockage (only after 3.5s post-spawn when truly stalled <55 cm/s)
    if (!br.leftSpawn) {
        if (Dist2D(a.pos, br.spawnOrigin) > 900.0f || now - br.bornAt > 45.0f) br.leftSpawn = true;
        else if ((now - br.bornAt) > 3.5f && cmd.wantMove && !br.targetPawn && !br.suppressingSmoke &&
                 a.stance != 2 && br.stance != 2 && Dist2D(a.pos, squadTargetPos) > 2300.0f) {
            const FVector curVel = GetMoveVelocity(a.moveComp);
            if (std::hypot(curVel.X, curVel.Y) < 55.0f) br.spawnBlocked += dt;
        }
    }

    if (!cmd.wantMove || a.stance == 2 || br.stance == 2) {
        SetBotRunning(a.pawn, br, false);
        ZeroProneMicroVelocity(a);
        br.inputScale = 0.0f;
        br.hasSmoothYaw = false;
        br.stuckSec = std::max(0.0f, br.stuckSec - dt * 0.45f);
        br.partialEndSec = std::max(0.0f, br.partialEndSec - dt * 0.50f);
        return;
    }

    // Progress anchor: crouch/ADS walks at ~125 cm/s, upright jog/sprint at 310..450 cm/s
    const float progress = (br.isTargeting || a.stance != 0) ? 42.0f : 85.0f;
    if (!br.hasProgressAnchor || Dist2D(a.pos, br.progressAnchorPos) >= progress) {
        br.progressAnchorPos = a.pos;
        br.hasProgressAnchor = true;
        br.stuckSec          = 0.0f;
        br.offMeshFailCount  = 0;
    } else {
        br.stuckSec += dt;
    }

    // 6-second net-displacement anchor: catches trench-pacers who shuffle >=85cm back and forth along a
    // trench floor without ever making >=2.5m net displacement!
    if (br.netAnchorAt < 0.0f || Dist2D(a.pos, br.netAnchorPos) >= 250.0f || Dist2D(a.pos, cmd.goal) < 400.0f) {
        br.netAnchorPos = a.pos;
        br.netAnchorAt  = now;
    } else if ((now - br.netAnchorAt) >= 6.0f && !br.targetPawn && !br.suppressingSmoke) {
        br.stuckSec    = std::max(br.stuckSec, 4.2f);
        br.netAnchorAt = now - 3.5f; // keep escalating if still trapped
    }

    const HLLNav::AgentSteer steer = (br.crowdIdx >= 0) ? HLLNav::GetAgentSteer(br.crowdIdx, feet) : HLLNav::AgentSteer{};
    const float distSquadGoal = Dist2D(a.pos, squadTargetPos);
    const bool atPartialDeadEnd = steer.valid && steer.atCorridorEnd && steer.partialPath && (distSquadGoal > 2500.0f);
    if (atPartialDeadEnd) br.partialEndSec += dt;
    else br.partialEndSec = std::max(0.0f, br.partialEndSec - dt * 2.0f);

    if (steer.valid && !steer.atCorridorEnd) {
        br.navFailCounted = false;
    } else if (!steer.valid && !br.navFailCounted && (now - br.bornAt) > 12.0f && HLLNav::GetStats().tilesBuilt >= 16) {
        br.navFailCounted = true;
        g_stats.navFails++;
    }

    const bool outOfCombat = (br.targetPawn == nullptr) && !br.suppressingSmoke &&
                             (a.stance != 2 && br.stance != 2) &&
                             ((now - br.lastEnemyAt) > 3.0f) && ((now - br.hurtAt) > 3.0f);
    const bool spawnTrapped = !br.leftSpawn && br.spawnBlocked > 5.0f && outOfCombat && now >= br.nextRedeployAt;
    const float nearestEnemyDist = br.targetPawn
        ? br.targetDist
        : (((now - br.lastEnemyAt) < 4.5f) ? Dist2D(a.pos, br.lastEnemyPos) : 1e9f);
    const bool humanTooClose = IsNearAnyHuman(a.pos, 2500.0f);
    // Allow verified ground-snapped local step-over even in-combat when stuck >= 10s (>25m enemy) OR >= 12s even near human
    // so bots trapped in Kursk trenches near the player never freeze for 30-60s!
    const bool inCombatStepOver = !outOfCombat && (a.stance != 2 && br.stance != 2) &&
                                  ((!humanTooClose && br.stuckSec >= 10.0f && nearestEnemyDist > 2500.0f) ||
                                   (br.stuckSec >= 12.0f && nearestEnemyDist > 1200.0f));

    // Helper: enter/step State 3 LaneEscape; returns true if bot performed clean ground-snapped step-over/redeploy
    auto runLaneEscape = [&](float fallbackDirX, float fallbackDirY) -> bool {
        // Layer 3 feedback: increment squad & team lane-block pressure (throttled per bot every 4.5s)
        auto sqIt = g_dir.squads.find(SquadKey(a.team, a.platoonIdx));
        const bool hasSq = (sqIt != g_dir.squads.end());
        if (hasSq && (now - br.laneBlockReportAt) >= 4.5f) {
            const auto& ord = sqIt->second.order;
            if (ord.hasGoal && ord.role == SquadRole::Attack) {
                ReportLaneBlockIncident(a.team, a.platoonIdx, ord.lane, atPartialDeadEnd ? 1.4f : 1.0f, now);
                br.laneBlockReportAt = now;
            }
        }

        // Step B: Out-of-combat (>= 5.2s or spawnTrapped) OR long in-combat desert-wall trap (>= 10.0s, enemy >25m)
        // -> clean ground-snapped step-over / redeploy (strictly verified walkable floor, zDrop == 0!)
        const bool allowStepB = (now >= br.nextRedeployAt) &&
                                ((outOfCombat && (br.stuckSec >= 5.2f || spawnTrapped)) || inCombatStepOver);
        if (allowStepB) {
            const bool isDefBot = (hasSq && sqIt->second.order.role == SquadRole::Defend);
            const FVector& escapeGoal = isDefBot ? trueGoal : squadTargetPos;
            FVector spawnPos{};
            bool haveEscapePos = false;

            auto verifySpotSafe = [&](float cx, float cy, float probeZ, float maxDz, float& outGz) -> bool {
                if (traceBudget < 2) return false;
                float gz = 0.0f, nz = 0.0f;
                traceBudget--;
                if (!GroundHeightAt(world, a.pawn, cx, cy, probeZ + 280.0f, 720.0f, gz, nz) || nz < 0.78f) return false;
                if (std::fabs(gz - feet.Z) > maxDz) return false;
                // Headroom clear check prevents clipping into rock overhangs or roofs (guarantees zDrop == 0)
                FHitResult_UE425 hHead{};
                traceBudget--;
                if (LineTrace(world, { cx, cy, gz + 20.0f }, { cx, cy, gz + a.hh * 2.0f + 12.0f },
                              0 /*ECC_WorldStatic*/, a.pawn, nullptr, hHead) && (hHead.Flags & 1u) != 0) {
                    return false;
                }
                outGz = gz;
                return true;
            };

            const float gdx = escapeGoal.X - a.pos.X;
            const float gdy = escapeGoal.Y - a.pos.Y;
            const float gLen = std::hypot(gdx, gdy);
            if (gLen > 450.0f && traceBudget >= 4) {
                const float baseA = std::atan2(gdy, gdx);
                static constexpr float kDists[3] = { 880.0f, 1280.0f, 1680.0f };
                static constexpr float kAngs[3]  = { 0.0f, 0.48f, -0.48f };
                for (float dStep : kDists) {
                    for (float aOff : kAngs) {
                        if (traceBudget < 3 || haveEscapePos) break;
                        const float ang = baseA + aOff * br.sideSign;
                        const float cx = a.pos.X + std::cos(ang) * dStep;
                        const float cy = a.pos.Y + std::sin(ang) * dStep;
                        float gz = 0.0f;
                        if (!verifySpotSafe(cx, cy, a.pos.Z, 280.0f, gz)) continue;
                        // Verify candidate is open toward escapeGoal (slope-aware normal check!)
                        FHitResult_UE425 hFwd{};
                        traceBudget--;
                        const float tx = std::cos(baseA) * 320.0f, ty = std::sin(baseA) * 320.0f;
                        if (LineTrace(world, { cx, cy, gz + 70.0f }, { cx + tx, cy + ty, gz + 70.0f },
                                      2, a.pawn, a.weapon, hFwd) && (hFwd.Flags & 1u) != 0 &&
                            hFwd.ImpactNormal.Z < 0.62f && !HitInfantry(hFwd)) {
                            continue;
                        }
                        spawnPos = { cx, cy, gz };
                        haveEscapePos = true;
                    }
                }
                if (!haveEscapePos && traceBudget >= 2) {
                    static constexpr float kNavSteps[2] = { 1350.0f, 2150.0f };
                    for (float ns : kNavSteps) {
                        if (haveEscapePos || traceBudget < 2) break;
                        const HLLNav::Vec3 probe{ a.pos.X + std::cos(baseA) * ns, a.pos.Y + std::sin(baseA) * ns, feet.Z };
                        HLLNav::Vec3 snapped{};
                        if (!HLLNav::ProjectToNavMesh(probe, 650.0f, 950.0f, snapped)) continue;
                        if (Dist2D({ snapped.X, snapped.Y, snapped.Z }, a.pos) < 550.0f) continue;
                        float gz = 0.0f;
                        if (!verifySpotSafe(snapped.X, snapped.Y, snapped.Z, 450.0f, gz)) continue;
                        spawnPos = { snapped.X, snapped.Y, gz };
                        haveEscapePos = true;
                    }
                }
            }
            if (!haveEscapePos && isDefBot && distSquadGoal < 5500.0f && traceBudget >= 2) {
                HLLNav::Vec3 navEsc{};
                if (HLLNav::ProjectToNavMesh({ escapeGoal.X, escapeGoal.Y, feet.Z }, 900.0f, 800.0f, navEsc) &&
                    Dist2D({ navEsc.X, navEsc.Y, navEsc.Z }, a.pos) > 350.0f) {
                    float gz = 0.0f;
                    if (verifySpotSafe(navEsc.X, navEsc.Y, navEsc.Z, 450.0f, gz)) {
                        spawnPos = { navEsc.X, navEsc.Y, gz };
                        haveEscapePos = true;
                    }
                }
            }
            // Independent fallback (no `else if` lockout!): if a close defender (<55m) still found no local step-over
            // out of a Kursk trench, fall back cleanly to the closest friendly spawn location!
            if (!haveEscapePos && (outOfCombat || br.stuckSec >= 14.0f)) {
                haveEscapePos = FindClosestFriendlySpawnLocation(world, gameState, a, escapeGoal, spawnPos);
            }

            if (haveEscapePos) {
                const float posArr[3] = { spawnPos.X, spawnPos.Y, spawnPos.Z };
                if (PlaceActorNear(a.pawn, posArr, static_cast<int>(g_stats.stuckRedeploys & 7) + 1)) {
                    StopBotFire(a.weapon, br);
                    SetBotTargeting(a.pawn, br, false, now);
                    SetBotRunning(a.pawn, br, false);
                    if (br.stance > 0) CommitBotStanceNow(a.pawn, br, 0, now);
                    FVector newLoc{};
                    if (GetActorLocation(a.pawn, newLoc)) {
                        br.progressAnchorPos = newLoc;
                        br.auditPos3s        = newLoc;
                        br.auditPos6s        = newLoc;
                    }
                    if (br.crowdIdx >= 0) {
                        HLLNav::RemoveAgent(br.crowdIdx);
                        br.crowdIdx = -1;
                    }
                    ResetBotLocoFsm(br);
                    br.stuckSec          = 0.0f;
                    br.wantMoveSec3s     = 0.0f;
                    br.wantMoveSec6s     = 0.0f;
                    br.stalled3s         = false;
                    br.hardStuck6s       = false;
                    br.locoCooldownAt    = now + 1.50f;
                    br.nextRedeployAt    = now + 11.0f;
                    br.hasSmoothYaw      = false;
                    br.hasAimBodyInit    = false;
                    br.lastSentCtrlYaw   = 1e9f;
                    br.lastSentCtrlPitch = 1e9f;
                    br.inputScale        = 0.0f;
                    br.spawnBlocked      = 0.0f;
                    br.leftSpawn         = true;
                    br.spawnOrigin       = br.progressAnchorPos;
                    br.sideSign          = -br.sideSign;
                    g_stats.stuckRedeploys++;
                    if (g_log && (g_stats.stuckRedeploys <= 12 || (g_stats.stuckRedeploys % 10) == 0)) {
                        g_log("HLLAI auto-redeploy: %s stuck bot team=%u moved=(%.0f,%.0f)->open=(%.0f,%.0f) total=%lld",
                            outOfCombat ? "out-of-combat" : "in-combat-stepover",
                            a.team, a.pos.X, a.pos.Y, spawnPos.X, spawnPos.Y, static_cast<long long>(g_stats.stuckRedeploys));
                    }
                    return true;
                }
            }
        }

        // Step A: Find local reachable NavMesh ramp / escape detour (respect 1.6s cooldown so LaneEscape never thrashes!)
        if (now < br.laneEscapeStepACooldownAt && br.locoState == LocoState::LaneEscape) {
            return false;
        }
        HLLNav::Vec3 escapePts[10]{};
        const int got = HLLNav::SampleTacticalPoints(feet, 500.0f, 1250.0f, g_rngState, escapePts, 10);
        HLLNav::Vec3 goalNav{};
        const bool haveGoalNav = HLLNav::ProjectToNavMesh({ squadTargetPos.X, squadTargetPos.Y, squadTargetPos.Z }, 1000.0f, 1500.0f, goalNav);

        FVector bestTarget = { a.pos.X - fallbackDirY * br.sideSign * 650.0f,
                               a.pos.Y + fallbackDirX * br.sideSign * 650.0f,
                               feet.Z };
        float bestScore = -1e30f;
        for (int i = 0; i < got; ++i) {
            const FVector cand{ escapePts[i].X, escapePts[i].Y, escapePts[i].Z };
            if (Dist2D(cand, a.pos) < 380.0f) continue;
            const bool conn = haveGoalNav && HLLNav::HasConnectedPath(escapePts[i], goalNav, true);
            const float sc = (conn ? 2800.0f : 0.0f) - Dist2D(cand, trueGoal);
            if (sc > bestScore) {
                bestScore  = sc;
                bestTarget = cand;
            }
        }
        br.locoState      = LocoState::LaneEscape;
        br.locoWaypoint   = bestTarget;
        br.locoMoveYaw    = std::atan2(bestTarget.Y - a.pos.Y, bestTarget.X - a.pos.X);
        br.locoStateSince = now;
        br.locoStateUntil = now + 2.40f;
        br.locoCooldownAt = now + 1.50f;
        br.laneEscapeStepACooldownAt = now + 1.60f;
        br.partialEndSec  = 0.0f;
        br.sideSign       = -br.sideSign;
        g_stats.unstuckFixes++;
        return false;
    };

    // Helper: fallback direct-to-goal direction when DetourCrowd has no active corridor
    auto computeDirectToGoal = [&](float& dxOut, float& dyOut, float& scaleOut) -> bool {
        const float dx = cmd.goal.X - a.pos.X;
        const float dy = cmd.goal.Y - a.pos.Y;
        const float len = std::hypot(dx, dy);
        if (len < 32.0f) return false;
        dxOut = dx / len;
        dyOut = dy / len;
        scaleOut = br.suppressingSmoke ? 0.36f : 1.0f;
        return true;
    };

    float moveDirX = 0.0f, moveDirY = 0.0f;
    float moveScale = 1.0f;

    // 2. Mutually Exclusive 4-State Locomotion FSM Execution
    switch (br.locoState) {
    case LocoState::NavFollow: {
        // Compute nominal steering direction first (needed for escalation fallback or ledge probe)
        const bool followCrowd = steer.valid && !steer.atCorridorEnd;
        if (followCrowd) {
            moveDirX  = steer.moveDir.X;
            moveDirY  = steer.moveDir.Y;
            moveScale = br.suppressingSmoke ? 0.36f : std::max(0.35f, steer.speedScale);
        } else {
            if (!computeDirectToGoal(moveDirX, moveDirY, moveScale)) {
                SetBotRunning(a.pawn, br, false);
                return;
            }
        }

        // Escalation -> State 3 LaneEscape (ONLY after sustained stuckSec >= 3.5s, partial-island dead-end, or spawnTrapped)
        const bool partialEscalation = atPartialDeadEnd && (br.partialEndSec >= 1.4f || br.stuckSec >= 1.8f);
        if (spawnTrapped || ((br.stuckSec >= 3.5f || partialEscalation) && now >= br.locoCooldownAt)) {
            if (runLaneEscape(moveDirX, moveDirY)) return;
            moveDirX  = std::cos(br.locoMoveYaw);
            moveDirY  = std::sin(br.locoMoveYaw);
            moveScale = 1.0f;
            break;
        }

        // Trigger -> State 4 DropDown on downward Off-Mesh link (POLYAREA_DROP_DOWN or end.Z < start.Z - 35cm)
        // NEVER invoke TryNativeVault on downward drop/slope links!
        if (steer.wantOffMesh && steer.offMeshDrop) {
            br.locoState         = LocoState::DropDown;
            br.locoStateSince    = now;
            br.locoStateUntil    = now + 2.65f;
            br.locoWaypoint      = { steer.offMeshEnd.X, steer.offMeshEnd.Y, steer.offMeshEnd.Z };
            br.locoMoveYaw       = std::atan2(br.locoWaypoint.Y - a.pos.Y, br.locoWaypoint.X - a.pos.X);
            if (a.stance != 0) CommitBotStanceNow(a.pawn, br, 0, now); // stand up cleanly to step off edge
            moveDirX  = std::cos(br.locoMoveYaw);
            moveDirY  = std::sin(br.locoMoveYaw);
            moveScale = 1.0f;
            break;
        }

        // Trigger -> State 1 VaultOrClimb on upward DetourCrowd Off-Mesh link (ONLY when close <85cm & not on cooldown!)
        if (steer.wantOffMesh && now >= br.nextVaultAt) {
            br.locoState         = LocoState::VaultOrClimb;
            br.locoStateSince    = now;
            br.vaultFromOffMesh  = true;
            br.vaultDeepLink     = steer.offMeshDeep;
            br.hasVaultNormal    = false;
            br.vaultObsPos       = steer.offMeshEnd;
            br.vaultObsNormalZ   = 0.0f;
            br.vaultStandRetryAt = 0.0f;
            if (stepVaultOrClimb()) return;
            // If stepVaultOrClimb transitioned to SlopeDetour on rejection, use detour heading
            if (br.locoState == LocoState::SlopeDetour) {
                moveDirX  = std::cos(br.locoMoveYaw);
                moveDirY  = std::sin(br.locoMoveYaw);
                moveScale = 1.0f;
            }
            break;
        }

        // Short slope-aware forward ledge/wall check when pushing into a barrier or navigating off-NavMesh
        // Throttled by locoProbeAt (0.22s when stalled, 0.35s when off-NavMesh) to avoid 60Hz ray spam!
        const bool wantForwardProbe = (now >= br.locoProbeAt) && ((br.stuckSec >= 0.45f) || !followCrowd);
        if (wantForwardProbe && traceBudget >= 2) {
            br.locoProbeAt = now + ((br.stuckSec >= 0.45f) ? 0.22f : 0.35f);
            const ForwardProbeResult pr = ProbeSlopeAwareForwardLedge(world, a, feet.Z, moveDirX, moveDirY, traceBudget);
            if (pr.kind == ForwardProbeKind::DeepClimbLedge && pr.hasTopLanding && pr.hit.Distance <= 105.0f && now >= br.nextVaultAt) {
                if (TryDeepTrenchClimbFallback(world, a, br, pr.topLanding, now, traceBudget)) {
                    return;
                }
            }
            if (pr.kind == ForwardProbeKind::ClimbableLedge && pr.hit.Distance <= 82.0f && now >= br.nextVaultAt) {
                br.locoState         = LocoState::VaultOrClimb;
                br.locoStateSince    = now;
                br.vaultFromOffMesh  = false;
                br.vaultDeepLink     = false;
                br.hasVaultNormal    = true;
                br.vaultObsNormal    = pr.hit.ImpactNormal;
                br.vaultObsPos       = { pr.hit.ImpactPoint.X, pr.hit.ImpactPoint.Y, feet.Z };
                br.vaultObsNormalZ   = pr.hit.ImpactNormal.Z;
                br.vaultStandRetryAt = 0.0f;
                if (stepVaultOrClimb()) return;
                if (br.locoState == LocoState::SlopeDetour) {
                    moveDirX  = std::cos(br.locoMoveYaw);
                    moveDirY  = std::sin(br.locoMoveYaw);
                    moveScale = 1.0f;
                }
                break;
            }
            if (pr.kind == ForwardProbeKind::BlockingWall &&
                ((br.stuckSec >= 0.80f && now >= br.locoCooldownAt) ||
                 (!followCrowd && (br.stuckSec >= 0.45f || pr.hit.Distance < 95.0f) && now >= br.locoCooldownAt))) {
                HLLNav::ReportObstacle(feet, { pr.hit.ImpactPoint.X, pr.hit.ImpactPoint.Y, feet.Z },
                                       br.crowdIdx, pr.hit.ImpactNormal.Z);
                enterSlopeDetour(true, std::atan2(moveDirY, moveDirX), br.stuckSec >= 1.5f);
                moveDirX  = std::cos(br.locoMoveYaw);
                moveDirY  = std::sin(br.locoMoveYaw);
                moveScale = 1.0f;
                break;
            }
            // Proactive downhill/ledge step-off probe: if goal is lower than bot (>55cm below) and forward
            // chest corridor is clear (no wall), probe 1.1..2.5m forward for a safe lower landing (44..310cm drop)!
            if (pr.kind == ForwardProbeKind::Clear && cmd.goal.Z < feet.Z - 55.0f && traceBudget >= 4) {
                static constexpr float kDropDists[3] = { 115.0f, 180.0f, 245.0f };
                for (float dd : kDropDists) {
                    if (traceBudget < 2) break;
                    const float px = a.pos.X + moveDirX * dd;
                    const float py = a.pos.Y + moveDirY * dd;
                    float gz = 0.0f, nz = 0.0f;
                    traceBudget--;
                    if (GroundHeightAt(world, a.pawn, px, py, feet.Z + 75.0f, 390.0f, gz, nz) &&
                        nz >= 0.72f && (feet.Z - gz) >= 44.0f && (feet.Z - gz) <= 310.0f &&
                        !HLLNav::IsPointInDeepWater({ px, py, gz })) {
                        FHitResult_UE425 edgeChk{};
                        traceBudget--;
                        const bool edgeBlocked = LineTrace(world,
                            { a.pos.X, a.pos.Y, feet.Z + 52.0f },
                            { px, py, feet.Z + 52.0f },
                            0 /*ECC_WorldStatic*/, a.pawn, a.weapon, edgeChk) && (edgeChk.Flags & 1u) != 0;
                        if (!edgeBlocked) {
                            br.locoState      = LocoState::DropDown;
                            br.locoStateSince = now;
                            br.locoStateUntil = now + 2.65f;
                            br.locoWaypoint   = { px, py, gz };
                            br.locoMoveYaw    = std::atan2(py - a.pos.Y, px - a.pos.X);
                            if (a.stance != 0) CommitBotStanceNow(a.pawn, br, 0, now);
                            moveDirX  = std::cos(br.locoMoveYaw);
                            moveDirY  = std::sin(br.locoMoveYaw);
                            moveScale = 1.0f;
                            break;
                        }
                    }
                }
                if (br.locoState == LocoState::DropDown) break;
            }
        }

        // Sustained stall without a tall wall hit (e.g., low rock snag or steep cliff lip) -> State 2 SlopeDetour
        if (br.stuckSec >= 1.25f && now >= br.locoCooldownAt) {
            enterSlopeDetour(true, std::atan2(moveDirY, moveDirX), br.stuckSec >= 1.85f);
            moveDirX  = std::cos(br.locoMoveYaw);
            moveDirY  = std::sin(br.locoMoveYaw);
            moveScale = 1.0f;
        }
        break;
    }

    case LocoState::SlopeDetour: {
        // Escalation -> State 3 LaneEscape if sustained stall persists
        if (spawnTrapped || br.stuckSec >= 3.5f || (atPartialDeadEnd && br.partialEndSec >= 1.8f)) {
            if (runLaneEscape(std::cos(br.locoMoveYaw), std::sin(br.locoMoveYaw))) return;
            moveDirX  = std::cos(br.locoMoveYaw);
            moveDirY  = std::sin(br.locoMoveYaw);
            moveScale = 1.0f;
            break;
        }

        // Exit back to NavFollow on waypoint arrival or timeout
        if (Dist2D(a.pos, br.locoWaypoint) < 115.0f || now >= br.locoStateUntil) {
            if (now >= br.locoStateUntil && br.stuckSec >= 1.0f) br.sideSign = -br.sideSign;
            br.locoState = LocoState::NavFollow;
            if (steer.valid && !steer.atCorridorEnd) {
                moveDirX  = steer.moveDir.X;
                moveDirY  = steer.moveDir.Y;
                moveScale = br.suppressingSmoke ? 0.36f : std::max(0.35f, steer.speedScale);
            } else if (!computeDirectToGoal(moveDirX, moveDirY, moveScale)) {
                SetBotRunning(a.pawn, br, false);
                return;
            }
            break;
        }

        // Mid-detour re-scan once if wedged on opposite corner before 3.5s LaneEscape
        if ((now - br.locoStateSince) >= 1.40f && br.stuckSec >= 2.15f && now >= br.locoCooldownAt) {
            br.sideSign = -br.sideSign;
            enterSlopeDetour(true, br.locoMoveYaw, true);
        }

        br.locoMoveYaw = std::atan2(br.locoWaypoint.Y - a.pos.Y, br.locoWaypoint.X - a.pos.X);
        moveDirX  = std::cos(br.locoMoveYaw);
        moveDirY  = std::sin(br.locoMoveYaw);
        moveScale = 1.0f;

        // Short slope-parallel bumper glide: ONLY deflect off true vertical walls (ImpactNormal.Z < 0.55f),
        // NEVER deflect sideways off walkable uphill slopes!
        if (traceBudget >= 1) {
            traceBudget--;
            const float wpDist = std::max(105.0f, Dist2D(a.pos, br.locoWaypoint));
            const float endZ = feet.Z + std::clamp((br.locoWaypoint.Z - feet.Z) * (105.0f / wpDist), -95.0f, 105.0f);
            FHitResult_UE425 hb{};
            if (LineTrace(world, { a.pos.X, a.pos.Y, feet.Z + 54.0f },
                          { a.pos.X + moveDirX * 105.0f, a.pos.Y + moveDirY * 105.0f, endZ + 54.0f },
                          2 /*ECC_Pawn*/, a.pawn, a.weapon, hb) &&
                (hb.Flags & 1u) != 0 && hb.ImpactNormal.Z < 0.55f && !HitInfantry(hb)) {
                const float tLen = std::max(0.01f, std::hypot(hb.ImpactNormal.X, hb.ImpactNormal.Y));
                const float tx1 = -hb.ImpactNormal.Y / tLen, ty1 = hb.ImpactNormal.X / tLen;
                const float dot = tx1 * moveDirX + ty1 * moveDirY;
                moveDirX = (dot >= 0.0f) ? tx1 : -tx1;
                moveDirY = (dot >= 0.0f) ? ty1 : -ty1;
                br.locoMoveYaw = std::atan2(moveDirY, moveDirX);
            }
        }
        break;
    }

    case LocoState::LaneEscape: {
        // Step B clean ground-snapped step-over/redeploy if out-of-combat >= 5.2s, spawnTrapped, or in-combat >= 10-12s
        if (now >= br.nextRedeployAt && ((outOfCombat && (br.stuckSec >= 5.2f || spawnTrapped)) || inCombatStepOver)) {
            if (runLaneEscape(std::cos(br.locoMoveYaw), std::sin(br.locoMoveYaw))) return;
        }
        if (Dist2D(a.pos, br.locoWaypoint) < 140.0f || now >= br.locoStateUntil) {
            br.locoState = LocoState::NavFollow;
        }
        // Always steer directly toward the chosen escape ramp br.locoWaypoint (NEVER let stale Detour steer pull back into the trench wall!)
        const float dx = br.locoWaypoint.X - a.pos.X;
        const float dy = br.locoWaypoint.Y - a.pos.Y;
        const float len = std::hypot(dx, dy);
        if (len < 32.0f) {
            br.locoState = LocoState::NavFollow;
            if (!computeDirectToGoal(moveDirX, moveDirY, moveScale)) {
                SetBotRunning(a.pawn, br, false);
                return;
            }
        } else {
            moveDirX  = dx / len;
            moveDirY  = dy / len;
            moveScale = 1.0f;
        }
        break;
    }

    case LocoState::DropDown: {
        if (a.stance != 0) CommitBotStanceNow(a.pawn, br, 0, now);
        const uint8_t curMode = a.moveComp ? *(reinterpret_cast<const uint8_t*>(a.moveComp) + 0x168) : 1u;
        const bool landed = (curMode == 1u) && (feet.Z <= br.locoWaypoint.Z + 55.0f) &&
                            (Dist2D(a.pos, br.locoWaypoint) < 125.0f);
        if (landed || now >= br.locoStateUntil) {
            br.locoState = LocoState::NavFollow;
            if (landed) {
                br.progressAnchorPos = a.pos;
                br.hasProgressAnchor = true;
                br.stuckSec          = 0.0f;
            }
            if (steer.valid && !steer.atCorridorEnd) {
                moveDirX  = steer.moveDir.X;
                moveDirY  = steer.moveDir.Y;
                moveScale = std::max(0.35f, steer.speedScale);
            } else if (!computeDirectToGoal(moveDirX, moveDirY, moveScale)) {
                SetBotRunning(a.pawn, br, false);
                return;
            }
            break;
        }
        const float dx = br.locoWaypoint.X - a.pos.X;
        const float dy = br.locoWaypoint.Y - a.pos.Y;
        const float len = std::hypot(dx, dy);
        if (len > 15.0f) {
            moveDirX  = dx / len;
            moveDirY  = dy / len;
            moveScale = 1.0f;
        } else {
            moveDirX  = std::cos(br.locoMoveYaw);
            moveDirY  = std::sin(br.locoMoveYaw);
            moveScale = 0.85f;
        }
        break;
    }

    case LocoState::VaultOrClimb: {
        // Handled above; if it fell out to NavFollow on first off-mesh attempt, walk gently forward
        if (steer.valid && !steer.atCorridorEnd) {
            moveDirX  = steer.moveDir.X;
            moveDirY  = steer.moveDir.Y;
            moveScale = std::max(0.35f, steer.speedScale);
        } else if (!computeDirectToGoal(moveDirX, moveDirY, moveScale)) {
            SetBotRunning(a.pawn, br, false);
            return;
        }
        break;
    }
    }

    // Direct local tangential repulsion in velocity/steering space (active EVEN inside inHoldZone!):
    // Replaces weak far-goal nudging (~3 deg deflection) with immediate lateral separation while preserving forward progress!
    if (g_cfg.enableDispersion && !br.hasCover && !br.mgSuppressing && br.locoState == LocoState::NavFollow) {
        auto sqRepIt = g_dir.squads.find(SquadKey(a.team, a.platoonIdx));
        const bool isDefRep = (sqRepIt != g_dir.squads.end() && sqRepIt->second.order.role == SquadRole::Defend);
        const float repRad  = isDefRep ? 620.0f : 520.0f;
        const float repRad2 = repRad * repRad;
        float repX = 0.0f, repY = 0.0f;
        int closeCnt = 0;
        g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, [&](const SpatialGrid::Entry& ge) {
            if (!ge.isBot || ge.team != a.team) return;
            const float dx = a.pos.X - ge.x;
            const float dy = a.pos.Y - ge.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 > 4.0f && d2 < repRad2) {
                const float d = std::sqrt(d2);
                const float w = (repRad - d) / repRad;
                repX += (dx / d) * w;
                repY += (dy / d) * w;
                closeCnt++;
            }
        });
        if (closeCnt > 0) {
            const float rLen = std::hypot(repX, repY);
            if (rLen > 0.05f) {
                const float rx = repX / rLen;
                const float ry = repY / rLen;
                // Keep mostly tangential/forward component so repulsion never reverses bots backward into walls!
                const float fwdDot = rx * moveDirX + ry * moveDirY;
                float tx = rx, ty = ry;
                if (fwdDot < -0.25f) {
                    tx -= moveDirX * (fwdDot + 0.25f);
                    ty -= moveDirY * (fwdDot + 0.25f);
                    const float tLen = std::hypot(tx, ty);
                    if (tLen > 0.05f) { tx /= tLen; ty /= tLen; }
                }
                const float blend = std::min(0.55f, 0.22f * static_cast<float>(closeCnt));
                const float bx = moveDirX * (1.0f - blend * 0.45f) + tx * blend;
                const float by = moveDirY * (1.0f - blend * 0.45f) + ty * blend;
                const float bLen = std::hypot(bx, by);
                if (bLen > 0.05f) {
                    moveDirX = bx / bLen;
                    moveDirY = by / bLen;
                }
            }
        }
    }

    const float goalYaw = std::atan2(moveDirY, moveDirX);
    const float bodyYaw = GetActorYawRad(a.pawn);
    if (!br.hasSmoothYaw) {
        br.smoothYaw = cmd.lookAtGoal ? bodyYaw : goalYaw;
        br.hasSmoothYaw = true;
    }
    br.smoothYaw = TurnToward(br.smoothYaw, goalYaw, 6.2f, 13.0f, dt);
    const FVector vel = GetMoveVelocity(a.moveComp);
    const float speed = std::hypot(vel.X, vel.Y);
    const float travelYaw = speed > 45.0f ? std::atan2(vel.Y, vel.X) : br.smoothYaw;
    const float bend = std::abs(WrapAngleRad(goalYaw - bodyYaw));
    const float bodyBend = std::abs(WrapAngleRad(br.smoothYaw - bodyYaw));

    // Movement-to-facing alignment guard in locomotion:
    //   NEVER sprint or fast-jog sideways while facing away from movement velocity!
    bool effLookAtGoal = cmd.lookAtGoal;
    const float refAimYaw = br.hasAimBodyInit ? br.aimYaw : bodyYaw;
    const bool activelyShooting = br.firing || br.isTargeting || br.burstFollowThrough ||
                                  br.atEngaging || br.mgSuppressing || br.autoSuppressing || br.suppressingSmoke;
    const bool fightingCloseThreat = !br.urgentRushing && (br.targetPawn != nullptr) && (br.targetDist < 3500.0f);
    if (!effLookAtGoal) {
        const float moveRefYaw      = (speed > 45.0f) ? travelYaw : br.smoothYaw;
        const float desiredMoveDiff = std::abs(WrapAngleRad(br.desiredYaw - moveRefYaw));
        const float curAimMoveDiff  = (speed > 45.0f) ? std::abs(WrapAngleRad(refAimYaw - travelYaw)) : 0.0f;
        const float angDiff         = std::max(desiredMoveDiff, curAimMoveDiff);
        if (br.isRunning || (!activelyShooting && angDiff > 0.45f) || angDiff > 1.25f) {
            if (fightingCloseThreat && activelyShooting) {
                // Actually firing/ADS at a close threat (<35m): drop sprint and step slowly or halt cleanly
                SetBotRunning(a.pawn, br, false);
                if (desiredMoveDiff > 0.95f) {
                    if (br.targetDist < 1600.0f || speed > 110.0f) {
                        moveScale = 0.0f;
                    } else {
                        moveScale = std::min(moveScale, 0.36f);
                    }
                } else {
                    moveScale = std::min(moveScale, 0.42f);
                }
            } else {
                // Advancing / jogging without actively firing: ALWAYS face strictly where you run!
                effLookAtGoal      = true;
                br.squadContactAim = false;
                br.alertAdsScan    = false;
            }
        } else if (desiredMoveDiff > 0.45f) {
            // Deliberate tactical strafe while actively shooting/ADS: cap speed so legs match stance cleanly
            SetBotRunning(a.pawn, br, false);
            moveScale = std::min(moveScale, 0.42f);
        }
    }

    if (effLookAtGoal) {
        // Look straight along movement heading; pivot cleanly before accelerating into sharp corners (>55 deg)!
        const float lead = speed > 85.0f && bend < 0.85f ? 0.38f : 1.0f;
        br.desiredYaw = WrapAngleRad(travelYaw + lead * WrapAngleRad(br.smoothYaw - travelYaw));
        br.desiredPitch = 0.0f;
        if (bend > 1.05f) {
            moveScale = 0.0f;
        } else if (bend > 0.55f) {
            moveScale *= std::clamp((1.15f - bend) / 0.65f, 0.0f, 1.0f);
        }
    } else {
        moveScale = std::min(moveScale, activelyShooting ? 0.48f : 0.72f); // controlled tactical movement while aiming
    }
    const float remaining = Dist2D(a.pos, cmd.goal);
    if (remaining < 70.0f) {
        moveScale = 0.0f;
    } else if (remaining < 280.0f) {
        moveScale *= std::clamp(remaining / 280.0f, 0.45f, 1.0f);
    }
    // Low-speed deadzone: cleanly enter native Idle (speed = 0) instead of zombie-shuffling at 8..16 cm/s!
    // (0.36f gentle tactical backpedal survives while <0.35f snaps cleanly to Idle.)
    if (moveScale < 0.35f) {
        moveScale = 0.0f;
    }

    // Enter sprint only after a sustained straight run aligned with HLL's native forward cone (0x00BD1200)
    // and enforce 0.85s re-entry cooldown (br.nextSprintAt) to prevent sprint-jog-sprint arm flapping.
    const float aimGoalDiff = std::abs(WrapAngleRad(refAimYaw - br.smoothYaw));
    const bool canSprintNow = br.isRunning || (now >= br.nextSprintAt);
    const bool sprintable = canSprintNow && cmd.wantSprint && effLookAtGoal && !br.isTargeting &&
        a.stance == 0 && br.stance == 0 && remaining > (br.isRunning ? 380.0f : 650.0f) &&
        bodyBend < (br.isRunning ? 0.52f : 0.32f) && aimGoalDiff < 0.70f &&
        moveScale >= (br.isRunning ? 0.58f : 0.78f) &&
        speed > (br.isRunning ? 110.0f : 155.0f);
    if (!sprintable) {
        SetBotRunning(a.pawn, br, false);
    } else {
        if (br.sprintSince < 0.0f) br.sprintSince = now;
        if (now - br.sprintSince >= 0.28f) SetBotRunning(a.pawn, br, true);
    }
    if (moveScale <= 0.0f) {
        br.inputScale = (br.inputScale < 0.28f) ? 0.0f : std::max(0.0f, br.inputScale - 12.0f * dt);
    } else {
        if (br.inputScale < 0.34f) br.inputScale = 0.36f; // clean launch out of Idle
        br.inputScale += std::clamp(moveScale - br.inputScale, -7.0f * dt, 5.5f * dt);
    }
    if (br.inputScale >= 0.30f)
        AddBotMovementInput(a.pawn, { std::cos(br.smoothYaw), std::sin(br.smoothYaw), 0.0f }, br.inputScale);
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...)) {
    g_base = gameBase;
    g_log  = logFn;
    g_ready = false;
    g_buildTarget = HLLBuild::DetectModuleTarget(gameBase);
    if (g_buildTarget == HLLBuild::Target::Unknown) {
        if (g_log) g_log("HLLAI::Init FAILED: unsupported game binary (PE header mismatch)!");
        return false;
    }

    const bool ok =
        CheckSig(kRva_SetRunning,       kSig_SetRunning,      sizeof(kSig_SetRunning)) &&
        CheckSig(kRva_SetTargeting,     kSig_SetTargeting,    sizeof(kSig_SetTargeting)) &&
        CheckSig(kRva_OnRep_Stance,     kSig_OnRep_Stance,    sizeof(kSig_OnRep_Stance)) &&
        CheckSig(kRva_SetMoveBlocked,   kSig_SetMoveBlocked,  sizeof(kSig_SetMoveBlocked)) &&
        CheckSig(kRva_VaultScan,        kSig_VaultScan,       sizeof(kSig_VaultScan)) &&
        CheckSig(kRva_VaultCan,         kSig_VaultCan,        sizeof(kSig_VaultCan)) &&
        CheckSig(kRva_StartVault,       kSig_StartVault,      sizeof(kSig_StartVault)) &&
        CheckSig(kRva_LineTrace,        kSig_LineTrace,       sizeof(kSig_LineTrace)) &&
        CheckSig(kRva_WeapStartFire,    kSig_WeapStartFire,   sizeof(kSig_WeapStartFire)) &&
        CheckSig(kRva_WeapStopFire,     kSig_WeapStopFire,    sizeof(kSig_WeapStopFire)) &&
        CheckSig(kRva_WeapMeleeHitNotify, kSig_WeapMeleeHitNotify, sizeof(kSig_WeapMeleeHitNotify)) &&
        CheckSig(kRva_WeapHandleFiring, kSig_WeapHandleFiring,sizeof(kSig_WeapHandleFiring)) &&
        CheckSig(kRva_WeapHasAmmo,      kSig_WeapHasAmmo,     sizeof(kSig_WeapHasAmmo)) &&
        CheckSig(kRva_WeapGetAmmoInClip,kSig_WeapGetAmmo,     sizeof(kSig_WeapGetAmmo)) &&
        CheckSig(kRva_WeakObjGet,       kSig_WeakObjGet,      sizeof(kSig_WeakObjGet)) &&
        CheckSig(kRva_BotStaticClass,   kSig_BotStaticClass,  sizeof(kSig_BotStaticClass)) &&
        CheckSig(kRva_K2_SetActorLocation, kSig_K2SetActorLoc, sizeof(kSig_K2SetActorLoc)) &&
        CheckSig(kRva_BotFaceRotation,  kSig_BotFaceRotation, sizeof(kSig_BotFaceRotation)) &&
        CheckSig(kRva_CharFaceRotation, kSig_CharFaceRotation, sizeof(kSig_CharFaceRotation)) &&
        CheckSig(kRva_CMCSetWantsProne, kSig_CMCSetWantsProne, sizeof(kSig_CMCSetWantsProne)) &&
        CheckSig(kRva_Anim3PStaticClass, kSig_Anim3PStaticClass, sizeof(kSig_Anim3PStaticClass)) &&
        CheckSig(kRva_Anim3PNativeInit,  kSig_Anim3PNativeInit,  sizeof(kSig_Anim3PNativeInit)) &&
        CheckSig(kRva_Anim3POnWeaponChanged, kSig_Anim3POnWeaponChanged, sizeof(kSig_Anim3POnWeaponChanged)) &&
        CheckSig(kRva_Anim3PStartVault, kSig_Anim3PStartVault, sizeof(kSig_Anim3PStartVault)) &&
        CheckSig(kRva_Anim3PFinishVault, kSig_Anim3PFinishVault, sizeof(kSig_Anim3PFinishVault)) &&
        CheckSig(kRva_EndVaulting,      kSig_EndVaulting,      sizeof(kSig_EndVaulting)) &&
        CheckSig(kRva_GrenadeWeapClass, kSig_GrenadeWeapClass, sizeof(kSig_GrenadeWeapClass)) &&
        CheckSig(kRva_ReleaseGrenadeThrow, kSig_ReleaseGrenadeThrow, sizeof(kSig_ReleaseGrenadeThrow)) &&
        CheckSig(kRva_SmokeEffectClass, kSig_SmokeEffectClass, sizeof(kSig_SmokeEffectClass)) &&
        CheckSig(kRva_CharEquipWeapon,  kSig_CharEquipWeapon,  sizeof(kSig_CharEquipWeapon)) &&
        CheckSig(kRva_WeapProjStaticClass,      kSig_WeapProjStaticClass,      sizeof(kSig_WeapProjStaticClass)) &&
        CheckSig(kRva_WeapTravelStaticClass,    kSig_WeapTravelStaticClass,    sizeof(kSig_WeapTravelStaticClass)) &&
        CheckSig(kRva_WeapBallisticStaticClass, kSig_WeapBallisticStaticClass, sizeof(kSig_WeapBallisticStaticClass)) &&
        CheckSig(kRva_ShooterProjStaticClass,   kSig_ShooterProjStaticClass,   sizeof(kSig_ShooterProjStaticClass)) &&
        CheckSig(kRva_ProjMoveStaticClass,      kSig_ProjMoveStaticClass,      sizeof(kSig_ProjMoveStaticClass)) &&
        CheckSig(kRva_HllBulletStaticClass,     kSig_HllBulletStaticClass,     sizeof(kSig_HllBulletStaticClass)) &&
        CheckSig(kRva_GetActorBounds,           kSig_GetActorBounds,           sizeof(kSig_GetActorBounds)) &&
        CheckSig(kRva_WeapCanFire,              kSig_WeapCanFire,              sizeof(kSig_WeapCanFire)) &&
        CheckSig(kRva_WeapCanReload,            kSig_WeapCanReload,            sizeof(kSig_WeapCanReload)) &&
        CheckSig(kRva_WeapStartReload,          kSig_WeapStartReload,          sizeof(kSig_WeapStartReload)) &&
        CheckSig(kRva_WeapGetCurrentAmmo,       kSig_WeapGetCurrentAmmo,       sizeof(kSig_WeapGetCurrentAmmo)) &&
        CheckSig(kRva_WeapIsReloading,          kSig_WeapIsReloading,          sizeof(kSig_WeapIsReloading)) &&
        CheckSig(kRva_WeapGetMuzzleLoc,         kSig_WeapGetMuzzleLoc,         sizeof(kSig_WeapGetMuzzleLoc)) &&
        CheckSig(kRva_MoveCompGetGravityZ,      kSig_MoveCompGetGravityZ,      sizeof(kSig_MoveCompGetGravityZ)) &&
        CheckSig(kRva_ActorSetTickEnabled,      kSig_ActorSetTickEnabled,      sizeof(kSig_ActorSetTickEnabled)) &&
        CheckSig(kRva_ActorIsTickEnabled,       kSig_ActorIsTickEnabled,       sizeof(kSig_ActorIsTickEnabled)) &&
        CheckSig(kRva_CompSetTickEnabled,       kSig_CompSetTickEnabled,       sizeof(kSig_CompSetTickEnabled)) &&
        CheckSig(kRva_PrimSetCastShadow,        kSig_PrimSetCastShadow,        sizeof(kSig_PrimSetCastShadow)) &&
        CheckSig(kRva_SkinnedSetForcedLOD,      kSig_SkinnedSetForcedLOD,      sizeof(kSig_SkinnedSetForcedLOD)) &&
        *reinterpret_cast<const uintptr_t*>(gameBase + ResolveRva(kRva_VSlot_BotFaceRotation)) == gameBase + ResolveRva(kRva_BotFaceRotation);

    if (!ok) {
        if (g_log) g_log("HLLAI::Init FAILED: one or more native AI signatures mismatched!");
        return false;
    }

    g_fnSetRunning    = reinterpret_cast<FnSetRunning>(g_base + ResolveRva(kRva_SetRunning));
    g_fnSetTargeting  = reinterpret_cast<FnSetTargeting>(g_base + ResolveRva(kRva_SetTargeting));
    g_fnOnRepStance   = reinterpret_cast<FnOnRepStance>(g_base + ResolveRva(kRva_OnRep_Stance));
    g_fnSetMoveBlocked= reinterpret_cast<FnSetMoveBlocked>(g_base + ResolveRva(kRva_SetMoveBlocked));
    g_fnVaultScan     = reinterpret_cast<FnVaultScan>(g_base + ResolveRva(kRva_VaultScan));
    g_fnVaultCan      = reinterpret_cast<FnVaultCan>(g_base + ResolveRva(kRva_VaultCan));
    g_fnStartVault    = reinterpret_cast<FnStartVault>(g_base + ResolveRva(kRva_StartVault));
    g_fnLineTrace     = reinterpret_cast<FnLineTrace>(g_base + ResolveRva(kRva_LineTrace));
    g_defaultResp     = reinterpret_cast<const void*>(g_base + ResolveRva(kRva_DefaultRespParam));
    g_fnWeapStartFire = reinterpret_cast<FnWeapStartFire>(g_base + ResolveRva(kRva_WeapStartFire));
    g_fnWeapStopFire  = reinterpret_cast<FnWeapStopFire>(g_base + ResolveRva(kRva_WeapStopFire));
    g_fnWeapMeleeHitNotify = reinterpret_cast<FnWeapVoid>(g_base + ResolveRva(kRva_WeapMeleeHitNotify));
    g_fnWeapHandleFiring = reinterpret_cast<FnWeapVoid>(g_base + ResolveRva(kRva_WeapHandleFiring));
    g_fnWeapHasAmmo   = reinterpret_cast<FnWeapBool>(g_base + ResolveRva(kRva_WeapHasAmmo));
    g_fnWeapGetAmmo   = reinterpret_cast<FnWeapGetAmmo>(g_base + ResolveRva(kRva_WeapGetAmmoInClip));
    g_fnWeakObjGet    = reinterpret_cast<FnWeakObjGet>(g_base + ResolveRva(kRva_WeakObjGet));
    g_fnBotClass      = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_BotStaticClass));
    g_fnCharClass     = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_CharStaticClass));
    g_fnPSClass       = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_PSStaticClass));
    g_fnWeapClass     = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_WeaponStaticClass));
    g_fnSetActorLoc   = reinterpret_cast<FnK2SetActorLoc>(g_base + ResolveRva(kRva_K2_SetActorLocation));
    g_fnFaceRotation  = reinterpret_cast<FnFaceRotation>(g_base + ResolveRva(kRva_BotFaceRotation));
    g_fnCharFaceRotation = reinterpret_cast<FnFaceRotation>(g_base + ResolveRva(kRva_CharFaceRotation));
    g_fnCMCSetWantsProne = reinterpret_cast<FnCMCSetWantsProne>(g_base + ResolveRva(kRva_CMCSetWantsProne));
    g_fnAnim3PClass      = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_Anim3PStaticClass));
    g_fnAnim3PNativeInit = reinterpret_cast<FnAnim3PNativeInit>(g_base + ResolveRva(kRva_Anim3PNativeInit));
    g_fnAnim3PWeapChange = reinterpret_cast<FnAnim3PWeapChange>(g_base + ResolveRva(kRva_Anim3POnWeaponChanged));
    g_fnAnim3PStartVault  = reinterpret_cast<FnAnim3PStartVault>(g_base + ResolveRva(kRva_Anim3PStartVault));
    g_fnAnim3PFinishVault = reinterpret_cast<FnAnim3PFinishVault>(g_base + ResolveRva(kRva_Anim3PFinishVault));
    g_fnEndVaulting      = reinterpret_cast<FnEndVaulting>(g_base + ResolveRva(kRva_EndVaulting));
    g_fnGrenadeWeapClass = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_GrenadeWeapClass));
    g_fnReleaseGrenadeThrow = reinterpret_cast<FnReleaseGrenade>(g_base + ResolveRva(kRva_ReleaseGrenadeThrow));
    g_fnSmokeEffectClass = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_SmokeEffectClass));
    g_fnCharEquipWeapon  = reinterpret_cast<FnCharEquipWeapon>(g_base + ResolveRva(kRva_CharEquipWeapon));
    g_fnWeapProjClass      = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_WeapProjStaticClass));
    g_fnWeapTravelClass    = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_WeapTravelStaticClass));
    g_fnWeapBallisticClass = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_WeapBallisticStaticClass));
    g_fnShooterProjClass   = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_ShooterProjStaticClass));
    g_fnProjMoveClass      = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_ProjMoveStaticClass));
    g_fnHllBulletClass     = reinterpret_cast<FnStaticClass>(g_base + ResolveRva(kRva_HllBulletStaticClass));
    g_fnGetActorBounds     = reinterpret_cast<FnGetActorBounds>(g_base + ResolveRva(kRva_GetActorBounds));
    g_fnWeapCanFire        = reinterpret_cast<FnWeapBool>(g_base + ResolveRva(kRva_WeapCanFire));
    g_fnWeapCanReload      = reinterpret_cast<FnWeapBool>(g_base + ResolveRva(kRva_WeapCanReload));
    g_fnWeapStartReload    = reinterpret_cast<FnWeapStartReload>(g_base + ResolveRva(kRva_WeapStartReload));
    g_fnWeapGetCurrentAmmo = reinterpret_cast<FnWeapGetAmmo>(g_base + ResolveRva(kRva_WeapGetCurrentAmmo));
    g_fnWeapIsReloading    = reinterpret_cast<FnWeapBool>(g_base + ResolveRva(kRva_WeapIsReloading));
    g_fnWeapGetMuzzleLoc   = reinterpret_cast<FnWeapGetMuzzleLoc>(g_base + ResolveRva(kRva_WeapGetMuzzleLoc));
    g_fnMoveCompGetGravityZ= reinterpret_cast<FnMoveCompGetGravZ>(g_base + ResolveRva(kRva_MoveCompGetGravityZ));
    g_fnActorSetTickEnabled= reinterpret_cast<FnActorSetTickEn>(g_base + ResolveRva(kRva_ActorSetTickEnabled));
    g_fnActorIsTickEnabled = reinterpret_cast<FnActorIsTickEn>(g_base + ResolveRva(kRva_ActorIsTickEnabled));
    g_fnPrimSetCastShadow  = reinterpret_cast<FnSetCastShadow>(g_base + ResolveRva(kRva_PrimSetCastShadow));
    g_fnSkinnedSetForcedLOD= reinterpret_cast<FnSetForcedLOD>(g_base + ResolveRva(kRva_SkinnedSetForcedLOD));

    HLLNav::Init(&NavWorldTraceCallback, logFn);
    HLLNav::SetVehicleTraceCallback(&NavVehicleTraceCallback);
    InitFlankGrReqPath();
    ClearFlankGrReqFile();
    ClearDefGrRespawnReqFile();
    g_ready = true;
    if (g_log) g_log("HLLAI::Init PASS [%s]: Native C++ AI Engine ready (Recast+Detour+DetourCrowd+UE4FPS_AI+3PVaultStartStop+Smoke)", HLLBuild::TargetName(g_buildTarget));
    return true;
}

void Reset() {
    g_lastWorld         = nullptr;
    g_lastGameState     = nullptr;
    g_nextDiagAt        = 0.0f;
    g_botActiveSeconds  = 0.0;
    g_simTime           = 0.0f;
    g_lastTickWorldTime = -1.0f;
    g_loggedFirstBots   = false;
    g_atAbortLogs       = 0;
    g_atEquipLogs       = 0;
    g_atGateLogs        = 0;
    g_atNoFireLogs      = 0;
    g_atUnkWeapLogs     = 0;
    g_zDropLogs         = 0;
    g_vaultDiagLogs     = 0;
    g_autoBurstDiagLogs = 0;
    g_fallDamageCurve   = nullptr;
    g_botCdoMeshFixed   = false;
    g_humanFeetGap      = 0.0f;
    g_humanFiring       = false;
    g_cachedHumanPos    = {};
    g_hasCachedHumanPos = false;
    g_cachedHumanPositions.clear();
    g_cachedHumanCamFwdX = 1.0f;
    g_cachedHumanCamFwdY = 0.0f;
    g_spatialGrid.Clear();
    g_nextBotSlot       = 0;
    g_sigTierCounts[0] = g_sigTierCounts[1] = g_sigTierCounts[2] = g_sigTierCounts[3] = 0;
    g_uroEnabledCount  = 0;
    g_sigGov.Reset();
    g_bots.clear();
    g_zombieTargetClaims.clear();
    g_zombieKillLogs = 0;
    g_infFireReq[0] = g_infFireReq[1] = g_infFireReq[2] = InfantryFireRequest{};
    g_tankAtReq[0]  = g_tankAtReq[1]  = g_tankAtReq[2]  = TankAtHelpRequest{};
    g_actorLastFiredAt.clear();
    g_weaponRoleTagCache.clear();
    g_flankGrReqSeq = 0;
    ClearFlankGrReqFile();
    g_defGrRespawnReqSeq = 0;
    ClearDefGrRespawnReqFile();
    g_smokeFirstSeen.clear();
    g_activeSmokes.clear();
    g_pendingSmokeTargets = {};
    g_pendingSmokeHead = 0;
    g_nextSmokeScanAt = 0.0f;
    g_teamNextSmokeAt[0] = g_teamNextSmokeAt[1] = g_teamNextSmokeAt[2] = 0.0f;
    g_activeGarrisons.clear();
    g_nextGarrisonScanAt = 0.0f;
    for (int t = 0; t < 3; ++t) g_enemyGrIntel[t] = {};
    g_recentFrags = {};
    g_recentFragHead = 0;
    g_pendingAtShots.clear();
    g_loggedAtBallistics.clear();
    g_sectorGroundCache.clear();
    g_dir = DirectorState{};
    g_stats = Stats{};
    HLLNav::Reset();
}

bool PlaceActorNear(void* actor, const float* pos, int attempt) {
    if (!g_ready || !pos || !IsValidUObject(actor) || !g_fnSetActorLoc) return false;
    void* world = GetActorWorld(actor);
    if (!IsValidUObject(world)) return false;
    float hh = 92.0f;
    void* cap = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(actor) + 0x290);
    if (IsValidUObject(cap)) {
        const float v = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410);
        if (std::isfinite(v) && v > 20.0f && v < 200.0f) hh = v;
    }

    // Ground-snap reference Z first (up to 80m downward for high El Alamein HQ/spawn markers!)
    float baseZ = pos[2];
    bool  hasBaseGround = false;
    {
        float bgz = 0.0f, bnz = 0.0f;
        if (GroundHeightAt(world, actor, pos[0], pos[1], pos[2] + 1500.0f, 8000.0f, bgz, bnz) && bnz >= 0.70f) {
            baseZ = bgz;
            hasBaseGround = true;
        }
    }

    for (int k = 0; k < 10; ++k) {
        const float ang = static_cast<float>(attempt * 3 + k) * 0.7853982f;
        const float r = (k == 0 && attempt <= 1) ? 260.0f : 260.0f + 70.0f * static_cast<float>(k);
        const float x = pos[0] + std::cos(ang) * r;
        const float y = pos[1] + std::sin(ang) * r;
        float gz = 0.0f, nz = 0.0f;
        if (!GroundHeightAt(world, actor, x, y, baseZ + 1200.0f, 7000.0f, gz, nz)) continue;
        if (nz < 0.74f || (hasBaseGround && std::fabs(gz - baseZ) > 650.0f)) continue;
        FHitResult_UE425 head{};
        if (LineTrace(world, { x, y, gz + 20.0f }, { x, y, gz + hh * 2.0f + 10.0f }, 0, actor, nullptr, head) &&
            (head.Flags & 1u) != 0) continue;                 // no headroom
        const FVector np{ x, y, gz + hh + 4.0f };
        FHitResult_UE425 dummy{};
        g_fnSetActorLoc(actor, &np, false, &dummy, true);
        return true;
    }

    // Verified center / offset / NavMesh floor fallbacks — NEVER teleport airborne without a walkable floor!
    float fgz = baseZ, fnz = 0.0f;
    if (GroundHeightAt(world, actor, pos[0], pos[1], baseZ + 1500.0f, 8000.0f, fgz, fnz) && fnz >= 0.72f) {
        const FVector np{ pos[0], pos[1], fgz + hh + 6.0f };
        FHitResult_UE425 dummy{};
        g_fnSetActorLoc(actor, &np, false, &dummy, true);
        return true;
    }
    const float fx = pos[0] + 250.0f, fy = pos[1];
    if (GroundHeightAt(world, actor, fx, fy, baseZ + 1500.0f, 8000.0f, fgz, fnz) && fnz >= 0.72f) {
        const FVector np{ fx, fy, fgz + hh + 6.0f };
        FHitResult_UE425 dummy{};
        g_fnSetActorLoc(actor, &np, false, &dummy, true);
        return true;
    }
    HLLNav::Vec3 navFallback{};
    if (HLLNav::ProjectToNavMesh({ pos[0], pos[1], baseZ }, 1600.0f, 5000.0f, navFallback) &&
        GroundHeightAt(world, actor, navFallback.X, navFallback.Y, navFallback.Z + 800.0f, 3000.0f, fgz, fnz) &&
        fnz >= 0.72f) {
        const FVector np{ navFallback.X, navFallback.Y, fgz + hh + 6.0f };
        FHitResult_UE425 dummy{};
        g_fnSetActorLoc(actor, &np, false, &dummy, true);
        return true;
    }
    return false;
}

void GuardBotOnMovementModeChanged(void* botPawn) {
    if (!g_ready || !IsValidUObject(botPawn)) return;
    auto* p = reinterpret_cast<uint8_t*>(botPawn);
    void*& curve = *reinterpret_cast<void**>(p + 0xFB0);
    if (curve == nullptr) {
        if (IsValidUObject(g_fallDamageCurve)) {
            curve = g_fallDamageCurve;
        } else {
            // Force FallStartZ (+0xFAC) far below CurrentZ so 0x00BDC0E0 skips FallDamageCurve dereference!
            *reinterpret_cast<float*>(p + 0xFAC) = -1e9f;
        }
    }
}

void PostBotTick(void* botPawn) {
    if (!g_ready || !g_cfg.enabled || !IsValidUObject(botPawn)) return;
    auto* p = reinterpret_cast<uint8_t*>(botPawn);
    if (*(p + 0xAB4) != 2) return; // living bots only (ragdolls keep native LOD/URO)

    *reinterpret_cast<uint32_t*>(p + 0x132C) &= ~1u; // never pause character anim on living bots

    void* m = *reinterpret_cast<void**>(p + 0x288);
    if (!IsValidUObject(m)) m = nullptr;
    auto* mb = reinterpret_cast<uint8_t*>(m);

    // Re-enable native UE4 URO (+0x598 bit 0x02) for distant bots when PerfAnimRate >= 1;
    // keep URO cleared for bots <65m or when PerfAnimRate == 0 (60Hz smooth visible animation)!
    const auto botIt = g_bots.find(botPawn);
    const bool allowUro = (g_cfg.perf.animRate >= 1) && (botIt != g_bots.end()) && botIt->second.wantBodyUro;

    auto syncMeshUro = [&](void* comp, bool syncAnim) {
        if (!IsValidUObject(comp)) return;
        auto* cm = reinterpret_cast<uint8_t*>(comp);
        if (allowUro) {
            *(cm + 0x598) |= 0x02u;        // native UE4 URO enabled at distance
        } else {
            *(cm + 0x598) &= ~0x02u;       // defeat 50m URO overwrite close-up / animRate==0
        }
        *(cm + 0x70B) &= ~(0x80u | 0x40u); // bPauseAnims = false, bNoSkeletonUpdate = false
        if (syncAnim && mb && g_fnAnim3PClass) {
            void* animInst = *reinterpret_cast<void**>(cm + 0x640);
            if (IsValidUObject(animInst) && IsA(animInst, g_fnAnim3PClass())) {
                auto* ab = reinterpret_cast<uint8_t*>(animInst);
                *(ab + 0x2D0) = *(mb + 0x168); // CharacterMovementMode
                *(ab + 0x2D1) = *(mb + 0x169); // CharacterCustomMovementMode
            }
        }
    };

    syncMeshUro(*reinterpret_cast<void**>(p + 0x280), true);  // Mesh (3P body)
    syncMeshUro(*reinterpret_cast<void**>(p + 0x5C0), false); // HeadMesh
    void* weap = *reinterpret_cast<void**>(p + 0x610);
    if (IsValidUObject(weap)) {
        syncMeshUro(*reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(weap) + 0x400), false); // Weapon Mesh3P
    }
}

void RestoreCorpseMeshForRagdoll(void* botPawn) {
    if (!g_ready || !IsValidUObject(botPawn)) return;
    auto* pb = reinterpret_cast<uint8_t*>(botPawn);
    if (*(pb + 0xAB4) != 0u) return; // dead corpses only

    void* goreComp = *reinterpret_cast<void**>(pb + 0x10B8);
    const bool isGoreMesh = IsValidUObject(goreComp) &&
                            ((*(reinterpret_cast<const uint8_t*>(goreComp) + 0xB8) & 0x02u) != 0);

    void* bodyMesh = *reinterpret_cast<void**>(pb + 0x280);
    if (IsValidUObject(bodyMesh)) {
        auto* bm = reinterpret_cast<uint8_t*>(bodyMesh);
        // Force LOD0 (1) on dismembered GoreMesh so welded LOD2/LOD3 cut seams never stretch limbs at any distance;
        // restore Auto LOD (0) on intact ragdolls.
        const int32_t wantLod = isGoreMesh ? 1 : 0;
        if (g_fnSkinnedSetForcedLOD && *reinterpret_cast<const int32_t*>(bm + 0x540) != wantLod) {
            g_fnSkinnedSetForcedLOD(bodyMesh, wantLod);
        }
        *(bm + HLLSig::kOff_SkinnedMesh_VisAnimOpt) = 0u; // AlwaysTickPoseAndRefreshBones
        *reinterpret_cast<float*>(bm + HLLSig::kOff_Comp_TickInterval) = 0.0f;
        *(bm + HLLSig::kOff_SkinnedMesh_UroByte) &= static_cast<uint8_t>(~HLLSig::kBit_SkinnedMesh_EnableURO);
        *(bm + HLLSig::kOff_SkelMesh_PauseFlags) &= static_cast<uint8_t>(~HLLSig::kBits_SkelMesh_NoAnimUpdate);
    }

    void* headMesh = *reinterpret_cast<void**>(pb + 0x5C0);
    if (IsValidUObject(headMesh)) {
        auto* hm = reinterpret_cast<uint8_t*>(headMesh);
        if (g_fnSkinnedSetForcedLOD && *reinterpret_cast<const int32_t*>(hm + 0x540) != 0) {
            g_fnSkinnedSetForcedLOD(headMesh, 0);
        }
        *(hm + HLLSig::kOff_SkinnedMesh_VisAnimOpt) = 0u;
        *reinterpret_cast<float*>(hm + HLLSig::kOff_Comp_TickInterval) = 0.0f;
        *(hm + HLLSig::kOff_SkinnedMesh_UroByte) &= static_cast<uint8_t>(~HLLSig::kBit_SkinnedMesh_EnableURO);
    }
}

bool ShouldBlockMoveNone(void* moveComp, uint8_t newMode) {
    if (!g_ready || !g_cfg.enabled || newMode != 0 || !IsValidUObject(moveComp)) return false;
    void* owner = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(moveComp) + 0x148);
    if (!IsValidUObject(owner) || !g_fnBotClass || !IsA(owner, g_fnBotClass())) return false;
    const auto* p = reinterpret_cast<const uint8_t*>(owner);
    const uint8_t healthState = *(p + 0xAB4);
    const void* seat = *reinterpret_cast<void* const*>(p + 0x1058);
    if (healthState == 2 && seat == nullptr) {
        g_stats.moveNoneBlocked++;
        return true;
    }
    return false;
}

void Tick(void* gameState, float deltaSeconds) {
    if (!g_ready || !g_cfg.enabled || !IsValidUObject(gameState)) return;

    void* world = GetActorWorld(gameState);
    if (!IsValidUObject(world)) return;

    const float worldTime = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520);
    const bool worldTimeReset = std::isfinite(worldTime) && g_lastTickWorldTime > 5.0f && worldTime < g_lastTickWorldTime - 2.0f;
    if (world != g_lastWorld || gameState != g_lastGameState || worldTimeReset) {
        if (g_lastWorld != nullptr || g_lastGameState != nullptr || worldTimeReset) {
            Reset();
        }
        g_lastWorld     = world;
        g_lastGameState = gameState;
        if (g_log) {
            g_log("HLLAI: New map detected (World=0x%p GS=0x%p t=%.1f), AI & NavMesh state reset",
                world, gameState, std::isfinite(worldTime) ? worldTime : -1.0f);
        }
    }

    // Per-frame deduplication (OnListenServerGameStateFrame can fire from both GameState::Tick & SPC::Tick)
    if (std::isfinite(worldTime) && worldTime > 0.0f && worldTime == g_lastTickWorldTime) {
        return;
    }
    // Use exact World->TimeSeconds delta when available (keeps g_simTime, stFlips, shortProne, stuckSec, atReloads
    // 1:1 synced with dilated game-time under TimeDilation 2.0..4.0x even at 20..30 FPS!)
    float rawDt = std::isfinite(deltaSeconds) ? deltaSeconds : 0.016f;
    if (std::isfinite(worldTime) && g_lastTickWorldTime >= 0.0f && worldTime > g_lastTickWorldTime) {
        const float wdt = worldTime - g_lastTickWorldTime;
        if (wdt > 0.0005f && wdt < 0.50f) rawDt = wdt;
    }
    g_lastTickWorldTime = worldTime;

    const float dt = std::clamp(rawDt, 0.001f, 0.25f);
    g_simTime += dt;
    const float now = g_simTime;
    g_stats.ticks++;

    void* botClass  = g_fnBotClass  ? g_fnBotClass()  : nullptr;
    void* charClass = g_fnCharClass ? g_fnCharClass() : nullptr;
    void* psClass   = g_fnPSClass   ? g_fnPSClass()   : nullptr;
    void* weapClass = g_fnWeapClass ? g_fnWeapClass() : nullptr;
    if (!botClass || !charClass || !psClass) return;

    const float worldDelta = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + HLLSig::kOff_World_DeltaTimeSeconds);

    // 1. Collect all living characters, build 16m SpatialGrid, prune dead bots in O(1), assign squads & director
    static std::vector<LivingActor> actors;
    actors.clear();
    actors.reserve(300);

    auto* gs = reinterpret_cast<uint8_t*>(gameState);
    FVector humanPos{};
    bool hasHumanPos = false;
    int activeBotCount = 0;

    {
        HLLPerf::ScopedTimer tGrid(HLLPerf::Section::InfGrid);
        g_spatialGrid.Clear();

        auto tryAddPawn = [&](void* pawn, bool forceBotFlag) {
            if (!IsValidUObject(pawn) || !IsA(pawn, charClass)) return;
            if (g_spatialGrid.ContainsPawn(pawn)) return;

            auto* p = reinterpret_cast<uint8_t*>(pawn);
            const uint8_t hs = *(p + 0xAB4);
            float hp = *reinterpret_cast<const float*>(p + 0xAA4);
            if (hs != 2 || hp <= 0.0f) return;
            // Skip any human soldier currently hidden/paused in native OBS AdminCam ([pawn + 0x1458] & 1)
            {
                void* pCls = *reinterpret_cast<void* const*>(p + 0x10);
                if (IsValidUObject(pCls) &&
                    *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pCls) + 0x58) >= 0x1460 &&
                    ((*(p + 0x1458)) & 1u) != 0u) {
                    return;
                }
            }

            void* ps = *reinterpret_cast<void**>(p + 0x240);
            if (!IsValidUObject(ps) || !IsA(ps, psClass)) return;
            const auto* psb = reinterpret_cast<const uint8_t*>(ps);
            const uint8_t team = *(psb + 0x4B4);
            if (team != 1 && team != 2) return;

            FVector pos{};
            if (!GetActorLocation(pawn, pos)) return;

            const bool isBot = forceBotFlag || (((*(psb + 0x22A)) & 0x08u) != 0) || IsA(pawn, botClass);
            if (*reinterpret_cast<void**>(p + 0x1058) != nullptr) {
                // Seated in a vehicle: still record human reference position for LOD/significance, skip infantry pool
                if (!isBot) {
                    humanPos = pos;
                    hasHumanPos = true;
                }
                return;
            }

            const uint8_t psRole = *(psb + 0x4B5);
            // Tank crew bots (Crewman=11, TankCommander=12) belong exclusively to the dedicated AI Tank Crew pool;
            // never mix them into the infantry roster or DetourCrowd foot-locomotion!
            if (isBot && (psRole == 11 || psRole == 12)) return;
            if (isBot && g_bots.find(pawn) == g_bots.end() && hp >= 99.99f && hp <= 100.01f &&
                IsA(pawn, botClass) && g_cfg.botHealth != 100) {
                hp = static_cast<float>(g_cfg.botHealth);
                *reinterpret_cast<float*>(p + 0xAA4) = hp;
            }
            LivingActor la{};
            la.pawn       = pawn;
            la.ps         = ps;
            la.controller = *reinterpret_cast<void**>(p + 0x258);
            la.moveComp   = *reinterpret_cast<void**>(p + 0x288);
            void* w       = *reinterpret_cast<void**>(p + 0x610);
            la.weapon     = (weapClass && IsValidUObject(w) && IsA(w, weapClass)) ? w : nullptr;
            la.pos        = pos;
            la.vel        = GetMoveVelocity(la.moveComp);
            la.team       = team;
            la.role       = psRole;
            la.platoonIdx = *reinterpret_cast<const int32_t*>(psb + 0x4B8);
            la.isBot      = isBot;
            la.health     = hp;
            la.stance     = *(p + 0x144C);
            {
                void* cap = *reinterpret_cast<void**>(p + 0x290);
                if (IsValidUObject(cap)) {
                    const float hh = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410);
                    if (std::isfinite(hh) && hh > 10.0f && hh < 200.0f) la.hh = hh;
                }
            }

            if (!isBot) {
                humanPos = pos;
                hasHumanPos = true;
                float camYawRad = GetActorYawRad(pawn);
                if (IsValidUObject(la.controller)) {
                    const float ctrlYawDeg = *reinterpret_cast<const float*>(
                        reinterpret_cast<const uint8_t*>(la.controller) + 0x288 + 0x04);
                    if (std::isfinite(ctrlYawDeg)) camYawRad = ctrlYawDeg * kDegRad;
                }
                g_cachedHumanCamFwdX = std::cos(camYawRad);
                g_cachedHumanCamFwdY = std::sin(camYawRad);
                const float hspd = std::hypot(la.vel.X, la.vel.Y);
                if (std::isfinite(hspd) && hspd > g_stats.maxHumanSpdCms && hspd < 3000.0f) {
                    g_stats.maxHumanSpdCms = hspd;
                }
                void* curve = *reinterpret_cast<void**>(p + 0xFB0);
                if (IsValidUObject(curve)) g_fallDamageCurve = curve;
                FixBotClassDefaultMesh(pawn);
                g_humanFiring = la.weapon && *(reinterpret_cast<uint8_t*>(la.weapon) + 0x5D0) != 0;
                void* mesh = *reinterpret_cast<void**>(p + 0x280);
                void* cap  = *reinterpret_cast<void**>(p + 0x290);
                void* hm   = *reinterpret_cast<void**>(p + 0x288);
                if (la.stance == 0 && IsValidUObject(mesh) && IsValidUObject(cap) && IsValidUObject(hm) &&
                    *(reinterpret_cast<uint8_t*>(hm) + 0x168) == 1) {
                    const float hh = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410);
                    const float mz = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(mesh) + 0x1D8);
                    const float gap = mz - (pos.Z - hh);
                    if (std::isfinite(gap) && std::fabs(gap) < 40.0f) g_humanFeetGap = g_humanFeetGap * 0.9f + gap * 0.1f;
                }
            }

            const bool isFiring = (la.weapon && (*(reinterpret_cast<const uint8_t*>(la.weapon) + 0x5D0) != 0)) ||
                                  (!isBot && g_humanFiring);
            if (isFiring) {
                g_actorLastFiredAt[pawn] = now;
            }
            const int32_t actorIdx = static_cast<int32_t>(actors.size());
            actors.push_back(la);
            g_spatialGrid.Insert(actorIdx, pawn, pos.X, pos.Y, pos.Z, team, isBot, isFiring);
        };

        const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
        if (pa.Data && pa.Num > 0 && pa.Num <= 16384) {
            for (int32_t i = 0; i < pa.Num; ++i) {
                void* ps = pa.Data[i];
                if (!IsValidUObject(ps)) continue;
                void* pawn = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(ps) + 0x280);
                tryAddPawn(pawn, false);
            }
        }
        const auto& botsArr = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x760);
        if (botsArr.Data && botsArr.Num > 0 && botsArr.Num <= 16384) {
            for (int32_t i = 0; i < botsArr.Num; ++i) {
                tryAddPawn(botsArr.Data[i], true);
            }
        }
        g_cachedHumanPositions.clear();
        for (const auto& la : actors) {
            if (!la.isBot && la.health > 0.0f) {
                g_cachedHumanPositions.push_back(la.pos);
            }
        }
        g_hasCachedHumanPos = hasHumanPos || !g_cachedHumanPositions.empty();
        if (hasHumanPos) g_cachedHumanPos = humanPos;
        else if (!g_cachedHumanPositions.empty()) g_cachedHumanPos = g_cachedHumanPositions[0];

        // O(1) dead bot pruning via SpatialGrid pawn lookup (eliminates O(N^2) nested scan)
        for (auto it = g_bots.begin(); it != g_bots.end(); ) {
            const int32_t idx = g_spatialGrid.FindActorIndex(it->first);
            if (idx < 0 || !actors[idx].isBot) {
                const BotRuntime& deadBr = it->second;
                if (deadBr.firing && deadBr.burstAccumRounds > 0) {
                    const bool isMgB = (deadBr.burstKind == BurstKind::MgDirect || deadBr.burstKind == BurstKind::MgSuppress ||
                                        (deadBr.burstKind == BurstKind::SmokeSuppress && IsMachineGunWeapon(deadBr.burstWeapon)));
                    const bool isAutoB = (deadBr.burstKind == BurstKind::AutoDirect || deadBr.burstKind == BurstKind::AutoSuppress ||
                                          (deadBr.burstKind == BurstKind::SmokeSuppress && !isMgB));
                    if (isMgB) {
                        g_stats.mgBurstCount++;
                        g_stats.mgBurstRounds += static_cast<int64_t>(deadBr.burstAccumRounds);
                    } else if (isAutoB) {
                        g_stats.autoBurstCount++;
                        g_stats.autoBurstRounds += static_cast<int64_t>(deadBr.burstAccumRounds);
                    }
                }
                if (IsValidUObject(it->first)) {
                    SetBotWantsToFirePrimary(it->first, false);
                }
                if (deadBr.hasLastPos && (deadBr.team == 1 || deadBr.team == 2)) {
                    auto& td = g_dir.teams[deadBr.team];
                    if (td.hasDef && Dist2D(deadBr.lastPos, td.def.pos) <= 9500.0f) {
                        td.recentDefDeaths[td.recentDefDeathHead] = now;
                        td.recentDefDeathHead = (td.recentDefDeathHead + 1) % static_cast<int>(td.recentDefDeaths.size());
                    }
                    if (td.hasAtk && Dist2D(deadBr.lastPos, td.atk.pos) <= 13000.0f) {
                        td.recentAtkDeaths[td.recentAtkDeathHead] = now;
                        td.recentAtkDeathHead = (td.recentAtkDeathHead + 1) % static_cast<int>(td.recentAtkDeaths.size());
                    }
                }
                if (it->second.crowdIdx >= 0) HLLNav::RemoveAgent(it->second.crowdIdx);
                g_actorLastFiredAt.erase(it->first);
                it = g_bots.erase(it);
            } else {
                ++it;
            }
        }
        if (g_actorLastFiredAt.size() > 380) {
            for (auto fit = g_actorLastFiredAt.begin(); fit != g_actorLastFiredAt.end(); ) {
                if ((now - fit->second) > 10.0f) fit = g_actorLastFiredAt.erase(fit);
                else ++fit;
            }
        }

        EnsureBotCdoMeshDefault();

        // 2. Assign leaders before planning, using this frame's living roster.
        for (auto& kv : g_dir.squads) {
            kv.second.leaderPawn = nullptr;
            kv.second.leaderAlive = false;
            kv.second.memberCount = 0;
        }
        for (const auto& a : actors) {
            if (!a.isBot) continue;
            activeBotCount++;
            auto& sq = g_dir.squads[SquadKey(a.team, a.platoonIdx)];
            if (sq.memberCount < 16) sq.members[sq.memberCount++] = a.pawn;
            if (!sq.leaderPawn || a.role == 9) {
                sq.leaderPawn = a.pawn;
                sq.leaderPos = a.pos;
                sq.leaderYaw = GetActorYawRad(a.pawn);
                sq.leaderAlive = true;
            }
        }
        for (auto& kv : g_dir.squads) {
            auto& sq = kv.second;
            if (!sq.leaderAlive) {
                sq.leaderStalled = false;
                sq.leaderMoveAt  = -1.0f;
                sq.order = SquadOrder{};
                sq.lastContactAt = -99.0f;
                continue;
            }
            if (now >= sq.boundSwapAt && now < sq.contactUntil) {
                sq.boundingGroup ^= 1u;
                sq.boundSwapAt    = now + 9.0f + Rand01() * 3.0f;
            }
            if (sq.leaderMoveAt < 0.0f) {
                sq.leaderMoveAnchor = sq.leaderPos;
                sq.leaderMoveAt     = now;
                sq.leaderStalled    = false;
            } else if (now - sq.leaderMoveAt >= 1.40f) {
                const float dMoved = Dist2D(sq.leaderPos, sq.leaderMoveAnchor);
                sq.leaderStalled    = (dMoved < 110.0f);
                sq.leaderMoveAnchor = sq.leaderPos;
                sq.leaderMoveAt     = now;
            }
        }
        // Keep surviving followers on their own side when a teammate dies.
        for (auto& entry : g_dir.squads) {
            auto& sq = entry.second;
            sq.formation[0] = sq.leaderPawn;
            for (int slot = 1; slot < 16; ++slot) {
                auto& pawn = sq.formation[slot];
                if (pawn && (pawn == sq.leaderPawn ||
                    std::find(sq.members, sq.members + sq.memberCount, pawn) == sq.members + sq.memberCount))
                    pawn = nullptr;
            }
            for (int i = 0; i < sq.memberCount; ++i) {
                auto* end = sq.formation + 16;
                if (std::find(sq.formation, end, sq.members[i]) != end) continue;
                auto* empty = std::find(sq.formation + 1, end, nullptr);
                if (empty != end) *empty = sq.members[i];
            }
        }
        // 3. Scan live Garrisons BEFORE Director so defGrOk & defUrgent use fresh RegisteredSpawns every tick!
        UpdateActiveGarrisons(gameState, now);
        UpdateDirector(world, gameState, actors, now);
        g_stats.lastActiveBots = activeBotCount;
        if (activeBotCount > 0 && dt > 0.0f) {
            g_botActiveSeconds += static_cast<double>(activeBotCount) * static_cast<double>(dt);
        }
        if (!g_loggedFirstBots && activeBotCount > 0) {
            g_loggedFirstBots = true;
            if (g_log) {
                g_log("HLLAI: Native C++ AI Engine active (bots=%d, offensive=%d, skirmish=%d, sectors=%u)",
                    activeBotCount, g_dir.isOffensive ? 1 : 0, g_dir.isSkirmish ? 1 : 0,
                    static_cast<unsigned>(g_dir.sectors.size()));
            }
        }

        // 3.5. Scan active smoke clouds (player + AI AHLLGrenadeSmokeEffect actors) at 2.8 Hz
        UpdateActiveSmokes(world, now);
        UpdatePendingAtShots(now);
    }

    // 3.6. Stream & build 32m x 32m Recast/Detour 3D NavMesh tiles around CAPPED focus points
    //      (Human + Active Strongpoints + Squad Leaders only, ~16 pts, with frame-time-aware QPC budget!)
    {
        HLLPerf::ScopedTimer tNav(HLLPerf::Section::NavBake);
        static std::vector<HLLNav::Vec3> navFocus;
        static std::vector<HLLNav::Vec3> navGoals;
        navFocus.clear();
        navGoals.clear();
        navFocus.reserve(28);
        navGoals.reserve(24);

        if (hasHumanPos) {
            navFocus.push_back({ humanPos.X, humanPos.Y, humanPos.Z - 88.0f });
        }
        for (uint8_t t = 1; t <= 2; ++t) {
            if (g_dir.teams[t].hasAtk) {
                const auto& p = g_dir.teams[t].atk.pos;
                navFocus.push_back({ p.X, p.Y, p.Z });
                navGoals.push_back({ p.X, p.Y, p.Z });
            }
            if (g_dir.teams[t].hasDef) {
                const auto& p = g_dir.teams[t].def.pos;
                navFocus.push_back({ p.X, p.Y, p.Z });
                navGoals.push_back({ p.X, p.Y, p.Z });
            }
        }
        for (const auto& entry : g_dir.squads) {
            const auto& sq = entry.second;
            if (sq.leaderAlive && navFocus.size() < 24) {
                navFocus.push_back({ sq.leaderPos.X, sq.leaderPos.Y, sq.leaderPos.Z - 88.0f });
            }
            const auto& o = sq.order;
            if (o.stage == Maneuver::Swing) navGoals.push_back({ o.approach.X, o.approach.Y, o.approach.Z });
            if (o.stage == Maneuver::Swing || o.stage == Maneuver::Overwatch)
                navGoals.push_back({ o.post.X, o.post.Y, o.post.Z });
        }
        const double recentMs = HLLPerf::GetRecentFrameMs();
        const float maxBudgetMs = (recentMs > 22.0) ? 0.35f : 0.80f;
        const int   rayBudget   = (recentMs > 22.0) ? 140 : 280;
        HLLNav::StepTileBuilder(world, navFocus.data(), static_cast<int>(navFocus.size()),
                                navGoals.data(), static_cast<int>(navGoals.size()),
                                rayBudget, maxBudgetMs, static_cast<float>(recentMs));
    }

    // 4. Phase A0: Per-bot runtime sync, DetourCrowd transform sync, Adaptive FPS Governor & Top-K Significance
    struct BotFramePlan {
        const LivingActor* actor      = nullptr;
        BotRuntime*        br         = nullptr;
        SquadState*        sq         = nullptr;
        FVector            sqGoal{};
        NavCommand         cmd{};
        bool               forceWake  = false;
    };
    struct SigCandidate {
        size_t  planIdx          = 0;
        uint8_t candTier         = 3;
        bool    isVaulting       = false;
        bool    recentlyRendered = false;
        float   distCm           = 999999.0f;
        float   priority         = 1e30f;
    };
    static std::vector<BotFramePlan> plans;
    static std::vector<SigCandidate> sigCands;
    static std::vector<size_t>       visOrder;
    plans.clear();
    plans.reserve(280);
    sigCands.clear();
    sigCands.reserve(280);
    visOrder.clear();
    visOrder.reserve(280);

    g_sigTierCounts[0] = g_sigTierCounts[1] = g_sigTierCounts[2] = g_sigTierCounts[3] = 0;
    g_uroEnabledCount  = 0;

    const HLLSig::PerfSettings perf = g_cfg.perf;
    const uint32_t perfVer = g_cfg.perfVersion;
    const auto& aiSpec = HLLSig::GetAiThinkSpec(perf.aiThink);
    const int8_t wantPhysEn = aiSpec.disablePhysicsInteraction ? 0 : 1;

    const float recentFrameMs = static_cast<float>(HLLPerf::GetRecentFrameMs());
    if (g_sigGov.Update(recentFrameMs, dt, perf.autoGov != 0) && g_log) {
        g_log("HLLSig: Governor -> L%d (frame=%.2fms bots=%d autoGov=%d)",
              g_sigGov.level, recentFrameMs, activeBotCount, perf.autoGov);
    }
    const HLLSig::EffectiveBudget budget = HLLSig::ComputeEffectiveBudget(perf, g_sigGov.level);

    {
        HLLPerf::ScopedTimer tSig(HLLPerf::Section::InfSig);
        for (const auto& a : actors) {
            if (!a.isBot || !IsValidUObject(a.controller) || !IsValidUObject(a.moveComp)) continue;

            auto& br = g_bots[a.pawn];
            bool forceWake = false;
            if (br.team == 0) {
                br.team = a.team;
                br.platoonIdx = a.platoonIdx;
                br.sideSign = (Rand01() > 0.5f) ? 1.0f : -1.0f;
                br.lastHealth = a.health;
                br.spawnOrigin = a.pos;
                br.bornAt = now;
                br.desiredYaw = GetActorYawRad(a.pawn);
                br.nextSightAt = now + 0.30f + Rand01() * 0.45f;
                br.nextWhiskerAt = now + Rand01() * 0.25f;
                br.nextSmokeAt = now + 4.0f + Rand01() * 10.0f;
                br.nextFragAt  = now + 6.0f + Rand01() * 8.0f;
                br.brainSlot   = static_cast<uint8_t>((g_nextBotSlot++) & 0xFFu);
                br.nextBrainAt = now + static_cast<float>(br.brainSlot % 8u) * 0.015f;
                br.nextSigAt   = now + static_cast<float>(br.brainSlot % 10u) * 0.020f;
                br.nextWatchdogAt = now + static_cast<float>(br.brainSlot % 10u) * 0.025f;
                br.nextLocoAt  = now + static_cast<float>(br.brainSlot % 3u) * 0.016f;
                br.lastLocoAt  = now;
                br.lastCombatAt = now;
                br.sigApplied  = false;
                br.hasLastCmd  = false;
                br.appliedBodyShadow   = -1;
                br.appliedAttachShadow = -1;
                br.appliedForcedLod    = -1;
                br.appliedPhysEnable   = -1;
                br.appliedPerfVer      = 0;
                br.lastSigRendered     = false;
                br.wantBodyUro         = false;
                br.appliedHeadBucket   = 255;
                br.lastSigBodyMesh     = nullptr;
                br.botReloading        = false;
                br.botReloadStartedAt  = -99.0f;
                br.botCanReloadWaitAt  = -99.0f;
                br.botReloadWeapon     = nullptr;
                br.outOfAmmo           = false;
                br.usingSecondary      = false;
                br.drySwapUntil        = 0.0f;
                br.meleeCharging       = false;
                br.nextMeleeSwingAt    = 0.0f;
                br.zombieMeleeHitPending = false;
                br.zombieMeleeHitAt      = 0.0f;
                br.zombieMeleeTarget     = nullptr;
                br.zombieWanderAt        = 0.0f;
                br.zombieWanderAngle     = static_cast<float>(br.brainSlot) * 2.399963f;
                br.mgSweepPhase        = Rand01();
                br.mgTargetPriority    = 0;
                br.burstKind           = BurstKind::None;
                br.burstWeapon         = nullptr;
                br.burstStartClip      = -1;
                br.burstClipPrev       = -1;
                br.burstAccumRounds    = 0;
                br.burstStartedAt      = -99.0f;
                br.burstLastDrainAt    = -99.0f;
                br.burstNextKickAt     = 0.0f;
                br.burstDriverKicks    = 0;
                br.burstDiagFlags3D0   = 0;
                br.burstDiagTbs        = 0.0f;
                br.burstDiagRefire     = 0;
                br.burstDiagStartState = 0;
                br.hasBurstLastAimPos  = false;
                br.burstFollowThrough  = false;
                br.autoSuppPrio        = 0;
                br.autoSuppUntil       = 0.0f;
                br.autoSuppPhase       = Rand01();
                br.atLosLostAt         = -1.0f;
                br.atEquipRetryAt      = 0.0f;
                br.atCanFireBlockedAt  = -1.0f;
                br.atAimZOffsetCm      = 0.0f;
                forceWake = true;
            }
            br.team = a.team;
            br.platoonIdx = a.platoonIdx;
            br.lastPos = a.pos;
            br.hasLastPos = true;

            // Toggle UCharacterMovementComponent::bEnablePhysicsInteraction (+0x1F2 bit 0x10) live per perf profile
            if (br.appliedPhysEnable != wantPhysEn && IsValidUObject(a.moveComp)) {
                HLLSig::SetPhysicsInteraction(a.moveComp, wantPhysEn != 0);
                br.appliedPhysEnable = wantPhysEn;
            }

            auto& sq = g_dir.squads[SquadKey(a.team, a.platoonIdx)];
            br.isLeader = (sq.leaderPawn == a.pawn);
            const auto* slot = std::find(sq.formation, sq.formation + 16, a.pawn);
            br.slotInSquad = static_cast<int>(slot - sq.formation);
            if (br.lastSector != sq.order.sectorIndex || br.lastStage != sq.order.stage) {
                if (br.lastSector != sq.order.sectorIndex) {
                    br.hasDefSlot       = false;
                    br.defSlotProjected = false;
                    br.defSlotSettled   = false;
                    br.defSlotUrgent    = false;
                    br.defSlotIsCoreRim = false;
                    br.defSlotTask      = SquadTask::DefCore;
                    br.defSlotBuiltAt   = -99.0f;
                    br.defSlotSeed      = 0;
                    br.hasAtkChargeSlot       = false;
                    br.atkChargeSlotProjected = false;
                    br.atkChargeSlotSeed      = 0;
                    br.hasMgPost        = false;
                    br.mgSuppressing    = false;
                    br.mgTargetPriority = 0;
                    br.autoSuppPrio     = 0;
                    br.autoSuppUntil    = 0.0f;
                }
                br.lastSector = sq.order.sectorIndex;
                br.lastStage = sq.order.stage;
                br.holdingPost = br.inHoldZone = false;
                br.patrolExpireAt = 0.0f;
                ResetBotLocoFsm(br);
                br.stuckSec = 0.0f;
                br.hasProgressAnchor = false;
                forceWake = true;
            }

            const bool wasVaulting = br.animVaultActive;
            FinishBotVaultIfEnded(a, br, now);
            if (wasVaulting && !br.animVaultActive) forceWake = true;

            const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };
            const FVector vel = GetMoveVelocity(a.moveComp);
            const float zSpdScale = IsZombieTeamEnabled(g_cfg.zombieTeam, a.team)
                ? std::clamp(g_cfg.zombieSpeedScale, 0.80f, 2.00f) : 1.0f;
            const float maxSpd = (a.stance == 2 ? 95.0f : a.stance == 1 ? (br.isTargeting ? 125.0f : 215.0f) :
                                 br.isTargeting ? 180.0f : (br.isRunning ? 450.0f : 310.0f)) * zSpdScale;
            br.crowdIdx = HLLNav::EnsureAgent(br.crowdIdx, feet, maxSpd);
            if (br.crowdIdx >= 0 && !IsNativelyVaulting(a.moveComp)) {
                HLLNav::SyncAgentTransform(br.crowdIdx, feet, { vel.X, vel.Y, vel.Z }, maxSpd);
            }

            const bool sigDue = (!br.sigApplied) || (now >= br.nextSigAt) || (a.weapon != br.lastSigWeapon);
            if (now >= br.nextSigAt) br.nextSigAt = now + 0.20f;
            TuneBotPhysicsAndLOD(a, br, hasHumanPos ? &humanPos : nullptr, sigDue);

            auto* pb = reinterpret_cast<uint8_t*>(a.pawn);
            auto* mb = reinterpret_cast<uint8_t*>(a.moveComp);
            void* bodyMesh = *reinterpret_cast<void**>(pb + 0x280);
            if (!IsValidUObject(bodyMesh)) bodyMesh = nullptr;
            const bool vaultNow = ((mb != nullptr) && ((*(mb + 0x168) == 6) || ((*(mb + 0x6E8) & 1u) != 0))) ||
                                  br.animVaultActive || (now < br.postVaultKeepTickUntil);
            const bool recentlyRendered = HLLSig::IsComponentRecentlyRendered(bodyMesh, worldTime, worldDelta, 0.60f);
            const float distCm = hasHumanPos ? Dist2D(a.pos, humanPos) : 999999.0f;
            const float ageSec = std::max(0.0f, now - br.bornAt);
            const uint8_t candTier = HLLSig::ComputeTier(perf, hasHumanPos, distCm, recentlyRendered,
                                                         vaultNow, ageSec, br.sigTier);
            float camDot = 0.0f;
            if (hasHumanPos && distCm > 1.0f) {
                const float dx = (a.pos.X - humanPos.X) / distCm;
                const float dy = (a.pos.Y - humanPos.Y) / distCm;
                camDot = dx * g_cachedHumanCamFwdX + dy * g_cachedHumanCamFwdY;
            }
            const float priority = HLLSig::ComputePriority(distCm, camDot);

            const size_t planIdx = plans.size();
            plans.push_back({ &a, &br, &sq, sq.order.goal, NavCommand{}, forceWake });
            sigCands.push_back({ planIdx, candTier, vaultNow, recentlyRendered, distCm, priority });
            if (!vaultNow && candTier <= 2u) {
                visOrder.push_back(planIdx);
            }
        }

        // Top-K Budgeted Significance assignment (vaulting bots pinned to T0 first!)
        int32_t usedT0 = 0, usedT1 = 0, usedT2 = 0;
        static std::vector<uint8_t> finalTiers;
        finalTiers.assign(plans.size(), 3u);

        for (size_t i = 0; i < sigCands.size(); ++i) {
            if (sigCands[i].isVaulting) {
                finalTiers[i] = 0u;
                usedT0++;
            }
        }

        std::sort(visOrder.begin(), visOrder.end(), [&](size_t aIdx, size_t bIdx) {
            return sigCands[aIdx].priority < sigCands[bIdx].priority;
        });

        for (size_t idx : visOrder) {
            const uint8_t cand = sigCands[idx].candTier;
            uint8_t assigned = 3u;
            if (cand == 0u && usedT0 < budget.maxT0) {
                assigned = 0u;
                usedT0++;
            } else if (cand <= 1u && usedT1 < budget.maxT1) {
                assigned = 1u;
                usedT1++;
            } else if (cand <= 2u && usedT2 < budget.maxT2) {
                assigned = 2u;
                usedT2++;
            } else {
                assigned = 3u;
            }
            finalTiers[idx] = assigned;
        }

        for (size_t i = 0; i < plans.size(); ++i) {
            const uint8_t ft = finalTiers[i];
            auto& pl = plans[i];
            ApplyBotSignificanceAndOffload(*pl.actor, *pl.br, now, ft, sigCands[i].recentlyRendered,
                                           hasHumanPos, sigCands[i].distCm, perf, perfVer, budget, weapClass);
            g_sigTierCounts[(ft <= 3u) ? ft : 3u]++;
            if (pl.br->wantBodyUro) g_uroEnabledCount++;
        }
    }

    // 4. Phase A: Staggered Time-Sliced Infantry Brain (driven by user's PerfSettings, instant damage/target wakeup)
    int traceBudget = std::clamp(static_cast<int>(static_cast<float>(activeBotCount) * aiSpec.traceBudgetScale),
                                 aiSpec.traceBudgetMin, aiSpec.traceBudgetMax);
    const uint32_t navVer = HLLNav::GetStats().tilesVersion;

    {
        HLLPerf::ScopedTimer tBrain(HLLPerf::Section::InfBrain);
        g_zombieTargetClaims.clear();
        for (auto& pl : plans) {
            const LivingActor& a = *pl.actor;
            BotRuntime& br       = *pl.br;
            SquadState& sq       = *pl.sq;
            const bool isZombie  = IsZombieTeamEnabled(g_cfg.zombieTeam, a.team);

            const bool tookDamage = (a.health < br.lastHealth - 0.5f);
            const bool targetLost = (br.targetPawn != nullptr) && !g_spatialGrid.ContainsPawn(br.targetPawn);
            const bool runBrain   = pl.forceWake || !br.hasLastCmd || tookDamage || targetLost ||
                                    (isZombie && (br.zombieMeleeHitPending || (br.meleeCharging && br.targetDist < 450.0f))) ||
                                    (now >= br.nextBrainAt);
            const bool engaged    = (br.targetPawn != nullptr) || br.firing || br.atEngaging ||
                                    br.atReloading || br.botReloading || (br.botCanReloadWaitAt > 0.0f) ||
                                    br.meleeCharging || br.zombieMeleeHitPending || (br.fragWindupAt > 0.0f) || br.mgSuppressing ||
                                    br.autoSuppressing || br.burstFollowThrough;

            const HLLSig::TierParams tierParams = HLLSig::ResolveTierParams(perf, br.sigTier, br.lastSigRendered);
            const float distHumanCm = hasHumanPos ? Dist2D(a.pos, humanPos) : 0.0f;
            const bool nearHuman = !hasHumanPos || distHumanCm < 9500.0f;
            const float lodCooldownScale = tierParams.sightCooldownScale *
                ((perf.aiThink >= 2 && activeBotCount > 80 && hasHumanPos && distHumanCm > 15000.0f) ? 1.25f : 1.0f);

            if (runBrain) {
                br.nextBrainAt = now + (isZombie ? std::min(tierParams.brainPeriodSec, 0.14f) : tierParams.brainPeriodSec);
                br.hasPendingStance  = false;
                br.pendingStancePrio = 0;

                const float combatDt = (br.lastCombatAt >= 0.0f)
                    ? std::clamp(now - br.lastCombatAt, 0.001f, 0.50f) : dt;
                br.lastCombatAt = now;

                NavCommand cmd{};
                if (isZombie) {
                    cmd = UpdateZombieCombatAndGoal(a, br, actors, now);
                    ResolveBotStance(world, a, br, now, traceBudget);
                } else {
                    UpdateCombat(world, a, br, sq, actors, now, combatDt, traceBudget, nearHuman,
                                 hasHumanPos ? &humanPos : nullptr, lodCooldownScale);

                    cmd = PlanBotTacticalGoal(a, br, sq, actors, now);
                    if (IsBotWeaponReloading(a, br) || br.botCanReloadWaitAt > 0.0f) {
                        cmd.wantSprint = false;
                        if (a.stance == 2) cmd.wantMove = false;
                    }
                    if (br.squadContactAim && cmd.wantMove) {
                        const float moveGoalYaw = std::atan2(cmd.goal.Y - a.pos.Y, cmd.goal.X - a.pos.X);
                        if (std::abs(WrapAngleRad(br.desiredYaw - moveGoalYaw)) <= 1.50f) {
                            cmd.lookAtGoal = false;
                            cmd.wantSprint = false;
                        } else {
                            // Contact is behind/flank while advancing: drop backward twist to avoid moonwalking!
                            br.squadContactAim = false;
                        }
                    }
                    // Combat-Zone Alert ADS Scanning for bounding / slow-advancing attackers (not sprinting/reloading,
                    // enemy direction ahead of travel so ZERO moonwalk!)
                    if (!br.targetPawn && !br.alertAdsScan && !br.squadContactAim &&
                        !br.urgentRushing && cmd.wantMove && !cmd.wantSprint && !br.isRunning &&
                        !IsNativelyVaulting(a.moveComp) && !br.vaultAligning && !IsBotWeaponReloading(a, br) &&
                        sq.order.role == SquadRole::Attack && IsBotInCombatZone(a, br, sq, now)) {
                        const float moveGoalYaw = std::atan2(cmd.goal.Y - a.pos.Y, cmd.goal.X - a.pos.X);
                        const float prioYaw = ComputePriorityEnemyYaw(a, br, sq, now, moveGoalYaw);
                        if (std::abs(WrapAngleRad(prioYaw - moveGoalYaw)) <= 1.05f) {
                            ApplyAlertAdsScan(a, br, sq, now, moveGoalYaw);
                            const float clampedOff = std::clamp(WrapAngleRad(br.desiredYaw - moveGoalYaw), -1.35f, 1.35f);
                            br.desiredYaw = WrapAngleRad(moveGoalYaw + clampedOff);
                            cmd.lookAtGoal = false;
                        }
                    }
                    // Immediately lower ADS when transitioning from alert scan into a sprint/urgent rush
                    if (!br.alertAdsScan && cmd.wantSprint && !br.targetPawn &&
                        (now - br.targetSeenAt) >= 1.0f && (now - br.hurtAt) >= 1.4f) {
                        br.adsHoldUntil = 0.0f;
                        SetBotTargeting(a.pawn, br, false, now);
                    }
                    ResolveBotStance(world, a, br, now, traceBudget);
                }

                // Individual anti-clump soft repulsion via 3x3 SpatialGrid (ONLY on brain ticks, NOT 60Hz!):
                // Defenders repel within 7.5m (keeps layered defense >=9m spread), attackers repel within 5.5m,
                // zombies repel within 5.2m while charging (paused only when lunging < 3.8m for a melee kill!).
                const bool isDefBot = !isZombie && (sq.order.role == SquadRole::Defend);
                const bool allowZombieRepel = isZombie && (!br.meleeCharging || br.targetDist > 380.0f);
                if (g_cfg.enableDispersion && cmd.wantMove && !br.hasCover && !br.mgSuppressing &&
                    (allowZombieRepel || (!isZombie && (!br.inHoldZone || isDefBot)))) {
                    const float repRad = isDefBot ? 750.0f : (isZombie ? 520.0f : 550.0f);
                    const float repRad2 = repRad * repRad;
                    float repX = 0.0f, repY = 0.0f;
                    int closeCnt = 0;
                    g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, [&](const SpatialGrid::Entry& ge) {
                        if (ge.team != a.team) return;
                        const LivingActor& f = actors[ge.actorIdx];
                        if (f.pawn == a.pawn) return;
                        const float dx = a.pos.X - f.pos.X;
                        const float dy = a.pos.Y - f.pos.Y;
                        const float d2 = dx * dx + dy * dy;
                        if (d2 > 1.0f && d2 < repRad2) {
                            const float d = std::sqrt(d2);
                            const float w = (repRad - d) / repRad;
                            repX += (dx / d) * w;
                            repY += (dy / d) * w;
                            closeCnt++;
                        }
                    });
                    if (closeCnt > 0) {
                        const float rlen = std::hypot(repX, repY);
                        if (rlen > 0.01f) {
                            const float push = isDefBot
                                ? std::min(700.0f, 360.0f * static_cast<float>(closeCnt))
                                : std::min(620.0f, 310.0f * static_cast<float>(closeCnt));
                            const HLLNav::Vec3 nudged{ cmd.goal.X + (repX / rlen) * push,
                                                       cmd.goal.Y + (repY / rlen) * push, cmd.goal.Z };
                            HLLNav::Vec3 snapped{};
                            if (HLLNav::ProjectToNavMesh(nudged, 320.0f, 450.0f, snapped)) {
                                cmd.goal = { snapped.X, snapped.Y, snapped.Z };
                            } else {
                                cmd.goal = { nudged.X, nudged.Y, nudged.Z };
                            }
                        }
                    }
                }

                const HLLNav::Vec3 feet{ a.pos.X, a.pos.Y, a.pos.Z - a.hh };
                if (br.crowdIdx >= 0) {
                    if (cmd.wantMove) {
                        bool forceReplan = false;
                        if (br.seenNavVersion != navVer && now >= br.nextWhiskerAt) {
                            br.seenNavVersion = navVer;
                            br.nextWhiskerAt  = now + 0.35f + static_cast<float>(br.crowdIdx % 8) * 0.08f;
                            forceReplan = true; // staggered partial replan across newly streamed tile borders
                        }
                        if (!HLLNav::SetAgentTarget(br.crowdIdx, feet, { cmd.goal.X, cmd.goal.Y, cmd.goal.Z }, forceReplan))
                            HLLNav::StopAgent(br.crowdIdx);
                    } else {
                        HLLNav::StopAgent(br.crowdIdx);
                    }
                }
                br.lastCmd = cmd;
                br.hasLastCmd = true;
                pl.cmd = cmd;
            } else {
                // Non-brain tick: keep active combat fire/aim/reload responsive, otherwise reuse cached lastCmd!
                if (engaged && !isZombie) {
                    br.hasPendingStance  = false;
                    br.pendingStancePrio = 0;
                    const float combatDt = (br.lastCombatAt >= 0.0f)
                        ? std::clamp(now - br.lastCombatAt, 0.001f, 0.50f) : dt;
                    br.lastCombatAt = now;
                    UpdateCombat(world, a, br, sq, actors, now, combatDt, traceBudget, nearHuman,
                                 hasHumanPos ? &humanPos : nullptr, lodCooldownScale);
                    if (br.hasPendingStance) {
                        ResolveBotStance(world, a, br, now, traceBudget);
                    }
                } else if (isZombie && engaged) {
                    br.lastCmd = UpdateZombieCombatAndGoal(a, br, actors, now);
                } else if (a.health > br.lastHealth) {
                    br.lastHealth = a.health;
                }

                // Keep Combat-Zone Alert ADS Scanning raised smoothly across non-brain ticks (no Tier 1/2/3 flicker!)
                if (!engaged && br.alertAdsScan) {
                    if (!IsNativelyVaulting(a.moveComp) && !br.vaultAligning &&
                        !br.isRunning && !IsBotWeaponReloading(a, br)) {
                        SetBotTargeting(a.pawn, br, true, now);
                    } else {
                        br.alertAdsScan = false;
                    }
                }

                NavCommand cmd = br.lastCmd;
                if (IsNativelyVaulting(a.moveComp)) {
                    cmd.wantMove = false;
                } else if (IsBotWeaponReloading(a, br) || br.botCanReloadWaitAt > 0.0f) {
                    cmd.wantSprint = false;
                    if (a.stance == 2) {
                        cmd.wantMove   = false;
                        cmd.lookAtGoal = false;
                    }
                } else if (br.fragWindupAt > 0.0f || (br.atEngaging && !br.atReloading) ||
                           br.autoSuppressing || br.burstFollowThrough ||
                           (br.firing && (now < br.holdUntil) && IsMachineGunWeapon(a.weapon))) {
                    cmd.wantMove   = false;
                    cmd.lookAtGoal = false;
                } else if (br.squadContactAim && cmd.wantMove) {
                    const float moveGoalYaw = std::atan2(cmd.goal.Y - a.pos.Y, cmd.goal.X - a.pos.X);
                    if (std::abs(WrapAngleRad(br.desiredYaw - moveGoalYaw)) <= 1.50f) {
                        cmd.lookAtGoal = false;
                        cmd.wantSprint = false;
                    } else {
                        br.squadContactAim = false;
                    }
                }
                pl.cmd = cmd;
            }

            // Immediately un-throttle active weapon to 60Hz the exact frame a bot starts firing/reloading/AT/frag!
            const bool weaponActiveNow = br.firing || br.atEngaging || br.atReloading ||
                                 br.botReloading || (br.botCanReloadWaitAt > 0.0f) || (br.fragWindupAt > 0.0f);
            if (weaponActiveNow != br.lastSigWeaponActive && IsValidUObject(a.weapon)) {
                br.lastSigWeaponActive = weaponActiveNow;
                HLLSig::SetActorTickInterval(a.weapon, weaponActiveNow ? 0.0f : tierParams.weaponTickInterval);
            }
        }
    }

    // 4. Phase B: Advance DetourCrowd (dtCrowd::update) for all living bots simultaneously
    {
        HLLPerf::ScopedTimer tCrowd(HLLPerf::Section::InfCrowd);
        HLLNav::StepCrowd(std::min(dt, 0.10f));
    }
    const auto& navSt = HLLNav::GetStats();
    g_stats.navTiles  = navSt.tilesBuilt;
    g_stats.navAgents = navSt.activeAgents;

    // 4. Phase C: Apply DetourCrowd velocity, Off-Mesh Spacebar vaults, velocity-locked facing & staggered ground watchdog
    // Reserve sufficient probes for slope-aware locomotion checks so 2 bots running corridor scans never starve the team!
    const int phaseCFloor = std::clamp(
        static_cast<int>(static_cast<float>(activeBotCount) * aiSpec.traceBudgetScale * 0.90f),
        std::max(36, aiSpec.traceBudgetMin),
        std::min(128, std::max(72, aiSpec.traceBudgetMax)));
    traceBudget = std::max(traceBudget, phaseCFloor);
    {
        HLLPerf::ScopedTimer tLoco(HLLPerf::Section::InfLoco);
        for (auto& pl : plans) {
            const LivingActor& a = *pl.actor;
            BotRuntime& br       = *pl.br;

            // Tier 0 & actively vaulting/firing bots run at full 60Hz; Tier 1 runs at 60Hz (30Hz when >65 bots,
            // matching its 30Hz CMC); Tier 2 runs at 30Hz (2x its 15Hz CMC); Tier 3 off-screen non-vaulting bots
            // run at 20Hz (2x their 10Hz CMC) staggered across brainSlot!
            float locoPeriod = HLLSig::ResolveTierParams(perf, br.sigTier, br.lastSigRendered).locoPeriodSec;
            if (perf.animRate >= 3 && activeBotCount > 65 && br.sigTier == 1u) {
                locoPeriod = 0.033f;
            }
            const bool urgentLoco = (locoPeriod <= 0.0f) || IsNativelyVaulting(a.moveComp) ||
                                    br.vaultAligning || br.animVaultActive || br.firing ||
                                    br.atEngaging || br.meleeCharging || br.zombieMeleeHitPending || (br.fragWindupAt > 0.0f);
            if (urgentLoco || now >= br.nextLocoAt) {
                const float locoDt = (br.lastLocoAt >= 0.0f)
                    ? std::clamp(now - br.lastLocoAt, 0.001f, 0.12f) : dt;
                br.lastLocoAt = now;
                if (locoPeriod > 0.0f) {
                    br.nextLocoAt = now + locoPeriod;
                }
                ExecuteBotLocomotion(world, gameState, a, br, pl.sqGoal, pl.cmd, now, locoDt, traceBudget);
                ApplyBotRotation(a, br, std::min(locoDt, 0.08f));
            }

            // Stagger GroundWatchdog to ~4Hz (0.25s), running immediately on Falling/Swimming/Vault/Void states!
            const uint8_t curMode = *reinterpret_cast<const uint8_t*>(
                reinterpret_cast<const uint8_t*>(a.moveComp) + 0x168);
            if (now >= br.nextWatchdogAt || curMode == 3u || curMode == 4u ||
                br.animVaultActive || a.pos.Z < -15000.0f) {
                br.nextWatchdogAt = now + 0.25f;
                GroundWatchdog(a, br, now);
            }
        }

        // 4.5. Sample combat posture & friendly dispersion KPIs at ~4 Hz using SpatialGrid (eliminates O(N^2) scans)
        if ((g_stats.ticks % 15) == 0 && !plans.empty()) {
            for (const auto& pl : plans) {
                const LivingActor& a = *pl.actor;
                const BotRuntime& br = *pl.br;
                if (br.targetPawn || br.suppressingSmoke || (br.mgSuppressing && br.firing) || (br.autoSuppressing && br.firing)) {
                    g_stats.combatSamples++;
                    if (a.stance == 2) g_stats.combatProne++;
                    else if (a.stance == 1) g_stats.combatCrouch++;
                    else g_stats.combatStand++;
                    if (br.hasCover && Dist2D(a.pos, br.coverPoint) < 220.0f) g_stats.combatInCover++;
                }
                const SquadState& sq = *pl.sq;
                if (now < sq.contactUntil &&
                    now >= br.sqReactAt && !IsNativelyVaulting(a.moveComp) && !br.hasCover) {
                    const FVector& refPt = br.targetPawn ? br.targetPos : sq.contactZone;
                    const float cYaw = std::atan2(refPt.Y - a.pos.Y, refPt.X - a.pos.X);
                    const float curAim = br.hasAimBodyInit ? br.aimYaw : GetActorYawRad(a.pawn);
                    const float diffDeg = std::abs(WrapAngleRad(curAim - cYaw)) * kRadDeg;
                    g_stats.sqAlignSamples++;
                    if (diffDeg < 35.0f) g_stats.sqAligned++;
                }
                // Exclude freshly spawned bots still stepping off their Garrison (<6s & <8m from spawnOrigin)
                if ((now - br.bornAt) > 6.0f || Dist2D(a.pos, br.spawnOrigin) > 800.0f) {
                    float minFriend = 1e30f;
                    int within4m = 0;
                    g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, [&](const SpatialGrid::Entry& ge) {
                        if (!ge.isBot || ge.team != a.team) return;
                        const LivingActor& other = actors[ge.actorIdx];
                        if (other.pawn == a.pawn) return;
                        const float d = Dist2D(a.pos, other.pos);
                        if (d < minFriend) minFriend = d;
                        if (d < 400.0f) within4m++;
                    });
                    if (minFriend >= 1e20f) {
                        g_spatialGrid.ForEachOnTeam(a.team, [&](const SpatialGrid::Entry& ge) {
                            if (!ge.isBot) return;
                            const LivingActor& other = actors[ge.actorIdx];
                            if (other.pawn == a.pawn) return;
                            const float d = Dist2D(a.pos, other.pos);
                            if (d < minFriend) minFriend = d;
                        });
                    }
                    if (minFriend < 1e20f) {
                        g_stats.nnSamples++;
                        g_stats.nnDistSumCm += static_cast<double>(minFriend);
                        if (within4m >= 2) g_stats.clumpEvents++; // >=3 friendlies (self + >=2) inside 4m
                    }
                    // Defender nearest-neighbor spread (defSpread, target >= 9m) via SpatialGrid
                    if (now >= 30.0f && (now - br.bornAt) > 12.0f && Dist2D(a.pos, br.spawnOrigin) > 1200.0f &&
                        sq.order.hasGoal &&
                        sq.order.role == SquadRole::Defend &&
                        !g_dir.teams[a.team].defUrgent &&
                        (now - g_dir.teams[a.team].lastDefUrgentEndedAt) >= 8.0f &&
                        Dist2D(a.pos, sq.order.goal) < 9500.0f) {
                        float minDef = 1e30f;
                        auto checkDefNeighbor = [&](const SpatialGrid::Entry& ge) {
                            if (!ge.isBot || ge.team != a.team) return;
                            const LivingActor& other = actors[ge.actorIdx];
                            if (other.pawn == a.pawn) return;
                            auto osq = g_dir.squads.find(SquadKey(other.team, other.platoonIdx));
                            if (osq == g_dir.squads.end() || osq->second.order.role != SquadRole::Defend) return;
                            auto oit = g_bots.find(other.pawn);
                            if (oit != g_bots.end() && (now - oit->second.bornAt) <= 12.0f &&
                                Dist2D(other.pos, oit->second.spawnOrigin) <= 1200.0f) return;
                            const float d = Dist2D(a.pos, other.pos);
                            if (d < minDef) minDef = d;
                        };
                        g_spatialGrid.Query3x3(a.pos.X, a.pos.Y, checkDefNeighbor);
                        if (minDef >= 1e20f) {
                            g_spatialGrid.ForEachOnTeam(a.team, checkDefNeighbor);
                        }
                        if (minDef < 1e20f) {
                            g_stats.defNnSamples++;
                            g_stats.defNnDistSumCm += static_cast<double>(minDef);
                        }
                    }
                }
            }
        }
    }

    // Periodic fleet-wide diagnostics (every 5s, works BOTH on deploy screen AND when human is deployed!):
    if (now >= g_nextDiagAt && g_log && activeBotCount > 0) {
        g_nextDiagAt = now + 5.0f;
        int movingCnt = 0, stalled3Cnt = 0, hardStuck6Cnt = 0;
        int aiming = 0, settled = 0, conflicting = 0;
        float speedSum = 0.0f;
        const LivingActor* worstStuck = nullptr;
        float worstStuckSec = 0.0f;

        for (const auto& pl : plans) {
            const FVector v = GetMoveVelocity(pl.actor->moveComp);
            const float spd = std::hypot(v.X, v.Y);
            speedSum += spd;
            if (spd > 45.0f) movingCnt++;
            if (pl.br->isTargeting) {
                ++aiming;
                if (RifleReady(*pl.actor, *pl.br, now)) ++settled;
                if (pl.br->isRunning || (reinterpret_cast<const uint8_t*>(pl.actor->pawn)[0x624] & 3u)) ++conflicting;
            }
            if (pl.br->stalled3s) stalled3Cnt++;
            if (pl.br->hardStuck6s) hardStuck6Cnt++;
            if (pl.br->stuckSec > worstStuckSec) {
                worstStuckSec = pl.br->stuckSec;
                worstStuck    = pl.actor;
            }
        }
        const float avgSpd = plans.empty() ? 0.0f : (speedSum / static_cast<float>(plans.size()));

        g_log("HLLAI diag: actors=%d bots=%d moving=%d stalled3s=%d hardStuck6s=%d avgSpd=%.0f navTiles=%d(q=%d,links=%d/-%d,obs=%d,crowd=%d,eqs=%lld) vaults=%lld/%lld bypass=%lld redeploy=%lld unstuck=%lld animBind=%lld smokes=%lld(act=%d,sup=%lld) cover=%lld shots=%lld sig=%d/%d/%d/%d",
            static_cast<int>(actors.size()), activeBotCount, movingCnt, stalled3Cnt, hardStuck6Cnt, avgSpd,
            static_cast<int>(navSt.tilesBuilt), static_cast<int>(navSt.tilesQueued),
            static_cast<int>(navSt.offMeshLinks), static_cast<int>(navSt.offMeshDisabled),
            static_cast<int>(navSt.learnedObs), static_cast<int>(navSt.activeAgents),
            static_cast<long long>(navSt.eqsQueries),
            static_cast<long long>(g_stats.nativeVaults), static_cast<long long>(g_stats.vaultStops),
            static_cast<long long>(g_stats.bypassTriggers), static_cast<long long>(g_stats.stuckRedeploys),
            static_cast<long long>(g_stats.unstuckFixes), static_cast<long long>(g_stats.animRebinds),
            static_cast<long long>(g_stats.smokesThrown), static_cast<int>(g_stats.activeSmokes),
            static_cast<long long>(g_stats.smokeSuppress),
            static_cast<long long>(g_stats.coverFound), static_cast<long long>(g_stats.shotsTriggered),
            g_sigTierCounts[0], g_sigTierCounts[1], g_sigTierCounts[2], g_sigTierCounts[3]);

        g_log("HLLAI pose: aiming=%d settled=%d sprintConflict=%d pressureSec=%.1f/%.1f", aiming, settled,
              conflicting, g_dir.teams[1].pressureSec, g_dir.teams[2].pressureSec);
        {
            const double avgReact = g_stats.reactSamples > 0 ? (g_stats.reactSumSec / static_cast<double>(g_stats.reactSamples)) : 0.0;
            const double hitPct = g_stats.shotsTriggered > 0 ? (100.0 * static_cast<double>(g_stats.damageHits) / static_cast<double>(g_stats.shotsTriggered)) : 0.0;
            const double humanHitsPerMin = (now > 10.0f) ? (static_cast<double>(g_stats.humanNearHits) * 60.0 / static_cast<double>(now)) : 0.0;
            const double standPct  = g_stats.combatSamples > 0 ? (100.0 * static_cast<double>(g_stats.combatStand)   / static_cast<double>(g_stats.combatSamples)) : 0.0;
            const double crouchPct = g_stats.combatSamples > 0 ? (100.0 * static_cast<double>(g_stats.combatCrouch)  / static_cast<double>(g_stats.combatSamples)) : 0.0;
            const double pronePct  = g_stats.combatSamples > 0 ? (100.0 * static_cast<double>(g_stats.combatProne)   / static_cast<double>(g_stats.combatSamples)) : 0.0;
            const double coverPct  = g_stats.combatSamples > 0 ? (100.0 * static_cast<double>(g_stats.combatInCover) / static_cast<double>(g_stats.combatSamples)) : 0.0;
            const double nnDistM   = g_stats.nnSamples > 0 ? ((g_stats.nnDistSumCm / static_cast<double>(g_stats.nnSamples)) * 0.01) : 0.0;
            const double clumpPct  = g_stats.nnSamples > 0 ? (100.0 * static_cast<double>(g_stats.clumpEvents) / static_cast<double>(g_stats.nnSamples)) : 0.0;
            const double flipsPerBotMin = (now > 10.0f && g_botActiveSeconds > 10.0)
                ? (static_cast<double>(g_stats.stanceFlips) * 60.0 / g_botActiveSeconds) : 0.0;
            const double shortPronePct = g_stats.proneExitsTotal > 0
                ? (100.0 * static_cast<double>(g_stats.shortProneExits) / static_cast<double>(g_stats.proneExitsTotal)) : 0.0;
            const double sqAlignPct = g_stats.sqAlignSamples > 0
                ? (100.0 * static_cast<double>(g_stats.sqAligned) / static_cast<double>(g_stats.sqAlignSamples)) : 0.0;
            const int64_t atResolved = g_stats.atHits + g_stats.atMisses;
            const double atHitPct = atResolved > 0
                ? (100.0 * static_cast<double>(g_stats.atHits) / static_cast<double>(atResolved)) : 0.0;
            const double defSpreadM = g_stats.defNnSamples > 0
                ? ((g_stats.defNnDistSumCm / static_cast<double>(g_stats.defNnSamples)) * 0.01) : 0.0;
            int32_t atkInCircle = 0;
            for (const auto& pl : plans) {
                const LivingActor& a = *pl.actor;
                auto sqIt = g_dir.squads.find(SquadKey(a.team, a.platoonIdx));
                if (sqIt != g_dir.squads.end() && sqIt->second.order.hasGoal &&
                    sqIt->second.order.role == SquadRole::Attack &&
                    Dist2D(a.pos, sqIt->second.order.goal) <= 6000.0f) {
                    atkInCircle++;
                }
            }
            g_stats.lastAtkInCircle = atkInCircle;
            int atkChgFlag = 0, atkBlkKpi = 0;
            if (g_dir.isOffensive) {
                const uint8_t atTeam = g_dir.teams[1].hasAtk ? 1u : (g_dir.teams[2].hasAtk ? 2u : 0u);
                if (atTeam != 0u) {
                    atkChgFlag = g_dir.teams[atTeam].atkCharge ? 1 : 0;
                    atkBlkKpi  = g_dir.teams[atTeam].atkInAtkCircle;
                }
            } else {
                const bool c1 = g_dir.teams[1].atkCharge;
                const bool c2 = g_dir.teams[2].atkCharge;
                atkChgFlag = (c1 || c2) ? 1 : 0;
                atkBlkKpi  = std::max(g_dir.teams[1].atkInAtkCircle, g_dir.teams[2].atkInAtkCircle);
            }
            int defUrgFlag = 0, defInCircleKpi = 0, defGrOkFlag = 1;
            if (g_dir.isOffensive) {
                const uint8_t dtTeam = (!g_dir.teams[1].hasAtk && g_dir.teams[1].hasDef) ? 1u
                    : ((!g_dir.teams[2].hasAtk && g_dir.teams[2].hasDef) ? 2u : 0u);
                if (dtTeam != 0u) {
                    defUrgFlag     = g_dir.teams[dtTeam].defUrgent ? 1 : 0;
                    defInCircleKpi = g_dir.teams[dtTeam].defInCircle;
                    defGrOkFlag    = g_dir.teams[dtTeam].defGrOk ? 1 : 0;
                }
            } else {
                const bool u1 = g_dir.teams[1].defUrgent;
                const bool u2 = g_dir.teams[2].defUrgent;
                if (u1 || u2) {
                    const uint8_t dtTeam = (u1 && (!u2 || g_dir.teams[1].defInCircle <= g_dir.teams[2].defInCircle)) ? 1u : 2u;
                    defUrgFlag     = 1;
                    defInCircleKpi = g_dir.teams[dtTeam].defInCircle;
                    defGrOkFlag    = g_dir.teams[dtTeam].defGrOk ? 1 : 0;
                } else {
                    defUrgFlag     = 0;
                    defInCircleKpi = g_dir.teams[1].defInCircle + g_dir.teams[2].defInCircle;
                    defGrOkFlag    = (g_dir.teams[1].defGrOk && g_dir.teams[2].defGrOk) ? 1 : 0;
                }
            }
            const double mgRdsPerBurst = g_stats.mgBurstCount > 0
                ? (static_cast<double>(g_stats.mgBurstRounds) / static_cast<double>(g_stats.mgBurstCount)) : 0.0;
            const double autoRdsPerBurst = g_stats.autoBurstCount > 0
                ? (static_cast<double>(g_stats.autoBurstRounds) / static_cast<double>(g_stats.autoBurstCount)) : 0.0;
            g_log("HLLAI kpi: diff=%.0f%% fr=%.0f%% spd=%.0f%% maxHumanSpd=%.0f react=%.2fs(n=%lld) hit=%.1f%%(%lld/%lld) hNear=%.1f/m stance=%.0f/%.0f/%.0f%% stFlips=%.2f/b/m shortProne=%.1f%%(%lld/%lld) cov=%.0f%% mgSupp=%lld autoSupp=%lld mgRds=%.1f/b autoRds=%.1f/b atShots=%lld atHit=%.0f%%/%lld atReloads=%lld botReloads=%lld drySwaps=%lld sqAlign=%.0f%% frag=%lld(tk=%lld) nnDist=%.1fm defSpread=%.1fm atkInCircle=%d atkChg=%d atkBlk=%d defUrg=%d defInCircle=%d defGrOk=%d clumps=%.1f%%(%lld) flips=%d navFail=%lld vaultFail=%lld zDrop=%lld redeploy=%lld moonwalk=%llu",
                g_cfg.difficulty * 100.0f, GetBotFireRateScale() * 100.0f, g_cfg.playerSpeedScale * 100.0f, g_stats.maxHumanSpdCms,
                avgReact, static_cast<long long>(g_stats.reactSamples),
                hitPct, static_cast<long long>(g_stats.damageHits), static_cast<long long>(g_stats.shotsTriggered),
                humanHitsPerMin, standPct, crouchPct, pronePct,
                flipsPerBotMin, shortPronePct, static_cast<long long>(g_stats.shortProneExits), static_cast<long long>(g_stats.proneExitsTotal),
                coverPct, static_cast<long long>(g_stats.mgSuppShots),
                static_cast<long long>(g_stats.autoSuppShots), mgRdsPerBurst, autoRdsPerBurst, static_cast<long long>(g_stats.atShots),
                atHitPct, static_cast<long long>(atResolved), static_cast<long long>(g_stats.atReloads),
                static_cast<long long>(g_stats.botReloads), static_cast<long long>(g_stats.botDrySwaps),
                sqAlignPct,
                static_cast<long long>(g_stats.fragsThrown), static_cast<long long>(g_stats.fragFriendlyHits),
                nnDistM, defSpreadM, atkInCircle, atkChgFlag, atkBlkKpi, defUrgFlag, defInCircleKpi, defGrOkFlag,
                clumpPct, static_cast<long long>(g_stats.clumpEvents), g_stats.sectorFlips,
                static_cast<long long>(g_stats.navFails), static_cast<long long>(g_stats.vaultFails),
                static_cast<long long>(g_stats.zDrops), static_cast<long long>(g_stats.stuckRedeploys),
                static_cast<unsigned long long>(g_stats.moonwalkTicks));
            if (g_cfg.zombieTeam == 1u || g_cfg.zombieTeam == 2u) {
                g_log("HLLAI zombie: team=%u spd=%.0f%% cap=%.0f%% swings=%lld hits=%lld kills=%lld",
                      static_cast<unsigned>(g_cfg.zombieTeam),
                      g_cfg.zombieSpeedScale * 100.0f,
                      g_cfg.zombieCapMult * 100.0f,
                      static_cast<long long>(g_stats.zombieSwings),
                      static_cast<long long>(g_stats.zombieMeleeHits),
                      static_cast<long long>(g_stats.zombieMeleeKills));
            }
        }
        if (worstStuck && worstStuckSec >= 1.2f) {
            const auto& wb = g_bots[worstStuck->pawn];
            const float detourRem = (wb.locoState == LocoState::SlopeDetour || wb.locoState == LocoState::LaneEscape)
                ? std::max(0.0f, wb.locoStateUntil - now) : 0.0f;
            g_log("HLLAI stall detail: team=%u leader=%d fsm=%u loco=%u crowd=%d stuck=%.2fs bypass=%.1fs pos=(%.0f,%.0f,%.0f)",
                worstStuck->team, wb.isLeader ? 1 : 0, static_cast<unsigned>(wb.tacState),
                static_cast<unsigned>(wb.locoState), wb.crowdIdx, wb.stuckSec, detourRem,
                worstStuck->pos.X, worstStuck->pos.Y, worstStuck->pos.Z);
        }

        {
            const FVector refPos = hasHumanPos ? humanPos : FVector{ 0.0f, 0.0f, 0.0f };
            const LivingActor* best[2] = { nullptr, nullptr };
            float bd[2] = { 1e30f, 1e30f };
            for (const auto& a : actors) {
                if (!a.isBot) continue;
                const FVector v = GetMoveVelocity(a.moveComp);
                const float spd = std::hypot(v.X, v.Y);
                const float d = hasHumanPos ? Dist2D(a.pos, refPos) : (10000.0f - spd);
                if (d < bd[0]) { bd[1] = bd[0]; best[1] = best[0]; bd[0] = d; best[0] = &a; }
                else if (d < bd[1]) { bd[1] = d; best[1] = &a; }
            }
            auto feetGap = [](const LivingActor& x) -> float {
                auto* p = reinterpret_cast<uint8_t*>(x.pawn);
                void* cap  = *reinterpret_cast<void**>(p + 0x290);
                void* mesh = *reinterpret_cast<void**>(p + 0x280);
                if (!IsValidUObject(cap) || !IsValidUObject(mesh)) return -999.0f;
                const float hh = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410);
                const float mz = *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(mesh) + 0x1D8);
                return mz - (x.pos.Z - hh);
            };
            for (int k = 0; k < 2; ++k) {
                if (!best[k]) continue;
                const LivingActor& a = *best[k];
                auto it = g_bots.find(a.pawn);
                if (it == g_bots.end()) continue;
                const BotRuntime& br = it->second;
                auto* p = reinterpret_cast<uint8_t*>(a.pawn);
                auto* m = reinterpret_cast<uint8_t*>(a.moveComp);
                void* cap = *reinterpret_cast<void**>(p + 0x290);
                const float hh = IsValidUObject(cap) ? *reinterpret_cast<const float*>(reinterpret_cast<uint8_t*>(cap) + 0x410) : -1.0f;
                const float yawErr = std::abs(WrapAngleRad(br.desiredYaw - GetActorYawRad(a.pawn))) * kRadDeg;
                auto* w = a.weapon ? reinterpret_cast<uint8_t*>(a.weapon) : nullptr;
                void* bodyMesh = *reinterpret_cast<void**>(p + 0x280);
                void* animInst = IsValidUObject(bodyMesh) ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(bodyMesh) + 0x640) : nullptr;
                const auto* ab = (IsValidUObject(animInst) && g_fnAnim3PClass && IsA(animInst, g_fnAnim3PClass()))
                    ? reinterpret_cast<const uint8_t*>(animInst) : nullptr;
                const float animSpd = ab ? *reinterpret_cast<const float*>(ab + 0x2C8) : -1.0f;
                const float animAimYaw = ab ? *reinterpret_cast<const float*>(ab + 0x2BC) : 0.0f;
                const unsigned animMov = ab ? *(ab + 0x2AC) : 0u;
                const unsigned animRun = ab ? *(ab + 0x2AE) : 0u; // IsCharacterRunning (+0x2AE via 0x00BD1200)
                const unsigned animMM  = ab ? *(ab + 0x2D0) : 0u; // CharacterMovementMode (+0x2D0, 1=MOVE_Walking)
                const unsigned animWT  = ab ? *(ab + 0x2D3) : 0u;
                const unsigned meshUro = IsValidUObject(bodyMesh) ? ((reinterpret_cast<const uint8_t*>(bodyMesh)[0x598] >> 1) & 1u) : 9u;
                g_log("HLLAI diag bot: d=%.0fm team=%u fsm=%u crowd=%d stuck=%.1f mode=%u floor=%u/%.1f hh=%.1f feetGap=%.1f stance=%u yawErr=%.0f aimYaw=%.0f uro=%u animSpd=%.0f(mov=%u,run=%u,mm=%u,wt=%u) tgt=%d human=%d cover=%d los=%u(%.0f/%.0f) ads=%u/%u clip=%u",
                    hasHumanPos ? (bd[k] * 0.01f) : -1.0f, a.team, static_cast<unsigned>(br.tacState), br.crowdIdx, br.stuckSec,
                    m ? *(m + 0x168) : 255, m ? *(m + 0x2F0) : 255,
                    m ? *reinterpret_cast<const float*>(m + 0x2F4) : -1.0f, hh, feetGap(a),
                    *(p + 0x144C), yawErr, animAimYaw, meshUro, animSpd, animMov, animRun, animMM, animWT,
                    br.targetPawn ? 1 : 0, br.targetIsHuman ? 1 : 0,
                    br.hasCover ? 1 : 0, br.losCode,
                    br.losHitDist, br.losTotal, (*(p + 0x12A8) >> 1) & 1u, *(p + 0x12A8) & 1u,
                    w ? *(w + 0x5FA) : 255);
            }
        }
    }
    if (false) {
    }
}

Config& GetConfig() { return g_cfg; }
const Stats& GetStats() { return g_stats; }

int GetGovernorLevel() {
    return g_sigGov.level;
}

void GetSigTierCounts(int outCounts[4]) {
    if (!outCounts) return;
    outCounts[0] = static_cast<int>(g_sigTierCounts[0]);
    outCounts[1] = static_cast<int>(g_sigTierCounts[1]);
    outCounts[2] = static_cast<int>(g_sigTierCounts[2]);
    outCounts[3] = static_cast<int>(g_sigTierCounts[3]);
}

int GetUroEnabledCount() {
    return static_cast<int>(g_uroEnabledCount);
}

TeamBattleIntel GetTeamBattleIntel(uint8_t team) {
    TeamBattleIntel out{};
    if (!g_ready || (team != 1 && team != 2)) return out;
    const auto& td = g_dir.teams[team];
    if (!td.hasAtk && !td.hasDef) return out;

    out.valid       = true;
    out.isOffensive = g_dir.isOffensive;
    out.atkSector   = td.hasAtk ? td.atk.index : 255;
    out.defSector   = td.hasDef ? td.def.index : 255;
    if (td.hasAtk) {
        out.activeObjSector = td.atk.index;
        out.objPos[0] = td.atk.pos.X;
        out.objPos[1] = td.atk.pos.Y;
        out.objPos[2] = td.atk.pos.Z;
        if (td.atk.hasGridCenter) {
            out.hasObjGridCenter = true;
            out.objGridCenter[0] = td.atk.gridCenterX;
            out.objGridCenter[1] = td.atk.gridCenterY;
        }
        out.activeMyCapProg = (team == 1) ? td.atk.progAxis : td.atk.progAllies;
    } else {
        out.activeObjSector = td.def.index;
        out.objPos[0] = td.def.pos.X;
        out.objPos[1] = td.def.pos.Y;
        out.objPos[2] = td.def.pos.Z;
        if (td.def.hasGridCenter) {
            out.hasObjGridCenter = true;
            out.objGridCenter[0] = td.def.gridCenterX;
            out.objGridCenter[1] = td.def.gridCenterY;
        }
    }
    if (td.hasDef) {
        out.defPos[0] = td.def.pos.X;
        out.defPos[1] = td.def.pos.Y;
        out.defPos[2] = td.def.pos.Z;
        out.activeEnemyCapProg = (team == 1) ? td.def.progAllies : td.def.progAxis;
    } else {
        out.defPos[0] = out.objPos[0];
        out.defPos[1] = out.objPos[1];
        out.defPos[2] = out.objPos[2];
    }
    // Count owned playable sectors & compute exact oriented blue/red sector strip geometry
    float fx = 0.0f, fy = 0.0f;
    if (td.hasHQ) {
        const float dx = td.oppHQ.X - td.ownHQ.X;
        const float dy = td.oppHQ.Y - td.ownHQ.Y;
        const float dl = std::hypot(dx, dy);
        if (dl > 1000.0f) { fx = dx / dl; fy = dy / dl; }
    }
    if (fx * fx + fy * fy < 0.01f) {
        const float rad = td.enemyApproachYawDeg * 0.0174532925f;
        fx = std::cos(rad);
        fy = std::sin(rad);
    }
    out.frontAxis[0] = fx;
    out.frontAxis[1] = fy;
    const float rx = -fy, ry = fx;

    const int activeRow = td.hasAtk ? td.atk.row : td.def.row;
    float minGridStepCm = 1e9f;
    for (size_t i = 0; i < g_dir.sectors.size(); ++i) {
        const auto& si = g_dir.sectors[i];
        if (si.team <= 2u) out.sectorsOwned[si.team]++;
        if (si.hasGridCenter) {
            for (size_t j = i + 1; j < g_dir.sectors.size(); ++j) {
                const auto& sj = g_dir.sectors[j];
                if (!sj.hasGridCenter || si.row == sj.row) continue;
                const float dFront = std::fabs((si.gridCenterX - sj.gridCenterX) * fx +
                                               (si.gridCenterY - sj.gridCenterY) * fy);
                if (dFront >= 18000.0f && dFront <= 60000.0f && dFront < minGridStepCm) {
                    minGridStepCm = dFront;
                }
            }
        }
    }
    out.objSectorHalfCm = (minGridStepCm < 80000.0f)
        ? std::clamp(minGridStepCm * 0.5f, 15000.0f, 24000.0f) : 20000.0f;

    // Compute exact playable blue/red strip centerline & lateral bounds from ALL tiles sharing activeRow
    float sumFront = 0.0f;
    float minCross = 1e30f, maxCross = -1e30f;
    int tileCnt = 0;
    for (const auto& t : g_dir.allTiles) {
        if (t.row != activeRow) continue;
        const float pf = t.x * fx + t.y * fy;
        const float pc = t.x * rx + t.y * ry;
        sumFront += pf;
        if (pc < minCross) minCross = pc;
        if (pc > maxCross) maxCross = pc;
        tileCnt++;
    }
    if (tileCnt > 0) {
        const float avgFront = sumFront / static_cast<float>(tileCnt);
        const float avgCross = (minCross + maxCross) * 0.5f;
        out.hasObjStripBounds   = true;
        out.objStripCenter[0]   = avgFront * fx + avgCross * rx;
        out.objStripCenter[1]   = avgFront * fy + avgCross * ry;
        out.objStripHalfWidthCm = std::clamp(((maxCross - minCross) * 0.5f) + out.objSectorHalfCm,
                                             out.objSectorHalfCm, 68000.0f);
    }
    out.hasOwnHQ = td.hasHQ;
    if (td.hasHQ) {
        out.ownHQPos[0] = td.ownHQ.X;
        out.ownHQPos[1] = td.ownHQ.Y;
        out.ownHQPos[2] = td.ownHQ.Z;
    }
    out.enemyApproachPos[0] = td.enemyApproachPos.X;
    out.enemyApproachPos[1] = td.enemyApproachPos.Y;
    out.enemyApproachPos[2] = td.enemyApproachPos.Z;
    out.enemyApproachYawDeg = td.enemyApproachYawDeg;
    out.mainPushLane        = td.mainPushLane;
    out.defUrgent           = td.defUrgent;
    out.atkCharge           = td.atkCharge;
    out.defAlertLevel       = td.defAlertLevel;
    out.atkPlaybook         = static_cast<uint8_t>(td.atkPlaybook);
    out.defPlaybook         = static_cast<uint8_t>(td.defPlaybook);
    out.wantArmorSpearhead  = td.wantArmorSpearhead;
    out.wantArmorDefense    = td.wantArmorDefense;
    return out;
}

CommanderFireIntent GetCommanderFireIntent(uint8_t team) {
    CommanderFireIntent out{};
    if (!g_ready || (team != 1 && team != 2)) return out;
    const auto& td = g_dir.teams[team];
    if (!td.hasAtk && !td.hasDef) return out;
    const uint8_t enemyTeam = static_cast<uint8_t>(3 - team);

    // 1. EmergencyDefend: defenders with defAlertLevel >= 1 OR >= 6 enemies within 65m of def.pos
    if (td.hasDef) {
        int enemiesNearDef = 0;
        float sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
        g_spatialGrid.ForEachOnTeam(enemyTeam, [&](const SpatialGrid::Entry& e) {
            const float d = Dist2D(FVector{ e.x, e.y, e.z }, td.def.pos);
            if (d <= 6500.0f) {
                enemiesNearDef++;
                sumX += e.x;
                sumY += e.y;
                sumZ += e.z;
            }
        });
        if (td.defAlertLevel >= 1 || enemiesNearDef >= 6) {
            out.kind             = FireIntentKind::EmergencyDefend;
            out.preferredStrike  = 1; // BombingRun
            out.fallbackStrike   = 2; // ArtilleryBarrage
            out.urgency          = (td.defAlertLevel >= 2) ? 0.98f : 0.85f;
            out.allowDangerClose = true;
            out.hasFocus         = true;
            out.focusRadiusCm    = 6500.0f;
            if (enemiesNearDef > 0) {
                const float inv = 1.0f / static_cast<float>(enemiesNearDef);
                out.focusPos[0] = sumX * inv;
                out.focusPos[1] = sumY * inv;
                out.focusPos[2] = sumZ * inv;
            } else {
                const float fx = td.hasSmoothApp ? td.smoothAppX : 1.0f;
                const float fy = td.hasSmoothApp ? td.smoothAppY : 0.0f;
                out.focusPos[0] = td.def.pos.X + fx * 3500.0f;
                out.focusPos[1] = td.def.pos.Y + fy * 3500.0f;
                out.focusPos[2] = td.def.pos.Z;
            }
            return out;
        }
    }

    InfantryCluster eClusters[16]{};
    const int nCl = g_spatialGrid.ExtractClusters(enemyTeam, eClusters, 16);

    // 2. PrepAssault: attackers in MassedWave OR FireAndManeuver stalled OR low circle presence with staged force
    if (td.hasAtk &&
        ((td.atkPlaybook == AtkPlaybook::MassedWave && (td.wavePhase == TeamDirector::WavePhase::Gather || td.atkInAtkCircle < 5)) ||
         (td.pressureSec >= 10.0f) || (td.atkInAtkCircle < 3 && td.atkStagedNear >= 6))) {
        bool ownBombActive = false;
        for (const auto& n : g_dir.airStrikes) {
            if (n.team == team && (n.strikeKind == 1 || n.strikeKind == 2) &&
                g_simTime >= n.orderedAt && g_simTime <= n.impactEndAt + 10.0f) {
                ownBombActive = true;
                break;
            }
        }
        if (!ownBombActive) {
            out.kind             = FireIntentKind::PrepAssault;
            out.preferredStrike  = 1; // BombingRun
            out.fallbackStrike   = 2; // ArtilleryBarrage
            out.urgency          = 0.86f;
            out.allowDangerClose = false;
            out.hasFocus         = true;
            out.focusRadiusCm    = 7500.0f;
            const InfantryCluster* bestCl = nullptr;
            for (int i = 0; i < nCl; ++i) {
                if (Dist2D(FVector{ eClusters[i].x, eClusters[i].y, eClusters[i].z }, td.atk.pos) <= 9500.0f) {
                    if (!bestCl || eClusters[i].count > bestCl->count) bestCl = &eClusters[i];
                }
            }
            if (bestCl) {
                out.focusPos[0] = bestCl->x;
                out.focusPos[1] = bestCl->y;
                out.focusPos[2] = bestCl->z;
            } else {
                out.focusPos[0] = td.atk.pos.X;
                out.focusPos[1] = td.atk.pos.Y;
                out.focusPos[2] = td.atk.pos.Z;
            }
            return out;
        }
    }

    // 3. DisruptStaging: defenders with enemy staging cluster 60..145m out from def.pos
    if (td.hasDef && nCl > 0) {
        const InfantryCluster* bestStage = nullptr;
        for (int i = 0; i < nCl; ++i) {
            const float d = Dist2D(FVector{ eClusters[i].x, eClusters[i].y, eClusters[i].z }, td.def.pos);
            if (d >= 6000.0f && d <= 14500.0f && eClusters[i].count >= 4) {
                if (!bestStage || eClusters[i].count > bestStage->count) bestStage = &eClusters[i];
            }
        }
        if (bestStage) {
            out.kind             = FireIntentKind::DisruptStaging;
            out.preferredStrike  = (bestStage->count >= 5) ? 1 : 2; // BombingRun or ArtilleryBarrage
            out.fallbackStrike   = 4; // StrafingRun
            out.urgency          = 0.68f;
            out.allowDangerClose = false;
            out.hasFocus         = true;
            out.focusPos[0]      = bestStage->x;
            out.focusPos[1]      = bestStage->y;
            out.focusPos[2]      = bestStage->z;
            out.focusRadiusCm    = 5500.0f;
            return out;
        }
    }

    // 4. ClearForwardScreen: attackers in FireAndManeuver / MultiAxisPincer facing outer defenders (35..135m)
    if (td.hasAtk &&
        (td.atkPlaybook == AtkPlaybook::FireAndManeuver || td.atkPlaybook == AtkPlaybook::MultiAxisPincer) &&
        nCl > 0) {
        const InfantryCluster* bestOuter = nullptr;
        for (int i = 0; i < nCl; ++i) {
            const float d = Dist2D(FVector{ eClusters[i].x, eClusters[i].y, eClusters[i].z }, td.atk.pos);
            if (d >= 3500.0f && d <= 13500.0f && eClusters[i].count >= 3) {
                if (!bestOuter || eClusters[i].count > bestOuter->count) bestOuter = &eClusters[i];
            }
        }
        if (bestOuter) {
            out.kind             = FireIntentKind::ClearForwardScreen;
            out.preferredStrike  = 4; // StrafingRun
            out.fallbackStrike   = 2; // ArtilleryBarrage
            out.urgency          = 0.62f;
            out.allowDangerClose = false;
            out.hasFocus         = true;
            out.focusPos[0]      = bestOuter->x;
            out.focusPos[1]      = bestOuter->y;
            out.focusPos[2]      = bestOuter->z;
            out.focusRadiusCm    = 5000.0f;
            return out;
        }
    }

    // 5. EliminateArmor: PrecisionStrike ONLY (never hijacks BombingRun/Strafe; urgency 0.64 respects soft peer pacing!)
    {
        const FVector objRef = td.hasDef ? td.def.pos : td.atk.pos;
        const float ref3[3]  = { objRef.X, objRef.Y, objRef.Z };
        void* eTankAct       = nullptr;
        float eTankAim[3]    = { 0.0f, 0.0f, 0.0f };
        float eTankDist      = 0.0f;
        bool foundTank = HLLTank::QueryEnemyTankForAT(team, ref3, 500.0f, 20000.0f, &eTankAct, eTankAim, &eTankDist);
        if (!foundTank && td.hasAtk && td.hasDef) {
            const float atkRef3[3] = { td.atk.pos.X, td.atk.pos.Y, td.atk.pos.Z };
            foundTank = HLLTank::QueryEnemyTankForAT(team, atkRef3, 500.0f, 20000.0f, &eTankAct, eTankAim, &eTankDist);
        }
        if (foundTank && eTankAct != nullptr) {
            out.kind             = FireIntentKind::EliminateArmor;
            out.preferredStrike  = 3; // PrecisionStrike ONLY
            out.fallbackStrike   = 0; // Never steal BombingRun/StrafingRun!
            out.urgency          = 0.64f;
            out.allowDangerClose = false;
            out.hasFocus         = true;
            out.focusPos[0]      = eTankAim[0];
            out.focusPos[1]      = eTankAim[1];
            out.focusPos[2]      = eTankAim[2];
            out.focusRadiusCm    = 3500.0f;
            return out;
        }
    }

    return out; // FireIntentKind::None
}

void NotifyAirStrikeOrdered(const AirStrikeNotice& notice) {
    if (!g_ready || (notice.team != 1 && notice.team != 2)) return;
    AirStrikeNotice n = notice;
    // Rebase caller's timestamps (WorldTime / ServerTime / relative offsets) into ai_engine's g_simTime clock
    const float startDelay = std::clamp(notice.impactStartAt - notice.orderedAt, 0.0f, 180.0f);
    const float endDelay   = std::clamp(notice.impactEndAt   - notice.orderedAt, startDelay + 1.0f, 240.0f);
    n.orderedAt     = g_simTime;
    n.impactStartAt = g_simTime + startDelay;
    n.impactEndAt   = g_simTime + endDelay;
    if (!std::isfinite(n.halfLenCm)   || n.halfLenCm   < 500.0f) n.halfLenCm   = 8500.0f;
    if (!std::isfinite(n.halfWidthCm) || n.halfWidthCm < 500.0f) n.halfWidthCm = 2200.0f;
    if (!std::isfinite(n.yawRad)) n.yawRad = 0.0f;
    g_dir.airStrikes[g_dir.airStrikeHead] = n;
    g_dir.airStrikeHead = (g_dir.airStrikeHead + 1) % static_cast<int>(g_dir.airStrikes.size());
    if (g_log) {
        g_log("Director airNotice: team=%u kind=%u center=(%.0f,%.0f) yaw=%.0f len=%.0f wid=%.0f impact=+%.1f..+%.1fs",
              static_cast<unsigned>(n.team), static_cast<unsigned>(n.strikeKind),
              n.centerX, n.centerY, n.yawRad * kRadDeg, n.halfLenCm, n.halfWidthCm,
              startDelay, endDelay);
    }
}

InfantryFireRequest GetInfantryFireRequest(uint8_t team, float now) {
    if (!g_ready || (team != 1 && team != 2)) return InfantryFireRequest{};
    const auto& r = g_infFireReq[team];
    if (!r.active || now >= r.expiresAt) return InfantryFireRequest{};
    return r;
}

void PostTankAtHelpRequest(uint8_t team, const float tankPos[3], const float threatPos[3], float now) {
    if (!g_ready || (team != 1 && team != 2) || !tankPos || !threatPos) return;
    auto& r = g_tankAtReq[team];
    r.active       = true;
    r.tankPos[0]   = tankPos[0];   r.tankPos[1]   = tankPos[1];   r.tankPos[2]   = tankPos[2];
    r.threatPos[0] = threatPos[0]; r.threatPos[1] = threatPos[1]; r.threatPos[2] = threatPos[2];
    r.expiresAt    = (now > 0.0f ? now : g_simTime) + 12.0f;
}

int GetInfantryClusters(uint8_t team, InfantryCluster* outClusters, int maxClusters) {
    if (!g_ready || !outClusters || maxClusters <= 0) return 0;
    return g_spatialGrid.ExtractClusters(team, outClusters, maxClusters);
}

int GetActiveEnemyGarrisons(uint8_t myTeam, float outXY[][2], int maxOut) {
    if (!g_ready || !outXY || maxOut <= 0 || (myTeam != 1 && myTeam != 2)) return 0;
    const uint8_t enemyTeam = static_cast<uint8_t>(3 - myTeam);
    int count = 0;
    for (const auto& gr : g_activeGarrisons) {
        if (gr.team != enemyTeam) continue;
        outXY[count][0] = gr.pos.X;
        outXY[count][1] = gr.pos.Y;
        if (++count >= maxOut) break;
    }
    return count;
}

bool GetHumanPosition(float* outPos3) {
    if (!outPos3 || !g_hasCachedHumanPos) return false;
    outPos3[0] = g_cachedHumanPos.X;
    outPos3[1] = g_cachedHumanPos.Y;
    outPos3[2] = g_cachedHumanPos.Z;
    return true;
}

bool GetTeamObjectivePoint(uint8_t team, float* outPos3, uint8_t* outSectorIdx) {
    if (!outPos3 || (team != 1 && team != 2)) return false;
    const auto& td = g_dir.teams[team];
    if (td.hasAtk) {
        outPos3[0] = td.atk.pos.X; outPos3[1] = td.atk.pos.Y; outPos3[2] = td.atk.pos.Z;
        if (outSectorIdx) *outSectorIdx = td.atk.index;
        return true;
    }
    if (td.hasDef) {
        outPos3[0] = td.def.pos.X; outPos3[1] = td.def.pos.Y; outPos3[2] = td.def.pos.Z;
        if (outSectorIdx) *outSectorIdx = td.def.index;
        return true;
    }
    return false;
}

bool GetTeamEscortPoint(uint8_t team, float* outPos3) {
    if (!outPos3 || (team != 1 && team != 2)) return false;
    FVector objective{};
    bool hasObj = false;
    const auto& td = g_dir.teams[team];
    if (td.hasAtk) { objective = td.atk.pos; hasObj = true; }
    else if (td.hasDef) { objective = td.def.pos; hasObj = true; }
    if (!hasObj) return false;

    // Pick the densest friendly infantry squad leader cluster advancing toward the active Strongpoint,
    // maintaining a ~18m armored-support standoff behind the lead infantry element.
    FVector bestPos{};
    float bestScore = -1e30f;
    bool hasCluster = false;
    for (const auto& kv : g_dir.squads) {
        const auto& sq = kv.second;
        if (static_cast<uint8_t>(kv.first >> 32) != team || !sq.leaderAlive || sq.memberCount <= 0) continue;
        int nearby = 0;
        for (const auto& kv2 : g_dir.squads) {
            if (static_cast<uint8_t>(kv2.first >> 32) == team && kv2.second.leaderAlive &&
                Dist2D(sq.leaderPos, kv2.second.leaderPos) < 6000.0f) {
                nearby += kv2.second.memberCount;
            }
        }
        const float dObj = Dist2D(sq.leaderPos, objective);
        const float score = static_cast<float>(std::min(nearby, 14)) * 1800.0f - dObj;
        if (score > bestScore) {
            bestScore = score;
            bestPos = sq.leaderPos;
            hasCluster = true;
        }
    }
    if (!hasCluster) {
        outPos3[0] = objective.X;
        outPos3[1] = objective.Y;
        outPos3[2] = objective.Z;
        return true;
    }
    const float dg = Dist2D(bestPos, objective);
    FVector goal = bestPos;
    if (dg > 2200.0f) {
        const float ang = std::atan2(objective.Y - bestPos.Y, objective.X - bestPos.X);
        const float lead = std::min(1400.0f, dg * 0.30f);
        goal.X = bestPos.X + std::cos(ang) * lead;
        goal.Y = bestPos.Y + std::sin(ang) * lead;
    } else if (dg > 100.0f) {
        const float ang = std::atan2(bestPos.Y - objective.Y, bestPos.X - objective.X);
        goal.X = objective.X + std::cos(ang) * 1800.0f;
        goal.Y = objective.Y + std::sin(ang) * 1800.0f;
    }
    outPos3[0] = goal.X;
    outPos3[1] = goal.Y;
    outPos3[2] = goal.Z;
    return true;
}

bool IsSmokeBlockingSegment(const float* a3, const float* b3) {
    if (!a3 || !b3) return false;
    return IsSegmentBlockedBySmoke(FVector{ a3[0], a3[1], a3[2] }, FVector{ b3[0], b3[1], b3[2] });
}

} // namespace HLLAI
