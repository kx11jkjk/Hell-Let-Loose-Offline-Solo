#pragma once

#include <cstdint>

namespace HLLTank {

struct Config {
    float tankRangeCm          = 30000.0f; // AP anti-armor engagement range (default 300m, 30..800m)
    float difficulty           = 1.0f;     // AI difficulty multiplier (0.4..2.0)
    bool  tanksEnabled         = true;     // Master AI tank crew/drive/fire/balance switch (solo.ini TanksEnabled)
    bool  spgEnabled           = true;     // Independent AI SPG director/crew/fire switch (max 1/faction, solo.ini SpgEnabled)
    bool  enableArmorBalance   = true;     // Auto-spawn +1 counter heavy tank when one side dominates
    float balanceScoreThresh   = 6.0f;     // 150s rolling combat score trigger (default 6.0)
    bool  tankIgnoreArmor      = false;    // Ignore enemy tanks completely; focus on HE infantry support (solo.ini TankIgnoreArmor)
    bool    tankBattleMode           = false;    // Pure AI Tank Battle Mode: 0 AI infantry, dynamic armor director, blue/red sector capture
    int     tankBattleBaseTanks      = 5;        // Legacy base active tanks per team in Tank Battle Mode (1..999)
    int     tankBattleBaseTanksTeam1 = 5;        // Team 1 base active tanks in Tank Battle Mode (1..999)
    int     tankBattleBaseTanksTeam2 = 5;        // Team 2 base active tanks in Tank Battle Mode (1..999)
    int     tankBattleMaxTanks       = 0;        // Per-team tank cap in Tank Battle Mode (0 = unlimited, 1..999 = explicit cap)
    uint8_t tankBattleDifficulty = 1;        // 0=Easy (misses/turret/tracks), 1=Normal (mixed), 2=Hard (center-hull lock)
    bool    enabled              = true;
};

struct Stats {
    int64_t ticks           = 0;
    int32_t activeTanks     = 0;
    int32_t activeDrivers   = 0;
    int32_t activeGunners   = 0;
    int32_t humanHoldBrakes = 0;
    int64_t nativeApShots   = 0;
    int64_t nativeHeShots   = 0;
    int64_t totalShots      = 0;
    int64_t stillShots      = 0;
    int64_t reposCount      = 0;
    int64_t closeInRepos    = 0;
    int64_t apHits          = 0;
    int64_t apMisses        = 0;
    int64_t heHits          = 0;
    int64_t heMisses        = 0;
    int64_t heBlocked       = 0;
    int64_t laneRepos       = 0;
    int64_t apAimSamples    = 0;
    double  apAimErrSumDeg  = 0.0;
    float   lastApAimErrDeg = 0.0f;
    int64_t balanceTriggers = 0;
    int64_t friendlySkips   = 0;
    int64_t turretUpdates   = 0;
    int64_t turretUnjams    = 0;
    int64_t cannonFireFx    = 0;
    int64_t stuckEscapes    = 0;
    int64_t unstuckHops     = 0;
    int64_t coaxShots       = 0;
    int64_t hullMgShots     = 0;
    int64_t atPrioShots     = 0;
    int64_t opShots         = 0;
    int64_t softVehShots    = 0;
    int64_t coverHeShots    = 0;
    int64_t wallHeShots     = 0;
    int64_t waterDrownKills = 0;
    int32_t dirDriveActive  = 0;
    int64_t frontAlignSamples = 0;
    double  frontAlignErrSumDeg = 0.0;
    float   lastFrontAlignDeg = 0.0f;
    float   maxStallSec     = 0.0f;
    float   maxFwdSpeedCms  = 0.0f;
    float   maxEngineRpm    = 0.0f;
};

// Verify all tank/seat/turret/weapon binary signatures at DLL startup.
bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...));

// Bind native water depth callback (from dllmain.cpp EvaluateWaterAtPointNative).
using FnWaterDepthCb = bool(*)(void* world, float x, float y, float z, float& outDepthCm);
void SetWaterDepthCallback(FnWaterDepthCb fn);

// Set path to HLLBotFix mod folder (for armor_balance.txt IPC with Lua).
void SetModDir(const wchar_t* modDirW);

// Reset runtime state on map change / uninstall.
void Reset();

// Clear all tracked live tanks, crew/driver/FCS runtime state, and ArmorDirector
// balance/redeploy/cooldown state without altering TanksEnabled or any Config fields.
void ClearAllTanks();

// Called every ListenServer frame right after HLLAI::Tick.
void Tick(void* gameState, float deltaSeconds);

// Returns true if `pawn` is a freshly evicted tank crew bot awaiting Lua cleanup/re-seating.
bool IsEvictedCrewBot(const void* pawn);

// Called from Hook_Seat_CanEnter right after evicting an AI crew bot for human entry/switch.
void NotifyCrewBotEvicted(void* seat, void* evictedBot);

// Shared enemy tank query for native C++ AntiTank infantry bots (avoids duplicate GUObjectArray scans).
bool QueryEnemyTankForAT(uint8_t botTeam, const float* botPos3, float minDistCm, float maxDistCm,
                         void** outTankActor, float* outAimPos3, float* outDistCm);

// Shared read-only friendly armor snapshot for Infantry Playbook Director (ArmorSpearhead / ArmorAnchorDefense).
struct FriendlyTankInfo {
    void*   actor         = nullptr;
    float   pos[3]        = {0.0f, 0.0f, 0.0f};
    float   anchorPos[3]  = {0.0f, 0.0f, 0.0f};
    float   hullYawDeg    = 0.0f;
    float   fwdSpeedCms   = 0.0f;
    float   stallSec      = 0.0f;
    uint8_t crewState     = 0; // 0=Transit, 1=Anchor, 2=Engage, 3=Evade
    bool    hasAnchor     = false;
    bool    hasMainCannon = false;
    bool    isCombatReady = false;
};
int QueryFriendlyArmorState(uint8_t team, FriendlyTankInfo* outTanks, int maxTanks);

// Fast snapshot of all living crewed combat tank positions for a team (in Tank Battle Mode, includes SPGs & Recon too!).
int QueryLiveCombatTankPositions(uint8_t team, float (*outPos)[3], int maxOut, bool includeSpgs = false);

// Helper used by test-only repair verification (checks live crew & safe teleport).
bool HasLivingTankCrew(void* tankActor);
bool TeleportActorSimple(void* actor, float x, float y, float z);

// Notify tank engine when enemy infantry takes damage/dies (used for HE hit confirmation & balance score).
void NotifyInfantryDamaged(uint8_t victimTeam, const float* victimPos3, bool killed);

Config& GetConfig();
const Stats& GetStats();

} // namespace HLLTank
