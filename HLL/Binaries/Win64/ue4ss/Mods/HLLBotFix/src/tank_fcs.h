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

struct SpgPitchSolution {
    bool  inRange       = false;
    float worldPitchDeg = 0.0f;
    float clampedDistCm = 0.0f;
    float rangeT        = 0.0f;
};

enum class TankAmmoAction : uint8_t {
    None      = 0, // Already loading/unloading, or idle with desired shell loaded
    FireReady = 1, // Breech loaded with acceptable shell -> aim & fire without unloading
    Load      = 2, // Breech empty -> load ammoId
    Unload    = 3, // Unload mismatched shell (non-armor target or idle swap only)
};

struct TankAmmoDecision {
    TankAmmoAction action             = TankAmmoAction::None;
    uint8_t        ammoId             = 0;
    bool           firingChamberedAlt = false; // Req 6: firing non-AP chambered shell (e.g. HE) at enemy tank
    float          ballisticSpeedCm   = 82000.0f;
    float          ballisticGravScale = 1.0f;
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
    bool        hasBlockedTarget       = false;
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

enum class TankBattleDiff : uint8_t {
    Easy   = 0, // Frequent misses ("空炮"), turret shots, and track shots — never center-hull locks
    Normal = 1, // Balanced mix: hull, turret, tracks, and occasional misses
    Hard   = 2, // Strict center-of-mass hull lock ("锁车体"), 0% misses, tightest accuracy
};

enum class TankApAimZone : uint8_t {
    HullCenter = 0, // Center-mass hull lock (lethal hull penetration)
    Turret     = 1, // High turret aim (hits turret / bounces mantlet, spares hull)
    Tracks     = 2, // Low lateral track aim (hits left/right tracks, spares hull)
    IntentMiss = 3, // Deliberate near-miss "空炮" (dramatic wide/over-turret flyby)
};

struct TankApAimPlan {
    TankApAimZone zone             = TankApAimZone::HullCenter;
    float         zOffCm           = -10.0f;
    float         latOffCm         = 0.0f;
    float         missYawDeflDeg   = 0.0f;
    float         missPitchDeflDeg = 0.0f;
    float         spreadMult       = 1.0f;
    float         fireCdBonusSec   = 0.0f;
    float         minStabSec       = 0.12f;
};

const char*   TankApAimZoneName(TankApAimZone z);
TankApAimPlan RollTankBattleApAimPlan(bool tankBattleMode, uint8_t tbDiff,
                                      float rollZone01, float rollSide01, float rollMag01);
FVector       ApplyAngularMissDeflection(const FVector& baseDir, float yawDeflDeg, float pitchDeflDeg);

struct FcsTargetInput {
    bool    hasTarget       = false;
    bool    isArmor         = false;
    bool    isSoftVehicle   = false; // Non-tank enemy vehicle (Transport/Supply Truck, Halftrack, Jeep)
    bool    isSuppressHe    = false;
    bool    isOutpostTarget = false;
    bool    isCoverSplash   = false; // Enemy behind wall/hedgerow/corner: shell cover with Main Cannon HE!
    bool    isSpgIndirect   = false;
    SpgBallisticsProfile spgProf{};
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
    bool    useCoaxAim      = false; // aim turret for Coaxial MG (800m/s chest aim) while cannon reloads/FSKP/close inf
    bool    tankBattleMode  = false;
    uint8_t tankBattleDiff  = 1;
    TankApAimPlan apAimPlan{};
    FVector fallbackLookPos{};
};

struct FcsFireResult {
    bool    fired               = false;
    bool    firedAp             = false;
    bool    firedAtArmor        = false; // true for both AP and Req 6 chambered HE fired at enemy tank
    bool    firedSpg            = false;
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
    bool    requestHullAlignYaw = false;
    bool    coaxAimReady        = false;
    float   hullAlignYawDeg     = 0.0f;
    float   apFireErrDeg        = 0.0f;
    float   tof                 = 0.0f;
    float   fireTargetDist3D    = 0.0f;
    FVector detPos{};
    FVector predictedPos{};
    FVector laneReposTargetPos{};
    FVector coaxAimDir{};
};

// ---------------------------------------------------------------------------
// Requirement A: Coaxial MG + Driver Hull MG + Enemy AT Priority Kernels
// ---------------------------------------------------------------------------
constexpr float kAtPriorityBonus     = 12000.0f;
constexpr float kCoaxMaxRangeCm      = 18000.0f; // 180m Coax MG range
constexpr float kHullMgMaxRangeCm    = 13000.0f; // 130m Driver Hull MG range
constexpr float kCoaxMaxMoveSpeedCms = 250.0f;   // allow Coax bursts while moving slowly (<250 cm/s)

enum class GunnerWeaponChoice : uint8_t {
    Hold         = 0,
    MainCannonAp = 1,
    MainCannonHe = 2,
    CoaxMg       = 3,
};

struct GunnerWeaponInput {
    bool  hasCoaxMg             = false;
    bool  hasMainCannon         = true;
    bool  hasArmorTarget        = false;
    bool  tankIgnoreArmor       = false;
    bool  hasInfantryTarget     = false;
    bool  infIsAntiTank         = false;
    bool  isSuppressHe          = false;
    bool  isOutpostTarget       = false;
    bool  isSoftVehicle         = false;
    bool  isCoverSplash         = false;
    float infDistCm             = 0.0f;
    int   infClusterCount       = 1;
    bool  mainCannonLoaded      = true;
    bool  mainCannonLoading     = false;
    float mainCannonCooldownSec = 0.0f;
    bool  heBlockedByFskp       = false;
    bool  coaxFriendlyClear     = true;
    float tankFwdSpeedCms       = 0.0f;
};

struct MgBurstState {
    bool  burstActive       = false;
    float burstEndAt        = 0.0f;
    float nextBurstAt       = 0.0f;
    float nextShotAt        = 0.0f;
    bool  fxPlaying         = false;
    int   beltCapacity      = 150;
    int   roundsFiredInBelt = 0;
    float reloadUntil       = 0.0f;
    float reloadDurationSec = 3.8f;
    bool  reloading         = false;
};

struct MgBurstStepResult {
    bool wantFireRound = false;
    bool wantStartFx   = false;
    bool wantStopFx    = false;
    bool wantReload    = false;
};

struct HullMgConeResult {
    bool  inCone        = false;
    float localYawDeg   = 0.0f;
    float localPitchDeg = 0.0f;
    float distCm        = 0.0f;
};

float              ScoreInfantryTarget(float distCm, bool isAntiTank, float yawErrDeg, int clusterCount = 1);
float              ScoreSoftVehicleTarget(float distCm, SoftVehicleKind kind, bool occupied, float yawErrDeg);
GunnerWeaponChoice DecideGunnerWeapon(const GunnerWeaponInput& in);
MgBurstStepResult  StepMgBurstController(MgBurstState& st, bool wantEngage, float fireIntervalSec, float now, float rand01,
                                         bool externalReloading = false, bool trackSoftwareBelt = false);
bool               IsFriendlyClearForBullet(const FVector& origin, const FVector& targetPos,
                                            const std::vector<FVector>& friendlies, float safeCorrCm = 150.0f);
HullMgConeResult   EvaluateHullMgCone(const FVector& muzzleOrigin, const FQuat& hullQuat,
                                      const FVector& targetChestPos, const HullMgLimits& limits,
                                      float maxRangeCm = kHullMgMaxRangeCm);
int                SelectBestHullMgTarget(const FVector& muzzleOrigin, const FQuat& hullQuat,
                                          const HullMgLimits& limits,
                                          const std::vector<EnemyInfantryInfo>& enemies,
                                          const std::vector<FVector>& friendlies,
                                          HullMgConeResult* outBestCone = nullptr);

// ---------------------------------------------------------------------------
// Requirement B: Director-Driven Direct Velocity & Yaw Controller Kernels
// ---------------------------------------------------------------------------
struct DirectorDriveParams {
    float maxSpeedCms     = 520.0f;
    float maxYawRateDeg   = 25.0f;
    float reverseSpeedCms = 220.0f;
    float accelCms2       = 320.0f;
    float brakeCms2       = 520.0f;
    float yawAccelRad2    = 2.6f;
};

enum class DirectorDriveMode : uint8_t {
    Hold               = 0, // Stationary combat hold (damp horiz vel to 0 + handbrake)
    Transit            = 1, // Smooth cruise along waypoints + whisker steering bias
    Pivot              = 2, // Neutral in-place frontal armor pivot
    AntiJamReverse     = 3, // Clean 1.8s reverse + arc-out yaw on speed jam
    CombatEvadeReverse = 4, // Front-glacis-toward-threat reverse retreat (-240 cm/s)
};

// Round 3/4 Anti-Stuck, Redeploy & Hull-Lock Tuning Constants (Offline-Testable)
constexpr float kAntiJamStallThreshSec = 3.0f;
constexpr float kAntiJamReverseDurSec  = 2.4f;
constexpr int   kUnwedgeMinStuckCount  = 6;
constexpr float kUnwedgeCooldownSec    = 25.0f;
constexpr int   kRedeployMinHops       = 5;
constexpr float kRedeployCumStallSec   = 70.0f;
constexpr float kRedeployWindowSec     = 120.0f;
constexpr float kRedeployCooldownSec   = 65.0f;
constexpr float kRearNoProgressSec     = 55.0f;
constexpr float kFarRearSec            = 85.0f;
constexpr float kHullLockDurationSec   = 14.0f;
constexpr float kHullUnlockArmorErrDeg = 55.0f;
constexpr float kSpgEnemyTankMinDistCm = 35000.0f; // 350m hard exclusion from known enemy tanks
constexpr float kSpgRetreatTankDistCm  = 26000.0f; // 260m enemy tank approach triggers SPG rear retreat

float ComputeAntiJamEscapeAngleDeg(int attempt, float escapeSign);

struct DirectorDriveInput {
    bool              enabled            = true;
    bool              humanInDriver      = false;
    DirectorDriveMode mode               = DirectorDriveMode::Hold;
    TankWeightClass   weightClass        = TankWeightClass::Medium;
    float             hullYawDeg         = 0.0f;
    float             desiredYawDeg      = 0.0f;
    float             curYawRateDeg      = 0.0f;
    float             distToGoalCm       = 0.0f;
    float             whiskerLeftClr     = 1.0f;
    float             whiskerCenterClr   = 1.0f;
    float             whiskerRightClr    = 1.0f;
    float             escapeSign         = 1.0f;
    int8_t            turnSign           = 0;
    float             filtWhiskerBiasDeg = 0.0f;
    bool              transitPivoting    = false;
    float             dt                 = 0.05f;
};

struct DirectorDriveOutput {
    bool   applyPhysics        = false;
    bool   stationaryHold      = false;
    float  vTargetCms          = 0.0f;
    float  omegaTargetDeg      = 0.0f;
    float  nextWhiskerBiasDeg  = 0.0f;
    int8_t nextTurnSign        = 0;
    bool   nextTransitPivoting = false;
    float  yawErrDeg           = 0.0f;
    float  keepAwakeThrottle   = 0.0f;
    bool   applyHandbrake      = false;
};

struct DirectorPhysicsResult {
    bool    applyPhysics           = false;
    FVector newLinVel{};
    FVector newAngVelRad{};
    float   nextCmdAngVelZRad      = 0.0f;
    float   nextPivotCompRad       = 0.0f;
    bool    needKinematicYawAssist = false;
    float   kinematicYawStepDeg    = 0.0f;
};

DirectorDriveParams   GetDirectorDriveParams(TankWeightClass cls);
DirectorDriveOutput   ComputeDirectorDriveCommand(const DirectorDriveInput& in);
DirectorPhysicsResult ComputeDirectorPhysicsStep(const DirectorDriveOutput& cmd,
                                                 const FQuat& hullQuat,
                                                 const FVector& curLinVel,
                                                 const FVector& curAngVelRad,
                                                 TankWeightClass cls,
                                                 float dt,
                                                 float prevCmdAngVelZRad = 0.0f,
                                                 float prevPivotCompRad  = 0.0f);

// ---------------------------------------------------------------------------
// Requirement C: Tank Front-Armor Threat Facing Kernels
// ---------------------------------------------------------------------------
enum class PrimaryThreatSource : uint8_t {
    None            = 0,
    EnemyTank       = 1,
    IncomingDamage  = 2,
    EnemyAntiTank   = 3,
    ActiveHeTarget  = 4,
    InfantryFireReq = 5,
    WatchAxis       = 6,
};

struct PrimaryThreatInput {
    FVector tankPos{};
    bool    tankIgnoreArmor    = false;
    bool    hasEnemyTank       = false;
    FVector enemyTankPos{};
    bool    hasRecentDamage    = false;
    float   recentDamageYawDeg = 0.0f;
    bool    hasEnemyAt         = false;
    FVector enemyAtPos{};
    bool    hasActiveHe        = false;
    FVector activeHePos{};
    bool    hasInfFireReq      = false;
    FVector infFireReqPos{};
    bool    hasWatchPos        = false;
    FVector watchPos{};
    float   watchYawDeg        = 0.0f;
    bool    hasObjPos          = false;
    FVector objPos{};
};

struct PrimaryThreatResult {
    bool                valid        = false;
    float               threatYawDeg = 0.0f;
    PrimaryThreatSource source       = PrimaryThreatSource::None;
};

struct FrontArmorAlignInput {
    float               hullYawDeg          = 0.0f;
    PrimaryThreatResult threat{};
    bool                isCasemateSpg       = false;
    float               casemateYawLimDeg   = 180.0f;
    bool                forcedCasemateAlign = false;
    float               forcedCasemateYaw   = 0.0f;
    bool                isFiringHe          = false;
    bool                isFiringAp          = false;
    bool                mainCannonInReload  = false;
    bool                hullLocked          = false;
    bool                currentlyAligning   = false;
    float               curAlignGoalYawDeg  = 0.0f;
    float               groundNormZ         = 1.0f;
};

struct FrontArmorAlignResult {
    bool  wantPivot        = false;
    bool  settledNow       = false;
    float goalYawDeg       = 0.0f;
    float frontAlignErrDeg = 0.0f;
};

PrimaryThreatResult   ResolvePrimaryThreatYaw(const PrimaryThreatInput& in);
FrontArmorAlignResult EvaluateFrontArmorAlignment(const FrontArmorAlignInput& in);

// Pure offline-testable Tank Drowning Auto-Explode & HE Cover-Splash Helpers (Round 4)
constexpr float kTankDrownDepthCm        = 135.0f;
constexpr float kTankDrownNativeUwCm     = 100.0f;
constexpr float kTankDrownSustainSec     = 2.5f;
constexpr float kTankAvoidWaterDepthCm   = 95.0f;

bool EvaluateTankDrownDestruction(float waterDepthCm,
                                  bool nativeUnderwater,
                                  bool hasHumanInside,
                                  float dt,
                                  float& ioSubmergedSec);

bool EvaluateHeCoverSplashHit(float detDistFromTankCm,
                              float aimDistFromTankCm,
                              float detToEnemy2DCm,
                              float detToEnemyZCm,
                              bool isCoverSplash);

// ---------------------------------------------------------------------------
// Pure Ballistic, SPG Artillery & Ammo State-Machine Kernels (Offline-Testable)
// ---------------------------------------------------------------------------
BallisticSolution SolveBallisticIntercept(const FVector& aimOrigin, const FVector& targetAimPos,
                                          const FVector& targetVel, float speedCm, float gravScale);

SpgPitchSolution SolveSpgArtilleryPitch(float dist2DCm, const SpgBallisticsProfile& prof);

TankAmmoDecision DecideTankAmmoAction(bool hasActiveTarget,
                                      bool targetIsArmor,
                                      bool isSpg,
                                      bool tankIgnoreArmor,
                                      bool preferHeStandby,
                                      bool allowIdleApSwap,
                                      const TankWeaponState& ws,
                                      const TankShellProfile& shells);

FVector ComputeTankAimPoint(const void* tank, const FVector& fallbackPos, float zOffCm);
FVector ComputeTankAimPointEx(const void* tank, const FVector& fallbackPos, const FQuat& targetQuat,
                              float zOffCm, float latOffCm);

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
