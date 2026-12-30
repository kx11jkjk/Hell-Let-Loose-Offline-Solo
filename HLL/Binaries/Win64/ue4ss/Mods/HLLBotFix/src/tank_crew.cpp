// =============================================================================
// HLLTank Crew Implementation — 4-State Commander, 20Hz Driver & FCS Gunner
// =============================================================================

#include "tank_crew.h"
#include "ai_engine.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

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
    bool    hasRedepMark   = false;
    FVector redepMarkPos{};
};
std::unordered_map<void*, TankAuxDriveState> g_auxDrive;

TankAuxDriveState& GetAuxDrive(void* tank) {
    return g_auxDrive[tank];
}

void SetRedeployMark(void* tank, const FVector& pos) {
    auto& aux = GetAuxDrive(tank);
    aux.hasRedepMark = true;
    aux.redepMarkPos = pos;
}

bool HasClearedRedeployMark(void* tank, const FVector& pos, float clearDistCm) {
    auto it = g_auxDrive.find(tank);
    if (it != g_auxDrive.end() && it->second.hasRedepMark) {
        return Dist2D(pos, it->second.redepMarkPos) >= clearDistCm;
    }
    return false;
}

void ClearRedeployMark(void* tank) {
    auto it = g_auxDrive.find(tank);
    if (it != g_auxDrive.end()) {
        it->second.hasRedepMark = false;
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

// Soft continuous whisker ray clearance [0..1] along a single heading (obstacles + tanks + ground drop)
// Round 3: center whisker sweeps wide tracks (0, ±165cm) x dual heights (+55cm, +125cm) on dual ECC_Vehicle+ECC_Pawn!
float SampleSingleWhiskerClearance(void* world, void* tank, const FVector& pos, const FQuat& quat,
                                   float yawDeg, float lookCm, const std::vector<CachedTank>& allTanks,
                                   bool wideTrack = false) {
    const float rad = yawDeg * kDegRad;
    const float fx  = std::cos(rad);
    const float fy  = std::sin(rad);
    const float rx  = -fy;
    const float ry  =  fx;
    const float slopeZ    = ComputeDirSlopeZ(quat, fx, fy);
    const float startZOff = std::max(0.0f, slopeZ * 125.0f);
    const float endZOff   = std::max(0.0f, slopeZ * (125.0f + lookCm));

    float bestClr = 1.0f;
    static constexpr float kWideLats[3] = { 0.0f, -165.0f, 165.0f };
    static constexpr float kHeights[2]  = { 55.0f, 125.0f };
    const int latCount = wideTrack ? 3 : 1;

    for (int li = 0; li < latCount; ++li) {
        const float lat = kWideLats[li];
        const float sx  = pos.X + fx * 125.0f + rx * lat;
        const float sy  = pos.Y + fy * 125.0f + ry * lat;
        const float ex  = pos.X + fx * (125.0f + lookCm) + rx * lat;
        const float ey  = pos.Y + fy * (125.0f + lookCm) + ry * lat;
        for (float h : kHeights) {
            FHitResult_UE425 hit{};
            if (LineTraceObstacle(world, { sx, sy, pos.Z + h + startZOff },
                                  { ex, ey, pos.Z + h + endZOff }, tank, nullptr, &hit) &&
                (hit.Flags & 1u) != 0 && hit.ImpactNormal.Z < 0.84f) {
                bestClr = std::min(bestClr, ClampF(hit.Distance / std::max(100.0f, lookCm), 0.0f, 1.0f));
            }
        }
    }

    // Check ground drop (cliff/anti-tank ditch >120cm drop), steep >36 deg bocage embankment, or deep water along whisker
    const float dropProbeDist = std::min(lookCm * 0.55f, 650.0f);
    const float refZ = pos.Z + std::min(0.0f, slopeZ) * dropProbeDist;
    FHitResult_UE425 gh{};
    float wDepth = 0.0f;
    if (!LineTraceSimple(world, { pos.X + fx * dropProbeDist, pos.Y + fy * dropProbeDist, refZ + 220.0f },
                         { pos.X + fx * dropProbeDist, pos.Y + fy * dropProbeDist, refZ - 320.0f }, tank, nullptr, &gh) ||
        (gh.Flags & 1u) == 0 || (refZ - gh.ImpactPoint.Z) > 120.0f || gh.ImpactNormal.Z < 0.80f ||
        (QueryPointWaterDepth(world, gh.ImpactPoint.X, gh.ImpactPoint.Y, gh.ImpactPoint.Z, wDepth) && wDepth >= kTankAvoidWaterDepthCm)) {
        bestClr = std::min(bestClr, 0.15f);
    }

    // Soft proximity clearance against other live tanks
    for (const auto& ot : allTanks) {
        if (ot.actor == tank) continue;
        const float dx    = ot.pos.X - pos.X;
        const float dy    = ot.pos.Y - pos.Y;
        const float along = dx * fx + dy * fy;
        if (along > 120.0f && along < lookCm + 250.0f) {
            const float perp = std::fabs(dx * (-fy) + dy * fx);
            if (perp < 440.0f) {
                const float clr = ClampF((along - 380.0f) / std::max(100.0f, lookCm), 0.0f, 1.0f);
                bestClr = std::min(bestClr, clr);
            }
        }
    }
    return bestClr;
}

// Ground-drop / trench / anti-tank ditch / cliff check along center & left/right tracks
bool IsGroundDropSafe(void* world, void* tank, const FVector& pos, const FQuat& quat,
                      float fx, float fy, float rx, float ry, float distCm) {
    const float slopeZ = ComputeDirSlopeZ(quat, fx, fy);
    static constexpr float kAllDists[4]  = { 350.0f, 600.0f, 900.0f, 1200.0f };
    static constexpr float kTrackLats[3] = { 0.0f, -155.0f, 155.0f };

    for (float d : kAllDists) {
        if (d > distCm + 120.0f) break;
        // Follow mild downhill slopes so smooth hillsides pass, while sudden >115cm drops (trenches/ditches/cliffs) fail!
        const float refZ = pos.Z + std::min(0.0f, slopeZ) * d;
        for (float lat : kTrackLats) {
            const float px = pos.X + fx * d + rx * lat;
            const float py = pos.Y + fy * d + ry * lat;
            FHitResult_UE425 gh{};
            float wDepth = 0.0f;
            if (!LineTraceSimple(world, { px, py, refZ + 220.0f }, { px, py, refZ - 320.0f }, tank, nullptr, &gh) ||
                (gh.Flags & 1u) == 0 ||
                (refZ - gh.ImpactPoint.Z) > 115.0f ||
                gh.ImpactNormal.Z < 0.80f ||
                (QueryPointWaterDepth(world, gh.ImpactPoint.X, gh.ImpactPoint.Y, gh.ImpactPoint.Z, wDepth) && wDepth >= kTankAvoidWaterDepthCm)) {
                return false;
            }
        }
    }
    return true;
}

// Wide-track candidate lane check (5 lateral rays: 0, ±95, ±185; low + mid + drop) for unwedge scoring
bool IsCandidateLaneClear(void* world, void* tank, const FVector& pos, const FQuat& quat, float yawDeg, float distCm) {
    const float rad = yawDeg * kDegRad;
    const float fx = std::cos(rad), fy = std::sin(rad);
    const float rx = -fy, ry = fx;
    const float slopeZ    = ComputeDirSlopeZ(quat, fx, fy);
    const float startZOff = std::max(0.0f, slopeZ * 115.0f);
    const float endZOff   = std::max(0.0f, slopeZ * (115.0f + distCm));
    static constexpr float kOffsets[5] = { 0.0f, -95.0f, 95.0f, -185.0f, 185.0f };
    static constexpr float kLayers[2]  = { 48.0f, 120.0f };
    for (float lat : kOffsets) {
        const float sx = pos.X + fx * 115.0f + rx * lat;
        const float sy = pos.Y + fy * 115.0f + ry * lat;
        const float ex = pos.X + fx * (115.0f + distCm) + rx * lat;
        const float ey = pos.Y + fy * (115.0f + distCm) + ry * lat;
        for (float zOff : kLayers) {
            FHitResult_UE425 hit{};
            if (LineTraceObstacle(world, { sx, sy, pos.Z + zOff + startZOff },
                                  { ex, ey, pos.Z + zOff + endZOff }, tank, nullptr, &hit) &&
                (hit.Flags & 1u) != 0 && hit.ImpactNormal.Z < 0.84f) {
                return false;
            }
        }
    }
    return IsGroundDropSafe(world, tank, pos, quat, fx, fy, rx, ry, distCm);
}

// Check rear clearance before reversing during Evade so tank doesn't grind backward into a wall/tree/trench!
bool IsRearClear(void* world, void* tank, const FVector& pos, const FQuat& quat, float hullYawDeg, float distCm) {
    const float rearYawRad = WrapDeg(hullYawDeg + 180.0f) * kDegRad;
    const float fx = std::cos(rearYawRad), fy = std::sin(rearYawRad);
    const float rx = -fy, ry = fx;
    const float slopeZ    = ComputeDirSlopeZ(quat, fx, fy);
    const float startZOff = std::max(0.0f, slopeZ * 115.0f);
    const float endZOff   = std::max(0.0f, slopeZ * (115.0f + distCm));
    static constexpr float kOffsets[3] = { 0.0f, -155.0f, 155.0f };
    static constexpr float kLayers[2]  = { 60.0f, 145.0f };
    for (float lat : kOffsets) {
        const float sx = pos.X + fx * 115.0f + rx * lat;
        const float sy = pos.Y + fy * 115.0f + ry * lat;
        const float ex = pos.X + fx * (115.0f + distCm) + rx * lat;
        const float ey = pos.Y + fy * (115.0f + distCm) + ry * lat;
        for (float zOff : kLayers) {
            FHitResult_UE425 hit{};
            if (LineTraceObstacle(world, { sx, sy, pos.Z + zOff + startZOff },
                                  { ex, ey, pos.Z + zOff + endZOff }, tank, nullptr, &hit) &&
                (hit.Flags & 1u) != 0 && hit.ImpactNormal.Z < 0.84f) {
                return false;
            }
        }
    }
    return IsGroundDropSafe(world, tank, pos, quat, fx, fy, rx, ry, std::min(distCm, 600.0f));
}

[[maybe_unused]] void AddFskpCooldown(TankUnit& u, void* actor, float now) {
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

[[maybe_unused]] bool IsFskpCooled(const TankUnit& u, void* actor, float now) {
    if (!actor) return now < u.suppressFskpUntil;
    for (int i = 0; i < 6; ++i) {
        if (u.fskpCooldown[i].actor == actor && now < u.fskpCooldown[i].expireAt) return true;
    }
    return false;
}

[[maybe_unused]] void AddFskpZone(TankUnit& u, const FVector& pos, float now) {
    u.fskpZones[u.fskpZoneHead] = { pos, now + 4.0f };
    u.fskpZoneHead = (u.fskpZoneHead + 1) & 3;
}

[[maybe_unused]] bool IsFskpZoneCooled(const TankUnit& u, const FVector& pos, float now) {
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
    u.dirDriveCmd.stationaryHold    = true;
    u.dirDriveCmd.vTargetCms        = 0.0f;
    u.dirDriveCmd.omegaTargetDeg    = 0.0f;
    u.dirDriveCmd.keepAwakeThrottle = 0.0f;
    u.dirDriveCmd.applyHandbrake    = true;
    u.antiJamStallSec = 0.0f;
    u.antiJamActive   = false;
    u.stallStartPos = pos;
    u.hasStallRef   = true;
    u.stallSec      = 0.0f;
    u.stuckCheckPos = pos;
    u.stuckCheckAt  = now;
    u.progressPos   = pos;
    u.progressAt    = now;
    u.netGoalCheckAt= -1.0f;
    u.highCenterSec   = 0.0f;
    u.stuckCount      = 0;
    // NOTE: Do NOT wipe u.consecHops or u.requestRedeploy here! Brief combat pauses (Engage/OverwatchHalt)
    // must not reset multi-hop escalation; consecHops resets only after >=22m net progress toward goal.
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
        bool        valid   = false;
        float       cx      = 0.0f;
        float       cy      = 0.0f;
        float       maxZ    = 0.0f;
        float       normZ   = 0.0f;
        float       exitYaw = 0.0f;
        float       score   = -1e30f;
        const char* srcTag  = "ring";
    };
    static constexpr float kFoot[5][2] = { { 0.0f, 0.0f }, { 220.0f, 0.0f }, { -220.0f, 0.0f }, { 0.0f, 220.0f }, { 0.0f, -220.0f } };
    static constexpr float kDirs[4][2] = { { 340.0f, 0.0f }, { -340.0f, 0.0f }, { 0.0f, 340.0f }, { 0.0f, -340.0f } };

    auto evalCand = [&](float cx, float cy, const char* srcTag, bool relaxedTier, HopCand& best) {
        const float hopDistCm = std::hypot(cx - pos.X, cy - pos.Y);
        if (hopDistCm < 500.0f) return;
        // Keep unwedge hops strictly inside playable cross-axis bounds so tanks never hop out-of-bounds!
        const auto& ubb = DirectorGetBlackboard(u.team);
        if (ubb.hasObjStripBounds && ubb.objStripHalfWidthCm > 15000.0f) {
            const float fx = ubb.frontAxis[0], fy = ubb.frontAxis[1];
            const float rx = -fy, ry = fx;
            const float lat = (cx - ubb.objStripCenter.X) * rx + (cy - ubb.objStripCenter.Y) * ry;
            if (std::fabs(lat) > std::max(12000.0f, ubb.objStripHalfWidthCm - 4500.0f)) return;
        }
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
            float wDepth = 0.0f;
            if (!LineTraceSimple(world, { cx + kFoot[k][0], cy + kFoot[k][1], pos.Z + traceUp },
                                 { cx + kFoot[k][0], cy + kFoot[k][1], pos.Z - traceDn }, tank, nullptr, &fh) ||
                (fh.Flags & 1u) == 0 || fh.ImpactNormal.Z < minNormZ ||
                (QueryPointWaterDepth(world, fh.ImpactPoint.X, fh.ImpactPoint.Y, fh.ImpactPoint.Z, wDepth) && wDepth >= kTankAvoidWaterDepthCm)) {
                return;
            }
            if (fh.ImpactPoint.Z < minZ) minZ = fh.ImpactPoint.Z;
            if (fh.ImpactPoint.Z > maxZ) maxZ = fh.ImpactPoint.Z;
            if (fh.ImpactNormal.Z < worstNormZ) worstNormZ = fh.ImpactNormal.Z;
        }
        if ((maxZ - minZ) > maxZDelta || maxZ < pos.Z + zRelMin || maxZ > pos.Z + zRelMax) return;

        // 4-way hull clearance (3.4m) checking steep vertical obstacles across 3 vertical layers (ECC_Pawn ignoring infantry)
        const float clrZHi  = maxZ + 180.0f;
        const float clrZMid = maxZ + 110.0f;
        const float clrZLo  = maxZ + 48.0f;
        for (int d = 0; d < 4; ++d) {
            FHitResult_UE425 hh{}, mh{}, lh{};
            if (LineTraceObstacle(world, { cx, cy, clrZHi }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZHi }, tank, nullptr, &hh) &&
                (hh.Flags & 1u) != 0 && hh.ImpactNormal.Z < 0.84f) {
                return;
            }
            if (LineTraceObstacle(world, { cx, cy, clrZMid }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZMid }, tank, nullptr, &mh) &&
                (mh.Flags & 1u) != 0 && mh.ImpactNormal.Z < 0.84f) {
                return;
            }
            if (LineTraceObstacle(world, { cx, cy, clrZLo }, { cx + kDirs[d][0], cy + kDirs[d][1], clrZLo }, tank, nullptr, &lh) &&
                (lh.Flags & 1u) != 0 && lh.ImpactNormal.Z < 0.84f) {
                return;
            }
        }

        const FVector candPos{ cx, cy, maxZ };
        const FQuat   levelQuat{ 0.0f, 0.0f, 0.0f, 1.0f };
        const float   progCm  = Dist2D(pos, goal) - Dist2D(candPos, goal);
        const float   exitYaw = std::atan2(goal.Y - cy, goal.X - cx) * kRadDeg;

        // Require 18m exit lane clearance (fallback 12m) + ground-drop check and record the exact clear yaw!
        float exitBonus   = 0.0f;
        float chosenExit  = exitYaw;
        bool  hasExit     = false;
        if (IsCandidateLaneClear(world, tank, candPos, levelQuat, exitYaw, 1800.0f)) {
            exitBonus  = 4500.0f;
            chosenExit = exitYaw;
            hasExit    = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw + 30.0f), 1800.0f)) {
            exitBonus  = 3200.0f;
            chosenExit = WrapDeg(exitYaw + 30.0f);
            hasExit    = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw - 30.0f), 1800.0f)) {
            exitBonus  = 3200.0f;
            chosenExit = WrapDeg(exitYaw - 30.0f);
            hasExit    = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, exitYaw, 1200.0f)) {
            exitBonus  = 1600.0f;
            chosenExit = exitYaw;
            hasExit    = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw + 35.0f), 1200.0f)) {
            exitBonus  = 1600.0f;
            chosenExit = WrapDeg(exitYaw + 35.0f);
            hasExit    = true;
        } else if (IsCandidateLaneClear(world, tank, candPos, levelQuat, WrapDeg(exitYaw - 35.0f), 1200.0f)) {
            exitBonus  = 1600.0f;
            chosenExit = WrapDeg(exitYaw - 35.0f);
            hasExit    = true;
        }
        if (!hasExit) return;

        // Strongly prefer forward progress toward objective & heavily penalize backward hops!
        const float backPen   = (progCm < -600.0f) ? -8000.0f : 0.0f;
        const float flatScore = (worstNormZ - 0.85f) * 18000.0f - (maxZ - minZ) * 18.0f;
        const float blPen     = hitBl ? -15000.0f : 0.0f;
        const float score     = progCm * 2.2f + backPen + flatScore + exitBonus - hopDistCm * 0.25f + blPen;
        if (score > best.score) {
            best.valid   = true;
            best.cx      = cx;
            best.cy      = cy;
            best.maxZ    = maxZ;
            best.normZ   = worstNormZ;
            best.exitYaw = chosenExit;
            best.score   = score;
            best.srcTag  = srcTag;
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
    // Rotate hull immediately toward verified clear exitYaw so tank drives straight out instead of re-ramming!
    TeleportActorWithYaw(tank, safeLoc, best.exitYaw);
    u.lastSafePos         = { best.cx, best.cy, best.maxZ };
    u.hasSafePos          = true;
    u.stuckCheckPos       = safeLoc;
    u.stuckCheckAt        = now;
    u.progressPos         = safeLoc;
    u.progressAt          = now;
    u.netGoalCheckAt      = now;
    u.netGoalCheckDistCm  = Dist2D(safeLoc, goal);
    u.stallStartPos       = safeLoc;
    u.hasStallRef         = true;
    u.stallSec            = 0.0f;
    u.highCenterSec       = 0.0f;
    u.stuckCount          = 0;
    u.hasDetour           = false;
    u.navPathCount        = 0;
    u.navForceReplan      = true;
    u.consecHops++;
    u.lastHopPos          = safeLoc;
    u.lastHopDistToGoalCm = Dist2D(safeLoc, goal);
    u.lastHopAt           = now;
    u.lastUnwedgeAt       = now;
    u.antiJamAttempt      = 0;
    stats.unstuckHops++;
    if (auto logFn = PlatformGetLogFn()) {
        logFn("HLLTank unstuck hop: team=%u src=%s dist=%.1fm yaw=%.0f hops=%d normZ=%.2f -> (%.0f,%.0f,%.0f)",
              u.team, best.srcTag, hopDistM, best.exitYaw, u.consecHops, best.normZ, safeLoc.X, safeLoc.Y, safeLoc.Z);
    }
    return true;
}

void StartEvadeReverse(TankUnit& u, const FVector& pos, float durationSec, float now, Stats& stats, bool isCombatEvade = true) {
    u.state            = CrewState::Evade;
    u.combatEvadeActive = isCombatEvade;
    u.evadeStartPos    = pos;
    u.evadeUntil       = now + durationSec;
    u.evadeStallSec    = 0.0f;
    u.lowSpdStallSec   = 0.0f;
    u.antiJamStallSec  = 0.0f;
    u.antiJamActive    = false;
    u.escapeSign       = -u.escapeSign;
    u.evadeSteer       = ClampF(u.escapeSign * 0.16f, -0.20f, 0.20f);
    u.evadeBlockedRear = false;
    u.aligningHull     = false;
    u.alignRevUntil    = 0.0f;
    u.hullLockedUntil  = 0.0f;
    u.transitPivoting  = false;
    u.inOverwatchHalt  = false;
    u.deferredEvadeAt  = -1.0f;
    u.turnSign         = 0;
    u.navForceReplan   = true;
    u.tookHitRecently  = false;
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
                    u.targetActor         = nullptr;
                    u.hasTarget           = false;
                    u.targetIsArmor       = false;
                    u.targetIsSoftVehicle = false;
                }
            }
        } else if ((now - u.pendingShotAt) >= apTimeout) {
            stats.apMisses++;
            u.pendingShotActive = false;
            if (u.pendingShotIntentMiss) {
                // Deliberate Easy/Normal "空炮" miss: do not treat as blocked lane or trigger flank rotation!
                u.pendingShotIntentMiss = false;
            } else {
                u.apConsecMisses++;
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
        }
    } else {
        if (!u.pendingShotHitConfirmed && u.pendingShotTarget) {
            if (IsBaseVehicle(u.pendingShotTarget)) {
                uint32_t curH = 0, curT = 0;
                if (!IsTankAlive(u.pendingShotTarget) ||
                    (ReadTankHealth(u.pendingShotTarget, curH, curT) && curT < u.pendingShotTargetHp)) {
                    u.pendingShotHitConfirmed = true;
                }
            } else {
                float curHp = 100.0f;
                if (!IsPawnAliveDamageable(u.pendingShotTarget, &curHp) || curHp < u.pendingShotTargetInfHp - 1.0f) {
                    u.pendingShotHitConfirmed = true;
                }
            }
        }
        if (u.pendingShotHitConfirmed) {
            stats.heHits++;
            u.heConsecMisses    = 0;
            u.bracketZCm        = 0.0f;
            u.pendingShotActive = false;
        } else {
            const float heTimeout = u.isSpg ? std::max(4.0f, u.pendingShotTof + 4.5f) : 3.0f;
            if ((now - u.pendingShotAt) >= heTimeout) {
                stats.heMisses++;
                u.heConsecMisses++;
                u.pendingShotActive = false;
                if (!u.isSpg) {
                    static constexpr float kHeBracketZ[3] = { -20.0f, 20.0f, 40.0f };
                    u.bracketZCm = kHeBracketZ[(u.heConsecMisses - 1) % 3];
                }
            }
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
                   void* turretComp, bool hasCoaxMg,
                   const FVector& pos, const FQuat& quat,
                   const std::vector<CachedTank>& liveTanks,
                   const std::vector<CachedSoftVehicle>& liveSoftVehicles,
                   const Config& cfg, TankUnit& u, float now, float dt) {
    const auto& bb = DirectorGetBlackboard(u.team);
    const FVector aimOrigin = u.fcs.hasMuzzlePos ? u.fcs.lastMuzzlePos : FVector{ pos.X, pos.Y, pos.Z + 185.0f };

    float pitchMin = -8.0f, pitchMax = 20.0f;
    ReadTankPitchLimits(tank, pitchMin, pitchMax, turretComp);

    if (u.state == CrewState::Anchor || u.state == CrewState::Engage) {
        u.noShotSec += dt;
    } else {
        u.noShotSec = 0.0f;
    }

    // Dedicated Indirect-Fire SPG Commander (uses MountedHowitzer pitch-to-range table; no direct LOS required)
    if (u.isSpg && u.spgProf.valid) {
        const float minR = u.spgProf.minRangeCm;
        const float maxR = u.spgProf.maxRangeCm;
        const float hullYawDeg = QuatYawDeg(quat);
        const float curTurWorldYaw = WrapDeg(hullYawDeg + u.fcs.lastTurretYaw);

        // 1. Priority 1 & 2 (2.5Hz): Enemy Infantry Clusters -> Enemy Armor Bombardment within [minRangeCm, maxRangeCm]
        //    Round 4: Zero friendly-fire FSKP blocking — bombard enemy clusters & armor immediately!
        if (now >= u.nextHeScanAt) {
            u.nextHeScanAt = now + 0.40f;

            int inRangeEnemyInf = 0;
            for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
                const auto& cl = bb.enemyClusters[i];
                if (cl.count <= 0) continue;
                const float d = Dist2D(pos, { cl.x, cl.y, cl.z });
                if (d >= minR && d <= maxR) inRangeEnemyInf += cl.count;
            }
            u.visibleEnemyInfCount = inRangeEnemyInf;

            // Keep an active indirect cluster aimpoint locked steady for 3.0s while enemies remain nearby
            bool keptLock = false;
            if (u.hasTarget && u.targetIsCluster && u.spgTargetIsIndirect &&
                now < u.clusterLockUntil) {
                const float dLocked = Dist2D(pos, u.targetPos);
                if (SolveSpgArtilleryPitch(dLocked, u.spgProf).inRange) {
                    for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
                        const auto& cl = bb.enemyClusters[i];
                        if (cl.count > 0 && Dist2D(u.heSoldierPos, { cl.x, cl.y, cl.z }) <= 1800.0f) {
                            u.targetClusterCount = cl.count;
                            u.heHoldUntil        = std::max(u.heHoldUntil, now + 4.0f);
                            keptLock             = true;
                            break;
                        }
                    }
                }
                if (!keptLock) u.clusterLockUntil = 0.0f;
            }

            if (!keptLock) {
                bool    foundIndirect = false;
                FVector bestPt{};
                int     bestCount = 0;
                float   bestScore = -1e30f;

                for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
                    const auto& cl = bb.enemyClusters[i];
                    if (cl.count <= 0) continue;
                    const FVector cp{ cl.x, cl.y, cl.z };
                    const float d = Dist2D(pos, cp);
                    if (!SolveSpgArtilleryPitch(d, u.spgProf).inRange) continue;

                    const float cyaw = std::atan2(cp.Y - pos.Y, cp.X - pos.X) * kRadDeg;
                    const float yawPen = u.spgProf.clampYaw
                        ? std::fabs(WrapDeg(cyaw - hullYawDeg)) * 60.0f
                        : std::fabs(WrapDeg(cyaw - curTurWorldYaw)) * 30.0f;
                    float sc = static_cast<float>(cl.count) * 5000.0f - yawPen - d * 0.04f;
                    if (i == u.order.preferredCluster) sc += 2500.0f;
                    if (sc > bestScore) {
                        bestScore     = sc;
                        bestPt        = cp;
                        bestCount     = cl.count;
                        foundIndirect = true;
                    }
                }

                // Fallback Prio 2: Indirect HE bombardment of in-range enemy armor (still indirect HE, not AP duel)
                if (!foundIndirect && !cfg.tankIgnoreArmor) {
                    for (const auto& et : liveTanks) {
                        if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive) continue;
                        const float d = Dist2D(pos, et.pos);
                        if (!SolveSpgArtilleryPitch(d, u.spgProf).inRange) continue;

                        const float cyaw = std::atan2(et.pos.Y - pos.Y, et.pos.X - pos.X) * kRadDeg;
                        const float yawPen = u.spgProf.clampYaw
                            ? std::fabs(WrapDeg(cyaw - hullYawDeg)) * 60.0f
                            : std::fabs(WrapDeg(cyaw - curTurWorldYaw)) * 30.0f;
                        const float sc = 3500.0f - yawPen - d * 0.04f;
                        if (sc > bestScore) {
                            bestScore     = sc;
                            bestPt        = et.pos;
                            bestCount     = 1;
                            foundIndirect = true;
                        }
                    }
                }

                if (foundIndirect) {
                    u.hasTarget           = true;
                    u.targetActor         = nullptr;
                    u.targetPos           = bestPt;
                    u.heSoldierPos        = bestPt;
                    u.heAimRelPos         = { 0.0f, 0.0f, 0.0f };
                    u.targetIsArmor       = false;
                    u.targetIsCluster     = true;
                    u.targetIsCoverSplash = false;
                    u.targetClusterCount  = bestCount;
                    u.spgTargetIsIndirect = true;
                    u.clusterLockUntil    = now + 3.0f;
                    u.heAimUsedGround     = true;
                    u.hasSuppressPt       = false;
                    u.bracketZCm          = 0.0f;
                    u.heHoldUntil         = std::max(u.heHoldUntil, now + 4.0f);
                } else {
                    u.hasTarget           = false;
                    u.targetActor         = nullptr;
                    u.targetIsArmor       = false;
                    u.targetIsCluster     = false;
                    u.targetIsCoverSplash = false;
                    u.targetClusterCount  = 0;
                    u.clusterLockUntil    = 0.0f;
                    u.spgTargetIsIndirect = false;
                }
            }
        }

        if (u.hasTarget && u.spgTargetIsIndirect) {
            u.heHoldUntil = std::max(u.heHoldUntil, now + 4.0f);
        }

        // 2. Priority 3: Indirect Strongpoint / Enemy-Approach Barrage (no direct LOS needed!)
        if (!u.hasTarget && u.state == CrewState::Anchor && bb.hasObj) {
            const bool needPick = !u.hasSuppressPt || now >= u.nextSuppressPickAt ||
                                  !SolveSpgArtilleryPitch(Dist2D(pos, u.suppressPt), u.spgProf).inRange;
            if (needPick) {
                const FVector barrageCenter = bb.objPos;
                bool picked = false;
                for (int attempt = 0; attempt < 4; ++attempt) {
                    const float ang = Rand01() * 2.0f * kPi;
                    const float rad = 700.0f + std::sqrt(Rand01()) * 1400.0f;
                    const float cx  = barrageCenter.X + std::cos(ang) * rad;
                    const float cy  = barrageCenter.Y + std::sin(ang) * rad;
                    FVector cand{ cx, cy, barrageCenter.Z };
                    const float dCand = Dist2D(pos, cand);
                    if (!SolveSpgArtilleryPitch(dCand, u.spgProf).inRange) continue;

                    FHitResult_UE425 gh{};
                    if (LineTraceSimple(world, { cx, cy, barrageCenter.Z + 2500.0f },
                                        { cx, cy, barrageCenter.Z - 2500.0f }, tank, nullptr, &gh) &&
                        (gh.Flags & 1u) != 0) {
                        cand.Z = gh.ImpactPoint.Z;
                    }
                    u.suppressPt          = cand;
                    u.hasSuppressPt       = true;
                    u.spgTargetIsIndirect = true;
                    u.nextSuppressPickAt  = now + 8.0f;
                    picked = true;
                    break;
                }
                if (!picked) {
                    u.hasSuppressPt       = false;
                    u.spgTargetIsIndirect = false;
                    u.nextSuppressPickAt  = now + 2.5f;
                }
            }
        } else if (u.hasTarget || u.state != CrewState::Anchor) {
            u.hasSuppressPt = false;
        }

        u.hasEnemyInArc = u.hasTarget || u.hasSuppressPt || (u.visibleEnemyInfCount > 0);
        return;
    }

    u.spgTargetIsIndirect = false;

    // Live toggle to TankIgnoreArmor: immediately drop any active enemy tank AP lock
    if (cfg.tankIgnoreArmor && u.targetIsArmor) {
        u.hasTarget           = false;
        u.targetActor         = nullptr;
        u.targetIsArmor       = false;
        u.targetIsSoftVehicle = false;
        u.targetIsCluster     = false;
        u.targetClusterCount  = 0;
        u.bracketZCm          = 0.0f;
        u.nextHeScanAt        = now;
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

    // Keep Tank Battle AP aim plan synced live when mode or difficulty changes
    if (!u.tbAimPlanReady || u.tbAimPlanMode != cfg.tankBattleMode || u.tbAimPlanDiff != cfg.tankBattleDifficulty) {
        u.tbAimPlan      = RollTankBattleApAimPlan(cfg.tankBattleMode, cfg.tankBattleDifficulty, Rand01(), Rand01(), Rand01());
        u.tbAimPlanReady = true;
        u.tbAimPlanMode  = cfg.tankBattleMode;
        u.tbAimPlanDiff  = cfg.tankBattleDifficulty;
    }

    // Refresh existing live target position between scans
    if (u.hasTarget && u.targetActor != nullptr) {
        FVector tp{}; FQuat tq{};
        const bool aliveNow = IsValidUObject(u.targetActor) &&
            (u.targetIsOutpost ? true
                : ((u.targetIsArmor || u.targetIsSoftVehicle) ? IsTankAlive(u.targetActor) : IsPawnAliveDamageable(u.targetActor))) &&
            GetActorLocationAndQuat(u.targetActor, tp, tq);
        if (aliveNow) {
            if (u.targetIsSoftVehicle) {
                GetSoftVehicleAimCenter(u.targetActor, tp, u.targetSoftKind, u.targetPos);
                u.heSoldierPos = u.targetPos;
            } else if (u.targetIsArmor) {
                u.targetPos = ComputeTankAimPointEx(u.targetActor, tp, tq, u.targetAimZOff, u.targetAimLatOff);
            } else if (u.targetIsCoverSplash) {
                // Keep aim locked onto the real solid wall/corner splash surface; only drop if enemy leaves 11m splash zone!
                u.heSoldierPos = tp;
                if (Dist2D(u.targetPos, tp) > 1100.0f || std::fabs(u.targetPos.Z - tp.Z) > 420.0f) {
                    u.hasTarget           = false;
                    u.targetActor         = nullptr;
                    u.targetIsCoverSplash = false;
                    u.nextHeScanAt        = now;
                }
            } else if (u.targetIsOutpost) {
                u.heSoldierPos = tp;
                u.targetPos    = { tp.X + u.heAimRelPos.X, tp.Y + u.heAimRelPos.Y, tp.Z + u.heAimRelPos.Z };
            } else {
                u.heSoldierPos = tp;
                u.targetPos    = { tp.X + u.heAimRelPos.X, tp.Y + u.heAimRelPos.Y, tp.Z + u.heAimRelPos.Z };
            }
        } else {
            u.hasTarget           = false;
            u.targetActor         = nullptr;
            u.targetIsArmor       = false;
            u.targetIsSoftVehicle = false;
            u.targetIsCluster     = false;
            u.targetIsOutpost     = false;
            u.targetIsCoverSplash = false;
            u.targetClusterCount  = 0;
            u.bracketZCm          = 0.0f;
            u.nextApScanAt        = now;
        }
    }

    // 1. Priority 1: Enemy Tank Scan (4 Hz, staggered by slotIdx) — skipped completely in TankIgnoreArmor mode
    if (cfg.tankIgnoreArmor) {
        u.hasKnownEnemyTank = false;
    } else if (now >= u.nextApScanAt) {
        u.nextApScanAt = now + 0.25f;
        void* hunterTgt = nullptr;
        const bool isHunter = DirectorIsTankHunter(tank, &hunterTgt);

        void*   bestTank   = nullptr;
        FVector bestAim{};
        float   bestZOff   = -10.0f;
        float   bestLatOff = 0.0f;
        float   bestDist   = cfg.tankRangeCm;

        // Round 4 (Zero Tank FoW): track nearest live enemy tank within TankRange even behind cover for turret pre-aim!
        bool    foundAnyTank = false;
        float   nearestTankD = std::max(cfg.tankRangeCm, 35000.0f);
        FVector nearestTankPos{};

        // Build difficulty-aware AP aim probe sequence:
        //   - TankBattle Easy/Normal: prioritize rolled aim zone (Turret / Tracks / IntentMiss) with clean hull-down fallback!
        //   - TankBattle Hard & Regular Mode: strict center-hull (-10cm) first, climbing to +12/+42/+68cm only when hull-down!
        struct ApProbeOff { float zOff; float latOff; };
        ApProbeOff probes[5]{};
        int probeCount = 0;
        if (cfg.tankBattleMode && u.tbAimPlan.zone != TankApAimZone::HullCenter) {
            probes[probeCount++] = { u.tbAimPlan.zOffCm, u.tbAimPlan.latOffCm };
            if (cfg.tankBattleDifficulty == 0u) {
                // Easy fallback: prefer turret (+68cm) if low tracks are behind terrain crest (never hull-lock!)
                probes[probeCount++] = { 68.0f, 0.0f };
                probes[probeCount++] = { 42.0f, 0.0f };
            } else {
                probes[probeCount++] = { 42.0f, 0.0f };
                probes[probeCount++] = { -10.0f, 0.0f };
                probes[probeCount++] = { 68.0f, 0.0f };
            }
        } else {
            probes[probeCount++] = { -10.0f, 0.0f };
            probes[probeCount++] = {  12.0f, 0.0f };
            probes[probeCount++] = {  42.0f, 0.0f };
            probes[probeCount++] = {  68.0f, 0.0f };
        }

        for (const auto& et : liveTanks) {
            if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive) continue;
            const float d = Dist2D(pos, et.pos);
            if (d >= 500.0f && d < nearestTankD) {
                nearestTankD   = d;
                nearestTankPos = et.pos;
                foundAnyTank   = true;
            }
            if (et.actor == u.skipPlimTarget && now < u.skipPlimUntil) continue;
            const bool isHunterPrio = (isHunter && et.actor == hunterTgt);
            const float maxR = isHunterPrio ? std::max(cfg.tankRangeCm, 35000.0f) : bestDist;
            if (d < 500.0f || d >= maxR) continue;

            for (int pi = 0; pi < probeCount; ++pi) {
                const FVector candAim = ComputeTankAimPointEx(et.actor, et.pos, et.quat, probes[pi].zOff, probes[pi].latOff);
                const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, candAim, et.vel,
                                                                      u.shells.apSpeedCm, u.shells.apGravScale);
                if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) continue;
                if (ParabolicArcClear(world, tank, et.actor, aimOrigin, sol.aimDir,
                                      u.shells.apSpeedCm, u.shells.apGravScale, sol.tof, sol.predictedPos, false)) {
                    bestTank   = et.actor;
                    bestAim    = candAim;
                    bestZOff   = probes[pi].zOff;
                    bestLatOff = probes[pi].latOff;
                    bestDist   = isHunterPrio ? 0.0f : d;
                    break;
                }
            }
            if (isHunterPrio && bestTank == et.actor) break;
        }

        u.hasKnownEnemyTank = foundAnyTank;
        if (foundAnyTank) u.knownEnemyTankPos = nearestTankPos;

        if (bestTank) {
            if (!u.hasTarget || !u.targetIsArmor || u.targetIsSoftVehicle || u.targetActor != bestTank) {
                u.bracketZCm     = 0.0f;
                u.apConsecMisses = 0;
                if (cfg.tankBattleMode) {
                    u.tbAimPlan      = RollTankBattleApAimPlan(true, cfg.tankBattleDifficulty, Rand01(), Rand01(), Rand01());
                    u.tbAimPlanReady = true;
                    u.tbAimPlanMode  = true;
                    u.tbAimPlanDiff  = cfg.tankBattleDifficulty;
                }
            }
            u.hasTarget           = true;
            u.targetActor         = bestTank;
            u.targetPos           = bestAim;
            u.targetIsArmor       = true;
            u.targetIsSoftVehicle = false;
            u.targetIsCluster     = false;
            u.targetIsOutpost     = false;
            u.targetIsCoverSplash = false;
            u.targetClusterCount  = 0;
            u.targetAimZOff       = bestZOff;
            u.targetAimLatOff     = bestLatOff;
            u.hasSuppressPt       = false;
        } else if (u.targetIsArmor && !u.targetIsSoftVehicle) {
            u.hasTarget           = false;
            u.targetActor         = nullptr;
            u.targetIsArmor       = false;
            u.targetIsSoftVehicle = false;
            u.targetIsAntiTank    = false;
            u.targetIsOutpost     = false;
            u.targetIsCoverSplash = false;
            u.targetClusterCount  = 0;
            u.bracketZCm          = 0.0f;
        }
    }

    // 1.5. Priority 1.5 (Non-Tank Enemy Vehicles: Halftracks, Transport/Supply Trucks, Jeeps!):
    //      Runs whenever no armored enemy tank/recon has firing arc! Halftracks get AP (when available & !TankIgnoreArmor),
    //      Transport/Supply Trucks & Jeeps get Main Cannon HE (1-shot kills vehicle + all riders!) + Coax MG on reload!
    if ((!u.hasTarget || !u.targetIsArmor || u.targetIsSoftVehicle) && !liveSoftVehicles.empty() && now >= u.nextHeScanAt) {
        const float curTurWorldYaw = WrapDeg(QuatYawDeg(quat) + u.fcs.lastTurretYaw);
        const float maxSoftRange   = std::min(std::max(cfg.tankRangeCm, 28000.0f), 38000.0f);

        std::vector<size_t> candIdx;
        candIdx.reserve(liveSoftVehicles.size());
        for (size_t i = 0; i < liveSoftVehicles.size(); ++i) {
            const auto& sv = liveSoftVehicles[i];
            if (sv.actor == tank || sv.team == u.team || (sv.team != 1 && sv.team != 2) || !sv.alive) continue;
            if (sv.actor == u.skipPlimTarget && now < u.skipPlimUntil) continue;
            const float d = Dist2D(pos, sv.pos);
            if (d < 600.0f || d > maxSoftRange) continue;
            candIdx.push_back(i);
        }
        if (!candIdx.empty()) {
            std::sort(candIdx.begin(), candIdx.end(), [&](size_t ia, size_t ib) {
                const auto& a = liveSoftVehicles[ia];
                const auto& b = liveSoftVehicles[ib];
                const float ya = std::atan2(a.pos.Y - aimOrigin.Y, a.pos.X - aimOrigin.X) * kRadDeg;
                const float yb = std::atan2(b.pos.Y - aimOrigin.Y, b.pos.X - aimOrigin.X) * kRadDeg;
                return ScoreSoftVehicleTarget(Dist2D(pos, a.pos), a.kind, a.occupied, WrapDeg(ya - curTurWorldYaw)) >
                       ScoreSoftVehicleTarget(Dist2D(pos, b.pos), b.kind, b.occupied, WrapDeg(yb - curTurWorldYaw));
            });

            void*           bestSoft    = nullptr;
            FVector         bestSoftAim{};
            SoftVehicleKind bestKind    = SoftVehicleKind::Truck;
            bool            bestUseAp   = false;
            const size_t maxProbes = std::min<size_t>(4, candIdx.size());
            for (size_t pi = 0; pi < maxProbes; ++pi) {
                const auto& sv = liveSoftVehicles[candIdx[pi]];
                FVector aimPt{};
                GetSoftVehicleAimCenter(sv.actor, sv.pos, sv.kind, aimPt);
                const bool useApShell = (sv.kind == SoftVehicleKind::Halftrack) && u.shells.hasDistinctAp && !cfg.tankIgnoreArmor;
                const float shellSpd  = useApShell ? u.shells.apSpeedCm : u.shells.heSpeedCm;
                const float shellGrav = useApShell ? u.shells.apGravScale : u.shells.heGravScale;
                const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, aimPt, sv.vel, shellSpd, shellGrav);
                if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) continue;
                if (ParabolicArcClear(world, tank, sv.actor, aimOrigin, sol.aimDir,
                                      shellSpd, shellGrav, sol.tof, sol.predictedPos, false)) {
                    bestSoft    = sv.actor;
                    bestSoftAim = aimPt;
                    bestKind    = sv.kind;
                    bestUseAp   = useApShell;
                    break;
                }
            }
            if (bestSoft) {
                if (u.targetActor != bestSoft) {
                    u.bracketZCm = 0.0f;
                }
                u.hasTarget           = true;
                u.targetActor         = bestSoft;
                u.targetPos           = bestSoftAim;
                u.heSoldierPos        = bestSoftAim;
                u.targetIsArmor       = bestUseAp;
                u.targetIsSoftVehicle = true;
                u.targetSoftKind      = bestKind;
                u.targetIsCluster     = false;
                u.targetIsAntiTank    = false;
                u.targetIsOutpost     = false;
                u.targetIsCoverSplash = false;
                u.targetClusterCount  = 4;
                u.hasSuppressPt       = false;
                u.nextHeScanAt        = now + 0.35f;
                u.heHoldUntil         = std::max(u.heHoldUntil, now + 3.0f);
                return;
            } else if (u.targetIsSoftVehicle) {
                u.hasTarget           = false;
                u.targetActor         = nullptr;
                u.targetIsArmor       = false;
                u.targetIsSoftVehicle = false;
                u.targetClusterCount  = 0;
            }
        } else if (u.targetIsSoftVehicle) {
            u.hasTarget           = false;
            u.targetActor         = nullptr;
            u.targetIsArmor       = false;
            u.targetIsSoftVehicle = false;
            u.targetClusterCount  = 0;
        }
    }

    // 2. Priority 2 (Round 4 Zero-FoW + Zero-FSKP + Multi-Point Wall/Cover HE Splash):
    //    Enemy AT Soldiers (direct OR wall-HE splash!) -> Enemy OPs -> Enemy Clusters (direct OR wall-HE splash!)
    //    -> Behind-Wall/Exposed Enemy Infantry (280m radius, <=22 traces @ 2.5Hz staggered!)
    if (!u.targetIsArmor && !u.targetIsSoftVehicle && now >= u.nextHeScanAt) {
        u.nextHeScanAt = now + 0.40f;

        // Round 4: Zero Tank FoW — collect all live enemy infantry within 280m (no fog-of-war or smoke blindness!)
        static std::vector<EnemyInfantryInfo> s_detailedEnemies;
        CollectEnemyInfantryDetailed(gameState, u.team, pos, 400.0f, 28000.0f, s_detailedEnemies);

        // Update closest known AT soldier cache & last known enemy cover position (25s memory)
        float bestAtTrackDist = 1e30f;
        void* nearestAtPawn   = nullptr;
        FVector nearestAtPos{};
        float nearestInfD     = 1e30f;
        FVector nearestInfPos{};
        for (const auto& e : s_detailedEnemies) {
            const float d = Dist2D(pos, e.pos);
            if (d < nearestInfD) {
                nearestInfD   = d;
                nearestInfPos = e.pos;
            }
            if (!e.isAntiTank) continue;
            if (d < bestAtTrackDist) {
                bestAtTrackDist = d;
                nearestAtPawn   = e.pawn;
                nearestAtPos    = e.pos;
            }
        }
        if (nearestAtPawn) {
            u.hasKnownAtThreat = true;
            u.knownAtActor     = nearestAtPawn;
            u.knownAtPos       = nearestAtPos;
            u.knownAtSeenAt    = now;
        } else if ((now - u.knownAtSeenAt) > 5.0f) {
            u.hasKnownAtThreat = false;
            u.knownAtActor     = nullptr;
        }
        if (nearestInfD < 28000.0f) {
            u.hasLastEnemyCover = true;
            u.lastEnemyCoverPos = nearestInfPos;
            u.lastEnemyCoverAt  = now;
        } else if (u.order.hasInfFireReq && Dist2D(pos, u.order.infFireReqPos) < 28000.0f) {
            u.hasLastEnemyCover = true;
            u.lastEnemyCoverPos = u.order.infFireReqPos;
            u.lastEnemyCoverAt  = now;
        }

        // Accumulate known enemy infantry within 280m from blackboard clusters (zero FoW, zero line traces!)
        int visInfCount = 0;
        for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
            const auto& cl = bb.enemyClusters[i];
            if (cl.count <= 0) continue;
            const FVector cp{ cl.x, cl.y, cl.z };
            const float d = Dist2D(pos, cp);
            if (d < 800.0f || d > 28000.0f) continue;
            visInfCount += cl.count;
            if (!u.hasLastEnemyCover || (now - u.lastEnemyCoverAt) > 4.0f) {
                u.hasLastEnemyCover = true;
                u.lastEnemyCoverPos = cp;
                u.lastEnemyCoverAt  = now;
            }
        }
        if (static_cast<int>(s_detailedEnemies.size()) > visInfCount) {
            visInfCount = static_cast<int>(s_detailedEnemies.size());
        }
        u.visibleEnemyInfCount = visInfCount;

        int traceBudget = 22;

        bool    foundHe         = false;
        void*   heActor         = nullptr;
        FVector heAim{};
        FVector heSolPos{};
        bool    heCluster       = false;
        bool    heUsedGnd       = true;
        bool    heIsAt          = false;
        bool    heIsOutpost     = false;
        bool    heIsCoverSplash = false;
        int     heClusterCount  = 0;

        const float curTurWorldYaw = WrapDeg(QuatYawDeg(quat) + u.fcs.lastTurretYaw);

        // Helper: 3-segment parabolic HE ground-detonation probe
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
            const float minClr = std::max(1200.0f, dAim - 750.0f);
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

        // Round 4 Multi-Point Wall/Hedgerow/Facade/Corner HE Splash Solver:
        // Probes up to 4 real solid surfaces around an enemy behind cover:
        //   0: front wall/hedgerow/sandbag (+55cm)
        //   1: wall top / building facade / window sill (+150cm)
        //   2: left corner / doorway (-350cm lateral, +45cm)
        //   3: right corner / doorway (+350cm lateral, +45cm)
        // Accepts real solid hits >= 12m from own hull and <= 11.0m 2D / <= 4.2m Z from enemy!
        auto probeWallCoverSplashHe = [&](const FVector& refCenter, void* ignActor, FVector& outImpactPt) -> bool {
            const float dx = refCenter.X - aimOrigin.X;
            const float dy = refCenter.Y - aimOrigin.Y;
            const float d2d = std::hypot(dx, dy);
            if (d2d < 1250.0f || d2d > 28000.0f) return false;
            const float rx = -dy / d2d;
            const float ry =  dx / d2d;

            const FVector aimCands[4] = {
                { refCenter.X,             refCenter.Y,             refCenter.Z + 55.0f  },
                { refCenter.X,             refCenter.Y,             refCenter.Z + 150.0f },
                { refCenter.X + rx * 350.0f, refCenter.Y + ry * 350.0f, refCenter.Z + 45.0f },
                { refCenter.X - rx * 350.0f, refCenter.Y - ry * 350.0f, refCenter.Z + 45.0f }
            };

            const float v = std::max(3000.0f, u.shells.heSpeedCm);
            const float g = 980.0f * std::max(0.0f, u.shells.heGravScale);
            for (int ci = 0; ci < 4 && traceBudget >= 2; ++ci) {
                const FVector& candAim = aimCands[ci];
                const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, candAim, {}, v, u.shells.heGravScale);
                if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) continue;

                const float safeTof = std::max(0.02f, sol.tof);
                const float extTof  = safeTof + 750.0f / v;
                auto sampleP = [&](float t) -> FVector {
                    return {
                        aimOrigin.X + sol.aimDir.X * (v * t),
                        aimOrigin.Y + sol.aimDir.Y * (v * t),
                        aimOrigin.Z + sol.aimDir.Z * (v * t) - 0.5f * g * t * t
                    };
                };
                const float tKnots[2] = { safeTof * 0.65f, extTof };
                FVector segS = aimOrigin;
                for (int s = 0; s < 2 && traceBudget > 0; ++s) {
                    const FVector segE = sampleP(tKnots[s]);
                    FHitResult_UE425 h{};
                    traceBudget--;
                    if (LineTraceSimple(world, segS, segE, tank, ignActor, &h) && (h.Flags & 1u) != 0) {
                        const float dh = Dist3D(aimOrigin, h.ImpactPoint);
                        if (dh >= 1200.0f &&
                            Dist2D(h.ImpactPoint, refCenter) <= 1100.0f &&
                            std::fabs(h.ImpactPoint.Z - refCenter.Z) <= 420.0f) {
                            outImpactPt = h.ImpactPoint;
                            return true;
                        }
                        break; // Early wall too far from enemy — try next cover point (facade / corner)!
                    }
                    segS = segE;
                }
            }
            return false;
        };

        // Priority 2a: Enemy Anti-Tank Infantry (+12000 priority, <=220m, direct LOS OR wall-HE splash!)
        {
            std::vector<size_t> atIdx;
            for (size_t i = 0; i < s_detailedEnemies.size(); ++i) {
                if (!s_detailedEnemies[i].isAntiTank) continue;
                void* pawn = s_detailedEnemies[i].pawn;
                if (pawn == u.skipPlimTarget && now < u.skipPlimUntil) continue;
                if (Dist2D(pos, s_detailedEnemies[i].pos) > 22000.0f) continue;
                atIdx.push_back(i);
            }
            if (!atIdx.empty()) {
                std::sort(atIdx.begin(), atIdx.end(), [&](size_t ia, size_t ib) {
                    const auto& ea = s_detailedEnemies[ia];
                    const auto& eb = s_detailedEnemies[ib];
                    const float ya = std::atan2(ea.pos.Y - aimOrigin.Y, ea.pos.X - aimOrigin.X) * kRadDeg;
                    const float yb = std::atan2(eb.pos.Y - aimOrigin.Y, eb.pos.X - aimOrigin.X) * kRadDeg;
                    return ScoreInfantryTarget(Dist2D(pos, ea.pos), true, WrapDeg(ya - curTurWorldYaw), 1) >
                           ScoreInfantryTarget(Dist2D(pos, eb.pos), true, WrapDeg(yb - curTurWorldYaw), 1);
                });
                const size_t maxAtProbes = std::min<size_t>(2, atIdx.size());
                for (size_t pi = 0; pi < maxAtProbes && traceBudget >= 2; ++pi) {
                    const auto& e = s_detailedEnemies[atIdx[pi]];
                    const FVector chest{ e.pos.X, e.pos.Y, e.pos.Z + 45.0f };
                    const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, chest, {}, 80000.0f, 1.0f);
                    if (IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) {
                        traceBudget--;
                        if (!LineTraceSimple(world, aimOrigin, chest, tank, e.pawn)) {
                            FHitResult_UE425 gh{};
                            float gz = e.pos.Z - 85.0f;
                            if (traceBudget > 0) {
                                traceBudget--;
                                if (LineTraceSimple(world, { e.pos.X, e.pos.Y, e.pos.Z + 40.0f },
                                                    { e.pos.X, e.pos.Y, e.pos.Z - 260.0f }, tank, e.pawn, &gh) &&
                                    (gh.Flags & 1u) != 0) {
                                    gz = gh.ImpactPoint.Z;
                                }
                            }
                            foundHe         = true;
                            heActor         = e.pawn;
                            heAim           = { e.pos.X, e.pos.Y, gz - 2.0f };
                            heSolPos        = e.pos;
                            heCluster       = false;
                            heUsedGnd       = true;
                            heIsAt          = true;
                            heIsOutpost     = false;
                            heIsCoverSplash = false;
                            heClusterCount  = 1;
                            break;
                        }
                    }
                    // AT soldier hiding behind wall/hedgerow -> blast the cover with Main Cannon HE!
                    FVector splashPt{};
                    if (traceBudget >= 4 && probeWallCoverSplashHe(e.pos, e.pawn, splashPt)) {
                        foundHe         = true;
                        heActor         = e.pawn;
                        heAim           = splashPt;
                        heSolPos        = e.pos;
                        heCluster       = false;
                        heUsedGnd       = false;
                        heIsAt          = true;
                        heIsOutpost     = false;
                        heIsCoverSplash = true;
                        heClusterCount  = 2;
                        break;
                    }
                }
            }
        }

        // Priority 2b: Enemy Outposts (AOutpost <= 280m, direct LOS OR wall-splash!)
        if (!foundHe && traceBudget >= 3) {
            static std::vector<EnemyOutpostInfo> s_enemyOps;
            ScanEnemyOutposts(world, gameState, u.team, pos, 28000.0f, s_enemyOps);
            if (!s_enemyOps.empty()) {
                std::sort(s_enemyOps.begin(), s_enemyOps.end(), [&](const EnemyOutpostInfo& a, const EnemyOutpostInfo& b) {
                    const float ya = std::atan2(a.pos.Y - aimOrigin.Y, a.pos.X - aimOrigin.X) * kRadDeg;
                    const float yb = std::atan2(b.pos.Y - aimOrigin.Y, b.pos.X - aimOrigin.X) * kRadDeg;
                    const float sa = -Dist2D(pos, a.pos) - std::fabs(WrapDeg(ya - curTurWorldYaw)) * 45.0f;
                    const float sb = -Dist2D(pos, b.pos) - std::fabs(WrapDeg(yb - curTurWorldYaw)) * 45.0f;
                    return sa > sb;
                });
                const size_t maxOpProbes = std::min<size_t>(2, s_enemyOps.size());
                for (size_t oi = 0; oi < maxOpProbes && traceBudget >= 2; ++oi) {
                    const auto& op = s_enemyOps[oi];
                    if (op.actor == u.skipPlimTarget && now < u.skipPlimUntil) continue;
                    const float dOp = Dist2D(pos, op.pos);
                    if (dOp < 1200.0f || dOp > 28000.0f) continue;
                    const FVector opTop{ op.pos.X, op.pos.Y, op.pos.Z + 35.0f };

                    const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, opTop, {}, u.shells.heSpeedCm, u.shells.heGravScale);
                    if (!IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) continue;

                    FHitResult_UE425 hit{};
                    traceBudget--;
                    const bool directLos = !LineTraceSimple(world, aimOrigin, opTop, tank, op.actor, &hit);
                    bool splashReachable = false;
                    FVector aimAt = { op.pos.X, op.pos.Y, op.pos.Z + 12.0f };
                    if (directLos) {
                        splashReachable = true;
                    } else if ((hit.Flags & 1u) != 0 &&
                               Dist3D(aimOrigin, hit.ImpactPoint) >= 1200.0f &&
                               Dist2D(hit.ImpactPoint, op.pos) <= 450.0f &&
                               std::fabs(hit.ImpactPoint.Z - op.pos.Z) <= 260.0f) {
                        splashReachable = true;
                        aimAt           = hit.ImpactPoint;
                    }
                    if (splashReachable) {
                        foundHe         = true;
                        heActor         = op.actor;
                        heAim           = aimAt;
                        heSolPos        = op.pos;
                        heCluster       = false;
                        heUsedGnd       = directLos;
                        heIsAt          = false;
                        heIsOutpost     = true;
                        heIsCoverSplash = false;
                        heClusterCount  = 5;
                        break;
                    }
                }
            }
        }

        // Keep steady cluster lock ONLY if no higher-priority AT soldier / OP preempted it!
        if (!foundHe && u.hasTarget && u.targetIsCluster && now < u.clusterLockUntil) {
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

        // Rank top 1..3 clusters from Director Blackboard (zero FoW, zero FSKP!)
        int cOrder[kMaxEnemyClusters]{};
        float cScore[kMaxEnemyClusters]{};
        int cNum = 0;
        if (!foundHe) {
            for (int i = 0; i < bb.enemyClusterCount && i < kMaxEnemyClusters; ++i) {
                const auto& cl = bb.enemyClusters[i];
                if (cl.count <= 0) continue;
                const FVector cp{ cl.x, cl.y, cl.z };
                const float d = Dist2D(pos, cp);
                if (d < 1200.0f || d > 28000.0f) continue;
                const float cyaw = std::atan2(cp.Y - aimOrigin.Y, cp.X - aimOrigin.X) * kRadDeg;
                cOrder[cNum] = i;
                cScore[cNum] = static_cast<float>(cl.count) * 4000.0f - d - std::fabs(WrapDeg(cyaw - curTurWorldYaw)) * 55.0f;
                if (i == u.order.preferredCluster) cScore[cNum] += 1800.0f;
                if (u.order.hasInfFireReq && Dist2D(cp, u.order.infFireReqPos) < 4500.0f) cScore[cNum] += 4500.0f;
                cNum++;
            }
            for (int i = 0; i < cNum; ++i) {
                for (int j = i + 1; j < cNum; ++j) {
                    if (cScore[j] > cScore[i]) {
                        std::swap(cScore[i], cScore[j]);
                        std::swap(cOrder[i], cOrder[j]);
                    }
                }
            }
        }

        // Probe top 1..3 clusters (direct ground HE first, then multi-point wall/facade/corner HE splash!)
        const int maxClusterProbes = foundHe ? 0 : std::min(3, cNum);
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
            const FVector aimPt{ cp.X, cp.Y, gz - 2.0f };
            if (probeParabolicHe3(aimPt, cp, nullptr)) {
                foundHe         = true;
                heActor         = nullptr;
                heAim           = aimPt;
                heSolPos        = cp;
                heCluster       = true;
                heUsedGnd       = true;
                heIsCoverSplash = false;
                heIsAt          = (u.hasKnownAtThreat && Dist2D(cp, u.knownAtPos) <= 850.0f);
                heClusterCount  = cl.count;
                break;
            }
            FVector splashPt{};
            if (traceBudget >= 4 && probeWallCoverSplashHe(cp, nullptr, splashPt)) {
                foundHe         = true;
                heActor         = nullptr;
                heAim           = splashPt;
                heSolPos        = cp;
                heCluster       = true;
                heUsedGnd       = false;
                heIsCoverSplash = true;
                heIsAt          = (u.hasKnownAtThreat && Dist2D(cp, u.knownAtPos) <= 850.0f);
                heClusterCount  = cl.count;
                break;
            }
        }

        // Individual enemy infantry fallback (direct Coax/ground HE OR behind-wall HE splash, up to 280m!)
        if (!foundHe && traceBudget >= 2 && !s_detailedEnemies.empty()) {
            std::sort(s_detailedEnemies.begin(), s_detailedEnemies.end(), [&](const EnemyInfantryInfo& a, const EnemyInfantryInfo& b) {
                const float ya = std::atan2(a.pos.Y - aimOrigin.Y, a.pos.X - aimOrigin.X) * kRadDeg;
                const float yb = std::atan2(b.pos.Y - aimOrigin.Y, b.pos.X - aimOrigin.X) * kRadDeg;
                return ScoreInfantryTarget(Dist2D(pos, a.pos), a.isAntiTank, WrapDeg(ya - curTurWorldYaw), 1) >
                       ScoreInfantryTarget(Dist2D(pos, b.pos), b.isAntiTank, WrapDeg(yb - curTurWorldYaw), 1);
            });
            const int maxSoldiers = std::min<int>(4, static_cast<int>(s_detailedEnemies.size()));
            for (int si = 0; si < maxSoldiers && traceBudget >= 2; ++si) {
                const auto& e    = s_detailedEnemies[si];
                void* pawn       = e.pawn;
                const FVector ep = e.pos;
                if (pawn == u.skipPlimTarget && now < u.skipPlimUntil) continue;
                const float dEp = Dist2D(pos, ep);

                // If Coaxial MG available & exposed infantry <= 130m (or AT <= 180m), direct chest-LOS check costs only 1 trace!
                if (hasCoaxMg && dEp <= (e.isAntiTank ? kCoaxMaxRangeCm : 13000.0f)) {
                    const FVector chest{ ep.X, ep.Y, ep.Z + 45.0f };
                    const BallisticSolution sol = SolveBallisticIntercept(aimOrigin, chest, {}, 80000.0f, 1.0f);
                    if (IsDirWithinPitchLimits(quat, sol.aimDir, pitchMin, pitchMax)) {
                        traceBudget--;
                        if (!LineTraceSimple(world, aimOrigin, chest, tank, pawn)) {
                            foundHe         = true;
                            heActor         = pawn;
                            heAim           = { ep.X, ep.Y, ep.Z - 75.0f };
                            heSolPos        = ep;
                            heCluster       = false;
                            heUsedGnd       = true;
                            heIsCoverSplash = false;
                            heIsAt          = e.isAntiTank;
                            heClusterCount  = 1;
                            break;
                        }
                    }
                }

                if (traceBudget < 4 || dEp < 1200.0f) continue;
                FHitResult_UE425 gh{};
                traceBudget--;
                float gz = ep.Z - 85.0f;
                if (LineTraceSimple(world, { ep.X, ep.Y, ep.Z + 40.0f }, { ep.X, ep.Y, ep.Z - 260.0f }, tank, pawn, &gh) &&
                    (gh.Flags & 1u) != 0) {
                    gz = gh.ImpactPoint.Z;
                }
                const FVector feetPt{ ep.X, ep.Y, gz - 2.0f };
                if (probeParabolicHe3(feetPt, ep, pawn)) {
                    foundHe         = true;
                    heActor         = pawn;
                    heAim           = feetPt;
                    heSolPos        = ep;
                    heCluster       = false;
                    heUsedGnd       = true;
                    heIsCoverSplash = false;
                    heIsAt          = e.isAntiTank;
                    heClusterCount  = 1;
                    break;
                }
                FVector splashPt{};
                if (traceBudget >= 4 && probeWallCoverSplashHe(ep, pawn, splashPt)) {
                    foundHe         = true;
                    heActor         = pawn;
                    heAim           = splashPt;
                    heSolPos        = ep;
                    heCluster       = false;
                    heUsedGnd       = false;
                    heIsCoverSplash = true;
                    heIsAt          = e.isAntiTank;
                    heClusterCount  = 1;
                    break;
                }
            }
        }

        if (foundHe) {
            if (!u.hasTarget || u.targetIsArmor || u.targetActor != heActor ||
                (heCluster && Dist2D(u.heSoldierPos, heSolPos) > 1400.0f)) {
                u.bracketZCm     = 0.0f;
                u.heConsecMisses = 0;
            }
            u.hasTarget           = true;
            u.targetActor         = heActor;
            u.targetPos           = heAim;
            u.heSoldierPos        = heSolPos;
            u.heAimRelPos         = { heAim.X - heSolPos.X, heAim.Y - heSolPos.Y, heAim.Z - heSolPos.Z };
            u.targetIsArmor       = false;
            u.targetIsCluster     = heCluster;
            u.targetIsAntiTank    = heIsAt;
            u.targetIsOutpost     = heIsOutpost;
            u.targetIsCoverSplash = heIsCoverSplash;
            u.targetClusterCount  = heClusterCount;
            u.clusterLockUntil    = heCluster ? (now + 2.5f) : 0.0f;
            u.heAimUsedGround     = heUsedGnd;
            u.hasSuppressPt       = false;
            if (u.visibleEnemyInfCount < heClusterCount) {
                u.visibleEnemyInfCount = heClusterCount;
            }
        } else {
            u.hasTarget           = false;
            u.targetActor         = nullptr;
            u.targetIsCluster     = false;
            u.targetIsAntiTank    = false;
            u.targetIsOutpost     = false;
            u.targetIsCoverSplash = false;
            u.targetClusterCount  = 0;
            u.clusterLockUntil    = 0.0f;
        }
    }

    // Refresh HE fire-hold hysteresis whenever holding an active HE target
    if (u.hasTarget && !u.targetIsArmor) {
        u.heHoldUntil = std::max(u.heHoldUntil, now + 3.5f);
    }

    // 3. Priority 3: Aggressive HE Cover/Wall/Hedgerow/Tree-Trunk Blind-Fire (No Ammo Conservation, Zero FSKP!)
    if (!u.hasTarget && u.state == CrewState::Anchor) {
        bool hasCoverZone = false;
        FVector coverZone{};
        float   zoneSpreadCm = 900.0f;

        if (u.order.hasInfFireReq) {
            const float dReq = Dist2D(pos, u.order.infFireReqPos);
            if (dReq >= 3500.0f && dReq <= 26000.0f) {
                hasCoverZone = true;
                coverZone    = u.order.infFireReqPos;
                zoneSpreadCm = 750.0f;
            }
        }
        if (!hasCoverZone && u.hasLastEnemyCover && (now - u.lastEnemyCoverAt) <= 25.0f) {
            const float dCov = Dist2D(pos, u.lastEnemyCoverPos);
            if (dCov >= 3500.0f && dCov <= 26000.0f) {
                hasCoverZone = true;
                coverZone    = u.lastEnemyCoverPos;
                zoneSpreadCm = 850.0f;
            }
        }
        if (!hasCoverZone && bb.hasObj) {
            const float dObj = Dist2D(pos, bb.objPos);
            if (dObj >= 4000.0f && dObj <= 26000.0f) {
                hasCoverZone = true;
                coverZone    = bb.objPos;
                zoneSpreadCm = 1200.0f;
            }
        }

        if (hasCoverZone) {
            const bool needPick = !u.hasSuppressPt || now >= u.nextSuppressPickAt ||
                                  Dist2D(u.suppressPt, coverZone) > 3000.0f;
            if (needPick) {
                bool picked = false;
                const float baseYaw = std::atan2(coverZone.Y - aimOrigin.Y, coverZone.X - aimOrigin.X);
                const float baseDist = Dist2D(aimOrigin, coverZone);

                for (int attempt = 0; attempt < 3 && !picked; ++attempt) {
                    // Attempt 0..1: Probe solid vertical cover surface (walls, hedgerows, tree trunks, facades)
                    const float yawJit = (Rand01() * 2.0f - 1.0f) * (9.0f * kDegRad);
                    const float probeH = (attempt == 0) ? 120.0f : 200.0f;
                    const float rayLen = std::min(28000.0f, baseDist + 1800.0f);
                    const FVector rayEnd{
                        aimOrigin.X + std::cos(baseYaw + yawJit) * rayLen,
                        aimOrigin.Y + std::sin(baseYaw + yawJit) * rayLen,
                        coverZone.Z + probeH
                    };
                    FHitResult_UE425 wh{};
                    if (LineTraceObstacle(world, aimOrigin, rayEnd, tank, nullptr, &wh) &&
                        (wh.Flags & 1u) != 0 && wh.ImpactNormal.Z < 0.78f) {
                        const float dHit = Dist3D(aimOrigin, wh.ImpactPoint);
                        if (dHit >= 2500.0f && Dist2D(wh.ImpactPoint, coverZone) <= 2500.0f) {
                            const FVector cand = wh.ImpactPoint;
                            const BallisticSolution solCand = SolveBallisticIntercept(
                                aimOrigin, cand, {}, u.shells.heSpeedCm, u.shells.heGravScale);
                            if (IsDirWithinPitchLimits(quat, solCand.aimDir, pitchMin, pitchMax) &&
                                ParabolicArcClear(world, tank, nullptr, aimOrigin, solCand.aimDir,
                                                  u.shells.heSpeedCm, u.shells.heGravScale, solCand.tof,
                                                  cand, true, 1600.0f)) {
                                u.suppressPt         = cand;
                                u.hasSuppressPt      = true;
                                u.nextSuppressPickAt = now + 6.0f;
                                picked = true;
                                break;
                            }
                        }
                    }

                    // Fallback: Ground-verified HE impact right beside the suspected infantry cover
                    const float ang = Rand01() * 2.0f * kPi;
                    const float rad = std::sqrt(Rand01()) * zoneSpreadCm;
                    const float cx  = coverZone.X + std::cos(ang) * rad;
                    const float cy  = coverZone.Y + std::sin(ang) * rad;
                    FHitResult_UE425 gh{};
                    if (!LineTraceSimple(world, { cx, cy, coverZone.Z + 3000.0f },
                                         { cx, cy, coverZone.Z - 3500.0f }, tank, nullptr, &gh) ||
                        (gh.Flags & 1u) == 0 || gh.ImpactNormal.Z < 0.55f) {
                        continue;
                    }
                    const FVector cand{ cx, cy, gh.ImpactPoint.Z - 2.0f };
                    if (Dist3D(aimOrigin, cand) < 1200.0f) continue;
                    const BallisticSolution solCand = SolveBallisticIntercept(
                        aimOrigin, cand, {}, u.shells.heSpeedCm, u.shells.heGravScale);
                    if (!IsDirWithinPitchLimits(quat, solCand.aimDir, pitchMin, pitchMax)) continue;
                    if (ParabolicArcClear(world, tank, nullptr, aimOrigin, solCand.aimDir,
                                          u.shells.heSpeedCm, u.shells.heGravScale, solCand.tof,
                                          cand, true, 1600.0f)) {
                        u.suppressPt         = cand;
                        u.hasSuppressPt      = true;
                        u.nextSuppressPickAt = now + 6.0f;
                        picked = true;
                        break;
                    }
                }
                if (!picked) {
                    u.hasSuppressPt      = false;
                    u.nextSuppressPickAt = now + 2.0f;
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
    const bool hasArmorLos    = !u.isSpg && !cfg.tankIgnoreArmor && hasMainCannon && (u.hasTarget && u.targetIsArmor);
    const bool canEngageArmor = hasArmorLos && (now >= u.engageBlockBypassUntil);

    // Update Black Circle Strongpoint Hold (enter <= 60m, exit > 68m / sector change / fallbackTransit / escape hatch)
    // SPGs stay at their rear indirect firing anchor and NEVER park inside the 60m strongpoint circle.
    // Tank Battle Mode: tanks capture from ANYWHERE inside the active 400m x 400m blue/red sector zone,
    // so NEVER force tanks to pile into the tiny 60m black circle!
    if (u.isSpg || cfg.tankBattleMode) {
        u.inBlackCircleHold = false;
    } else if (u.inBlackCircleHold) {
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
                             (!u.combatEvadeActive && u.evadeStallSec >= 1.8f);
        if (doneRev) {
            u.evadeStallSec      = 0.0f;
            u.lowSpdStallSec     = 0.0f;
            u.combatEvadeActive  = false;
            u.evadeCooldownUntil = std::max(u.evadeCooldownUntil, now + 4.5f);
            u.navForceReplan     = true;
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

    // Immediate Combat Evade on damage, close AT ambush (<32m), or Director Evade directive (10s cooldown),
    // deferring up to 1.2s if lined up to fire an immediately ready AP return shot!
    const bool closeAtAmbush    = !u.isSpg && u.hasKnownAtThreat && ((now - u.knownAtSeenAt) < 1.5f) &&
                                  (Dist2D(pos, u.knownAtPos) <= 3200.0f);
    const bool wantEvadeNow     = (u.tookHitRecently || closeAtAmbush || u.order.role == ArmorRole::Evade) &&
                                  !u.order.fallbackTransit && now >= u.evadeCooldownUntil;
    const bool readyToFireApNow = hasArmorLos && (u.fcs.dbgBarrelErrDeg <= 3.0f) && (now >= u.fcs.nextFireAt);
    if (wantEvadeNow) {
        if (readyToFireApNow && !closeAtAmbush && u.deferredEvadeAt < 0.0f) {
            u.deferredEvadeAt = now + 1.2f;
        } else if (u.deferredEvadeAt < 0.0f) {
            u.evadeCooldownUntil = now + 10.0f;
            StartEvadeReverse(u, pos, 2.2f, now, stats, true);
            return;
        }
    }
    u.tookHitRecently = false;
    if (u.deferredEvadeAt >= 0.0f) {
        if (u.order.fallbackTransit) {
            u.deferredEvadeAt = -1.0f;
        } else if (!readyToFireApNow || now >= u.deferredEvadeAt) {
            u.evadeCooldownUntil = now + 10.0f;
            StartEvadeReverse(u, pos, 2.2f, now, stats, true);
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

    // Dedicated SPG Transit <-> Anchor transitions (Round 3 Rear-Fire Iron Law):
    //   - Covers ALL u.isSpg (even if !spgProf.valid), NEVER falls into regular tank assault or Black Circle!
    //   - Once already inside safe rear firing band & flat ground: STAY ANCHORED, NEVER push forward!
    //   - If an enemy tank approaches < 260m: immediately retreat back toward friendly HQ!
    if (u.isSpg) {
        const float spgMinCm   = u.spgProf.valid ? u.spgProf.minRangeCm : 10000.0f;
        const float spgMaxCm   = u.spgProf.valid ? u.spgProf.maxRangeCm : 60000.0f;
        const float maxGradRaw = u.spgProf.valid ? u.spgProf.maxTerrainGrad : 15.0f;
        const float safeMinR   = std::max(spgMinCm + 2500.0f,
                                          (!bb.isDefendingTeam && spgMaxCm >= 40000.0f) ? 34000.0f : (spgMinCm + 1500.0f));
        const float safeMaxR   = std::max(safeMinR + 2000.0f, spgMaxCm - 3500.0f);
        const bool inSafeBand  = bb.hasObj && (dObj >= safeMinR) && (dObj <= safeMaxR);
        const float maxGradDeg = ClampF(maxGradRaw - 1.5f, 4.0f, 22.0f);
        const bool flatEnough  = (u.lastGroundNormZ >= std::cos(maxGradDeg * kDegRad));

        // Enemy heavy tank closing in (< 260m): evacuate backward toward friendly HQ!
        if (u.spgThreatenedByArmor) {
            if (u.spgNearestEnemyTankCm < 18000.0f && now >= u.evadeCooldownUntil) {
                u.evadeCooldownUntil = now + 8.0f;
                StartEvadeReverse(u, pos, 2.8f, now, stats, true);
                return;
            }
            if (u.state != CrewState::Transit) {
                DirectorInvalidateSpgAnchor(u.team, now, 35.0f);
                u.state             = CrewState::Transit;
                u.justArrivedAnchor = false;
                u.aligningHull      = false;
                u.alignRevUntil     = 0.0f;
                u.hullLockedUntil   = 0.0f;
                u.forcedAlignYaw    = false;
                u.navForceReplan    = true;
                u.stuckCheckAt      = now;
                u.stuckCheckPos     = pos;
                u.lowSpdStallSec    = 0.0f;
            }
            return;
        }

        if (u.state == CrewState::Transit) {
            const bool arrivedAnchor = u.order.hasAnchorPos && (dAnchor < 2200.0f);
            // Iron Law: the moment SPG is on flat ground inside safe rear band (and >=350m from enemy armor),
            // STOP & Anchor immediately — NEVER keep driving forward toward the frontline!
            const bool earlyRearStop = !u.order.fallbackTransit && inSafeBand && flatEnough &&
                                       (u.spgNearestEnemyTankCm >= kSpgEnemyTankMinDistCm) &&
                                       (u.laneBlockedCount < 2);
            if (arrivedAnchor || earlyRearStop) {
                u.state              = CrewState::Anchor;
                u.justArrivedAnchor  = true;
                u.inOverwatchHalt    = false;
                u.aligningHull       = false;
                u.alignRevUntil      = 0.0f;
                u.alignCooldownUntil = 0.0f;
                u.stuckCount         = 0;
                u.stuckAtAnchor      = false;
                u.lowSpdStallSec     = 0.0f;
            }
        } else { // CrewState::Anchor
            const bool outOfBand    = bb.hasObj && (dObj > safeMaxR + 1500.0f || dObj < safeMinR - 2500.0f);
            const bool fallbackMove = u.order.fallbackTransit && u.order.hasAnchorPos && (dAnchor > 2200.0f);
            const bool needRepos    = outOfBand || !flatEnough || (u.laneBlockedCount >= 2);
            if (fallbackMove || needRepos) {
                u.state             = CrewState::Transit;
                u.justArrivedAnchor = false;
                u.aligningHull      = false;
                u.alignRevUntil     = 0.0f;
                u.hullLockedUntil   = 0.0f;
                u.forcedAlignYaw    = false;
                u.navForceReplan    = true;
                u.stuckCheckAt      = now;
                u.stuckCheckPos     = pos;
                u.lowSpdStallSec    = 0.0f;
            }
        }
        return;
    }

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
                // Rear Overwatch Fire-Halt: stop to hammer enemy groups (<=220m), behind-wall enemies (<=180m), AT (<=200m), or close self-defense (<=65m)
                stopForHe = (dTgt <= 22000.0f && (u.visibleEnemyInfCount >= 4 || u.targetClusterCount >= 3)) ||
                            (u.targetIsCoverSplash && dTgt <= 18000.0f) ||
                            (u.targetIsAntiTank && dTgt <= 20000.0f) ||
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
            u.hullLockedUntil   = 0.0f;
            u.navForceReplan    = true;
            u.stuckCheckAt      = now;
            u.stuckCheckPos     = pos;
            u.lowSpdStallSec    = 0.0f;
        }
    }
}

// ---------------------------------------------------------------------------
// 20Hz Director-Driven Driver Loop (Req B Direct Velocity/Yaw + Req C Front Armor)
// ---------------------------------------------------------------------------
void StepDriver20Hz(void* world, void* tank, const TankSeatInfo& seats,
                    const FVector& pos, const FQuat& quat,
                    const std::vector<CachedTank>& liveTanks,
                    const Config& cfg, Stats& stats, TankUnit& u, float now, float drvDt) {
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

    // Stationary Combat States: Anchor & Engage -> Req C Tight +-20 deg Front-Armor Pivot & Hold!
    if (u.state == CrewState::Anchor || u.state == CrewState::Engage) {
        const bool isCasemateSpg = u.isSpg && u.spgProf.valid && u.spgProf.clampYaw;
        const bool hasCannon     = IsValidUObject(seats.mainCannon);
        const TankWeaponState ws = hasCannon ? ReadWeaponState(seats.mainCannon) : TankWeaponState{};
        const bool cannonInReload = !hasCannon || (ws.isLoaded == 0) || (ws.isLoading != 0) ||
                                    (ws.isUnloading != 0) || ((u.fcs.nextFireAt - now) > 1.2f);
        const bool firingHe = (u.hasTarget && !u.targetIsArmor) || (now < u.heHoldUntil) || u.hasSuppressPt;
        const bool firingAp = (u.state == CrewState::Engage) && u.hasTarget && u.targetIsArmor;

        FrontArmorAlignInput aIn{};
        aIn.hullYawDeg          = hullYawDeg;
        aIn.threat              = u.primaryThreat;
        aIn.isCasemateSpg       = isCasemateSpg;
        aIn.casemateYawLimDeg   = isCasemateSpg ? u.spgProf.yawLimitDeg : 180.0f;
        aIn.forcedCasemateAlign = u.forcedAlignYaw;
        aIn.forcedCasemateYaw   = u.forcedAlignYawDeg;
        aIn.isFiringHe          = firingHe;
        aIn.isFiringAp          = firingAp;
        aIn.mainCannonInReload  = cannonInReload;
        aIn.hullLocked          = (now < u.hullLockedUntil);
        aIn.currentlyAligning   = u.aligningHull;
        aIn.curAlignGoalYawDeg  = u.alignGoalYawDeg;
        aIn.groundNormZ         = u.lastGroundNormZ;

        const FrontArmorAlignResult aRes = EvaluateFrontArmorAlignment(aIn);
        if (aRes.wantPivot && now >= u.alignCooldownUntil) {
            if (!u.aligningHull) {
                u.aligningHull    = true;
                u.alignGoalYawDeg = aRes.goalYawDeg;
                u.alignUntil      = now + 8.0f;
            } else if (isCasemateSpg || u.forcedAlignYaw) {
                u.alignGoalYawDeg = aRes.goalYawDeg;
            }
            if (now >= u.alignUntil) {
                u.aligningHull       = false;
                u.alignCooldownUntil = now + 2.5f;
                u.hullLockedUntil    = std::max(u.hullLockedUntil, now + kHullLockDurationSec);
            } else {
                DirectorDriveInput dIn{};
                dIn.enabled       = true;
                dIn.humanInDriver = seats.humanInDriver;
                dIn.mode          = DirectorDriveMode::Pivot;
                dIn.weightClass   = u.weightClass;
                dIn.hullYawDeg    = hullYawDeg;
                dIn.desiredYawDeg = u.alignGoalYawDeg;
                dIn.curYawRateDeg = u.filtYawRate;
                dIn.turnSign      = u.turnSign;
                dIn.dt            = drvDt;
                u.dirDriveCmd     = ComputeDirectorDriveCommand(dIn);
                u.turnSign        = u.dirDriveCmd.nextTurnSign;
                u.lastErrDeg      = u.dirDriveCmd.yawErrDeg;
                u.antiJamStallSec = 0.0f;
                u.lowSpdStallSec  = 0.0f;
                u.curSteer        = ClampF(u.dirDriveCmd.omegaTargetDeg / 32.0f, -1.0f, 1.0f);
                u.curThrottle     = u.dirDriveCmd.keepAwakeThrottle;
                u.curGear         = 0;
                return;
            }
        } else {
            if (aRes.settledNow || u.aligningHull || u.justArrivedAnchor) {
                u.hullLockedUntil = std::max(u.hullLockedUntil, now + kHullLockDurationSec);
            }
            u.aligningHull      = false;
            u.justArrivedAnchor = false;
        }

        // Settled within frontal arc -> smooth zero-velocity hold + handbrake (stillFire=100%!)
        DirectorDriveInput hIn{};
        hIn.enabled       = true;
        hIn.humanInDriver = seats.humanInDriver;
        hIn.mode          = DirectorDriveMode::Hold;
        hIn.weightClass   = u.weightClass;
        hIn.hullYawDeg    = hullYawDeg;
        hIn.dt            = drvDt;
        u.dirDriveCmd     = ComputeDirectorDriveCommand(hIn);
        SetCachedBrake(u, pos, now, drvDt);
        return;
    }

    // Request 3x3 NavMesh tile ring whenever moving >16m so wide-body corridors stream seamlessly ahead!
    if (!u.hasFocusPos || Dist2D(pos, u.lastFocusPos) > 1600.0f) {
        u.lastFocusPos = pos;
        u.hasFocusPos  = true;
        HLLNav::RequestTileFocusRing({ pos.X, pos.Y, pos.Z });
    }

    // Combat Evade State (Req C): ALWAYS keep front glacis facing threat while reversing smoothly (-240 cm/s)!
    // NEVER spin 180 deg to expose rear/side armor!
    if (u.state == CrewState::Evade) {
        const float threatYaw = u.primaryThreat.valid ? u.primaryThreat.threatYawDeg : hullYawDeg;
        if (!u.evadeBlockedRear && !IsRearClear(world, tank, pos, quat, hullYawDeg, 480.0f)) {
            u.evadeBlockedRear = true;
        }

        DirectorDriveInput dIn{};
        dIn.enabled       = true;
        dIn.humanInDriver = seats.humanInDriver;
        dIn.weightClass   = u.weightClass;
        dIn.hullYawDeg    = hullYawDeg;
        dIn.desiredYawDeg = threatYaw;
        dIn.curYawRateDeg = u.filtYawRate;
        dIn.escapeSign    = u.escapeSign;
        dIn.turnSign      = u.turnSign;
        dIn.dt            = drvDt;
        if (u.evadeBlockedRear) {
            // Rear blocked: stay nose-toward-threat (pivot glacis onto threat, NEVER spin 180 away!)
            dIn.mode = (std::fabs(WrapDeg(threatYaw - hullYawDeg)) > 12.0f)
                ? DirectorDriveMode::Pivot : DirectorDriveMode::Hold;
        } else {
            dIn.mode = DirectorDriveMode::CombatEvadeReverse;
        }
        u.dirDriveCmd = ComputeDirectorDriveCommand(dIn);
        u.turnSign    = u.dirDriveCmd.nextTurnSign;
        u.lastErrDeg  = u.dirDriveCmd.yawErrDeg;
        u.curSteer    = ClampF(u.dirDriveCmd.omegaTargetDeg / 32.0f, -1.0f, 1.0f);
        u.curThrottle = u.dirDriveCmd.keepAwakeThrottle;
        u.curGear     = 0;
        return;
    }

    // Transit State (Round 3): Locked Recast wide-body route (12s replan) + Pure-Pursuit (10..18m)
    // + turn-then-drive hysteresis + dual-channel wide-track whiskers + patient anti-stuck recovery!
    u.aligningHull      = false;
    u.alignRevUntil     = 0.0f;
    u.justArrivedAnchor = false;
    u.hullLockedUntil   = 0.0f;
    FVector goal = u.order.hasAnchorPos ? u.order.anchorPos : (bb.hasEscort ? bb.escortPos : bb.objPos);
    if (u.isSpg && u.spgThreatenedByArmor && bb.hasObj) {
        const float spgMin = u.spgProf.valid ? u.spgProf.minRangeCm : 10000.0f;
        const float spgMax = u.spgProf.valid ? u.spgProf.maxRangeCm : 60000.0f;
        const float rearR  = ComputeIdealSpgStandoffCm(spgMin, spgMax, bb.isDefendingTeam);
        const float rearY  = ComputeSpgRearYawRad(bb.objPos, bb.hasOwnHQ, bb.ownHQPos,
                                                  bb.hasWatchPos, bb.watchYawDeg, u.team);
        goal = { bb.objPos.X + std::cos(rearY) * rearR,
                 bb.objPos.Y + std::sin(rearY) * rearR,
                 bb.hasOwnHQ ? bb.ownHQPos.Z : bb.objPos.Z };
    } else if (u.order.isHunter && IsValidUObject(u.order.hunterTarget)) {
        FVector hpos{}; FQuat hq{};
        if (GetActorLocationAndQuat(u.order.hunterTarget, hpos, hq)) {
            const float hang = std::atan2(pos.Y - hpos.Y, pos.X - hpos.X) + 0.55f * u.escapeSign;
            goal = { hpos.X + std::cos(hang) * 9500.0f, hpos.Y + std::sin(hang) * 9500.0f, hpos.Z };
        }
    }

    const float distToGoal   = Dist2D(pos, goal);
    const float directYawDeg = std::atan2(goal.Y - pos.Y, goal.X - pos.X) * kRadDeg;

    // Smooth 2.4s Anti-Jam Reverse + arc-out yaw
    if (u.antiJamActive) {
        if (now < u.antiJamReverseUntil && IsRearClear(world, tank, pos, quat, hullYawDeg, 360.0f)) {
            DirectorDriveInput dIn{};
            dIn.enabled       = true;
            dIn.humanInDriver = seats.humanInDriver;
            dIn.mode          = DirectorDriveMode::AntiJamReverse;
            dIn.weightClass   = u.weightClass;
            dIn.hullYawDeg    = hullYawDeg;
            dIn.curYawRateDeg = u.filtYawRate;
            dIn.escapeSign    = u.escapeSign;
            dIn.dt            = drvDt;
            u.dirDriveCmd     = ComputeDirectorDriveCommand(dIn);
            u.curSteer        = ClampF(u.dirDriveCmd.omegaTargetDeg / 32.0f, -1.0f, 1.0f);
            u.curThrottle     = u.dirDriveCmd.keepAwakeThrottle;
            u.curGear         = 0;
            return;
        }
        u.antiJamActive   = false;
        u.antiJamStallSec = 0.0f;
        u.navForceReplan  = true;
    }

    // Lock Recast wide-body tank route for 12.0s (replan early ONLY on >25m goal shift or forced obstacle replan!)
    const bool goalShifted = !u.hasNavPathGoal || Dist2D(goal, u.navPathGoal) > 2500.0f;
    if (now >= u.nextNavReplanAt || ((u.navForceReplan || goalShifted) && now >= (u.nextNavReplanAt - 10.5f))) {
        const int nPts = HLLNav::FindTankPathWaypoints({ pos.X, pos.Y, pos.Z }, { goal.X, goal.Y, goal.Z },
                                                       u.navPath, 24);
        u.navForceReplan = false;
        u.navPathGoal    = goal;
        u.hasNavPathGoal = true;
        bool acceptPath  = false;
        if (nPts >= 2) {
            // Accept valid lateral/detour Recast routes around hedgerows instead of discarding them to navPath=0/0!
            const FVector endWp{ u.navPath[nPts - 1].X, u.navPath[nPts - 1].Y, u.navPath[nPts - 1].Z };
            acceptPath = (Dist2D(pos, endWp) >= 800.0f) || (distToGoal <= 2000.0f);
        }
        if (acceptPath) {
            u.navPathCount = nPts;
            u.navPathIdx   = 1;
            while (u.navPathIdx + 1 < u.navPathCount &&
                   Dist2D(pos, { u.navPath[u.navPathIdx].X, u.navPath[u.navPathIdx].Y, u.navPath[u.navPathIdx].Z }) < 850.0f) {
                u.navPathIdx++;
            }
            u.nextNavReplanAt = now + 12.0f;
        } else {
            u.navPathCount    = 0;
            u.navPathIdx      = 0;
            u.nextNavReplanAt = now + 3.0f;
        }
    }

    // Smooth Pure-Pursuit carrot (10m..18m lookahead along locked Recast wide-body waypoints)
    float navYawDeg = directYawDeg;
    if (u.navPathCount >= 2 && u.navPathIdx < u.navPathCount) {
        const int maxProbe = std::min(u.navPathCount - 1, u.navPathIdx + 3);
        for (int k = maxProbe; k >= u.navPathIdx; --k) {
            const FVector wp{ u.navPath[k].X, u.navPath[k].Y, u.navPath[k].Z };
            if (Dist2D(pos, wp) < 850.0f) {
                u.navPathIdx = std::min(u.navPathCount - 1, k + 1);
                break;
            }
        }
        const FVector lastWp{ u.navPath[u.navPathCount - 1].X, u.navPath[u.navPathCount - 1].Y, u.navPath[u.navPathCount - 1].Z };
        if (Dist2D(pos, lastWp) < 1000.0f && distToGoal > 2000.0f) {
            u.navPathCount   = 0;
            u.navPathIdx     = 0;
            u.navForceReplan = true;
        } else {
            const float lookaheadCm = ClampF(1000.0f + std::fabs(u.lastFwdSpd) * 1.35f, 1000.0f, 1800.0f);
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
                navYawDeg = std::atan2(lookPt.Y - pos.Y, lookPt.X - pos.X) * kRadDeg;
            }
        }
    }

    // Dual-channel (ECC_Vehicle + ECC_Pawn) wide-track whisker probe (5Hz = 0.20s)
    // Center whisker sweeps left/center/right tracks (0, ±165cm) x dual heights (+55/+125cm) to catch Carentan hedgerows!
    if (now >= u.nextObsCheckAt) {
        u.nextObsCheckAt = now + 0.20f;
        const float lookCm = ClampF(950.0f + std::fabs(u.lastFwdSpd) * 1.2f, 950.0f, 1800.0f);
        u.whiskerLeftClr   = SampleSingleWhiskerClearance(world, tank, pos, quat, WrapDeg(hullYawDeg - 28.0f), lookCm, liveTanks, false);
        u.whiskerCenterClr = SampleSingleWhiskerClearance(world, tank, pos, quat, hullYawDeg,                   lookCm, liveTanks, true);
        u.whiskerRightClr  = SampleSingleWhiskerClearance(world, tank, pos, quat, WrapDeg(hullYawDeg + 28.0f), lookCm, liveTanks, false);

        // Only commit a 2.5s smooth detour bias when center lane is genuinely blocked (cC < 0.55)
        if (u.whiskerCenterClr < 0.55f && now >= u.committedDetourUntil) {
            const float pushSign = (std::fabs(u.whiskerRightClr - u.whiskerLeftClr) >= 0.08f)
                ? ((u.whiskerRightClr > u.whiskerLeftClr) ? 1.0f : -1.0f) : u.escapeSign;
            u.committedDetourBias  = pushSign * 34.0f;
            u.committedDetourUntil = now + 2.5f;
        }
    }

    float plannedYawDeg = navYawDeg;
    if (now < u.antiJamDetourUntil) {
        plannedYawDeg = u.antiJamDetourYawDeg;
    } else if (now < u.committedDetourUntil) {
        plannedYawDeg = WrapDeg(navYawDeg + u.committedDetourBias);
    }

    // Tank Battle Mode friendly-tank spacing repulsion: prevent multi-tank armored columns from jamming bumper-to-bumper!
    if (cfg.tankBattleMode && distToGoal > 1800.0f) {
        float repX = 0.0f, repY = 0.0f;
        for (const auto& lt : liveTanks) {
            if (lt.actor == tank || !lt.alive || lt.team != u.team) continue;
            const float dx = pos.X - lt.pos.X;
            const float dy = pos.Y - lt.pos.Y;
            const float d  = std::hypot(dx, dy);
            if (d > 50.0f && d < 2400.0f) {
                const float w = (2400.0f - d) / 2400.0f;
                repX += (dx / d) * w;
                repY += (dy / d) * w;
            }
        }
        const float rLen = std::hypot(repX, repY);
        if (rLen > 0.15f) {
            const float planRad = plannedYawDeg * kDegRad;
            const float bx = std::cos(planRad) + repX * 0.65f;
            const float by = std::sin(planRad) + repY * 0.65f;
            if (std::hypot(bx, by) > 0.1f) {
                plannedYawDeg = std::atan2(by, bx) * kRadDeg;
            }
        }
    }

    // Compute Director-Drive velocity & yaw rate target (turn-then-drive hysteresis + ±4.5 deg deadband!)
    DirectorDriveInput dIn{};
    dIn.enabled            = true;
    dIn.humanInDriver      = seats.humanInDriver;
    dIn.mode               = DirectorDriveMode::Transit;
    dIn.weightClass        = u.weightClass;
    dIn.hullYawDeg         = hullYawDeg;
    dIn.desiredYawDeg      = plannedYawDeg;
    dIn.curYawRateDeg      = u.filtYawRate;
    dIn.distToGoalCm       = distToGoal;
    dIn.whiskerLeftClr     = u.whiskerLeftClr;
    dIn.whiskerCenterClr   = u.whiskerCenterClr;
    dIn.whiskerRightClr    = u.whiskerRightClr;
    dIn.escapeSign         = u.escapeSign;
    dIn.turnSign           = u.turnSign;
    dIn.filtWhiskerBiasDeg = u.filtWhiskerBiasDeg;
    dIn.transitPivoting    = u.transitPivoting;
    dIn.dt                 = drvDt;

    u.dirDriveCmd        = ComputeDirectorDriveCommand(dIn);
    u.filtWhiskerBiasDeg = u.dirDriveCmd.nextWhiskerBiasDeg;
    u.turnSign           = u.dirDriveCmd.nextTurnSign;
    u.transitPivoting    = u.dirDriveCmd.nextTransitPivoting;
    u.lastErrDeg         = u.dirDriveCmd.yawErrDeg;
    u.curSteer           = ClampF(u.dirDriveCmd.omegaTargetDeg / 32.0f, -1.0f, 1.0f);
    u.curThrottle        = u.dirDriveCmd.keepAwakeThrottle;
    u.curGear            = 0;

    // Progress & stall tracking (Round 3: 120s window, patient thresholds so AI drives out naturally!)
    if (u.consecHops > 0 && u.lastHopDistToGoalCm > 0.0f && distToGoal <= u.lastHopDistToGoalCm - 2200.0f) {
        u.consecHops = 0;
    }
    if (u.requestRedeploy && HasClearedRedeployMark(tank, pos, 3500.0f)) {
        u.requestRedeploy  = false;
        u.cumStall60Sec    = 0.0f;
        u.cumStallWindowAt = now;
        ClearRedeployMark(tank);
    }
    if (u.cumStallWindowAt < 0.0f || (now - u.cumStallWindowAt) >= kRedeployWindowSec) {
        u.cumStallWindowAt = now;
        u.cumStall60Sec    = 0.0f;
    }
    const bool activelyNeutralPivoting = (std::fabs(u.dirDriveCmd.vTargetCms) < 25.0f) &&
                                         (std::fabs(u.dirDriveCmd.omegaTargetDeg) > 4.0f) &&
                                         (std::fabs(u.filtYawRate) >= 8.0f);
    if (!u.hasStallRef || Dist2D(pos, u.stallStartPos) >= 450.0f) {
        u.stallStartPos = pos;
        u.hasStallRef   = true;
        u.stallSec      = 0.0f;
    } else if (!activelyNeutralPivoting) {
        u.stallSec += drvDt;
        if (u.stallSec > stats.maxStallSec) stats.maxStallSec = u.stallSec;
    }
    if (u.progressAt < 0.0f) {
        u.progressAt  = now;
        u.progressPos = pos;
    } else if (now - u.progressAt >= 10.0f) {
        if (Dist2D(pos, u.progressPos) >= 750.0f) {
            u.stuckCount     = 0;
            u.antiJamAttempt = 0;
            u.escSignTries   = 0;
        }
        u.progressAt  = now;
        u.progressPos = pos;
    }

    // Patient Anti-Jam (Round 3): trigger at >= 3.0s speed stall, wedged neutral-pivot stall,
    // berm-climbing stall, or 18s zero-displacement; execute 2.4s smooth reverse with escalating turn
    // angles (±50° -> ∓90° -> ±130°), report wider 4.5m obstacle block to Recast, and only resort
    // to Unwedge at stuckCount >= 6 (>=25s cd)!
    const float vCmdAbs     = std::fabs(u.dirDriveCmd.vTargetCms);
    const float wCmdAbs     = std::fabs(u.dirDriveCmd.omegaTargetDeg);
    const FVector hullFwd3  = QuatRotate(quat, { 1.0f, 0.0f, 0.0f });
    const bool climbingBerm = (u.dirDriveCmd.vTargetCms > 50.0f) && (hullFwd3.Z > 0.34f) && (u.lastFwdSpd < 120.0f);
    const bool pivotJammed  = (vCmdAbs < 100.0f) && (wCmdAbs >= 8.0f) && (std::fabs(u.filtYawRate) < 4.0f);
    if (climbingBerm) {
        u.antiJamStallSec += drvDt * 2.0f;
        u.cumStall60Sec   += drvDt;
    } else if (vCmdAbs >= 100.0f) {
        const bool jammed = (u.dirDriveCmd.vTargetCms > 0.0f)
            ? (u.lastFwdSpd < 0.35f * u.dirDriveCmd.vTargetCms)
            : (-u.lastFwdSpd < 0.35f * vCmdAbs);
        if (jammed) {
            u.antiJamStallSec += drvDt;
            u.cumStall60Sec   += drvDt;
        } else {
            u.antiJamStallSec = std::max(0.0f, u.antiJamStallSec - drvDt * 2.0f);
        }
    } else if (pivotJammed) {
        u.antiJamStallSec += drvDt;
        u.cumStall60Sec   += drvDt;
    } else {
        u.antiJamStallSec = std::max(0.0f, u.antiJamStallSec - drvDt * 2.0f);
    }

    if (u.consecHops >= kRedeployMinHops || u.cumStall60Sec >= kRedeployCumStallSec) {
        if (!u.requestRedeploy) SetRedeployMark(tank, pos);
        u.requestRedeploy = true;
    }

    if (u.antiJamStallSec >= kAntiJamStallThreshSec || u.stallSec >= 18.0f) {
        u.antiJamStallSec = 0.0f;
        u.stallStartPos   = pos;
        u.stallSec        = 0.0f;
        u.stuckCount++;
        u.antiJamAttempt++;
        stats.stuckEscapes++;

        // Report wider 4.5m obstacle footprint (center + ±1.8m left/right) to Recast NavMesh & force replan
        const float hRad = hullYawDeg * kDegRad;
        const float hx = std::cos(hRad), hy = std::sin(hRad);
        const float rx = -hy, ry = hx;
        for (float lat : { 0.0f, -180.0f, 180.0f }) {
            const HLLNav::Vec3 obsPos{
                pos.X + hx * 380.0f + rx * lat,
                pos.Y + hy * 380.0f + ry * lat,
                pos.Z
            };
            HLLNav::ReportObstacle({ pos.X, pos.Y, pos.Z }, obsPos, -1, 0.0f);
        }
        u.navForceReplan = true;

        // Rare severe unwedge safety net: ONLY after >= 6 genuine jam attempts AND >= 25s cooldown!
        if (u.stuckCount >= kUnwedgeMinStuckCount && (now - u.lastUnwedgeAt) >= kUnwedgeCooldownSec) {
            float hp[3] = {};
            const bool hasHuman = HLLAI::GetHumanPosition(hp);
            if (TryUnwedgeTank(world, tank, pos, quat, goal, directYawDeg, liveTanks, hasHuman, hp, u, stats, now)) {
                if (u.consecHops >= kRedeployMinHops) {
                    if (!u.requestRedeploy) SetRedeployMark(tank, u.lastHopPos);
                    u.requestRedeploy = true;
                    u.stuckAtAnchor   = true;
                    DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
                }
                return;
            }
        }

        // Escalating escape heading (±50° -> ∓90° -> ±130°) committed after 2.4s reverse
        const float escAngle = ComputeAntiJamEscapeAngleDeg(u.antiJamAttempt, u.escapeSign);
        u.antiJamDetourYawDeg = WrapDeg(hullYawDeg + escAngle);
        u.antiJamDetourUntil  = now + kAntiJamReverseDurSec + 4.0f;
        u.escSignTries++;
        if (u.escSignTries > 2) {
            u.escapeSign   = -u.escapeSign;
            u.escSignTries = 1;
        }
        u.antiJamActive       = true;
        u.antiJamReverseUntil = now + kAntiJamReverseDurSec;
        DirectorDriveInput rIn{};
        rIn.enabled       = true;
        rIn.humanInDriver = seats.humanInDriver;
        rIn.mode          = DirectorDriveMode::AntiJamReverse;
        rIn.weightClass   = u.weightClass;
        rIn.hullYawDeg    = hullYawDeg;
        rIn.curYawRateDeg = u.filtYawRate;
        rIn.escapeSign    = (escAngle >= 0.0f) ? 1.0f : -1.0f;
        rIn.dt            = drvDt;
        u.dirDriveCmd     = ComputeDirectorDriveCommand(rIn);
        return;
    }
}

// ---------------------------------------------------------------------------
// Independent Driver Hull MG Controller (Req A):
//   - Runs ONLY when DriverSeat owns AHLLArmourWeapon_Ballistic + valid UVehicleMGController
//   - HARD RULE: NEVER turns, slows, stops, or alters hull heading/movement!
// ---------------------------------------------------------------------------
void StepDriverHullMg(void* world, void* gameState, void* tank,
                      const TankSeatInfo& seats,
                      const FVector& pos, const FQuat& quat,
                      const Config& cfg, Stats& stats,
                      TankUnit& u, float now, float dt) {
    if (!seats.hasDriverBot || seats.humanInDriver || !seats.hasHullMg ||
        !IsValidUObject(seats.hullMg) || !IsValidUObject(seats.hullMgCtrl)) {
        if (u.hullMgBurst.fxPlaying && IsValidUObject(u.lastHullMgWeapPtr)) {
            StopWeaponFireFX(u.lastHullMgWeapPtr);
        }
        u.hullMgBurst     = MgBurstState{};
        u.hullMgHasTarget = false;
        u.hullMgTargetActor = nullptr;
        return;
    }

    u.lastHullMgWeapPtr = seats.hullMg;
    TopUpAiTankMgAmmo(seats.hullMg);
    if (!ReadHullMgLimits(seats.hullMgCtrl, u.hullMgLimits)) return;

    // Query live Hull MG muzzle origin (fallback to hull bow mount)
    TankMuzzleState hmuz{};
    if (!QueryMuzzleState(seats.hullMg, pos, hmuz)) {
        const FVector bowOff = QuatRotate(quat, { 220.0f, 40.0f, 125.0f });
        hmuz.origin = { pos.X + bowOff.X, pos.Y + bowOff.Y, pos.Z + bowOff.Z };
        hmuz.dir    = QuatRotate(quat, { 1.0f, 0.0f, 0.0f });
        hmuz.valid  = true;
    }

    // 4Hz scan for enemy infantry strictly INSIDE the Hull MG forward gimbal cone (AT +12000 priority, zero FSKP!)
    if (now >= u.nextHullMgScanAt) {
        u.nextHullMgScanAt = now + 0.25f;

        static std::vector<EnemyInfantryInfo> s_hullEnemies;
        CollectEnemyInfantryDetailed(gameState, u.team, pos, 400.0f, kHullMgMaxRangeCm, s_hullEnemies);

        // Rank all in-cone candidates descending by priority score (AT +12000!)
        struct HullCand { size_t idx; float score; HullMgConeResult cone; };
        std::vector<HullCand> cands;
        cands.reserve(s_hullEnemies.size());
        for (size_t i = 0; i < s_hullEnemies.size(); ++i) {
            const auto& e = s_hullEnemies[i];
            const FVector chest{ e.pos.X, e.pos.Y, e.pos.Z + 45.0f };
            const HullMgConeResult cone = EvaluateHullMgCone(hmuz.origin, quat, chest, u.hullMgLimits, kHullMgMaxRangeCm);
            if (!cone.inCone) continue;
            cands.push_back({ i, ScoreInfantryTarget(cone.distCm, e.isAntiTank, cone.localYawDeg, 1), cone });
        }
        std::sort(cands.begin(), cands.end(), [](const HullCand& a, const HullCand& b) {
            return a.score > b.score;
        });

        bool found = false;
        const size_t maxProbes = std::min<size_t>(4, cands.size());
        for (size_t pi = 0; pi < maxProbes; ++pi) {
            const auto& e = s_hullEnemies[cands[pi].idx];
            const FVector chest{ e.pos.X, e.pos.Y, e.pos.Z + 45.0f };
            if (!LineTraceSimple(world, hmuz.origin, chest, tank, e.pawn)) {
                u.hullMgTargetActor = e.pawn;
                u.hullMgTargetPos   = e.pos;
                u.hullMgTargetIsAt  = e.isAntiTank;
                u.hullMgHasTarget   = true;
                found = true;
                break;
            }
        }
        if (!found) {
            u.hullMgHasTarget   = false;
            u.hullMgTargetActor = nullptr;
            u.hullMgTargetIsAt  = false;
        }
    }

    // Refresh live locked pawn position & verify still inside natural gimbal cone
    HullMgConeResult liveCone{};
    if (u.hullMgHasTarget) {
        FVector tp{}; FQuat tq{};
        if (IsValidUObject(u.hullMgTargetActor) && IsPawnAliveDamageable(u.hullMgTargetActor) &&
            GetActorLocationAndQuat(u.hullMgTargetActor, tp, tq)) {
            u.hullMgTargetPos = tp;
            const FVector chest{ tp.X, tp.Y, tp.Z + 45.0f };
            liveCone = EvaluateHullMgCone(hmuz.origin, quat, chest, u.hullMgLimits, kHullMgMaxRangeCm);
            if (!liveCone.inCone) {
                u.hullMgHasTarget   = false;
                u.hullMgTargetActor = nullptr;
            }
        } else {
            u.hullMgHasTarget   = false;
            u.hullMgTargetActor = nullptr;
        }
    }

    // Smoothly slew UVehicleMGController gimbal inside cone (or return to center 0,0 when idle)
    const float desYaw   = u.hullMgHasTarget ? liveCone.localYawDeg   : 0.0f;
    const float desPitch = u.hullMgHasTarget ? liveCone.localPitchDeg : 0.0f;
    const float maxStep  = 85.0f * ClampF(dt, 0.001f, 0.15f);
    u.hullMgCurYawDeg   += ClampF(desYaw   - u.hullMgCurYawDeg,   -maxStep, maxStep);
    u.hullMgCurPitchDeg += ClampF(desPitch - u.hullMgCurPitchDeg, -maxStep, maxStep);
    UpdateHullMgRotation(seats.driverSeat, seats.hullMgCtrl, u.hullMgCurYawDeg, u.hullMgCurPitchDeg, u.hullMgLimits);

    const bool hullMgReloading = IsWeaponReloadingOrEmpty(seats.hullMg);
    const TankWeaponState hullWs = ReadWeaponState(seats.hullMg);
    const bool hullSoftwareBelt = (ReadWeaponClipSize(seats.hullMg, hullWs.curAmmo) == 0u);

    const bool gimbalAligned = u.hullMgHasTarget &&
                               !hullMgReloading &&
                               (std::fabs(desYaw   - u.hullMgCurYawDeg)   <= 4.5f) &&
                               (std::fabs(desPitch - u.hullMgCurPitchDeg) <= 4.5f) &&
                               CanWeaponFire(seats.hullMg);

    const float fireInterval = ReadBallisticFireInterval(seats.hullMg);
    const MgBurstStepResult br = StepMgBurstController(
        u.hullMgBurst, gimbalAligned, fireInterval, now, Rand01(),
        hullMgReloading, hullSoftwareBelt);
    if (br.wantStopFx) {
        StopWeaponFireFX(seats.hullMg);
    }
    if (br.wantFireRound) {
        const FVector chest{ u.hullMgTargetPos.X, u.hullMgTargetPos.Y, u.hullMgTargetPos.Z + 45.0f };
        const BallisticSolution sol = SolveBallisticIntercept(hmuz.origin, chest, {}, 80000.0f, 1.0f);
        FVector fireDir = sol.aimDir;
        const float spread = 0.0055f / std::max(0.5f, cfg.difficulty);
        fireDir.X += (Rand01() * 2.0f - 1.0f) * spread;
        fireDir.Y += (Rand01() * 2.0f - 1.0f) * spread;
        fireDir.Z += (Rand01() * 2.0f - 1.0f) * spread * 0.6f;
        const float fl = std::sqrt(fireDir.X * fireDir.X + fireDir.Y * fireDir.Y + fireDir.Z * fireDir.Z);
        if (fl > 1e-4f) { fireDir.X /= fl; fireDir.Y /= fl; fireDir.Z /= fl; }

        bool simFx = false;
        if (FireWeaponBallistic(seats.hullMg, hmuz.origin, fireDir, br.wantStartFx, simFx)) {
            stats.hullMgShots++;
            u.sinceLastShotSec = 0.0f;
            if (u.hullMgTargetIsAt) stats.atPrioShots++;
            if (simFx) stats.cannonFireFx++;
        }
    }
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
    fb.sinceLastShotSec = u.sinceLastShotSec;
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
    fb.isSpg            = u.isSpg;
    fb.weightClass      = u.weightClass;
    fb.spgMinRangeCm    = u.spgProf.valid ? u.spgProf.minRangeCm : 10000.0f;
    fb.spgMaxRangeCm    = u.spgProf.valid ? u.spgProf.maxRangeCm : 60000.0f;
    return fb;
}

void StepUnitCommanderAndDriver(void* world, void* gameState, void* tank,
                                const TankSeatInfo& seats,
                                const FVector& pos, const FQuat& quat,
                                const std::vector<CachedTank>& liveTanks,
                                const std::vector<CachedSoftVehicle>& liveSoftVehicles,
                                const Config& cfg, Stats& stats,
                                TankUnit& u, float now, float dt) {
    u.isSpg             = seats.isSpg;
    u.isMountedHowitzer = seats.isMountedHowitzer;
    u.sinceLastShotSec  = std::min(1e6f, u.sinceLastShotSec + std::max(0.0f, dt));
    if (!u.weightClassResolved) {
        u.weightClass         = ClassifyTankWeightClass(tank, seats.isSpg);
        u.weightClassResolved = true;
    }

    // Prevent ASelfPropelledArtillery range-origin self-destruct when AI SPG moves between sectors
    if (seats.isSpg && !seats.hasHumanInside) {
        MaintainAiSpgRangeOrigin(tank, pos);
    }

    // Track nearest live enemy non-SPG tank distance for SPG rear-fire discipline & retreat (< 260m)
    if (u.isSpg) {
        float bestEt = 1e9f;
        for (const auto& et : liveTanks) {
            if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive || et.isSpg) continue;
            const float d = Dist2D(pos, et.pos);
            if (d < bestEt) bestEt = d;
        }
        u.spgNearestEnemyTankCm = bestEt;
        u.spgThreatenedByArmor  = (bestEt < kSpgRetreatTankDistCm);
    } else {
        u.spgNearestEnemyTankCm = 1e9f;
        u.spgThreatenedByArmor  = false;
    }

    // Pull latest order from Armored Battle Director
    u.order = DirectorGetOrder(tank, u.team, pos);
    const auto& bb = DirectorGetBlackboard(u.team);
    const float hullYawDeg = QuatYawDeg(quat);

    // Track incoming tank damage via ArmourHealth -> record incoming threat bearing (Req C) + AT help request!
    uint32_t curHull = 0, curTotal = 0;
    if (ReadTankHealth(tank, curHull, curTotal)) {
        if (u.hasLastHp && curTotal + 1 < u.lastTotalHp) {
            u.tookHitRecently = true;

            // Record incoming threat direction: nearest enemy tank (if !TankIgnoreArmor) > nearest AT soldier > watch axis
            float dmgYaw = hullYawDeg;
            bool  hasDmg = false;
            if (!cfg.tankIgnoreArmor) {
                float bestED = 45000.0f;
                for (const auto& et : liveTanks) {
                    if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive) continue;
                    const float d = Dist2D(pos, et.pos);
                    if (d < bestED) {
                        bestED = d;
                        dmgYaw = std::atan2(et.pos.Y - pos.Y, et.pos.X - pos.X) * kRadDeg;
                        hasDmg = true;
                    }
                }
            }
            if (!hasDmg && u.hasKnownAtThreat && (now - u.knownAtSeenAt) < 8.0f) {
                dmgYaw = std::atan2(u.knownAtPos.Y - pos.Y, u.knownAtPos.X - pos.X) * kRadDeg;
                hasDmg = true;
            }
            if (!hasDmg && u.order.hasWatchPos) {
                dmgYaw = u.order.watchYawDeg;
                hasDmg = true;
            } else if (!hasDmg && bb.hasWatchPos) {
                dmgYaw = bb.watchYawDeg;
                hasDmg = true;
            }
            if (hasDmg) {
                u.hasDamageThreat        = true;
                u.lastDamageThreatYawDeg = dmgYaw;
                u.lastDamageThreatUntil  = now + 10.0f;
            }

            // Post bidirectional Tank->Infantry AT help request so nearby escort squad sweeps AT threats!
            FVector threatPt = u.order.hasWatchPos ? u.order.watchPos : pos;
            const float dThreat = Dist2D(pos, threatPt);
            if (dThreat > 7500.0f) {
                const float invD = 5500.0f / dThreat;
                threatPt.X = pos.X + (threatPt.X - pos.X) * invD;
                threatPt.Y = pos.Y + (threatPt.Y - pos.Y) * invD;
                threatPt.Z = pos.Z;
            }
            const float tPos3[3] = { pos.X, pos.Y, pos.Z };
            const float hPos3[3] = { threatPt.X, threatPt.Y, threatPt.Z };
            HLLAI::PostTankAtHelpRequest(u.team, tPos3, hPos3, now);
        }
        u.lastTotalHp = curTotal;
        u.hasLastHp   = true;
    }

    // Resolve any pending AP/HE shot confirmation
    ResolvePendingShot(tank, u, stats, now);

    const bool hasMainCannon = IsValidUObject(seats.mainCannon);

    // Keep MountedHowitzer SPG range/pitch profile fresh even before gunner is seated so Director uses exact ranges
    if (seats.isMountedHowitzer && hasMainCannon) {
        ReadSpgBallisticsProfile(tank, seats.turretComp, seats.mainCannon, u.spgProf);
    } else if (!seats.isMountedHowitzer) {
        u.spgProf.valid = false;
    }

    // Keep skeletal mesh bones live for main cannon, Coaxial MG & Driver Hull MG
    KeepTankMeshBonesLive(tank, seats.mainCannon, seats.coaxMg, seats.hullMg);

    // Run Commander target acquisition (4Hz AP / 2.5Hz SoftVeh+AT+HE+Coax) when gunner & valid main cannon are present
    if (seats.hasGunnerBot && IsValidUObject(seats.turretComp) && hasMainCannon) {
        EnsureTurretSeatBound(tank, seats.gunnerSeat, seats.turretComp, u.seatRepPrimed);
        EnsureShellProfileResolved(tank, seats.mainCannon, seats.isMountedHowitzer, u.team, u.shells);
        StepCommander(world, gameState, tank, seats.turretComp, seats.hasCoaxMg, pos, quat, liveTanks, liveSoftVehicles, cfg, u, now, dt);
    } else if (!hasMainCannon) {
        u.hasTarget           = false;
        u.targetActor         = nullptr;
        u.targetIsArmor       = false;
        u.targetIsSoftVehicle = false;
        u.targetIsAntiTank    = false;
        u.hasSuppressPt       = false;
        u.spgTargetIsIndirect = false;
    }

    // Compute unified primary threat bearing (Req C):
    //   Enemy Tank (!TankIgnoreArmor) > Enemy AT / Recent Damage > Active HE / InfFireReq > Watch Axis
    {
        PrimaryThreatInput ptIn{};
        ptIn.tankPos         = pos;
        ptIn.tankIgnoreArmor = cfg.tankIgnoreArmor;
        if (!cfg.tankIgnoreArmor) {
            if (u.hasTarget && u.targetIsArmor) {
                ptIn.hasEnemyTank = true;
                ptIn.enemyTankPos = u.targetPos;
            } else if (u.order.priorityEnemyTank != nullptr && IsValidUObject(u.order.priorityEnemyTank) &&
                       IsTankAlive(u.order.priorityEnemyTank)) {
                FVector ep{}; FQuat eq{};
                if (GetActorLocationAndQuat(u.order.priorityEnemyTank, ep, eq) && Dist2D(pos, ep) <= cfg.tankRangeCm) {
                    ptIn.hasEnemyTank = true;
                    ptIn.enemyTankPos = ep;
                }
            } else {
                float bestTD = cfg.tankRangeCm;
                for (const auto& et : liveTanks) {
                    if (et.actor == tank || et.team == u.team || (et.team != 1 && et.team != 2) || !et.alive) continue;
                    const float d = Dist2D(pos, et.pos);
                    if (d < bestTD) {
                        bestTD            = d;
                        ptIn.hasEnemyTank = true;
                        ptIn.enemyTankPos = et.pos;
                    }
                }
            }
        }
        ptIn.hasRecentDamage    = u.hasDamageThreat && (now < u.lastDamageThreatUntil);
        ptIn.recentDamageYawDeg = u.lastDamageThreatYawDeg;
        ptIn.hasEnemyAt         = u.hasKnownAtThreat && ((now - u.knownAtSeenAt) < 6.0f) &&
                                  (Dist2D(pos, u.knownAtPos) <= kCoaxMaxRangeCm);
        ptIn.enemyAtPos         = u.knownAtPos;
        ptIn.hasActiveHe        = u.hasTarget && !u.targetIsArmor;
        ptIn.activeHePos        = u.heSoldierPos;
        ptIn.hasInfFireReq      = u.order.hasInfFireReq;
        ptIn.infFireReqPos      = u.order.infFireReqPos;
        ptIn.hasWatchPos        = u.order.hasWatchPos || bb.hasWatchPos;
        ptIn.watchPos           = u.order.hasWatchPos ? u.order.watchPos : bb.watchPos;
        ptIn.watchYawDeg        = u.order.hasWatchPos ? u.order.watchYawDeg : bb.watchYawDeg;
        ptIn.hasObjPos          = bb.hasObj;
        ptIn.objPos             = bb.objPos;

        u.primaryThreat        = ResolvePrimaryThreatYaw(ptIn);
        u.lastFrontAlignErrDeg = u.primaryThreat.valid
            ? std::fabs(WrapDeg(hullYawDeg - u.primaryThreat.threatYawDeg)) : 0.0f;

        if (u.primaryThreat.valid && (u.state == CrewState::Anchor || u.state == CrewState::Engage || u.state == CrewState::Evade)) {
            stats.frontAlignSamples++;
            stats.frontAlignErrSumDeg += static_cast<double>(u.lastFrontAlignErrDeg);
            stats.lastFrontAlignDeg    = u.lastFrontAlignErrDeg;
        }
    }

    // CRITICAL HUMAN HANDOFF (Req B): the moment humanInDriver is true (or no AI driver bot),
    // immediately stop calling SetPhysicsLinearVelocity/AngularVelocity and restore 100% manual control!
    if (!seats.hasDriverBot || seats.humanInDriver || !IsValidUObject(seats.tm)) {
        u.dirDriveActive       = false;
        u.dirDriveCmd          = DirectorDriveOutput{};
        u.cmdAngVelZRad        = 0.0f;
        u.pivotFrictionCompRad = 0.0f;
        ReleaseAiDriverOverride(seats.tm, u.lastAiDriverCtrl);
        u.lastHoldHuman = false;
        if (u.hullMgBurst.fxPlaying && IsValidUObject(u.lastHullMgWeapPtr)) {
            StopWeaponFireFX(u.lastHullMgWeapPtr);
        }
        u.hullMgBurst     = MgBurstState{};
        u.hullMgHasTarget = false;
        return;
    }

    SetAiDriverOverride(seats.tm, seats.driverBot, u.lastAiDriverCtrl);
    EnsureTankEngineStarted(tank, seats.tm, seats.driverBot, u.lastDriverBot, u.enginePrimed, now);

    // Independent Driver Hull MG (Req A): scans & fires strictly inside forward gimbal cone, NEVER turns hull!
    StepDriverHullMg(world, gameState, tank, seats, pos, quat, cfg, stats, u, now, dt);

    // Update hull yaw-rate & real PhysX speed telemetry every frame (needed for FCS steady gate & Director-Drive!)
    if (u.hasPrevYaw && dt > 0.001f) {
        const float instRate = ClampF(WrapDeg(hullYawDeg - u.prevHullYawDeg) / dt, -90.0f, 90.0f);
        u.filtYawRate = u.filtYawRate * 0.75f + instRate * 0.25f;
    }
    u.prevHullYawDeg = hullYawDeg;
    u.hasPrevYaw     = true;

    FVector curLinVel{}, curAngVelRad{};
    const bool hasPhysVel = GetTankPhysicsVelocity(tank, curLinVel, curAngVelRad);
    float tmSpd = 0.0f;
    ReadTankDriveTelemetry(seats.tm, tmSpd, u.lastRpm, u.dbgRawGear);
    if (hasPhysVel) {
        const FVector hullFwd = QuatRotate(quat, { 1.0f, 0.0f, 0.0f });
        const float fLen = std::hypot(hullFwd.X, hullFwd.Y);
        const float fx = (fLen > 1e-4f) ? (hullFwd.X / fLen) : 1.0f;
        const float fy = (fLen > 1e-4f) ? (hullFwd.Y / fLen) : 0.0f;
        u.lastFwdSpd = curLinVel.X * fx + curLinVel.Y * fy;
    } else {
        u.lastFwdSpd = tmSpd;
    }
    if (std::fabs(u.lastFwdSpd) < 1600.0f && std::fabs(u.lastFwdSpd) > stats.maxFwdSpeedCms) {
        stats.maxFwdSpeedCms = std::fabs(u.lastFwdSpd);
    }
    if (u.lastRpm > stats.maxEngineRpm) stats.maxEngineRpm = u.lastRpm;

    // STRICT Human Gunner / Commander Hold-Still Rule
    if (seats.humanInGunOrCmd) {
        u.lastHoldHuman        = true;
        u.dirDriveActive       = false;
        u.cmdAngVelZRad        = 0.0f;
        u.pivotFrictionCompRad = 0.0f;
        u.aligningHull         = false;
        u.alignRevUntil        = 0.0f;
        stats.humanHoldBrakes++;
        SetCachedBrake(u, pos, now, dt);
        if (hasPhysVel && (std::hypot(curLinVel.X, curLinVel.Y) > 2.5f || std::fabs(curAngVelRad.Z) > 0.015f)) {
            DirectorDriveOutput holdCmd{};
            holdCmd.applyPhysics   = true;
            holdCmd.stationaryHold = true;
            const DirectorPhysicsResult ph = ComputeDirectorPhysicsStep(holdCmd, quat, curLinVel, curAngVelRad, u.weightClass, dt);
            if (ph.applyPhysics) SetTankPhysicsVelocity(tank, ph.newLinVel, ph.newAngVelRad);
        }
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

    // 20Hz Director-Drive control step (staggered by slotIdx)
    if (now >= u.nextDriverTickAt) {
        const float drvDt = (u.lastDriverTickAt > 0.0f) ? ClampF(now - u.lastDriverTickAt, 0.01f, 0.25f) : 0.05f;
        u.lastDriverTickAt = now;
        u.nextDriverTickAt = now + 0.05f;
        StepDriver20Hz(world, tank, seats, pos, quat, liveTanks, cfg, stats, u, now, drvDt);
    }

    // 60Hz Direct Velocity & Angular Velocity Actuator (NO gear shifting on cruise, friction-compensated neutral pivot!)
    if (u.dirDriveCmd.applyPhysics && hasPhysVel) {
        u.dirDriveActive = true;
        const DirectorPhysicsResult phys = ComputeDirectorPhysicsStep(
            u.dirDriveCmd, quat, curLinVel, curAngVelRad, u.weightClass, dt,
            u.cmdAngVelZRad, u.pivotFrictionCompRad);
        u.cmdAngVelZRad        = phys.nextCmdAngVelZRad;
        u.pivotFrictionCompRad = phys.nextPivotCompRad;
        if (u.dirDriveCmd.stationaryHold) {
            if (phys.applyPhysics && (std::hypot(curLinVel.X, curLinVel.Y) > 0.5f || std::fabs(curAngVelRad.Z) > 0.002f)) {
                SetTankPhysicsVelocity(tank, phys.newLinVel, phys.newAngVelRad);
            }
            ApplyFullTankBrake(seats.tm);
        } else {
            const bool isNeutralPivot = (std::fabs(u.dirDriveCmd.vTargetCms) < 25.0f) &&
                                        (std::fabs(u.dirDriveCmd.omegaTargetDeg) > 1.5f);
            if (isNeutralPivot) {
                WakeTankPhysics(tank);
            }
            if (phys.applyPhysics) {
                SetTankPhysicsVelocity(tank, phys.newLinVel, phys.newAngVelRad);
            }
            if (phys.needKinematicYawAssist && u.lastGroundNormZ > 0.78f &&
                std::fabs(phys.kinematicYawStepDeg) > 0.005f) {
                // PhysX 3.4 sticky-tire safety net: smoothly advance yaw while preserving exact pos/pitch/roll!
                RotateTankYawPreservingTilt(tank, pos, quat, phys.kinematicYawStepDeg);
            }
            const DirectorDriveParams dp = GetDirectorDriveParams(u.weightClass);
            const float drvSteer = ClampF(u.dirDriveCmd.omegaTargetDeg / std::max(10.0f, dp.maxYawRateDeg), -1.0f, 1.0f);
            // Neutral-pivot feeds Gear 1 + counter-steer to break PhysX sticky-tire lock & animate opposite tracks;
            // Cruise keeps Neutral (gear=0) so gear shifts NEVER fight Director-Drive velocity!
            const int32_t drvGear = isNeutralPivot ? 1 : 0;
            const float   drvThr  = isNeutralPivot ? 0.45f : u.dirDriveCmd.keepAwakeThrottle;
            ApplyTankDriveInputs(seats.tm, drvSteer, drvThr, 0.0f, 0.0f, drvGear, 0);
        }
    } else {
        u.dirDriveActive       = false;
        u.cmdAngVelZRad        = 0.0f;
        u.pivotFrictionCompRad = 0.0f;
        ApplyFullTankBrake(seats.tm);
    }
}

void StepUnitGunner(void* world, void* gameState, void* tank,
                    const TankSeatInfo& seats,
                    const FVector& pos, const FQuat& quat,
                    const Config& cfg, Stats& stats,
                    TankUnit& u, float now, float dt) {
    if (!seats.hasGunnerBot || !IsValidUObject(seats.turretComp)) {
        if (u.coaxBurst.fxPlaying && IsValidUObject(u.lastCoaxWeapPtr)) {
            StopWeaponFireFX(u.lastCoaxWeapPtr);
        }
        u.coaxBurst = MgBurstState{};
        return;
    }

    const auto& bb = DirectorGetBlackboard(u.team);
    const bool hasCoax = seats.hasCoaxMg && IsValidUObject(seats.coaxMg) && !u.isSpg;
    if (hasCoax) {
        u.lastCoaxWeapPtr = seats.coaxMg;
        TopUpAiTankMgAmmo(seats.coaxMg);
    }

    // Req A: Arbitrate Main Cannon AP / Main Cannon HE / Coaxial MG
    const bool hasMainCannon = IsValidUObject(seats.mainCannon);
    const TankWeaponState ws = hasMainCannon ? ReadWeaponState(seats.mainCannon) : TankWeaponState{};
    const bool hasActiveInf  = (u.hasTarget && !u.targetIsArmor) || u.hasSuppressPt;
    const FVector infAimPos  = (u.hasTarget && !u.targetIsArmor) ? u.heSoldierPos : u.suppressPt;

    const bool coaxFriendlyClear = true; // Round 4: friendly-fire FSKP removed for tank crews

    GunnerWeaponInput wIn{};
    wIn.hasCoaxMg             = hasCoax;
    wIn.hasMainCannon         = hasMainCannon;
    wIn.hasArmorTarget        = u.hasTarget && u.targetIsArmor && !cfg.tankIgnoreArmor;
    wIn.tankIgnoreArmor       = cfg.tankIgnoreArmor;
    wIn.hasInfantryTarget     = hasActiveInf;
    wIn.infIsAntiTank         = u.hasTarget && !u.targetIsArmor && u.targetIsAntiTank;
    wIn.isSuppressHe          = !u.hasTarget && u.hasSuppressPt;
    wIn.isOutpostTarget       = u.hasTarget && !u.targetIsArmor && u.targetIsOutpost;
    wIn.isSoftVehicle         = u.hasTarget && !u.targetIsArmor && u.targetIsSoftVehicle;
    wIn.isCoverSplash         = u.hasTarget && !u.targetIsArmor && u.targetIsCoverSplash;
    wIn.infDistCm             = hasActiveInf ? Dist3D(pos, infAimPos) : 99999.0f;
    wIn.infClusterCount       = std::max(1, u.targetClusterCount);
    wIn.mainCannonLoaded      = (ws.isLoaded != 0);
    wIn.mainCannonLoading     = (ws.isLoading != 0) || (ws.isUnloading != 0);
    wIn.mainCannonCooldownSec = std::max(0.0f, u.fcs.nextFireAt - now);
    wIn.heBlockedByFskp       = false;
    wIn.coaxFriendlyClear     = true;
    wIn.tankFwdSpeedCms       = u.lastFwdSpd;

    const GunnerWeaponChoice gunChoice = DecideGunnerWeapon(wIn);

    FcsTargetInput tgt{};
    const bool hasArmorDuelThreat = !cfg.tankIgnoreArmor &&
                                    ((u.hasTarget && u.targetIsArmor) || (u.order.priorityEnemyTank != nullptr));
    const bool heQuiet12s = (u.heHoldUntil <= 0.0f) || (now >= u.heHoldUntil + 8.5f);
    tgt.tankIgnoreArmor   = cfg.tankIgnoreArmor;
    // Round 3/4: When no enemy tank duel is active, stay HE-ready for aggressive wall/cover/OP shelling
    // (Req 6 still fires chambered HE immediately & reloads AP the instant an enemy tank appears!).
    tgt.preferHeStandby   = u.isSpg || cfg.tankIgnoreArmor || !hasArmorDuelThreat || (now < u.heHoldUntil);
    tgt.allowIdleApSwap   = !u.isSpg && !cfg.tankIgnoreArmor && hasArmorDuelThreat && heQuiet12s &&
                            (u.state == CrewState::Transit || u.noShotSec > 12.0f);
    tgt.useCoaxAim        = (gunChoice == GunnerWeaponChoice::CoaxMg);
    tgt.tankBattleMode    = cfg.tankBattleMode;
    tgt.tankBattleDiff    = cfg.tankBattleDifficulty;
    tgt.apAimPlan         = cfg.tankBattleMode ? u.tbAimPlan : TankApAimPlan{};
    tgt.spgProf           = u.spgProf;
    if (u.hasTarget && (!cfg.tankIgnoreArmor || !u.targetIsArmor)) {
        tgt.hasTarget       = true;
        tgt.isArmor         = u.targetIsArmor;
        tgt.isSoftVehicle   = u.targetIsSoftVehicle;
        tgt.isSuppressHe    = false;
        tgt.isOutpostTarget = !u.targetIsArmor && u.targetIsOutpost;
        tgt.isCoverSplash   = !u.targetIsArmor && u.targetIsCoverSplash;
        tgt.isSpgIndirect   = u.isSpg && u.spgProf.valid && u.spgTargetIsIndirect;
        tgt.targetActor     = u.targetActor;
        tgt.aimPos          = u.targetPos;
        tgt.targetVel       = (u.targetIsArmor || u.targetIsSoftVehicle) ? GetTankVelocity(u.targetActor) : FVector{};
        tgt.heSoldierPos    = u.heSoldierPos;
        tgt.heAimUsedGround = u.heAimUsedGround;
        tgt.targetAimZOff   = u.targetAimZOff;
        tgt.bracketZCm      = (u.isSpg || u.targetIsOutpost || u.targetIsCoverSplash) ? 0.0f : u.bracketZCm;
    } else if (u.hasSuppressPt) {
        tgt.hasTarget       = true;
        tgt.isArmor         = false;
        tgt.isSuppressHe    = true;
        tgt.isOutpostTarget = false;
        tgt.isCoverSplash   = false;
        tgt.isSpgIndirect   = u.isSpg && u.spgProf.valid;
        tgt.targetActor     = nullptr;
        tgt.aimPos          = u.suppressPt;
        tgt.heSoldierPos    = u.suppressPt;
        tgt.heAimUsedGround = true;
    }
    // Round 4 Zero Tank FoW: when idle and not ignoring armor, pre-track the nearest known enemy tank even behind cover!
    tgt.fallbackLookPos = (!cfg.tankIgnoreArmor && !u.isSpg && u.hasKnownEnemyTank)
        ? u.knownEnemyTankPos
        : (u.order.hasWatchPos ? u.order.watchPos
        : (bb.hasWatchPos ? bb.watchPos
        : (bb.hasObj ? bb.objPos : (bb.hasEscort ? bb.escortPos : pos))));

    const FcsFireResult res = StepFireControl(
        world, gameState, tank, seats, u.shells,
        pos, quat, u.team, CrewStateName(u.state),
        u.lastFwdSpd, u.filtYawRate, (u.state == CrewState::Evade),
        cfg.difficulty, tgt, u.fcs, now, dt);

    if (res.turretUpdated)  stats.turretUpdates++;
    if (res.unjamTriggered) stats.turretUnjams++;
    if (res.heBlocked)      stats.heBlocked++;

    if (res.requestHullAlignYaw) {
        u.forcedAlignYaw    = true;
        u.forcedAlignYawDeg = res.hullAlignYawDeg;
    } else {
        u.forcedAlignYaw = false;
    }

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
            u.targetIsAntiTank   = false;
            u.targetIsOutpost    = false;
            u.targetClusterCount = 0;
            u.nextApScanAt       = now;
            u.nextHeScanAt       = now;
        } else if (u.hasSuppressPt) {
            u.hasSuppressPt      = false;
            u.nextSuppressPickAt = now;
        } else {
            u.hasTarget          = false;
            u.targetIsCluster    = false;
            u.targetIsAntiTank   = false;
            u.targetIsOutpost    = false;
            u.targetClusterCount = 0;
            u.clusterLockUntil   = 0.0f;
            u.nextHeScanAt       = now;
        }
    }

    if (res.requestFskpSkip) {
        stats.friendlySkips++;
        // Req A: if HE was blocked by friendly safety (FSKP!), immediately switch to Coaxial MG when bullet line is safe!
        if (hasCoax && !tgt.isSuppressHe && coaxFriendlyClear && wIn.infDistCm <= kCoaxMaxRangeCm) {
            u.coaxFskpFallbackUntil = now + 2.5f;
        } else {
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
                u.targetIsAntiTank   = false;
                u.targetIsOutpost    = false;
                u.targetClusterCount = 0;
                u.clusterLockUntil   = 0.0f;
            }
            u.nextHeScanAt = now;
        }
    }

    if (res.requestClearBracket) {
        u.bracketZCm = 0.0f;
    }

    if (res.requestLaneRepos) {
        u.laneBlockedCount++;
        stats.laneRepos++;
        u.hasSuppressPt = false;
        u.bracketZCm    = 0.0f;
        if (u.isSpg) {
            DirectorInvalidateSpgAnchor(u.team, now, 45.0f);
        } else {
            if (u.state == CrewState::Engage) {
                u.engageBlockBypassUntil = now + 5.0f;
            }
            DirectorRequestFlankRotation(tank, u.team, u.order.anchorIdx, now);
        }
    }

    if (res.requestUnjamRepos) {
        StartEvadeReverse(u, pos, 2.8f, now, stats, false);
    }

    // Req A + Round 3: Coaxial MG burst execution with authentic belt-reload pauses & infinite reserve ammo!
    if (hasCoax) {
        const bool coaxReloading    = IsWeaponReloadingOrEmpty(seats.coaxMg);
        const TankWeaponState cWs   = ReadWeaponState(seats.coaxMg);
        const bool coaxSoftwareBelt = (ReadWeaponClipSize(seats.coaxMg, cWs.curAmmo) == 0u);
        const bool wantCoax = (gunChoice == GunnerWeaponChoice::CoaxMg) &&
                              !coaxReloading &&
                              res.coaxAimReady && coaxFriendlyClear && CanWeaponFire(seats.coaxMg);
        const float fireInterval = ReadBallisticFireInterval(seats.coaxMg);
        const MgBurstStepResult br = StepMgBurstController(
            u.coaxBurst, wantCoax, fireInterval, now, Rand01(),
            coaxReloading, coaxSoftwareBelt);
        if (br.wantStopFx) {
            StopWeaponFireFX(seats.coaxMg);
        }
        if (br.wantFireRound) {
            TankMuzzleState cmuz{};
            if (!QueryMuzzleState(seats.coaxMg, pos, cmuz)) {
                cmuz.origin = u.fcs.hasMuzzlePos ? u.fcs.lastMuzzlePos : FVector{ pos.X, pos.Y, pos.Z + 185.0f };
                cmuz.dir    = res.coaxAimDir;
            }
            const FVector chest{ infAimPos.X, infAimPos.Y, infAimPos.Z + 45.0f };
            if (!LineTraceSimple(world, cmuz.origin, chest, tank, u.targetActor)) {
                const BallisticSolution sol = SolveBallisticIntercept(cmuz.origin, chest, {}, 80000.0f, 1.0f);
                FVector fireDir = sol.aimDir;
                const float spread = 0.0045f / std::max(0.5f, cfg.difficulty);
                fireDir.X += (Rand01() * 2.0f - 1.0f) * spread;
                fireDir.Y += (Rand01() * 2.0f - 1.0f) * spread;
                fireDir.Z += (Rand01() * 2.0f - 1.0f) * spread * 0.6f;
                const float fl = std::sqrt(fireDir.X * fireDir.X + fireDir.Y * fireDir.Y + fireDir.Z * fireDir.Z);
                if (fl > 1e-4f) { fireDir.X /= fl; fireDir.Y /= fl; fireDir.Z /= fl; }

                bool simFx = false;
                if (FireWeaponBallistic(seats.coaxMg, cmuz.origin, fireDir, br.wantStartFx, simFx)) {
                    stats.coaxShots++;
                    u.noShotSec = 0.0f;
                    u.sinceLastShotSec = 0.0f;
                    u.heHoldUntil = std::max(u.heHoldUntil, now + 2.5f);
                    if (u.inOverwatchHalt) u.lastOverwatchShotAt = now;
                    if (u.targetIsAntiTank) stats.atPrioShots++;
                    if (simFx) stats.cannonFireFx++;
                }
            }
        }
    }

    if (res.fired) {
        u.noShotSec        = 0.0f;
        u.sinceLastShotSec = 0.0f;
        u.laneBlockedCount = 0;
        u.hullLockedUntil  = std::max(u.hullLockedUntil, now + kHullLockDurationSec);
        stats.totalShots++;
        if (res.firedStationary) stats.stillShots++;
        if (res.simFxPlayed)     stats.cannonFireFx++;

        if (res.firedAp) {
            stats.nativeApShots++;
            if (u.targetIsSoftVehicle) stats.softVehShots++;
            stats.apAimSamples++;
            stats.apAimErrSumDeg += static_cast<double>(res.apFireErrDeg);
            stats.lastApAimErrDeg = res.apFireErrDeg;

            uint32_t th = 0, tt = 0;
            ReadTankHealth(u.targetActor, th, tt);
            u.pendingShotActive       = true;
            u.pendingShotIsAp         = true;
            u.pendingShotIntentMiss   = cfg.tankBattleMode && (u.tbAimPlan.zone == TankApAimZone::IntentMiss);
            u.pendingShotAt           = now;
            u.pendingShotTof          = res.tof;
            u.pendingShotTarget       = u.targetActor;
            u.pendingShotTargetHp     = tt;
            u.pendingShotImpactPos    = res.predictedPos;
            u.pendingShotHitConfirmed = false;
            // Re-roll Tank Battle aim zone (Miss / Turret / Tracks / Hull) fresh for the next shell!
            if (cfg.tankBattleMode) {
                u.tbAimPlan      = RollTankBattleApAimPlan(true, cfg.tankBattleDifficulty, Rand01(), Rand01(), Rand01());
                u.tbAimPlanReady = true;
                u.tbAimPlanMode  = true;
                u.tbAimPlanDiff  = cfg.tankBattleDifficulty;
                u.nextApScanAt   = now;
            }
        } else if (res.firedAtArmor) {
            // Req 6: chambered non-AP shell (e.g. HE) fired directly at enemy armor before loading AP next.
            stats.nativeHeShots++;
            u.recentHeBlasts[u.recentHeHead] = { res.predictedPos, now };
            u.recentHeHead = (u.recentHeHead + 1) & 3;
        } else {
            stats.nativeHeShots++;
            if (u.targetIsSoftVehicle) {
                stats.softVehShots++;
                if (auto logFn = PlatformGetLogFn()) {
                    logFn("HLLTank HE-SoftVeh fire: team=%u kind=%u dist=%.0fm pos=(%.0f,%.0f,%.0f) softVehShots=%lld",
                          u.team, static_cast<unsigned>(u.targetSoftKind), res.fireTargetDist3D * 0.01f,
                          u.targetPos.X, u.targetPos.Y, u.targetPos.Z,
                          static_cast<long long>(stats.softVehShots));
                }
            }
            if (tgt.isOutpostTarget) {
                stats.opShots++;
                if (auto logFn = PlatformGetLogFn()) {
                    logFn("HLLTank HE-OP fire: team=%u dist=%.0fm op=(%.0f,%.0f,%.0f) opShots=%lld",
                          u.team, res.fireTargetDist3D * 0.01f, u.heSoldierPos.X, u.heSoldierPos.Y, u.heSoldierPos.Z,
                          static_cast<long long>(stats.opShots));
                }
            }
            if (tgt.isSuppressHe) {
                stats.coverHeShots++;
            }
            if (tgt.isCoverSplash) {
                stats.wallHeShots++;
            }
            if (u.targetIsAntiTank) stats.atPrioShots++;
            u.heHoldUntil = now + (res.firedSpg ? 4.5f : 3.5f);
            if (u.inOverwatchHalt) {
                u.lastOverwatchShotAt = now;
            }
            u.clusterLockUntil = 0.0f;
            u.recentHeBlasts[u.recentHeHead] = { res.detPos, now };
            u.recentHeHead = (u.recentHeHead + 1) & 3;
            if (tgt.isSuppressHe || tgt.isOutpostTarget) {
                if (tgt.isSuppressHe) {
                    u.hasSuppressPt      = false;
                    u.nextSuppressPickAt = now;
                }
            } else {
                uint32_t vehH = 0, vehT = 0;
                if (u.targetIsSoftVehicle && u.targetActor) ReadTankHealth(u.targetActor, vehH, vehT);
                float infHp = 100.0f;
                if (!u.targetIsSoftVehicle && u.targetActor) IsPawnAliveDamageable(u.targetActor, &infHp);
                u.pendingShotActive       = true;
                u.pendingShotIsAp         = false;
                u.pendingShotAt           = now;
                u.pendingShotTof          = res.tof;
                u.pendingShotTarget       = u.targetActor;
                u.pendingShotTargetHp     = vehT;
                u.pendingShotTargetInfHp  = infHp;
                u.pendingShotImpactPos    = res.detPos;
                u.pendingShotHitConfirmed = false;
            }
        }
    }
}

void StopUnitMgFx(TankUnit& u) {
    if (u.coaxBurst.fxPlaying && IsValidUObject(u.lastCoaxWeapPtr)) {
        StopWeaponFireFX(u.lastCoaxWeapPtr);
    }
    if (u.hullMgBurst.fxPlaying && IsValidUObject(u.lastHullMgWeapPtr)) {
        StopWeaponFireFX(u.lastHullMgWeapPtr);
    }
    u.coaxBurst   = MgBurstState{};
    u.hullMgBurst = MgBurstState{};
}

void NotifyUnitInfantryDamaged(void* tankActor, TankUnit& u, uint8_t victimTeam,
                               const FVector& victimPos, bool killed, float now) {
    if (u.team == victimTeam || (u.team != 1 && u.team != 2)) return;
    const float maxAge = u.isSpg ? 14.0f : 3.5f;
    const float maxRad = u.isSpg ? 2200.0f : 1250.0f;
    bool matchedBlast = false;
    if (u.pendingShotActive && !u.pendingShotIsAp && (now - u.pendingShotAt) <= maxAge &&
        Dist2D(victimPos, u.pendingShotImpactPos) <= maxRad) {
        u.pendingShotHitConfirmed = true;
        matchedBlast = true;
    } else {
        for (const auto& hb : u.recentHeBlasts) {
            if ((now - hb.at) >= 0.05f && (now - hb.at) <= maxAge &&
                Dist2D(victimPos, hb.pos) <= maxRad) {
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
    g_auxDrive.clear();
}

} // namespace HLLTank
