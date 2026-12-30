// =============================================================================
// HLLTank Armored Battle Director & Shared Blackboard Implementation
// =============================================================================

#include "armor_director.h"
#include "tank_fcs.h"
#include "nav_recast.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <unordered_map>

namespace HLLTank {

namespace {

struct RawAnchorCand {
    float cx            = 0.0f;
    float cy            = 0.0f;
    float flankAngleDeg = 0.0f;
    bool  fromNav       = false;
};

struct ScreenedAnchorCand {
    float cx            = 0.0f;
    float cy            = 0.0f;
    float groundZ       = 0.0f;
    float normZ         = 1.0f;
    float ridgeAdvCm    = 0.0f;
    float flankAngleDeg = 0.0f;
    bool  roughLos      = false;
    float roughScore    = 0.0f;
};

struct TeamAnchorCache {
    bool                            initialized       = false;
    bool                            scanComplete      = false;
    bool                            isDefending       = false;
    bool                            seededSpearhead   = false;
    bool                            seededDefense     = false;
    bool                            seededTankBattle  = false;
    uint8_t                         sectorIdx         = 255;
    FVector                         seedObjPos{};
    bool                            objGroundSnapped  = false;
    int                             stage             = 0; // 0=StageA, 1=StageB
    size_t                          stageAIdx         = 0;
    size_t                          stageBIdx         = 0;
    int                             stageBSubstep     = 0; // 0=foot+cardinal, 1=diag+parabolic
    bool                            hasStageAFallback = false;
    ScreenedAnchorCand              stageAFallback{};
    std::vector<RawAnchorCand>      rawCands;
    std::vector<ScreenedAnchorCand> stageBCands;
};

struct TankDirectorRecord {
    uint8_t            team               = 0;
    uint8_t            lastObjSector      = 255;
    float              spawnedAt          = -1.0f;
    bool               isHunter           = false;
    void*              hunterTarget       = nullptr;
    ArmorOrder         order{};
    int                avoidAnchorIdx     = -1;
    float              avoidAnchorUntil   = 0.0f;
    float              flankOrderUntil    = 0.0f;
    float              evadeOrderUntil    = 0.0f;
    float              evadeCooldownUntil = 0.0f;
    float              lastBalanceScore   = 0.0f;
    float              strandedSec        = 0.0f;
    float              fallbackStallSec   = 0.0f;
    FVector            fallbackRefPos{};
    bool               hasFallbackRef     = false;
    FVector            fallbackGoalPos{};
    bool               hasFallbackGoal    = false;
    float              lastRedeployReqAt  = -999.0f;
    bool               fallbackTransit    = false;
    float              rearCheckStartAt   = -1.0f;
    float              rearCheckStartDist = 0.0f;
    float              rearNoProgressSec  = 0.0f;
    float              farRearSec         = 0.0f;
    std::vector<float> tankKillTimes;
    std::vector<float> infKillTimes;
};

struct RedeployEntry {
    uint32_t seq       = 0;
    uint8_t  team      = 0;
    char     actorName[128]{};
    FVector  goalPos{};
    char     reason[32]{};
    float    createdAt = 0.0f;
};
constexpr size_t kMaxRedeployQueue = 8;

struct TeamSpgAnchorCache {
    bool                       initialized  = false;
    bool                       scanComplete = false;
    uint8_t                    sectorIdx    = 255;
    FVector                    seedObjPos{};
    float                      minRangeCm   = 10000.0f;
    float                      maxRangeCm   = 60000.0f;
    size_t                     candIdx      = 0;
    std::vector<RawAnchorCand> rawCands;
};

ArmorBlackboard                              g_bb[3]{}; // index 1=Axis, 2=Allies
TeamAnchorCache                              g_cache[3]{};
TeamSpgAnchorCache                           g_spgCache[3]{};
std::unordered_map<void*, TankDirectorRecord> g_records;
std::vector<RedeployEntry>                   g_redeployQueue;

float    g_nextBlackboardAt           = -1.0f;
float    g_lastBlackboardAt           = -1.0f;
float    g_nextBalanceAt              = -1.0f;
int      g_anchorTeamTurn             = 0;
bool     g_prevTankIgnoreArmor        = false;
bool     g_prevArmorBalanceInit       = false;
bool     g_prevArmorBalance           = true;
float    g_prevBalanceScoreThresh     = 6.0f;

// Armor Balance Director IPC (armor_balance.txt)
wchar_t  g_balancePath[MAX_PATH]      = {};
uint32_t g_balanceSeq                 = 0;
float    g_balanceCooldownUntil[3]    = { 0.0f, 0.0f, 0.0f };
float    g_tankAdvSince[3]            = { -1.0f, -1.0f, -1.0f };
void*    g_pendingHunterTarget[3]     = { nullptr, nullptr, nullptr };
float    g_pendingHunterUntil[3]      = { 0.0f, 0.0f, 0.0f };
bool     g_balanceVerifyPending[3]    = { false, false, false };
float    g_balanceVerifyDeadline[3]   = { 0.0f, 0.0f, 0.0f };

// Offensive Sector-Fall Redeploy IPC (armor_redeploy.txt)
wchar_t  g_redeployPath[MAX_PATH]     = {};
uint32_t g_redeploySeq                = 0;
uint8_t  g_prevDefSector[3]           = { 255, 255, 255 };
float    g_sectorJustFellUntil[3]     = { 0.0f, 0.0f, 0.0f };
float    g_lastTeamRearRedepAt[3]     = { -999.0f, -999.0f, -999.0f };
FVector  g_teamDefPos[3]{};
bool     g_teamHasDefPos[3]           = { false, false, false };

// Dedicated Pure Tank Battle Mode Director IPC (tank_battle_plan.txt)
wchar_t            g_tbPlanPath[MAX_PATH]   = {};
uint32_t           g_tbPlanSeq              = 0;
float              g_nextTbPlanAt           = -1.0f;
float              g_nextTbLogAt            = -1.0f;
bool               g_prevTankBattleMode     = false;
int                g_tbLastTarget[3]        = { 0, 5, 5 };
int                g_tbLastHeavyPct[3]      = { 0, 35, 35 };
std::vector<float> g_tbTeamKillTimes[3];

void WriteTankBattlePlanFile(const TankBattleTeamPlan plans[3]) {
    if (g_tbPlanPath[0] == L'\0') return;
    g_tbPlanSeq++;
    char buf[384];
    const int n = std::snprintf(
        buf, sizeof(buf),
        "%u|%d|%d|%d|%d|%.0f|%d|%.2f|%d|%d|%d|%d|%.0f|%d|%.2f\n",
        g_tbPlanSeq,
        plans[1].targetTanks, plans[1].lightPct, plans[1].medPct, plans[1].heavyPct,
        plans[1].respawnSec, plans[1].surge ? 1 : 0, plans[1].dominance,
        plans[2].targetTanks, plans[2].lightPct, plans[2].medPct, plans[2].heavyPct,
        plans[2].respawnSec, plans[2].surge ? 1 : 0, plans[2].dominance);
    if (n <= 0 || n >= static_cast<int>(sizeof(buf))) return;

    wchar_t tmpPath[MAX_PATH] = {};
    std::swprintf(tmpPath, MAX_PATH, L"%ls.tmp", g_tbPlanPath);
    HANDLE h = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD wr = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(n), &wr, nullptr);
    CloseHandle(h);
    if (ok && wr == static_cast<DWORD>(n)) {
        MoveFileExW(tmpPath, g_tbPlanPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    } else {
        DeleteFileW(tmpPath);
    }
}

void WriteArmorBalanceFile(uint8_t needTeam, const char* reason, float score, const FVector& domPos) {
    if (g_balancePath[0] == L'\0') return;
    g_balanceSeq++;
    char buf[256];
    const int n = std::snprintf(buf, sizeof(buf), "%u|%u|%s|%.2f|%.0f|%.0f|%.0f\n",
                                g_balanceSeq, static_cast<unsigned>(needTeam), reason, score,
                                domPos.X, domPos.Y, domPos.Z);
    if (n <= 0 || n >= static_cast<int>(sizeof(buf))) return;

    wchar_t tmpPath[MAX_PATH] = {};
    std::swprintf(tmpPath, MAX_PATH, L"%ls.tmp", g_balancePath);
    HANDLE h = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD wr = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(n), &wr, nullptr);
    CloseHandle(h);
    if (ok && wr == static_cast<DWORD>(n)) {
        MoveFileExW(tmpPath, g_balancePath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    } else {
        DeleteFileW(tmpPath);
    }
}

void WriteArmorRedeployFile(uint8_t team, const char* actorNameLower, const FVector& goalPos,
                            const char* reason, float now) {
    if (g_redeployPath[0] == L'\0' || !actorNameLower || !actorNameLower[0]) return;

    // Prune stale queue entries older than 12s (or from previous match time)
    g_redeployQueue.erase(
        std::remove_if(g_redeployQueue.begin(), g_redeployQueue.end(),
                       [now](const RedeployEntry& e) {
                           return (now - e.createdAt) > 12.0f || now < e.createdAt;
                       }),
        g_redeployQueue.end());

    while (g_redeployQueue.size() >= kMaxRedeployQueue) {
        g_redeployQueue.erase(g_redeployQueue.begin());
    }

    RedeployEntry entry{};
    entry.seq       = ++g_redeploySeq;
    entry.team      = team;
    entry.goalPos   = goalPos;
    entry.createdAt = now;
    std::snprintf(entry.actorName, sizeof(entry.actorName), "%s", actorNameLower);
    std::snprintf(entry.reason, sizeof(entry.reason), "%s", (reason && reason[0]) ? reason : "redeploy");
    g_redeployQueue.push_back(entry);

    char buf[2560];
    int totalLen = 0;
    for (const auto& e : g_redeployQueue) {
        const int rem = static_cast<int>(sizeof(buf)) - totalLen;
        if (rem <= 1) break;
        const int n = std::snprintf(buf + totalLen, static_cast<size_t>(rem),
                                    "%u|%u|%s|%.0f|%.0f|%.0f|%s\n",
                                    e.seq, static_cast<unsigned>(e.team), e.actorName,
                                    e.goalPos.X, e.goalPos.Y, e.goalPos.Z, e.reason);
        if (n <= 0 || n >= rem) break;
        totalLen += n;
    }
    if (totalLen <= 0) return;

    wchar_t tmpPath[MAX_PATH] = {};
    std::swprintf(tmpPath, MAX_PATH, L"%ls.tmp", g_redeployPath);
    HANDLE h = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ,
                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD wr = 0;
    const BOOL ok = WriteFile(h, buf, static_cast<DWORD>(totalLen), &wr, nullptr);
    CloseHandle(h);
    if (ok && wr == static_cast<DWORD>(totalLen)) {
        MoveFileExW(tmpPath, g_redeployPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    } else {
        DeleteFileW(tmpPath);
    }
}

void UpdateTeamWatchAxis(uint8_t team,
                         const HLLAI::TeamBattleIntel& intel,
                         const std::vector<CachedTank>& liveTanks,
                         bool tankIgnoreArmor) {
    auto& bb = g_bb[team];
    const uint8_t oppTeam = (team == 1) ? 2 : 1;

    const FVector refOrigin = bb.hasObj ? bb.objPos
        : (intel.valid ? FVector{ intel.objPos[0], intel.objPos[1], intel.objPos[2] } : bb.escortPos);
    const bool hasRef = bb.hasObj || intel.valid || bb.hasEscort;
    if (!hasRef) {
        bb.hasWatchPos = false;
        return;
    }

    // Base direction points from strongpoint OUTWARD toward enemy approach axis (NEVER back at own rear!)
    float baseX = 0.0f, baseY = 0.0f;
    if (intel.valid) {
        const float dx = intel.enemyApproachPos[0] - refOrigin.X;
        const float dy = intel.enemyApproachPos[1] - refOrigin.Y;
        const float len = std::hypot(dx, dy);
        if (len > 200.0f) {
            baseX = dx / len;
            baseY = dy / len;
        } else {
            baseX = std::cos(intel.enemyApproachYawDeg * kDegRad);
            baseY = std::sin(intel.enemyApproachYawDeg * kDegRad);
        }
    } else if (bb.hasObj && bb.hasEscort) {
        const float dx = bb.objPos.X - bb.escortPos.X;
        const float dy = bb.objPos.Y - bb.escortPos.Y;
        const float len = std::hypot(dx, dy);
        if (len > 200.0f) {
            baseX = dx / len;
            baseY = dy / len;
        }
    }
    if (baseX * baseX + baseY * baseY < 0.01f) {
        baseX = (team == 1) ? -1.0f : 1.0f;
        baseY = 0.0f;
    }

    // Refine with live enemy tanks (unless tankIgnoreArmor) & enemy infantry clusters (only if in forward hemisphere of base approach!)
    float liveX = 0.0f, liveY = 0.0f, liveW = 0.0f;
    if (!tankIgnoreArmor) {
        for (const auto& lt : liveTanks) {
            if (lt.team != oppTeam || !lt.alive || lt.isSpg) continue;
            const float dx = lt.pos.X - refOrigin.X;
            const float dy = lt.pos.Y - refOrigin.Y;
            const float d = std::hypot(dx, dy);
            if (d >= 1000.0f && d <= 60000.0f) {
                liveX += (dx / d) * 2.0f;
                liveY += (dy / d) * 2.0f;
                liveW += 2.0f;
            }
        }
    }
    for (int c = 0; c < bb.enemyClusterCount && c < kMaxEnemyClusters; ++c) {
        const auto& cl = bb.enemyClusters[c];
        if (cl.count <= 0) continue;
        const float dx = cl.x - refOrigin.X;
        const float dy = cl.y - refOrigin.Y;
        const float d = std::hypot(dx, dy);
        if (d >= 1000.0f && d <= 45000.0f) {
            const float w = std::min(4.0f, static_cast<float>(cl.count) * 0.5f);
            liveX += (dx / d) * w;
            liveY += (dy / d) * w;
            liveW += w;
        }
    }

    float finalX = baseX, finalY = baseY;
    if (liveW > 0.1f) {
        const float lLen = std::hypot(liveX, liveY);
        if (lLen > 0.1f) {
            const float rx = liveX / lLen, ry = liveY / lLen;
            // Safety guard: never flip backward toward own strongpoint/HQ
            if ((rx * baseX + ry * baseY) > -0.15f) {
                const float bx = baseX * 0.65f + rx * 0.35f;
                const float by = baseY * 0.65f + ry * 0.35f;
                const float bLen = std::hypot(bx, by);
                if (bLen > 0.05f) {
                    finalX = bx / bLen;
                    finalY = by / bLen;
                }
            }
        }
    }

    bb.watchYawDeg = std::atan2(finalY, finalX) * kRadDeg;
    bb.watchPos    = { refOrigin.X + finalX * 25000.0f, refOrigin.Y + finalY * 25000.0f, refOrigin.Z };
    bb.hasWatchPos = true;
}

void EvaluateTankRedeploys(uint8_t team,
                           const HLLAI::TeamBattleIntel& intel,
                           const std::vector<CachedTank>& liveTanks,
                           const std::vector<TankDirectorFeedback>& feedbacks,
                           float bbDt, float now, bool tankBattleMode) {
    const auto& bb = g_bb[team];
    const bool hasDef = intel.valid && (intel.defSector != 255);
    const FVector defPos = hasDef ? FVector{ intel.defPos[0], intel.defPos[1], intel.defPos[2] } : FVector{};
    g_teamDefPos[team]    = defPos;
    g_teamHasDefPos[team] = hasDef;

    if (hasDef) {
        if (g_prevDefSector[team] != 255 && g_prevDefSector[team] != intel.defSector) {
            g_sectorJustFellUntil[team] = now + 25.0f;
            // Force immediate anchor re-seed for the new defense sector
            g_cache[team].initialized = false;
        }
        g_prevDefSector[team] = intel.defSector;
    }

    // Active objective reference: defending teams use defPos, attacking teams use bb.objPos
    bool hasGoal = false;
    FVector goalPos{};
    if (bb.isDefendingTeam && hasDef) {
        goalPos = defPos;
        hasGoal = true;
    } else if (bb.hasObj) {
        goalPos = bb.objPos;
        hasGoal = true;
    } else if (hasDef) {
        goalPos = defPos;
        hasGoal = true;
    }
    if (!hasGoal) return;

    // Unit vector pointing outward toward enemy approach axis
    float eax = 1.0f, eay = 0.0f;
    if (intel.valid) {
        const float adx = intel.enemyApproachPos[0] - goalPos.X;
        const float ady = intel.enemyApproachPos[1] - goalPos.Y;
        const float alen = std::hypot(adx, ady);
        if (alen > 100.0f) {
            eax = adx / alen;
            eay = ady / alen;
        } else {
            eax = std::cos(intel.enemyApproachYawDeg * kDegRad);
            eay = std::sin(intel.enemyApproachYawDeg * kDegRad);
        }
    } else if (bb.hasWatchPos) {
        eax = std::cos(bb.watchYawDeg * kDegRad);
        eay = std::sin(bb.watchYawDeg * kDegRad);
    }

    const bool canSectorDefRedep   = bb.isDefendingTeam && hasDef;
    // Round 4: ANY regular tank stuck >200m from objective for 55s without 40m net progress
    // (or >420m far rear for 85s) redeploys directly beside the frontline-closest friendly rear GR!
    const float rearNoProgThreshCm = 20000.0f;
    const float farRearThreshCm    = 42000.0f;
    const float hqBackoffDistCm    = 58000.0f;
    auto logFn = PlatformGetLogFn();

    for (const auto& fb : feedbacks) {
        if (fb.team != team || !fb.hasCrew) continue;
        auto& rec = g_records[fb.tankActor];
        rec.team = team;

        // Protect freshly spawned/redeployed tanks for >= 18s (12s during sector_fall) to prevent spawn-destroy loops!
        const float tankAge = (rec.spawnedAt > 0.0f) ? (now - rec.spawnedAt) : 0.0f;
        const float minAge  = (canSectorDefRedep && now < g_sectorJustFellUntil[team]) ? 12.0f : 18.0f;
        if (tankAge < minAge) continue;

        if (fb.hasHumanInside) {
            rec.strandedSec        = 0.0f;
            rec.fallbackStallSec   = 0.0f;
            rec.hasFallbackRef     = false;
            rec.fallbackTransit    = false;
            rec.hasFallbackGoal    = false;
            rec.rearCheckStartAt   = -1.0f;
            rec.rearCheckStartDist = 0.0f;
            rec.rearNoProgressSec  = 0.0f;
            rec.farRearSec         = 0.0f;
            continue;
        }

        // Dedicated SPG reposition logic: SPGs intentionally stay 78..88% maxRange behind the objective!
        // Never reposition mid-salvo (fired recently or just took hit); only move when out-of-range, overrun, or wedged!
        if (fb.isSpg) {
            const bool spgFighting = (fb.sinceLastShotSec < 18.0f) || fb.tookHitRecently;
            const float distToObj  = Dist2D(fb.pos, goalPos);
            const float spgMaxR    = std::max(fb.spgMinRangeCm + 5000.0f, fb.spgMaxRangeCm);
            const bool  tooFar     = distToObj > (spgMaxR - 2500.0f);
            const bool  overrun    = distToObj < std::max(4000.0f, fb.spgMinRangeCm - 1500.0f);
            const bool  wedged     = !spgFighting && (fb.requestRedeploy || fb.consecHops >= kRedeployMinHops) &&
                                     (!bb.spgAnchor.valid || Dist2D(fb.pos, bb.spgAnchor.pos) > 8000.0f);

            if (tooFar && !spgFighting) {
                if (rec.rearCheckStartAt < 0.0f || distToObj <= rec.rearCheckStartDist - 3500.0f) {
                    rec.rearCheckStartAt   = now;
                    rec.rearCheckStartDist = distToObj;
                    rec.rearNoProgressSec  = 0.0f;
                } else {
                    rec.rearNoProgressSec += bbDt;
                }
            } else {
                rec.rearCheckStartAt   = -1.0f;
                rec.rearNoProgressSec  = 0.0f;
            }
            if (overrun && !spgFighting) rec.strandedSec += bbDt;
            else                         rec.strandedSec  = 0.0f;

            const bool spgNeedRedep = !spgFighting && ((rec.rearNoProgressSec >= 25.0f) || (rec.strandedSec >= 10.0f) || wedged);
            if (spgNeedRedep && fb.distToHumanCm > 10000.0f && (now - rec.lastRedeployReqAt) >= kRedeployCooldownSec) {
                char nameBuf[128] = "unknown";
                GetActorNameLower(fb.tankActor, nameBuf, sizeof(nameBuf));
                const char* reason = wedged ? "spg_wedged" : (overrun ? "spg_overrun" : "spg_reposition");
                WriteArmorRedeployFile(team, nameBuf, goalPos, reason, now);
                rec.lastRedeployReqAt = now;
                rec.rearNoProgressSec = 0.0f;
                rec.rearCheckStartAt  = -1.0f;
                rec.strandedSec       = 0.0f;
                if (logFn) {
                    logFn("HLLTank: SpgRedeploy requested team=%u spg=%s distToObj=%.0fm reason=%s",
                          static_cast<unsigned>(team), nameBuf, distToObj * 0.01f, reason);
                }
            }
            continue;
        }

        // Item 3: NEVER auto-redeploy a tank back to a defense point while actively in combat
        // (engaging/dueling/evading, has armor LOS, fired within 18s, took a hit, or in Tank Battle
        // within active engagement proximity of an enemy tank)!
        const bool inActiveCombat = IsTankInActiveCombat(fb, liveTanks, tankBattleMode);

        const float distToGoal   = Dist2D(fb.pos, goalPos);
        const float enemySideDot = (fb.pos.X - goalPos.X) * eax + (fb.pos.Y - goalPos.Y) * eay;

        // 1. Sector-fall / old-sector stranded ONLY when defending (goalPos == defPos, aligned with enemyApproachPos!)
        const bool sectorJustFell = canSectorDefRedep && (now < g_sectorJustFellUntil[team]) &&
                                    (distToGoal > 16000.0f) && (enemySideDot > 0.0f);
        const bool strandedFar    = canSectorDefRedep && (distToGoal > 26000.0f) && (enemySideDot > 8000.0f);

        // 2. Rear / HQ straggler (ANY team & ANY mode: Offensive Attack/Defend + Warfare)
        //    Skip & pause timer whenever in active combat OR actively Anchored & fighting within 320m!
        const bool activelyAnchoredNear = (fb.crewState == 1u) && (distToGoal <= 32000.0f) && (fb.noShotSec < 20.0f);
        if (!inActiveCombat && !activelyAnchoredNear && distToGoal > rearNoProgThreshCm) {
            if (rec.rearCheckStartAt < 0.0f) {
                rec.rearCheckStartAt   = now;
                rec.rearCheckStartDist = distToGoal;
                rec.rearNoProgressSec  = 0.0f;
            } else if (distToGoal <= rec.rearCheckStartDist - 4000.0f) {
                rec.rearCheckStartAt   = now;
                rec.rearCheckStartDist = distToGoal;
                rec.rearNoProgressSec  = 0.0f;
            } else {
                rec.rearNoProgressSec += bbDt;
            }
            if (distToGoal > farRearThreshCm) {
                rec.farRearSec += bbDt;
            } else {
                rec.farRearSec = 0.0f;
            }
        } else {
            rec.rearCheckStartAt   = -1.0f;
            rec.rearCheckStartDist = 0.0f;
            rec.rearNoProgressSec  = 0.0f;
            rec.farRearSec         = 0.0f;
        }
        // Per-team HQ backoff & Round 3 lowered ArmorRedeploy frequency (75s/110s/90s cd, >=5 hops):
        // let AI attempt multiple escape maneuvers before ever requesting a redeploy!
        const bool hqBackoff = (distToGoal > hqBackoffDistCm) && ((now - g_lastTeamRearRedepAt[team]) < kRedeployCooldownSec);
        const bool rearStraggler = !hqBackoff &&
                                   ((rec.rearNoProgressSec >= kRearNoProgressSec) || (rec.farRearSec >= kFarRearSec));

        // 3. Repeatedly wedged / hop-failed while still trying to reach the fight (>=5 hops!)
        const bool wedgedRedeploy = (fb.requestRedeploy || fb.consecHops >= kRedeployMinHops) && (distToGoal > 12000.0f);

        const bool trigger = !inActiveCombat && (sectorJustFell || strandedFar || rearStraggler || wedgedRedeploy);
        if (!trigger) {
            rec.strandedSec      = 0.0f;
            rec.fallbackStallSec = 0.0f;
            rec.hasFallbackRef   = false;
            rec.fallbackTransit  = false;
            rec.hasFallbackGoal  = false;
            continue;
        }

        const bool onCooldown = (now - rec.lastRedeployReqAt) < kRedeployCooldownSec;

        if (fb.distToHumanCm > 10000.0f) {
            rec.fallbackTransit  = false;
            rec.hasFallbackGoal  = false;
            rec.fallbackStallSec = 0.0f;
            rec.hasFallbackRef   = false;
            if (onCooldown) {
                rec.strandedSec = 0.0f;
                continue;
            }

            const char* reason = "stranded";
            float thresh       = 6.0f;
            if (rearStraggler) {
                reason = "rear_straggler";
                thresh = 0.0f;
            } else if (wedgedRedeploy) {
                reason = "wedged_redeploy";
                thresh = 2.0f;
            } else if (sectorJustFell) {
                reason = "sector_fall";
                thresh = 4.0f;
            }

            if (thresh > 0.0f) {
                rec.strandedSec += bbDt;
            }
            if (thresh <= 0.0f || rec.strandedSec >= thresh) {
                char nameBuf[128] = "unknown";
                GetActorNameLower(fb.tankActor, nameBuf, sizeof(nameBuf));
                WriteArmorRedeployFile(team, nameBuf, goalPos, reason, now);
                rec.lastRedeployReqAt  = now;
                if (rearStraggler || strandedFar) g_lastTeamRearRedepAt[team] = now;
                rec.strandedSec        = 0.0f;
                rec.rearNoProgressSec  = 0.0f;
                rec.farRearSec         = 0.0f;
                rec.rearCheckStartAt   = -1.0f;
                if (logFn) {
                    logFn("HLLTank: ArmorRedeploy requested team=%u tank=%s distToGoal=%.0fm reason=%s",
                          static_cast<unsigned>(team), nameBuf, distToGoal * 0.01f, reason);
                }
            }
        } else {
            // Human within 100m: drive FallbackTransit toward goalPos instead of popping tank right in front of human
            rec.fallbackTransit = true;
            rec.fallbackGoalPos = goalPos;
            rec.hasFallbackGoal = true;
            rec.strandedSec     = 0.0f;
            if (!rec.hasFallbackRef || Dist2D(fb.pos, rec.fallbackRefPos) >= 400.0f) {
                rec.fallbackRefPos   = fb.pos;
                rec.hasFallbackRef   = true;
                rec.fallbackStallSec = 0.0f;
            } else {
                rec.fallbackStallSec += bbDt;
            }
            if (!onCooldown && rec.fallbackStallSec > 25.0f) {
                char nameBuf[128] = "unknown";
                GetActorNameLower(fb.tankActor, nameBuf, sizeof(nameBuf));
                const char* reason = "fallback_stall";
                WriteArmorRedeployFile(team, nameBuf, goalPos, reason, now);
                rec.lastRedeployReqAt  = now;
                if (rearStraggler || strandedFar) g_lastTeamRearRedepAt[team] = now;
                rec.fallbackStallSec   = 0.0f;
                rec.hasFallbackRef     = false;
                rec.rearNoProgressSec  = 0.0f;
                rec.farRearSec         = 0.0f;
                rec.rearCheckStartAt   = -1.0f;
                if (logFn) {
                    logFn("HLLTank: ArmorRedeploy requested team=%u tank=%s distToGoal=%.0fm reason=%s",
                          static_cast<unsigned>(team), nameBuf, distToGoal * 0.01f, reason);
                }
            }
        }
    }
}

int CountValidAnchors(const ArmorBlackboard& bb, float now) {
    int n = 0;
    for (int i = 0; i < bb.anchorCount && i < kMaxAnchorsPerSector; ++i) {
        if (bb.anchors[i].valid && now >= bb.anchors[i].invalidatedUntil) n++;
    }
    return n;
}

void SeedAnchorCandidates(uint8_t team, const std::vector<CachedTank>& liveTanks, bool tankBattleMode) {
    auto& bb = g_bb[team];
    auto& tc = g_cache[team];
    tc = TeamAnchorCache{};
    tc.initialized      = true;
    tc.isDefending      = bb.isDefendingTeam;
    tc.seededSpearhead  = bb.wantArmorSpearhead;
    tc.seededDefense    = bb.wantArmorDefense;
    tc.seededTankBattle = tankBattleMode;
    tc.sectorIdx        = bb.objSector;
    tc.seedObjPos       = bb.objPos;
    tc.objGroundSnapped = false;
    bb.anchorCount      = 0;
    for (int i = 0; i < kMaxAnchorsPerSector; ++i) bb.anchors[i] = TacticalAnchor{};

    // Rear-axis points from strongpoint BACK toward own side (exact opposite of watchYawDeg!)
    float baseYaw = 0.0f;
    if (bb.hasWatchPos) {
        baseYaw = WrapDeg(bb.watchYawDeg + 180.0f) * kDegRad;
    } else if (bb.hasOwnHQ && Dist2D(bb.ownHQPos, bb.objPos) > 1000.0f) {
        baseYaw = std::atan2(bb.ownHQPos.Y - bb.objPos.Y, bb.ownHQPos.X - bb.objPos.X);
    } else {
        float dx = 0.0f, dy = 0.0f;
        if (bb.hasEscort) {
            dx = bb.escortPos.X - bb.objPos.X;
            dy = bb.escortPos.Y - bb.objPos.Y;
        }
        if (dx * dx + dy * dy < 400.0f * 400.0f) {
            for (const auto& lt : liveTanks) {
                if (lt.team == team && lt.alive) {
                    dx += (lt.pos.X - bb.objPos.X);
                    dy += (lt.pos.Y - bb.objPos.Y);
                }
            }
        }
        if (std::hypot(dx, dy) < 100.0f) {
            dx = (team == 1) ? 1.0f : -1.0f;
            dy = 0.0f;
        }
        baseYaw = std::atan2(dy, dx);
    }

    const float refZ = bb.hasEscort ? bb.escortPos.Z : (bb.hasOwnHQ ? bb.ownHQPos.Z : bb.objPos.Z);

    // Tank Battle Mode: seed wide dispersed anchors STRICTLY INSIDE the active blue/red sector strip
    // (across 4 depth bands inside +-halfDepth along HQ-to-HQ frontAxis x 9 wide lateral lanes across
    // the playable strip width, >=72m outside black circle center) so BOTH sides drive into the active
    // blue/red sector territory, clash across a wide 750-820m front, and NEVER clump or park outside!
    if (tankBattleMode) {
        float frontX = bb.frontAxis[0];
        float frontY = bb.frontAxis[1];
        if (frontX * frontX + frontY * frontY < 0.01f) {
            const float fwRad = bb.hasWatchPos ? (bb.watchYawDeg * kDegRad) : WrapDeg(baseYaw * kRadDeg + 180.0f) * kDegRad;
            frontX = std::cos(fwRad);
            frontY = std::sin(fwRad);
        }
        const float fLen = std::hypot(frontX, frontY);
        if (fLen > 0.01f) { frontX /= fLen; frontY /= fLen; }
        const float rightX = -frontY;
        const float rightY =  frontX;

        const FVector stripCenter = bb.hasObjStripBounds
            ? FVector{ bb.objStripCenter.X, bb.objStripCenter.Y, bb.objPos.Z }
            : (bb.hasObjGridCenter ? FVector{ bb.objGridCenter.X, bb.objGridCenter.Y, bb.objPos.Z } : bb.objPos);
        const float halfDepth = ClampF(bb.objSectorHalfCm, 15000.0f, 24000.0f);
        const float halfWidth = bb.hasObjStripBounds
            ? ClampF(bb.objStripHalfWidthCm, 22000.0f, 65000.0f) : 48000.0f;

        const float stripFrontProj = stripCenter.X * frontX + stripCenter.Y * frontY;
        const float stripCrossProj = stripCenter.X * rightX + stripCenter.Y * rightY;
        const float safeCrossMargin = 7500.0f; // stay >=75m inside playable columns (never out-of-bounds A/B or I/J!)
        const float minPlayCross = stripCrossProj - std::max(12000.0f, halfWidth - safeCrossMargin);
        const float maxPlayCross = stripCrossProj + std::max(12000.0f, halfWidth - safeCrossMargin);

        const FVector focusPt = bb.hasObjGridCenter ? bb.objGridCenter : bb.objPos;
        const float focusCross = ClampF(focusPt.X * rightX + focusPt.Y * rightY, minPlayCross + 8000.0f, maxPlayCross - 8000.0f);

        // All 5 depth bands lie strictly inside [-0.74..+0.58]*halfDepth of the active blue/red sector strip!
        const float tbDepths[5] = {
            -0.74f * halfDepth, // rear-friendly line inside sector strip (~-148m)
            -0.42f * halfDepth, // mid-friendly line inside sector strip (~-84m)
            -0.08f * halfDepth, // center line inside sector strip (~-16m)
             0.26f * halfDepth, // forward line inside sector strip (~+52m)
             0.58f * halfDepth  // forward spearhead inside sector strip (~+116m)
        };
        static constexpr float kTbLatOffsets[11] = {
            0.0f, -9500.0f, 9500.0f, -19000.0f, 19000.0f, -28500.0f, 28500.0f, -38000.0f, 38000.0f, -46000.0f, 46000.0f
        };
        tc.rawCands.reserve(55);
        for (float dOff : tbDepths) {
            for (float latOff : kTbLatOffsets) {
                const float targetFront = stripFrontProj + dOff;
                const float targetCross = ClampF(focusCross + latOff, minPlayCross, maxPlayCross);
                float gx = targetFront * frontX + targetCross * rightX;
                float gy = targetFront * frontY + targetCross * rightY;
                // Keep >=72m outside black circle center so tanks NEVER jam the strongpoint circle!
                if (std::hypot(gx - bb.objPos.X, gy - bb.objPos.Y) < 7200.0f) continue;

                bool fromNav = false;
                HLLNav::Vec3 navPt{};
                if (HLLNav::ProjectToNavMesh({ gx, gy, refZ }, 1800.0f, 1400.0f, navPt)) {
                    const FVector nv{ navPt.X, navPt.Y, navPt.Z };
                    const float nvCross = nv.X * rightX + nv.Y * rightY;
                    if (std::hypot(nv.X - bb.objPos.X, nv.Y - bb.objPos.Y) >= 6800.0f &&
                        nvCross >= minPlayCross && nvCross <= maxPlayCross &&
                        IsPointInOrientedSectorStrip(nv, stripCenter, frontX, frontY, halfDepth, halfWidth)) {
                        gx = nv.X;
                        gy = nv.Y;
                        fromNav = true;
                    }
                }
                const float effLat = (gx * rightX + gy * rightY) - focusCross;
                const float flankDeg = ClampF((effLat / 44000.0f) * 115.0f, -120.0f, 120.0f);
                tc.rawCands.push_back({ gx, gy, flankDeg, fromNav });
            }
        }
        return;
    }

    // Playbook-aware tactical rings & azimuth arcs:
    //   Defending + ArmorAnchorDefense: flanking arcs ±28..±78 deg outside black circle so infantry screen forward-flanks
    //   Attacking + ArmorSpearhead:     closer aggressive rings aligned tightly along mainPushLane
    const bool spearhead = !bb.isDefendingTeam &&
                           (bb.wantArmorSpearhead ||
                            bb.atkPlaybook == static_cast<uint8_t>(HLLAI::AtkPlaybook::ArmorSpearhead));
    const bool defAnchor = bb.isDefendingTeam &&
                           (bb.wantArmorDefense ||
                            bb.defPlaybook == static_cast<uint8_t>(HLLAI::DefPlaybook::ArmorAnchorDefense));

    float ringsCm[4] = { 5000.0f, 7200.0f, 9200.0f, 12200.0f };
    float laneOffDeg = 0.0f;
    if (bb.isDefendingTeam) {
        if (defAnchor) {
            ringsCm[0] = 3800.0f; ringsCm[1] = 5800.0f; ringsCm[2] = 8200.0f; ringsCm[3] = 10500.0f;
        } else {
            ringsCm[0] = 3400.0f; ringsCm[1] = 5800.0f; ringsCm[2] = 8400.0f; ringsCm[3] = 11000.0f;
        }
    } else {
        laneOffDeg = ClampF(static_cast<float>(bb.mainPushLane) * 30.0f, -35.0f, 35.0f);
        const bool infReached = bb.atkCharge || (bb.hasEscort && Dist2D(bb.escortPos, bb.objPos) <= 12000.0f);
        if (spearhead) {
            ringsCm[0] = 4800.0f; ringsCm[1] = 6800.0f; ringsCm[2] = 8800.0f; ringsCm[3] = 11200.0f;
        } else if (infReached) {
            ringsCm[0] = 5000.0f; ringsCm[1] = 7200.0f; ringsCm[2] = 9200.0f; ringsCm[3] = 12200.0f;
        } else {
            ringsCm[0] = 11500.0f; ringsCm[1] = 14500.0f; ringsCm[2] = 8800.0f; ringsCm[3] = 6200.0f;
        }
    }

    static constexpr float kDefaultAzDeg[7]   = { 0.0f, 26.0f, -26.0f, 52.0f, -52.0f, 78.0f, -78.0f };
    static constexpr float kSpearheadAzDeg[7] = { 0.0f, 18.0f, -18.0f, 36.0f, -36.0f, 56.0f, -56.0f };
    static constexpr float kDefFlankAzDeg[8]  = { 28.0f, -28.0f, 45.0f, -45.0f, 62.0f, -62.0f, 78.0f, -78.0f };
    const float* azList = defAnchor ? kDefFlankAzDeg : (spearhead ? kSpearheadAzDeg : kDefaultAzDeg);
    const int    azCnt  = defAnchor ? 8 : 7;
    const float  minNavDist = defAnchor ? 3600.0f : 2800.0f;

    tc.rawCands.reserve(static_cast<size_t>(4 * azCnt));

    for (float r : ringsCm) {
        for (int ai = 0; ai < azCnt; ++ai) {
            const float effAz = azList[ai] + laneOffDeg;
            const float ang = baseYaw + effAz * kDegRad;
            float gx = bb.objPos.X + std::cos(ang) * r;
            float gy = bb.objPos.Y + std::sin(ang) * r;
            bool fromNav = false;
            HLLNav::Vec3 navPt{};
            if (HLLNav::ProjectToNavMesh({ gx, gy, refZ }, 1400.0f, 1200.0f, navPt)) {
                const float dNav = std::hypot(navPt.X - bb.objPos.X, navPt.Y - bb.objPos.Y);
                if (dNav >= minNavDist && dNav <= 16500.0f) {
                    gx = navPt.X;
                    gy = navPt.Y;
                    fromNav = true;
                }
            }
            tc.rawCands.push_back({ gx, gy, effAz, fromNav });
        }
    }
}

void OrderStageBForFlankDiversity(std::vector<ScreenedAnchorCand>& cands, bool tankBattleMode) {
    if (cands.size() <= 3) return;
    std::sort(cands.begin(), cands.end(), [](const ScreenedAnchorCand& a, const ScreenedAnchorCand& b) {
        return a.roughScore > b.roughScore;
    });
    const size_t maxKeep = tankBattleMode ? 48 : 14;
    std::vector<ScreenedAnchorCand> ordered;
    ordered.reserve(std::min<size_t>(maxKeep, cands.size()));
    std::vector<bool> used(cands.size(), false);

    auto pickFirst = [&](auto pred) {
        for (size_t i = 0; i < cands.size(); ++i) {
            if (!used[i] && pred(cands[i])) {
                used[i] = true;
                ordered.push_back(cands[i]);
                return;
            }
        }
    };

    // Ensure first verified anchors naturally cover center/rear ridge + left flank + right flank (+ deep flanks in Tank Battle Mode!)
    if (tankBattleMode) {
        // Interleave 5 wide lateral bands twice so the very first 5..10 cached anchors span the ENTIRE 800m front!
        for (int pass = 0; pass < 2; ++pass) {
            pickFirst([](const ScreenedAnchorCand& c) { return std::fabs(c.flankAngleDeg) <= 22.0f; });
            pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg < -22.0f && c.flankAngleDeg >= -62.0f; });
            pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg >  22.0f && c.flankAngleDeg <=  62.0f; });
            pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg < -62.0f; });
            pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg >  62.0f; });
        }
    } else {
        pickFirst([](const ScreenedAnchorCand& c) { return std::fabs(c.flankAngleDeg) <= 25.0f; });
        pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg < -25.0f && c.flankAngleDeg >= -70.0f; });
        pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg >  25.0f && c.flankAngleDeg <=  70.0f; });
    }

    for (size_t i = 0; i < cands.size() && ordered.size() < maxKeep; ++i) {
        if (!used[i]) ordered.push_back(cands[i]);
    }
    cands.swap(ordered);
}

void SeedSpgAnchorCandidates(uint8_t team, float minRangeCm, float maxRangeCm) {
    auto& bb = g_bb[team];
    auto& sc = g_spgCache[team];
    sc = TeamSpgAnchorCache{};
    sc.initialized = true;
    sc.sectorIdx   = bb.objSector;
    sc.seedObjPos  = bb.objPos;
    sc.minRangeCm  = minRangeCm;
    sc.maxRangeCm  = maxRangeCm;
    bb.spgAnchor   = TacticalAnchor{};

    // Round 3: Strictly orient SPG rear axis from objPos -> friendly HQ (NEVER drift onto flanks!)
    const float rearYaw = ComputeSpgRearYawRad(bb.objPos, bb.hasOwnHQ, bb.ownHQPos,
                                               bb.hasWatchPos, bb.watchYawDeg, team);

    const float ideal  = ComputeIdealSpgStandoffCm(minRangeCm, maxRangeCm, bb.isDefendingTeam);
    const float lo     = std::max(5000.0f, minRangeCm);
    const float hi     = std::max(lo + 2000.0f, maxRangeCm);
    const float safeHi = std::max(lo + 1500.0f, hi * 0.90f);
    const float atkFloor = std::min(34000.0f, hi * 0.72f);
    const float safeLo = std::min(safeHi, std::max(lo + 8000.0f, bb.isDefendingTeam ? (lo + 4500.0f) : atkFloor));

    const float rawRings[5] = {
        ideal,
        ClampF(ideal + 3000.0f, safeLo, safeHi),
        ClampF(ideal - 3000.0f, safeLo, safeHi),
        ClampF(ideal + 5000.0f, safeLo, safeHi),
        ClampF(ideal - 6000.0f, safeLo, safeHi),
    };
    static constexpr float kSpgAzDeg[7] = { 0.0f, 14.0f, -14.0f, 28.0f, -28.0f, 42.0f, -42.0f };
    const float refZ = bb.hasOwnHQ ? bb.ownHQPos.Z : (bb.hasEscort ? bb.escortPos.Z : bb.objPos.Z);
    sc.rawCands.reserve(35);

    for (float r : rawRings) {
        for (float az : kSpgAzDeg) {
            const float ang = rearYaw + az * kDegRad;
            float gx = bb.objPos.X + std::cos(ang) * r;
            float gy = bb.objPos.Y + std::sin(ang) * r;
            bool fromNav = false;
            HLLNav::Vec3 navPt{};
            if (HLLNav::ProjectToNavMesh({ gx, gy, refZ }, 1800.0f, 1400.0f, navPt)) {
                const float dn = std::hypot(navPt.X - bb.objPos.X, navPt.Y - bb.objPos.Y);
                if (dn >= safeLo && dn <= safeHi) {
                    gx = navPt.X;
                    gy = navPt.Y;
                    fromNav = true;
                }
            }
            sc.rawCands.push_back({ gx, gy, az, fromNav });
        }
    }
}

void StepSpgAnchorCacheIncremental(void* world,
                                   const std::vector<CachedTank>& liveTanks,
                                   const std::vector<TankDirectorFeedback>& feedbacks,
                                   bool spgEnabled, float now, int& raysLeft) {
    if (!world || !spgEnabled || raysLeft <= 0) return;

    for (uint8_t team = 1; team <= 2 && raysLeft >= 6; ++team) {
        auto& bb = g_bb[team];
        auto& sc = g_spgCache[team];
        if (!bb.hasObj) continue;

        // Read live SPG range profile for this team (if an SPG is active)
        bool  hasTeamSpg = false;
        float minR = 10000.0f, maxR = 60000.0f;
        for (const auto& fb : feedbacks) {
            if (fb.team == team && fb.isSpg && fb.hasCrew) {
                hasTeamSpg = true;
                minR = fb.spgMinRangeCm;
                maxR = fb.spgMaxRangeCm;
                break;
            }
        }
        if (!hasTeamSpg) continue;

        const bool anchorValidNow = bb.spgAnchor.valid && (now >= bb.spgAnchor.invalidatedUntil);
        const bool rangeChanged   = std::fabs(minR - sc.minRangeCm) > 2000.0f || std::fabs(maxR - sc.maxRangeCm) > 3000.0f;
        const bool needReseed     = !sc.initialized || rangeChanged ||
                                    (bb.objSector != 255 && sc.sectorIdx != bb.objSector) ||
                                    (Dist2D(bb.objPos, sc.seedObjPos) > 4000.0f);
        if (needReseed) {
            SeedSpgAnchorCandidates(team, minR, maxR);
        }
        if (anchorValidNow) {
            sc.scanComplete = true;
            continue;
        }
        if (sc.scanComplete && sc.candIdx >= sc.rawCands.size()) continue;

        const float refZ     = bb.hasOwnHQ ? bb.ownHQPos.Z : (bb.hasEscort ? bb.escortPos.Z : bb.objPos.Z);
        const float traceTop = std::max(refZ, bb.objPos.Z) + 3500.0f;
        const float traceBot = std::min(refZ, bb.objPos.Z) - 3500.0f;
        const uint8_t oppTeam = (team == 1) ? 2 : 1;

        // Verify 1 candidate per step (6..7 rays: enemy-tank >=350m hard filter + ground + 4 flatness + overhead exit + defilade bonus)
        while (sc.candIdx < sc.rawCands.size() && raysLeft >= 6) {
            const auto& rc = sc.rawCands[sc.candIdx++];

            // Round 3 HARD EXCLUSION: reject any SPG anchor within 350m of known live enemy tanks!
            if (!IsSpgCandidateSafeFromEnemyTanks({ rc.cx, rc.cy, refZ }, team, liveTanks, kSpgEnemyTankMinDistCm)) {
                continue;
            }

            FHitResult_UE425 gh{};
            raysLeft--;
            // Strict flatness (normZ >= 0.94 => <= ~20 deg slope, satisfying MountedHowitzer MaxFiringTerrainGradient!)
            if (!LineTraceSimple(world, { rc.cx, rc.cy, traceTop }, { rc.cx, rc.cy, traceBot }, nullptr, nullptr, &gh) ||
                (gh.Flags & 1u) == 0 || gh.ImpactNormal.Z < 0.94f) {
                continue;
            }
            const float gz = gh.ImpactPoint.Z;

            static constexpr float kF4[4][2] = { { 220.0f, 0.0f }, { -220.0f, 0.0f }, { 0.0f, 220.0f }, { 0.0f, -220.0f } };
            float minZ = gz, maxZ = gz;
            bool flatOk = true;
            for (int k = 0; k < 4; ++k) {
                FHitResult_UE425 fh{};
                raysLeft--;
                if (!LineTraceSimple(world, { rc.cx + kF4[k][0], rc.cy + kF4[k][1], gz + 320.0f },
                                     { rc.cx + kF4[k][0], rc.cy + kF4[k][1], gz - 320.0f }, nullptr, nullptr, &fh) ||
                    (fh.Flags & 1u) == 0 || fh.ImpactNormal.Z < 0.92f) {
                    flatOk = false; break;
                }
                if (fh.ImpactPoint.Z < minZ) minZ = fh.ImpactPoint.Z;
                if (fh.ImpactPoint.Z > maxZ) maxZ = fh.ImpactPoint.Z;
            }
            if (!flatOk || (maxZ - minZ) > 65.0f) continue;

            // 16m overhead muzzle-exit clearance at ~25 deg elevation toward objective (avoids trees/roofs right in front!)
            const float dx = bb.objPos.X - rc.cx;
            const float dy = bb.objPos.Y - rc.cy;
            const float dl = std::max(100.0f, std::hypot(dx, dy));
            const float ux = dx / dl, uy = dy / dl;
            const FVector muzPt{ rc.cx, rc.cy, gz + 205.0f };
            const FVector clrEnd{ rc.cx + ux * 1450.0f, rc.cy + uy * 1450.0f, gz + 205.0f + 680.0f };
            raysLeft--;
            if (LineTraceSimple(world, muzPt, clrEnd, nullptr, nullptr)) continue;

            // Bonus for concealed reverse-slope (no direct LOS from nearest enemy tank within 600m)
            float concealBonus = 0.0f;
            if (raysLeft >= 1) {
                float bestEtD = 60000.0f;
                const CachedTank* nearEt = nullptr;
                for (const auto& lt : liveTanks) {
                    if (lt.team != oppTeam || !lt.alive || lt.isSpg) continue;
                    const float d = Dist2D({ rc.cx, rc.cy, gz }, lt.pos);
                    if (d < bestEtD) { bestEtD = d; nearEt = &lt; }
                }
                if (nearEt) {
                    raysLeft--;
                    if (LineTraceSimple(world, { nearEt->pos.X, nearEt->pos.Y, nearEt->pos.Z + 220.0f },
                                        { rc.cx, rc.cy, gz + 200.0f }, nearEt->actor, nullptr)) {
                        concealBonus = 3500.0f; // Terrain/building screens SPG from enemy heavy tank!
                    }
                }
            }

            TacticalAnchor anc{};
            anc.pos              = { rc.cx, rc.cy, gz };
            anc.groundNormalZ    = gh.ImpactNormal.Z;
            anc.ridgeAdvCm       = gz - bb.objPos.Z;
            anc.flankAngleDeg    = rc.flankAngleDeg;
            anc.hasObjArc        = true;
            anc.score            = 10000.0f + concealBonus + (gh.ImpactNormal.Z - 0.92f) * 20000.0f + (rc.fromNav ? 1000.0f : 0.0f);
            anc.valid            = true;
            anc.invalidatedUntil = 0.0f;
            bb.spgAnchor         = anc;
            sc.scanComplete      = true;
            break;
        }
        if (sc.candIdx >= sc.rawCands.size()) {
            sc.scanComplete = true;
        }
    }
}

// Strict <= 12 raycasts/frame incremental anchor builder across both teams.
// Stops completely (0 raycasts/frame!) once >= wantAnchors (3..5) are cached for the sector!
void StepAnchorCacheIncremental(void* world,
                                const std::vector<CachedTank>& liveTanks,
                                const std::vector<TankDirectorFeedback>& feedbacks,
                                bool tanksEnabled, bool spgEnabled, bool tankBattleMode, float now) {
    if (!world) return;
    int raysLeft = tankBattleMode ? 20 : 12;
    g_anchorTeamTurn = 1 - g_anchorTeamTurn;

    StepSpgAnchorCacheIncremental(world, liveTanks, feedbacks, spgEnabled, now, raysLeft);
    if (!tanksEnabled || raysLeft <= 0) return;

    for (int t = 0; t < 2 && raysLeft > 0; ++t) {
        const uint8_t team = static_cast<uint8_t>(((t + g_anchorTeamTurn) & 1) + 1);
        auto& bb = g_bb[team];
        auto& tc = g_cache[team];
        if (!bb.hasObj) continue;

        // Re-seed if sector flipped, attack/defend mode flipped, playbook/TankBattleMode changed, or objective moved >40m
        const bool needReseed = !tc.initialized ||
                                (tc.isDefending != bb.isDefendingTeam) ||
                                (tc.seededSpearhead != bb.wantArmorSpearhead) ||
                                (tc.seededDefense != bb.wantArmorDefense) ||
                                (tc.seededTankBattle != tankBattleMode) ||
                                (bb.objSector != 255 && tc.sectorIdx != bb.objSector) ||
                                (Dist2D(bb.objPos, tc.seedObjPos) > 4000.0f);
        if (needReseed) {
            SeedAnchorCandidates(team, liveTanks, tankBattleMode);
        }

        const int validCnt    = CountValidAnchors(bb, now);
        const int wantAnchors = tankBattleMode
            ? std::min(kMaxAnchorsPerSector, std::max(7, bb.activeFriendlyTanks + 2))
            : std::min(5, std::max(3, bb.activeFriendlyTanks + 1));
        if (validCnt >= wantAnchors) {
            tc.scanComplete = true;
            continue;
        }
        // If an anchor was invalidated after scanComplete, reopen Stage B if candidates remain
        if (tc.scanComplete) {
            if (tc.stage == 1 && tc.stageBIdx < tc.stageBCands.size() && bb.anchorCount < kMaxAnchorsPerSector) {
                tc.scanComplete = false;
            } else {
                continue;
            }
        }

        // One-time ground snap of objective Z per sector
        if (!tc.objGroundSnapped && raysLeft >= 1) {
            tc.objGroundSnapped = true;
            FHitResult_UE425 ogh{};
            raysLeft--;
            if (LineTraceSimple(world, { bb.objPos.X, bb.objPos.Y, bb.objPos.Z + 3000.0f },
                                { bb.objPos.X, bb.objPos.Y, bb.objPos.Z - 3500.0f }, nullptr, nullptr, &ogh) &&
                (ogh.Flags & 1u) != 0 && ogh.ImpactNormal.Z >= 0.55f) {
                bb.objPos.Z    = ogh.ImpactPoint.Z;
                tc.seedObjPos.Z = ogh.ImpactPoint.Z;
            }
        }

        const FVector objTarget{ bb.objPos.X, bb.objPos.Y, bb.objPos.Z + 120.0f };
        const float   refZ     = bb.hasEscort ? bb.escortPos.Z : bb.objPos.Z;
        const float   traceTop = std::max(refZ, bb.objPos.Z) + 3200.0f;
        const float   traceBot = std::min(refZ, bb.objPos.Z) - 3200.0f;

        // Stage A: Cheap 2-ray screen (1 ground + 1 rough LOS)
        // Tank-safe slope filter (normZ >= 0.85f, <= ~31.8 deg) + fallback retention so hilly sectors never yield 0 anchors!
        if (tc.stage == 0) {
            while (tc.stageAIdx < tc.rawCands.size() && raysLeft >= 2) {
                const auto& rc = tc.rawCands[tc.stageAIdx++];
                FHitResult_UE425 gh{};
                raysLeft--;
                if (!LineTraceSimple(world, { rc.cx, rc.cy, traceTop },
                                     { rc.cx, rc.cy, traceBot }, nullptr, nullptr, &gh) ||
                    (gh.Flags & 1u) == 0 || gh.ImpactNormal.Z < 0.78f) {
                    continue;
                }
                const float gz = gh.ImpactPoint.Z;
                raysLeft--;
                const bool roughLos = !LineTraceSimple(world, { rc.cx, rc.cy, gz + 195.0f }, objTarget, nullptr, nullptr);
                const float dObj    = std::hypot(rc.cx - bb.objPos.X, rc.cy - bb.objPos.Y);
                const float ridge   = gz - bb.objPos.Z;
                const bool spearhead = !bb.isDefendingTeam &&
                    (bb.wantArmorSpearhead || bb.atkPlaybook == static_cast<uint8_t>(HLLAI::AtkPlaybook::ArmorSpearhead));
                const bool defAnchor = bb.isDefendingTeam &&
                    (bb.wantArmorDefense || bb.defPlaybook == static_cast<uint8_t>(HLLAI::DefPlaybook::ArmorAnchorDefense));
                const bool infReached = bb.atkCharge || (bb.hasEscort && Dist2D(bb.escortPos, bb.objPos) <= 12000.0f);
                const float idealStandoff = tankBattleMode
                    ? 14500.0f
                    : (bb.isDefendingTeam
                        ? (defAnchor ? 6600.0f : 6000.0f)
                        : (spearhead ? 6400.0f : (infReached ? 7000.0f : 13200.0f)));
                const bool inSectorZone = tankBattleMode && (
                    bb.hasObjStripBounds
                        ? IsPointInOrientedSectorStrip({ rc.cx, rc.cy, gz }, bb.objStripCenter,
                                                       bb.frontAxis[0], bb.frontAxis[1],
                                                       bb.objSectorHalfCm, bb.objStripHalfWidthCm)
                        : IsPointInSectorCaptureZone({ rc.cx, rc.cy, gz }, bb.hasObjGridCenter,
                                                     bb.objGridCenter, bb.objPos, bb.objSectorHalfCm));
                // In Tank Battle Mode, do NOT penalize wide lateral flanks by distance to black circle!
                const float distPenalty = tankBattleMode
                    ? std::max(0.0f, dObj - 46000.0f) * 0.12f
                    : std::fabs(dObj - idealStandoff) * 0.14f;
                const float rScore  = (roughLos ? 5500.0f : 0.0f) +
                                      (inSectorZone ? 4500.0f : -2500.0f) +
                                      ClampF(ridge * 1.15f, -1000.0f, 2400.0f) +
                                      (gh.ImpactNormal.Z - 0.85f) * 10000.0f -
                                      distPenalty +
                                      (rc.fromNav ? 900.0f : 0.0f);
                const ScreenedAnchorCand cand{ rc.cx, rc.cy, gz, gh.ImpactNormal.Z, ridge, rc.flankAngleDeg, roughLos, rScore };
                if (!tc.hasStageAFallback || cand.normZ > tc.stageAFallback.normZ + 0.02f ||
                    (std::fabs(cand.normZ - tc.stageAFallback.normZ) <= 0.02f && cand.roughScore > tc.stageAFallback.roughScore)) {
                    tc.hasStageAFallback = true;
                    tc.stageAFallback    = cand;
                }
                if (gh.ImpactNormal.Z >= 0.85f) {
                    tc.stageBCands.push_back(cand);
                }
            }
            if (tc.stageAIdx >= tc.rawCands.size()) {
                if (tc.stageBCands.empty() && tc.hasStageAFallback) {
                    tc.stageBCands.push_back(tc.stageAFallback);
                }
                OrderStageBForFlankDiversity(tc.stageBCands, tankBattleMode);
                tc.stage         = 1;
                tc.stageBIdx     = 0;
                tc.stageBSubstep = 0;
            }
        }

        // Stage B: Deep verify top candidates (2 micro-steps, strictly <= 10 rays each!)
        if (tc.stage == 1) {
            const float minAnchorSepCm = tankBattleMode
                ? ((bb.activeFriendlyTanks > 12) ? 5500.0f : 8500.0f)
                : 3000.0f;
            while (tc.stageBIdx < tc.stageBCands.size() && bb.anchorCount < kMaxAnchorsPerSector) {
                if (CountValidAnchors(bb, now) >= wantAnchors) {
                    tc.scanComplete = true;
                    break;
                }
                const auto& sc = tc.stageBCands[tc.stageBIdx];

                // Enforce >= 30m (55m in Tank Battle Mode!) separation from existing accepted anchors (0 rays)
                bool tooClose = false;
                for (int k = 0; k < bb.anchorCount; ++k) {
                    if (bb.anchors[k].valid && Dist2D(bb.anchors[k].pos, { sc.cx, sc.cy, sc.groundZ }) < minAnchorSepCm) {
                        tooClose = true;
                        break;
                    }
                }
                if (tooClose) {
                    tc.stageBIdx++;
                    tc.stageBSubstep = 0;
                    continue;
                }

                if (tc.stageBSubstep == 0) {
                    if (raysLeft < 8) break;
                    // 4 wide-footprint flatness traces (2.2m radius -> 4.4m hull span, rejects cliff lips!) + 4 cardinal clearance = 8 rays
                    static constexpr float kF4[4][2] = { { 220.0f, 0.0f }, { -220.0f, 0.0f }, { 0.0f, 220.0f }, { 0.0f, -220.0f } };
                    float minZ = sc.groundZ, maxZ = sc.groundZ;
                    bool ok = true;
                    for (int k = 0; k < 4; ++k) {
                        FHitResult_UE425 fh{};
                        raysLeft--;
                        if (!LineTraceSimple(world, { sc.cx + kF4[k][0], sc.cy + kF4[k][1], sc.groundZ + 380.0f },
                                             { sc.cx + kF4[k][0], sc.cy + kF4[k][1], sc.groundZ - 380.0f }, nullptr, nullptr, &fh) ||
                            (fh.Flags & 1u) == 0 || fh.ImpactNormal.Z < 0.84f) {
                            ok = false; break;
                        }
                        if (fh.ImpactPoint.Z < minZ) minZ = fh.ImpactPoint.Z;
                        if (fh.ImpactPoint.Z > maxZ) maxZ = fh.ImpactPoint.Z;
                    }
                    if (!ok || (maxZ - minZ) > 105.0f) {
                        tc.stageBIdx++;
                        tc.stageBSubstep = 0;
                        continue;
                    }
                    static constexpr float kCard[4][2] = { { 400.0f, 0.0f }, { -400.0f, 0.0f }, { 0.0f, 400.0f }, { 0.0f, -400.0f } };
                    const float hiZ = sc.groundZ + 160.0f;
                    for (int k = 0; k < 4; ++k) {
                        raysLeft--;
                        if (LineTraceSimple(world, { sc.cx, sc.cy, hiZ }, { sc.cx + kCard[k][0], sc.cy + kCard[k][1], hiZ }, nullptr, nullptr)) {
                            ok = false; break;
                        }
                    }
                    if (!ok) {
                        tc.stageBIdx++;
                        tc.stageBSubstep = 0;
                        continue;
                    }
                    tc.stageBSubstep = 1;
                }

                if (tc.stageBSubstep == 1) {
                    if (raysLeft < 10) break;
                    // 4 diagonal clearance + 2 low-bumper steep-wall checks + 4-seg parabolic arc = 10 rays
                    static constexpr float kDiag[4][2] = { { 283.0f, 283.0f }, { -283.0f, 283.0f }, { 283.0f, -283.0f }, { -283.0f, -283.0f } };
                    const float hiZ = sc.groundZ + 160.0f;
                    bool ok = true;
                    for (int k = 0; k < 4; ++k) {
                        raysLeft--;
                        if (LineTraceSimple(world, { sc.cx, sc.cy, hiZ }, { sc.cx + kDiag[k][0], sc.cy + kDiag[k][1], hiZ }, nullptr, nullptr)) {
                            ok = false; break;
                        }
                    }
                    if (ok) {
                        const float dx = bb.objPos.X - sc.cx, dy = bb.objPos.Y - sc.cy;
                        const float dl = std::max(100.0f, std::hypot(dx, dy));
                        const float ux = dx / dl, uy = dy / dl;
                        const float loZ = sc.groundZ + 95.0f;
                        for (float sgn : { 1.0f, -1.0f }) {
                            FHitResult_UE425 lh{};
                            raysLeft--;
                            if (LineTraceSimple(world, { sc.cx, sc.cy, loZ },
                                                { sc.cx + ux * (380.0f * sgn), sc.cy + uy * (380.0f * sgn), loZ },
                                                nullptr, nullptr, &lh) &&
                                (lh.Flags & 1u) != 0 && lh.ImpactNormal.Z < 0.65f) {
                                ok = false; break;
                            }
                        }
                    }
                    if (!ok) {
                        tc.stageBIdx++;
                        tc.stageBSubstep = 0;
                        continue;
                    }

                    const FVector candMuz{ sc.cx, sc.cy, sc.groundZ + 185.0f };
                    const BallisticSolution sol = SolveBallisticIntercept(candMuz, objTarget, {}, 52000.0f, 1.0f);
                    raysLeft -= 4;
                    const bool hasArc = ParabolicArcClear(world, nullptr, nullptr, candMuz, sol.aimDir,
                                                          52000.0f, 1.0f, sol.tof, objTarget, false);

                    const float dObj       = std::max(100.0f, std::hypot(sc.cx - bb.objPos.X, sc.cy - bb.objPos.Y));
                    const float pitchToObj = std::atan2(objTarget.Z - candMuz.Z, dObj) * kRadDeg;
                    const float slopeDeg   = std::acos(ClampF(sc.normZ, 0.0f, 1.0f)) * kRadDeg;

                    // Zero-ray NavMesh connectivity check: strongly prefer anchors reachable from friendly infantry/approach,
                    // heavily penalize isolated cliff mesas/enclosed yards disconnected from built NavMesh!
                    float reachBonus = 0.0f;
                    HLLNav::Vec3 ancNav{}, refNav{};
                    const FVector reachRef = bb.hasEscort ? bb.escortPos : bb.objPos;
                    if (Dist2D({ sc.cx, sc.cy, sc.groundZ }, reachRef) <= 30000.0f &&
                        HLLNav::ProjectToNavMesh({ sc.cx, sc.cy, sc.groundZ }, 900.0f, 800.0f, ancNav) &&
                        HLLNav::ProjectToNavMesh({ reachRef.X, reachRef.Y, reachRef.Z }, 1000.0f, 1000.0f, refNav)) {
                        reachBonus = HLLNav::HasConnectedPath(refNav, ancNav, false) ? 2500.0f : -12000.0f;
                    }

                    TacticalAnchor anc{};
                    anc.pos                = { sc.cx, sc.cy, sc.groundZ };
                    anc.groundNormalZ      = sc.normZ;
                    anc.ridgeAdvCm         = sc.ridgeAdvCm;
                    anc.flankAngleDeg      = sc.flankAngleDeg;
                    anc.hasObjArc          = hasArc;
                    anc.preferredMaxDepDeg = pitchToObj - slopeDeg * 0.45f;
                    anc.score              = (hasArc ? 8500.0f : 0.0f) + sc.roughScore + reachBonus;
                    anc.valid              = true;
                    anc.invalidatedUntil   = 0.0f;

                    bb.anchors[bb.anchorCount++] = anc;
                    tc.stageBIdx++;
                    tc.stageBSubstep = 0;

                    if (CountValidAnchors(bb, now) >= wantAnchors) {
                        tc.scanComplete = true;
                        break;
                    }
                }
            }

            if (tc.stageBIdx >= tc.stageBCands.size()) {
                // Fallback if terrain is extreme: accept best rough candidate so armor always has an anchor
                if (bb.anchorCount == 0 && !tc.stageBCands.empty()) {
                    const auto& best = tc.stageBCands[0];
                    TacticalAnchor anc{};
                    anc.pos                = { best.cx, best.cy, best.groundZ };
                    anc.groundNormalZ      = best.normZ;
                    anc.ridgeAdvCm         = best.ridgeAdvCm;
                    anc.flankAngleDeg      = best.flankAngleDeg;
                    anc.hasObjArc          = best.roughLos;
                    anc.preferredMaxDepDeg = -5.0f;
                    anc.score              = best.roughScore;
                    anc.valid              = true;
                    bb.anchors[bb.anchorCount++] = anc;
                }
                tc.scanComplete = true;
            }
        }
    }
}

void ClearBalanceRuntimeState(bool clearCooldowns) {
    DirectorClearBalanceFile();
    for (int i = 0; i < 3; ++i) {
        if (clearCooldowns) {
            g_balanceCooldownUntil[i] = 0.0f;
        }
        g_tankAdvSince[i]          = -1.0f;
        g_pendingHunterTarget[i]   = nullptr;
        g_pendingHunterUntil[i]    = 0.0f;
        g_balanceVerifyPending[i]  = false;
        g_balanceVerifyDeadline[i] = 0.0f;
    }
    for (auto& kv : g_records) {
        kv.second.isHunter           = false;
        kv.second.hunterTarget       = nullptr;
        kv.second.order.isHunter     = false;
        kv.second.order.hunterTarget = nullptr;
        kv.second.lastBalanceScore   = 0.0f;
    }
}

void UpdateArmorBalance(const std::vector<CachedTank>& liveTanks,
                        bool enableArmorBalance, float balanceScoreThresh,
                        bool tankIgnoreArmor,
                        float now, int64_t& outBalanceTriggers) {
    if (tankIgnoreArmor) {
        for (int i = 1; i <= 2; ++i) {
            g_pendingHunterTarget[i] = nullptr;
            g_pendingHunterUntil[i]  = 0.0f;
        }
    }
    if (!enableArmorBalance) return;

    auto logFn = PlatformGetLogFn();
    // If a balance spawn trigger wasn't realized by Lua within 15s (e.g. cap/spawn blocked),
    // clear stale pending hunter binding and relax the 240s lockout to 30s so balance stays responsive.
    for (uint8_t tm = 1; tm <= 2; ++tm) {
        if (g_balanceVerifyPending[tm] && now >= g_balanceVerifyDeadline[tm]) {
            g_balanceVerifyPending[tm]  = false;
            g_balanceVerifyDeadline[tm] = 0.0f;
            g_pendingHunterTarget[tm]   = nullptr;
            g_pendingHunterUntil[tm]    = 0.0f;
            if (g_balanceCooldownUntil[tm] > now + 30.0f) {
                g_balanceCooldownUntil[tm] = now + 30.0f;
            }
            if (logFn) {
                logFn("HLLTank balance: counter spawn for team=%u not observed within 15s -> relaxing cooldown to 30s",
                      static_cast<unsigned>(tm));
            }
        }
    }

    if (now < g_nextBalanceAt) return;
    g_nextBalanceAt = now + 10.0f;

    int     liveCount[3]    = { 0, 0, 0 };
    bool    hasHunter[3]    = { false, false, false };
    void*   bestDomTank[3]  = { nullptr, nullptr, nullptr };
    FVector bestDomPos[3]{};
    float   bestDomScore[3] = { 0.0f, 0.0f, 0.0f };

    auto isCombatTank = [&](const CachedTank& lt) -> bool {
        if (!lt.alive || lt.isSpg || !IsValidUObject(lt.actor)) return false;
        if (HasAnyLivingOccupant(lt.actor)) return true;
        auto it = g_records.find(lt.actor);
        return (it != g_records.end() && it->second.spawnedAt > 0.0f && (now - it->second.spawnedAt) < 5.0f);
    };

    for (const auto& lt : liveTanks) {
        if ((lt.team != 1 && lt.team != 2) || !isCombatTank(lt)) continue;
        liveCount[lt.team]++;
        auto it = g_records.find(lt.actor);
        if (it == g_records.end()) continue;
        auto& rec = it->second;
        if (rec.isHunter) hasHunter[lt.team] = true;

        auto prune = [&](std::vector<float>& v) {
            v.erase(std::remove_if(v.begin(), v.end(), [&](float t) { return (now - t) > 150.0f; }), v.end());
        };
        prune(rec.tankKillTimes);
        prune(rec.infKillTimes);
        const float intactMin = (rec.spawnedAt > 0.0f) ? std::min(2.5f, (now - rec.spawnedAt) / 60.0f) : 0.0f;
        const float score     = static_cast<float>(rec.tankKillTimes.size()) * 5.0f +
                                static_cast<float>(rec.infKillTimes.size()) * 1.0f +
                                intactMin * 0.5f;
        rec.lastBalanceScore  = score;
        if (score > bestDomScore[lt.team]) {
            bestDomScore[lt.team] = score;
            bestDomTank[lt.team]  = lt.actor;
            bestDomPos[lt.team]   = lt.pos;
        }
    }

    for (uint8_t domTeam = 1; domTeam <= 2; ++domTeam) {
        const uint8_t oppTeam = (domTeam == 1) ? 2 : 1;
        if (liveCount[domTeam] >= liveCount[oppTeam] + 2) {
            if (g_tankAdvSince[domTeam] < 0.0f) g_tankAdvSince[domTeam] = now;
        } else {
            g_tankAdvSince[domTeam] = -1.0f;
        }
        const bool advTrigger   = (g_tankAdvSince[domTeam] >= 0.0f) && ((now - g_tankAdvSince[domTeam]) >= 90.0f);
        const bool scoreTrigger = (bestDomTank[domTeam] != nullptr) && (bestDomScore[domTeam] >= balanceScoreThresh);

        if ((scoreTrigger || advTrigger) && !hasHunter[oppTeam] && now >= g_balanceCooldownUntil[oppTeam]) {
            void*   targetTank = bestDomTank[domTeam];
            FVector targetPos  = bestDomPos[domTeam];
            if (!targetTank) {
                for (const auto& lt : liveTanks) {
                    if (lt.team == domTeam && isCombatTank(lt)) {
                        targetTank = lt.actor; targetPos = lt.pos; break;
                    }
                }
            }
            if (!targetTank) continue;
            g_balanceCooldownUntil[oppTeam]  = now + 240.0f;
            g_balanceVerifyPending[oppTeam]  = true;
            g_balanceVerifyDeadline[oppTeam] = now + 15.0f;
            if (!tankIgnoreArmor) {
                g_pendingHunterTarget[oppTeam] = targetTank;
                g_pendingHunterUntil[oppTeam]  = now + 30.0f;
            } else {
                g_pendingHunterTarget[oppTeam] = nullptr;
                g_pendingHunterUntil[oppTeam]  = 0.0f;
            }
            g_tankAdvSince[domTeam]         = -1.0f;
            outBalanceTriggers++;
            const char* reason = scoreTrigger ? "dominant_score" : "tank_advantage_90s";
            WriteArmorBalanceFile(oppTeam, reason, bestDomScore[domTeam], targetPos);
            if (logFn) {
                logFn("HLLTank balance trigger: spawn counter heavy for team=%u vs domTeam=%u score=%.1f thresh=%.1f reason=%s (total=%lld)",
                      oppTeam, domTeam, bestDomScore[domTeam], balanceScoreThresh, reason, static_cast<long long>(outBalanceTriggers));
            }
        }
    }
}

void UpdateTankBattleDirector(const std::vector<CachedTank>& liveTanks,
                              const std::vector<TankDirectorFeedback>& feedbacks,
                              int baseTanksPerTeam, int maxTanksPerTeam,
                              int baseTanksTeam1, int baseTanksTeam2, float now) {
    // Prune rolling 180s team tank kill timestamps
    for (int t = 1; t <= 2; ++t) {
        auto& kv = g_tbTeamKillTimes[t];
        kv.erase(std::remove_if(kv.begin(), kv.end(), [&](float ts) { return (now - ts) > 180.0f || now < ts; }), kv.end());
    }

    if (now < g_nextTbPlanAt) return;
    g_nextTbPlanAt = now + 4.0f;

    TankBattleInputs in{};
    in.baseTanksPerTeam = std::clamp(baseTanksPerTeam, 1, 999);
    in.baseTanksTeam[1] = (baseTanksTeam1 > 0) ? std::clamp(baseTanksTeam1, 1, 999) : in.baseTanksPerTeam;
    in.baseTanksTeam[2] = (baseTanksTeam2 > 0) ? std::clamp(baseTanksTeam2, 1, 999) : in.baseTanksPerTeam;
    in.maxTanksPerTeam  = std::clamp(maxTanksPerTeam, 0, 999);
    // Prefer Team 1's blackboard sector counts (identical map-wide snapshot)
    in.sectorsOwned[1] = g_bb[1].sectorsOwned[1];
    in.sectorsOwned[2] = g_bb[1].sectorsOwned[2];
    if (in.sectorsOwned[1] == 0 && in.sectorsOwned[2] == 0) {
        in.sectorsOwned[1] = g_bb[2].sectorsOwned[1];
        in.sectorsOwned[2] = g_bb[2].sectorsOwned[2];
    }
    in.recentTankKills[1] = static_cast<int>(g_tbTeamKillTimes[1].size());
    in.recentTankKills[2] = static_cast<int>(g_tbTeamKillTimes[2].size());
    in.enemyCapProg[1]    = g_bb[1].activeEnemyCapProg;
    in.enemyCapProg[2]    = g_bb[2].activeEnemyCapProg;

    // Weight ONLY active combat tanks (crewed OR freshly spawned <5s) so empty parked HQ props never inflate liveCnt/livePower!
    std::unordered_map<void*, TankWeightClass> wcMap;
    for (const auto& fb : feedbacks) {
        if (fb.tankActor && !fb.isSpg) wcMap[fb.tankActor] = fb.weightClass;
    }
    auto isCombatTank = [&](const CachedTank& lt) -> bool {
        if (!lt.alive || lt.isSpg || !IsValidUObject(lt.actor)) return false;
        if (HasAnyLivingOccupant(lt.actor)) return true;
        auto it = g_records.find(lt.actor);
        return (it != g_records.end() && it->second.spawnedAt > 0.0f && (now - it->second.spawnedAt) < 5.0f);
    };
    int liveCnt[3] = { 0, 0, 0 };
    for (const auto& lt : liveTanks) {
        if ((lt.team != 1 && lt.team != 2) || !isCombatTank(lt)) continue;
        liveCnt[lt.team]++;
        TankWeightClass wc = TankWeightClass::Medium;
        auto it = wcMap.find(lt.actor);
        if (it != wcMap.end()) wc = it->second;
        const int w = (wc == TankWeightClass::Heavy) ? 3 : ((wc == TankWeightClass::ReconLight) ? 1 : 2);
        in.livePower[lt.team] += w;
    }

    TankBattleTeamPlan plans[3]{};
    ComputeTankBattlePlans(in, plans);
    WriteTankBattlePlanFile(plans);

    const bool changed = (plans[1].targetTanks != g_tbLastTarget[1]) ||
                         (plans[2].targetTanks != g_tbLastTarget[2]) ||
                         (plans[1].heavyPct != g_tbLastHeavyPct[1]) ||
                         (plans[2].heavyPct != g_tbLastHeavyPct[2]);
    if (changed || now >= g_nextTbLogAt) {
        g_tbLastTarget[1]   = plans[1].targetTanks;
        g_tbLastTarget[2]   = plans[2].targetTanks;
        g_tbLastHeavyPct[1] = plans[1].heavyPct;
        g_tbLastHeavyPct[2] = plans[2].heavyPct;
        g_nextTbLogAt       = now + 18.0f;
        if (auto logFn = PlatformGetLogFn()) {
            logFn("[TANK-BATTLE-DIR] T1(live=%d/tgt=%d dom=%+.2f L/M/H=%d/%d/%d%% cd=%.0fs surge=%d) T2(live=%d/tgt=%d dom=%+.2f L/M/H=%d/%d/%d%% cd=%.0fs surge=%d) sec=(%d:%d) kills=(%d:%d) pwr=(%d:%d)",
                  liveCnt[1], plans[1].targetTanks, plans[1].dominance, plans[1].lightPct, plans[1].medPct, plans[1].heavyPct, plans[1].respawnSec, plans[1].surge ? 1 : 0,
                  liveCnt[2], plans[2].targetTanks, plans[2].dominance, plans[2].lightPct, plans[2].medPct, plans[2].heavyPct, plans[2].respawnSec, plans[2].surge ? 1 : 0,
                  in.sectorsOwned[1], in.sectorsOwned[2], in.recentTankKills[1], in.recentTankKills[2], in.livePower[1], in.livePower[2]);
        }
    }
}

void AssignTeamOrders(uint8_t team,
                      const std::vector<CachedTank>& liveTanks,
                      const std::vector<TankDirectorFeedback>& feedbacks,
                      float tankRangeCm, bool tanksEnabled, bool spgEnabled,
                      bool tankIgnoreArmor, bool tankBattleMode, float now) {
    auto& bb = g_bb[team];
    const uint8_t oppTeam = (team == 1) ? 2 : 1;

    // Pull latest bidirectional Infantry->Tank HE fire support request from HLLAI blackboard
    const HLLAI::InfantryFireRequest infReq = HLLAI::GetInfantryFireRequest(team, now);
    bb.hasInfFireReq = infReq.active;
    if (infReq.active) {
        bb.infFireReqPos = { infReq.pos[0], infReq.pos[1], infReq.pos[2] };
    }

    // Dedicated SPG Order Assignment (excluded from regular tank anchor slots & Duel/Hunter roles)
    if (spgEnabled) {
        const auto& friendlyClusterBb = DirectorGetBlackboard(oppTeam); // oppTeam's enemyClusters == our friendly clusters
        for (const auto& fb : feedbacks) {
            if (fb.team != team || !fb.hasCrew || !fb.isSpg) continue;
            auto& rec = g_records[fb.tankActor];
            rec.team         = team;
            rec.isHunter     = false;
            rec.hunterTarget = nullptr;

            if (fb.tookHitRecently && now >= rec.evadeCooldownUntil) {
                rec.evadeOrderUntil    = now + 2.4f;
                rec.evadeCooldownUntil = now + 12.0f;
            }
            if (fb.stuckAtAnchor || fb.laneBlockedCount >= 2 ||
                (bb.spgAnchor.valid && !IsSpgCandidateSafeFromEnemyTanks(bb.spgAnchor.pos, team, liveTanks, kSpgRetreatTankDistCm))) {
                DirectorInvalidateSpgAnchor(team, now, 45.0f);
            }

            // Pick best enemy InfantryCluster within [spgMinRange, spgMaxRange] and >= 22m from friendly clusters
            int bestCluster = -1;
            if (bb.enemyClusterCount > 0) {
                const FVector refPt = bb.spgAnchor.valid ? bb.spgAnchor.pos : fb.pos;
                float bestCScore = -1e30f;
                for (int c = 0; c < bb.enemyClusterCount; ++c) {
                    const auto& cl = bb.enemyClusters[c];
                    if (cl.count <= 0) continue;
                    const FVector cp{ cl.x, cl.y, cl.z };
                    const float d = Dist2D(refPt, cp);
                    if (d < fb.spgMinRangeCm || d > fb.spgMaxRangeCm) continue;
                    bool nearFriendly = false;
                    for (int fc = 0; fc < friendlyClusterBb.enemyClusterCount && fc < kMaxEnemyClusters; ++fc) {
                        const auto& fcl = friendlyClusterBb.enemyClusters[fc];
                        if (Dist2D(cp, { fcl.x, fcl.y, fcl.z }) < 2200.0f) { nearFriendly = true; break; }
                    }
                    if (nearFriendly) continue;
                    const float objProx = bb.hasObj ? std::max(0.0f, 15000.0f - Dist2D(cp, bb.objPos)) * 0.25f : 0.0f;
                    const float cs = static_cast<float>(cl.count) * 4500.0f + objProx - d * 0.05f;
                    if (cs > bestCScore) { bestCScore = cs; bestCluster = c; }
                }
            }

            ArmorOrder ord = rec.order;
            ord.isSpgOrder        = true;
            ord.squadSlot         = ArmorSquadSlot::MainSupport;
            ord.role              = (now < rec.evadeOrderUntil) ? ArmorRole::Evade : ArmorRole::Support;
            ord.isHunter          = false;
            ord.hunterTarget      = nullptr;
            ord.priorityEnemyTank = nullptr;
            ord.fallbackTransit   = false;
            ord.preferredCluster  = bestCluster;
            ord.anchorIdx         = -1;
            ord.hasInfFireReq     = bb.hasInfFireReq;
            ord.infFireReqPos     = bb.infFireReqPos;

            const FVector watchTarget = (bestCluster >= 0)
                ? FVector{ bb.enemyClusters[bestCluster].x, bb.enemyClusters[bestCluster].y, bb.enemyClusters[bestCluster].z }
                : (bb.hasInfFireReq ? bb.infFireReqPos
                   : (bb.hasObj ? bb.objPos : (bb.hasWatchPos ? bb.watchPos : fb.pos)));
            ord.priorityThreatPos = watchTarget;
            ord.hasThreatPos      = bb.hasObj || bb.hasWatchPos || (bestCluster >= 0);
            ord.watchPos          = watchTarget;
            ord.watchYawDeg       = (Dist2D(fb.pos, watchTarget) > 500.0f)
                ? (std::atan2(watchTarget.Y - fb.pos.Y, watchTarget.X - fb.pos.X) * kRadDeg)
                : bb.watchYawDeg;
            ord.hasWatchPos       = ord.hasThreatPos;

            bool anchorChanged = false;
            if (bb.spgAnchor.valid && now >= bb.spgAnchor.invalidatedUntil) {
                anchorChanged    = !ord.hasAnchorPos || (Dist2D(ord.anchorPos, bb.spgAnchor.pos) > 1500.0f);
                ord.anchorPos    = bb.spgAnchor.pos;
                ord.hasAnchorPos = true;
            } else if (bb.hasObj) {
                const float standoff = ComputeIdealSpgStandoffCm(fb.spgMinRangeCm, fb.spgMaxRangeCm, bb.isDefendingTeam);
                const float rearRad  = ComputeSpgRearYawRad(bb.objPos, bb.hasOwnHQ, bb.ownHQPos,
                                                            bb.hasWatchPos, bb.watchYawDeg, team);
                const FVector fallback{
                    bb.objPos.X + std::cos(rearRad) * standoff,
                    bb.objPos.Y + std::sin(rearRad) * standoff,
                    bb.hasOwnHQ ? bb.ownHQPos.Z : bb.objPos.Z
                };
                const bool stale = !ord.hasAnchorPos ||
                                   Dist2D(ord.anchorPos, bb.objPos) > fb.spgMaxRangeCm - 3000.0f ||
                                   Dist2D(ord.anchorPos, bb.objPos) < fb.spgMinRangeCm + 1500.0f ||
                                   !IsSpgCandidateSafeFromEnemyTanks(ord.anchorPos, team, liveTanks, kSpgRetreatTankDistCm);
                if (stale) {
                    ord.anchorPos    = fallback;
                    ord.hasAnchorPos = true;
                    anchorChanged    = true;
                }
            }

            if (anchorChanged || ord.role != rec.order.role || !rec.order.isSpgOrder || ord.orderRevision == 0) {
                ord.orderRevision++;
            }
            rec.order = ord;
        }
    }

    if (!tanksEnabled) return;

    // Invalidate stale previous-sector anchor claims immediately on sector advance so tanks never stay parked at HQ!
    if (bb.objSector != 255) {
        for (const auto& fb : feedbacks) {
            if (fb.team != team || !fb.hasCrew || fb.isSpg) continue;
            auto it = g_records.find(fb.tankActor);
            if (it == g_records.end()) continue;
            auto& rec = it->second;
            if (rec.lastObjSector != bb.objSector) {
                rec.lastObjSector      = bb.objSector;
                rec.order.anchorIdx    = -1;
                rec.order.hasAnchorPos = false;
                rec.avoidAnchorIdx     = -1;
                rec.avoidAnchorUntil   = 0.0f;
            }
        }
    }

    // Track exclusive anchor claims for this team (prevents friendly tanks stacking;
    // when Tank Battle armies exceed kMaxAnchorsPerSector, overflow tanks distribute evenly across least-claimed anchors!)
    void* claimedBy[kMaxAnchorsPerSector] = {};
    int   claimCounts[kMaxAnchorsPerSector] = {};

    // First pass: preserve valid non-flanking claims to avoid churn
    for (const auto& fb : feedbacks) {
        if (fb.team != team || !fb.hasCrew || fb.isSpg) continue;
        auto it = g_records.find(fb.tankActor);
        if (it == g_records.end()) continue;
        const auto& rec = it->second;
        const int idx = rec.order.anchorIdx;
        if (idx >= 0 && idx < bb.anchorCount &&
            bb.anchors[idx].valid && now >= bb.anchors[idx].invalidatedUntil &&
            !(idx == rec.avoidAnchorIdx && now < rec.avoidAnchorUntil) &&
            fb.noShotSec <= 22.0f && fb.laneBlockedCount < 2 && !fb.stuckAtAnchor) {
            if (claimedBy[idx] == nullptr) {
                claimedBy[idx] = fb.tankActor;
                claimCounts[idx]++;
            }
        }
    }

    // Second pass: assign dynamic role split + best exclusive anchor + cluster/threat for each regular tank.
    // In Tank Battle Mode: spread targeting across multiple enemy tanks (targetClaims) + weight-class aware wide
    // blue/red sector anchoring (Heavies spearhead inside sector, Mediums crossfire flanks, Lights wide-flank)!
    int fallbackSlotIdx = 0;
    int regularSlotIdx  = 0;
    std::unordered_map<void*, int> tbEnemyTargetClaims;
    const float effTankRangeCm = tankBattleMode ? std::max(tankRangeCm, 55000.0f) : tankRangeCm;
    for (const auto& fb : feedbacks) {
        if (fb.team != team || !fb.hasCrew || fb.isSpg) continue;
        auto& rec = g_records[fb.tankActor];
        rec.team = team;
        const ArmorSquadSlot squadSlot = static_cast<ArmorSquadSlot>(regularSlotIdx % 3);
        regularSlotIdx++;

        // Clear hunter flag if target died OR if TankIgnoreArmor mode is active
        if (rec.isHunter && (tankIgnoreArmor || !IsValidUObject(rec.hunterTarget) || !IsTankAlive(rec.hunterTarget))) {
            rec.isHunter     = false;
            rec.hunterTarget = nullptr;
            if (auto logFn = PlatformGetLogFn()) {
                logFn("HLLTank hunter %s -> Support (team=%u)",
                      tankIgnoreArmor ? "cleared(TankIgnoreArmor)" : "completed mission", team);
            }
        }

        // Find nearest / distributed enemy tank within effTankRangeCm (skipped when tankIgnoreArmor == true)
        void*   prioEnemy = nullptr;
        FVector prioPos{};
        if (!tankIgnoreArmor) {
            float bestEScore = 1e30f;
            for (const auto& lt : liveTanks) {
                if (lt.team != oppTeam || !lt.alive) continue;
                const float d = Dist2D(fb.pos, lt.pos);
                if (rec.isHunter && lt.actor == rec.hunterTarget) {
                    prioEnemy = lt.actor;
                    prioPos   = lt.pos;
                    break;
                }
                if (d >= 2500.0f && d <= effTankRangeCm) {
                    const int claims = tankBattleMode ? tbEnemyTargetClaims[lt.actor] : 0;
                    const float sc = d + static_cast<float>(claims) * 12000.0f;
                    if (sc < bestEScore) {
                        bestEScore = sc;
                        prioEnemy  = lt.actor;
                        prioPos    = lt.pos;
                    }
                }
            }
            if (tankBattleMode && prioEnemy != nullptr) {
                tbEnemyTargetClaims[prioEnemy]++;
            }
        }

        // Detect flank trigger (>22s without shots so tanks never stare at trees/walls, or lane blocked / stuck)
        bool wantFlank = false;
        const bool forcedNoShotFlank = (fb.noShotSec > 22.0f) && (!fb.hasEnemyArmorLos || fb.laneBlockedCount >= 2);
        if (!rec.fallbackTransit && (fb.stuckAtAnchor || fb.laneBlockedCount >= 2 || forcedNoShotFlank)) {
            if (rec.order.anchorIdx >= 0) {
                rec.avoidAnchorIdx   = rec.order.anchorIdx;
                rec.avoidAnchorUntil = now + 28.0f;
                if (fb.stuckAtAnchor) {
                    DirectorInvalidateAnchor(team, rec.order.anchorIdx, now, 60.0f);
                }
                if (claimedBy[rec.order.anchorIdx] == fb.tankActor) {
                    claimedBy[rec.order.anchorIdx] = nullptr;
                }
            }
            rec.flankOrderUntil = now + 12.0f;
            wantFlank = true;
        }

        if (!rec.fallbackTransit && fb.tookHitRecently && now >= rec.evadeCooldownUntil) {
            rec.evadeOrderUntil    = now + 2.4f;
            rec.evadeCooldownUntil = now + 10.0f;
        }

        // Determine tactical role with dynamic 3-tank split:
        //   TankIgnoreArmor=0: Slot 0 stays InfantrySupport unless directly facing enemy armor (<140m / LOS);
        //                      Slot 1 is dedicated Anti-Armor Duelist; Slot 2 is Mobile Flank Reserve.
        //   TankIgnoreArmor=1: ZERO Duel/armor targeting; Slot 0=Main HE Support, Slot 1=Flank HE Support, Slot 2=Reserve HE!
        ArmorRole newRole = ArmorRole::Support;
        if (rec.fallbackTransit) {
            newRole = ArmorRole::Support;
        } else if (now < rec.evadeOrderUntil) {
            newRole = ArmorRole::Evade;
        } else if (!tankIgnoreArmor) {
            const bool closeArmorThreat = (prioEnemy != nullptr) && (Dist2D(fb.pos, prioPos) < 14000.0f);
            if (rec.isHunter || fb.hasEnemyArmorLos ||
                (prioEnemy != nullptr && (squadSlot == ArmorSquadSlot::AntiArmorOrFlank ||
                                          closeArmorThreat ||
                                          (squadSlot == ArmorSquadSlot::MobileReserve && !bb.hasInfFireReq)))) {
                newRole = ArmorRole::Duel;
            } else if (wantFlank || now < rec.flankOrderUntil || squadSlot == ArmorSquadSlot::MobileReserve) {
                newRole = ArmorRole::Flank;
            }
        } else {
            // Infantry-only HE synergy mode: Slot 1 takes Flank Support wing while Slot 0 holds main axis!
            if (wantFlank || now < rec.flankOrderUntil || squadSlot == ArmorSquadSlot::AntiArmorOrFlank) {
                newRole = ArmorRole::Flank;
            } else {
                newRole = ArmorRole::Support;
            }
        }

        // Select exclusive tactical anchor matched to gun depression, 3-tank role split & flank diversity
        int bestIdx = -1;
        float bestScore = -1e30f;
        const float curAnchorFlank = (rec.avoidAnchorIdx >= 0 && rec.avoidAnchorIdx < bb.anchorCount)
            ? bb.anchors[rec.avoidAnchorIdx].flankAngleDeg : 0.0f;
        const bool shallowDepTank = (fb.pitchMinDeg >= -6.0f); // e.g., T-34 -5 deg

        for (int i = 0; i < bb.anchorCount; ++i) {
            const auto& anc = bb.anchors[i];
            if (!anc.valid || now < anc.invalidatedUntil) continue;
            if (claimedBy[i] != nullptr && claimedBy[i] != fb.tankActor) continue;
            if (i == rec.avoidAnchorIdx && now < rec.avoidAnchorUntil) continue;

            float sc = anc.score;
            // Match gun depression to terrain: shallow-depression tanks prefer flat spots, deep-dep prefer hull-down crests!
            if (shallowDepTank) {
                if (anc.preferredMaxDepDeg < fb.pitchMinDeg + 1.0f) sc -= 7000.0f;
                sc += (anc.groundNormalZ - 0.88f) * 18000.0f;
            } else {
                if (anc.ridgeAdvCm > 150.0f) sc += ClampF(anc.ridgeAdvCm * 2.0f, 0.0f, 3500.0f);
            }

            if (newRole == ArmorRole::Flank) {
                // Strongly prefer opposite / lateral flank when rotating or assigned FlankSupport!
                if (wantFlank &&
                    ((curAnchorFlank >= 0.0f && anc.flankAngleDeg < -15.0f) ||
                     (curAnchorFlank <  0.0f && anc.flankAngleDeg >  15.0f))) {
                    sc += 4500.0f;
                } else if (std::fabs(anc.flankAngleDeg) >= 20.0f) {
                    sc += 3000.0f;
                }
            } else if (newRole == ArmorRole::Duel && prioEnemy != nullptr) {
                const float dToEnemy = Dist2D(anc.pos, prioPos);
                if (dToEnemy <= effTankRangeCm && dToEnemy >= 4500.0f) sc += 3000.0f;
                else sc -= 3000.0f;
            } else if (squadSlot == ArmorSquadSlot::MainSupport && !tankBattleMode) {
                // Main Infantry Support tank prefers central axis & range to active InfantryFireRequest!
                if (std::fabs(anc.flankAngleDeg) < 25.0f) sc += 2200.0f;
                if (bb.hasInfFireReq) {
                    const float dReq = Dist2D(anc.pos, bb.infFireReqPos);
                    if (dReq >= 3500.0f && dReq <= 22000.0f) sc += 2800.0f;
                }
            }

            if (tankBattleMode) {
                const bool inZone = bb.hasObjStripBounds
                    ? IsPointInOrientedSectorStrip(anc.pos, bb.objStripCenter,
                                                   bb.frontAxis[0], bb.frontAxis[1],
                                                   bb.objSectorHalfCm, bb.objStripHalfWidthCm)
                    : IsPointInSectorCaptureZone(anc.pos, bb.hasObjGridCenter,
                                                 bb.objGridCenter, bb.objPos, bb.objSectorHalfCm);
                const bool inFourGrid = IsPointInSectorCaptureZone(
                    anc.pos, bb.hasObjGridCenter, bb.objGridCenter, bb.objPos, bb.objSectorHalfCm);
                sc += ComputeTankBattleAnchorBonus(fb.weightClass, anc.flankAngleDeg, inZone, inFourGrid);
            }

            // Req C: bias anchor/approach selection toward nose-first entry facing the frontline watch axis
            if (bb.hasWatchPos) {
                sc += ComputeNoseFirstAnchorBias(fb.pos, anc.pos, bb.watchYawDeg);
            }

            // Distance & hysteresis bonus for staying at a working anchor
            sc -= Dist2D(fb.pos, anc.pos) * 0.14f;
            if (i == rec.order.anchorIdx && !wantFlank) sc += 2400.0f;

            if (sc > bestScore) {
                bestScore = sc;
                bestIdx   = i;
            }
        }

        if (bestIdx >= 0) {
            claimedBy[bestIdx] = fb.tankActor;
            claimCounts[bestIdx]++;
        } else if (tankBattleMode && bb.anchorCount > 0) {
            // Massive Tank Battle army (> kMaxAnchorsPerSector): spread extra tanks evenly onto least-claimed valid anchors!
            int   bestSharedIdx   = -1;
            int   minClaims       = 999999;
            float bestSharedScore = -1e30f;
            for (int i = 0; i < bb.anchorCount; ++i) {
                const auto& anc = bb.anchors[i];
                if (!anc.valid || now < anc.invalidatedUntil) continue;
                if (i == rec.avoidAnchorIdx && now < rec.avoidAnchorUntil) continue;
                const float sc = anc.score - Dist2D(fb.pos, anc.pos) * 0.14f;
                if (claimCounts[i] < minClaims || (claimCounts[i] == minClaims && sc > bestSharedScore)) {
                    minClaims       = claimCounts[i];
                    bestSharedScore = sc;
                    bestSharedIdx   = i;
                }
            }
            if (bestSharedIdx >= 0) {
                bestIdx = bestSharedIdx;
                claimCounts[bestIdx]++;
            }
        }

        // Pre-select best enemy InfantryCluster from Blackboard (boosting clusters near InfantryFireRequest!)
        int bestCluster = -1;
        if (bb.enemyClusterCount > 0) {
            const FVector refPt = (bestIdx >= 0) ? bb.anchors[bestIdx].pos : fb.pos;
            float bestCScore = -1e30f;
            for (int c = 0; c < bb.enemyClusterCount; ++c) {
                const auto& cl = bb.enemyClusters[c];
                const float d  = Dist2D(refPt, { cl.x, cl.y, cl.z });
                if (d < 800.0f || d > 24000.0f) continue;
                float cs = static_cast<float>(cl.count) * 3500.0f - d;
                if (bb.hasInfFireReq && Dist2D({ cl.x, cl.y, cl.z }, bb.infFireReqPos) < 4500.0f) {
                    cs += 4500.0f;
                }
                if (cs > bestCScore) { bestCScore = cs; bestCluster = c; }
            }
        }

        // Build final ArmorOrder
        ArmorOrder ord = rec.order;
        ord.role              = newRole;
        ord.squadSlot         = squadSlot;
        ord.isHunter          = rec.isHunter;
        ord.hunterTarget      = rec.hunterTarget;
        ord.priorityEnemyTank = prioEnemy;
        ord.hasInfFireReq     = bb.hasInfFireReq && (newRole != ArmorRole::Duel);
        ord.infFireReqPos     = bb.infFireReqPos;
        ord.priorityThreatPos = prioEnemy ? prioPos
            : (ord.hasInfFireReq ? bb.infFireReqPos
               : (bb.hasWatchPos ? bb.watchPos : (bb.hasObj ? bb.objPos : bb.escortPos)));
        ord.hasThreatPos      = (prioEnemy != nullptr) || ord.hasInfFireReq || bb.hasWatchPos || bb.hasObj || bb.hasEscort;
        ord.fallbackTransit   = rec.fallbackTransit;
        ord.preferredCluster  = bestCluster;

        // Populate watchPos/watchYawDeg (priority enemy tank -> InfantryFireRequest -> enemy approach axis)
        if (prioEnemy != nullptr) {
            ord.watchPos    = prioPos;
            ord.watchYawDeg = std::atan2(prioPos.Y - fb.pos.Y, prioPos.X - fb.pos.X) * kRadDeg;
            ord.hasWatchPos = true;
        } else if (ord.hasInfFireReq && Dist2D(fb.pos, bb.infFireReqPos) <= 24000.0f) {
            ord.watchPos    = bb.infFireReqPos;
            ord.watchYawDeg = std::atan2(bb.infFireReqPos.Y - fb.pos.Y, bb.infFireReqPos.X - fb.pos.X) * kRadDeg;
            ord.hasWatchPos = true;
        } else if (bb.hasWatchPos) {
            ord.watchPos = bb.watchPos;
            const float wdx = bb.watchPos.X - fb.pos.X;
            const float wdy = bb.watchPos.Y - fb.pos.Y;
            ord.watchYawDeg = (wdx * wdx + wdy * wdy > 2000.0f * 2000.0f)
                ? (std::atan2(wdy, wdx) * kRadDeg)
                : bb.watchYawDeg;
            ord.hasWatchPos = true;
        } else {
            ord.hasWatchPos = false;
        }

        bool anchorChanged = false;
        if (rec.fallbackTransit && (rec.hasFallbackGoal || g_teamHasDefPos[team])) {
            const FVector fbGoal = rec.hasFallbackGoal ? rec.fallbackGoalPos : g_teamDefPos[team];
            anchorChanged    = !ord.hasAnchorPos || (Dist2D(ord.anchorPos, fbGoal) > 1500.0f);
            ord.anchorIdx    = -1;
            ord.anchorPos    = fbGoal;
            ord.hasAnchorPos = true;
        } else if (bestIdx >= 0) {
            anchorChanged    = (ord.anchorIdx != bestIdx) || !ord.hasAnchorPos ||
                               (Dist2D(ord.anchorPos, bb.anchors[bestIdx].pos) > 1500.0f);
            ord.anchorIdx    = bestIdx;
            ord.anchorPos    = bb.anchors[bestIdx].pos;
            ord.hasAnchorPos = true;
        } else if (bb.hasEscort || bb.hasObj) {
            // Smooth interim standoff fallback anchored to CURRENT objective (never stale Sector 0 or far-rear HQ!)
            const FVector obj = bb.hasObj    ? bb.objPos    : bb.escortPos;
            const FVector esc = bb.hasEscort ? bb.escortPos : bb.objPos;
            FVector fallback{};
            if (tankBattleMode) {
                // Place interim Tank Battle waypoints STRICTLY INSIDE the active blue/red sector strip across wide lanes!
                float frontX = bb.frontAxis[0], frontY = bb.frontAxis[1];
                if (frontX * frontX + frontY * frontY < 0.01f) {
                    const float fwRad = bb.hasWatchPos ? (bb.watchYawDeg * kDegRad) : ((team == 1) ? kPi : 0.0f);
                    frontX = std::cos(fwRad); frontY = std::sin(fwRad);
                }
                const float rightX = -frontY, rightY = frontX;
                const FVector stripC = bb.hasObjStripBounds ? bb.objStripCenter
                                                            : (bb.hasObjGridCenter ? bb.objGridCenter : obj);
                const float halfD = ClampF(bb.objSectorHalfCm, 15000.0f, 24000.0f);
                const float halfW = bb.hasObjStripBounds ? ClampF(bb.objStripHalfWidthCm, 22000.0f, 65000.0f) : 45000.0f;
                static constexpr float kTbFallbackLats[7] = { 0.0f, -14000.0f, 14000.0f, -26000.0f, 26000.0f, -37000.0f, 37000.0f };
                const float depthOff = -0.35f * halfD + static_cast<float>(fallbackSlotIdx % 2) * (0.28f * halfD);
                const float latOff   = ClampF(kTbFallbackLats[fallbackSlotIdx % 7], -(halfW - 8000.0f), (halfW - 8000.0f));
                fallbackSlotIdx++;
                fallback = { stripC.X + frontX * depthOff + rightX * latOff,
                             stripC.Y + frontY * depthOff + rightY * latOff,
                             obj.Z };
            } else {
                float ux = 0.0f, uy = 0.0f;
                if (bb.hasWatchPos) {
                    const float rearRad = WrapDeg(bb.watchYawDeg + 180.0f) * kDegRad;
                    ux = std::cos(rearRad);
                    uy = std::sin(rearRad);
                } else {
                    const float d = std::max(100.0f, std::hypot(esc.X - obj.X, esc.Y - obj.Y));
                    ux = (esc.X - obj.X) / d;
                    uy = (esc.Y - obj.Y) / d;
                }
                const float standoff = bb.isDefendingTeam ? 5500.0f : 9500.0f;
                const float latOff   = static_cast<float>((fallbackSlotIdx % 3) - 1) * 2800.0f;
                fallbackSlotIdx++;
                fallback = { obj.X + ux * standoff - uy * latOff,
                             obj.Y + uy * standoff + ux * latOff,
                             obj.Z };
            }
            const bool staleAnchor = !ord.hasAnchorPos ||
                                     (bb.hasObj && Dist2D(ord.anchorPos, bb.objPos) > (tankBattleMode ? 52000.0f : 18000.0f)) ||
                                     (ord.anchorIdx < 0 && Dist2D(ord.anchorPos, fallback) > 3500.0f);
            if (staleAnchor) {
                ord.anchorIdx    = -1;
                ord.anchorPos    = fallback;
                ord.hasAnchorPos = true;
                anchorChanged    = true;
            }
        }

        if (anchorChanged || ord.role != rec.order.role || ord.fallbackTransit != rec.order.fallbackTransit || ord.orderRevision == 0) {
            ord.orderRevision++;
        }
        rec.order = ord;
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Pure Offline-Testable Director Helpers (Req 1)
// ---------------------------------------------------------------------------
ArmorCapCounts ComputeArmorCapCounts(const std::vector<CachedTank>& liveTanks) {
    ArmorCapCounts c{};
    for (const auto& lt : liveTanks) {
        if (!lt.alive || (lt.team != 1 && lt.team != 2)) continue;
        if (lt.isSpg) {
            c.spgTeam[lt.team]++;
            c.spgGlobal++;
        } else {
            c.regularTeam[lt.team]++;
            c.regularGlobal++;
        }
    }
    return c;
}

bool CanTeamActivateSpg(bool spgEnabled, int activeTeamSpgs) {
    return spgEnabled && (activeTeamSpgs < 1);
}

float ComputeIdealSpgStandoffCm(float minRangeCm, float maxRangeCm, bool isDefending) {
    // Round 3: Keep attacking SPGs deep in the friendly rear (78..88% of maxRange, ~460..530m for 600m SPGs;
    // ~180..210m for short-range AVRE) so they bombard safely instead of pushing into enemy heavy tanks!
    const float lo       = std::max(5000.0f, minRangeCm);
    const float hi       = std::max(lo + 2000.0f, maxRangeCm);
    const float safeHi   = std::max(lo + 1500.0f, hi * 0.90f);
    const float atkFloor = std::min(34000.0f, hi * 0.72f);
    const float safeLo   = std::min(safeHi, std::max(lo + 8000.0f, isDefending ? (lo + 4500.0f) : atkFloor));
    const float desired  = isDefending ? (hi * 0.76f) : (hi * 0.83f);
    return ClampF(desired, safeLo, safeHi);
}

float ComputeSpgRearYawRad(const FVector& objPos, bool hasOwnHQ, const FVector& ownHQPos,
                           bool hasWatchPos, float watchYawDeg, uint8_t team) {
    if (hasOwnHQ && Dist2D(ownHQPos, objPos) > 1000.0f) {
        return std::atan2(ownHQPos.Y - objPos.Y, ownHQPos.X - objPos.X);
    }
    if (hasWatchPos) {
        return WrapDeg(watchYawDeg + 180.0f) * kDegRad;
    }
    return (team == 1) ? 0.0f : kPi;
}

bool IsSpgCandidateSafeFromEnemyTanks(const FVector& candPos, uint8_t team,
                                      const std::vector<CachedTank>& liveTanks,
                                      float minEnemyTankDistCm) {
    if (team != 1 && team != 2) return true;
    const uint8_t oppTeam = (team == 1) ? 2 : 1;
    const float minSq = minEnemyTankDistCm * minEnemyTankDistCm;
    for (const auto& lt : liveTanks) {
        if (lt.team != oppTeam || !lt.alive || lt.isSpg) continue;
        const float dx = candPos.X - lt.pos.X;
        const float dy = candPos.Y - lt.pos.Y;
        if (dx * dx + dy * dy < minSq) return false;
    }
    return true;
}

float ComputeNoseFirstAnchorBias(const FVector& tankPos, const FVector& anchorPos, float watchYawDeg) {
    const float dx = anchorPos.X - tankPos.X;
    const float dy = anchorPos.Y - tankPos.Y;
    const float d  = std::hypot(dx, dy);
    if (d <= 1500.0f) return 0.0f;
    const float ax = dx / d;
    const float ay = dy / d;
    const float wrad = watchYawDeg * kDegRad;
    const float alignDot = ax * std::cos(wrad) + ay * std::sin(wrad);
    return (alignDot >= 0.0f) ? (alignDot * 2200.0f) : (alignDot * 1800.0f);
}

// ---------------------------------------------------------------------------
// Pure Tank Battle Mode Helpers (100% Offline-Testable)
// ---------------------------------------------------------------------------
bool IsTankInActiveCombat(const TankDirectorFeedback& fb,
                          const std::vector<CachedTank>& liveTanks,
                          bool tankBattleMode) {
    if (fb.tookHitRecently) return true;
    if (fb.sinceLastShotSec < 18.0f) return true;
    if (fb.crewState == 2u || fb.crewState == 3u) return true; // Engaging / Evading
    if (fb.hasEnemyArmorLos) return true;
    if (fb.engagedEnemyTank != nullptr) {
        for (const auto& lt : liveTanks) {
            if (lt.actor == fb.engagedEnemyTank && lt.alive) {
                return true;
            }
        }
    }
    if (tankBattleMode && (fb.team == 1u || fb.team == 2u)) {
        const uint8_t oppTeam = (fb.team == 1u) ? 2u : 1u;
        const float proxCm = fb.hasEnemyInArc ? 48000.0f : 35000.0f;
        const float proxSq = proxCm * proxCm;
        for (const auto& lt : liveTanks) {
            if (lt.team != oppTeam || !lt.alive) continue;
            const float dx = fb.pos.X - lt.pos.X;
            const float dy = fb.pos.Y - lt.pos.Y;
            if (dx * dx + dy * dy <= proxSq) return true;
        }
    }
    return false;
}

void ComputeTankBattlePlans(const TankBattleInputs& in, TankBattleTeamPlan outPlans[3]) {
    const int fallbackBase = std::clamp(in.baseTanksPerTeam, 1, 999);
    const int baseTeam[3]  = {
        0,
        (in.baseTanksTeam[1] > 0) ? std::clamp(in.baseTanksTeam[1], 1, 999) : fallbackBase,
        (in.baseTanksTeam[2] > 0) ? std::clamp(in.baseTanksTeam[2], 1, 999) : fallbackBase,
    };
    const int maxCap = (in.maxTanksPerTeam > 0) ? std::clamp(in.maxTanksPerTeam, 1, 999) : 999;
    auto clampCap = [&](int v) -> int { return std::clamp(v, 1, maxCap); };
    outPlans[0] = TankBattleTeamPlan{};

    const float sectorDiff = static_cast<float>(in.sectorsOwned[1] - in.sectorsOwned[2]);
    const float killDiff   = static_cast<float>(in.recentTankKills[1] - in.recentTankKills[2]);
    // Normalize livePower relative to each team's configured base count so intentional asymmetric
    // setups (e.g., Team1=8 vs Team2=3) don't falsely treat the larger team as dominating at 0:0!
    const float normScale = static_cast<float>(std::max(1, (baseTeam[1] + baseTeam[2]) / 2));
    const float normPwr1  = static_cast<float>(in.livePower[1]) * (normScale / static_cast<float>(baseTeam[1]));
    const float normPwr2  = static_cast<float>(in.livePower[2]) * (normScale / static_cast<float>(baseTeam[2]));
    const float powerDiff = (baseTeam[1] == baseTeam[2])
        ? static_cast<float>(in.livePower[1] - in.livePower[2])
        : (normPwr1 - normPwr2);

    for (uint8_t team = 1; team <= 2; ++team) {
        const int baseCap    = baseTeam[team];
        const int step1      = std::max(1, (baseCap * 15 + 50) / 100);
        const int step2      = std::max(2, (baseCap * 30 + 50) / 100);
        const int step3      = std::max(3, (baseCap * 45 + 50) / 100);
        const int domDrop    = std::max(1, (baseCap * 15 + 50) / 100);
        const float sgn      = (team == 1) ? 1.0f : -1.0f;
        const uint8_t opp    = (team == 1) ? 2 : 1;
        const float secTerm  = ClampF(sgn * sectorDiff * 0.30f, -0.60f, 0.60f);
        const float killTerm = ClampF(sgn * killDiff   * 0.10f, -0.35f, 0.35f);
        const float pwrTerm  = ClampF(sgn * powerDiff  * 0.04f, -0.25f, 0.25f);
        float capTerm = 0.0f;
        if (in.enemyCapProg[team] >= 0.35f) capTerm -= 0.15f;
        if (in.enemyCapProg[opp]  >= 0.35f) capTerm += 0.10f;
        const float dom = ClampF(secTerm + killTerm + pwrTerm + capTerm, -1.0f, 1.0f);

        TankBattleTeamPlan pl{};
        pl.dominance = dom;
        if (dom < -0.75f) {
            // Desperate underdog -> Heavy Tank Armored Counteroffensive Surge!
            pl.targetTanks = clampCap(baseCap + step3);
            pl.lightPct    = 0;
            pl.medPct      = 10;
            pl.heavyPct    = 90;
            pl.respawnSec  = 5.0f;
            pl.surge       = true;
        } else if (dom < -0.45f) {
            // Heavily pressured -> +2..30% tanks, 80% Heavy armor
            pl.targetTanks = clampCap(baseCap + step2);
            pl.lightPct    = 0;
            pl.medPct      = 20;
            pl.heavyPct    = 80;
            pl.respawnSec  = 8.0f;
            pl.surge       = false;
        } else if (dom < -0.20f) {
            // Mildly behind -> +1..15% tank, 60% Heavy armor
            pl.targetTanks = clampCap(baseCap + step1);
            pl.lightPct    = 5;
            pl.medPct      = 35;
            pl.heavyPct    = 60;
            pl.respawnSec  = 12.0f;
            pl.surge       = false;
        } else if (dom <= 0.20f) {
            // Balanced armored battle -> mixed Light/Medium/Heavy division
            pl.targetTanks = clampCap(baseCap);
            pl.lightPct    = 20;
            pl.medPct      = 45;
            pl.heavyPct    = 35;
            pl.respawnSec  = 18.0f;
            pl.surge       = false;
        } else if (dom <= 0.50f) {
            // Mildly dominating -> shift toward Light/Medium so underdog can fight back
            pl.targetTanks = clampCap(baseCap);
            pl.lightPct    = 30;
            pl.medPct      = 50;
            pl.heavyPct    = 20;
            pl.respawnSec  = 24.0f;
            pl.surge       = false;
        } else {
            // Strongly dominating -> reduce count & heavy ratio, longer respawn
            pl.targetTanks = clampCap(std::max(1, baseCap - domDrop));
            pl.lightPct    = 40;
            pl.medPct      = 45;
            pl.heavyPct    = 15;
            pl.respawnSec  = 32.0f;
            pl.surge       = false;
        }
        outPlans[team] = pl;
    }
}

bool IsPointInSectorCaptureZone(const FVector& pos, bool hasGridCenter, const FVector& gridCenter,
                                const FVector& strongpointPos, float halfExtentCm) {
    const float h = ClampF(halfExtentCm, 12000.0f, 30000.0f);
    if (hasGridCenter && (gridCenter.X != 0.0f || gridCenter.Y != 0.0f)) {
        if (std::fabs(pos.X - gridCenter.X) <= h && std::fabs(pos.Y - gridCenter.Y) <= h) {
            return true;
        }
    }
    return Dist2D(pos, strongpointPos) <= h;
}

bool IsPointInOrientedSectorStrip(const FVector& pos, const FVector& stripCenter,
                                  float frontX, float frontY, float halfDepthCm, float halfWidthCm) {
    const float fLen = std::hypot(frontX, frontY);
    const float fx   = (fLen > 0.01f) ? (frontX / fLen) : 1.0f;
    const float fy   = (fLen > 0.01f) ? (frontY / fLen) : 0.0f;
    const float rx   = -fy;
    const float ry   =  fx;
    const float dx   = pos.X - stripCenter.X;
    const float dy   = pos.Y - stripCenter.Y;
    const float depth = dx * fx + dy * fy;
    const float lat   = dx * rx + dy * ry;
    const float hd = ClampF(halfDepthCm, 12000.0f, 30000.0f);
    const float hw = ClampF(halfWidthCm, hd, 72000.0f);
    return (std::fabs(depth) <= hd) && (std::fabs(lat) <= hw);
}

int ComputeTankBattleCaptureWeight(const FVector& pos, const FVector& fourGridCenter,
                                   const FVector& stripCenter, float frontX, float frontY,
                                   float halfDepthCm, float stripHalfWidthCm) {
    const float fLen = std::hypot(frontX, frontY);
    const float fx   = (fLen > 0.01f) ? (frontX / fLen) : 1.0f;
    const float fy   = (fLen > 0.01f) ? (frontY / fLen) : 0.0f;
    const float rx   = -fy;
    const float ry   =  fx;
    const float hd   = ClampF(halfDepthCm, 12000.0f, 30000.0f);
    const float hw   = ClampF(stripHalfWidthCm, hd, 72000.0f);

    // 1. Inside the black-circle sector's 4-grid block (2x2 grid squares = 400m x 400m):
    //    boosted strongpoint weight (3x, matching vanilla HLL black-circle strongpoint dominance!)
    const float fgDx = pos.X - fourGridCenter.X;
    const float fgDy = pos.Y - fourGridCenter.Y;
    const float fgDepth = fgDx * fx + fgDy * fy;
    const float fgCross = fgDx * rx + fgDy * ry;
    if (std::fabs(fgDepth) <= hd && std::fabs(fgCross) <= hd) {
        return kTankBattleFourGridWeight;
    }

    // 2. Inside the 2-column / 2-row active sector strip outside the 4-grid block:
    //    still pulls capture at 1x base weight (less than inside the 4-grid block!)
    const float stDx = pos.X - stripCenter.X;
    const float stDy = pos.Y - stripCenter.Y;
    const float stDepth = stDx * fx + stDy * fy;
    const float stCross = stDx * rx + stDy * ry;
    if (std::fabs(stDepth) <= hd && std::fabs(stCross) <= hw) {
        return kTankBattleStripWeight;
    }
    return 0;
}

float ComputeTankBattleAnchorBonus(TankWeightClass weightClass, float flankAngleDeg, bool inSectorZone,
                                   bool inFourGrid) {
    const float absAng = std::fabs(flankAngleDeg);
    float bonus = inSectorZone ? 4200.0f : -1500.0f;
    if (inFourGrid) {
        if (weightClass == TankWeightClass::Heavy)       bonus += 3800.0f;
        else if (weightClass == TankWeightClass::Medium) bonus += 2400.0f;
        else                                             bonus += 1000.0f;
    }
    if (weightClass == TankWeightClass::Heavy) {
        // Heavy tanks spearhead into the 4-grid strongpoint block for 3x capture weight!
        if (absAng <= 45.0f) bonus += 3200.0f;
        else if (absAng <= 80.0f) bonus += 1200.0f;
    } else if (weightClass == TankWeightClass::ReconLight) {
        // Light / Recon tanks swing wide across the 2-col/2-row strip to flank enemy heavies' side/rear armor!
        if (absAng >= 70.0f) bonus += 3400.0f;
        else if (absAng >= 40.0f) bonus += 1400.0f;
    } else {
        // Medium tanks form crossfire wings across inner flanks & 4-grid approaches
        if (absAng >= 28.0f && absAng <= 88.0f) bonus += 2600.0f;
        else if (absAng < 28.0f) bonus += 1200.0f;
    }
    return bonus;
}

// ---------------------------------------------------------------------------
// Public Director API
// ---------------------------------------------------------------------------
void DirectorInit() {
    DirectorReset();
}

void DirectorReset() {
    for (int i = 0; i < 3; ++i) {
        g_bb[i]    = ArmorBlackboard{};
        g_bb[i].team = static_cast<uint8_t>(i);
        g_cache[i]    = TeamAnchorCache{};
        g_spgCache[i] = TeamSpgAnchorCache{};
        g_balanceCooldownUntil[i]  = 0.0f;
        g_tankAdvSince[i]          = -1.0f;
        g_pendingHunterTarget[i]   = nullptr;
        g_pendingHunterUntil[i]    = 0.0f;
        g_balanceVerifyPending[i]  = false;
        g_balanceVerifyDeadline[i] = 0.0f;
        g_prevDefSector[i]         = 255;
        g_sectorJustFellUntil[i]   = 0.0f;
        g_lastTeamRearRedepAt[i]   = -999.0f;
        g_teamDefPos[i]            = FVector{};
        g_teamHasDefPos[i]         = false;
    }
    g_records.clear();
    g_redeployQueue.clear();
    g_nextBlackboardAt       = -1.0f;
    g_lastBlackboardAt       = -1.0f;
    g_nextBalanceAt          = -1.0f;
    g_anchorTeamTurn         = 0;
    g_prevTankIgnoreArmor    = false;
    g_prevArmorBalanceInit   = false;
    g_prevArmorBalance       = true;
    g_prevBalanceScoreThresh = 6.0f;
    g_redeploySeq            = 0;
    g_tbPlanSeq              = 0;
    g_nextTbPlanAt           = -1.0f;
    g_nextTbLogAt            = -1.0f;
    g_prevTankBattleMode     = false;
    for (int i = 0; i < 3; ++i) {
        g_tbLastTarget[i]   = 5;
        g_tbLastHeavyPct[i] = 35;
        g_tbTeamKillTimes[i].clear();
    }
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
    DirectorClearTankBattlePlanFile();
}

void DirectorClearAllTanks() {
    for (int i = 0; i < 3; ++i) {
        g_bb[i].activeFriendlyTanks = 0;
        g_bb[i].activeEnemyTanks    = 0;
        g_bb[i].activeFriendlySpgs  = 0;
        g_bb[i].activeEnemySpgs     = 0;
        g_bb[i].spgAnchor.invalidatedUntil = 0.0f;
        for (int a = 0; a < kMaxAnchorsPerSector; ++a) {
            g_bb[i].anchors[a].invalidatedUntil = 0.0f;
        }
        g_balanceCooldownUntil[i]  = 0.0f;
        g_tankAdvSince[i]          = -1.0f;
        g_pendingHunterTarget[i]   = nullptr;
        g_pendingHunterUntil[i]    = 0.0f;
        g_balanceVerifyPending[i]  = false;
        g_balanceVerifyDeadline[i] = 0.0f;
        g_lastTeamRearRedepAt[i]   = -999.0f;
    }
    g_records.clear();
    g_redeployQueue.clear();
    g_nextBlackboardAt = -1.0f;
    g_nextBalanceAt    = -1.0f;
    g_nextTbPlanAt     = -1.0f;
    for (int i = 0; i < 3; ++i) g_tbTeamKillTimes[i].clear();
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
    DirectorClearTankBattlePlanFile();
}

void DirectorSetModDir(const wchar_t* modDirW) {
    if (!modDirW || !modDirW[0]) return;
    std::swprintf(g_balancePath, MAX_PATH, L"%ls\\armor_balance.txt", modDirW);
    std::swprintf(g_redeployPath, MAX_PATH, L"%ls\\armor_redeploy.txt", modDirW);
    std::swprintf(g_tbPlanPath, MAX_PATH, L"%ls\\tank_battle_plan.txt", modDirW);
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
    DirectorClearTankBattlePlanFile();
}

void DirectorClearBalanceFile() {
    if (g_balancePath[0] != L'\0') DeleteFileW(g_balancePath);
}

void DirectorClearRedeployFile() {
    g_redeployQueue.clear();
    if (g_redeployPath[0] != L'\0') DeleteFileW(g_redeployPath);
}

void DirectorClearTankBattlePlanFile() {
    if (g_tbPlanPath[0] != L'\0') DeleteFileW(g_tbPlanPath);
}

void DirectorOnTanksDisabled() {
    DirectorClearRedeployFile();
    ClearBalanceRuntimeState(false);
}

void DirectorRegisterTank(void* tankActor, uint8_t team, float now) {
    if (!tankActor || (team != 1 && team != 2)) return;
    auto& rec = g_records[tankActor];
    rec.team = team;
    if (rec.spawnedAt < 0.0f) {
        rec.spawnedAt = now;
        const bool isSpg = IsTankSpg(tankActor);
        if (!isSpg) {
            if (g_balanceVerifyPending[team]) {
                g_balanceVerifyPending[team]  = false;
                g_balanceVerifyDeadline[team] = 0.0f;
            }
            if (g_prevArmorBalance && g_pendingHunterTarget[team] != nullptr && now <= g_pendingHunterUntil[team]) {
                rec.isHunter     = true;
                rec.hunterTarget = g_pendingHunterTarget[team];
                g_pendingHunterTarget[team] = nullptr;
                g_pendingHunterUntil[team]  = 0.0f;
                if (auto logFn = PlatformGetLogFn()) {
                    logFn("HLLTank hunter bound: team=%u counterHeavy=0x%p -> target=0x%p",
                          team, tankActor, rec.hunterTarget);
                }
            }
        }
    }
}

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
                  bool tankBattleMode,
                  int tankBattleBaseTanks,
                  int tankBattleMaxTanks,
                  int tankBattleBaseTanksTeam1,
                  int tankBattleBaseTanksTeam2) {
    // Prune destroyed tanks from director records (and credit team-level tank loss in Tank Battle Mode!)
    for (auto it = g_records.begin(); it != g_records.end(); ) {
        bool found = false;
        for (const auto& lt : liveTanks) {
            if (lt.actor == it->first) { found = true; break; }
        }
        if (!found) {
            if (tankBattleMode && !it->second.order.isSpgOrder &&
                (it->second.team == 1 || it->second.team == 2) &&
                (now - it->second.lastRedeployReqAt) > 6.0f &&
                it->second.spawnedAt > 0.0f && (now - it->second.spawnedAt) > 5.0f) {
                const uint8_t killerTeam = (it->second.team == 1) ? 2 : 1;
                g_tbTeamKillTimes[killerTeam].push_back(now);
            }
            it = g_records.erase(it);
        } else {
            ++it;
        }
    }

    if (tankBattleMode != g_prevTankBattleMode) {
        g_prevTankBattleMode = tankBattleMode;
        if (!tankBattleMode) {
            DirectorClearTankBattlePlanFile();
        } else {
            g_nextTbPlanAt = now;
            g_nextTbLogAt  = now;
        }
        for (int t = 1; t <= 2; ++t) g_cache[t].initialized = false;
    }

    if (!tanksEnabled && !spgEnabled) return;

    bool urgentOrder = false;
    auto logFn = PlatformGetLogFn();
    if (!g_prevArmorBalanceInit) {
        g_prevArmorBalanceInit   = true;
        g_prevArmorBalance       = enableArmorBalance;
        g_prevBalanceScoreThresh = balanceScoreThresh;
        if (!enableArmorBalance) {
            ClearBalanceRuntimeState(false);
        }
    } else {
        if (enableArmorBalance != g_prevArmorBalance) {
            g_prevArmorBalance = enableArmorBalance;
            if (!enableArmorBalance) {
                ClearBalanceRuntimeState(false);
                urgentOrder = true;
                if (logFn) {
                    logFn("HLLTank: ArmorBalance=0 -> disabled Armor Balance Director (cleared pending requests, timers & hunter orders).");
                }
            } else {
                for (int i = 0; i < 3; ++i) {
                    g_balanceCooldownUntil[i]  = 0.0f;
                    g_tankAdvSince[i]          = -1.0f;
                    g_pendingHunterTarget[i]   = nullptr;
                    g_pendingHunterUntil[i]    = 0.0f;
                    g_balanceVerifyPending[i]  = false;
                    g_balanceVerifyDeadline[i] = 0.0f;
                }
                g_nextBalanceAt = now;
                if (logFn) {
                    logFn("HLLTank: ArmorBalance=1 -> enabled Armor Balance Director (thresh=%.1f; cooldowns cleared, immediate evaluation).",
                          balanceScoreThresh);
                }
            }
        }
        if (std::fabs(balanceScoreThresh - g_prevBalanceScoreThresh) > 0.05f) {
            const float prevThresh = g_prevBalanceScoreThresh;
            g_prevBalanceScoreThresh = balanceScoreThresh;
            if (enableArmorBalance && balanceScoreThresh < prevThresh) {
                g_nextBalanceAt = now;
            }
            if (logFn) {
                logFn("HLLTank: BalanceScore updated: %.1f -> %.1f", prevThresh, balanceScoreThresh);
            }
        }
    }

    if (tankIgnoreArmor) {
        for (int i = 1; i <= 2; ++i) {
            g_pendingHunterTarget[i] = nullptr;
            g_pendingHunterUntil[i]  = 0.0f;
        }
    }
    if (tankIgnoreArmor != g_prevTankIgnoreArmor) {
        g_prevTankIgnoreArmor = tankIgnoreArmor;
        urgentOrder = true;
    }

    // 1. 2 Hz Blackboard & Tactical Role/Anchor Assignment
    if (!urgentOrder) {
        for (const auto& fb : feedbacks) {
            if (!fb.hasCrew) continue;
            auto it = g_records.find(fb.tankActor);
            if (it == g_records.end() || it->second.order.orderRevision == 0 ||
                fb.tookHitRecently || fb.stuckAtAnchor) {
                urgentOrder = true;
                break;
            }
        }
    }

    if (now >= g_nextBlackboardAt || urgentOrder) {
        const float bbDt = (g_lastBlackboardAt >= 0.0f) ? ClampF(now - g_lastBlackboardAt, 0.05f, 1.5f) : 0.50f;
        const bool isScheduled2Hz = (now >= g_nextBlackboardAt);
        if (isScheduled2Hz) {
            g_nextBlackboardAt = now + 0.50f;
            g_lastBlackboardAt = now;
        }

        for (uint8_t team = 1; team <= 2; ++team) {
            auto& bb = g_bb[team];
            bb.team = team;
            const uint8_t oppTeam = (team == 1) ? 2 : 1;

            const HLLAI::TeamBattleIntel intel = HLLAI::GetTeamBattleIntel(team);
            bb.isOffensive        = intel.valid && intel.isOffensive;
            bb.mainPushLane       = intel.valid ? intel.mainPushLane : 0;
            bb.defUrgent          = intel.valid && intel.defUrgent;
            bb.atkCharge          = intel.valid && intel.atkCharge;
            bb.defAlertLevel      = intel.valid ? intel.defAlertLevel : 0;
            bb.atkPlaybook        = intel.valid ? intel.atkPlaybook : 0;
            bb.defPlaybook        = intel.valid ? intel.defPlaybook : 0;
            bb.wantArmorSpearhead = intel.valid && intel.wantArmorSpearhead;
            bb.wantArmorDefense   = intel.valid && intel.wantArmorDefense;
            if (intel.valid) {
                if (intel.isOffensive) {
                    bb.isDefendingTeam = (intel.atkSector == 255 && intel.defSector != 255);
                } else {
                    bb.isDefendingTeam = intel.defUrgent && !intel.atkCharge;
                }
            } else {
                bb.isDefendingTeam = false;
            }

            float objArr[3] = {}, escArr[3] = {};
            uint8_t objSec = 255;
            bb.hasObj    = HLLAI::GetTeamObjectivePoint(team, objArr, &objSec);
            bb.hasEscort = HLLAI::GetTeamEscortPoint(team, escArr);
            if (bb.hasObj) {
                bb.objPos    = { objArr[0], objArr[1], objArr[2] };
                bb.objSector = objSec;
            } else if (intel.valid) {
                if (bb.isDefendingTeam && intel.defSector != 255) {
                    bb.objPos    = { intel.defPos[0], intel.defPos[1], intel.defPos[2] };
                    bb.objSector = intel.defSector;
                    bb.hasObj    = true;
                } else {
                    bb.objPos    = { intel.objPos[0], intel.objPos[1], intel.objPos[2] };
                    bb.objSector = intel.activeObjSector;
                    bb.hasObj    = true;
                }
            }
            if (bb.hasEscort) {
                bb.escortPos = { escArr[0], escArr[1], escArr[2] };
            }
            bb.hasOwnHQ = intel.valid && intel.hasOwnHQ;
            if (bb.hasOwnHQ) {
                bb.ownHQPos = { intel.ownHQPos[0], intel.ownHQPos[1], intel.ownHQPos[2] };
            }
            bb.hasObjGridCenter = intel.valid && intel.hasObjGridCenter;
            if (bb.hasObjGridCenter) {
                bb.objGridCenter = { intel.objGridCenter[0], intel.objGridCenter[1], bb.objPos.Z };
            }
            bb.objSectorHalfCm    = (intel.valid && intel.objSectorHalfCm >= 12000.0f) ? intel.objSectorHalfCm : 20000.0f;
            bb.hasObjStripBounds  = intel.valid && intel.hasObjStripBounds;
            if (intel.valid) {
                bb.frontAxis[0]        = intel.frontAxis[0];
                bb.frontAxis[1]        = intel.frontAxis[1];
                bb.objStripCenter      = { intel.objStripCenter[0], intel.objStripCenter[1], bb.objPos.Z };
                bb.objStripHalfWidthCm = (intel.objStripHalfWidthCm >= 15000.0f) ? intel.objStripHalfWidthCm : 56000.0f;
            } else {
                bb.frontAxis[0] = (team == 1) ? -1.0f : 1.0f;
                bb.frontAxis[1] = 0.0f;
                bb.objStripCenter = bb.objPos;
                bb.objStripHalfWidthCm = 56000.0f;
            }
            bb.sectorsOwned[0]    = intel.valid ? intel.sectorsOwned[0] : 0;
            bb.sectorsOwned[1]    = intel.valid ? intel.sectorsOwned[1] : 0;
            bb.sectorsOwned[2]    = intel.valid ? intel.sectorsOwned[2] : 0;
            bb.activeEnemyCapProg = intel.valid ? intel.activeEnemyCapProg : 0.0f;
            bb.activeMyCapProg    = intel.valid ? intel.activeMyCapProg : 0.0f;

            // Query enemy infantry clusters directly from HLLAI SpatialGrid (ZERO duplicate scans!)
            bb.enemyClusterCount = tankBattleMode ? 0 : HLLAI::GetInfantryClusters(oppTeam, bb.enemyClusters, kMaxEnemyClusters);

            // Count regular tanks & SPGs strictly separately (SPGs never count toward tank caps!)
            const ArmorCapCounts caps = ComputeArmorCapCounts(liveTanks);
            bb.activeFriendlyTanks = caps.regularTeam[team];
            bb.activeEnemyTanks    = caps.regularTeam[oppTeam];
            bb.activeFriendlySpgs  = caps.spgTeam[team];
            bb.activeEnemySpgs     = caps.spgTeam[oppTeam];

            UpdateTeamWatchAxis(team, intel, liveTanks, tankIgnoreArmor);
            if (isScheduled2Hz) {
                EvaluateTankRedeploys(team, intel, liveTanks, feedbacks, bbDt, now, tankBattleMode);
            }
        }

        AssignTeamOrders(1, liveTanks, feedbacks, tankRangeCm, tanksEnabled, spgEnabled, tankIgnoreArmor, tankBattleMode, now);
        AssignTeamOrders(2, liveTanks, feedbacks, tankRangeCm, tanksEnabled, spgEnabled, tankIgnoreArmor, tankBattleMode, now);
    }

    // 2. Async Incremental Hull-Down & SPG Anchor Cache (strictly <= 12..16 raycasts/frame; 0/frame once cached!)
    StepAnchorCacheIncremental(world, liveTanks, feedbacks, tanksEnabled, spgEnabled, tankBattleMode, now);

    // 3. Dedicated Tank Battle Director OR standard Infantry-Mode Armor Balance Director
    if (tanksEnabled) {
        if (tankBattleMode) {
            UpdateTankBattleDirector(liveTanks, feedbacks, tankBattleBaseTanks, tankBattleMaxTanks,
                                     tankBattleBaseTanksTeam1, tankBattleBaseTanksTeam2, now);
        } else {
            if (g_nextBalanceAt < 0.0f) g_nextBalanceAt = now + 20.0f;
            UpdateArmorBalance(liveTanks, enableArmorBalance, balanceScoreThresh, tankIgnoreArmor, now, outBalanceTriggers);
        }
    }
}

const ArmorBlackboard& DirectorGetBlackboard(uint8_t team) {
    return g_bb[(team == 1 || team == 2) ? team : 0];
}

ArmorOrder DirectorGetOrder(void* tankActor, uint8_t team, const FVector& fallbackPos) {
    auto it = g_records.find(tankActor);
    if (it != g_records.end() && it->second.order.orderRevision > 0) {
        return it->second.order;
    }
    ArmorOrder ord{};
    const auto& bb = DirectorGetBlackboard(team);
    ord.role              = ArmorRole::Support;
    ord.hasAnchorPos      = bb.hasEscort || bb.hasObj;
    ord.anchorPos         = bb.hasEscort ? bb.escortPos : (bb.hasObj ? bb.objPos : fallbackPos);
    ord.hasThreatPos      = bb.hasWatchPos || bb.hasObj;
    ord.priorityThreatPos = bb.hasWatchPos ? bb.watchPos : bb.objPos;
    ord.hasWatchPos       = bb.hasWatchPos;
    ord.watchPos          = bb.watchPos;
    ord.watchYawDeg       = bb.watchYawDeg;
    return ord;
}

void DirectorInvalidateAnchor(uint8_t team, int anchorIdx, float now, float durationSec) {
    if (team != 1 && team != 2) return;
    auto& bb = g_bb[team];
    if (anchorIdx < 0 || anchorIdx >= bb.anchorCount) return;
    bb.anchors[anchorIdx].invalidatedUntil = now + durationSec;
    g_cache[team].scanComplete = false;
}

void DirectorInvalidateSpgAnchor(uint8_t team, float now, float durationSec) {
    if (team != 1 && team != 2) return;
    g_bb[team].spgAnchor.valid            = false;
    g_bb[team].spgAnchor.invalidatedUntil = now + durationSec;
    g_spgCache[team].scanComplete         = false;
}

void DirectorRequestFlankRotation(void* tankActor, uint8_t team, int curAnchorIdx, float now) {
    auto it = g_records.find(tankActor);
    if (it == g_records.end()) return;
    if (curAnchorIdx >= 0) {
        it->second.avoidAnchorIdx   = curAnchorIdx;
        it->second.avoidAnchorUntil = now + 30.0f;
    }
    it->second.flankOrderUntil = now + 12.0f;
    g_nextBlackboardAt         = std::min(g_nextBlackboardAt, now);
    (void)team;
}

void DirectorReportTankKill(void* killerTank, float now) {
    auto it = g_records.find(killerTank);
    if (it != g_records.end()) it->second.tankKillTimes.push_back(now);
}

void DirectorReportInfantryKill(void* killerTank, float now) {
    auto it = g_records.find(killerTank);
    if (it != g_records.end()) it->second.infKillTimes.push_back(now);
}

float DirectorGetTankBalanceScore(void* tankActor) {
    auto it = g_records.find(tankActor);
    return (it != g_records.end()) ? it->second.lastBalanceScore : 0.0f;
}

bool DirectorIsTankHunter(void* tankActor, void** outHunterTarget) {
    auto it = g_records.find(tankActor);
    if (it == g_records.end() || !it->second.isHunter) return false;
    if (outHunterTarget) *outHunterTarget = it->second.hunterTarget;
    return true;
}

} // namespace HLLTank
