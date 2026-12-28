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

constexpr int kMaxAnchorsPerSector = 5;
constexpr int kMaxEnemyClusters    = 8;

enum class ArmorRole : uint8_t {
    Support = 0, // Overwatch best anchor, support friendly push with HE on enemy clusters
    Duel    = 1, // Engage enemy armor within TankRange or Hunter target
    Flank   = 2, // Rotate to alternate flank anchor after >14s no shots or blocked lanes
    Evade   = 3, // Brief reverse-to-cover / peek-and-shoot after taking armor damage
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
    int                    activeFriendlyTanks = 0;
    int                    activeEnemyTanks    = 0;
};

struct ArmorOrder {
    ArmorRole role              = ArmorRole::Support;
    int       anchorIdx         = -1;
    bool      hasAnchorPos      = false;
    FVector   anchorPos{};
    void*     priorityEnemyTank = nullptr;
    FVector   priorityThreatPos{};
    bool      hasThreatPos      = false;
    bool      hasWatchPos       = false;
    FVector   watchPos{};
    float     watchYawDeg       = 0.0f;
    bool      fallbackTransit   = false;
    int       preferredCluster  = -1; // index into blackboard.enemyClusters
    bool      isHunter          = false;
    void*     hunterTarget      = nullptr;
    uint32_t  orderRevision     = 0;
};

struct TankDirectorFeedback {
    void*   tankActor        = nullptr;
    uint8_t team             = 0;
    FVector pos{};
    float   pitchMinDeg      = -8.0f;
    float   noShotSec        = 0.0f;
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
};

// ---------------------------------------------------------------------------
// Director Lifecycle & Per-Frame Update
// ---------------------------------------------------------------------------
void DirectorInit();
void DirectorReset();
void DirectorClearAllTanks();
void DirectorSetModDir(const wchar_t* modDirW);
void DirectorClearBalanceFile();
void DirectorClearRedeployFile();
void DirectorOnTanksDisabled();

// Called every frame from HLLTank::Tick (lightweight: 2Hz blackboard/orders + <=12 rays/frame anchor cache).
void DirectorTick(void* world,
                  const std::vector<CachedTank>& liveTanks,
                  const std::vector<TankDirectorFeedback>& feedbacks,
                  float tankRangeCm,
                  bool enableArmorBalance,
                  float balanceScoreThresh,
                  bool tanksEnabled,
                  bool tankIgnoreArmor,
                  float now,
                  int64_t& outBalanceTriggers);

// Read-only Blackboard & per-tank Order queries
const ArmorBlackboard& DirectorGetBlackboard(uint8_t team);
ArmorOrder             DirectorGetOrder(void* tankActor, uint8_t team, const FVector& fallbackPos);
void                   DirectorInvalidateAnchor(uint8_t team, int anchorIdx, float now, float durationSec = 45.0f);
void                   DirectorRequestFlankRotation(void* tankActor, uint8_t team, int curAnchorIdx, float now);

// Combat kill tracking for Armor Balance Director & Hunter spawning
void  DirectorRegisterTank(void* tankActor, uint8_t team, float now);
void  DirectorReportTankKill(void* killerTank, float now);
void  DirectorReportInfantryKill(void* killerTank, float now);
float DirectorGetTankBalanceScore(void* tankActor);
bool  DirectorIsTankHunter(void* tankActor, void** outHunterTarget = nullptr);

} // namespace HLLTank
