#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace HLLSig {

// Verified UE 4.25 offsets in HLL-Win64-Shipping.exe (76,779,008 bytes):
//   - UWorld::TimeSeconds                             = +0x520 (float)
//   - UWorld::DeltaTimeSeconds                        = +0x530 (float)
//   - AActor::PrimaryActorTick.TickInterval           = +0x34  (float; AActor::SetActorTickInterval 0x0230BAC0)
//   - UActorComponent::PrimaryComponentTick.TickInterval = +0x3C (float; UActorComponent::SetComponentTickInterval 0x02438980)
//   - UPrimitiveComponent::LastRenderTimeOnScreen     = +0x27C (float; UPrimitiveComponent::WasRecentlyRendered 0x0246D480)
//   - UCharacterMovementComponent::MaxSimulationTimeStep    = +0x29C (float; FPropertyParams 0x03B6BF38)
//   - UCharacterMovementComponent::MaxSimulationIterations  = +0x2A0 (int32; FPropertyParams 0x03B6BF10)
//   - USkinnedMeshComponent::VisibilityBasedAnimTickOption  = +0x594 (uint8; FPropertyParams 0x03C9D680)
//   - USkinnedMeshComponent::bEnableUpdateRateOptimizations = +0x598 bit 0x02 (SetBitFunc 0x02AFDE90)
//   - USkeletalMeshComponent::bPauseAnims/bNoSkeletonUpdate = +0x70B bits 0x80 | 0x40
//   - AShooterCharacter auxiliary components (verified via FObjectPropertyParams 0x03578000..0x0357B800):
//       FaceAnimComponent (+0x5A8), Mesh_1P (+0x5B8), Inventory (+0x8C0), MapComponent (+0x8D8),
//       VoiceAudioComponent (+0xD20), BreathAudioComponent (+0xD28), DismembermentComponent (+0x10B8),
//       VaultingComponent (+0x1258)
//   - AShooterAIController components (0x03578B38..0x03578B68): BlackboardComp (+0x328), BehaviorComp (+0x330)
//   - AShooterWeapon meshes (0x035B6000..0x035B8800): Mesh_1P (+0x3F8), Mesh3P (+0x400)
//   - UPrimitiveComponent::CastShadow (+0x20B bit 0x08) toggled ONLY via native SetCastShadow (0x02466A30)
//     on state change; USkinnedMeshComponent::SetForcedLOD (0x024B3330, 1-based);
//     UCharacterMovementComponent::bEnablePhysicsInteraction (+0x1F2 bit 0x10) toggled cleanly per profile.
constexpr uintptr_t kOff_World_TimeSeconds         = 0x520;
constexpr uintptr_t kOff_World_DeltaTimeSeconds    = 0x530;
constexpr uintptr_t kOff_Actor_TickCanEverBit      = 0x32;
constexpr uint8_t   kBit_Actor_CanEverTick         = 0x02u;
constexpr uintptr_t kOff_Actor_TickState           = 0x33; // FTickFunction::TickState (0=Disabled, 1=Enabled, 2=CoolingDown)
constexpr uintptr_t kOff_Actor_TickInterval        = 0x34;
constexpr uintptr_t kOff_Comp_TickCanEverBit       = 0x3A;
constexpr uint8_t   kBit_Comp_CanEverTick          = 0x02u;
constexpr uintptr_t kOff_Comp_TickState            = 0x3B; // FTickFunction::TickState (0=Disabled, 1=Enabled, 2=CoolingDown)
constexpr uintptr_t kOff_Comp_TickInterval         = 0x3C;
constexpr uintptr_t kVOff_Comp_SetTickEnabled      = 0x340; // UActorComponent::SetComponentTickEnabled(bool) (verified exec 0x029C5B80)
constexpr uintptr_t kOff_Prim_LastRenderOnScreen   = 0x27C;
constexpr uintptr_t kOff_Prim_CastShadowByte       = 0x20B;
constexpr uint8_t   kBit_Prim_CastShadow           = 0x08u;
constexpr uintptr_t kOff_CMC_PhysInteractionByte   = 0x1F2;
constexpr uint8_t   kBit_CMC_EnablePhysInteraction = 0x10u;
constexpr uintptr_t kOff_CMC_MaxSimTimeStep        = 0x29C;
constexpr uintptr_t kOff_CMC_MaxSimIterations      = 0x2A0;
constexpr uintptr_t kOff_SkinnedMesh_VisAnimOpt    = 0x594;
constexpr uintptr_t kOff_SkinnedMesh_UroByte       = 0x598;
constexpr uint8_t   kBit_SkinnedMesh_EnableURO     = 0x02u;
constexpr uintptr_t kOff_SkelMesh_PauseFlags       = 0x70B;
constexpr uint8_t   kBits_SkelMesh_NoAnimUpdate    = 0x80u | 0x40u;

enum class Tier : uint8_t {
    Tier0_Hero   = 0,
    Tier1_Near   = 1,
    Tier2_Mid    = 2,
    Tier3_FarOff = 3,
};

// Modular, independently tunable performance settings (Presets 0..5 populate defaults; Preset 6 = Custom).
struct PerfSettings {
    int profile       = 2; // 0=Vanilla, 1=Light, 2=Balanced(Rec), 3=Performance, 4=Strong, 5=Extreme, 6=Custom
    int animRate      = 2; // 0=Vanilla 60Hz all, 1=High(60/30/20), 2=Balanced(60/30/20), 3=Perf(60/30/15), 4=Strong(60/25/12.5), 5=Extreme(60/20/10)
    int offscreenCull = 1; // 0=Off (vanilla), 1=On (OnlyTickPoseWhenRendered off-screen)
    int botShadow     = 2; // 0=All On, 1=150m, 2=110m, 3=45m, 4=All Off
    int botLod        = 0; // 0=Auto, 1=Far(T2/T3), 2=MidFar(T1..T3), 3=Aggressive(T0..T3)
    int aiThink       = 2; // 0=Full+PhysOn, 1=Light, 2=Balanced, 3=Perf, 4=Extreme
    int corpseMode    = 1; // 0=Vanilla, 1=5s, 2=3s, 3=2s
    int autoGov       = 0; // 0=Off, 1=On (adaptive FPS governor)

    bool operator==(const PerfSettings& o) const {
        return profile == o.profile && animRate == o.animRate && offscreenCull == o.offscreenCull &&
               botShadow == o.botShadow && botLod == o.botLod && aiThink == o.aiThink &&
               corpseMode == o.corpseMode && autoGov == o.autoGov;
    }
    bool operator!=(const PerfSettings& o) const { return !(*this == o); }
};

inline PerfSettings MakePresetPerfSettings(int profile) {
    const int p = std::clamp(profile, 0, 5);
    switch (p) {
        case 0: return { 0, 0, 0, 0, 0, 0, 0, 0 }; // Vanilla: zero throttling, all shadows/LOD/phys vanilla
        case 1: return { 1, 1, 1, 1, 0, 1, 0, 0 }; // Light: high visual fidelity, off-screen cull only
        case 2: return { 2, 2, 1, 2, 0, 2, 1, 0 }; // Balanced (Recommended): smooth 60/30/20Hz, 110m shadow
        case 3: return { 3, 3, 1, 3, 1, 3, 2, 1 }; // Performance: 100-bot smooth
        case 4: return { 4, 4, 1, 4, 2, 3, 2, 1 }; // Strong: 120-160 bots
        case 5: return { 5, 5, 1, 4, 3, 4, 3, 1 }; // Extreme: max bot count (150-255)
        default: return { 2, 2, 1, 2, 0, 2, 1, 0 };
    }
}

inline float GetCorpseLifespanCap(int corpseMode) {
    switch (corpseMode) {
        case 1:  return 5.0f;
        case 2:  return 3.0f;
        case 3:  return 2.0f;
        default: return 0.0f; // 0 = vanilla (do not shorten)
    }
}

struct AnimProfileSpec {
    float   t0MaxCm;
    float   t1MaxCm;
    float   t2MaxCm;
    int32_t maxT0;
    int32_t maxT1;
    int32_t maxT2;
    uint8_t deathCamTier;       // Tier for rendered bots while human is dead / in deploy map
    float   meshTick[4];        // Body SkeletalMeshComponent TickInterval per tier
    float   attachTick[4];      // HeadMesh & WeaponMesh3P TickInterval per tier
    float   cmcTick[4];         // CharacterMovementComponent TickInterval per tier
    int32_t cmcMaxIter[4];      // MaxSimulationIterations per tier
    float   cmcMaxStep[4];      // MaxSimulationTimeStep per tier
    float   actorTick[4];       // AShooterBot Actor TickInterval per tier
    float   locoPeriod[4];      // C++ locomotion apply cadence (0 = every frame)
    float   visibleT3MeshTick;  // Override mesh tick when Tier 3 bot IS still rendered on screen
    float   visibleT3CmcTick;   // Override CMC tick when Tier 3 bot IS still rendered on screen
};

inline constexpr AnimProfileSpec kAnimProfiles[6] = {
    // 0: Vanilla 60Hz visible body anim — STILL computes true distance/frustum tiers T0..T3 so
    //    PerfAiThink, CMC, ActorTick, HeadMesh, and Loco throttle cleanly while every visible
    //    bot's body Mesh stays 60Hz (0.0f) with URO OFF! (Pure Vanilla Preset 0 with offscreenCull==0
    //    and aiThink==0 overrides non-anim fields back to 0/8 in ResolveTierParams.)
    { 6500.0f, 16000.0f, 28000.0f, 24, 36, 48, 1u,
      { 0.0f,   0.0f,   0.0f,   0.125f },
      { 0.0f,   0.066f, 0.100f, 0.180f },
      { 0.0f,   0.033f, 0.050f, 0.125f },
      { 4,      3,      2,      1      },
      { 0.06f,  0.08f,  0.08f,  0.10f  },
      { 0.0f,   0.025f, 0.040f, 0.075f },
      { 0.0f,   0.020f, 0.033f, 0.080f },
      0.0f, 0.066f },
    // 1: High (60Hz <100m up to 24 | 30Hz 100-250m up to 40 | 20Hz >250m | off-screen 15Hz CMC)
    { 10000.0f, 25000.0f, 45000.0f, 24, 40, 64, 1u,
      { 0.0f,   0.033f, 0.050f, 0.066f },
      { 0.0f,   0.050f, 0.066f, 0.100f },
      { 0.0f,   0.033f, 0.050f, 0.066f },
      { 4,      2,      2,      1      },
      { 0.06f,  0.08f,  0.08f,  0.08f  },
      { 0.0f,   0.016f, 0.033f, 0.050f },
      { 0.0f,   0.0f,   0.016f, 0.033f },
      0.050f, 0.050f },
    // 2: Balanced Recommended (60Hz <65m up to 18 | 30Hz 65-160m up to 28 | 20Hz 160-280m up to 36)
    { 6500.0f, 16000.0f, 28000.0f, 18, 28, 36, 1u,
      { 0.0f,   0.033f, 0.050f, 0.080f },
      { 0.0f,   0.050f, 0.066f, 0.100f },
      { 0.0f,   0.033f, 0.050f, 0.080f },
      { 2,      2,      1,      1      },
      { 0.08f,  0.08f,  0.08f,  0.08f  },
      { 0.0f,   0.016f, 0.033f, 0.050f },
      { 0.0f,   0.0f,   0.025f, 0.040f },
      0.066f, 0.066f },
    // 3: Performance (60Hz <45m up to 12 | 30Hz 45-110m up to 18 | 15Hz 110-220m up to 24)
    { 4500.0f, 11000.0f, 22000.0f, 12, 18, 24, 2u,
      { 0.0f,   0.033f, 0.066f, 0.100f },
      { 0.0f,   0.066f, 0.120f, 0.120f },
      { 0.0f,   0.033f, 0.066f, 0.100f },
      { 2,      2,      1,      1      },
      { 0.08f,  0.08f,  0.08f,  0.08f  },
      { 0.0f,   0.016f, 0.033f, 0.050f },
      { 0.0f,   0.0f,   0.033f, 0.050f },
      0.080f, 0.080f },
    // 4: Strong (60Hz <35m up to 8 | 25Hz 35-85m up to 12 | 12.5Hz 85-170m up to 18)
    { 3500.0f, 8500.0f, 17000.0f, 8, 12, 18, 2u,
      { 0.0f,   0.040f, 0.080f, 0.125f },
      { 0.0f,   0.080f, 0.150f, 0.160f },
      { 0.0f,   0.040f, 0.080f, 0.125f },
      { 2,      1,      1,      1      },
      { 0.08f,  0.08f,  0.08f,  0.10f  },
      { 0.0f,   0.025f, 0.040f, 0.066f },
      { 0.0f,   0.025f, 0.040f, 0.066f },
      0.100f, 0.100f },
    // 5: Extreme (60Hz <25m up to 5 | 20Hz 25-65m up to 8 | 10Hz 65-130m up to 12 | off-screen 6.7Hz)
    { 2500.0f, 6500.0f, 13000.0f, 5, 8, 12, 2u,
      { 0.0f,   0.050f, 0.100f, 0.150f },
      { 0.0f,   0.100f, 0.180f, 0.200f },
      { 0.0f,   0.050f, 0.100f, 0.150f },
      { 2,      1,      1,      1      },
      { 0.08f,  0.10f,  0.10f,  0.10f  },
      { 0.0f,   0.033f, 0.050f, 0.080f },
      { 0.0f,   0.033f, 0.050f, 0.080f },
      0.125f, 0.125f },
};

struct AiThinkSpec {
    bool  disablePhysicsInteraction;
    bool  cullHidden1PMesh;
    float brainPeriod[4];
    float sightCooldownScale[4];
    float ctrlTick[4];
    float weaponTick[4];
    float auxTick[4];
    float vaultTick[4];
    float traceBudgetScale;
    int   traceBudgetMin;
    int   traceBudgetMax;
};

inline constexpr AiThinkSpec kAiThinkSpecs[5] = {
    // 0: Full vanilla (no brain stagger beyond 15Hz base, physics interaction ON, 1P untouched)
    { false, false,
      { 0.066f, 0.066f, 0.066f, 0.066f },
      { 1.00f,  1.00f,  1.00f,  1.00f  },
      { 0.0f,   0.0f,   0.0f,   0.0f   },
      { 0.0f,   0.0f,   0.0f,   0.0f   },
      { 0.0f,   0.0f,   0.0f,   0.0f   },
      { 0.0f,   0.0f,   0.0f,   0.0f   },
      1.00f, 64, 160 },
    // 1: Light
    { true, true,
      { 0.066f, 0.083f, 0.125f, 0.200f },
      { 1.00f,  1.10f,  1.30f,  1.60f  },
      { 0.0f,   0.025f, 0.050f, 0.100f },
      { 0.0f,   0.025f, 0.050f, 0.080f },
      { 0.033f, 0.066f, 0.100f, 0.180f },
      { 0.0f,   0.033f, 0.066f, 0.120f },
      0.85f, 52, 130 },
    // 2: Balanced
    { true, true,
      { 0.066f, 0.100f, 0.166f, 0.333f },
      { 1.00f,  1.20f,  1.60f,  2.20f  },
      { 0.0f,   0.033f, 0.066f, 0.120f },
      { 0.0f,   0.033f, 0.066f, 0.100f },
      { 0.050f, 0.100f, 0.150f, 0.250f },
      { 0.0f,   0.050f, 0.100f, 0.200f },
      0.75f, 44, 110 },
    // 3: Performance
    { true, true,
      { 0.066f, 0.125f, 0.200f, 0.400f },
      { 1.00f,  1.25f,  1.85f,  2.80f  },
      { 0.0f,   0.033f, 0.066f, 0.120f },
      { 0.0f,   0.033f, 0.066f, 0.100f },
      { 0.050f, 0.100f, 0.150f, 0.250f },
      { 0.0f,   0.050f, 0.100f, 0.200f },
      0.65f, 36, 92 },
    // 4: Extreme
    { true, true,
      { 0.100f, 0.200f, 0.333f, 0.666f },
      { 1.15f,  1.50f,  2.40f,  3.60f  },
      { 0.033f, 0.066f, 0.120f, 0.200f },
      { 0.016f, 0.050f, 0.100f, 0.150f },
      { 0.100f, 0.180f, 0.250f, 0.400f },
      { 0.016f, 0.080f, 0.150f, 0.300f },
      0.45f, 24, 60 },
};

inline const AnimProfileSpec& GetAnimSpec(int animRate) {
    const int idx = std::clamp(animRate, 0, 5);
    return kAnimProfiles[idx];
}

inline const AiThinkSpec& GetAiThinkSpec(int aiThink) {
    const int idx = std::clamp(aiThink, 0, 4);
    return kAiThinkSpecs[idx];
}

// Effective per-frame governor output combined from user's PerfSettings + optional Adaptive FPS Governor level (0..2).
struct EffectiveBudget {
    int32_t maxT0;
    int32_t maxT1;
    int32_t maxT2;
    uint8_t bodyShadowMaxTier;     // 255 = off
    float   bodyShadowMaxDistCm;   // <=0 = off, >=900000 = always on
    float   attachShadowMaxDistCm; // <=0 = off, >=900000 = always on
    int32_t forcedLod[4];          // 1-based SetForcedLOD: 0=auto, 1=LOD0, 2=LOD1, 3=LOD2, 4=LOD3
};

inline EffectiveBudget ComputeEffectiveBudget(const PerfSettings& ps, int govLevel) {
    const AnimProfileSpec& anim = GetAnimSpec(ps.animRate);
    EffectiveBudget out{};
    out.maxT0 = anim.maxT0;
    out.maxT1 = anim.maxT1;
    out.maxT2 = anim.maxT2;

    // Bot shadow mode
    switch (std::clamp(ps.botShadow, 0, 4)) {
        case 0: // All On
            out.bodyShadowMaxTier     = 3u;
            out.bodyShadowMaxDistCm   = 999999.0f;
            out.attachShadowMaxDistCm = 999999.0f;
            break;
        case 1: // 150m
            out.bodyShadowMaxTier     = 2u;
            out.bodyShadowMaxDistCm   = 15000.0f;
            out.attachShadowMaxDistCm = 4500.0f;
            break;
        case 2: // 110m (Recommended)
            out.bodyShadowMaxTier     = 1u;
            out.bodyShadowMaxDistCm   = 11000.0f;
            out.attachShadowMaxDistCm = 3500.0f;
            break;
        case 3: // 45m
            out.bodyShadowMaxTier     = 0u;
            out.bodyShadowMaxDistCm   = 4500.0f;
            out.attachShadowMaxDistCm = 2500.0f;
            break;
        default: // 4: All Off
            out.bodyShadowMaxTier     = 255u;
            out.bodyShadowMaxDistCm   = 0.0f;
            out.attachShadowMaxDistCm = 0.0f;
            break;
    }

    // Bot forced LOD mode (1-based: 0=auto, 2=LOD1, 3=LOD2, 4=LOD3)
    switch (std::clamp(ps.botLod, 0, 3)) {
        case 0: out.forcedLod[0] = 0; out.forcedLod[1] = 0; out.forcedLod[2] = 0; out.forcedLod[3] = 0; break;
        case 1: out.forcedLod[0] = 0; out.forcedLod[1] = 0; out.forcedLod[2] = 3; out.forcedLod[3] = 4; break;
        case 2: out.forcedLod[0] = 0; out.forcedLod[1] = 2; out.forcedLod[2] = 3; out.forcedLod[3] = 4; break;
        default:out.forcedLod[0] = 2; out.forcedLod[1] = 3; out.forcedLod[2] = 4; out.forcedLod[3] = 4; break;
    }

    // Apply Adaptive FPS Governor degradation ONLY when user enabled autoGov AND animRate > 0 (or shadow/LOD allowed)
    const int effGov = (ps.autoGov != 0) ? std::clamp(govLevel, 0, 2) : 0;
    if (effGov >= 1) {
        if (ps.animRate > 0) {
            out.maxT0 = std::max(4, (out.maxT0 * 7) / 10);
            out.maxT1 = std::max(6, (out.maxT1 * 7) / 10);
            out.maxT2 = std::max(10, (out.maxT2 * 8) / 10);
        }
        if (out.bodyShadowMaxDistCm > 4500.0f && out.bodyShadowMaxDistCm < 900000.0f) {
            out.bodyShadowMaxDistCm = 4500.0f;
            out.bodyShadowMaxTier   = std::min<uint8_t>(out.bodyShadowMaxTier, 0u);
        }
        out.forcedLod[2] = std::max(out.forcedLod[2], 3);
        out.forcedLod[3] = std::max(out.forcedLod[3], 4);
    }
    if (effGov >= 2) {
        if (ps.animRate > 0) {
            out.maxT0 = std::max(3, (out.maxT0 * 7) / 10);
            out.maxT1 = std::max(5, (out.maxT1 * 7) / 10);
            out.maxT2 = std::max(8, (out.maxT2 * 8) / 10);
        }
        if (out.bodyShadowMaxDistCm > 3000.0f && out.bodyShadowMaxDistCm < 900000.0f) {
            out.bodyShadowMaxDistCm = 3000.0f;
            out.bodyShadowMaxTier   = 0u;
        }
        out.forcedLod[1] = std::max(out.forcedLod[1], 2);
        out.forcedLod[2] = std::max(out.forcedLod[2], 3);
        out.forcedLod[3] = std::max(out.forcedLod[3], 4);
    }
    return out;
}

struct GovernorState {
    int   level         = 0;
    float over20Sec     = 0.0f;
    float over27Sec     = 0.0f;
    float under22Sec    = 0.0f;
    float under165Sec   = 0.0f;

    void Reset() {
        level = 0;
        over20Sec = over27Sec = under22Sec = under165Sec = 0.0f;
    }

    bool Update(float frameMs, float dtSec, bool enabled) {
        if (!enabled) {
            const bool changed = (level != 0);
            Reset();
            return changed;
        }
        if (!std::isfinite(frameMs) || !std::isfinite(dtSec) || dtSec <= 0.0f) return false;
        const float dt = std::min(dtSec, 0.25f);
        const int prev = level;

        over27Sec   = (frameMs > 27.0f) ? (over27Sec + dt) : 0.0f;
        over20Sec   = (frameMs > 20.0f) ? (over20Sec + dt) : 0.0f;
        under22Sec  = (frameMs < 22.0f) ? (under22Sec + dt) : 0.0f;
        under165Sec = (frameMs < 16.5f) ? (under165Sec + dt) : 0.0f;

        if (level < 2 && over27Sec >= 1.5f) {
            level = 2;
            over27Sec = over20Sec = under22Sec = under165Sec = 0.0f;
        } else if (level == 0 && over20Sec >= 1.5f) {
            level = 1;
            over20Sec = under22Sec = under165Sec = 0.0f;
        } else if (level == 2 && under22Sec >= 3.0f) {
            level = 1;
            over27Sec = over20Sec = under22Sec = under165Sec = 0.0f;
        } else if (level == 1 && under165Sec >= 3.0f) {
            level = 0;
            over27Sec = over20Sec = under22Sec = under165Sec = 0.0f;
        }
        return level != prev;
    }
};

// Lower value = higher significance priority (closer and more centered in camera FOV).
inline float ComputePriority(float distCm, float camDot) {
    const float clampedDot = std::max(-1.0f, std::min(1.0f, camDot));
    return distCm * (1.0f + 0.6f * (1.0f - clampedDot));
}

inline void SetPhysicsInteraction(void* moveComp, bool enable) {
    if (!moveComp) return;
    auto* m = reinterpret_cast<uint8_t*>(moveComp);
    if (enable) {
        *(m + kOff_CMC_PhysInteractionByte) |= kBit_CMC_EnablePhysInteraction;
    } else {
        *(m + kOff_CMC_PhysInteractionByte) &= static_cast<uint8_t>(~kBit_CMC_EnablePhysInteraction);
    }
}

struct TierParams {
    uint8_t meshVisOpt;
    float   meshTickInterval;
    uint8_t headVisOpt;          // HeadMesh (aggressively throttled beyond 35m)
    float   headTickInterval;
    uint8_t attachVisOpt;        // WeaponMesh3P
    float   attachTickInterval;
    bool    enableBodyUro;       // Native UE4 URO for distant bots when animRate >= 1
    bool    enableAttachUro;     // Native UE4 URO for distant HeadMesh / WeaponMesh3P
    float   cmcTickInterval;
    int32_t cmcMaxSimIter;
    float   cmcMaxSimTimeStep;
    float   actorTickInterval;
    float   controllerTickInterval;
    float   weaponTickInterval;  // Overridden to 0.0f when actively firing/AT/frag
    float   auxCompTickInterval; // MapComp/PlayerState
    float   vaultCompTickInterval;
    float   brainPeriodSec;
    float   locoPeriodSec;       // 0.0f = every frame
    float   sightCooldownScale;
};

inline bool IsFullVanillaNoOpt(const PerfSettings& ps) {
    return ps.animRate == 0 && ps.offscreenCull == 0 && ps.aiThink == 0;
}

inline bool ShouldEnableBodyUro(const PerfSettings& ps, uint8_t tier, float distCm) {
    if (ps.animRate == 0) return false;
    if (tier == 0u || distCm < 6500.0f) return false;
    const float uroMinCm = (ps.animRate == 1) ? 8500.0f : (ps.animRate == 2 ? 7500.0f : 6500.0f);
    return distCm >= uroMinCm;
}

inline uint8_t ComputeHeadDistBucket(float distCm, bool recentlyRendered) {
    if (!recentlyRendered || distCm > 16000.0f) return 3u;
    if (distCm > 8000.0f) return 2u;
    if (distCm > 3500.0f) return 1u;
    return 0u;
}

inline TierParams ResolveTierParams(const PerfSettings& ps, uint8_t tier, bool recentlyRendered,
                                    float distCm = 0.0f) {
    const uint8_t t = (tier <= 3u) ? tier : 3u;
    const AnimProfileSpec& anim = GetAnimSpec(ps.animRate);
    const AiThinkSpec&     ai   = GetAiThinkSpec(ps.aiThink);
    const bool fullVanilla      = IsFullVanillaNoOpt(ps);

    TierParams tp{};
    // VisibilityBasedAnimTickOption: 0 = AlwaysTickPoseAndRefreshBones, 3 = OnlyTickPoseWhenRendered
    if (ps.offscreenCull == 0) {
        tp.meshVisOpt   = 0u;
        tp.attachVisOpt = 0u;
    } else if (ps.animRate == 0) {
        // When offscreenCull == 1 and animRate == 0, off-screen bots stop pose ticks while
        // every rendered visible bot's body mesh stays at full 60Hz (0.0f)!
        tp.meshVisOpt   = 3u;
        tp.attachVisOpt = 3u;
    } else {
        tp.meshVisOpt   = (t == 0u) ? 0u : 3u;
        tp.attachVisOpt = 3u;
    }

    if (fullVanilla) {
        tp.meshTickInterval   = 0.0f;
        tp.headVisOpt         = 0u;
        tp.headTickInterval   = 0.0f;
        tp.attachTickInterval = 0.0f;
        tp.enableBodyUro      = false;
        tp.enableAttachUro    = false;
        tp.cmcTickInterval    = 0.0f;
        tp.cmcMaxSimIter      = 8;
        tp.cmcMaxSimTimeStep  = 0.05f;
        tp.actorTickInterval  = 0.0f;
        tp.locoPeriodSec      = 0.0f;
    } else {
        tp.meshTickInterval   = anim.meshTick[t];
        tp.attachTickInterval = anim.attachTick[t];
        tp.cmcTickInterval    = anim.cmcTick[t];
        if (t == 3u && recentlyRendered) {
            tp.meshTickInterval = anim.visibleT3MeshTick;
            tp.cmcTickInterval  = anim.visibleT3CmcTick;
        }
        tp.cmcMaxSimIter      = anim.cmcMaxIter[t];
        tp.cmcMaxSimTimeStep  = anim.cmcMaxStep[t];
        tp.actorTickInterval  = anim.actorTick[t];
        tp.locoPeriodSec      = anim.locoPeriod[t];

        // Native UE4 URO: enabled for distant bots when PerfAnimRate >= 1; always OFF <65m or animRate==0
        tp.enableBodyUro   = ShouldEnableBodyUro(ps, t, distCm);
        tp.enableAttachUro = (ps.animRate >= 1 && distCm >= 6500.0f);

        // Aggressive HeadMesh throttling beyond 35m (separate skeleton per bot!)
        const uint8_t headBucket = ComputeHeadDistBucket(distCm, recentlyRendered);
        if (headBucket == 0u) {
            tp.headVisOpt       = tp.attachVisOpt;
            tp.headTickInterval = tp.attachTickInterval;
        } else {
            tp.headVisOpt = 3u; // OnlyTickPoseWhenRendered
            const float headCap = (headBucket == 1u) ? 0.100f : (headBucket == 2u ? 0.150f : 0.200f);
            tp.headTickInterval = std::max(tp.attachTickInterval, headCap);
        }
    }

    tp.controllerTickInterval = ai.ctrlTick[t];
    tp.weaponTickInterval     = ai.weaponTick[t];
    tp.auxCompTickInterval    = ai.auxTick[t];
    tp.vaultCompTickInterval  = ai.vaultTick[t];
    tp.brainPeriodSec         = ai.brainPeriod[t];
    tp.sightCooldownScale     = ai.sightCooldownScale[t];
    return tp;
}

using FnActorSetTickEnabled = void(*)(void* actor, bool bEnabled);

inline void SetActorTickInterval(void* actor, float interval) {
    if (!actor) return;
    *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(actor) + kOff_Actor_TickInterval) = interval;
}

inline void SetComponentTickInterval(void* comp, float interval) {
    if (!comp) return;
    *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(comp) + kOff_Comp_TickInterval) = interval;
}

inline void SetActorTickEnabledSafe(void* actor, bool enable, FnActorSetTickEnabled fnSetActorTick) {
    if (!actor || !fnSetActorTick) return;
    const auto* ab = reinterpret_cast<const uint8_t*>(actor);
    if ((*(ab + kOff_Actor_TickCanEverBit) & kBit_Actor_CanEverTick) == 0u) return;
    const bool currentlyEnabled = (*(ab + kOff_Actor_TickState) != 0u);
    if (currentlyEnabled != enable) {
        fnSetActorTick(actor, enable);
    }
}

inline void SetComponentTickEnabledSafe(void* comp, bool enable) {
    if (!comp) return;
    const auto* cb = reinterpret_cast<const uint8_t*>(comp);
    if ((*(cb + kOff_Comp_TickCanEverBit) & kBit_Comp_CanEverTick) == 0u) return;
    const bool currentlyEnabled = (*(cb + kOff_Comp_TickState) != 0u);
    if (currentlyEnabled != enable) {
        void** vt = *reinterpret_cast<void***>(comp);
        if (!vt) return;
        using FnCompSetTick = void(*)(void*, uint8_t);
        auto fn = reinterpret_cast<FnCompSetTick>(vt[kVOff_Comp_SetTickEnabled / sizeof(void*)]);
        if (fn) fn(comp, enable ? 1u : 0u);
    }
}

inline bool IsComponentRecentlyRendered(const void* primComp, float worldTime, float worldDelta, float toleranceSec = 0.60f) {
    if (!primComp) return false;
    const float lastRender = *reinterpret_cast<const float*>(
        reinterpret_cast<const uint8_t*>(primComp) + kOff_Prim_LastRenderOnScreen);
    if (!std::isfinite(lastRender) || lastRender <= 0.0f) return false;
    const float effTol = (std::isfinite(worldDelta) && worldDelta > 0.0f)
        ? std::max(toleranceSec, worldDelta + 0.05f)
        : toleranceSec;
    return (worldTime - lastRender) <= effTol;
}

inline uint8_t ComputeTier(const PerfSettings& ps, bool hasRefPos, float distCm, bool recentlyRendered,
                           bool isVaulting, float botAgeSec, uint8_t prevTier) {
    const AnimProfileSpec& anim = GetAnimSpec(ps.animRate);

    if (isVaulting) {
        return static_cast<uint8_t>(Tier::Tier0_Hero);
    }

    // Pure full Vanilla (animRate==0, offscreenCull==0, aiThink==0): every bot stays Tier 0
    if (IsFullVanillaNoOpt(ps)) {
        return static_cast<uint8_t>(Tier::Tier0_Hero);
    }

    // Decoupled tiering: even when PerfAnimRate == 0, compute true distance + frustum tiers
    // so PerfAiThink, CMC, ActorTick, HeadMesh, and Loco throttle cleanly while visible body stays 60Hz!
    if (!hasRefPos) {
        if (recentlyRendered) return anim.deathCamTier;
        return static_cast<uint8_t>(Tier::Tier3_FarOff);
    }

    const bool effVisible = recentlyRendered || (botAgeSec < 0.75f && distCm < 6500.0f);
    if (!effVisible && ps.offscreenCull != 0) {
        return static_cast<uint8_t>(Tier::Tier3_FarOff);
    }

    const float t0Max = (prevTier == 0u) ? (anim.t0MaxCm + 400.0f) : anim.t0MaxCm;
    const float t1Max = (prevTier <= 1u) ? (anim.t1MaxCm + 500.0f) : anim.t1MaxCm;
    const float t2Max = (prevTier <= 2u) ? (anim.t2MaxCm + 600.0f) : anim.t2MaxCm;

    if (distCm < t0Max) return static_cast<uint8_t>(Tier::Tier0_Hero);
    if (distCm < t1Max) return static_cast<uint8_t>(Tier::Tier1_Near);
    if (distCm < t2Max) return static_cast<uint8_t>(Tier::Tier2_Mid);
    return static_cast<uint8_t>(Tier::Tier3_FarOff);
}

inline void ApplySkinnedMeshPolicy(void* meshComp, uint8_t visOpt, float tickInterval, bool enableUro = false) {
    if (!meshComp) return;
    auto* cm = reinterpret_cast<uint8_t*>(meshComp);
    if (enableUro) {
        *(cm + kOff_SkinnedMesh_UroByte) |= kBit_SkinnedMesh_EnableURO;
    } else {
        *(cm + kOff_SkinnedMesh_UroByte) &= static_cast<uint8_t>(~kBit_SkinnedMesh_EnableURO);
    }
    *(cm + kOff_SkelMesh_PauseFlags) &= static_cast<uint8_t>(~kBits_SkelMesh_NoAnimUpdate);
    *(cm + kOff_SkinnedMesh_VisAnimOpt) = visOpt;
    *reinterpret_cast<float*>(cm + kOff_Comp_TickInterval) = tickInterval;
}

inline void ApplyHiddenMeshPolicy(void* meshComp, bool cull) {
    if (!meshComp) return;
    auto* cm = reinterpret_cast<uint8_t*>(meshComp);
    *(cm + kOff_SkinnedMesh_VisAnimOpt) = cull ? 3u : 0u;
    *reinterpret_cast<float*>(cm + kOff_Comp_TickInterval) = cull ? 0.250f : 0.0f;
    SetComponentTickEnabledSafe(meshComp, !cull);
}

inline void ApplyBotTier(void* pawn, void* moveComp, void* bodyMesh, void* headMesh,
                         void* weaponMesh3P, const TierParams& tp) {
    SetActorTickInterval(pawn, tp.actorTickInterval);

    if (moveComp) {
        auto* m = reinterpret_cast<uint8_t*>(moveComp);
        *reinterpret_cast<float*>(m + kOff_Comp_TickInterval)      = tp.cmcTickInterval;
        *reinterpret_cast<float*>(m + kOff_CMC_MaxSimTimeStep)     = tp.cmcMaxSimTimeStep;
        *reinterpret_cast<int32_t*>(m + kOff_CMC_MaxSimIterations) = tp.cmcMaxSimIter;
    }

    ApplySkinnedMeshPolicy(bodyMesh,     tp.meshVisOpt,   tp.meshTickInterval,   tp.enableBodyUro);
    ApplySkinnedMeshPolicy(headMesh,     tp.headVisOpt,   tp.headTickInterval,   tp.enableAttachUro);
    ApplySkinnedMeshPolicy(weaponMesh3P, tp.attachVisOpt, tp.attachTickInterval, tp.enableAttachUro);
}

inline void ApplyBotWeaponTier(void* weapon, void* weapMesh1P, void* weapMesh3P,
                               const TierParams& tp, bool isActiveFiring, bool cull1P,
                               FnActorSetTickEnabled fnSetActorTick = nullptr) {
    // Always ensure the currently equipped weapon & its 3P mesh have Tick ENABLED (cleanly restores holstered weapons!)
    SetActorTickEnabledSafe(weapon, true, fnSetActorTick);
    SetActorTickInterval(weapon, isActiveFiring ? 0.0f : tp.weaponTickInterval);
    ApplyHiddenMeshPolicy(weapMesh1P, cull1P);
    if (weapMesh3P) {
        SetComponentTickEnabledSafe(weapMesh3P, true);
        ApplySkinnedMeshPolicy(weapMesh3P, tp.attachVisOpt, tp.attachTickInterval, tp.enableAttachUro);
    }
}

inline void ApplyHolsteredWeaponPolicy(void* weapon, void* weapMesh1P, void* weapMesh3P, bool cull,
                                       FnActorSetTickEnabled fnSetActorTick = nullptr) {
    SetActorTickEnabledSafe(weapon, !cull, fnSetActorTick);
    SetActorTickInterval(weapon, cull ? 0.250f : 0.0f);
    ApplyHiddenMeshPolicy(weapMesh1P, cull);
    ApplyHiddenMeshPolicy(weapMesh3P, cull);
}

inline void ApplyBotAuxTiers(void* controller, void* playerState, void* mesh1P,
                             void* faceAnimComp, void* mapComp, void* mapDataActor,
                             void* voiceAudioComp, void* breathAudioComp,
                             void* dismemberComp, void* vaultComp,
                             void* ctrlPathFollowComp, void* ctrlBrainComp,
                             void* ctrlPerceptionComp, void* ctrlBlackboardComp,
                             void* ctrlBehaviorComp, const TierParams& tp,
                             bool isVaulting, bool cullAux) {
    SetActorTickInterval(controller, tp.controllerTickInterval);
    SetActorTickInterval(playerState, tp.auxCompTickInterval);
    ApplyHiddenMeshPolicy(mesh1P, cullAux);

    // True-disable unused bot components (removes ~800-1000 zombie FTickFunctions from FTickTaskLevel!)
    // Restores cleanly back to enabled if user switches PerfAiThink to 0 (cullAux == false).
    // Note: UHLLGoreComponent (dismemberComp) has bCanEverTick == false natively; skip dead no-op tick calls.
    (void)dismemberComp;
    SetComponentTickEnabledSafe(faceAnimComp,       !cullAux);
    SetComponentTickEnabledSafe(voiceAudioComp,     !cullAux);
    SetComponentTickEnabledSafe(breathAudioComp,    !cullAux);
    SetComponentTickEnabledSafe(ctrlPathFollowComp, !cullAux);
    SetComponentTickEnabledSafe(ctrlBrainComp,      !cullAux);
    SetComponentTickEnabledSafe(ctrlPerceptionComp, !cullAux);
    SetComponentTickEnabledSafe(ctrlBlackboardComp, !cullAux);
    SetComponentTickEnabledSafe(ctrlBehaviorComp,   !cullAux);

    if (!cullAux) {
        SetComponentTickInterval(faceAnimComp,       0.0f);
        SetComponentTickInterval(voiceAudioComp,     0.0f);
        SetComponentTickInterval(breathAudioComp,    0.0f);
        SetComponentTickInterval(ctrlPathFollowComp, 0.0f);
        SetComponentTickInterval(ctrlBrainComp,      0.0f);
        SetComponentTickInterval(ctrlPerceptionComp, 0.0f);
        SetComponentTickInterval(ctrlBlackboardComp, 0.0f);
        SetComponentTickInterval(ctrlBehaviorComp,   0.0f);
    }

    SetComponentTickInterval(mapComp, tp.auxCompTickInterval);
    SetActorTickInterval(mapDataActor, cullAux ? std::max(0.100f, tp.auxCompTickInterval) : 0.0f);
    SetComponentTickInterval(vaultComp, isVaulting ? 0.0f : tp.vaultCompTickInterval);
}

} // namespace HLLSig
