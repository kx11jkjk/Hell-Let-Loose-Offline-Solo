// Offline regression tests. Build this file with nav_recast.cpp and recast/*.cpp
// instead of dllmain.cpp. No game process or UE4SS session is needed.
#include "../ai_engine.cpp"
#include <cassert>
#include <cstdio>
#include <set>

// Offline stubs for HLLTank cross-module queries (tank_engine.cpp is not linked here)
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
            assert(dGoal >= 4500.0f && dGoal <= 12300.0f);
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

int main() {
    testAimAndTurn();
    testOrders();
    testNav();
    testAutoBurstCadence();
    testAtRocketLaunchersOnly();
    testOffFlankGrLiveThreshold();
    testPostCaptureConsolidateAndDefSetup();
    testDefenderPerimeterFanAndCoreLeaderRim();
    return 0;
}
