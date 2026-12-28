#pragma once

// =============================================================================
// HLLTank Fire Control System (FCS) — Pure Ballistic Math & Gunner Execution
//
// Preserves 0.03 deg 2-iteration double-precision ballistic intercept (30..800m),
// low-profile hull aimpoint, 4-segment parabolic arc & surface detonation checks,
// roll/slope-clean hull-local turret transform + trim, and zero-overhead
// lazy-swept 3-stage turret unjamming.
// =============================================================================

#include "tank_platform.h"
#include <vector>

namespace HLLTank {

struct BallisticSolution {
    FVector aimDir{};
    FVector predictedPos{};
    float   worldYawDeg   = 0.0f;
    float   worldPitchDeg = 0.0f;
    float   tof           = 0.0f;
    float   leadCm        = 0.0f;
    bool    exact         = false;
};

struct FcsState {
    // Live muzzle & target tracking
    bool    hasMuzzlePos       = false;
    FVector lastMuzzlePos{};
    void*   prevAimTarget      = nullptr;
    float   lastTargetWorldYaw = 0.0f;
    float   holdTurretUntil    = 0.0f;

    // Stability, closed-loop hull-local trim & fire timing
    float       turretStableSec   = 0.0f;
    float       heStableSec       = 0.0f;
    float       prevMuzzleYaw     = 0.0f;
    float       prevMuzzlePitch   = 0.0f;
    bool        hasPrevMuzzleDir  = false;
    float       trimYawDeg        = 0.0f;
    float       trimPitchDeg      = 0.0f;
    float       plimSec           = 0.0f;
    float       nextFireAt        = 0.0f;
    float       nextLoadAt        = 0.0f;

    // Consecutive lane-block counter
    void*       lastBlockedTarget      = nullptr;
    bool        lastBlockedWasSuppress = false;
    int         consecLaneBlocks       = 0;

    // 3-Stage turret physical-collision unjamming
    float       turretJamSec         = 0.0f;
    float       jamPrevYaw           = 0.0f;
    float       jamPrevPitch         = 0.0f;
    bool        hasJamPrev           = false;
    int         unjamStage           = 0; // 0=normal, 1=elevate(+6), 2=opp-arc, 3=hull-backout
    float       unjamStageElapsed    = 0.0f;
    float       unjamOppYaw          = 0.0f;
    bool        unjamCountedEpisode  = false;
    float       nextTurretJamReposAt = 0.0f;
    float       jamElevHoldUntil     = 0.0f;
    float       unjamCooldownUntil   = 0.0f;

    // InterpTurret stall fallback
    float       prevTurYawSample   = 0.0f;
    float       prevTurPitchSample = 0.0f;
    float       turStallSec        = 0.0f;

    // Diagnostic readback
    float       lastTurretYaw   = 0.0f;
    float       lastTurretPitch = 0.0f;
    float       wantTurretYaw   = 0.0f;
    float       dbgBarrelErrDeg = 180.0f;
    float       lastApAimErrDeg = 0.0f;
    const char* dbgFireGate     = "NONE";
};

struct FcsTargetInput {
    bool    hasTarget       = false;
    bool    isArmor         = false;
    bool    isSuppressHe    = false;
    void*   targetActor     = nullptr;
    FVector aimPos{};
    FVector targetVel{};
    FVector heSoldierPos{}; // center of soldier/cluster for HE splash radius validation
    bool    heAimUsedGround = false;
    float   targetAimZOff   = 0.0f;
    float   bracketZCm      = 0.0f;
    bool    tankIgnoreArmor = false;
    bool    preferHeStandby = false; // true during HE fire-hold window or TankIgnoreArmor to avoid preload churn
    bool    allowIdleApSwap = false; // true when idle >12s with HE loaded and !tankIgnoreArmor
    FVector fallbackLookPos{};
};

struct FcsFireResult {
    bool    fired               = false;
    bool    firedAp             = false;
    bool    simFxPlayed         = false;
    bool    firedStationary     = false;
    bool    turretUpdated       = false;
    bool    unjamTriggered      = false;
    bool    heBlocked           = false;
    bool    skyOvershoot        = false;
    bool    requestPlimSkip     = false;
    bool    requestFskpSkip     = false;
    bool    requestLaneRepos    = false;
    bool    requestUnjamRepos   = false;
    bool    requestClearBracket = false;
    float   apFireErrDeg        = 0.0f;
    float   tof               = 0.0f;
    float   fireTargetDist3D  = 0.0f;
    FVector detPos{};
    FVector predictedPos{};
    FVector laneReposTargetPos{};
};

// ---------------------------------------------------------------------------
// Pure Ballistic & Geometry Kernels
// ---------------------------------------------------------------------------
BallisticSolution SolveBallisticIntercept(const FVector& aimOrigin, const FVector& targetAimPos,
                                          const FVector& targetVel, float speedCm, float gravScale);

FVector ComputeTankAimPoint(const void* tank, const FVector& fallbackPos, float zOffCm);

bool ParabolicArcClear(void* world, void* tank, void* targetActor,
                       const FVector& fireOrigin, const FVector& fireDir,
                       float speedCm, float gravScale, float tof,
                       const FVector& targetPt, bool requireGroundImpact,
                       float maxImpactErrCm = 1400.0f,
                       FVector* outImpactPos = nullptr, float* outImpactDist = nullptr);

bool TraceParabolicHeDetonation(void* world, void* tank, void* ignoreActor,
                                const FVector& fireOrigin, const FVector& fireDir,
                                float speedCm, float gravScale, float tof, float extraDistCm,
                                FHitResult_UE425& outHit, float& outHitDist);

bool HasHullBarrelClearance(void* world, void* tank, float cx, float cy, float groundZ, float radCm = 420.0f);

bool IsDirWithinPitchLimits(const FQuat& hullQuat, const FVector& worldDir, float pitchMin, float pitchMax);

bool IsFriendlyClearForHe(const FVector& tankPos, const FVector& impactPt,
                          const std::vector<FVector>& friendlies, float safeRad, float safeCorr);

// ---------------------------------------------------------------------------
// Gunner FCS Step (Turret Slew + Lazy Unjam + Shell Load + Fire Gate)
// ---------------------------------------------------------------------------
FcsFireResult StepFireControl(void* world, void* gameState, void* tank,
                              const TankSeatInfo& seats, const TankShellProfile& shells,
                              const FVector& pos, const FQuat& quat, uint8_t team,
                              const char* stateTag, float fwdSpd, float filtYawRate,
                              bool isEvading, float difficulty,
                              const FcsTargetInput& tgt, FcsState& fcs,
                              float now, float dt);

} // namespace HLLTank
