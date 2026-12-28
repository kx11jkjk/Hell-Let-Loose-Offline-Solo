#pragma once

#include <cstdint>

namespace HLLTank {

struct Config {
    float tankRangeCm          = 30000.0f; // AP anti-armor engagement range (default 300m, 30..800m)
    float difficulty           = 1.0f;     // AI difficulty multiplier (0.4..2.0)
    bool  tanksEnabled         = true;     // Master AI tank crew/drive/fire/balance switch (solo.ini TanksEnabled)
    bool  enableArmorBalance   = true;     // Auto-spawn +1 counter heavy tank when one side dominates
    float balanceScoreThresh   = 6.0f;     // 150s rolling combat score trigger (default 6.0)
    bool  tankIgnoreArmor      = false;    // Ignore enemy tanks completely; focus on HE infantry support (solo.ini TankIgnoreArmor)
    bool  enabled              = true;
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
    float   maxStallSec     = 0.0f;
    float   maxFwdSpeedCms  = 0.0f;
    float   maxEngineRpm    = 0.0f;
};

// Verify all tank/seat/turret/weapon binary signatures at DLL startup.
bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...));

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

// Notify tank engine when enemy infantry takes damage/dies (used for HE hit confirmation & balance score).
void NotifyInfantryDamaged(uint8_t victimTeam, const float* victimPos3, bool killed);

Config& GetConfig();
const Stats& GetStats();

} // namespace HLLTank
