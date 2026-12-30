#pragma once

#include <cstdint>
#include "ai_significance.h"

namespace HLLAI {

struct Config {
    float sightRangeMarchCm   = 11500.0f; // 115m march rifle engagement range
    float sightRangeDefendCm  = 13500.0f; // 135m defend/hold rifle engagement range
    float holdRadiusCm        = 1650.0f;  // Strongpoint black-circle CQB sweep radius
    float spreadScale         = 1.0f;     // Aim spread multiplier
    float difficulty          = 1.40f;    // Default 140% (tunable 40%~300% in F8 panel)
    float botFireRateScale    = 1.0f;     // AI trigger/suppression cadence multiplier (0.25..3.0, from BotFireRate=25..300)
    int   autoBurstIntervalSec = 4;       // Full-auto & MG burst pause interval in seconds (0=sustained continuous, 1..10=tactical burst centered on N sec [N-1..N+1], default 4)
    float playerSpeedScale    = 1.0f;     // Human-only speed multiplier (0.5..3.0, default 1.0)
    int   botHealth           = 100;
    int   ammoMode            = 1;        // 0 finite, 1 reserve, 2 magazine
    int   botAmmoMode         = 1;        // 0 finite vanilla, 1 infinite reserve + reload [default], 2 infinite clip [no reload]
    int   atAmmoMode          = 1;        // 0 finite vanilla reserve, 1 infinite reserve + reload [default], 2 infinite clip [legacy]
    bool  forbidAiAtWeapons   = false;    // Forbid AI AT bots from using AT rocket launchers & AT rifles (solo.ini ForbidAiAtWeapons)
    int   tankSpawnDistM      = 360;      // 150..600m tank spawn standoff distance
    bool  enableOffFlankGR    = true;     // Offensive stalemate auto Red-Zone flank GR trigger
    int   offFlankGrSec       = 300;      // Offensive stalemate flank GR activation delay (30..900s, default 300s = 5 min)
    int   flankGrTestDelaySec = 0;        // 0 = use offFlankGrSec (30..900s); >0 = QA override seconds
    bool  enableDefSpGrRespawn = true;    // Strongpoint defender GR auto-rebuild after loss & retake (solo.ini DefSpGrRespawn)
    int   defSpGrRespawnSec   = 120;      // Min survival window before rebuilt GR triggers (30..900s, default 120s)
    bool  enableMgSupport     = true;     // MG suppression support while friendlies push strongpoint
    bool  enableFragGrenades  = true;     // Close-range tactical frag grenades
    bool  enableDispersion    = true;     // Squad & individual dispersion (attack/defense)
    uint8_t zombieTeam        = 0;        // Zombie Mod: 0=Off, 1=Team1(Axis) Zombies, 2=Team2(Allies) Zombies
    float zombieSpeedScale    = 1.25f;    // Zombie sprint speed multiplier (0.80..2.00, solo.ini ZombieSpeedPct=80..200)
    float zombieCapMult       = 2.50f;    // Zombie capture rate multiplier (1.0..5.0, solo.ini ZombieCapMult=100..500)
    bool  enabled             = true;
    HLLSig::PerfSettings perf = HLLSig::MakePresetPerfSettings(2); // Default: Preset 2 (Recommended Balanced)
    uint32_t perfVersion      = 1;        // Incremented whenever `perf` changes -> triggers immediate bot-wide re-apply
};

// Verify all AI engine binary signatures at DLL startup; returns false if mismatch.
bool Init(uintptr_t gameBase, void (*logFn)(const char*, ...));

// Reset all runtime state (map transitions, match end, uninstall).
void Reset();

// Called every frame from Hook_GameStateTick on ListenServer (NM_ListenServer == 2).
void Tick(void* gameState, float deltaSeconds);

// Guard hook helper for UShooterCharacterMovement::SetMovementMode:
// Returns true if we should block setting MOVE_None (0) on a living AI bot.
bool ShouldBlockMoveNone(void* moveComp, uint8_t newMode);

// Guard hook helper for AShooterBot::OnMovementModeChanged:
// Ensures FallDamageCurve (+0xFB0) is NEVER dereferenced as null on landing (prevents 0x000000A8 crash).
void GuardBotOnMovementModeChanged(void* botPawn);

// Post-Tick animation fidelity hook for AShooterBot::Tick (runs AFTER AShooterCharacter::Tick 0x00BED691):
// Defeats the 50m URO overwrite on Mesh/HeadMesh/Weapon3P and keeps MovementMode synced to AnimInstance.
void PostBotTick(void* botPawn);

// Corpse ragdoll / dismemberment mesh restorer (runs immediately after TakeDamage & on dead Tick):
// Forces LOD0 (1) on dismembered GoreMesh (prevents LOD2/LOD3 seam-welding limb stretch at any distance),
// restores Auto LOD (0) on intact ragdolls, and resets VisAnimOpt/TickInterval/URO/PauseFlags for instant refresh.
void RestoreCorpseMeshForRagdoll(void* botPawn);

// Teleport a freshly deployed pawn onto walkable ground next to `pos` (spawn actor location).
// Uses native UWorld::LineTraceSingleByChannel + AActor::K2_SetActorLocation(bTeleport). Returns true on success.
bool PlaceActorNear(void* actor, const float* pos, int attempt);

// Live configuration handle (for future panel / tuning).
Config& GetConfig();

// ---------------------------------------------------------------------------
// Pure Offline-Testable Rules & State Machines (Reqs 2, 3, 4a, 4b, 5)
// ---------------------------------------------------------------------------
namespace detail {
inline bool ContainsAsciiCI(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    for (const char* p = hay; *p; ++p) {
        const char* a = p;
        const char* b = needle;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a + 32) : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b + 32) : *b;
            if (ca != cb) break;
            ++a; ++b;
        }
        if (*b == '\0') return true;
    }
    return false;
}
} // namespace detail

// Req 2: Forbid AI AT bots from equipping/firing AT rocket launchers & AT rifles.
inline bool ShouldBlockBotAtWeapon(bool forbidAiAtWeapons, bool isAtLauncher, bool isAtRifle) {
    return forbidAiAtWeapons && (isAtLauncher || isAtRifle);
}

// Req 3: Player-occupied tank / SPG / recon vehicle invincibility gate.
inline bool ShouldNullifyPlayerTankDamage(bool playerTankGod, bool isTankOrRecon, bool humanInside) {
    return playerTankGod && isTankOrRecon && humanInside;
}

// Req 4a: Defender Strongpoint Black-Circle GR Auto-Respawn State Machine.
//   Arms once a friendly GR was observed on the defending strongpoint (after 12s settle).
//   When that GR is lost, tracks elapsed time; cancels immediately on sector capture/flip,
//   toggle OFF, or a friendly GR reappearing. Once elapsed >= windowSec (attackers failed
//   to cap within the window) AND defenders reclaim & hold the black circle for >= 3.0s,
//   Step() returns true (rate-limited by 30s retry cooldown until the GR appears).
struct DefGrRespawnInput {
    bool    enabled         = true;
    float   windowSec       = 120.0f;
    uint8_t defSector       = 255;
    bool    hasDefSector    = false;
    float   defSectorAgeSec = 0.0f;
    bool    hasDefCircleGr  = false;
    int32_t defInCircle     = 0;
    int32_t atkInDefCircle  = 0;
    float   ownPower        = 0.0f;
    float   enemyPower      = 0.0f;
    float   enemyProg       = 0.0f;
    float   prevEnemyProg   = 0.0f;
    float   now             = 0.0f;
};

struct DefGrRespawnTracker {
    static constexpr float kSettleSec        = 12.0f;
    static constexpr float kReclaimHoldSec   = 3.0f;
    static constexpr float kRetryCooldownSec = 30.0f;

    uint8_t trackedSector  = 255;
    bool    seenDefGr      = false;
    bool    grLostPending  = false;
    float   grLostAt       = -1.0f;
    float   reclaimHoldSec = 0.0f;
    float   nextRetryAt    = 0.0f;
    float   lastStepAt     = -1.0f;

    void Reset() {
        trackedSector  = 255;
        seenDefGr      = false;
        grLostPending  = false;
        grLostAt       = -1.0f;
        reclaimHoldSec = 0.0f;
        nextRetryAt    = 0.0f;
        lastStepAt     = -1.0f;
    }

    static bool IsCircleReclaimed(const DefGrRespawnInput& in) {
        if (in.defInCircle < 1) return false;
        if (in.enemyProg > in.prevEnemyProg + 0.005f) return false;
        if (in.atkInDefCircle <= 0) {
            return in.ownPower >= in.enemyPower;
        }
        return (in.defInCircle > in.atkInDefCircle) &&
               (in.ownPower > in.enemyPower) &&
               (in.enemyProg < 0.10f);
    }

    bool Step(const DefGrRespawnInput& in) {
        if (!in.hasDefSector || in.defSector == 255) {
            Reset();
            return false;
        }
        if (trackedSector != in.defSector) {
            Reset();
            trackedSector = in.defSector;
            lastStepAt    = in.now;
        }
        float dt = (lastStepAt < 0.0f) ? 0.0f : (in.now - lastStepAt);
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 3.0f) dt = 3.0f;
        lastStepAt = in.now;

        if (!in.enabled) {
            if (in.hasDefCircleGr) seenDefGr = true;
            grLostPending  = false;
            grLostAt       = -1.0f;
            reclaimHoldSec = 0.0f;
            nextRetryAt    = 0.0f;
            return false;
        }

        if (in.hasDefCircleGr) {
            seenDefGr      = true;
            grLostPending  = false;
            grLostAt       = -1.0f;
            reclaimHoldSec = 0.0f;
            nextRetryAt    = 0.0f;
            return false;
        }

        if (!grLostPending) {
            if (seenDefGr && in.defSectorAgeSec >= kSettleSec) {
                grLostPending  = true;
                grLostAt       = in.now;
                reclaimHoldSec = 0.0f;
                nextRetryAt    = 0.0f;
            }
            return false;
        }

        float winSec = in.windowSec;
        if (winSec < 30.0f) winSec = 30.0f;
        if (winSec > 900.0f) winSec = 900.0f;

        if (IsCircleReclaimed(in)) {
            reclaimHoldSec += dt;
        } else {
            reclaimHoldSec = 0.0f;
        }

        const float elapsed = in.now - grLostAt;
        if (elapsed >= winSec && reclaimHoldSec >= kReclaimHoldSec && in.now >= nextRetryAt) {
            nextRetryAt    = in.now + kRetryCooldownSec;
            reclaimHoldSec = 0.0f;
            return true;
        }
        return false;
    }
};

// Req 4b / Req 1a: Garrison bombing / artillery / tank-shell destruction policy & token classifier.
// AllowBombTankDestroyGR applies ONLY to defending team's strongpoint (black-circle) GRs.
// ALL attacking GRs (atk1/atk2/atk_flank/Offensive attacker GRs) and non-black-circle GRs
// (def_rear/def_mid) are ALWAYS immune to bombing/artillery/tank/SPG shells (infantry-only dismantle).
enum class GarrisonDamageAction : uint8_t {
    PassThrough         = 0,
    Block               = 1,
    AllowOverrideToDft3 = 2,
};

struct SectorStrongpointSnapshot {
    bool    inPlay         = false;
    uint8_t owningTeam     = 0;       // 1=Axis, 2=Allies
    uint8_t capturableMask = 0;       // sec[0x0D]: bit0=Axis can cap, bit1=Allies can cap
    float   posX           = 0.0f;
    float   posY           = 0.0f;
    float   radiusCm       = 5500.0f; // Vanilla strongpoint black-circle radius (~50-55m)
};

inline bool IsGarrisonDefendingStrongpointBlackCircle(
    uint8_t grTeam, float grX, float grY,
    uint8_t offensiveAttackerTeam,
    const SectorStrongpointSnapshot* sectors, int sectorCount,
    float marginCm = 1500.0f) {
    if ((grTeam != 1u && grTeam != 2u) || !sectors || sectorCount <= 0) return false;
    // On Offensive, the attacking team's GRs (atk1/atk2/atk_flank/atk_cap) are NEVER defending strongpoint GRs.
    if ((offensiveAttackerTeam == 1u || offensiveAttackerTeam == 2u) && grTeam == offensiveAttackerTeam) {
        return false;
    }
    const float safeMargin = (marginCm >= 0.0f) ? marginCm : 0.0f;
    for (int i = 0; i < sectorCount; ++i) {
        const SectorStrongpointSnapshot& s = sectors[i];
        if (!s.inPlay || s.owningTeam != grTeam) continue;
        const float baseRad = (s.radiusCm > 5500.0f) ? s.radiusCm : 5500.0f;
        const float maxDist = baseRad + safeMargin;
        const float dx = grX - s.posX;
        const float dy = grY - s.posY;
        if ((dx * dx + dy * dy) <= (maxDist * maxDist)) {
            return true;
        }
    }
    return false;
}

// Pure offline-testable bot locomotion-to-facing alignment guard:
// Ensures legs/pelvis (ActorRotation = bodyYaw) and upper-body/head/face (ControlRotation = aimYaw)
// stay tightly aligned with movement velocity (travelYaw) whenever sprinting or jogging so bots NEVER
// crab-run sideways or look away from their running direction.
struct BotMovingAlignmentOut {
    float bodyYawRad = 0.0f;
    float aimYawRad  = 0.0f;
};

inline float WrapAngleRadInline(float a) {
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr float kPi    = 3.14159265358979323846f;
    while (a >  kPi) a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
}

inline BotMovingAlignmentOut ClampBotMovingFacing(
    float travelYawRad, bool isRunning, float speedCms, bool activeFiringOrAds,
    float bodyYawRad, float aimYawRad) {
    auto clampF = [](float v, float lo, float hi) { return (v < lo) ? lo : (v > hi ? hi : v); };
    float maxBodyOff = 0.22f; // ~12.6 deg default slow walk
    float maxAimTwist = 0.22f;
    if (isRunning) {
        // Sprint: lock both pelvis and upper-body/head tightly forward along running velocity (<= ~4.5 deg!)
        maxBodyOff  = 0.08f;
        maxAimTwist = 0.08f;
    } else if (!activeFiringOrAds) {
        if (speedCms > 135.0f) {
            // Fast jog / transit: legs and face stay aligned tightly forward (<= ~8 deg each!)
            maxBodyOff  = 0.14f;
            maxAimTwist = 0.14f;
        } else {
            maxBodyOff  = 0.22f;
            maxAimTwist = 0.22f;
        }
    } else {
        if (speedCms > 145.0f) {
            // Moving fast while briefly aiming: keep body & face closely forward until slowed down!
            maxBodyOff  = 0.20f;
            maxAimTwist = 0.20f;
        } else {
            // Slow deliberate tactical combat walk/strafe (<= 145 cm/s): natural upper-body aim offset
            maxBodyOff  = 0.42f; // ~24 deg
            maxAimTwist = 0.42f; // ~24 deg (combined max ~48 deg, zero sideways crab-running!)
        }
    }
    const float bodyOff = WrapAngleRadInline(bodyYawRad - travelYawRad);
    if (bodyOff > maxBodyOff || bodyOff < -maxBodyOff) {
        bodyYawRad = WrapAngleRadInline(travelYawRad + clampF(bodyOff, -maxBodyOff, maxBodyOff));
    }
    const float aimTwist = WrapAngleRadInline(aimYawRad - bodyYawRad);
    if (aimTwist > maxAimTwist || aimTwist < -maxAimTwist) {
        aimYawRad = WrapAngleRadInline(bodyYawRad + clampF(aimTwist, -maxAimTwist, maxAimTwist));
    }
    return { bodyYawRad, aimYawRad };
}

inline GarrisonDamageAction EvaluateGarrisonDamagePolicy(
    bool allowBombTankDestroyGr, bool isGarrison, bool isBombOrTankDamage, uint8_t curDft,
    bool isDefenderStrongpointGr = true) {
    (void)curDft;
    if (!isGarrison || !isBombOrTankDamage) return GarrisonDamageAction::PassThrough;
    if (!isDefenderStrongpointGr) return GarrisonDamageAction::Block;
    return allowBombTankDestroyGr ? GarrisonDamageAction::AllowOverrideToDft3 : GarrisonDamageAction::Block;
}

// Req 2: Unrestricted player team switching policy (FreeTeamSwitch).
struct TeamSwitchPolicy {
    bool    allowSwitch               = false;
    bool    clearCooldown             = false;
    bool    disableAutoBalance        = false;
    uint8_t targetMaxPlayers          = 100u;
    uint8_t targetAutoBalanceThreshold = 2u;
};

inline TeamSwitchPolicy EvaluateTeamSwitchPolicy(bool freeTeamSwitchEnabled) {
    TeamSwitchPolicy pol{};
    if (freeTeamSwitchEnabled) {
        pol.allowSwitch                = true;
        pol.clearCooldown              = true;
        pol.disableAutoBalance         = true;
        pol.targetMaxPlayers           = 254u; // half = 127 >= max solo bot count (100/side)
        pol.targetAutoBalanceThreshold = 255u;
    }
    return pol;
}

// Req 3: Player zero-supply, ultra-fast, unlimited build policy (InstantFreeBuild).
struct PlayerBuildPolicy {
    bool     enabled                 = false;
    int32_t  suppliesCost            = 0;
    uint8_t  maxDeployedPerPlayer    = 255u; // < 255 avoids bReplaceOldestItem deletion
    uint8_t  maxDeployedPerTeam      = 255u; // < 255 works across Garrison (8) & Nodes (3)
    float    minSpacingCm            = 0.0f; // Removes same-structure spacing blocks (+0x548)
    float    placementDurationCapSec = 0.25f;
    float    hammerTickRateSec       = 0.15f;
    uint16_t hammerWorkPerTick       = 1000u;
    float    hammerSalvageTimeSec    = 1.0f;
};

inline PlayerBuildPolicy EvaluatePlayerBuildPolicy(bool instantFreeBuildEnabled) {
    PlayerBuildPolicy pol{};
    pol.enabled = instantFreeBuildEnabled;
    if (!instantFreeBuildEnabled) {
        pol.maxDeployedPerPlayer    = 1u;
        pol.maxDeployedPerTeam      = 8u;
        pol.placementDurationCapSec = 4.0f;
        pol.hammerTickRateSec       = 1.0f;
        pol.hammerWorkPerTick       = 1u;
        pol.hammerSalvageTimeSec    = 10.0f;
    }
    return pol;
}

inline float ComputeEffectivePlacementDuration(bool instantFreeBuildEnabled, float vanillaSec) {
    if (!instantFreeBuildEnabled) return vanillaSec;
    if (!(vanillaSec > 0.0f)) return vanillaSec;
    return (vanillaSec > 0.25f) ? 0.25f : vanillaSec;
}

// Req 5: Unrestricted satchel surface placement predicate (FreeSatchelPlace).
// Rejects empty sky (placementType == 0 && !hasSurfaceHit) while accepting any solid hit surface
// (Type 1 = AttachToComponent on walls/ceilings/vehicles/props/terrain, Type 2 = Ground/World).
inline bool ShouldAllowUnrestrictedSatchelSurface(
    bool freeSatchelPlaceEnabled, uint8_t placementType, bool hasSurfaceHit) {
    if (!freeSatchelPlaceEnabled) return false;
    return (placementType == 1u) || (placementType == 2u) || hasSurfaceHit;
}

inline bool IsBombingOrTankDamageToken(const char* nm) {
    if (!nm || !nm[0]) return false;
    // Explicitly exclude infantry AT rockets, AT rifles, satchels, mines, grenades, and smoke shells
    if (detail::ContainsAsciiCI(nm, "smoke") ||
        detail::ContainsAsciiCI(nm, "bazooka") ||
        detail::ContainsAsciiCI(nm, "panzerschreck") ||
        detail::ContainsAsciiCI(nm, "panzershreck") ||
        detail::ContainsAsciiCI(nm, "piat") ||
        detail::ContainsAsciiCI(nm, "panzerfaust") ||
        detail::ContainsAsciiCI(nm, "ptrs") ||
        detail::ContainsAsciiCI(nm, "boys") ||
        detail::ContainsAsciiCI(nm, "satchel") ||
        detail::ContainsAsciiCI(nm, "mine") ||
        detail::ContainsAsciiCI(nm, "grenade") ||
        detail::ContainsAsciiCI(nm, "frag") ||
        detail::ContainsAsciiCI(nm, "molotov") ||
        detail::ContainsAsciiCI(nm, "flame") ||
        detail::ContainsAsciiCI(nm, "strafe") ||
        detail::ContainsAsciiCI(nm, "strafing")) {
        return false;
    }
    return detail::ContainsAsciiCI(nm, "bombing") ||
           detail::ContainsAsciiCI(nm, "bomb") ||
           detail::ContainsAsciiCI(nm, "divebomber") ||
           detail::ContainsAsciiCI(nm, "precision") ||
           detail::ContainsAsciiCI(nm, "stuka") ||
           detail::ContainsAsciiCI(nm, "p47") ||
           detail::ContainsAsciiCI(nm, "katyusha") ||
           detail::ContainsAsciiCI(nm, "howitzer") ||
           detail::ContainsAsciiCI(nm, "artillery") ||
           detail::ContainsAsciiCI(nm, "airstrike") ||
           detail::ContainsAsciiCI(nm, "spa_") ||
           detail::ContainsAsciiCI(nm, "tank") ||
           detail::ContainsAsciiCI(nm, "cannon") ||
           detail::ContainsAsciiCI(nm, "brummbar") ||
           detail::ContainsAsciiCI(nm, "bishop") ||
           detail::ContainsAsciiCI(nm, "avre") ||
           detail::ContainsAsciiCI(nm, "petard") ||
           detail::ContainsAsciiCI(nm, "105mm") ||
           detail::ContainsAsciiCI(nm, "152mm") ||
           detail::ContainsAsciiCI(nm, "88mm") ||
           detail::ContainsAsciiCI(nm, "76mm") ||
           detail::ContainsAsciiCI(nm, "75mm") ||
           detail::ContainsAsciiCI(nm, "50mm") ||
           detail::ContainsAsciiCI(nm, "37mm") ||
           detail::ContainsAsciiCI(nm, "20mm") ||
           detail::ContainsAsciiCI(nm, "shell_ap") ||
           detail::ContainsAsciiCI(nm, "shell_he") ||
           detail::ContainsAsciiCI(nm, "ap_shell") ||
           detail::ContainsAsciiCI(nm, "he_shell") ||
           detail::ContainsAsciiCI(nm, "armour");
}

// Req 5: Player tank shell ammo modes (0=Finite, 1=InfReserve+Reload, 2=InfAmmo+NoReload).
inline int NormalizeTankAmmoMode(int rawMode) {
    if (rawMode < 0) return 0;
    if (rawMode > 2) return 2;
    return rawMode;
}

inline int32_t ComputeTankReserveTarget(int mode, int32_t curCount, int32_t maxSeenCount) {
    const int m = NormalizeTankAmmoMode(mode);
    if (m == 0) return curCount;
    const int32_t target = (maxSeenCount > 0) ? maxSeenCount : 30;
    return (curCount < target) ? target : curCount;
}

inline uint8_t ComputeNoReloadPreFireLoaded(int mode, uint8_t curLoaded) {
    if (NormalizeTankAmmoMode(mode) != 2) return curLoaded;
    return (curLoaded > 0u && curLoaded < 255u) ? static_cast<uint8_t>(curLoaded + 1u) : curLoaded;
}

// Zombie Mod: pure offline-testable helpers (team resolution, spread-out charge fan, target distribution, cap boost)
inline uint8_t NormalizeZombieTeam(int rawTeam) {
    return (rawTeam == 1 || rawTeam == 2) ? static_cast<uint8_t>(rawTeam) : 0u;
}

inline bool IsZombieTeamEnabled(uint8_t zombieTeam, uint8_t team) {
    return (zombieTeam == 1u || zombieTeam == 2u) && (team == zombieTeam);
}

inline float ComputeZombieTargetScore(float distCm, int existingClaimers) {
    // Distribute swarming zombies across multiple nearby humans (avoids 30-zombie conga line onto 1 target)
    const int capped = (existingClaimers < 0) ? 0 : ((existingClaimers > 12) ? 12 : existingClaimers);
    return distCm + static_cast<float>(capped) * 650.0f;
}

inline float ComputeZombieLaneOffsetCm(uint8_t brainSlot, float distToGoalCm) {
    // Spread zombies across a wide +-48m wave while rushing >45m away, tapering smoothly as they hit the circle
    const float slotFrac = (static_cast<float>(brainSlot % 13u) / 6.0f) - 1.0f; // [-1.0 .. +1.0]
    if (distToGoalCm <= 3200.0f) return 0.0f;
    const float ramp = (distToGoalCm >= 9500.0f) ? 1.0f : ((distToGoalCm - 3200.0f) / 6300.0f);
    return slotFrac * 4800.0f * ramp;
}

inline float ComputeZombieCaptureBoostedProgress(float prevProg, float curProg, float mult) {
    if (mult <= 1.001f || curProg <= prevProg + 1e-6f) return curProg;
    const float delta = curProg - prevProg;
    if (delta >= 0.12f) return curProg; // Ignore sector jump/reset
    const float boosted = curProg + delta * (mult - 1.0f);
    return (boosted > 0.99999f) ? 0.99999f : boosted;
}

// Shared read-only battlefield queries for HLLTank (avoids duplicate sector/infantry scans).
struct InfantryCluster {
    float   x = 0.0f, y = 0.0f, z = 0.0f;
    uint8_t team  = 0;
    int32_t count = 0;
};
enum class AtkPlaybook : uint8_t {
    MassedWave      = 0, // Stage & gather outside objective, then synchronized surge
    FireAndManeuver = 1, // Base-of-fire suppression squads + flank assault squads
    ArmorSpearhead  = 2, // Infantry escort friendly attacking tank on wings/rear-flanks
    MultiAxisPincer = 3, // Multi-lane split pressure + enemy GR hunt
};

enum class DefPlaybook : uint8_t {
    ForwardScreen      = 0, // 4-layer forward defense-in-depth (55-115m out along enemyApproachDir)
    ArmorAnchorDefense = 1, // Infantry screen defending tank's forward-flanks (25-60m)
    ActiveCounterPush  = 2, // Strike squads push 90-160m outward to disrupt staging & dismantle enemy GRs
    DispersedElastic   = 3, // Post-impact lateral scatter & regroup after actual enemy bombing/heavy casualties
};

enum class FireIntentKind : uint8_t {
    None               = 0,
    PrepAssault        = 1,
    ClearForwardScreen = 2,
    EmergencyDefend    = 3,
    DisruptStaging     = 4,
    EliminateArmor     = 5,
    Opportunistic      = 6,
};

struct CommanderFireIntent {
    FireIntentKind kind             = FireIntentKind::None;
    uint8_t        preferredStrike  = 0; // 1=BombingRun, 2=ArtilleryBarrage, 3=PrecisionStrike, 4=StrafingRun
    uint8_t        fallbackStrike   = 0;
    float          urgency          = 0.0f; // 0..1
    bool           hasFocus         = false;
    float          focusPos[3]      = {0.0f, 0.0f, 0.0f};
    float          focusRadiusCm    = 8000.0f;
    bool           allowDangerClose = false; // Relax bot-only FF ratio during EmergencyDefend (NEVER human FF!)
};

struct AirStrikeNotice {
    uint8_t team          = 0;
    uint8_t strikeKind    = 0; // 1=Bomb, 2=Arty, 3=Precision, 4=Strafe
    float   centerX       = 0.0f;
    float   centerY       = 0.0f;
    float   yawRad        = 0.0f;
    float   halfLenCm     = 8500.0f;
    float   halfWidthCm   = 2200.0f;
    float   orderedAt     = 0.0f;
    float   impactStartAt = 0.0f;
    float   impactEndAt   = 0.0f;
};

struct TeamBattleIntel {
    bool    valid               = false;
    bool    isOffensive         = false;
    uint8_t activeObjSector     = 255;
    uint8_t defSector           = 255;
    uint8_t atkSector           = 255;
    float   objPos[3]           = {0.0f, 0.0f, 0.0f};
    float   defPos[3]           = {0.0f, 0.0f, 0.0f};
    bool    hasOwnHQ            = false;
    float   ownHQPos[3]         = {0.0f, 0.0f, 0.0f};
    float   enemyApproachPos[3] = {0.0f, 0.0f, 0.0f};
    float   enemyApproachYawDeg = 0.0f;
    int     mainPushLane        = 0;
    bool    defUrgent           = false;
    bool    atkCharge           = false;
    uint8_t defAlertLevel       = 0; // 0=Normal, 1=Contested, 2=Critical
    uint8_t atkPlaybook         = 0; // AtkPlaybook
    uint8_t defPlaybook         = 0; // DefPlaybook
    bool    wantArmorSpearhead  = false;
    bool    wantArmorDefense    = false;
    // Tank Battle Mode sector-grid bounds & match momentum
    bool    hasObjGridCenter    = false;
    float   objGridCenter[2]    = {0.0f, 0.0f};
    float   objSectorHalfCm     = 20000.0f;
    bool    hasObjStripBounds   = false;
    float   frontAxis[2]        = {1.0f, 0.0f}; // unit vector pointing from own HQ toward enemy HQ
    float   objStripCenter[2]   = {0.0f, 0.0f}; // geometric center of active sector's full playable blue/red row strip
    float   objStripHalfWidthCm = 56000.0f;     // half-width of playable row strip along crossAxis
    int     sectorsOwned[3]     = {0, 0, 0}; // [0]=neutral, [1]=Axis, [2]=Allies
    float   activeEnemyCapProg  = 0.0f;      // enemy progress on our defend sector (0..1)
    float   activeMyCapProg     = 0.0f;      // our progress on attack sector (0..1)
};
struct InfantryFireRequest {
    bool  active    = false;
    float pos[3]    = {}; // Enemy contact position pinning friendly infantry (HE fire request)
    float priority  = 0.0f;
    float expiresAt = 0.0f;
};
struct TankAtHelpRequest {
    bool  active       = false;
    float tankPos[3]   = {};
    float threatPos[3] = {};
    float expiresAt    = 0.0f;
};
TeamBattleIntel     GetTeamBattleIntel(uint8_t team);
CommanderFireIntent GetCommanderFireIntent(uint8_t team);
void                NotifyAirStrikeOrdered(const AirStrikeNotice& notice);
InfantryFireRequest GetInfantryFireRequest(uint8_t team, float now);
void                PostTankAtHelpRequest(uint8_t team, const float tankPos[3], const float threatPos[3], float now);
int  GetGovernorLevel();
void GetSigTierCounts(int outCounts[4]);
int  GetUroEnabledCount();
int  GetInfantryClusters(uint8_t team, InfantryCluster* outClusters, int maxClusters);
int  GetActiveEnemyGarrisons(uint8_t myTeam, float outXY[][2], int maxOut);
bool GetTeamEscortPoint(uint8_t team, float* outPos3);
bool GetTeamObjectivePoint(uint8_t team, float* outPos3, uint8_t* outSectorIdx = nullptr);
bool GetHumanPosition(float* outPos3);
bool IsSmokeBlockingSegment(const float* a3, const float* b3);

// Lightweight stats & overnight KPI telemetry for diagnostics / uninstall log.
struct Stats {
    int64_t ticks           = 0;
    int64_t nativeVaults    = 0;
    int64_t vaultStops      = 0;
    int64_t bypassTriggers  = 0;
    int64_t unstuckFixes    = 0;
    int64_t stuckRedeploys  = 0;
    int64_t navFails        = 0;
    int64_t vaultFails      = 0;
    int64_t zDrops          = 0;
    int64_t animRebinds     = 0;
    int64_t fallbackClimbs  = 0;
    int64_t astarSolves     = 0;
    int64_t shotsTriggered  = 0;
    int64_t moveNoneBlocked = 0;
    int64_t feetFixes       = 0;
    int64_t coverFound      = 0;
    int64_t smokesThrown    = 0;
    int64_t smokeSuppress   = 0;
    int64_t mgSuppShots     = 0;
    int64_t fragsThrown     = 0;
    int64_t fragFriendlyHits= 0;
    int64_t damageHits      = 0;
    int64_t humanNearHits   = 0;
    int64_t reactSamples    = 0;
    double  reactSumSec     = 0.0;
    int64_t combatSamples   = 0;
    int64_t combatStand     = 0;
    int64_t combatCrouch    = 0;
    int64_t combatProne     = 0;
    int64_t combatInCover   = 0;
    int64_t nnSamples       = 0;
    double  nnDistSumCm     = 0.0;
    int64_t clumpEvents     = 0;
    int64_t stanceFlips     = 0;
    int64_t proneExitsTotal = 0;
    int64_t shortProneExits = 0;
    int64_t atShots         = 0;
    int64_t atHits          = 0;
    int64_t atMisses        = 0;
    int64_t atReloads       = 0;
    int64_t botReloads      = 0;
    int64_t botDrySwaps     = 0;
    int64_t defNnSamples    = 0;
    double  defNnDistSumCm  = 0.0;
    int32_t lastAtkInCircle = 0;
    int64_t sqAlignSamples  = 0;
    int64_t sqAligned       = 0;
    int64_t autoSuppShots   = 0;
    int64_t semiShots       = 0;
    int64_t autoShots       = 0;
    int64_t mgBurstCount    = 0;
    int64_t mgBurstRounds   = 0;
    int64_t autoBurstCount  = 0;
    int64_t autoBurstRounds = 0;
    int32_t sectorFlips     = 0;
    float   maxHumanSpdCms  = 0.0f;
    int32_t activeSmokes    = 0;
    int32_t navTiles        = 0;
    int32_t navAgents       = 0;
    int32_t lastActiveBots  = 0;
    uint64_t moonwalkTicks  = 0;
    int64_t zombieSwings    = 0;
    int64_t zombieMeleeHits = 0;
    int64_t zombieMeleeKills= 0;
};
const Stats& GetStats();

} // namespace HLLAI
