// =============================================================================
// HLLTank Platform Adapter Implementation
//
// Supports both Steam (HLL-Win64-Shipping.exe, 76,779,008 bytes) and Epic Games
// Store (HLLEpicGamesStore-Win64-Shipping.exe, 76,773,376 bytes) via verified
// dual-build RVA tables + 27 atomic 16-byte entry signatures, plus native
// ScopedSuppressBotLocalCtrl audio fix.
// =============================================================================

#include "tank_platform.h"
#include "bot_local_guard.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace HLLTank {

namespace {

// ---------------------------------------------------------------------------
// Dual-Build Verified RVAs & StaticClass Entry Signatures (UE 4.25 Shipping)
// ---------------------------------------------------------------------------
struct TankRvaProfile {
    HLLBuild::Target target;

    uintptr_t aBaseTankStaticClass;
    uintptr_t aBaseVehicleStaticClass;
    uintptr_t aBaseReconStaticClass;
    uintptr_t aBaseHalftrackStaticClass;
    uintptr_t aBaseTruckStaticClass;
    uintptr_t aBaseJeepStaticClass;
    uintptr_t aSpgStaticClass;
    uintptr_t aOutpostStaticClass;
    uintptr_t armourWeapProjStaticClass;
    uintptr_t armourWeapHowitzerStaticClass;
    uintptr_t armourWeapBallisticStaticClass;
    uintptr_t vehicleMgCtrlStaticClass;
    uintptr_t aSpaProjStaticClass;
    uintptr_t botStaticClass;
    uintptr_t charStaticClass;
    uintptr_t psStaticClass;
    uintptr_t serverUpdateStateImpl;
    uintptr_t getForwardSpeed;
    uintptr_t getEngineRotSpeed;
    uintptr_t turret2UpdateRotation;
    uintptr_t turret2InterpTurret;
    uintptr_t armourWeapLoad;
    uintptr_t armourWeapUnload;
    uintptr_t armourWeapSimFire;
    uintptr_t armourWeapStopSimFire;
    uintptr_t armourWeapFire;
    uintptr_t armourWeapHowitzerFire;
    uintptr_t armourWeapBallisticFire;
    uintptr_t driverSeatUpdateHullMg;
    uintptr_t primSetPhysLinVel;
    uintptr_t primSetPhysAngVelRad;
    uintptr_t primGetPhysLinVel;
    uintptr_t primGetPhysAngVelRad;
    uintptr_t primWakeAllBodies;
    uintptr_t aBaseTankOnRepEngine;
    uintptr_t aBaseVehicleOnRepEngine;
    uintptr_t aBaseTankOnRepSeat;
    uintptr_t aHllSeatEnterSeat;
    uintptr_t armourHealthForceKill;
    uintptr_t lineTrace;
    uintptr_t defaultRespParam;
    uintptr_t k2SetActorLocation;
    uintptr_t k2SetActorLocationAndRot;
    uintptr_t aActorGetActorBounds;
    uintptr_t aShooterProjStaticClass;
    uintptr_t projMoveCompStaticClass;
    uintptr_t uSkelMeshCompStaticClass;
    uintptr_t audioSetVolume;
    uintptr_t audioSetUISound;
    uintptr_t guObjectArray;
    uintptr_t guObjectCount;
    uintptr_t bNamePoolInitialized;
    uintptr_t namePoolData;

    // Profile-specific 16-byte StaticClass signatures (RIP-relative displacement differs by build)
    uint8_t sigABaseTankStaticClass[16];
    uint8_t sigABaseVehicleStaticClass[16];
    uint8_t sigABaseReconStaticClass[16];
    uint8_t sigABaseHalftrackStaticClass[16];
    uint8_t sigABaseTruckStaticClass[16];
    uint8_t sigABaseJeepStaticClass[16];
    uint8_t sigASpgStaticClass[16];
    uint8_t sigAOutpostStaticClass[16];
    uint8_t sigArmourWeapProjClass[16];
    uint8_t sigArmourWeapHowitzerClass[16];
    uint8_t sigArmourWeapBallisticClass[16];
    uint8_t sigVehicleMgCtrlClass[16];
    uint8_t sigASpaProjStaticClass[16];
    uint8_t sigBotStaticClass[16];
    uint8_t sigCharStaticClass[16];
    uint8_t sigPSStaticClass[16];
    uint8_t sigAShooterProjClass[16];
    uint8_t sigProjMoveCompClass[16];
    uint8_t sigUSkelMeshCompClass[16];
    uint8_t sigArmourForceKill[16];
};

constexpr TankRvaProfile kProfileSteam = {
    HLLBuild::Target::Steam,
    0x00E98AD0, // ABaseTank::GetPrivateStaticClass
    0x00E99A30, // ABaseVehicle::GetPrivateStaticClass
    0x00E986E0, // ABaseReconVehicle::GetPrivateStaticClass
    0x00E980F0, // ABaseHalftrack::GetPrivateStaticClass
    0x00E99640, // ABaseTruck::GetPrivateStaticClass
    0x00E983D0, // ABaseJeep::GetPrivateStaticClass
    0x00F4B8D0, // ASelfPropelledArtillery::GetPrivateStaticClass
    0x00F36260, // AOutpost::GetPrivateStaticClass
    0x00EC2300, // AHLLArmourWeapon_Projectile::GetPrivateStaticClass
    0x00EC1DE0, // AHLLArmourWeapon_MountedHowitzer::GetPrivateStaticClass
    0x00EC09F0, // AHLLArmourWeapon_Ballistic::GetPrivateStaticClass
    0x00F8E920, // UVehicleMGController::GetPrivateStaticClass
    0x00F4BE20, // ASelfPropelledArtilleryProjectile::GetPrivateStaticClass
    0x00F4F830, // AShooterBot::GetPrivateStaticClass
    0x00F51CF0, // AShooterCharacter::GetPrivateStaticClass
    0x00F746B0, // AShooterPlayerState::GetPrivateStaticClass
    0x006A9840, // UWheeledVehicleMovementComponent::ServerUpdateState_Implementation
    0x006A0940, // UWheeledVehicleMovementComponent::GetForwardSpeed
    0x006A0890, // UWheeledVehicleMovementComponent::GetEngineRotationSpeed
    0x00A55420, // UPitchYawControllerComponent::ServerUpdateRotation_Implementation
    0x00A56560, // UPitchYawControllerComponent::TickRotation
    0x00DD8560, // AHLLArmourWeapon::Server_LoadWeapon_Implementation
    0x00DD85F0, // AHLLArmourWeapon::Server_UnloadWeapon_Implementation
    0x00DD8660, // AHLLArmourWeapon::SimulateWeaponFire
    0x00DD9280, // AHLLArmourWeapon::StopSimulatingWeaponFire
    0x00DDF7E0, // AHLLArmourWeapon_Projectile::Server_FireWeapon_Implementation
    0x00DDEDC0, // AHLLArmourWeapon_MountedHowitzer::Server_FireWeapon_Implementation
    0x00DDB5C0, // AHLLArmourWeapon_Ballistic::Server_FireWeapon_Implementation
    0x00C23AC0, // ATankDriverSeat::Server_UpdateHullMGRotation_Implementation
    0x027F7780, // UPrimitiveComponent::SetPhysicsLinearVelocity
    0x027F7730, // UPrimitiveComponent::SetPhysicsAngularVelocityInRadians
    0x027EB7E0, // UPrimitiveComponent::GetPhysicsLinearVelocity
    0x027EB790, // UPrimitiveComponent::GetPhysicsAngularVelocityInRadians
    0x027FA1F0, // UPrimitiveComponent::WakeAllRigidBodies
    0x00DE9580, // ABaseTank::OnRep_EngineStarted
    0x00DEF630, // ABaseVehicle::OnRep_EngineStarted
    0x00DE95D0, // ABaseTank::OnRep_Seat
    0x00C27E10, // AHLLSeat::AddOccupant
    0x00DB9900, // UHLLArmourHealthComponent::ForceKill
    0x024096B0, // UWorld::LineTraceSingleByChannel
    0x0472C160, // FCollisionResponseParams::DefaultResponseParam
    0x02303350, // AActor::K2_SetActorLocation
    0x023034C0, // AActor::K2_SetActorLocationAndRotation
    0x022F8D90, // AActor::GetActorBounds
    0x00F774E0, // AShooterProjectile::GetPrivateStaticClass
    0x02AE9140, // UProjectileMovementComponent::GetPrivateStaticClass
    0x02AF97A0, // USkeletalMeshComponent::GetPrivateStaticClass
    0x0243ABE0, // UAudioComponent::SetVolumeMultiplier
    0x0243A560, // UAudioComponent::SetUISound
    0x0460F740, // GUObjectArray.ObjObjects.Objects
    0x0460F754, // GUObjectArray.ObjObjects.NumElements
    0x045E3730, // bNamePoolInitialized
    0x045E3740, // NamePoolData
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x15, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xE7, 0x06, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0x17, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x1D, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x3F, 0x0A, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xC7, 0x1A, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x27, 0xDE, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x47, 0xFF, 0x59 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xB1, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x8F, 0xB5, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xFF, 0xC7, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x0D, 0x55 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0xD9, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x4F, 0xA4, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xE7, 0x85, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA7, 0x84, 0x56 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x58, 0x56 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0x55, 0xC7 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x63, 0xC6 },
    { 0x40, 0x53, 0x56, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x67, 0x9F, 0x6D }
};

constexpr TankRvaProfile kProfileEpic = {
    HLLBuild::Target::Epic,
    0x00E98010, // ABaseTank::GetPrivateStaticClass (-0xAC0)
    0x00E98F70, // ABaseVehicle::GetPrivateStaticClass (-0xAC0)
    0x00E97C20, // ABaseReconVehicle::GetPrivateStaticClass (-0xAC0)
    0x00E97630, // ABaseHalftrack::GetPrivateStaticClass (-0xAC0)
    0x00E98B80, // ABaseTruck::GetPrivateStaticClass (-0xAC0)
    0x00E97910, // ABaseJeep::GetPrivateStaticClass (-0xAC0)
    0x00F4AC80, // ASelfPropelledArtillery::GetPrivateStaticClass (-0xC50)
    0x00F35610, // AOutpost::GetPrivateStaticClass (-0xC50)
    0x00EC1840, // AHLLArmourWeapon_Projectile::GetPrivateStaticClass (-0xAC0)
    0x00EC1320, // AHLLArmourWeapon_MountedHowitzer::GetPrivateStaticClass (-0xAC0)
    0x00EBFF30, // AHLLArmourWeapon_Ballistic::GetPrivateStaticClass (-0xAC0)
    0x00F8DCD0, // UVehicleMGController::GetPrivateStaticClass (-0xC50)
    0x00F4B1D0, // ASelfPropelledArtilleryProjectile::GetPrivateStaticClass (-0xC50)
    0x00F4EBE0, // AShooterBot::GetPrivateStaticClass (-0xC50)
    0x00F510A0, // AShooterCharacter::GetPrivateStaticClass (-0xC50)
    0x00F73A60, // AShooterPlayerState::GetPrivateStaticClass (-0xC50)
    0x006A9840, // UWheeledVehicleMovementComponent::ServerUpdateState_Implementation (+0x0)
    0x006A0940, // UWheeledVehicleMovementComponent::GetForwardSpeed (+0x0)
    0x006A0890, // UWheeledVehicleMovementComponent::GetEngineRotationSpeed (+0x0)
    0x00A55430, // UPitchYawControllerComponent::ServerUpdateRotation_Implementation (+0x10)
    0x00A56570, // UPitchYawControllerComponent::TickRotation (+0x10)
    0x00DD7BF0, // AHLLArmourWeapon::Server_LoadWeapon_Implementation (-0x970)
    0x00DD7C80, // AHLLArmourWeapon::Server_UnloadWeapon_Implementation (-0x970)
    0x00DD7CF0, // AHLLArmourWeapon::SimulateWeaponFire (-0x970)
    0x00DD8910, // AHLLArmourWeapon::StopSimulatingWeaponFire (-0x970)
    0x00DDEE70, // AHLLArmourWeapon_Projectile::Server_FireWeapon_Implementation (-0x970)
    0x00DDE450, // AHLLArmourWeapon_MountedHowitzer::Server_FireWeapon_Implementation (-0x970)
    0x00DDAC50, // AHLLArmourWeapon_Ballistic::Server_FireWeapon_Implementation (-0x970)
    0x00C24740, // ATankDriverSeat::Server_UpdateHullMGRotation_Implementation (+0xC80)
    0x027F6AC0, // UPrimitiveComponent::SetPhysicsLinearVelocity (-0xCC0)
    0x027F6A70, // UPrimitiveComponent::SetPhysicsAngularVelocityInRadians (-0xCC0)
    0x027EAB20, // UPrimitiveComponent::GetPhysicsLinearVelocity (-0xCC0)
    0x027EAAD0, // UPrimitiveComponent::GetPhysicsAngularVelocityInRadians (-0xCC0)
    0x027F9530, // UPrimitiveComponent::WakeAllRigidBodies (-0xCC0)
    0x00DE8C10, // ABaseTank::OnRep_EngineStarted (-0x970)
    0x00DEECC0, // ABaseVehicle::OnRep_EngineStarted (-0x970)
    0x00DE8C60, // ABaseTank::OnRep_Seat (-0x970)
    0x00C28A90, // AHLLSeat::AddOccupant (+0xC80)
    0x00DB8F90, // UHLLArmourHealthComponent::ForceKill (-0x970)
    0x02408A20, // UWorld::LineTraceSingleByChannel (-0xC90)
    0x0472AFA0, // FCollisionResponseParams::DefaultResponseParam (-0x11C0)
    0x023026C0, // AActor::K2_SetActorLocation (-0xC90)
    0x02302830, // AActor::K2_SetActorLocationAndRotation (-0xC90)
    0x022F8100, // AActor::GetActorBounds (-0xC90)
    0x00F76890, // AShooterProjectile::GetPrivateStaticClass (-0xC50)
    0x02AE8480, // UProjectileMovementComponent::GetPrivateStaticClass (-0xCC0)
    0x02AF8AE0, // USkeletalMeshComponent::GetPrivateStaticClass (-0xCC0)
    0x02439F50, // UAudioComponent::SetVolumeMultiplier (-0xC90)
    0x024398D0, // UAudioComponent::SetUISound (-0xC90)
    0x0460E580, // GUObjectArray.ObjObjects.Objects (-0x11C0)
    0x0460E594, // GUObjectArray.ObjObjects.NumElements (-0x11C0)
    0x045E2570, // bNamePoolInitialized (-0x11C0)
    0x045E2580, // NamePoolData (-0x11C0)
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x0E, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xE7, 0xFF, 0x62 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xF7, 0x10, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x16, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x3F, 0x03, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xC7, 0x13, 0x63 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xB7, 0xD8, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xD7, 0xF9, 0x59 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xAA, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x8F, 0xAE, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xFF, 0xC0, 0x60 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x07, 0x08, 0x55 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x67, 0xD4, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x9E, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x77, 0x80, 0x58 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x37, 0x7F, 0x56 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x6F, 0x53, 0x56 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0x50, 0xC7 },
    { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x5E, 0xC6 },
    { 0x40, 0x53, 0x56, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x27, 0x97, 0x6D }
};

const TankRvaProfile* SelectProfile(HLLBuild::Target target) {
    if (target == HLLBuild::Target::Steam) return &kProfileSteam;
    if (target == HLLBuild::Target::Epic)  return &kProfileEpic;
    return nullptr;
}

// Exact 16-byte entry signatures (byte-identical across Steam & Epic)
constexpr uint8_t kSig_ServerUpdateState[]       = { 0x8B, 0x91, 0xE8, 0x02, 0x00, 0x00, 0x45, 0x33, 0xC0, 0x0F, 0xB6, 0x44, 0x24, 0x38, 0x83, 0xE2 };
constexpr uint8_t kSig_GetForwardSpeed[]         = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x83, 0xB9, 0xF8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x57 };
constexpr uint8_t kSig_GetEngineRotSpeed[]       = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x81, 0x00, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xD9 };
constexpr uint8_t kSig_Turret2UpdateRot[]        = { 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x01 };
constexpr uint8_t kSig_Turret2Interp[]           = { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F };
constexpr uint8_t kSig_ArmourWeapLoad[]          = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_ArmourWeapUnload[]        = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_ArmourWeapSimFire[]       = { 0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0x88, 0x48, 0x81, 0xEC, 0x78, 0x01, 0x00, 0x00, 0x48 };
constexpr uint8_t kSig_ArmourWeapStopSimFire[]   = { 0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xF9, 0x48, 0x89, 0x5C, 0x24, 0x48, 0x8B, 0x99 };
constexpr uint8_t kSig_ArmourWeapFire[]          = { 0x40, 0x55, 0x53, 0x56, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0x28, 0xFF, 0xFF, 0xFF, 0x48, 0x81 };
constexpr uint8_t kSig_ArmourWeapHowitzerFire[]  = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_ArmourWeapBallisticFire[] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48 };
constexpr uint8_t kSig_DriverSeatUpdateHullMg[]  = { 0x48, 0x8B, 0x89, 0x10, 0x0A, 0x00, 0x00, 0x48, 0x85, 0xC9, 0x74, 0x08, 0x0F, 0x57, 0xD2, 0xE9 };
constexpr uint8_t kSig_PrimSetPhysVel[]          = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x41, 0x0F, 0xB6 };
constexpr uint8_t kSig_PrimGetPhysVel[]          = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x8B, 0x09, 0x49, 0x8B, 0xC0, 0x48, 0x8B, 0xDA, 0x41 };
constexpr uint8_t kSig_PrimWakeAllBodies[]       = { 0x48, 0x83, 0xEC, 0x28, 0x33, 0xC0, 0x48, 0x89, 0x44, 0x24, 0x30, 0x48, 0x8B, 0x01, 0x48, 0x8B };
constexpr uint8_t kSig_ABaseTankOnRepEngine[]    = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0x30, 0x04, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0xA8 };
constexpr uint8_t kSig_ABaseVehOnRepEngine[]     = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF6, 0x81, 0xFC, 0x02, 0x00, 0x00, 0x01, 0x48, 0x8B, 0xD9 };
constexpr uint8_t kSig_ABaseTankOnRepSeat[]      = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x89, 0x70, 0x04, 0x00, 0x00 };
constexpr uint8_t kSig_SeatEnterSeat[]           = { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_AudioSetVolume[]          = { 0x40, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0xF6, 0x81, 0x8A, 0x00, 0x00, 0x00, 0x01 };
constexpr uint8_t kSig_AudioSetUISound[]         = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x44, 0x0F, 0xB6 };
constexpr uint8_t kSig_AActorGetActorBounds[]    = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x01, 0x80, 0xF2, 0x01 };
constexpr uint8_t kSig_K2SetActorLocAndRot[]     = { 0x48, 0x83, 0xEC, 0x58, 0xF2, 0x41, 0x0F, 0x10, 0x00, 0x41, 0x8B, 0x40, 0x08, 0x4C, 0x8D, 0x44 };

using FnStaticClass       = void*(*)();
using FnVoid1             = void(*)(void*);
using FnPtr1              = void*(*)(void*);
using FnFloat1            = float(*)(void*);
using FnBool1             = uint8_t(*)(void*);
using FnEnterSeat         = uint8_t(*)(void* seat, void* pawn);
using FnSeatCanEnter      = void*(*)(void* seat, uint64_t* outName, void* pawn);
using FnServerUpdateState = void(*)(void* tm, float steer, float throttle, float brake, float handbrake, int32_t gear, uint8_t bParkingGear);
using FnTurretUpdateRot   = void(*)(void* turretComp, const FTurretUpdate24* upd);
using FnTurretInterp      = uint8_t(*)(void* turretComp, float dt);
using FnCanApplyTurretRot = uint8_t(*)(void* turretComp, float newPitch, float newYaw);
using FnArmourWeapLoad         = void(*)(void* weap, uint8_t ammoId);
using FnArmourWeapFire         = void(*)(void* weap, const FVector* origin, const FVector* dir);
using FnArmourWeapBallisticFire= void(*)(void* weap, uint8_t shotId, const FVector* origin, const FVector* dir);
using FnUpdateHullMgRot        = void(*)(void* driverSeat, uint16_t packedPitchYaw);
using FnPrimSetPhysVel         = void(*)(void* primComp, const FVector* newVel, uint8_t bAddToCurrent, uint64_t boneName);
using FnPrimGetPhysVel         = FVector*(*)(void* primComp, FVector* outVel, uint64_t boneName);
using FnGetMuzzleXform         = FTransform_UE425*(*)(void* weap, FTransform_UE425* outXform);
using FnLineTrace         = bool(*)(void* world, FHitResult_UE425* outHit, const FVector* start, const FVector* end,
                                    uint8_t channel, const FCollisionQueryParams_UE425* params, const void* respParams);
using FnK2SetActorLoc     = bool(*)(void* actor, const FVector* newLoc, bool bSweep, FHitResult_UE425* outHit, bool bTeleport);
using FnK2SetActorLocRot  = bool(*)(void* actor, const FVector* newLoc, const FRotator* newRot, bool bSweep, FHitResult_UE425* outHit, bool bTeleport);
using FnGetActorBounds    = void(*)(const void* actor, bool bOnlyColliding, FVector* outOrigin, FVector* outBoxExtent, bool bIncludeFromChildActors);
using FnAudioSetVolume    = void(*)(void* audioComp, float newVolume);
using FnAudioSetUISound   = void(*)(void* audioComp, bool bInUISound);
using FnArmourForceKill   = void(*)(void* healthComp, void* damageTypeClass, void* instigatorCtrl);

struct VelocitySample {
    FVector lastPos{};
    FVector vel{};
    float   lastTime = -1.0f;
};

uintptr_t               g_base               = 0;
const TankRvaProfile*   g_activeProfile      = nullptr;
void                  (*g_log)(const char*, ...) = nullptr;
bool                    g_ready              = false;
uint32_t            g_rngState           = 0x51A7F9B3u;
float               g_lastEnterFailLog   = -10.0f;

FnStaticClass             g_fnTankClass           = nullptr;
FnStaticClass             g_fnBaseVehicleClass    = nullptr;
FnStaticClass             g_fnReconClass          = nullptr;
FnStaticClass             g_fnHalftrackClass      = nullptr;
FnStaticClass             g_fnTruckClass          = nullptr;
FnStaticClass             g_fnJeepClass           = nullptr;
FnStaticClass             g_fnSpgClass            = nullptr;
FnStaticClass             g_fnOutpostClass        = nullptr;
FnStaticClass             g_fnWeapProjClass       = nullptr;
FnStaticClass             g_fnWeapHowitzerClass   = nullptr;
FnStaticClass             g_fnWeapBallisticClass  = nullptr;
FnStaticClass             g_fnVehicleMgCtrlClass  = nullptr;
FnStaticClass             g_fnSpaProjClass        = nullptr;
FnStaticClass             g_fnBotClass            = nullptr;
FnStaticClass             g_fnCharClass           = nullptr;
FnStaticClass             g_fnPSClass             = nullptr;
FnServerUpdateState       g_fnServerUpdate        = nullptr;
FnFloat1                  g_fnGetFwdSpeed         = nullptr;
FnFloat1                  g_fnGetEngineRpm        = nullptr;
FnTurretUpdateRot         g_fnTurretUpdate        = nullptr;
FnTurretInterp            g_fnTurretInterp        = nullptr;
FnArmourWeapLoad          g_fnWeapLoad            = nullptr;
FnArmourWeapLoad          g_fnWeapUnload          = nullptr;
FnVoid1                   g_fnWeapSimFire         = nullptr;
FnVoid1                   g_fnWeapStopSimFire     = nullptr;
FnArmourWeapFire          g_fnWeapFire            = nullptr;
FnArmourWeapFire          g_fnWeapHowitzerFire    = nullptr;
FnArmourWeapBallisticFire g_fnWeapBallisticFire   = nullptr;
FnUpdateHullMgRot         g_fnUpdateHullMgRot     = nullptr;
FnPrimSetPhysVel          g_fnPrimSetPhysLinVel   = nullptr;
FnPrimSetPhysVel          g_fnPrimSetPhysAngVel   = nullptr;
FnPrimGetPhysVel          g_fnPrimGetPhysLinVel   = nullptr;
FnPrimGetPhysVel          g_fnPrimGetPhysAngVel   = nullptr;
FnVoid1                   g_fnPrimWakeAllBodies   = nullptr;
FnVoid1                   g_fnOnRepEngine         = nullptr;
FnVoid1                   g_fnVehOnRepEngine      = nullptr;
FnVoid1             g_fnOnRepSeat        = nullptr;
FnEnterSeat         g_fnEnterSeat        = nullptr;
FnLineTrace         g_fnLineTrace        = nullptr;
const void*         g_defaultRespParam   = nullptr;
FnK2SetActorLoc     g_fnSetActorLoc      = nullptr;
FnK2SetActorLocRot  g_fnSetActorLocRot   = nullptr;
FnGetActorBounds    g_fnGetActorBounds   = nullptr;
FnStaticClass       g_fnShooterProjClass = nullptr;
FnStaticClass       g_fnProjMoveCompClass= nullptr;
FnStaticClass       g_fnSkelMeshClass    = nullptr;
FnAudioSetVolume    g_fnAudioSetVol      = nullptr;
FnAudioSetUISound   g_fnAudioSetUI       = nullptr;
FnArmourForceKill   g_fnArmourForceKill  = nullptr;
FnTankWaterDepth    g_fnTankWaterDepth   = nullptr;

std::unordered_map<void*, VelocitySample> g_velMap;

bool CheckSig(uintptr_t rva, const uint8_t* sig, size_t len) {
    return std::memcmp(reinterpret_cast<const void*>(g_base + rva), sig, len) == 0;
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

bool HasTokenCI(const char* hay, const char* token) {
    if (!hay || !token || !*token) return false;
    const size_t tlen = std::strlen(token);
    auto isAlnum = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    };
    for (const char* p = hay; *p; ++p) {
        if (p != hay && isAlnum(p[-1])) continue;
        size_t i = 0;
        while (i < tlen && p[i]) {
            char a = p[i]; if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + 32);
            char b = token[i]; if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + 32);
            if (a != b) break;
            ++i;
        }
        if (i == tlen && !isAlnum(p[tlen])) return true;
    }
    return false;
}

bool IsHeShellName(const char* nm) {
    if (!nm || !*nm) return false;
    if (StrContainsCI(nm, "aphe")) return false;
    if (HasTokenCI(nm, "he") || StrContainsCI(nm, "highexplosive") ||
        StrContainsCI(nm, "he_shell") || StrContainsCI(nm, "heshell")) {
        return true;
    }
    auto isAlpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    for (const char* p = nm; p[0] && p[1]; ++p) {
        if (p[0] == 'H' && p[1] == 'E' && !isAlpha(p[2])) {
            if (p > nm && (p[-1] == 'T' || p[-1] == 't')) continue;
            return true;
        }
    }
    return false;
}

bool IsApShellName(const char* nm) {
    if (!nm || !*nm) return false;
    if (HasTokenCI(nm, "ap") || HasTokenCI(nm, "apbc") || HasTokenCI(nm, "apcbc") ||
        HasTokenCI(nm, "apcr") || HasTokenCI(nm, "apds") || HasTokenCI(nm, "aphe") ||
        HasTokenCI(nm, "hvap") || HasTokenCI(nm, "sabot") ||
        StrContainsCI(nm, "ap_shell") || StrContainsCI(nm, "apshell") ||
        StrContainsCI(nm, "armorpiercing") || StrContainsCI(nm, "ivap")) {
        return true;
    }
    auto isAlpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    for (const char* p = nm; p[0] && p[1]; ++p) {
        if (p[0] == 'A' && p[1] == 'P' && !isAlpha(p[2])) return true;
    }
    return false;
}

float ReadAudioCompVol(const uint8_t* tankBytes, uintptr_t fieldOff) {
    void* ac = *reinterpret_cast<void* const*>(tankBytes + fieldOff);
    if (!IsValidUObject(ac)) return -1.0f;
    const float v = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ac) + 0x230);
    return std::isfinite(v) ? v : -1.0f;
}

} // namespace

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------
bool PlatformSupportsTarget(HLLBuild::Target target) {
    return SelectProfile(target) != nullptr;
}

HLLBuild::Target PlatformGetActiveTarget() {
    return (g_ready && g_activeProfile) ? g_activeProfile->target : HLLBuild::Target::Unknown;
}

bool PlatformInit(uintptr_t gameBase, void (*logFn)(const char*, ...)) {
    g_base          = gameBase;
    g_log           = logFn;
    g_ready         = false;
    g_activeProfile = nullptr;

    const HLLBuild::Target target = HLLBuild::DetectModuleTarget(gameBase);
    const TankRvaProfile* prof = SelectProfile(target);
    if (!prof) {
        if (g_log) g_log("HLLTank: ERROR unsupported build target (%s).", HLLBuild::TargetName(target));
        return false;
    }

    if (!CheckSig(prof->aBaseTankStaticClass,          prof->sigABaseTankStaticClass,     sizeof(prof->sigABaseTankStaticClass))     ||
        !CheckSig(prof->aBaseVehicleStaticClass,       prof->sigABaseVehicleStaticClass,  sizeof(prof->sigABaseVehicleStaticClass))  ||
        !CheckSig(prof->aBaseReconStaticClass,         prof->sigABaseReconStaticClass,    sizeof(prof->sigABaseReconStaticClass))    ||
        !CheckSig(prof->aBaseHalftrackStaticClass,     prof->sigABaseHalftrackStaticClass,sizeof(prof->sigABaseHalftrackStaticClass))||
        !CheckSig(prof->aBaseTruckStaticClass,         prof->sigABaseTruckStaticClass,    sizeof(prof->sigABaseTruckStaticClass))    ||
        !CheckSig(prof->aBaseJeepStaticClass,          prof->sigABaseJeepStaticClass,     sizeof(prof->sigABaseJeepStaticClass))     ||
        !CheckSig(prof->aSpgStaticClass,               prof->sigASpgStaticClass,          sizeof(prof->sigASpgStaticClass))          ||
        !CheckSig(prof->aOutpostStaticClass,           prof->sigAOutpostStaticClass,      sizeof(prof->sigAOutpostStaticClass))      ||
        !CheckSig(prof->armourWeapProjStaticClass,     prof->sigArmourWeapProjClass,      sizeof(prof->sigArmourWeapProjClass))      ||
        !CheckSig(prof->armourWeapHowitzerStaticClass, prof->sigArmourWeapHowitzerClass,  sizeof(prof->sigArmourWeapHowitzerClass))  ||
        !CheckSig(prof->armourWeapBallisticStaticClass,prof->sigArmourWeapBallisticClass, sizeof(prof->sigArmourWeapBallisticClass)) ||
        !CheckSig(prof->vehicleMgCtrlStaticClass,      prof->sigVehicleMgCtrlClass,       sizeof(prof->sigVehicleMgCtrlClass))       ||
        !CheckSig(prof->aSpaProjStaticClass,           prof->sigASpaProjStaticClass,      sizeof(prof->sigASpaProjStaticClass))      ||
        !CheckSig(prof->botStaticClass,                prof->sigBotStaticClass,           sizeof(prof->sigBotStaticClass))           ||
        !CheckSig(prof->charStaticClass,               prof->sigCharStaticClass,          sizeof(prof->sigCharStaticClass))          ||
        !CheckSig(prof->psStaticClass,                 prof->sigPSStaticClass,            sizeof(prof->sigPSStaticClass))            ||
        !CheckSig(prof->serverUpdateStateImpl,         kSig_ServerUpdateState,            sizeof(kSig_ServerUpdateState))            ||
        !CheckSig(prof->getForwardSpeed,               kSig_GetForwardSpeed,              sizeof(kSig_GetForwardSpeed))              ||
        !CheckSig(prof->getEngineRotSpeed,             kSig_GetEngineRotSpeed,            sizeof(kSig_GetEngineRotSpeed))            ||
        !CheckSig(prof->turret2UpdateRotation,         kSig_Turret2UpdateRot,             sizeof(kSig_Turret2UpdateRot))             ||
        !CheckSig(prof->turret2InterpTurret,           kSig_Turret2Interp,                sizeof(kSig_Turret2Interp))                ||
        !CheckSig(prof->armourWeapLoad,                kSig_ArmourWeapLoad,               sizeof(kSig_ArmourWeapLoad))               ||
        !CheckSig(prof->armourWeapUnload,              kSig_ArmourWeapUnload,             sizeof(kSig_ArmourWeapUnload))             ||
        !CheckSig(prof->armourWeapSimFire,             kSig_ArmourWeapSimFire,            sizeof(kSig_ArmourWeapSimFire))            ||
        !CheckSig(prof->armourWeapStopSimFire,         kSig_ArmourWeapStopSimFire,        sizeof(kSig_ArmourWeapStopSimFire))        ||
        !CheckSig(prof->armourWeapFire,                kSig_ArmourWeapFire,               sizeof(kSig_ArmourWeapFire))               ||
        !CheckSig(prof->armourWeapHowitzerFire,        kSig_ArmourWeapHowitzerFire,       sizeof(kSig_ArmourWeapHowitzerFire))       ||
        !CheckSig(prof->armourWeapBallisticFire,       kSig_ArmourWeapBallisticFire,      sizeof(kSig_ArmourWeapBallisticFire))      ||
        !CheckSig(prof->driverSeatUpdateHullMg,        kSig_DriverSeatUpdateHullMg,       sizeof(kSig_DriverSeatUpdateHullMg))       ||
        !CheckSig(prof->primSetPhysLinVel,             kSig_PrimSetPhysVel,               sizeof(kSig_PrimSetPhysVel))               ||
        !CheckSig(prof->primSetPhysAngVelRad,          kSig_PrimSetPhysVel,               sizeof(kSig_PrimSetPhysVel))               ||
        !CheckSig(prof->primGetPhysLinVel,             kSig_PrimGetPhysVel,               sizeof(kSig_PrimGetPhysVel))               ||
        !CheckSig(prof->primGetPhysAngVelRad,          kSig_PrimGetPhysVel,               sizeof(kSig_PrimGetPhysVel))               ||
        !CheckSig(prof->primWakeAllBodies,             kSig_PrimWakeAllBodies,            sizeof(kSig_PrimWakeAllBodies))            ||
        !CheckSig(prof->aBaseTankOnRepEngine,          kSig_ABaseTankOnRepEngine,         sizeof(kSig_ABaseTankOnRepEngine))         ||
        !CheckSig(prof->aBaseVehicleOnRepEngine,       kSig_ABaseVehOnRepEngine,          sizeof(kSig_ABaseVehOnRepEngine))          ||
        !CheckSig(prof->aBaseTankOnRepSeat,            kSig_ABaseTankOnRepSeat,           sizeof(kSig_ABaseTankOnRepSeat))           ||
        !CheckSig(prof->aHllSeatEnterSeat,             kSig_SeatEnterSeat,                sizeof(kSig_SeatEnterSeat))                ||
        !CheckSig(prof->armourHealthForceKill,         prof->sigArmourForceKill,          sizeof(prof->sigArmourForceKill))          ||
        !CheckSig(prof->audioSetVolume,                kSig_AudioSetVolume,               sizeof(kSig_AudioSetVolume))               ||
        !CheckSig(prof->audioSetUISound,               kSig_AudioSetUISound,              sizeof(kSig_AudioSetUISound))              ||
        !CheckSig(prof->aActorGetActorBounds,          kSig_AActorGetActorBounds,         sizeof(kSig_AActorGetActorBounds))         ||
        !CheckSig(prof->aShooterProjStaticClass,       prof->sigAShooterProjClass,        sizeof(prof->sigAShooterProjClass))        ||
        !CheckSig(prof->projMoveCompStaticClass,       prof->sigProjMoveCompClass,        sizeof(prof->sigProjMoveCompClass))        ||
        !CheckSig(prof->uSkelMeshCompStaticClass,      prof->sigUSkelMeshCompClass,       sizeof(prof->sigUSkelMeshCompClass))) {
        if (g_log) g_log("HLLTank: ERROR signature mismatch (target=%s).", HLLBuild::TargetName(target));
        return false;
    }

    g_activeProfile        = prof;
    g_fnTankClass          = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseTankStaticClass);
    g_fnBaseVehicleClass   = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseVehicleStaticClass);
    g_fnReconClass         = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseReconStaticClass);
    g_fnHalftrackClass     = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseHalftrackStaticClass);
    g_fnTruckClass         = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseTruckStaticClass);
    g_fnJeepClass          = reinterpret_cast<FnStaticClass>(g_base + prof->aBaseJeepStaticClass);
    g_fnSpgClass           = reinterpret_cast<FnStaticClass>(g_base + prof->aSpgStaticClass);
    g_fnOutpostClass       = reinterpret_cast<FnStaticClass>(g_base + prof->aOutpostStaticClass);
    g_fnWeapProjClass      = reinterpret_cast<FnStaticClass>(g_base + prof->armourWeapProjStaticClass);
    g_fnWeapHowitzerClass  = reinterpret_cast<FnStaticClass>(g_base + prof->armourWeapHowitzerStaticClass);
    g_fnWeapBallisticClass = reinterpret_cast<FnStaticClass>(g_base + prof->armourWeapBallisticStaticClass);
    g_fnVehicleMgCtrlClass = reinterpret_cast<FnStaticClass>(g_base + prof->vehicleMgCtrlStaticClass);
    g_fnSpaProjClass       = reinterpret_cast<FnStaticClass>(g_base + prof->aSpaProjStaticClass);
    g_fnBotClass           = reinterpret_cast<FnStaticClass>(g_base + prof->botStaticClass);
    g_fnCharClass          = reinterpret_cast<FnStaticClass>(g_base + prof->charStaticClass);
    g_fnPSClass            = reinterpret_cast<FnStaticClass>(g_base + prof->psStaticClass);
    g_fnServerUpdate       = reinterpret_cast<FnServerUpdateState>(g_base + prof->serverUpdateStateImpl);
    g_fnGetFwdSpeed        = reinterpret_cast<FnFloat1>(g_base + prof->getForwardSpeed);
    g_fnGetEngineRpm       = reinterpret_cast<FnFloat1>(g_base + prof->getEngineRotSpeed);
    g_fnTurretUpdate       = reinterpret_cast<FnTurretUpdateRot>(g_base + prof->turret2UpdateRotation);
    g_fnTurretInterp       = reinterpret_cast<FnTurretInterp>(g_base + prof->turret2InterpTurret);
    g_fnWeapLoad           = reinterpret_cast<FnArmourWeapLoad>(g_base + prof->armourWeapLoad);
    g_fnWeapUnload         = reinterpret_cast<FnArmourWeapLoad>(g_base + prof->armourWeapUnload);
    g_fnWeapSimFire        = reinterpret_cast<FnVoid1>(g_base + prof->armourWeapSimFire);
    g_fnWeapStopSimFire    = reinterpret_cast<FnVoid1>(g_base + prof->armourWeapStopSimFire);
    g_fnWeapFire           = reinterpret_cast<FnArmourWeapFire>(g_base + prof->armourWeapFire);
    g_fnWeapHowitzerFire   = reinterpret_cast<FnArmourWeapFire>(g_base + prof->armourWeapHowitzerFire);
    g_fnWeapBallisticFire  = reinterpret_cast<FnArmourWeapBallisticFire>(g_base + prof->armourWeapBallisticFire);
    g_fnUpdateHullMgRot    = reinterpret_cast<FnUpdateHullMgRot>(g_base + prof->driverSeatUpdateHullMg);
    g_fnPrimSetPhysLinVel  = reinterpret_cast<FnPrimSetPhysVel>(g_base + prof->primSetPhysLinVel);
    g_fnPrimSetPhysAngVel  = reinterpret_cast<FnPrimSetPhysVel>(g_base + prof->primSetPhysAngVelRad);
    g_fnPrimGetPhysLinVel  = reinterpret_cast<FnPrimGetPhysVel>(g_base + prof->primGetPhysLinVel);
    g_fnPrimGetPhysAngVel  = reinterpret_cast<FnPrimGetPhysVel>(g_base + prof->primGetPhysAngVelRad);
    g_fnPrimWakeAllBodies  = reinterpret_cast<FnVoid1>(g_base + prof->primWakeAllBodies);
    g_fnOnRepEngine        = reinterpret_cast<FnVoid1>(g_base + prof->aBaseTankOnRepEngine);
    g_fnVehOnRepEngine     = reinterpret_cast<FnVoid1>(g_base + prof->aBaseVehicleOnRepEngine);
    g_fnOnRepSeat         = reinterpret_cast<FnVoid1>(g_base + prof->aBaseTankOnRepSeat);
    g_fnEnterSeat         = reinterpret_cast<FnEnterSeat>(g_base + prof->aHllSeatEnterSeat);
    g_fnArmourForceKill   = reinterpret_cast<FnArmourForceKill>(g_base + prof->armourHealthForceKill);
    g_fnLineTrace         = reinterpret_cast<FnLineTrace>(g_base + prof->lineTrace);
    g_defaultRespParam    = reinterpret_cast<const void*>(g_base + prof->defaultRespParam);
    g_fnSetActorLoc       = reinterpret_cast<FnK2SetActorLoc>(g_base + prof->k2SetActorLocation);
    g_fnSetActorLocRot    = CheckSig(prof->k2SetActorLocationAndRot, kSig_K2SetActorLocAndRot, sizeof(kSig_K2SetActorLocAndRot))
                          ? reinterpret_cast<FnK2SetActorLocRot>(g_base + prof->k2SetActorLocationAndRot)
                          : nullptr;
    g_fnGetActorBounds    = reinterpret_cast<FnGetActorBounds>(g_base + prof->aActorGetActorBounds);
    g_fnShooterProjClass  = reinterpret_cast<FnStaticClass>(g_base + prof->aShooterProjStaticClass);
    g_fnProjMoveCompClass = reinterpret_cast<FnStaticClass>(g_base + prof->projMoveCompStaticClass);
    g_fnSkelMeshClass     = reinterpret_cast<FnStaticClass>(g_base + prof->uSkelMeshCompStaticClass);
    g_fnAudioSetVol       = reinterpret_cast<FnAudioSetVolume>(g_base + prof->audioSetVolume);
    g_fnAudioSetUI        = reinterpret_cast<FnAudioSetUISound>(g_base + prof->audioSetUISound);

    g_ready = true;
    if (g_log) g_log("HLLTank: PlatformInit OK (target=%s).", HLLBuild::TargetName(target));
    return true;
}

void PlatformReset() {
    g_velMap.clear();
    g_lastEnterFailLog = -10.0f;
}

bool PlatformIsReady() { return g_ready; }
void (*PlatformGetLogFn())(const char*, ...) { return g_log; }

float Rand01() {
    uint32_t x = g_rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rngState = x ? x : 0x51A7F9B3u;
    return static_cast<float>(g_rngState & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

uint32_t& GetRngState() { return g_rngState; }

// ---------------------------------------------------------------------------
// Low-level UE4 Reflection / Object Helpers
// ---------------------------------------------------------------------------
bool IsValidUObject(const void* obj) {
    if (!obj || !g_base || !g_activeProfile) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(obj);
    if (addr < 0x10000ULL || addr > 0x00007FFFFFFF0000ULL || (addr & 7ULL) != 0) return false;
    const auto* b = reinterpret_cast<const uint8_t*>(obj);
    const uint32_t flags = *reinterpret_cast<const uint32_t*>(b + 0x08);
    if ((flags & 0x04000000u) != 0) return false; // RF_BeginDestroyed
    const int32_t idx = *reinterpret_cast<const int32_t*>(b + 0x0C);
    const int32_t maxIdx = *reinterpret_cast<const int32_t*>(g_base + g_activeProfile->guObjectCount);
    if (idx < 0 || idx >= maxIdx) return false;
    auto** chunks = *reinterpret_cast<uint8_t***>(g_base + g_activeProfile->guObjectArray);
    if (!chunks) return false;
    const uint8_t* chunk = chunks[idx >> 16];
    if (!chunk) return false;
    const uint8_t* item = chunk + static_cast<size_t>(idx & 0xFFFF) * 24u;
    if (*reinterpret_cast<void* const*>(item) != obj) return false;
    const uint32_t itemFlags = *reinterpret_cast<const uint32_t*>(item + 8);
    if ((itemFlags & 0x20000000u) != 0) return false; // PendingKill
    return *reinterpret_cast<void* const*>(b + 0x10) != nullptr;
}

bool IsA(const void* obj, const void* targetClass) {
    if (!obj || !targetClass) return false;
    const void* cls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
    if (!cls) return false;
    const auto* cb = reinterpret_cast<const uint8_t*>(cls);
    const auto* tb = reinterpret_cast<const uint8_t*>(targetClass);
    const int32_t td = *reinterpret_cast<const int32_t*>(tb + 0x38);
    const int32_t cd = *reinterpret_cast<const int32_t*>(cb + 0x38);
    if (td < 0 || td > cd) return false;
    const void* const* chain = *reinterpret_cast<const void* const* const*>(cb + 0x30);
    return chain && chain[td] == reinterpret_cast<const void*>(tb + 0x30);
}

bool IsClassChildOf(const void* cls, const void* baseClass) {
    if (!IsValidUObject(cls) || !IsValidUObject(baseClass)) return false;
    const auto* cb = reinterpret_cast<const uint8_t*>(cls);
    const auto* bb = reinterpret_cast<const uint8_t*>(baseClass);
    const int32_t bd = *reinterpret_cast<const int32_t*>(bb + 0x38);
    const int32_t cd = *reinterpret_cast<const int32_t*>(cb + 0x38);
    if (bd < 0 || bd > cd) return false;
    const void* const* chain = *reinterpret_cast<const void* const* const*>(cb + 0x30);
    return chain && chain[bd] == reinterpret_cast<const void*>(bb + 0x30);
}

void* GetActorWorld(void* actor) {
    if (!IsValidUObject(actor)) return nullptr;
    void** vt = *reinterpret_cast<void***>(actor);
    auto fn = reinterpret_cast<FnPtr1>(vt[0x150 / sizeof(void*)]);
    return fn ? fn(actor) : nullptr;
}

float GetWorldTime(void* world) {
    if (!world) return -1.0f;
    const float t = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(world) + 0x520);
    return std::isfinite(t) ? t : -1.0f;
}

bool GetActorLocationAndQuat(const void* actor, FVector& outPos, FQuat& outQuat) {
    if (!actor) return false;
    void* root = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(actor) + 0x130);
    if (!IsValidUObject(root)) return false;
    const auto* rb = reinterpret_cast<const uint8_t*>(root);
    const float* q = reinterpret_cast<const float*>(rb + 0x1C0);
    const float* p = reinterpret_cast<const float*>(rb + 0x1D0);
    if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) ||
        !std::isfinite(q[0]) || !std::isfinite(q[1]) || !std::isfinite(q[2]) || !std::isfinite(q[3])) {
        return false;
    }
    outQuat = { q[0], q[1], q[2], q[3] };
    outPos  = { p[0], p[1], p[2] };
    return true;
}

bool ReadFNameByIdx(uint32_t cmpIdx, char* outBuf, size_t bufSize) {
    if (!outBuf || bufSize < 4 || !g_base || !g_activeProfile) return false;
    outBuf[0] = '\0';
    if (*reinterpret_cast<const uint8_t*>(g_base + g_activeProfile->bNamePoolInitialized) == 0) return false;
    const uint32_t blockIdx = cmpIdx >> 16;
    const uint32_t byteOff  = (cmpIdx & 0xFFFFu) * 2u;
    const auto* pool = reinterpret_cast<const uint8_t*>(g_base + g_activeProfile->namePoolData);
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
    if (!obj) return false;
    const uint32_t cmpIdx = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(obj) + 0x18);
    return ReadFNameByIdx(cmpIdx, outBuf, bufSize);
}

bool GetActorNameLower(void* actor, char* outBuf, size_t cap) {
    if (!outBuf || cap < 2) return false;
    outBuf[0] = '\0';
    if (!IsValidUObject(actor)) return false;
    const auto* b = reinterpret_cast<const uint8_t*>(actor);
    const uint32_t cmpIdx = *reinterpret_cast<const uint32_t*>(b + 0x18);
    const int32_t nameNum = *reinterpret_cast<const int32_t*>(b + 0x1C);
    if (!ReadFNameByIdx(cmpIdx, outBuf, cap)) return false;
    // Match UE4 UObject::GetName() / Lua GetName():lower(): FName::Number is 1-based internal when > 0
    if (nameNum > 0) {
        const size_t len = std::strlen(outBuf);
        if (len + 2 < cap) {
            std::snprintf(outBuf + len, cap - len, "_%d", nameNum - 1);
        }
    }
    for (size_t i = 0; outBuf[i] != '\0' && i < cap - 1; ++i) {
        char c = outBuf[i];
        if (c >= 'A' && c <= 'Z') outBuf[i] = static_cast<char>(c + 32);
    }
    return outBuf[0] != '\0';
}

bool LineTraceSimple(void* world, const FVector& start, const FVector& end,
                     const void* ignore1, const void* ignore2, FHitResult_UE425* outHit) {
    if (!world || !g_fnLineTrace || !g_defaultRespParam) return false;
    FCollisionQueryParams_UE425 qp{};
    qp.bTraceComplex = 0;
    if (ignore1) qp.AddIgnoredActor(ignore1);
    if (ignore2) qp.AddIgnoredActor(ignore2);
    FHitResult_UE425 localHit{};
    FHitResult_UE425* hitPtr = outHit ? outHit : &localHit;
    return g_fnLineTrace(world, hitPtr, &start, &end, 0 /* ECC_WorldStatic */, &qp, g_defaultRespParam);
}

bool IsHitInfantryPawn(const FHitResult_UE425& hit) {
    if (!g_base || !g_activeProfile || !g_fnCharClass) return false;
    const int32_t objIdx = static_cast<int32_t>(hit.ActorWeak & 0xFFFFFFFFULL);
    const int32_t maxIdx = *reinterpret_cast<const int32_t*>(g_base + g_activeProfile->guObjectCount);
    if (objIdx < 0 || objIdx >= maxIdx) return false;
    auto** chunks = *reinterpret_cast<uint8_t***>(g_base + g_activeProfile->guObjectArray);
    if (!chunks) return false;
    const uint8_t* chunk = chunks[objIdx >> 16];
    if (!chunk) return false;
    const uint8_t* item = chunk + static_cast<size_t>(objIdx & 0xFFFF) * 24u;
    void* hitActor = *reinterpret_cast<void* const*>(item);
    if (!IsValidUObject(hitActor)) return false;
    void* charCls = g_fnCharClass();
    return charCls && IsA(hitActor, charCls);
}

bool LineTraceObstacle(void* world, const FVector& start, const FVector& end,
                       const void* ignore1, const void* ignore2, FHitResult_UE425* outHit) {
    if (!world || !g_fnLineTrace || !g_defaultRespParam) return false;
    const float dx = end.X - start.X;
    const float dy = end.Y - start.Y;
    const float dz = end.Z - start.Z;
    const float totalLen = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (totalLen < 1.0f) return false;
    const float invLen = 1.0f / totalLen;
    const FVector dir{ dx * invLen, dy * invLen, dz * invLen };

    // Dual-channel obstacle trace:
    //   - ECC_Vehicle (6) catches Normandy hedgerows/bocage, vehicle blockers, stone embankments & wrecks
    //     that allow ECC_Pawn infantry gaps while blocking tanks!
    //   - ECC_Pawn (2) catches walls, buildings, fortifications, barbed wire, crates & props.
    auto traceChannel = [&](uint8_t channel, FHitResult_UE425& chHit) -> bool {
        FVector curStart = start;
        float traveled = 0.0f;
        for (int step = 0; step < 4; ++step) {
            FCollisionQueryParams_UE425 qp{};
            qp.bTraceComplex = 0;
            if (ignore1) qp.AddIgnoredActor(ignore1);
            if (ignore2) qp.AddIgnoredActor(ignore2);
            FHitResult_UE425 localHit{};
            if (!g_fnLineTrace(world, &localHit, &curStart, &end, channel, &qp, g_defaultRespParam)) {
                return false;
            }
            if (IsHitInfantryPawn(localHit)) {
                const float adv = std::max(55.0f, localHit.Distance + 45.0f);
                traveled += adv;
                if (traveled >= totalLen - 10.0f) return false;
                curStart = { start.X + dir.X * traveled, start.Y + dir.Y * traveled, start.Z + dir.Z * traveled };
                continue;
            }
            localHit.Distance += traveled;
            chHit = localHit;
            return true;
        }
        return false;
    };

    FHitResult_UE425 vehHit{};
    FHitResult_UE425 pawnHit{};
    FHitResult_UE425 staticHit{};
    const bool hasVeh  = traceChannel(6 /* ECC_Vehicle */, vehHit);
    const bool hasPawn = traceChannel(2 /* ECC_Pawn */,    pawnHit);
    const bool vehSteep  = hasVeh  && ((vehHit.Flags  & 1u) != 0) && (vehHit.ImpactNormal.Z  < 0.84f);
    const bool pawnSteep = hasPawn && ((pawnHit.Flags & 1u) != 0) && (pawnHit.ImpactNormal.Z < 0.84f);
    bool hasStatic  = false;
    bool staticSteep = false;
    if (!vehSteep && !pawnSteep) {
        hasStatic   = traceChannel(0 /* ECC_WorldStatic */, staticHit);
        staticSteep = hasStatic && ((staticHit.Flags & 1u) != 0) && (staticHit.ImpactNormal.Z < 0.84f);
    }
    if (!hasVeh && !hasPawn && !hasStatic) return false;

    const FHitResult_UE425* chosen = nullptr;
    auto pickBetter = [&](const FHitResult_UE425& cand, bool candSteep) {
        if (!chosen) { chosen = &cand; return; }
        const bool chosenSteep = ((chosen->Flags & 1u) != 0) && (chosen->ImpactNormal.Z < 0.84f);
        if (candSteep && !chosenSteep) {
            chosen = &cand;
        } else if (candSteep == chosenSteep && cand.Distance < chosen->Distance) {
            chosen = &cand;
        }
    };
    if (hasVeh)    pickBetter(vehHit,    vehSteep);
    if (hasPawn)   pickBetter(pawnHit,   pawnSteep);
    if (hasStatic) pickBetter(staticHit, staticSteep);
    if (outHit && chosen) *outHit = *chosen;
    return chosen != nullptr;
}

bool TeleportActor(void* actor, const FVector& newLoc) {
    if (!IsValidUObject(actor) || !g_fnSetActorLoc) return false;
    FHitResult_UE425 sweepHit{};
    return g_fnSetActorLoc(actor, &newLoc, false, &sweepHit, true);
}

bool TeleportActorWithYaw(void* actor, const FVector& newLoc, float yawDeg) {
    if (!IsValidUObject(actor)) return false;
    if (g_fnSetActorLocRot && std::isfinite(yawDeg)) {
        const FRotator rot{ 0.0f, WrapDeg(yawDeg), 0.0f };
        FHitResult_UE425 sweepHit{};
        if (g_fnSetActorLocRot(actor, &newLoc, &rot, false, &sweepHit, true)) {
            return true;
        }
    }
    return TeleportActor(actor, newLoc);
}

bool RotateTankYawPreservingTilt(void* tank, const FVector& pos, const FQuat& curQuat, float deltaYawDeg) {
    if (!IsValidUObject(tank) || !g_fnSetActorLocRot || !IsFiniteVec(pos) || !std::isfinite(deltaYawDeg)) {
        return false;
    }
    if (std::fabs(deltaYawDeg) < 1e-4f) return false;
    // Exact UE4 FQuat::Rotator() conversion so live ground pitch & roll remain 100% preserved!
    const float x = curQuat.X, y = curQuat.Y, z = curQuat.Z, w = curQuat.W;
    const float sing = z * x - w * y;
    const float curYawDeg = std::atan2(2.0f * (w * z + x * y), 1.0f - 2.0f * (y * y + z * z)) * kRadDeg;
    float pitchDeg = 0.0f;
    float rollDeg  = 0.0f;
    if (sing < -0.4999995f) {
        pitchDeg = -90.0f;
        rollDeg  = -curYawDeg - 2.0f * std::atan2(x, w) * kRadDeg;
    } else if (sing > 0.4999995f) {
        pitchDeg = 90.0f;
        rollDeg  = curYawDeg - 2.0f * std::atan2(x, w) * kRadDeg;
    } else {
        pitchDeg = std::asin(ClampF(2.0f * sing, -1.0f, 1.0f)) * kRadDeg;
        rollDeg  = std::atan2(-2.0f * (w * x + y * z), 1.0f - 2.0f * (x * x + y * y)) * kRadDeg;
    }
    const FRotator newRot{ pitchDeg, WrapDeg(curYawDeg + deltaYawDeg), rollDeg };
    FHitResult_UE425 sweepHit{};
    return g_fnSetActorLocRot(tank, &pos, &newRot, false, &sweepHit, true);
}

// ---------------------------------------------------------------------------
// World / Tank Queries
// ---------------------------------------------------------------------------
bool IsSpgModelName(const char* nameLower) {
    if (!nameLower || !*nameLower) return false;
    return StrContainsCI(nameLower, "bishop") ||
           StrContainsCI(nameLower, "brummbar") ||
           StrContainsCI(nameLower, "panzeriii") ||
           StrContainsCI(nameLower, "sherman_105") ||
           StrContainsCI(nameLower, "kv-2") ||
           StrContainsCI(nameLower, "kv2") ||
           StrContainsCI(nameLower, "churchill_avre");
}

bool IsReconVehicle(const void* actor) {
    if (!IsValidUObject(actor) || !g_fnReconClass) return false;
    void* reconCls = g_fnReconClass();
    return reconCls && IsA(actor, reconCls);
}

bool IsBaseVehicle(const void* actor) {
    if (!IsValidUObject(actor) || !g_fnBaseVehicleClass) return false;
    void* vehCls = g_fnBaseVehicleClass();
    return vehCls && IsA(actor, vehCls);
}

static int32_t GetUObjectPropSize(const void* obj) {
    if (!IsValidUObject(obj)) return 0;
    const void* cls = *reinterpret_cast<const void* const*>(reinterpret_cast<const uint8_t*>(obj) + 0x10);
    if (!IsValidUObject(cls)) return 0;
    return *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(cls) + 0x58);
}

bool IsTankSpg(const void* tank, const void* mainCannon) {
    if (IsValidUObject(mainCannon)) {
        void* howCls = g_fnWeapHowitzerClass ? g_fnWeapHowitzerClass() : nullptr;
        if (howCls && IsA(mainCannon, howCls)) return true;
    }
    if (!IsValidUObject(tank)) return false;
    if (IsReconVehicle(tank)) return false;
    void* spgCls = g_fnSpgClass ? g_fnSpgClass() : nullptr;
    if (spgCls && IsA(tank, spgCls)) return true;
    void* howCls = g_fnWeapHowitzerClass ? g_fnWeapHowitzerClass() : nullptr;
    if (howCls) {
        const auto* tb = reinterpret_cast<const uint8_t*>(tank);
        void* gunSeat = *reinterpret_cast<void* const*>(tb + 0x470);
        if (IsValidUObject(gunSeat) && GetUObjectPropSize(gunSeat) >= 0x9A0) {
            const auto& weaps = *reinterpret_cast<const TArrayRaw<void*>*>(
                reinterpret_cast<const uint8_t*>(gunSeat) + 0x990);
            if (weaps.Data && weaps.Num > 0 && weaps.Num <= 16) {
                for (int32_t i = 0; i < weaps.Num; ++i) {
                    if (IsValidUObject(weaps.Data[i]) && IsA(weaps.Data[i], howCls)) {
                        return true;
                    }
                }
            }
        }
    }
    char clsName[96] = {};
    void* tankClsObj = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x10);
    if (IsValidUObject(tankClsObj) && ReadUObjectName(tankClsObj, clsName, sizeof(clsName))) {
        if (IsSpgModelName(clsName)) return true;
    }
    return false;
}

TankWeightClass ClassifyTankWeightClass(const void* tank, bool isSpg) {
    if (isSpg) return TankWeightClass::Spg;
    if (!IsValidUObject(tank)) return TankWeightClass::Medium;

    char nm[128] = {};
    void* tankClsObj = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x10);
    if (IsValidUObject(tankClsObj)) ReadUObjectName(tankClsObj, nm, sizeof(nm));

    // Check explicit recon / light / heavy names first
    if (StrContainsCI(nm, "puma") || StrContainsCI(nm, "greyhound") || StrContainsCI(nm, "m8") ||
        StrContainsCI(nm, "ba10") || StrContainsCI(nm, "ba-10") || StrContainsCI(nm, "daimler") ||
        StrContainsCI(nm, "luchs") || StrContainsCI(nm, "stuart") || StrContainsCI(nm, "t70") ||
        StrContainsCI(nm, "t-70") || StrContainsCI(nm, "tetrarch") || StrContainsCI(nm, "recon") ||
        StrContainsCI(nm, "light")) {
        return TankWeightClass::ReconLight;
    }
    if (StrContainsCI(nm, "tiger") || StrContainsCI(nm, "panther") || StrContainsCI(nm, "jumbo") ||
        StrContainsCI(nm, "sherman_76") || StrContainsCI(nm, "sherman76") || StrContainsCI(nm, "m4a3e2") ||
        StrContainsCI(nm, "is1") || StrContainsCI(nm, "is-1") ||
        StrContainsCI(nm, "churchill") || StrContainsCI(nm, "firefly") || StrContainsCI(nm, "heavy")) {
        return TankWeightClass::Heavy;
    }

    // Fallback to ArmourHealth max HP tiers (Recon/Light <= 1800, Medium ~2400, Heavy >= 3000)
    const uintptr_t ahOff = IsBaseVehicle(tank) ? uintptr_t(0x428) : uintptr_t(0x520);
    void* ah = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + ahOff);
    if (IsValidUObject(ah)) {
        const auto* ahb = reinterpret_cast<const uint8_t*>(ah);
        const uint32_t maxTot = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(ahb + 0xC8)) +
                                static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(ahb + 0xCA)) +
                                static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(ahb + 0xCC)) +
                                static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(ahb + 0xCE));
        if (maxTot > 0 && maxTot <= 1800u) return TankWeightClass::ReconLight;
        if (maxTot >= 3000u) return TankWeightClass::Heavy;
    }
    return TankWeightClass::Medium;
}

void ScanWorldVehicles(void* world, std::vector<void*>& outTankPtrs, std::vector<void*>& outSoftVehPtrs) {
    outTankPtrs.clear();
    outSoftVehPtrs.clear();
    void* tankClass      = g_fnTankClass      ? g_fnTankClass()      : nullptr;
    void* reconClass     = g_fnReconClass     ? g_fnReconClass()     : nullptr;
    void* halftrackClass = g_fnHalftrackClass ? g_fnHalftrackClass() : nullptr;
    void* truckClass     = g_fnTruckClass     ? g_fnTruckClass()     : nullptr;
    void* jeepClass      = g_fnJeepClass      ? g_fnJeepClass()      : nullptr;
    if (!IsValidUObject(world) || !tankClass) return;

    const auto* wb = reinterpret_cast<const uint8_t*>(world);
    const auto& levelsArr = *reinterpret_cast<const TArrayRaw<void*>*>(wb + 0x148);
    void* fallbackLevel = *reinterpret_cast<void* const*>(wb + 0x30);
    const bool useLevels = (levelsArr.Data != nullptr && levelsArr.Num > 0 && levelsArr.Num <= 256);
    const int32_t levelCount = useLevels ? levelsArr.Num : 1;
    void* const* levelPtrs = useLevels ? levelsArr.Data : &fallbackLevel;

    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsValidUObject(lvl)) continue;
        const auto& actorsArr = *reinterpret_cast<const TArrayRaw<void*>*>(
            reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        if (!actorsArr.Data || actorsArr.Num <= 0 || actorsArr.Num > 65536) continue;
        for (int32_t ai = 0; ai < actorsArr.Num; ++ai) {
            void* act = actorsArr.Data[ai];
            if (!act || !IsValidUObject(act)) continue;
            if (IsA(act, tankClass) || (reconClass && IsA(act, reconClass))) {
                if (std::find(outTankPtrs.begin(), outTankPtrs.end(), act) == outTankPtrs.end()) {
                    outTankPtrs.push_back(act);
                }
            } else if ((halftrackClass && IsA(act, halftrackClass)) ||
                       (truckClass     && IsA(act, truckClass))     ||
                       (jeepClass      && IsA(act, jeepClass))) {
                if (std::find(outSoftVehPtrs.begin(), outSoftVehPtrs.end(), act) == outSoftVehPtrs.end()) {
                    outSoftVehPtrs.push_back(act);
                }
            }
        }
    }
}

void ScanWorldTanks(void* world, std::vector<void*>& outTankPtrs) {
    std::vector<void*> ignoredSoft;
    ScanWorldVehicles(world, outTankPtrs, ignoredSoft);
}

bool ReadTankHealth(const void* tank, uint32_t& outHullHp, uint32_t& outTotalHp) {
    outHullHp = 100; outTotalHp = 400;
    if (!IsValidUObject(tank)) return false;
    const uintptr_t ahOff = IsBaseVehicle(tank) ? uintptr_t(0x428) : uintptr_t(0x520);
    void* ah = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + ahOff);
    if (!IsValidUObject(ah)) return false;
    const auto* ahb = reinterpret_cast<const uint8_t*>(ah);
    const uint16_t maxHull = *reinterpret_cast<const uint16_t*>(ahb + 0xC8);
    if (maxHull == 0) return false;
    const uint16_t h0 = *reinterpret_cast<const uint16_t*>(ahb + 0xD0);
    const uint16_t h1 = *reinterpret_cast<const uint16_t*>(ahb + 0xD2);
    const uint16_t h2 = *reinterpret_cast<const uint16_t*>(ahb + 0xD4);
    const uint16_t h3 = *reinterpret_cast<const uint16_t*>(ahb + 0xD6);
    outHullHp  = h0;
    outTotalHp = static_cast<uint32_t>(h0) + h1 + h2 + h3;
    return true;
}

bool IsTankAlive(const void* tank) {
    uint32_t hull = 0, total = 0;
    if (!ReadTankHealth(tank, hull, total)) return true;
    return hull > 0;
}

void SetTankWaterDepthCallback(FnTankWaterDepth fn) {
    g_fnTankWaterDepth = fn;
}

bool QueryPointWaterDepth(void* world, float x, float y, float z, float& outDepthCm) {
    outDepthCm = 0.0f;
    if (!g_fnTankWaterDepth || !IsValidUObject(world)) return false;
    return g_fnTankWaterDepth(world, x, y, z, outDepthCm);
}

bool QueryTankWaterSubmersion(void* world, const void* tank, const FVector& pos,
                              float& outDepthCm, bool& outNativeUnderwater) {
    outDepthCm          = 0.0f;
    outNativeUnderwater = false;
    if (!IsValidUObject(world) || !IsValidUObject(tank)) return false;
    const bool inWater = QueryPointWaterDepth(world, pos.X, pos.Y, pos.Z, outDepthCm);
    // Also check slightly above hull floor (+45cm) so deep hull immersion sets native-like underwater hint
    if (inWater && outDepthCm >= 120.0f) {
        float upperDepth = 0.0f;
        if (QueryPointWaterDepth(world, pos.X, pos.Y, pos.Z + 80.0f, upperDepth) && upperDepth >= 40.0f) {
            outNativeUnderwater = true;
        }
    }
    return inWater;
}

bool ForceExplodeTank(void* tank) {
    if (!IsValidUObject(tank) || !g_fnArmourForceKill) return false;
    if (!IsTankAlive(tank)) return false;
    const uintptr_t ahOff = IsBaseVehicle(tank) ? uintptr_t(0x428) : uintptr_t(0x520);
    void* ah = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + ahOff);
    if (!IsValidUObject(ah)) return false;
    g_fnArmourForceKill(ah, nullptr, nullptr);
    return true;
}

void BuildLiveTankSnapshot(const std::vector<void*>& tankPtrs, float now, std::vector<CachedTank>& outLive) {
    outLive.clear();
    void* tankCls  = g_fnTankClass  ? g_fnTankClass()  : nullptr;
    void* reconCls = g_fnReconClass ? g_fnReconClass() : nullptr;
    if (!tankCls) return;
    outLive.reserve(tankPtrs.size());

    for (void* tk : tankPtrs) {
        if (!IsValidUObject(tk)) continue;
        const bool isTank  = IsA(tk, tankCls);
        const bool isRecon = !isTank && reconCls && IsA(tk, reconCls);
        if (!isTank && !isRecon) continue;
        FVector pos{}; FQuat quat{};
        if (!GetActorLocationAndQuat(tk, pos, quat)) continue;
        const uint8_t team = *(reinterpret_cast<const uint8_t*>(tk) + (isRecon ? 0x2E0 : 0x570));

        FVector vel{};
        auto vit = g_velMap.find(tk);
        if (vit == g_velMap.end()) {
            g_velMap[tk] = { pos, {}, now };
        } else {
            auto& vs = vit->second;
            const float vdt = now - vs.lastTime;
            if (vdt > 1e-4f) {
                if (vdt > 0.5f) {
                    vs.vel = {};
                } else {
                    float vx = (pos.X - vs.lastPos.X) / vdt;
                    float vy = (pos.Y - vs.lastPos.Y) / vdt;
                    float vz = (pos.Z - vs.lastPos.Z) / vdt;
                    const float spd = std::sqrt(vx * vx + vy * vy + vz * vz);
                    if (spd > 1800.0f) {
                        vs.vel.X *= 0.5f; vs.vel.Y *= 0.5f; vs.vel.Z *= 0.5f;
                    } else {
                        if (spd > 1000.0f) {
                            const float sc = 1000.0f / spd;
                            vx *= sc; vy *= sc; vz *= sc;
                        }
                        const float alpha = ClampF(vdt * 4.5f, 0.05f, 0.40f);
                        vs.vel.X += (vx - vs.vel.X) * alpha;
                        vs.vel.Y += (vy - vs.vel.Y) * alpha;
                        vs.vel.Z += (vz - vs.vel.Z) * alpha;
                    }
                }
                vs.lastPos  = pos;
                vs.lastTime = now;
            }
            vel = vs.vel;
        }

        uint32_t hullHp = 100, totalHp = 400;
        const bool hpOk = ReadTankHealth(tk, hullHp, totalHp);
        const bool alive = !hpOk || (hullHp > 0);
        const bool isSpg = !isRecon && IsTankSpg(tk);
        outLive.push_back({ tk, team, pos, quat, vel, hullHp, totalHp, alive, isSpg, isRecon });
    }
}

void BuildLiveSoftVehicleSnapshot(const std::vector<void*>& softPtrs, float now, std::vector<CachedSoftVehicle>& outLive) {
    outLive.clear();
    void* halfCls  = g_fnHalftrackClass ? g_fnHalftrackClass() : nullptr;
    void* truckCls = g_fnTruckClass     ? g_fnTruckClass()     : nullptr;
    void* jeepCls  = g_fnJeepClass      ? g_fnJeepClass()      : nullptr;
    outLive.reserve(softPtrs.size());

    for (void* vh : softPtrs) {
        if (!IsValidUObject(vh)) continue;
        SoftVehicleKind kind = SoftVehicleKind::Truck;
        if (halfCls && IsA(vh, halfCls))        kind = SoftVehicleKind::Halftrack;
        else if (truckCls && IsA(vh, truckCls)) kind = SoftVehicleKind::Truck;
        else if (jeepCls && IsA(vh, jeepCls))   kind = SoftVehicleKind::Jeep;
        else continue;

        FVector pos{}; FQuat quat{};
        if (!GetActorLocationAndQuat(vh, pos, quat)) continue;
        const auto* vb = reinterpret_cast<const uint8_t*>(vh);
        const uint8_t team = *(vb + 0x2E0);
        if (team != 1u && team != 2u) continue;

        FVector vel{};
        auto vit = g_velMap.find(vh);
        if (vit == g_velMap.end()) {
            g_velMap[vh] = { pos, {}, now };
        } else {
            auto& vs = vit->second;
            const float vdt = now - vs.lastTime;
            if (vdt > 1e-4f) {
                if (vdt > 0.5f) {
                    vs.vel = {};
                } else {
                    float vx = (pos.X - vs.lastPos.X) / vdt;
                    float vy = (pos.Y - vs.lastPos.Y) / vdt;
                    float vz = (pos.Z - vs.lastPos.Z) / vdt;
                    const float spd = std::sqrt(vx * vx + vy * vy + vz * vz);
                    if (spd > 2400.0f) {
                        vs.vel.X *= 0.5f; vs.vel.Y *= 0.5f; vs.vel.Z *= 0.5f;
                    } else {
                        if (spd > 1500.0f) {
                            const float sc = 1500.0f / spd;
                            vx *= sc; vy *= sc; vz *= sc;
                        }
                        const float alpha = ClampF(vdt * 4.5f, 0.05f, 0.40f);
                        vs.vel.X += (vx - vs.vel.X) * alpha;
                        vs.vel.Y += (vy - vs.vel.Y) * alpha;
                        vs.vel.Z += (vz - vs.vel.Z) * alpha;
                    }
                }
                vs.lastPos  = pos;
                vs.lastTime = now;
            }
            vel = vs.vel;
        }

        uint32_t hullHp = 100, totalHp = 100;
        const bool hpOk = ReadTankHealth(vh, hullHp, totalHp);
        const bool alive = !hpOk || (hullHp > 0);
        if (!alive) continue;

        bool occupied = false;
        void* drvSeat = *reinterpret_cast<void* const*>(vb + 0x2E8);
        if (IsValidUObject(drvSeat)) {
            void* occ = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(drvSeat) + 0x7B8);
            if (IsValidUObject(occ) && (*(reinterpret_cast<const uint8_t*>(occ) + 0xAB4) == 2)) occupied = true;
        }
        if (!occupied && kind == SoftVehicleKind::Truck) {
            void* frontSeat = *reinterpret_cast<void* const*>(vb + 0x558);
            if (IsValidUObject(frontSeat)) {
                void* occ = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(frontSeat) + 0x7B8);
                if (IsValidUObject(occ) && (*(reinterpret_cast<const uint8_t*>(occ) + 0xAB4) == 2)) occupied = true;
            }
        }
        outLive.push_back({ vh, team, kind, pos, quat, vel, hullHp, alive, occupied });
    }

    for (auto it = g_velMap.begin(); it != g_velMap.end(); ) {
        if (!IsValidUObject(it->first) || (now - it->second.lastTime) > 3.0f) it = g_velMap.erase(it);
        else ++it;
    }
}

void GetSoftVehicleAimCenter(const void* veh, const FVector& fallbackPos, SoftVehicleKind kind, FVector& outCenter) {
    const float defaultZ = (kind == SoftVehicleKind::Jeep) ? 85.0f : 120.0f;
    outCenter = { fallbackPos.X, fallbackPos.Y, fallbackPos.Z + defaultZ };
    if (IsValidUObject(veh) && g_fnGetActorBounds) {
        FVector orig{}, ext{};
        g_fnGetActorBounds(veh, true, &orig, &ext, false);
        if (IsFiniteVec(orig) && IsFiniteVec(ext) && ext.Z >= 20.0f && ext.Z <= 420.0f &&
            Dist2D(orig, fallbackPos) < 420.0f && std::fabs(orig.Z - fallbackPos.Z) < 300.0f) {
            outCenter = orig;
            outCenter.Z = std::min(outCenter.Z, fallbackPos.Z + 145.0f);
            return;
        }
    }
}

FVector GetTankVelocity(const void* tank) {
    if (!tank) return {};
    auto it = g_velMap.find(const_cast<void*>(tank));
    return (it != g_velMap.end()) ? it->second.vel : FVector{};
}

void GetTankHullCenter(const void* tank, const FVector& fallbackPos, FVector& outCenter, float* outBoundsTopZ) {
    outCenter = { fallbackPos.X, fallbackPos.Y, fallbackPos.Z + 100.0f };
    float boundsTopZ = fallbackPos.Z + 145.0f;
    bool hasTopZ = false;
    FVector actorOrig{};
    FVector actorExt{};
    bool hasActorBounds = false;

    if (IsValidUObject(tank) && g_fnGetActorBounds) {
        g_fnGetActorBounds(tank, true, &actorOrig, &actorExt, false);
        if (IsFiniteVec(actorOrig) && IsFiniteVec(actorExt) &&
            actorExt.Z >= 20.0f && actorExt.Z <= 500.0f &&
            Dist2D(actorOrig, fallbackPos) < 550.0f && std::fabs(actorOrig.Z - fallbackPos.Z) < 350.0f) {
            hasActorBounds = true;
            boundsTopZ = actorOrig.Z + actorExt.Z;
            hasTopZ = true;
        }
    }

    if (IsValidUObject(tank)) {
        const auto* tb = reinterpret_cast<const uint8_t*>(tank);
        const uintptr_t bodyColOff = IsReconVehicle(tank) ? uintptr_t(0x558) : uintptr_t(0x328);
        void* bodyComp = *reinterpret_cast<void* const*>(tb + bodyColOff);
        if (IsValidUObject(bodyComp)) {
            const auto* cb = reinterpret_cast<const uint8_t*>(bodyComp);
            if ((*(cb + 0x88) & 1u) != 0) {
                const FVector bOrig{
                    *reinterpret_cast<const float*>(cb + 0x100),
                    *reinterpret_cast<const float*>(cb + 0x104),
                    *reinterpret_cast<const float*>(cb + 0x108)
                };
                const FVector bExt{
                    *reinterpret_cast<const float*>(cb + 0x10C),
                    *reinterpret_cast<const float*>(cb + 0x110),
                    *reinterpret_cast<const float*>(cb + 0x114)
                };
                if (IsFiniteVec(bOrig) && IsFiniteVec(bExt) &&
                    bExt.X >= 35.0f && bExt.X <= 650.0f &&
                    bExt.Y >= 35.0f && bExt.Y <= 650.0f &&
                    bExt.Z >= 20.0f && bExt.Z <= 260.0f &&
                    Dist2D(bOrig, fallbackPos) < 350.0f && std::fabs(bOrig.Z - fallbackPos.Z) < 250.0f) {
                    outCenter = bOrig;
                    if (!hasTopZ) boundsTopZ = bOrig.Z + bExt.Z + 80.0f;
                    if (outBoundsTopZ) *outBoundsTopZ = boundsTopZ;
                    return;
                }
            }
        }

        // 2. Native AActor::GetActorBounds
        if (hasActorBounds) {
            outCenter = actorOrig;
            outCenter.Z = std::min(outCenter.Z, fallbackPos.Z + 120.0f);
            if (Dist2D(actorOrig, fallbackPos) > 140.0f) {
                outCenter.X = fallbackPos.X;
                outCenter.Y = fallbackPos.Y;
            }
            if (outBoundsTopZ) *outBoundsTopZ = boundsTopZ;
            return;
        }

        // 3. RootComponent bounds (+0x130 -> +0x100)
        void* root = *reinterpret_cast<void* const*>(tb + 0x130);
        if (IsValidUObject(root)) {
            const auto* rb = reinterpret_cast<const uint8_t*>(root);
            const FVector rOrig{
                *reinterpret_cast<const float*>(rb + 0x100),
                *reinterpret_cast<const float*>(rb + 0x104),
                *reinterpret_cast<const float*>(rb + 0x108)
            };
            const FVector rExt{
                *reinterpret_cast<const float*>(rb + 0x10C),
                *reinterpret_cast<const float*>(rb + 0x110),
                *reinterpret_cast<const float*>(rb + 0x114)
            };
            if (IsFiniteVec(rOrig) && IsFiniteVec(rExt) &&
                rExt.Z >= 20.0f && rExt.Z <= 500.0f &&
                Dist2D(rOrig, fallbackPos) < 450.0f && std::fabs(rOrig.Z - fallbackPos.Z) < 300.0f) {
                outCenter = rOrig;
                outCenter.Z = std::min(outCenter.Z, fallbackPos.Z + 120.0f);
                if (Dist2D(rOrig, fallbackPos) > 140.0f) {
                    outCenter.X = fallbackPos.X;
                    outCenter.Y = fallbackPos.Y;
                }
                if (outBoundsTopZ) *outBoundsTopZ = rOrig.Z + rExt.Z;
                return;
            }
        }
    }

    if (outBoundsTopZ) *outBoundsTopZ = boundsTopZ;
}

bool InspectTankSeats(void* tank, TankSeatInfo& outInfo) {
    outInfo = TankSeatInfo{};
    void* botCls = g_fnBotClass ? g_fnBotClass() : nullptr;
    if (!IsValidUObject(tank) || !botCls) return false;

    auto* tb = reinterpret_cast<uint8_t*>(tank);
    const bool isRecon = IsReconVehicle(tank);
    outInfo.tm         = *reinterpret_cast<void**>(tb + 0x288);
    outInfo.driverSeat = *reinterpret_cast<void**>(tb + (isRecon ? 0x2E8 : 0x468));
    outInfo.gunnerSeat = *reinterpret_cast<void**>(tb + (isRecon ? 0x590 : 0x470));
    outInfo.cmdrSeat   = *reinterpret_cast<void**>(tb + (isRecon ? 0x598 : 0x478));
    outInfo.turretComp = *reinterpret_cast<void**>(tb + (isRecon ? 0x528 : 0x4C0));

    void* drvOcc = IsValidUObject(outInfo.driverSeat) ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(outInfo.driverSeat) + 0x7B8) : nullptr;
    void* gunOcc = IsValidUObject(outInfo.gunnerSeat) ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(outInfo.gunnerSeat) + 0x7B8) : nullptr;
    void* cmdOcc = IsValidUObject(outInfo.cmdrSeat)   ? *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(outInfo.cmdrSeat)   + 0x7B8) : nullptr;

    const bool drvAlive = IsValidUObject(drvOcc) && (*(reinterpret_cast<const uint8_t*>(drvOcc) + 0xAB4) == 2);
    const bool gunAlive = IsValidUObject(gunOcc) && (*(reinterpret_cast<const uint8_t*>(gunOcc) + 0xAB4) == 2);
    const bool cmdAlive = IsValidUObject(cmdOcc) && (*(reinterpret_cast<const uint8_t*>(cmdOcc) + 0xAB4) == 2);

    outInfo.hasDriverBot    = drvAlive && IsA(drvOcc, botCls);
    outInfo.hasGunnerBot    = gunAlive && IsA(gunOcc, botCls);
    outInfo.driverBot       = outInfo.hasDriverBot ? drvOcc : nullptr;
    outInfo.gunnerBot       = outInfo.hasGunnerBot ? gunOcc : nullptr;
    outInfo.humanInDriver   = drvAlive && !outInfo.hasDriverBot;
    outInfo.humanInGunOrCmd = (gunAlive && !outInfo.hasGunnerBot) || (cmdAlive && !IsA(cmdOcc, botCls));
    outInfo.hasHumanInside  = outInfo.humanInDriver || outInfo.humanInGunOrCmd;

    // Resolve main cannon (AHLLArmourWeapon_Projectile OR AHLLArmourWeapon_MountedHowitzer for SPGs)
    // AND Coaxial MG (AHLLArmourWeapon_Ballistic) on GunnerSeat->OwnedWeapons (+0x990).
    void* weapProjCls = g_fnWeapProjClass      ? g_fnWeapProjClass()      : nullptr;
    void* weapHowCls  = g_fnWeapHowitzerClass  ? g_fnWeapHowitzerClass()  : nullptr;
    void* weapBallCls = g_fnWeapBallisticClass ? g_fnWeapBallisticClass() : nullptr;
    void* mgCtrlCls   = g_fnVehicleMgCtrlClass ? g_fnVehicleMgCtrlClass() : nullptr;

    if (IsValidUObject(outInfo.gunnerSeat) && GetUObjectPropSize(outInfo.gunnerSeat) >= 0x9A0 &&
        (weapProjCls || weapHowCls || weapBallCls)) {
        const auto& weaps = *reinterpret_cast<const TArrayRaw<void*>*>(
            reinterpret_cast<const uint8_t*>(outInfo.gunnerSeat) + 0x990);
        if (weaps.Data && weaps.Num > 0 && weaps.Num <= 16) {
            for (int32_t i = 0; i < weaps.Num; ++i) {
                void* w = weaps.Data[i];
                if (!IsValidUObject(w)) continue;
                if (!outInfo.mainCannon && weapHowCls && IsA(w, weapHowCls)) {
                    outInfo.mainCannon        = w;
                    outInfo.isMountedHowitzer = true;
                } else if (!outInfo.mainCannon && weapProjCls && IsA(w, weapProjCls)) {
                    outInfo.mainCannon        = w;
                    outInfo.isMountedHowitzer = false;
                } else if (!outInfo.coaxMg && weapBallCls && IsA(w, weapBallCls)) {
                    outInfo.coaxMg    = w;
                    outInfo.hasCoaxMg = true;
                }
            }
        }
    }

    // Resolve Driver Hull MG (AHLLArmourWeapon_Ballistic in DriverSeat+0x990) AND UVehicleMGController (+0xA10).
    // Strictly guard with !isRecon AND PropertiesSize >= 0xA18 (ABaseReconVehicle uses AHLLDriverSeat which is smaller than ATankDriverSeat!).
    if (!isRecon && IsValidUObject(outInfo.driverSeat) && GetUObjectPropSize(outInfo.driverSeat) >= 0xA18 &&
        weapBallCls && mgCtrlCls) {
        const auto* dsb = reinterpret_cast<const uint8_t*>(outInfo.driverSeat);
        void* mgCtrl = *reinterpret_cast<void* const*>(dsb + 0xA10);
        if (IsValidUObject(mgCtrl) && IsA(mgCtrl, mgCtrlCls)) {
            const auto& dweaps = *reinterpret_cast<const TArrayRaw<void*>*>(dsb + 0x990);
            if (dweaps.Data && dweaps.Num > 0 && dweaps.Num <= 16) {
                for (int32_t i = 0; i < dweaps.Num; ++i) {
                    void* w = dweaps.Data[i];
                    if (IsValidUObject(w) && IsA(w, weapBallCls)) {
                        outInfo.hullMg     = w;
                        outInfo.hullMgCtrl = mgCtrl;
                        outInfo.hasHullMg  = true;
                        break;
                    }
                }
            }
        }
    }

    outInfo.isSpg = outInfo.isMountedHowitzer || IsTankSpg(tank, outInfo.mainCannon);
    return true;
}

bool HasAnyLivingOccupant(const void* tank) {
    if (!IsValidUObject(tank)) return false;
    const auto* tb = reinterpret_cast<const uint8_t*>(tank);
    const bool isRecon = IsReconVehicle(tank);
    const uintptr_t seatOffs[3] = {
        isRecon ? uintptr_t(0x2E8) : uintptr_t(0x468),
        isRecon ? uintptr_t(0x590) : uintptr_t(0x470),
        isRecon ? uintptr_t(0x598) : uintptr_t(0x478)
    };
    for (uintptr_t off : seatOffs) {
        void* s = *reinterpret_cast<void* const*>(tb + off);
        if (!IsValidUObject(s)) continue;
        void* occ = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(s) + 0x7B8);
        if (IsValidUObject(occ) && (*(reinterpret_cast<const uint8_t*>(occ) + 0xAB4) == 2)) return true;
    }
    return false;
}

bool HasAnyUnseatedTankSlot(const std::vector<CachedTank>& liveTanks, bool tanksEnabled, bool spgEnabled) {
    for (const auto& lt : liveTanks) {
        if (!lt.alive || !IsValidUObject(lt.actor)) continue;
        if (lt.isSpg ? !spgEnabled : !tanksEnabled) continue;
        const auto* tb = reinterpret_cast<const uint8_t*>(lt.actor);
        const uintptr_t drvOff = lt.isRecon ? uintptr_t(0x2E8) : uintptr_t(0x468);
        const uintptr_t gunOff = lt.isRecon ? uintptr_t(0x590) : uintptr_t(0x470);
        for (uintptr_t off : { drvOff, gunOff }) {
            void* s = *reinterpret_cast<void* const*>(tb + off);
            if (!IsValidUObject(s)) continue;
            if (*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(s) + 0x7B8) == nullptr) {
                return true;
            }
        }
    }
    return false;
}

void SeatUnseatedTankerBots(void* gameState, const std::vector<CachedTank>& liveTanks, float now,
                            bool (*isEvictedFn)(const void*), bool tanksEnabled, bool spgEnabled,
                            bool spgUnlimited) {
    if (!g_fnEnterSeat || liveTanks.empty() || !gameState) return;
    void* psCls  = g_fnPSClass  ? g_fnPSClass()  : nullptr;
    void* botCls = g_fnBotClass ? g_fnBotClass() : nullptr;
    if (!psCls || !botCls) return;

    void* activeTeamSpg[3] = { nullptr, nullptr, nullptr };
    if (!spgUnlimited) {
        for (const auto& lt : liveTanks) {
            if (!lt.alive || !lt.isSpg || (lt.team != 1 && lt.team != 2) || !IsValidUObject(lt.actor)) continue;
            TankSeatInfo si{};
            if (InspectTankSeats(lt.actor, si) && (si.hasDriverBot || si.hasGunnerBot)) {
                if (!activeTeamSpg[lt.team]) activeTeamSpg[lt.team] = lt.actor;
            }
        }
    }

    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
    if (!pa.Data || pa.Num <= 0 || pa.Num > 16384) return;

    for (int32_t i = 0; i < pa.Num; ++i) {
        void* ps = pa.Data[i];
        if (!IsValidUObject(ps) || !IsA(ps, psCls)) continue;
        const auto* psb = reinterpret_cast<const uint8_t*>(ps);
        if ((*(psb + 0x22A) & 0x08u) == 0) continue;
        const uint8_t role = *(psb + 0x4B5);
        if (role != 11 && role != 12) continue;
        const uint8_t team = *(psb + 0x4B4);
        if (team != 1 && team != 2) continue;
        void* pawn = *reinterpret_cast<void* const*>(psb + 0x280);
        if (!IsValidUObject(pawn) || !IsA(pawn, botCls)) continue;
        if (isEvictedFn && isEvictedFn(pawn)) continue;
        const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2) continue;
        if (*reinterpret_cast<void* const*>(pb + 0x1058) != nullptr) continue;
        FVector bpos{}; FQuat bq{};
        if (!GetActorLocationAndQuat(pawn, bpos, bq)) continue;

        void* bestSeat  = nullptr;
        void* bestActor = nullptr;
        bool  bestIsSpg = false;
        float bestD     = 1500.0f;
        for (const auto& lt : liveTanks) {
            if (lt.team != team || !lt.alive) continue;
            if (lt.isSpg ? !spgEnabled : !tanksEnabled) continue;
            if (!spgUnlimited && lt.isSpg && activeTeamSpg[team] != nullptr && activeTeamSpg[team] != lt.actor) continue;
            const float d = Dist2D(bpos, lt.pos);
            if (d >= bestD) continue;
            auto* tb = reinterpret_cast<uint8_t*>(lt.actor);
            const uintptr_t seatOff = lt.isRecon
                ? ((role == 11) ? uintptr_t(0x2E8) : uintptr_t(0x590))
                : ((role == 11) ? uintptr_t(0x468) : uintptr_t(0x470));
            void* candSeat = *reinterpret_cast<void**>(tb + seatOff);
            if (!IsValidUObject(candSeat)) continue;
            if (*reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(candSeat) + 0x7B8) != nullptr) continue;
            bestSeat  = candSeat;
            bestActor = lt.actor;
            bestIsSpg = lt.isSpg;
            bestD     = d;
        }
        if (bestSeat) {
            auto* sb = reinterpret_cast<uint8_t*>(bestSeat);
            *(sb + 0x7A1) = 0;     // clear officer gate
            *(sb + 0x7E1) |= 0x20; // allow warmup entry
            const uint8_t okEnter = g_fnEnterSeat(bestSeat, pawn);
            if (okEnter) {
                if (bestIsSpg && !activeTeamSpg[team]) activeTeamSpg[team] = bestActor;
                if (g_log) {
                    g_log("HLLTank: Native EnterSeat SUCCEEDED (role=%u team=%u spg=%d seat=0x%p bot=0x%p)",
                          role, team, bestIsSpg ? 1 : 0, bestSeat, pawn);
                }
            } else if (g_log) {
                uint64_t reasonName = 0;
                void** svt = *reinterpret_cast<void***>(bestSeat);
                auto fnCan = reinterpret_cast<FnSeatCanEnter>(svt[0x638 / sizeof(void*)]);
                if (fnCan) fnCan(bestSeat, &reasonName, pawn);
                char rbuf[96] = "unknown";
                ReadFNameByIdx(static_cast<uint32_t>(reasonName & 0xFFFFFFFFu), rbuf, sizeof(rbuf));
                if (now - g_lastEnterFailLog > 2.0f) {
                    g_lastEnterFailLog = now;
                    g_log("HLLTank: Native EnterSeat REFUSED (role=%u team=%u reason=%s seat=0x%p bot=0x%p)",
                          role, team, rbuf, bestSeat, pawn);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Infantry Queries
// ---------------------------------------------------------------------------
bool IsPawnAliveDamageable(const void* pawn, float* outHp) {
    if (!IsValidUObject(pawn)) return false;
    const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
    if (*(pb + 0xAB4) != 2) return false;
    if ((*(pb + 0x59) & 0x80u) == 0) return false; // bCanBeDamaged == false (e.g., God=1)
    void* pCls = *reinterpret_cast<void* const*>(pb + 0x10);
    if (IsValidUObject(pCls) &&
        *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pCls) + 0x58) >= 0x1460 &&
        ((*(pb + 0x1458)) & 1u) != 0u) {
        return false; // Human in native OBS AdminCam: never target parked body
    }
    if (outHp) {
        const float hp = *reinterpret_cast<const float*>(pb + 0xAA4);
        *outHp = (std::isfinite(hp) && hp > 0.0f) ? hp : 100.0f;
    }
    return true;
}

void CollectFriendlyInfantryPositions(void* gameState, uint8_t team, std::vector<FVector>& outPos) {
    outPos.clear();
    if (!gameState || (team != 1 && team != 2)) return;
    void* psCls   = g_fnPSClass   ? g_fnPSClass()   : nullptr;
    void* charCls = g_fnCharClass ? g_fnCharClass() : nullptr;
    if (!psCls || !charCls) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
    if (!pa.Data || pa.Num <= 0 || pa.Num > 16384) return;

    for (int32_t i = 0; i < pa.Num; ++i) {
        void* ps = pa.Data[i];
        if (!IsValidUObject(ps) || !IsA(ps, psCls)) continue;
        if (*(reinterpret_cast<const uint8_t*>(ps) + 0x4B4) != team) continue;
        void* pawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ps) + 0x280);
        if (!IsValidUObject(pawn) || !IsA(pawn, charCls)) continue;
        const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2 || *reinterpret_cast<void* const*>(pb + 0x1058) != nullptr) continue;
        FVector fp{}; FQuat fq{};
        if (GetActorLocationAndQuat(pawn, fp, fq)) {
            outPos.push_back(fp);
        }
    }
}

bool IsAntiTankWeaponName(const char* weaponName) {
    if (!weaponName || !weaponName[0]) return false;
    return StrContainsCI(weaponName, "bazooka") ||
           StrContainsCI(weaponName, "panzerschreck") ||
           StrContainsCI(weaponName, "panzershreck") ||
           StrContainsCI(weaponName, "piat") ||
           StrContainsCI(weaponName, "panzerfaust") ||
           StrContainsCI(weaponName, "ptrs") ||
           StrContainsCI(weaponName, "boys") ||
           StrContainsCI(weaponName, "satchel") ||
           StrContainsCI(weaponName, "antitank") ||
           StrContainsCI(weaponName, "atrifle");
}

void CollectEnemyInfantryDetailed(void* gameState, uint8_t team, const FVector& origin,
                                  float minDistCm, float maxDistCm,
                                  std::vector<EnemyInfantryInfo>& outEnemies) {
    outEnemies.clear();
    if (!gameState || (team != 1 && team != 2)) return;
    void* psCls   = g_fnPSClass   ? g_fnPSClass()   : nullptr;
    void* charCls = g_fnCharClass ? g_fnCharClass() : nullptr;
    if (!psCls || !charCls) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
    if (!pa.Data || pa.Num <= 0 || pa.Num > 16384) return;

    const float minSq = minDistCm * minDistCm;
    const float maxSq = maxDistCm * maxDistCm;
    for (int32_t i = 0; i < pa.Num; ++i) {
        void* ps = pa.Data[i];
        if (!IsValidUObject(ps) || !IsA(ps, psCls)) continue;
        const auto* psb = reinterpret_cast<const uint8_t*>(ps);
        const uint8_t t = *(psb + 0x4B4);
        if (t == team || (t != 1 && t != 2)) continue;
        void* pawn = *reinterpret_cast<void* const*>(psb + 0x280);
        if (!IsValidUObject(pawn) || !IsA(pawn, charCls)) continue;
        const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2 || *reinterpret_cast<void* const*>(pb + 0x1058) != nullptr) continue;
        if ((*(pb + 0x59) & 0x80u) == 0) continue; // invincible
        void* pCls = *reinterpret_cast<void* const*>(pb + 0x10);
        if (IsValidUObject(pCls) &&
            *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pCls) + 0x58) >= 0x1460 &&
            ((*(pb + 0x1458)) & 1u) != 0u) continue; // Human in OBS AdminCam
        FVector ep{}; FQuat eq{};
        if (!GetActorLocationAndQuat(pawn, ep, eq)) continue;
        const float dx = ep.X - origin.X, dy = ep.Y - origin.Y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < minSq || d2 > maxSq) continue;

        const uint8_t role = *(psb + 0x4B5);
        bool isAt = (role == 7u); // EPlayerRole::AntiTank == 7
        if (!isAt) {
            void* curWeap = *reinterpret_cast<void* const*>(pb + 0x610);
            if (IsValidUObject(curWeap)) {
                char wnm[96] = {};
                if (ReadUObjectName(curWeap, wnm, sizeof(wnm)) && IsAntiTankWeaponName(wnm)) {
                    isAt = true;
                } else {
                    void* wcls = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(curWeap) + 0x10);
                    if (IsValidUObject(wcls) && ReadUObjectName(wcls, wnm, sizeof(wnm)) && IsAntiTankWeaponName(wnm)) {
                        isAt = true;
                    }
                }
            }
        }
        outEnemies.push_back({ pawn, ep, role, isAt });
    }
}

void CollectEnemyInfantryNear(void* gameState, uint8_t team, const FVector& origin,
                              float minDistCm, float maxDistCm,
                              std::vector<std::pair<void*, FVector>>& outEnemies) {
    outEnemies.clear();
    std::vector<EnemyInfantryInfo> detailed;
    CollectEnemyInfantryDetailed(gameState, team, origin, minDistCm, maxDistCm, detailed);
    outEnemies.reserve(detailed.size());
    for (const auto& e : detailed) {
        outEnemies.push_back({ e.pawn, e.pos });
    }
}

void ScanEnemyOutposts(void* world, void* gameState, uint8_t team, const FVector& origin,
                       float maxRangeCm, std::vector<EnemyOutpostInfo>& outOps) {
    outOps.clear();
    if ((team != 1 && team != 2) || maxRangeCm <= 100.0f) return;
    void* outpostCls = g_fnOutpostClass ? g_fnOutpostClass() : nullptr;
    if (!outpostCls) return;
    const uint8_t oppTeam = (team == 1) ? 2 : 1;
    const float maxSq = maxRangeCm * maxRangeCm;

    auto tryAdd = [&](void* act) {
        if (!IsValidUObject(act) || !IsA(act, outpostCls)) return;
        const uint8_t opTeam = *(reinterpret_cast<const uint8_t*>(act) + 0x2A8); // ADynamicSpawn::m_OwningTeam
        if (opTeam != oppTeam) return;
        FVector opPos{}; FQuat opQ{};
        if (!GetActorLocationAndQuat(act, opPos, opQ)) return;
        const float dx = opPos.X - origin.X;
        const float dy = opPos.Y - origin.Y;
        if (dx * dx + dy * dy > maxSq) return;
        for (const auto& ex : outOps) {
            if (ex.actor == act) return;
        }
        outOps.push_back({ act, opPos });
    };

    // Fast path: AShooterGameState::RegisteredSpawns (+0x410 data, +0x418 num) tracks all live active OPs
    if (IsValidUObject(gameState)) {
        const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
        void* const* spData = *reinterpret_cast<void* const* const*>(gs + 0x410);
        const int32_t spNum = *reinterpret_cast<const int32_t*>(gs + 0x418);
        if (spData && spNum > 0 && spNum <= 4096) {
            for (int32_t i = 0; i < spNum; ++i) {
                tryAdd(spData[i]);
            }
            return;
        }
    }

    // Fallback: UWorld::Levels (+0x148) -> ULevel::Actors (+0x98)
    if (!IsValidUObject(world)) return;
    const auto* wb = reinterpret_cast<const uint8_t*>(world);
    const auto& levelsArr = *reinterpret_cast<const TArrayRaw<void*>*>(wb + 0x148);
    void* fallbackLevel   = *reinterpret_cast<void* const*>(wb + 0x30);
    const bool useLevels  = (levelsArr.Data != nullptr && levelsArr.Num > 0 && levelsArr.Num <= 256);
    const int32_t levelCount = useLevels ? levelsArr.Num : 1;
    void* const* levelPtrs   = useLevels ? levelsArr.Data : &fallbackLevel;
    for (int32_t li = 0; li < levelCount; ++li) {
        void* lvl = levelPtrs[li];
        if (!IsValidUObject(lvl)) continue;
        const auto& actorsArr = *reinterpret_cast<const TArrayRaw<void*>*>(
            reinterpret_cast<const uint8_t*>(lvl) + 0x98);
        if (!actorsArr.Data || actorsArr.Num <= 0 || actorsArr.Num > 65536) continue;
        for (int32_t ai = 0; ai < actorsArr.Num; ++ai) {
            tryAdd(actorsArr.Data[ai]);
        }
    }
}

// ---------------------------------------------------------------------------
// Weapon / Ballistics / Mesh / Inactivity
// ---------------------------------------------------------------------------
bool ReadShellBallistics(void* weapon, uint8_t ammoId, bool isMountedHowitzer, float defaultSpeedCm,
                         float& outSpeedCm, float& outGravScale,
                         char* outClassName, size_t nameCap) {
    outSpeedCm   = defaultSpeedCm;
    outGravScale = 1.0f;
    if (outClassName && nameCap > 0) outClassName[0] = '\0';
    if (!IsValidUObject(weapon)) return false;

    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    const uintptr_t arrayOff = isMountedHowitzer ? uintptr_t(0x630) : uintptr_t(0x5F8);
    const auto& projs = *reinterpret_cast<const TArrayRaw<void*>*>(wb + arrayOff);
    if (!projs.Data || projs.Num <= 0 || projs.Num > 16 || ammoId >= static_cast<uint8_t>(projs.Num)) return false;

    void* projClass = projs.Data[ammoId];
    if (!IsValidUObject(projClass)) return false;
    if (outClassName && nameCap > 0) ReadUObjectName(projClass, outClassName, nameCap);

    void* shooterProjCls = g_fnShooterProjClass ? g_fnShooterProjClass() : nullptr;
    void* spaProjCls     = g_fnSpaProjClass     ? g_fnSpaProjClass()     : nullptr;
    void* projMoveCls    = g_fnProjMoveCompClass ? g_fnProjMoveCompClass() : nullptr;
    if (!projMoveCls) return false;
    const bool validProjCls = (shooterProjCls && IsClassChildOf(projClass, shooterProjCls)) ||
                              (spaProjCls     && IsClassChildOf(projClass, spaProjCls));
    if (!validProjCls) return false;

    void* cdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(projClass) + 0x118);
    if (!IsValidUObject(cdo)) return false;

    void* moveComp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(cdo) + 0x250);
    if (!IsValidUObject(moveComp) || !IsA(moveComp, projMoveCls)) return false;

    const auto* mcb = reinterpret_cast<const uint8_t*>(moveComp);
    const float initSpd   = *reinterpret_cast<const float*>(mcb + 0xF0);
    const float gravScale = *reinterpret_cast<const float*>(mcb + 0x10C);

    bool ok = false;
    if (std::isfinite(initSpd) && initSpd >= 1500.0f && initSpd <= 300000.0f) {
        outSpeedCm = initSpd;
        ok = true;
    }
    if (std::isfinite(gravScale) && gravScale >= 0.0f && gravScale <= 10.0f) {
        outGravScale = gravScale;
    }
    return ok;
}

void ResolveWeaponAmmoIds(void* weapon, bool isMountedHowitzer, TankShellProfile& prof) {
    if (prof.ammoResolved || !weapon) return;
    prof.ammoResolved = true;
    prof.apAmmoId = 0;
    prof.heAmmoId = isMountedHowitzer ? 0 : 1;
    prof.hasDistinctAp = !isMountedHowitzer;
    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    const uintptr_t arrayOff = isMountedHowitzer ? uintptr_t(0x630) : uintptr_t(0x5F8);
    const auto& projs = *reinterpret_cast<const TArrayRaw<void*>*>(wb + arrayOff);
    if (!projs.Data || projs.Num <= 0 || projs.Num > 8) return;

    int foundAp = -1, foundHe = -1, firstNonHe = -1, firstNonSmokeNonAp = -1;
    char nm[128];
    for (int32_t i = 0; i < projs.Num; ++i) {
        if (!IsValidUObject(projs.Data[i])) continue;
        if (!ReadUObjectName(projs.Data[i], nm, sizeof(nm))) continue;
        if (StrContainsCI(nm, "smoke")) continue;
        if (IsHeShellName(nm)) { foundHe = i; break; }
        if (firstNonSmokeNonAp < 0 && !IsApShellName(nm)) firstNonSmokeNonAp = i;
    }
    // MountedHowitzer shells like BP_SPA_Shell_C / BP_SPA_Petard_C may omit "HE" in their class name
    if (isMountedHowitzer && foundHe < 0 && firstNonSmokeNonAp >= 0) {
        foundHe = firstNonSmokeNonAp;
    }
    for (int32_t i = 0; i < projs.Num; ++i) {
        if (i == foundHe || !IsValidUObject(projs.Data[i])) continue;
        if (!ReadUObjectName(projs.Data[i], nm, sizeof(nm))) continue;
        if (StrContainsCI(nm, "smoke")) continue;
        if (firstNonHe < 0) firstNonHe = i;
        if (IsApShellName(nm)) { foundAp = i; break; }
    }
    if (!isMountedHowitzer && foundAp < 0 && firstNonHe >= 0) foundAp = firstNonHe;
    if (foundHe >= 0) prof.heAmmoId = static_cast<uint8_t>(foundHe);
    else if (projs.Num == 1) prof.heAmmoId = 0;
    else if (prof.heAmmoId >= static_cast<uint8_t>(projs.Num)) prof.heAmmoId = static_cast<uint8_t>(projs.Num - 1);

    if (foundAp >= 0) {
        prof.apAmmoId      = static_cast<uint8_t>(foundAp);
        prof.hasDistinctAp = (foundAp != static_cast<int>(prof.heAmmoId));
    } else if (isMountedHowitzer) {
        prof.apAmmoId      = prof.heAmmoId;
        prof.hasDistinctAp = false;
    } else {
        prof.hasDistinctAp = (prof.apAmmoId != prof.heAmmoId);
    }
}

void EnsureShellProfileResolved(void* tank, void* mainCannon, bool isMountedHowitzer, uint8_t team, TankShellProfile& prof) {
    if (!IsValidUObject(mainCannon)) return;
    ResolveWeaponAmmoIds(mainCannon, isMountedHowitzer, prof);
    TopUpAiTankAmmo(mainCannon);
    if (prof.ballisticsResolved) return;
    prof.ballisticsResolved = true;

    char vehName[96] = {};
    void* tankClsObj = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x10);
    if (IsValidUObject(tankClsObj)) ReadUObjectName(tankClsObj, vehName, sizeof(vehName));
    char apName[64] = {}, heName[64] = {};
    const bool apOk = ReadShellBallistics(mainCannon, prof.apAmmoId, isMountedHowitzer, 82000.0f, prof.apSpeedCm, prof.apGravScale, apName, sizeof(apName));
    const bool heOk = ReadShellBallistics(mainCannon, prof.heAmmoId, isMountedHowitzer, 52000.0f, prof.heSpeedCm, prof.heGravScale, heName, sizeof(heName));
    if (g_log) {
        g_log("HLLTank ballistics: team=%u veh=%s spg=%d AP(id=%u ok=%d %s spd=%.0f g=%.2f) HE(id=%u ok=%d %s spd=%.0f g=%.2f)",
              team, vehName[0] ? vehName : "?", isMountedHowitzer ? 1 : 0,
              static_cast<unsigned>(prof.apAmmoId), apOk ? 1 : 0, apName[0] ? apName : "?", prof.apSpeedCm, prof.apGravScale,
              static_cast<unsigned>(prof.heAmmoId), heOk ? 1 : 0, heName[0] ? heName : "?", prof.heSpeedCm, prof.heGravScale);
    }
}

bool ReadSpgBallisticsProfile(const void* tank, const void* turretComp, const void* mainCannon, SpgBallisticsProfile& outProf) {
    outProf = SpgBallisticsProfile{};
    if (!IsValidUObject(mainCannon)) return false;
    void* howCls = g_fnWeapHowitzerClass ? g_fnWeapHowitzerClass() : nullptr;
    if (!howCls || !IsA(mainCannon, howCls)) return false;

    const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
    const float minR = *reinterpret_cast<const float*>(wb + 0x5F4);
    const float maxR = *reinterpret_cast<const float*>(wb + 0x5F8);
    const float invMinP = *reinterpret_cast<const float*>(wb + 0x5FC);
    const float invMaxP = *reinterpret_cast<const float*>(wb + 0x600);
    const float minPCalc = *reinterpret_cast<const float*>(wb + 0x604);
    const float dropMult = *reinterpret_cast<const float*>(wb + 0x608);
    const float maxGrad  = *reinterpret_cast<const float*>(wb + 0x610);
    const bool  invMode  = (*(wb + 0x650) != 0);

    if (std::isfinite(minR) && minR >= 500.0f && minR <= 150000.0f) outProf.minRangeCm = minR;
    if (std::isfinite(maxR) && maxR > outProf.minRangeCm + 500.0f && maxR <= 250000.0f) outProf.maxRangeCm = maxR;
    else outProf.maxRangeCm = std::max(outProf.minRangeCm + 15000.0f, 50000.0f);
    if (std::isfinite(invMinP) && invMinP >= -30.0f && invMinP <= 85.0f) outProf.invMinPitchDeg = invMinP;
    if (std::isfinite(invMaxP) && invMaxP >= -30.0f && invMaxP <= 85.0f) outProf.invMaxPitchDeg = invMaxP;
    if (std::isfinite(minPCalc) && minPCalc >= -30.0f && minPCalc <= 85.0f) outProf.minPitchCalcDeg = minPCalc;
    if (std::isfinite(dropMult) && dropMult >= 0.01f && dropMult <= 20.0f) outProf.dropOffMult = dropMult;
    if (std::isfinite(maxGrad)  && maxGrad  >= 1.0f  && maxGrad  <= 45.0f) outProf.maxTerrainGrad = maxGrad;
    outProf.invertedMode = invMode;

    ReadTankPitchLimits(tank, outProf.turPitchMinDeg, outProf.turPitchMaxDeg, turretComp);
    ReadTurretYawLimits(turretComp, outProf.clampYaw, outProf.yawLimitDeg);
    outProf.valid = true;
    return true;
}

void MaintainAiSpgRangeOrigin(void* tank, const FVector& pos) {
    if (!IsValidUObject(tank)) return;
    void* spgCls = g_fnSpgClass ? g_fnSpgClass() : nullptr;
    if (!spgCls || !IsA(tank, spgCls)) return;
    auto* tb = reinterpret_cast<uint8_t*>(tank);
    const int32_t maxRange = *reinterpret_cast<const int32_t*>(tb + 0x714);
    if (maxRange <= 0) return;
    FVector startLoc{
        *reinterpret_cast<const float*>(tb + 0x71C),
        *reinterpret_cast<const float*>(tb + 0x720),
        *reinterpret_cast<const float*>(tb + 0x724)
    };
    const float warnFrac = *reinterpret_cast<const float*>(tb + 0x718);
    const float safeFrac = (std::isfinite(warnFrac) && warnFrac > 0.25f && warnFrac < 0.95f) ? (warnFrac * 0.85f) : 0.70f;
    const float distFromStart = Dist2D(pos, startLoc);
    if (distFromStart >= static_cast<float>(maxRange) * safeFrac) {
        *reinterpret_cast<float*>(tb + 0x71C) = pos.X;
        *reinterpret_cast<float*>(tb + 0x720) = pos.Y;
        *reinterpret_cast<float*>(tb + 0x724) = pos.Z;
        const float killDur = *reinterpret_cast<const float*>(tb + 0x70C);
        if (std::isfinite(killDur) && killDur > 0.0f) {
            *reinterpret_cast<float*>(tb + 0x72C) = killDur;
        }
        *(tb + 0x728) = 0; // clear bRangeWarningReached
    }
}

void TopUpAiTankAmmo(void* weapon) {
    if (!IsValidUObject(weapon)) return;
    // Infinite RESERVE ammo ONLY (FAmmoSourceContainer::CurrentAmmo at +0x280);
    // strictly never touches CurrentClip (+0x279) or bIsLoading (+0x27A) so native reload timing runs 100%!
    auto* wb = reinterpret_cast<uint8_t*>(weapon);
    auto& counts = *reinterpret_cast<TArrayRaw<uint32_t>*>(wb + 0x280);
    if (!counts.Data || counts.Num <= 0 || counts.Num > 8) return;
    for (int32_t i = 0; i < counts.Num; ++i) {
        if (counts.Data[i] < 20u) counts.Data[i] = 50u;
    }
}

void TopUpAiTankMgAmmo(void* mgWeapon) {
    if (!IsValidUObject(mgWeapon)) return;
    auto* wb = reinterpret_cast<uint8_t*>(mgWeapon);
    if (*(wb + 0x601) == 0u) *(wb + 0x601) = 1u; // ensure FBallisticShotID non-zero so CanFire() succeeds
    // Infinite RESERVE ammo ONLY (FAmmoSourceContainer::CurrentAmmo at +0x280);
    // never modifies CurrentClip (+0x279), letting ShotFired decrement the belt naturally and triggering
    // native Server_LoadWeapon_Implementation (MinLoadTime) belt reload when the belt empties!
    auto& counts = *reinterpret_cast<TArrayRaw<uint32_t>*>(wb + 0x280);
    if (counts.Data && counts.Num > 0 && counts.Num <= 8) {
        for (int32_t i = 0; i < counts.Num; ++i) {
            if (counts.Data[i] < 300u) counts.Data[i] = 800u;
        }
    }
    const TankWeaponState ws = ReadWeaponState(mgWeapon);
    if (ws.isLoaded == 0 && ws.isLoading == 0 && ws.isUnloading == 0) {
        LoadWeaponAmmo(mgWeapon, ws.curAmmo);
    }
}

uint8_t ReadWeaponClipSize(const void* weapon, uint8_t ammoId) {
    if (!IsValidUObject(weapon)) return 0u;
    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    // FAmmoSourceContainer::AmmoSources (+0x268), each FAmmoSource is 0xB0 bytes, ClipSize at +0x02
    const auto& sources = *reinterpret_cast<const TArrayRaw<uint8_t>*>(wb + 0x268);
    if (!sources.Data || sources.Num <= 0 || sources.Num > 8 || ammoId >= static_cast<uint8_t>(sources.Num)) {
        return 0u;
    }
    return *(sources.Data + static_cast<size_t>(ammoId) * 0xB0u + 0x02u);
}

bool IsWeaponReloadingOrEmpty(void* weapon) {
    if (!IsValidUObject(weapon)) return true;
    const TankWeaponState ws = ReadWeaponState(weapon);
    return (ws.isLoaded == 0) || (ws.isLoading != 0) || (ws.isUnloading != 0);
}

void KeepTankMeshBonesLive(void* tank, void* mainCannon, void* coaxMg, void* hullMg) {
    void* skelCls = g_fnSkelMeshClass ? g_fnSkelMeshClass() : nullptr;
    if (!skelCls) return;
    auto forceLive = [&](void* comp) {
        if (!IsValidUObject(comp) || !IsA(comp, skelCls)) return;
        auto* cm = reinterpret_cast<uint8_t*>(comp);
        *(cm + 0x594) = 0;                              // AlwaysTickPoseAndRefreshBones
        *(cm + 0x598) &= static_cast<uint8_t>(~0x02u);  // bEnableUpdateRateOptimizations = false
        *(cm + 0x70B) &= static_cast<uint8_t>(~(0x80u | 0x40u));
    };
    auto forceWeap = [&](void* weap) {
        if (!IsValidUObject(weap)) return;
        const auto* wb = reinterpret_cast<const uint8_t*>(weap);
        forceLive(*reinterpret_cast<void* const*>(wb + 0x250));
        forceLive(*reinterpret_cast<void* const*>(wb + 0x258));
    };
    if (IsValidUObject(tank)) {
        forceLive(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x130));
    }
    forceWeap(mainCannon);
    forceWeap(coaxMg);
    forceWeap(hullMg);
}

void DisableTankInactivityMonitor(void* tank) {
    if (!IsValidUObject(tank)) return;
    const uintptr_t inactOff = IsBaseVehicle(tank) ? uintptr_t(0x460) : uintptr_t(0x588);
    void* inact = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(tank) + inactOff);
    if (!IsValidUObject(inact)) return;
    auto* ic = reinterpret_cast<uint8_t*>(inact);
    *(ic + 0x3A) &= static_cast<uint8_t>(~0x01u); // PrimaryComponentTick.bTickEnabled = false
    *(ic + 0xB8) &= static_cast<uint8_t>(~0x01u); // bIsActive = false
}

// ---------------------------------------------------------------------------
// Vehicle Drive & PhysX Primitives
// ---------------------------------------------------------------------------
void SetAiDriverOverride(void* tm, void* driverBot, void*& lastAiDriverCtrl) {
    if (!IsValidUObject(tm) || !IsValidUObject(driverBot)) return;
    void* driverCtrl = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(driverBot) + 0x258);
    if (IsValidUObject(driverCtrl)) {
        *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(tm) + 0x2E0) = driverCtrl;
        lastAiDriverCtrl = driverCtrl;
    }
}

void ReleaseAiDriverOverride(void* tm, void*& lastAiDriverCtrl) {
    if (!IsValidUObject(tm) || !lastAiDriverCtrl) return;
    auto** ovSlot = reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(tm) + 0x2E0);
    if (*ovSlot == lastAiDriverCtrl) {
        *ovSlot = nullptr;
    }
    lastAiDriverCtrl = nullptr;
}

void EnsureTankEngineStarted(void* tank, void* tm, void* driverBot,
                             void*& lastDriverBot, bool& enginePrimed, float now) {
    if (!IsValidUObject(tank) || !IsValidUObject(tm)) return;
    auto* tb  = reinterpret_cast<uint8_t*>(tank);
    auto* tmb = reinterpret_cast<uint8_t*>(tm);
    *reinterpret_cast<uint32_t*>(tmb + 0x198) &= ~1u; // clear bHasParkingGear

    const bool isBaseVeh = IsBaseVehicle(tank);
    const bool driverChanged = (driverBot != lastDriverBot);
    lastDriverBot = driverBot;
    if (isBaseVeh) {
        uint32_t& flags = *reinterpret_cast<uint32_t*>(tb + 0x2FC);
        if ((flags & 1u) == 0 || !enginePrimed || driverChanged) {
            flags |= 1u;
            if (g_fnVehOnRepEngine) {
                HLLBotFix::ScopedSuppressBotLocalCtrl guard;
                g_fnVehOnRepEngine(tank);
            }
            enginePrimed = true;
        }
        return;
    }

    uint32_t& flags = *reinterpret_cast<uint32_t*>(tb + 0x430);
    if ((flags & 1u) == 0 || !enginePrimed || driverChanged) {
        flags |= 1u;
        if (g_fnOnRepEngine) {
            HLLBotFix::ScopedSuppressBotLocalCtrl guard;
            g_fnOnRepEngine(tank);
        }
        const float warmup = *reinterpret_cast<const float*>(tb + 0x348);
        const float safeWarmup = (std::isfinite(warmup) && warmup > 0.0f && warmup < 30.0f) ? warmup : 3.0f;
        *reinterpret_cast<float*>(tb + 0x434) = now - safeWarmup - 1.0f;
        enginePrimed = true;
    }
}

void ReadTankDriveTelemetry(void* tm, float& outFwdSpd, float& outRpm, int32_t& outRawGear) {
    outFwdSpd  = 0.0f;
    outRpm     = 0.0f;
    outRawGear = -9;
    if (!IsValidUObject(tm)) return;
    const float spd = g_fnGetFwdSpeed  ? g_fnGetFwdSpeed(tm)  : 0.0f;
    const float rpm = g_fnGetEngineRpm ? g_fnGetEngineRpm(tm) : 0.0f;
    outFwdSpd = std::isfinite(spd) ? spd : 0.0f;
    outRpm    = std::isfinite(rpm) ? rpm : 0.0f;
    void* pvDrive = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(tm) + 0x200);
    if (pvDrive) {
        outRawGear = *reinterpret_cast<const int32_t*>(reinterpret_cast<const uint8_t*>(pvDrive) + 0x104);
    }
}

void WakePhysxTankIfAsleep(void* tank, const FVector& pos, float fwdSpd, float rpm,
                           float throttle, float& lastWakeAt, float now) {
    if (std::fabs(fwdSpd) < 16.0f && rpm < 980.0f &&
        throttle > 0.5f && (now - lastWakeAt) >= 0.85f && g_fnSetActorLoc) {
        lastWakeAt = now;
        FVector nudge{ pos.X, pos.Y, pos.Z + 1.5f };
        FHitResult_UE425 wakeHit{};
        g_fnSetActorLoc(tank, &nudge, false, &wakeHit, true);
    }
}

void ApplyTankDriveInputs(void* tm, float steer, float throttle, float brake,
                          float handbrake, int32_t gear, uint8_t bParkingGear) {
    if (!IsValidUObject(tm)) return;
    auto* tmb = reinterpret_cast<uint8_t*>(tm);
    *reinterpret_cast<float*>(tmb + 0x274) = steer;
    *reinterpret_cast<float*>(tmb + 0x278) = throttle;
    *reinterpret_cast<float*>(tmb + 0x27C) = brake;
    if (handbrake < 0.5f) {
        *(tmb + 0x148) &= static_cast<uint8_t>(~0x08u);
    }
    if (bParkingGear == 0) {
        *reinterpret_cast<uint32_t*>(tmb + 0x2E8) &= ~1u;
    }
    if (g_fnServerUpdate) {
        g_fnServerUpdate(tm, steer, throttle, brake, handbrake, gear, bParkingGear);
    }
}

void ApplyFullTankBrake(void* tm) {
    ApplyTankDriveInputs(tm, 0.0f, 0.0f, 1.0f, 1.0f, 0, 1);
}

bool GetTankPhysicsVelocity(void* tank, FVector& outLinVel, FVector& outAngVelRad) {
    outLinVel    = {};
    outAngVelRad = {};
    if (!IsValidUObject(tank) || !g_fnPrimGetPhysLinVel || !g_fnPrimGetPhysAngVel) return false;
    void* root = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x130);
    if (!IsValidUObject(root)) return false;
    FVector lv{}, av{};
    g_fnPrimGetPhysLinVel(root, &lv, 0ULL);
    g_fnPrimGetPhysAngVel(root, &av, 0ULL);
    if (!IsFiniteVec(lv) || !IsFiniteVec(av)) return false;
    outLinVel    = lv;
    outAngVelRad = av;
    return true;
}

bool SetTankPhysicsVelocity(void* tank, const FVector& linVel, const FVector& angVelRad) {
    if (!IsValidUObject(tank) || !g_fnPrimSetPhysLinVel || !g_fnPrimSetPhysAngVel) return false;
    if (!IsFiniteVec(linVel) || !IsFiniteVec(angVelRad)) return false;
    void* root = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x130);
    if (!IsValidUObject(root)) return false;
    g_fnPrimSetPhysLinVel(root, &linVel, 0u, 0ULL);
    g_fnPrimSetPhysAngVel(root, &angVelRad, 0u, 0ULL);
    return true;
}

void WakeTankPhysics(void* tank) {
    if (!IsValidUObject(tank) || !g_fnPrimWakeAllBodies) return;
    void* root = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x130);
    if (!IsValidUObject(root)) return;
    g_fnPrimWakeAllBodies(root);
}

// ---------------------------------------------------------------------------
// Turret & Cannon Primitives
// ---------------------------------------------------------------------------
void EnsureTurretSeatBound(void* tank, void* gunnerSeat, void* turretComp, bool& seatRepPrimed) {
    if (!IsValidUObject(gunnerSeat) || !IsValidUObject(turretComp)) return;
    auto* tcb = reinterpret_cast<uint8_t*>(turretComp);
    if (*reinterpret_cast<void**>(tcb + 0x4C8) != gunnerSeat) {
        *reinterpret_cast<void**>(tcb + 0x4C8) = gunnerSeat;
        if (!seatRepPrimed && g_fnOnRepSeat && !IsBaseVehicle(tank)) {
            seatRepPrimed = true;
            HLLBotFix::ScopedSuppressBotLocalCtrl guard;
            g_fnOnRepSeat(tank);
            *reinterpret_cast<void**>(tcb + 0x4C8) = gunnerSeat;
        }
    }
    *reinterpret_cast<float*>(tcb + 0x3C) = 0.0f;
}

void ReadTankPitchLimits(const void* tank, float& outPitchMin, float& outPitchMax, const void* turretComp) {
    outPitchMin = -8.0f;
    outPitchMax = 20.0f;
    if (IsValidUObject(turretComp)) {
        const auto* tcb = reinterpret_cast<const uint8_t*>(turretComp);
        const float pMin = *reinterpret_cast<const float*>(tcb + 0xC4);
        const float pMax = *reinterpret_cast<const float*>(tcb + 0xC8);
        if (std::isfinite(pMin) && pMin >= -30.0f && pMin <= 30.0f) outPitchMin = pMin;
        if (std::isfinite(pMax) && pMax >= 5.0f   && pMax <= 85.0f) outPitchMax = pMax;
        return;
    }
    if (!IsValidUObject(tank) || IsBaseVehicle(tank)) return;
    const auto* tb = reinterpret_cast<const uint8_t*>(tank);
    const float pMin = *reinterpret_cast<const float*>(tb + 0x50C);
    const float pMax = *reinterpret_cast<const float*>(tb + 0x510);
    if (std::isfinite(pMin) && pMin >= -30.0f && pMin <= 30.0f) outPitchMin = pMin;
    if (std::isfinite(pMax) && pMax >= 5.0f   && pMax <= 85.0f) outPitchMax = pMax;
}

void ReadTurretYawLimits(const void* turretComp, bool& outClampYaw, float& outYawLimitDeg) {
    outClampYaw    = false;
    outYawLimitDeg = 180.0f;
    if (!IsValidUObject(turretComp)) return;
    const auto* tcb = reinterpret_cast<const uint8_t*>(turretComp);
    const bool clamp = ((*(tcb + 0xB4)) & 1u) != 0;
    const float lim  = *reinterpret_cast<const float*>(tcb + 0xB8);
    if (clamp && std::isfinite(lim) && lim > 0.5f && lim < 179.0f) {
        outClampYaw    = true;
        outYawLimitDeg = lim;
    }
}

void ReadTankTurretRates(const void* tank, float& outYawRate, float& outPitchRate) {
    outYawRate   = 18.0f;
    outPitchRate = 10.0f;
    if (!IsValidUObject(tank)) return;
    if (IsReconVehicle(tank)) {
        outYawRate   = 24.0f;
        outPitchRate = 14.0f;
        return;
    }
    if (IsBaseVehicle(tank)) return;
    const auto* tb = reinterpret_cast<const uint8_t*>(tank);
    const float yr = *reinterpret_cast<const float*>(tb + 0x500);
    const float pr = *reinterpret_cast<const float*>(tb + 0x508);
    if (std::isfinite(yr) && yr >= 6.0f && yr <= 60.0f) outYawRate   = yr;
    if (std::isfinite(pr) && pr >= 3.0f && pr <= 40.0f) outPitchRate = pr;
}

void ReadTurretLocalAngles(const void* turretComp, float& outLocalYaw, float& outLocalPitch) {
    outLocalYaw = 0.0f; outLocalPitch = 0.0f;
    if (!IsValidUObject(turretComp)) return;
    const auto* tcb = reinterpret_cast<const uint8_t*>(turretComp);
    outLocalYaw   = *reinterpret_cast<const float*>(tcb + 0xF0);
    outLocalPitch = *reinterpret_cast<const float*>(tcb + 0xF4);
}

uint8_t CanApplyTurretRot(void* turretComp, float probePitch, float probeYaw) {
    if (!IsValidUObject(turretComp)) return 1u;
    void** tvt = *reinterpret_cast<void***>(turretComp);
    auto fnCanApply = reinterpret_cast<FnCanApplyTurretRot>(tvt[0x430 / sizeof(void*)]);
    return fnCanApply ? fnCanApply(turretComp, probePitch, probeYaw) : 1u;
}

void UpdateTurretRotation(void* turretComp, const FTurretUpdate24& upd) {
    if (g_fnTurretUpdate && IsValidUObject(turretComp)) {
        g_fnTurretUpdate(turretComp, &upd);
    }
}

uint8_t StepTurretInterp(void* turretComp, float dt) {
    if (g_fnTurretInterp && IsValidUObject(turretComp)) {
        return g_fnTurretInterp(turretComp, dt);
    }
    return 0u;
}

bool QueryMuzzleState(void* mainCannon, const FVector& tankPos, TankMuzzleState& outMuzzle) {
    outMuzzle = TankMuzzleState{};
    outMuzzle.origin = { tankPos.X, tankPos.Y, tankPos.Z + 185.0f };
    if (!IsValidUObject(mainCannon)) return false;
    void** wvt = *reinterpret_cast<void***>(mainCannon);
    auto fnMuzzle = reinterpret_cast<FnGetMuzzleXform>(wvt[0x648 / sizeof(void*)]);
    if (!fnMuzzle) return false;

    FTransform_UE425 mx{};
    fnMuzzle(mainCannon, &mx);
    if (!IsFiniteVec(mx.Translation) ||
        !std::isfinite(mx.Rotation.X) || !std::isfinite(mx.Rotation.Y) ||
        !std::isfinite(mx.Rotation.Z) || !std::isfinite(mx.Rotation.W)) {
        return false;
    }
    FVector bdir = QuatRotate(mx.Rotation, FVector{ 1.0f, 0.0f, 0.0f });
    const float blen = std::sqrt(bdir.X * bdir.X + bdir.Y * bdir.Y + bdir.Z * bdir.Z);
    if (blen <= 1e-3f || Dist2D(mx.Translation, tankPos) >= 1200.0f) return false;

    bdir.X /= blen; bdir.Y /= blen; bdir.Z /= blen;
    outMuzzle.valid  = true;
    outMuzzle.origin = mx.Translation;
    outMuzzle.dir    = bdir;
    outMuzzle.rot    = mx.Rotation;
    return true;
}

TankWeaponState ReadWeaponState(void* mainCannon) {
    TankWeaponState st{};
    if (!IsValidUObject(mainCannon)) return st;
    const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
    st.curAmmo     = *(wb + 0x278);
    st.isLoaded    = *(wb + 0x279);
    st.isLoading   = (*(wb + 0x27A)) & 1u;
    st.isUnloading = (*(wb + 0x27A)) & 2u;
    st.fireCounter = *(wb + 0x38C);
    return st;
}

bool CanWeaponFire(void* mainCannon) {
    if (!IsValidUObject(mainCannon)) return false;
    void** wvt = *reinterpret_cast<void***>(mainCannon);
    auto fnCanFire = reinterpret_cast<FnBool1>(wvt[0x640 / sizeof(void*)]);
    return fnCanFire && (fnCanFire(mainCannon) != 0);
}

void LoadWeaponAmmo(void* mainCannon, uint8_t ammoId) {
    if (g_fnWeapLoad && IsValidUObject(mainCannon)) g_fnWeapLoad(mainCannon, ammoId);
}

void UnloadWeaponAmmo(void* mainCannon, uint8_t ammoId) {
    if (g_fnWeapUnload && IsValidUObject(mainCannon)) g_fnWeapUnload(mainCannon, ammoId);
}

bool TriggerCannonFireFX(void* mainCannon) {
    if (!g_fnWeapSimFire || !IsValidUObject(mainCannon)) return false;
    const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
    void* weapOwner = *reinterpret_cast<void* const*>(wb + 0xE0);
    if (!IsValidUObject(weapOwner)) return false;
    void* ownerVeh = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(weapOwner) + 0x948);
    if (!IsValidUObject(ownerVeh)) return false;
    void* srcMesh = *reinterpret_cast<void* const*>(wb + 0x250);
    if (!IsValidUObject(srcMesh)) return false;

    // Guard against divide-by-zero / OOB on uninitialized audio pools (single-shot + looping MG mode +0x4C8==2)
    if (*reinterpret_cast<void* const*>(wb + 0x5A8) != nullptr) {
        if (*reinterpret_cast<void* const*>(wb + 0x5B0) == nullptr ||
            *reinterpret_cast<const int32_t*>(wb + 0x5B8) <= 0) {
            return false;
        }
    }
    const uint8_t audioMode = *(wb + 0x4C8);
    const int32_t poolNum   = *reinterpret_cast<const int32_t*>(wb + 0x538);
    void* const   poolPtr   = *reinterpret_cast<void* const*>(wb + 0x530);
    if (audioMode == 2u) {
        const int32_t needSlots = (*reinterpret_cast<void* const*>(wb + 0x4D8) != nullptr) ? 2 : 1;
        if (poolPtr == nullptr || poolNum < needSlots) {
            return false;
        }
    } else if (*reinterpret_cast<void* const*>(wb + 0x4D0) != nullptr ||
               *reinterpret_cast<void* const*>(wb + 0x5D0) != nullptr) {
        if (poolPtr == nullptr || poolNum <= 0) {
            return false;
        }
    }
    if (audioMode != 2u && *reinterpret_cast<void* const*>(wb + 0x4D8) != nullptr) {
        if (*reinterpret_cast<void* const*>(wb + 0x540) == nullptr || *(wb + 0x4C9) == 0) {
            return false;
        }
    }

    // Native 3D/2D audio fix: suppress AShooterBot::IsLocallyControlled so AI-only tanks play
    // 3D exterior distance-attenuated cannon/MG fire while human-occupied tanks play interior audio!
    HLLBotFix::ScopedSuppressBotLocalCtrl guard;
    g_fnWeapSimFire(mainCannon);
    return true;
}

void StopWeaponFireFX(void* weapon) {
    if (!g_fnWeapStopSimFire || !IsValidUObject(weapon)) return;
    auto* wb = reinterpret_cast<uint8_t*>(weapon);
    *(wb + 0x38D) = 0u;
    HLLBotFix::ScopedSuppressBotLocalCtrl guard;
    g_fnWeapStopSimFire(weapon);
}

bool FireWeaponProjectile(void* mainCannon, bool isMountedHowitzer, const FVector& origin, const FVector& dir, bool& outSimFxPlayed) {
    outSimFxPlayed = false;
    FnArmourWeapFire fnFire = isMountedHowitzer ? g_fnWeapHowitzerFire : g_fnWeapFire;
    if (!fnFire || !IsValidUObject(mainCannon)) return false;
    const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
    const uint8_t cntBefore = *(wb + 0x38C);
    fnFire(mainCannon, &origin, &dir);
    if (*(wb + 0x38C) != cntBefore) {
        outSimFxPlayed = TriggerCannonFireFX(mainCannon);
    }
    return true;
}

float ReadBallisticFireInterval(const void* mgWeapon) {
    if (!IsValidUObject(mgWeapon)) return 0.095f;
    const float raw = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(mgWeapon) + 0x450);
    if (std::isfinite(raw) && raw >= 0.04f && raw <= 0.35f) {
        return ClampF(raw, 0.065f, 0.18f);
    }
    return 0.095f;
}

bool FireWeaponBallistic(void* mgWeapon, const FVector& origin, const FVector& dir, bool triggerSimFx, bool& outSimFxPlayed) {
    outSimFxPlayed = false;
    if (!g_fnWeapBallisticFire || !IsValidUObject(mgWeapon)) return false;
    auto* wb = reinterpret_cast<uint8_t*>(mgWeapon);
    // Safe-increment FBallisticShotID (+0x601), skipping 0 so AHLLArmourWeapon_Ballistic::CanFire passes!
    uint8_t shotId = *(wb + 0x601);
    shotId = static_cast<uint8_t>(shotId + 1u);
    if (shotId == 0u) shotId = 1u;
    *(wb + 0x601) = shotId;

    const uint8_t cntBefore = *(wb + 0x38C);
    g_fnWeapBallisticFire(mgWeapon, shotId, &origin, &dir);
    const bool fired = (*(wb + 0x38C) != cntBefore);
    if (fired && triggerSimFx) {
        outSimFxPlayed = TriggerCannonFireFX(mgWeapon);
    }
    return fired;
}

bool ReadHullMgLimits(const void* mgCtrl, HullMgLimits& outLimits) {
    outLimits = HullMgLimits{};
    if (!IsValidUObject(mgCtrl)) return false;
    const auto* cb = reinterpret_cast<const uint8_t*>(mgCtrl);
    const float maxY = *reinterpret_cast<const float*>(cb + 0xE0);
    const float minP = *reinterpret_cast<const float*>(cb + 0xE8);
    const float maxP = *reinterpret_cast<const float*>(cb + 0xEC);
    const float curY = *reinterpret_cast<const float*>(cb + 0xF8);
    const float curP = *reinterpret_cast<const float*>(cb + 0xFC);

    if (std::isfinite(maxY) && maxY >= 5.0f && maxY <= 75.0f)   outLimits.maxYawDeg   = maxY;
    if (std::isfinite(minP) && minP >= -45.0f && minP <= 10.0f) outLimits.minPitchDeg = minP;
    if (std::isfinite(maxP) && maxP >= -5.0f && maxP <= 45.0f && maxP > outLimits.minPitchDeg + 1.0f) {
        outLimits.maxPitchDeg = maxP;
    }
    if (std::isfinite(curY)) outLimits.curYawDeg   = ClampF(curY, -outLimits.maxYawDeg, outLimits.maxYawDeg);
    if (std::isfinite(curP)) outLimits.curPitchDeg = ClampF(curP, outLimits.minPitchDeg, outLimits.maxPitchDeg);
    outLimits.valid = true;
    return true;
}

uint16_t PackHullMgPitchYaw(float yawDeg, float pitchDeg, const HullMgLimits& limits) {
    const float maxY  = std::max(1.0f, limits.maxYawDeg);
    const float spanY = 2.0f * maxY;
    const float normY = ClampF((yawDeg + maxY) / spanY, 0.0f, 1.0f);
    const uint8_t yByte = static_cast<uint8_t>(std::min(255, std::max(0, static_cast<int>(normY * 255.0f + 0.5f))));

    const float spanP = std::max(1.0f, limits.maxPitchDeg - limits.minPitchDeg);
    const float normP = ClampF((pitchDeg - limits.minPitchDeg) / spanP, 0.0f, 1.0f);
    const uint8_t pByte = static_cast<uint8_t>(std::min(255, std::max(0, static_cast<int>(normP * 255.0f + 0.5f))));
    return static_cast<uint16_t>((static_cast<uint16_t>(pByte) << 8) | static_cast<uint16_t>(yByte));
}

void UpdateHullMgRotation(void* driverSeat, void* mgCtrl, float yawDeg, float pitchDeg, const HullMgLimits& limits) {
    if (!IsValidUObject(driverSeat) || !IsValidUObject(mgCtrl)) return;
    const float cYaw = ClampF(yawDeg, -limits.maxYawDeg, limits.maxYawDeg);
    const float cPit = ClampF(pitchDeg, limits.minPitchDeg, limits.maxPitchDeg);
    const uint16_t packed = PackHullMgPitchYaw(cYaw, cPit, limits);
    if (g_fnUpdateHullMgRot) {
        g_fnUpdateHullMgRot(driverSeat, packed);
    }
    auto* cb = reinterpret_cast<uint8_t*>(mgCtrl);
    *reinterpret_cast<float*>(cb + 0x100) = cYaw;
    *reinterpret_cast<float*>(cb + 0x104) = cPit;
}

// ---------------------------------------------------------------------------
// Native 3D/2D Audio Fix (Bug 3)
// ---------------------------------------------------------------------------
void UpdateTankAudioNative(void* tank, void* mainCannon, uint8_t team, bool hasHumanInside, TankAudioState& st,
                           void* coaxMg, void* hullMg) {
    if (!IsValidUObject(tank)) return;
    auto* tb = reinterpret_cast<uint8_t*>(tank);
    const bool wantMute = !hasHumanInside;

    auto syncWeapReloadAudio = [&](void* weap, void*& trackedPtr, void*& savedLoad, void*& savedAlt) {
        if (!IsValidUObject(weap)) return;
        auto* wb = reinterpret_cast<uint8_t*>(weap);
        if (trackedPtr != weap) {
            trackedPtr = weap;
            savedLoad  = *reinterpret_cast<void**>(wb + 0x2A8);
            savedAlt   = *reinterpret_cast<void**>(wb + 0x5D8);
        }
        if (wantMute) {
            if (*reinterpret_cast<void**>(wb + 0x2A8) != nullptr) {
                savedLoad = *reinterpret_cast<void**>(wb + 0x2A8);
                *reinterpret_cast<void**>(wb + 0x2A8) = nullptr;
            }
            if (*reinterpret_cast<void**>(wb + 0x5D8) != nullptr) {
                savedAlt = *reinterpret_cast<void**>(wb + 0x5D8);
                *reinterpret_cast<void**>(wb + 0x5D8) = nullptr;
            }
            void* reloadAc = *reinterpret_cast<void**>(wb + 0x5C0);
            if (IsValidUObject(reloadAc) && g_fnAudioSetVol) {
                const float rv = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(reloadAc) + 0x230);
                if (rv > 0.02f) g_fnAudioSetVol(reloadAc, 0.0f);
            }
        } else {
            if (savedLoad && *reinterpret_cast<void**>(wb + 0x2A8) == nullptr) {
                *reinterpret_cast<void**>(wb + 0x2A8) = savedLoad;
            }
            if (savedAlt && *reinterpret_cast<void**>(wb + 0x5D8) == nullptr) {
                *reinterpret_cast<void**>(wb + 0x5D8) = savedAlt;
            }
            void* reloadAc = *reinterpret_cast<void**>(wb + 0x5C0);
            if (IsValidUObject(reloadAc) && g_fnAudioSetVol) {
                const float rv = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(reloadAc) + 0x230);
                if (rv < 0.98f) g_fnAudioSetVol(reloadAc, 1.0f);
            }
        }
    };

    // 1. Suppress occupant-only reload sounds (+0x2A8/+0x5D8/+0x5C0) on cannon, Coax MG & Hull MG when !hasHumanInside
    syncWeapReloadAudio(mainCannon, st.audioCannonPtr, st.savedLoadSound, st.savedAltLoadSound);
    syncWeapReloadAudio(coaxMg,     st.audioCoaxPtr,   st.savedCoaxLoadSnd, st.savedCoaxAltSnd);
    syncWeapReloadAudio(hullMg,     st.audioHullMgPtr, st.savedHullLoadSnd, st.savedHullAltSnd);

    // 2. Check YawAudio & PitchAudio: ABaseTank (+0x4D0/+0x4C8), ABaseReconVehicle (+0x538/+0x530)
    const bool isRecon = IsReconVehicle(tank);
    const uintptr_t turretAudioOffs[2] = {
        isRecon ? uintptr_t(0x538) : uintptr_t(0x4D0),
        isRecon ? uintptr_t(0x530) : uintptr_t(0x4C8)
    };
    if (wantMute) {
        for (uintptr_t off : turretAudioOffs) {
            void* ac = *reinterpret_cast<void**>(tb + off);
            if (!IsValidUObject(ac)) continue;
            const auto* acb = reinterpret_cast<const uint8_t*>(ac);
            const uint8_t flags210 = *(acb + 0x210);
            const bool isUiOrNonSpatial = ((flags210 & 0x40u) != 0) || ((flags210 & 0x08u) == 0);
            if (isUiOrNonSpatial && g_fnAudioSetVol) {
                const float curVol = *reinterpret_cast<const float*>(acb + 0x230);
                if (curVol > 0.02f) g_fnAudioSetVol(ac, 0.0f);
                st.yawPitchMuted = true;
            }
        }
    } else if (st.yawPitchMuted) {
        for (uintptr_t off : turretAudioOffs) {
            void* ac = *reinterpret_cast<void**>(tb + off);
            if (!IsValidUObject(ac) || !g_fnAudioSetVol) continue;
            const float curVol = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ac) + 0x230);
            if (curVol < 0.98f) g_fnAudioSetVol(ac, 1.0f);
        }
        st.yawPitchMuted = false;
    }

    // 3. One-time-per-tank (and on humanIn state change) audio audit log for Bug 3 QA verification.
    if (st.auditLogged && st.lastAuditHumanIn != hasHumanInside) {
        st.auditLogged    = false;
        st.auditTicksLeft = 12;
    }
    if (!st.auditLogged) {
        const bool engineStarted = isRecon
            ? (((*reinterpret_cast<const uint32_t*>(tb + 0x2FC)) & 1u) != 0)
            : (((*reinterpret_cast<const uint32_t*>(tb + 0x430)) & 1u) != 0);
        st.auditTicksLeft--;
        if ((st.auditTicksLeft <= 0 && engineStarted) || st.auditTicksLeft <= -90) {
            st.auditLogged      = true;
            st.lastAuditHumanIn = hasHumanInside;
            if (g_log) {
                const float intVol = ReadAudioCompVol(tb, isRecon ? 0x3D8 : 0x400);
                const float extVol = ReadAudioCompVol(tb, isRecon ? 0x3D0 : 0x3F8);
                const float trkVol = isRecon ? -1.0f : ReadAudioCompVol(tb, 0x410);
                const float yawVol = ReadAudioCompVol(tb, isRecon ? 0x538 : 0x4D0);
                g_log("HLLTank audioAudit: team=%u humanIn=%d intVol=%.2f extVol=%.2f trkVol=%.2f yawVol=%.2f",
                      static_cast<unsigned>(team), hasHumanInside ? 1 : 0,
                      intVol, extVol, trkVol, yawVol);
            }
        }
    }
}

} // namespace HLLTank
