// =============================================================================
// HLLBotFix Native C++ AI Tank Engine — Clean Orchestrator Facade
//
// 3-Layer Decoupled Architecture:
//   - tank_platform.*  : UE4.25 engine adapter + native 3D/2D audio fix
//   - armor_director.* : 2Hz Armored Battle Director + shared blackboard + <=12 ray/f anchor cache
//   - tank_crew.*      : 4-State Commander (4Hz) + Driver (20Hz) + Gunner
//   - tank_fcs.*       : 0.03 deg 2-iter ballistic math + lazy-swept turret unjamming
// =============================================================================

#include "tank_engine.h"
#include "tank_platform.h"
#include "tank_fcs.h"
#include "armor_director.h"
#include "tank_crew.h"
#include "ai_perf.h"
#include "ai_engine.h"

#include <cmath>
#include <unordered_map>
#include <vector>

namespace HLLTank {

namespace {

Config g_cfg{};
Stats  g_stats{};

void*    g_lastWorld        = nullptr;
float    g_lastWorldTime    = -1.0f;
float    g_nextTankScanAt   = -1.0f;
float    g_nextSeatScanAt   = -1.0f;
float    g_nextDiagAt          = -1.0f;
bool     g_prevTanksEnabled    = true;
bool     g_prevTankIgnoreArmor = false;
uint32_t g_nextSlotIdx         = 0;

std::vector<void*>                       g_cachedTankPtrs;
std::vector<CachedTank>                  g_liveTankSnapshot;
std::vector<TankDirectorFeedback>        g_feedbackScratch;
std::unordered_map<void*, TankUnit>      g_units;
std::unordered_map<const void*, float>   g_evictedCrewBots;

} // namespace

bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...)) {
    if (!PlatformInit(gameBase, logFn)) return false;
    DirectorInit();
    if (logFn) {
        logFn("HLLTank: Armored Battle Director + 3-Layer Tank Engine initialized (PhysX Drive + Turret2 + Native 3D Audio).");
    }
    return true;
}

void SetModDir(const wchar_t* modDirW) {
    DirectorSetModDir(modDirW);
}

void Reset() {
    g_lastWorld        = nullptr;
    g_lastWorldTime    = -1.0f;
    g_nextTankScanAt   = -1.0f;
    g_nextSeatScanAt   = -1.0f;
    g_nextDiagAt          = -1.0f;
    g_prevTanksEnabled    = g_cfg.tanksEnabled;
    g_prevTankIgnoreArmor = g_cfg.tankIgnoreArmor;
    g_nextSlotIdx         = 0;
    g_cachedTankPtrs.clear();
    g_liveTankSnapshot.clear();
    g_feedbackScratch.clear();
    g_units.clear();
    g_evictedCrewBots.clear();
    CrewClearAllTanks();
    PlatformReset();
    DirectorReset();
    g_stats = Stats{};
}

void ClearAllTanks() {
    const size_t prevUnits = g_units.size();
    const size_t prevTanks = g_cachedTankPtrs.size();

    for (auto& kv : g_units) {
        if (IsValidUObject(kv.first) && kv.second.lastAiDriverCtrl) {
            TankSeatInfo seats{};
            if (InspectTankSeats(kv.first, seats) && IsValidUObject(seats.tm)) {
                ReleaseAiDriverOverride(seats.tm, kv.second.lastAiDriverCtrl);
            }
        }
    }

    g_cachedTankPtrs.clear();
    g_liveTankSnapshot.clear();
    g_feedbackScratch.clear();
    g_units.clear();
    g_evictedCrewBots.clear();
    g_nextTankScanAt = 0.0f;
    g_nextSeatScanAt = 0.0f;
    g_nextSlotIdx    = 0;

    CrewClearAllTanks();
    PlatformReset();
    DirectorClearAllTanks();

    g_stats.activeTanks   = 0;
    g_stats.activeDrivers = 0;
    g_stats.activeGunners = 0;

    if (auto logFn = PlatformGetLogFn()) {
        logFn("HLLTank: ClearAllTanks() completed (cleared %zu tracked tanks, %zu crew units; TanksEnabled=%d ArmorBalance=%d preserved).",
              prevTanks, prevUnits, g_cfg.tanksEnabled ? 1 : 0, g_cfg.enableArmorBalance ? 1 : 0);
    }
}

bool IsEvictedCrewBot(const void* pawn) {
    if (!pawn) return false;
    return g_evictedCrewBots.find(pawn) != g_evictedCrewBots.end();
}

void NotifyCrewBotEvicted(void* seat, void* evictedBot) {
    (void)seat;
    if (!evictedBot) return;
    g_evictedCrewBots[evictedBot] = (g_lastWorldTime > 0.0f) ? (g_lastWorldTime + 15.0f) : 15.0f;
}

bool QueryEnemyTankForAT(uint8_t botTeam, const float* botPos3, float minDistCm, float maxDistCm,
                         void** outTankActor, float* outAimPos3, float* outDistCm) {
    if (!botPos3 || !outTankActor || !outAimPos3 || !outDistCm || (botTeam != 1 && botTeam != 2)) return false;
    const FVector bpos{ botPos3[0], botPos3[1], botPos3[2] };
    void*   bestActor = nullptr;
    FVector bestAim{};
    float   bestScore = 1e30f;
    float   bestDist  = 0.0f;

    for (const auto& lt : g_liveTankSnapshot) {
        if (lt.team == botTeam || (lt.team != 1 && lt.team != 2) || !lt.alive) continue;
        if (!IsValidUObject(lt.actor)) continue;
        const float d = Dist2D(bpos, lt.pos);
        if (d < minDistCm || d > maxDistCm) continue;
        const float hullYaw  = QuatYawDeg(lt.quat) * kDegRad;
        const float toBotX   = (bpos.X - lt.pos.X) / std::max(1.0f, d);
        const float toBotY   = (bpos.Y - lt.pos.Y) / std::max(1.0f, d);
        const float frontDot = std::cos(hullYaw) * toBotX + std::sin(hullYaw) * toBotY;
        const float score    = d * ((frontDot < 0.35f) ? 0.78f : 1.0f);
        if (score < bestScore) {
            bestScore = score;
            bestActor = lt.actor;
            GetTankHullCenter(lt.actor, lt.pos, bestAim);
            bestDist  = d;
        }
    }
    if (!bestActor) return false;
    *outTankActor = bestActor;
    outAimPos3[0] = bestAim.X;
    outAimPos3[1] = bestAim.Y;
    outAimPos3[2] = bestAim.Z;
    *outDistCm    = bestDist;
    return true;
}

int QueryFriendlyArmorState(uint8_t team, FriendlyTankInfo* outTanks, int maxTanks) {
    if (!outTanks || maxTanks <= 0 || (team != 1 && team != 2)) return 0;
    int count = 0;
    for (const auto& lt : g_liveTankSnapshot) {
        if (count >= maxTanks) break;
        if (lt.team != team || !lt.alive || !IsValidUObject(lt.actor)) continue;
        auto it = g_units.find(lt.actor);
        if (it == g_units.end()) continue;
        const auto& u = it->second;

        TankSeatInfo seats{};
        InspectTankSeats(lt.actor, seats);

        FriendlyTankInfo info{};
        info.actor = lt.actor;
        info.pos[0] = lt.pos.X;
        info.pos[1] = lt.pos.Y;
        info.pos[2] = lt.pos.Z;
        if (u.order.hasAnchorPos) {
            info.anchorPos[0] = u.order.anchorPos.X;
            info.anchorPos[1] = u.order.anchorPos.Y;
            info.anchorPos[2] = u.order.anchorPos.Z;
        }
        info.hullYawDeg    = QuatYawDeg(lt.quat);
        info.fwdSpeedCms   = u.lastFwdSpd;
        info.stallSec      = u.stallSec;
        info.crewState     = static_cast<uint8_t>(u.state);
        info.hasAnchor     = u.order.hasAnchorPos;
        info.hasMainCannon = IsValidUObject(seats.mainCannon);
        info.isCombatReady = (u.hasDriverBot || u.hasGunnerBot) && u.stallSec < 18.0f && !u.requestRedeploy;
        outTanks[count++]  = info;
    }
    return count;
}

void NotifyInfantryDamaged(uint8_t victimTeam, const float* victimPos3, bool killed) {
    if (!victimPos3 || (victimTeam != 1 && victimTeam != 2) || g_lastWorldTime < 0.0f) return;
    const FVector vp{ victimPos3[0], victimPos3[1], victimPos3[2] };
    for (auto& kv : g_units) {
        NotifyUnitInfantryDamaged(kv.first, kv.second, victimTeam, vp, killed, g_lastWorldTime);
    }
}

void Tick(void* gameState, float deltaSeconds) {
    if (!PlatformIsReady() || !g_cfg.enabled || !gameState) return;
    HLLPerf::ScopedTimer totalTimer(HLLPerf::Section::TankTotal);

    void* world = GetActorWorld(gameState);
    if (!world) return;
    const float now = GetWorldTime(world);
    if (now < 0.0f) return;

    if (world != g_lastWorld || (g_lastWorldTime > 5.0f && now < g_lastWorldTime - 5.0f)) {
        Reset();
        g_lastWorld      = world;
        g_lastWorldTime  = now;
        g_nextTankScanAt = now;
        g_nextSeatScanAt = now;
        g_nextDiagAt     = now + 6.0f;
    }
    if (now <= g_lastWorldTime + 1e-4f) return;

    const float worldDt = now - g_lastWorldTime;
    const float rawDt   = (worldDt > 0.0f && worldDt <= 0.5f)
        ? worldDt
        : ((deltaSeconds > 0.0f && deltaSeconds <= 0.5f) ? deltaSeconds : worldDt);
    const float dt = ClampF(rawDt, 0.001f, 0.25f);
    g_lastWorldTime = now;
    g_stats.ticks++;

    // Prune expired crew-eviction records
    for (auto it = g_evictedCrewBots.begin(); it != g_evictedCrewBots.end(); ) {
        if (now > it->second || !IsValidUObject(it->first)) it = g_evictedCrewBots.erase(it);
        else ++it;
    }

    // Periodic tank actor scan (0.5 Hz = 2.0s; immediate rescan ONLY if a cached tank pointer becomes invalid)
    bool cachedInvalid = false;
    for (void* tk : g_cachedTankPtrs) {
        if (!IsValidUObject(tk)) { cachedInvalid = true; break; }
    }
    if (now >= g_nextTankScanAt || cachedInvalid) {
        g_nextTankScanAt = now + 2.0f;
        ScanWorldTanks(world, g_cachedTankPtrs);
    }
    BuildLiveTankSnapshot(g_cachedTankPtrs, now, g_liveTankSnapshot);

    // Prune destroyed tanks from crew unit map
    for (auto it = g_units.begin(); it != g_units.end(); ) {
        bool found = false;
        for (const auto& lt : g_liveTankSnapshot) {
            if (lt.actor == it->first) { found = true; break; }
        }
        if (!found) it = g_units.erase(it);
        else ++it;
    }

    auto logFn = PlatformGetLogFn();

    // Master TanksEnabled switch
    if (!g_cfg.tanksEnabled) {
        if (g_prevTanksEnabled) {
            g_prevTanksEnabled = false;
            DirectorOnTanksDisabled();
            if (logFn) logFn("HLLTank: TanksEnabled=0 -> pausing AI tank crewing/driving/gunnery & ArmorBalance.");
        }
        for (const auto& lt : g_liveTankSnapshot) {
            auto it = g_units.find(lt.actor);
            if (it == g_units.end()) continue;
            TankSeatInfo seats{};
            InspectTankSeats(lt.actor, seats);
            if (seats.hasDriverBot && !seats.hasHumanInside && IsValidUObject(seats.tm)) {
                ApplyFullTankBrake(seats.tm);
            }
            ReleaseAiDriverOverride(seats.tm, it->second.lastAiDriverCtrl);
            UpdateTankAudioNative(lt.actor, seats.mainCannon, lt.team, seats.hasHumanInside, it->second.audio);
            it->second.hasDriverBot = false;
            it->second.hasGunnerBot = false;
        }
        g_stats.activeTanks   = 0;
        g_stats.activeDrivers = 0;
        g_stats.activeGunners = 0;
        return;
    }
    if (!g_prevTanksEnabled) {
        g_prevTanksEnabled = true;
        if (logFn) logFn("HLLTank: TanksEnabled=1 -> resuming AI tank crewing/driving/gunnery & ArmorBalance.");
    }
    if (g_cfg.tankIgnoreArmor != g_prevTankIgnoreArmor) {
        g_prevTankIgnoreArmor = g_cfg.tankIgnoreArmor;
        if (logFn) {
            logFn("HLLTank: TankIgnoreArmor=%d -> %s",
                  g_cfg.tankIgnoreArmor ? 1 : 0,
                  g_cfg.tankIgnoreArmor ? "ignoring enemy armor (HE infantry support only)." : "resuming anti-armor engagement.");
        }
    }

    // Guard SeatUnseatedTankerBots: scan PlayerArray ONLY when at least one live tank has an unseated
    // driver/gunner slot AND 0.40s interval has elapsed (eliminates per-frame scan spike!)
    if (now >= g_nextSeatScanAt && HasAnyUnseatedTankSlot(g_liveTankSnapshot)) {
        g_nextSeatScanAt = now + 0.40f;
        SeatUnseatedTankerBots(gameState, g_liveTankSnapshot, now, IsEvictedCrewBot);
    }

    // Collect seat snapshots + Director feedback for all live tanks
    float humanPos[3] = {};
    const bool hasHuman = HLLAI::GetHumanPosition(humanPos);

    static std::vector<TankSeatInfo> s_seats;
    s_seats.resize(g_liveTankSnapshot.size());
    g_feedbackScratch.clear();
    g_feedbackScratch.reserve(g_liveTankSnapshot.size());

    for (size_t i = 0; i < g_liveTankSnapshot.size(); ++i) {
        const auto& lt = g_liveTankSnapshot[i];
        auto& seats    = s_seats[i];
        InspectTankSeats(lt.actor, seats);

        if (!seats.hasDriverBot && !seats.hasGunnerBot) {
            auto it = g_units.find(lt.actor);
            if (it != g_units.end()) {
                ReleaseAiDriverOverride(seats.tm, it->second.lastAiDriverCtrl);
                UpdateTankAudioNative(lt.actor, seats.mainCannon, lt.team, seats.hasHumanInside, it->second.audio);
                it->second.hasDriverBot = false;
                it->second.hasGunnerBot = false;
            } else if (seats.hasHumanInside) {
                DisableTankInactivityMonitor(lt.actor);
            }
            continue;
        }

        const bool isNew = (g_units.find(lt.actor) == g_units.end());
        auto& u = g_units[lt.actor];
        u.team         = lt.team;
        u.hasDriverBot = seats.hasDriverBot;
        u.hasGunnerBot = seats.hasGunnerBot;
        if (isNew) {
            u.slotIdx          = g_nextSlotIdx++;
            const float phase  = static_cast<float>(u.slotIdx & 3u);
            u.nextApScanAt     = now + phase * 0.06f;
            u.nextHeScanAt     = now + phase * 0.09f;
            u.nextDriverTickAt = now + phase * 0.012f;
        }
        DirectorRegisterTank(lt.actor, lt.team, now);
        DisableTankInactivityMonitor(lt.actor);
        UpdateTankAudioNative(lt.actor, seats.mainCannon, lt.team, seats.hasHumanInside, u.audio);
        TankDirectorFeedback fb = BuildUnitFeedback(lt.actor, lt.pos, u);
        fb.hasHumanInside = seats.hasHumanInside;
        fb.hasMainCannon  = IsValidUObject(seats.mainCannon);
        fb.distToHumanCm  = hasHuman ? std::hypot(humanPos[0] - lt.pos.X, humanPos[1] - lt.pos.Y) : 1e9f;
        g_feedbackScratch.push_back(fb);
    }

    // Layer 1: 2Hz Armored Battle Director + Incremental Anchor Cache (<=12 rays/frame)
    {
        HLLPerf::ScopedTimer dirTimer(HLLPerf::Section::ArmorDir);
        DirectorTick(world, g_liveTankSnapshot, g_feedbackScratch,
                     g_cfg.tankRangeCm, g_cfg.enableArmorBalance, g_cfg.balanceScoreThresh,
                     g_cfg.tanksEnabled, g_cfg.tankIgnoreArmor, now, g_stats.balanceTriggers);
    }

    // Layer 2 & 3: Per-Tank Commander/Driver (Crew) + Ballistic FCS (Gunner)
    int32_t actTanks = 0, actDrv = 0, actGun = 0;
    for (size_t i = 0; i < g_liveTankSnapshot.size(); ++i) {
        const auto& lt    = g_liveTankSnapshot[i];
        const auto& seats = s_seats[i];
        if (!seats.hasDriverBot && !seats.hasGunnerBot) continue;

        auto& u = g_units[lt.actor];
        actTanks++;
        if (seats.hasDriverBot && IsValidUObject(seats.tm)) actDrv++;
        if (seats.hasGunnerBot && IsValidUObject(seats.turretComp)) actGun++;

        {
            HLLPerf::ScopedTimer crewTimer(HLLPerf::Section::TankCrew);
            StepUnitCommanderAndDriver(world, gameState, lt.actor, seats, lt.pos, lt.quat,
                                       g_liveTankSnapshot, g_cfg, g_stats, u, now, dt);
        }
        if (seats.hasGunnerBot && IsValidUObject(seats.turretComp)) {
            HLLPerf::ScopedTimer fcsTimer(HLLPerf::Section::TankFcs);
            StepUnitGunner(world, gameState, lt.actor, seats, lt.pos, lt.quat,
                           g_cfg, g_stats, u, now, dt);
        }
    }

    g_stats.activeTanks   = actTanks;
    g_stats.activeDrivers = actDrv;
    g_stats.activeGunners = actGun;

    // Periodic 6s telemetry (preserves exact HLLTank diag / unit log schema for QA scripts)
    if (now >= g_nextDiagAt && logFn && actTanks > 0) {
        g_nextDiagAt = now + 6.0f;
        const double stillPct = g_stats.totalShots > 0
            ? (100.0 * static_cast<double>(g_stats.stillShots) / static_cast<double>(g_stats.totalShots)) : 100.0;
        const double avgApAimErr = g_stats.apAimSamples > 0
            ? (g_stats.apAimErrSumDeg / static_cast<double>(g_stats.apAimSamples)) : 0.0;
        logFn("HLLTank diag: activeTanks=%d (drv=%d, gun=%d) humanHold=%d AP=%lld(h=%lld/m=%lld) apAimErr=%.2f HE=%lld(h=%lld/m=%lld) heBlocked=%lld simFx=%lld stillFire=%.0f%%(%lld/%lld) repos=%lld(closeIn=%lld) laneRepos=%lld bal=%lld fSkip=%lld turretUpd=%lld unjam=%lld stuckEsc=%lld unstuck=%lld maxStall=%.0fs maxSpd=%.0f maxRpm=%.0f",
              actTanks, actDrv, actGun, g_stats.humanHoldBrakes,
              static_cast<long long>(g_stats.nativeApShots), static_cast<long long>(g_stats.apHits), static_cast<long long>(g_stats.apMisses),
              avgApAimErr,
              static_cast<long long>(g_stats.nativeHeShots), static_cast<long long>(g_stats.heHits), static_cast<long long>(g_stats.heMisses),
              static_cast<long long>(g_stats.heBlocked),
              static_cast<long long>(g_stats.cannonFireFx),
              stillPct, static_cast<long long>(g_stats.stillShots), static_cast<long long>(g_stats.totalShots),
              static_cast<long long>(g_stats.reposCount), static_cast<long long>(g_stats.closeInRepos),
              static_cast<long long>(g_stats.laneRepos),
              static_cast<long long>(g_stats.balanceTriggers),
              static_cast<long long>(g_stats.friendlySkips),
              static_cast<long long>(g_stats.turretUpdates),
              static_cast<long long>(g_stats.turretUnjams),
              static_cast<long long>(g_stats.stuckEscapes),
              static_cast<long long>(g_stats.unstuckHops),
              g_stats.maxStallSec, g_stats.maxFwdSpeedCms, g_stats.maxEngineRpm);

        for (const auto& lt : g_liveTankSnapshot) {
            auto it = g_units.find(lt.actor);
            if (it == g_units.end() || (!it->second.hasDriverBot && !it->second.hasGunnerBot)) continue;
            const auto& u = it->second;
            logFn("HLLTank unit: team=%u st=%s%s drv=%d gun=%d hold=%d gear=%d(raw=%d) spd=%.0f rpm=%.0f steer=%.2f thr=%.2f err=%.1f yaw=%.1f turYaw=%.1f/%.1f turPit=%.1f bErr=%.2f stab=%.2f gate=%s brk=%.0f unjam=%d navPath=%d/%d sc=%.1f tgt=%d(%s) pos=(%.0f,%.0f,%.0f) watch=%.0f align=%d",
                  u.team, CrewStateName(u.state), DirectorIsTankHunter(lt.actor) ? "[H]" : "",
                  u.hasDriverBot ? 1 : 0, u.hasGunnerBot ? 1 : 0, u.lastHoldHuman ? 1 : 0,
                  u.curGear, u.dbgRawGear, u.lastFwdSpd, u.lastRpm, u.curSteer, u.curThrottle,
                  u.lastErrDeg, u.prevHullYawDeg, u.fcs.lastTurretYaw, u.fcs.wantTurretYaw, u.fcs.lastTurretPitch,
                  u.fcs.dbgBarrelErrDeg, u.fcs.turretStableSec, u.fcs.dbgFireGate ? u.fcs.dbgFireGate : "?",
                  u.bracketZCm, u.fcs.unjamStage, u.navPathIdx, u.navPathCount,
                  DirectorGetTankBalanceScore(lt.actor),
                  u.hasTarget ? 1 : 0, u.targetIsArmor ? "AP" : "HE",
                  lt.pos.X, lt.pos.Y, lt.pos.Z,
                  u.order.hasWatchPos ? u.order.watchYawDeg : 0.0f,
                  u.aligningHull ? 1 : 0);
        }
    }
}

Config& GetConfig() { return g_cfg; }
const Stats& GetStats() { return g_stats; }

} // namespace HLLTank
