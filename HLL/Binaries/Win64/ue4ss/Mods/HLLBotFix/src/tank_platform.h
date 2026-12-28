#pragma once

// =============================================================================
// HLLTank Platform Adapter — Thin UE4.25 Engine Adapter & Native Audio Fix
//
// Isolates all binary RVAs, byte signatures, UE4 struct offsets, PhysX vehicle
// I/O, turret component I/O, cannon firing, and native 3D/2D audio handling.
// =============================================================================

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace HLLTank {

constexpr float kPi     = 3.14159265358979323846f;
constexpr float kRadDeg = 57.2957795130823208768f;
constexpr float kDegRad = 0.01745329251994329577f;

// ---------------------------------------------------------------------------
// Exact UE 4.25 ABI Structs
// ---------------------------------------------------------------------------
struct FVector {
    float X = 0.0f, Y = 0.0f, Z = 0.0f;
};

struct FQuat {
    float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 1.0f;
};

struct alignas(16) FTransform_UE425 {
    FQuat   Rotation{};
    FVector Translation{};
    float   PadT = 0.0f;
    FVector Scale3D{ 1.0f, 1.0f, 1.0f };
    float   PadS = 0.0f;
};
static_assert(sizeof(FTransform_UE425) == 48, "FTransform size mismatch");

// 24-byte payload for UTurretControllerComponent2::UpdateTurretRotation (0x00A55420)
struct FTurretUpdate24 {
    float WorldYawDeg;        // +0x00
    float WorldPitchDeg;      // +0x04
    float LocalYawDeg;        // +0x08 (quantized into +0x10C low16)
    float LocalPitchDeg;      // +0x0C (quantized into +0x10C high16)
    float YawSpeedOverride;   // +0x10 (0 = vanilla YawRate -> vt+0x3F0 returns 0 for AI!)
    float PitchSpeedOverride; // +0x14
};
static_assert(sizeof(FTurretUpdate24) == 24, "FTurretUpdate24 size mismatch");

template <typename T>
struct TArrayRaw {
    T*      Data;
    int32_t Num;
    int32_t Max;
};

struct alignas(8) FCollisionQueryParams_UE425 {
    uint64_t TraceTag = 0;
    uint64_t OwnerTag = 0;
    uint8_t  bTraceComplex = 0;
    uint8_t  bFindInitialOverlaps = 1;
    uint8_t  bReturnFaceIndex = 0;
    uint8_t  bReturnPhysicalMaterial = 0;
    uint8_t  bIgnoreBlocks = 0;
    uint8_t  bIgnoreTouches = 0;
    uint8_t  bSkipNarrowPhase = 0;
    uint8_t  Pad17 = 0;
    uint32_t MobilityType = 0;
    uint8_t  bIgnoreMask = 0;
    uint8_t  Pad1D = 0;
    uint8_t  bComponentListUnique = 1;
    uint8_t  Pad1F = 0;
    uint32_t InlineComps[8]{};
    void*    CompHeapPtr = nullptr;
    int32_t  CompNum = 0;
    int32_t  CompMax = 8;
    uint32_t InlineActors[4]{};
    void*    ActorHeapPtr = nullptr;
    int32_t  ActorNum = 0;
    int32_t  ActorMax = 4;

    void AddIgnoredActor(const void* actor) {
        if (!actor || ActorNum >= 4) return;
        const uint32_t uid = *reinterpret_cast<const uint32_t*>(
            reinterpret_cast<const uint8_t*>(actor) + 0x0C);
        InlineActors[ActorNum++] = uid;
    }
};
static_assert(sizeof(FCollisionQueryParams_UE425) == 0x70, "FCollisionQueryParams mismatch");

struct alignas(8) FHitResult_UE425 {
    uint8_t  Flags = 0;
    uint8_t  Pad01[3]{};
    int32_t  FaceIndex = -1;
    float    Time = 1.0f;
    float    Distance = 0.0f;
    FVector  Location{};
    FVector  ImpactPoint{};
    FVector  Normal{};
    FVector  ImpactNormal{};
    FVector  TraceStart{};
    FVector  TraceEnd{};
    float    PenetrationDepth = 0.0f;
    int32_t  Item = -1;
    uint64_t PhysMaterial = 0;
    uint64_t ActorWeak = 0;
    uint64_t ComponentWeak = 0;
    uint64_t BoneName = 0;
    uint64_t MyBoneName = 0;
};
static_assert(sizeof(FHitResult_UE425) == 0x88, "FHitResult mismatch");

// ---------------------------------------------------------------------------
// Inline Math Helpers
// ---------------------------------------------------------------------------
inline float ClampF(float v, float lo, float hi) { return (v < lo) ? lo : (v > hi ? hi : v); }

inline float WrapDeg(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a <= -180.0f) a += 360.0f;
    return a;
}

inline float Mod360(float a) {
    const float r = std::fmod(a, 360.0f);
    return (r < 0.0f) ? (r + 360.0f) : r;
}

inline float Dist2D(const FVector& a, const FVector& b) {
    return std::hypot(b.X - a.X, b.Y - a.Y);
}

inline float Dist3D(const FVector& a, const FVector& b) {
    const float dx = b.X - a.X, dy = b.Y - a.Y, dz = b.Z - a.Z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline bool IsFiniteVec(const FVector& v) {
    return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z);
}

inline FVector QuatRotate(const FQuat& q, const FVector& v) {
    const float tx = 2.0f * (q.Y * v.Z - q.Z * v.Y);
    const float ty = 2.0f * (q.Z * v.X - q.X * v.Z);
    const float tz = 2.0f * (q.X * v.Y - q.Y * v.X);
    return {
        v.X + q.W * tx + (q.Y * tz - q.Z * ty),
        v.Y + q.W * ty + (q.Z * tx - q.X * tz),
        v.Z + q.W * tz + (q.X * ty - q.Y * tx)
    };
}

inline FVector QuatUnrotate(const FQuat& q, const FVector& v) {
    return QuatRotate(FQuat{ -q.X, -q.Y, -q.Z, q.W }, v);
}

inline float QuatYawDeg(const FQuat& q) {
    const float siny = 2.0f * (q.W * q.Z + q.X * q.Y);
    const float cosy = 1.0f - 2.0f * (q.Y * q.Y + q.Z * q.Z);
    return std::atan2(siny, cosy) * kRadDeg;
}

// ---------------------------------------------------------------------------
// Shared Domain Types
// ---------------------------------------------------------------------------
struct CachedTank {
    void*    actor   = nullptr;
    uint8_t  team    = 0;
    FVector  pos{};
    FQuat    quat{};
    FVector  vel{};
    uint32_t hullHp  = 100;
    uint32_t totalHp = 400;
    bool     alive   = true;
};

struct TankSeatInfo {
    void* tm          = nullptr;
    void* driverSeat  = nullptr;
    void* gunnerSeat  = nullptr;
    void* cmdrSeat    = nullptr;
    void* turretComp  = nullptr;
    void* mainCannon  = nullptr;
    void* driverBot   = nullptr;
    void* gunnerBot   = nullptr;
    bool  hasDriverBot    = false;
    bool  hasGunnerBot    = false;
    bool  humanInDriver   = false;
    bool  humanInGunOrCmd = false;
    bool  hasHumanInside  = false;
};

struct TankShellProfile {
    uint8_t apAmmoId    = 0;
    uint8_t heAmmoId    = 1;
    float   apSpeedCm   = 82000.0f;
    float   apGravScale = 1.0f;
    float   heSpeedCm   = 52000.0f;
    float   heGravScale = 1.0f;
    bool    ammoResolved       = false;
    bool    ballisticsResolved = false;
};

struct TankMuzzleState {
    bool    valid = false;
    FVector origin{};
    FVector dir{ 1.0f, 0.0f, 0.0f };
    FQuat   rot{};
};

struct TankWeaponState {
    uint8_t curAmmo     = 0;
    uint8_t isLoaded    = 0;
    uint8_t isLoading   = 0;
    uint8_t isUnloading = 0;
    uint8_t fireCounter = 0;
};

struct TankAudioState {
    void*   audioCannonPtr    = nullptr;
    void*   savedLoadSound    = nullptr;
    void*   savedAltLoadSound = nullptr;
    bool    yawPitchMuted     = false;
    bool    auditLogged       = false;
    bool    lastAuditHumanIn  = false;
    int32_t auditTicksLeft    = 15; // wait ~0.25s after spawn/transition so ABaseTank::Tick has updated volumes
};

// ---------------------------------------------------------------------------
// Platform Lifecycle & Primitives
// ---------------------------------------------------------------------------
bool PlatformInit(uintptr_t gameBase, void (*logFn)(const char*, ...));
void PlatformReset();
bool PlatformIsReady();
void (*PlatformGetLogFn())(const char*, ...);

float     Rand01();
uint32_t& GetRngState();

bool  IsValidUObject(const void* obj);
bool  IsA(const void* obj, const void* targetClass);
bool  IsClassChildOf(const void* cls, const void* baseClass);
void* GetActorWorld(void* actor);
float GetWorldTime(void* world);
bool  GetActorLocationAndQuat(const void* actor, FVector& outPos, FQuat& outQuat);
bool  ReadFNameByIdx(uint32_t cmpIdx, char* outBuf, size_t bufSize);
bool  ReadUObjectName(const void* obj, char* outBuf, size_t bufSize);
bool  GetActorNameLower(void* actor, char* outBuf, size_t cap);

bool  LineTraceSimple(void* world, const FVector& start, const FVector& end,
                      const void* ignore1, const void* ignore2, FHitResult_UE425* outHit = nullptr);
bool  TeleportActor(void* actor, const FVector& newLoc);

// World / tank queries
void    ScanWorldTanks(void* world, std::vector<void*>& outTankPtrs);
void    BuildLiveTankSnapshot(const std::vector<void*>& tankPtrs, float now, std::vector<CachedTank>& outLive);
FVector GetTankVelocity(const void* tank);
bool    ReadTankHealth(const void* tank, uint32_t& outHullHp, uint32_t& outTotalHp);
bool    IsTankAlive(const void* tank);
void    GetTankHullCenter(const void* tank, const FVector& fallbackPos, FVector& outCenter, float* outBoundsTopZ = nullptr);
bool    InspectTankSeats(void* tank, TankSeatInfo& outInfo);
bool    HasAnyLivingOccupant(const void* tank);
bool    HasAnyUnseatedTankSlot(const std::vector<CachedTank>& liveTanks);
void    SeatUnseatedTankerBots(void* gameState, const std::vector<CachedTank>& liveTanks, float now,
                               bool (*isEvictedFn)(const void*));

// Infantry queries (used for pre-fire friendly safety & sparse fallback HE)
bool IsPawnAliveDamageable(const void* pawn, float* outHp = nullptr);
void CollectFriendlyInfantryPositions(void* gameState, uint8_t team, std::vector<FVector>& outPos);
void CollectEnemyInfantryNear(void* gameState, uint8_t team, const FVector& origin,
                              float minDistCm, float maxDistCm,
                              std::vector<std::pair<void*, FVector>>& outEnemies);

// Weapon / ammo / skeletal mesh / inactivity helpers
bool ReadShellBallistics(void* weapon, uint8_t ammoId, float defaultSpeedCm,
                         float& outSpeedCm, float& outGravScale,
                         char* outClassName = nullptr, size_t nameCap = 0);
void ResolveWeaponAmmoIds(void* weapon, TankShellProfile& prof);
void EnsureShellProfileResolved(void* tank, void* mainCannon, uint8_t team, TankShellProfile& prof);
void TopUpAiTankAmmo(void* weapon);
void KeepTankMeshBonesLive(void* tank, void* mainCannon);
void DisableTankInactivityMonitor(void* tank);

// Vehicle drive & PhysX primitives
void SetAiDriverOverride(void* tm, void* driverBot, void*& lastAiDriverCtrl);
void ReleaseAiDriverOverride(void* tm, void*& lastAiDriverCtrl);
void EnsureTankEngineStarted(void* tank, void* tm, void* driverBot,
                             void*& lastDriverBot, bool& enginePrimed, float now);
void ReadTankDriveTelemetry(void* tm, float& outFwdSpd, float& outRpm, int32_t& outRawGear);
void WakePhysxTankIfAsleep(void* tank, const FVector& pos, float fwdSpd, float rpm,
                           float throttle, float& lastWakeAt, float now);
void ApplyTankDriveInputs(void* tm, float steer, float throttle, float brake,
                          float handbrake, int32_t gear, uint8_t bParkingGear);
void ApplyFullTankBrake(void* tm);

// Turret & main cannon primitives
void            EnsureTurretSeatBound(void* tank, void* gunnerSeat, void* turretComp, bool& seatRepPrimed);
void            ReadTankPitchLimits(const void* tank, float& outPitchMin, float& outPitchMax);
void            ReadTankTurretRates(const void* tank, float& outYawRate, float& outPitchRate);
void            ReadTurretLocalAngles(const void* turretComp, float& outLocalYaw, float& outLocalPitch);
uint8_t         CanApplyTurretRot(void* turretComp, float probePitch, float probeYaw);
void            UpdateTurretRotation(void* turretComp, const FTurretUpdate24& upd);
uint8_t         StepTurretInterp(void* turretComp, float dt);
bool            QueryMuzzleState(void* mainCannon, const FVector& tankPos, TankMuzzleState& outMuzzle);
TankWeaponState ReadWeaponState(void* mainCannon);
bool            CanWeaponFire(void* mainCannon);
void            LoadWeaponAmmo(void* mainCannon, uint8_t ammoId);
void            UnloadWeaponAmmo(void* mainCannon, uint8_t ammoId);
bool            TriggerCannonFireFX(void* mainCannon);
bool            FireWeaponProjectile(void* mainCannon, const FVector& origin, const FVector& dir, bool& outSimFxPlayed);

// Native 3D/2D Audio Fix (Bug 3):
//   - ABaseTank::Tick, OnRep_EngineStarted, and SimulateWeaponFire run under ScopedSuppressBotLocalCtrl,
//     so UE4 natively drives Interior(0.0)/Exterior(1.0) when human is outside and switches seamlessly on boarding!
//   - Suppresses LoadSound (+0x2A8/+0x5D8/+0x5C0) and non-spatialized YawAudio/PitchAudio (+0x4D0/+0x4C8) when !hasHumanInside.
//   - Emits one-time-per-tank `HLLTank audioAudit:` log for QA verification.
void UpdateTankAudioNative(void* tank, void* mainCannon, uint8_t team, bool hasHumanInside, TankAudioState& st);

} // namespace HLLTank
