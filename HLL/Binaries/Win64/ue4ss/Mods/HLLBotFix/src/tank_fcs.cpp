// =============================================================================
// HLLTank Fire Control System (FCS) Implementation
// =============================================================================

#include "tank_fcs.h"

#include <algorithm>
#include <cmath>

namespace HLLTank {

// ---------------------------------------------------------------------------
// Round 4 Pure Helpers: Tank Drowning Auto-Explode & HE Cover-Splash Validation
// ---------------------------------------------------------------------------
bool EvaluateTankDrownDestruction(float waterDepthCm,
                                  bool nativeUnderwater,
                                  bool hasHumanInside,
                                  float dt,
                                  float& ioSubmergedSec) {
    if (hasHumanInside) {
        ioSubmergedSec = 0.0f;
        return false;
    }
    const float safeDt = ClampF(dt, 0.0f, 0.5f);
    const bool deeplySubmerged =
        (waterDepthCm >= kTankDrownDepthCm) ||
        (nativeUnderwater && waterDepthCm >= kTankDrownNativeUwCm);
    if (deeplySubmerged) {
        ioSubmergedSec += safeDt;
    } else {
        ioSubmergedSec = std::max(0.0f, ioSubmergedSec - safeDt * 2.0f);
    }
    return ioSubmergedSec >= kTankDrownSustainSec;
}

bool EvaluateHeCoverSplashHit(float detDistFromTankCm,
                              float aimDistFromTankCm,
                              float detToEnemy2DCm,
                              float detToEnemyZCm,
                              bool isCoverSplash) {
    // Hard self-splash safety guard: never detonate within 12m of own hull
    if (detDistFromTankCm < 1200.0f) return false;
    // Prevent near obstacle from intercepting shell far short of intended aim wall/target
    const float minAllowedDetDist = isCoverSplash
        ? std::max(1200.0f, aimDistFromTankCm - 1150.0f)
        : std::max(1200.0f, aimDistFromTankCm - 750.0f);
    if (detDistFromTankCm < minAllowedDetDist) return false;

    const float maxDet2D = isCoverSplash ? 1150.0f : 650.0f;
    const float maxDetZ  = isCoverSplash ? 450.0f  : 260.0f;
    return detToEnemy2DCm <= maxDet2D && std::fabs(detToEnemyZCm) <= maxDetZ;
}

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

// ---------------------------------------------------------------------------
// Exact Inverse Pitch Solver for AHLLArmourWeapon_MountedHowitzer (SPG)
// Matches HLL-Win64-Shipping.exe 0x00DDD5B0 (Normal) & 0x00DDE510 (Inverted).
// ---------------------------------------------------------------------------
SpgPitchSolution SolveSpgArtilleryPitch(float dist2DCm, const SpgBallisticsProfile& prof) {
    SpgPitchSolution out{};
    const float minR = std::max(300.0f, prof.minRangeCm);
    const float maxR = prof.maxRangeCm;
    if (maxR <= minR + 100.0f) {
        out.inRange       = false;
        out.worldPitchDeg = std::max(prof.minPitchCalcDeg, prof.turPitchMinDeg);
        out.clampedDistCm = minR;
        return out;
    }

    out.inRange       = (dist2DCm >= minR && dist2DCm <= maxR);
    out.clampedDistCm = ClampF(dist2DCm, minR, maxR);
    const float t     = ClampF((out.clampedDistCm - minR) / (maxR - minR), 0.0f, 1.0f);
    out.rangeT        = t;

    if (!prof.invertedMode) {
        // Normal mode (0x00DDD91B..0x00DDDA07):
        //   minP = max(MinPitchForRangeCalulations, turPitchMin), maxP = turPitchMax
        //   t = (worldPitch - maxP) / (minP - maxP)  =>  worldPitch = maxP + t * (minP - maxP)
        //   (higher elevation = shorter range MinRange; lower elevation = longer range MaxRange)
        const float minP = std::max(prof.minPitchCalcDeg, prof.turPitchMinDeg);
        const float maxP = prof.turPitchMaxDeg;
        if (maxP <= minP + 0.1f) {
            out.worldPitchDeg = minP;
        } else {
            out.worldPitchDeg = ClampF(maxP + t * (minP - maxP), minP, maxP);
        }
    } else {
        // Inverted mode (0x00DDE46D..0x00DDEB76):
        //   minP = (invMinPitch != 0) ? max(turPitchMin, invMinPitch) : max(turPitchMin, minPitchCalc)
        //   maxP = (invMaxPitch != 0) ? min(turPitchMax, invMaxPitch) : (turPitchMax - 5.0)
        //   t = (worldPitch - minP) / (maxP - minP)  =>  worldPitch = minP + t * (maxP - minP)
        const float minP = (std::fabs(prof.invMinPitchDeg) > 1e-4f)
            ? std::max(prof.turPitchMinDeg, prof.invMinPitchDeg)
            : std::max(prof.turPitchMinDeg, prof.minPitchCalcDeg);
        const float maxP = (std::fabs(prof.invMaxPitchDeg) > 1e-4f)
            ? std::min(prof.turPitchMaxDeg, prof.invMaxPitchDeg)
            : (prof.turPitchMaxDeg - 5.0f);
        if (maxP <= minP + 0.1f) {
            out.worldPitchDeg = minP;
        } else {
            out.worldPitchDeg = ClampF(minP + t * (maxP - minP), minP, maxP);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Req 6 Ammo State-Machine Kernel:
//   When spotting an enemy tank (targetIsArmor), NEVER unload an already-loaded
//   shell! Fire the chambered shell directly at the enemy tank using THAT shell's
//   ballistics, and only load AP/HE on the next reload once the breech is empty.
// ---------------------------------------------------------------------------
TankAmmoDecision DecideTankAmmoAction(bool hasActiveTarget,
                                      bool targetIsArmor,
                                      bool isSpg,
                                      bool tankIgnoreArmor,
                                      bool preferHeStandby,
                                      bool allowIdleApSwap,
                                      const TankWeaponState& ws,
                                      const TankShellProfile& shells) {
    TankAmmoDecision dec{};
    auto setBallisticsFor = [&](uint8_t ammoId) {
        if (shells.hasDistinctAp && ammoId == shells.apAmmoId) {
            dec.ballisticSpeedCm   = shells.apSpeedCm;
            dec.ballisticGravScale = shells.apGravScale;
        } else {
            dec.ballisticSpeedCm   = shells.heSpeedCm;
            dec.ballisticGravScale = shells.heGravScale;
        }
    };

    const bool busy = (ws.isLoading != 0) || (ws.isUnloading != 0);

    if (!hasActiveTarget) {
        const uint8_t preloadAmmo = (isSpg || !shells.hasDistinctAp || tankIgnoreArmor || preferHeStandby)
            ? shells.heAmmoId : shells.apAmmoId;
        dec.ammoId = preloadAmmo;
        setBallisticsFor(preloadAmmo);
        if (busy) {
            dec.action = TankAmmoAction::None;
            return dec;
        }
        if (!ws.isLoaded) {
            dec.action = TankAmmoAction::Load;
            return dec;
        }
        if (isSpg) {
            if (ws.curAmmo != shells.heAmmoId) {
                dec.action = TankAmmoAction::Unload;
                dec.ammoId = ws.curAmmo;
                return dec;
            }
            dec.action = TankAmmoAction::None;
            return dec;
        }
        const bool wantLiveHeSwap = tankIgnoreArmor && (ws.curAmmo != shells.heAmmoId);
        const bool wantIdleApSwap = !tankIgnoreArmor && allowIdleApSwap && shells.hasDistinctAp && (ws.curAmmo != shells.apAmmoId);
        if (wantLiveHeSwap || wantIdleApSwap) {
            dec.action = TankAmmoAction::Unload;
            dec.ammoId = ws.curAmmo;
            return dec;
        }
        dec.action = TankAmmoAction::None;
        return dec;
    }

    if (targetIsArmor) {
        const uint8_t wantAmmo = shells.hasDistinctAp ? shells.apAmmoId : shells.heAmmoId;
        if (busy) {
            dec.action = TankAmmoAction::None;
            dec.ammoId = wantAmmo;
            setBallisticsFor(wantAmmo);
            return dec;
        }
        if (!ws.isLoaded) {
            dec.action = TankAmmoAction::Load;
            dec.ammoId = wantAmmo;
            setBallisticsFor(wantAmmo);
            return dec;
        }
        // Req 6: Breech is already loaded -> NEVER unload! Fire chambered shell directly at enemy tank!
        dec.action             = TankAmmoAction::FireReady;
        dec.ammoId             = ws.curAmmo;
        dec.firingChamberedAlt = shells.hasDistinctAp && (ws.curAmmo != shells.apAmmoId);
        setBallisticsFor(ws.curAmmo);
        return dec;
    }

    // Non-armor target (infantry / strongpoint / SPG indirect HE)
    const uint8_t wantAmmo = shells.heAmmoId;
    dec.ammoId = wantAmmo;
    setBallisticsFor(wantAmmo);
    if (busy) {
        dec.action = TankAmmoAction::None;
        return dec;
    }
    if (!ws.isLoaded) {
        dec.action = TankAmmoAction::Load;
        return dec;
    }
    if (ws.curAmmo != wantAmmo) {
        dec.action = TankAmmoAction::Unload;
        dec.ammoId = ws.curAmmo;
        return dec;
    }
    dec.action = TankAmmoAction::FireReady;
    return dec;
}

const char* TankApAimZoneName(TankApAimZone z) {
    switch (z) {
        case TankApAimZone::HullCenter: return "HULL";
        case TankApAimZone::Turret:     return "TURRET";
        case TankApAimZone::Tracks:     return "TRACKS";
        case TankApAimZone::IntentMiss: return "MISS";
    }
    return "HULL";
}

TankApAimPlan RollTankBattleApAimPlan(bool tankBattleMode, uint8_t tbDiff,
                                      float rollZone01, float rollSide01, float rollMag01) {
    TankApAimPlan p{};
    if (!tankBattleMode) {
        return p; // Non-TankBattle preserves vanilla center-hull AP behavior unchanged
    }
    const float rz   = ClampF(rollZone01, 0.0f, 0.9999f);
    const float rs   = ClampF(rollSide01, 0.0f, 0.9999f);
    const float rm   = ClampF(rollMag01,  0.0f, 0.9999f);
    const float side = (rs < 0.5f) ? -1.0f : 1.0f;

    if (tbDiff == 0u) {
        // Easy: AI misses ("空炮"), aims at turret ("打炮塔"), or aims at tracks ("打履带") — 0% hull lock!
        if (rz < 0.36f) {
            p.zone           = TankApAimZone::IntentMiss;
            p.zOffCm         = 25.0f;
            p.latOffCm       = 0.0f;
            if (rm < 0.30f) {
                // High flyby right over the enemy turret
                p.missYawDeflDeg   = side * (0.20f + rm * 0.65f);
                p.missPitchDeflDeg = 0.78f + rm * 0.55f;
            } else {
                // Dramatic wide left/right miss past hull
                p.missYawDeflDeg   = side * (1.10f + rm * 0.85f);
                p.missPitchDeflDeg = 0.14f + rm * 0.22f;
            }
            p.spreadMult     = 2.8f;
            p.fireCdBonusSec = 1.8f;
            p.minStabSec     = 0.20f;
        } else if (rz < 0.70f) {
            // High turret / mantlet shot
            p.zone           = TankApAimZone::Turret;
            p.zOffCm         = 66.0f + rm * 18.0f;
            p.latOffCm       = side * (22.0f + rm * 26.0f);
            p.spreadMult     = 2.1f;
            p.fireCdBonusSec = 1.4f;
            p.minStabSec     = 0.18f;
        } else {
            // Low lateral track shot (spares hull, hits left/right tracks)
            p.zone           = TankApAimZone::Tracks;
            p.zOffCm         = -70.0f - rm * 12.0f;
            p.latOffCm       = side * (128.0f + rm * 24.0f);
            p.spreadMult     = 1.9f;
            p.fireCdBonusSec = 1.4f;
            p.minStabSec     = 0.18f;
        }
        return p;
    }

    if (tbDiff == 1u) {
        // Normal: Balanced mix of hull, turret, tracks, and occasional misses
        if (rz < 0.16f) {
            p.zone             = TankApAimZone::IntentMiss;
            p.zOffCm           = 20.0f;
            p.missYawDeflDeg   = side * (0.90f + rm * 0.65f);
            p.missPitchDeflDeg = 0.12f + rm * 0.22f;
            p.spreadMult       = 1.8f;
            p.fireCdBonusSec   = 0.6f;
            p.minStabSec       = 0.14f;
        } else if (rz < 0.42f) {
            p.zone           = TankApAimZone::Turret;
            p.zOffCm         = 62.0f + rm * 16.0f;
            p.latOffCm       = side * (18.0f + rm * 20.0f);
            p.spreadMult     = 1.4f;
            p.fireCdBonusSec = 0.4f;
            p.minStabSec     = 0.13f;
        } else if (rz < 0.62f) {
            p.zone           = TankApAimZone::Tracks;
            p.zOffCm         = -68.0f - rm * 10.0f;
            p.latOffCm       = side * (124.0f + rm * 20.0f);
            p.spreadMult     = 1.4f;
            p.fireCdBonusSec = 0.4f;
            p.minStabSec     = 0.13f;
        } else {
            p.zone           = TankApAimZone::HullCenter;
            p.zOffCm         = -10.0f;
            p.latOffCm       = 0.0f;
            p.spreadMult     = 1.15f;
            p.fireCdBonusSec = 0.15f;
            p.minStabSec     = 0.12f;
        }
        return p;
    }

    // Hard (tbDiff >= 2): Strict 100% center-of-mass hull lock ("锁车体"), 0% misses, razor-sharp accuracy!
    p.zone             = TankApAimZone::HullCenter;
    p.zOffCm           = -10.0f;
    p.latOffCm         = 0.0f;
    p.missYawDeflDeg   = 0.0f;
    p.missPitchDeflDeg = 0.0f;
    p.spreadMult       = 0.65f;
    p.fireCdBonusSec   = -0.35f;
    p.minStabSec       = 0.08f;
    return p;
}

FVector ApplyAngularMissDeflection(const FVector& baseDir, float yawDeflDeg, float pitchDeflDeg) {
    const float horiz = std::max(1e-4f, std::hypot(baseDir.X, baseDir.Y));
    const float yaw   = std::atan2(baseDir.Y, baseDir.X) + yawDeflDeg * kDegRad;
    const float pitch = ClampF(std::atan2(baseDir.Z, horiz) + pitchDeflDeg * kDegRad, -1.35f, 1.35f);
    const float cp    = std::cos(pitch);
    return { std::cos(yaw) * cp, std::sin(yaw) * cp, std::sin(pitch) };
}

FVector ComputeTankAimPoint(const void* tank, const FVector& fallbackPos, float zOffCm) {
    FVector center{};
    float boundsTopZ = fallbackPos.Z + 145.0f;
    GetTankHullCenter(tank, fallbackPos, center, &boundsTopZ);
    float aimZ = center.Z + zOffCm;
    if (zOffCm <= -55.0f) {
        aimZ = std::max(aimZ, fallbackPos.Z + 20.0f);
    }
    if (boundsTopZ > center.Z + 65.0f) {
        const float topMargin = (zOffCm >= 55.0f) ? 14.0f : ((zOffCm >= 30.0f) ? 18.0f : 50.0f);
        aimZ = std::min(aimZ, boundsTopZ - topMargin);
    }
    return { center.X, center.Y, aimZ };
}

FVector ComputeTankAimPointEx(const void* tank, const FVector& fallbackPos, const FQuat& targetQuat,
                              float zOffCm, float latOffCm) {
    FVector pt = ComputeTankAimPoint(tank, fallbackPos, zOffCm);
    if (std::fabs(latOffCm) > 0.5f) {
        const FVector rVec = QuatRotate(targetQuat, { 0.0f, 1.0f, 0.0f });
        const float rLen   = std::hypot(rVec.X, rVec.Y);
        if (rLen > 1e-4f) {
            pt.X += (rVec.X / rLen) * latOffCm;
            pt.Y += (rVec.Y / rLen) * latOffCm;
        }
    }
    return pt;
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
    ReadTankPitchLimits(tank, pitchMin, pitchMax, seats.turretComp);
    bool  clampYaw = false;
    float yawLimitDeg = 180.0f;
    ReadTurretYawLimits(seats.turretComp, clampYaw, yawLimitDeg);

    const bool useAp         = hasActiveTarget && tgt.isArmor;
    const bool isSpgIndirect = hasActiveTarget && tgt.isSpgIndirect && tgt.spgProf.valid;
    const bool suppressObjHe = hasActiveTarget && tgt.isSuppressHe;

    // Read weapon breech state BEFORE ballistic solving so Req 6 solves using the ACTUAL chambered shell!
    const TankWeaponState ws = seats.mainCannon ? ReadWeaponState(seats.mainCannon) : TankWeaponState{};
    const TankAmmoDecision ammoDec = DecideTankAmmoAction(
        hasActiveTarget, useAp, seats.isSpg,
        tgt.tankIgnoreArmor, tgt.preferHeStandby, tgt.allowIdleApSwap,
        ws, shells);

    const float activeSpeedCm   = (hasActiveTarget && tgt.useCoaxAim && !useAp && !isSpgIndirect)
        ? 80000.0f : ammoDec.ballisticSpeedCm;
    const float activeGravScale = (hasActiveTarget && tgt.useCoaxAim && !useAp && !isSpgIndirect)
        ? 1.0f : ammoDec.ballisticGravScale;

    // 1. Solve ballistic intercept (or SPG pitch-to-range) & hull-local desired angles (roll/slope clean!)
    float wantLocalYawDeg         = 0.0f;
    float wantLocalPitchSignedDeg = 1.5f;
    FVector desiredAimDir         = muz.dir;
    BallisticSolution activeSol{};
    float targetDist3D      = 20000.0f;
    float apErrLim          = 0.60f;
    float barrelAimErrDeg   = 180.0f;
    bool  localPitchClamped = false;
    bool  localYawClamped   = false;
    bool  spgOutOfRange     = false;

    if (hasActiveTarget && isSpgIndirect) {
        const float dx     = tgt.aimPos.X - pos.X;
        const float dy     = tgt.aimPos.Y - pos.Y;
        const float dist2D = std::hypot(dx, dy);
        const float wYaw   = std::atan2(dy, dx) * kRadDeg;
        const SpgPitchSolution spgSol = SolveSpgArtilleryPitch(dist2D, tgt.spgProf);
        spgOutOfRange = !spgSol.inRange;

        const float yRad = wYaw * kDegRad;
        const float pRad = spgSol.worldPitchDeg * kDegRad;
        const float cp   = std::cos(pRad);
        desiredAimDir    = { std::cos(yRad) * cp, std::sin(yRad) * cp, std::sin(pRad) };
        activeSol.aimDir        = desiredAimDir;
        activeSol.predictedPos  = tgt.aimPos;
        activeSol.worldYawDeg   = wYaw;
        activeSol.worldPitchDeg = spgSol.worldPitchDeg;
        activeSol.tof           = ClampF(dist2D / 14000.0f, 1.5f, 9.0f);
        activeSol.exact         = spgSol.inRange;

        const FVector localDir   = QuatUnrotate(quat, desiredAimDir);
        const float   localHoriz = std::max(1e-4f, std::hypot(localDir.X, localDir.Y));
        float rawLocalYawDeg     = std::atan2(localDir.Y, localDir.X) * kRadDeg;
        const float rawLocPitch  = std::atan2(localDir.Z, localHoriz) * kRadDeg;
        const float clampedPitch = ClampF(rawLocPitch, pitchMin, pitchMax);

        if (clampYaw && std::fabs(WrapDeg(rawLocalYawDeg)) > (yawLimitDeg - 1.5f)) {
            localYawClamped         = true;
            res.requestHullAlignYaw = true;
            res.hullAlignYawDeg     = wYaw;
            rawLocalYawDeg          = ClampF(WrapDeg(rawLocalYawDeg), -yawLimitDeg, yawLimitDeg);
        }

        targetDist3D            = dist2D;
        localPitchClamped       = (std::fabs(clampedPitch - rawLocPitch) > 0.05f);
        wantLocalYawDeg         = Mod360(rawLocalYawDeg);
        wantLocalPitchSignedDeg = clampedPitch;
        fcs.lastTargetWorldYaw  = wYaw;
        fcs.holdTurretUntil     = now + 8.0f;

        if (hasMuzzleXform) {
            const float dot = ClampF(
                muz.dir.X * desiredAimDir.X +
                muz.dir.Y * desiredAimDir.Y +
                muz.dir.Z * desiredAimDir.Z, -1.0f, 1.0f);
            barrelAimErrDeg = std::acos(dot) * kRadDeg;
        }
    } else if (hasActiveTarget) {
        FVector aimedPos = tgt.useCoaxAim
            ? FVector{ tgt.heSoldierPos.X, tgt.heSoldierPos.Y, tgt.heSoldierPos.Z + 45.0f }
            : tgt.aimPos;
        if (!suppressObjHe && !tgt.useCoaxAim) aimedPos.Z += tgt.bracketZCm;
        activeSol = SolveBallisticIntercept(aimOrigin, aimedPos, (useAp || tgt.isSoftVehicle) ? tgt.targetVel : FVector{},
                                            activeSpeedCm, activeGravScale);

        FVector localDir = QuatUnrotate(quat, activeSol.aimDir);
        float localHoriz = std::max(1e-4f, std::hypot(localDir.X, localDir.Y));
        float rawLocalYawDeg   = std::atan2(localDir.Y, localDir.X) * kRadDeg;
        float rawLocalPitchDeg = std::atan2(localDir.Z, localHoriz) * kRadDeg;
        float clampedPitch     = ClampF(rawLocalPitchDeg, pitchMin, pitchMax);

        // Do not let cm-bracketing push an otherwise reachable shot into false PLIM
        if (std::fabs(clampedPitch - rawLocalPitchDeg) > 0.05f && !suppressObjHe && std::fabs(tgt.bracketZCm) > 1.0f) {
            activeSol        = SolveBallisticIntercept(aimOrigin, tgt.aimPos, (useAp || tgt.isSoftVehicle) ? tgt.targetVel : FVector{},
                                                       activeSpeedCm, activeGravScale);
            localDir         = QuatUnrotate(quat, activeSol.aimDir);
            localHoriz       = std::max(1e-4f, std::hypot(localDir.X, localDir.Y));
            rawLocalYawDeg   = std::atan2(localDir.Y, localDir.X) * kRadDeg;
            rawLocalPitchDeg = std::atan2(localDir.Z, localHoriz) * kRadDeg;
            clampedPitch     = ClampF(rawLocalPitchDeg, pitchMin, pitchMax);
        }

        if (clampYaw && std::fabs(WrapDeg(rawLocalYawDeg)) > (yawLimitDeg - 1.5f)) {
            localYawClamped         = true;
            res.requestHullAlignYaw = true;
            res.hullAlignYawDeg     = activeSol.worldYawDeg;
            rawLocalYawDeg          = ClampF(WrapDeg(rawLocalYawDeg), -yawLimitDeg, yawLimitDeg);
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
        float idlePitchDeg = seats.isSpg ? ClampF(12.0f, pitchMin + 1.0f, pitchMax - 2.0f) : 1.5f;
        if (now < fcs.holdTurretUntil) {
            scanWorldYaw = WrapDeg(fcs.lastTargetWorldYaw + std::sin(now * 0.35f) * 6.0f);
            idlePitchDeg = seats.isSpg ? ClampF(12.0f, pitchMin + 1.0f, pitchMax - 2.0f) : 1.0f;
        } else {
            const float dx = tgt.fallbackLookPos.X - pos.X;
            const float dy = tgt.fallbackLookPos.Y - pos.Y;
            const float baseWorldYaw = (dx * dx + dy * dy > 250000.0f)
                ? (std::atan2(dy, dx) * kRadDeg)
                : QuatYawDeg(quat);
            const float sweepAmp = clampYaw ? std::min(yawLimitDeg * 0.5f, 8.0f) : 22.0f;
            scanWorldYaw = WrapDeg(baseWorldYaw + std::sin(now * 0.35f + static_cast<float>(team) * 1.1f) * sweepAmp);
            if (!seats.isSpg) {
                idlePitchDeg = 1.5f + std::sin(now * 0.25f + static_cast<float>(team) * 0.7f) * 1.5f; // 0..+3 deg
            }
        }
        const float wrad = scanWorldYaw * kDegRad;
        const float prad = idlePitchDeg * kDegRad;
        const float cp   = std::cos(prad);
        const FVector wdir{ std::cos(wrad) * cp, std::sin(wrad) * cp, std::sin(prad) };
        const FVector ldir = QuatUnrotate(quat, wdir);
        float idleLocYaw = std::atan2(ldir.Y, ldir.X) * kRadDeg;
        if (clampYaw) {
            idleLocYaw = ClampF(WrapDeg(idleLocYaw), -yawLimitDeg, yawLimitDeg);
        }
        wantLocalYawDeg         = Mod360(idleLocYaw);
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
        const float heErrLim = isSpgIndirect ? 1.25f : (suppressObjHe ? 1.0f : 0.65f);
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
    const bool atYawLimit       = clampYaw && (localYawClamped ||
                                  (std::fabs(WrapDeg(curLocalYaw)) >= (yawLimitDeg - 0.5f) &&
                                   std::fabs(WrapDeg(trueCmdLocalYaw)) >= (yawLimitDeg - 0.5f)));
    const bool pitchLimitedOnly = (atPitchLimit && (trueYawGap <= 4.5f)) || (atYawLimit && (truePitchGap <= 2.5f));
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

    // 5. Native breech pre-load (idle/transit) & combat reload / Req 6 no-unload armor fire
    if (!hasActiveTarget) {
        if (ammoDec.action == TankAmmoAction::Load && now >= fcs.nextLoadAt) {
            LoadWeaponAmmo(seats.mainCannon, ammoDec.ammoId);
            fcs.nextLoadAt  = now + 0.35f;
            fcs.dbgFireGate = "PLOD";
            return res;
        }
        if (ammoDec.action == TankAmmoAction::Unload && now >= fcs.nextLoadAt) {
            UnloadWeaponAmmo(seats.mainCannon, ammoDec.ammoId);
            fcs.nextLoadAt  = now + 0.35f;
            fcs.dbgFireGate = "PUNL";
            return res;
        }
        fcs.dbgFireGate = "NOTGT";
        return res;
    }

    if (ammoDec.action == TankAmmoAction::Unload && now >= fcs.nextLoadAt) {
        UnloadWeaponAmmo(seats.mainCannon, ammoDec.ammoId);
        fcs.nextLoadAt  = now + 0.35f;
        fcs.dbgFireGate = tgt.useCoaxAim ? "COAX" : "UNLD";
        if (!tgt.useCoaxAim) return res;
    } else if (ammoDec.action == TankAmmoAction::Load && now >= fcs.nextLoadAt) {
        LoadWeaponAmmo(seats.mainCannon, ammoDec.ammoId);
        fcs.nextLoadAt  = now + 0.35f;
        fcs.dbgFireGate = tgt.useCoaxAim ? "COAX" : "LOAD";
        if (!tgt.useCoaxAim) return res;
    }

    // Coaxial MG mode: turret tracks infantry chest & main cannon reloads in background;
    // return coaxAimReady without firing main cannon on this tick.
    if (tgt.useCoaxAim && !useAp && !isSpgIndirect) {
        res.coaxAimDir = activeSol.aimDir;
        const bool coaxAimOk = (fcs.unjamStage == 0) && !isEvading && !localYawClamped && !localPitchClamped &&
                               (hasMuzzleXform ? (barrelAimErrDeg <= 3.5f) : (std::fabs(WrapDeg(wantLocalYawDeg - curLocalYaw)) <= 3.5f));
        res.coaxAimReady = coaxAimOk;
        fcs.dbgFireGate  = coaxAimOk ? "COAX" : "CERR";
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
    if (ammoDec.action != TankAmmoAction::FireReady) { fcs.dbgFireGate = ws.isLoading ? "LDING" : "UNLD"; return res; }
    if (now < fcs.nextFireAt) { fcs.dbgFireGate = "CD"; return res; }

    if (isSpgIndirect) {
        if (spgOutOfRange)   { fcs.dbgFireGate = "RNG";  return res; }
        if (localYawClamped) { fcs.dbgFireGate = "YLIM"; return res; }
        const FVector hullUp = QuatRotate(quat, { 0.0f, 0.0f, 1.0f });
        const float tiltDeg  = std::acos(ClampF(hullUp.Z, -1.0f, 1.0f)) * kRadDeg;
        if (tiltDeg > std::max(6.0f, tgt.spgProf.maxTerrainGrad - 0.5f)) {
            fcs.plimSec += dt;
            if (fcs.plimSec >= 1.5f && seats.hasDriverBot) {
                res.requestLaneRepos = true;
                fcs.plimSec = 0.0f;
            }
            fcs.dbgFireGate = "GRAD";
            return res;
        }
        if (hasMuzzleXform) {
            if (barrelAimErrDeg > 1.25f) {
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
            if (fcs.heStableSec < 0.20f) { fcs.dbgFireGate = "HSTB"; return res; }
        } else if (yawErr > 1.5f || pitchErr > 1.5f) {
            fcs.dbgFireGate = "HERR";
            return res;
        }
    } else if (useAp) {
        if (!hasMuzzleXform) { fcs.dbgFireGate = "NOMUZ"; return res; }
        if (localYawClamped) { fcs.dbgFireGate = "YLIM"; return res; }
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
        const float apMinStab = (tgt.tankBattleMode && tgt.apAimPlan.minStabSec > 0.04f)
            ? tgt.apAimPlan.minStabSec : 0.12f;
        if (fcs.turretStableSec < apMinStab) { fcs.dbgFireGate = "STAB"; return res; }
    } else {
        const float heGateDeg = suppressObjHe ? 1.0f : 0.65f;
        if (localYawClamped) { fcs.dbgFireGate = "YLIM"; return res; }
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

    // Round 4: Friendly-fire FSKP blocking removed per user directive — fire unconditionally whenever an enemy is locked!
    (void)gameState;

    if (!CanWeaponFire(seats.mainCannon)) { fcs.dbgFireGate = "CAN0"; return res; }

    // Re-sample exact fire-instant muzzle transform
    TankMuzzleState fireMuz{};
    if (!QueryMuzzleState(seats.mainCannon, pos, fireMuz)) { fcs.dbgFireGate = "NOMUZ"; return res; }
    const FVector fireOrigin = fireMuz.origin;
    FVector fireDir = fireMuz.dir;
    float fireTargetDist3D = Dist3D(fireOrigin, useAp ? activeSol.predictedPos : tgt.aimPos);

    // Distance-tightened spread: 0.0003 rad beyond 250m for laser-accurate 300..800m AP;
    // SPG MountedHowitzer applies its own native MinMaxDispersion server-side, so keep minimal angular jitter.
    float spreadRad = 0.0015f;
    if (isSpgIndirect) {
        spreadRad = 0.0020f;
    } else if (useAp) {
        spreadRad = (fireTargetDist3D > 25000.0f) ? 0.0003f : 0.0008f;
        if (tgt.tankBattleMode) {
            spreadRad *= ClampF(tgt.apAimPlan.spreadMult, 0.4f, 4.0f);
        }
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

    // 7. Pre-fire 4-segment parabolic arc & surface detonation validation (or 16m muzzle-exit clear for SPG)
    bool    laneBlocked   = false;
    bool    skyOvershoot  = false;
    FVector actualDetPos  = tgt.aimPos;
    float   actualDetDist = fireTargetDist3D;

    if (isSpgIndirect) {
        // Indirect artillery arcs over terrain/buildings: only ensure 16m muzzle-exit corridor is clear!
        const FVector muzStart{
            fireOrigin.X + fireDir.X * 120.0f,
            fireOrigin.Y + fireDir.Y * 120.0f,
            fireOrigin.Z + fireDir.Z * 120.0f
        };
        const FVector muzEnd{
            fireOrigin.X + fireDir.X * 1600.0f,
            fireOrigin.Y + fireDir.Y * 1600.0f,
            fireOrigin.Z + fireDir.Z * 1600.0f
        };
        if (LineTraceSimple(world, muzStart, muzEnd, tank, nullptr)) {
            laneBlocked = true;
        }
    } else if (!useAp && !suppressObjHe && !tgt.isSoftVehicle) {
        const FVector soldierPos   = tgt.heSoldierPos;
        const FVector soldierChest = { soldierPos.X, soldierPos.Y, soldierPos.Z + 38.0f };
        FHitResult_UE425 hit{};
        float detDist = 0.0f;
        const float maxDet2D = tgt.isOutpostTarget ? 360.0f
            : (tgt.isCoverSplash ? 1150.0f : (!tgt.heAimUsedGround ? 780.0f : 720.0f));
        const float maxDetZ  = tgt.isOutpostTarget ? 260.0f
            : (tgt.isCoverSplash ? 450.0f : (!tgt.heAimUsedGround ? 380.0f : 360.0f));
        if (TraceParabolicHeDetonation(world, tank, tgt.targetActor, fireOrigin, fireDir,
                                       activeSpeedCm, activeGravScale, activeSol.tof, 850.0f, hit, detDist)) {
            actualDetDist = detDist;
            actualDetPos  = hit.ImpactPoint;
            if (tgt.isCoverSplash) {
                // Round 4 Wall/Cover HE Splash: allow detonation on intervening wall/hedgerow/corner within 11.5m 2D / 4.5m Z
                // while enforcing >=12m self-splash safety and NEVER rejecting due to wall between blastOrg and soldierChest!
                if (!EvaluateHeCoverSplashHit(actualDetDist, fireTargetDist3D,
                                              Dist2D(actualDetPos, soldierPos),
                                              actualDetPos.Z - soldierPos.Z, true)) {
                    laneBlocked = true;
                }
            } else if (actualDetDist < std::max(1200.0f, fireTargetDist3D - 800.0f)) {
                laneBlocked = true;
            } else if (Dist2D(actualDetPos, soldierPos) > maxDet2D || std::fabs(actualDetPos.Z - soldierPos.Z) > maxDetZ) {
                laneBlocked = true;
            } else if (!tgt.isOutpostTarget && tgt.heAimUsedGround) {
                const FVector blastOrg{
                    actualDetPos.X + hit.ImpactNormal.X * 25.0f,
                    actualDetPos.Y + hit.ImpactNormal.Y * 25.0f,
                    actualDetPos.Z + hit.ImpactNormal.Z * 25.0f + 20.0f
                };
                if (LineTraceSimple(world, blastOrg, soldierChest, tank, tgt.targetActor)) {
                    laneBlocked = true;
                }
            }
        } else if (!tgt.isOutpostTarget && (tgt.isCoverSplash || fireTargetDist3D > 8500.0f)) {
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
        const bool sameTgt = fcs.hasBlockedTarget &&
                             ((suppressObjHe && fcs.lastBlockedWasSuppress) ||
                              (!suppressObjHe && !fcs.lastBlockedWasSuppress && tgt.targetActor == fcs.lastBlockedTarget));
        if (sameTgt) {
            fcs.consecLaneBlocks++;
        } else {
            fcs.hasBlockedTarget       = true;
            fcs.lastBlockedTarget      = suppressObjHe ? nullptr : tgt.targetActor;
            fcs.lastBlockedWasSuppress = suppressObjHe;
            fcs.consecLaneBlocks       = 1;
        }
        if (fcs.consecLaneBlocks >= 2 && seats.hasDriverBot) {
            res.requestLaneRepos       = true;
            res.laneReposTargetPos     = tgt.aimPos;
            fcs.consecLaneBlocks       = 0;
            fcs.hasBlockedTarget       = false;
            fcs.lastBlockedTarget      = nullptr;
            fcs.lastBlockedWasSuppress = false;
        }
        fcs.nextFireAt  = now + 0.75f;
        fcs.dbgFireGate = "BLK";
        return res;
    }

    // 8. Fire native shell + native 3D/2D audio FX!
    // Tank Battle Easy/Normal intentional near-miss ("空炮"): deflect shell cleanly past/over target
    // while verifying >=25m muzzle clearance so we never hit a wall/tree in front of our own tank!
    if (useAp && tgt.tankBattleMode && tgt.apAimPlan.zone == TankApAimZone::IntentMiss &&
        (std::fabs(tgt.apAimPlan.missYawDeflDeg) > 0.05f || std::fabs(tgt.apAimPlan.missPitchDeflDeg) > 0.05f)) {
        const FVector missDir = ApplyAngularMissDeflection(fireDir, tgt.apAimPlan.missYawDeflDeg, tgt.apAimPlan.missPitchDeflDeg);
        const FVector mStart{ fireOrigin.X + missDir.X * 140.0f, fireOrigin.Y + missDir.Y * 140.0f, fireOrigin.Z + missDir.Z * 140.0f };
        const FVector mEnd{ fireOrigin.X + missDir.X * 2500.0f, fireOrigin.Y + missDir.Y * 2500.0f, fireOrigin.Z + missDir.Z * 2500.0f };
        if (!LineTraceSimple(world, mStart, mEnd, tank, tgt.targetActor)) {
            fireDir = missDir;
        } else {
            // If side miss clipped a nearby tree/wall, lift over-turret instead!
            const FVector hiDir = ApplyAngularMissDeflection(fireDir, 0.0f, std::max(0.85f, tgt.apAimPlan.missPitchDeflDeg + 0.65f));
            fireDir = hiDir;
        }
    }

    float apFireErrDeg = barrelAimErrDeg;
    if (useAp) {
        const float fdot = ClampF(
            fireDir.X * desiredAimDir.X +
            fireDir.Y * desiredAimDir.Y +
            fireDir.Z * desiredAimDir.Z, -1.0f, 1.0f);
        apFireErrDeg = std::acos(fdot) * kRadDeg;
    }

    bool simFxPlayed = false;
    FireWeaponProjectile(seats.mainCannon, seats.isMountedHowitzer, fireOrigin, fireDir, simFxPlayed);

    fcs.dbgFireGate            = "FIRE";
    fcs.consecLaneBlocks       = 0;
    fcs.hasBlockedTarget       = false;
    fcs.lastBlockedTarget      = nullptr;
    fcs.lastBlockedWasSuppress = false;

    const bool firedRealAp = useAp && !ammoDec.firingChamberedAlt && shells.hasDistinctAp;

    res.fired            = true;
    res.firedAp          = firedRealAp;
    res.firedAtArmor     = useAp;
    res.firedSpg         = isSpgIndirect;
    res.simFxPlayed      = simFxPlayed;
    res.firedStationary  = !isMoving;
    res.apFireErrDeg     = apFireErrDeg;
    res.tof              = activeSol.tof;
    res.fireTargetDist3D = fireTargetDist3D;
    res.detPos           = actualDetPos;
    res.predictedPos     = activeSol.predictedPos;

    if (isSpgIndirect) {
        if (logFn) {
            logFn("HLLTank SPG fire: team=%u dist=%.0fm pitch=%.1fdeg inv=%d bErr=%.2fdeg stab=%.2fs supp=%d simFx=%d",
                  team, targetDist3D * 0.01f, activeSol.worldPitchDeg, tgt.spgProf.invertedMode ? 1 : 0,
                  barrelAimErrDeg, fcs.heStableSec, suppressObjHe ? 1 : 0, simFxPlayed ? 1 : 0);
        }
        fcs.heStableSec = 0.0f;
    } else if (useAp) {
        if (firedRealAp) fcs.lastApAimErrDeg = apFireErrDeg;
        if (logFn) {
            logFn("HLLTank %s fire: team=%u dist=%.0fm apAimErr=%.2fdeg stab=%.2fs spd=%.0f g=%.2f zOff=%+.0f lat=%+.0f zone=%s tbDiff=%u muzZ=%.0f tgtZ=%.0f brk=%.0f lead=%.1fm simFx=%d",
                  firedRealAp ? "AP" : "HE(breech-at-armor)",
                  team, fireTargetDist3D * 0.01f, apFireErrDeg, fcs.turretStableSec,
                  activeSpeedCm, activeGravScale, tgt.targetAimZOff, tgt.apAimPlan.latOffCm,
                  TankApAimZoneName(tgt.apAimPlan.zone), static_cast<unsigned>(tgt.tankBattleDiff),
                  fireOrigin.Z, activeSol.predictedPos.Z,
                  tgt.bracketZCm, activeSol.leadCm * 0.01f, simFxPlayed ? 1 : 0);
        }
        fcs.turretStableSec = 0.0f;
    } else {
        if (logFn) {
            logFn("HLLTank HE fire: team=%u dist=%.0fm det=%.0fm bErr=%.2fdeg stab=%.2fs spd=%.0f muzZ=%.0f aimZ=%.0f(gnd=%d wall=%d) supp=%d simFx=%d",
                  team, fireTargetDist3D * 0.01f, actualDetDist * 0.01f, barrelAimErrDeg, fcs.heStableSec,
                  fwdSpd, fireOrigin.Z, tgt.aimPos.Z,
                  (!suppressObjHe && tgt.heAimUsedGround) ? 1 : 0,
                  tgt.isCoverSplash ? 1 : 0,
                  suppressObjHe ? 1 : 0, simFxPlayed ? 1 : 0);
        }
        fcs.heStableSec = 0.0f;
    }

    const float apNextFireCd = tgt.tankBattleMode
        ? ClampF(1.5f + tgt.apAimPlan.fireCdBonusSec, 0.85f, 4.5f) : 1.5f;
    fcs.nextFireAt = now + (isSpgIndirect ? (5.5f + Rand01() * 2.5f)
                          : (useAp ? apNextFireCd : (isMoving ? 10.5f : (suppressObjHe ? (5.0f + Rand01() * 2.0f)
                          : (tgt.isCoverSplash ? 3.5f : 3.2f)))));
    fcs.nextLoadAt = now + 0.10f;
    return res;
}

// ---------------------------------------------------------------------------
// Requirement A: Coaxial MG + Driver Hull MG + Enemy AT Priority Kernels
// ---------------------------------------------------------------------------
float ScoreInfantryTarget(float distCm, bool isAntiTank, float yawErrDeg, int clusterCount) {
    const float atBonus = isAntiTank ? kAtPriorityBonus : 0.0f;
    const float clBonus = static_cast<float>(std::max(1, clusterCount)) * 1800.0f;
    return atBonus + clBonus - distCm * 0.25f - std::fabs(yawErrDeg) * 28.0f;
}

float ScoreSoftVehicleTarget(float distCm, SoftVehicleKind kind, bool occupied, float yawErrDeg) {
    // Priority: Enemy Halftrack (mobile spawn!) > Occupied Transport/Supply Truck > Occupied Jeep > Unoccupied Truck/Jeep
    float kindBonus = 8000.0f;
    if (kind == SoftVehicleKind::Halftrack) kindBonus = 18000.0f;
    else if (kind == SoftVehicleKind::Truck) kindBonus = 11500.0f;
    else if (kind == SoftVehicleKind::Jeep) kindBonus = 8500.0f;
    const float occBonus = occupied ? 6500.0f : 0.0f;
    return kindBonus + occBonus - distCm * 0.30f - std::fabs(yawErrDeg) * 32.0f;
}

GunnerWeaponChoice DecideGunnerWeapon(const GunnerWeaponInput& in) {
    // Active enemy armor (strictly honoring TankIgnoreArmor=1!) keeps main cannon focused on AP duel.
    if (!in.tankIgnoreArmor && in.hasArmorTarget) {
        return in.hasMainCannon ? GunnerWeaponChoice::MainCannonAp : GunnerWeaponChoice::Hold;
    }
    if (!in.hasInfantryTarget) {
        return GunnerWeaponChoice::Hold;
    }
    // Enemy Non-Tank Vehicles (Transport/Supply Trucks, Jeeps): destroy with Main Cannon HE (1-shot kill + passengers!),
    // and hose with Coaxial MG while cannon is reloading or moving slowly!
    if (in.isSoftVehicle) {
        const bool cannonReady = in.hasMainCannon && in.mainCannonLoaded && !in.mainCannonLoading &&
                                 (in.mainCannonCooldownSec <= 0.15f) && (std::fabs(in.tankFwdSpeedCms) < 45.0f);
        if (cannonReady) {
            return GunnerWeaponChoice::MainCannonHe;
        }
        if (in.hasCoaxMg && in.infDistCm >= 400.0f && in.infDistCm <= kCoaxMaxRangeCm &&
            std::fabs(in.tankFwdSpeedCms) < kCoaxMaxMoveSpeedCms) {
            return GunnerWeaponChoice::CoaxMg;
        }
        return in.hasMainCannon ? GunnerWeaponChoice::MainCannonHe : GunnerWeaponChoice::Hold;
    }
    // Enemy Outposts (AOutpost) MUST be destroyed by Main Cannon HE — bullets cannot destroy OPs!
    if (in.isOutpostTarget) {
        return in.hasMainCannon ? GunnerWeaponChoice::MainCannonHe : GunnerWeaponChoice::Hold;
    }
    // Round 4: Enemy behind wall/hedgerow/corner MUST be shelled with Main Cannon HE — NEVER waste Coax MG spraying walls!
    if (in.isCoverSplash) {
        return in.hasMainCannon ? GunnerWeaponChoice::MainCannonHe : GunnerWeaponChoice::Hold;
    }

    // Round 4: Friendly-fire FSKP blocking removed — engage whenever an enemy is targeted!
    const bool coaxReachable     = in.hasCoaxMg && !in.isSuppressHe &&
                                   (in.infDistCm >= 400.0f && in.infDistCm <= kCoaxMaxRangeCm);
    const bool slowEnoughForCoax = std::fabs(in.tankFwdSpeedCms) < kCoaxMaxMoveSpeedCms;
    const bool movingForCannon   = std::fabs(in.tankFwdSpeedCms) >= 45.0f;
    const bool cannonReloading   = !in.hasMainCannon || !in.mainCannonLoaded ||
                                   in.mainCannonLoading || (in.mainCannonCooldownSec > 0.15f);

    if (coaxReachable && slowEnoughForCoax) {
        // 1. Main cannon reloading / on cooldown (3..8s): zero firepower downtime with Coax MG!
        if (cannonReloading) {
            return GunnerWeaponChoice::CoaxMg;
        }
        // 2. Slow movement (<250 cm/s): suppressive Coax MG bursts on the move while keeping cannon stillFire=100%
        if (movingForCannon) {
            return GunnerWeaponChoice::CoaxMg;
        }
        // 3. Close/exposed/scattered infantry (8m..130m) or isolated AT soldier (<=180m)
        const bool isolatedAt       = in.infIsAntiTank && (in.infClusterCount <= 2) && (in.infDistCm <= kCoaxMaxRangeCm);
        const bool closeOrScattered = (in.infDistCm >= 800.0f && in.infDistCm <= 13000.0f) &&
                                      (in.infClusterCount <= 2 || in.infDistCm <= 4500.0f);
        if (isolatedAt || closeOrScattered) {
            return GunnerWeaponChoice::CoaxMg;
        }
    }

    if (in.hasMainCannon) {
        return GunnerWeaponChoice::MainCannonHe;
    }
    return GunnerWeaponChoice::Hold;
}

MgBurstStepResult StepMgBurstController(MgBurstState& st, bool wantEngage, float fireIntervalSec, float now, float rand01,
                                        bool externalReloading, bool trackSoftwareBelt) {
    MgBurstStepResult out{};
    const float r = ClampF(rand01, 0.0f, 1.0f);
    const float safeInterval = ClampF(fireIntervalSec, 0.05f, 0.25f);

    // Native belt reload (CurrentClip==0 or bIsLoading!=0) OR software belt reload pause:
    // immediately silence looping fire FX and wait out the authentic belt-change duration!
    if (externalReloading) {
        if (st.fxPlaying) out.wantStopFx = true;
        st.burstActive       = false;
        st.fxPlaying         = false;
        st.reloading         = true;
        st.roundsFiredInBelt = 0;
        return out;
    }
    if (st.reloading) {
        if (now < st.reloadUntil) {
            if (st.fxPlaying) out.wantStopFx = true;
            st.burstActive = false;
            st.fxPlaying   = false;
            return out;
        }
        st.reloading = false;
    }

    if (!wantEngage) {
        if (st.fxPlaying) out.wantStopFx = true;
        st.burstActive = false;
        st.fxPlaying   = false;
        return out;
    }

    if (!st.burstActive) {
        if (now >= st.nextBurstAt) {
            st.burstActive = true;
            st.burstEndAt  = now + (0.60f + r * 0.60f); // 0.6..1.2s burst
            st.nextShotAt  = now;
        } else {
            return out;
        }
    }

    if (now >= st.burstEndAt) {
        st.burstActive = false;
        st.nextBurstAt = now + (0.30f + r * 0.20f); // 0.3..0.5s pause
        if (st.fxPlaying) {
            out.wantStopFx = true;
            st.fxPlaying   = false;
        }
        return out;
    }

    if (now >= st.nextShotAt) {
        out.wantFireRound = true;
        out.wantStartFx   = true;
        st.nextShotAt     = now + safeInterval;
        st.fxPlaying      = true;
        if (trackSoftwareBelt && st.beltCapacity > 0) {
            st.roundsFiredInBelt++;
            if (st.roundsFiredInBelt >= st.beltCapacity) {
                st.roundsFiredInBelt = 0;
                st.reloading         = true;
                st.reloadUntil       = now + std::max(0.5f, st.reloadDurationSec);
                st.burstActive       = false;
                out.wantReload       = true;
            }
        }
    }
    return out;
}

bool IsFriendlyClearForBullet(const FVector& origin, const FVector& targetPos,
                              const std::vector<FVector>& friendlies, float safeCorrCm) {
    const float dx = targetPos.X - origin.X;
    const float dy = targetPos.Y - origin.Y;
    const float len = std::hypot(dx, dy);
    if (len < 50.0f) return true;
    const float fx = dx / len;
    const float fy = dy / len;
    for (const auto& fp : friendlies) {
        const float fdx = fp.X - origin.X;
        const float fdy = fp.Y - origin.Y;
        const float along = fdx * fx + fdy * fy;
        if (along > 200.0f && along < len + 200.0f) {
            const float perp = std::fabs(fdx * (-fy) + fdy * fx);
            if (perp < safeCorrCm) return false;
        }
    }
    return true;
}

HullMgConeResult EvaluateHullMgCone(const FVector& muzzleOrigin, const FQuat& hullQuat,
                                    const FVector& targetChestPos, const HullMgLimits& limits,
                                    float maxRangeCm) {
    HullMgConeResult out{};
    const FVector worldDelta{
        targetChestPos.X - muzzleOrigin.X,
        targetChestPos.Y - muzzleOrigin.Y,
        targetChestPos.Z - muzzleOrigin.Z
    };
    const float dist = std::sqrt(worldDelta.X * worldDelta.X + worldDelta.Y * worldDelta.Y + worldDelta.Z * worldDelta.Z);
    out.distCm = dist;
    if (dist < 400.0f || dist > maxRangeCm) return out;

    const FVector localDelta = QuatUnrotate(hullQuat, worldDelta);
    const float localHoriz = std::max(1e-4f, std::hypot(localDelta.X, localDelta.Y));
    out.localYawDeg   = std::atan2(localDelta.Y, localDelta.X) * kRadDeg;
    out.localPitchDeg = std::atan2(localDelta.Z, localHoriz) * kRadDeg;

    const float effMaxYaw   = ClampF(std::min(limits.maxYawDeg, 28.0f), 5.0f, 28.0f);
    const float effMinPitch = ClampF(std::max(limits.minPitchDeg, -15.0f), -15.0f, 0.0f);
    const float effMaxPitch = ClampF(std::min(limits.maxPitchDeg,  15.0f),  0.0f, 15.0f);

    out.inCone = (localDelta.X > 0.0f) &&
                 (std::fabs(out.localYawDeg) <= effMaxYaw) &&
                 (out.localPitchDeg >= effMinPitch) &&
                 (out.localPitchDeg <= effMaxPitch);
    return out;
}

int SelectBestHullMgTarget(const FVector& muzzleOrigin, const FQuat& hullQuat,
                           const HullMgLimits& limits,
                           const std::vector<EnemyInfantryInfo>& enemies,
                           const std::vector<FVector>& friendlies,
                           HullMgConeResult* outBestCone) {
    (void)friendlies; // Round 4: friendly-fire FSKP removed for tank crews
    int bestIdx = -1;
    float bestScore = -1e30f;
    HullMgConeResult bestCone{};

    for (size_t i = 0; i < enemies.size(); ++i) {
        const auto& e = enemies[i];
        const FVector chest{ e.pos.X, e.pos.Y, e.pos.Z + 45.0f };
        const HullMgConeResult cone = EvaluateHullMgCone(muzzleOrigin, hullQuat, chest, limits, kHullMgMaxRangeCm);
        if (!cone.inCone) continue;
        const float sc = ScoreInfantryTarget(cone.distCm, e.isAntiTank, cone.localYawDeg, 1);
        if (sc > bestScore) {
            bestScore = sc;
            bestIdx   = static_cast<int>(i);
            bestCone  = cone;
        }
    }
    if (outBestCone && bestIdx >= 0) *outBestCone = bestCone;
    return bestIdx;
}

// ---------------------------------------------------------------------------
// Requirement B: Director-Driven Direct Velocity & Yaw Controller Kernels
// ---------------------------------------------------------------------------
DirectorDriveParams GetDirectorDriveParams(TankWeightClass cls) {
    switch (cls) {
        case TankWeightClass::ReconLight:
            return { 700.0f, 32.0f, 240.0f, 390.0f, 580.0f, 3.2f };
        case TankWeightClass::Heavy:
            return { 390.0f, 19.0f, 210.0f, 250.0f, 460.0f, 2.0f };
        case TankWeightClass::Spg:
            return { 420.0f, 20.0f, 210.0f, 260.0f, 460.0f, 2.1f };
        case TankWeightClass::Medium:
        default:
            return { 520.0f, 25.0f, 220.0f, 320.0f, 520.0f, 2.6f };
    }
}

float ComputeAntiJamEscapeAngleDeg(int attempt, float escapeSign) {
    const float baseSign = (escapeSign < 0.0f) ? -1.0f : 1.0f;
    const int step = std::max(1, attempt);
    const float altSign = ((step & 1) != 0) ? baseSign : -baseSign;
    if (step == 1) return altSign * 50.0f;
    if (step == 2) return altSign * 90.0f;
    return altSign * 130.0f;
}

DirectorDriveOutput ComputeDirectorDriveCommand(const DirectorDriveInput& in) {
    DirectorDriveOutput out{};
    out.nextTurnSign        = in.turnSign;
    out.nextWhiskerBiasDeg  = in.filtWhiskerBiasDeg;
    out.nextTransitPivoting = in.transitPivoting;

    // CRITICAL HUMAN HANDOFF: immediately yield 100% native control the moment humanInDriver is true!
    if (!in.enabled || in.humanInDriver) {
        out.applyPhysics        = false;
        out.nextTransitPivoting = false;
        return out;
    }

    out.applyPhysics = true;
    const DirectorDriveParams p = GetDirectorDriveParams(in.weightClass);
    const float safeDt = ClampF(in.dt, 0.005f, 0.25f);

    if (in.mode == DirectorDriveMode::Hold) {
        out.stationaryHold      = true;
        out.vTargetCms          = 0.0f;
        out.omegaTargetDeg      = 0.0f;
        out.keepAwakeThrottle   = 0.0f;
        out.applyHandbrake      = true;
        out.nextTurnSign        = 0;
        out.nextTransitPivoting = false;
        out.nextWhiskerBiasDeg  = 0.0f;
        return out;
    }

    if (in.mode == DirectorDriveMode::AntiJamReverse) {
        out.stationaryHold      = false;
        out.vTargetCms          = -220.0f;
        out.omegaTargetDeg      = ClampF(in.escapeSign * std::min(22.0f, p.maxYawRateDeg), -p.maxYawRateDeg, p.maxYawRateDeg);
        out.keepAwakeThrottle   = 0.20f;
        out.applyHandbrake      = false;
        out.nextTurnSign        = 0;
        out.nextTransitPivoting = false;
        return out;
    }

    if (in.mode == DirectorDriveMode::CombatEvadeReverse) {
        // Req C: ALWAYS keep front glacis facing threat while reversing smoothly (-240 cm/s) — NEVER spin 180!
        const float threatErr   = WrapDeg(in.desiredYawDeg - in.hullYawDeg);
        out.yawErrDeg           = threatErr;
        out.stationaryHold      = false;
        out.vTargetCms          = -240.0f;
        const float rawOmega    = (std::fabs(threatErr) > 3.5f)
            ? (threatErr * 0.95f - in.curYawRateDeg * 0.28f) : (-in.curYawRateDeg * 0.30f);
        out.omegaTargetDeg      = ClampF(rawOmega, -p.maxYawRateDeg, p.maxYawRateDeg);
        out.keepAwakeThrottle   = 0.20f;
        out.applyHandbrake      = false;
        out.nextTurnSign        = 0;
        out.nextTransitPivoting = false;
        return out;
    }

    if (in.mode == DirectorDriveMode::Pivot) {
        float pivotErr = WrapDeg(in.desiredYawDeg - in.hullYawDeg);
        const float absErr = std::fabs(pivotErr);
        if (absErr > 125.0f) {
            if (out.nextTurnSign == 0) out.nextTurnSign = (pivotErr >= 0.0f) ? 1 : -1;
            pivotErr = static_cast<float>(out.nextTurnSign) * absErr;
        } else if (absErr < 30.0f) {
            out.nextTurnSign = 0;
        }
        out.yawErrDeg           = pivotErr;
        out.stationaryHold      = false;
        out.vTargetCms          = 0.0f;
        const float rawOmega    = (absErr > 1.5f) ? (pivotErr * 1.05f - in.curYawRateDeg * 0.28f) : 0.0f;
        out.omegaTargetDeg      = ClampF(rawOmega, -p.maxYawRateDeg, p.maxYawRateDeg);
        out.keepAwakeThrottle   = 0.20f;
        out.applyHandbrake      = false;
        out.nextTransitPivoting = false;
        return out;
    }

    // Transit Mode (Round 3):
    //   - ZERO continuous side-whisker (cR-cL)*42 deg jitter! Drive dead-straight along locked Recast route
    //     whenever center lane is clear (cC >= 0.55); ONLY push smoothly when center is genuinely blocked (cC < 0.55).
    //   - Turn-then-drive hysteresis: enter neutral pivot at |yawErr| > 42 deg, finish down to <= 12 deg before rolling.
    //   - +-4.5 deg cruise heading deadband with active yaw-rate damping -> rock-solid straight tracking!
    const float cL = ClampF(in.whiskerLeftClr,   0.0f, 1.0f);
    const float cC = ClampF(in.whiskerCenterClr, 0.0f, 1.0f);
    const float cR = ClampF(in.whiskerRightClr,  0.0f, 1.0f);

    float rawWhiskerBias = 0.0f;
    if (cC < 0.55f) {
        const float blockedFrac = (0.55f - cC) / 0.55f;
        const float pushSign = (std::fabs(cR - cL) >= 0.08f) ? ((cR > cL) ? 1.0f : -1.0f) : in.escapeSign;
        rawWhiskerBias = ClampF(pushSign * (18.0f + blockedFrac * 26.0f), -44.0f, 44.0f);
    }
    const float wAlpha = (cC < 0.55f) ? ClampF(safeDt * 4.0f, 0.08f, 0.35f) : ClampF(safeDt * 6.0f, 0.12f, 0.45f);
    out.nextWhiskerBiasDeg = in.filtWhiskerBiasDeg + (rawWhiskerBias - in.filtWhiskerBiasDeg) * wAlpha;
    if (cC >= 0.60f && std::fabs(out.nextWhiskerBiasDeg) < 0.35f) {
        out.nextWhiskerBiasDeg = 0.0f;
    }

    const float effDesiredYaw = WrapDeg(in.desiredYawDeg + out.nextWhiskerBiasDeg);
    float yawErr = WrapDeg(effDesiredYaw - in.hullYawDeg);
    const float absErr = std::fabs(yawErr);
    if (absErr > 115.0f) {
        if (out.nextTurnSign == 0) out.nextTurnSign = (yawErr >= 0.0f) ? 1 : -1;
        yawErr = static_cast<float>(out.nextTurnSign) * absErr;
    } else if (absErr < 35.0f) {
        out.nextTurnSign = 0;
    }
    out.yawErrDeg = yawErr;

    bool pivoting = in.transitPivoting;
    if (!pivoting && absErr > 42.0f) {
        pivoting = true;
    } else if (pivoting && absErr <= 12.0f) {
        pivoting = false;
    }
    out.nextTransitPivoting = pivoting;

    if (pivoting) {
        const float rawOmega = (absErr > 1.5f) ? (yawErr * 1.05f - in.curYawRateDeg * 0.28f) : 0.0f;
        out.omegaTargetDeg   = ClampF(rawOmega, -p.maxYawRateDeg, p.maxYawRateDeg);
        out.vTargetCms       = 0.0f; // Complete turn cleanly first before rolling forward!
    } else {
        // Cruise deadband +-4.5 deg: eliminates micro-hunting / fishtailing on straight roads!
        float rawOmega = -in.curYawRateDeg * 0.35f;
        if (absErr > 4.5f) {
            const float effErr = (yawErr > 0.0f) ? (yawErr - 4.5f) : (yawErr + 4.5f);
            rawOmega = effErr * 0.85f - in.curYawRateDeg * 0.32f;
        }
        out.omegaTargetDeg = ClampF(rawOmega, -p.maxYawRateDeg, p.maxYawRateDeg);

        const float cosScale     = std::max(0.0f, std::cos(absErr * kDegRad));
        const float arriveScale  = (in.distToGoalCm > 0.0f && in.distToGoalCm < 2400.0f)
            ? ClampF(in.distToGoalCm / 2400.0f, 0.25f, 1.0f) : 1.0f;
        const float whiskerScale = (cC < 0.55f) ? ClampF(cC / 0.55f, 0.30f, 1.0f) : 1.0f;
        out.vTargetCms = p.maxSpeedCms * cosScale * arriveScale * whiskerScale;
    }

    out.stationaryHold    = false;
    out.keepAwakeThrottle = 0.20f;
    out.applyHandbrake    = false;
    return out;
}

DirectorPhysicsResult ComputeDirectorPhysicsStep(const DirectorDriveOutput& cmd,
                                                 const FQuat& hullQuat,
                                                 const FVector& curLinVel,
                                                 const FVector& curAngVelRad,
                                                 TankWeightClass cls,
                                                 float dt,
                                                 float prevCmdAngVelZRad,
                                                 float prevPivotCompRad) {
    DirectorPhysicsResult res{};
    if (!cmd.applyPhysics) return res;
    res.applyPhysics = true;

    const DirectorDriveParams p = GetDirectorDriveParams(cls);
    const float safeDt = ClampF(dt, 0.001f, 0.15f);

    // Local ground-slope horizontal forward & right basis vectors
    const FVector hullFwd = QuatRotate(hullQuat, { 1.0f, 0.0f, 0.0f });
    const float fwdLenXY  = std::hypot(hullFwd.X, hullFwd.Y);
    const float fx = (fwdLenXY > 1e-4f) ? (hullFwd.X / fwdLenXY) : 1.0f;
    const float fy = (fwdLenXY > 1e-4f) ? (hullFwd.Y / fwdLenXY) : 0.0f;
    const float rx = -fy;
    const float ry =  fx;

    // Decompose current horizontal velocity into forward & lateral components
    const float curFwd = curLinVel.X * fx + curLinVel.Y * fy;
    const float curLat = curLinVel.X * rx + curLinVel.Y * ry;

    // Target horizontal speed scaled by cos(slopePitch) = fwdLenXY along local ground-slope tangent.
    // Anti-berm-climb guard: NEVER push forward at full power up a >20 deg hedgerow berm (hullFwd.Z > 0.34)
    // or while launching airborne (curLinVel.Z > 110 cm/s)!
    float effTargetCms = cmd.vTargetCms;
    if (effTargetCms > 0.0f && (hullFwd.Z > 0.34f || curLinVel.Z > 110.0f)) {
        effTargetCms = 0.0f;
    }
    const float slopeHorizTarget = effTargetCms * ClampF(fwdLenXY, 0.70f, 1.0f);
    const bool braking = (std::fabs(slopeHorizTarget) < std::fabs(curFwd)) ||
                         ((slopeHorizTarget * curFwd) < 0.0f);
    const float maxDv  = (braking ? p.brakeCms2 : p.accelCms2) * safeDt;
    const float newFwd = curFwd + ClampF(slopeHorizTarget - curFwd, -maxDv, maxDv);

    // Track lateral grip damping (eliminates sideways skating while turning)
    const float latDamp = std::exp(-6.5f * safeDt);
    const float newLat  = cmd.stationaryHold ? (curLat * std::exp(-12.0f * safeDt)) : (curLat * latDamp);

    res.newLinVel.X = fx * newFwd + rx * newLat;
    res.newLinVel.Y = fy * newFwd + ry * newLat;
    // STRICTLY PRESERVE PhysX native vz (gravity & terrain contact!)
    res.newLinVel.Z = curLinVel.Z;

    // STRICTLY PRESERVE PhysX native roll/pitch angular velocities (wx, wy)!
    // Ramp internal commanded wz independently of PhysX static-tire damping so neutral-pivot
    // is NEVER starved at ~0.04 rad/s when stationary wheels kill curAngVelRad.Z each substep!
    const float targetWz = cmd.stationaryHold ? 0.0f : (cmd.omegaTargetDeg * kDegRad);
    const bool  stoppingW = cmd.stationaryHold ||
                            (std::fabs(targetWz) < std::fabs(prevCmdAngVelZRad)) ||
                            ((targetWz * prevCmdAngVelZRad) < 0.0f);
    const float maxDw = (stoppingW ? (p.yawAccelRad2 * 2.4f) : (p.yawAccelRad2 * 1.5f)) * safeDt;
    const float cmdWz = prevCmdAngVelZRad + ClampF(targetWz - prevCmdAngVelZRad, -maxDw, maxDw);
    res.nextCmdAngVelZRad = cmdWz;

    res.newAngVelRad.X = curAngVelRad.X;
    res.newAngVelRad.Y = curAngVelRad.Y;

    if (cmd.stationaryHold) {
        // Stationary firing Hold: lock horizontal drift & yaw jitter dead-zero while preserving PhysX vz/wx/wy!
        if (std::hypot(res.newLinVel.X, res.newLinVel.Y) < 8.0f) {
            res.newLinVel.X = 0.0f;
            res.newLinVel.Y = 0.0f;
        }
        res.nextCmdAngVelZRad      = 0.0f;
        res.nextPivotCompRad       = 0.0f;
        res.needKinematicYawAssist = false;
        res.kinematicYawStepDeg    = 0.0f;
        res.newAngVelRad.Z         = 0.0f;
        return res;
    }

    if (std::fabs(targetWz) < 0.015f) {
        // Settled heading: drop friction bias immediately & damp wz cleanly to 0
        res.nextPivotCompRad       = 0.0f;
        res.needKinematicYawAssist = false;
        res.kinematicYawStepDeg    = 0.0f;
        const float dampDw = p.yawAccelRad2 * 2.4f * safeDt;
        res.newAngVelRad.Z = curAngVelRad.Z + ClampF(0.0f - curAngVelRad.Z, -dampDw, dampDw);
        return res;
    }

    const float maxYawRad = p.maxYawRateDeg * kDegRad;

    // Round 3: Strictly restrict static-friction integral compensation to neutral in-place pivots (|vTarget| < 20 cm/s)!
    // During rolling cruise, command smooth cmdWz directly with ZERO integral overshoot/fishtailing!
    const bool isNeutralPivot = (std::fabs(cmd.vTargetCms) < 20.0f);
    if (!isNeutralPivot) {
        res.nextPivotCompRad       = 0.0f;
        res.needKinematicYawAssist = false;
        res.kinematicYawStepDeg    = 0.0f;
        res.newAngVelRad.Z         = ClampF(cmdWz, -maxYawRad, maxYawRad);
        return res;
    }

    // Closed-loop PhysX static tire-friction compensation ONLY during stationary neutral-pivots (capped at 1.6x)
    const float signW    = (cmdWz >= 0.0f) ? 1.0f : -1.0f;
    const float alignedW = curAngVelRad.Z * signW;
    const float deficit  = std::fabs(cmdWz) - alignedW;

    float nextComp = ((prevCmdAngVelZRad * targetWz) < 0.0f) ? 0.0f : std::max(0.0f, prevPivotCompRad);
    if (deficit > 0.015f) {
        nextComp += deficit * ClampF(safeDt * 18.0f, 0.10f, 0.38f);
    } else {
        nextComp *= std::exp(-14.0f * safeDt);
    }
    const float maxComp = std::max(0.65f, maxYawRad * 1.1f);
    nextComp = ClampF(nextComp, 0.0f, maxComp);
    res.nextPivotCompRad = nextComp;

    const float maxCmdWz = std::max(0.85f, maxYawRad * 1.6f);
    res.newAngVelRad.Z   = ClampF(cmdWz + signW * nextComp, -maxCmdWz, maxCmdWz);

    // Bulletproof fallback when PhysX 3.4 sticky-tire PGS constraints still pin a stationary tank
    // below 45% of commanded yaw rate: emit a smooth, bounded incremental yaw step!
    const bool isLowSpeedPivot = (std::fabs(curFwd) < 40.0f);
    if (isLowSpeedPivot && std::fabs(cmdWz) >= 0.07f && nextComp >= 0.35f &&
        alignedW < 0.45f * std::fabs(cmdWz)) {
        const float missingDeg = (cmdWz - curAngVelRad.Z) * kRadDeg * safeDt;
        const float maxStepDeg = std::max(0.50f, p.maxYawRateDeg * safeDt * 1.10f);
        res.needKinematicYawAssist = true;
        res.kinematicYawStepDeg    = ClampF(missingDeg, -maxStepDeg, maxStepDeg);
    }
    return res;
}

// ---------------------------------------------------------------------------
// Requirement C: Tank Front-Armor Threat Facing Kernels
// ---------------------------------------------------------------------------
PrimaryThreatResult ResolvePrimaryThreatYaw(const PrimaryThreatInput& in) {
    PrimaryThreatResult out{};
    auto yawTo = [&](const FVector& pt, float minDistSq) -> bool {
        const float dx = pt.X - in.tankPos.X;
        const float dy = pt.Y - in.tankPos.Y;
        if (dx * dx + dy * dy < minDistSq) return false;
        out.threatYawDeg = std::atan2(dy, dx) * kRadDeg;
        out.valid        = true;
        return true;
    };

    // 1. Enemy Tank (strictly skipped when TankIgnoreArmor == true!)
    if (!in.tankIgnoreArmor && in.hasEnemyTank && yawTo(in.enemyTankPos, 2500.0f)) {
        out.source = PrimaryThreatSource::EnemyTank;
        return out;
    }

    // 2. Enemy AT Soldier / Recent Incoming Damage Bearing
    //    Close AT ambush (<60m) takes direct bearing; otherwise recent incoming damage bearing or AT soldier!
    if (in.hasEnemyAt && (!in.hasRecentDamage || Dist2D(in.tankPos, in.enemyAtPos) <= 6000.0f) &&
        yawTo(in.enemyAtPos, 2500.0f)) {
        out.source = PrimaryThreatSource::EnemyAntiTank;
        return out;
    }
    if (in.hasRecentDamage && std::isfinite(in.recentDamageYawDeg)) {
        out.valid        = true;
        out.threatYawDeg = WrapDeg(in.recentDamageYawDeg);
        out.source       = PrimaryThreatSource::IncomingDamage;
        return out;
    }
    if (in.hasEnemyAt && yawTo(in.enemyAtPos, 2500.0f)) {
        out.source = PrimaryThreatSource::EnemyAntiTank;
        return out;
    }

    // 3. Active HE Target / InfantryFireRequest
    if (in.hasActiveHe && yawTo(in.activeHePos, 40000.0f)) {
        out.source = PrimaryThreatSource::ActiveHeTarget;
        return out;
    }
    if (in.hasInfFireReq && yawTo(in.infFireReqPos, 40000.0f)) {
        out.source = PrimaryThreatSource::InfantryFireReq;
        return out;
    }

    // 4. Watch Axis (bb.watchPos / bb.objPos)
    if (in.hasWatchPos) {
        if (!yawTo(in.watchPos, 160000.0f)) {
            out.valid        = true;
            out.threatYawDeg = WrapDeg(in.watchYawDeg);
        }
        out.source = PrimaryThreatSource::WatchAxis;
        return out;
    }
    if (in.hasObjPos && yawTo(in.objPos, 160000.0f)) {
        out.source = PrimaryThreatSource::WatchAxis;
        return out;
    }
    return out;
}

FrontArmorAlignResult EvaluateFrontArmorAlignment(const FrontArmorAlignInput& in) {
    FrontArmorAlignResult out{};
    out.goalYawDeg = in.hullYawDeg;

    const float minNormZ = in.forcedCasemateAlign ? 0.65f : 0.72f;
    if (in.groundNormZ < minNormZ) return out;

    // Casemate / limited-yaw SPG alignment (points hull directly on target/watch bearing)
    if (in.forcedCasemateAlign || in.isCasemateSpg) {
        const bool  hasTgt = in.forcedCasemateAlign || in.threat.valid;
        if (!hasTgt) return out;
        const float tgtYaw = in.forcedCasemateAlign ? in.forcedCasemateYaw : in.threat.threatYawDeg;
        const float err    = std::fabs(WrapDeg(in.hullYawDeg - tgtYaw));
        out.frontAlignErrDeg = err;
        out.goalYawDeg       = tgtYaw;
        const float startThresh  = in.forcedCasemateAlign
            ? ClampF(in.casemateYawLimDeg * 0.45f, 1.5f, 8.0f)
            : ClampF(in.casemateYawLimDeg - 2.0f, 2.0f, 15.0f);
        const float settleThresh = ClampF(in.casemateYawLimDeg * 0.40f, 1.2f, 7.0f);
        out.wantPivot = in.currentlyAligning ? (err > settleThresh) : (err > startThresh);
        return out;
    }

    if (!in.threat.valid) return out;

    const float threatYaw = in.threat.threatYawDeg;
    const float rawErr    = std::fabs(WrapDeg(in.hullYawDeg - threatYaw));
    out.frontAlignErrDeg  = rawErr;

    // Optional +-15 deg slight diamond angle vs enemy AP armor (always inside +-20 deg frontal arc!)
    float desiredGoal = threatYaw;
    if (in.threat.source == PrimaryThreatSource::EnemyTank) {
        const float candPlus  = WrapDeg(threatYaw + 15.0f);
        const float candMinus = WrapDeg(threatYaw - 15.0f);
        desiredGoal = (std::fabs(WrapDeg(candPlus - in.hullYawDeg)) <= std::fabs(WrapDeg(candMinus - in.hullYawDeg)))
            ? candPlus : candMinus;
    }
    if (in.currentlyAligning && std::fabs(WrapDeg(in.curAlignGoalYawDeg - threatYaw)) <= 16.0f) {
        desiredGoal = in.curAlignGoalYawDeg;
    }
    out.goalYawDeg = desiredGoal;

    const float goalErr = std::fabs(WrapDeg(in.hullYawDeg - desiredGoal));

    // Round 3 Hull-Lock (Zero Wobble While Firing):
    //   Once aligned at anchor/engage (or actively firing HE/AP), lock the hull rock-steady for 14s!
    //   NEVER twist the hull during HE reloads or for infantry movement!
    //   ONLY unlock if an Enemy Tank or real Incoming Damage bearing is > 55 deg off bow
    //   (and never interrupt an immediately ready shot!).
    const bool isMajorArmorThreat = (in.threat.source == PrimaryThreatSource::EnemyTank) ||
                                    (in.threat.source == PrimaryThreatSource::IncomingDamage);

    if (in.hullLocked || in.isFiringHe || in.isFiringAp) {
        if (!isMajorArmorThreat) {
            out.wantPivot  = false;
            out.settledNow = !in.hullLocked;
            return out;
        }
        if ((in.isFiringAp || in.isFiringHe) && !in.mainCannonInReload) {
            out.wantPivot = false;
            return out;
        }
        if (in.currentlyAligning) {
            out.wantPivot  = (rawErr > 20.0f && goalErr > 6.0f);
            out.settledNow = !out.wantPivot;
        } else {
            out.wantPivot = (rawErr > kHullUnlockArmorErrDeg);
        }
        return out;
    }

    // Initial one-time alignment on Anchor arrival (+-22 deg -> once settled, caller enters 14s HullLocked!)
    if (in.currentlyAligning) {
        out.wantPivot = (goalErr > 6.0f) && (rawErr > 20.0f || in.threat.source == PrimaryThreatSource::EnemyTank);
        if (rawErr <= 20.0f && goalErr <= 6.0f) out.wantPivot = false;
    } else {
        out.wantPivot = (rawErr > 22.0f);
    }
    out.settledNow = !out.wantPivot;
    return out;
}

} // namespace HLLTank
