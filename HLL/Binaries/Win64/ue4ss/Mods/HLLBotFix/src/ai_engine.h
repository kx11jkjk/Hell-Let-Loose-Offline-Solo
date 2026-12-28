#pragma once

#include <cstdint>
#include "ai_significance.h"

namespace HLLAI {

struct Config {
    float sightRangeMarchCm   = 11500.0f; // 115m march rifle engagement range
    float sightRangeDefendCm  = 13500.0f; // 135m defend/hold rifle engagement range
    float holdRadiusCm        = 1650.0f;  // Strongpoint black-circle CQB sweep radius
    float spreadScale         = 1.0f;     // Aim spread multiplier
    float difficulty          = 1.40f;    // Default 140% (tunable 40%~300% in F8 panel)
    float botFireRateScale    = 1.0f;     // AI trigger/suppression cadence multiplier (0.25..3.0, from BotFireRate=25..300)
    int   autoBurstIntervalSec = 4;       // Full-auto & MG burst pause interval in seconds (0=sustained continuous, 1..10=tactical burst centered on N sec [N-1..N+1], default 4)
    float playerSpeedScale    = 1.0f;     // Human-only speed multiplier (0.5..3.0, default 1.0)
    int   botHealth           = 100;
    int   ammoMode            = 1;        // 0 finite, 1 reserve, 2 magazine
    int   botAmmoMode         = 1;        // 0 finite vanilla, 1 infinite reserve + reload [default], 2 infinite clip [no reload]
    int   atAmmoMode          = 1;        // 0 finite vanilla reserve, 1 infinite reserve + reload [default], 2 infinite clip [legacy]
    int   tankSpawnDistM      = 360;      // 150..600m tank spawn standoff distance
    bool  enableOffFlankGR    = true;     // Offensive stalemate auto Red-Zone flank GR trigger
    int   offFlankGrSec       = 300;      // Offensive stalemate flank GR activation delay (30..900s, default 300s = 5 min)
    int   flankGrTestDelaySec = 0;        // 0 = use offFlankGrSec (30..900s); >0 = QA override seconds
    bool  enableMgSupport     = true;     // MG suppression support while friendlies push strongpoint
    bool  enableFragGrenades  = true;     // Close-range tactical frag grenades
    bool  enableDispersion    = true;     // Squad & individual dispersion (attack/defense)
    bool  enabled             = true;
    HLLSig::PerfSettings perf = HLLSig::MakePresetPerfSettings(2); // Default: Preset 2 (Recommended Balanced)
    uint32_t perfVersion      = 1;        // Incremented whenever `perf` changes -> triggers immediate bot-wide re-apply
};

// Verify all AI engine binary signatures at DLL startup; returns false if mismatch.
bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...));

// Reset all runtime state (map transitions, match end, uninstall).
void Reset();

// Called every frame from Hook_GameStateTick on ListenServer (NM_ListenServer == 2).
void Tick(void* gameState, float deltaSeconds);

// Guard hook helper for UShooterCharacterMovement::SetMovementMode:
// Returns true if we should block setting MOVE_None (0) on a living AI bot.
bool ShouldBlockMoveNone(void* moveComp, uint8_t newMode);

// Guard hook helper for AShooterBot::OnMovementModeChanged:
// Ensures FallDamageCurve (+0xFB0) is NEVER dereferenced as null on landing (prevents 0x000000A8 crash).
void GuardBotOnMovementModeChanged(void* botPawn);

// Post-Tick animation fidelity hook for AShooterBot::Tick (runs AFTER AShooterCharacter::Tick 0x00BED691):
// Defeats the 50m URO overwrite on Mesh/HeadMesh/Weapon3P and keeps MovementMode synced to AnimInstance.
void PostBotTick(void* botPawn);

// Corpse ragdoll / dismemberment mesh restorer (runs immediately after TakeDamage & on dead Tick):
// Forces LOD0 (1) on dismembered GoreMesh (prevents LOD2/LOD3 seam-welding limb stretch at any distance),
// restores Auto LOD (0) on intact ragdolls, and resets VisAnimOpt/TickInterval/URO/PauseFlags for instant refresh.
void RestoreCorpseMeshForRagdoll(void* botPawn);

// Teleport a freshly deployed pawn onto walkable ground next to `pos` (spawn actor location).
// Uses native UWorld::LineTraceSingleByChannel + AActor::K2_SetActorLocation(bTeleport). Returns true on success.
bool PlaceActorNear(void* actor, const float* pos, int attempt);

// Live configuration handle (for future panel / tuning).
Config& GetConfig();

// Shared read-only battlefield queries for HLLTank (avoids duplicate sector/infantry scans).
struct InfantryCluster {
    float   x = 0.0f, y = 0.0f, z = 0.0f;
    uint8_t team  = 0;
    int32_t count = 0;
};
enum class AtkPlaybook : uint8_t {
    MassedWave      = 0, // Stage & gather outside objective, then synchronized surge
    FireAndManeuver = 1, // Base-of-fire suppression squads + flank assault squads
    ArmorSpearhead  = 2, // Infantry escort friendly attacking tank on wings/rear-flanks
    MultiAxisPincer = 3, // Multi-lane split pressure + enemy GR hunt
};

enum class DefPlaybook : uint8_t {
    ForwardScreen      = 0, // 4-layer forward defense-in-depth (55-115m out along enemyApproachDir)
    ArmorAnchorDefense = 1, // Infantry screen defending tank's forward-flanks (25-60m)
    ActiveCounterPush  = 2, // Strike squads push 90-160m outward to disrupt staging & dismantle enemy GRs
    DispersedElastic   = 3, // Post-impact lateral scatter & regroup after actual enemy bombing/heavy casualties
};

enum class FireIntentKind : uint8_t {
    None               = 0,
    PrepAssault        = 1,
    ClearForwardScreen = 2,
    EmergencyDefend    = 3,
    DisruptStaging     = 4,
    EliminateArmor     = 5,
    Opportunistic      = 6,
};

struct CommanderFireIntent {
    FireIntentKind kind             = FireIntentKind::None;
    uint8_t        preferredStrike  = 0; // 1=BombingRun, 2=ArtilleryBarrage, 3=PrecisionStrike, 4=StrafingRun
    uint8_t        fallbackStrike   = 0;
    float          urgency          = 0.0f; // 0..1
    bool           hasFocus         = false;
    float          focusPos[3]      = {0.0f, 0.0f, 0.0f};
    float          focusRadiusCm    = 8000.0f;
    bool           allowDangerClose = false; // Relax bot-only FF ratio during EmergencyDefend (NEVER human FF!)
};

struct AirStrikeNotice {
    uint8_t team          = 0;
    uint8_t strikeKind    = 0; // 1=Bomb, 2=Arty, 3=Precision, 4=Strafe
    float   centerX       = 0.0f;
    float   centerY       = 0.0f;
    float   yawRad        = 0.0f;
    float   halfLenCm     = 8500.0f;
    float   halfWidthCm   = 2200.0f;
    float   orderedAt     = 0.0f;
    float   impactStartAt = 0.0f;
    float   impactEndAt   = 0.0f;
};

struct TeamBattleIntel {
    bool    valid               = false;
    bool    isOffensive         = false;
    uint8_t activeObjSector     = 255;
    uint8_t defSector           = 255;
    uint8_t atkSector           = 255;
    float   objPos[3]           = {0.0f, 0.0f, 0.0f};
    float   defPos[3]           = {0.0f, 0.0f, 0.0f};
    float   enemyApproachPos[3] = {0.0f, 0.0f, 0.0f};
    float   enemyApproachYawDeg = 0.0f;
    int     mainPushLane        = 0;
    bool    defUrgent           = false;
    bool    atkCharge           = false;
    uint8_t defAlertLevel       = 0; // 0=Normal, 1=Contested, 2=Critical
    uint8_t atkPlaybook         = 0; // AtkPlaybook
    uint8_t defPlaybook         = 0; // DefPlaybook
    bool    wantArmorSpearhead  = false;
    bool    wantArmorDefense    = false;
};
TeamBattleIntel     GetTeamBattleIntel(uint8_t team);
CommanderFireIntent GetCommanderFireIntent(uint8_t team);
void                NotifyAirStrikeOrdered(const AirStrikeNotice& notice);
int  GetGovernorLevel();
void GetSigTierCounts(int outCounts[4]);
int  GetUroEnabledCount();
int  GetInfantryClusters(uint8_t team, InfantryCluster* outClusters, int maxClusters);
int  GetActiveEnemyGarrisons(uint8_t myTeam, float outXY[][2], int maxOut);
bool GetTeamEscortPoint(uint8_t team, float* outPos3);
bool GetTeamObjectivePoint(uint8_t team, float* outPos3, uint8_t* outSectorIdx = nullptr);
bool GetHumanPosition(float* outPos3);
bool IsSmokeBlockingSegment(const float* a3, const float* b3);

// Lightweight stats & overnight KPI telemetry for diagnostics / uninstall log.
struct Stats {
    int64_t ticks           = 0;
    int64_t nativeVaults    = 0;
    int64_t vaultStops      = 0;
    int64_t bypassTriggers  = 0;
    int64_t unstuckFixes    = 0;
    int64_t stuckRedeploys  = 0;
    int64_t navFails        = 0;
    int64_t vaultFails      = 0;
    int64_t zDrops          = 0;
    int64_t animRebinds     = 0;
    int64_t fallbackClimbs  = 0;
    int64_t astarSolves     = 0;
    int64_t shotsTriggered  = 0;
    int64_t moveNoneBlocked = 0;
    int64_t feetFixes       = 0;
    int64_t coverFound      = 0;
    int64_t smokesThrown    = 0;
    int64_t smokeSuppress   = 0;
    int64_t mgSuppShots     = 0;
    int64_t fragsThrown     = 0;
    int64_t fragFriendlyHits= 0;
    int64_t damageHits      = 0;
    int64_t humanNearHits   = 0;
    int64_t reactSamples    = 0;
    double  reactSumSec     = 0.0;
    int64_t combatSamples   = 0;
    int64_t combatStand     = 0;
    int64_t combatCrouch    = 0;
    int64_t combatProne     = 0;
    int64_t combatInCover   = 0;
    int64_t nnSamples       = 0;
    double  nnDistSumCm     = 0.0;
    int64_t clumpEvents     = 0;
    int64_t stanceFlips     = 0;
    int64_t proneExitsTotal = 0;
    int64_t shortProneExits = 0;
    int64_t atShots         = 0;
    int64_t atHits          = 0;
    int64_t atMisses        = 0;
    int64_t atReloads       = 0;
    int64_t botReloads      = 0;
    int64_t botDrySwaps     = 0;
    int64_t defNnSamples    = 0;
    double  defNnDistSumCm  = 0.0;
    int32_t lastAtkInCircle = 0;
    int64_t sqAlignSamples  = 0;
    int64_t sqAligned       = 0;
    int64_t autoSuppShots   = 0;
    int64_t semiShots       = 0;
    int64_t autoShots       = 0;
    int64_t mgBurstCount    = 0;
    int64_t mgBurstRounds   = 0;
    int64_t autoBurstCount  = 0;
    int64_t autoBurstRounds = 0;
    int32_t sectorFlips     = 0;
    float   maxHumanSpdCms  = 0.0f;
    int32_t activeSmokes    = 0;
    int32_t navTiles        = 0;
    int32_t navAgents       = 0;
    int32_t lastActiveBots  = 0;
    uint64_t moonwalkTicks  = 0;
};
const Stats& GetStats();

} // namespace HLLAI
