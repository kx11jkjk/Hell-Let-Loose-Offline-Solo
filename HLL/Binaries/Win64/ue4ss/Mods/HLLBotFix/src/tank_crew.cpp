// =============================================================================
// HLLTank Crew Implementation — 4-State Commander, 20Hz Driver & FCS Gunner
// =============================================================================

#include "tank_crew.h"
#include "ai_engine.h"

#include <algorithm>
#include <cmath>

namespace HLLTank {

const char* CrewStateName(CrewState st) {
    switch (st) {
        case CrewState::Transit: return "TRV";
        case CrewState::Anchor:  return "ANC";
        case CrewState::Engage:  return "ENG";
        case CrewState::Evade:   return "EVD";
    }
    return "TRV";
}

namespace {

struct TankAuxDriveState {
    void*   tank           = nullptr;
    float   obsSlowUntil   = -1.0f;
    bool    hasRedepMark   = false;
    FVector redepMarkPos{};
};
TankAuxDriveState g_auxDrive[16]{};

TankAuxDriveState& GetAuxDrive(void* tank) {
    int freeIdx = 0;
    for (int i = 0; i < 16; ++i) {
        if (g_auxDrive[i].tank == tank) return g_auxDrive[i];
        if (g_auxDrive[i].tank == nullptr) { freeIdx = i; break; }
        if (g_auxDrive[i].obsSlowUntil < g_auxDrive[freeIdx].obsSlowUntil) freeIdx = i;
    }
    g_auxDrive[freeIdx] = TankAuxDriveState{};
    g_auxDrive[freeIdx].tank = tank;
    return g_auxDrive[freeIdx];
}

void SetObsSlow(void* tank, float until) {
    GetAuxDrive(tank).obsSlowUntil = until;
}

bool IsObsSlowActive(void* tank, float now) {
    for (int i = 0; i < 16; ++i) {
        if (g_auxDrive[i].tank == tank) {
            return (now < g_auxDrive[i].obsSlowUntil) && ((g_auxDrive[i].obsSlowUntil - now) < 5.0f);
        }
    }
    return false;
}

void SetRedeployMark(void* tank, const FVector& pos) {
    auto& aux = GetAuxDrive(tank);
    aux.hasRedepMark = true;
    aux.redepMarkPos = pos;
}

bool HasClearedRedeployMark(void* tank, const FVector& pos, float clearDistCm) {
    for (int i = 0; i < 16; ++i) {
        if (g_auxDrive[i].tank == tank && g_auxDrive[i].hasRedepMark) {
            return Dist2D(pos, g_auxDrive[i].redepMarkPos) >= clearDistCm;
        }
    }
    return false;
}

void ClearRedeployMark(void* tank) {
    for (int i = 0; i < 16; ++i) {
        if (g_auxDrive[i].tank == tank) {
            g_auxDrive[i].hasRedepMark = false;
            return;
        }
    }
}

// Compute local tangent-plane slope along candidate horizontal direction (fx, fy)
float ComputeDirSlopeZ(const FQuat& quat, float fx, float fy) {
    const FVector hullFwd   = QuatRotate(quat, { 1.0f, 0.0f, 0.0f });
    const FVector hullRight = QuatRotate(quat, { 0.0f, 1.0f, 0.0f });
    const float   cFwd      = fx * hullFwd.X + fy * hullFwd.Y;
    const float   cRight    = fx * hullRight.X + fy * hullRight.Y;
    return ClampF(cFwd * hullFwd.Z + cRight * hullRight.Z, -0.22f, 0.28f);
}

// Ground-drop / trench / anti-tank ditch / cliff check along left/right tracks (lat = ±150cm)
bool IsGroundDropSafe(void* world, void* tank, const FVector& pos, const FQuat& quat,
                      float fx, float fy, float rx, float ry, float distCm) {
    const float slopeZ = ComputeDirSlopeZ(quat, fx, fy);
    float sampleDists[2] = { std::min(distCm, 650.0f), 1150.0f };
    const int nDists = (distCm >= 950.0f) ? 2 : 1;
    static constexpr float kTrackLats[2] = { -150.0f, 150.0f };

    for (int di = 0; di < nDists; ++di) {
        const float d = sampleDists[di];
        // Follow mild downhill slopes so smooth hillsides pass, while sudden >125cm drops (trenches/cliffs) fail!
        const float refZ = pos.Z + std::min(0.0f, slopeZ) * d;
        for (float lat : kTrackLats) {
            const float px = pos.X + fx * d + rx * lat;
            const float py = pos.Y + fy * d + ry * lat;
            FHitResult_UE425 gh{};
            if (!LineTraceSimple(world, { px, py, refZ + 220.0f }, { px, py, refZ - 320.0f }, tank, nullptr, &gh) ||
                (gh.Flags & 1u) == 0 ||
                (refZ - gh.ImpactPoint.Z) > 125.0f ||
                gh.ImpactNormal.Z < 0.68f) {
                return false;
            }
        }
    }
    return true;
}

// Full 3.9m wide-body primary lane clearance: 5 lateral rays (±195cm outer tracks) x 3 vertical heights + drop check
bool IsLaneClear(void* world, void* tank, const FVector& pos, const FQuat& quat, float yawDeg, float distCm) {
    const float rad = yawDeg * kDegRad;
    const float fx = std::cos(rad), fy = std::sin(rad);
    const float rx = -fy, ry = fx;
    const float slopeZ  = ComputeDirSlopeZ(quat, fx, fy);
    const float endZOff = std::max(0.0f, slopeZ * distCm);
    static constexpr float kOffsets[5] = { 0.0f, -95.0f, 95.0f, -195.0f, 195.0f };
    static constexpr float kLayers[3]  = { 48.0f, 100.0f, 165.0f };
    for (float lat : kOffsets) {
        const float sx = pos.X + fx * 260.0f + rx * lat;
        const float sy = pos.Y + fy * 260.0f + ry * lat;
        const float ex = pos.X + fx * (260.0f + distCm) + rx * lat;
        const float ey = pos.Y + fy * (260.0f + distCm) + ry * lat;
        for (float zOff : kLayers) {
            FHitResult_UE425 hit{};
            if (LineTraceSimple(world, { sx, sy, pos.Z + zOff }, { ex, ey, pos.Z + zOff + endZOff }, tank, nullptr, &hit) &&
                (hit.Flags & 1u) != 0 && hit.ImpactNormal.Z < 0.68f) {
                return false;
            }
        }
    }
    return IsGroundDropSafe(world, tank, pos, quat, fx, fy, rx, ry, distCm);
}

// Fast 3-ray wide-track candidate lane check (0, ±185cm; low + mid + drop) for detour fan & unwedge scoring
bool IsCandidateLaneClear(void* world, void* tank, const FVector& pos, const FQuat& quat, float yawDeg, float distCm) {
    const float rad = yawDeg * kDegRad;
    const float fx = std::cos(rad), fy = std::sin(rad);
    const float rx = -fy, ry = fx;
    const float slopeZ  = ComputeDirSlopeZ(quat, fx, fy);
    const float endZOff = std::max(0.0f, slopeZ * distCm);
    static constexpr float kOffsets[3] = { 0.0f, -185.0f, 185.0f };
    static constexpr float kLayers[2]  = { 48.0f, 105.0f };
    for (float lat : kOffsets) {
        const float sx = pos.X + fx * 260.0f + rx * lat;
        const float sy = pos.Y + fy * 260.0f + ry * lat;
        const float ex = pos.X + fx * (260.0f + distCm) + rx * lat;
        const float ey = pos.Y + fy * (260.0f + distCm) + ry * lat;
        for (float zOff : kLayers) {
            FHitResult_UE425 hit{};
            if (LineTraceSimple(world, { sx, sy, pos.Z + zOff }, { ex, ey, pos.Z + zOff + endZOff }, tank, nullptr, &hit) &&
                (hit.Flags & 1u) != 0 && hit.ImpactNormal.Z < 0.68f) {
                return false;
            }
        }
    }
    return IsGroundDropSafe(world, tank, pos, quat, fx, fy, rx, ry, distCm);
}

bool IsTankBlockingLane(void* tank, const FVector& pos, float yawDeg, float distCm,
                        const std::vector<CachedTank>& allTanks) {
    const float rad = yawDeg * kDegRad;
    const float fx = std::cos(rad), fy = std::sin(rad);
    for (const auto& ot : allTanks) {
        if (ot.actor == tank) continue;
        const float dx = ot.pos.X - pos.X;
        const float dy = ot.pos.Y - pos.Y;
        const float along = dx * fx + dy * fy;
        if (along > 0.0f && (dx * dx + dy * dy) < (450.0f * 450.0f)) return true;
        if (along > 180.0f && along < (distCm + 300.0f)) {
            if (std::fabs(dx * (-fy) + dy * fx) < 450.0f) return true;
        }
    }
    return false;
}

void AddFskpCooldown(TankUnit& u, void* actor, float now) {
    if (!actor) {
        u.suppressFskpUntil = now + 2.5f;
        return;
    }
    for (int i = 0; i < 6; ++i) {
        if (u.fskpCooldown[i].actor == actor) {
            u.fskpCooldown[i].expireAt = now + 2.5f;
            return;
        }
    }
    u.fskpCooldown[u.fskpHead] = { actor, now + 2.5f };
    u.fskpHead = (u.fskpHead + 1) % 6;
}

bool IsFskpCooled(const TankUnit& u, void* actor, float now) {
    if (!actor) return now < u.suppressFskpUntil;
    for (int i = 0; i < 6; ++i) {
        if (u.fskpCooldown[i].actor == actor && now < u.fskpCooldown[i].expireAt) return true;
    }
    return false;
}

void AddFskpZone(TankUnit& u, const FVector& pos, float now) {
    u.fskpZones[u.fskpZoneHead] = { pos, now + 4.0f };
    u.fskpZoneHead = (u.fskpZoneHead + 1) & 3;
}

bool IsFskpZoneCooled(const TankUnit& u, const FVector& pos, float now) {
    for (int i = 0; i < 4; ++i) {
        if (now < u.fskpZones[i].expireAt && Dist2D(pos, u.fskpZones[i].pos) < 1400.0f) return true;
    }
    return false;
}

void SetCachedBrake(TankUnit& u, const FVector& pos, float now, float dt) {
    u.curSteer    *= std::max(0.0f, 1.0f - 6.0f * dt);
    u.curThrottle  = 0.0f;
    u.curGear      = 0;
    u.cmdSteer     = 0.0f;
    u.cmdThrottle  = 0.0f;
    u.cmdBrake     = 1.0f;
    u.cmdHandbrake = 1.0f;
    u.cmdGear      = 0;
    u.cmdPark      = 1;
    u.stallStartPos = pos;
    u.hasStallRef   = true;
    u.stallSec      = 0.0f;
    u.stuckCheckPos = pos;
    u.stuckCheckAt  = now;
    u.progressPos   = pos;
    u.progressAt    = now;
    u.highCenterSec   = 0.0f;
    u.stuckCount      = 0;
    u.consecHops      = 0;
    u.requestRedeploy = false;
}

void PickCommittedDetour(void* world, void* tank, const FVector& pos, const FQuat& quat,
                         float baseYaw, float durationSec,
                         const std::vector<CachedTank>& allTanks,
                         TankUnit& u, float now) {
    static constexpr float kWideCands[9] = { 45.0f, 75.0f, 105.0f, 135.0f, -45.0f, -75.0f, -105.0f, -135.0f, 165.0f };
    for (float c : kWideCands) {
        const float candYaw = WrapDeg(baseYaw + c * u.escapeSign);
        if (IsCandidateLaneClear(world, tank, pos, quat, candYaw, 1100.0f) &&
            !IsTankBlockingLane(tank, pos, candYaw, 950.0f, allTanks)) {
            u.hasDetour    = true;
            u.detourYawDeg = candYaw;
            u.detourUntil  = now + durationSec;
            return;
        }
    }
    HLLNav::Vec3 navPts[10];
    const int nNav = HLLNav::SampleTacticalPoints({ pos.X, pos.Y, pos.Z }, 1000.0f, 2600.0f, GetRngState(), navPts, 10);
    if (nNav > 0) {
        float bestYaw   = WrapDeg(baseYaw + 80.0f * u.escapeSign);
        float bestScore = -1e30f;
        for (int i = 0; i < nNav; ++i) {
            const float dyaw = std::atan2(navPts[i].Y - pos.Y, navPts[i].X - pos.X) * kRadDeg;
            const float sc   = -std::fabs(WrapDeg(dyaw - baseYaw));
            if (sc > bestScore) { bestScore = sc; bestYaw = dyaw; }
        }
        u.hasDetour    = true;
        u.detourYawDeg = bestYaw;
        u.detourUntil  = now + durationSec;
    } else {
        u.hasDetour    = true;
        u.detourYawDeg = WrapDeg(baseYaw + 80.0f * u.escapeSign);
        u.detourUntil  = now + durationSec;
    }
}

bool TryUnwedgeTank(void* world, void* tank, const FVector& pos, const FQuat& quat,
                    const FVector& goal, float directYawDeg,
                    const std::vector<CachedTank>& allTanks,
                    bool hasHuman, const float* humanPos,
                    TankUnit& u, Stats& stats, float now) {
    (void)quat;
    auto recordBadSpot = [&](const FVector& bp) {
        for (int b = 0; b < 8; ++b) {
            if (now < u.badSpots[b].expireAt && Dist2D(bp, u.badSpots[b].pos) < 550.0f) {
                u.badSpots[b].expireAt = now + 75.0f;
                return;
            }
        }
        u.badSpots[u.badSpotHead] = { bp, now + 75.0f };
        u.badSpotHead = (u.badSpotHead + 1) & 7;
    };
    recordBadSpot(pos);
    if (u.consecHops > 0 && (now - u.lastHopAt) < 18.0f) {
        recordBadSpot(u.lastHopPos);
    }

    auto isBlacklisted = [&](float cx, float cy, float minRadCm) -> bool {
        for (int b = 0; b < 8; ++b) {
            if (now < u.badSpots[b].expireAt && Dist2D({ cx, cy, pos.Z }, u.badSpots[b].pos) < minRadCm) {
                return true;
            }
        }
        return false;
    };

    struct HopCand {
        bool        valid  = false;
        float       cx     = 0.0f;
        float       cy     = 0.0f;
        float       maxZ   = 0.0f;
        float       normZ  = 0.0f;
        float       score  = -1e30f;
        const char* srcTag = "ring";
    };
    static constexpr float kFoot[5][2] = { { 0.0f, 0.0f }, { 220.0f, 0.0f }, { -220.0f, 0.0f }, { 0.0f, 220.0f }, { 0.0f, -220.0f } };
    static constexpr float kDirs[4][2] = { { 340.0f, 0.0f }, { -340.0f, 0.0f }, { 0.0f, 340.0f }, { 0.0f, -340.0f } };

    auto evalCand = [&](float cx, float cy, const char* srcTag, bool relaxedTier, HopCand& best) {
        const float hopDistCm = std::hypot(cx - pos.X, cy - pos.Y);
        if (hopDistCm < 500.0f) return;
        if (hasHuman && std::hypot(humanPos[0] - cx, humanPos[1] - cy) < 1200.0f) return;
        for (const auto& ot : allTanks) {
            if (ot.actor != tank && Dist2D(ot.pos, { cx, cy, pos.Z }) < 750.0f) return;
        }
        const bool hitBl = isBlacklisted(cx, cy, relaxedTier ? 650.0f : 1050.0f);
        if (!relaxedTier && hitBl) return;

        const float traceUp   = relaxedTier ? 780.0f : 520.0f;
        const float traceDn   = relaxedTier ? 750.0f : 650.0f;
        const float minNormZ  = relaxedTier ? 0.86f  : 0.90f;
        const float maxZDelta = relaxedTier ? 110.0f : 75.0f;
        const float zRelMin   = relaxedTier ? -550.0f : -450.0f;
        const float zRelMax   = relaxedTier ? 650.0f  : 350.0f;

        float minZ = 1e9f, maxZ = -1e9f, worstNormZ = 1.0f;
        for (int k = 0; k < 5; ++k) {
            FHitResult_UE425 fh{};
            if (!LineTraceSimple(world, { cx + kFoot[k][0], cy + kFoot[k][1], pos.Z + traceUp },
                                 { cx + kFoot[k][0], cy + kFoot[k][1], pos.Z - traceDn }, tank, nullptr, &fh) ||
                (fh.Flags & 1u) == 0 || fh.ImpactNormal.Z < minNormZ) {
                return;
            }
            if (fh.ImpactPoint.Z < minZ) minZ = fh.ImpactPoint.Z;
            if (fh.ImpactPoint.Z > maxZ) maxZ = fh.ImpactPoint.Z;
            if (fh.ImpactNormal.Z < worstNormZ) worstNormZ = fh.ImpactNormal.Z;
        }
        if ((maxZ - minZ) > maxZDelta || maxZ < pos.Z + zRelMin || maxZ > pos.Z + zRelMax) return;

        // 4-way hull clearance (3.4m) checking steep vertical obstacles across 3 vertical layers (ImpactNormal.Z < 0.68)
        const float clrZHi  = maxZ + 165.0f;
        const float clrZMid = maxZ + 100.0f;
        const float clrZLo  = maxZ + 48.0f;
        for (int d = 0; d < 4; ++d) {
            FHitResult_UE425 hh{}, mh{}, lh{};
            if (LineTraceSimple(world, { cx, cy, clrZHi }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZHi }, tank, nullptr, &hh) &&
                (hh.Flags & 1u) != 0 && hh.ImpactNormal.Z < 0.68f) {
                return;
            }
            if (LineTraceSimple(world, { cx, cy, clrZMid }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZMid }, tank, nullptr, &mh) &&
                (mh.Flags & 1u) != 0 && mh.ImpactNormal.Z < 0.68f) {
                return;
            }
            if (LineTraceSimple(world, { cx, cy, clrZLo }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZLo }, tank, nullptr, &lh) &&
                (lh.Flags & 1u) != 0 && lh.ImpactNormal.Z < 0.68f) {
                return;
            }
        }

        const FVector candPos{ cx, cy, maxZ };
        const FQuat   levelQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
        const float   progCm  = Dist2D(pos, goal) - Dist2D(candPos, goal);
        const float   exitYaw = std::atan2(goal.Y - cy, goal.X - cx) * kRadDeg;

        // Require 18m exit lane clearance (fallback 12m) + ground-drop check so hops NEVER land facing another wall/trench!
        float exitBonus  = 0.0f;
        bool  hasExit    = false;
        if (IsCandidateLaneClear(world, tank, candPos, levelQuat, exitYaw, 1800.0f)) {
            exitBonus = 4500.0f;
            hasExit   = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw + 30.0f), 1800.0f) ||
                   IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw - 30.0f), 1800.0f)) {
            exitBonus = 3200.0f;
            hasExit   = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, exitYaw, 1200.0f) ||
                   IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw + 35.0f), 1200.0f) ||
                   IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw - 35.0f), 1200.0f)) {
            exitBonus = 1600.0f;
            hasExit   = true;
        }
        if (!hasExit) return;

        // Strongly prefer forward progress toward objective & heavily penalize backward hops!
        const float backPen   = (progCm < -600.0f) ? -8000.0f : 0.0f;
        const float flatScore = (worstNormZ - 0.85f) * 18000.0f - (maxZ - minZ) * 18.0f;
        const float blPen     = hitBl ? -15000.0f : 0.0f;
        const float score     = progCm * 2.2f + backPen + flatScore + exitBonus - hopDistCm * 0.25f + blPen;
        if (score > best.score) {
            best.valid  = true;
            best.cx     = cx;
            best.cy     = cy;
            best.maxZ   = maxZ;
            best.normZ  = worstNormZ;
            best.score  = score;
            best.srcTag = srcTag;
        }
    };

    static constexpr float kAngs8[8] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f, 135.0f, -135.0f, 180.0f };
    static constexpr float kRingsTier[3][3] = {
        {  900.0f, 1500.0f, 2200.0f },
        { 1400.0f, 2100.0f, 2900.0f },
        { 1900.0f, 2700.0f, 3500.0f },
    };
    const int rTier = (u.consecHops >= 2) ? 2 : (u.consecHops >= 1 ? 1 : 0);

    HopCand best{};
    HLLNav::Vec3 navNear{};
    if (HLLNav::ProjectToNavMesh({ pos.X, pos.Y, pos.Z }, 2200.0f, 650.0f, navNear)) {
        evalCand(navNear.X, navNear.Y, "navNear", false, best);
    }
    HLLNav::Vec3 navPts[12];
    const int nNav = HLLNav::SampleTacticalPoints({ pos.X, pos.Y, pos.Z }, 650.0f, 2800.0f, GetRngState(), navPts, 12);
    for (int i = 0; i < nNav; ++i) {
        evalCand(navPts[i].X, navPts[i].Y, "navSample", false, best);
    }
    for (int ri = 0; ri < 3; ++ri) {
        const float r = kRingsTier[rTier][ri];
        for (float ao : kAngs8) {
            const float dirRad = WrapDeg(directYawDeg + ao * u.escapeSign) * kDegRad;
            evalCand(pos.X + std::cos(dirRad) * r, pos.Y + std::sin(dirRad) * r, "ring", false, best);
        }
    }
    if (!best.valid) {
        static constexpr float kWideRadii[3] = { 1300.0f, 2200.0f, 3300.0f };
        for (float r : kWideRadii) {
            for (float ao : kAngs8) {
                const float dirRad = WrapDeg(directYawDeg + ao * u.escapeSign) * kDegRad;
                evalCand(pos.X + std::cos(dirRad) * r, pos.Y + std::sin(dirRad) * r, "wideEsc", true, best);
            }
        }
    }
    if (!best.valid) return false;

    const float hopDistM = std::hypot(best.cx - pos.X, best.cy - pos.Y) * 0.01f;
    const FVector safeLoc{ best.cx, best.cy, best.maxZ + 95.0f };
    TeleportActor(tank, safeLoc);
    u.lastSafePos    = { best.cx, best.cy, best.maxZ };
    u.hasSafePos     = true;
    u.stuckCheckPos  = safeLoc;
    u.stuckCheckAt   = now;
    u.progressPos    = safeLoc;
    u.progressAt     = now;
    u.stallStartPos  = safeLoc;
    u.hasStallRef    = true;
    u.stallSec       = 0.0f;
    u.highCenterSec  = 0.0f;
    u.stuckCount     = 0;
    u.hasDetour      = false;
    u.navPathCount   = 0;
    u.navForceReplan = true;
    u.consecHops++;
    u.lastHopPos     = safeLoc;
    u.lastHopAt      = now;
    stats.unstuckHops++;
    if (auto logFn = PlatformGetLogFn()) {
        logFn("HLLTank unstuck hop: team=%u src=%s dist=%.1fm hops=%d normZ=%.2f -> (%.0f,%.0f,%.0f)",
              u.team, best.srcTag, hopDistM, u.consecHops, best.normZ, safeLoc.X, safeLoc.Y, safeLoc.Z);
    }
    return true;
}

void StartEvadeReverse(TankUnit& u, const FVector& pos, float durationSec, float now, Stats& stats) {
    u.state          = CrewState::Evade;
    u.evadeStartPos  = pos;
    u.evadeUntil     = now + durationSec;
    u.evadeStallSec  = 0.0f;
    u.lowSpdStallSec = 0.0f;
    u.escapeSign     = -u.escapeSign;
    // Straight-back reverse (|steer| <= 0.20, NEVER ±0.85 circle loops!)
    u.evadeSteer     = ClampF(u.escapeSign * 0.16f, -0.20f, 0.20f);
    u.aligningHull    = false;
    u.alignRevUntil   = 0.0f;
    u.inOverwatchHalt = false;
    u.deferredEvadeAt = -1.0f;
    u.turnSign        = 0;
    u.navForceReplan = true;
    u.tookHitRecently = false;
    stats.reposCount++;
}

// ---------------------------------------------------------------------------
// Pending Shot Outcome Resolution (Hit/Miss + cm-scaled Bracketing)
// ---------------------------------------------------------------------------
void ResolvePendingShot(void* tank, TankUnit& u, Stats& stats, float now) {
    if (!u.pendingShotActive) return;

    if (u.pendingShotIsAp) {
        bool hit = false;
        bool killed = false;
        if (!IsValidUObject(u.pendingShotTarget) || !IsTankAlive(u.pendingShotTarget)) {
            hit = true;
            killed = true;
        } else {
            uint32_t curH = 0, curT = 0;
            if (ReadTankHealth(u.pendingShotTarget, curH, curT) && curT < u.pendingShotTargetHp) {
                hit = true;
            }
        }
        const float apTimeout = std::max(2.5f, u.pendingShotTof + 1.4f);
        if (hit) {
            stats.apHits++;
            u.apConsecMisses    = 0;
            u.pendingShotActive = false;
            if (killed) {
                u.bracketZCm = 0.0f;
                DirectorReportTankKill(tank, now);
                if (u.targetActor == u.pendingShotTarget) {
                    u.targetActor   = nullptr;
                    u.hasTarget     = false;
                    u.targetIsArmor = false;
                }
            }
        } else if ((now - u.pendingShotAt) >= apTimeout) {
            stats.apMisses++;
            u.apConsecMisses++;
            u.pendingShotActive = false;
            // Never bracket negatively into hill crests for hull-down/turret-top shots (zOff >= 30cm)
            static constexpr float kHullDownBracketZ[3] = { 20.0f, -20.0f, 45.0f };
            static constexpr float kNormalBracketZ[3]   = { -25.0f, 25.0f, 45.0f };
            const float* brkTbl = (u.targetAimZOff >= 30.0f) ? kHullDownBracketZ : kNormalBracketZ;
            u.bracketZCm = brkTbl[(u.apConsecMisses - 1) % 3];
            if (u.apConsecMisses >= 3) {
                u.apConsecMisses = 0;
                u.bracketZCm     = 0.0f;
                DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
            }
        }
    } else {
        if (!u.pendingShotHitConfirmed && u.pendingShotTarget) {
            float curHp = 100.0f;
            if (!IsPawnAliveDamageable(u.pendingShotTarget, &curHp) || curHp < u.pendingShotTargetInfHp - 1.0f) {
                u.pendingShotHitConfirmed = true;
            }
        }
        if (u.pendingShotHitConfirmed) {
            stats.heHits++;
            u.heConsecMisses    = 0;
            u.bracketZCm        = 0.0f;
            u.pendingShotActive = false;
        } else if ((now - u.pendingShotAt) >= 3.0f) {
            stats.heMisses++;
            u.heConsecMisses++;
            u.pendingShotActive = false;
            static constexpr float kHeBracketZ[3] = { -20.0f, 20.0f, 40.0f };
            u.bracketZCm = kHeBracketZ[(u.heConsecMisses - 1) % 3];
        }
    }
}

// ---------------------------------------------------------------------------
// Commander (4Hz Utility AI):
//   Prio 1: Enemy tank within TankRange (30..800m, AP, 4Hz staggered)
//   Prio 2: Top 1-3 enemy InfantryClusters from Director Blackboard (HE, <=12 traces/0.40s!)
//   Prio 3: Ground-verified strongpoint suppression (cached 10s, NEVER sky-shoots)
// ---------------------------------------------------------------------------
void StepCommander(void* world, void* gameState, void* tank,
                   const FVector& pos, const FQuat& quat,
                   const std::vector<CachedTank>& liveTanks,
                   const Config& cfg, TankUnit& u, float now, float dt) {
    const auto& bb = DirectorGetBlackboard(u.team);
    const FVector aimOrigin = u.fcs.hasMuzzlePos ? u.fcs.lastMuzzlePos : FVector{ pos.X, pos.Y, pos.Z + 185.0f };

    float pitchMin = -8.0f, pitchMax = 20.0f;
    ReadTankPitchLimits(tank, pitchMin, pitchMax);

    if (u.state == CrewState::Anchor || u.state == CrewState::Engage) {
        u.noShotSec += dt;
    } else {
        u.noShotSec = 0.0f;
    }

    // Live toggle to TankIgnoreArmor: immediately drop any active enemy tank AP lock
    if (cfg.tankIgnoreArmor && u.targetIsArmor) {
        u.hasTarget          = false;
        u.targetActor        = nullptr;
        u.targetIsArmor      = false;
        u.targetIsCluster    = false;
        u.targetClusterCount = 0;
        u.bracketZCm         = 0.0f;
        u.nextHeScanAt       = now;
    }

    // Track whether any enemy tank (unless tankIgnoreArmor) or cluster is in our forward watch arc (±45 deg, 260m)
    bool inArc = u.hasTarget;
    if (!inArc && (u.order.hasWatchPos || bb.hasWatchPos)) {
        const float watchYaw = u.order.hasWatchPos ? u.order.watchYawDeg : bb.watchYawDeg;
        if (!cfg.tankIgnoreArmor) {
            for (const auto& lt : liveTanks) {
                if (lt.team == u.team || (lt.team != 1 && lt.team != 2) || !lt.alive) continue;
                const float d = Dist2D(pos, lt.pos);
                if (d >= 500.0f && d <= 26000.0f) {
                    const float byaw = std::atan2(lt.pos.Y - pos.Y, lt.pos.X - pos.X) * kRadDeg;
                    if (std::fabs(WrapDeg(byaw - watchYaw)) <= 45.0f) { inArc = true; break; }
                }
            }
        }
        if (!inArc) {
            for (int c = 0; c < bb.enemyClusterCount && c < kMaxEnemyClusters; ++c) {
                const auto& cl = bb.enemyClusters[c];
                if (cl.count <= 0) continue;
                const FVector cp{ cl.x, cl.y, cl.z };
                const float d = Dist2D(pos, cp);
                if (d >= 900.0f && d <= 26000.0f) {
                    const float byaw = std::atan2(cp.Y - pos.Y, cp.X - pos.X) * kRadDeg;
                    if (std::fabs(WrapDeg(byaw - watchYaw)) <= 45.0f) { inArc = true; break; }
                }
            }
        }
    }
    u.hasEnemyInArc = inArc;

    // Refresh existing live target position between scans
    if (u.hasTarget && u.targetActor != nullptr) {
        FVector tp{}; FQuat tq{};
        const bool aliveNow = IsValidUObject(u.targetActor) &&
            (u.targetIsArmor ? IsTankAlive(u.targetActor) : IsPawnAliveDamageable(u.targetActor)) &&
            GetActorLocationAndQuat(u.targetActor, tp, tq);
        if (aliveNow) {
            if (u.targetIsArmor) {
                u.targetPos = ComputeTankAimPoint(u.targetActor, tp, u.targetAimZOff);
            } else {
                u.heSoldierPos = tp;
                u.targetPos    = { tp.X + u.heAimRelPos.X, tp.Y + u.heAimRelPos.Y, tp.Z + u.heAimRelPos.Z };
            }
        } else {
            u.hasTarget          = false;
            u.targetActor        = nullptr;
            u.targetIsArmor      = false;
            u.targetIsCluster    = false;
            u.targetClusterCount = 0;
            u.bracketZCm         = 0.0f;
            u.nextApScanAt       = now;
        }
    }

    // 1. Priority 1: Enemy Tank Scan (4 Hz, staggered by slotIdx) — skipped completely in TankIgnoreArmor mode
    if (!cfg.tankIgnoreArmor && now >= u.nextApScanAt) {
        u.nextApScanAt = now + 0.25f;
        void* hunterTgt = nullptr;
        const bool isHunter = DirectorIsTankHunter(tank, &hunterTgt);

        void*   bestTank   = nullptr;
        FVector bestAim{};
        float   bestZOff   = -10.0f;
        float   bestDist   = cfg.tankRangeCm;

        // Include turret-top aimpoints (+42, +68cm) so hull-down enemy tanks exposing only their turret are hit!
        static constexpr float kApZOffs[4] = { -10.0f, 12.0f, 42.0f, 68.0f };
        for (const auto& et : liveTanks) {
            if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive) continue;
            if (et.actor == u.skipPlimTarget && now < u.skipPlimUntil) continue;
            const float d = Dist2D(pos, et.pos);
            const bool isHunterPrio = (isHunter && et.actor == hunterTgt);
            const float maxR = isHunterPrio ? std::max(cfg.tankRangeCm, 35000.0f) : bestDist;
            if (d < 500.0f || d >= maxR) continue;

            for (float zOff : kApZOffs) {
                const FVector candAim = ComputeTankAimPoint(et.actor, et.pos, zOff);
                const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, candAim, et.vel,
                                                                      u.shells.apSpeedCm, u.shells.apGravScale);
                if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) continue;
                if (ParabolicArcClear(world, tank, et.actor, aimOrigin, sol.aimDir,
                                      u.shells.apSpeedCm, u.shells.apGravScale, sol.tof, sol.predictedPos, false)) {
                    bestTank = et.actor;
                    bestAim  = candAim;
                    bestZOff = zOff;
                    bestDist = isHunterPrio ? 0.0f : d;
                    break;
                }
            }
            if (isHunterPrio && bestTank == et.actor) break;
        }

        if (bestTank) {
            if (!u.hasTarget || !u.targetIsArmor || u.targetActor != bestTank) {
                u.bracketZCm     = 0.0f;
                u.apConsecMisses = 0;
            }
            u.hasTarget          = true;
            u.targetActor        = bestTank;
            u.targetPos          = bestAim;
            u.targetIsArmor      = true;
            u.targetIsCluster    = false;
            u.targetClusterCount = 0;
            u.targetAimZOff      = bestZOff;
            u.hasSuppressPt      = false;
        } else if (u.targetIsArmor) {
            u.hasTarget          = false;
            u.targetActor        = nullptr;
            u.targetIsArmor      = false;
            u.targetClusterCount = 0;
            u.bracketZCm         = 0.0f;
        }
    }

    // 2. Priority 2: Enemy InfantryCluster HE Scan from Director Blackboard
    //    STRICT budget: <= 12 line traces per 0.40s scan (staggered by slotIdx — 95% cheaper than old scan!)
    //    Hold an active cluster aimpoint steady for up to 2.5s while enemy infantry remain within 14m so
    //    centroid jitter never resets FCS stabilization right before firing!
    if (!u.targetIsArmor && now >= u.nextHeScanAt) {
        u.nextHeScanAt = now + 0.40f;

        // Accumulate non-smoke-blocked enemy infantry within 220m from blackboard clusters (zero line traces!)
        int visInfCount = 0;
        for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
            const auto& cl = bb.enemyClusters[i];
            if (cl.count <= 0) continue;
            const FVector cp{ cl.x, cl.y, cl.z };
            const float d = Dist2D(pos, cp);
            if (d < 800.0f || d > 22000.0f) continue;
            const float a3[3] = { aimOrigin.X, aimOrigin.Y, aimOrigin.Z };
            const float b3[3] = { cp.X, cp.Y, cp.Z + 45.0f };
            if (HLLAI::IsSmokeBlockingSegment(a3, b3)) continue;
            visInfCount += cl.count;
        }
        u.visibleEnemyInfCount = visInfCount;

        if (u.hasTarget && u.targetIsCluster && now < u.clusterLockUntil && !IsFskpZoneCooled(u, u.heSoldierPos, now)) {
            bool clusterStillPresent = false;
            for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
                const auto& cl = bb.enemyClusters[i];
                if (cl.count > 0 && Dist2D(u.heSoldierPos, { cl.x, cl.y, cl.z }) <= 1400.0f) {
                    u.targetClusterCount = cl.count;
                    clusterStillPresent  = true;
                    break;
                }
            }
            if (clusterStillPresent) {
                u.heHoldUntil = std::max(u.heHoldUntil, now + 3.5f);
                return;
            }
            u.clusterLockUntil = 0.0f;
        }
        int traceBudget = 12;

        bool    foundHe        = false;
        void*   heActor        = nullptr;
        FVector heAim{};
        FVector heSolPos{};
        bool    heCluster      = false;
        bool    heUsedGnd      = true;
        int     heClusterCount = 0;

        const float curTurWorldYaw = WrapDeg(QuatYawDeg(quat) + u.fcs.lastTurretYaw);

        // Rank top 1..3 clusters from Director Blackboard (0 UObject scans!)
        const uint8_t oppTeam = (u.team == 1) ? 2 : 1;
        const auto& friendlyClusterBb = DirectorGetBlackboard(oppTeam); // oppTeam's enemyClusters == our friendly clusters!
        int cOrder[kMaxEnemyClusters]{};
        float cScore[kMaxEnemyClusters]{};
        int cNum = 0;
        for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
            const auto& cl = bb.enemyClusters[i];
            if (cl.count <= 0) continue;
            const FVector cp{ cl.x, cl.y, cl.z };
            const float d = Dist2D(pos, cp);
            if (d < 900.0f || d > 24000.0f) continue;
            if (IsFskpZoneCooled(u, cp, now)) continue;
            bool nearFriendlyCluster = false;
            for (int fc = 0; fc < friendlyClusterBb.enemyClusterCount && fc < kMaxEnemyClusters; ++fc) {
                const auto& fcl = friendlyClusterBb.enemyClusters[fc];
                if (Dist2D(cp, { fcl.x, fcl.y, fcl.z }) < 1050.0f) {
                    nearFriendlyCluster = true;
                    break;
                }
            }
            if (nearFriendlyCluster) continue;
            const float a3[3] = { aimOrigin.X, aimOrigin.Y, aimOrigin.Z };
            const float b3[3] = { cp.X, cp.Y, cp.Z + 45.0f };
            if (HLLAI::IsSmokeBlockingSegment(a3, b3)) continue;
            const float cyaw = std::atan2(cp.Y - aimOrigin.Y, cp.X - aimOrigin.X) * kRadDeg;
            cOrder[cNum] = i;
            cScore[cNum] = static_cast<float>(cl.count) * 4000.0f - d - std::fabs(WrapDeg(cyaw - curTurWorldYaw)) * 55.0f;
            if (i == u.order.preferredCluster) cScore[cNum] += 1800.0f;
            cNum++;
        }
        // Sort descending by score
        for (int i = 0; i < cNum; ++i) {
            for (int j = i + 1; j < cNum; ++j) {
                if (cScore[j] > cScore[i]) {
                    std::swap(cScore[i], cScore[j]);
                    std::swap(cOrder[i], cOrder[j]);
                }
            }
        }

        // Helper: 3-segment parabolic HE ground-detonation probe (extends +750cm/v past aimPt like TraceParabolicHeDetonation!)
        auto probeParabolicHe3 = [&](const FVector& aimPt, const FVector& refCenter, void* ignActor) -> bool {
            const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, aimPt, {}, u.shells.heSpeedCm, u.shells.heGravScale);
            if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) return false;

            const float v       = std::max(3000.0f, u.shells.heSpeedCm);
            const float g       = 980.0f * std::max(0.0f, u.shells.heGravScale);
            const float safeTof = std::max(0.02f, sol.tof);
            const float extTof  = safeTof + 750.0f / v;
            auto sampleP = [&](float t) -> FVector {
                return {
                    aimOrigin.X + sol.aimDir.X * (v * t),
                    aimOrigin.Y + sol.aimDir.Y * (v * t),
                    aimOrigin.Z + sol.aimDir.Z * (v * t) - 0.5f * g * t * t
                };
            };
            const float dAim   = Dist3D(aimOrigin, aimPt);
            const float minClr = std::max(150.0f, dAim - 750.0f);
            const float tKnots[3] = { safeTof * 0.45f, safeTof * 0.85f, extTof };
            FVector segS = aimOrigin;
            for (int s = 0; s < 3 && traceBudget > 0; ++s) {
                const FVector segE = sampleP(tKnots[s]);
                FHitResult_UE425 h{};
                traceBudget--;
                if (LineTraceSimple(world, segS, segE, tank, ignActor, &h) && (h.Flags & 1u) != 0) {
                    const float dh = Dist3D(aimOrigin, h.ImpactPoint);
                    if (dh < minClr) return false;
                    return (Dist2D(h.ImpactPoint, refCenter) <= 680.0f && std::fabs(h.ImpactPoint.Z - refCenter.Z) <= 340.0f);
                }
                segS = segE;
            }
            return false;
        };

        // Helper: 3-segment parabolic HE cover/trench splash probe aiming at chest height (cp.Z + 45cm)
        // Accepts blocking parapet / trench-lip / wall surfaces within 450cm 2D and 220cm Z of enemy!
        auto probeCoverSplashHe3 = [&](const FVector& refCenter, void* ignActor, FVector& outImpactPt) -> bool {
            const FVector chestPt{ refCenter.X, refCenter.Y, refCenter.Z + 45.0f };
            const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, chestPt, {}, u.shells.heSpeedCm, u.shells.heGravScale);
            if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) return false;

            const float v       = std::max(3000.0f, u.shells.heSpeedCm);
            const float g       = 980.0f * std::max(0.0f, u.shells.heGravScale);
            const float safeTof = std::max(0.02f, sol.tof);
            const float extTof  = safeTof + 750.0f / v;
            auto sampleP = [&](float t) -> FVector {
                return {
                    aimOrigin.X + sol.aimDir.X * (v * t),
                    aimOrigin.Y + sol.aimDir.Y * (v * t),
                    aimOrigin.Z + sol.aimDir.Z * (v * t) - 0.5f * g * t * t
                };
            };
            const float tKnots[3] = { safeTof * 0.45f, safeTof * 0.85f, extTof };
            FVector segS = aimOrigin;
            for (int s = 0; s < 3 && traceBudget > 0; ++s) {
                const FVector segE = sampleP(tKnots[s]);
                FHitResult_UE425 h{};
                traceBudget--;
                if (LineTraceSimple(world, segS, segE, tank, ignActor, &h) && (h.Flags & 1u) != 0) {
                    const float dh = Dist3D(aimOrigin, h.ImpactPoint);
                    if (dh < 450.0f) return false;
                    if (Dist2D(h.ImpactPoint, refCenter) <= 450.0f &&
                        std::fabs(h.ImpactPoint.Z - refCenter.Z) <= 220.0f) {
                        if (traceBudget > 0) {
                            const FVector blastOrg{
                                h.ImpactPoint.X + h.ImpactNormal.X * 25.0f,
                                h.ImpactPoint.Y + h.ImpactNormal.Y * 25.0f,
                                h.ImpactPoint.Z + h.ImpactNormal.Z * 25.0f + 20.0f
                            };
                            traceBudget--;
                            if (LineTraceSimple(world, blastOrg, { refCenter.X, refCenter.Y, refCenter.Z + 38.0f }, tank, ignActor)) {
                                return false;
                            }
                        }
                        outImpactPt = h.ImpactPoint;
                        return true;
                    }
                    return false;
                }
                segS = segE;
            }
            return false;
        };

        // Probe top 1..2 clusters (<= 8 traces), reserving >= 4 traces for sparse soldier fallback
        // (total traces per 0.40s scan ALWAYS strictly <= 12!)
        const int maxClusterProbes = std::min(2, cNum);
        for (int p = 0; p < maxClusterProbes && traceBudget >= 4; ++p) {
            const auto& cl = bb.enemyClusters[cOrder[p]];
            const FVector cp{ cl.x, cl.y, cl.z };
            FHitResult_UE425 gh{};
            traceBudget--;
            float gz = cp.Z - 85.0f;
            if (LineTraceSimple(world, { cp.X, cp.Y, cp.Z + 180.0f }, { cp.X, cp.Y, cp.Z - 280.0f }, tank, nullptr, &gh) &&
                (gh.Flags & 1u) != 0) {
                gz = gh.ImpactPoint.Z;
            }
            // Aim right at ground plane (gz - 2cm) so shallow 1.5 deg trajectories intersect ground at cp rather than overshooting!
            const FVector aimPt{ cp.X, cp.Y, gz - 2.0f };
            if (probeParabolicHe3(aimPt, cp, nullptr)) {
                foundHe        = true;
                heActor        = nullptr;
                heAim          = aimPt;
                heSolPos       = cp;
                heCluster      = true;
                heUsedGnd      = true;
                heClusterCount = cl.count;
                break;
            }
            // Cover/trench splash fallback if ground-feet probe failed
            FVector splashPt{};
            if (traceBudget >= 4 && probeCoverSplashHe3(cp, nullptr, splashPt)) {
                foundHe        = true;
                heActor        = nullptr;
                heAim          = splashPt;
                heSolPos       = cp;
                heCluster      = true;
                heUsedGnd      = false;
                heClusterCount = cl.count;
                break;
            }
        }

        // Sparse fallback (runs whenever top clusters didn't yield a shot AND >= 4 traces remain in budget!):
        // Tests 1..2 nearest visible unseated enemies within 200m (total scan ALWAYS <= 12 traces!)
        if (!foundHe && traceBudget >= 4) {
            static std::vector<std::pair<void*, FVector>> s_enemies;
            CollectEnemyInfantryNear(gameState, u.team, pos, 800.0f, 20000.0f, s_enemies);
            if (!s_enemies.empty()) {
                int sparseVisCount = 0;
                for (const auto& se : s_enemies) {
                    const float a3[3] = { aimOrigin.X, aimOrigin.Y, aimOrigin.Z };
                    const float b3[3] = { se.second.X, se.second.Y, se.second.Z + 38.0f };
                    if (!HLLAI::IsSmokeBlockingSegment(a3, b3)) sparseVisCount++;
                }
                if (sparseVisCount > u.visibleEnemyInfCount) {
                    u.visibleEnemyInfCount = sparseVisCount;
                }
                std::sort(s_enemies.begin(), s_enemies.end(), [&](const auto& a, const auto& b) {
                    return Dist2D(pos, a.second) < Dist2D(pos, b.second);
                });
                const int maxSoldiers = std::min<int>(3, static_cast<int>(s_enemies.size()));
                for (int si = 0; si < maxSoldiers && traceBudget >= 4; ++si) {
                    void* pawn       = s_enemies[si].first;
                    const FVector ep = s_enemies[si].second;
                    if (pawn == u.skipPlimTarget && now < u.skipPlimUntil) continue;
                    if (IsFskpCooled(u, pawn, now)) continue;
                    const float a3[3] = { aimOrigin.X, aimOrigin.Y, aimOrigin.Z };
                    const float b3[3] = { ep.X, ep.Y, ep.Z + 38.0f };
                    if (HLLAI::IsSmokeBlockingSegment(a3, b3)) continue;

                    FHitResult_UE425 gh{};
                    traceBudget--;
                    float gz = ep.Z - 85.0f;
                    if (LineTraceSimple(world, { ep.X, ep.Y, ep.Z + 40.0f }, { ep.X, ep.Y, ep.Z - 260.0f }, tank, pawn, &gh) &&
                        (gh.Flags & 1u) != 0) {
                        gz = gh.ImpactPoint.Z;
                    }
                    const FVector feetPt{ ep.X, ep.Y, gz - 2.0f };
                    if (probeParabolicHe3(feetPt, ep, pawn)) {
                        foundHe        = true;
                        heActor        = pawn;
                        heAim          = feetPt;
                        heSolPos       = ep;
                        heCluster      = false;
                        heUsedGnd      = true;
                        heClusterCount = 1;
                        break;
                    }
                    FVector splashPt{};
                    if (traceBudget >= 4 && probeCoverSplashHe3(ep, pawn, splashPt)) {
                        foundHe        = true;
                        heActor        = pawn;
                        heAim          = splashPt;
                        heSolPos       = ep;
                        heCluster      = false;
                        heUsedGnd      = false;
                        heClusterCount = 1;
                        break;
                    }
                }
            }
        }

        if (foundHe) {
            if (!u.hasTarget || u.targetIsArmor || u.targetActor != heActor ||
                (heCluster && Dist2D(u.heSoldierPos, heSolPos) > 1400.0f)) {
                u.bracketZCm     = 0.0f;
                u.heConsecMisses = 0;
            }
            u.hasTarget          = true;
            u.targetActor        = heActor;
            u.targetPos          = heAim;
            u.heSoldierPos       = heSolPos;
            u.heAimRelPos        = { heAim.X - heSolPos.X, heAim.Y - heSolPos.Y, heAim.Z - heSolPos.Z };
            u.targetIsArmor      = false;
            u.targetIsCluster    = heCluster;
            u.targetClusterCount = heClusterCount;
            u.clusterLockUntil   = heCluster ? (now + 2.5f) : 0.0f;
            u.heAimUsedGround    = heUsedGnd;
            u.hasSuppressPt      = false;
            if (u.visibleEnemyInfCount < heClusterCount) {
                u.visibleEnemyInfCount = heClusterCount;
            }
        } else {
            u.hasTarget          = false;
            u.targetActor        = nullptr;
            u.targetIsCluster    = false;
            u.targetClusterCount = 0;
            u.clusterLockUntil   = 0.0f;
        }
    }

    // Refresh HE fire-hold hysteresis whenever holding an active HE target
    if (u.hasTarget && !u.targetIsArmor) {
        u.heHoldUntil = std::max(u.heHoldUntil, now + 3.5f);
    }

    // 3. Priority 3: Ground-Verified Strongpoint Suppression (cached 10s, wide ground-snap [+3000..-3500], NEVER sky-shoots!)
    if (!u.hasTarget && u.state == CrewState::Anchor && !u.inOverwatchHalt && bb.hasObj && now >= u.suppressFskpUntil) {
        const float dObj = Dist2D(pos, bb.objPos);
        if (dObj >= 4200.0f && dObj <= 22000.0f) {
            const bool needPick = !u.hasSuppressPt || now >= u.nextSuppressPickAt ||
                                  Dist2D(u.suppressPt, bb.objPos) > 1500.0f;
            if (needPick) {
                bool picked = false;
                for (int attempt = 0; attempt < 2; ++attempt) {
                    const float ang = Rand01() * 2.0f * kPi;
                    const float rad = std::sqrt(Rand01()) * 650.0f;
                    const float cx  = bb.objPos.X + std::cos(ang) * rad;
                    const float cy  = bb.objPos.Y + std::sin(ang) * rad;
                    FHitResult_UE425 gh{};
                    if (!LineTraceSimple(world, { cx, cy, bb.objPos.Z + 3000.0f },
                                         { cx, cy, bb.objPos.Z - 3500.0f }, tank, nullptr, &gh) ||
                        (gh.Flags & 1u) == 0 || gh.ImpactNormal.Z < 0.55f) {
                        continue; // NEVER fallback to air Z!
                    }
                    const FVector cand{ cx, cy, gh.ImpactPoint.Z - 2.0f };
                    if (Dist3D(aimOrigin, cand) < 700.0f) continue;
                    const BallisticSolution solCand = SolveBallisticIntercept(aimOrigin, cand, {},
                                                                              u.shells.heSpeedCm, u.shells.heGravScale);
                    if (!IsDirWithinPitchLimits(quat, solCand.aimDir, pitchMin, pitchMax)) continue;
                    if (ParabolicArcClear(world, tank, nullptr, aimOrigin, solCand.aimDir,
                                          u.shells.heSpeedCm, u.shells.heGravScale, solCand.tof,
                                          cand, true, 1400.0f)) {
                        u.suppressPt         = cand;
                        u.hasSuppressPt      = true;
                        u.nextSuppressPickAt = now + 10.0f;
                        picked = true;
                        break;
                    }
                }
                if (!picked) {
                    u.hasSuppressPt      = false;
                    u.nextSuppressPickAt = now + 3.0f;
                }
            }
        } else {
            u.hasSuppressPt = false;
        }
    } else if (u.hasTarget || u.state != CrewState::Anchor) {
        u.hasSuppressPt = false;
    }
}

// ---------------------------------------------------------------------------
// 4-State Machine Update (Transit / Anchor / Engage / Evade)
// ---------------------------------------------------------------------------
void UpdateCrewStateMachine(void* tank, const FVector& pos, bool hasMainCannon,
                            const Config& cfg, TankUnit& u, Stats& stats, float now, float dt) {
    const auto& bb            = DirectorGetBlackboard(u.team);
    const bool hasArmorLos    = !cfg.tankIgnoreArmor && hasMainCannon && (u.hasTarget && u.targetIsArmor);
    const bool canEngageArmor = hasArmorLos && (now >= u.engageBlockBypassUntil);

    // Update Black Circle Strongpoint Hold (enter <= 60m, exit > 68m / sector change / fallbackTransit / escape hatch)
    if (u.inBlackCircleHold) {
        const bool sectorChanged = (bb.objSector != 255 && u.blackCircleSector != 255 && bb.objSector != u.blackCircleSector);
        if (!bb.hasObj || u.order.fallbackTransit || sectorChanged || Dist2D(pos, bb.objPos) > 6800.0f) {
            u.inBlackCircleHold = false;
        } else if (u.noShotSec >= 20.0f && u.laneBlockedCount >= 2) {
            u.inBlackCircleHold      = false;
            u.blackCircleEscapeUntil = now + 15.0f;
            DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
        }
    } else if (bb.hasObj && !u.order.fallbackTransit &&
               now >= u.blackCircleEscapeUntil && now >= u.engageBlockBypassUntil &&
               Dist2D(pos, bb.objPos) <= 6000.0f) {
        u.inBlackCircleHold = true;
        u.blackCircleSector = bb.objSector;
        u.inOverwatchHalt   = false;
    }

    if (u.state == CrewState::Evade) {
        if (std::fabs(u.lastFwdSpd) < 14.0f) u.evadeStallSec += dt;
        else u.evadeStallSec = 0.0f;

        const bool doneRev = (now >= u.evadeUntil) ||
                             (Dist2D(pos, u.evadeStartPos) >= 1200.0f) ||
                             (u.evadeStallSec >= 1.8f);
        if (doneRev) {
            u.evadeStallSec      = 0.0f;
            u.lowSpdStallSec     = 0.0f;
            u.evadeCooldownUntil = std::max(u.evadeCooldownUntil, now + 4.5f);
            u.navForceReplan     = true;
            // Brief forward re-entry on offset heading to clear obstacle without looping
            if (!u.hasDetour || now >= u.detourUntil) {
                u.hasDetour    = true;
                u.detourYawDeg = WrapDeg(u.prevHullYawDeg + 34.0f * u.escapeSign);
                u.detourUntil  = now + 2.2f;
            }
            if (canEngageArmor) {
                u.state = CrewState::Engage;
            } else if (u.inBlackCircleHold) {
                u.state             = CrewState::Anchor;
                u.justArrivedAnchor = true;
            } else if (u.order.hasAnchorPos && Dist2D(pos, u.order.anchorPos) > 1800.0f) {
                u.state = CrewState::Transit;
            } else {
                u.state             = CrewState::Anchor;
                u.justArrivedAnchor = true;
            }
        }
        return;
    }

    // Immediate Evade on damage / Director Evade directive (10s cooldown),
    // deferring up to 1.2s if lined up to fire an immediately ready AP return shot!
    const bool wantEvadeNow     = (u.tookHitRecently || u.order.role == ArmorRole::Evade) &&
                                  !u.order.fallbackTransit && now >= u.evadeCooldownUntil;
    const bool readyToFireApNow = hasArmorLos && (u.fcs.dbgBarrelErrDeg <= 3.0f) && (now >= u.fcs.nextFireAt);
    if (wantEvadeNow) {
        if (readyToFireApNow && u.deferredEvadeAt < 0.0f) {
            u.deferredEvadeAt = now + 1.2f;
        } else if (u.deferredEvadeAt < 0.0f) {
            u.evadeCooldownUntil = now + 10.0f;
            StartEvadeReverse(u, pos, 2.2f, now, stats);
            return;
        }
    }
    u.tookHitRecently = false;
    if (u.deferredEvadeAt >= 0.0f) {
        if (u.order.fallbackTransit) {
            u.deferredEvadeAt = -1.0f;
        } else if (!readyToFireApNow || now >= u.deferredEvadeAt) {
            u.evadeCooldownUntil = now + 10.0f;
            StartEvadeReverse(u, pos, 2.2f, now, stats);
            return;
        }
    }

    // Never enter Engage without a valid main cannon, in TankIgnoreArmor mode, or during lane-block bypass
    if (canEngageArmor) {
        if (u.state != CrewState::Engage) {
            u.state           = CrewState::Engage;
            u.engageLosLostAt = -1.0f;
            u.inOverwatchHalt = false;
            u.aligningHull    = false;
            u.alignRevUntil   = 0.0f;
        }
        return;
    }

    if (u.state == CrewState::Engage) {
        const bool forceExitEngage = !hasMainCannon || cfg.tankIgnoreArmor || (now < u.engageBlockBypassUntil);
        if (forceExitEngage) {
            u.engageLosLostAt = -1.0f;
            if (now < u.engageBlockBypassUntil) {
                u.inBlackCircleHold      = false;
                u.blackCircleEscapeUntil = std::max(u.blackCircleEscapeUntil, now + 8.0f);
                if (u.order.hasAnchorPos && Dist2D(pos, u.order.anchorPos) > 1800.0f) {
                    u.state          = CrewState::Transit;
                    u.navForceReplan = true;
                    u.stuckCheckAt   = now;
                    u.stuckCheckPos  = pos;
                    u.lowSpdStallSec = 0.0f;
                } else {
                    StartEvadeReverse(u, pos, 2.2f, now, stats);
                }
            } else if (u.inBlackCircleHold) {
                u.state             = CrewState::Anchor;
                u.justArrivedAnchor = true;
            } else {
                u.state = (u.order.hasAnchorPos && Dist2D(pos, u.order.anchorPos) > 1800.0f)
                    ? CrewState::Transit : CrewState::Anchor;
            }
            return;
        }
        if (u.engageLosLostAt < 0.0f) u.engageLosLostAt = now;
        if (now - u.engageLosLostAt > 5.0f) {
            u.engageLosLostAt = -1.0f;
            if (u.inBlackCircleHold) {
                u.state             = CrewState::Anchor;
                u.justArrivedAnchor = true;
            } else {
                u.state = (u.order.hasAnchorPos && Dist2D(pos, u.order.anchorPos) > 1800.0f)
                    ? CrewState::Transit : CrewState::Anchor;
            }
        }
        return;
    }

    // Transit <-> Anchor based on Black Circle Hold, Rear Overwatch Fire-Halt, and Director Anchor
    const float dAnchor = u.order.hasAnchorPos ? Dist2D(pos, u.order.anchorPos) : 0.0f;
    const float dObj    = bb.hasObj ? Dist2D(pos, bb.objPos) : 99999.0f;

    if (u.state == CrewState::Transit) {
        if (u.inBlackCircleHold) {
            u.state              = CrewState::Anchor;
            u.justArrivedAnchor  = true;
            u.inOverwatchHalt    = false;
            u.aligningHull       = false;
            u.alignRevUntil      = 0.0f;
            u.alignCooldownUntil = 0.0f;
            u.stuckCount         = 0;
            u.stuckAtAnchor      = false;
            u.lowSpdStallSec     = 0.0f;
            return;
        }

        bool stopForHe = false;
        if (hasMainCannon && u.order.role != ArmorRole::Flank && !u.order.fallbackTransit &&
            u.hasTarget && !u.targetIsArmor) {
            const float dTgt = Dist2D(pos, u.targetPos);
            if (dAnchor <= 3500.0f) {
                stopForHe = (dTgt <= 12000.0f);
            } else if (now >= u.overwatchHaltCooldownUntil) {
                // Rear Overwatch Fire-Halt: stop to hammer visible enemy groups (<=220m) or close self-defense (<=65m)
                stopForHe = (dTgt <= 22000.0f && (u.visibleEnemyInfCount >= 4 || u.targetClusterCount >= 3)) ||
                            (dTgt <= 6500.0f);
            }
        }
        if (dAnchor < 1400.0f || stopForHe) {
            const bool startOverwatch = stopForHe && (dAnchor > 3500.0f);
            u.state              = CrewState::Anchor;
            u.justArrivedAnchor  = true;
            u.aligningHull       = false;
            u.alignRevUntil      = 0.0f;
            u.alignCooldownUntil = 0.0f;
            u.stuckCount         = 0;
            u.stuckAtAnchor      = false;
            u.lowSpdStallSec     = 0.0f;
            if (startOverwatch) {
                u.inOverwatchHalt      = true;
                u.overwatchHaltStartAt = now;
                u.lastOverwatchShotAt  = now;
            } else {
                u.inOverwatchHalt      = false;
            }
        }
    } else { // CrewState::Anchor
        const bool fallbackMove = u.order.fallbackTransit && u.order.hasAnchorPos && (dAnchor > 1600.0f);
        const bool hunterChase  = !cfg.tankIgnoreArmor && hasMainCannon &&
                                  u.order.isHunter && IsValidUObject(u.order.hunterTarget);

        if (u.inBlackCircleHold) {
            // Stay locked inside Black Circle Strongpoint (escape hatch already cleared inBlackCircleHold above)
            if (fallbackMove) {
                u.inBlackCircleHold = false;
                u.inOverwatchHalt   = false;
                u.state             = CrewState::Transit;
                u.justArrivedAnchor = false;
                u.aligningHull      = false;
                u.alignRevUntil     = 0.0f;
                u.navForceReplan    = true;
                u.stuckCheckAt      = now;
                u.stuckCheckPos     = pos;
                u.lowSpdStallSec    = 0.0f;
            }
            return;
        }

        if (u.inOverwatchHalt) {
            const float haltElapsed   = (u.overwatchHaltStartAt >= 0.0f) ? (now - u.overwatchHaltStartAt) : 0.0f;
            const float sinceShot     = (u.lastOverwatchShotAt  >= 0.0f) ? (now - u.lastOverwatchShotAt)  : 0.0f;
            const bool nearObjHarvest = (dObj <= 18000.0f) && (sinceShot < 8.0f) &&
                                        (u.visibleEnemyInfCount >= 3 || u.targetClusterCount >= 3);
            const float maxHaltDur    = nearObjHarvest ? 35.0f : 22.0f;
            const bool owRelease      = (!u.hasTarget && now >= u.heHoldUntil) ||
                                        (sinceShot >= 7.0f && !u.hasTarget) ||
                                        (haltElapsed >= maxHaltDur && dObj > 12000.0f) ||
                                        (u.order.role == ArmorRole::Flank) ||
                                        (u.laneBlockedCount >= 2);
            if (fallbackMove || hunterChase || owRelease) {
                u.inOverwatchHalt = false;
                if (owRelease) {
                    u.overwatchHaltCooldownUntil = now + 12.0f;
                }
                u.state             = CrewState::Transit;
                u.justArrivedAnchor = false;
                u.aligningHull      = false;
                u.alignRevUntil     = 0.0f;
                u.navForceReplan    = true;
                u.stuckCheckAt      = now;
                u.stuckCheckPos     = pos;
                u.lowSpdStallSec    = 0.0f;
            }
            return;
        }

        // Regular Anchor: never jump back to Transit during the HE fire-hold hysteresis window
        const bool heHoldActive        = (u.hasTarget && !u.targetIsArmor) || (now < u.heHoldUntil);
        const bool needMoveToNewAnchor = u.order.hasAnchorPos && (dAnchor > 2200.0f) &&
                                         (u.order.role == ArmorRole::Flank || (!u.hasTarget && !heHoldActive));
        if (fallbackMove || needMoveToNewAnchor || hunterChase) {
            u.state             = CrewState::Transit;
            u.justArrivedAnchor = false;
            u.aligningHull      = false;
            u.alignRevUntil     = 0.0f;
            u.navForceReplan    = true;
            u.stuckCheckAt      = now;
            u.stuckCheckPos     = pos;
            u.lowSpdStallSec    = 0.0f;
        }
    }
}

// ---------------------------------------------------------------------------
// 20Hz Driver Decision Loop (NavMesh Waypoints + Hull Angling + Stuck Recovery)
// ---------------------------------------------------------------------------
void StepDriver20Hz(void* world, void* tank, const FVector& pos, const FQuat& quat,
                    const std::vector<CachedTank>& liveTanks,
                    Stats& stats, TankUnit& u, float now, float drvDt) {
    const auto& bb = DirectorGetBlackboard(u.team);
    const float hullYawDeg = QuatYawDeg(quat);

    // Sample ground flatness + safe ground height for void-fall guard (only 1 trace at 20Hz)
    if (std::fabs(u.lastFwdSpd) < 1200.0f) {
        FHitResult_UE425 gh{};
        if (LineTraceSimple(world, { pos.X, pos.Y, pos.Z + 140.0f }, { pos.X, pos.Y, pos.Z - 260.0f }, tank, nullptr, &gh) &&
            (gh.Flags & 1u) != 0) {
            u.lastGroundNormZ = gh.ImpactNormal.Z;
            if (gh.ImpactNormal.Z > 0.85f) {
                u.lastSafePos = { pos.X, pos.Y, gh.ImpactPoint.Z };
                u.hasSafePos  = true;
            }
        }
    }

    // Relative-Z void-fall safety rescue (prevents PhysX terrain fall-through)
    if (u.hasSafePos && pos.Z < u.lastSafePos.Z - 1200.0f && (now - u.lastRescueAt) > 2.0f) {
        u.lastRescueAt = now;
        const FVector rescue{ u.lastSafePos.X, u.lastSafePos.Y, u.lastSafePos.Z + 120.0f };
        TeleportActor(tank, rescue);
        SetCachedBrake(u, rescue, now, drvDt);
        if (auto logFn = PlatformGetLogFn()) {
            logFn("HLLTank void-rescue: team=%u -> (%.0f,%.0f,%.0f)", u.team, rescue.X, rescue.Y, rescue.Z);
        }
        return;
    }

    // Stationary Combat States: Anchor & Engage -> Dedicated AlignHull phase + Gear 0 Brake!
    if (u.state == CrewState::Anchor || u.state == CrewState::Engage) {
        // HE Fire-Hold: completely forbid AlignHull while aiming/firing/holding HE or suppressing strongpoint
        const bool suppressAlignForHe = (u.hasTarget && !u.targetIsArmor) || (now < u.heHoldUntil) || u.hasSuppressPt;
        // AP Duel Hold: suppress AlignHull whenever engaged in AP duel with turret within 25 deg (regardless of nextFireAt)
        const bool suppressAlignForAp = (u.state == CrewState::Engage && u.hasTarget && u.targetIsArmor &&
                                         u.fcs.dbgBarrelErrDeg <= 25.0f);

        // Resolve desired watchYaw (active target -> order.watchPos -> bb.watchPos -> objPos)
        float watchYawDeg = hullYawDeg;
        bool  hasWatchYaw = false;
        if (u.hasTarget && u.targetIsArmor) {
            const float dx = u.targetPos.X - pos.X, dy = u.targetPos.Y - pos.Y;
            if (dx * dx + dy * dy > 400.0f * 400.0f) {
                watchYawDeg = std::atan2(dy, dx) * kRadDeg;
                hasWatchYaw = true;
            }
        } else if (u.order.hasWatchPos) {
            watchYawDeg = u.order.watchYawDeg;
            hasWatchYaw = true;
        } else if (bb.hasWatchPos) {
            const float dx = bb.watchPos.X - pos.X, dy = bb.watchPos.Y - pos.Y;
            watchYawDeg = (dx * dx + dy * dy > 400.0f * 400.0f) ? (std::atan2(dy, dx) * kRadDeg) : bb.watchYawDeg;
            hasWatchYaw = true;
        } else if (bb.hasObj) {
            const float dx = bb.objPos.X - pos.X, dy = bb.objPos.Y - pos.Y;
            if (dx * dx + dy * dy > 400.0f * 400.0f) {
                watchYawDeg = std::atan2(dy, dx) * kRadDeg;
                hasWatchYaw = true;
            }
        }

        // Lowered terrain normal gate: 0.78f (was 0.90f!)
        if (suppressAlignForHe || suppressAlignForAp || u.lastGroundNormZ < 0.78f || !hasWatchYaw) {
            u.aligningHull  = false;
            u.alignRevUntil = 0.0f;
            if (!hasWatchYaw || u.lastGroundNormZ < 0.78f) u.justArrivedAnchor = false;
        } else {
            const float watchErr = std::fabs(WrapDeg(hullYawDeg - watchYawDeg));
            // Black Circle Hold suppresses routine AlignHull unless idle & rear-exposed >75 deg;
            // normal idle non-combat AlignHull threshold widened to 40 deg (360 deg turret is much faster!)
            const bool needAlign = u.inBlackCircleHold
                ? (!u.hasTarget && now >= u.heHoldUntil && watchErr > 75.0f)
                : (watchErr > 40.0f);
            if (!u.aligningHull && now >= u.alignCooldownUntil && needAlign) {
                // Natural diamond angle (±20 deg, within ±22 deg of watchYaw)
                const float candPlus  = WrapDeg(watchYawDeg + 20.0f);
                const float candMinus = WrapDeg(watchYawDeg - 20.0f);
                u.alignGoalYawDeg  = (std::fabs(WrapDeg(candPlus - hullYawDeg)) <= std::fabs(WrapDeg(candMinus - hullYawDeg)))
                    ? candPlus : candMinus;
                u.aligningHull     = true;
                u.alignUntil       = now + 9.0f; // 9.0s pivot budget (removed broken 2.4s cutoff!)
                u.alignLastYawDeg  = hullYawDeg;
                u.alignYawStallSec = 0.0f;
                u.alignRevUntil    = 0.0f;
            } else if (!u.aligningHull && watchErr <= 40.0f) {
                u.justArrivedAnchor = false;
            }
        }

        if (u.aligningHull) {
            u.lowSpdStallSec = 0.0f; // Never trigger EVD during hull pivot!
            const float watchErrNow = hasWatchYaw ? std::fabs(WrapDeg(hullYawDeg - watchYawDeg)) : 0.0f;
            if (watchErrNow <= 24.0f) {
                // Settled within ±24 deg -> gear 0 + full brake!
                u.aligningHull       = false;
                u.alignRevUntil      = 0.0f;
                u.justArrivedAnchor  = false;
                u.alignCooldownUntil = now + 2.0f;
            } else if (now >= u.alignUntil) {
                u.aligningHull       = false;
                u.alignRevUntil      = 0.0f;
                u.justArrivedAnchor  = false;
                u.alignCooldownUntil = now + 4.0f;
            } else if (now < u.alignRevUntil) {
                // Brief 1.0s reverse-steer 3-point turn without leaving anchor
                u.curSteer     = u.alignRevSteer;
                u.curThrottle  = 0.85f;
                u.curGear      = -1;
                u.cmdSteer     = u.curSteer;
                u.cmdThrottle  = u.curThrottle;
                u.cmdBrake     = 0.0f;
                u.cmdHandbrake = 0.0f;
                u.cmdGear      = -1;
                u.cmdPark      = 0;
                u.alignLastYawDeg  = hullYawDeg;
                u.alignYawStallSec = 0.0f;
                WakePhysxTankIfAsleep(tank, pos, u.lastFwdSpd, u.lastRpm, u.curThrottle, u.lastWakeAt, now);
                return;
            } else {
                // Check yaw progress -> if stalled >2.5s, trigger 1.0s reverse-steer 3-point turn!
                if (std::fabs(WrapDeg(hullYawDeg - u.alignLastYawDeg)) > 1.8f) {
                    u.alignLastYawDeg  = hullYawDeg;
                    u.alignYawStallSec = 0.0f;
                } else {
                    u.alignYawStallSec += drvDt;
                }
                const float remErr = WrapDeg(u.alignGoalYawDeg - hullYawDeg);
                if (u.alignYawStallSec > 2.5f) {
                    u.alignRevUntil    = now + 1.0f;
                    u.alignRevSteer    = (remErr >= 0.0f) ? -0.55f : 0.55f;
                    u.alignYawStallSec = 0.0f;
                    u.alignLastYawDeg  = hullYawDeg;
                    u.curSteer         = u.alignRevSteer;
                    u.curThrottle      = 0.85f;
                    u.curGear          = -1;
                    u.cmdSteer         = u.curSteer;
                    u.cmdThrottle      = u.curThrottle;
                    u.cmdBrake         = 0.0f;
                    u.cmdHandbrake     = 0.0f;
                    u.cmdGear          = -1;
                    u.cmdPark          = 0;
                    WakePhysxTankIfAsleep(tank, pos, u.lastFwdSpd, u.lastRpm, u.curThrottle, u.lastWakeAt, now);
                    return;
                }
                u.curSteer     = (remErr >= 0.0f) ? 0.78f : -0.78f;
                u.curThrottle  = 0.72f;
                u.curGear      = 1;
                u.cmdSteer     = u.curSteer;
                u.cmdThrottle  = u.curThrottle;
                u.cmdBrake     = 0.0f;
                u.cmdHandbrake = 0.0f;
                u.cmdGear      = 1;
                u.cmdPark      = 0;
                WakePhysxTankIfAsleep(tank, pos, u.lastFwdSpd, u.lastRpm, u.curThrottle, u.lastWakeAt, now);
                return;
            }
        }

        SetCachedBrake(u, pos, now, drvDt);
        return;
    }

    // Request single-tile NavMesh focus ONLY when moving AND displaced >16m!
    if (!u.hasFocusPos || Dist2D(pos, u.lastFocusPos) > 1600.0f) {
        u.lastFocusPos = pos;
        u.hasFocusPos  = true;
        HLLNav::RequestTileFocusSingle({ pos.X, pos.Y, pos.Z });
    }

    // Evade State: clean straight-back reverse (|steer| <= 0.20, no circle loops!)
    if (u.state == CrewState::Evade) {
        u.curSteer     = ClampF(u.evadeSteer, -0.20f, 0.20f);
        u.curThrottle  = 1.0f;
        u.curGear      = -1;
        u.cmdSteer     = u.curSteer;
        u.cmdThrottle  = 1.0f;
        u.cmdBrake     = 0.0f;
        u.cmdHandbrake = 0.0f;
        u.cmdGear      = -1;
        u.cmdPark      = 0;
        WakePhysxTankIfAsleep(tank, pos, u.lastFwdSpd, u.lastRpm, 1.0f, u.lastWakeAt, now);
        return;
    }

    // Transit State: follow Recast wide-body waypoints (allowVaultLinks=false)
    // Always clear any leftover Anchor hull-alignment latch so Transit stuckEsc/unstuckHops are never suppressed!
    u.aligningHull      = false;
    u.alignRevUntil     = 0.0f;
    u.justArrivedAnchor = false;
    FVector goal = u.order.hasAnchorPos ? u.order.anchorPos : (bb.hasEscort ? bb.escortPos : bb.objPos);
    if (u.order.isHunter && IsValidUObject(u.order.hunterTarget)) {
        FVector hpos{}; FQuat hq{};
        if (GetActorLocationAndQuat(u.order.hunterTarget, hpos, hq)) {
            const float hang = std::atan2(pos.Y - hpos.Y, pos.X - hpos.X) + 0.55f * u.escapeSign;
            goal = { hpos.X + std::cos(hang) * 9500.0f, hpos.Y + std::sin(hang) * 9500.0f, hpos.Z };
        }
    }

    const float distToGoal   = Dist2D(pos, goal);
    const float directYawDeg = std::atan2(goal.Y - pos.Y, goal.X - pos.X) * kRadDeg;

    // Replan Recast wide-body waypoints every 4.0s or on anchor change
    const bool goalShifted = !u.hasNavPathGoal || Dist2D(goal, u.navPathGoal) > 1500.0f;
    if (now >= u.nextNavReplanAt || ((u.navForceReplan || goalShifted) && now >= (u.nextNavReplanAt - 3.2f))) {
        const int nPts = HLLNav::FindPathWaypoints({ pos.X, pos.Y, pos.Z }, { goal.X, goal.Y, goal.Z },
                                                   u.navPath, 24, false /* allowVaultLinks=false */);
        u.navForceReplan = false;
        u.navPathGoal    = goal;
        u.hasNavPathGoal = true;
        bool acceptPath  = false;
        if (nPts >= 2) {
            const FVector endWp{ u.navPath[nPts - 1].X, u.navPath[nPts - 1].Y, u.navPath[nPts - 1].Z };
            // Discard useless short partial paths on unbaked tiles whose endpoint sits near the tank
            // (prevents Gear-1 turning-circle orbiting around a nearby tile edge!)
            const bool reachesFarEnough = (Dist2D(pos, endWp) >= 1400.0f) || (distToGoal <= 2000.0f);
            const bool makesProgress    = (Dist2D(endWp, goal) < distToGoal - 300.0f) || (distToGoal <= 2000.0f);
            acceptPath = reachesFarEnough && makesProgress;
        }
        if (acceptPath) {
            u.navPathCount = nPts;
            u.navPathIdx   = 1;
            while (u.navPathIdx + 1 < u.navPathCount &&
                   Dist2D(pos, { u.navPath[u.navPathIdx].X, u.navPath[u.navPathIdx].Y, u.navPath[u.navPathIdx].Z }) < 900.0f) {
                u.navPathIdx++;
            }
            u.nextNavReplanAt = now + 4.0f;
        } else {
            u.navPathCount    = 0;
            u.navPathIdx      = 0;
            u.nextNavReplanAt = now + 2.5f;
        }
    }

    // 12..18m lookahead along Recast waypoint path
    float navYawDeg = directYawDeg;
    if (u.navPathCount >= 2 && u.navPathIdx < u.navPathCount) {
        const int maxProbe = std::min(u.navPathCount - 1, u.navPathIdx + 3);
        for (int k = maxProbe; k >= u.navPathIdx; --k) {
            const FVector wp{ u.navPath[k].X, u.navPath[k].Y, u.navPath[k].Z };
            if (Dist2D(pos, wp) < 900.0f) {
                u.navPathIdx = std::min(u.navPathCount - 1, k + 1);
                break;
            }
        }
        const FVector lastWp{ u.navPath[u.navPathCount - 1].X, u.navPath[u.navPathCount - 1].Y, u.navPath[u.navPathCount - 1].Z };
        if (Dist2D(pos, lastWp) < 1200.0f && distToGoal > 2000.0f) {
            // Reached edge of partial NavMesh -> drop stale chain and drive direct until new tiles stream in
            u.navPathCount   = 0;
            u.navPathIdx     = 0;
            u.navForceReplan = true;
        } else {
            const float lookaheadCm = ClampF(1200.0f + std::fabs(u.lastFwdSpd) * 1.2f, 1200.0f, 1800.0f);
            FVector prevPt = pos, lookPt = lastWp;
            float accum = 0.0f;
            for (int k = u.navPathIdx; k < u.navPathCount; ++k) {
                const FVector curPt{ u.navPath[k].X, u.navPath[k].Y, u.navPath[k].Z };
                const float segLen = Dist2D(prevPt, curPt);
                if (accum + segLen >= lookaheadCm && segLen > 1.0f) {
                    const float frac = ClampF((lookaheadCm - accum) / segLen, 0.0f, 1.0f);
                    lookPt = {
                        prevPt.X + (curPt.X - prevPt.X) * frac,
                        prevPt.Y + (curPt.Y - prevPt.Y) * frac,
                        prevPt.Z + (curPt.Z - prevPt.Z) * frac
                    };
                    break;
                }
                accum += segLen;
                prevPt = curPt;
                lookPt = curPt;
            }
            if (Dist2D(pos, lookPt) > 120.0f) {
                // Recast waypoint lateral width nudge: keep 3.9m wide hull centered away from walls/doorways
                const float segDx  = lookPt.X - pos.X;
                const float segDy  = lookPt.Y - pos.Y;
                const float segLen = std::hypot(segDx, segDy);
                if (segLen > 120.0f) {
                    const float px = -segDy / segLen;
                    const float py =  segDx / segLen;
                    const float lz = lookPt.Z + 95.0f;
                    FHitResult_UE425 hitR{}, hitL{};
                    const bool blkR = LineTraceSimple(world, { lookPt.X, lookPt.Y, lz },
                                                      { lookPt.X + px * 240.0f, lookPt.Y + py * 240.0f, lz },
                                                      tank, nullptr, &hitR) &&
                                      (hitR.Flags & 1u) != 0 && hitR.ImpactNormal.Z < 0.68f;
                    const bool blkL = LineTraceSimple(world, { lookPt.X, lookPt.Y, lz },
                                                      { lookPt.X - px * 240.0f, lookPt.Y - py * 240.0f, lz },
                                                      tank, nullptr, &hitL) &&
                                      (hitL.Flags & 1u) != 0 && hitL.ImpactNormal.Z < 0.68f;
                    if (blkR && !blkL) {
                        lookPt.X -= px * 180.0f;
                        lookPt.Y -= py * 180.0f;
                    } else if (blkL && !blkR) {
                        lookPt.X += px * 180.0f;
                        lookPt.Y += py * 180.0f;
                    }
                }
                navYawDeg = std::atan2(lookPt.Y - pos.Y, lookPt.X - pos.X) * kRadDeg;
            }
        }
    }

    // Local wide-track obstacle & friendly-tank avoidance (4Hz): dynamic 9-22m lookahead + 9-sector scored detour
    float desiredYawDeg = navYawDeg;
    if (now >= u.nextObsCheckAt) {
        u.nextObsCheckAt = now + 0.25f;
        const float lookCm = ClampF(900.0f + std::fabs(u.lastFwdSpd) * 1.45f, 900.0f, 2200.0f);
        bool detourBroken = false;
        if (u.hasDetour && now < u.detourUntil) {
            if (!IsCandidateLaneClear(world, tank, pos, quat, u.detourYawDeg, 900.0f) ||
                IsTankBlockingLane(tank, pos, u.detourYawDeg, 900.0f, liveTanks)) {
                u.hasDetour      = false;
                u.navForceReplan = true;
                detourBroken     = true;
            }
        } else if (u.hasDetour) {
            u.hasDetour = false;
        }
        const bool aheadBlocked = !IsLaneClear(world, tank, pos, quat, hullYawDeg, lookCm) ||
                                  IsTankBlockingLane(tank, pos, hullYawDeg, lookCm, liveTanks);
        bool ahead14mBlocked = aheadBlocked;
        if (!aheadBlocked && lookCm < 1400.0f) {
            ahead14mBlocked = !IsCandidateLaneClear(world, tank, pos, quat, hullYawDeg, 1400.0f) ||
                              IsTankBlockingLane(tank, pos, hullYawDeg, 1400.0f, liveTanks);
        }
        if (ahead14mBlocked) {
            SetObsSlow(tank, now + 0.35f);
        }

        if ((!u.hasDetour && aheadBlocked) || detourBroken) {
            static constexpr float kFanDeg[9] = { 0.0f, 22.0f, -22.0f, 45.0f, -45.0f, 72.0f, -72.0f, 105.0f, -105.0f };
            float bestYaw   = navYawDeg;
            float bestScore = -1e30f;
            bool  found     = false;
            for (float offDeg : kFanDeg) {
                const float signedOff = offDeg * u.escapeSign;
                const float cyaw      = WrapDeg(navYawDeg + signedOff);

                // Tank proximity check & soft penalty along sector
                float tankProxPen = 0.0f;
                bool  tankHardBlk = false;
                const float crad  = cyaw * kDegRad;
                const float cfx   = std::cos(crad), cfy = std::sin(crad);
                for (const auto& ot : liveTanks) {
                    if (ot.actor == tank) continue;
                    const float dx    = ot.pos.X - pos.X;
                    const float dy    = ot.pos.Y - pos.Y;
                    const float along = dx * cfx + dy * cfy;
                    if (along > 0.0f && (dx * dx + dy * dy) < (450.0f * 450.0f)) { tankHardBlk = true; break; }
                    if (along > 180.0f && along < 1600.0f) {
                        const float perp = std::fabs(dx * (-cfy) + dy * cfx);
                        if (perp < 450.0f && along < 1050.0f) { tankHardBlk = true; break; }
                        if (perp < 700.0f) {
                            tankProxPen += (1600.0f - along) * 1.2f;
                        }
                    }
                }
                if (tankHardBlk) continue;

                float clearDepthCm = 0.0f;
                if (IsCandidateLaneClear(world, tank, pos, quat, cyaw, 900.0f)) {
                    clearDepthCm = 900.0f;
                    if (IsCandidateLaneClear(world, tank, pos, quat, cyaw, 1600.0f)) {
                        clearDepthCm = 1600.0f;
                    }
                } else {
                    continue;
                }

                const float sc = std::cos(signedOff * kDegRad) * 2000.0f + clearDepthCm * 1.1f - tankProxPen;
                if (sc > bestScore) {
                    bestScore = sc;
                    bestYaw   = cyaw;
                    found     = true;
                }
            }
            if (found) {
                u.hasDetour    = true;
                u.detourYawDeg = bestYaw;
                u.detourUntil  = now + 4.0f;
            } else if (now >= u.detourEvadeCooldownUntil) {
                u.detourEvadeCooldownUntil = now + 5.0f;
                u.escSignTries++;
                if ((u.escSignTries & 1) == 0) u.escapeSign = -u.escapeSign;
                PickCommittedDetour(world, tank, pos, quat, navYawDeg, 5.0f, liveTanks, u, now);
            }
        }
    }
    if (u.hasDetour && now < u.detourUntil) desiredYawDeg = u.detourYawDeg;

    // Smooth PD Steering + PhysX 2.0 km/h breakaway rule + Clean Automatic Gearbox (G1..G4)
    const float errDeg = WrapDeg(desiredYawDeg - hullYawDeg);
    u.lastErrDeg = errDeg;
    const float absErr = std::fabs(errDeg);
    const float absSpd = std::fabs(u.lastFwdSpd);

    float targetSteer = 0.0f;
    // Turn-direction hysteresis prevents +/-180 deg wrapping from slam-flipping steer in donuts
    float steerErrDeg = errDeg;
    if (absErr > 110.0f) {
        if (u.turnSign == 0) u.turnSign = (errDeg >= 0.0f) ? 1 : -1;
        steerErrDeg = static_cast<float>(u.turnSign) * absErr;
    } else if (absErr < 35.0f) {
        u.turnSign = 0;
    }
    if (absErr > 4.5f) {
        const float signedErr = (steerErrDeg > 0.0f) ? (steerErrDeg - 3.5f) : (steerErrDeg + 3.5f);
        targetSteer = ClampF(signedErr * 0.024f - u.filtYawRate * 0.015f, -0.85f, 0.85f);
    } else {
        targetSteer = ClampF(-u.filtYawRate * 0.012f, -0.22f, 0.22f);
    }
    // Anti-donut shaping: avoid redline Gear-1 track-lock spinouts
    if (absSpd < 70.0f) {
        targetSteer = ClampF(targetSteer, -0.35f, 0.35f);
    } else if (u.curGear <= 1 && absErr > 50.0f) {
        targetSteer = ClampF(targetSteer, -0.58f, 0.58f);
    }
    u.curSteer += ClampF(targetSteer - u.curSteer, -1.8f * drvDt, 1.8f * drvDt);

    const bool obsSlow = IsObsSlowActive(tank, now);

    int32_t wantGear = std::max(1, u.curGear);
    if (absErr > 42.0f && absSpd < 240.0f) {
        wantGear = 1;
    } else if (now - u.lastShiftAt >= 0.80f) {
        if      (wantGear == 1 && u.lastFwdSpd > 145.0f) wantGear = 2;
        else if (wantGear == 2 && u.lastFwdSpd > 290.0f) wantGear = 3;
        else if (wantGear == 2 && u.lastFwdSpd < 90.0f)  wantGear = 1;
        else if (wantGear == 3 && u.lastFwdSpd > 440.0f) wantGear = 4;
        else if (wantGear == 3 && u.lastFwdSpd < 215.0f) wantGear = 2;
        else if (wantGear == 4 && u.lastFwdSpd < 355.0f) wantGear = 3;
    }
    if (obsSlow && wantGear > 2) wantGear = 2;
    if (wantGear != u.curGear) {
        u.curGear     = wantGear;
        u.lastShiftAt = now;
    }

    // Crisp launch torque (<85 cm/s) + proactive obstacle speed cap + controlled Gear-1 turn throttle
    float targetThrottle = 1.0f;
    if (absSpd > 140.0f && distToGoal < 2600.0f) targetThrottle = 0.65f;
    else if (u.curGear <= 1 && absErr > 55.0f && absSpd > 85.0f) targetThrottle = 0.62f;
    else if (absSpd > 160.0f && absErr > 35.0f)  targetThrottle = 0.88f;
    if (obsSlow) targetThrottle = std::min(targetThrottle, 0.55f);
    if (absSpd < 45.0f && targetThrottle >= 0.95f) {
        u.curThrottle = 1.0f;
    } else {
        u.curThrottle += ClampF(targetThrottle - u.curThrottle, -3.5f * drvDt, 3.5f * drvDt);
    }

    // Track net-displacement stall telemetry & rolling 60s accumulated stall
    if (u.consecHops > 0 && Dist2D(pos, u.lastHopPos) >= 1800.0f) {
        u.consecHops = 0;
    }
    if (u.requestRedeploy && HasClearedRedeployMark(tank, pos, 3000.0f)) {
        u.requestRedeploy  = false;
        u.cumStall60Sec    = 0.0f;
        u.cumStallWindowAt = now;
        ClearRedeployMark(tank);
    }
    if (u.cumStallWindowAt < 0.0f || (now - u.cumStallWindowAt) >= 60.0f) {
        u.cumStallWindowAt = now;
        u.cumStall60Sec    = 0.0f;
    }
    if (!u.hasStallRef || Dist2D(pos, u.stallStartPos) >= 450.0f) {
        u.stallStartPos = pos;
        u.hasStallRef   = true;
        u.stallSec      = 0.0f;
    } else {
        u.stallSec += drvDt;
        if (u.stallSec > stats.maxStallSec) stats.maxStallSec = u.stallSec;
    }

    // Stuck / EVD gate: trigger on low-speed stall (<40 cm/s for >=2.6s), high-center, OR
    // net-displacement donut (<4.5m in 8.0s even at 90..140 cm/s) — never during hull pivot turn!
    if (!u.aligningHull && absSpd < 40.0f && u.curThrottle > 0.3f) {
        u.lowSpdStallSec += drvDt;
    } else {
        u.lowSpdStallSec = 0.0f;
    }
    if (!u.aligningHull && absSpd < 15.0f && u.lastRpm > 1800.0f && u.curThrottle > 0.5f) {
        u.highCenterSec += drvDt;
    } else {
        u.highCenterSec = 0.0f;
    }
    if (!u.aligningHull && (u.lowSpdStallSec >= 1.0f || u.highCenterSec >= 1.0f || u.stallSec >= 3.5f)) {
        u.cumStall60Sec += drvDt;
    }
    if (u.consecHops >= 2 || u.cumStall60Sec >= 25.0f) {
        if (!u.requestRedeploy) SetRedeployMark(tank, pos);
        u.requestRedeploy = true;
    }
    if (u.stuckCheckAt < 0.0f) {
        u.stuckCheckAt  = now;
        u.stuckCheckPos = pos;
    }
    if (u.progressAt < 0.0f) {
        u.progressAt  = now;
        u.progressPos = pos;
    }

    bool stalledNow     = false;
    bool highCenterTrap = false;
    if (now >= u.evadeCooldownUntil) {
        if (!u.aligningHull && u.highCenterSec >= 2.6f) {
            stalledNow       = true;
            highCenterTrap   = true;
            u.highCenterSec  = 0.0f;
            u.lowSpdStallSec = 0.0f;
            u.stuckCheckAt   = now;
            u.stuckCheckPos  = pos;
        } else if (!u.aligningHull && u.lowSpdStallSec >= 2.6f) {
            stalledNow       = true;
            u.lowSpdStallSec = 0.0f;
            u.stuckCheckAt   = now;
            u.stuckCheckPos  = pos;
        } else if (!u.aligningHull && u.stallSec >= 8.0f) {
            // Caught in tight 3m donut/orbit (<4.5m net displacement over 8.0s): force break-out recovery!
            stalledNow       = true;
            u.stallStartPos  = pos;
            u.stallSec       = 0.0f;
            u.turnSign       = 0;
            u.navPathCount   = 0;
            u.navPathIdx     = 0;
            u.navForceReplan = true;
            u.stuckCheckAt   = now;
            u.stuckCheckPos  = pos;
        }
    }
    if (now - u.stuckCheckAt >= 3.5f) {
        if (Dist2D(pos, u.stuckCheckPos) >= 150.0f && Dist2D(pos, u.progressPos) >= 950.0f) {
            u.stuckCount   = 0;
            u.escSignTries = 0;
        }
        u.stuckCheckAt  = now;
        u.stuckCheckPos = pos;
    }
    if (now - u.progressAt >= 10.0f) {
        if (Dist2D(pos, u.progressPos) >= 750.0f) {
            u.stuckCount   = 0;
            u.escSignTries = 0;
        }
        u.progressAt  = now;
        u.progressPos = pos;
    }

    if (stalledNow && now >= u.evadeCooldownUntil) {
        u.stuckCount += highCenterTrap ? 2 : 1;
        stats.stuckEscapes++;

        float hp[3] = {};
        const bool  hasHuman       = HLLAI::GetHumanPosition(hp);
        const float distHuman      = hasHuman ? std::hypot(hp[0] - pos.X, hp[1] - pos.Y) : 999999.0f;
        const int   nudgeThreshold = (distHuman < 3500.0f) ? 3 : 2;

        if (u.stuckCount < nudgeThreshold) {
            u.escSignTries++;
            if (u.escSignTries > 2) {
                u.escapeSign   = -u.escapeSign;
                u.escSignTries = 1;
            }
            u.evadeCooldownUntil = now + 4.5f;
            StartEvadeReverse(u, pos, 2.2f, now, stats);
            PickCommittedDetour(world, tank, pos, quat, navYawDeg, 5.5f, liveTanks, u, now);
            return;
        }

        if (TryUnwedgeTank(world, tank, pos, quat, goal, directYawDeg, liveTanks, hasHuman, hp, u, stats, now)) {
            if (u.consecHops >= 2) {
                if (!u.requestRedeploy) SetRedeployMark(tank, u.lastHopPos);
                u.requestRedeploy = true;
                u.stuckAtAnchor   = true;
                DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
            }
            return;
        }

        // Un-wedge found no spot yet -> escalate ring tier & back out straight with 4.5s cooldown
        u.stuckCount = nudgeThreshold;
        if (u.consecHops < 3) u.consecHops++;
        if (u.consecHops >= 2) {
            if (!u.requestRedeploy) SetRedeployMark(tank, pos);
            u.requestRedeploy = true;
        }
        u.escapeSign = -u.escapeSign;
        u.evadeCooldownUntil = now + 4.5f;
        StartEvadeReverse(u, pos, 2.2f, now, stats);
        PickCommittedDetour(world, tank, pos, quat, navYawDeg, 5.5f, liveTanks, u, now);
        return;
    }

    WakePhysxTankIfAsleep(tank, pos, u.lastFwdSpd, u.lastRpm, u.curThrottle, u.lastWakeAt, now);

    u.cmdSteer     = u.curSteer;
    u.cmdThrottle  = u.curThrottle;
    u.cmdBrake     = 0.0f;
    u.cmdHandbrake = 0.0f;
    u.cmdGear      = u.curGear;
    u.cmdPark      = 0;
}

} // namespace

// ---------------------------------------------------------------------------
// Public Crew API
// ---------------------------------------------------------------------------
TankDirectorFeedback BuildUnitFeedback(void* tank, const FVector& pos, const TankUnit& u) {
    TankDirectorFeedback fb{};
    fb.tankActor        = tank;
    fb.team             = u.team;
    fb.pos              = pos;
    float pMax = 20.0f;
    ReadTankPitchLimits(tank, fb.pitchMinDeg, pMax);
    fb.noShotSec        = u.noShotSec;
    fb.laneBlockedCount = u.laneBlockedCount;
    fb.tookHitRecently  = u.tookHitRecently;
    fb.stuckAtAnchor    = u.stuckAtAnchor;
    fb.hasEnemyArmorLos = (u.hasTarget && u.targetIsArmor);
    fb.hasEnemyInArc    = u.hasEnemyInArc;
    fb.engagedEnemyTank = fb.hasEnemyArmorLos ? u.targetActor : nullptr;
    fb.curAnchorIdx     = u.order.anchorIdx;
    fb.hasCrew          = u.hasDriverBot || u.hasGunnerBot;
    fb.consecHops       = u.consecHops;
    fb.stallSec         = u.stallSec;
    fb.fwdSpeedCms      = u.lastFwdSpd;
    fb.crewState        = static_cast<uint8_t>(u.state);
    fb.hasMainCannon    = IsValidUObject(u.audio.audioCannonPtr);
    fb.requestRedeploy  = u.requestRedeploy;
    return fb;
}

void StepUnitCommanderAndDriver(void* world, void* gameState, void* tank,
                                const TankSeatInfo& seats,
                                const FVector& pos, const FQuat& quat,
                                const std::vector<CachedTank>& liveTanks,
                                const Config& cfg, Stats& stats,
                                TankUnit& u, float now, float dt) {
    // Pull latest order from Armored Battle Director
    u.order = DirectorGetOrder(tank, u.team, pos);

    // Track incoming tank damage via ArmourHealth
    uint32_t curHull = 0, curTotal = 0;
    if (ReadTankHealth(tank, curHull, curTotal)) {
        if (u.hasLastHp && curTotal + 1 < u.lastTotalHp) {
            u.tookHitRecently = true;
        }
        u.lastTotalHp = curTotal;
        u.hasLastHp   = true;
    }

    // Resolve any pending AP/HE shot confirmation
    ResolvePendingShot(tank, u, stats, now);

    const bool hasMainCannon = IsValidUObject(seats.mainCannon);

    // Run Commander target acquisition (4Hz AP / 2.5Hz HE) when gunner & valid main cannon are present
    if (seats.hasGunnerBot && IsValidUObject(seats.turretComp) && hasMainCannon) {
        EnsureTurretSeatBound(tank, seats.gunnerSeat, seats.turretComp, u.seatRepPrimed);
        EnsureShellProfileResolved(tank, seats.mainCannon, u.team, u.shells);
        KeepTankMeshBonesLive(tank, seats.mainCannon);
        StepCommander(world, gameState, tank, pos, quat, liveTanks, cfg, u, now, dt);
    } else if (!hasMainCannon) {
        u.hasTarget     = false;
        u.targetActor   = nullptr;
        u.targetIsArmor = false;
        u.hasSuppressPt = false;
    }

    // Driver: handle human override & 20Hz navigation + 60Hz PhysX feed
    if (!seats.hasDriverBot || !IsValidUObject(seats.tm)) {
        ReleaseAiDriverOverride(seats.tm, u.lastAiDriverCtrl);
        u.lastHoldHuman = false;
        return;
    }

    SetAiDriverOverride(seats.tm, seats.driverBot, u.lastAiDriverCtrl);
    EnsureTankEngineStarted(tank, seats.tm, seats.driverBot, u.lastDriverBot, u.enginePrimed, now);

    // Update hull yaw-rate & speed telemetry every frame (cheap scalar reads, needed for FCS steady gate!)
    const float hullYawDeg = QuatYawDeg(quat);
    if (u.hasPrevYaw && dt > 0.001f) {
        const float instRate = ClampF(WrapDeg(hullYawDeg - u.prevHullYawDeg) / dt, -90.0f, 90.0f);
        u.filtYawRate = u.filtYawRate * 0.75f + instRate * 0.25f;
    }
    u.prevHullYawDeg = hullYawDeg;
    u.hasPrevYaw     = true;

    ReadTankDriveTelemetry(seats.tm, u.lastFwdSpd, u.lastRpm, u.dbgRawGear);
    if (std::fabs(u.lastFwdSpd) < 1600.0f && std::fabs(u.lastFwdSpd) > stats.maxFwdSpeedCms) {
        stats.maxFwdSpeedCms = std::fabs(u.lastFwdSpd);
    }
    if (u.lastRpm > stats.maxEngineRpm) stats.maxEngineRpm = u.lastRpm;

    // STRICT Human Gunner / Commander Hold-Still Rule
    if (seats.humanInGunOrCmd) {
        u.lastHoldHuman = true;
        u.aligningHull  = false;
        u.alignRevUntil = 0.0f;
        stats.humanHoldBrakes++;
        SetCachedBrake(u, pos, now, dt);
        ApplyFullTankBrake(seats.tm);
        return;
    }
    u.lastHoldHuman = false;

    // 4-State Machine transition check (force immediate driver tick on any state transition!)
    const CrewState prevState = u.state;
    UpdateCrewStateMachine(tank, pos, hasMainCannon, cfg, u, stats, now, dt);
    if (u.state != prevState) {
        u.nextDriverTickAt = now;
    }

    // 20Hz Driver control step (staggered by slotIdx)
    if (now >= u.nextDriverTickAt) {
        const float drvDt = (u.lastDriverTickAt > 0.0f) ? ClampF(now - u.lastDriverTickAt, 0.01f, 0.25f) : 0.05f;
        u.lastDriverTickAt = now;
        u.nextDriverTickAt = now + 0.05f;
        StepDriver20Hz(world, tank, pos, quat, liveTanks, stats, u, now, drvDt);
    }

    // 60Hz PhysX feed using cached 20Hz drive command (<1us!)
    ApplyTankDriveInputs(seats.tm, u.cmdSteer, u.cmdThrottle, u.cmdBrake, u.cmdHandbrake, u.cmdGear, u.cmdPark);
}

void StepUnitGunner(void* world, void* gameState, void* tank,
                    const TankSeatInfo& seats,
                    const FVector& pos, const FQuat& quat,
                    const Config& cfg, Stats& stats,
                    TankUnit& u, float now, float dt) {
    if (!seats.hasGunnerBot || !IsValidUObject(seats.turretComp)) return;

    const auto& bb = DirectorGetBlackboard(u.team);

    FcsTargetInput tgt{};
    const bool heQuiet12s = (u.heHoldUntil <= 0.0f) || (now >= u.heHoldUntil + 8.5f);
    tgt.tankIgnoreArmor   = cfg.tankIgnoreArmor;
    tgt.preferHeStandby   = cfg.tankIgnoreArmor || (now < u.heHoldUntil);
    tgt.allowIdleApSwap   = !cfg.tankIgnoreArmor && heQuiet12s &&
                            (u.state == CrewState::Transit || u.noShotSec > 12.0f);
    if (u.hasTarget && (!cfg.tankIgnoreArmor || !u.targetIsArmor)) {
        tgt.hasTarget       = true;
        tgt.isArmor         = u.targetIsArmor;
        tgt.isSuppressHe    = false;
        tgt.targetActor     = u.targetActor;
        tgt.aimPos          = u.targetPos;
        tgt.targetVel       = u.targetIsArmor ? GetTankVelocity(u.targetActor) : FVector{};
        tgt.heSoldierPos    = u.heSoldierPos;
        tgt.heAimUsedGround = u.heAimUsedGround;
        tgt.targetAimZOff   = u.targetAimZOff;
        tgt.bracketZCm      = u.bracketZCm;
    } else if (u.hasSuppressPt) {
        tgt.hasTarget       = true;
        tgt.isArmor         = false;
        tgt.isSuppressHe    = true;
        tgt.targetActor     = nullptr;
        tgt.aimPos          = u.suppressPt;
        tgt.heSoldierPos    = u.suppressPt;
        tgt.heAimUsedGround = true;
    }
    tgt.fallbackLookPos = u.order.hasWatchPos ? u.order.watchPos
        : (bb.hasWatchPos ? bb.watchPos
        : (bb.hasObj ? bb.objPos : (bb.hasEscort ? bb.escortPos : pos)));

    const FcsFireResult res = StepFireControl(
        world, gameState, tank, seats, u.shells,
        pos, quat, u.team, CrewStateName(u.state),
        u.lastFwdSpd, u.filtYawRate, (u.state == CrewState::Evade),
        cfg.difficulty, tgt, u.fcs, now, dt);

    if (res.turretUpdated)  stats.turretUpdates++;
    if (res.unjamTriggered) stats.turretUnjams++;
    if (res.heBlocked)      stats.heBlocked++;

    if (res.skyOvershoot) {
        if (tgt.isSuppressHe) {
            u.hasSuppressPt      = false;
            u.nextSuppressPickAt = now;
        }
        u.clusterLockUntil = 0.0f;
        u.nextHeScanAt     = now;
    }

    if (res.requestPlimSkip) {
        if (u.hasTarget && u.targetActor) {
            u.skipPlimTarget     = u.targetActor;
            u.skipPlimUntil      = now + 6.0f;
            u.hasTarget          = false;
            u.targetActor        = nullptr;
            u.targetClusterCount = 0;
            u.nextApScanAt       = now;
            u.nextHeScanAt       = now;
        } else if (u.hasSuppressPt) {
            u.hasSuppressPt      = false;
            u.nextSuppressPickAt = now;
        } else {
            u.hasTarget          = false;
            u.targetIsCluster    = false;
            u.targetClusterCount = 0;
            u.clusterLockUntil   = 0.0f;
            u.nextHeScanAt       = now;
        }
    }

    if (res.requestFskpSkip) {
        stats.friendlySkips++;
        if (tgt.isSuppressHe) {
            u.hasSuppressPt      = false;
            u.nextSuppressPickAt = now + 1.5f;
            u.suppressFskpUntil  = now + 2.5f;
        } else {
            if (u.targetActor) {
                AddFskpCooldown(u, u.targetActor, now);
            } else {
                AddFskpZone(u, u.targetPos, now);
            }
            u.hasTarget          = false;
            u.targetActor        = nullptr;
            u.targetIsCluster    = false;
            u.targetClusterCount = 0;
            u.clusterLockUntil   = 0.0f;
        }
        u.nextHeScanAt = now;
    }

    if (res.requestClearBracket) {
        u.bracketZCm = 0.0f;
    }

    if (res.requestLaneRepos) {
        u.laneBlockedCount++;
        stats.laneRepos++;
        u.hasSuppressPt = false;
        u.bracketZCm    = 0.0f;
        if (u.state == CrewState::Engage) {
            u.engageBlockBypassUntil = now + 5.0f;
        }
        DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
    }

    if (res.requestUnjamRepos) {
        StartEvadeReverse(u, pos, 2.8f, now, stats);
    }

    if (res.fired) {
        u.noShotSec        = 0.0f;
        u.laneBlockedCount = 0;
        stats.totalShots++;
        if (res.firedStationary) stats.stillShots++;
        if (res.simFxPlayed)     stats.cannonFireFx++;

        if (res.firedAp) {
            stats.nativeApShots++;
            stats.apAimSamples++;
            stats.apAimErrSumDeg += static_cast<double>(res.apFireErrDeg);
            stats.lastApAimErrDeg = res.apFireErrDeg;

            uint32_t th = 0, tt = 0;
            ReadTankHealth(u.targetActor, th, tt);
            u.pendingShotActive       = true;
            u.pendingShotIsAp         = true;
            u.pendingShotAt           = now;
            u.pendingShotTof          = res.tof;
            u.pendingShotTarget       = u.targetActor;
            u.pendingShotTargetHp     = tt;
            u.pendingShotImpactPos    = res.predictedPos;
            u.pendingShotHitConfirmed = false;
        } else {
            stats.nativeHeShots++;
            u.heHoldUntil = now + 3.5f;
            if (u.inOverwatchHalt) {
                u.lastOverwatchShotAt = now;
            }
            u.clusterLockUntil = 0.0f;
            u.recentHeBlasts[u.recentHeHead] = { res.detPos, now };
            u.recentHeHead = (u.recentHeHead + 1) & 3;
            if (tgt.isSuppressHe) {
                u.hasSuppressPt      = false;
                u.nextSuppressPickAt = now;
            } else {
                float infHp = 100.0f;
                if (u.targetActor) IsPawnAliveDamageable(u.targetActor, &infHp);
                u.pendingShotActive       = true;
                u.pendingShotIsAp         = false;
                u.pendingShotAt           = now;
                u.pendingShotTof          = res.tof;
                u.pendingShotTarget       = u.targetActor;
                u.pendingShotTargetInfHp  = infHp;
                u.pendingShotImpactPos    = res.detPos;
                u.pendingShotHitConfirmed = false;
            }
        }
    }
}

void NotifyUnitInfantryDamaged(void* tankActor, TankUnit& u, uint8_t victimTeam,
                               const FVector& victimPos, bool killed, float now) {
    if (u.team == victimTeam || (u.team != 1 && u.team != 2)) return;
    bool matchedBlast = false;
    if (u.pendingShotActive && !u.pendingShotIsAp && (now - u.pendingShotAt) <= 3.5f &&
        Dist2D(victimPos, u.pendingShotImpactPos) <= 1250.0f) {
        u.pendingShotHitConfirmed = true;
        matchedBlast = true;
    } else {
        for (const auto& hb : u.recentHeBlasts) {
            if ((now - hb.at) >= 0.05f && (now - hb.at) <= 3.5f &&
                Dist2D(victimPos, hb.pos) <= 1250.0f) {
                matchedBlast = true;
                break;
            }
        }
    }
    if (matchedBlast && killed) {
        DirectorReportInfantryKill(tankActor, now);
    }
}

void CrewClearAllTanks() {
    for (int i = 0; i < 16; ++i) {
        g_auxDrive[i] = TankAuxDriveState{};
    }
}

} // namespace HLLTank
