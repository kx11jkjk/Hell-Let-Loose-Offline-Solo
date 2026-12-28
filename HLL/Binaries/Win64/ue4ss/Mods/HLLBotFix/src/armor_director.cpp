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

ArmorBlackboard                              g_bb[3]{}; // index 1=Axis, 2=Allies
TeamAnchorCache                              g_cache[3]{};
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
            if (lt.team != oppTeam || !lt.alive) continue;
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
                           float bbDt, float now) {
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
    const int   tankSpawnDistM     = std::clamp(HLLAI::GetConfig().tankSpawnDistM, 150, 600);
    const float rearNoProgThreshCm = std::max(28000.0f, static_cast<float>(tankSpawnDistM + 80) * 100.0f);
    const float farRearThreshCm    = std::max(52000.0f, static_cast<float>(tankSpawnDistM + 160) * 100.0f);
    const float hqBackoffDistCm    = std::max(60000.0f, farRearThreshCm + 8000.0f);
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

        // Never redeploy while engaged with a live enemy tank <= 140m
        bool duelingClose = false;
        if (fb.hasEnemyArmorLos && fb.engagedEnemyTank != nullptr) {
            for (const auto& lt : liveTanks) {
                if (lt.actor == fb.engagedEnemyTank && lt.alive && Dist2D(fb.pos, lt.pos) <= 14000.0f) {
                    duelingClose = true;
                    break;
                }
            }
        }

        const float distToGoal   = Dist2D(fb.pos, goalPos);
        const float enemySideDot = (fb.pos.X - goalPos.X) * eax + (fb.pos.Y - goalPos.Y) * eay;

        // 1. Sector-fall / old-sector stranded ONLY when defending (goalPos == defPos, aligned with enemyApproachPos!)
        const bool sectorJustFell = canSectorDefRedep && (now < g_sectorJustFellUntil[team]) &&
                                    (distToGoal > 16000.0f) && (enemySideDot > 0.0f);
        const bool strandedFar    = canSectorDefRedep && (distToGoal > 26000.0f) && (enemySideDot > 8000.0f);

        // 2. Rear / HQ straggler (ANY team & ANY mode: Offensive Attack/Defend + Warfare)
        if (!duelingClose && distToGoal > rearNoProgThreshCm) {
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
        // Per-team HQ backoff: if a tank is beyond hqBackoffDistCm (HQ fallback) and team already tried rear redeploy <35s ago, let it drive!
        const bool hqBackoff = (distToGoal > hqBackoffDistCm) && ((now - g_lastTeamRearRedepAt[team]) < 35.0f);
        const bool rearStraggler = !hqBackoff && ((rec.rearNoProgressSec >= 32.0f) || (rec.farRearSec >= 45.0f));

        // 3. Repeatedly wedged / hop-failed while still trying to reach the fight
        const bool wedgedRedeploy = (fb.requestRedeploy || fb.consecHops >= 2) && (distToGoal > 12000.0f);

        const bool trigger = !duelingClose && (sectorJustFell || strandedFar || rearStraggler || wedgedRedeploy);
        if (!trigger) {
            rec.strandedSec      = 0.0f;
            rec.fallbackStallSec = 0.0f;
            rec.hasFallbackRef   = false;
            rec.fallbackTransit  = false;
            rec.hasFallbackGoal  = false;
            continue;
        }

        const bool onCooldown = (now - rec.lastRedeployReqAt) < 25.0f;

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
            if (!onCooldown && rec.fallbackStallSec > 10.0f) {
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

void SeedAnchorCandidates(uint8_t team, const std::vector<CachedTank>& liveTanks) {
    auto& bb = g_bb[team];
    auto& tc = g_cache[team];
    tc = TeamAnchorCache{};
    tc.initialized      = true;
    tc.isDefending      = bb.isDefendingTeam;
    tc.seededSpearhead  = bb.wantArmorSpearhead;
    tc.seededDefense    = bb.wantArmorDefense;
    tc.sectorIdx        = bb.objSector;
    tc.seedObjPos       = bb.objPos;
    tc.objGroundSnapped = false;
    bb.anchorCount      = 0;
    for (int i = 0; i < kMaxAnchorsPerSector; ++i) bb.anchors[i] = TacticalAnchor{};

    // Rear-axis points from strongpoint BACK toward own side (exact opposite of watchYawDeg!)
    float baseYaw = 0.0f;
    if (bb.hasWatchPos) {
        baseYaw = WrapDeg(bb.watchYawDeg + 180.0f) * kDegRad;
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

    const float refZ = bb.hasEscort ? bb.escortPos.Z : bb.objPos.Z;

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

void OrderStageBForFlankDiversity(std::vector<ScreenedAnchorCand>& cands) {
    if (cands.size() <= 3) return;
    std::sort(cands.begin(), cands.end(), [](const ScreenedAnchorCand& a, const ScreenedAnchorCand& b) {
        return a.roughScore > b.roughScore;
    });
    std::vector<ScreenedAnchorCand> ordered;
    ordered.reserve(std::min<size_t>(14, cands.size()));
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

    // Ensure first 3 verified anchors naturally cover center/rear ridge + left flank + right flank!
    pickFirst([](const ScreenedAnchorCand& c) { return std::fabs(c.flankAngleDeg) <= 20.0f; });
    pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg < -20.0f; });
    pickFirst([](const ScreenedAnchorCand& c) { return c.flankAngleDeg >  20.0f; });

    for (size_t i = 0; i < cands.size() && ordered.size() < 14; ++i) {
        if (!used[i]) ordered.push_back(cands[i]);
    }
    cands.swap(ordered);
}

// Strict <= 12 raycasts/frame incremental anchor builder across both teams.
// Stops completely (0 raycasts/frame!) once >= wantAnchors (3..5) are cached for the sector!
void StepAnchorCacheIncremental(void* world, const std::vector<CachedTank>& liveTanks, float now) {
    if (!world) return;
    int raysLeft = 12;
    g_anchorTeamTurn = 1 - g_anchorTeamTurn;

    for (int t = 0; t < 2 && raysLeft > 0; ++t) {
        const uint8_t team = static_cast<uint8_t>(((t + g_anchorTeamTurn) & 1) + 1);
        auto& bb = g_bb[team];
        auto& tc = g_cache[team];
        if (!bb.hasObj) continue;

        // Re-seed if sector flipped, attack/defend mode flipped, playbook armor posture changed, or objective moved >40m
        const bool needReseed = !tc.initialized ||
                                (tc.isDefending != bb.isDefendingTeam) ||
                                (tc.seededSpearhead != bb.wantArmorSpearhead) ||
                                (tc.seededDefense != bb.wantArmorDefense) ||
                                (bb.objSector != 255 && tc.sectorIdx != bb.objSector) ||
                                (Dist2D(bb.objPos, tc.seedObjPos) > 4000.0f);
        if (needReseed) {
            SeedAnchorCandidates(team, liveTanks);
        }

        const int validCnt    = CountValidAnchors(bb, now);
        const int wantAnchors = std::min(kMaxAnchorsPerSector, std::max(3, bb.activeFriendlyTanks + 1));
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
                const float idealStandoff = bb.isDefendingTeam
                    ? (defAnchor ? 6600.0f : 6000.0f)
                    : (spearhead ? 6400.0f : (infReached ? 7000.0f : 13200.0f));
                const float rScore  = (roughLos ? 5500.0f : 0.0f) +
                                      ClampF(ridge * 1.15f, -1000.0f, 2400.0f) +
                                      (gh.ImpactNormal.Z - 0.85f) * 10000.0f -
                                      std::fabs(dObj - idealStandoff) * 0.14f +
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
                OrderStageBForFlankDiversity(tc.stageBCands);
                tc.stage         = 1;
                tc.stageBIdx     = 0;
                tc.stageBSubstep = 0;
            }
        }

        // Stage B: Deep verify top candidates (2 micro-steps, strictly <= 10 rays each!)
        if (tc.stage == 1) {
            while (tc.stageBIdx < tc.stageBCands.size() && bb.anchorCount < kMaxAnchorsPerSector) {
                if (CountValidAnchors(bb, now) >= wantAnchors) {
                    tc.scanComplete = true;
                    break;
                }
                const auto& sc = tc.stageBCands[tc.stageBIdx];

                // Enforce >= 30m separation from existing accepted anchors (0 rays)
                bool tooClose = false;
                for (int k = 0; k < bb.anchorCount; ++k) {
                    if (bb.anchors[k].valid && Dist2D(bb.anchors[k].pos, { sc.cx, sc.cy, sc.groundZ }) < 3000.0f) {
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

                    // Zero-ray NavMesh connectivity check: prefer anchors reachable from friendly infantry/approach,
                    // penalize isolated cliff mesas disconnected from built NavMesh (allowVaultLinks=false for tanks!).
                    float reachBonus = 0.0f;
                    HLLNav::Vec3 ancNav{}, refNav{};
                    const FVector reachRef = bb.hasEscort ? bb.escortPos : bb.objPos;
                    if (Dist2D({ sc.cx, sc.cy, sc.groundZ }, reachRef) <= 25000.0f &&
                        HLLNav::ProjectToNavMesh({ sc.cx, sc.cy, sc.groundZ }, 900.0f, 800.0f, ancNav) &&
                        HLLNav::ProjectToNavMesh({ reachRef.X, reachRef.Y, reachRef.Z }, 1000.0f, 1000.0f, refNav)) {
                        reachBonus = HLLNav::HasConnectedPath(refNav, ancNav, false) ? 1200.0f : -3500.0f;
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
        if (!lt.alive || !IsValidUObject(lt.actor)) return false;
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

void AssignTeamOrders(uint8_t team,
                      const std::vector<CachedTank>& liveTanks,
                      const std::vector<TankDirectorFeedback>& feedbacks,
                      float tankRangeCm, bool tankIgnoreArmor, float now) {
    auto& bb = g_bb[team];
    const uint8_t oppTeam = (team == 1) ? 2 : 1;

    // Invalidate stale previous-sector anchor claims immediately on sector advance so tanks never stay parked at HQ!
    if (bb.objSector != 255) {
        for (const auto& fb : feedbacks) {
            if (fb.team != team || !fb.hasCrew) continue;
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

    // Track exclusive anchor claims for this team (prevents friendly tanks stacking!)
    void* claimedBy[kMaxAnchorsPerSector] = {};

    // First pass: preserve valid non-flanking claims to avoid churn
    for (const auto& fb : feedbacks) {
        if (fb.team != team || !fb.hasCrew) continue;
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
            }
        }
    }

    // Second pass: assign role + best exclusive anchor + cluster/threat for each friendly tank
    int fallbackSlotIdx = 0;
    for (const auto& fb : feedbacks) {
        if (fb.team != team || !fb.hasCrew) continue;
        auto& rec = g_records[fb.tankActor];
        rec.team = team;

        // Clear hunter flag if target died OR if TankIgnoreArmor mode is active
        if (rec.isHunter && (tankIgnoreArmor || !IsValidUObject(rec.hunterTarget) || !IsTankAlive(rec.hunterTarget))) {
            rec.isHunter     = false;
            rec.hunterTarget = nullptr;
            if (auto logFn = PlatformGetLogFn()) {
                logFn("HLLTank hunter %s -> Support (team=%u)",
                      tankIgnoreArmor ? "cleared(TankIgnoreArmor)" : "completed mission", team);
            }
        }

        // Find nearest / hunter enemy tank within TankRange (completely skipped when tankIgnoreArmor == true)
        void*   prioEnemy = nullptr;
        FVector prioPos{};
        if (!tankIgnoreArmor) {
            float bestEDist = tankRangeCm;
            for (const auto& lt : liveTanks) {
                if (lt.team != oppTeam || !lt.alive) continue;
                const float d = Dist2D(fb.pos, lt.pos);
                if (rec.isHunter && lt.actor == rec.hunterTarget) {
                    prioEnemy = lt.actor;
                    prioPos   = lt.pos;
                    break;
                }
                if (d >= 3000.0f && d <= bestEDist) {
                    bestEDist = d;
                    prioEnemy = lt.actor;
                    prioPos   = lt.pos;
                }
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

        // Determine tactical role
        ArmorRole newRole = ArmorRole::Support;
        if (rec.fallbackTransit) {
            newRole = ArmorRole::Support;
        } else if (now < rec.evadeOrderUntil) {
            newRole = ArmorRole::Evade;
        } else if (!tankIgnoreArmor && (fb.hasEnemyArmorLos || prioEnemy != nullptr || rec.isHunter)) {
            newRole = ArmorRole::Duel;
        } else if (wantFlank || now < rec.flankOrderUntil) {
            newRole = ArmorRole::Flank;
        }

        // Select exclusive tactical anchor matched to gun depression & flank diversity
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
                // Strongly prefer opposite flank when rotating!
                if ((curAnchorFlank >= 0.0f && anc.flankAngleDeg < -15.0f) ||
                    (curAnchorFlank <  0.0f && anc.flankAngleDeg >  15.0f)) {
                    sc += 4500.0f;
                }
            } else if (newRole == ArmorRole::Duel && prioEnemy != nullptr) {
                const float dToEnemy = Dist2D(anc.pos, prioPos);
                if (dToEnemy <= tankRangeCm && dToEnemy >= 4500.0f) sc += 3000.0f;
                else sc -= 3000.0f;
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
        }

        // Pre-select best enemy InfantryCluster from Blackboard for Support role
        int bestCluster = -1;
        if (bb.enemyClusterCount > 0) {
            const FVector refPt = (bestIdx >= 0) ? bb.anchors[bestIdx].pos : fb.pos;
            float bestCScore = -1e30f;
            for (int c = 0; c < bb.enemyClusterCount; ++c) {
                const auto& cl = bb.enemyClusters[c];
                const float d  = Dist2D(refPt, { cl.x, cl.y, cl.z });
                if (d < 800.0f || d > 24000.0f) continue;
                const float cs = static_cast<float>(cl.count) * 3500.0f - d;
                if (cs > bestCScore) { bestCScore = cs; bestCluster = c; }
            }
        }

        // Build final ArmorOrder
        ArmorOrder ord = rec.order;
        ord.role              = newRole;
        ord.isHunter          = rec.isHunter;
        ord.hunterTarget      = rec.hunterTarget;
        ord.priorityEnemyTank = prioEnemy;
        ord.priorityThreatPos = prioEnemy ? prioPos : (bb.hasWatchPos ? bb.watchPos : (bb.hasObj ? bb.objPos : bb.escortPos));
        ord.hasThreatPos      = (prioEnemy != nullptr) || bb.hasWatchPos || bb.hasObj || bb.hasEscort;
        ord.fallbackTransit   = rec.fallbackTransit;
        ord.preferredCluster  = bestCluster;

        // Populate watchPos/watchYawDeg (enemy approach axis or active priority enemy tank — NEVER own rear!)
        if (prioEnemy != nullptr) {
            ord.watchPos    = prioPos;
            ord.watchYawDeg = std::atan2(prioPos.Y - fb.pos.Y, prioPos.X - fb.pos.X) * kRadDeg;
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
            const FVector fallback{ obj.X + ux * standoff - uy * latOff,
                                    obj.Y + uy * standoff + ux * latOff,
                                    obj.Z };
            const bool staleAnchor = !ord.hasAnchorPos ||
                                     (bb.hasObj && Dist2D(ord.anchorPos, bb.objPos) > 18000.0f) ||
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
// Public Director API
// ---------------------------------------------------------------------------
void DirectorInit() {
    DirectorReset();
}

void DirectorReset() {
    for (int i = 0; i < 3; ++i) {
        g_bb[i]    = ArmorBlackboard{};
        g_bb[i].team = static_cast<uint8_t>(i);
        g_cache[i] = TeamAnchorCache{};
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
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
}

void DirectorClearAllTanks() {
    for (int i = 0; i < 3; ++i) {
        g_bb[i].activeFriendlyTanks = 0;
        g_bb[i].activeEnemyTanks    = 0;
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
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
}

void DirectorSetModDir(const wchar_t* modDirW) {
    if (!modDirW || !modDirW[0]) return;
    std::swprintf(g_balancePath, MAX_PATH, L"%ls\\armor_balance.txt", modDirW);
    std::swprintf(g_redeployPath, MAX_PATH, L"%ls\\armor_redeploy.txt", modDirW);
    DirectorClearBalanceFile();
    DirectorClearRedeployFile();
}

void DirectorClearBalanceFile() {
    if (g_balancePath[0] != L'\0') DeleteFileW(g_balancePath);
}

void DirectorClearRedeployFile() {
    g_redeployQueue.clear();
    if (g_redeployPath[0] != L'\0') DeleteFileW(g_redeployPath);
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

void DirectorTick(void* world,
                  const std::vector<CachedTank>& liveTanks,
                  const std::vector<TankDirectorFeedback>& feedbacks,
                  float tankRangeCm,
                  bool enableArmorBalance,
                  float balanceScoreThresh,
                  bool tanksEnabled,
                  bool tankIgnoreArmor,
                  float now,
                  int64_t& outBalanceTriggers) {
    // Prune destroyed tanks from director records
    for (auto it = g_records.begin(); it != g_records.end(); ) {
        bool found = false;
        for (const auto& lt : liveTanks) {
            if (lt.actor == it->first) { found = true; break; }
        }
        if (!found) it = g_records.erase(it);
        else ++it;
    }

    if (!tanksEnabled) return;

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

            // Query enemy infantry clusters directly from HLLAI SpatialGrid (ZERO duplicate scans!)
            bb.enemyClusterCount = HLLAI::GetInfantryClusters(oppTeam, bb.enemyClusters, kMaxEnemyClusters);

            int fCnt = 0, eCnt = 0;
            for (const auto& lt : liveTanks) {
                if (!lt.alive) continue;
                if (lt.team == team) fCnt++;
                else if (lt.team == oppTeam) eCnt++;
            }
            bb.activeFriendlyTanks = fCnt;
            bb.activeEnemyTanks    = eCnt;

            UpdateTeamWatchAxis(team, intel, liveTanks, tankIgnoreArmor);
            if (isScheduled2Hz) {
                EvaluateTankRedeploys(team, intel, liveTanks, feedbacks, bbDt, now);
            }
        }

        AssignTeamOrders(1, liveTanks, feedbacks, tankRangeCm, tankIgnoreArmor, now);
        AssignTeamOrders(2, liveTanks, feedbacks, tankRangeCm, tankIgnoreArmor, now);
    }

    // 2. Async Incremental Hull-Down Anchor Cache (strictly <= 12 raycasts/frame; 0/frame once >=3 cached!)
    StepAnchorCacheIncremental(world, liveTanks, now);

    // 3. Bidirectional Armor Balance Director (10s interval)
    if (g_nextBalanceAt < 0.0f) g_nextBalanceAt = now + 20.0f;
    UpdateArmorBalance(liveTanks, enableArmorBalance, balanceScoreThresh, tankIgnoreArmor, now, outBalanceTriggers);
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
