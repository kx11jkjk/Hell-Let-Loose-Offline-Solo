#pragma once

#include <cstdint>

namespace HLLNav {

struct Vec3 {
    float X = 0.0f, Y = 0.0f, Z = 0.0f;
};

struct TraceHit {
    bool  blocking = false;
    bool  startPenetrating = false;
    Vec3  impactPoint{};
    Vec3  impactNormal{};
    float distance = 0.0f;
};

using FnWorldTrace = bool(*)(void* world, const Vec3& start, const Vec3& end, TraceHit& outHit);
using FnWaterCheck = bool(*)(float x, float y, float z);

enum PolyArea : uint8_t {
    POLYAREA_GROUND          = 1,
    POLYAREA_VAULT           = 2,
    POLYAREA_DANGER          = 3,
    POLYAREA_NARROW          = 4,
    POLYAREA_CLIMB_DEEP      = 5,
    POLYAREA_VEHICLE_BLOCKED = 6,
    POLYAREA_DROP_DOWN       = 7,
};

enum PolyFlags : uint16_t {
    POLYFLAGS_WALK            = 0x01,
    POLYFLAGS_VAULT           = 0x02,
    POLYFLAGS_CLIMB_DEEP      = 0x04,
    POLYFLAGS_VEHICLE_BLOCKED = 0x08,
    POLYFLAGS_DROP_DOWN       = 0x10,
    POLYFLAGS_ALL             = 0xFFFF,
};

struct AgentSteer {
    bool     valid              = false;
    bool     wantOffMesh        = false;
    bool     offMeshDeep        = false;
    bool     offMeshDrop        = false;
    bool     hasNextCorner      = false;
    bool     partialPath        = false;
    bool     atCorridorEnd      = false;
    Vec3     moveDir{};
    float    speedScale         = 0.0f;
    Vec3     nextCorner{};
    Vec3     offMeshStart{};
    Vec3     offMeshEnd{};
    float    offMeshStartDistCm = 1e9f;
    int      neighbors          = 0;
    uint32_t offMeshRef         = 0;
};

struct NavStats {
    int32_t  tilesBuilt      = 0;
    int32_t  tilesQueued     = 0;
    int32_t  activeAgents    = 0;
    int32_t  offMeshLinks    = 0;
    int32_t  offMeshDisabled = 0;
    int32_t  learnedObs      = 0;
    int64_t  eqsQueries      = 0;
    uint32_t tilesVersion    = 0;
};

bool Init(FnWorldTrace traceFn, void (*logFn)(const char*, ...));
void SetWaterCheckCallback(FnWaterCheck waterFn);
bool IsPointInDeepWater(const Vec3& uePos);
void SetVehicleTraceCallback(FnWorldTrace vehicleTraceFn);
void Reset();

void SetCacheDir(const char* dirUtf8);
void SetMapName(const char* mapNameUtf8);
void FlushDiskCache(bool waitForCompletion = false);

void StepTileBuilder(void* world,
                     const Vec3* focusPoints, int focusCount,
                     const Vec3* goalPoints, int goalCount,
                     int rayBudget,
                     float maxBudgetMs = 0.8f,
                     float recentFrameMs = 0.0f);
void RequestTileFocus(const Vec3& uePos);
void RequestTileFocusSingle(const Vec3& uePos);
void RequestTileFocusRing(const Vec3& uePos);

void StepCrowd(float dt);
double GetLastBakeMs();
double GetLastCrowdMs();

int  EnsureAgent(int agentIdx, const Vec3& ueFeetPos, float maxSpeedCmPerSec);
void RemoveAgent(int agentIdx);
void SyncAgentTransform(int agentIdx, const Vec3& ueFeetPos, const Vec3& ueVelCmPerSec, float maxSpeedCmPerSec);
bool SetAgentTarget(int agentIdx, const Vec3& ueFeetPos, const Vec3& ueGoalPos, bool forceReplan = false);
void StopAgent(int agentIdx);
AgentSteer GetAgentSteer(int agentIdx, const Vec3& ueFeetPos);

bool ProjectToNavMesh(const Vec3& uePos, float horizExtentCm, float vertExtentCm, Vec3& outNavPos);
bool NavMeshRaycast(const Vec3& ueStart, const Vec3& ueEnd, float& outHitFraction);
bool HasConnectedPath(const Vec3& ueStart, const Vec3& ueGoal, bool allowVaultLinks = true);
int  FindPathWaypoints(const Vec3& ueStart, const Vec3& ueGoal,
                       Vec3* outWaypoints, int maxWaypoints,
                       bool allowVaultLinks = false);
int  FindTankPathWaypoints(const Vec3& ueStart, const Vec3& ueGoal,
                           Vec3* outWaypoints, int maxWaypoints);
int  SampleTacticalPoints(const Vec3& ueCenter, float minRadiusCm, float maxRadiusCm,
                          uint32_t& rngState, Vec3* outPoints, int maxPoints);

void InvalidateTileAt(const Vec3& uePos);
void ReportObstacle(const Vec3& ueFeetPos, const Vec3& ueObstaclePos, int agentIdx, float hitNormalZ = 0.0f);
const NavStats& GetStats();

} // namespace HLLNav
