#pragma once

// =============================================================================
// HLLTank Crew — Clean 4-State Commander / 20Hz Driver / FCS Gunner
//
// 4 States ONLY: Transit -> Anchor -> Engage -> Evade
//   - Commander (4Hz staggered): AP priority -> Blackboard InfantryClusters HE
//     (<=12 traces/0.40s) -> Ground-verified Strongpoint suppression (cached 10s).
//   - Driver (20Hz staggered + 60Hz PhysX feed): Recast wide-body waypoints
//     (allowVaultLinks=false), RequestTileFocusSingle on >16m displacement,
//     22..28 deg Hull Angling + Full Brake, single clean 2.5s reverse stuck-recovery.
//   - Gunner: delegates to TankFCS::StepFireControl.
// =============================================================================

#include "tank_engine.h"
#include "tank_platform.h"
#include "tank_fcs.h"
#include "armor_director.h"
#include "nav_recast.h"
#include <vector>

namespace HLLTank {

enum class CrewState : uint8_t {
    Transit = 0, // Navigating Recast wide-body waypoints to tactical anchor / flank
    Anchor  = 1, // Hull-angled + braked at overwatch anchor; HE support & scanning
    Engage  = 2, // Hull-angled + braked engaging enemy armor with AP
    Evade   = 3, // Reverse-to-cover after damage, turret-unjam backout, or stuck reverse
};

const char* CrewStateName(CrewState st);

struct TankUnit {
    uint8_t   team         = 0;
    uint32_t  slotIdx      = 0;
    CrewState state        = CrewState::Transit;

    TankShellProfile shells{};
    TankAudioState   audio{};
    FcsState         fcs{};
    ArmorOrder       order{};

    // Crew occupancy snapshot
    bool  hasDriverBot  = false;
    bool  hasGunnerBot  = false;
    bool  lastHoldHuman = false;
    void* lastAiDriverCtrl = nullptr;
    void* lastDriverBot    = nullptr;
    bool  enginePrimed     = false;
    bool  seatRepPrimed    = false;

    // Commander target acquisition (4Hz AP / 2.5Hz HE staggered)
    float   nextApScanAt       = 0.0f;
    float   nextHeScanAt       = 0.0f;
    void*   targetActor        = nullptr; // enemy tank or concrete soldier pawn (nullptr for cluster/suppress HE)
    FVector targetPos{};
    bool    hasTarget          = false;
    bool    targetIsArmor      = false;
    bool    targetIsCluster    = false;
    float   clusterLockUntil   = 0.0f;
    float   targetAimZOff      = 0.0f;
    FVector heSoldierPos{};
    FVector heAimRelPos{ 0.0f, 0.0f, -75.0f };
    bool    heAimUsedGround    = false;

    // Ground-verified strongpoint suppression cache (10s)
    bool    hasSuppressPt      = false;
    FVector suppressPt{};
    float   nextSuppressPickAt = 0.0f;

    // Cooldowns & director feedback
    struct SkipEntry { void* actor = nullptr; float expireAt = 0.0f; };
    SkipEntry fskpCooldown[6]{};
    int       fskpHead            = 0;
    struct SkipZone { FVector pos{}; float expireAt = 0.0f; };
    SkipZone  fskpZones[4]{};
    int       fskpZoneHead        = 0;
    float     suppressFskpUntil   = 0.0f;
    void*     skipPlimTarget      = nullptr;
    float     skipPlimUntil       = 0.0f;
    float     noShotSec               = 0.0f;
    float     engageLosLostAt         = -1.0f;
    float     engageBlockBypassUntil  = 0.0f; // 5s bypass out of Engage after consecLaneBlocks>=2 to prevent staring deadlock
    int       laneBlockedCount        = 0;
    bool      stuckAtAnchor           = false;
    bool      hasEnemyInArc           = false;
    bool      justArrivedAnchor       = false;
    bool      requestRedeploy         = false;
    int       targetClusterCount      = 0;
    int       visibleEnemyInfCount    = 0;    // non-smoke enemy infantry within 220m (zero extra traces)
    float     heHoldUntil             = 0.0f; // HE fire-hold hysteresis window (suppresses AlignHull & Transit jump)
    bool      inBlackCircleHold       = false;
    uint8_t   blackCircleSector       = 255;
    float     blackCircleEscapeUntil  = 0.0f;
    bool      inOverwatchHalt         = false;
    float     overwatchHaltStartAt    = -1.0f;
    float     lastOverwatchShotAt     = -1.0f;
    float     overwatchHaltCooldownUntil = 0.0f;
    float     cumStall60Sec           = 0.0f;
    float     cumStallWindowAt        = -1.0f;

    // Incoming damage detection
    uint32_t lastTotalHp     = 0;
    bool     hasLastHp       = false;
    bool     tookHitRecently = false;

    // Pending shot confirmation & cm-scaled elevation bracketing
    bool    pendingShotActive       = false;
    bool    pendingShotIsAp         = false;
    float   pendingShotAt           = -99.0f;
    float   pendingShotTof          = 0.5f;
    void*   pendingShotTarget       = nullptr;
    uint32_t pendingShotTargetHp    = 0;
    float   pendingShotTargetInfHp  = 100.0f;
    FVector pendingShotImpactPos{};
    bool    pendingShotHitConfirmed = false;
    int     apConsecMisses          = 0;
    int     heConsecMisses          = 0;
    float   bracketZCm              = 0.0f;
    struct HeBlast { FVector pos{}; float at = -99.0f; };
    HeBlast recentHeBlasts[4]{};
    int     recentHeHead            = 0;

    // 20Hz Driver control + 60Hz cached PhysX outputs
    float   nextDriverTickAt  = 0.0f;
    float   lastDriverTickAt  = -1.0f;
    float   cmdSteer          = 0.0f;
    float   cmdThrottle       = 0.0f;
    float   cmdBrake          = 1.0f;
    float   cmdHandbrake      = 1.0f;
    int32_t cmdGear           = 0;
    uint8_t cmdPark           = 1;

    float   curSteer          = 0.0f;
    float   curThrottle       = 0.0f;
    int32_t curGear           = 1;
    float   lastShiftAt       = -10.0f;
    float   prevHullYawDeg    = 0.0f;
    bool    hasPrevYaw        = false;
    float   filtYawRate       = 0.0f;
    float   lastFwdSpd        = 0.0f;
    float   lastRpm           = 0.0f;
    int32_t dbgRawGear        = -9;
    float   lastErrDeg        = 0.0f;
    float   lastWakeAt        = -10.0f;
    float   lastGroundNormZ   = 1.0f;

    // Recast wide-body waypoint path & >16m tile focus tracking
    HLLNav::Vec3 navPath[24]{};
    int          navPathCount    = 0;
    int          navPathIdx      = 0;
    FVector      navPathGoal{};
    bool         hasNavPathGoal  = false;
    float        nextNavReplanAt = 0.0f;
    bool         navForceReplan  = false;
    FVector      lastFocusPos{};
    bool         hasFocusPos     = false;

    // Local obstacle avoidance
    float   nextObsCheckAt           = 0.0f;
    bool    hasDetour                = false;
    float   detourYawDeg             = 0.0f;
    float   detourUntil              = 0.0f;
    float   detourEvadeCooldownUntil = 0.0f;
    float   escapeSign               = 1.0f;
    int     escSignTries             = 0;
    int8_t  turnSign                 = 0;

    // Dedicated AlignHull phase on anchor arrival / parked >32 deg off watchYaw
    bool    aligningHull       = false;
    float   alignGoalYawDeg    = 0.0f;
    float   alignUntil         = 0.0f;
    float   alignLastYawDeg    = 0.0f;
    float   alignYawStallSec   = 0.0f;
    float   alignRevUntil      = 0.0f;
    float   alignRevSteer      = 0.0f;
    float   alignCooldownUntil = 0.0f;

    // Multi-stage stuck recovery (Straight-back Reverse+Detour -> Stage-3 Flat-Ground Un-Wedge) & Evade timer
    float   evadeUntil        = 0.0f;
    float   evadeCooldownUntil= 0.0f;
    float   deferredEvadeAt   = -1.0f; // defers Evade up to 1.2s when lined up to fire a loaded AP shot back
    float   evadeSteer        = 0.0f;
    FVector evadeStartPos{};
    float   evadeStallSec     = 0.0f;
    float   lowSpdStallSec    = 0.0f;
    FVector stuckCheckPos{};
    float   stuckCheckAt      = -1.0f;
    FVector progressPos{};
    float   progressAt        = -1.0f;
    float   highCenterSec     = 0.0f;
    int     stuckCount        = 0;
    FVector stallStartPos{};
    bool    hasStallRef       = false;
    float   stallSec          = 0.0f;
    struct StuckSpot { FVector pos{}; float expireAt = 0.0f; };
    StuckSpot badSpots[8]{};
    int     badSpotHead       = 0;
    int     consecHops        = 0;
    FVector lastHopPos{};
    float   lastHopAt         = -99.0f;

    // Relative-Z void-fall safety rescue
    FVector lastSafePos{};
    bool    hasSafePos        = false;
    float   lastRescueAt      = -10.0f;
};

// Build Director feedback from current TankUnit state
TankDirectorFeedback BuildUnitFeedback(void* tank, const FVector& pos, const TankUnit& u);

// Run Commander (4Hz Utility AI) + Driver (20Hz navigation/angling/stuck + 60Hz PhysX feed)
void StepUnitCommanderAndDriver(void* world, void* gameState, void* tank,
                                const TankSeatInfo& seats,
                                const FVector& pos, const FQuat& quat,
                                const std::vector<CachedTank>& liveTanks,
                                const Config& cfg, Stats& stats,
                                TankUnit& u, float now, float dt);

// Run Gunner (delegates to TankFCS::StepFireControl and updates stats/bracketing/events)
void StepUnitGunner(void* world, void* gameState, void* tank,
                    const TankSeatInfo& seats,
                    const FVector& pos, const FQuat& quat,
                    const Config& cfg, Stats& stats,
                    TankUnit& u, float now, float dt);

// Match infantry damage/kill notifications to recent HE blasts
void NotifyUnitInfantryDamaged(void* tankActor, TankUnit& u, uint8_t victimTeam,
                               const FVector& victimPos, bool killed, float now);

// Clear auxiliary static per-tank drive state on Reset / ClearAllTanks
void CrewClearAllTanks();

} // namespace HLLTank
