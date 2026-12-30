// Offline regression tests. Build this file with faction_override.cpp, tank_platform.cpp,
// nav_recast.cpp and recast/*.cpp instead of dllmain.cpp. No game process or UE4SS session is needed.
#include "../ai_engine.cpp"
#include "../binary_profile.h"
#include "../bot_local_guard.h"
#include "../faction_override.h"
#include "../host_sync.h"
#include "../settings_guard.h"
#include "../tank_platform.h"
#include <cassert>
#include <cstdio>
#include <set>

// Offline stubs for HLLBotFix / HLLTank cross-module symbols (dllmain.cpp / tank_engine.cpp not linked)
namespace HLLBotFix {
ScopedSuppressBotLocalCtrl::ScopedSuppressBotLocalCtrl() {}
ScopedSuppressBotLocalCtrl::~ScopedSuppressBotLocalCtrl() {}
}
namespace HLLTank {
bool QueryEnemyTankForAT(uint8_t, const float*, float, float, void**, float*, float*) { return false; }
int  QueryFriendlyArmorState(uint8_t, FriendlyTankInfo*, int) { return 0; }
}

using namespace HLLAI;

static void testAimAndTurn() {
    alignas(8) unsigned char pawn[0x1500]{};
    LivingActor a{};
    a.pawn = pawn;
    a.weapon = pawn + 8;
    std::memcpy(pawn + 0x610, &a.weapon, sizeof(a.weapon));
    g_fnSetRunning = [](void* p, bool run, bool) { static_cast<uint8_t*>(p)[0x624] = run ? 1 : 0; };
    g_fnSetTargeting = [](void* p, bool aim) { static_cast<uint8_t*>(p)[0x12A8] = aim ? 3 : 0; };
    BotRuntime br;
    SetBotRunning(pawn, br, true);
    assert(br.isRunning);
    SetBotTargeting(pawn, br, true, 1.0f);
    SetBotRunning(pawn, br, true);
    assert(!br.isRunning && br.isTargeting && !RifleReady(a, br, 1.05f));
    assert(RifleReady(a, br, 1.22f));
    br.desiredPitch = 22;
    assert(!RifleReady(a, br, 1.25f));
    br.lookPitch = 22;
    SetBotTargeting(pawn, br, false, 1.35f);
    assert(RifleReady(a, br, 1.35f));
    SetBotTargeting(pawn, br, false, 1.55f);
    assert(!br.isTargeting && !RifleReady(a, br, 1.55f));
    SetBotRunning(pawn, br, true);
    assert(br.isRunning);
    for (float fps : {24.f, 60.f, 144.f}) {
        float y = 0;
        for (int i = 0; i < fps; ++i) {
            float next = TurnToward(y, 3.13f, 5.8f, 18.f, 1/fps);
            assert(next >= y && next-y <= 5.8f/fps+1e-5f);
            y = next;
        }
        assert(std::abs(y - 3.13f) < 0.001f);
    }
    assert(WrapAngleRad(TurnToward(3.13f,-3.13f,5.8f,18.f,.02f)-3.13f)>0);
    std::puts("PASS: ADS, delayed trigger, sprint exclusion, shortest turn at 24/60/144 FPS");
}

static void testOrders() {
    g_dir = DirectorState{};
    alignas(8) uint8_t state[0x800]{}, sectors[4][kSectorDataStride]{};
    state[0x70C] = 1; state[0x70D] = 2;
    TArrayRaw<uint8_t> sec{sectors[0],4,4};
    std::memcpy(state+0x368,&sec,sizeof(sec));
    auto put = [&](int i, int offset, float value){ std::memcpy(sectors[i]+offset,&value,sizeof(value)); };
    for (int i=0;i<4;++i) {
        sectors[i][0] = static_cast<uint8_t>(i+1);
        sectors[i][0x80] = 1;
    }
    put(0,0x40,-42000); put(1,0x40,42000);
    sectors[2][0x0D]=3;
    sectors[3][1]=1;
    put(3,0x40,-16000);
    std::vector<LivingActor> actors;
    auto squad=[](int i)->SquadState& { return g_dir.squads[SquadKey(1,i)]; };
    for (int i=0;i<5;++i) {
        LivingActor a; a.isBot=true; a.team=1; a.platoonIdx=i;
        actors.push_back(a);
        auto& s=squad(i);
        s.leaderAlive=true; s.leaderPos={-8000,0,88}; s.memberCount=5;
    }
    for (int i=0;i<=30;++i) UpdateDirector(nullptr,state,actors,float(i));
    std::set<int> lanes;
    for (int i=0;i<5;++i) {
        const auto& o=squad(i).order;
        assert(o.hasGoal && o.stage==Maneuver::Advance);
        lanes.insert(o.lane);
        // All lane/slot combinations must eventually enter the capture radius.
        for (int slot=0;slot<5;++slot) {
            FVector p{-28000,0,88};
            for (int j=0; j<450 && Dist2D(p,o.goal)>1700; ++j) {
                auto q=ApproachGoal(o,p,slot,0);
                float d=Dist2D(p,q);
                assert(d>0.01f);
                p.X+=(q.X-p.X)*100/d; p.Y+=(q.Y-p.Y)*100/d;
            }
            assert(Dist2D(p,o.goal)<=1700);
        }
    }
    assert(lanes.size()==3); // 3 wide tactical lanes (-1, 0, +1)

    // Enemy takes center sector and mounts a critical assault on home sector -> defense recall!
    sectors[2][1]=2; put(3,0x6C,.5f); sectors[3][0x0D]=2;
    UpdateDirector(nullptr,state,actors,35.0f);
    int defCount = 0;
    for (int i=0;i<5;++i) {
        if (squad(i).order.role == SquadRole::Defend) defCount++;
    }
    assert(defCount >= 2 && g_dir.teams[1].defAlertLevel >= 1);

    // Empty sector array cleanly resets active squad orders
    sec.Num=0;
    std::memcpy(state+0x368,&sec,sizeof(sec));
    UpdateDirector(nullptr,state,actors,40.0f);
    assert(!squad(0).order.hasGoal);
    std::puts("PASS: 3 tactical lanes, 25 arrivals, defense recall and reset");
}

static void testNav() {
    using namespace HLLNav;
    auto ground=[](void*, const Vec3& from,const Vec3& to,TraceHit& hit){
        if (from.Z<0 || to.Z>=0) return false;
        hit.blocking=true; hit.impactPoint={from.X,from.Y,0}; hit.impactNormal={0,0,1}; hit.distance=from.Z;
        return true;
    };
    assert(HLLNav::Init(ground,nullptr));
    Vec3 pos{800,800,0}, goal{2500,2400,0};
    for(int i=0;i<18;++i) StepTileBuilder(&pos,&pos,1,&goal,1,50000);
    int idx=EnsureAgent(-1,pos,310);
    assert(idx>=0 && SetAgentTarget(idx,pos,goal,true));
    Vec3 candidates[8]{};
    uint32_t seed=42;
    assert(SampleTacticalPoints(pos,350,650,seed,candidates,8)>0);
    for(int i=0;i<80;++i) {
        assert(SetAgentTarget(idx,pos,goal,false));
        StepCrowd(.05f);
        const auto dir=GetAgentSteer(idx,pos);
        if(!dir.valid) continue;
        Vec3 vel{dir.moveDir.X*310*dir.speedScale,dir.moveDir.Y*310*dir.speedScale,0};
        pos.X+=vel.X*.05f; pos.Y+=vel.Y*.05f;
        SyncAgentTransform(idx,pos,vel,310);
    }
    assert(pos.X>1300 && pos.Y>1300);
    RemoveAgent(idx);
    HLLNav::Reset();
    std::puts("PASS: streamed Recast ground, DetourCrowd movement, cleanup");
}

static void testAutoBurstCadence() {
    const Config savedCfg = g_cfg;
    const float savedSim  = g_simTime;

    // 1. Default config must enable 3..5s tactical burst-fire (autoBurstIntervalSec == 4)
    Config defCfg{};
    assert(defCfg.autoBurstIntervalSec == 4);
    g_cfg = defCfg;
    assert(GetAutoBurstIntervalSec() == 4);

    // 2. Default val=4, BotFireRate=100% -> MG short controlled burst (0.55..1.25s) + exact 3.0..5.0s pause
    {
        const auto mg = ComputeAutoBurstTiming(WeaponClass::MachineGun, false, 60.0f, 0.050f, 4, 1.0f);
        assert(std::abs(mg.holdMin - 0.55f) < 0.01f && std::abs(mg.holdMax - 1.25f) < 0.01f);
        assert(std::abs(mg.pauseMin - 3.0f) < 0.01f && std::abs(mg.pauseMax - 5.0f) < 0.01f);

        const auto mgSupp = ComputeAutoBurstTiming(WeaponClass::MachineGun, true, 90.0f, 0.050f, 4, 1.0f);
        assert(std::abs(mgSupp.pauseMin - 3.0f) < 0.01f && std::abs(mgSupp.pauseMax - 5.0f) < 0.01f);

        const auto mgCqb = ComputeAutoBurstTiming(WeaponClass::MachineGun, false, 12.0f, 0.050f, 4, 1.0f);
        assert(std::abs(mgCqb.pauseMin - 1.95f) < 0.01f && std::abs(mgCqb.pauseMax - 3.25f) < 0.01f);

        // FullAuto SMG/AR mid-range (>20m): crisp 0.30..0.75s hold + exact 3.0..5.0s pause across RPMs
        for (float tbs : {0.050f, 0.095f, 0.133f}) {
            const auto smgMid = ComputeAutoBurstTiming(WeaponClass::FullAuto, false, 45.0f, tbs, 4, 1.0f);
            assert(smgMid.holdMin >= 0.30f && smgMid.holdMax <= 0.76f && smgMid.holdMax > smgMid.holdMin);
            assert(std::abs(smgMid.pauseMin - 3.0f) < 0.01f && std::abs(smgMid.pauseMax - 5.0f) < 0.01f);
        }

        // FullAuto emergency CQB (<18m): slightly snappier hold (0.40..0.85s) & 0.55x pause (1.65..2.75s)
        for (float tbs : {0.050f, 0.095f, 0.133f}) {
            const auto smgCqb = ComputeAutoBurstTiming(WeaponClass::FullAuto, false, 12.0f, tbs, 4, 1.0f);
            assert(smgCqb.holdMin >= 0.40f && smgCqb.holdMax <= 0.86f && smgCqb.holdMax > smgCqb.holdMin);
            assert(std::abs(smgCqb.pauseMin - 1.65f) < 0.01f && std::abs(smgCqb.pauseMax - 2.75f) < 0.01f);
        }

        // FullAuto suppression: 0.35..0.75s hold + exact 3.0..5.0s pause
        const auto autoSupp = ComputeAutoBurstTiming(WeaponClass::FullAuto, true, 55.0f, 0.110f, 4, 1.0f);
        assert(autoSupp.holdMin >= 0.34f && autoSupp.holdMax <= 0.76f);
        assert(std::abs(autoSupp.pauseMin - 3.0f) < 0.01f && std::abs(autoSupp.pauseMax - 5.0f) < 0.01f);
    }

    // 3. Sustained continuous fire mode (autoBurstIntervalSec == 0)
    {
        const auto mg0 = ComputeAutoBurstTiming(WeaponClass::MachineGun, false, 60.0f, 0.050f, 0, 1.0f);
        assert(std::abs(mg0.holdMin - 4.0f) < 0.01f && std::abs(mg0.holdMax - 8.0f) < 0.01f);
        assert(std::abs(mg0.pauseMin - 0.15f) < 0.01f && std::abs(mg0.pauseMax - 0.35f) < 0.01f);

        const auto smg0 = ComputeAutoBurstTiming(WeaponClass::FullAuto, false, 35.0f, 0.095f, 0, 1.0f);
        assert(smg0.holdMin >= 1.19f && smg0.holdMax <= 2.21f);
        assert(std::abs(smg0.pauseMin - 0.30f) < 0.01f && std::abs(smg0.pauseMax - 0.60f) < 0.01f);
    }

    // 4. Range clamping & BotFireRate gentle scaling (1 / sqrt(rate))
    {
        const auto b1 = ComputeAutoBurstTiming(WeaponClass::MachineGun, true, 60.0f, 0.050f, 1, 1.0f);
        assert(std::abs(b1.pauseMin - 0.6f) < 0.01f && std::abs(b1.pauseMax - 2.0f) < 0.01f);

        const auto b10 = ComputeAutoBurstTiming(WeaponClass::MachineGun, true, 60.0f, 0.050f, 99, 1.0f);
        assert(std::abs(b10.pauseMin - 9.0f) < 0.01f && std::abs(b10.pauseMax - 11.0f) < 0.01f);

        const auto neg = ComputeAutoBurstTiming(WeaponClass::MachineGun, false, 60.0f, 0.050f, -5, 1.0f);
        assert(std::abs(neg.holdMin - 4.0f) < 0.01f && std::abs(neg.pauseMin - 0.15f) < 0.01f);

        const auto fast = ComputeAutoBurstTiming(WeaponClass::MachineGun, true, 60.0f, 0.050f, 4, 2.0f);
        assert(fast.pauseMin < 3.0f && fast.pauseMin > 2.0f && fast.pauseMax < 5.0f && fast.pauseMax > 3.2f);

        const auto slow = ComputeAutoBurstTiming(WeaponClass::MachineGun, true, 60.0f, 0.050f, 4, 0.5f);
        assert(slow.pauseMin > 4.0f && slow.pauseMax > 6.5f);
    }

    // 5. StopBotFire early-abort must PRESERVE the 3..5s pause in burst mode once a real burst fired (>=0.25s)
    {
        g_cfg.autoBurstIntervalSec = 4;
        g_cfg.botFireRateScale = 1.0f;
        BotRuntime br;
        br.firing = true;
        br.burstKind = BurstKind::MgDirect;
        br.burstStartedAt = 10.0f;
        br.holdUntil = 11.0f;
        br.nextShotAt = 15.0f; // 4.0s pause after holdUntil
        g_simTime = 10.5f;     // aborted mid-burst after 0.5s
        StopBotFire(nullptr, br);
        assert(!br.firing && br.burstKind == BurstKind::None);
        assert(std::abs(br.nextShotAt - 14.5f) < 0.05f); // preserved 4.0s pause from 10.5f!

        // False-start (<0.25s, 0 rds) uses bounded recovery (~0.70s)
        br.firing = true;
        br.burstKind = BurstKind::AutoDirect;
        br.burstStartedAt = 15.0f;
        br.holdUntil = 15.6f;
        br.nextShotAt = 19.6f;
        g_simTime = 15.05f;
        StopBotFire(nullptr, br);
        assert(!br.firing && br.nextShotAt >= 15.4f && br.nextShotAt <= 16.0f);

        // Sustained mode (autoBurstIntervalSec == 0) keeps short recovery on early abort
        g_cfg.autoBurstIntervalSec = 0;
        br.firing = true;
        br.burstKind = BurstKind::MgDirect;
        br.burstStartedAt = 20.0f;
        br.holdUntil = 26.0f;
        br.nextShotAt = 26.25f;
        g_simTime = 22.0f;
        StopBotFire(nullptr, br);
        assert(!br.firing && br.nextShotAt <= 22.25f);
    }

    g_cfg     = savedCfg;
    g_simTime = savedSim;
    std::puts("PASS: configurable full-auto/MG burst-fire cadence (default 3..5s, sustained=0, CQB, early-abort)");
}

static void testAtRocketLaunchersOnly() {
    // Rocket launchers across US / GER / GB / RUS Lend-Lease MUST match
    assert(IsAtRocketLauncherName("Weap_Bazooka_V2_C"));
    assert(IsAtRocketLauncherName("Weap_PanzerSchreck_V2_C"));
    assert(IsAtRocketLauncherName("Weap_Panzershreck_C"));
    assert(IsAtRocketLauncherName("Weap_PIAT_C"));
    assert(IsAtRocketLauncherName("Weap_M1A1Rocket_C"));
    assert(IsAtRocketLauncherName("Weap_Panzerfaust_C"));
    assert(IsAtWeaponName("Weap_Bazooka_V2_C"));
    assert(IsAtWeaponName("Weap_PanzerSchreck_V2_C"));
    assert(IsAtWeaponName("Weap_PIAT_C"));

    // AT rifles MUST NEVER match as AT rocket launchers
    assert(!IsAtRocketLauncherName("Weap_PTRS41_V2_C"));
    assert(!IsAtRocketLauncherName("Weap_BoysATRifle_C"));
    assert(!IsAtWeaponName("Weap_PTRS41_V2_C"));
    assert(!IsAtWeaponName("Weap_BoysATRifle_C"));
    assert(IsAtRifleName("Weap_PTRS41_V2_C"));
    assert(IsAtRifleName("Weap_BoysATRifle_C"));
    assert(!IsAtRifleName("Weap_Bazooka_V2_C"));
    assert(!IsAtRifleName("Weap_PanzerSchreck_V2_C"));
    assert(!IsAtRifleName("Weap_PIAT_C"));

    // Non-AT weapons & deployables MUST NOT match either
    assert(!IsAtRocketLauncherName("Weap_M1A1_V2_C"));
    assert(!IsAtRocketLauncherName("Weap_MG42_V2_C"));
    assert(!IsAtRocketLauncherName("Weap_GERATGun_V2_C"));
    assert(!IsAtRocketLauncherName("Weap_GerSatchel_C"));
    assert(!IsAtRifleName("Weap_Kar98_V2_C"));
    std::puts("PASS: AT rocket launchers ONLY (Bazooka/Panzerschreck/PIAT matched; PTRS/Boys excluded)");
}

static void testOffFlankGrLiveThreshold() {
    const Config savedCfg = g_cfg;
    const DirectorState savedDir = g_dir;
    const auto savedGrs = g_activeGarrisons;
    const uint32_t savedSeq = g_flankGrReqSeq;
    wchar_t savedReqPath[MAX_PATH]{};
    std::memcpy(savedReqPath, g_flankGrReqPath, sizeof(savedReqPath));

    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    std::swprintf(g_flankGrReqPath, MAX_PATH, L"%ls\\hllbotfix_r23_test_flank_gr_req.txt", tmpDir);
    DeleteFileW(g_flankGrReqPath);

    // 1. Default & clamping + QA override priority checks
    Config defCfg{};
    assert(defCfg.offFlankGrSec == 300);
    g_cfg = defCfg;
    assert(GetOffFlankGrSec() == 300);
    assert(std::abs(GetEffectiveFlankGrThresholdSec() - 300.0f) < 0.01f);

    g_cfg.offFlankGrSec = 5;
    assert(GetOffFlankGrSec() == 30);
    assert(std::abs(GetEffectiveFlankGrThresholdSec() - 30.0f) < 0.01f);

    g_cfg.offFlankGrSec = 1500;
    assert(GetOffFlankGrSec() == 900);
    assert(std::abs(GetEffectiveFlankGrThresholdSec() - 900.0f) < 0.01f);

    g_cfg.offFlankGrSec = 300;
    g_cfg.flankGrTestDelaySec = 18;
    assert(std::abs(GetEffectiveFlankGrThresholdSec() - 18.0f) < 0.01f);
    g_cfg.flankGrTestDelaySec = 0;

    // 2. Live in-match lowering of OffFlankGRSec below accumulated atkStalemateSec triggers on the VERY NEXT 1Hz tick!
    g_dir = DirectorState{};
    g_activeGarrisons.clear();
    g_cfg.enableOffFlankGR = true;
    g_cfg.offFlankGrSec = 300;
    g_cfg.flankGrTestDelaySec = 0;

    alignas(8) uint8_t state[0x800]{}, sectors[3][kSectorDataStride]{};
    state[0x358] = 3; // OffensiveWarfare
    state[0x70C] = 10; state[0x70D] = 11;
    TArrayRaw<uint8_t> sec{ sectors[0], 3, 3 };
    std::memcpy(state + 0x368, &sec, sizeof(sec));
    auto putF = [&](int idx, int off, float v) { std::memcpy(sectors[idx] + off, &v, sizeof(v)); };

    // HQ Axis (10), Sector 1 owned by Team 2 & attackable by Team 1, HQ Allies (11)
    sectors[0][0] = 10; sectors[0][1] = 1; sectors[0][0x80] = 1; putF(0, 0x40, -50000.0f);
    sectors[1][0] = 1;  sectors[1][1] = 2; sectors[1][0x80] = 1; sectors[1][0x0D] = 1; putF(1, 0x40, 0.0f);
    sectors[2][0] = 11; sectors[2][1] = 2; sectors[2][0x80] = 1; putF(2, 0x40, 50000.0f);

    std::vector<LivingActor> actors;
    for (int i = 0; i < 4; ++i) {
        LivingActor a{};
        a.isBot = true; a.team = 1; a.platoonIdx = i; a.health = 100.0f;
        a.pos = { -15000.0f, static_cast<float>(i - 2) * 1500.0f, 88.0f };
        actors.push_back(a);
        auto& sq = g_dir.squads[SquadKey(1, i)];
        sq.leaderAlive = true; sq.leaderPos = a.pos; sq.memberCount = 5;
    }

    // Run 49 ticks at 1Hz with offFlankGrSec = 300: stalemate accumulates, must NOT trigger yet
    for (int t = 0; t <= 49; ++t) {
        UpdateDirector(nullptr, state, actors, static_cast<float>(t));
    }
    const auto& td1 = g_dir.teams[1];
    assert(g_dir.isOffensive);
    assert(td1.atkStalemateSec >= 47.0f && td1.atkStalemateSec <= 50.0f);
    assert(std::abs(td1.atkStalemateThreshSec - 300.0f) < 0.01f);
    assert(!td1.flankGrReqIssuedSec);

    // Lower offFlankGrSec LIVE to 45s (below current atkStalemateSec) without any sector flip!
    g_cfg.offFlankGrSec = 45;
    UpdateDirector(nullptr, state, actors, 50.0f);
    assert(std::abs(td1.atkStalemateThreshSec - 45.0f) < 0.01f);
    assert(td1.flankGrReqIssuedSec);
    // retryCd = clamp(45 * 0.5, 30, 180) = 30s -> flankGrRetryUntil == 50 + 30 = 80s
    assert(std::abs(td1.flankGrRetryUntil - 80.0f) < 0.01f);

    DeleteFileW(g_flankGrReqPath);
    std::memcpy(g_flankGrReqPath, savedReqPath, sizeof(savedReqPath));
    g_flankGrReqSeq   = savedSeq;
    g_activeGarrisons = savedGrs;
    g_dir             = savedDir;
    g_cfg             = savedCfg;
    std::puts("PASS: OffFlankGRSec clamping, QA override priority, live in-match threshold trigger & retryCd scaling");
}

static void testPostCaptureConsolidateAndDefSetup() {
    const Config savedCfg = g_cfg;
    const DirectorState savedDir = g_dir;
    const auto savedGrs = g_activeGarrisons;
    const Stats savedStats = g_stats;

    g_cfg = Config{};
    g_dir = DirectorState{};
    g_activeGarrisons.clear();

    // --- Part A: Offensive mode sector flip (0..18s Hold -> 18..28s Stage -> 28s+ Push, Defender 25s Rapid Setup) ---
    alignas(8) uint8_t state[0x800]{}, sectors[5][kSectorDataStride]{};
    state[0x358] = 3; // OffensiveWarfare
    state[0x70C] = 10; state[0x70D] = 11;
    TArrayRaw<uint8_t> sec{ sectors[0], 5, 5 };
    std::memcpy(state + 0x368, &sec, sizeof(sec));
    auto putF = [&](int idx, int off, float v) { std::memcpy(sectors[idx] + off, &v, sizeof(v)); };

    // HQ Axis (10), Sector 1 (-200m), Sector 2 (+100m), Sector 3 (+400m), HQ Allies (11)
    sectors[0][0] = 10; sectors[0][1] = 1; sectors[0][0x80] = 1; putF(0, 0x40, -60000.0f);
    sectors[1][0] = 1;  sectors[1][1] = 2; sectors[1][0x80] = 1; sectors[1][0x0D] = 1; putF(1, 0x40, -20000.0f);
    sectors[2][0] = 2;  sectors[2][1] = 2; sectors[2][0x80] = 1; sectors[2][0x0D] = 0; putF(2, 0x40,  10000.0f);
    sectors[3][0] = 3;  sectors[3][1] = 2; sectors[3][0x80] = 1; sectors[3][0x0D] = 0; putF(3, 0x40,  40000.0f);
    sectors[4][0] = 11; sectors[4][1] = 2; sectors[4][0x80] = 1; putF(4, 0x40,  70000.0f);

    std::vector<LivingActor> actors;
    for (int i = 0; i < 6; ++i) {
        LivingActor a1{};
        a1.isBot = true; a1.team = 1; a1.platoonIdx = i; a1.health = 100.0f;
        a1.pos = { -20500.0f, static_cast<float>(i - 3) * 1200.0f, 88.0f };
        actors.push_back(a1);
        auto& sq1 = g_dir.squads[SquadKey(1, i)];
        sq1.leaderAlive = true; sq1.leaderPos = a1.pos; sq1.memberCount = 5;

        LivingActor a2{};
        a2.isBot = true; a2.team = 2; a2.platoonIdx = i; a2.health = 100.0f;
        a2.pos = { 10500.0f, static_cast<float>(i - 3) * 1200.0f, 88.0f };
        actors.push_back(a2);
        auto& sq2 = g_dir.squads[SquadKey(2, i)];
        sq2.leaderAlive = true; sq2.leaderPos = a2.pos; sq2.memberCount = 5;
    }

    // Establish initial owners for t = 0..25
    for (int t = 0; t <= 25; ++t) {
        UpdateDirector(nullptr, state, actors, static_cast<float>(t));
    }
    assert(g_dir.isOffensive);
    assert(g_dir.teams[1].atk.index == 1 && g_dir.teams[2].def.index == 1);

    // Flip Sector 1 from Team 2 -> Team 1 at t = 30.0f; Sector 2 unlocks for Attack!
    sectors[1][1] = 1; sectors[1][0x0D] = 0;
    sectors[2][0x0D] = 1;
    // Simulate defender previously being in ActiveCounterPush so we prove rapid setup forces ForwardScreen
    g_dir.teams[2].defPlaybook = DefPlaybook::ActiveCounterPush;
    UpdateDirector(nullptr, state, actors, 30.0f);

    const auto& td1 = g_dir.teams[1];
    const auto& td2 = g_dir.teams[2];
    const FVector sec1Pos{ -20000.0f, 0.0f, 0.0f };
    const FVector sec2Pos{  10000.0f, 0.0f, 0.0f };

    // Verify timestamps recorded on flip
    assert(std::abs(td1.consolidateHoldUntil - 48.0f) < 0.01f); // 30 + 18s Offensive
    assert(std::abs(td1.consolidateUntil     - 58.0f) < 0.01f); // 30 + 28s Offensive
    assert(td1.consolidateSector == 1);
    assert(std::abs(td2.defSetupUntil - 55.0f) < 0.01f);        // 30 + 25s

    // Phase 1 (Hold: t = 30..47s): atkCharge suppressed, squads consolidating 20..90m around Sector 1!
    for (int t = 30; t <= 47; ++t) {
        if (t > 30) UpdateDirector(nullptr, state, actors, static_cast<float>(t));
        assert(!td1.atkCharge);
        for (int i = 0; i < 6; ++i) {
            const auto& ord = g_dir.squads[SquadKey(1, i)].order;
            assert(ord.task == SquadTask::AtkConsolidate);
            assert(!ord.chargeSquad && !IsBotAtkCharging(1, ord));
            assert(ord.hasTaskAnchor);
            const float dCon = Dist2D(ord.taskAnchorPos, sec1Pos);
            assert(dCon >= 2000.0f && dCon <= 9000.0f);
        }
        // Defender rapid setup: ForwardScreen, 1 DefCore + 5 DefForward fanned out!
        assert(td2.defPlaybook == DefPlaybook::ForwardScreen);
        int coreCnt = 0, fwdCnt = 0;
        for (int i = 0; i < 6; ++i) {
            const auto& ord2 = g_dir.squads[SquadKey(2, i)].order;
            assert(ord2.role == SquadRole::Defend && ord2.sectorIndex == 2);
            if (ord2.task == SquadTask::DefCore) coreCnt++;
            else if (ord2.task == SquadTask::DefForward) fwdCnt++;
        }
        assert(coreCnt == 1 && fwdCnt == 5);
    }

    // Phase 2 (Staging: t = 48..57s): MassedWave::Gather multi-lane staging toward Sector 2, atkCharge still suppressed!
    for (int t = 48; t <= 57; ++t) {
        UpdateDirector(nullptr, state, actors, static_cast<float>(t));
        assert(!td1.atkCharge);
        assert(td1.atkPlaybook == AtkPlaybook::MassedWave && td1.wavePhase == TeamDirector::WavePhase::Gather);
        std::set<int> stageLanes;
        for (int i = 0; i < 6; ++i) {
            const auto& ord = g_dir.squads[SquadKey(1, i)].order;
            assert(ord.task == SquadTask::AtkGather);
            assert(!ord.chargeSquad && ord.hasTaskAnchor);
            stageLanes.insert(ord.lane);
            const float dAtk = Dist2D(ord.taskAnchorPos, sec2Pos);
            assert(dAtk >= 7000.0f && dAtk <= 14500.0f);
        }
        assert(stageLanes.size() == 3);
    }

    // Phase 3 (Push: t = 58s+): transitions cleanly to MassedWave::Surge + atkCharge unlocked!
    UpdateDirector(nullptr, state, actors, 58.0f);
    assert(td1.atkPlaybook == AtkPlaybook::MassedWave && td1.wavePhase == TeamDirector::WavePhase::Surge);
    assert(td1.atkCharge);
    int surgeCharging = 0;
    for (int i = 0; i < 6; ++i) {
        const auto& ord = g_dir.squads[SquadKey(1, i)].order;
        assert(ord.task != SquadTask::AtkConsolidate && ord.task != SquadTask::AtkGather);
        if (ord.chargeSquad && IsBotAtkCharging(1, ord)) surgeCharging++;
    }
    assert(surgeCharging >= 3);

    // --- Part B: Warfare consolidation window (16s hold / 25s total) + critical defending recall never blocked ---
    g_dir = DirectorState{};
    alignas(8) uint8_t wState[0x800]{}, wSec[4][kSectorDataStride]{};
    wState[0x358] = 0; // Warfare
    wState[0x70C] = 10; wState[0x70D] = 11;
    TArrayRaw<uint8_t> wArr{ wSec[0], 4, 4 };
    std::memcpy(wState + 0x368, &wArr, sizeof(wArr));
    auto putW = [&](int idx, int off, float v) { std::memcpy(wSec[idx] + off, &v, sizeof(v)); };
    wSec[0][0] = 10; wSec[0][1] = 1; wSec[0][0x80] = 1; putW(0, 0x40, -50000.0f);
    wSec[1][0] = 1;  wSec[1][1] = 2; wSec[1][0x80] = 1; wSec[1][0x0D] = 3; putW(1, 0x40, 0.0f);
    wSec[2][0] = 2;  wSec[2][1] = 2; wSec[2][0x80] = 1; wSec[2][0x0D] = 0; putW(2, 0x40, 25000.0f);
    wSec[3][0] = 11; wSec[3][1] = 2; wSec[3][0x80] = 1; putW(3, 0x40, 50000.0f);

    std::vector<LivingActor> wActors;
    for (int i = 0; i < 5; ++i) {
        LivingActor a{};
        a.isBot = true; a.team = 1; a.platoonIdx = i; a.health = 100.0f;
        a.pos = { -500.0f, static_cast<float>(i - 2) * 800.0f, 88.0f };
        wActors.push_back(a);
        auto& sq = g_dir.squads[SquadKey(1, i)];
        sq.leaderAlive = true; sq.leaderPos = a.pos; sq.memberCount = 5;
    }
    UpdateDirector(nullptr, wState, wActors, 0.0f);
    // Team 1 captures Sector 1 -> unlocks Sector 2 as attack, Sector 1 as defend
    wSec[1][1] = 1; wSec[1][0x0D] = 2;
    wSec[2][0x0D] = 1;
    UpdateDirector(nullptr, wState, wActors, 20.0f);
    assert(!g_dir.isOffensive);
    assert(std::abs(g_dir.teams[1].consolidateHoldUntil - 36.0f) < 0.01f); // 20 + 16s Warfare
    assert(std::abs(g_dir.teams[1].consolidateUntil     - 45.0f) < 0.01f); // 20 + 25s Warfare

    // Enemy critically contests Team 1's defending Sector 1 during consolidation -> defending recall MUST NOT be blocked!
    putW(1, 0x6C, 0.45f);
    UpdateDirector(nullptr, wState, wActors, 25.0f);
    assert(g_dir.teams[1].defAlertLevel == 2);
    int recalledDefSquads = 0;
    for (int i = 0; i < 5; ++i) {
        const auto& ord = g_dir.squads[SquadKey(1, i)].order;
        if (ord.role == SquadRole::Defend && IsTeamDefUrgent(1, ord, false)) recalledDefSquads++;
    }
    assert(recalledDefSquads >= 2);

    g_stats           = savedStats;
    g_activeGarrisons = savedGrs;
    g_dir             = savedDir;
    g_cfg             = savedCfg;
    std::puts("PASS: Post-capture consolidation hold->stage->push (Off/War), critical recall safety & defender 25s setup");
}

static void testDefenderPerimeterFanAndCoreLeaderRim() {
    const Config savedCfg = g_cfg;
    const DirectorState savedDir = g_dir;
    const auto savedBots = g_bots;
    const auto savedGrs = g_activeGarrisons;
    const auto savedRun = g_fnSetRunning;
    const auto savedTgt = g_fnSetTargeting;

    g_cfg = Config{};
    g_cfg.enableDispersion = true;
    g_dir = DirectorState{};
    g_bots.clear();
    g_activeGarrisons.clear();
    g_fnSetRunning   = [](void*, bool, bool) {};
    g_fnSetTargeting = [](void*, bool) {};

    alignas(8) uint8_t state[0x800]{}, sectors[3][kSectorDataStride]{};
    state[0x358] = 3; // OffensiveWarfare
    state[0x70C] = 10; state[0x70D] = 11;
    TArrayRaw<uint8_t> sec{ sectors[0], 3, 3 };
    std::memcpy(state + 0x368, &sec, sizeof(sec));
    auto putF = [&](int idx, int off, float v) { std::memcpy(sectors[idx] + off, &v, sizeof(v)); };

    // Enemy approaches from -X (-450m) toward Defender strongpoint at (0, 0, 0)
    sectors[0][0] = 10; sectors[0][1] = 1; sectors[0][0x80] = 1; putF(0, 0x40, -45000.0f);
    sectors[1][0] = 2;  sectors[1][1] = 2; sectors[1][0x80] = 1; sectors[1][0x0D] = 1; putF(1, 0x40, 0.0f);
    sectors[2][0] = 11; sectors[2][1] = 2; sectors[2][0x80] = 1; putF(2, 0x40, 45000.0f);

    // Friendly defending Garrison inside strongpoint (-6m) to verify GR-safe OP spacing for SLs!
    g_activeGarrisons.push_back({ FVector{ -600.0f, 0.0f, 0.0f }, 2 });

    // Create 8 defending squads x 5 bots = 40 defenders (slot 0 = SL, slots 1..4 = members)
    constexpr int kNumSq = 8;
    constexpr int kPerSq = 5;
    alignas(8) unsigned char pawnBuf[kNumSq * kPerSq][0x1500]{};
    std::vector<LivingActor> actors;
    actors.reserve(kNumSq * kPerSq + 8);
    for (int s = 0; s < kNumSq; ++s) {
        auto& sq = g_dir.squads[SquadKey(2, s)];
        sq.memberCount = kPerSq;
        sq.leaderAlive = true;
        sq.leaderPos   = { 0.0f, 0.0f, 88.0f };
        for (int m = 0; m < kPerSq; ++m) {
            const int idx = s * kPerSq + m;
            LivingActor a{};
            a.pawn       = pawnBuf[idx];
            a.isBot      = true;
            a.team       = 2;
            a.platoonIdx = s;
            a.health     = 100.0f;
            a.hh         = 88.0f;
            a.pos        = { static_cast<float>((m - 2) * 200), static_cast<float>((s - 4) * 200), 88.0f };
            actors.push_back(a);

            auto& br = g_bots[a.pawn];
            br.team        = 2;
            br.platoonIdx  = s;
            br.slotInSquad = m;
            br.isLeader    = (m == 0);
            if (m == 0) sq.leaderPawn = a.pawn;
            sq.formation[m] = a.pawn;
        }
    }

    // Run director at t = 1.0f (inside defSetupUntil = 26.0f):
    // 1 DefCore squad + 7 DefForward squads fanned across 360-degree enemy-weighted perimeter!
    UpdateDirector(nullptr, state, actors, 1.0f);
    assert(g_dir.teams[2].defPlaybook == DefPlaybook::ForwardScreen);
    assert(g_dir.teams[2].defSetupUntil >= 25.0f);

    const FVector goalPos{ 0.0f, 0.0f, 0.0f };
    std::vector<FVector> leaderSlots;
    bool hasLeft = false, hasRight = false, hasFront = false, hasRear = false;

    for (const auto& a : actors) {
        auto& br = g_bots[a.pawn];
        auto& sq = g_dir.squads[SquadKey(2, a.platoonIdx)];
        PlanBotTacticalGoal(a, br, sq, actors, 1.0f);
        assert(br.hasDefSlot);
        const float dGoal = Dist2D(br.defSlotPos, goalPos);

        if (a.platoonIdx == 0) {
            assert(sq.order.task == SquadTask::DefCore);
            if (br.isLeader) {
                // DefCore SL holds outer rim / safe flank (34..52m) when defAlertLevel < 2!
                assert(br.defSlotIsCoreRim && br.defLayer == 1u);
                assert(dGoal >= 3400.0f && dGoal <= 5200.0f);
                assert(Dist2D(br.defSlotPos, g_activeGarrisons[0].pos) >= 3500.0f);
                leaderSlots.push_back(br.defSlotPos);
            } else {
                // DefCore non-leader members stay strictly inside 8..20m black cap circle!
                assert(!br.defSlotIsCoreRim && br.defLayer == 0u);
                assert(dGoal <= 2100.0f);
            }
        } else {
            assert(sq.order.task == SquadTask::DefForward);
            assert(br.defLayer == 1u);
            assert(dGoal >= 4500.0f && dGoal <= 15500.0f);
            if (br.isLeader) {
                leaderSlots.push_back(br.defSlotPos);
                // Approach axis is -X (ax=-1, ay=0, cx=0, cy=-1)
                const float along  = (br.defSlotPos.X - goalPos.X) * sq.order.ax + (br.defSlotPos.Y - goalPos.Y) * sq.order.ay;
                const float across = (br.defSlotPos.X - goalPos.X) * sq.order.cx + (br.defSlotPos.Y - goalPos.Y) * sq.order.cy;
                if (along  >  3500.0f) hasFront = true;
                if (along  < -3500.0f) hasRear  = true;
                if (across < -3000.0f) hasLeft  = true;
                if (across >  3000.0f) hasRight = true;
            }
        }
    }

    // All 8 defending Squad Leaders must spread across ALL quadrants AND stay >= 65m apart pairwise!
    assert(leaderSlots.size() == kNumSq);
    assert(hasFront && hasRear && hasLeft && hasRight);
    for (size_t i = 0; i < leaderSlots.size(); ++i) {
        for (size_t j = i + 1; j < leaderSlots.size(); ++j) {
            const float sep = Dist2D(leaderSlots[i], leaderSlots[j]);
            assert(sep >= 6500.0f);
        }
    }

    // Alert Level 1 (Contested): add 2 enemies inside cap circle -> DefCore members + 1 extra squad recalled;
    // DefCore SL still holds 34..52m rim (defAlertLevel < 2)!
    alignas(8) unsigned char enemyBuf[8][0x100]{};
    for (int e = 0; e < 2; ++e) {
        LivingActor ea{};
        ea.pawn = enemyBuf[e]; ea.isBot = true; ea.team = 1; ea.platoonIdx = 100 + e; ea.health = 100.0f;
        ea.pos = { 500.0f, static_cast<float>(e * 300), 88.0f };
        actors.push_back(ea);
    }
    UpdateDirector(nullptr, state, actors, 10.0f);
    assert(g_dir.teams[2].defAlertLevel == 1);
    {
        const auto& coreSlActor = actors[0];
        auto& coreSlBr = g_bots[coreSlActor.pawn];
        auto& coreSq   = g_dir.squads[SquadKey(2, 0)];
        assert(!IsTeamDefUrgent(2, coreSq.order, true));  // DefCore SL stays on rim at alert 1
        assert(IsTeamDefUrgent(2, coreSq.order, false));  // DefCore members recalled at alert 1
        PlanBotTacticalGoal(coreSlActor, coreSlBr, coreSq, actors, 10.0f);
        assert(coreSlBr.defSlotIsCoreRim && Dist2D(coreSlBr.defSlotPos, goalPos) >= 3400.0f);
    }

    // Alert Level 2 (Critical): cap progress >= 0.35 -> DefCore SL MUST immediately recall inside <= 21.5m!
    putF(1, 0x68, 0.35f); // progAxis = 0.35
    UpdateDirector(nullptr, state, actors, 12.0f);
    assert(g_dir.teams[2].defAlertLevel == 2);
    {
        const auto& coreSlActor = actors[0];
        auto& coreSlBr = g_bots[coreSlActor.pawn];
        auto& coreSq   = g_dir.squads[SquadKey(2, 0)];
        assert(IsTeamDefUrgent(2, coreSq.order, true));
        PlanBotTacticalGoal(coreSlActor, coreSlBr, coreSq, actors, 12.0f);
        assert(coreSlBr.defSlotUrgent && !coreSlBr.defSlotIsCoreRim);
        assert(Dist2D(coreSlBr.defSlotPos, goalPos) <= 2150.0f);
    }

    g_fnSetTargeting  = savedTgt;
    g_fnSetRunning    = savedRun;
    g_activeGarrisons = savedGrs;
    g_bots            = savedBots;
    g_dir             = savedDir;
    g_cfg             = savedCfg;
    std::puts("PASS: Defender 360-deg perimeter fan (>=65m SL spacing), DefCore SL 34..52m rim & alert 1/2 recall");
}

static void testForbidAiAtWeapons() {
    // 1. Pure predicate full truth table (forbid x isAtLauncher x isAtRifle)
    assert(!ShouldBlockBotAtWeapon(false, false, false));
    assert(!ShouldBlockBotAtWeapon(false, true,  false));
    assert(!ShouldBlockBotAtWeapon(false, false, true));
    assert(!ShouldBlockBotAtWeapon(false, true,  true));
    assert(!ShouldBlockBotAtWeapon(true,  false, false));
    assert( ShouldBlockBotAtWeapon(true,  true,  false));
    assert( ShouldBlockBotAtWeapon(true,  false, true));
    assert( ShouldBlockBotAtWeapon(true,  true,  true));

    // 2. End-to-end weapon-name classification with ForbidAiAtWeapons ON/OFF
    const char* kBlockedAtNames[] = {
        "Weap_Bazooka_V2_C", "Weap_PanzerSchreck_V2_C", "Weap_Panzershreck_C",
        "Weap_PIAT_C", "Weap_M1A1Rocket_C", "Weap_Panzerfaust_C",
        "Weap_PTRS41_V2_C", "Weap_BoysATRifle_C"
    };
    for (const char* nm : kBlockedAtNames) {
        const bool isL = IsAtRocketLauncherName(nm);
        const bool isR = IsAtRifleName(nm);
        assert(isL || isR);
        assert(!ShouldBlockBotAtWeapon(false, isL, isR));
        assert( ShouldBlockBotAtWeapon(true,  isL, isR));
    }
    const char* kAllowedNormalNames[] = {
        "Weap_Kar98_V2_C", "Weap_M1Garand_V2_C", "Weap_MP40_V2_C",
        "Weap_MG42_V2_C", "Weap_Colt1911_V2_C", "Weap_Mosin1891_V2_C"
    };
    for (const char* nm : kAllowedNormalNames) {
        const bool isL = IsAtRocketLauncherName(nm);
        const bool isR = IsAtRifleName(nm);
        assert(!isL && !isR);
        assert(!ShouldBlockBotAtWeapon(true, isL, isR));
    }

    // 3. Runtime UpdateAntiTank immediate abort & hunt suppression when forbidAiAtWeapons=true
    const Config savedCfg       = g_cfg;
    const auto savedEquip       = g_fnCharEquipWeapon;
    const auto savedStartFire   = g_fnWeapStartFire;
    const auto savedStopFire    = g_fnWeapStopFire;

    g_fnCharEquipWeapon = [](void*, void*, bool) {};
    g_fnWeapStartFire   = [](void*, uint8_t) {};
    g_fnWeapStopFire    = [](void*, uint8_t, bool) {};

    alignas(8) unsigned char pawnBuf[0x1500]{};
    alignas(8) unsigned char atWeapBuf[0x100]{};
    LivingActor a{};
    a.pawn   = pawnBuf;
    a.weapon = atWeapBuf;
    a.isBot  = true;
    a.team   = 1;
    a.role   = 7; // AntiTank
    a.health = 100.0f;

    BotRuntime br{};
    br.atEngaging  = true;
    br.atReloading = true;
    br.atTank      = reinterpret_cast<void*>(0x12345678ULL);
    br.atWeapon    = atWeapBuf;
    br.atShotsLeft = 2;
    br.atHuntUntil = 99.0f;
    br.firing      = true;

    // Verify default config is false
    assert(Config{}.forbidAiAtWeapons == false);

    g_cfg.forbidAiAtWeapons = true;
    int traceBudget = 16;
    std::vector<LivingActor> actors{ a };
    const bool engaged = UpdateAntiTank(nullptr, a, br, actors, 20.0f, traceBudget, nullptr);
    assert(!engaged);
    assert(!br.atEngaging && !br.atReloading);
    assert(br.atTank == nullptr && br.atWeapon == nullptr && br.atShotsLeft == 0);
    assert(br.atHuntUntil == 0.0f);
    assert(!br.firing);
    assert(br.nextAtAt >= 21.99f);

    g_fnWeapStopFire    = savedStopFire;
    g_fnWeapStartFire   = savedStartFire;
    g_fnCharEquipWeapon = savedEquip;
    g_cfg               = savedCfg;
    std::puts("PASS: Req 2 ForbidAiAtWeapons predicate, rocket+AT-rifle classification & UpdateAntiTank abort");
}

static void testPlayerTankGodPredicate() {
    assert(!ShouldNullifyPlayerTankDamage(false, false, false));
    assert(!ShouldNullifyPlayerTankDamage(false, true,  false));
    assert(!ShouldNullifyPlayerTankDamage(false, false, true));
    assert(!ShouldNullifyPlayerTankDamage(false, true,  true));
    assert(!ShouldNullifyPlayerTankDamage(true,  false, false));
    assert(!ShouldNullifyPlayerTankDamage(true,  true,  false)); // AI-only or empty tank
    assert(!ShouldNullifyPlayerTankDamage(true,  false, true));  // soft-skin truck/jeep
    assert( ShouldNullifyPlayerTankDamage(true,  true,  true));  // human inside tank/SPG/recon
    std::puts("PASS: Req 3 ShouldNullifyPlayerTankDamage full truth table");
}

static void testDefSpGrRespawnStateMachineAndDirector() {
    // 1. Pure DefGrRespawnTracker state-machine transitions & edge cases
    DefGrRespawnTracker tr{};
    DefGrRespawnInput in{};
    in.enabled         = true;
    in.windowSec       = 120.0f;
    in.defSector       = 3;
    in.hasDefSector    = true;
    in.defSectorAgeSec = 5.0f;
    in.hasDefCircleGr  = false;
    in.defInCircle     = 4;
    in.atkInDefCircle  = 0;
    in.ownPower        = 12.0f;
    in.enemyPower      = 0.0f;
    in.enemyProg       = 0.0f;
    in.prevEnemyProg   = 0.0f;
    in.now             = 5.0f;

    // Never saw a friendly GR -> must NOT arm even after settle
    assert(!tr.Step(in));
    assert(!tr.seenDefGr && !tr.grLostPending);
    in.defSectorAgeSec = 20.0f;
    in.now             = 20.0f;
    assert(!tr.Step(in));
    assert(!tr.grLostPending);

    // Observe friendly GR BEFORE settle -> marks seenDefGr, but losing before 12s settle must NOT arm
    tr.Reset();
    in.defSectorAgeSec = 5.0f;
    in.hasDefCircleGr  = true;
    in.now             = 5.0f;
    assert(!tr.Step(in));
    assert(tr.seenDefGr && !tr.grLostPending);
    in.defSectorAgeSec = 10.0f;
    in.hasDefCircleGr  = false;
    in.now             = 10.0f;
    assert(!tr.Step(in));
    assert(!tr.grLostPending);

    // Lose friendly GR AFTER 12s settle -> arms at t=15.0f
    in.defSectorAgeSec = 15.0f;
    in.now             = 15.0f;
    assert(!tr.Step(in));
    assert(tr.grLostPending && std::abs(tr.grLostAt - 15.0f) < 0.01f);

    // While attackers contest circle (enemyProg rising or enemy dominates), reclaimHoldSec stays 0
    in.defInCircle    = 2;
    in.atkInDefCircle = 3;
    in.ownPower       = 6.0f;
    in.enemyPower     = 9.0f;
    in.enemyProg      = 0.25f;
    in.prevEnemyProg  = 0.20f;
    assert(!DefGrRespawnTracker::IsCircleReclaimed(in));
    for (int t = 16; t <= 140; ++t) {
        in.now = static_cast<float>(t);
        assert(!tr.Step(in));
    }
    assert(tr.reclaimHoldSec == 0.0f);

    // Even with defInCircle > atkInDefCircle, if atkInDefCircle > 0 and enemyProg >= 0.10 -> NOT reclaimed yet
    in.defInCircle    = 4;
    in.atkInDefCircle = 1;
    in.ownPower       = 12.0f;
    in.enemyPower     = 3.0f;
    in.enemyProg      = 0.12f;
    in.prevEnemyProg  = 0.15f;
    assert(!DefGrRespawnTracker::IsCircleReclaimed(in));
    in.now = 141.0f;
    assert(!tr.Step(in));

    // Defenders reclaim circle (atkInDefCircle=0, ownPower>=enemyPower, prog decaying): needs 3.0s continuous hold!
    in.atkInDefCircle = 0;
    in.enemyPower     = 0.0f;
    in.enemyProg      = 0.05f;
    in.prevEnemyProg  = 0.08f;
    assert(DefGrRespawnTracker::IsCircleReclaimed(in));
    in.now = 142.0f; assert(!tr.Step(in)); // hold = 1s
    in.now = 143.0f; assert(!tr.Step(in)); // hold = 2s
    // Brief break resets hold timer!
    in.defInCircle = 0;
    in.now = 144.0f; assert(!tr.Step(in));
    assert(tr.reclaimHoldSec == 0.0f);
    // Re-enter and hold 3 full seconds (145, 146, 147) -> triggers on 147!
    in.defInCircle = 3;
    in.now = 145.0f; assert(!tr.Step(in)); // hold = 1s
    in.now = 146.0f; assert(!tr.Step(in)); // hold = 2s
    in.now = 147.0f; assert( tr.Step(in)); // hold = 3s & elapsed=132>=120 -> TRIGGER!

    // 30s retry cooldown: must NOT fire again at 148..176 even while holding
    for (int t = 148; t <= 176; ++t) {
        in.now = static_cast<float>(t);
        assert(!tr.Step(in));
    }
    // After 30s cooldown (t=177, hold accumulated >=3s) -> retries once
    in.now = 177.0f;
    assert(tr.Step(in));

    // Friendly GR reappears -> clears pending state cleanly
    in.hasDefCircleGr = true;
    in.now            = 178.0f;
    assert(!tr.Step(in));
    assert(tr.seenDefGr && !tr.grLostPending && tr.grLostAt < 0.0f);

    // Early reclaim BEFORE windowSec completes must wait until elapsed >= windowSec (and clamp windowSec 30..900)
    in.hasDefCircleGr = false;
    in.windowSec      = 10.0f; // must clamp to 30s!
    in.now            = 200.0f;
    assert(!tr.Step(in)); // grLostAt = 200.0f
    for (int t = 201; t <= 229; ++t) {
        in.now = static_cast<float>(t);
        assert(!tr.Step(in)); // clamped 30s window not yet elapsed
    }
    in.now = 230.0f;
    assert(tr.Step(in)); // elapsed=30s >= clamped 30s & held >= 3s!

    // Toggle OFF immediately cancels pending loss
    in.hasDefCircleGr = true;
    in.now            = 231.0f;
    assert(!tr.Step(in));
    in.hasDefCircleGr = false;
    in.now            = 232.0f;
    assert(!tr.Step(in));
    assert(tr.grLostPending);
    in.enabled = false;
    in.now     = 233.0f;
    assert(!tr.Step(in));
    assert(!tr.grLostPending);
    in.enabled = true;

    // Sector flip / capture immediately resets tracker
    in.hasDefCircleGr = true;  in.now = 240.0f; assert(!tr.Step(in));
    in.hasDefCircleGr = false; in.now = 241.0f; assert(!tr.Step(in));
    assert(tr.grLostPending);
    in.defSector = 4; // sector captured -> defending new sector 4
    in.now       = 242.0f;
    assert(!tr.Step(in));
    assert(tr.trackedSector == 4 && !tr.seenDefGr && !tr.grLostPending);

    // 2. End-to-end UpdateDirector integration test writing def_gr_respawn_req.txt
    const Config savedCfg        = g_cfg;
    const DirectorState savedDir = g_dir;
    const auto savedGrs          = g_activeGarrisons;
    const uint32_t savedSeq      = g_defGrRespawnReqSeq;
    wchar_t savedPath[MAX_PATH]{};
    std::memcpy(savedPath, g_defGrRespawnReqPath, sizeof(savedPath));

    wchar_t tmpDir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpDir);
    std::swprintf(g_defGrRespawnReqPath, MAX_PATH, L"%ls\\hllbotfix_test_def_gr_respawn_req.txt", tmpDir);
    DeleteFileW(g_defGrRespawnReqPath);

    g_cfg = Config{};
    assert(g_cfg.enableDefSpGrRespawn == true && g_cfg.defSpGrRespawnSec == 120);
    g_cfg.defSpGrRespawnSec = 30;
    g_dir = DirectorState{};
    g_activeGarrisons.clear();

    alignas(8) uint8_t state[0x800]{}, sectors[3][kSectorDataStride]{};
    state[0x358] = 0; // Warfare
    state[0x70C] = 10; state[0x70D] = 11;
    TArrayRaw<uint8_t> sec{ sectors[0], 3, 3 };
    std::memcpy(state + 0x368, &sec, sizeof(sec));
    auto putF = [&](int idx, int off, float v) { std::memcpy(sectors[idx] + off, &v, sizeof(v)); };

    sectors[0][0] = 10; sectors[0][1] = 1; sectors[0][0x80] = 1; putF(0, 0x40, -50000.0f);
    sectors[1][0] = 2;  sectors[1][1] = 2; sectors[1][0x80] = 1; sectors[1][0x0D] = 3; putF(1, 0x40, 0.0f);
    sectors[2][0] = 11; sectors[2][1] = 2; sectors[2][0x80] = 1; putF(2, 0x40, 50000.0f);
    putF(1, 0x74, 12.0f); // powerAllies (team 2 ownPower)
    putF(1, 0x70, 0.0f);  // powerAxis

    // Place defending friendly GR inside strongpoint (0,0,0) and 3 defenders inside circle
    g_activeGarrisons.push_back({ FVector{ 500.0f, 0.0f, 0.0f }, 2 });
    std::vector<LivingActor> actors;
    for (int i = 0; i < 3; ++i) {
        LivingActor a{};
        a.isBot = true; a.team = 2; a.platoonIdx = i; a.health = 100.0f;
        a.pos = { static_cast<float>(i * 200), 0.0f, 88.0f };
        actors.push_back(a);
    }

    // Settle sector for t = 0..14 with GR intact
    for (int t = 0; t <= 14; ++t) {
        UpdateDirector(nullptr, state, actors, static_cast<float>(t));
    }
    assert(g_dir.teams[2].defGrRespawn.seenDefGr);
    assert(!g_dir.teams[2].defGrRespawn.grLostPending);
    assert(GetFileAttributesW(g_defGrRespawnReqPath) == INVALID_FILE_ATTRIBUTES);

    // Destroy defender GR at t = 15 -> arms; run t = 15..44 (29s elapsed -> NOT yet!)
    g_activeGarrisons.clear();
    for (int t = 15; t <= 44; ++t) {
        UpdateDirector(nullptr, state, actors, static_cast<float>(t));
    }
    assert(g_dir.teams[2].defGrRespawn.grLostPending);
    assert(GetFileAttributesW(g_defGrRespawnReqPath) == INVALID_FILE_ATTRIBUTES);

    // At t = 45 (30s elapsed & circle held >= 3s) -> MUST write def_gr_respawn_req.txt!
    UpdateDirector(nullptr, state, actors, 45.0f);
    assert(GetFileAttributesW(g_defGrRespawnReqPath) != INVALID_FILE_ATTRIBUTES);
    {
        FILE* fp = _wfopen(g_defGrRespawnReqPath, L"rb");
        assert(fp != nullptr);
        char line[192]{};
        assert(std::fgets(line, sizeof(line), fp) != nullptr);
        std::fclose(fp);
        unsigned rSeq = 0, rTeam = 0;
        int rSec = -1;
        assert(std::sscanf(line, "%u|%u|%d|", &rSeq, &rTeam, &rSec) == 3);
        assert(rSeq == g_defGrRespawnReqSeq && rTeam == 2u && rSec == 2);
    }

    DeleteFileW(g_defGrRespawnReqPath);
    std::memcpy(g_defGrRespawnReqPath, savedPath, sizeof(savedPath));
    g_defGrRespawnReqSeq = savedSeq;
    g_activeGarrisons    = savedGrs;
    g_dir                = savedDir;
    g_cfg                = savedCfg;
    std::puts("PASS: Req 4a DefGrRespawnTracker transitions, clamping, cooldown & UpdateDirector IPC emission");
}

static void testGarrisonBombTankDamagePolicy() {
    // 1. Policy decision matrix (Req 1a: AllowBombTankDestroyGR applies STRICTLY to defender strongpoint GRs!)
    assert(EvaluateGarrisonDamagePolicy(false, false, false, 3, true)  == GarrisonDamageAction::PassThrough);
    assert(EvaluateGarrisonDamagePolicy(false, false, true,  3, true)  == GarrisonDamageAction::PassThrough); // Outpost untouched
    assert(EvaluateGarrisonDamagePolicy(true,  false, true,  4, false) == GarrisonDamageAction::PassThrough); // Outpost untouched
    assert(EvaluateGarrisonDamagePolicy(false, true,  false, 3, true)  == GarrisonDamageAction::PassThrough); // Manual/satchel untouched
    assert(EvaluateGarrisonDamagePolicy(true,  true,  false, 4, false) == GarrisonDamageAction::PassThrough); // Non-bomb/tank untouched
    // Defending strongpoint (black-circle) GR respects AllowBombTankDestroyGR
    assert(EvaluateGarrisonDamagePolicy(false, true,  true,  3, true)  == GarrisonDamageAction::Block);
    assert(EvaluateGarrisonDamagePolicy(false, true,  true,  4, true)  == GarrisonDamageAction::Block);
    assert(EvaluateGarrisonDamagePolicy(true,  true,  true,  3, true)  == GarrisonDamageAction::AllowOverrideToDft3);
    assert(EvaluateGarrisonDamagePolicy(true,  true,  true,  4, true)  == GarrisonDamageAction::AllowOverrideToDft3);
    // Attacking GRs (atk1/atk2/atk_flank) and non-black-circle GRs (def_rear/def_mid) are ALWAYS immune!
    assert(EvaluateGarrisonDamagePolicy(true,  true,  true,  3, false) == GarrisonDamageAction::Block);
    assert(EvaluateGarrisonDamagePolicy(true,  true,  true,  4, false) == GarrisonDamageAction::Block);
    assert(EvaluateGarrisonDamagePolicy(false, true,  true,  3, false) == GarrisonDamageAction::Block);
    assert(EvaluateGarrisonDamagePolicy(false, true,  true,  4, false) == GarrisonDamageAction::Block);

    // 1b. Req 1a strongpoint black-circle defender GR classifier (Warfare & Offensive)
    SectorStrongpointSnapshot secs[3]{};
    // Sector 0: locked rear sector owned by Team 1 (inPlay = false)
    secs[0].inPlay = false; secs[0].owningTeam = 1; secs[0].posX = -40000.0f; secs[0].posY = 0.0f; secs[0].radiusCm = 5500.0f;
    // Sector 1: active strongpoint owned by Team 1 (inPlay = true) at (0, 0)
    secs[1].inPlay = true;  secs[1].owningTeam = 1; secs[1].posX = 0.0f;      secs[1].posY = 0.0f; secs[1].radiusCm = 5500.0f;
    // Sector 2: active strongpoint owned by Team 2 (inPlay = true) at (+300m, 0)
    secs[2].inPlay = true;  secs[2].owningTeam = 2; secs[2].posX = 30000.0f;  secs[2].posY = 0.0f; secs[2].radiusCm = 5500.0f;

    // Warfare (offensiveAttackerTeam == 0):
    assert( IsGarrisonDefendingStrongpointBlackCircle(1,     0.0f,     0.0f, 0, secs, 3)); // Team 1 center of own active SP
    assert( IsGarrisonDefendingStrongpointBlackCircle(1,  7000.0f,     0.0f, 0, secs, 3)); // Exact 70m boundary (55m + 15m)
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1,  7010.0f,     0.0f, 0, secs, 3)); // Outside 70m -> immune
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1, -15000.0f,    0.0f, 0, secs, 3)); // def_rear (~150m behind) -> immune
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1, -40000.0f,    0.0f, 0, secs, 3)); // Locked rear sector (inPlay=false) -> immune
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1,  28000.0f,    0.0f, 0, secs, 3)); // Team 1 atk GR near enemy SP -> immune
    assert( IsGarrisonDefendingStrongpointBlackCircle(2,  31000.0f, 1000.0f, 0, secs, 3)); // Team 2 defending SP GR
    assert(!IsGarrisonDefendingStrongpointBlackCircle(2,   1000.0f,    0.0f, 0, secs, 3)); // Team 2 atk GR near Team 1 SP -> immune

    // Offensive (Allies=2 attacking Axis=1 defending Sector 1):
    assert( IsGarrisonDefendingStrongpointBlackCircle(1,     0.0f,     0.0f, 2, secs, 3)); // Defender black-circle GR -> vulnerable if enabled
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1, -15000.0f,    0.0f, 2, secs, 3)); // Defender def_rear GR -> ALWAYS immune
    assert(!IsGarrisonDefendingStrongpointBlackCircle(2,  30000.0f,    0.0f, 2, secs, 3)); // Attacker GR ALWAYS immune even near own sector!
    assert(!IsGarrisonDefendingStrongpointBlackCircle(2,      0.0f,    0.0f, 2, secs, 3)); // Attacker atk_flank GR ALWAYS immune!

    // Offensive (Axis=1 attacking Allies=2 defending Sector 2):
    assert( IsGarrisonDefendingStrongpointBlackCircle(2,  30000.0f,    0.0f, 1, secs, 3)); // Allies defender SP GR
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1,      0.0f,    0.0f, 1, secs, 3)); // Axis attacker GR ALWAYS immune!

    // Invalid inputs
    assert(!IsGarrisonDefendingStrongpointBlackCircle(0, 0.0f, 0.0f, 0, secs, 3));
    assert(!IsGarrisonDefendingStrongpointBlackCircle(3, 0.0f, 0.0f, 0, secs, 3));
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1, 0.0f, 0.0f, 0, nullptr, 3));
    assert(!IsGarrisonDefendingStrongpointBlackCircle(1, 0.0f, 0.0f, 0, secs, 0));

    // 2. Positive tokens (bombing, precision, artillery, tank & SPG shells)
    const char* kPosTokens[] = {
        "BP_BombingRun_Explosion_C", "DT_Bomb_Carpet_C", "BP_DiveBomber_Bomb_C",
        "DT_PrecisionStrike_C", "BP_Stuka_Bomb_C", "BP_P47_Bomb_C",
        "BP_Katyusha_Rocket_C", "BP_Howitzer_Shell_HE_C", "DT_Artillery_HE_C",
        "BP_SPA_Shell_HE_C", "BP_SPA_Petard_C", "BP_Brummbar_Shell_C",
        "BP_Bishop_Shell_C", "BP_Churchill_AVRE_Shell_C", "DT_Tank_75mm_HE_C",
        "DT_Tank_88mm_AP_C", "DT_105mm_HE_C", "DT_152mm_HE_C", "DT_76mm_AP_C",
        "DT_50mm_AP_C", "DT_37mm_HE_C", "DT_20mm_HE_C", "DT_Shell_AP_C",
        "DT_Shell_HE_C", "DT_AP_Shell_C", "DT_HE_Shell_C", "DT_ArmourCannon_C"
    };
    for (const char* tok : kPosTokens) {
        assert(IsBombingOrTankDamageToken(tok));
    }

    // 3. Negative exclusions (infantry AT rockets, AT rifles, satchels, mines, smoke, strafe, small arms)
    const char* kNegTokens[] = {
        nullptr, "", "BP_Howitzer_Shell_Smoke_C", "DT_Tank_75mm_Smoke_C",
        "Weap_Bazooka_V2_C", "DT_Bazooka_Rocket_C", "Weap_PanzerSchreck_V2_C",
        "Weap_Panzershreck_C", "Weap_PIAT_C", "Weap_Panzerfaust_C",
        "Weap_PTRS41_V2_C", "Weap_BoysATRifle_C", "Weap_GerSatchel_C",
        "BP_ATMine_C", "BP_APMine_C", "BP_FragGrenade_C", "BP_Molotov_C",
        "DT_Flamethrower_C", "BP_StrafingRun_C", "DT_Strafe_C",
        "Weap_Kar98_V2_C", "Weap_MG42_V2_C"
    };
    for (const char* tok : kNegTokens) {
        assert(!IsBombingOrTankDamageToken(tok));
    }
    std::puts("PASS: Req 1a/4b Garrison strongpoint classifier (Warfare+Offensive), policy matrix & token exclusions");
}

static void testTeamSwitchPolicy() {
    const TeamSwitchPolicy on = EvaluateTeamSwitchPolicy(true);
    assert(on.allowSwitch && on.clearCooldown && on.disableAutoBalance);
    assert(on.targetMaxPlayers == 254u && on.targetAutoBalanceThreshold == 255u);

    const TeamSwitchPolicy off = EvaluateTeamSwitchPolicy(false);
    assert(!off.allowSwitch && !off.clearCooldown && !off.disableAutoBalance);
    assert(off.targetMaxPlayers == 100u && off.targetAutoBalanceThreshold == 2u);
    std::puts("PASS: Req 2 EvaluateTeamSwitchPolicy (FreeTeamSwitch ON/OFF)");
}

static void testPlayerBuildPolicy() {
    const PlayerBuildPolicy on = EvaluatePlayerBuildPolicy(true);
    assert(on.enabled);
    assert(on.suppliesCost == 0);
    assert(on.maxDeployedPerPlayer == 255u && on.maxDeployedPerTeam == 255u);
    assert(on.minSpacingCm == 0.0f);
    assert(std::abs(on.placementDurationCapSec - 0.25f) < 1e-4f);
    assert(std::abs(on.hammerTickRateSec - 0.15f) < 1e-4f);
    assert(on.hammerWorkPerTick == 1000u);
    assert(std::abs(on.hammerSalvageTimeSec - 1.0f) < 1e-4f);

    const PlayerBuildPolicy off = EvaluatePlayerBuildPolicy(false);
    assert(!off.enabled);
    assert(off.maxDeployedPerPlayer == 1u && off.maxDeployedPerTeam == 8u);
    assert(std::abs(off.placementDurationCapSec - 4.0f) < 1e-4f);
    assert(std::abs(off.hammerTickRateSec - 1.0f) < 1e-4f);
    assert(off.hammerWorkPerTick == 1u);
    assert(std::abs(off.hammerSalvageTimeSec - 10.0f) < 1e-4f);

    // Placement duration cap helper
    assert(std::abs(ComputeEffectivePlacementDuration(false, 4.0f) - 4.0f) < 1e-4f);
    assert(std::abs(ComputeEffectivePlacementDuration(true,  4.0f) - 0.25f) < 1e-4f);
    assert(std::abs(ComputeEffectivePlacementDuration(true,  0.25f) - 0.25f) < 1e-4f);
    assert(std::abs(ComputeEffectivePlacementDuration(true,  0.10f) - 0.10f) < 1e-4f);
    assert(std::abs(ComputeEffectivePlacementDuration(true,  0.0f) - 0.0f) < 1e-4f);
    assert(std::abs(ComputeEffectivePlacementDuration(true, -1.0f) + 1.0f) < 1e-4f);
    std::puts("PASS: Req 3 EvaluatePlayerBuildPolicy & ComputeEffectivePlacementDuration (InstantFreeBuild)");
}

static void testSatchelPlacementPolicy() {
    // Disabled -> always false regardless of surface hit or placement type
    for (uint8_t pt = 0; pt <= 3; ++pt) {
        assert(!ShouldAllowUnrestrictedSatchelSurface(false, pt, false));
        assert(!ShouldAllowUnrestrictedSatchelSurface(false, pt, true));
    }
    // Enabled -> rejects empty sky (type=0, no hit), accepts all solid hits (world/attach/ground)
    assert(!ShouldAllowUnrestrictedSatchelSurface(true, 0u, false)); // empty sky rejected!
    assert( ShouldAllowUnrestrictedSatchelSurface(true, 0u, true));  // solid world/ground hit accepted
    assert( ShouldAllowUnrestrictedSatchelSurface(true, 1u, true));  // wall/ceiling/vehicle attach accepted
    assert( ShouldAllowUnrestrictedSatchelSurface(true, 2u, false)); // ground placement accepted
    assert( ShouldAllowUnrestrictedSatchelSurface(true, 2u, true));
    std::puts("PASS: Req 5 ShouldAllowUnrestrictedSatchelSurface (solid surfaces allowed, empty sky rejected)");
}

static void testFactionOverridePolicy() {
    using namespace HLLFaction;

    // 1. MapOptionToEFaction full sweep (-100..99)
    for (int opt = -100; opt <= 99; ++opt) {
        const int expected = (opt >= 1 && opt <= 6) ? (opt - 1) : -1;
        assert(MapOptionToEFaction(opt) == expected);
        assert(ShouldSuppressOverrideData(opt) == (expected >= 0));
    }

    // 2. ResolveTeamFaction: default, cross-theater, swapped sides & Civil War
    for (uint8_t nat = 0; nat <= 5; ++nat) {
        assert(ResolveTeamFaction(nat, 0)  == nat);
        assert(ResolveTeamFaction(nat, -1) == nat);
        assert(ResolveTeamFaction(nat, 7)  == nat);
        for (int opt = 1; opt <= 6; ++opt) {
            assert(ResolveTeamFaction(nat, opt) == static_cast<uint8_t>(opt - 1));
        }
    }
    // Cross-theater: US (2->1) vs RUS (3->2) on a native GER(0)/US(1) map
    assert(ResolveTeamFaction(0, 2) == 1 && ResolveTeamFaction(1, 3) == 2);
    // Cross-theater: GB (4->3) vs RUS (3->2)
    assert(ResolveTeamFaction(0, 4) == 3 && ResolveTeamFaction(1, 3) == 2);
    // Civil War explicit: US vs US (2,2) -> (1,1)
    assert(ResolveTeamFaction(0, 2) == 1 && ResolveTeamFaction(1, 2) == 1);
    // Civil War implicit: Team 1 Map Default (0 -> native GER 0) vs Team 2 GER (1 -> 0)
    assert(ResolveTeamFaction(0, 0) == 0 && ResolveTeamFaction(1, 1) == 0);

    // 3. ShouldSuppressTeamOverrideData: default, single-side, cross-theater & Civil War safety
    // Native GER(0)/US(1), no overrides -> neither team suppressed
    assert(!ShouldSuppressTeamOverrideData(1, 0, 1, 0, 0));
    assert(!ShouldSuppressTeamOverrideData(2, 0, 1, 0, 0));
    // Invalid teams never suppressed
    assert(!ShouldSuppressTeamOverrideData(0, 0, 1, 3, 4));
    assert(!ShouldSuppressTeamOverrideData(3, 0, 1, 3, 4));
    // Single-side non-Civil-War override: Team 1=RUS(3->2), Team 2=Default(US=1)
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 3, 0));
    assert(!ShouldSuppressTeamOverrideData(2, 0, 1, 3, 0));
    // Single-side non-Civil-War override: Team 1=Default(GER=0), Team 2=GB(4->3)
    assert(!ShouldSuppressTeamOverrideData(1, 0, 1, 0, 4));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 0, 4));
    // Cross-theater (RUS vs GB): both teams suppressed
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 3, 4));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 3, 4));
    // Explicit Civil War (US vs US, GER vs GER, RUS vs RUS): BOTH teams suppressed
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 2, 2));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 2, 2));
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 1, 1));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 1, 1));
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 3, 3));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 3, 3));
    // Implicit Civil War (Team 1=Default GER vs Team 2=GER): BOTH teams suppressed!
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 0, 1));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 0, 1));
    // Implicit Civil War (Team 1=US vs Team 2=Default US): BOTH teams suppressed!
    assert( ShouldSuppressTeamOverrideData(1, 0, 1, 2, 0));
    assert( ShouldSuppressTeamOverrideData(2, 0, 1, 2, 0));

    // 4. UMapMeta inner-object extraction (+0x30) & active-meta matching
    {
        alignas(8) uint8_t uMapMetaObj[0x80]{};
        alignas(8) uint8_t innerTemplate[0x80]{};
        alignas(8) uint8_t unrelatedObj[0x80]{};
        const void* const fakeUMapMetaVtbl = reinterpret_cast<const void*>(0x14353EAD8ULL);
        const void* const fakeTemplateVtbl = reinterpret_cast<const void*>(0x14338D570ULL);
        void* innerPtr = innerTemplate;

        std::memcpy(uMapMetaObj + 0x00, &fakeUMapMetaVtbl, sizeof(fakeUMapMetaVtbl));
        std::memcpy(uMapMetaObj + 0x30, &innerPtr,         sizeof(innerPtr));
        std::memcpy(innerTemplate + 0x00, &fakeTemplateVtbl, sizeof(fakeTemplateVtbl));
        std::memcpy(innerTemplate + 0x30, &unrelatedObj,     sizeof(void*)); // arbitrary field at +0x30

        assert(ExtractUMapMetaInnerObject(nullptr, fakeUMapMetaVtbl) == nullptr);
        assert(ExtractUMapMetaInnerObject(uMapMetaObj, nullptr) == nullptr);
        assert(ExtractUMapMetaInnerObject(uMapMetaObj, fakeUMapMetaVtbl) == innerTemplate);
        // Non-UMapMeta vtable MUST NOT dereference +0x30 as inner UObject*
        assert(ExtractUMapMetaInnerObject(innerTemplate, fakeUMapMetaVtbl) == nullptr);

        // MatchesActiveMapMeta matches BOTH outer UMapMeta* and unwrapped inner object, never unrelated objects
        assert( MatchesActiveMapMeta(uMapMetaObj,   uMapMetaObj, innerTemplate));
        assert( MatchesActiveMapMeta(innerTemplate, uMapMetaObj, innerTemplate));
        assert(!MatchesActiveMapMeta(unrelatedObj,  uMapMetaObj, innerTemplate));
        assert(!MatchesActiveMapMeta(nullptr,       uMapMetaObj, innerTemplate));
        assert(!MatchesActiveMapMeta(uMapMetaObj,   nullptr,     innerTemplate));
        // Null inner pointer still matches outer UMapMeta* cleanly
        assert( MatchesActiveMapMeta(uMapMetaObj,   uMapMetaObj, nullptr));
        assert(!MatchesActiveMapMeta(innerTemplate, uMapMetaObj, nullptr));
    }

    // 5. SetOverrides clamping, HasActiveOverride & safe offline lifecycle
    SetOverrides(0, 0);
    assert(!HasActiveOverride());
    SetOverrides(2, 0);
    assert(HasActiveOverride());
    SetOverrides(0, 3);
    assert(HasActiveOverride());
    SetOverrides(2, 3);
    assert(HasActiveOverride());
    SetOverrides(99, -5); // both OOB clamp to kOptDefault (0)
    assert(!HasActiveOverride());
    SetOverrides(4, 99);
    assert(HasActiveOverride());
    OnListenServerTick(nullptr, nullptr, false);
    Shutdown();
    assert(!HasActiveOverride());
    std::puts("PASS: Req 4c HLLFaction mapping, UMapMeta unwrap, cross-theater, Civil War & lifecycle");
}

static std::vector<std::string> g_factionTestLogs;
static void captureFactionTestLog(const char* msg) {
    if (msg) g_factionTestLogs.emplace_back(msg);
}

static bool g_mockNetDriverIsServer = false;
static uint8_t mockNetDriverIsServerFn(void*) {
    return g_mockNetDriverIsServer ? 1u : 0u;
}

static void* g_mockCurrentMapMetaPtr = nullptr;

static void runSyntheticFactionTargetTest(HLLBuild::Target target) {
    using namespace HLLFaction;
    const bool isSteam = (target == HLLBuild::Target::Steam);
    assert(isSteam || target == HLLBuild::Target::Epic);

    // Reserve & commit a synthetic PE32+ address space covering all verified Steam/Epic RVAs
    constexpr size_t kImgSize = 0x04C50000u;
    uint8_t* img = static_cast<uint8_t*>(
        VirtualAlloc(nullptr, kImgSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    assert(img != nullptr);
    const uintptr_t base = reinterpret_cast<uintptr_t>(img);

    // 1. Populate exact PE32+ header for Steam or Epic
    const uint16_t mz = 0x5A4Du;
    const uint32_t lfanew = 0x80u;
    const uint32_t peSig = 0x00004550u;
    const uint16_t optMagic = 0x020Bu;
    const uint32_t soi = isSteam ? HLLBuild::kSteamSizeOfImage : HLLBuild::kEpicSizeOfImage;
    const uint32_t ts  = isSteam ? HLLBuild::kSteamTimeStamp   : HLLBuild::kEpicTimeStamp;
    const uint32_t ep  = isSteam ? HLLBuild::kSteamEntryPoint  : HLLBuild::kEpicEntryPoint;
    std::memcpy(img + 0x00, &mz, sizeof(mz));
    std::memcpy(img + 0x3C, &lfanew, sizeof(lfanew));
    std::memcpy(img + lfanew + 0x00, &peSig, sizeof(peSig));
    std::memcpy(img + lfanew + 0x08, &ts, sizeof(ts));
    std::memcpy(img + lfanew + 0x18, &optMagic, sizeof(optMagic));
    std::memcpy(img + lfanew + 0x28, &ep, sizeof(ep));
    std::memcpy(img + lfanew + 0x50, &soi, sizeof(soi));
    assert(HLLBuild::DetectModuleTarget(base) == target);

    // 2. Profile RVAs (must match verified Steam & Epic tables 1:1)
    const uintptr_t rvaObjChunks   = isSteam ? 0x0460F740u : 0x0460E580u;
    const uintptr_t rvaObjNum      = isSteam ? 0x0460F754u : 0x0460E594u;
    const uintptr_t rvaGWorld      = isSteam ? 0x04750600u : 0x0474F440u;
    const uintptr_t rvaGetCurMeta  = isSteam ? 0x00A89F70u : 0x00A89F80u;
    const uintptr_t rvaGetNetMode  = isSteam ? 0x026B5AD0u : 0x026B4E10u;
    const uintptr_t rvaStaticLoad  = isSteam ? 0x012C6A20u : 0x012C5E20u;
    const uintptr_t rvaAbDataCls   = isSteam ? 0x00EE0050u : 0x00EDF590u;
    const uintptr_t rvaAncGWorld   = 0x005BD542u;
    const uintptr_t rvaAncUMapCtor = isSteam ? 0x00F2CBE9u : 0x00F2C0E9u;
    const uintptr_t rvaAncTmplCtor = isSteam ? 0x00B10E08u : 0x00B10E18u;
    const uintptr_t rvaAncDataCtor = isSteam ? 0x00F2CDE9u : 0x00F2C2E9u;

    const uintptr_t vtUMapPrim     = isSteam ? 0x0353EAD8u : 0x0353D638u;
    const uintptr_t vtTmplPrim     = isSteam ? 0x0338D570u : 0x0338C590u;
    const uintptr_t vtDataPrim     = isSteam ? 0x0353F2A0u : 0x0353DE00u;
    const uintptr_t vtPrePlPrim    = isSteam ? 0x03426DA0u : 0x03425900u;
    const uintptr_t vtUMapIface    = isSteam ? 0x0353ED38u : 0x0353D898u;
    const uintptr_t vtTmplIface    = isSteam ? 0x0338D7D0u : 0x0338C7F0u;
    const uintptr_t vtDataIface    = isSteam ? 0x0353F500u : 0x0353E060u;
    const uintptr_t fnPrePlBP      = isSteam ? 0x00DF31C0u : 0x00DF2850u;

    const uintptr_t fnUMap[6] = {
        isSteam ? 0x00A89000u : 0x00A89010u,
        isSteam ? 0x00A88FC0u : 0x00A88FD0u,
        isSteam ? 0x00A88FE0u : 0x00A88FF0u,
        isSteam ? 0x00A88FA0u : 0x00A88FB0u,
        isSteam ? 0x00A89110u : 0x00A89120u,
        isSteam ? 0x00A89020u : 0x00A89030u,
    };
    const uintptr_t fnTmpl[6] = {
        isSteam ? 0x00B114A0u : 0x00B114B0u,
        isSteam ? 0x00B11490u : 0x00B114A0u,
        isSteam ? 0x008F6470u : 0x008F6480u,
        isSteam ? 0x00B11480u : 0x00B11490u,
        isSteam ? 0x00B11510u : 0x00B11520u,
        isSteam ? 0x00B114B0u : 0x00B114C0u,
    };
    const uintptr_t fnData[6] = {
        0x0085DAE0u,
        isSteam ? 0x00A87510u : 0x00A87520u,
        isSteam ? 0x00A87520u : 0x00A87530u,
        isSteam ? 0x00A87490u : 0x00A874A0u,
        isSteam ? 0x00A87B30u : 0x00A87B40u,
        isSteam ? 0x00A875A0u : 0x00A875B0u,
    };
    const uintptr_t vOffs[6] = { 0x0E8u, 0x0F0u, 0x100u, 0x108u, 0x128u, 0x130u };

    // 3. Install executable stubs for FMapMetaRetriever::Get & UNetDriver::GetNetMode
    {
        // FMapMetaRetriever::Get: 16B verified prologue + load g_mockCurrentMapMetaPtr + epilogue
        const uint8_t prologue[18] = {
            0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
            0xF9, 0x48, 0x85, 0xC9, 0x0F, 0x84, 0x94, 0x01, 0x00, 0x00
        };
        std::memcpy(img + rvaGetCurMeta, prologue, sizeof(prologue));
        uint8_t* p = img + rvaGetCurMeta + sizeof(prologue);
        const uintptr_t ptrAddr = reinterpret_cast<uintptr_t>(&g_mockCurrentMapMetaPtr);
        p[0] = 0x48; p[1] = 0xB8; // mov rax, &g_mockCurrentMapMetaPtr
        std::memcpy(p + 2, &ptrAddr, sizeof(ptrAddr));
        p[10] = 0x48; p[11] = 0x8B; p[12] = 0x00; // mov rax, [rax]
        p[13] = 0x48; p[14] = 0x83; p[15] = 0xC4; p[16] = 0x20; // add rsp, 0x20
        p[17] = 0x5F; // pop rdi
        p[18] = 0xC3; // ret

        // UNetDriver::GetNetMode: 16B verified prologue + return 2 if [rcx->vtbl+0x368]() != 0 else 3
        const uint8_t netModeStub[38] = {
            0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x01, 0xFF,
            0x90, 0x68, 0x03, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x0A,
            0xB8, 0x02, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x28, 0xC3,
            0xB8, 0x03, 0x00, 0x00, 0x00, 0x48, 0x83, 0xC4, 0x28, 0xC3, 0xCC
        };
        std::memcpy(img + rvaGetNetMode, netModeStub, sizeof(netModeStub));
    }

    // 4. Write the 4 constructor/GWorld anchors
    {
        const uint8_t sigGW_S[12] = { 0x48, 0x8B, 0x1D, 0xB7, 0x30, 0x19, 0x04, 0x48, 0x85, 0xDB, 0x74, 0x3B };
        const uint8_t sigGW_E[12] = { 0x48, 0x8B, 0x1D, 0xF7, 0x1E, 0x19, 0x04, 0x48, 0x85, 0xDB, 0x74, 0x3B };
        std::memcpy(img + rvaAncGWorld, isSteam ? sigGW_S : sigGW_E, 12);

        const uint8_t sigUM_S[31] = {
            0x48, 0x8D, 0x05, 0xE8, 0x1E, 0x61, 0x02, 0x48, 0x89, 0x03,
            0x48, 0x8D, 0x05, 0x3E, 0x21, 0x61, 0x02, 0x48, 0x89, 0x43, 0x28,
            0x33, 0xC0, 0x48, 0x89, 0x43, 0x30, 0x48, 0x89, 0x43, 0x38
        };
        const uint8_t sigUM_E[31] = {
            0x48, 0x8D, 0x05, 0x48, 0x15, 0x61, 0x02, 0x48, 0x89, 0x03,
            0x48, 0x8D, 0x05, 0x9E, 0x17, 0x61, 0x02, 0x48, 0x89, 0x43, 0x28,
            0x33, 0xC0, 0x48, 0x89, 0x43, 0x30, 0x48, 0x89, 0x43, 0x38
        };
        std::memcpy(img + rvaAncUMapCtor, isSteam ? sigUM_S : sigUM_E, 31);

        const uint8_t sigTmpl_S[7] = { 0x48, 0x8D, 0x05, 0x61, 0xC7, 0x87, 0x02 };
        const uint8_t sigTmpl_E[7] = { 0x48, 0x8D, 0x05, 0x71, 0xB7, 0x87, 0x02 };
        std::memcpy(img + rvaAncTmplCtor, isSteam ? sigTmpl_S : sigTmpl_E, 7);

        const uint8_t sigData_S[7] = { 0x48, 0x8D, 0x05, 0xB0, 0x24, 0x61, 0x02 };
        const uint8_t sigData_E[7] = { 0x48, 0x8D, 0x05, 0x10, 0x1B, 0x61, 0x02 };
        std::memcpy(img + rvaAncDataCtor, isSteam ? sigData_S : sigData_E, 7);

        const uint8_t sigStaticLoad[20] = {
            0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41,
            0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC,
            0x24, 0x28, 0xFA, 0xFF
        };
        std::memcpy(img + rvaStaticLoad, sigStaticLoad, sizeof(sigStaticLoad));

        // UHLLMapAbilityData::StaticClass: 16B verified prologue + 0x00 disp hi-byte (reads 0 inside img) + add rsp,0x88; ret
        const uint8_t sigAbCls_S[25] = {
            0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00,
            0x48, 0x8B, 0x05, 0x87, 0xF5, 0x5E, 0x00,
            0x48, 0x81, 0xC4, 0x88, 0x00, 0x00, 0x00, 0xC3
        };
        const uint8_t sigAbCls_E[25] = {
            0x4C, 0x8B, 0xDC, 0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00,
            0x48, 0x8B, 0x05, 0x87, 0xEE, 0x5E, 0x00,
            0x48, 0x81, 0xC4, 0x88, 0x00, 0x00, 0x00, 0xC3
        };
        std::memcpy(img + rvaAbDataCls, isSteam ? sigAbCls_S : sigAbCls_E, 25);

        const uint8_t sigPrePl_S[16] = { 0x40, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0xA8, 0x06, 0x6A, 0x03 };
        const uint8_t sigPrePl_E[16] = { 0x40, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x05, 0x68, 0xFE, 0x69, 0x03 };
        std::memcpy(img + fnPrePlBP, isSteam ? sigPrePl_S : sigPrePl_E, 16);
        void* pPrePl = img + fnPrePlBP;
        std::memcpy(img + vtPrePlPrim + 0x328u, &pPrePl, sizeof(pPrePl));
    }

    // 5. Write exact position-independent machine code for all 18 target functions & populate the 3 VTables
    const uint8_t codeUMap[6][31] = {
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0xE8,0x00,0x00,0x00,0xB0,0x07,0xC3 },
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0xF0,0x00,0x00,0x00,0xB0,0x07,0xC3 },
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0x00,0x01,0x00,0x00,0x33,0xC0,0xC3 },
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0x08,0x01,0x00,0x00,0x33,0xC0,0xC3 },
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0x28,0x01,0x00,0x00,0x33,0xC0,0xC3 },
        { 0x48,0x83,0x79,0x08,0x00,0x74,0x15,0x48,0x83,0x79,0x10,0x00,0x74,0x0E,0x48,0x8B,0x49,0x10,0x48,0x8B,0x01,0x48,0xFF,0xA0,0x30,0x01,0x00,0x00,0x33,0xC0,0xC3 },
    };
    const uint8_t codeTmpl[6][30] = {
        { 0x0F,0xB6,0x81,0xFC,0x00,0x00,0x00,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x0F,0xB6,0x81,0xFD,0x00,0x00,0x00,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x48,0x8B,0x81,0x00,0x01,0x00,0x00,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x48,0x8B,0x81,0x08,0x01,0x00,0x00,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x0F,0xB6,0x02,0x3C,0x02,0x75,0x08,0x48,0x8B,0x81,0x20,0x01,0x00,0x00,0xC3,0x3C,0x01,0x75,0x08,0x48,0x8B,0x81,0x28,0x01,0x00,0x00,0xC3,0x33,0xC0,0xC3 },
        { 0x0F,0xB6,0x02,0x3C,0x02,0x75,0x08,0x48,0x8B,0x81,0x30,0x01,0x00,0x00,0xC3,0x3C,0x01,0x75,0x08,0x48,0x8B,0x81,0x38,0x01,0x00,0x00,0xC3,0x33,0xC0,0xC3 },
    };
    const uint8_t codeData[6][16] = {
        { 0x0F,0xB6,0x41,0x30,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x0F,0xB6,0x41,0x31,0xC3,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC },
        { 0x48,0x83,0xEC,0x28,0x48,0x83,0xC1,0xD0,0xE8,0x13,0x02,0x00,0x00,0x4C,0x8B,0xC0 },
        { 0x48,0x83,0xEC,0x28,0x48,0x83,0xC1,0xD0,0xE8,0xA3,0x02,0x00,0x00,0x4C,0x8B,0xC0 },
        { 0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x83,0xC1,0xD0,0x48,0x8B,0xDA,0xE8,0xFE,0xFB },
        { 0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x83,0xC1,0xD0,0x48,0x8B,0xDA,0xE8,0x8E,0x01 },
    };
    for (int i = 0; i < 6; ++i) {
        std::memcpy(img + fnUMap[i], codeUMap[i], 31);
        std::memcpy(img + fnTmpl[i], codeTmpl[i], (i >= 4) ? 30 : 16);
        std::memcpy(img + fnData[i], codeData[i], 16);
        void* pU = img + fnUMap[i];
        void* pT = img + fnTmpl[i];
        void* pD = img + fnData[i];
        std::memcpy(img + vtUMapIface + vOffs[i], &pU, sizeof(pU));
        std::memcpy(img + vtTmplIface + vOffs[i], &pT, sizeof(pT));
        std::memcpy(img + vtDataIface + vOffs[i], &pD, sizeof(pD));
    }
    FlushInstructionCache(GetCurrentProcess(), img, kImgSize);

    // 6. Fail-closed verification: flip 1 byte in UMapMeta::GetAxisFaction -> Init MUST abort cleanly
    g_factionTestLogs.clear();
    SetLogCallback(captureFactionTestLog);
    Shutdown();
    img[fnUMap[0] + 24] ^= 0xFFu;
    Init(base);
    assert(GetActiveTarget() == HLLBuild::Target::Unknown);
    {
        bool sawAbort = false;
        for (const auto& s : g_factionTestLogs) {
            if (s.find("Init ABORT") != std::string::npos && s.find("sig_mismatch") != std::string::npos) {
                sawAbort = true;
            }
        }
        assert(sawAbort);
        // Zero VTable slots patched on abort
        for (int i = 0; i < 6; ++i) {
            void* cur = nullptr;
            std::memcpy(&cur, img + vtUMapIface + vOffs[i], sizeof(cur));
            assert(cur == img + fnUMap[i]);
        }
    }

    // 7. Restore byte -> Init MUST succeed & patch all 19 slots
    img[fnUMap[0] + 24] ^= 0xFFu;
    g_factionTestLogs.clear();
    Init(base);
    assert(GetActiveTarget() == target);
    assert(HasAbilityPreloadSupport());
    {
        bool sawOk = false;
        for (const auto& s : g_factionTestLogs) {
            if (s.find("Init OK") != std::string::npos && s.find("19 VTable slots") != std::string::npos) {
                sawOk = true;
            }
        }
        assert(sawOk);
        for (int i = 0; i < 6; ++i) {
            void* curU = nullptr; void* curT = nullptr; void* curD = nullptr;
            std::memcpy(&curU, img + vtUMapIface + vOffs[i], sizeof(curU));
            std::memcpy(&curT, img + vtTmplIface + vOffs[i], sizeof(curT));
            std::memcpy(&curD, img + vtDataIface + vOffs[i], sizeof(curD));
            assert(curU != img + fnUMap[i]);
            assert(curT != img + fnTmpl[i]);
            assert(curD != img + fnData[i]);
        }
        void* curPrePl = nullptr;
        std::memcpy(&curPrePl, img + vtPrePlPrim + 0x328u, sizeof(curPrePl));
        assert(curPrePl != img + fnPrePlBP);
    }

    // 8. Build synthetic UE4 GUObjectArray + UWorld + UNetDriver + UMapMeta + inner Template + background Template + DataAsset
    struct TestUObjItem { void* Object; int32_t Flags; int32_t ClusterRoot; int32_t Serial; int32_t Pad; };
    static_assert(sizeof(TestUObjItem) == 24, "TestUObjItem must match FUObjectItem");
    TestUObjItem items[16]{};
    TestUObjItem* chunkPtrs[1] = { items };
    void* chunkTableAddr = chunkPtrs;
    int32_t numObjs = 0;
    auto regObj = [&](void* obj) {
        const int32_t idx = numObjs++;
        items[idx] = { obj, 0, -1, 100 + idx, 0 };
        std::memcpy(static_cast<uint8_t*>(obj) + 0x0C, &idx, sizeof(idx));
    };

    alignas(16) uint8_t worldObj[0x80]{};
    alignas(16) uint8_t gameStateObj[0x400]{};
    alignas(16) uint8_t netDriverObj[0x40]{};
    alignas(16) void*   netDriverVtbl[0x80]{};
    netDriverVtbl[0x368 / sizeof(void*)] = reinterpret_cast<void*>(&mockNetDriverIsServerFn);
    {
        void* vt = netDriverVtbl;
        std::memcpy(netDriverObj, &vt, sizeof(vt));
    }

    alignas(16) uint8_t uMapMetaObj[0x80]{};
    alignas(16) uint8_t tmplActiveObj[0x200]{};  // Native GER(0) vs US(1) (like Carentan)
    alignas(16) uint8_t tmplBgObj[0x200]{};      // Native RUS(2) vs GB(3) (like Kursk/Driel in MapMetaTable)
    alignas(16) uint8_t dataAssetObj[0x100]{};   // Scenario UMapMetaDataAsset: Native GER(0) vs US(1)

    alignas(16) uint8_t abGer[0x40]{}, abUs[0x40]{}, abRus[0x40]{}, abGb[0x40]{};
    alignas(16) uint8_t ovrLoadAxis[0x40]{}, ovrLoadAllies[0x40]{}, ovrCmdAxis[0x40]{}, ovrCmdAllies[0x40]{};

    regObj(worldObj);
    regObj(uMapMetaObj);
    regObj(tmplActiveObj);
    regObj(tmplBgObj);
    regObj(dataAssetObj);
    regObj(abGer);
    regObj(abUs);
    regObj(abRus);
    regObj(abGb);

    // Wire primary + iface vtables and native fields
    {
        void* pUM = img + vtUMapPrim;  void* iUM = img + vtUMapIface;
        void* pTM = img + vtTmplPrim;  void* iTM = img + vtTmplIface;
        void* pDA = img + vtDataPrim;  void* iDA = img + vtDataIface;
        void* innerObjPtr   = tmplActiveObj;
        void* innerIfacePtr = tmplActiveObj + 0x28;

        std::memcpy(uMapMetaObj + 0x00, &pUM, sizeof(pUM));
        std::memcpy(uMapMetaObj + 0x28, &iUM, sizeof(iUM));
        std::memcpy(uMapMetaObj + 0x30, &innerObjPtr,   sizeof(innerObjPtr));
        std::memcpy(uMapMetaObj + 0x38, &innerIfacePtr, sizeof(innerIfacePtr));

        // Active template: iface at +0x28 -> AxisFac at +0x28+0xFC, AlliesFac at +0x28+0xFD
        std::memcpy(tmplActiveObj + 0x00, &pTM, sizeof(pTM));
        std::memcpy(tmplActiveObj + 0x28, &iTM, sizeof(iTM));
        tmplActiveObj[0x28 + 0xFC] = 0u; // GER
        tmplActiveObj[0x28 + 0xFD] = 1u; // US
        void* pAbGer = abGer; void* pAbUs = abUs;
        void* pOvrL1 = ovrLoadAxis; void* pOvrL2 = ovrLoadAllies;
        void* pOvrC1 = ovrCmdAxis;  void* pOvrC2 = ovrCmdAllies;
        std::memcpy(tmplActiveObj + 0x28 + 0x100, &pAbGer, sizeof(void*));
        std::memcpy(tmplActiveObj + 0x28 + 0x108, &pAbUs,  sizeof(void*));
        std::memcpy(tmplActiveObj + 0x28 + 0x120, &pOvrL2, sizeof(void*)); // team 2 loadout override
        std::memcpy(tmplActiveObj + 0x28 + 0x128, &pOvrL1, sizeof(void*)); // team 1 loadout override
        std::memcpy(tmplActiveObj + 0x28 + 0x130, &pOvrC2, sizeof(void*)); // team 2 cmd override
        std::memcpy(tmplActiveObj + 0x28 + 0x138, &pOvrC1, sizeof(void*)); // team 1 cmd override

        // Background template in GUObjectArray: Native RUS(2) vs GB(3)
        std::memcpy(tmplBgObj + 0x00, &pTM, sizeof(pTM));
        std::memcpy(tmplBgObj + 0x28, &iTM, sizeof(iTM));
        tmplBgObj[0x28 + 0xFC] = 2u; // RUS
        tmplBgObj[0x28 + 0xFD] = 3u; // GB
        void* pAbRus = abRus; void* pAbGb = abGb;
        std::memcpy(tmplBgObj + 0x28 + 0x100, &pAbRus, sizeof(void*));
        std::memcpy(tmplBgObj + 0x28 + 0x108, &pAbGb,  sizeof(void*));

        // Scenario DataAsset: iface at +0x30 -> AxisFac at +0x30+0x30, AlliesFac at +0x30+0x31
        std::memcpy(dataAssetObj + 0x00, &pDA, sizeof(pDA));
        std::memcpy(dataAssetObj + 0x30, &iDA, sizeof(iDA));
        dataAssetObj[0x30 + 0x30] = 0u; // GER
        dataAssetObj[0x30 + 0x31] = 1u; // US
    }

    std::memcpy(img + rvaObjChunks, &chunkTableAddr, sizeof(chunkTableAddr));
    std::memcpy(img + rvaObjNum,    &numObjs,        sizeof(numObjs));
    void* worldPtr = worldObj;
    std::memcpy(img + rvaGWorld,    &worldPtr,       sizeof(worldPtr));
    g_mockCurrentMapMetaPtr = uMapMetaObj;

    using FnFac  = uint8_t (*)(void*);
    using FnAb   = void*   (*)(void*);
    using FnOvr  = void*   (*)(void*, const uint8_t*);
    auto callFac = [](void* iface, uintptr_t voff) -> uint8_t {
        void** vt = *reinterpret_cast<void***>(iface);
        return reinterpret_cast<FnFac>(vt[voff / sizeof(void*)])(iface);
    };
    auto callAb = [](void* iface, uintptr_t voff) -> void* {
        void** vt = *reinterpret_cast<void***>(iface);
        return reinterpret_cast<FnAb>(vt[voff / sizeof(void*)])(iface);
    };
    auto callOvr = [](void* iface, uintptr_t voff, uint8_t team) -> void* {
        void** vt = *reinterpret_cast<void***>(iface);
        return reinterpret_cast<FnOvr>(vt[voff / sizeof(void*)])(iface, &team);
    };

    void* umIface = uMapMetaObj + 0x28;
    void* tmIface = tmplActiveObj + 0x28;
    void* bgIface = tmplBgObj + 0x28;
    void* daIface = dataAssetObj + 0x30;

    // 9. MainMenu safety (NetDriver == nullptr) -> ZERO overrides even with SetOverrides(3, 4)
    SetOverrides(3, 4); // RUS vs GB
    assert(callFac(umIface, 0x0E8) == 0u && callFac(umIface, 0x0F0) == 1u);
    assert(callFac(tmIface, 0x0E8) == 0u && callFac(tmIface, 0x0F0) == 1u);
    assert(callOvr(umIface, 0x128, 1u) == ovrLoadAxis);
    assert(callOvr(umIface, 0x128, 2u) == ovrLoadAllies);

    // 10. Online Multiplayer Client safety (NetDriver != nullptr, NetMode == 3) -> ZERO overrides
    {
        void* ndPtr = netDriverObj;
        std::memcpy(worldObj + 0x38, &ndPtr, sizeof(ndPtr));
        g_mockNetDriverIsServer = false; // NM_Client == 3
    }
    assert(callFac(umIface, 0x0E8) == 0u && callFac(umIface, 0x0F0) == 1u);
    assert(callFac(tmIface, 0x0E8) == 0u && callFac(tmIface, 0x0F0) == 1u);
    assert(callOvr(umIface, 0x128, 1u) == ovrLoadAxis);

    // 11. Early-match ListenServer (NetMode == 2, BEFORE OnListenServerTick!) -> RUS(2) vs GB(3)!
    g_mockNetDriverIsServer = true; // NM_ListenServer == 2
    g_factionTestLogs.clear();
    assert(callFac(umIface, 0x0E8) == 2u); // Outer UMapMeta Axis -> RUS
    assert(callFac(umIface, 0x0F0) == 3u); // Outer UMapMeta Allies -> GB
    assert(callFac(tmIface, 0x0E8) == 2u); // Unwrapped inner UHLLMapMetaTemplate -> RUS!
    assert(callFac(tmIface, 0x0F0) == 3u); // Unwrapped inner UHLLMapMetaTemplate -> GB!
    // Unrelated MapMetaTable entry MUST stay completely untouched!
    assert(callFac(bgIface, 0x0E8) == 2u && callFac(bgIface, 0x0F0) == 3u);
    // Cross-theater ability data resolves cached RUS & GB ability assets from GUObjectArray!
    assert(callAb(umIface, 0x100) == abRus);
    assert(callAb(umIface, 0x108) == abGb);
    // Loadout & Commander override tables suppressed for overridden teams!
    assert(callOvr(umIface, 0x128, 1u) == nullptr);
    assert(callOvr(umIface, 0x128, 2u) == nullptr);
    assert(callOvr(umIface, 0x130, 1u) == nullptr);
    assert(callOvr(umIface, 0x130, 2u) == nullptr);
    {
        bool sawFired = false;
        for (const auto& s : g_factionTestLogs) {
            if (s.find("Active override FIRED") != std::string::npos) sawFired = true;
        }
        assert(sawFired);
    }

    // 12. Background MapMetaTable entry untouched when active overrides differ (US vs GER swapped)
    SetOverrides(2, 1); // Team1=US(1), Team2=GER(0)
    assert(callFac(umIface, 0x0E8) == 1u && callFac(umIface, 0x0F0) == 0u);
    assert(callFac(bgIface, 0x0E8) == 2u && callFac(bgIface, 0x0F0) == 3u); // Still native RUS/GB!
    assert(callAb(umIface, 0x100) == abUs);   // Axis borrows native Allies US ability
    assert(callAb(umIface, 0x108) == abGer);  // Allies borrows native Axis GER ability

    // 13. Civil War implicit (Team1=Default GER(0), Team2=GER(1->0)): BOTH teams suppress override data!
    SetOverrides(0, 1);
    assert(callFac(umIface, 0x0E8) == 0u && callFac(umIface, 0x0F0) == 0u);
    assert(callAb(umIface, 0x100) == abGer && callAb(umIface, 0x108) == abGer);
    assert(callOvr(umIface, 0x128, 1u) == nullptr);
    assert(callOvr(umIface, 0x128, 2u) == nullptr);
    assert(callOvr(umIface, 0x130, 1u) == nullptr);
    assert(callOvr(umIface, 0x130, 2u) == nullptr);

    // 14. Civil War explicit (US vs US: 2, 2): BOTH teams get US & suppress override data!
    SetOverrides(2, 2);
    assert(callFac(umIface, 0x0E8) == 1u && callFac(umIface, 0x0F0) == 1u);
    assert(callAb(umIface, 0x100) == abUs && callAb(umIface, 0x108) == abUs);
    assert(callOvr(umIface, 0x128, 1u) == nullptr);
    assert(callOvr(umIface, 0x128, 2u) == nullptr);

    // 15. Single-side non-Civil-War override (Team1=RUS, Team2=Default US): Team1 suppressed, Team2 keeps native override!
    SetOverrides(3, 0);
    assert(callFac(umIface, 0x0E8) == 2u && callFac(umIface, 0x0F0) == 1u);
    assert(callOvr(umIface, 0x128, 1u) == nullptr);
    assert(callOvr(umIface, 0x128, 2u) == ovrLoadAllies);
    assert(callOvr(umIface, 0x130, 1u) == nullptr);
    assert(callOvr(umIface, 0x130, 2u) == ovrCmdAllies);

    // 16. OnListenServerTick fast path + UMapMetaDataAsset inner unwrap + clean match leave
    {
        void* daObjPtr   = dataAssetObj;
        void* daIfacePtr = dataAssetObj + 0x30;
        std::memcpy(uMapMetaObj + 0x30, &daObjPtr,   sizeof(daObjPtr));
        std::memcpy(uMapMetaObj + 0x38, &daIfacePtr, sizeof(daIfacePtr));
        void* gsMetaPtr = uMapMetaObj;
        std::memcpy(gameStateObj + 0x360, &gsMetaPtr, sizeof(gsMetaPtr));

        SetOverrides(3, 4); // RUS vs GB
        OnListenServerTick(worldObj, gameStateObj, true);
        assert(callFac(umIface, 0x0E8) == 2u && callFac(umIface, 0x0F0) == 3u);
        assert(callFac(daIface, 0x0E8) == 2u && callFac(daIface, 0x0F0) == 3u); // Unwrapped DataAsset!
        // Previously wrapped tmplActiveObj is NO LONGER active inner -> returns native GER/US!
        assert(callFac(tmIface, 0x0E8) == 0u && callFac(tmIface, 0x0F0) == 1u);

        // Leave match -> hooks immediately disengage
        void* nullPtr = nullptr;
        std::memcpy(worldObj + 0x38, &nullPtr, sizeof(nullPtr));
        OnListenServerTick(worldObj, nullptr, false);
        assert(callFac(umIface, 0x0E8) == 0u && callFac(umIface, 0x0F0) == 1u);
        assert(callFac(daIface, 0x0E8) == 0u && callFac(daIface, 0x0F0) == 1u);
    }

    // 17. Shutdown MUST restore all 19 VTable slots identically
    Shutdown();
    SetLogCallback(nullptr);
    assert(GetActiveTarget() == HLLBuild::Target::Unknown);
    assert(!HasAbilityPreloadSupport());
    for (int i = 0; i < 6; ++i) {
        void* curU = nullptr; void* curT = nullptr; void* curD = nullptr;
        std::memcpy(&curU, img + vtUMapIface + vOffs[i], sizeof(curU));
        std::memcpy(&curT, img + vtTmplIface + vOffs[i], sizeof(curT));
        std::memcpy(&curD, img + vtDataIface + vOffs[i], sizeof(curD));
        assert(curU == img + fnUMap[i]);
        assert(curT == img + fnTmpl[i]);
        assert(curD == img + fnData[i]);
    }
    {
        void* curPrePl = nullptr;
        std::memcpy(&curPrePl, img + vtPrePlPrim + 0x328u, sizeof(curPrePl));
        assert(curPrePl == img + fnPrePlBP);
    }

    VirtualFree(img, 0, MEM_RELEASE);
}

static void testFactionUMapMetaEndToEndSteamAndEpic() {
    runSyntheticFactionTargetTest(HLLBuild::Target::Steam);
    runSyntheticFactionTargetTest(HLLBuild::Target::Epic);

    // Round 4: Verify pure vehicle archetype, faction, climate & ability-asset classifiers
    using namespace HLLFaction;
    assert(ClassifyVehicleArchetype("BP_OpelBlitz_Transport_C") == VehicleArchetype::TransportTruck);
    assert(ClassifyVehicleArchetype("BP_ZiS_5_Supply_Winter_C") == VehicleArchetype::SupplyTruck);
    assert(ClassifyVehicleArchetype("BP_JeepCom_NA_Supply_C")   == VehicleArchetype::SupplyJeep);
    assert(ClassifyVehicleArchetype("BP_Kubelwagen_C")          == VehicleArchetype::Jeep);
    assert(ClassifyVehicleArchetype("BP_Halftrack_RU_C")        == VehicleArchetype::Halftrack);
    assert(ClassifyVehicleArchetype("BP_BA_10_C")               == VehicleArchetype::ReconTank);
    assert(ClassifyVehicleArchetype("BP_T70_Winter_C")          == VehicleArchetype::LightTank);
    assert(ClassifyVehicleArchetype("BP_Cromwell_NA_C")         == VehicleArchetype::MediumTank);
    assert(ClassifyVehicleArchetype("BP_IS_1_C")                == VehicleArchetype::HeavyTank);
    assert(ClassifyVehicleArchetype("BP_KV-2_C")                == VehicleArchetype::Spg);

    assert(ClassifyVehicleFactionFromName("BP_OpelBlitz_Transport_C")    == 0); // GER
    assert(ClassifyVehicleFactionFromName("BP_OpelBlitz_Transport_NA_C") == 4); // DAK
    assert(ClassifyVehicleFactionFromName("BP_GMCDeuce_Supply_C")        == 1); // US
    assert(ClassifyVehicleFactionFromName("BP_ZiS_5_Transport_C")        == 2); // RU
    assert(ClassifyVehicleFactionFromName("BP_Bedford_Transport_C")      == 3); // COM
    assert(ClassifyVehicleFactionFromName("BP_Bedford_Transport_NA_C")   == 5); // B8A

    int clim = 0; bool skm = false;
    assert(ClassifyAbilityAssetPath("/Game/Blueprints/Abilities/DA_Abilities_RUS.DA_Abilities_RUS", &clim, &skm) == 2 && !skm);
    assert(ClassifyAbilityAssetPath("/Game/Blueprints/Abilities/DA_Abilities_GB_Skirmish.DA_Abilities_GB_Skirmish", &clim, &skm) == 3 && skm);
    assert(ClassifyAbilityAssetPath("/Game/Blueprints/Abilities/DA_Abilities_DAK_ElAlamein.DA_Abilities_DAK_ElAlamein", &clim, &skm) == 4 && clim == 2);
    assert(ClassifyAbilityAssetPath("/Game/Blueprints/Abilities/DA_Abilities_8thArmy_Tobruk.DA_Abilities_8thArmy_Tobruk", &clim, &skm) == 5 && clim == 2);
    assert(ClassifyClimateFromName("foy_warfare") == 1 && ClassifyClimateFromName("elalamein_warfare") == 2 && ClassifyClimateFromName("carentan_warfare") == 0);

    std::puts("PASS: HLLFaction 19-slot end-to-end hooks (Steam & Epic), StaticLoadObject, PrePlacedSpawner & classifiers");
}

static void testTankAmmoModes() {
    // Mode normalization / clamping
    assert(NormalizeTankAmmoMode(-5) == 0);
    assert(NormalizeTankAmmoMode(0)  == 0);
    assert(NormalizeTankAmmoMode(1)  == 1);
    assert(NormalizeTankAmmoMode(2)  == 2);
    assert(NormalizeTankAmmoMode(99) == 2);

    // Reserve target computation (0=untouched, 1/2=top-up to maxSeen or fallback 30, never reduce)
    assert(ComputeTankReserveTarget(0, 5, 30)  == 5);
    assert(ComputeTankReserveTarget(0, 0, 30)  == 0);
    assert(ComputeTankReserveTarget(1, 5, 30)  == 30);
    assert(ComputeTankReserveTarget(1, 35, 30) == 35);
    assert(ComputeTankReserveTarget(1, 10, 0)  == 30);
    assert(ComputeTankReserveTarget(2, 0, 42)  == 42);
    assert(ComputeTankReserveTarget(2, 50, 42) == 50);
    assert(ComputeTankReserveTarget(9, 1, 20)  == 20);

    // Mode 2 no-reload pre-fire loaded bump (1..254 -> +1; 0 and 255 guarded; Modes 0/1 untouched)
    assert(ComputeNoReloadPreFireLoaded(0, 1)   == 1);
    assert(ComputeNoReloadPreFireLoaded(1, 1)   == 1);
    assert(ComputeNoReloadPreFireLoaded(2, 0)   == 0);
    assert(ComputeNoReloadPreFireLoaded(2, 1)   == 2);
    assert(ComputeNoReloadPreFireLoaded(2, 4)   == 5);
    assert(ComputeNoReloadPreFireLoaded(2, 255) == 255);
    assert(ComputeNoReloadPreFireLoaded(9, 1)   == 2);
    std::puts("PASS: Req 5 TankAmmo mode clamping, reserve top-up & no-reload pre-fire bump");
}

static int g_dualBuildLogCalls = 0;
static void quietDualBuildLog(const char*, ...) { ++g_dualBuildLogCalls; }

static void testDualBuildProfilesAndSafeReject() {
    using namespace HLLBuild;

    // 1. TargetName & ClassifyPeHeader exact matching + single-field mismatch rejection
    assert(std::strcmp(TargetName(Target::Steam),   "Steam")   == 0);
    assert(std::strcmp(TargetName(Target::Epic),    "Epic")    == 0);
    assert(std::strcmp(TargetName(Target::Unknown), "Unknown") == 0);

    assert(ClassifyPeHeader(kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint) == Target::Steam);
    assert(ClassifyPeHeader(kEpicSizeOfImage,  kEpicTimeStamp,  kEpicEntryPoint)  == Target::Epic);

    assert(ClassifyPeHeader(kSteamSizeOfImage + 1u, kSteamTimeStamp, kSteamEntryPoint) == Target::Unknown);
    assert(ClassifyPeHeader(kSteamSizeOfImage, kSteamTimeStamp + 1u, kSteamEntryPoint) == Target::Unknown);
    assert(ClassifyPeHeader(kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint + 1u) == Target::Unknown);
    assert(ClassifyPeHeader(kSteamSizeOfImage, kEpicTimeStamp,  kSteamEntryPoint)      == Target::Unknown);
    assert(ClassifyPeHeader(kEpicSizeOfImage,  kSteamTimeStamp, kEpicEntryPoint)       == Target::Unknown);
    assert(ClassifyPeHeader(0u, 0u, 0u) == Target::Unknown);

    // 2. ReadPeHeaderFields & DetectModuleTarget on null/low pointers & synthetic PE32+ headers
    uint32_t soi = 1u, ts = 1u, ep = 1u;
    assert(!ReadPeHeaderFields(0u, soi, ts, ep) && soi == 0u && ts == 0u && ep == 0u);
    assert(!ReadPeHeaderFields(0xFFFFu, soi, ts, ep));
    assert(DetectModuleTarget(0u) == Target::Unknown);

    auto makePe = [](uint8_t* buf, size_t cap, uint32_t lfanew, uint16_t optMagic,
                     uint32_t sizeOfImage, uint32_t timeStamp, uint32_t entryPoint) {
        std::memset(buf, 0, cap);
        const uint16_t mz = 0x5A4Du;
        const uint32_t pe = 0x00004550u;
        std::memcpy(buf + 0x00, &mz, sizeof(mz));
        std::memcpy(buf + 0x3C, &lfanew, sizeof(lfanew));
        if (lfanew + 0x54u <= cap) {
            uint8_t* nt = buf + lfanew;
            std::memcpy(nt + 0x00, &pe, sizeof(pe));
            std::memcpy(nt + 0x08, &timeStamp, sizeof(timeStamp));
            std::memcpy(nt + 0x18, &optMagic, sizeof(optMagic));
            std::memcpy(nt + 0x28, &entryPoint, sizeof(entryPoint));
            std::memcpy(nt + 0x50, &sizeOfImage, sizeof(sizeOfImage));
        }
    };

    alignas(16) uint8_t peBuf[0x200]{};
    const uintptr_t peAddr = reinterpret_cast<uintptr_t>(peBuf);

    // Synthetic Steam PE32+
    makePe(peBuf, sizeof(peBuf), 0x80u, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    assert(ReadPeHeaderFields(peAddr, soi, ts, ep));
    assert(soi == kSteamSizeOfImage && ts == kSteamTimeStamp && ep == kSteamEntryPoint);
    assert(DetectModuleTarget(peAddr) == Target::Steam);

    // Synthetic Epic PE32+ (different e_lfanew)
    makePe(peBuf, sizeof(peBuf), 0xF8u, 0x020Bu, kEpicSizeOfImage, kEpicTimeStamp, kEpicEntryPoint);
    assert(ReadPeHeaderFields(peAddr, soi, ts, ep));
    assert(soi == kEpicSizeOfImage && ts == kEpicTimeStamp && ep == kEpicEntryPoint);
    assert(DetectModuleTarget(peAddr) == Target::Epic);

    // Valid PE32+ with unknown build IDs
    makePe(peBuf, sizeof(peBuf), 0x80u, 0x020Bu, 0x4C50000u, 0x6C000000u, 0x3170000u);
    assert(ReadPeHeaderFields(peAddr, soi, ts, ep));
    assert(DetectModuleTarget(peAddr) == Target::Unknown);

    // Malformed headers: bad MZ, out-of-range lfanew, bad PE sig, 32-bit PE32 (0x010B)
    makePe(peBuf, sizeof(peBuf), 0x80u, 0x010Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    assert(!ReadPeHeaderFields(peAddr, soi, ts, ep));
    assert(DetectModuleTarget(peAddr) == Target::Unknown);

    makePe(peBuf, sizeof(peBuf), 0x3Fu, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    assert(!ReadPeHeaderFields(peAddr, soi, ts, ep));

    makePe(peBuf, sizeof(peBuf), 0x2001u, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    assert(!ReadPeHeaderFields(peAddr, soi, ts, ep));

    makePe(peBuf, sizeof(peBuf), 0x80u, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    peBuf[0] = 0x00; // corrupt 'MZ'
    assert(!ReadPeHeaderFields(peAddr, soi, ts, ep));

    makePe(peBuf, sizeof(peBuf), 0x80u, 0x020Bu, kSteamSizeOfImage, kSteamTimeStamp, kSteamEntryPoint);
    peBuf[0x80] = 0x00; // corrupt 'PE'
    assert(!ReadPeHeaderFields(peAddr, soi, ts, ep));

    // 3. HLLFaction & HLLTank dual-target support + safe rejection of unknown/null module bases
    assert( HLLFaction::SupportsTarget(Target::Steam));
    assert( HLLFaction::SupportsTarget(Target::Epic));
    assert(!HLLFaction::SupportsTarget(Target::Unknown));

    assert( HLLTank::PlatformSupportsTarget(Target::Steam));
    assert( HLLTank::PlatformSupportsTarget(Target::Epic));
    assert(!HLLTank::PlatformSupportsTarget(Target::Unknown));

    g_dualBuildLogCalls = 0;

    makePe(peBuf, sizeof(peBuf), 0x80u, 0x020Bu, 0x4C50000u, 0x6C000000u, 0x3170000u);
    HLLFaction::Shutdown();
    assert(HLLFaction::GetActiveTarget() == Target::Unknown);
    HLLFaction::Init(0u);
    assert(HLLFaction::GetActiveTarget() == Target::Unknown);
    HLLFaction::Init(peAddr);
    assert(HLLFaction::GetActiveTarget() == Target::Unknown);
    HLLFaction::Shutdown();

    HLLTank::PlatformReset();
    assert(!HLLTank::PlatformIsReady());
    assert(HLLTank::PlatformGetActiveTarget() == Target::Unknown);
    assert(!HLLTank::PlatformInit(0u, quietDualBuildLog));
    assert(!HLLTank::PlatformInit(peAddr, quietDualBuildLog));
    assert(g_dualBuildLogCalls >= 2);
    assert(!HLLTank::PlatformIsReady());
    assert(HLLTank::PlatformGetActiveTarget() == Target::Unknown);
    HLLTank::PlatformReset();

    // 4. Smoke check real tank_platform.cpp SPG model classifier
    assert( HLLTank::IsSpgModelName("bp_kv-2_c"));
    assert( HLLTank::IsSpgModelName("bp_bishop_c"));
    assert(!HLLTank::IsSpgModelName("bp_tiger_c"));
    assert(!HLLTank::IsSpgModelName(nullptr));

    std::puts("PASS: Dual-build HLLBuild PE classification + HLLFaction & HLLTank Steam/Epic target support & safe reject");
}

static void testP0P1ProportionalQuotaAndEnemyGrFoWAndInfil() {
    g_dir = DirectorState{};
    g_activeGarrisons.clear();
    for (int t = 0; t < 3; ++t) g_enemyGrIntel[t] = {};
    g_simTime = 100.0f;

    // 1. Round 4: All Fog-of-War removed! Enemy GR at 80m is IMMEDIATELY known to AI Director & dismantling squads!
    const FVector enemyGrPos{ 8000.0f, 0.0f, 0.0f };
    g_activeGarrisons.push_back({ enemyGrPos, 2 });
    FVector outPos{};
    float outDist = 0.0f;
    assert(FindNearbyEnemyGarrison(1, { 0.0f, 0.0f, 0.0f }, 15000.0f, outPos, outDist));
    assert(std::fabs(outDist - 8000.0f) < 1.0f);
    assert(FindNearbyEnemyGarrison(1, { 6200.0f, 0.0f, 0.0f }, 15000.0f, outPos, outDist));

    // 2. Warfare Proportional atkQuota on 16-squad army + Infiltration Squads (2 sides when >=10 atk or 1 side when >=4 atk)!
    alignas(8) uint8_t state[0x800]{}, sectors[4][kSectorDataStride]{};
    state[0x70C] = 1; state[0x70D] = 2;
    TArrayRaw<uint8_t> sec{ sectors[0], 4, 4 };
    std::memcpy(state + 0x368, &sec, sizeof(sec));
    auto putF = [&](int i, int off, float v) { std::memcpy(sectors[i] + off, &v, sizeof(v)); };
    for (int i = 0; i < 4; ++i) { sectors[i][0] = static_cast<uint8_t>(i + 1); sectors[i][0x80] = 1; }
    putF(0, 0x40, -50000); putF(1, 0x40, 50000);
    sectors[2][1] = 2; sectors[2][0x0D] = 1; putF(2, 0x40,  15000); // Axis attack sector
    sectors[3][1] = 1; sectors[3][0x0D] = 2; putF(3, 0x40, -15000); // Axis defend sector

    std::vector<LivingActor> actors;
    alignas(8) unsigned char pawnBuf[32][0x100]{};
    for (int i = 0; i < 16; ++i) {
        for (int m = 0; m < 2; ++m) {
            LivingActor a{};
            a.pawn = pawnBuf[i * 2 + m]; a.isBot = true; a.team = 1; a.platoonIdx = i; a.health = 100.0f;
            a.pos = { -10000.0f, static_cast<float>((i - 8) * 600), 88.0f };
            actors.push_back(a);
        }
        auto& sq = g_dir.squads[SquadKey(1, i)];
        sq.leaderAlive = true; sq.leaderPos = { -10000.0f, static_cast<float>((i - 8) * 600), 88.0f }; sq.memberCount = 2;
    }
    g_dir.nextUpdate = 0.0f;
    UpdateDirector(nullptr, state, actors, 120.0f);
    assert(g_dir.teams[1].atkQuota == 9); // 55% of 16 = 9 attacking, 7 defending (not legacy 3/16!)

    int infilCount = 0;
    for (int i = 0; i < 16; ++i) {
        if (g_dir.squads[SquadKey(1, i)].order.task == SquadTask::AtkInfiltrate) infilCount++;
    }
    assert(infilCount >= 1); // At least 1 infiltration squad automatically assigned!

    // Critical defense on 16 squads -> 18% = 3 attack / 13 defend!
    putF(3, 0x6C, 0.45f);
    g_dir.nextUpdate = 0.0f;
    UpdateDirector(nullptr, state, actors, 122.0f);
    assert(g_dir.teams[1].atkQuota == 3);

    g_activeGarrisons.clear();
    for (int t = 0; t < 3; ++t) g_enemyGrIntel[t] = {};
    std::puts("PASS: P0/P1 Warfare proportional atkQuota, EnemyGrIntel FoW & Infiltration squads");
}

static void testRecastVehicleHedgerowIsolation() {
    using namespace HLLNav;
    // Simulate a Normandy bocage hedgerow along X = 1200cm from Y = 0..1800cm, with an open road gap at Y = 2100..2800cm!
    // ECC_Pawn (infantry) passes straight through the hedgerow (or vaults it); ECC_Vehicle (tanks) is blocked!
    auto pawnTrace = [](void*, const Vec3& from, const Vec3& to, TraceHit& hit) -> bool {
        if (from.Z >= 0.0f && to.Z < 0.0f && std::fabs(from.X - to.X) < 1.0f && std::fabs(from.Y - to.Y) < 1.0f) {
            hit.blocking = true;
            hit.impactPoint = { from.X, from.Y, 0.0f };
            hit.impactNormal = { 0.0f, 0.0f, 1.0f };
            hit.distance = from.Z;
            return true;
        }
        return false;
    };
    auto vehTrace = [](void*, const Vec3& from, const Vec3& to, TraceHit& hit) -> bool {
        // Vertical hedgerow plane at X = 1200cm, spanning Y = [-400..1800cm], Z = [0..220cm]
        const float minX = std::min(from.X, to.X), maxX = std::max(from.X, to.X);
        if (minX <= 1200.0f && maxX >= 1200.0f && std::fabs(to.X - from.X) > 1.0f) {
            const float t = (1200.0f - from.X) / (to.X - from.X);
            if (t >= 0.0f && t <= 1.0f) {
                const float hy = from.Y + (to.Y - from.Y) * t;
                const float hz = from.Z + (to.Z - from.Z) * t;
                if (hy >= -400.0f && hy <= 1800.0f && hz >= 0.0f && hz <= 220.0f) {
                    hit.blocking = true;
                    hit.startPenetrating = false;
                    hit.impactPoint = { 1200.0f, hy, hz };
                    hit.impactNormal = { (to.X > from.X) ? -1.0f : 1.0f, 0.0f, 0.0f };
                    hit.distance = std::hypot(hit.impactPoint.X - from.X, hit.impactPoint.Y - from.Y);
                    return true;
                }
            }
        }
        return false;
    };

    assert(HLLNav::Init(pawnTrace, nullptr));
    HLLNav::SetVehicleTraceCallback(vehTrace);
    Vec3 start{ 600.0f, 800.0f, 0.0f };
    Vec3 goal{ 1800.0f, 800.0f, 0.0f };
    for (int i = 0; i < 40; ++i) StepTileBuilder(&start, &start, 1, &goal, 1, 50000, 10.0f);

    // 1. Infantry path goes straight across X=1200 at Y~800 (hedgerow does NOT block infantry!)
    Vec3 infWps[16]{};
    const int nInf = FindPathWaypoints(start, goal, infWps, 16, true);
    assert(nInf >= 2);
    float maxInfY = 0.0f;
    for (int i = 0; i < nInf; ++i) maxInfY = std::max(maxInfY, infWps[i].Y);
    assert(maxInfY < 1400.0f);

    // 2. Tank path HARD-EXCLUDES POLYFLAGS_VEHICLE_BLOCKED and routes AROUND the ECC_Vehicle hedgerow via the open road gap (Y > 1850cm)!
    Vec3 tankWps[24]{};
    const int nTank = FindTankPathWaypoints(start, goal, tankWps, 24);
    assert(nTank >= 2);
    float maxTankY = 0.0f;
    for (int i = 0; i < nTank; ++i) maxTankY = std::max(maxTankY, tankWps[i].Y);
    assert(maxTankY >= 1850.0f);

    HLLNav::SetVehicleTraceCallback(nullptr);
    HLLNav::Reset();
    std::puts("PASS: Round 3 Recast SetVehicleTraceCallback hedgerow isolation (infantry straight, tanks detour via road gap)");
}

static void testRecastDropDownLedgeAndSteepSlope() {
    using namespace HLLNav;

    // Case A: Sheer 2.2m vertical drop-off ledge at X = 1200cm (X < 1200 is high plateau Z=220cm, X >= 1200 is Z=0cm)
    auto sheerLedgeTrace = [](void*, const Vec3& from, const Vec3& to, TraceHit& hit) -> bool {
        // Vertical downward ray
        if (std::fabs(from.X - to.X) < 1.0f && std::fabs(from.Y - to.Y) < 1.0f && from.Z > to.Z) {
            const float floorZ = (from.X < 1200.0f) ? 220.0f : 0.0f;
            if (from.Z >= floorZ && to.Z <= floorZ) {
                hit.blocking = true;
                hit.startPenetrating = false;
                hit.impactPoint = { from.X, from.Y, floorZ };
                hit.impactNormal = { 0.0f, 0.0f, 1.0f };
                hit.distance = from.Z - floorZ;
                return true;
            }
            return false;
        }
        // Horizontal ray hitting the vertical cliff face at X = 1200cm for Z in [0..220cm]
        const float minX = std::min(from.X, to.X), maxX = std::max(from.X, to.X);
        if (minX <= 1200.0f && maxX >= 1200.0f && std::fabs(to.X - from.X) > 1.0f) {
            const float t = (1200.0f - from.X) / (to.X - from.X);
            if (t >= 0.0f && t <= 1.0f) {
                const float hz = from.Z + (to.Z - from.Z) * t;
                if (hz >= 0.0f && hz <= 220.0f) {
                    hit.blocking = true;
                    hit.startPenetrating = false;
                    hit.impactPoint = { 1200.0f, from.Y + (to.Y - from.Y) * t, hz };
                    hit.impactNormal = { (to.X > from.X) ? -1.0f : 1.0f, 0.0f, 0.0f };
                    hit.distance = std::hypot(hit.impactPoint.X - from.X, hit.impactPoint.Y - from.Y);
                    return true;
                }
            }
        }
        return false;
    };

    assert(HLLNav::Init(sheerLedgeTrace, nullptr));
    Vec3 topPt{ 700.0f, 1200.0f, 220.0f };
    Vec3 botPt{ 1700.0f, 1200.0f, 0.0f };
    for (int i = 0; i < 40; ++i) StepTileBuilder(&topPt, &topPt, 1, &botPt, 1, 50000, 10.0f);

    // Infantry CAN path DOWN the 2.2m ledge via POLYAREA_DROP_DOWN
    assert(HasConnectedPath(topPt, botPt, true));
    Vec3 infWps[16]{};
    const int nDown = FindPathWaypoints(topPt, botPt, infWps, 16, true);
    assert(nDown >= 2);
    // Strictly one-way downward: cannot climb UP a 2.2m sheer cliff (>195cm cap)
    assert(!HasConnectedPath(botPt, topPt, true));
    // Walk-only & Tank pathing MUST strictly exclude POLYFLAGS_DROP_DOWN (tanks never drive off cliffs!)
    assert(!HasConnectedPath(topPt, botPt, false));
    Vec3 tankWps[16]{};
    const int nTank = FindTankPathWaypoints(topPt, botPt, tankWps, 16);
    if (nTank > 0) {
        // Must NOT cross the cliff onto botPt (X >= 1200, Z < 100)
        assert(tankWps[nTank - 1].X < 1200.0f || tankWps[nTank - 1].Z > 150.0f);
    }
    HLLNav::Reset();

    // Case B: Steep 52 deg downhill slope from X=1000..1172cm (dz=220cm over dx=172cm -> normal.Z=0.616 < 0.72!)
    auto steepSlopeTrace = [](void*, const Vec3& from, const Vec3& to, TraceHit& hit) -> bool {
        if (std::fabs(from.X - to.X) < 1.0f && std::fabs(from.Y - to.Y) < 1.0f && from.Z > to.Z) {
            float floorZ = 0.0f;
            Vec3 norm{ 0.0f, 0.0f, 1.0f };
            if (from.X <= 1000.0f) {
                floorZ = 220.0f;
            } else if (from.X < 1172.0f) {
                const float frac = (from.X - 1000.0f) / 172.0f;
                floorZ = 220.0f * (1.0f - frac);
                // Normal to 52 deg slope facing +X
                const float invL = 1.0f / std::hypot(220.0f, 172.0f);
                norm = { 220.0f * invL, 0.0f, 172.0f * invL }; // nz = 0.616 < 0.72!
            }
            if (from.Z >= floorZ && to.Z <= floorZ) {
                hit.blocking = true;
                hit.startPenetrating = false;
                hit.impactPoint = { from.X, from.Y, floorZ };
                hit.impactNormal = norm;
                hit.distance = from.Z - floorZ;
                return true;
            }
        }
        return false;
    };

    assert(HLLNav::Init(steepSlopeTrace, nullptr));
    Vec3 slopeTop{ 600.0f, 1200.0f, 220.0f };
    Vec3 slopeBot{ 1700.0f, 1200.0f, 0.0f };
    for (int i = 0; i < 40; ++i) StepTileBuilder(&slopeTop, &slopeTop, 1, &slopeBot, 1, 50000, 10.0f);

    // Infantry CAN descend the 52 deg steep slope via POLYAREA_DROP_DOWN
    assert(HasConnectedPath(slopeTop, slopeBot, true));
    // DetourCrowd agent walking toward top of slope receives offMeshDrop=true (never triggers vault!)
    Vec3 botPos{ 720.0f, 1200.0f, 220.0f };
    const int agIdx = EnsureAgent(-1, botPos, 400.0f);
    assert(agIdx >= 0);
    assert(SetAgentTarget(agIdx, botPos, slopeBot, true));
    bool sawDropSteer = false;
    for (int step = 0; step < 60; ++step) {
        SyncAgentTransform(agIdx, botPos, { 0.0f, 0.0f, 0.0f }, 400.0f);
        StepCrowd(0.05f);
        const AgentSteer st = GetAgentSteer(agIdx, botPos);
        if (st.wantOffMesh && st.offMeshDrop) {
            sawDropSteer = true;
            break;
        }
        if (st.valid) {
            botPos.X += st.moveDir.X * 400.0f * st.speedScale * 0.05f;
            botPos.Y += st.moveDir.Y * 400.0f * st.speedScale * 0.05f;
        }
    }
    assert(sawDropSteer);
    // Tanks still strictly refuse steep 52 deg drop-down slopes!
    assert(!HasConnectedPath(slopeTop, slopeBot, false));
    HLLNav::Reset();
    std::puts("PASS: Bug #3 Recast POLYAREA_DROP_DOWN ledge (2.2m) & steep slope (52 deg) descent + tank exclusion");
}

static void testZombieMod() {
    // 1. Team normalization & matching
    assert(NormalizeZombieTeam(-1) == 0u);
    assert(NormalizeZombieTeam(0) == 0u);
    assert(NormalizeZombieTeam(1) == 1u);
    assert(NormalizeZombieTeam(2) == 2u);
    assert(NormalizeZombieTeam(3) == 0u);
    assert(!IsZombieTeamEnabled(0u, 1u) && !IsZombieTeamEnabled(0u, 2u));
    assert(IsZombieTeamEnabled(1u, 1u) && !IsZombieTeamEnabled(1u, 2u));
    assert(!IsZombieTeamEnabled(2u, 1u) && IsZombieTeamEnabled(2u, 2u));

    // 2. Multi-target horde distribution (prevents 30 zombies conga-lining onto 1 human)
    const float s0 = ComputeZombieTargetScore(1500.0f, 0);
    const float s4 = ComputeZombieTargetScore(1500.0f, 4);
    const float sOther = ComputeZombieTargetScore(2600.0f, 0);
    assert(s4 > s0 + 2000.0f);
    assert(sOther < s4); // A fresh unclaimed human 11m farther beats a human already swarmed by 4 zombies

    // 3. Wide spread-out lane fan far from black circle, tapering smoothly to 0 near circle
    float minOff = 1e9f, maxOff = -1e9f;
    for (uint8_t slot = 0; slot < 13; ++slot) {
        const float offFar = ComputeZombieLaneOffsetCm(slot, 12000.0f);
        if (offFar < minOff) minOff = offFar;
        if (offFar > maxOff) maxOff = offFar;
        assert(std::fabs(ComputeZombieLaneOffsetCm(slot, 2500.0f)) < 1e-4f);
    }
    assert(minOff <= -4700.0f && maxOff >= 4700.0f);

    // 4. Faster zombie capture progress boost (2.5x, clamped < 1.0, rejects sector reset jumps)
    const float p1 = ComputeZombieCaptureBoostedProgress(0.20f, 0.21f, 2.5f);
    assert(std::fabs(p1 - 0.225f) < 1e-4f);
    const float pClamp = ComputeZombieCaptureBoostedProgress(0.95f, 0.99f, 3.0f);
    assert(pClamp <= 0.99999f && pClamp >= 0.9999f);
    const float pReset = ComputeZombieCaptureBoostedProgress(0.0f, 0.50f, 2.5f);
    assert(std::fabs(pReset - 0.50f) < 1e-4f);

    // 5. HostSync encode/decode round-trip preserves zombieTeam + tankBattleMode + fastVehicleRepair cleanly
    for (uint8_t zt = 0; zt <= 2; ++zt) {
        HLLHostSync::Payload in{};
        in.factionTeam1      = 3;
        in.factionTeam2      = 5;
        in.zombieTeam        = zt;
        in.tankBattleMode    = 0;
        in.fastVehicleRepair = (zt == 1) ? 1 : 0;
        in.seq               = static_cast<uint8_t>(10 + zt);
        uint8_t syms[HLLHostSync::kSymbolCount]{};
        HLLHostSync::EncodeSymbols(in, syms);
        for (int i = 0; i < HLLHostSync::kSymbolCount; ++i) assert(syms[i] <= 3u);
        HLLHostSync::Payload out{};
        assert(HLLHostSync::DecodeSymbols(syms, HLLHostSync::kSymbolCount, out));
        assert(out.factionTeam1 == 3 && out.factionTeam2 == 5 && out.zombieTeam == zt &&
               out.tankBattleMode == 0 && out.fastVehicleRepair == in.fastVehicleRepair && out.seq == 10 + zt);
    }
    // TankBattleMode=1 round-trip + mutual exclusion with ZombieTeam
    {
        HLLHostSync::Payload in{};
        in.factionTeam1      = 1;
        in.factionTeam2      = 3;
        in.zombieTeam        = 2;
        in.tankBattleMode    = 1;
        in.fastVehicleRepair = 1;
        in.seq               = 42;
        uint8_t syms[HLLHostSync::kSymbolCount]{};
        HLLHostSync::EncodeSymbols(in, syms);
        HLLHostSync::Payload out{};
        assert(HLLHostSync::DecodeSymbols(syms, HLLHostSync::kSymbolCount, out));
        assert(out.tankBattleMode == 1 && out.fastVehicleRepair == 1 && out.zombieTeam == 0 && out.seq == 42);
    }

    std::puts("PASS: ZombieMod + TankBattleMode + FastVehicleRepair HostSync & predicates");
}

static void testBotRunningFacingAlignment() {
    const float travel = 0.50f; // moving at +0.50 rad

    // 1. Sprinting: both bodyYaw and aimYaw MUST lock within <= 0.08 rad (~4.5 deg) of travelYaw!
    const auto sp = ClampBotMovingFacing(travel, true, 410.0f, false, travel + 1.40f, travel - 1.80f);
    assert(std::fabs(WrapAngleRadInline(sp.bodyYawRad - travel)) <= 0.081f);
    assert(std::fabs(WrapAngleRadInline(sp.aimYawRad  - sp.bodyYawRad)) <= 0.081f);
    assert(std::fabs(WrapAngleRadInline(sp.aimYawRad  - travel)) <= 0.162f);

    // 2. Fast jog (non-firing): body & face stay tightly forward (<= 0.14 rad each)
    const auto jg = ClampBotMovingFacing(travel, false, 240.0f, false, travel - 1.20f, travel + 1.50f);
    assert(std::fabs(WrapAngleRadInline(jg.bodyYawRad - travel)) <= 0.141f);
    assert(std::fabs(WrapAngleRadInline(jg.aimYawRad  - jg.bodyYawRad)) <= 0.141f);

    // 3. Slow deliberate tactical combat walk/ADS (<= 145 cm/s): natural bounded aim offset (<= 0.42 rad each, zero sideways crab-run!)
    const auto cm = ClampBotMovingFacing(travel, false, 110.0f, true, travel + 1.10f, travel + 1.60f);
    assert(std::fabs(WrapAngleRadInline(cm.bodyYawRad - travel)) <= 0.421f);
    assert(std::fabs(WrapAngleRadInline(cm.aimYawRad  - cm.bodyYawRad)) <= 0.421f);

    // 4. Fast movement while briefly aiming (> 145 cm/s): clamped tighter (<= 0.20 rad) until slowed down
    const auto fm = ClampBotMovingFacing(travel, false, 220.0f, true, travel - 0.90f, travel - 1.50f);
    assert(std::fabs(WrapAngleRadInline(fm.bodyYawRad - travel)) <= 0.201f);
    assert(std::fabs(WrapAngleRadInline(fm.aimYawRad  - fm.bodyYawRad)) <= 0.201f);

    std::puts("PASS: Bot running/jogging facing alignment (ClampBotMovingFacing locks body+aim to movement velocity)");
}

// ============================================================================
// Item 1: Crash / Force-Exit Resilient User Settings & EULA Guard
// ============================================================================
static void testSettingsGuardCrashRecovery() {
    wchar_t tmpRoot[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmpRoot);
    std::wstring savedDir = std::wstring(tmpRoot) + L"hll_sg_test_" + std::to_wstring(GetCurrentProcessId());
    std::wstring cfgDir   = savedDir + L"\\Config\\WindowsNoEditor";
    std::wstring bakDir   = cfgDir   + L"\\_HLLOfflineBackup";
    std::wstring saveDir  = savedDir + L"\\SaveGames";

    std::wstring gusPath = cfgDir  + L"\\GameUserSettings.ini";
    std::wstring gusBak  = bakDir  + L"\\GameUserSettings.ini.bak";
    std::wstring inpPath = cfgDir  + L"\\Input.ini";
    std::wstring inpBak  = bakDir  + L"\\Input.ini.bak";
    std::wstring savPath = saveDir + L"\\ProgressionData.sav";
    std::wstring savBak  = bakDir  + L"\\ProgressionData.sav.bak";

    std::string validGus =
        "[/Script/HLL.ShooterGameUserSettings]\r\n"
        "LastSeenEULAVersion=1\r\n"
        "bHasShownDisclaimer=True\r\n"
        "HLLSettingsVersion=10\r\n"
        "ResolutionSizeX=1920\r\n"
        "ResolutionSizeY=1080\r\n"
        "FullscreenMode=1\r\n"
        "MasterVolume=0.800000\r\n"
        "MouseSensitivity=0.280000\r\n"
        "MouseADSSensitivity=0.220000\r\n"
        "FieldOfView=90.000000\r\n"
        "DeadBodyDespawnDelay=180.000000\r\n"
        "[ScalabilityGroups]\r\n"
        "sg.ResolutionQuality=100.000000\r\n"
        "sg.ViewDistanceQuality=3\r\n"
        "sg.AntiAliasingQuality=3\r\n"
        "sg.ShadowQuality=2\r\n"
        "sg.PostProcessQuality=2\r\n"
        "sg.TextureQuality=3\r\n"
        "sg.EffectsQuality=2\r\n"
        "sg.FoliageQuality=2\r\n";
    assert(validGus.size() >= 400u);

    std::string validInp =
        "[/Script/Engine.InputSettings]\r\n"
        "ActionMappings=(ActionName=\"Fire\",bShift=False,bCtrl=False,bAlt=False,bCmd=False,Key=LeftMouseButton)\r\n"
        "ActionMappings=(ActionName=\"Jump\",bShift=False,bCtrl=False,bAlt=False,bCmd=False,Key=SpaceBar)\r\n"
        "AxisMappings=(AxisName=\"MoveForward\",Scale=1.000000,Key=W)\r\n";
    assert(validInp.size() >= 128u);

    std::string validSav(128u, '\x2A');
    validSav[0] = 'G'; validSav[1] = 'V'; validSav[2] = 'A'; validSav[3] = 'S';

    assert(HLLSettingsGuard::WriteWholeFileAtomic(gusPath, validGus));
    assert(HLLSettingsGuard::WriteWholeFileAtomic(inpPath, validInp));
    assert(HLLSettingsGuard::WriteWholeFileAtomic(savPath, validSav));

    // 1. Initial guard pass snapshots all 3 valid files
    auto r1 = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    assert(r1.gusValid && r1.gusBackedUp && !r1.gusRestored);
    assert(r1.inputValid && r1.inputBackedUp && !r1.inputRestored);
    assert(r1.saveValid && r1.saveBackedUp && !r1.saveRestored);

    // 2. Second pass on unchanged files is a pure no-op (no redundant backup rewrites)
    auto r2 = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    assert(r2.gusValid && !r2.gusBackedUp && !r2.gusRestored);
    assert(r2.inputValid && !r2.inputBackedUp && !r2.inputRestored);
    assert(r2.saveValid && !r2.saveBackedUp && !r2.saveRestored);

    // 3. Crash simulation A: 0-byte truncation of GameUserSettings.ini -> auto-restored!
    assert(HLLSettingsGuard::WriteWholeFileAtomic(gusPath, std::string()));
    auto r3 = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    assert(r3.gusValid && r3.gusRestored && !r3.gusBackedUp);
    std::string readBack;
    assert(HLLSettingsGuard::ReadWholeFileBytes(gusPath, readBack) && readBack == validGus);

    // 4. Crash simulation B: NUL-corrupted GameUserSettings.ini + wiped Input.ini + broken SaveGame
    assert(HLLSettingsGuard::WriteWholeFileAtomic(gusPath, std::string(1024u, '\0')));
    assert(HLLSettingsGuard::WriteWholeFileAtomic(inpPath, std::string()));
    assert(HLLSettingsGuard::WriteWholeFileAtomic(savPath, std::string(128u, 'X')));
    // First with allowRestore=false -> NEVER overwrites backups with corrupt live files!
    auto r4a = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, false);
    assert(!r4a.gusValid && !r4a.gusBackedUp && !r4a.gusRestored);
    assert(!r4a.inputValid && !r4a.inputBackedUp && !r4a.inputRestored);
    assert(!r4a.saveValid && !r4a.saveBackedUp && !r4a.saveRestored);
    // Then with allowRestore=true -> all 3 restored byte-for-byte!
    auto r4b = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    assert(r4b.gusValid && r4b.gusRestored && !r4b.gusBackedUp);
    assert(r4b.inputValid && r4b.inputRestored && !r4b.inputBackedUp);
    assert(r4b.saveValid && r4b.saveRestored && !r4b.saveBackedUp);
    assert(HLLSettingsGuard::ReadWholeFileBytes(gusPath, readBack) && readBack == validGus);
    assert(HLLSettingsGuard::ReadWholeFileBytes(inpPath, readBack) && readBack == validInp);
    assert(HLLSettingsGuard::ReadWholeFileBytes(savPath, readBack) && readBack == validSav);

    // 5. Crash simulation C: UE4 SetToDefaults reset (LastSeenEULAVersion=0, still >=400 bytes!)
    std::string resetGus = validGus;
    const size_t eulaPos = resetGus.find("LastSeenEULAVersion=1");
    assert(eulaPos != std::string::npos);
    resetGus.replace(eulaPos, 21, "LastSeenEULAVersion=0");
    assert(HLLSettingsGuard::WriteWholeFileAtomic(gusPath, resetGus));
    auto r5 = HLLSettingsGuard::RunGuardOnSavedDir(savedDir, true);
    assert(r5.gusValid && r5.gusRestored && !r5.gusBackedUp);
    assert(HLLSettingsGuard::ReadWholeFileBytes(gusPath, readBack) && readBack == validGus);
    assert(HLLSettingsGuard::ReadWholeFileBytes(gusBak, readBack) && readBack == validGus);

    // Cleanup temp test files
    DeleteFileW(gusPath.c_str()); DeleteFileW(gusBak.c_str());
    DeleteFileW(inpPath.c_str()); DeleteFileW(inpBak.c_str());
    DeleteFileW(savPath.c_str()); DeleteFileW(savBak.c_str());
    RemoveDirectoryW(bakDir.c_str());
    RemoveDirectoryW(cfgDir.c_str());
    RemoveDirectoryW((savedDir + L"\\Config").c_str());
    RemoveDirectoryW(saveDir.c_str());
    RemoveDirectoryW(savedDir.c_str());
    std::puts("PASS: SettingsGuard crash/force-exit recovery (0-byte, NUL corrupt, EULA=0 reset, Input.ini, ProgressionData.sav)");
}

int main() {
    testAimAndTurn();
    testOrders();
    testNav();
    testAutoBurstCadence();
    testAtRocketLaunchersOnly();
    testOffFlankGrLiveThreshold();
    testPostCaptureConsolidateAndDefSetup();
    testDefenderPerimeterFanAndCoreLeaderRim();
    testForbidAiAtWeapons();
    testPlayerTankGodPredicate();
    testDefSpGrRespawnStateMachineAndDirector();
    testGarrisonBombTankDamagePolicy();
    testTeamSwitchPolicy();
    testPlayerBuildPolicy();
    testSatchelPlacementPolicy();
    testFactionOverridePolicy();
    testFactionUMapMetaEndToEndSteamAndEpic();
    testTankAmmoModes();
    testDualBuildProfilesAndSafeReject();
    testP0P1ProportionalQuotaAndEnemyGrFoWAndInfil();
    testRecastVehicleHedgerowIsolation();
    testRecastDropDownLedgeAndSteepSlope();
    testZombieMod();
    testBotRunningFacingAlignment();
    testSettingsGuardCrashRecovery();
    return 0;
}
