// Offline regression tests for HLLTank (Reqs 1 & 6).
// Build with tank_fcs.cpp and armor_director.cpp (mocked platform/AI/Nav stubs; no game process needed):
//   g++ -O2 -std=c++17 -DRC_DISABLE_ASSERTS -Wall -Wextra -Wno-unused-parameter -Werror -fno-exceptions -fno-rtti -Isrc -o tank_behavior.exe src/tests/tank_behavior.cpp src/tank_fcs.cpp src/armor_director.cpp -lkernel32
#include "../tank_fcs.h"
#include "../armor_director.h"
#include "../ai_engine.h"
#include "../binary_profile.h"
#include "../nav_recast.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

// ---------------------------------------------------------------------------
// Deterministic Mock Layer for HLLAI, HLLNav, and HLLTank Platform Primitives
// ---------------------------------------------------------------------------
namespace {

struct MockPlatformState {
    float pitchMinDeg        = -8.0f;
    float pitchMaxDeg        = 20.0f;
    bool  clampYaw           = false;
    float yawLimitDeg        = 180.0f;
    float localYawDeg        = 0.0f;
    float localPitchDeg      = 0.0f;
    HLLTank::FQuat   hullQuat{};
    HLLTank::FVector hullPos{};

    HLLTank::TankWeaponState ws{};
    bool canFire             = true;
    bool blockMuzzleTrace    = false;
    bool blockAllTraces      = false;
    bool flatGroundTrace     = false;
    bool planeGroundTrace    = false;
    float hullCenterZOff     = 0.0f;
    float hullBoundsTopZOff  = 145.0f;

    int     loadCalls        = 0;
    int     unloadCalls      = 0;
    int     fireCalls        = 0;
    uint8_t lastLoadedAmmo   = 255;
    uint8_t lastUnloadedAmmo = 255;
    bool    lastFireHowitzer = false;
    HLLTank::FVector lastFireDir{};

    std::vector<HLLTank::FVector> friendlies;
    void* spgActorTag        = nullptr;

    HLLAI::Config          aiCfg{};
    HLLAI::TeamBattleIntel intel[3]{};
    bool                   hasObj[3]   = { false, false, false };
    float                  objPos[3][3]{};
    uint8_t                objSec[3]   = { 255, 255, 255 };
    bool                   hasEsc[3]   = { false, false, false };
    float                  escPos[3][3]{};
    std::vector<HLLAI::InfantryCluster> clusters[3];
    HLLAI::InfantryFireRequest infFireReq[3]{};
    HLLAI::TankAtHelpRequest   tankAtReq[3]{};

    void Reset() {
        *this = MockPlatformState{};
    }
};

MockPlatformState g_mock{};

} // namespace

namespace HLLAI {
Config& GetConfig() { return g_mock.aiCfg; }
TeamBattleIntel GetTeamBattleIntel(uint8_t team) {
    return (team == 1 || team == 2) ? g_mock.intel[team] : TeamBattleIntel{};
}
bool GetTeamObjectivePoint(uint8_t team, float* outPos3, uint8_t* outSectorIdx) {
    if ((team != 1 && team != 2) || !g_mock.hasObj[team]) return false;
    if (outPos3) std::memcpy(outPos3, g_mock.objPos[team], sizeof(float) * 3);
    if (outSectorIdx) *outSectorIdx = g_mock.objSec[team];
    return true;
}
bool GetTeamEscortPoint(uint8_t team, float* outPos3) {
    if ((team != 1 && team != 2) || !g_mock.hasEsc[team]) return false;
    if (outPos3) std::memcpy(outPos3, g_mock.escPos[team], sizeof(float) * 3);
    return true;
}
int GetInfantryClusters(uint8_t team, InfantryCluster* outClusters, int maxClusters) {
    if ((team != 1 && team != 2) || !outClusters || maxClusters <= 0) return 0;
    int n = 0;
    for (const auto& c : g_mock.clusters[team]) {
        if (n >= maxClusters) break;
        outClusters[n++] = c;
    }
    return n;
}
InfantryFireRequest GetInfantryFireRequest(uint8_t team, float now) {
    if (team != 1 && team != 2) return InfantryFireRequest{};
    const auto& r = g_mock.infFireReq[team];
    return (r.active && now < r.expiresAt) ? r : InfantryFireRequest{};
}
void PostTankAtHelpRequest(uint8_t team, const float tankPos[3], const float threatPos[3], float now) {
    if ((team != 1 && team != 2) || !tankPos || !threatPos) return;
    auto& r = g_mock.tankAtReq[team];
    r.active = true;
    std::memcpy(r.tankPos, tankPos, sizeof(float) * 3);
    std::memcpy(r.threatPos, threatPos, sizeof(float) * 3);
    r.expiresAt = now + 12.0f;
}
} // namespace HLLAI

namespace HLLNav {
bool ProjectToNavMesh(const Vec3&, float, float, Vec3&) { return false; }
bool HasConnectedPath(const Vec3&, const Vec3&, bool)  { return true; }
} // namespace HLLNav

namespace HLLTank {

void (*PlatformGetLogFn())(const char*, ...) { return nullptr; }
float Rand01() { return 0.5f; } // deterministic zero-bias spread
bool IsValidUObject(const void* obj) { return obj != nullptr; }
bool IsTankSpg(const void* tank, const void*) { return tank != nullptr && tank == g_mock.spgActorTag; }
bool IsTankAlive(const void* tank) { return tank != nullptr; }
bool HasAnyLivingOccupant(const void* tank) { return tank != nullptr; }

bool GetActorNameLower(void* actor, char* outBuf, size_t cap) {
    if (!outBuf || cap == 0) return false;
    std::snprintf(outBuf, cap, "%s", (actor == g_mock.spgActorTag) ? "bp_brummbar_test_c" : "bp_panther_test_c");
    return true;
}

void GetTankHullCenter(const void*, const FVector& fallbackPos, FVector& outCenter, float* outBoundsTopZ) {
    outCenter = { fallbackPos.X, fallbackPos.Y, fallbackPos.Z + g_mock.hullCenterZOff };
    if (outBoundsTopZ) *outBoundsTopZ = fallbackPos.Z + g_mock.hullBoundsTopZOff;
}

bool LineTraceSimple(void*, const FVector& start, const FVector& end,
                     const void*, const void*, FHitResult_UE425* outHit) {
    if (g_mock.blockAllTraces || g_mock.blockMuzzleTrace) {
        if (outHit) {
            outHit->Flags       = 1u;
            outHit->ImpactPoint = { (start.X + end.X) * 0.5f, (start.Y + end.Y) * 0.5f, (start.Z + end.Z) * 0.5f };
            outHit->ImpactNormal = { 0.0f, 0.0f, 1.0f };
        }
        return true;
    }
    if (g_mock.planeGroundTrace && start.Z > 0.0f && end.Z <= 0.0f) {
        const float denom = start.Z - end.Z;
        const float frac  = (denom > 1e-4f) ? (start.Z / denom) : 1.0f;
        const HLLTank::FVector ip{
            start.X + (end.X - start.X) * frac,
            start.Y + (end.Y - start.Y) * frac,
            0.0f
        };
        if (outHit) {
            outHit->Flags        = 1u;
            outHit->ImpactPoint  = ip;
            outHit->ImpactNormal = { 0.0f, 0.0f, 1.0f };
            outHit->Distance     = HLLTank::Dist3D(start, ip);
        }
        return true;
    }
    if (g_mock.flatGroundTrace && start.Z > 0.0f && end.Z <= 0.0f &&
        std::fabs(start.X - end.X) < 1.0f && std::fabs(start.Y - end.Y) < 1.0f) {
        if (outHit) {
            outHit->Flags        = 1u;
            outHit->ImpactPoint  = { start.X, start.Y, 0.0f };
            outHit->ImpactNormal = { 0.0f, 0.0f, 1.0f };
        }
        return true;
    }
    return false;
}

void ReadTankPitchLimits(const void*, float& outPitchMin, float& outPitchMax, const void*) {
    outPitchMin = g_mock.pitchMinDeg;
    outPitchMax = g_mock.pitchMaxDeg;
}

void ReadTurretYawLimits(const void*, bool& outClampYaw, float& outYawLimitDeg) {
    outClampYaw    = g_mock.clampYaw;
    outYawLimitDeg = g_mock.yawLimitDeg;
}

void ReadTankTurretRates(const void*, float& outYawRate, float& outPitchRate) {
    outYawRate   = 25.0f;
    outPitchRate = 15.0f;
}

void ReadTurretLocalAngles(const void*, float& outLocalYaw, float& outLocalPitch) {
    outLocalYaw   = g_mock.localYawDeg;
    outLocalPitch = g_mock.localPitchDeg;
}

uint8_t CanApplyTurretRot(void*, float, float) { return 1u; }
uint8_t StepTurretInterp(void*, float)         { return 1u; }

void UpdateTurretRotation(void*, const FTurretUpdate24& upd) {
    float ly = WrapDeg(upd.LocalYawDeg);
    if (g_mock.clampYaw) ly = ClampF(ly, -g_mock.yawLimitDeg, g_mock.yawLimitDeg);
    float lp = ClampF(WrapDeg(upd.LocalPitchDeg), g_mock.pitchMinDeg, g_mock.pitchMaxDeg);
    g_mock.localYawDeg   = Mod360(ly);
    g_mock.localPitchDeg = Mod360(lp);
}

bool QueryMuzzleState(void*, const FVector& tankPos, TankMuzzleState& outMuzzle) {
    const float ly = WrapDeg(g_mock.localYawDeg) * kDegRad;
    const float lp = WrapDeg(g_mock.localPitchDeg) * kDegRad;
    const float cp = std::cos(lp);
    const FVector localDir{ std::cos(ly) * cp, std::sin(ly) * cp, std::sin(lp) };
    outMuzzle.valid  = true;
    outMuzzle.origin = { tankPos.X, tankPos.Y, tankPos.Z + 185.0f };
    outMuzzle.dir    = QuatRotate(g_mock.hullQuat, localDir);
    return true;
}

TankWeaponState ReadWeaponState(void*) { return g_mock.ws; }
bool CanWeaponFire(void*)              { return g_mock.canFire; }

void LoadWeaponAmmo(void*, uint8_t ammoId) {
    g_mock.loadCalls++;
    g_mock.lastLoadedAmmo = ammoId;
    g_mock.ws.curAmmo     = ammoId;
    g_mock.ws.isLoading   = 1;
    g_mock.ws.isLoaded    = 0;
}

void UnloadWeaponAmmo(void*, uint8_t ammoId) {
    g_mock.unloadCalls++;
    g_mock.lastUnloadedAmmo = ammoId;
    g_mock.ws.isUnloading   = 1;
    g_mock.ws.isLoaded      = 0;
}

bool FireWeaponProjectile(void*, bool isMountedHowitzer, const FVector&, const FVector& dir, bool& outSimFxPlayed) {
    g_mock.fireCalls++;
    g_mock.lastFireHowitzer = isMountedHowitzer;
    g_mock.lastFireDir      = dir;
    g_mock.ws.isLoaded      = 0;
    g_mock.ws.fireCounter++;
    outSimFxPlayed          = true;
    return true;
}

void CollectFriendlyInfantryPositions(void*, uint8_t, std::vector<FVector>& outPos) {
    outPos = g_mock.friendlies;
}

} // namespace HLLTank

using namespace HLLTank;

// ---------------------------------------------------------------------------
// Test 1: SolveSpgArtilleryPitch (Normal & Inverted Modes, Clamping & Edges)
// ---------------------------------------------------------------------------
static void testSolveSpgArtilleryPitch() {
    // Normal mode (higher pitch = shorter range; lower pitch = longer range)
    SpgBallisticsProfile norm{};
    norm.minRangeCm      = 10000.0f;
    norm.maxRangeCm      = 60000.0f;
    norm.minPitchCalcDeg = 5.0f;
    norm.turPitchMinDeg  = -5.0f;
    norm.turPitchMaxDeg  = 45.0f;
    norm.invertedMode    = false;
    norm.valid           = true;

    const auto nMin = SolveSpgArtilleryPitch(10000.0f, norm);
    assert(nMin.inRange && std::abs(nMin.rangeT - 0.0f) < 1e-4f && std::abs(nMin.worldPitchDeg - 45.0f) < 1e-3f);

    const auto nMid = SolveSpgArtilleryPitch(35000.0f, norm);
    assert(nMid.inRange && std::abs(nMid.rangeT - 0.5f) < 1e-4f && std::abs(nMid.worldPitchDeg - 25.0f) < 1e-3f);

    const auto nMax = SolveSpgArtilleryPitch(60000.0f, norm);
    assert(nMax.inRange && std::abs(nMax.rangeT - 1.0f) < 1e-4f && std::abs(nMax.worldPitchDeg - 5.0f) < 1e-3f);

    // Out-of-range low & high clamp cleanly with inRange=false
    const auto nLow = SolveSpgArtilleryPitch(5000.0f, norm);
    assert(!nLow.inRange && std::abs(nLow.clampedDistCm - 10000.0f) < 1e-2f && std::abs(nLow.worldPitchDeg - 45.0f) < 1e-3f);

    const auto nHigh = SolveSpgArtilleryPitch(75000.0f, norm);
    assert(!nHigh.inRange && std::abs(nHigh.clampedDistCm - 60000.0f) < 1e-2f && std::abs(nHigh.worldPitchDeg - 5.0f) < 1e-3f);

    // Inverted mode with explicit invMinPitch / invMaxPitch (higher pitch = longer range)
    SpgBallisticsProfile inv = norm;
    inv.invertedMode   = true;
    inv.invMinPitchDeg = 2.0f;
    inv.invMaxPitchDeg = 32.0f;

    const auto iMin = SolveSpgArtilleryPitch(10000.0f, inv);
    assert(iMin.inRange && std::abs(iMin.worldPitchDeg - 2.0f) < 1e-3f);

    const auto iMid = SolveSpgArtilleryPitch(35000.0f, inv);
    assert(iMid.inRange && std::abs(iMid.worldPitchDeg - 17.0f) < 1e-3f);

    const auto iMax = SolveSpgArtilleryPitch(60000.0f, inv);
    assert(iMax.inRange && std::abs(iMax.worldPitchDeg - 32.0f) < 1e-3f);

    // Inverted mode with 0/0 defaults falls back to [max(turMin, minPitchCalc), turMax - 5]
    SpgBallisticsProfile invDef = norm;
    invDef.invertedMode   = true;
    invDef.invMinPitchDeg = 0.0f;
    invDef.invMaxPitchDeg = 0.0f;
    assert(std::abs(SolveSpgArtilleryPitch(10000.0f, invDef).worldPitchDeg - 5.0f) < 1e-3f);
    assert(std::abs(SolveSpgArtilleryPitch(60000.0f, invDef).worldPitchDeg - 40.0f) < 1e-3f);

    // Degenerate invalid range bounds
    SpgBallisticsProfile bad = norm;
    bad.maxRangeCm = bad.minRangeCm + 50.0f;
    assert(!SolveSpgArtilleryPitch(10000.0f, bad).inRange);

    std::puts("PASS: Req 1 SolveSpgArtilleryPitch (Normal, Inverted, defaults & out-of-range clamping)");
}

// ---------------------------------------------------------------------------
// Test 2: DecideTankAmmoAction (Req 6 Exhaustive Ammo State Machine)
// ---------------------------------------------------------------------------
static void testDecideTankAmmoAction() {
    TankShellProfile shells{};
    shells.apAmmoId      = 0;
    shells.heAmmoId      = 1;
    shells.apSpeedCm     = 93000.0f;
    shells.apGravScale   = 1.0f;
    shells.heSpeedCm     = 52000.0f;
    shells.heGravScale   = 1.15f;
    shells.hasDistinctAp = true;

    // 1. Enemy tank spotted with HE chambered -> NEVER unload! FireReady with HE ballistics!
    {
        TankWeaponState ws{ 1 /*HE*/, 1 /*loaded*/, 0, 0, 0 };
        const auto d = DecideTankAmmoAction(true, true, false, false, false, false, ws, shells);
        assert(d.action == TankAmmoAction::FireReady);
        assert(d.ammoId == 1 && d.firingChamberedAlt);
        assert(std::abs(d.ballisticSpeedCm - 52000.0f) < 1e-2f);
        assert(std::abs(d.ballisticGravScale - 1.15f) < 1e-3f);
    }

    // 2. Enemy tank spotted with Smoke/other round chambered -> STILL FireReady, NEVER unload!
    {
        TankWeaponState ws{ 2 /*Smoke*/, 1, 0, 0, 0 };
        const auto d = DecideTankAmmoAction(true, true, false, false, false, false, ws, shells);
        assert(d.action == TankAmmoAction::FireReady && d.ammoId == 2 && d.firingChamberedAlt);
    }

    // 3. Enemy tank spotted with AP chambered -> FireReady with AP ballistics
    {
        TankWeaponState ws{ 0 /*AP*/, 1, 0, 0, 0 };
        const auto d = DecideTankAmmoAction(true, true, false, false, false, false, ws, shells);
        assert(d.action == TankAmmoAction::FireReady && d.ammoId == 0 && !d.firingChamberedAlt);
        assert(std::abs(d.ballisticSpeedCm - 93000.0f) < 1e-2f);
    }

    // 4. Enemy tank spotted with empty breech (post-fire) -> Load AP!
    {
        TankWeaponState ws{ 1, 0 /*empty*/, 0, 0, 1 };
        const auto d = DecideTankAmmoAction(true, true, false, false, false, false, ws, shells);
        assert(d.action == TankAmmoAction::Load && d.ammoId == 0 && !d.firingChamberedAlt);
        assert(std::abs(d.ballisticSpeedCm - 93000.0f) < 1e-2f);
    }

    // 5. Busy loading or unloading -> None
    {
        TankWeaponState wsLoad{ 0, 0, 1, 0, 0 };
        TankWeaponState wsUnld{ 1, 0, 0, 1, 0 };
        assert(DecideTankAmmoAction(true, true, false, false, false, false, wsLoad, shells).action == TankAmmoAction::None);
        assert(DecideTankAmmoAction(true, true, false, false, false, false, wsUnld, shells).action == TankAmmoAction::None);
    }

    // 6. Infantry target: AP loaded -> Unload AP; empty -> Load HE; HE loaded -> FireReady HE
    {
        TankWeaponState wsAp{ 0, 1, 0, 0, 0 };
        const auto dUn = DecideTankAmmoAction(true, false, false, false, false, false, wsAp, shells);
        assert(dUn.action == TankAmmoAction::Unload && dUn.ammoId == 0);

        TankWeaponState wsEmpty{ 0, 0, 0, 0, 0 };
        const auto dLd = DecideTankAmmoAction(true, false, false, false, false, false, wsEmpty, shells);
        assert(dLd.action == TankAmmoAction::Load && dLd.ammoId == 1);

        TankWeaponState wsHe{ 1, 1, 0, 0, 0 };
        const auto dFr = DecideTankAmmoAction(true, false, false, false, false, false, wsHe, shells);
        assert(dFr.action == TankAmmoAction::FireReady && dFr.ammoId == 1 && !dFr.firingChamberedAlt);
    }

    // 7. Idle preloading: normal=AP, TankIgnoreArmor=HE (+unloads AP), SPG=HE (+unloads smoke)
    {
        TankWeaponState wsEmpty{ 0, 0, 0, 0, 0 };
        assert(DecideTankAmmoAction(false, false, false, false, false, false, wsEmpty, shells).ammoId == 0);
        assert(DecideTankAmmoAction(false, false, false, true,  false, false, wsEmpty, shells).ammoId == 1);
        assert(DecideTankAmmoAction(false, false, false, false, true,  false, wsEmpty, shells).ammoId == 1);
        assert(DecideTankAmmoAction(false, false, true,  false, false, false, wsEmpty, shells).ammoId == 1);

        TankWeaponState wsAp{ 0, 1, 0, 0, 0 };
        assert(DecideTankAmmoAction(false, false, false, true, false, false, wsAp, shells).action == TankAmmoAction::Unload);

        TankWeaponState wsSmoke{ 2, 1, 0, 0, 0 };
        assert(DecideTankAmmoAction(false, false, true, false, false, false, wsSmoke, shells).action == TankAmmoAction::Unload);
    }

    // 8. HE-only vehicle (hasDistinctAp=false): targeting armor with HE loaded -> FireReady, firingChamberedAlt=false
    {
        TankShellProfile heOnly = shells;
        heOnly.apAmmoId      = 0;
        heOnly.heAmmoId      = 0;
        heOnly.hasDistinctAp = false;
        TankWeaponState ws{ 0, 1, 0, 0, 0 };
        const auto d = DecideTankAmmoAction(true, true, true, false, false, false, ws, heOnly);
        assert(d.action == TankAmmoAction::FireReady && !d.firingChamberedAlt);
    }

    std::puts("PASS: Req 6 DecideTankAmmoAction (zero-unload armor fire, HE ballistics, post-fire AP reload & idle/SPG rules)");
}

// ---------------------------------------------------------------------------
// Test 3: Armor Cap Exclusion, Max-1 SPG Activation & Ideal SPG Standoff
// ---------------------------------------------------------------------------
static void testArmorCapExclusionAndSpgActivation() {
    std::vector<CachedTank> live;
    auto mk = [](uintptr_t id, uint8_t team, bool alive, bool isSpg) {
        CachedTank ct{};
        ct.actor = reinterpret_cast<void*>(id);
        ct.team  = team;
        ct.alive = alive;
        ct.isSpg = isSpg;
        return ct;
    };
    live.push_back(mk(0x1001, 1, true,  false)); // Team 1 regular #1
    live.push_back(mk(0x1002, 1, true,  false)); // Team 1 regular #2
    live.push_back(mk(0x1003, 1, true,  true));  // Team 1 SPG #1 (MUST NOT count in regular!)
    live.push_back(mk(0x1004, 1, false, false)); // Dead regular (ignored)
    live.push_back(mk(0x2001, 2, true,  false)); // Team 2 regular #1
    live.push_back(mk(0x2002, 2, true,  true));  // Team 2 SPG #1
    live.push_back(mk(0x2003, 2, false, true));  // Dead SPG (ignored)

    const ArmorCapCounts c = ComputeArmorCapCounts(live);
    assert(c.regularTeam[1] == 2 && c.regularTeam[2] == 1 && c.regularGlobal == 3);
    assert(c.spgTeam[1]     == 1 && c.spgTeam[2]     == 1 && c.spgGlobal     == 2);

    assert( CanTeamActivateSpg(true,  0));
    assert(!CanTeamActivateSpg(true,  1));
    assert(!CanTeamActivateSpg(true,  2));
    assert(!CanTeamActivateSpg(false, 0));
    assert(!CanTeamActivateSpg(false, 1));

    // Standoff stays safely inside [minRange, maxRange] for both short-range AVRE and long-range SPGs
    // Round 3: Attacking SPG stays at 78..88% of maxRange (498m for 600m SPG, 191m for 230m AVRE)!
    const float stdAtk = ComputeIdealSpgStandoffCm(10000.0f, 60000.0f, false);
    const float stdDef = ComputeIdealSpgStandoffCm(10000.0f, 60000.0f, true);
    assert(stdAtk >= 46000.0f && stdAtk <= 53000.0f);
    assert(stdDef >= 40000.0f && stdDef <= 50000.0f);

    const float avreAtk = ComputeIdealSpgStandoffCm(5000.0f, 23000.0f, false);
    assert(avreAtk >= 18000.0f && avreAtk <= 21000.0f);

    std::puts("PASS: Req 1 ComputeArmorCapCounts (SPG excluded), CanTeamActivateSpg (max 1/side) & ComputeIdealSpgStandoffCm");
}

// ---------------------------------------------------------------------------
// Test 4: Full StepFireControl End-to-End Req 6 Zero-Unload Verification
// ---------------------------------------------------------------------------
static void testStepFireControlReq6NoUnload() {
    g_mock.Reset();
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0x20000);
    void* dummyTurret = reinterpret_cast<void*>(0x20010);
    void* dummyCannon = reinterpret_cast<void*>(0x20020);
    void* enemyTank   = reinterpret_cast<void*>(0x30000);

    TankSeatInfo seats{};
    seats.turretComp        = dummyTurret;
    seats.mainCannon        = dummyCannon;
    seats.hasDriverBot      = true;
    seats.hasGunnerBot      = true;
    seats.isSpg             = false;
    seats.isMountedHowitzer = false;

    TankShellProfile shells{};
    shells.apAmmoId      = 0;
    shells.heAmmoId      = 1;
    shells.apSpeedCm     = 93000.0f; // fast AP
    shells.apGravScale   = 1.0f;
    shells.heSpeedCm     = 45000.0f; // much slower HE -> requires significantly higher ballistic elevation!
    shells.heGravScale   = 1.0f;
    shells.hasDistinctAp = true;

    // Chamber starts loaded with HE (id=1)!
    g_mock.ws = TankWeaponState{ 1, 1 /*isLoaded*/, 0, 0, 0 };
    g_mock.hullQuat = { 0.0f, 0.0f, 0.0f, 1.0f };

    FcsTargetInput tgt{};
    tgt.hasTarget       = true;
    tgt.isArmor         = true;
    tgt.targetActor     = enemyTank;
    tgt.aimPos          = { 30000.0f, 0.0f, 185.0f }; // 300m straight ahead
    tgt.tankIgnoreArmor = false;

    FcsState fcs{};
    FcsFireResult firedRes{};
    float now = 10.0f;
    for (int step = 0; step < 30; ++step) {
        now += 0.05f;
        const FcsFireResult r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ENG",
            0.0f, 0.0f, false, 1.4f, tgt, fcs, now, 0.05f);
        assert(g_mock.unloadCalls == 0); // NEVER unload when spotting an enemy tank!
        if (r.fired) {
            firedRes = r;
            break;
        }
    }

    assert(firedRes.fired);
    assert(firedRes.firedAtArmor);
    assert(!firedRes.firedAp); // Fired the chambered HE shell, NOT AP!
    assert(g_mock.fireCalls == 1 && !g_mock.lastFireHowitzer);
    assert(g_mock.unloadCalls == 0);

    // Verify ballistic solution actually used HE velocity (450m/s @ 300m -> ~0.415 deg pitch, vs AP 930m/s -> ~0.097 deg)
    const BallisticSolution expectedHe = SolveBallisticIntercept(
        { 0.0f, 0.0f, 185.0f }, tgt.aimPos, {}, shells.heSpeedCm, shells.heGravScale);
    const BallisticSolution expectedAp = SolveBallisticIntercept(
        { 0.0f, 0.0f, 185.0f }, tgt.aimPos, {}, shells.apSpeedCm, shells.apGravScale);
    const float firedPitchDeg = std::asin(ClampF(g_mock.lastFireDir.Z, -1.0f, 1.0f)) * kRadDeg;
    assert(std::fabs(firedPitchDeg - expectedHe.worldPitchDeg) < 0.08f);
    assert(std::fabs(firedPitchDeg - expectedAp.worldPitchDeg) > 0.20f);

    // Next step after nextLoadAt (breech is now empty): MUST load AP (id=0)!
    now += 0.20f;
    StepFireControl(dummyWorld, dummyGS, dummyTank, seats, shells,
                    { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ENG",
                    0.0f, 0.0f, false, 1.4f, tgt, fcs, now, 0.05f);
    assert(g_mock.unloadCalls == 0);
    assert(g_mock.loadCalls == 1 && g_mock.lastLoadedAmmo == shells.apAmmoId);

    // TankIgnoreArmor=1 still ignores enemy armor completely
    g_mock.ws = TankWeaponState{ 1, 1, 0, 0, 1 };
    tgt.tankIgnoreArmor = true;
    const FcsFireResult ign = StepFireControl(
        dummyWorld, dummyGS, dummyTank, seats, shells,
        { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
        0.0f, 0.0f, false, 1.4f, tgt, fcs, now + 2.0f, 0.05f);
    assert(!ign.fired && std::strcmp(fcs.dbgFireGate, "NOTGT") == 0);

    std::puts("PASS: Req 6 StepFireControl end-to-end (0 unloads, HE ballistics fired at armor, then AP loaded)");
}

// ---------------------------------------------------------------------------
// Test 5: Full StepFireControl SPG Indirect Fire & Casemate Yaw Alignment
// ---------------------------------------------------------------------------
static void testStepFireControlSpgIndirectAndCasemate() {
    g_mock.Reset();
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummySpg    = reinterpret_cast<void*>(0x40000);
    void* dummyTurret = reinterpret_cast<void*>(0x40010);
    void* dummyHow    = reinterpret_cast<void*>(0x40020);
    g_mock.spgActorTag = dummySpg;

    g_mock.pitchMinDeg = -5.0f;
    g_mock.pitchMaxDeg = 45.0f;
    g_mock.clampYaw    = true;
    g_mock.yawLimitDeg = 10.0f; // Casemate SPG (e.g. Brummbar / Bishop)
    g_mock.ws          = TankWeaponState{ 0, 1 /*loaded*/, 0, 0, 0 };

    TankSeatInfo seats{};
    seats.turretComp        = dummyTurret;
    seats.mainCannon        = dummyHow;
    seats.hasDriverBot      = true;
    seats.hasGunnerBot      = true;
    seats.isSpg             = true;
    seats.isMountedHowitzer = true;

    TankShellProfile shells{};
    shells.apAmmoId      = 0;
    shells.heAmmoId      = 0;
    shells.hasDistinctAp = false;

    SpgBallisticsProfile spgProf{};
    spgProf.minRangeCm      = 10000.0f;
    spgProf.maxRangeCm      = 60000.0f;
    spgProf.minPitchCalcDeg = 5.0f;
    spgProf.turPitchMinDeg  = -5.0f;
    spgProf.turPitchMaxDeg  = 45.0f;
    spgProf.maxTerrainGrad  = 15.0f;
    spgProf.clampYaw        = true;
    spgProf.yawLimitDeg     = 10.0f;
    spgProf.invertedMode    = false;
    spgProf.valid           = true;

    FcsTargetInput tgt{};
    tgt.hasTarget     = true;
    tgt.isArmor       = false;
    tgt.isSpgIndirect = true;
    tgt.spgProf       = spgProf;
    tgt.aimPos        = { 25000.0f, 25000.0f, 0.0f }; // ~353.5m at +45 deg world yaw (outside +/-10 deg casemate arc!)
    tgt.heSoldierPos  = tgt.aimPos;

    // 1. Off-arc casemate target -> requests hull align, gates on YLIM, NEVER false turret-unjams!
    FcsState fcs{};
    g_mock.hullQuat = { 0.0f, 0.0f, 0.0f, 1.0f }; // facing +X (0 deg)
    float now = 10.0f;
    for (int i = 0; i < 15; ++i) {
        now += 0.05f;
        const FcsFireResult r = StepFireControl(
            dummyWorld, dummyGS, dummySpg, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.4f, tgt, fcs, now, 0.05f);
        assert(!r.fired);
        assert(r.requestHullAlignYaw && std::fabs(WrapDeg(r.hullAlignYawDeg - 45.0f)) < 0.5f);
        assert(std::strcmp(fcs.dbgFireGate, "YLIM") == 0);
        assert(fcs.unjamStage == 0);
    }

    // 2. Align hull straight onto +45 deg, but tilt hull 18 deg (> maxTerrainGrad 15 deg) -> GRAD gate!
    tgt.aimPos       = { 35000.0f, 0.0f, 0.0f }; // straight ahead +X
    tgt.heSoldierPos = tgt.aimPos;
    const float tiltRad = 18.0f * kDegRad * 0.5f;
    g_mock.hullQuat = { std::sin(tiltRad), 0.0f, 0.0f, std::cos(tiltRad) }; // 18 deg roll
    const FcsFireResult gradRes = StepFireControl(
        dummyWorld, dummyGS, dummySpg, seats, shells,
        { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
        0.0f, 0.0f, false, 1.4f, tgt, fcs, now + 0.05f, 0.05f);
    assert(!gradRes.fired && std::strcmp(fcs.dbgFireGate, "GRAD") == 0);

    // 3. Level hull: Round 4 removes friendly-fire FSKP blocking -> SPG fires via MountedHowitzer even with friendlies nearby!
    g_mock.hullQuat = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_mock.friendlies = { { 35000.0f, 1500.0f, 0.0f } };
    FcsFireResult spgFire{};
    for (int i = 0; i < 20; ++i) {
        now += 0.05f;
        const FcsFireResult r = StepFireControl(
            dummyWorld, dummyGS, dummySpg, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.4f, tgt, fcs, now, 0.05f);
        assert(!r.requestFskpSkip);
        if (r.fired) { spgFire = r; break; }
    }
    assert(spgFire.fired && spgFire.firedSpg && g_mock.fireCalls == 1 && g_mock.lastFireHowitzer);
    g_mock.friendlies.clear();

    // 4. Out-of-range target (>600m) -> RNG gate!
    g_mock.ws.isLoaded = 1;
    tgt.aimPos = { 70000.0f, 0.0f, 0.0f };
    now += 9.0f;
    const FcsFireResult rngRes = StepFireControl(
        dummyWorld, dummyGS, dummySpg, seats, shells,
        { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
        0.0f, 0.0f, false, 1.4f, tgt, fcs, now, 0.05f);
    assert(!rngRes.fired && std::strcmp(fcs.dbgFireGate, "RNG") == 0);

    std::puts("PASS: Req 1 + Round 4 StepFireControl SPG (casemate YLIM+align, GRAD, zero-FSKP MountedHowitzer fire & RNG)");
}

// ---------------------------------------------------------------------------
// Test 6: DirectorTick SPG Cap Exclusion, Independence & Redeploy Regression
// ---------------------------------------------------------------------------
static void testDirectorSpgCapExclusionAndRedeploy() {
    g_mock.Reset();
    DirectorReset();

    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    wchar_t modDir[MAX_PATH]{};
    std::swprintf(modDir, MAX_PATH, L"%ls\\hllbotfix_tank_behavior_test", tmpDir);
    CreateDirectoryW(modDir, nullptr);
    DirectorSetModDir(modDir);

    void* dummyWorld = reinterpret_cast<void*>(0x10000);
    void* reg1a      = reinterpret_cast<void*>(0x50001);
    void* reg1b      = reinterpret_cast<void*>(0x50002);
    void* spg1       = reinterpret_cast<void*>(0x50003);
    void* reg2a      = reinterpret_cast<void*>(0x50004);
    void* spg2       = reinterpret_cast<void*>(0x50005);
    g_mock.spgActorTag = spg1;

    g_mock.hasObj[1] = true;
    g_mock.objPos[1][0] = 0.0f; g_mock.objPos[1][1] = 0.0f; g_mock.objPos[1][2] = 0.0f;
    g_mock.objSec[1] = 2;
    g_mock.hasEsc[1] = true;
    g_mock.escPos[1][0] = -20000.0f; g_mock.escPos[1][1] = 0.0f; g_mock.escPos[1][2] = 0.0f;
    g_mock.intel[1].valid = true;
    g_mock.intel[1].objPos[0] = 0.0f;
    g_mock.intel[1].enemyApproachPos[0] = 25000.0f;
    g_mock.flatGroundTrace = true;

    std::vector<CachedTank> live;
    auto mkTank = [](void* a, uint8_t team, FVector pos, bool isSpg) {
        CachedTank ct{};
        ct.actor = a; ct.team = team; ct.pos = pos; ct.alive = true; ct.isSpg = isSpg;
        return ct;
    };
    live.push_back(mkTank(reg1a, 1, { -18000.0f,  2000.0f, 0.0f }, false));
    live.push_back(mkTank(reg1b, 1, { -19000.0f, -2000.0f, 0.0f }, false));
    live.push_back(mkTank(spg1,  1, { -72000.0f,     0.0f, 0.0f }, true)); // 720m behind obj (>600m maxRange!)
    live.push_back(mkTank(reg2a, 2, {  22000.0f,     0.0f, 0.0f }, false));
    live.push_back(mkTank(spg2,  2, {  34000.0f,     0.0f, 0.0f }, true));

    TankDirectorFeedback fbSpg{};
    fbSpg.tankActor     = spg1;
    fbSpg.team          = 1;
    fbSpg.pos           = { -72000.0f, 0.0f, 0.0f };
    fbSpg.hasCrew       = true;
    fbSpg.hasHumanInside = false;
    fbSpg.distToHumanCm = 50000.0f;
    fbSpg.isSpg         = true;
    fbSpg.spgMinRangeCm = 10000.0f;
    fbSpg.spgMaxRangeCm = 60000.0f;

    // Register SPG at t=1.0f (must set spawnedAt without binding hunter!)
    DirectorRegisterTank(spg1, 1, 1.0f);
    assert(!DirectorIsTankHunter(spg1));

    // Step DirectorTick with TanksEnabled=false, SpgEnabled=true (independent!)
    // Cache SPG anchor (~340m behind obj) and accumulate >=25s out-of-range past 18s minAge!
    int64_t balTriggers = 0;
    std::vector<TankDirectorFeedback> fbs{ fbSpg };
    for (int t = 2; t <= 55; ++t) {
        DirectorTick(dummyWorld, live, fbs, 30000.0f, true, 6.0f,
                     false /*tanksEnabled*/, true /*spgEnabled*/, false,
                     static_cast<float>(t), balTriggers);
    }
    assert(balTriggers == 0); // ArmorBalance never triggers when TanksEnabled=false

    // Strictly separate counts: Team 1 has 2 regular tanks + 1 SPG; Team 2 has 1 regular tank + 1 SPG
    const auto& bb1 = DirectorGetBlackboard(1);
    assert(bb1.activeFriendlyTanks == 2 && bb1.activeEnemyTanks == 1);
    assert(bb1.activeFriendlySpgs  == 1 && bb1.activeEnemySpgs  == 1);
    assert(bb1.spgAnchor.valid);

    // SPG received a dedicated SPG Support order while TanksEnabled=false
    const ArmorOrder ord = DirectorGetOrder(spg1, 1, fbSpg.pos);
    assert(ord.isSpgOrder && ord.role == ArmorRole::Support && !ord.isHunter && ord.hasAnchorPos);

    // Verify armor_redeploy.txt was written for spg_reposition AND carries objective goalPos (0,0,0),
    // NOT bb.spgAnchor.pos (-34000,0,0) which would double-offset Lua spgFirePoint to -680m!
    wchar_t redepPath[MAX_PATH]{};
    std::swprintf(redepPath, MAX_PATH, L"%ls\\armor_redeploy.txt", modDir);
    FILE* fp = _wfopen(redepPath, L"rb");
    assert(fp != nullptr);
    char line[256]{};
    assert(std::fgets(line, sizeof(line), fp) != nullptr);
    std::fclose(fp);
    unsigned seq = 0, team = 0;
    char actorNm[128]{}, reason[64]{};
    float rx = 99999.0f, ry = 99999.0f, rz = 99999.0f;
    assert(std::sscanf(line, "%u|%u|%127[^|]|%f|%f|%f|%63s", &seq, &team, actorNm, &rx, &ry, &rz, reason) == 7);
    assert(team == 1u && std::strcmp(reason, "spg_reposition") == 0);
    assert(std::fabs(rx - 0.0f) < 5.0f && std::fabs(ry - 0.0f) < 5.0f);

    DirectorClearRedeployFile();
    DirectorClearBalanceFile();
    RemoveDirectoryW(modDir);
    std::puts("PASS: Req 1 DirectorTick (SPG cap exclusion, TanksEnabled=0 independence & SPG redeploy goalPos)");
}

// ---------------------------------------------------------------------------
// Test 7: Civil War & Custom Faction Armor Keying Strictly by Team (1 vs 2)
// ---------------------------------------------------------------------------
static void testCivilWarAndCustomFactionArmorTeamKeying() {
    g_mock.Reset();
    DirectorReset();

    void* dummyWorld = reinterpret_cast<void*>(0x10000);
    void* dummyGS    = reinterpret_cast<void*>(0x10010);
    void* t1TankA    = reinterpret_cast<void*>(0x60001);
    void* t1TankB    = reinterpret_cast<void*>(0x60002);
    void* t1Spg      = reinterpret_cast<void*>(0x60003);
    void* t2TankA    = reinterpret_cast<void*>(0x60004);
    void* t2TankB    = reinterpret_cast<void*>(0x60005);
    void* t2Spg      = reinterpret_cast<void*>(0x60006);

    // Civil War scenario (e.g., US vs US or GER vs GER): identical tank/SPG archetypes on BOTH teams.
    // Director caps, blackboards, and FCS targeting MUST remain strictly keyed by team (1 vs 2).
    std::vector<CachedTank> live;
    auto mk = [](void* a, uint8_t team, FVector pos, bool isSpg) {
        CachedTank ct{};
        ct.actor = a; ct.team = team; ct.pos = pos; ct.alive = true; ct.isSpg = isSpg;
        return ct;
    };
    live.push_back(mk(t1TankA, 1, { -15000.0f,  1000.0f, 0.0f }, false));
    live.push_back(mk(t1TankB, 1, { -16000.0f, -1000.0f, 0.0f }, false));
    live.push_back(mk(t1Spg,   1, { -32000.0f,     0.0f, 0.0f }, true));
    live.push_back(mk(t2TankA, 2, {  15000.0f,  1000.0f, 0.0f }, false));
    live.push_back(mk(t2TankB, 2, {  16000.0f, -1000.0f, 0.0f }, false));
    live.push_back(mk(t2Spg,   2, {  32000.0f,     0.0f, 0.0f }, true));

    const ArmorCapCounts caps = ComputeArmorCapCounts(live);
    assert(caps.regularTeam[1] == 2 && caps.regularTeam[2] == 2 && caps.regularGlobal == 4);
    assert(caps.spgTeam[1]     == 1 && caps.spgTeam[2]     == 1 && caps.spgGlobal     == 2);
    assert(!CanTeamActivateSpg(true, caps.spgTeam[1]) && !CanTeamActivateSpg(true, caps.spgTeam[2]));

    for (uint8_t tm = 1; tm <= 2; ++tm) {
        g_mock.hasObj[tm] = true;
        g_mock.objPos[tm][0] = 0.0f; g_mock.objPos[tm][1] = 0.0f; g_mock.objPos[tm][2] = 0.0f;
        g_mock.objSec[tm] = 2;
        g_mock.intel[tm].valid = true;
        g_mock.intel[tm].objPos[0] = 0.0f;
        g_mock.intel[tm].enemyApproachPos[0] = (tm == 1) ? 20000.0f : -20000.0f;
    }

    int64_t balTriggers = 0;
    std::vector<TankDirectorFeedback> emptyFbs;
    DirectorTick(dummyWorld, live, emptyFbs, 30000.0f, true, 6.0f, true, true, false, 10.0f, balTriggers);
    const auto& bb1 = DirectorGetBlackboard(1);
    const auto& bb2 = DirectorGetBlackboard(2);
    assert(bb1.activeFriendlyTanks == 2 && bb1.activeEnemyTanks == 2);
    assert(bb1.activeFriendlySpgs  == 1 && bb1.activeEnemySpgs  == 1);
    assert(bb2.activeFriendlyTanks == 2 && bb2.activeEnemyTanks == 2);
    assert(bb2.activeFriendlySpgs  == 1 && bb2.activeEnemySpgs  == 1);

    // Team 1 and Team 2 identical-faction tanks engage each other cleanly via StepFireControl
    TankSeatInfo seats{};
    seats.turretComp = reinterpret_cast<void*>(0x60100);
    seats.mainCannon = reinterpret_cast<void*>(0x60108);
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;
    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1;
    shells.apSpeedCm = 93000.0f; shells.heSpeedCm = 52000.0f;
    shells.hasDistinctAp = true;

    for (uint8_t myTeam = 1; myTeam <= 2; ++myTeam) {
        g_mock.ws = TankWeaponState{ 0, 1, 0, 0, 0 };
        g_mock.localYawDeg = 0.0f;
        g_mock.localPitchDeg = 0.0f;
        g_mock.hullQuat = { 0.0f, 0.0f, 0.0f, 1.0f };
        FcsTargetInput tgt{};
        tgt.hasTarget   = true;
        tgt.isArmor     = true;
        tgt.targetActor = (myTeam == 1) ? t2TankA : t1TankA;
        tgt.aimPos      = { 25000.0f, 0.0f, 185.0f };
        FcsState fcs{};
        bool fired = false;
        float tNow = 20.0f;
        for (int s = 0; s < 25; ++s) {
            tNow += 0.05f;
            const FcsFireResult r = StepFireControl(
                dummyWorld, dummyGS, (myTeam == 1) ? t1TankA : t2TankA, seats, shells,
                { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, myTeam, "ENG",
                0.0f, 0.0f, false, 1.4f, tgt, fcs, tNow, 0.05f);
            if (r.fired && r.firedAtArmor && r.firedAp) { fired = true; break; }
        }
        assert(fired);
    }

    std::puts("PASS: Req 4c Civil War / custom-faction armor caps, blackboards & FCS strictly keyed by team (1 vs 2)");
}

// ---------------------------------------------------------------------------
// Test 8: Unified Steam + Epic PE Header Profile Classification (HLLBuild)
// ---------------------------------------------------------------------------
static void testDualBuildPeClassification() {
    using namespace HLLBuild;

    assert(ClassifyPeHeader(kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint) == Target::Steam);
    assert(ClassifyPeHeader(kEpicSizeOfImage,  kEpicTimeStamp,  kEpicEntryPoint)  == Target::Epic);
    assert(ClassifyPeHeader(kSteamSizeOfImage, kEpicTimeStamp,  kEpicEntryPoint)  == Target::Unknown);
    assert(std::strcmp(TargetName(Target::Steam),   "Steam")   == 0);
    assert(std::strcmp(TargetName(Target::Epic),    "Epic")    == 0);
    assert(std::strcmp(TargetName(Target::Unknown), "Unknown") == 0);

    alignas(16) uint8_t peBuf[0x200]{};
    const auto fill = [&](uint32_t lfanew, uint16_t magic, uint32_t soi, uint32_t ts, uint32_t ep) {
        std::memset(peBuf, 0, sizeof(peBuf));
        const uint16_t mz = 0x5A4Du;
        const uint32_t pe = 0x00004550u;
        std::memcpy(peBuf + 0x00, &mz, sizeof(mz));
        std::memcpy(peBuf + 0x3C, &lfanew, sizeof(lfanew));
        uint8_t* nt = peBuf + lfanew;
        std::memcpy(nt + 0x00, &pe, sizeof(pe));
        std::memcpy(nt + 0x08, &ts, sizeof(ts));
        std::memcpy(nt + 0x18, &magic, sizeof(magic));
        std::memcpy(nt + 0x28, &ep, sizeof(ep));
        std::memcpy(nt + 0x50, &soi, sizeof(soi));
    };

    const uintptr_t addr = reinterpret_cast<uintptr_t>(peBuf);
    fill(0x80u, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    assert(DetectModuleTarget(addr) == Target::Steam);

    fill(0xF8u, 0x020Bu, kEpicSizeOfImage, kEpicTimeStamp, kEpicEntryPoint);
    assert(DetectModuleTarget(addr) == Target::Epic);

    fill(0x80u, 0x010Bu, kEpicSizeOfImage, kEpicTimeStamp, kEpicEntryPoint); // PE32 rejected
    assert(DetectModuleTarget(addr) == Target::Unknown);
    assert(DetectModuleTarget(0u) == Target::Unknown);

    std::puts("PASS: Dual-build HLLBuild::ClassifyPeHeader & DetectModuleTarget (Steam, Epic, malformed)");
}

// ---------------------------------------------------------------------------
// Test 9: P2 Combined-Arms 3-Tank Role Split & TankIgnoreArmor=1 Strict Honor
// ---------------------------------------------------------------------------
static void testP2CombinedArmsSynergyAndTankIgnoreArmor() {
    using namespace HLLTank;
    g_mock.Reset();
    DirectorInit();
    DirectorReset();

    g_mock.hasObj[1] = true;
    g_mock.objPos[1][0] = 0.0f; g_mock.objPos[1][1] = 0.0f; g_mock.objPos[1][2] = 100.0f;
    g_mock.objSec[1] = 2;
    g_mock.intel[1].valid = true;
    g_mock.intel[1].objPos[0] = 0.0f; g_mock.intel[1].objPos[1] = 0.0f; g_mock.intel[1].objPos[2] = 100.0f;
    g_mock.intel[1].enemyApproachYawDeg = 0.0f;
    g_mock.infFireReq[1].active = true;
    g_mock.infFireReq[1].pos[0] = 8000.0f; g_mock.infFireReq[1].pos[1] = 2000.0f; g_mock.infFireReq[1].pos[2] = 100.0f;
    g_mock.infFireReq[1].priority = 60.0f;
    g_mock.infFireReq[1].expiresAt = 999.0f;

    int d1 = 1, d2 = 2, d3 = 3, de = 4;
    void* tA = &d1; void* tB = &d2; void* tC = &d3; void* tEnemy = &de;
    void* world = &d1;

    std::vector<CachedTank> live;
    auto mkLive = [](void* p, uint8_t tm, float x, float y) {
        CachedTank c{}; c.actor = p; c.team = tm; c.alive = true; c.pos = { x, y, 100.0f }; return c;
    };
    live.push_back(mkLive(tA, 1, -12000.0f, 0.0f));
    live.push_back(mkLive(tB, 1, -12000.0f, 3000.0f));
    live.push_back(mkLive(tC, 1, -12000.0f, -3000.0f));
    live.push_back(mkLive(tEnemy, 2, 18000.0f, 0.0f)); // 300m away (>140m close threat, within 800m TankRange)

    std::vector<TankDirectorFeedback> fbs;
    auto mkFb = [](void* p, uint8_t tm, float x, float y) {
        TankDirectorFeedback f{}; f.tankActor = p; f.team = tm; f.pos = { x, y, 100.0f }; f.hasCrew = true; return f;
    };
    fbs.push_back(mkFb(tA, 1, -12000.0f, 0.0f));
    fbs.push_back(mkFb(tB, 1, -12000.0f, 3000.0f));
    fbs.push_back(mkFb(tC, 1, -12000.0f, -3000.0f));

    int64_t balTrig = 0;
    // Case A: TankIgnoreArmor = FALSE -> Slot 0 stays Infantry Support (answers InfFireReq), Slot 1 = AntiArmor Duel!
    DirectorTick(world, live, fbs, 80000.0f, false, 6.0f, true, false, false, 10.0f, balTrig);
    const ArmorOrder oA0 = DirectorGetOrder(tA, 1, {});
    const ArmorOrder oB0 = DirectorGetOrder(tB, 1, {});
    const ArmorOrder oC0 = DirectorGetOrder(tC, 1, {});
    assert(oA0.squadSlot == ArmorSquadSlot::MainSupport && oA0.role == ArmorRole::Support && oA0.hasInfFireReq);
    assert(oB0.squadSlot == ArmorSquadSlot::AntiArmorOrFlank && oB0.role == ArmorRole::Duel && oB0.priorityEnemyTank == tEnemy);
    assert(oC0.squadSlot == ArmorSquadSlot::MobileReserve && oC0.role == ArmorRole::Flank && oC0.hasInfFireReq);

    // Case B: TankIgnoreArmor = TRUE -> Strictly ZERO armor targeting (no Duel, priorityEnemyTank==null),
    //         while ALL other synergy (MainSupport + FlankSupport + MobileReserve + InfFireReq) STILL runs!
    DirectorTick(world, live, fbs, 80000.0f, false, 6.0f, true, false, true, 12.0f, balTrig);
    const ArmorOrder oA1 = DirectorGetOrder(tA, 1, {});
    const ArmorOrder oB1 = DirectorGetOrder(tB, 1, {});
    const ArmorOrder oC1 = DirectorGetOrder(tC, 1, {});
    assert(oA1.role == ArmorRole::Support && oA1.priorityEnemyTank == nullptr && oA1.hasInfFireReq);
    assert(oB1.role == ArmorRole::Flank   && oB1.priorityEnemyTank == nullptr && oB1.hasInfFireReq);
    assert(oC1.role == ArmorRole::Support && oC1.priorityEnemyTank == nullptr && oC1.hasInfFireReq);

    std::puts("PASS: P2 Combined-Arms 3-tank role split, InfantryFireRequest & strict TankIgnoreArmor=1 synergy");
}

// ---------------------------------------------------------------------------
// Test 10: Req A — Coaxial MG, Driver Hull MG, Enemy AT Priority & No-Hull-Turn
// ---------------------------------------------------------------------------
static void testReqACoaxHullMgAndAtPriority() {
    g_mock.Reset();

    // 1. AT soldier gets +12000 priority bonus over standard infantry (even much closer regular soldier)
    const float scAtFar   = ScoreInfantryTarget(15000.0f, true,  15.0f, 1);
    const float scRegNear = ScoreInfantryTarget(3000.0f,  false,  0.0f, 1);
    const float scRegSame = ScoreInfantryTarget(15000.0f, false, 15.0f, 1);
    assert(std::fabs((scAtFar - scRegSame) - kAtPriorityBonus) < 1e-2f);
    assert(scAtFar > scRegNear + 5000.0f);

    // 2. Gunner weapon arbitration across all tactical regimes
    GunnerWeaponInput in{};
    in.hasCoaxMg             = true;
    in.hasMainCannon         = true;
    in.hasInfantryTarget     = true;
    in.infDistCm             = 9500.0f; // 95m
    in.infClusterCount       = 4;
    in.mainCannonLoaded      = true;
    in.mainCannonLoading     = false;
    in.mainCannonCooldownSec = 0.0f;
    in.heBlockedByFskp       = false;
    in.coaxFriendlyClear     = true;
    in.tankFwdSpeedCms       = 0.0f;

    // 2a. Active enemy armor (!TankIgnoreArmor) -> main cannon MUST stay on AP duel, NOT Coax!
    in.hasArmorTarget  = true;
    in.tankIgnoreArmor = false;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonAp);

    // 2b. TankIgnoreArmor=1 -> completely ignores enemy armor, fires HE at infantry cluster
    in.tankIgnoreArmor = true;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonHe);
    in.hasArmorTarget  = false;
    in.tankIgnoreArmor = false;

    // 2c. Main cannon reloading (3..8s reload window) -> zero downtime, immediately switches to Coax MG!
    in.mainCannonLoaded  = false;
    in.mainCannonLoading = true;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);

    // 2d. Main cannon loaded but on post-shot cooldown -> fires Coax MG in between!
    in.mainCannonLoaded      = true;
    in.mainCannonLoading     = false;
    in.mainCannonCooldownSec = 2.0f;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);
    in.mainCannonCooldownSec = 0.0f;

    // 2e. Round 4: Zero friendly-fire FSKP gating — dense cluster still fires MainCannonHe even if friendlies nearby!
    in.heBlockedByFskp   = true;
    in.coaxFriendlyClear = false;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonHe);
    in.heBlockedByFskp   = false;
    in.coaxFriendlyClear = true;

    // 2f. Close exposed/scattered infantry (8..130m, <=2 soldiers) or isolated AT (<=180m) -> Coax MG!
    in.infDistCm       = 6500.0f;
    in.infClusterCount = 1;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);

    in.infDistCm       = 16000.0f; // 160m isolated AT soldier
    in.infIsAntiTank   = true;
    in.infClusterCount = 1;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);

    // Dense 5-man cluster at 150m with loaded cannon -> still uses HE!
    in.infIsAntiTank   = false;
    in.infDistCm       = 15000.0f;
    in.infClusterCount = 5;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonHe);

    // 2g. Moving slowly (<250 cm/s) allows suppressive Coax MG bursts; fast movement (>=250 cm/s) disables Coax
    in.infDistCm         = 9000.0f;
    in.infClusterCount   = 2;
    in.tankFwdSpeedCms   = 180.0f;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);
    in.tankFwdSpeedCms   = 320.0f; // above 250 cm/s -> disables Coax, keeps main cannon HE ready
    in.mainCannonLoaded  = false;
    in.mainCannonLoading = true;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonHe);
    in.hasMainCannon     = false;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::Hold);
    in.hasMainCannon     = true;

    // 3. MG Burst controller: 0.6..1.2s burst, 0.3..0.5s pause, clean FX start/stop
    MgBurstState bs{};
    float t = 10.0f;
    auto b0 = StepMgBurstController(bs, true, 0.10f, t, 0.5f); // 0.9s burst, 0.4s pause
    assert(b0.wantFireRound && b0.wantStartFx && !b0.wantStopFx && bs.burstActive && bs.fxPlaying);
    assert(bs.burstEndAt >= t + 0.59f && bs.burstEndAt <= t + 1.21f);

    int roundsInBurst = 1;
    bool paused = false;
    for (int i = 0; i < 60; ++i) {
        t += 0.02f;
        auto br = StepMgBurstController(bs, true, 0.10f, t, 0.5f);
        if (br.wantFireRound) roundsInBurst++;
        if (br.wantStopFx) {
            paused = true;
            assert(!bs.burstActive && !bs.fxPlaying);
            assert(bs.nextBurstAt >= t + 0.29f && bs.nextBurstAt <= t + 0.51f);
            break;
        }
    }
    assert(paused && roundsInBurst >= 7 && roundsInBurst <= 11);

    // During pause window: zero rounds fired
    auto bMidPause = StepMgBurstController(bs, true, 0.10f, t + 0.15f, 0.5f);
    assert(!bMidPause.wantFireRound && !bMidPause.wantStartFx);

    // After pause window: resumes cleanly, then stops FX immediately on disengage
    auto bResume = StepMgBurstController(bs, true, 0.10f, bs.nextBurstAt + 0.02f, 0.5f);
    assert(bResume.wantFireRound && bResume.wantStartFx && bs.fxPlaying);
    auto bDisengage = StepMgBurstController(bs, false, 0.10f, bs.nextBurstAt + 0.10f, 0.5f);
    assert(!bDisengage.wantFireRound && bDisengage.wantStopFx && !bs.fxPlaying);

    // 4. Driver Hull MG gimbal cone (+-28 deg yaw, +-15 deg pitch, <=130m), friendly bullet safety & AT priority
    HullMgLimits lim{};
    lim.valid       = true;
    lim.maxYawDeg   = 30.0f; // clamped to <= 28 deg cone
    lim.minPitchDeg = -10.0f;
    lim.maxPitchDeg = 10.0f;
    const FVector muzzle{ 0.0f, 0.0f, 160.0f };
    const FQuat   hullIdentity{ 0.0f, 0.0f, 0.0f, 1.0f };

    assert( EvaluateHullMgCone(muzzle, hullIdentity, { 8000.0f,    0.0f, 160.0f }, lim).inCone);
    assert(!EvaluateHullMgCone(muzzle, hullIdentity, { 8000.0f, 6000.0f, 160.0f }, lim).inCone); // ~36.9 deg > 28 deg
    assert(!EvaluateHullMgCone(muzzle, hullIdentity, { 5000.0f,    0.0f, 2200.0f }, lim).inCone); // ~22 deg > 10 deg
    assert(!EvaluateHullMgCone(muzzle, hullIdentity, { 14500.0f,   0.0f, 160.0f }, lim).inCone); // 145m > 130m

    // Enemy list: [0] close regular at 40m, [1] AT at 105m (in cone), [2] AT at 90m (outside cone +45 deg), [3] AT at 60m (in cone, friendly nearby — Round 4 fires unconditionally!)
    std::vector<EnemyInfantryInfo> enemies;
    enemies.push_back({ reinterpret_cast<void*>(0xA1), {  4000.0f,   400.0f, 160.0f }, 0u, false });
    enemies.push_back({ reinterpret_cast<void*>(0xA2), { 10500.0f, -1500.0f, 160.0f }, 7u, true  });
    enemies.push_back({ reinterpret_cast<void*>(0xA3), {  6400.0f,  6400.0f, 160.0f }, 7u, true  }); // 45 deg off bow
    enemies.push_back({ reinterpret_cast<void*>(0xA4), {  6000.0f,  -800.0f, 160.0f }, 7u, true  }); // closest in-cone AT (with friendly in line)

    std::vector<FVector> friendlies = { { 3000.0f, -400.0f, 160.0f } };
    HullMgConeResult bestCone{};
    const int bestIdx = SelectBestHullMgTarget(muzzle, hullIdentity, lim, enemies, friendlies, &bestCone);
    assert(bestIdx == 3); // Round 4: zero FSKP — picks closest in-cone AT soldier over regular & out-of-cone AT!
    assert(bestCone.inCone && std::fabs(bestCone.localYawDeg) <= 28.0f);

    // 5. HARD INVARIANT: Driver Hull MG target acquisition NEVER alters hull heading or drive command!
    DirectorDriveInput drvIn{};
    drvIn.enabled       = true;
    drvIn.humanInDriver = false;
    drvIn.mode          = DirectorDriveMode::Transit;
    drvIn.weightClass   = TankWeightClass::Medium;
    drvIn.hullYawDeg    = 0.0f;
    drvIn.desiredYawDeg = 0.0f; // navigating straight along +X while Hull MG aims -7.6 deg left at AT soldier
    drvIn.distToGoalCm  = 15000.0f;
    const DirectorDriveOutput drvBefore = ComputeDirectorDriveCommand(drvIn);
    const int bestIdxAgain = SelectBestHullMgTarget(muzzle, hullIdentity, lim, enemies, friendlies, &bestCone);
    const DirectorDriveOutput drvAfter  = ComputeDirectorDriveCommand(drvIn);
    assert(bestIdxAgain == 3 && bestCone.localYawDeg < -5.0f);
    assert(std::fabs(drvBefore.omegaTargetDeg) < 1e-4f && std::fabs(drvAfter.omegaTargetDeg) < 1e-4f);
    assert(std::fabs(drvBefore.vTargetCms - drvAfter.vTargetCms) < 1e-4f);

    // 6. StepFireControl Coax aim mode during main cannon reload: aims turret at chest without firing main cannon
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0x70000);
    void* dummyTurret = reinterpret_cast<void*>(0x70010);
    void* dummyCannon = reinterpret_cast<void*>(0x70020);
    TankSeatInfo seats{};
    seats.turretComp   = dummyTurret;
    seats.mainCannon   = dummyCannon;
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;
    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1; shells.hasDistinctAp = true;
    g_mock.ws = TankWeaponState{ 1, 0 /*not loaded*/, 1 /*loading*/, 0, 1 };
    g_mock.hullQuat = hullIdentity;
    g_mock.localYawDeg = 0.0f;
    g_mock.localPitchDeg = 0.0f;

    FcsTargetInput tgt{};
    tgt.hasTarget  = true;
    tgt.isArmor    = false;
    tgt.useCoaxAim = true;
    tgt.aimPos     = { 8000.0f, 0.0f, 185.0f };
    tgt.heSoldierPos = tgt.aimPos;
    FcsState fcs{};
    bool sawCoaxReady = false;
    float now = 10.0f;
    for (int s = 0; s < 10; ++s) {
        now += 0.05f;
        const FcsFireResult r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.0f, tgt, fcs, now, 0.05f);
        assert(!r.fired);
        if (r.coaxAimReady) { sawCoaxReady = true; break; }
    }
    assert(sawCoaxReady && g_mock.fireCalls == 0);

    std::puts("PASS: Req A Coax/Hull MG weapon arbitration, AT +12000 priority, bursts, cone limits & no-hull-turn invariant");
}

// ---------------------------------------------------------------------------
// Test 11: Req B — Director-Drive Velocity/Yaw Controller & Human-Handoff Safety
// ---------------------------------------------------------------------------
static void testReqBDirectorDriveAndHumanHandoff() {
    // 1. Weight-class target speeds: Recon/Light ~700, Medium ~520, Heavy ~390 cm/s
    const auto pLight = GetDirectorDriveParams(TankWeightClass::ReconLight);
    const auto pMed   = GetDirectorDriveParams(TankWeightClass::Medium);
    const auto pHeavy = GetDirectorDriveParams(TankWeightClass::Heavy);
    assert(std::fabs(pLight.maxSpeedCms - 700.0f) < 1.0f);
    assert(std::fabs(pMed.maxSpeedCms   - 520.0f) < 1.0f);
    assert(std::fabs(pHeavy.maxSpeedCms - 390.0f) < 1.0f);
    assert(pLight.maxYawRateDeg > pMed.maxYawRateDeg && pMed.maxYawRateDeg > pHeavy.maxYawRateDeg);

    // 2. CRITICAL HUMAN HANDOFF: humanInDriver=true MUST disable all direct physics velocity/yaw overrides!
    for (int m = 0; m <= 4; ++m) {
        DirectorDriveInput in{};
        in.enabled       = true;
        in.humanInDriver = true;
        in.mode          = static_cast<DirectorDriveMode>(m);
        in.hullYawDeg    = 0.0f;
        in.desiredYawDeg = 45.0f;
        in.distToGoalCm  = 10000.0f;
        const auto out = ComputeDirectorDriveCommand(in);
        assert(!out.applyPhysics && out.vTargetCms == 0.0f && out.omegaTargetDeg == 0.0f && out.keepAwakeThrottle == 0.0f);

        const auto phys = ComputeDirectorPhysicsStep(out, { 0.0f, 0.0f, 0.0f, 1.0f },
                                                     { 300.0f, 0.0f, -50.0f }, { 0.1f, -0.2f, 0.3f },
                                                     TankWeightClass::Medium, 0.016f);
        assert(!phys.applyPhysics);
    }

    // 3. Smooth Transit cruise scaled by cos(yawErr), neutral pivot when |yawErr| > 60 deg
    DirectorDriveInput tr{};
    tr.enabled       = true;
    tr.humanInDriver = false;
    tr.mode          = DirectorDriveMode::Transit;
    tr.weightClass   = TankWeightClass::Medium;
    tr.hullYawDeg    = 0.0f;
    tr.desiredYawDeg = 0.0f;
    tr.distToGoalCm  = 15000.0f;
    const auto oStraight = ComputeDirectorDriveCommand(tr);
    assert(oStraight.applyPhysics && !oStraight.applyHandbrake);
    assert(std::fabs(oStraight.vTargetCms - 520.0f) < 1.0f);
    assert(oStraight.keepAwakeThrottle > 0.15f && oStraight.keepAwakeThrottle <= 0.25f);

    tr.desiredYawDeg = 35.0f;
    const auto oCurve = ComputeDirectorDriveCommand(tr);
    assert(oCurve.vTargetCms > 200.0f && oCurve.vTargetCms < 500.0f);
    assert(oCurve.omegaTargetDeg > 5.0f && oCurve.omegaTargetDeg <= pMed.maxYawRateDeg + 0.01f);

    tr.desiredYawDeg = 75.0f; // > 60 deg -> neutral pivot (vTarget == 0)
    const auto oPivot = ComputeDirectorDriveCommand(tr);
    assert(oPivot.applyPhysics && std::fabs(oPivot.vTargetCms) < 1e-3f && oPivot.omegaTargetDeg > 10.0f);

    // 4. Round 3 whisker stability: clear center produces ZERO side-whisker jitter; blocked center (cC < 0.55) steers smoothly!
    tr.desiredYawDeg      = 0.0f;
    tr.whiskerLeftClr     = 0.20f;
    tr.whiskerCenterClr   = 0.85f; // clear center -> zero wobble!
    tr.whiskerRightClr    = 1.00f;
    tr.filtWhiskerBiasDeg = 0.0f;
    const auto oClearCenter = ComputeDirectorDriveCommand(tr);
    assert(std::fabs(oClearCenter.nextWhiskerBiasDeg) < 1e-4f);
    assert(std::fabs(oClearCenter.omegaTargetDeg) < 1e-4f);

    tr.whiskerCenterClr = 0.35f; // genuine center obstacle -> smooth positive/right steering!
    const auto oWhisk1 = ComputeDirectorDriveCommand(tr);
    assert(oWhisk1.nextWhiskerBiasDeg > 1.0f && oWhisk1.nextWhiskerBiasDeg < 20.0f);
    assert(oWhisk1.omegaTargetDeg > 0.0f);

    // 5. AntiJamReverse (-220 cm/s + clean arc-out yaw) & Hold (stationary + handbrake)
    tr.mode       = DirectorDriveMode::AntiJamReverse;
    tr.escapeSign = -1.0f;
    const auto oJam = ComputeDirectorDriveCommand(tr);
    assert(oJam.applyPhysics && std::fabs(oJam.vTargetCms - (-220.0f)) < 1.0f && oJam.omegaTargetDeg < -8.0f);

    tr.mode = DirectorDriveMode::Hold;
    const auto oHold = ComputeDirectorDriveCommand(tr);
    assert(oHold.applyPhysics && oHold.stationaryHold && oHold.applyHandbrake && oHold.vTargetCms == 0.0f && oHold.keepAwakeThrottle == 0.0f);

    // 6. Physics actuator: drives horizontal velocity along slope tangent + wz, PRESERVES PhysX vz (gravity) & wx/wy (roll/pitch)!
    const float pitchHalf = (-12.0f * kDegRad) * 0.5f; // +12 deg nose-up pitch (around Y in UE)
    const FQuat slopeQuat{ 0.0f, std::sin(pitchHalf), 0.0f, std::cos(pitchHalf) };
    const FVector curLin{ 100.0f, 10.0f, -185.0f }; // gravity falling/settling vz=-185
    const FVector curAng{ 0.14f, -0.09f, 0.02f };   // live PhysX suspension roll/pitch
    const auto pStep = ComputeDirectorPhysicsStep(oCurve, slopeQuat, curLin, curAng, TankWeightClass::Medium, 0.02f);
    assert(pStep.applyPhysics);
    assert(std::fabs(pStep.newLinVel.Z - curLin.Z) < 1e-4f);       // PhysX native vz PRESERVED!
    assert(std::fabs(pStep.newAngVelRad.X - curAng.X) < 1e-5f);    // PhysX native roll wx PRESERVED!
    assert(std::fabs(pStep.newAngVelRad.Y - curAng.Y) < 1e-5f);    // PhysX native pitch wy PRESERVED!
    assert(pStep.newLinVel.X > curLin.X && pStep.newLinVel.X < curLin.X + 20.0f); // Smooth accel slew!
    assert(pStep.newAngVelRad.Z > curAng.Z);                       // Yaw rate wz slews toward omegaTarget!

    // 7. Stationary neutral-pivot under heavy PhysX static tire friction (curAngVelRad.Z pinned at 0.002 rad/s!):
    //    MUST NOT ramp-starve at 0.04 rad/s; builds friction compensation AND activates smooth bounded yaw assist
    //    achieving 20..25 deg/s while preserving vz/wx/wy, then resets cleanly on Hold!
    DirectorDriveInput pivIn{};
    pivIn.enabled       = true;
    pivIn.humanInDriver = false;
    pivIn.mode          = DirectorDriveMode::Pivot;
    pivIn.weightClass   = TankWeightClass::Medium;
    pivIn.hullYawDeg    = 0.0f;
    pivIn.desiredYawDeg = 45.0f;
    const auto pivCmd = ComputeDirectorDriveCommand(pivIn);
    assert(pivCmd.applyPhysics && std::fabs(pivCmd.vTargetCms) < 1e-3f && pivCmd.omegaTargetDeg >= 24.0f);

    float cmdWzState = 0.0f;
    float compState  = 0.0f;
    float totalYawAssistDeg = 0.0f;
    bool  sawAssist = false;
    const FVector pinnedLin{ 0.0f, 0.0f, -120.0f };
    const FVector pinnedAng{ 0.08f, -0.05f, 0.002f }; // PhysX sticky tire kills wz every 60Hz tick!
    for (int f = 0; f < 30; ++f) { // 0.5 seconds at 60Hz
        const auto ps = ComputeDirectorPhysicsStep(pivCmd, slopeQuat, pinnedLin, pinnedAng,
                                                   TankWeightClass::Medium, 1.0f / 60.0f,
                                                   cmdWzState, compState);
        assert(ps.applyPhysics);
        assert(std::fabs(ps.newLinVel.Z - pinnedLin.Z) < 1e-4f);
        assert(std::fabs(ps.newAngVelRad.X - pinnedAng.X) < 1e-5f);
        assert(std::fabs(ps.newAngVelRad.Y - pinnedAng.Y) < 1e-5f);
        cmdWzState = ps.nextCmdAngVelZRad;
        compState  = ps.nextPivotCompRad;
        if (ps.needKinematicYawAssist) {
            sawAssist = true;
            assert(ps.kinematicYawStepDeg > 0.20f && ps.kinematicYawStepDeg <= 0.60f);
            totalYawAssistDeg += ps.kinematicYawStepDeg;
        }
    }
    assert(cmdWzState > 0.40f);        // Ramped smoothly to full 25 deg/s (0.436 rad/s) without starvation!
    assert(compState  >= 0.55f && compState <= 0.70f); // Smoothly capped at 1.6x without 4.2x overshoot!
    assert(sawAssist && totalYawAssistDeg > 6.0f);     // Smoothly turns hull even under 100% sticky-tire lock!

    // Transition to Hold immediately drops friction bias & disables yaw assist (preserves stillFire=100%!)
    const auto holdStep = ComputeDirectorPhysicsStep(oHold, slopeQuat, pinnedLin, pinnedAng,
                                                     TankWeightClass::Medium, 1.0f / 60.0f,
                                                     cmdWzState, compState);
    assert(holdStep.applyPhysics && !holdStep.needKinematicYawAssist && holdStep.nextPivotCompRad == 0.0f);

    std::puts("PASS: Req B Director-Drive velocity/yaw control, neutral-pivot friction fix, PhysX preservation & human-handoff");
}

// ---------------------------------------------------------------------------
// Test 12: Req C — Front-Armor Threat Facing, Reload-Window Pivot, Reverse Evade & Nose-First Bias
// ---------------------------------------------------------------------------
static void testReqCFrontArmorThreatFacingAndEvade() {
    // 1. Unified ResolvePrimaryThreatYaw strict priority order
    PrimaryThreatInput ti{};
    ti.tankPos            = { 0.0f, 0.0f, 0.0f };
    ti.tankIgnoreArmor    = false;
    ti.hasEnemyTank       = true;  ti.enemyTankPos       = { 20000.0f,     0.0f, 0.0f }; //   0 deg
    ti.hasRecentDamage    = true;  ti.recentDamageYawDeg = 90.0f;                         // +90 deg
    ti.hasEnemyAt         = true;  ti.enemyAtPos         = {     0.0f, -8000.0f, 0.0f }; // -90 deg
    ti.hasActiveHe        = true;  ti.activeHePos        = { -10000.0f,    0.0f, 0.0f }; // 180 deg
    ti.hasInfFireReq      = true;  ti.infFireReqPos      = { 10000.0f, 10000.0f, 0.0f }; // +45 deg
    ti.hasWatchPos        = true;  ti.watchPos           = { 10000.0f,-10000.0f, 0.0f }; // -45 deg
    ti.watchYawDeg        = -45.0f;

    auto r1 = ResolvePrimaryThreatYaw(ti);
    assert(r1.valid && r1.source == PrimaryThreatSource::EnemyTank && std::fabs(WrapDeg(r1.threatYawDeg - 0.0f)) < 0.5f);

    // TankIgnoreArmor=1 MUST skip EnemyTank and fall through to RecentDamage!
    ti.tankIgnoreArmor = true;
    auto r2 = ResolvePrimaryThreatYaw(ti);
    assert(r2.valid && r2.source == PrimaryThreatSource::IncomingDamage && std::fabs(WrapDeg(r2.threatYawDeg - 90.0f)) < 0.5f);

    ti.hasRecentDamage = false;
    auto r3 = ResolvePrimaryThreatYaw(ti);
    assert(r3.valid && r3.source == PrimaryThreatSource::EnemyAntiTank && std::fabs(WrapDeg(r3.threatYawDeg - (-90.0f))) < 0.5f);

    ti.hasEnemyAt = false;
    auto r4 = ResolvePrimaryThreatYaw(ti);
    assert(r4.valid && r4.source == PrimaryThreatSource::ActiveHeTarget && std::fabs(WrapDeg(r4.threatYawDeg - 180.0f)) < 0.5f);

    ti.hasActiveHe = false;
    auto r5 = ResolvePrimaryThreatYaw(ti);
    assert(r5.valid && r5.source == PrimaryThreatSource::InfantryFireReq && std::fabs(WrapDeg(r5.threatYawDeg - 45.0f)) < 0.5f);

    ti.hasInfFireReq = false;
    auto r6 = ResolvePrimaryThreatYaw(ti);
    assert(r6.valid && r6.source == PrimaryThreatSource::WatchAxis && std::fabs(WrapDeg(r6.threatYawDeg - (-45.0f))) < 0.5f);

    // 2. Tightened +-20 deg Anchor/Engage front-armor alignment + +-15 deg diamond vs enemy AP
    FrontArmorAlignInput ai{};
    ai.groundNormZ = 1.0f;
    ai.threat      = { true, 0.0f, PrimaryThreatSource::WatchAxis };
    ai.hullYawDeg  = 12.0f; // within +-20 deg -> no pivot needed
    auto aOk = EvaluateFrontArmorAlignment(ai);
    assert(!aOk.wantPivot && std::fabs(aOk.frontAlignErrDeg - 12.0f) < 0.5f);

    ai.hullYawDeg = 28.0f; // > 20 deg -> pivots front glacis toward threat!
    auto aNeed = EvaluateFrontArmorAlignment(ai);
    assert(aNeed.wantPivot && std::fabs(WrapDeg(aNeed.goalYawDeg - 0.0f)) < 0.5f);

    // Against EnemyTank threat: chooses optional +-15 deg diamond angle on nearest side
    ai.threat     = { true, 0.0f, PrimaryThreatSource::EnemyTank };
    ai.hullYawDeg = 42.0f; // > 20 deg off diamond +15 -> pivots to +15 deg diamond!
    auto aDia = EvaluateFrontArmorAlignment(ai);
    assert(aDia.wantPivot && std::fabs(WrapDeg(aDia.goalYawDeg - 15.0f)) < 0.5f);

    // 3. Round 3 Hull-Lock during HE firing: NEVER twists hull for infantry/AT even during reload;
    //    ONLY unlocks for EnemyTank / IncomingDamage > 55 deg off bow when reloading!
    ai.threat             = { true, 0.0f, PrimaryThreatSource::EnemyAntiTank };
    ai.hullYawDeg         = 52.0f;
    ai.isFiringHe         = true;
    ai.mainCannonInReload = true;
    assert(!EvaluateFrontArmorAlignment(ai).wantPivot); // Zero wobble during HE reload!

    ai.threat             = { true, 0.0f, PrimaryThreatSource::EnemyTank };
    ai.hullYawDeg         = 65.0f; // > 55 deg side exposure vs EnemyTank!
    ai.mainCannonInReload = false;
    assert(!EvaluateFrontArmorAlignment(ai).wantPivot); // Don't disturb immediately ready shot!

    ai.mainCannonInReload = true;
    auto aRel = EvaluateFrontArmorAlignment(ai);
    assert(aRel.wantPivot && std::fabs(WrapDeg(aRel.goalYawDeg - 15.0f)) < 0.5f); // Realign front glacis vs EnemyTank > 55 deg!

    // 4. Combat Evade retreat: ALWAYS keeps front glacis facing threat and reverses smoothly (-240 cm/s) — NEVER spins 180!
    DirectorDriveInput ev{};
    ev.enabled       = true;
    ev.humanInDriver = false;
    ev.mode          = DirectorDriveMode::CombatEvadeReverse;
    ev.weightClass   = TankWeightClass::Medium;
    ev.hullYawDeg    = 35.0f; // threat at 0 deg (+X), hull 35 deg off bow
    ev.desiredYawDeg = 0.0f;  // front glacis must face threat (0 deg), NOT 180 deg!
    const auto oEv = ComputeDirectorDriveCommand(ev);
    assert(oEv.applyPhysics);
    assert(std::fabs(oEv.vTargetCms - (-240.0f)) < 1.0f); // Reverses smoothly away from threat!
    assert(oEv.omegaTargetDeg < -5.0f);                   // Turns bow TOWARD 0 deg (negative yaw rate from +35 -> 0), NEVER toward 180!

    // 5. Armor Director nose-first anchor approach bias
    const float biasNoseFirst = ComputeNoseFirstAnchorBias({ -20000.0f, 0.0f, 0.0f }, { -10000.0f, 0.0f, 0.0f }, 0.0f);
    const float biasRearFirst = ComputeNoseFirstAnchorBias({  10000.0f, 0.0f, 0.0f }, { -10000.0f, 0.0f, 0.0f }, 0.0f);
    assert(biasNoseFirst > 10.0f && biasRearFirst < -10.0f && biasNoseFirst > biasRearFirst + 25.0f);

    std::puts("PASS: Req C Front-Armor threat priority, +-20 deg/diamond/reload-window pivot, reverse evade & nose-first bias");
}

// ---------------------------------------------------------------------------
// Test 13 (Round 3): Stable Driving (No Whisker Jitter, Hysteresis, Deadband,
// Zero Cruise Friction Comp) + 14s Hull-Lock Firing Stability
// ---------------------------------------------------------------------------
static void testRound3StableDrivingAndHullLock() {
    // 1. Turn-then-drive hysteresis: >42 deg enters neutral pivot, MUST stay pivoting until <=12 deg!
    DirectorDriveInput in{};
    in.enabled       = true;
    in.humanInDriver = false;
    in.mode          = DirectorDriveMode::Transit;
    in.weightClass   = TankWeightClass::Medium;
    in.hullYawDeg    = 0.0f;
    in.desiredYawDeg = 48.0f; // > 42 deg
    in.distToGoalCm  = 15000.0f;
    auto o1 = ComputeDirectorDriveCommand(in);
    assert(o1.nextTransitPivoting && std::fabs(o1.vTargetCms) < 1e-3f && o1.omegaTargetDeg > 10.0f);

    // Still 22 deg off while transitPivoting=true -> MUST continue neutral pivot (no premature rolling wobble!)
    in.transitPivoting = o1.nextTransitPivoting;
    in.desiredYawDeg   = 22.0f;
    auto o2 = ComputeDirectorDriveCommand(in);
    assert(o2.nextTransitPivoting && std::fabs(o2.vTargetCms) < 1e-3f);

    // Within 10 deg (<= 12 deg) -> unlocks transitPivoting and rolls smoothly forward!
    in.desiredYawDeg = 10.0f;
    auto o3 = ComputeDirectorDriveCommand(in);
    assert(!o3.nextTransitPivoting && o3.vTargetCms > 400.0f);

    // 2. Cruise heading deadband (+-4.5 deg): small heading error commands ZERO steering oscillation!
    in.transitPivoting = false;
    in.desiredYawDeg   = 3.8f; // within +-4.5 deg
    in.curYawRateDeg   = 0.0f;
    auto oDead = ComputeDirectorDriveCommand(in);
    assert(std::fabs(oDead.omegaTargetDeg) < 1e-4f && oDead.vTargetCms > 500.0f);

    // 3. Zero pivotFrictionCompRad buildup during rolling cruise (no fishtailing overshoot!)
    in.desiredYawDeg = 20.0f;
    auto oCruiseTurn = ComputeDirectorDriveCommand(in);
    assert(oCruiseTurn.vTargetCms > 300.0f);
    const FQuat idQ{ 0.0f, 0.0f, 0.0f, 1.0f };
    const auto pCruise = ComputeDirectorPhysicsStep(oCruiseTurn, idQ, { 350.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.01f },
                                                    TankWeightClass::Medium, 0.02f, 0.25f, 0.50f);
    assert(pCruise.nextPivotCompRad == 0.0f && !pCruise.needKinematicYawAssist);

    // 3b. Anti-berm-climb guard: steep >20 deg nose pitch (hullFwd.Z > 0.34) or airborne launch (vz > 110)
    //     cuts forward thrust to 0 while preserving native PhysX gravity vz!
    const float steepHalf = (-25.0f * kDegRad) * 0.5f; // +25 deg nose-up climbing a hedgerow berm (sin(25)=0.422 > 0.34)
    const FQuat bermQuat{ 0.0f, std::sin(steepHalf), 0.0f, std::cos(steepHalf) };
    const auto pBerm = ComputeDirectorPhysicsStep(oCruiseTurn, bermQuat, { 200.0f, 0.0f, 15.0f }, { 0.0f, 0.0f, 0.0f },
                                                  TankWeightClass::Medium, 0.05f, 0.0f, 0.0f);
    assert(pBerm.newLinVel.X < 200.0f && std::fabs(pBerm.newLinVel.Z - 15.0f) < 1e-4f);

    const auto pAir = ComputeDirectorPhysicsStep(oCruiseTurn, idQ, { 300.0f, 0.0f, 145.0f }, { 0.0f, 0.0f, 0.0f },
                                                 TankWeightClass::Medium, 0.05f, 0.0f, 0.0f);
    assert(pAir.newLinVel.X < 300.0f && std::fabs(pAir.newLinVel.Z - 145.0f) < 1e-4f);

    // 4. Stationary Hold kills residual horizontal drift & angular yaw jitter cleanly
    DirectorDriveInput holdIn{};
    holdIn.enabled = true; holdIn.mode = DirectorDriveMode::Hold;
    const auto holdCmd = ComputeDirectorDriveCommand(holdIn);
    const auto pHold = ComputeDirectorPhysicsStep(holdCmd, idQ, { 3.5f, -2.0f, -15.0f }, { 0.02f, -0.01f, 0.04f },
                                                  TankWeightClass::Medium, 0.02f, 0.10f, 0.20f);
    assert(pHold.newLinVel.X == 0.0f && pHold.newLinVel.Y == 0.0f);
    assert(std::fabs(pHold.newLinVel.Z - (-15.0f)) < 1e-4f); // Gravity vz preserved!
    assert(pHold.newAngVelRad.Z == 0.0f && pHold.nextPivotCompRad == 0.0f);

    // 5. 14s Hull-Lock: once settled (+-22 deg), NEVER pivots for infantry/WatchAxis even at 90 deg,
    //    and ONLY unlocks for EnemyTank/IncomingDamage > 55 deg!
    FrontArmorAlignInput ai{};
    ai.groundNormZ = 1.0f;
    ai.hullYawDeg  = 15.0f;
    ai.threat      = { true, 0.0f, PrimaryThreatSource::WatchAxis };
    auto initSettle = EvaluateFrontArmorAlignment(ai);
    assert(!initSettle.wantPivot && initSettle.settledNow);

    ai.hullLocked  = true;
    ai.hullYawDeg  = 85.0f; // infantry target jumped 85 deg to the side while hull locked!
    ai.threat      = { true, 0.0f, PrimaryThreatSource::ActiveHeTarget };
    assert(!EvaluateFrontArmorAlignment(ai).wantPivot);

    ai.threat      = { true, 0.0f, PrimaryThreatSource::IncomingDamage };
    ai.hullYawDeg  = 45.0f; // <= 55 deg -> stays locked!
    assert(!EvaluateFrontArmorAlignment(ai).wantPivot);

    ai.hullYawDeg  = 62.0f; // > 55 deg incoming hit -> unlocks & pivots front armor!
    assert(EvaluateFrontArmorAlignment(ai).wantPivot);

    std::puts("PASS: Round 3 Stable Driving (turn-then-drive hysteresis, +-4.5 deg deadband, 0 cruise comp & 14s Hull-Lock)");
}

// ---------------------------------------------------------------------------
// Test 14 (Round 3): Lowered Anti-Stuck & Redeploy Cooldowns + Escalating Escapes
// ---------------------------------------------------------------------------
static void testRound3AntiJamAndRedeployCooldowns() {
    // 1. Verify Round 3/4 thresholds & escalating escape angles (±50° -> ∓90° -> ±130°)
    assert(kAntiJamStallThreshSec >= 3.0f);
    assert(kAntiJamReverseDurSec  >= 2.4f);
    assert(kUnwedgeMinStuckCount  >= 6);
    assert(kUnwedgeCooldownSec    >= 25.0f);
    assert(kRedeployMinHops       >= 5);
    assert(kRedeployCumStallSec   >= 70.0f);
    assert(kRedeployWindowSec     >= 120.0f);
    assert(std::fabs(kRedeployCooldownSec - 65.0f) < 0.1f);
    assert(std::fabs(kRearNoProgressSec   - 55.0f) < 0.1f);
    assert(std::fabs(kFarRearSec          - 85.0f) < 0.1f);

    assert(std::fabs(ComputeAntiJamEscapeAngleDeg(1,  1.0f) -  50.0f) < 0.1f);
    assert(std::fabs(ComputeAntiJamEscapeAngleDeg(2,  1.0f) - (-90.0f)) < 0.1f);
    assert(std::fabs(ComputeAntiJamEscapeAngleDeg(3,  1.0f) - 130.0f) < 0.1f);
    assert(std::fabs(ComputeAntiJamEscapeAngleDeg(1, -1.0f) - (-50.0f)) < 0.1f);

    // 2. Verify ArmorDirector does NOT redeploy a tank at consecHops=3 or rearNoProgress=40s (old thresholds!)
    g_mock.Reset();
    DirectorReset();
    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    wchar_t modDir[MAX_PATH]{};
    std::swprintf(modDir, MAX_PATH, L"%ls\\hllbotfix_r3_redep_test", tmpDir);
    CreateDirectoryW(modDir, nullptr);
    DirectorSetModDir(modDir);

    void* dummyWorld = reinterpret_cast<void*>(0x10000);
    void* tank1      = reinterpret_cast<void*>(0x81001);
    g_mock.hasObj[1] = true;
    g_mock.objPos[1][0] = 0.0f; g_mock.objPos[1][1] = 0.0f; g_mock.objPos[1][2] = 0.0f;
    g_mock.objSec[1] = 2;
    g_mock.intel[1].valid = true;
    g_mock.intel[1].enemyApproachPos[0] = 20000.0f;

    CachedTank ct{}; ct.actor = tank1; ct.team = 1; ct.pos = { -55000.0f, 0.0f, 0.0f }; ct.alive = true;
    std::vector<CachedTank> live{ ct };
    TankDirectorFeedback fb{};
    fb.tankActor = tank1; fb.team = 1; fb.pos = ct.pos; fb.hasCrew = true;
    fb.distToHumanCm = 40000.0f;
    fb.consecHops = 3; // Previously triggered redeploy at >=2; MUST NOT trigger below 5!
    DirectorRegisterTank(tank1, 1, 1.0f);

    int64_t bal = 0;
    std::vector<TankDirectorFeedback> fbs{ fb };
    for (int t = 2; t <= 65; ++t) { // 45s after minAge=18 -> below 75s rearNoProgress!
        DirectorTick(dummyWorld, live, fbs, 30000.0f, false, 6.0f, true, false, false, static_cast<float>(t), bal);
    }
    wchar_t redepPath[MAX_PATH]{};
    std::swprintf(redepPath, MAX_PATH, L"%ls\\armor_redeploy.txt", modDir);
    FILE* fp = _wfopen(redepPath, L"rb");
    assert(fp == nullptr); // Zero premature redeploys!

    DirectorClearRedeployFile();
    DirectorClearBalanceFile();
    RemoveDirectoryW(modDir);
    std::puts("PASS: Round 3 Anti-Jam (3.0s, escalating ±50/∓90/±130 deg), Unwedge (>=6/25s) & Redeploy (>=5 hops, 75s/90s cd)");
}

// ---------------------------------------------------------------------------
// Test 15 (Round 3): Infinite Reserve Ammo With Authentic Belt-Reload Pauses
// ---------------------------------------------------------------------------
static void testRound3InfiniteReserveWithReload() {
    // 1. Software belt tracking: fires full belt (e.g. 10 rounds), then triggers authentic 3.8s reload pause,
    //    silences FX during reload, then resumes infinitely after reload!
    MgBurstState st{};
    st.beltCapacity      = 10;
    st.reloadDurationSec = 3.8f;

    float now = 10.0f;
    int totalFired = 0;
    bool sawReload = false;
    bool sawStopFxDuringReload = false;
    for (int step = 0; step < 300; ++step) {
        now += 0.05f;
        const auto r = StepMgBurstController(st, true, 0.08f, now, 0.5f, false, true);
        if (r.wantFireRound) totalFired++;
        if (r.wantReload)    sawReload = true;
        if (sawReload && st.reloading && r.wantStopFx) sawStopFxDuringReload = true;
        if (sawReload && totalFired >= 15) break; // Resumed cleanly into Belt #2!
    }
    assert(sawReload && sawStopFxDuringReload && totalFired >= 15);

    // 2. Native external reload (CurrentClip==0 / bIsLoading!=0): immediately stops FX & pauses, resumes when done!
    MgBurstState nat{};
    auto b1 = StepMgBurstController(nat, true, 0.08f, 100.0f, 0.5f, false, false);
    assert(b1.wantFireRound && nat.fxPlaying);
    auto bRel = StepMgBurstController(nat, true, 0.08f, 100.1f, 0.5f, true /*externalReloading*/, false);
    assert(!bRel.wantFireRound && bRel.wantStopFx && nat.reloading && !nat.fxPlaying);
    auto bWait = StepMgBurstController(nat, true, 0.08f, 102.0f, 0.5f, true, false);
    assert(!bWait.wantFireRound && !bWait.wantStartFx);
    auto bDone = StepMgBurstController(nat, true, 0.08f, 104.0f, 0.5f, false /*reloaded!*/, false);
    assert(bDone.wantFireRound && bDone.wantStartFx && !nat.reloading);

    std::puts("PASS: Round 3 Infinite Reserve MG/Cannon with preserved native & belt-change reload cycles");
}

// ---------------------------------------------------------------------------
// Test 16 (Round 3): Attacking SPG Rear-Fire Discipline (78..88% HQ Rear, >350m From Enemy Tanks)
// ---------------------------------------------------------------------------
static void testRound3AttackingSpgRearHold() {
    g_mock.Reset();
    DirectorReset();

    // 1. Rear yaw MUST strictly point objPos -> ownHQPos even if watchYawDeg is skewed to a flank!
    const FVector obj{ 0.0f, 0.0f, 0.0f };
    const FVector ownHQ{ -80000.0f, 0.0f, 0.0f }; // Due -X (180 deg)
    const float rearYaw = ComputeSpgRearYawRad(obj, true, ownHQ, true, 65.0f /*skewed flank watch*/, 1);
    assert(std::fabs(WrapDeg(rearYaw * kRadDeg - 180.0f)) < 0.5f);

    // 2. Hard enemy-tank distance exclusion (< 350m rejected, >= 350m accepted; enemy SPG ignored)
    CachedTank enemyHeavy{};
    enemyHeavy.actor = reinterpret_cast<void*>(0x91001);
    enemyHeavy.team  = 2;
    enemyHeavy.pos   = { -20000.0f, 0.0f, 0.0f };
    enemyHeavy.alive = true;
    enemyHeavy.isSpg = false;
    std::vector<CachedTank> live{ enemyHeavy };

    assert(!IsSpgCandidateSafeFromEnemyTanks({ -45000.0f, 0.0f, 0.0f }, 1, live, 35000.0f)); // 250m < 350m -> REJECT!
    assert( IsSpgCandidateSafeFromEnemyTanks({ -56000.0f, 0.0f, 0.0f }, 1, live, 35000.0f)); // 360m >= 350m -> ACCEPT!

    // 3. Full DirectorTick: Attacking SPG anchor is placed in friendly HQ direction at 460..540m,
    //    and strictly >= 350m away from an enemy IS-1 sitting at -100m!
    void* dummyWorld = reinterpret_cast<void*>(0x10000);
    void* spg1       = reinterpret_cast<void*>(0x92001);
    g_mock.spgActorTag = spg1;
    g_mock.hasObj[1] = true;
    g_mock.objPos[1][0] = 0.0f; g_mock.objPos[1][1] = 0.0f; g_mock.objPos[1][2] = 0.0f;
    g_mock.objSec[1] = 2;
    g_mock.intel[1].valid = true;
    g_mock.intel[1].isOffensive = true;
    g_mock.intel[1].atkSector = 2;
    g_mock.intel[1].defSector = 255; // Attacking team!
    g_mock.intel[1].hasOwnHQ = true;
    g_mock.intel[1].ownHQPos[0] = -90000.0f; g_mock.intel[1].ownHQPos[1] = 0.0f;
    g_mock.intel[1].enemyApproachPos[0] = 0.0f; g_mock.intel[1].enemyApproachPos[1] = 25000.0f; // Skewed flank!
    g_mock.flatGroundTrace = true;

    CachedTank ctSpg{}; ctSpg.actor = spg1; ctSpg.team = 1; ctSpg.pos = { -50000.0f, 0.0f, 0.0f }; ctSpg.alive = true; ctSpg.isSpg = true;
    CachedTank ctIs1{}; ctIs1.actor = enemyHeavy.actor; ctIs1.team = 2; ctIs1.pos = { -10000.0f, 0.0f, 0.0f }; ctIs1.alive = true; ctIs1.isSpg = false;
    std::vector<CachedTank> live2{ ctSpg, ctIs1 };

    TankDirectorFeedback fb{};
    fb.tankActor = spg1; fb.team = 1; fb.pos = ctSpg.pos; fb.hasCrew = true;
    fb.isSpg = true; fb.spgMinRangeCm = 10000.0f; fb.spgMaxRangeCm = 60000.0f;
    std::vector<TankDirectorFeedback> fbs{ fb };

    int64_t bal = 0;
    for (int t = 1; t <= 12; ++t) {
        DirectorTick(dummyWorld, live2, fbs, 30000.0f, false, 6.0f, false, true, false, static_cast<float>(t), bal);
    }
    const auto& bb1 = DirectorGetBlackboard(1);
    assert(bb1.spgAnchor.valid);
    const float dFromObj = Dist2D(bb1.spgAnchor.pos, obj);
    const float dFromIs1 = Dist2D(bb1.spgAnchor.pos, ctIs1.pos);
    assert(dFromObj >= 44000.0f && dFromObj <= 54500.0f); // Deep rear 78..88% band!
    assert(bb1.spgAnchor.pos.X < -40000.0f);              // Strictly toward friendly HQ (-X), NOT skewed flank!
    assert(dFromIs1 >= 35000.0f);                         // Hard >= 350m separation from enemy IS-1!

    std::puts("PASS: Round 3 Attacking SPG Rear Hold (78..88% maxRange, obj->ownHQ axis, >=350m enemy tank exclusion)");
}

// ---------------------------------------------------------------------------
// Test 17 (Round 3): Enemy OP HE Priority Destruction + Aggressive Cover HE + AP Preemption
// ---------------------------------------------------------------------------
static void testRound3HeCoverBlindFireAndEnemyOp() {
    g_mock.Reset();

    // 1. Enemy Outpost (isOutpostTarget=true) MUST select MainCannonHe (NEVER Coax MG even at 60m!)
    GunnerWeaponInput wOp{};
    wOp.hasCoaxMg         = true;
    wOp.hasMainCannon     = true;
    wOp.hasArmorTarget    = false;
    wOp.hasInfantryTarget = true;
    wOp.isOutpostTarget   = true;
    wOp.infDistCm         = 6000.0f; // 60m close!
    wOp.infClusterCount   = 1;
    wOp.mainCannonLoaded  = true;
    wOp.coaxFriendlyClear = true;
    assert(DecideGunnerWeapon(wOp) == GunnerWeaponChoice::MainCannonHe);

    // 2. The instant an enemy tank appears (!TankIgnoreArmor), AP immediately preempts OP / cover HE!
    wOp.hasArmorTarget = true;
    assert(DecideGunnerWeapon(wOp) == GunnerWeaponChoice::MainCannonAp);

    // 3. End-to-end StepFireControl: fires HE at enemy OP even without chest-line check, and fires faster 5..7s blind-fire cover HE!
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0x93000);
    void* dummyTurret = reinterpret_cast<void*>(0x93010);
    void* dummyCannon = reinterpret_cast<void*>(0x93020);
    void* enemyOp     = reinterpret_cast<void*>(0x94000);

    TankSeatInfo seats{};
    seats.turretComp   = dummyTurret;
    seats.mainCannon   = dummyCannon;
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;

    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1;
    shells.apSpeedCm = 93000.0f; shells.heSpeedCm = 52000.0f;
    shells.hasDistinctAp = true;

    g_mock.ws = TankWeaponState{ 1 /*HE*/, 1 /*loaded*/, 0, 0, 0 };
    g_mock.hullQuat = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_mock.flatGroundTrace = true;

    FcsTargetInput opTgt{};
    opTgt.hasTarget       = true;
    opTgt.isArmor         = false;
    opTgt.isOutpostTarget = true;
    opTgt.targetActor     = enemyOp;
    opTgt.aimPos          = { 15000.0f, 0.0f, 12.0f };
    opTgt.heSoldierPos    = { 15000.0f, 0.0f, 0.0f };
    opTgt.heAimUsedGround = true;

    FcsState fcs{};
    float now = 10.0f;
    bool opFired = false;
    for (int s = 0; s < 30; ++s) {
        now += 0.05f;
        const auto r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.0f, opTgt, fcs, now, 0.05f);
        if (r.fired && !r.firedAp) { opFired = true; break; }
    }
    assert(opFired && g_mock.fireCalls == 1);

    // 4. Aggressive blind-fire HE cadence is 5.0..7.0s (rand01=0.5 -> 6.0s), NOT 9.5..12.5s!
    g_mock.ws = TankWeaponState{ 1 /*HE*/, 1 /*loaded*/, 0, 0, 1 };
    g_mock.planeGroundTrace = true;
    FcsTargetInput covTgt{};
    covTgt.hasTarget       = true;
    covTgt.isArmor         = false;
    covTgt.isSuppressHe    = true;
    covTgt.aimPos          = { 14000.0f, 0.0f, 0.0f };
    covTgt.heSoldierPos    = covTgt.aimPos;
    covTgt.heAimUsedGround = true;
    // Let flat ground impact at z=0 register along the parabolic arc
    now += 4.0f;
    bool covFired = false;
    for (int s = 0; s < 30; ++s) {
        now += 0.05f;
        const auto r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.0f, covTgt, fcs, now, 0.05f);
        if (r.fired && !r.firedAp) { covFired = true; break; }
    }
    assert(covFired && (fcs.nextFireAt - now) >= 4.9f && (fcs.nextFireAt - now) <= 7.1f);

    std::puts("PASS: Round 3 Enemy OP HE Destruction, Aggressive 5..7s Cover HE & Immediate AP Preemption");
}

// ---------------------------------------------------------------------------
// Test 18 (Round 4): Tank Drowning Auto-Explode, Wall/Cover HE Splash & Zero-FSKP Firing
// ---------------------------------------------------------------------------
static void testRound4DrownExplodeWallHeAndZeroFskp() {
    g_mock.Reset();

    // 1. Tank Drowning Auto-Explode: deep water >= 135cm (or nativeUW + >= 100cm) sustained 2.5s; human ALWAYS exempt!
    float subSec = 0.0f;
    for (int i = 0; i < 40; ++i) {
        // Shallow ford (85cm) NEVER triggers drown explosion
        assert(!EvaluateTankDrownDestruction(85.0f, false, false, 0.1f, subSec));
    }
    assert(subSec == 0.0f);

    // Deep canal (145cm) with AI/unoccupied tank: triggers right at >= 2.5s
    bool drowned = false;
    for (int i = 0; i < 30; ++i) {
        if (EvaluateTankDrownDestruction(145.0f, false, false, 0.1f, subSec)) {
            drowned = true;
            assert(i >= 24); // >= 2.5s sustained!
            break;
        }
    }
    assert(drowned);

    // Native underwater + 105cm also triggers after 2.5s
    subSec = 0.0f;
    bool drownedNative = false;
    for (int i = 0; i < 30; ++i) {
        if (EvaluateTankDrownDestruction(105.0f, true, false, 0.1f, subSec)) {
            drownedNative = true;
            break;
        }
    }
    assert(drownedNative);

    // Human inside tank: ALWAYS exempt and resets timer immediately!
    subSec = 2.4f;
    assert(!EvaluateTankDrownDestruction(300.0f, true, true /*hasHumanInside*/, 0.5f, subSec));
    assert(subSec == 0.0f);

    // 2. HE Wall/Cover Splash validation (11.5m 2D / 4.5m Z + >= 12m self-splash safety!)
    assert(!EvaluateHeCoverSplashHit(950.0f,  1000.0f, 300.0f,  50.0f, true));  // < 12m self-splash REJECTED!
    assert( EvaluateHeCoverSplashHit(14000.0f, 14200.0f, 1050.0f, 380.0f, true)); // 10.5m wall splash ACCEPTED!
    assert(!EvaluateHeCoverSplashHit(14000.0f, 14200.0f, 1050.0f, 380.0f, false)); // non-cover rejected (>6.5m)
    assert(!EvaluateHeCoverSplashHit(14000.0f, 14200.0f, 1250.0f,  50.0f, true)); // 12.5m > 11.5m REJECTED!
    assert(!EvaluateHeCoverSplashHit(6000.0f,  14200.0f,  300.0f,  50.0f, true)); // premature near-wall block REJECTED!

    // 3. DecideGunnerWeapon: isCoverSplash=true MUST choose MainCannonHe (NEVER waste Coax MG spraying walls!)
    GunnerWeaponInput wWall{};
    wWall.hasCoaxMg         = true;
    wWall.hasMainCannon     = true;
    wWall.hasInfantryTarget = true;
    wWall.isCoverSplash     = true;
    wWall.infDistCm         = 5000.0f; // 50m close behind wall!
    wWall.infClusterCount   = 1;
    wWall.mainCannonLoaded  = true;
    wWall.tankFwdSpeedCms   = 0.0f;
    assert(DecideGunnerWeapon(wWall) == GunnerWeaponChoice::MainCannonHe);

    // 4. End-to-end StepFireControl: wall-cover HE splash fires at solid wall 6m in front of enemy soldier
    //    EVEN WITH friendly infantry standing right next to target (zero FSKP)!
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0x95000);
    void* dummyTurret = reinterpret_cast<void*>(0x95010);
    void* dummyCannon = reinterpret_cast<void*>(0x95020);
    TankSeatInfo seats{};
    seats.turretComp   = dummyTurret;
    seats.mainCannon   = dummyCannon;
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;
    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1;
    shells.apSpeedCm = 93000.0f; shells.heSpeedCm = 52000.0f;
    shells.hasDistinctAp = true;

    g_mock.ws               = TankWeaponState{ 1 /*HE*/, 1 /*loaded*/, 0, 0, 0 };
    g_mock.hullQuat         = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_mock.planeGroundTrace = true;
    g_mock.friendlies       = { { 14000.0f, 0.0f, 0.0f } }; // Friendly standing right at detonation!

    FcsTargetInput wallTgt{};
    wallTgt.hasTarget       = true;
    wallTgt.isArmor         = false;
    wallTgt.isCoverSplash   = true;
    wallTgt.heAimUsedGround = false;
    wallTgt.aimPos          = { 14000.0f, 0.0f, 0.0f };   // Solid surface hit point
    wallTgt.heSoldierPos    = { 14800.0f, 0.0f, 0.0f };   // Enemy soldier 8m behind wall!

    FcsState fcs{};
    float now = 10.0f;
    bool firedWall = false;
    for (int s = 0; s < 35; ++s) {
        now += 0.05f;
        const auto r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.0f, wallTgt, fcs, now, 0.05f);
        assert(!r.requestFskpSkip);
        if (r.fired && !r.firedAp) { firedWall = true; break; }
    }
    assert(firedWall && g_mock.fireCalls == 1);

    std::puts("PASS: Round 4 Tank Drown-Explode (2.5s + human exempt), Wall/Cover HE Splash (11.5m) & Zero-FSKP firing");
}

// ---------------------------------------------------------------------------
// Test 19: Pure Tank Battle Mode Director (Dynamic Heavy Balance, Blue/Red Sector Zone, Wide Anchors, IPC)
// ---------------------------------------------------------------------------
static void testTankBattleModeDirector() {
    g_mock.Reset();
    DirectorReset();

    // 1. Balanced match -> equal base counts, balanced mixed Light/Med/Heavy weights
    TankBattleInputs in{};
    in.baseTanksPerTeam   = 5;
    in.sectorsOwned[1]    = 2; in.sectorsOwned[2]    = 2;
    in.recentTankKills[1] = 3; in.recentTankKills[2] = 3;
    in.livePower[1]       = 10; in.livePower[2]      = 10;
    TankBattleTeamPlan plans[3]{};
    ComputeTankBattlePlans(in, plans);
    assert(plans[1].targetTanks == 5 && plans[2].targetTanks == 5);
    assert(plans[1].heavyPct == 35 && plans[2].heavyPct == 35);
    assert(!plans[1].surge && !plans[2].surge);

    // 2. Team 1 dominating (4-1 sectors + 6-1 tank kills + losing sector pressure on Team 2)
    //    -> Team 2 MUST receive extra tank cap (+3 up to 8) + 90% Heavy Tank Surge + 5s respawn,
    //       while dominating Team 1 is throttled down (4 tanks, 15% Heavy, 32s respawn)!
    in.sectorsOwned[1]    = 4; in.sectorsOwned[2]    = 1;
    in.recentTankKills[1] = 6; in.recentTankKills[2] = 1;
    in.livePower[1]       = 14; in.livePower[2]      = 4;
    in.enemyCapProg[2]    = 0.55f;
    ComputeTankBattlePlans(in, plans);
    assert(plans[2].dominance < -0.75f && plans[2].surge);
    assert(plans[2].targetTanks == 8 && plans[2].heavyPct == 90 && plans[2].lightPct == 0 && plans[2].respawnSec <= 6.0f);
    assert(plans[1].dominance >  0.50f && !plans[1].surge);
    assert(plans[1].targetTanks == 4 && plans[1].heavyPct == 15 && plans[1].respawnSec >= 30.0f);

    // 2b. Unlimited Tank Battle Cap (maxTanksPerTeam=0) & Player Hard Cap (>0)
    {
        TankBattleInputs big{};
        big.baseTanksPerTeam   = 15;
        big.maxTanksPerTeam    = 0; // unlimited!
        big.sectorsOwned[1]    = 4; big.sectorsOwned[2]    = 1;
        big.recentTankKills[1] = 8; big.recentTankKills[2] = 1;
        big.livePower[1]       = 40; big.livePower[2]      = 10;
        big.enemyCapProg[2]    = 0.6f;
        TankBattleTeamPlan bp[3]{};
        ComputeTankBattlePlans(big, bp);
        // Underdog surges proportionally ABOVE old 10-tank cap: 15 + max(3, round(15*0.45)=7) = 22
        assert(bp[2].surge && bp[2].targetTanks == 22 && bp[2].heavyPct == 90);
        assert(bp[1].targetTanks < 15 && bp[1].targetTanks >= 11);

        // Hard cap = 18 clamps underdog surge cleanly at 18
        big.maxTanksPerTeam = 18;
        ComputeTankBattlePlans(big, bp);
        assert(bp[2].targetTanks == 18 && bp[1].targetTanks <= 18);

        // Massive player scale (base=60, unlimited) scales cleanly with no 10/16 ceiling
        big.baseTanksPerTeam = 60;
        big.maxTanksPerTeam  = 0;
        ComputeTankBattlePlans(big, bp);
        assert(bp[2].targetTanks >= 80 && bp[2].targetTanks <= 999);
    }

    // 3. Sector blue/red capture zone membership (both 400m x 400m box AND full oriented blue/red sector strip!)
    const FVector gridC{ 10000.0f, 10000.0f, 0.0f };
    const FVector spPos{ 14000.0f,  6000.0f, 0.0f };
    assert( IsPointInSectorCaptureZone({ -6000.0f, 24000.0f, 0.0f }, true, gridC, spPos, 20000.0f));
    assert(!IsPointInSectorCaptureZone({ 35000.0f, 35000.0f, 0.0f }, true, gridC, spPos, 20000.0f));

    // Oriented strip test (frontAxis = +Y N-S like Kursk, stripDepth = +-200m, stripWidth = +-560m):
    // Tank 420m laterally on flank inside the same sector row -> INSIDE!
    assert( IsPointInOrientedSectorStrip({ 42000.0f, 14000.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f, 20000.0f, 56000.0f));
    // Tank 240m north/south in adjacent sector row -> STRICTLY OUTSIDE!
    assert(!IsPointInOrientedSectorStrip({     0.0f, 24000.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f, 1.0f, 20000.0f, 56000.0f));

    // 4. Weight-class anchor bonus: Heavy favors front/inner sector, Light favors wide flank
    const float hFront = ComputeTankBattleAnchorBonus(TankWeightClass::Heavy, 15.0f, true);
    const float hFlank = ComputeTankBattleAnchorBonus(TankWeightClass::Heavy, 105.0f, true);
    const float lFront = ComputeTankBattleAnchorBonus(TankWeightClass::ReconLight, 15.0f, true);
    const float lFlank = ComputeTankBattleAnchorBonus(TankWeightClass::ReconLight, 105.0f, true);
    const float hOut   = ComputeTankBattleAnchorBonus(TankWeightClass::Heavy, 15.0f, false);
    assert(hFront > hFlank && lFlank > lFront && hFront > hOut + 4000.0f);

    // 5. End-to-end DirectorTick in TankBattleMode: writes tank_battle_plan.txt + caches >=6 wide IN-SECTOR anchors
    //    (>=85m apart, strictly inside the blue/red strip, >=68m outside black circle) + distributes targets!
    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    wchar_t modDir[MAX_PATH]{};
    std::swprintf(modDir, MAX_PATH, L"%ls\\hll_tb_test_%lu", tmpDir, GetCurrentProcessId());
    CreateDirectoryW(modDir, nullptr);
    DirectorSetModDir(modDir);

    void* world = reinterpret_cast<void*>(0x10000);
    g_mock.flatGroundTrace = true;
    for (uint8_t tm = 1; tm <= 2; ++tm) {
        g_mock.hasObj[tm] = true;
        g_mock.objPos[tm][0] = 0.0f; g_mock.objPos[tm][1] = 0.0f; g_mock.objPos[tm][2] = 0.0f;
        g_mock.objSec[tm] = 3;
        g_mock.intel[tm].valid = true;
        g_mock.intel[tm].objPos[0] = 0.0f;
        g_mock.intel[tm].hasObjGridCenter = true;
        g_mock.intel[tm].objGridCenter[0] = 0.0f; g_mock.intel[tm].objGridCenter[1] = 0.0f;
        g_mock.intel[tm].objSectorHalfCm = 20000.0f;
        g_mock.intel[tm].hasObjStripBounds = true;
        g_mock.intel[tm].frontAxis[0] = (tm == 1) ? 1.0f : -1.0f;
        g_mock.intel[tm].frontAxis[1] = 0.0f;
        g_mock.intel[tm].objStripCenter[0] = 0.0f; g_mock.intel[tm].objStripCenter[1] = 0.0f;
        g_mock.intel[tm].objStripHalfWidthCm = 56000.0f;
        g_mock.intel[tm].sectorsOwned[1] = 4; g_mock.intel[tm].sectorsOwned[2] = 1;
        g_mock.intel[tm].enemyApproachPos[0] = (tm == 1) ? 30000.0f : -30000.0f;
    }

    std::vector<CachedTank> live;
    std::vector<TankDirectorFeedback> fbs;
    for (int i = 0; i < 4; ++i) {
        void* a1 = reinterpret_cast<void*>(0x81000 + i * 16);
        void* a2 = reinterpret_cast<void*>(0x82000 + i * 16);
        CachedTank c1{}; c1.actor = a1; c1.team = 1; c1.alive = true; c1.pos = { -22000.0f, static_cast<float>((i - 1) * 5000), 0.0f };
        CachedTank c2{}; c2.actor = a2; c2.team = 2; c2.alive = true; c2.pos = {  22000.0f, static_cast<float>((i - 1) * 5000), 0.0f };
        live.push_back(c1); live.push_back(c2);
        TankDirectorFeedback f1{}; f1.tankActor = a1; f1.team = 1; f1.pos = c1.pos; f1.hasCrew = true; f1.weightClass = (i < 2) ? TankWeightClass::Heavy : TankWeightClass::Medium;
        TankDirectorFeedback f2{}; f2.tankActor = a2; f2.team = 2; f2.pos = c2.pos; f2.hasCrew = true; f2.weightClass = TankWeightClass::ReconLight;
        fbs.push_back(f1); fbs.push_back(f2);
        DirectorRegisterTank(a1, 1, 1.0f);
        DirectorRegisterTank(a2, 2, 1.0f);
    }

    int64_t balTriggers = 0;
    for (int step = 0; step < 30; ++step) {
        DirectorTick(world, live, fbs, 55000.0f, true, 6.0f, true, false, false,
                     5.0f + step * 0.5f, balTriggers, true /*tankBattleMode*/, 5 /*baseTanks*/);
    }
    assert(balTriggers == 0); // Normal infantry ArmorBalance stays suppressed in TankBattleMode!

    const auto& bb1 = DirectorGetBlackboard(1);
    assert(bb1.anchorCount >= 6);
    // All cached anchors in Tank Battle Mode must be:
    //   (a) spaced >= 85m apart,
    //   (b) strictly INSIDE the active blue/red sector strip,
    //   (c) >= 68m outside the black circle center!
    for (int i = 0; i < bb1.anchorCount; ++i) {
        assert(IsPointInOrientedSectorStrip(bb1.anchors[i].pos, bb1.objStripCenter,
                                            bb1.frontAxis[0], bb1.frontAxis[1],
                                            bb1.objSectorHalfCm, bb1.objStripHalfWidthCm));
        assert(Dist2D(bb1.anchors[i].pos, bb1.objPos) >= 6799.0f);
        for (int j = i + 1; j < bb1.anchorCount; ++j) {
            assert(Dist2D(bb1.anchors[i].pos, bb1.anchors[j].pos) >= 8499.0f);
        }
    }

    // Verify tank_battle_plan.txt was written with underdog Team 2 boosted above dominating Team 1!
    wchar_t planPath[MAX_PATH]{};
    std::swprintf(planPath, MAX_PATH, L"%ls\\tank_battle_plan.txt", modDir);
    FILE* fp = _wfopen(planPath, L"rb");
    assert(fp != nullptr);
    char line[256]{};
    assert(std::fgets(line, sizeof(line), fp) != nullptr);
    std::fclose(fp);
    unsigned seq = 0;
    int t1T = 0, t1L = 0, t1M = 0, t1H = 0, t1S = 0, t2T = 0, t2L = 0, t2M = 0, t2H = 0, t2S = 0;
    float t1Cd = 0, t1Dom = 0, t2Cd = 0, t2Dom = 0;
    assert(std::sscanf(line, "%u|%d|%d|%d|%d|%f|%d|%f|%d|%d|%d|%d|%f|%d|%f",
                       &seq, &t1T, &t1L, &t1M, &t1H, &t1Cd, &t1S, &t1Dom,
                       &t2T, &t2L, &t2M, &t2H, &t2Cd, &t2S, &t2Dom) == 15);
    assert(t2T > t1T && t2H > t1H && t2Cd < t1Cd);

    DirectorClearTankBattlePlanFile();
    DirectorClearRedeployFile();
    DirectorClearBalanceFile();
    RemoveDirectoryW(modDir);
    std::puts("PASS: Tank Battle Mode Director (dynamic heavy boost, unlimited cap, blue/red zone, >=85m anchors & IPC)");
}

// ---------------------------------------------------------------------------
// Test 20: Tank Battle AI Difficulty Modes (Easy Miss/Turret/Tracks vs Normal vs Hard Hull Lock)
// ---------------------------------------------------------------------------
static void testTankBattleDifficultyFireControl() {
    g_mock.Reset();

    // 1. Non-TankBattle mode: ALWAYS HullCenter, zero deflection, 1.0x spread (zero regression!)
    for (int i = 0; i < 40; ++i) {
        const float r = (i + 0.5f) / 40.0f;
        const auto p = RollTankBattleApAimPlan(false, 0u /*Easy*/, r, r, r);
        assert(p.zone == TankApAimZone::HullCenter);
        assert(p.missYawDeflDeg == 0.0f && p.missPitchDeflDeg == 0.0f);
        assert(std::abs(p.spreadMult - 1.0f) < 1e-4f && std::abs(p.fireCdBonusSec) < 1e-4f);
    }

    // 2. Easy (0): intentional misses + turret + tracks ONLY, NEVER HullCenter, relaxed cadence & spread
    int eHull = 0, eTur = 0, eTrk = 0, eMiss = 0;
    for (int i = 0; i < 100; ++i) {
        const float rZone = (i + 0.5f) / 100.0f;
        const float rSide = ((i * 37) % 100) / 100.0f;
        const float rMag  = ((i * 53) % 100) / 100.0f;
        const auto p = RollTankBattleApAimPlan(true, 0u /*Easy*/, rZone, rSide, rMag);
        if (p.zone == TankApAimZone::HullCenter) eHull++;
        else if (p.zone == TankApAimZone::Turret) eTur++;
        else if (p.zone == TankApAimZone::Tracks) eTrk++;
        else if (p.zone == TankApAimZone::IntentMiss) {
            eMiss++;
            assert(std::hypot(p.missYawDeflDeg, p.missPitchDeflDeg) >= 0.78f);
        }
        assert(p.spreadMult >= 1.85f && p.fireCdBonusSec >= 1.35f && p.minStabSec >= 0.17f);
    }
    assert(eHull == 0 && eMiss == 36 && eTur == 34 && eTrk == 30);

    // 3. Normal (1): balanced mix covering all 4 aim zones
    int nHull = 0, nTur = 0, nTrk = 0, nMiss = 0;
    for (int i = 0; i < 100; ++i) {
        const float rZone = (i + 0.5f) / 100.0f;
        const auto p = RollTankBattleApAimPlan(true, 1u /*Normal*/, rZone, 0.25f, 0.5f);
        if (p.zone == TankApAimZone::HullCenter) nHull++;
        else if (p.zone == TankApAimZone::Turret) nTur++;
        else if (p.zone == TankApAimZone::Tracks) nTrk++;
        else if (p.zone == TankApAimZone::IntentMiss) nMiss++;
    }
    assert(nMiss == 16 && nTur == 26 && nTrk == 20 && nHull == 38);

    // 4. Hard (2): 100% precision Hull Center Lock, 0 misses, tight spread, fast fire cadence
    for (int i = 0; i < 50; ++i) {
        const float rZone = (i + 0.5f) / 50.0f;
        const auto p = RollTankBattleApAimPlan(true, 2u /*Hard*/, rZone, 0.7f, 0.5f);
        assert(p.zone == TankApAimZone::HullCenter);
        assert(p.missYawDeflDeg == 0.0f && p.missPitchDeflDeg == 0.0f);
        assert(p.spreadMult <= 0.70f && p.fireCdBonusSec <= -0.30f && p.minStabSec <= 0.10f);
    }

    // 5. ComputeTankAimPointEx: Turret aims higher, Tracks aims lower & laterally offset along target right vector
    g_mock.hullCenterZOff    = 115.0f; // realistic Tiger/Sherman hull center (~1.15m above ground)
    g_mock.hullBoundsTopZOff = 255.0f; // realistic turret roof (~2.55m above ground)
    void* dummyTgt = reinterpret_cast<void*>(0xA0000);
    const FVector tgtPos{ 20000.0f, 0.0f, 0.0f };
    const FQuat   tgtRot{ 0.0f, 0.0f, 0.0f, 1.0f }; // facing +X, right = +Y
    const FVector aimHull = ComputeTankAimPointEx(dummyTgt, tgtPos, tgtRot, -10.0f, 0.0f);
    const FVector aimTur  = ComputeTankAimPointEx(dummyTgt, tgtPos, tgtRot,  75.0f, 0.0f);
    const FVector aimTrk  = ComputeTankAimPointEx(dummyTgt, tgtPos, tgtRot, -76.0f, 140.0f);
    assert(aimTur.Z >= aimHull.Z + 55.0f);
    assert(aimTrk.Z <= aimHull.Z - 45.0f);
    assert(std::fabs(aimTrk.Y - aimHull.Y) >= 120.0f);
    g_mock.hullCenterZOff    = 0.0f;
    g_mock.hullBoundsTopZOff = 145.0f;

    // 6. ApplyAngularMissDeflection: +2.0 deg yaw deflects direction by ~2.0 deg
    const FVector baseDir{ 1.0f, 0.0f, 0.0f };
    const FVector missDir = ApplyAngularMissDeflection(baseDir, 2.0f, 0.3f);
    const float dotBM = baseDir.X * missDir.X + baseDir.Y * missDir.Y + baseDir.Z * missDir.Z;
    const float deflectDeg = std::acos(ClampF(dotBM, -1.0f, 1.0f)) * kRadDeg;
    assert(deflectDeg >= 1.9f && deflectDeg <= 2.2f);

    // 7. End-to-end StepFireControl: Easy IntentMiss fires wide (>=1.5 deg off center), Hard HullCenter fires dead-on (<0.25 deg)
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0xA5000);
    void* dummyTurret = reinterpret_cast<void*>(0xA5010);
    void* dummyCannon = reinterpret_cast<void*>(0xA5020);
    TankSeatInfo seats{};
    seats.turretComp   = dummyTurret;
    seats.mainCannon   = dummyCannon;
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;
    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1;
    shells.apSpeedCm = 93000.0f; shells.heSpeedCm = 52000.0f;
    shells.hasDistinctAp = true;

    const FVector targetCenter{ 25000.0f, 0.0f, 185.0f };
    auto fireWithPlan = [&](const TankApAimPlan& plan, uint8_t diff) -> float {
        g_mock.ws            = TankWeaponState{ 0 /*AP*/, 1 /*loaded*/, 0, 0, 0 };
        g_mock.hullQuat      = { 0.0f, 0.0f, 0.0f, 1.0f };
        g_mock.localYawDeg   = 0.0f;
        g_mock.localPitchDeg = 0.0f;
        g_mock.fireCalls     = 0;
        FcsTargetInput ti{};
        ti.hasTarget      = true;
        ti.isArmor        = true;
        ti.targetActor    = dummyTgt;
        ti.aimPos         = targetCenter;
        ti.tankBattleMode = true;
        ti.tankBattleDiff = diff;
        ti.apAimPlan      = plan;
        FcsState fcs{};
        float now = 20.0f;
        for (int s = 0; s < 40; ++s) {
            now += 0.05f;
            const auto r = StepFireControl(
                dummyWorld, dummyGS, dummyTank, seats, shells,
                { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
                0.0f, 0.0f, false, 1.0f, ti, fcs, now, 0.05f);
            if (r.fired && r.firedAp) {
                const float idealYaw = std::atan2(targetCenter.Y, targetCenter.X) * kRadDeg;
                const float firedYaw = std::atan2(g_mock.lastFireDir.Y, g_mock.lastFireDir.X) * kRadDeg;
                return std::fabs(WrapDeg(firedYaw - idealYaw));
            }
        }
        return -1.0f;
    };

    TankApAimPlan missPlan{};
    missPlan.zone = TankApAimZone::IntentMiss;
    missPlan.missYawDeflDeg = 2.0f;
    missPlan.missPitchDeflDeg = 0.2f;
    missPlan.spreadMult = 2.2f;
    missPlan.minStabSec = 0.50f;
    const float missYawErr = fireWithPlan(missPlan, 0u /*Easy*/);
    assert(missYawErr >= 1.5f && missYawErr <= 2.6f);

    const auto hardPlan = RollTankBattleApAimPlan(true, 2u /*Hard*/, 0.5f, 0.5f, 0.5f);
    const float hardYawErr = fireWithPlan(hardPlan, 2u /*Hard*/);
    assert(hardYawErr >= 0.0f && hardYawErr <= 0.25f);

    std::puts("PASS: Tank Battle AI Difficulty Modes (Easy Miss/Turret/Tracks, Normal mix, Hard Hull Lock & FCS deflection)");
}

// ---------------------------------------------------------------------------
// Test 21: Tank Battle 4-Grid (3x) vs 2-Col/2-Row Strip (1x) Capture Weight
// ---------------------------------------------------------------------------
static void testTankBattleFourGridAndStripWeights() {
    const FVector fourGridCenter{ 0.0f, 0.0f, 0.0f };
    const FVector stripCenter{ 0.0f, 15000.0f, 0.0f };
    const float frontX = 1.0f, frontY = 0.0f;
    const float halfDepthCm = 20000.0f;      // 400m deep (2 grids)
    const float stripHalfWidthCm = 60000.0f; // 1200m wide (full playable strip)

    // 1. Inside 4-grid strongpoint block (within +-200m in X and Y of fourGridCenter) -> 3x weight!
    assert(ComputeTankBattleCaptureWeight({ 0.0f, 0.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == kTankBattleFourGridWeight);
    assert(ComputeTankBattleCaptureWeight({ 18000.0f, -18000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == kTankBattleFourGridWeight);

    // 2. Outside 4-grid block, inside 2-col/2-row outer sector strip -> 1x weight!
    assert(ComputeTankBattleCaptureWeight({ 5000.0f, 35000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == kTankBattleStripWeight);
    assert(ComputeTankBattleCaptureWeight({ -15000.0f, -32000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == kTankBattleStripWeight);

    // 3. Outside 2-col/2-row strip (too deep in rear or past width) -> 0x weight!
    assert(ComputeTankBattleCaptureWeight({ 26000.0f, 0.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == 0);
    assert(ComputeTankBattleCaptureWeight({ 0.0f, 82000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm) == 0);

    // 4. 1 tank inside 4-grid (3) outweighs 2 tanks in outer strip (1 + 1 = 2)!
    const int pFourGrid = ComputeTankBattleCaptureWeight({ 4000.0f, 4000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm);
    const int pTwoStrip = ComputeTankBattleCaptureWeight({ 0.0f, 38000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm)
                        + ComputeTankBattleCaptureWeight({ 0.0f, -30000.0f, 0.0f }, fourGridCenter, stripCenter, frontX, frontY, halfDepthCm, stripHalfWidthCm);
    assert(pFourGrid == 3 && pTwoStrip == 2 && pFourGrid > pTwoStrip);

    // 5. Anchor bonus strongly favors 4-grid strongpoint for Heavy/Medium while still rewarding Light flanks in outer strip
    const float hFour = ComputeTankBattleAnchorBonus(TankWeightClass::Heavy, 15.0f, true, true);
    const float hStrip = ComputeTankBattleAnchorBonus(TankWeightClass::Heavy, 15.0f, true, false);
    const float lStripFlank = ComputeTankBattleAnchorBonus(TankWeightClass::ReconLight, 60.0f, true, false);
    assert(hFour > hStrip + 25.0f);
    assert(lStripFlank > 15.0f);

    std::puts("PASS: Tank Battle 4-grid (3x) vs 2-col/2-row strip (1x) capture weights & anchor bonuses");
}

// ---------------------------------------------------------------------------
// Test 22: AI Tank Targeting & Firing at Enemy Non-Tank Soft Vehicles (Trucks/Halftracks/Jeeps)
// ---------------------------------------------------------------------------
static void testSoftVehicleTargetingAndFireControl() {
    g_mock.Reset();

    // 1. Target priority scoring: Halftrack > Occupied Transport Truck > Occupied Jeep > Unoccupied Truck
    const float scHalftrack = ScoreSoftVehicleTarget(18000.0f, SoftVehicleKind::Halftrack, true,  10.0f);
    const float scTruckOcc  = ScoreSoftVehicleTarget(18000.0f, SoftVehicleKind::Truck,     true,  10.0f);
    const float scJeepOcc   = ScoreSoftVehicleTarget(18000.0f, SoftVehicleKind::Jeep,      true,  10.0f);
    const float scTruckEmp  = ScoreSoftVehicleTarget(18000.0f, SoftVehicleKind::Truck,     false, 10.0f);
    assert(scHalftrack > scTruckOcc && scTruckOcc > scJeepOcc && scJeepOcc > scTruckEmp);

    // 2. Gunner weapon arbitration for non-tank vehicles: HE when loaded, Coax MG while reloading, AP if enemy tank present
    GunnerWeaponInput in{};
    in.hasCoaxMg = true;
    in.hasMainCannon = true;
    in.hasInfantryTarget = true;
    in.isSoftVehicle = true;
    in.infDistCm = 14000.0f;
    in.mainCannonLoaded = true;
    in.mainCannonLoading = false;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonHe);

    in.mainCannonLoaded = false;
    in.mainCannonLoading = true;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::CoaxMg);

    in.mainCannonLoaded = true;
    in.mainCannonLoading = false;
    in.hasArmorTarget = true;
    in.tankIgnoreArmor = false;
    assert(DecideGunnerWeapon(in) == GunnerWeaponChoice::MainCannonAp);

    // 3. End-to-end StepFireControl direct-hit HE shot at moving enemy transport truck (leads velocity!)
    void* dummyWorld  = reinterpret_cast<void*>(0x10000);
    void* dummyGS     = reinterpret_cast<void*>(0x10010);
    void* dummyTank   = reinterpret_cast<void*>(0xB1000);
    void* dummyTruck  = reinterpret_cast<void*>(0xB2000);
    TankSeatInfo seats{};
    seats.turretComp   = reinterpret_cast<void*>(0xB1010);
    seats.mainCannon   = reinterpret_cast<void*>(0xB1020);
    seats.hasDriverBot = true;
    seats.hasGunnerBot = true;
    TankShellProfile shells{};
    shells.apAmmoId = 0; shells.heAmmoId = 1;
    shells.apSpeedCm = 93000.0f; shells.heSpeedCm = 52000.0f;
    shells.hasDistinctAp = true;

    g_mock.ws            = TankWeaponState{ 1 /*HE*/, 1 /*loaded*/, 0, 0, 0 };
    g_mock.hullQuat      = { 0.0f, 0.0f, 0.0f, 1.0f };
    g_mock.localYawDeg   = 0.0f;
    g_mock.localPitchDeg = 0.0f;
    g_mock.fireCalls     = 0;

    FcsTargetInput ti{};
    ti.hasTarget     = true;
    ti.isArmor       = false;
    ti.isSoftVehicle = true;
    ti.targetActor   = dummyTruck;
    ti.aimPos        = { 20000.0f, 0.0f, 150.0f };
    ti.targetVel     = { 0.0f, 900.0f, 0.0f }; // moving +Y at 9 m/s -> must lead +Y!
    FcsState fcs{};
    bool firedSoft = false;
    float now = 10.0f;
    for (int s = 0; s < 35; ++s) {
        now += 0.05f;
        const auto r = StepFireControl(
            dummyWorld, dummyGS, dummyTank, seats, shells,
            { 0.0f, 0.0f, 0.0f }, g_mock.hullQuat, 1, "ANC",
            0.0f, 0.0f, false, 1.2f, ti, fcs, now, 0.05f);
        if (r.fired) {
            firedSoft = true;
            assert(!r.firedAtArmor && !r.firedAp);
            assert(g_mock.lastFireDir.Y > 0.005f); // led the moving truck laterally!
            break;
        }
    }
    assert(firedSoft && g_mock.fireCalls == 1);

    std::puts("PASS: AI Tank non-tank vehicle (Truck/Halftrack/Jeep) scoring, HE/Coax arbitration & moving-target FCS");
}

// ---------------------------------------------------------------------------
// Test 23 (Round 5): No Mid-Combat Redeploy + Asymmetric Per-Team Tank Battle Counts
// ---------------------------------------------------------------------------
static void testRound5ActiveCombatNoRedeployAndPerTeamCounts() {
    g_mock.Reset();
    DirectorReset();

    // 1. IsTankInActiveCombat pure predicate checks
    void* t1 = reinterpret_cast<void*>(0xC1001);
    void* t2 = reinterpret_cast<void*>(0xC2001);
    CachedTank ct1{}; ct1.actor = t1; ct1.team = 1; ct1.pos = { 0.0f, 0.0f, 0.0f }; ct1.alive = true;
    CachedTank ct2{}; ct2.actor = t2; ct2.team = 2; ct2.pos = { 52000.0f, 0.0f, 0.0f }; ct2.alive = true; // 520m away
    std::vector<CachedTank> live{ ct1, ct2 };

    TankDirectorFeedback fb{};
    fb.tankActor = t1; fb.team = 1; fb.pos = ct1.pos;
    fb.noShotSec = 0.0f; // Transit resets noShotSec=0, MUST NOT falsely trigger inActiveCombat!
    fb.sinceLastShotSec = 45.0f;
    fb.crewState = 1; // Transit
    assert(!IsTankInActiveCombat(fb, live, false));
    assert(!IsTankInActiveCombat(fb, live, true)); // 520m > 350m and no arc/LOS/shot -> idle!

    fb.tookHitRecently = true;
    assert(IsTankInActiveCombat(fb, live, false));
    fb.tookHitRecently = false;

    fb.sinceLastShotSec = 12.0f; // < 18s real shot -> actively fighting!
    assert(IsTankInActiveCombat(fb, live, false));
    fb.sinceLastShotSec = 45.0f;

    fb.crewState = 2; // Engaging
    assert(IsTankInActiveCombat(fb, live, false));
    fb.crewState = 3; // Evading
    assert(IsTankInActiveCombat(fb, live, false));
    fb.crewState = 1;

    fb.hasEnemyArmorLos = true;
    assert(IsTankInActiveCombat(fb, live, false));
    fb.hasEnemyArmorLos = false;

    // Engaged alive enemy tank at 520m (well past old 140m cap!) MUST keep combat active!
    fb.engagedEnemyTank = t2;
    assert(IsTankInActiveCombat(fb, live, false));
    // Once that enemy tank is destroyed, no longer locked in combat
    live[1].alive = false;
    assert(!IsTankInActiveCombat(fb, live, false));
    live[1].alive = true;
    fb.engagedEnemyTank = nullptr;

    // Tank Battle Mode proximity: 320m (<350m) -> in combat; 420m with hasEnemyInArc -> in combat!
    live[1].pos = { 32000.0f, 0.0f, 0.0f };
    assert(IsTankInActiveCombat(fb, live, true));
    live[1].pos = { 42000.0f, 0.0f, 0.0f };
    assert(!IsTankInActiveCombat(fb, live, true));
    fb.hasEnemyInArc = true;
    assert(IsTankInActiveCombat(fb, live, true));
    fb.hasEnemyInArc = false;

    // 2. End-to-end DirectorTick in Tank Battle Mode: sector falls + tank is far in rear with high hops,
    //    BUT actively engaging an enemy tank -> MUST NOT redeploy back to defense point!
    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    wchar_t modDir[MAX_PATH]{};
    std::swprintf(modDir, MAX_PATH, L"%ls\\hll_r5_combat_test_%lu", tmpDir, GetCurrentProcessId());
    CreateDirectoryW(modDir, nullptr);
    DirectorSetModDir(modDir);

    void* dummyWorld = reinterpret_cast<void*>(0x10000);
    g_mock.flatGroundTrace = true;
    g_mock.hasObj[1] = true;
    g_mock.objPos[1][0] = 0.0f; g_mock.objPos[1][1] = 0.0f; g_mock.objPos[1][2] = 0.0f;
    g_mock.objSec[1] = 3;
    g_mock.intel[1].valid = true;
    g_mock.intel[1].enemyApproachPos[0] = 20000.0f;
    g_mock.intel[1].sectorsOwned[1] = 2; g_mock.intel[1].sectorsOwned[2] = 2;

    CachedTank fighting{}; fighting.actor = t1; fighting.team = 1; fighting.pos = { -60000.0f, 0.0f, 0.0f }; fighting.alive = true;
    CachedTank foe{};      foe.actor      = t2; foe.team      = 2; foe.pos      = { -35000.0f, 0.0f, 0.0f }; foe.alive      = true;
    std::vector<CachedTank> liveBattle{ fighting, foe };

    TankDirectorFeedback fbFight{};
    fbFight.tankActor        = t1;
    fbFight.team             = 1;
    fbFight.pos              = fighting.pos;
    fbFight.hasCrew          = true;
    fbFight.distToHumanCm    = 60000.0f;
    fbFight.consecHops       = 7;
    fbFight.stallSec         = 95.0f;
    fbFight.sinceLastShotSec = 4.0f;    // actively firing!
    fbFight.crewState        = 2;       // Engaging!
    fbFight.engagedEnemyTank = t2;
    std::vector<TankDirectorFeedback> fbsBattle{ fbFight };
    DirectorRegisterTank(t1, 1, 1.0f);

    int64_t bal = 0;
    for (int t = 2; t <= 120; ++t) {
        if (t == 40) g_mock.objSec[1] = 2; // Sector falls mid-battle!
        DirectorTick(dummyWorld, liveBattle, fbsBattle, 55000.0f, false, 6.0f, true, false, false,
                     static_cast<float>(t), bal, true /*tankBattleMode*/, 5, 0, 7 /*T1*/, 3 /*T2*/);
    }
    wchar_t redepPath[MAX_PATH]{};
    std::swprintf(redepPath, MAX_PATH, L"%ls\\armor_redeploy.txt", modDir);
    FILE* fpR = _wfopen(redepPath, L"rb");
    assert(fpR == nullptr); // ZERO mid-combat redeploys even after sector fell & 120s elapsed!

    // 3. Asymmetric Per-Team Tank Counts (e.g. 8 vs 3):
    //    At even sectors/kills & proportional livePower (16 vs 6 = 2.0/base each), dominance MUST be ~0
    //    and targetTanks MUST stay strictly 8 vs 3 (NOT flattened to 5 vs 5 or false-surged)!
    TankBattleInputs asym{};
    asym.baseTanksPerTeam   = 5;
    asym.baseTanksTeam[1]   = 8;
    asym.baseTanksTeam[2]   = 3;
    asym.maxTanksPerTeam    = 0;
    asym.sectorsOwned[1]    = 2; asym.sectorsOwned[2]    = 2;
    asym.recentTankKills[1] = 2; asym.recentTankKills[2] = 2;
    asym.livePower[1]       = 16; asym.livePower[2]      = 6;
    TankBattleTeamPlan ap[3]{};
    ComputeTankBattlePlans(asym, ap);
    assert(std::fabs(ap[1].dominance) < 0.05f && std::fabs(ap[2].dominance) < 0.05f);
    assert(ap[1].targetTanks == 8 && ap[2].targetTanks == 3);
    assert(!ap[1].surge && !ap[2].surge);

    // Underdog Team 2 (base 3) falling behind 4-1 sectors -> Team 2 surges around its base 3 (6 tanks, 90% Heavy),
    // while Team 1 throttles around its own base 8 (6..7 tanks, 15% Heavy)!
    asym.sectorsOwned[1]    = 4; asym.sectorsOwned[2]    = 1;
    asym.recentTankKills[1] = 7; asym.recentTankKills[2] = 1;
    asym.livePower[1]       = 22; asym.livePower[2]      = 2;
    asym.enemyCapProg[2]    = 0.55f;
    ComputeTankBattlePlans(asym, ap);
    assert(ap[2].surge && ap[2].targetTanks == 6 && ap[2].heavyPct == 90);
    assert(!ap[1].surge && ap[1].targetTanks >= 6 && ap[1].targetTanks < 8 && ap[1].heavyPct == 15);

    // Verify tank_battle_plan.txt written by DirectorTick above reflected asymmetric T1=7 vs T2=3!
    wchar_t planPath[MAX_PATH]{};
    std::swprintf(planPath, MAX_PATH, L"%ls\\tank_battle_plan.txt", modDir);
    FILE* fpP = _wfopen(planPath, L"rb");
    assert(fpP != nullptr);
    char line[256]{};
    assert(std::fgets(line, sizeof(line), fpP) != nullptr);
    std::fclose(fpP);
    unsigned seq = 0;
    int t1T = 0, t1L = 0, t1M = 0, t1H = 0, t1S = 0, t2T = 0, t2L = 0, t2M = 0, t2H = 0, t2S = 0;
    float t1Cd = 0, t1Dom = 0, t2Cd = 0, t2Dom = 0;
    assert(std::sscanf(line, "%u|%d|%d|%d|%d|%f|%d|%f|%d|%d|%d|%d|%f|%d|%f",
                       &seq, &t1T, &t1L, &t1M, &t1H, &t1Cd, &t1S, &t1Dom,
                       &t2T, &t2L, &t2M, &t2H, &t2Cd, &t2S, &t2Dom) == 15);
    assert(t1T >= 6 && t2T <= 4 && t1T > t2T);

    DirectorClearTankBattlePlanFile();
    DirectorClearRedeployFile();
    DirectorClearBalanceFile();
    RemoveDirectoryW(modDir);
    std::puts("PASS: Round 5 Active-Combat No-Redeploy & Asymmetric Per-Team Tank Battle Counts (8v3 / 7v3)");
}

int main() {
    testSolveSpgArtilleryPitch();
    testDecideTankAmmoAction();
    testArmorCapExclusionAndSpgActivation();
    testStepFireControlReq6NoUnload();
    testStepFireControlSpgIndirectAndCasemate();
    testDirectorSpgCapExclusionAndRedeploy();
    testCivilWarAndCustomFactionArmorTeamKeying();
    testDualBuildPeClassification();
    testP2CombinedArmsSynergyAndTankIgnoreArmor();
    testReqACoaxHullMgAndAtPriority();
    testReqBDirectorDriveAndHumanHandoff();
    testReqCFrontArmorThreatFacingAndEvade();
    testRound3StableDrivingAndHullLock();
    testRound3AntiJamAndRedeployCooldowns();
    testRound3InfiniteReserveWithReload();
    testRound3AttackingSpgRearHold();
    testRound3HeCoverBlindFireAndEnemyOp();
    testRound4DrownExplodeWallHeAndZeroFskp();
    testTankBattleModeDirector();
    testTankBattleDifficultyFireControl();
    testTankBattleFourGridAndStripWeights();
    testSoftVehicleTargetingAndFireControl();
    testRound5ActiveCombatNoRedeployAndPerTeamCounts();
    return 0;
}
