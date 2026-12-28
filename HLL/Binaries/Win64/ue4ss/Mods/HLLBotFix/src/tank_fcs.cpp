// =============================================================================
// HLLTank Fire Control System (FCS) Implementation
// =============================================================================

#include "tank_fcs.h"

#include <algorithm>
#include <cmath>

namespace HLLTank {

// ---------------------------------------------------------------------------
// 2-Iteration Double-Precision Ballistic Intercept (30m..800m, 0.03 deg)
// ---------------------------------------------------------------------------
BallisticSolution SolveBallisticIntercept(const FVector& aimOrigin, const FVector& targetAimPos,
                                          const FVector& targetVel, float speedCm, float gravScale) {
    BallisticSolution sol{};
    const double v  = std::max(3000.0, static_cast<double>(speedCm));
    const double v2 = v * v;
    const double v4 = v2 * v2;
    const double g  = 980.0 * std::max(0.0, static_cast<double>(gravScale));

    double  tof      = static_cast<double>(Dist3D(aimOrigin, targetAimPos)) / v;
    FVector predPos  = targetAimPos;
    double  yawRad   = 0.0;
    double  pitchRad = 0.0;
    float   leadLen  = 0.0f;
    bool    exactOk  = false;

    for (int iter = 0; iter < 2; ++iter) {
        float ldx = targetVel.X * static_cast<float>(tof);
        float ldy = targetVel.Y * static_cast<float>(tof);
        float ldz = targetVel.Z * static_cast<float>(tof);
        leadLen = std::sqrt(ldx * ldx + ldy * ldy + ldz * ldz);
        if (leadLen > 1200.0f) {
            const float s = 1200.0f / leadLen;
            ldx *= s; ldy *= s; ldz *= s;
            leadLen = 1200.0f;
        }
        predPos = { targetAimPos.X + ldx, targetAimPos.Y + ldy, targetAimPos.Z + ldz };

        const double dx    = static_cast<double>(predPos.X - aimOrigin.X);
        const double dy    = static_cast<double>(predPos.Y - aimOrigin.Y);
        const double dz    = static_cast<double>(predPos.Z - aimOrigin.Z);
        const double horiz = std::hypot(dx, dy);
        yawRad = std::atan2(dy, dx);

        if (horiz >= 10.0) {
            const double term = g * horiz * horiz + 2.0 * dz * v2;
            const double disc = v4 - g * term;
            if (disc > 0.0) {
                const double sq = std::sqrt(disc);
                const double tanTheta = term / (horiz * (v2 + sq));
                pitchRad = std::atan(tanTheta);
                const double cosT = std::cos(pitchRad);
                tof = (cosT > 1e-4) ? (horiz / (v * cosT)) : (horiz / v);
                exactOk = true;
            } else {
                const double approxTof = horiz / v;
                const double dropCm = 0.5 * g * approxTof * approxTof;
                pitchRad = std::atan2(dz + dropCm, horiz);
                tof = approxTof;
                exactOk = false;
            }
        } else {
            pitchRad = (dz >= 0.0) ? (0.45 * static_cast<double>(kPi)) : (-0.45 * static_cast<double>(kPi));
            tof = std::fabs(dz) / v;
            exactOk = false;
        }
    }

    const float cp = static_cast<float>(std::cos(pitchRad));
    sol.aimDir = {
        static_cast<float>(std::cos(yawRad)) * cp,
        static_cast<float>(std::sin(yawRad)) * cp,
        static_cast<float>(std::sin(pitchRad))
    };
    sol.predictedPos  = predPos;
    sol.worldYawDeg   = static_cast<float>(yawRad) * kRadDeg;
    sol.worldPitchDeg = static_cast<float>(pitchRad) * kRadDeg;
    sol.tof           = static_cast<float>(tof);
    sol.leadCm        = leadLen;
    sol.exact         = exactOk;
    return sol;
}

FVector ComputeTankAimPoint(const void* tank, const FVector& fallbackPos, float zOffCm) {
    FVector center{};
    float boundsTopZ = fallbackPos.Z + 145.0f;
    GetTankHullCenter(tank, fallbackPos, center, &boundsTopZ);
    float aimZ = center.Z + zOffCm;
    if (boundsTopZ > center.Z + 65.0f) {
        const float topMargin = (zOffCm >= 30.0f) ? 18.0f : 50.0f;
        aimZ = std::min(aimZ, boundsTopZ - topMargin);
    }
    return { center.X, center.Y, aimZ };
}

bool ParabolicArcClear(void* world, void* tank, void* targetActor,
                       const FVector& fireOrigin, const FVector& fireDir,
                       float speedCm, float gravScale, float tof,
                       const FVector& targetPt, bool requireGroundImpact,
                       float maxImpactErrCm,
                       FVector* outImpactPos, float* outImpactDist) {
    const float v = std::max(3000.0f, speedCm);
    const float g = 980.0f * std::max(0.0f, gravScale);
    const float targetDist   = Dist3D(fireOrigin, targetPt);
    const float safeTof      = (tof > 0.005f) ? tof : (targetDist / v);
    const float minClearDist = std::max(150.0f, targetDist - 550.0f);

    auto sampleP = [&](float t) -> FVector {
        return {
            fireOrigin.X + fireDir.X * (v * t),
            fireOrigin.Y + fireDir.Y * (v * t),
            fireOrigin.Z + fireDir.Z * (v * t) - 0.5f * g * t * t
        };
    };

    static constexpr float kFrac[4] = { 0.25f, 0.50f, 0.75f, 1.00f };
    FVector segStart = fireOrigin;
    bool hitNearTarget = false;
    FVector impactPt   = targetPt;
    float   impactDist = targetDist;

    for (int i = 0; i < 4; ++i) {
        const FVector segEnd = sampleP(safeTof * kFrac[i]);
        FHitResult_UE425 hit{};
        if (LineTraceSimple(world, segStart, segEnd, tank, targetActor, &hit) && (hit.Flags & 1u) != 0) {
            const float dHit = Dist3D(fireOrigin, hit.ImpactPoint);
            if (dHit < minClearDist) {
                if (outImpactPos)  *outImpactPos  = hit.ImpactPoint;
                if (outImpactDist) *outImpactDist = dHit;
                return false;
            }
            hitNearTarget = true;
            impactPt      = hit.ImpactPoint;
            impactDist    = dHit;
            break;
        }
        segStart = segEnd;
    }

    if (requireGroundImpact) {
        if (!hitNearTarget) {
            const FVector extStart = sampleP(safeTof);
            const FVector extEnd   = sampleP(safeTof * 1.12f);
            FHitResult_UE425 hit{};
            if (!LineTraceSimple(world, extStart, extEnd, tank, targetActor, &hit) || (hit.Flags & 1u) == 0) {
                return false; // Empty sky — never allow sky-shooting
            }
            impactPt   = hit.ImpactPoint;
            impactDist = Dist3D(fireOrigin, impactPt);
        }
        if (Dist2D(impactPt, targetPt) > maxImpactErrCm || std::fabs(impactPt.Z - targetPt.Z) > 650.0f) {
            return false;
        }
    }

    if (outImpactPos)  *outImpactPos  = impactPt;
    if (outImpactDist) *outImpactDist = impactDist;
    return true;
}

bool TraceParabolicHeDetonation(void* world, void* tank, void* ignoreActor,
                                const FVector& fireOrigin, const FVector& fireDir,
                                float speedCm, float gravScale, float tof, float extraDistCm,
                                FHitResult_UE425& outHit, float& outHitDist) {
    const float v = std::max(3000.0f, speedCm);
    const float g = 980.0f * std::max(0.0f, gravScale);
    const float safeTof = std::max(0.01f, tof);
    const float extTof  = safeTof + extraDistCm / v;

    auto sampleP = [&](float t) -> FVector {
        return {
            fireOrigin.X + fireDir.X * (v * t),
            fireOrigin.Y + fireDir.Y * (v * t),
            fireOrigin.Z + fireDir.Z * (v * t) - 0.5f * g * t * t
        };
    };

    const float tKnots[5] = { safeTof * 0.25f, safeTof * 0.50f, safeTof * 0.75f, safeTof, extTof };
    FVector segStart = fireOrigin;
    for (int i = 0; i < 5; ++i) {
        const FVector segEnd = sampleP(tKnots[i]);
        FHitResult_UE425 h{};
        if (LineTraceSimple(world, segStart, segEnd, tank, ignoreActor, &h) && (h.Flags & 1u) != 0) {
            outHit     = h;
            outHitDist = Dist3D(fireOrigin, h.ImpactPoint);
            return true;
        }
        segStart = segEnd;
    }
    return false;
}

bool HasHullBarrelClearance(void* world, void* tank, float cx, float cy, float groundZ, float radCm) {
    static constexpr float kInvSqrt2 = 0.70710678f;
    static constexpr float kDirs8[8][2] = {
        { 1.0f, 0.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, -1.0f },
        { kInvSqrt2, kInvSqrt2 }, { -kInvSqrt2, kInvSqrt2 },
        { kInvSqrt2, -kInvSqrt2 }, { -kInvSqrt2, -kInvSqrt2 }
    };
    const float clrZHi = groundZ + 160.0f;
    const float clrZLo = groundZ + 95.0f;
    for (int d = 0; d < 8; ++d) {
        const float ex = cx + kDirs8[d][0] * radCm;
        const float ey = cy + kDirs8[d][1] * radCm;
        if (LineTraceSimple(world, { cx, cy, clrZHi }, { ex, ey, clrZHi }, tank, nullptr)) {
            return false;
        }
        FHitResult_UE425 lh{};
        if (LineTraceSimple(world, { cx, cy, clrZLo }, { ex, ey, clrZLo }, tank, nullptr, &lh) &&
            (lh.Flags & 1u) != 0 && lh.ImpactNormal.Z < 0.65f) {
            return false;
        }
    }
    return true;
}

bool IsDirWithinPitchLimits(const FQuat& hullQuat, const FVector& worldDir, float pitchMin, float pitchMax) {
    const FVector ldir   = QuatUnrotate(hullQuat, worldDir);
    const float   lHoriz = std::max(1e-4f, std::hypot(ldir.X, ldir.Y));
    const float   lPitch = std::atan2(ldir.Z, lHoriz) * kRadDeg;
    return lPitch >= (pitchMin + 0.35f) && lPitch <= (pitchMax - 0.35f);
}

bool IsFriendlyClearForHe(const FVector& tankPos, const FVector& impactPt,
                          const std::vector<FVector>& friendlies, float safeRad, float safeCorr) {
    const float sdx  = impactPt.X - tankPos.X;
    const float sdy  = impactPt.Y - tankPos.Y;
    const float slen = std::max(10.0f, std::hypot(sdx, sdy));
    const float fx   = sdx / slen;
    const float fy   = sdy / slen;
    for (const auto& fp : friendlies) {
        if (Dist2D(fp, impactPt) < safeRad) return false;
        const float fdx = fp.X - tankPos.X;
        const float fdy = fp.Y - tankPos.Y;
        const float along = fdx * fx + fdy * fy;
        if (along > 350.0f && along < slen) {
            const float perp = std::fabs(fdx * (-fy) + fdy * fx);
            if (perp < safeCorr) return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Main Gunner FCS Step
// ---------------------------------------------------------------------------
FcsFireResult StepFireControl(void* world, void* gameState, void* tank,
                              const TankSeatInfo& seats, const TankShellProfile& shells,
                              const FVector& pos, const FQuat& quat, uint8_t team,
                              const char* stateTag, float fwdSpd, float filtYawRate,
                              bool isEvading, float difficulty,
                              const FcsTargetInput& tgt, FcsState& fcs,
                              float now, float dt) {
    FcsFireResult res{};
    if (!IsValidUObject(seats.turretComp)) return res;

    auto logFn = PlatformGetLogFn();

    // Query live muzzle transform
    TankMuzzleState muz{};
    const bool hasMuzzleXform = QueryMuzzleState(seats.mainCannon, pos, muz);
    if (hasMuzzleXform) {
        fcs.lastMuzzlePos = muz.origin;
        fcs.hasMuzzlePos  = true;
    }
    const FVector aimOrigin = muz.origin;

    const bool hasActiveTarget = tgt.hasTarget && !(tgt.tankIgnoreArmor && tgt.isArmor);

    // Reset trim/stability on target switch
    void* activeKey = hasActiveTarget ? (tgt.targetActor ? tgt.targetActor : reinterpret_cast<void*>(1)) : nullptr;
    if (activeKey != fcs.prevAimTarget) {
        fcs.prevAimTarget   = activeKey;
        fcs.turretStableSec = 0.0f;
        fcs.heStableSec     = 0.0f;
        fcs.plimSec         = 0.0f;
        fcs.trimYawDeg      = 0.0f;
        fcs.trimPitchDeg    = 0.0f;
    }

    float pitchMin = -8.0f, pitchMax = 20.0f;
    ReadTankPitchLimits(tank, pitchMin, pitchMax);

    const bool  useAp           = hasActiveTarget && tgt.isArmor;
    const bool  suppressObjHe   = hasActiveTarget && tgt.isSuppressHe;
    const float activeSpeedCm   = useAp ? shells.apSpeedCm   : shells.heSpeedCm;
    const float activeGravScale = useAp ? shells.apGravScale : shells.heGravScale;

    // 1. Solve 2-iter ballistic intercept & hull-local desired angles (roll/slope clean!)
    float wantLocalYawDeg         = 0.0f;
    float wantLocalPitchSignedDeg = 1.5f;
    FVector desiredAimDir         = muz.dir;
    BallisticSolution activeSol{};
    float targetDist3D      = 20000.0f;
    float apErrLim          = 0.60f;
    float barrelAimErrDeg   = 180.0f;
    bool  localPitchClamped = false;

    if (hasActiveTarget) {
        FVector aimedPos = tgt.aimPos;
        if (!suppressObjHe) aimedPos.Z += tgt.bracketZCm;
        activeSol = SolveBallisticIntercept(aimOrigin, aimedPos, useAp ? tgt.targetVel : FVector{},
                                            activeSpeedCm, activeGravScale);

        FVector localDir = QuatUnrotate(quat, activeSol.aimDir);
        float localHoriz = std::max(1e-4f, std::hypot(localDir.X, localDir.Y));
        float rawLocalYawDeg   = std::atan2(localDir.Y, localDir.X) * kRadDeg;
        float rawLocalPitchDeg = std::atan2(localDir.Z, localHoriz) * kRadDeg;
        float clampedPitch     = ClampF(rawLocalPitchDeg, pitchMin, pitchMax);

        // Do not let cm-bracketing push an otherwise reachable shot into false PLIM
        if (std::fabs(clampedPitch - rawLocalPitchDeg) > 0.05f && !suppressObjHe && std::fabs(tgt.bracketZCm) > 1.0f) {
            activeSol        = SolveBallisticIntercept(aimOrigin, tgt.aimPos, useAp ? tgt.targetVel : FVector{},
                                                       activeSpeedCm, activeGravScale);
            localDir         = QuatUnrotate(quat, activeSol.aimDir);
            localHoriz       = std::max(1e-4f, std::hypot(localDir.X, localDir.Y));
            rawLocalYawDeg   = std::atan2(localDir.Y, localDir.X) * kRadDeg;
            rawLocalPitchDeg = std::atan2(localDir.Z, localHoriz) * kRadDeg;
            clampedPitch     = ClampF(rawLocalPitchDeg, pitchMin, pitchMax);
        }

        desiredAimDir           = activeSol.aimDir;
        targetDist3D            = Dist3D(aimOrigin, activeSol.predictedPos);
        apErrLim                = ClampF(0.60f * (22000.0f / std::max(22000.0f, targetDist3D)), 0.35f, 0.60f);
        localPitchClamped       = (std::fabs(clampedPitch - rawLocalPitchDeg) > 0.05f);
        wantLocalYawDeg         = Mod360(rawLocalYawDeg);
        wantLocalPitchSignedDeg = clampedPitch;

        if (!suppressObjHe) {
            fcs.lastTargetWorldYaw = activeSol.worldYawDeg;
            fcs.holdTurretUntil    = now + 7.0f;
        }

        if (hasMuzzleXform) {
            const float dot = ClampF(
                muz.dir.X * desiredAimDir.X +
                muz.dir.Y * desiredAimDir.Y +
                muz.dir.Z * desiredAimDir.Z, -1.0f, 1.0f);
            barrelAimErrDeg = std::acos(dot) * kRadDeg;
        }
    } else {
        // Idle sector scan (hold last threat bearing briefly, then gentle sweep around watchPos/enemy approach axis)
        float scanWorldYaw = QuatYawDeg(quat);
        float idlePitchDeg = 1.5f;
        if (now < fcs.holdTurretUntil) {
            scanWorldYaw = WrapDeg(fcs.lastTargetWorldYaw + std::sin(now * 0.35f) * 6.0f);
            idlePitchDeg = 1.0f;
        } else {
            const float dx = tgt.fallbackLookPos.X - pos.X;
            const float dy = tgt.fallbackLookPos.Y - pos.Y;
            const float baseWorldYaw = (dx * dx + dy * dy > 250000.0f)
                ? (std::atan2(dy, dx) * kRadDeg)
                : QuatYawDeg(quat);
            scanWorldYaw = WrapDeg(baseWorldYaw + std::sin(now * 0.35f + static_cast<float>(team) * 1.1f) * 22.0f);
            idlePitchDeg = 1.5f + std::sin(now * 0.25f + static_cast<float>(team) * 0.7f) * 1.5f; // 0..+3 deg
        }
        const float wrad = scanWorldYaw * kDegRad;
        const float prad = idlePitchDeg * kDegRad;
        const float cp   = std::cos(prad);
        const FVector wdir{ std::cos(wrad) * cp, std::sin(wrad) * cp, std::sin(prad) };
        const FVector ldir = QuatUnrotate(quat, wdir);
        wantLocalYawDeg         = Mod360(std::atan2(ldir.Y, ldir.X) * kRadDeg);
        wantLocalPitchSignedDeg = ClampF(std::atan2(ldir.Z, std::max(1e-4f, std::hypot(ldir.X, ldir.Y))) * kRadDeg, pitchMin, pitchMax);
        fcs.turretStableSec = 0.0f;
        fcs.heStableSec     = 0.0f;
        fcs.plimSec         = 0.0f;
        fcs.trimYawDeg      = 0.0f;
        fcs.trimPitchDeg    = 0.0f;
    }
    fcs.wantTurretYaw = wantLocalYawDeg;

    // 2. Read current local turret orientation + closed-loop hull-local trim & stability
    float curLocalYaw = 0.0f, curLocalPitch = 0.0f;
    ReadTurretLocalAngles(seats.turretComp, curLocalYaw, curLocalPitch);

    const float preCmdLocYaw       = Mod360(wantLocalYawDeg + fcs.trimYawDeg);
    const float preCmdLocPitSigned = ClampF(wantLocalPitchSignedDeg + fcs.trimPitchDeg, pitchMin, pitchMax);
    const float preYawGap          = std::fabs(WrapDeg(preCmdLocYaw - curLocalYaw));
    const float prePitchGap        = std::fabs(WrapDeg(preCmdLocPitSigned - WrapDeg(curLocalPitch)));

    if (hasMuzzleXform && hasActiveTarget) {
        const float muzWorldYaw   = std::atan2(muz.dir.Y, muz.dir.X) * kRadDeg;
        const float muzWorldPitch = std::asin(ClampF(muz.dir.Z, -1.0f, 1.0f)) * kRadDeg;
        const float bYawRate      = fcs.hasPrevMuzzleDir ? std::fabs(WrapDeg(muzWorldYaw - fcs.prevMuzzleYaw)) / std::max(dt, 0.001f) : 99.0f;
        const float bPitchRate    = fcs.hasPrevMuzzleDir ? std::fabs(muzWorldPitch - fcs.prevMuzzlePitch) / std::max(dt, 0.001f) : 99.0f;
        fcs.prevMuzzleYaw    = muzWorldYaw;
        fcs.prevMuzzlePitch  = muzWorldPitch;
        fcs.hasPrevMuzzleDir = true;

        const bool chassisSteady = (std::fabs(fwdSpd) < 45.0f) && (std::fabs(filtYawRate) <= 4.0f);
        if (fcs.unjamStage == 0 && chassisSteady && barrelAimErrDeg <= apErrLim && bYawRate <= 8.0f && bPitchRate <= 4.0f) {
            fcs.turretStableSec += dt;
        } else if (fcs.unjamStage == 0 && chassisSteady && barrelAimErrDeg <= (apErrLim + 0.25f) && bYawRate <= 12.0f && bPitchRate <= 6.0f) {
            // Brief suspension jitter slightly over apErrLim: decay smoothly instead of hard-zeroing
            fcs.turretStableSec = std::max(0.0f, fcs.turretStableSec - dt * 2.0f);
        } else {
            fcs.turretStableSec = 0.0f;
        }
        const float heErrLim = suppressObjHe ? 1.0f : 0.65f;
        if (fcs.unjamStage == 0 && chassisSteady && barrelAimErrDeg <= heErrLim && bYawRate <= 8.0f && bPitchRate <= 4.0f) {
            fcs.heStableSec += dt;
        } else if (fcs.unjamStage != 0 || !chassisSteady || barrelAimErrDeg > (heErrLim + 0.25f) || bYawRate > 12.0f || bPitchRate > 6.0f) {
            fcs.heStableSec = 0.0f;
        }

        // Residual bone offset trim strictly in hull-local frame
        if (fcs.unjamStage == 0 && chassisSteady && preYawGap < 0.25f && prePitchGap < 0.25f &&
            bYawRate < 2.0f && bPitchRate < 2.0f &&
            barrelAimErrDeg > 0.06f && barrelAimErrDeg < 2.5f) {
            const FVector muzLocalDir   = QuatUnrotate(quat, muz.dir);
            const float   muzLocalHoriz = std::max(1e-4f, std::hypot(muzLocalDir.X, muzLocalDir.Y));
            const float   muzLocalYaw   = std::atan2(muzLocalDir.Y, muzLocalDir.X) * kRadDeg;
            const float   muzLocalPitch = std::atan2(muzLocalDir.Z, muzLocalHoriz) * kRadDeg;
            const float   locYawErr     = WrapDeg(wantLocalYawDeg - muzLocalYaw);
            const float   locPitchErr   = wantLocalPitchSignedDeg - muzLocalPitch;
            const float   gain          = ClampF(dt * 2.5f, 0.0f, 0.25f);
            fcs.trimYawDeg = ClampF(fcs.trimYawDeg + locYawErr * gain, -1.5f, 1.5f);
            if (!localPitchClamped) {
                fcs.trimPitchDeg = ClampF(fcs.trimPitchDeg + locPitchErr * gain, -1.5f, 1.5f);
            }
        } else if (fcs.unjamStage != 0 || !chassisSteady || preYawGap > 3.5f || prePitchGap > 3.5f) {
            fcs.trimYawDeg   = 0.0f;
            fcs.trimPitchDeg = 0.0f;
        }
    } else {
        fcs.turretStableSec  = 0.0f;
        fcs.heStableSec      = 0.0f;
        fcs.hasPrevMuzzleDir = false;
    }
    fcs.dbgBarrelErrDeg = barrelAimErrDeg;

    // 3. Optimized 3-Stage Turret Unjamming:
    //    ZERO PhysX CanApplyTurretRot sweeps during smooth slewing or stationary hold!
    //    ONLY probes when (trueYawGap > 3.0 || truePitchGap > 2.0) && (turretNotMoving || unjamStage > 0).
    auto probeCanApply = [&](float tgtYawDeg, float tgtPitchSigned) -> uint8_t {
        const float stepY = ClampF(WrapDeg(tgtYawDeg - curLocalYaw), -1.0f, 1.0f);
        const float stepP = ClampF(tgtPitchSigned - WrapDeg(curLocalPitch), -0.5f, 0.5f);
        const float pYaw  = Mod360(curLocalYaw + stepY);
        const float pPit  = (curLocalPitch > 180.0f)
            ? Mod360(WrapDeg(curLocalPitch) + stepP)
            : ClampF(curLocalPitch + stepP, pitchMin, pitchMax);
        return CanApplyTurretRot(seats.turretComp, pPit, pYaw);
    };

    const float trueCmdLocalYaw       = Mod360(wantLocalYawDeg + fcs.trimYawDeg);
    const float trueCmdLocalPitSigned = ClampF(wantLocalPitchSignedDeg + fcs.trimPitchDeg, pitchMin, pitchMax);
    const float trueYawGap            = std::fabs(WrapDeg(trueCmdLocalYaw - curLocalYaw));
    const float truePitchGap          = std::fabs(WrapDeg(trueCmdLocalPitSigned - WrapDeg(curLocalPitch)));
    const float yawMoved              = fcs.hasJamPrev ? std::fabs(WrapDeg(curLocalYaw - fcs.jamPrevYaw)) : 1.0f;
    const float pitchMoved            = fcs.hasJamPrev ? std::fabs(WrapDeg(curLocalPitch - fcs.jamPrevPitch)) : 1.0f;
    fcs.jamPrevYaw   = curLocalYaw;
    fcs.jamPrevPitch = curLocalPitch;
    fcs.hasJamPrev   = true;

    const bool atPitchLimit     = localPitchClamped ||
                                  (WrapDeg(curLocalPitch) <= (pitchMin + 0.35f) && trueCmdLocalPitSigned <= (pitchMin + 0.35f));
    const bool pitchLimitedOnly = atPitchLimit && (trueYawGap <= 4.5f);
    const bool turretNotMoving  = (yawMoved < 0.08f && pitchMoved < 0.08f) &&
                                  (yawMoved / std::max(dt, 0.001f) < 2.0f) &&
                                  (pitchMoved / std::max(dt, 0.001f) < 1.5f);
    const bool needJamProbe     = !pitchLimitedOnly && (trueYawGap > 3.0f || truePitchGap > 2.0f) && (turretNotMoving || fcs.unjamStage > 0);
    const uint8_t canApplyTrue  = needJamProbe ? probeCanApply(trueCmdLocalYaw, trueCmdLocalPitSigned) : 1u;

    const float elevPitchDeg = ClampF(6.0f, pitchMin + 0.5f, pitchMax - 1.0f);
    float finalLocalYawDeg      = trueCmdLocalYaw;
    float finalLocalPitchSigned = trueCmdLocalPitSigned;

    if (now < fcs.jamElevHoldUntil) {
        finalLocalPitchSigned = std::max(finalLocalPitchSigned, elevPitchDeg);
        fcs.unjamStage   = 0;
        fcs.turretJamSec = 0.0f;
    } else {
        if (fcs.unjamStage == 0) {
            const bool needUnjamGap = !pitchLimitedOnly &&
                (hasActiveTarget ? (trueYawGap > 3.0f || truePitchGap > 2.0f) : (trueYawGap > 15.0f));
            if (now >= fcs.unjamCooldownUntil && needUnjamGap && (turretNotMoving || canApplyTrue == 0)) {
                fcs.turretJamSec += dt;
            } else {
                fcs.turretJamSec = std::max(0.0f, fcs.turretJamSec - dt * 2.0f);
                if (fcs.turretJamSec <= 0.01f) fcs.unjamCountedEpisode = false;
            }
            if (fcs.turretJamSec >= 0.35f) {
                fcs.unjamStage        = 1;
                fcs.unjamStageElapsed = 0.0f;
                if (!fcs.unjamCountedEpisode) {
                    fcs.unjamCountedEpisode = true;
                    res.unjamTriggered      = true;
                }
                if (logFn) {
                    logFn("HLLTank turret-unjam: team=%u st=%s stage=1(elevate) curYaw=%.1f wantYaw=%.1f curPit=%.1f wantPit=%.1f jamSec=%.2f",
                          team, stateTag, curLocalYaw, trueCmdLocalYaw, WrapDeg(curLocalPitch), trueCmdLocalPitSigned, fcs.turretJamSec);
                }
            }
        }

        if (fcs.unjamStage == 1) {
            finalLocalYawDeg      = trueCmdLocalYaw;
            finalLocalPitchSigned = elevPitchDeg;
            fcs.unjamStageElapsed += dt;
            if (trueYawGap <= 4.0f && fcs.unjamStageElapsed >= 0.25f) {
                fcs.unjamStage   = 0;
                fcs.turretJamSec = (truePitchGap > 2.0f && canApplyTrue == 0 && hasActiveTarget) ? 1.55f : 0.0f;
            } else {
                const uint8_t canApplyS1 = (turretNotMoving || fcs.unjamStageElapsed > 0.2f)
                    ? probeCanApply(finalLocalYawDeg, elevPitchDeg) : 1u;
                if (turretNotMoving || canApplyS1 == 0) fcs.turretJamSec += dt;
                if (fcs.turretJamSec >= 1.6f) {
                    if (trueYawGap <= 4.0f && hasActiveTarget && seats.hasDriverBot) {
                        fcs.unjamStage = 3;
                    } else {
                        fcs.unjamStage        = 2;
                        fcs.unjamStageElapsed = 0.0f;
                        const float shortArc  = WrapDeg(trueCmdLocalYaw - curLocalYaw);
                        const float sgn       = (shortArc >= 0.0f) ? 1.0f : -1.0f;
                        fcs.unjamOppYaw       = Mod360(curLocalYaw - sgn * 85.0f);
                        if (logFn) {
                            logFn("HLLTank turret-unjam: team=%u st=%s stage=2(opp-arc) curYaw=%.1f oppYaw=%.1f wantYaw=%.1f jamSec=%.2f",
                                  team, stateTag, curLocalYaw, fcs.unjamOppYaw, trueCmdLocalYaw, fcs.turretJamSec);
                        }
                    }
                } else if (fcs.unjamStageElapsed >= 10.0f) {
                    fcs.unjamStage   = 0;
                    fcs.turretJamSec = 0.0f;
                }
            }
        }

        if (fcs.unjamStage == 2) {
            finalLocalYawDeg      = fcs.unjamOppYaw;
            finalLocalPitchSigned = elevPitchDeg;
            fcs.unjamStageElapsed += dt;
            if (std::fabs(WrapDeg(fcs.unjamOppYaw - curLocalYaw)) <= 8.0f) {
                fcs.unjamStage        = 1;
                fcs.unjamStageElapsed = 0.0f;
                fcs.turretJamSec      = 0.40f;
            } else {
                const uint8_t canApplyS2 = (turretNotMoving || fcs.unjamStageElapsed > 0.2f)
                    ? probeCanApply(fcs.unjamOppYaw, elevPitchDeg) : 1u;
                if (turretNotMoving || canApplyS2 == 0) fcs.turretJamSec += dt;
                if (fcs.turretJamSec >= 2.8f || fcs.unjamStageElapsed >= 3.5f) {
                    fcs.unjamStage = 3;
                }
            }
        }

        if (fcs.unjamStage == 3) {
            finalLocalPitchSigned = elevPitchDeg;
            if (hasActiveTarget && seats.hasDriverBot && !isEvading && now >= fcs.nextTurretJamReposAt) {
                res.requestUnjamRepos    = true;
                fcs.nextTurretJamReposAt = now + 8.0f;
                fcs.jamElevHoldUntil     = now + 3.0f;
                if (!fcs.unjamCountedEpisode) {
                    fcs.unjamCountedEpisode = true;
                    res.unjamTriggered      = true;
                }
                if (logFn) {
                    logFn("HLLTank turret-unjam: team=%u st=%s stage=3(hull-repos) curYaw=%.1f wantYaw=%.1f curPit=%.1f wantPit=%.1f jamSec=%.2f",
                          team, stateTag, curLocalYaw, trueCmdLocalYaw, WrapDeg(curLocalPitch), trueCmdLocalPitSigned, fcs.turretJamSec);
                }
            }
            fcs.unjamStage         = 0;
            fcs.turretJamSec       = 0.0f;
            fcs.unjamCooldownUntil = now + (hasActiveTarget ? 6.0f : 12.0f);
        }
    }

    // 4. Send clamped hull-local + rotated world angles to UTurretControllerComponent2
    finalLocalPitchSigned = ClampF(finalLocalPitchSigned, pitchMin, pitchMax);
    const float cmdLocalYaw   = Mod360(finalLocalYawDeg);
    const float cmdLocalPitch = Mod360(finalLocalPitchSigned);

    const float flY  = cmdLocalYaw * kDegRad;
    const float flP  = finalLocalPitchSigned * kDegRad;
    const float flCp = std::cos(flP);
    const FVector cmdWorldDir   = QuatRotate(quat, { std::cos(flY) * flCp, std::sin(flY) * flCp, std::sin(flP) });
    const float   cmdWorldHoriz = std::max(1e-4f, std::hypot(cmdWorldDir.X, cmdWorldDir.Y));

    float yawRate = 18.0f, pitchRate = 10.0f;
    ReadTankTurretRates(tank, yawRate, pitchRate);
    FTurretUpdate24 upd{};
    upd.WorldYawDeg        = Mod360(std::atan2(cmdWorldDir.Y, cmdWorldDir.X) * kRadDeg);
    upd.WorldPitchDeg      = Mod360(std::atan2(cmdWorldDir.Z, cmdWorldHoriz) * kRadDeg);
    upd.LocalYawDeg        = cmdLocalYaw;
    upd.LocalPitchDeg      = cmdLocalPitch;
    upd.YawSpeedOverride   = yawRate;
    upd.PitchSpeedOverride = pitchRate;
    UpdateTurretRotation(seats.turretComp, upd);
    res.turretUpdated = true;

    ReadTurretLocalAngles(seats.turretComp, curLocalYaw, curLocalPitch);
    const float yawGapNow   = std::fabs(WrapDeg(cmdLocalYaw - curLocalYaw));
    const float pitchGapNow = std::fabs(WrapDeg(finalLocalPitchSigned - WrapDeg(curLocalPitch)));
    if ((yawGapNow > 0.10f || pitchGapNow > 0.10f) &&
        std::fabs(curLocalYaw - fcs.prevTurYawSample) < 0.01f &&
        std::fabs(curLocalPitch - fcs.prevTurPitchSample) < 0.01f) {
        fcs.turStallSec += dt;
        if (fcs.turStallSec >= 0.25f) {
            StepTurretInterp(seats.turretComp, dt);
            ReadTurretLocalAngles(seats.turretComp, curLocalYaw, curLocalPitch);
        }
    } else {
        fcs.turStallSec = 0.0f;
    }
    fcs.prevTurYawSample   = curLocalYaw;
    fcs.prevTurPitchSample = curLocalPitch;
    fcs.lastTurretYaw      = curLocalYaw;
    fcs.lastTurretPitch    = curLocalPitch;

    if (!seats.mainCannon) {
        fcs.dbgFireGate = "NOCAN";
        return res;
    }

    // 5. Native breech pre-load (idle/transit) & combat reload / ammo-type swap (AP vs HE)
    const TankWeaponState ws = ReadWeaponState(seats.mainCannon);

    if (!hasActiveTarget) {
        const uint8_t preloadAmmo = (tgt.tankIgnoreArmor || tgt.preferHeStandby) ? shells.heAmmoId : shells.apAmmoId;
        if (!ws.isLoaded && !ws.isLoading && !ws.isUnloading && now >= fcs.nextLoadAt) {
            LoadWeaponAmmo(seats.mainCannon, preloadAmmo);
            fcs.nextLoadAt  = now + 0.35f;
            fcs.dbgFireGate = "PLOD";
            return res;
        }
        const bool wantLiveHeSwap = tgt.tankIgnoreArmor && ws.isLoaded && (ws.curAmmo != shells.heAmmoId);
        const bool wantIdleApSwap = !tgt.tankIgnoreArmor && tgt.allowIdleApSwap && ws.isLoaded && (ws.curAmmo != shells.apAmmoId);
        if ((wantLiveHeSwap || wantIdleApSwap) && !ws.isLoading && !ws.isUnloading && now >= fcs.nextLoadAt) {
            UnloadWeaponAmmo(seats.mainCannon, ws.curAmmo);
            fcs.nextLoadAt  = now + 0.35f;
            fcs.dbgFireGate = "PUNL";
            return res;
        }
        fcs.dbgFireGate = "NOTGT";
        return res;
    }

    const uint8_t wantAmmo = useAp ? shells.apAmmoId : shells.heAmmoId;

    if (ws.isLoaded && ws.curAmmo != wantAmmo && !ws.isLoading && !ws.isUnloading && now >= fcs.nextLoadAt) {
        UnloadWeaponAmmo(seats.mainCannon, ws.curAmmo);
        fcs.nextLoadAt  = now + 0.35f;
        fcs.dbgFireGate = "UNLD";
        return res;
    }
    if (!ws.isLoaded && !ws.isLoading && !ws.isUnloading && now >= fcs.nextLoadAt) {
        LoadWeaponAmmo(seats.mainCannon, wantAmmo);
        fcs.nextLoadAt  = now + 0.35f;
        fcs.dbgFireGate = "LOAD";
        return res;
    }

    // 6. Fire Gates ("Stop to Fire, Move to Reposition")
    const float yawErr    = std::fabs(WrapDeg(wantLocalYawDeg - curLocalYaw));
    const float pitchErr  = std::fabs(WrapDeg(wantLocalPitchSignedDeg - WrapDeg(curLocalPitch)));
    const bool  isMoving  = std::fabs(fwdSpd) >= 45.0f;
    const bool  isTurning = std::fabs(filtYawRate) > 5.0f;

    if (fcs.unjamStage != 0) { fcs.dbgFireGate = "UJAM"; return res; }
    if (isEvading)           { fcs.dbgFireGate = "EVD";  return res; }
    if ((isMoving || isTurning) && seats.hasDriverBot) { fcs.dbgFireGate = "MOV"; return res; }
    if (!ws.isLoaded || ws.curAmmo != wantAmmo) { fcs.dbgFireGate = ws.isLoading ? "LDING" : "UNLD"; return res; }
    if (now < fcs.nextFireAt) { fcs.dbgFireGate = "CD"; return res; }

    if (useAp) {
        if (!hasMuzzleXform) { fcs.dbgFireGate = "NOMUZ"; return res; }
        if (barrelAimErrDeg > apErrLim) {
            if (localPitchClamped) {
                fcs.plimSec += dt;
                if (fcs.plimSec >= 1.2f) {
                    res.requestPlimSkip = true;
                    fcs.plimSec = 0.0f;
                }
                fcs.dbgFireGate = "PLIM";
            } else {
                fcs.plimSec     = 0.0f;
                fcs.dbgFireGate = "AERR";
            }
            return res;
        }
        fcs.plimSec = 0.0f;
        if (fcs.turretStableSec < 0.12f) { fcs.dbgFireGate = "STAB"; return res; }
    } else {
        const float heGateDeg = suppressObjHe ? 1.0f : 0.65f;
        if (hasMuzzleXform) {
            if (barrelAimErrDeg > heGateDeg) {
                if (localPitchClamped) {
                    fcs.plimSec += dt;
                    if (fcs.plimSec >= 1.2f) {
                        res.requestPlimSkip = true;
                        fcs.plimSec = 0.0f;
                    }
                    fcs.dbgFireGate = "PLIM";
                } else {
                    fcs.plimSec     = 0.0f;
                    fcs.dbgFireGate = "HERR";
                }
                return res;
            }
            fcs.plimSec = 0.0f;
            if (fcs.heStableSec < 0.15f) { fcs.dbgFireGate = "HSTB"; return res; }
        } else if (yawErr > 1.5f || pitchErr > 1.5f) {
            fcs.dbgFireGate = "HERR";
            return res;
        }
    }

    // Friendly blast & corridor check (only runs right before an HE round is actually ready to fire!)
    if (!useAp) {
        static std::vector<FVector> s_friendlies;
        CollectFriendlyInfantryPositions(gameState, team, s_friendlies);
        const float safeRad  = suppressObjHe ? 1400.0f : 900.0f;
        const float safeCorr = suppressObjHe ? 350.0f  : 300.0f;
        if (!IsFriendlyClearForHe(pos, tgt.aimPos, s_friendlies, safeRad, safeCorr)) {
            res.requestFskpSkip = true;
            fcs.nextFireAt      = now + 0.35f;
            fcs.dbgFireGate     = "FSKP";
            return res;
        }
    }

    if (!CanWeaponFire(seats.mainCannon)) { fcs.dbgFireGate = "CAN0"; return res; }

    // Re-sample exact fire-instant muzzle transform
    TankMuzzleState fireMuz{};
    if (!QueryMuzzleState(seats.mainCannon, pos, fireMuz)) { fcs.dbgFireGate = "NOMUZ"; return res; }
    const FVector fireOrigin = fireMuz.origin;
    FVector fireDir = fireMuz.dir;
    float fireTargetDist3D = Dist3D(fireOrigin, useAp ? activeSol.predictedPos : tgt.aimPos);

    // Distance-tightened spread: 0.0003 rad beyond 250m for laser-accurate 300..800m AP
    float spreadRad = 0.0015f;
    if (useAp) {
        spreadRad = (fireTargetDist3D > 25000.0f) ? 0.0003f : 0.0008f;
    } else if (suppressObjHe) {
        spreadRad = 0.010f;
    }
    spreadRad /= std::max(0.4f, difficulty);
    if (isMoving) spreadRad *= 2.0f;
    fireDir.X += (Rand01() * 2.0f - 1.0f) * spreadRad;
    fireDir.Y += (Rand01() * 2.0f - 1.0f) * spreadRad;
    fireDir.Z += (Rand01() * 2.0f - 1.0f) * spreadRad * 0.6f;
    const float flen = std::sqrt(fireDir.X * fireDir.X + fireDir.Y * fireDir.Y + fireDir.Z * fireDir.Z);
    if (flen > 1e-4f) { fireDir.X /= flen; fireDir.Y /= flen; fireDir.Z /= flen; }

    // 7. Pre-fire 4-segment parabolic arc & surface detonation validation
    bool    laneBlocked   = false;
    bool    skyOvershoot  = false;
    FVector actualDetPos  = tgt.aimPos;
    float   actualDetDist = fireTargetDist3D;

    if (!useAp && !suppressObjHe) {
        const FVector soldierPos   = tgt.heSoldierPos;
        const FVector soldierChest = { soldierPos.X, soldierPos.Y, soldierPos.Z + 38.0f };
        FHitResult_UE425 hit{};
        float detDist = 0.0f;
        const float maxDet2D = (!tgt.heAimUsedGround && fireTargetDist3D > 11000.0f) ? 560.0f : 720.0f;
        const float maxDetZ  = (!tgt.heAimUsedGround && fireTargetDist3D > 11000.0f) ? 300.0f : 360.0f;
        if (TraceParabolicHeDetonation(world, tank, tgt.targetActor, fireOrigin, fireDir,
                                       activeSpeedCm, activeGravScale, activeSol.tof, 850.0f, hit, detDist)) {
            actualDetDist = detDist;
            actualDetPos  = hit.ImpactPoint;
            if (actualDetDist < std::max(150.0f, fireTargetDist3D - 800.0f)) {
                laneBlocked = true;
            } else if (Dist2D(actualDetPos, soldierPos) > maxDet2D || std::fabs(actualDetPos.Z - soldierPos.Z) > maxDetZ) {
                laneBlocked = true;
            } else {
                const FVector blastOrg{
                    actualDetPos.X + hit.ImpactNormal.X * 25.0f,
                    actualDetPos.Y + hit.ImpactNormal.Y * 25.0f,
                    actualDetPos.Z + hit.ImpactNormal.Z * 25.0f + 20.0f
                };
                if (LineTraceSimple(world, blastOrg, soldierChest, tank, tgt.targetActor)) {
                    laneBlocked = true;
                }
            }
        } else if (fireTargetDist3D > 8500.0f) {
            skyOvershoot = true;
        }
    } else if (suppressObjHe) {
        if (!ParabolicArcClear(world, tank, nullptr, fireOrigin, fireDir,
                               activeSpeedCm, activeGravScale, activeSol.tof,
                               tgt.aimPos, true, 1400.0f, &actualDetPos, &actualDetDist)) {
            skyOvershoot = true;
        }
    } else {
        laneBlocked = !ParabolicArcClear(world, tank, tgt.targetActor, fireOrigin, fireDir,
                                         activeSpeedCm, activeGravScale, activeSol.tof,
                                         activeSol.predictedPos, false);
        if (laneBlocked && std::fabs(tgt.bracketZCm) > 1.0f) {
            // Never let elevation bracketing trap AP shots in a BLK/CD hill-crest deadlock:
            // immediately clear bracket and re-validate zero-bracket trajectory!
            res.requestClearBracket = true;
            const BallisticSolution unbSol = SolveBallisticIntercept(
                fireOrigin, tgt.aimPos, tgt.targetVel, activeSpeedCm, activeGravScale);
            if (ParabolicArcClear(world, tank, tgt.targetActor, fireOrigin, unbSol.aimDir,
                                  activeSpeedCm, activeGravScale, unbSol.tof,
                                  unbSol.predictedPos, false)) {
                const float udot = ClampF(
                    fireDir.X * unbSol.aimDir.X +
                    fireDir.Y * unbSol.aimDir.Y +
                    fireDir.Z * unbSol.aimDir.Z, -1.0f, 1.0f);
                const float uErrDeg = std::acos(udot) * kRadDeg;
                if (uErrDeg <= apErrLim) {
                    fireDir          = unbSol.aimDir;
                    activeSol        = unbSol;
                    desiredAimDir    = unbSol.aimDir;
                    fireTargetDist3D = Dist3D(fireOrigin, unbSol.predictedPos);
                    actualDetPos     = unbSol.predictedPos;
                    actualDetDist    = fireTargetDist3D;
                    laneBlocked      = false;
                } else {
                    // Clear bracket immediately and re-aim without 0.75s BLK penalty
                    fcs.nextFireAt  = now + 0.05f;
                    fcs.dbgFireGate = "UBRK";
                    return res;
                }
            }
        }
    }

    if (skyOvershoot) {
        res.skyOvershoot = true;
        fcs.nextFireAt   = now + 0.5f;
        fcs.dbgFireGate  = "SKY";
        return res;
    }

    if (laneBlocked) {
        if (!useAp) res.heBlocked = true;
        const bool sameTgt = (suppressObjHe && fcs.lastBlockedWasSuppress) ||
                             (!suppressObjHe && tgt.targetActor != nullptr && tgt.targetActor == fcs.lastBlockedTarget);
        if (sameTgt) {
            fcs.consecLaneBlocks++;
        } else {
            fcs.lastBlockedTarget      = suppressObjHe ? nullptr : tgt.targetActor;
            fcs.lastBlockedWasSuppress = suppressObjHe;
            fcs.consecLaneBlocks       = 1;
        }
        if (fcs.consecLaneBlocks >= 2 && seats.hasDriverBot) {
            res.requestLaneRepos       = true;
            res.laneReposTargetPos     = tgt.aimPos;
            fcs.consecLaneBlocks       = 0;
            fcs.lastBlockedTarget      = nullptr;
            fcs.lastBlockedWasSuppress = false;
        }
        fcs.nextFireAt  = now + 0.75f;
        fcs.dbgFireGate = "BLK";
        return res;
    }

    // 8. Fire native shell + native 3D/2D audio FX!
    float apFireErrDeg = barrelAimErrDeg;
    if (useAp) {
        const float fdot = ClampF(
            fireDir.X * desiredAimDir.X +
            fireDir.Y * desiredAimDir.Y +
            fireDir.Z * desiredAimDir.Z, -1.0f, 1.0f);
        apFireErrDeg = std::acos(fdot) * kRadDeg;
    }

    bool simFxPlayed = false;
    FireWeaponProjectile(seats.mainCannon, fireOrigin, fireDir, simFxPlayed);

    fcs.dbgFireGate            = "FIRE";
    fcs.consecLaneBlocks       = 0;
    fcs.lastBlockedTarget      = nullptr;
    fcs.lastBlockedWasSuppress = false;

    res.fired            = true;
    res.firedAp          = useAp;
    res.simFxPlayed      = simFxPlayed;
    res.firedStationary  = !isMoving;
    res.apFireErrDeg     = apFireErrDeg;
    res.tof              = activeSol.tof;
    res.fireTargetDist3D = fireTargetDist3D;
    res.detPos           = actualDetPos;
    res.predictedPos     = activeSol.predictedPos;

    if (useAp) {
        fcs.lastApAimErrDeg = apFireErrDeg;
        if (logFn) {
            logFn("HLLTank AP fire: team=%u dist=%.0fm apAimErr=%.2fdeg stab=%.2fs spd=%.0f g=%.2f zOff=%+.0f muzZ=%.0f tgtZ=%.0f brk=%.0f lead=%.1fm simFx=%d",
                  team, fireTargetDist3D * 0.01f, apFireErrDeg, fcs.turretStableSec,
                  activeSpeedCm, activeGravScale, tgt.targetAimZOff, fireOrigin.Z, activeSol.predictedPos.Z,
                  tgt.bracketZCm, activeSol.leadCm * 0.01f, simFxPlayed ? 1 : 0);
        }
        fcs.turretStableSec = 0.0f;
    } else {
        if (logFn) {
            logFn("HLLTank HE fire: team=%u dist=%.0fm det=%.0fm bErr=%.2fdeg stab=%.2fs spd=%.0f muzZ=%.0f aimZ=%.0f(gnd=%d) supp=%d simFx=%d",
                  team, fireTargetDist3D * 0.01f, actualDetDist * 0.01f, barrelAimErrDeg, fcs.heStableSec,
                  fwdSpd, fireOrigin.Z, tgt.aimPos.Z,
                  (!suppressObjHe && tgt.heAimUsedGround) ? 1 : 0, suppressObjHe ? 1 : 0, simFxPlayed ? 1 : 0);
        }
        fcs.heStableSec = 0.0f;
    }

    fcs.nextFireAt = now + (useAp ? 1.5f : (isMoving ? 10.5f : (suppressObjHe ? (9.5f + Rand01() * 3.0f) : 3.5f)));
    fcs.nextLoadAt = now + 0.10f;
    return res;
}

} // namespace HLLTank
