// =============================================================================
// HLLTank Platform Adapter Implementation
//
// Preserves all 20 verified HLL-Win64-Shipping.exe (76,779,008 bytes) RVAs and
// 16-byte entry signatures, plus native ScopedSuppressBotLocalCtrl audio fix.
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
// Verified RVAs in HLL-Win64-Shipping.exe (UE 4.25 Shipping, 76,779,008 bytes)
// ---------------------------------------------------------------------------
constexpr uintptr_t kRva_ABaseTank_StaticClass      = 0x00E98AD0;
constexpr uintptr_t kRva_ArmourWeapProj_StaticClass = 0x00EC2300;
constexpr uintptr_t kRva_BotStaticClass             = 0x00F4F830;
constexpr uintptr_t kRva_CharStaticClass            = 0x00F51CF0;
constexpr uintptr_t kRva_PSStaticClass              = 0x00F746B0;
constexpr uintptr_t kRva_ServerUpdateState_Impl     = 0x006A9840; // UTankMovementComponent::ServerUpdateState_Impl
constexpr uintptr_t kRva_GetForwardSpeed            = 0x006A0940; // UWheeledVehicleMovementComponent::GetForwardSpeed
constexpr uintptr_t kRva_GetEngineRotSpeed          = 0x006A0890; // UWheeledVehicleMovementComponent::GetEngineRotationSpeed
constexpr uintptr_t kRva_Turret2_UpdateRotation     = 0x00A55420; // UTurretControllerComponent2::UpdateTurretRotation
constexpr uintptr_t kRva_Turret2_InterpTurret       = 0x00A56560; // UTurretControllerComponent2::InterpTurret
constexpr uintptr_t kRva_ArmourWeap_Load            = 0x00DD8560; // AHLLArmourWeapon::Server_LoadWeapon_Impl
constexpr uintptr_t kRva_ArmourWeap_Unload          = 0x00DD85F0; // AHLLArmourWeapon::Server_UnloadWeapon_Impl
constexpr uintptr_t kRva_ArmourWeap_SimFire         = 0x00DD8660; // AHLLArmourWeapon::SimulateWeaponFire
constexpr uintptr_t kRva_ArmourWeap_Fire            = 0x00DDF7E0; // AHLLArmourWeapon_Projectile::Server_FireWeapon_Impl
constexpr uintptr_t kRva_ABaseTank_OnRepEngine      = 0x00DE9580; // ABaseTank::OnRep_EngineStarted
constexpr uintptr_t kRva_ABaseTank_OnRepSeat        = 0x00DE95D0; // ABaseTank::OnRep_Seat
constexpr uintptr_t kRva_AHLLSeat_EnterSeat         = 0x00C27E10; // AHLLSeat::EnterSeat
constexpr uintptr_t kRva_LineTrace                  = 0x024096B0; // UWorld::LineTraceSingleByChannel
constexpr uintptr_t kRva_DefaultRespParam           = 0x0472C160;
constexpr uintptr_t kRva_K2_SetActorLocation        = 0x02303350;
constexpr uintptr_t kRva_AActor_GetActorBounds      = 0x022F8D90; // AActor::GetActorBounds
constexpr uintptr_t kRva_AShooterProj_StaticClass   = 0x00F774E0; // AShooterProjectile::StaticClass
constexpr uintptr_t kRva_ProjMoveComp_StaticClass   = 0x02AE9140; // UProjectileMovementComponent::StaticClass
constexpr uintptr_t kRva_USkelMeshComp_StaticClass  = 0x02AF97A0; // USkeletalMeshComponent::StaticClass
constexpr uintptr_t kRva_AudioSetVolume             = 0x0243ABE0; // UAudioComponent::SetVolumeMultiplier
constexpr uintptr_t kRva_AudioSetUISound            = 0x0243A560; // UAudioComponent::SetUISound
constexpr uintptr_t kRva_GUObjectArray              = 0x0460F740;
constexpr uintptr_t kRva_GUObjectCount              = 0x0460F754;
constexpr uintptr_t kRva_bNamePoolInitialized       = 0x045E3730;
constexpr uintptr_t kRva_NamePoolData               = 0x045E3740;

// Exact 16-byte entry signatures
constexpr uint8_t kSig_ABaseTankStaticClass[]  = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x1F, 0x15, 0x63 };
constexpr uint8_t kSig_ArmourWeapProjClass[]   = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x0F, 0xB1, 0x60 };
constexpr uint8_t kSig_ServerUpdateState[]     = { 0x8B, 0x91, 0xE8, 0x02, 0x00, 0x00, 0x45, 0x33, 0xC0, 0x0F, 0xB6, 0x44, 0x24, 0x38, 0x83, 0xE2 };
constexpr uint8_t kSig_GetForwardSpeed[]       = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x83, 0xB9, 0xF8, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x57 };
constexpr uint8_t kSig_GetEngineRotSpeed[]     = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x81, 0x00, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xD9 };
constexpr uint8_t kSig_Turret2UpdateRot[]      = { 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x01 };
constexpr uint8_t kSig_Turret2Interp[]         = { 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x0F };
constexpr uint8_t kSig_ArmourWeapLoad[]        = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_ArmourWeapUnload[]      = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_ArmourWeapSimFire[]     = { 0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0x88, 0x48, 0x81, 0xEC, 0x78, 0x01, 0x00, 0x00, 0x48 };
constexpr uint8_t kSig_ArmourWeapFire[]        = { 0x40, 0x55, 0x53, 0x56, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0x28, 0xFF, 0xFF, 0xFF, 0x48, 0x81 };
constexpr uint8_t kSig_ABaseTankOnRepEngine[]  = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0x30, 0x04, 0x00, 0x00, 0x48, 0x8B, 0xD9, 0xA8 };
constexpr uint8_t kSig_ABaseTankOnRepSeat[]    = { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x89, 0x70, 0x04, 0x00, 0x00 };
constexpr uint8_t kSig_SeatEnterSeat[]         = { 0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48 };
constexpr uint8_t kSig_AudioSetVolume[]        = { 0x40, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0xF6, 0x81, 0x8A, 0x00, 0x00, 0x00, 0x01 };
constexpr uint8_t kSig_AudioSetUISound[]       = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x44, 0x0F, 0xB6 };
constexpr uint8_t kSig_AActorGetActorBounds[]  = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x01, 0x80, 0xF2, 0x01 };
constexpr uint8_t kSig_AShooterProjClass[]     = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xDF, 0x58, 0x56 };
constexpr uint8_t kSig_ProjMoveCompClass[]     = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x17, 0x55, 0xC7 };
constexpr uint8_t kSig_USkelMeshCompClass[]    = { 0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xBF, 0x63, 0xC6 };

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
using FnArmourWeapLoad    = void(*)(void* weap, uint8_t ammoId);
using FnArmourWeapFire    = void(*)(void* weap, const FVector* origin, const FVector* dir);
using FnGetMuzzleXform    = FTransform_UE425*(*)(void* weap, FTransform_UE425* outXform);
using FnLineTrace         = bool(*)(void* world, FHitResult_UE425* outHit, const FVector* start, const FVector* end,
                                    uint8_t channel, const FCollisionQueryParams_UE425* params, const void* respParams);
using FnK2SetActorLoc     = bool(*)(void* actor, const FVector* newLoc, bool bSweep, FHitResult_UE425* outHit, bool bTeleport);
using FnGetActorBounds    = void(*)(const void* actor, bool bOnlyColliding, FVector* outOrigin, FVector* outBoxExtent, bool bIncludeFromChildActors);
using FnAudioSetVolume    = void(*)(void* audioComp, float newVolume);
using FnAudioSetUISound   = void(*)(void* audioComp, bool bInUISound);

struct VelocitySample {
    FVector lastPos{};
    FVector vel{};
    float   lastTime = -1.0f;
};

uintptr_t           g_base               = 0;
void              (*g_log)(const char*, ...) = nullptr;
bool                g_ready              = false;
uint32_t            g_rngState           = 0x51A7F9B3u;
float               g_lastEnterFailLog   = -10.0f;

FnStaticClass       g_fnTankClass        = nullptr;
FnStaticClass       g_fnWeapProjClass    = nullptr;
FnStaticClass       g_fnBotClass         = nullptr;
FnStaticClass       g_fnCharClass        = nullptr;
FnStaticClass       g_fnPSClass          = nullptr;
FnServerUpdateState g_fnServerUpdate     = nullptr;
FnFloat1            g_fnGetFwdSpeed      = nullptr;
FnFloat1            g_fnGetEngineRpm     = nullptr;
FnTurretUpdateRot   g_fnTurretUpdate     = nullptr;
FnTurretInterp      g_fnTurretInterp     = nullptr;
FnArmourWeapLoad    g_fnWeapLoad         = nullptr;
FnArmourWeapLoad    g_fnWeapUnload       = nullptr;
FnVoid1             g_fnWeapSimFire      = nullptr;
FnArmourWeapFire    g_fnWeapFire         = nullptr;
FnVoid1             g_fnOnRepEngine      = nullptr;
FnVoid1             g_fnOnRepSeat        = nullptr;
FnEnterSeat         g_fnEnterSeat        = nullptr;
FnLineTrace         g_fnLineTrace        = nullptr;
const void*         g_defaultRespParam   = nullptr;
FnK2SetActorLoc     g_fnSetActorLoc      = nullptr;
FnGetActorBounds    g_fnGetActorBounds   = nullptr;
FnStaticClass       g_fnShooterProjClass = nullptr;
FnStaticClass       g_fnProjMoveCompClass= nullptr;
FnStaticClass       g_fnSkelMeshClass    = nullptr;
FnAudioSetVolume    g_fnAudioSetVol      = nullptr;
FnAudioSetUISound   g_fnAudioSetUI       = nullptr;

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
bool PlatformInit(uintptr_t gameBase, void (*logFn)(const char*, ...)) {
    g_base  = gameBase;
    g_log   = logFn;
    g_ready = false;

    if (!CheckSig(kRva_ABaseTank_StaticClass,      kSig_ABaseTankStaticClass, sizeof(kSig_ABaseTankStaticClass)) ||
        !CheckSig(kRva_ArmourWeapProj_StaticClass, kSig_ArmourWeapProjClass,  sizeof(kSig_ArmourWeapProjClass))  ||
        !CheckSig(kRva_ServerUpdateState_Impl,     kSig_ServerUpdateState,    sizeof(kSig_ServerUpdateState))    ||
        !CheckSig(kRva_GetForwardSpeed,            kSig_GetForwardSpeed,      sizeof(kSig_GetForwardSpeed))      ||
        !CheckSig(kRva_GetEngineRotSpeed,          kSig_GetEngineRotSpeed,    sizeof(kSig_GetEngineRotSpeed))    ||
        !CheckSig(kRva_Turret2_UpdateRotation,     kSig_Turret2UpdateRot,     sizeof(kSig_Turret2UpdateRot))     ||
        !CheckSig(kRva_Turret2_InterpTurret,       kSig_Turret2Interp,        sizeof(kSig_Turret2Interp))        ||
        !CheckSig(kRva_ArmourWeap_Load,            kSig_ArmourWeapLoad,       sizeof(kSig_ArmourWeapLoad))       ||
        !CheckSig(kRva_ArmourWeap_Unload,          kSig_ArmourWeapUnload,     sizeof(kSig_ArmourWeapUnload))     ||
        !CheckSig(kRva_ArmourWeap_SimFire,         kSig_ArmourWeapSimFire,    sizeof(kSig_ArmourWeapSimFire))    ||
        !CheckSig(kRva_ArmourWeap_Fire,            kSig_ArmourWeapFire,       sizeof(kSig_ArmourWeapFire))       ||
        !CheckSig(kRva_ABaseTank_OnRepEngine,      kSig_ABaseTankOnRepEngine, sizeof(kSig_ABaseTankOnRepEngine)) ||
        !CheckSig(kRva_ABaseTank_OnRepSeat,        kSig_ABaseTankOnRepSeat,   sizeof(kSig_ABaseTankOnRepSeat))   ||
        !CheckSig(kRva_AHLLSeat_EnterSeat,         kSig_SeatEnterSeat,        sizeof(kSig_SeatEnterSeat))        ||
        !CheckSig(kRva_AudioSetVolume,             kSig_AudioSetVolume,       sizeof(kSig_AudioSetVolume))       ||
        !CheckSig(kRva_AudioSetUISound,            kSig_AudioSetUISound,      sizeof(kSig_AudioSetUISound))      ||
        !CheckSig(kRva_AActor_GetActorBounds,      kSig_AActorGetActorBounds, sizeof(kSig_AActorGetActorBounds)) ||
        !CheckSig(kRva_AShooterProj_StaticClass,   kSig_AShooterProjClass,    sizeof(kSig_AShooterProjClass))    ||
        !CheckSig(kRva_ProjMoveComp_StaticClass,   kSig_ProjMoveCompClass,    sizeof(kSig_ProjMoveCompClass))    ||
        !CheckSig(kRva_USkelMeshComp_StaticClass,  kSig_USkelMeshCompClass,   sizeof(kSig_USkelMeshCompClass))) {
        if (g_log) g_log("HLLTank: ERROR signature mismatch.");
        return false;
    }

    g_fnTankClass         = reinterpret_cast<FnStaticClass>(g_base + kRva_ABaseTank_StaticClass);
    g_fnWeapProjClass     = reinterpret_cast<FnStaticClass>(g_base + kRva_ArmourWeapProj_StaticClass);
    g_fnBotClass          = reinterpret_cast<FnStaticClass>(g_base + kRva_BotStaticClass);
    g_fnCharClass         = reinterpret_cast<FnStaticClass>(g_base + kRva_CharStaticClass);
    g_fnPSClass           = reinterpret_cast<FnStaticClass>(g_base + kRva_PSStaticClass);
    g_fnServerUpdate      = reinterpret_cast<FnServerUpdateState>(g_base + kRva_ServerUpdateState_Impl);
    g_fnGetFwdSpeed       = reinterpret_cast<FnFloat1>(g_base + kRva_GetForwardSpeed);
    g_fnGetEngineRpm      = reinterpret_cast<FnFloat1>(g_base + kRva_GetEngineRotSpeed);
    g_fnTurretUpdate      = reinterpret_cast<FnTurretUpdateRot>(g_base + kRva_Turret2_UpdateRotation);
    g_fnTurretInterp      = reinterpret_cast<FnTurretInterp>(g_base + kRva_Turret2_InterpTurret);
    g_fnWeapLoad          = reinterpret_cast<FnArmourWeapLoad>(g_base + kRva_ArmourWeap_Load);
    g_fnWeapUnload        = reinterpret_cast<FnArmourWeapLoad>(g_base + kRva_ArmourWeap_Unload);
    g_fnWeapSimFire       = reinterpret_cast<FnVoid1>(g_base + kRva_ArmourWeap_SimFire);
    g_fnWeapFire          = reinterpret_cast<FnArmourWeapFire>(g_base + kRva_ArmourWeap_Fire);
    g_fnOnRepEngine       = reinterpret_cast<FnVoid1>(g_base + kRva_ABaseTank_OnRepEngine);
    g_fnOnRepSeat         = reinterpret_cast<FnVoid1>(g_base + kRva_ABaseTank_OnRepSeat);
    g_fnEnterSeat         = reinterpret_cast<FnEnterSeat>(g_base + kRva_AHLLSeat_EnterSeat);
    g_fnLineTrace         = reinterpret_cast<FnLineTrace>(g_base + kRva_LineTrace);
    g_defaultRespParam    = reinterpret_cast<const void*>(g_base + kRva_DefaultRespParam);
    g_fnSetActorLoc       = reinterpret_cast<FnK2SetActorLoc>(g_base + kRva_K2_SetActorLocation);
    g_fnGetActorBounds    = reinterpret_cast<FnGetActorBounds>(g_base + kRva_AActor_GetActorBounds);
    g_fnShooterProjClass  = reinterpret_cast<FnStaticClass>(g_base + kRva_AShooterProj_StaticClass);
    g_fnProjMoveCompClass = reinterpret_cast<FnStaticClass>(g_base + kRva_ProjMoveComp_StaticClass);
    g_fnSkelMeshClass     = reinterpret_cast<FnStaticClass>(g_base + kRva_USkelMeshComp_StaticClass);
    g_fnAudioSetVol       = reinterpret_cast<FnAudioSetVolume>(g_base + kRva_AudioSetVolume);
    g_fnAudioSetUI        = reinterpret_cast<FnAudioSetUISound>(g_base + kRva_AudioSetUISound);

    g_ready = true;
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
    if (!obj || !g_base) return false;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(obj);
    if (addr < 0x10000ULL || (addr & 7ULL) != 0) return false;
    const auto* b = reinterpret_cast<const uint8_t*>(obj);
    const uint32_t flags = *reinterpret_cast<const uint32_t*>(b + 0x08);
    if ((flags & 0x04000000u) != 0) return false; // RF_BeginDestroyed
    const int32_t idx = *reinterpret_cast<const int32_t*>(b + 0x0C);
    const int32_t maxIdx = *reinterpret_cast<const int32_t*>(g_base + kRva_GUObjectCount);
    if (idx < 0 || idx >= maxIdx) return false;
    auto** chunks = *reinterpret_cast<uint8_t***>(g_base + kRva_GUObjectArray);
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
    if (!outBuf || bufSize < 4 || !g_base) return false;
    outBuf[0] = '\0';
    if (*reinterpret_cast<const uint8_t*>(g_base + kRva_bNamePoolInitialized) == 0) return false;
    const uint32_t blockIdx = cmpIdx >> 16;
    const uint32_t byteOff  = (cmpIdx & 0xFFFFu) * 2u;
    const auto* pool = reinterpret_cast<const uint8_t*>(g_base + kRva_NamePoolData);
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

bool TeleportActor(void* actor, const FVector& newLoc) {
    if (!IsValidUObject(actor) || !g_fnSetActorLoc) return false;
    FHitResult_UE425 sweepHit{};
    return g_fnSetActorLoc(actor, &newLoc, false, &sweepHit, true);
}

// ---------------------------------------------------------------------------
// World / Tank Queries
// ---------------------------------------------------------------------------
void ScanWorldTanks(void* world, std::vector<void*>& outTankPtrs) {
    outTankPtrs.clear();
    void* tankClass = g_fnTankClass ? g_fnTankClass() : nullptr;
    if (!IsValidUObject(world) || !tankClass) return;

    // P1-3: Walk UWorld::Levels (+0x148) / PersistentLevel (+0x30) -> ULevel::Actors (+0x98)
    // instead of scanning all 400k+ entries in GUObjectArray (~20ms -> <0.05ms!).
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
            if (!IsA(act, tankClass)) continue;
            if (std::find(outTankPtrs.begin(), outTankPtrs.end(), act) == outTankPtrs.end()) {
                outTankPtrs.push_back(act);
            }
        }
    }
}

bool ReadTankHealth(const void* tank, uint32_t& outHullHp, uint32_t& outTotalHp) {
    outHullHp = 100; outTotalHp = 400;
    if (!IsValidUObject(tank)) return false;
    void* ah = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x520);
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

void BuildLiveTankSnapshot(const std::vector<void*>& tankPtrs, float now, std::vector<CachedTank>& outLive) {
    outLive.clear();
    void* tankCls = g_fnTankClass ? g_fnTankClass() : nullptr;
    if (!tankCls) return;
    outLive.reserve(tankPtrs.size());

    for (void* tk : tankPtrs) {
        if (!IsValidUObject(tk) || !IsA(tk, tankCls)) continue;
        FVector pos{}; FQuat quat{};
        if (!GetActorLocationAndQuat(tk, pos, quat)) continue;
        const uint8_t team = *(reinterpret_cast<const uint8_t*>(tk) + 0x570);

        // Update smoothed 3D velocity (clamped <= 1000 cm/s, discontinuity guard > 1800 cm/s)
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
        outLive.push_back({ tk, team, pos, quat, vel, hullHp, totalHp, alive });
    }

    // Prune destroyed tanks from velocity tracker
    for (auto it = g_velMap.begin(); it != g_velMap.end(); ) {
        bool found = false;
        for (const auto& lt : outLive) {
            if (lt.actor == it->first) { found = true; break; }
        }
        if (!found) it = g_velMap.erase(it);
        else ++it;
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
        // 1. Hull armor collision box (+0x328, excludes protruding gun barrel)
        void* bodyComp = *reinterpret_cast<void* const*>(tb + 0x328);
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
    outInfo.tm         = *reinterpret_cast<void**>(tb + 0x288);
    outInfo.driverSeat = *reinterpret_cast<void**>(tb + 0x468);
    outInfo.gunnerSeat = *reinterpret_cast<void**>(tb + 0x470);
    outInfo.cmdrSeat   = *reinterpret_cast<void**>(tb + 0x478);
    outInfo.turretComp = *reinterpret_cast<void**>(tb + 0x4C0);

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

    // Resolve main cannon (AHLLArmourWeapon_Projectile) on GunnerSeat->OwnedWeapons (+0x990)
    void* weapProjCls = g_fnWeapProjClass ? g_fnWeapProjClass() : nullptr;
    if (IsValidUObject(outInfo.gunnerSeat) && weapProjCls) {
        const auto& weaps = *reinterpret_cast<const TArrayRaw<void*>*>(
            reinterpret_cast<const uint8_t*>(outInfo.gunnerSeat) + 0x990);
        if (weaps.Data && weaps.Num > 0 && weaps.Num <= 16) {
            for (int32_t i = 0; i < weaps.Num; ++i) {
                if (IsValidUObject(weaps.Data[i]) && IsA(weaps.Data[i], weapProjCls)) {
                    outInfo.mainCannon = weaps.Data[i];
                    break;
                }
            }
        }
    }
    return true;
}

bool HasAnyLivingOccupant(const void* tank) {
    if (!IsValidUObject(tank)) return false;
    const auto* tb = reinterpret_cast<const uint8_t*>(tank);
    for (uintptr_t off : { uintptr_t(0x468), uintptr_t(0x470), uintptr_t(0x478) }) {
        void* s = *reinterpret_cast<void* const*>(tb + off);
        if (!IsValidUObject(s)) continue;
        void* occ = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(s) + 0x7B8);
        if (IsValidUObject(occ) && (*(reinterpret_cast<const uint8_t*>(occ) + 0xAB4) == 2)) return true;
    }
    return false;
}

bool HasAnyUnseatedTankSlot(const std::vector<CachedTank>& liveTanks) {
    for (const auto& lt : liveTanks) {
        if (!lt.alive || !IsValidUObject(lt.actor)) continue;
        const auto* tb = reinterpret_cast<const uint8_t*>(lt.actor);
        for (uintptr_t off : { uintptr_t(0x468), uintptr_t(0x470) }) { // driver & gunner seats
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
                            bool (*isEvictedFn)(const void*)) {
    if (!g_fnEnterSeat || liveTanks.empty() || !gameState) return;
    void* psCls  = g_fnPSClass  ? g_fnPSClass()  : nullptr;
    void* botCls = g_fnBotClass ? g_fnBotClass() : nullptr;
    if (!psCls || !botCls) return;

    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
    if (!pa.Data || pa.Num <= 0 || pa.Num > 512) return;

    for (int32_t i = 0; i < pa.Num; ++i) {
        void* ps = pa.Data[i];
        if (!IsValidUObject(ps) || !IsA(ps, psCls)) continue;
        const auto* psb = reinterpret_cast<const uint8_t*>(ps);
        if ((*(psb + 0x22A) & 0x08u) == 0) continue; // bots only
        const uint8_t role = *(psb + 0x4B5);
        if (role != 11 && role != 12) continue; // Crewman(11)=Driver, TankCommander(12)=Gunner
        const uint8_t team = *(psb + 0x4B4);
        void* pawn = *reinterpret_cast<void* const*>(psb + 0x280);
        if (!IsValidUObject(pawn) || !IsA(pawn, botCls)) continue;
        if (isEvictedFn && isEvictedFn(pawn)) continue;
        const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2) continue;
        if (*reinterpret_cast<void* const*>(pb + 0x1058) != nullptr) continue; // already seated
        FVector bpos{}; FQuat bq{};
        if (!GetActorLocationAndQuat(pawn, bpos, bq)) continue;

        void* bestSeat = nullptr;
        float bestD = 1500.0f;
        for (const auto& lt : liveTanks) {
            if (lt.team != team || !lt.alive) continue;
            const float d = Dist2D(bpos, lt.pos);
            if (d >= bestD) continue;
            auto* tb = reinterpret_cast<uint8_t*>(lt.actor);
            void* candSeat = *reinterpret_cast<void**>(tb + ((role == 11) ? 0x468 : 0x470));
            if (!IsValidUObject(candSeat)) continue;
            if (*reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(candSeat) + 0x7B8) != nullptr) continue;
            bestSeat = candSeat;
            bestD = d;
        }
        if (bestSeat) {
            auto* sb = reinterpret_cast<uint8_t*>(bestSeat);
            *(sb + 0x7A1) = 0;     // clear officer gate
            *(sb + 0x7E1) |= 0x20; // allow warmup entry
            const uint8_t okEnter = g_fnEnterSeat(bestSeat, pawn);
            if (okEnter) {
                if (g_log) {
                    g_log("HLLTank: Native EnterSeat SUCCEEDED (role=%u team=%u seat=0x%p bot=0x%p)",
                          role, team, bestSeat, pawn);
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
    if (!pa.Data || pa.Num <= 0 || pa.Num > 512) return;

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

void CollectEnemyInfantryNear(void* gameState, uint8_t team, const FVector& origin,
                              float minDistCm, float maxDistCm,
                              std::vector<std::pair<void*, FVector>>& outEnemies) {
    outEnemies.clear();
    if (!gameState || (team != 1 && team != 2)) return;
    void* psCls   = g_fnPSClass   ? g_fnPSClass()   : nullptr;
    void* charCls = g_fnCharClass ? g_fnCharClass() : nullptr;
    if (!psCls || !charCls) return;
    const auto* gs = reinterpret_cast<const uint8_t*>(gameState);
    const auto& pa = *reinterpret_cast<const TArrayRaw<void*>*>(gs + 0x238);
    if (!pa.Data || pa.Num <= 0 || pa.Num > 512) return;

    const float minSq = minDistCm * minDistCm;
    const float maxSq = maxDistCm * maxDistCm;
    for (int32_t i = 0; i < pa.Num; ++i) {
        void* ps = pa.Data[i];
        if (!IsValidUObject(ps) || !IsA(ps, psCls)) continue;
        const uint8_t t = *(reinterpret_cast<const uint8_t*>(ps) + 0x4B4);
        if (t == team || (t != 1 && t != 2)) continue;
        void* pawn = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(ps) + 0x280);
        if (!IsValidUObject(pawn) || !IsA(pawn, charCls)) continue;
        const auto* pb = reinterpret_cast<const uint8_t*>(pawn);
        if (*(pb + 0xAB4) != 2 || *reinterpret_cast<void* const*>(pb + 0x1058) != nullptr) continue;
        if ((*(pb + 0x59) & 0x80u) == 0) continue; // invincible
        FVector ep{}; FQuat eq{};
        if (!GetActorLocationAndQuat(pawn, ep, eq)) continue;
        const float dx = ep.X - origin.X, dy = ep.Y - origin.Y;
        const float d2 = dx * dx + dy * dy;
        if (d2 >= minSq && d2 <= maxSq) {
            outEnemies.push_back({ pawn, ep });
        }
    }
}

// ---------------------------------------------------------------------------
// Weapon / Ballistics / Mesh / Inactivity
// ---------------------------------------------------------------------------
bool ReadShellBallistics(void* weapon, uint8_t ammoId, float defaultSpeedCm,
                         float& outSpeedCm, float& outGravScale,
                         char* outClassName, size_t nameCap) {
    outSpeedCm   = defaultSpeedCm;
    outGravScale = 1.0f;
    if (outClassName && nameCap > 0) outClassName[0] = '\0';
    if (!IsValidUObject(weapon)) return false;

    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    const auto& projs = *reinterpret_cast<const TArrayRaw<void*>*>(wb + 0x5F8);
    if (!projs.Data || projs.Num <= 0 || projs.Num > 16 || ammoId >= static_cast<uint8_t>(projs.Num)) return false;

    void* projClass = projs.Data[ammoId];
    if (!IsValidUObject(projClass)) return false;
    if (outClassName && nameCap > 0) ReadUObjectName(projClass, outClassName, nameCap);

    void* shooterProjCls = g_fnShooterProjClass ? g_fnShooterProjClass() : nullptr;
    void* projMoveCls    = g_fnProjMoveCompClass ? g_fnProjMoveCompClass() : nullptr;
    if (!shooterProjCls || !projMoveCls) return false;
    if (!IsClassChildOf(projClass, shooterProjCls)) return false;

    void* cdo = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(projClass) + 0x118);
    if (!IsValidUObject(cdo)) return false;

    void* moveComp = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(cdo) + 0x250);
    if (!IsValidUObject(moveComp) || !IsA(moveComp, projMoveCls)) return false;

    const auto* mcb = reinterpret_cast<const uint8_t*>(moveComp);
    const float initSpd   = *reinterpret_cast<const float*>(mcb + 0xF0);
    const float gravScale = *reinterpret_cast<const float*>(mcb + 0x10C);

    bool ok = false;
    if (std::isfinite(initSpd) && initSpd >= 3000.0f && initSpd <= 300000.0f) {
        outSpeedCm = initSpd;
        ok = true;
    }
    if (std::isfinite(gravScale) && gravScale >= 0.0f && gravScale <= 10.0f) {
        outGravScale = gravScale;
    }
    return ok;
}

void ResolveWeaponAmmoIds(void* weapon, TankShellProfile& prof) {
    if (prof.ammoResolved || !weapon) return;
    prof.ammoResolved = true;
    prof.apAmmoId = 0;
    prof.heAmmoId = 1;
    const auto* wb = reinterpret_cast<const uint8_t*>(weapon);
    const auto& projs = *reinterpret_cast<const TArrayRaw<void*>*>(wb + 0x5F8);
    if (!projs.Data || projs.Num <= 0 || projs.Num > 8) return;

    int foundAp = -1, foundHe = -1, firstNonHe = -1;
    char nm[128];
    for (int32_t i = 0; i < projs.Num; ++i) {
        if (!IsValidUObject(projs.Data[i])) continue;
        if (!ReadUObjectName(projs.Data[i], nm, sizeof(nm))) continue;
        if (StrContainsCI(nm, "smoke")) continue;
        if (IsHeShellName(nm)) { foundHe = i; break; }
    }
    for (int32_t i = 0; i < projs.Num; ++i) {
        if (i == foundHe || !IsValidUObject(projs.Data[i])) continue;
        if (!ReadUObjectName(projs.Data[i], nm, sizeof(nm))) continue;
        if (StrContainsCI(nm, "smoke")) continue;
        if (firstNonHe < 0) firstNonHe = i;
        if (IsApShellName(nm)) { foundAp = i; break; }
    }
    if (foundAp < 0 && firstNonHe >= 0) foundAp = firstNonHe;
    if (foundAp >= 0) prof.apAmmoId = static_cast<uint8_t>(foundAp);
    if (foundHe >= 0) prof.heAmmoId = static_cast<uint8_t>(foundHe);
    else if (projs.Num == 1) prof.heAmmoId = 0;
    else if (prof.heAmmoId >= static_cast<uint8_t>(projs.Num)) prof.heAmmoId = static_cast<uint8_t>(projs.Num - 1);
}

void EnsureShellProfileResolved(void* tank, void* mainCannon, uint8_t team, TankShellProfile& prof) {
    if (!IsValidUObject(mainCannon)) return;
    ResolveWeaponAmmoIds(mainCannon, prof);
    TopUpAiTankAmmo(mainCannon);
    if (prof.ballisticsResolved) return;
    prof.ballisticsResolved = true;

    char vehName[96] = {};
    void* tankClsObj = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x10);
    if (IsValidUObject(tankClsObj)) ReadUObjectName(tankClsObj, vehName, sizeof(vehName));
    char apName[64] = {}, heName[64] = {};
    const bool apOk = ReadShellBallistics(mainCannon, prof.apAmmoId, 82000.0f, prof.apSpeedCm, prof.apGravScale, apName, sizeof(apName));
    const bool heOk = ReadShellBallistics(mainCannon, prof.heAmmoId, 52000.0f, prof.heSpeedCm, prof.heGravScale, heName, sizeof(heName));
    if (g_log) {
        g_log("HLLTank ballistics: team=%u veh=%s AP(id=%u ok=%d %s spd=%.0f g=%.2f) HE(id=%u ok=%d %s spd=%.0f g=%.2f)",
              team, vehName[0] ? vehName : "?",
              static_cast<unsigned>(prof.apAmmoId), apOk ? 1 : 0, apName[0] ? apName : "?", prof.apSpeedCm, prof.apGravScale,
              static_cast<unsigned>(prof.heAmmoId), heOk ? 1 : 0, heName[0] ? heName : "?", prof.heSpeedCm, prof.heGravScale);
    }
}

void TopUpAiTankAmmo(void* weapon) {
    if (!weapon) return;
    auto* wb = reinterpret_cast<uint8_t*>(weapon);
    auto& counts = *reinterpret_cast<TArrayRaw<int32_t>*>(wb + 0x280);
    if (!counts.Data || counts.Num <= 0 || counts.Num > 8) return;
    for (int32_t i = 0; i < counts.Num; ++i) {
        if (counts.Data[i] < 12) counts.Data[i] = 30;
    }
}

void KeepTankMeshBonesLive(void* tank, void* mainCannon) {
    void* skelCls = g_fnSkelMeshClass ? g_fnSkelMeshClass() : nullptr;
    if (!skelCls) return;
    auto forceLive = [&](void* comp) {
        if (!IsValidUObject(comp) || !IsA(comp, skelCls)) return;
        auto* cm = reinterpret_cast<uint8_t*>(comp);
        *(cm + 0x594) = 0;                              // AlwaysTickPoseAndRefreshBones
        *(cm + 0x598) &= static_cast<uint8_t>(~0x02u);  // bEnableUpdateRateOptimizations = false
        *(cm + 0x70B) &= static_cast<uint8_t>(~(0x80u | 0x40u));
    };
    if (IsValidUObject(tank)) {
        forceLive(*reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(tank) + 0x130));
    }
    if (IsValidUObject(mainCannon)) {
        const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
        forceLive(*reinterpret_cast<void* const*>(wb + 0x250));
        forceLive(*reinterpret_cast<void* const*>(wb + 0x258));
    }
}

void DisableTankInactivityMonitor(void* tank) {
    if (!IsValidUObject(tank)) return;
    void* inact = *reinterpret_cast<void**>(reinterpret_cast<uint8_t*>(tank) + 0x588);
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

    uint32_t& flags = *reinterpret_cast<uint32_t*>(tb + 0x430);
    const bool driverChanged = (driverBot != lastDriverBot);
    lastDriverBot = driverBot;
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

// ---------------------------------------------------------------------------
// Turret & Cannon Primitives
// ---------------------------------------------------------------------------
void EnsureTurretSeatBound(void* tank, void* gunnerSeat, void* turretComp, bool& seatRepPrimed) {
    if (!IsValidUObject(gunnerSeat) || !IsValidUObject(turretComp)) return;
    auto* tcb = reinterpret_cast<uint8_t*>(turretComp);
    if (*reinterpret_cast<void**>(tcb + 0x4C8) != gunnerSeat) {
        *reinterpret_cast<void**>(tcb + 0x4C8) = gunnerSeat;
        if (!seatRepPrimed && g_fnOnRepSeat) {
            seatRepPrimed = true;
            HLLBotFix::ScopedSuppressBotLocalCtrl guard;
            g_fnOnRepSeat(tank);
            *reinterpret_cast<void**>(tcb + 0x4C8) = gunnerSeat;
        }
    }
    *reinterpret_cast<float*>(tcb + 0x3C) = 0.0f; // TickInterval = 0 for crisp turret motion
}

void ReadTankPitchLimits(const void* tank, float& outPitchMin, float& outPitchMax) {
    outPitchMin = -8.0f;
    outPitchMax = 20.0f;
    if (!IsValidUObject(tank)) return;
    const auto* tb = reinterpret_cast<const uint8_t*>(tank);
    const float pMin = *reinterpret_cast<const float*>(tb + 0x50C);
    const float pMax = *reinterpret_cast<const float*>(tb + 0x510);
    if (std::isfinite(pMin) && pMin >= -30.0f && pMin <= 0.0f) outPitchMin = pMin;
    if (std::isfinite(pMax) && pMax >= 5.0f   && pMax <= 60.0f) outPitchMax = pMax;
}

void ReadTankTurretRates(const void* tank, float& outYawRate, float& outPitchRate) {
    outYawRate   = 18.0f;
    outPitchRate = 10.0f;
    if (!IsValidUObject(tank)) return;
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

    // Guard against divide-by-zero on uninitialized audio pools
    if (*reinterpret_cast<void* const*>(wb + 0x5A8) != nullptr) {
        if (*reinterpret_cast<void* const*>(wb + 0x5B0) == nullptr ||
            *reinterpret_cast<const int32_t*>(wb + 0x5B8) <= 0) {
            return false;
        }
    }
    if (*reinterpret_cast<void* const*>(wb + 0x4D0) != nullptr ||
        *reinterpret_cast<void* const*>(wb + 0x5D0) != nullptr) {
        if (*reinterpret_cast<void* const*>(wb + 0x530) == nullptr ||
            *reinterpret_cast<const int32_t*>(wb + 0x538) <= 0) {
            return false;
        }
    }
    if (*reinterpret_cast<void* const*>(wb + 0x4D8) != nullptr) {
        if (*reinterpret_cast<void* const*>(wb + 0x540) == nullptr || *(wb + 0x4C9) == 0) {
            return false;
        }
    }

    // Native 3D/2D audio fix: suppress AShooterBot::IsLocallyControlled so AI-only tanks play
    // 3D exterior distance-attenuated cannon boom while human-occupied tanks play interior thump!
    HLLBotFix::ScopedSuppressBotLocalCtrl guard;
    g_fnWeapSimFire(mainCannon);
    return true;
}

bool FireWeaponProjectile(void* mainCannon, const FVector& origin, const FVector& dir, bool& outSimFxPlayed) {
    outSimFxPlayed = false;
    if (!g_fnWeapFire || !IsValidUObject(mainCannon)) return false;
    const auto* wb = reinterpret_cast<const uint8_t*>(mainCannon);
    const uint8_t cntBefore = *(wb + 0x38C);
    g_fnWeapFire(mainCannon, &origin, &dir);
    if (*(wb + 0x38C) != cntBefore) {
        outSimFxPlayed = TriggerCannonFireFX(mainCannon);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Native 3D/2D Audio Fix (Bug 3)
// ---------------------------------------------------------------------------
void UpdateTankAudioNative(void* tank, void* mainCannon, uint8_t team, bool hasHumanInside, TankAudioState& st) {
    if (!IsValidUObject(tank)) return;
    auto* tb = reinterpret_cast<uint8_t*>(tank);
    const bool wantMute = !hasHumanInside;

    // 1. Suppress occupant-only reload sounds (+0x2A8/+0x5D8/+0x5C0) when !hasHumanInside
    if (IsValidUObject(mainCannon)) {
        auto* wb = reinterpret_cast<uint8_t*>(mainCannon);
        if (st.audioCannonPtr != mainCannon) {
            st.audioCannonPtr    = mainCannon;
            st.savedLoadSound    = *reinterpret_cast<void**>(wb + 0x2A8);
            st.savedAltLoadSound = *reinterpret_cast<void**>(wb + 0x5D8);
        }
        if (wantMute) {
            if (*reinterpret_cast<void**>(wb + 0x2A8) != nullptr) {
                st.savedLoadSound = *reinterpret_cast<void**>(wb + 0x2A8);
                *reinterpret_cast<void**>(wb + 0x2A8) = nullptr;
            }
            if (*reinterpret_cast<void**>(wb + 0x5D8) != nullptr) {
                st.savedAltLoadSound = *reinterpret_cast<void**>(wb + 0x5D8);
                *reinterpret_cast<void**>(wb + 0x5D8) = nullptr;
            }
            void* reloadAc = *reinterpret_cast<void**>(wb + 0x5C0);
            if (IsValidUObject(reloadAc) && g_fnAudioSetVol) {
                const float rv = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(reloadAc) + 0x230);
                if (rv > 0.02f) g_fnAudioSetVol(reloadAc, 0.0f);
            }
        } else {
            if (st.savedLoadSound && *reinterpret_cast<void**>(wb + 0x2A8) == nullptr) {
                *reinterpret_cast<void**>(wb + 0x2A8) = st.savedLoadSound;
            }
            if (st.savedAltLoadSound && *reinterpret_cast<void**>(wb + 0x5D8) == nullptr) {
                *reinterpret_cast<void**>(wb + 0x5D8) = st.savedAltLoadSound;
            }
            void* reloadAc = *reinterpret_cast<void**>(wb + 0x5C0);
            if (IsValidUObject(reloadAc) && g_fnAudioSetVol) {
                const float rv = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(reloadAc) + 0x230);
                if (rv < 0.98f) g_fnAudioSetVol(reloadAc, 1.0f);
            }
        }
    }

    // 2. Check YawAudio (+0x4D0) & PitchAudio (+0x4C8): mute if !hasHumanInside and non-spatialized/UI
    static constexpr uintptr_t kTurretAudioOffs[2] = { 0x4D0, 0x4C8 };
    if (wantMute) {
        for (uintptr_t off : kTurretAudioOffs) {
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
        for (uintptr_t off : kTurretAudioOffs) {
            void* ac = *reinterpret_cast<void**>(tb + off);
            if (!IsValidUObject(ac) || !g_fnAudioSetVol) continue;
            const float curVol = *reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(ac) + 0x230);
            if (curVol < 0.98f) g_fnAudioSetVol(ac, 1.0f);
        }
        st.yawPitchMuted = false;
    }

    // 3. One-time-per-tank (and on humanIn state change) audio audit log for Bug 3 QA verification.
    //    Wait until engine has started (or fallback after 90 ticks) AND at least 15 ticks elapsed so
    //    ABaseTank::Tick -> UpdateAudioVolumes has settled under ScopedSuppressBotLocalCtrl.
    if (st.auditLogged && st.lastAuditHumanIn != hasHumanInside) {
        st.auditLogged    = false;
        st.auditTicksLeft = 12;
    }
    if (!st.auditLogged) {
        const bool engineStarted = ((*reinterpret_cast<const uint32_t*>(tb + 0x430)) & 1u) != 0;
        st.auditTicksLeft--;
        if ((st.auditTicksLeft <= 0 && engineStarted) || st.auditTicksLeft <= -90) {
            st.auditLogged      = true;
            st.lastAuditHumanIn = hasHumanInside;
            if (g_log) {
                const float intVol = ReadAudioCompVol(tb, 0x400); // InteriorAudio
                const float extVol = ReadAudioCompVol(tb, 0x3F8); // EngineAudio
                const float trkVol = ReadAudioCompVol(tb, 0x410); // TracksAudio
                const float yawVol = ReadAudioCompVol(tb, 0x4D0); // YawAudio
                g_log("HLLTank audioAudit: team=%u humanIn=%d intVol=%.2f extVol=%.2f trkVol=%.2f yawVol=%.2f",
                      static_cast<unsigned>(team), hasHumanInside ? 1 : 0,
                      intVol, extVol, trkVol, yawVol);
            }
        }
    }
}

} // namespace HLLTank
