#pragma once

// =============================================================================
// HLLTank Armored Battle Director & Shared Blackboard (2Hz + <=12 ray/frame)
//
// Coordinates friendly armor per team with:
//   - Shared ArmorBlackboard (tanks, strongpoint, escort, top-8 enemy InfantryClusters)
//   - Async Incremental Hull-Down Anchor Cache (up to 5 anchors/sector, <=12 rays/frame,
//     0 rays/frame once >=3 anchors cached!)
//   - Exclusive per-tank role & anchor slot assignment (Support / Duel / Flank / Evade)
//   - Bidirectional Armor Balance Director (armor_balance.txt IPC with Lua)
// =============================================================================

#include "tank_platform.h"
#include "ai_engine.h"
#include <vector>

namespace HLLTank {

constexpr int kMaxAnchorsPerSector = 32;
constexpr int kMaxEnemyClusters    = 8;

enum class ArmorRole : uint8_t {
    Support = 0, // Overwatch best anchor, support friendly push with HE on enemy clusters
    Duel    = 1, // Engage enemy armor within TankRange or Hunter target
    Flank   = 2, // Rotate to alternate flank anchor after >14s no shots or blocked lanes
    Evade   = 3, // Brief reverse-to-cover / peek-and-shoot after taking armor damage
};

// Dynamic 3-tank per-team tactical slot:
//   TankIgnoreArmor=0: [0]=MainSupport, [1]=AntiArmor Duelist, [2]=MobileReserve
//   TankIgnoreArmor=1: [0]=MainSupport(HE), [1]=FlankSupport(HE), [2]=MobileReserve(HE) — zero armor targeting!
enum class ArmorSquadSlot : uint8_t {
    MainSupport      = 0,
    AntiArmorOrFlank = 1,
    MobileReserve    = 2,
};

struct TacticalAnchor {
    FVector pos{};
    float   groundNormalZ      = 1.0f;
    float   ridgeAdvCm         = 0.0f; // anchor.Z - obj.Z
    float   flankAngleDeg      = 0.0f; // signed angle off rear-to-obj axis (neg=left, pos=right)
    bool    hasObjArc          = false;
    float   preferredMaxDepDeg = -5.0f; // estimated required gun depression toward objective
    float   score              = 0.0f;
    bool    valid              = false;
    float   invalidatedUntil   = 0.0f;
};

struct ArmorBlackboard {
    uint8_t                team                = 0;
    bool                   hasObj              = false;
    FVector                objPos{};
    uint8_t                objSector           = 255;
    bool                   hasObjGridCenter    = false;
    FVector                objGridCenter{};
    float                  objSectorHalfCm     = 20000.0f;
    bool                   hasObjStripBounds   = false;
    float                  frontAxis[2]        = { 1.0f, 0.0f };
    FVector                objStripCenter{};
    float                  objStripHalfWidthCm = 56000.0f;
    int                    sectorsOwned[3]     = { 0, 0, 0 };
    float                  activeEnemyCapProg  = 0.0f;
    float                  activeMyCapProg     = 0.0f;
    bool                   hasOwnHQ            = false;
    FVector                ownHQPos{};
    bool                   hasEscort           = false;
    FVector                escortPos{};
    bool                   hasWatchPos         = false;
    FVector                watchPos{};
    float                  watchYawDeg         = 0.0f;
    bool                   isOffensive         = false;
    bool                   isDefendingTeam     = false;
    int                    mainPushLane        = 0;
    bool                   defUrgent           = false;
    bool                   atkCharge           = false;
    uint8_t                defAlertLevel       = 0;
    uint8_t                atkPlaybook         = 0;
    uint8_t                defPlaybook         = 0;
    bool                   wantArmorSpearhead  = false;
    bool                   wantArmorDefense    = false;
    HLLAI::InfantryCluster enemyClusters[kMaxEnemyClusters]{};
    int                    enemyClusterCount   = 0;
    TacticalAnchor         anchors[kMaxAnchorsPerSector]{};
    int                    anchorCount         = 0;
    TacticalAnchor         spgAnchor{};
    int                    activeFriendlyTanks = 0; // Regular tanks ONLY (SPGs strictly excluded!)
    int                    activeEnemyTanks    = 0; // Regular tanks ONLY (SPGs strictly excluded!)
    int                    activeFriendlySpgs  = 0;
    int                    activeEnemySpgs     = 0;
    bool                   hasInfFireReq       = false;
    FVector                infFireReqPos{};
};

struct ArmorCapCounts {
    int regularTeam[3] = { 0, 0, 0 };
    int regularGlobal  = 0;
    int spgTeam[3]     = { 0, 0, 0 };
    int spgGlobal      = 0;
};

struct ArmorOrder {
    ArmorRole      role              = ArmorRole::Support;
    ArmorSquadSlot squadSlot         = ArmorSquadSlot::MainSupport;
    int            anchorIdx         = -1;
    bool           hasAnchorPos      = false;
    FVector        anchorPos{};
    void*          priorityEnemyTank = nullptr;
    FVector        priorityThreatPos{};
    bool           hasThreatPos      = false;
    bool           hasWatchPos       = false;
    FVector        watchPos{};
    float          watchYawDeg       = 0.0f;
    bool           fallbackTransit   = false;
    int            preferredCluster  = -1; // index into blackboard.enemyClusters
    bool           isHunter          = false;
    void*          hunterTarget      = nullptr;
    bool           isSpgOrder        = false;
    bool           hasInfFireReq     = false;
    FVector        infFireReqPos{};
    uint32_t       orderRevision     = 0;
};

struct TankDirectorFeedback {
    void*   tankActor        = nullptr;
    uint8_t team             = 0;
    FVector pos{};
    float   pitchMinDeg      = -8.0f;
    float   noShotSec        = 0.0f;
    float   sinceLastShotSec = 1e9f; // real elapsed seconds since actual cannon/MG fire (never reset by Transit!)
    int     laneBlockedCount = 0;
    bool    tookHitRecently  = false;
    bool    stuckAtAnchor    = false;
    bool    hasEnemyArmorLos = false;
    bool    hasEnemyInArc    = false;
    void*   engagedEnemyTank = nullptr;
    int     curAnchorIdx     = -1;
    bool    hasCrew          = false;
    bool    hasHumanInside   = false;
    float   distToHumanCm    = 1e9f;
    int     consecHops       = 0;
    float   stallSec         = 0.0f;
    float   fwdSpeedCms      = 0.0f;
    uint8_t crewState        = 0;
    bool    hasMainCannon    = true;
    bool    requestRedeploy  = false;
    bool    isSpg            = false;
    TankWeightClass weightClass = TankWeightClass::Medium;
    float   spgMinRangeCm    = 10000.0f;
    float   spgMaxRangeCm    = 60000.0f;
};

// Pure Tank Battle Mode Director Plan (100% offline-testable, synced to Lua via tank_battle_plan.txt)
struct TankBattleTeamPlan {
    int   targetTanks = 5;     // Dynamic active tank cap for this team (1..maxCap, unlimited when maxCap==0)
    int   lightPct    = 20;    // Spawn weight % for Light/Recon tanks
    int   medPct      = 45;    // Spawn weight % for Medium tanks
    int   heavyPct    = 35;    // Spawn weight % for Heavy tanks (boosted up to 90% when underdog!)
    float respawnSec  = 18.0f; // Dynamic respawn cooldown (5s surge .. 32s dominant throttle)
    float dominance   = 0.0f;  // [-1.0 underdog .. +1.0 dominating]
    bool  surge       = false; // True when desperately behind -> immediate heavy counterattack wave
};

struct TankBattleInputs {
    int   baseTanksPerTeam   = 5;
    int   baseTanksTeam[3]   = { 0, 0, 0 }; // optional per-team override ([1]=Team1, [2]=Team2); 0 falls back to baseTanksPerTeam
    int   maxTanksPerTeam    = 0; // 0 = unlimited (player decides based on PC hardware), 1..999 = explicit per-team cap
    int   sectorsOwned[3]    = { 0, 2, 2 }; // [1]=Team1, [2]=Team2
    int   recentTankKills[3] = { 0, 0, 0 }; // rolling 180s tank kills scored by team
    int   livePower[3]       = { 0, 0, 0 }; // weighted live tank strength (Heavy=3, Med=2, Light=1)
    float enemyCapProg[3]    = { 0.0f, 0.0f, 0.0f }; // enemy capture progress on team's own defend sector
};

bool  IsTankInActiveCombat(const TankDirectorFeedback& fb,
                           const std::vector<CachedTank>& liveTanks,
                           bool tankBattleMode);

constexpr int kTankBattleFourGridWeight = 3; // Inside black-circle 4-grid block (2x2 grid = 400m x 400m): native strongpoint 3x weight!
constexpr int kTankBattleStripWeight    = 1; // Inside 2-col/2-row sector strip outside 4-grid: 1x base capture weight!

void  ComputeTankBattlePlans(const TankBattleInputs& in, TankBattleTeamPlan outPlans[3]);
bool  IsPointInSectorCaptureZone(const FVector& pos, bool hasGridCenter, const FVector& gridCenter,
                                 const FVector& strongpointPos, float halfExtentCm);
bool  IsPointInOrientedSectorStrip(const FVector& pos, const FVector& stripCenter,
                                   float frontX, float frontY, float halfDepthCm, float halfWidthCm);
int   ComputeTankBattleCaptureWeight(const FVector& pos, const FVector& fourGridCenter,
                                     const FVector& stripCenter, float frontX, float frontY,
                                     float halfDepthCm, float stripHalfWidthCm);
float ComputeTankBattleAnchorBonus(TankWeightClass weightClass, float flankAngleDeg, bool inSectorZone,
                                   bool inFourGrid = false);

// Pure offline-testable helpers (Req 1: SPG cap exclusion, max 1/faction, dynamic standoff; Req C: nose-first bias)
ArmorCapCounts ComputeArmorCapCounts(const std::vector<CachedTank>& liveTanks);
bool           CanTeamActivateSpg(bool spgEnabled, int activeTeamSpgs);
float          ComputeIdealSpgStandoffCm(float minRangeCm, float maxRangeCm, bool isDefending);
float          ComputeSpgRearYawRad(const FVector& objPos, bool hasOwnHQ, const FVector& ownHQPos,
                                    bool hasWatchPos, float watchYawDeg, uint8_t team);
bool           IsSpgCandidateSafeFromEnemyTanks(const FVector& candPos, uint8_t team,
                                                const std::vector<CachedTank>& liveTanks,
                                                float minEnemyTankDistCm = 35000.0f);
float          ComputeNoseFirstAnchorBias(const FVector& tankPos, const FVector& anchorPos, float watchYawDeg);

// ---------------------------------------------------------------------------
// Director Lifecycle & Per-Frame Update
// ---------------------------------------------------------------------------
void DirectorInit();
void DirectorReset();
void DirectorClearAllTanks();
void DirectorSetModDir(const wchar_t* modDirW);
void DirectorClearBalanceFile();
void DirectorClearRedeployFile();
void DirectorClearTankBattlePlanFile();
void DirectorOnTanksDisabled();

// Called every frame from HLLTank::Tick (lightweight: 2Hz blackboard/orders + <=12 rays/frame anchor cache).
void DirectorTick(void* world,
                  const std::vector<CachedTank>& liveTanks,
                  const std::vector<TankDirectorFeedback>& feedbacks,
                  float tankRangeCm,
                  bool enableArmorBalance,
                  float balanceScoreThresh,
                  bool tanksEnabled,
                  bool spgEnabled,
                  bool tankIgnoreArmor,
                  float now,
                  int64_t& outBalanceTriggers,
                  bool tankBattleMode = false,
                  int tankBattleBaseTanks = 5,
                  int tankBattleMaxTanks = 0,
                  int tankBattleBaseTanksTeam1 = 0,
                  int tankBattleBaseTanksTeam2 = 0);

// Read-only Blackboard & per-tank Order queries
const ArmorBlackboard& DirectorGetBlackboard(uint8_t team);
ArmorOrder             DirectorGetOrder(void* tankActor, uint8_t team, const FVector& fallbackPos);
void                   DirectorInvalidateAnchor(uint8_t team, int anchorIdx, float now, float durationSec = 45.0f);
void                   DirectorInvalidateSpgAnchor(uint8_t team, float now, float durationSec = 45.0f);
void                   DirectorRequestFlankRotation(void* tankActor, uint8_t team, int curAnchorIdx, float now);

// Combat kill tracking for Armor Balance Director & Hunter spawning
void  DirectorRegisterTank(void* tankActor, uint8_t team, float now);
void  DirectorReportTankKill(void* killerTank, float now);
void  DirectorReportInfantryKill(void* killerTank, float now);
float DirectorGetTankBalanceScore(void* tankActor);
bool  DirectorIsTankHunter(void* tankActor, void** outHunterTarget = nullptr);

} // namespace HLLTank
