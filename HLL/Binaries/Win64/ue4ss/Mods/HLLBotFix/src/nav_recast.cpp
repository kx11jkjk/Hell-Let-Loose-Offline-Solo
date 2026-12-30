// =============================================================================
// HLLNav: Streaming Tiled Recast + Detour + DetourCrowd Subsystem (UE 4.25)
//
// Powered by upstream recastnavigation (zlib license):
//   - Multi-tile dtNavMesh (32m x 32m tiles, cs=0.64m, ch=0.20m)
//   - Incremental time-sliced voxelizer from live UE4 UWorld physics scene:
//       * Multi-layer vertical spans (outdoor ground, trenches, indoor rooms under roofs)
//       * Horizontal waist-height sweep catching 5cm fences/walls & doorways
//       * Automatic Bidirectional Off-Mesh Vault Connections over fences/low walls/trenches
//   - dtCrowd (DetourCrowd) 288-agent local RVO steering, corner anticipation & separation
//   - dtNavMeshQuery EQS tactical point sampling & NavMesh raycasting
// =============================================================================

#include "nav_recast.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "recast/Recast.h"
#include "recast/DetourAlloc.h"
#include "recast/DetourCommon.h"
#include "recast/DetourNavMesh.h"
#include "recast/DetourNavMeshBuilder.h"
#include "recast/DetourNavMeshQuery.h"
#include "recast/DetourCrowd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace HLLNav {

namespace {

// ---------------------------------------------------------------------------
// Recast / Detour Configuration (Meters, Y-Up, Orientation-Preserving UE4 Map)
// ---------------------------------------------------------------------------
constexpr float kCs               = 0.64f;   // 64 cm XZ cell size
constexpr float kCh               = 0.20f;   // 20 cm Y cell height
constexpr int   kTileCells        = 50;      // 50 * 0.64m = 32.0m tile
constexpr float kTileSizeM        = kTileCells * kCs; // 32.0m (3200 cm)
constexpr float kAgentHeightM     = 1.76f;   // 176 cm soldier height
constexpr float kAgentRadiusM     = 0.44f;   // 44 cm capsule radius
constexpr float kWalkableSlopeCos = 0.72f;   // cos(43.95 deg) <= UE4 WalkableFloorAngle (44.7 deg, cos=0.7108)
constexpr float kMaxSheerStepCm   = 42.0f;   // <= UE4 CMC MaxStepHeight (45cm) for flat vertical steps
constexpr float kWallNormalMaxZ   = 0.71f;   // matches UE4 WalkableFloorAngle cos(44.7 deg)=0.7108 -> closes 44-56 deg trench slope dead zone

constexpr int   kWalkableHeightVx = 9;       // ceil(1.76 / 0.20) = 9 (1.80m headroom)
constexpr int   kWalkableClimbVx  = 3;       // 3 voxels (60cm across 64cm cell -> atan(60/64)=43.1 deg continuous slopes!)
constexpr int   kMaxSheerStepVx   = 2;       // 2 voxels (40cm) cap for non-sloped low-hanging obstacles / upper layers
constexpr float kAgentMaxClimbM   = kWalkableClimbVx * kCh; // 0.60m: seamless cross-tile portals & off-mesh snap on 43 deg slopes
constexpr int   kWalkableRadiusVx = 1;       // 0.64m wall clearance erosion
constexpr int   kBorderSize       = kWalkableRadiusVx + 3; // 4 cells border padding
constexpr int   kGridW            = kTileCells + kBorderSize * 2; // 58 x 58 = 3,364 cols

// Unified global vertical bounds (-300m .. +500m -> 4000 voxels < RC_SPAN_MAX_HEIGHT 8191)
constexpr float kOriginX          = -2048.0f;
constexpr float kOriginY          = -300.0f;
constexpr float kOriginZ          = -2048.0f;
constexpr float kMaxY             =  500.0f;

constexpr int   kMaxTiles         = 1024;    // 10 bits
constexpr int   kMaxPolysPerTile  = 1024;    // 10 bits (10+10=20 bits, 11 salt bits in 32-bit dtPolyRef)
constexpr int   kMaxCrowdAgents   = 2048;
constexpr int   kMaxOffMeshPerTile= 48;

// Persistent per-map binary NavMesh disk cache configuration
constexpr uint32_t kCacheMagic           = 0x56414E48u; // 'HNAV'
constexpr uint32_t kCacheVersion         = 7u;          // v7: one-way POLYAREA_DROP_DOWN links for ledges & steep down-slopes (excluded for tanks)
constexpr uint32_t kMaxCachedTiles       = 1024u;
constexpr uint32_t kMaxTileDataBytes     = 4u * 1024u * 1024u;
constexpr int      kAutoSaveMinNewTiles  = 16;
constexpr double   kAutoSaveMinIntervalMs = 15000.0;
constexpr uint32_t kCacheTileConfig =
    (static_cast<uint32_t>(kTileCells) << 16) |
    (static_cast<uint32_t>(static_cast<int>(kCs * 100.0f + 0.5f)) << 8) |
    (static_cast<uint32_t>(static_cast<int>(kCh * 100.0f + 0.5f)));

struct NavCacheHeader {
    uint32_t magic;       // 0x56414E48 ('HNAV')
    uint32_t version;     // 1
    uint32_t tileSizeInt; // encodes kTileCells / kCs / kCh
    float    orig[3];
    float    tileWidth;
    float    tileHeight;
    uint32_t tileCount;
};
static_assert(sizeof(NavCacheHeader) == 36, "NavCacheHeader layout mismatch");

struct NavCacheTileRecord {
    int32_t  tx;
    int32_t  ty;
    uint32_t dataSize;
};
static_assert(sizeof(NavCacheTileRecord) == 12, "NavCacheTileRecord layout mismatch");

// High-resolution QPC helpers
int64_t QpcFreq() {
    static int64_t s_freq = 0;
    if (s_freq == 0) {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        s_freq = (f.QuadPart > 0) ? static_cast<int64_t>(f.QuadPart) : 1;
    }
    return s_freq;
}

int64_t QpcNow() {
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return static_cast<int64_t>(t.QuadPart);
}

double QpcElapsedMs(int64_t startTicks) {
    return static_cast<double>(QpcNow() - startTicks) * (1000.0 / static_cast<double>(QpcFreq()));
}

int64_t MsToQpcTicks(double ms) {
    if (ms <= 0.0) return 0;
    return static_cast<int64_t>(ms * 0.001 * static_cast<double>(QpcFreq()));
}

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &out[0], needed);
    return out;
}

bool WriteAllBytes(HANDLE hFile, const void* data, uint32_t totalBytes) {
    const auto* ptr = static_cast<const uint8_t*>(data);
    uint32_t writtenTotal = 0;
    while (writtenTotal < totalBytes) {
        DWORD chunk = 0;
        if (!WriteFile(hFile, ptr + writtenTotal, totalBytes - writtenTotal, &chunk, nullptr) || chunk == 0) {
            return false;
        }
        writtenTotal += chunk;
    }
    return true;
}

bool ReadAllBytes(HANDLE hFile, void* data, uint32_t totalBytes) {
    auto* ptr = static_cast<uint8_t*>(data);
    uint32_t readTotal = 0;
    while (readTotal < totalBytes) {
        DWORD chunk = 0;
        if (!ReadFile(hFile, ptr + readTotal, totalBytes - readTotal, &chunk, nullptr) || chunk == 0) {
            return false;
        }
        readTotal += chunk;
    }
    return true;
}

bool ValidateDetourTileBuffer(const unsigned char* data, uint32_t dataSize, int32_t expectedTx, int32_t expectedTy) {
    if (!data || dataSize < sizeof(dtMeshHeader) || dataSize >= kMaxTileDataBytes) return false;
    const auto* h = reinterpret_cast<const dtMeshHeader*>(data);
    if (h->magic != DT_NAVMESH_MAGIC || h->version != DT_NAVMESH_VERSION) return false;
    if (h->x != expectedTx || h->y != expectedTy || h->layer != 0) return false;
    if (h->polyCount <= 0 || h->polyCount > kMaxPolysPerTile) return false;
    if (h->vertCount <= 0 || h->maxLinkCount <= 0) return false;
    if (h->detailMeshCount < 0 || h->detailVertCount < 0 || h->detailTriCount < 0 ||
        h->bvNodeCount < 0 || h->offMeshConCount < 0) return false;
    if (h->vertCount > 65536 || h->maxLinkCount > 65536 || h->detailMeshCount > 65536 ||
        h->detailVertCount > 131072 || h->detailTriCount > 131072 ||
        h->bvNodeCount > 65536 || h->offMeshConCount > 1024) return false;

    const uint64_t expected =
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtMeshHeader)))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(float) * 3 * h->vertCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtPoly) * h->polyCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtLink) * h->maxLinkCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtPolyDetail) * h->detailMeshCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(float) * 3 * h->detailVertCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(unsigned char) * 4 * h->detailTriCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtBVNode) * h->bvNodeCount))) +
        static_cast<uint64_t>(dtAlign4(static_cast<int>(sizeof(dtOffMeshConnection) * h->offMeshConCount)));
    return expected == static_cast<uint64_t>(dataSize);
}

std::string SanitizeMapName(const char* mapNameUtf8) {
    if (!mapNameUtf8 || !mapNameUtf8[0]) return {};
    const char* start = mapNameUtf8;
    for (const char* p = mapNameUtf8; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            start = p + 1;
        }
    }
    const char* dot = std::strchr(start, '.');
    const char* end = (dot && dot > start) ? dot : (start + std::strlen(start));

    std::string out;
    out.reserve(std::min<size_t>(static_cast<size_t>(end - start), 96u));
    for (const char* p = start; p < end && out.size() < 96u; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('_');
        }
    }
    return out;
}

bool EndsWithNavCacheDir(const std::string& path) {
    static constexpr const char kSuffix[] = "\\navcache";
    constexpr size_t kSuffixLen = sizeof(kSuffix) - 1;
    if (path.size() < kSuffixLen) return false;
    const size_t off = path.size() - kSuffixLen;
    for (size_t i = 0; i < kSuffixLen; ++i) {
        char a = path[off + i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (a != kSuffix[i]) return false;
    }
    return true;
}

// Orientation-preserving (det = +1) UE4 cm <-> Recast meters conversion
inline void UE2RC(const Vec3& ue, float* rc) {
    rc[0] = -ue.X * 0.01f;
    rc[1] =  ue.Z * 0.01f;
    rc[2] =  ue.Y * 0.01f;
}

inline Vec3 RC2UE(const float* rc) {
    return { -rc[0] * 100.0f, rc[2] * 100.0f, rc[1] * 100.0f };
}

inline void UE2RC_Vel(const Vec3& ueVelCm, float* rcVelM) {
    rcVelM[0] = -ueVelCm.X * 0.01f;
    rcVelM[1] =  ueVelCm.Z * 0.01f;
    rcVelM[2] =  ueVelCm.Y * 0.01f;
}

inline int64_t PackTile(int tx, int ty) {
    return (static_cast<int64_t>(tx) << 32) ^ static_cast<uint32_t>(ty);
}

inline void WorldToTile(const Vec3& uePos, int& outTx, int& outTy) {
    float rc[3];
    UE2RC(uePos, rc);
    outTx = static_cast<int>(std::floor((rc[0] - kOriginX) / kTileSizeM));
    outTy = static_cast<int>(std::floor((rc[2] - kOriginZ) / kTileSizeM));
}

inline uint16_t ClampSpanY(float worldYM) {
    const int v = static_cast<int>(std::floor((worldYM - kOriginY) / kCh));
    if (v < 0) return 0;
    if (v > RC_SPAN_MAX_HEIGHT) return static_cast<uint16_t>(RC_SPAN_MAX_HEIGHT);
    return static_cast<uint16_t>(v);
}

float NextRand01(uint32_t& state) {
    uint32_t x = state ? state : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return static_cast<float>(x & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
FnWorldTrace     g_traceFn        = nullptr;
FnWorldTrace     g_vehicleTraceFn = nullptr;
FnWaterCheck     g_waterCheckFn   = nullptr;
void           (*g_logFn)(const char*, ...) = nullptr;
rcContext*       g_rcCtx      = nullptr;
dtNavMesh*       g_navMesh        = nullptr;
dtNavMeshQuery*  g_navQuery       = nullptr;
dtCrowd*         g_crowd          = nullptr;
dtQueryFilter    g_queryFilter;
dtQueryFilter    g_walkOnlyFilter;
NavStats         g_stats{};

double           g_lastBakeMs          = 0.0;
double           g_lastCrowdMs         = 0.0;
int              g_highWaterAgentIdx   = 0;

std::string      g_cacheDir;
std::string      g_mapName;
bool             g_cacheLoadPending    = false;
bool             g_cacheLoadedForMap   = false;
int              g_dirtyTilesSinceSave = 0;
int64_t          g_lastSaveQpc         = 0;

constexpr size_t kMaxExtraFocusPoints = 32;
std::vector<Vec3> g_extraFocusPoints;
constexpr size_t kMaxExtraRingPoints  = 16;
std::vector<Vec3> g_extraRingPoints;

struct LearnedObstacle {
    Vec3  uePos{};
    bool  valid = false;
};
struct PendingObstacle {
    Vec3    uePos{};
    int     firstAgentIdx = -1;
    int64_t lastReportQpc = 0;
    bool    valid = false;
};
struct TempDangerPoly {
    dtPolyRef ref = 0;
    int64_t   expireQpc = 0;
    bool      valid = false;
};
std::array<LearnedObstacle, 512> g_learnedObstacles{};
int                              g_learnedObsHead = 0;
std::array<PendingObstacle, 64>  g_pendingObstacles{};
int                              g_pendingObsHead = 0;
std::array<TempDangerPoly, 64>   g_tempDangerPolys{};
int                              g_tempDangerHead = 0;
int64_t                          g_lastDangerSweepQpc = 0;
std::array<LearnedObstacle, 256> g_blacklistedVaults{};
int                              g_blacklistedVaultHead = 0;

bool IsVaultSpotBlacklisted(const Vec3& uePt) {
    for (const auto& b : g_blacklistedVaults) {
        if (!b.valid) continue;
        const float dx = b.uePos.X - uePt.X;
        const float dy = b.uePos.Y - uePt.Y;
        if (dx * dx + dy * dy < 310.0f * 310.0f && std::fabs(b.uePos.Z - uePt.Z) < 260.0f) {
            return true;
        }
    }
    return false;
}

enum class TileState : uint8_t { Queued = 0, Building = 1, Built = 2 };
struct TileRecord {
    int       tx = 0, ty = 0;
    float     refElevM = 0.0f;
    float     priority = 1e30f;
    TileState state = TileState::Queued;
    bool      hasPolys = false;
    uint8_t   rebuilds = 0;
};
std::unordered_map<int64_t, TileRecord> g_tileMap;

// Incremental active tile build job
struct ActiveTileBuild {
    bool            active = false;
    int             tx = 0, ty = 0;
    float           refElevM = 0.0f;
    float           bmin[3]{};
    float           bmax[3]{};
    float           paddedMin[3]{};
    float           paddedMax[3]{};
    rcHeightfield*  hf = nullptr;
    int             stage = 0;      // 0 = vertical columns, 1 = horizontal thin-wall/fence sweep, 2 = finalize mesh
    int             cursor = 0;
    int             lineSubCursor = 0;
    std::array<float, kGridW * kGridW>   floorZCm{};
    std::array<Vec3, kGridW * kGridW>    floorNormal{};
    std::array<uint8_t, kGridW * kGridW> hasFloor{};
    std::array<uint8_t, kGridW * kGridW> vehBlocked{};

    // Discovered Off-Mesh Vault Connections (fences, hedgerows, low stone walls, trench lips)
    float           offVerts[kMaxOffMeshPerTile * 6]{};
    float           offRad[kMaxOffMeshPerTile]{};
    uint16_t        offFlags[kMaxOffMeshPerTile]{};
    uint8_t         offAreas[kMaxOffMeshPerTile]{};
    uint8_t         offDir[kMaxOffMeshPerTile]{};
    uint32_t        offId[kMaxOffMeshPerTile]{};
    int             offCount = 0;

    void Clear() {
        if (hf) {
            rcFreeHeightField(hf);
            hf = nullptr;
        }
        active = false;
        stage = 0;
        cursor = 0;
        lineSubCursor = 0;
        offCount = 0;
    }
};

ActiveTileBuild g_job;
uint32_t        g_nextOffMeshId = 1000;

void TryLoadDiskCache() {
    if (!g_navMesh || g_cacheDir.empty() || g_mapName.empty() || g_cacheLoadedForMap) return;

    g_cacheLoadPending  = false;
    g_cacheLoadedForMap = true;
    g_lastSaveQpc       = QpcNow();

    const int64_t t0 = QpcNow();
    const std::string pathUtf8 = g_cacheDir + "\\" + g_mapName + ".navcache";
    const std::wstring pathW = Utf8ToWide(pathUtf8);
    if (pathW.empty()) return;

    HANDLE hFile = CreateFileW(pathW.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        if (g_logFn) {
            g_logFn("HLLNav::DiskCache MISS %s (no cache file, building fresh)", g_mapName.c_str());
        }
        return;
    }

    auto abortCorrupt = [&](const char* reason) {
        CloseHandle(hFile);
        DeleteFileW(pathW.c_str());
        if (g_logFn) {
            g_logFn("HLLNav::DiskCache INVALID %s (%s) - removed stale/corrupt cache", g_mapName.c_str(), reason);
        }
    };

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) ||
        fileSize.QuadPart < static_cast<LONGLONG>(sizeof(NavCacheHeader)) ||
        fileSize.QuadPart > 64LL * 1024LL * 1024LL) {
        abortCorrupt("invalid file size");
        return;
    }

    NavCacheHeader hdr{};
    if (!ReadAllBytes(hFile, &hdr, static_cast<uint32_t>(sizeof(hdr)))) {
        abortCorrupt("header read failed");
        return;
    }
    if (hdr.magic != kCacheMagic || hdr.version != kCacheVersion || hdr.tileSizeInt != kCacheTileConfig) {
        abortCorrupt("header magic/version/config mismatch");
        return;
    }
    if (std::fabs(hdr.orig[0] - kOriginX) > 1e-3f ||
        std::fabs(hdr.orig[1] - kOriginY) > 1e-3f ||
        std::fabs(hdr.orig[2] - kOriginZ) > 1e-3f ||
        std::fabs(hdr.tileWidth - kTileSizeM) > 1e-3f ||
        std::fabs(hdr.tileHeight - kTileSizeM) > 1e-3f) {
        abortCorrupt("navmesh bounds/tileSize mismatch");
        return;
    }
    if (hdr.tileCount == 0 || hdr.tileCount > kMaxCachedTiles) {
        abortCorrupt("tileCount out of range");
        return;
    }

    int64_t remaining = static_cast<int64_t>(fileSize.QuadPart) - static_cast<int64_t>(sizeof(NavCacheHeader));
    uint32_t loadedTiles = 0;
    bool corrupt = false;

    for (uint32_t i = 0; i < hdr.tileCount; ++i) {
        if (remaining < static_cast<int64_t>(sizeof(NavCacheTileRecord))) {
            corrupt = true;
            break;
        }
        NavCacheTileRecord rec{};
        if (!ReadAllBytes(hFile, &rec, static_cast<uint32_t>(sizeof(rec)))) {
            corrupt = true;
            break;
        }
        remaining -= static_cast<int64_t>(sizeof(rec));

        if (rec.tx < 0 || rec.tx >= 128 || rec.ty < 0 || rec.ty >= 128 ||
            rec.dataSize == 0 || rec.dataSize >= kMaxTileDataBytes ||
            remaining < static_cast<int64_t>(rec.dataSize)) {
            corrupt = true;
            break;
        }

        auto* tileData = static_cast<unsigned char*>(dtAlloc(rec.dataSize, DT_ALLOC_PERM));
        if (!tileData) {
            break; // Out of memory; keep what loaded so far without deleting cache
        }
        if (!ReadAllBytes(hFile, tileData, rec.dataSize)) {
            dtFree(tileData);
            corrupt = true;
            break;
        }
        remaining -= static_cast<int64_t>(rec.dataSize);

        if (!ValidateDetourTileBuffer(tileData, rec.dataSize, rec.tx, rec.ty)) {
            dtFree(tileData);
            corrupt = true;
            break;
        }

        if (g_navMesh->getTileRefAt(rec.tx, rec.ty, 0) != 0) {
            dtFree(tileData);
            continue;
        }

        const auto* mh = reinterpret_cast<const dtMeshHeader*>(tileData);
        const float refElevM = (mh->bmin[1] + mh->bmax[1]) * 0.5f;
        const bool hasPolys  = (mh->polyCount > 0);
        const int offConCnt  = mh->offMeshConCount;

        if (dtStatusFailed(g_navMesh->addTile(tileData, static_cast<int>(rec.dataSize), DT_TILE_FREE_DATA, 0, nullptr))) {
            dtFree(tileData);
            continue;
        }

        const int64_t key = PackTile(rec.tx, rec.ty);
        TileRecord& tr = g_tileMap[key];
        tr.tx       = rec.tx;
        tr.ty       = rec.ty;
        tr.refElevM = refElevM;
        tr.priority = 0.0f;
        tr.state    = TileState::Built;
        tr.hasPolys = hasPolys;
        tr.rebuilds = 0;

        const dtMeshTile* added = g_navMesh->getTileAt(rec.tx, rec.ty, 0);
        if (added && added->header && added->offMeshCons) {
            for (int c = 0; c < added->header->offMeshConCount; ++c) {
                if (added->offMeshCons[c].userId >= g_nextOffMeshId) {
                    g_nextOffMeshId = added->offMeshCons[c].userId + 1;
                }
            }
        }

        g_stats.tilesBuilt++;
        g_stats.offMeshLinks += offConCnt;
        g_stats.tilesVersion++;
        loadedTiles++;
    }

    CloseHandle(hFile);

    if (g_job.active && g_navMesh->getTileRefAt(g_job.tx, g_job.ty, 0) != 0) {
        g_job.Clear();
    }

    if (corrupt) {
        DeleteFileW(pathW.c_str());
        if (loadedTiles > 0) g_dirtyTilesSinceSave++;
        if (g_logFn) {
            g_logFn("HLLNav::DiskCache CORRUPT %s: salvaged %u/%u tiles in %.2fms, deleted corrupt file",
                    g_mapName.c_str(), loadedTiles, hdr.tileCount, QpcElapsedMs(t0));
        }
    } else if (g_logFn) {
        g_logFn("HLLNav::DiskCache LOAD %s: %u tiles loaded in %.2fms",
                g_mapName.c_str(), loadedTiles, QpcElapsedMs(t0));
    }
}

bool EnsureWorldObjects() {
    if (g_navMesh && g_navQuery && g_crowd && g_rcCtx) {
        if (g_cacheLoadPending && !g_cacheLoadedForMap && !g_cacheDir.empty() && !g_mapName.empty()) {
            TryLoadDiskCache();
        }
        return true;
    }

    if (!g_rcCtx) g_rcCtx = new rcContext(false);
    if (!g_navMesh) {
        g_navMesh = dtAllocNavMesh();
        if (!g_navMesh) return false;
        dtNavMeshParams params{};
        params.orig[0] = kOriginX;
        params.orig[1] = kOriginY;
        params.orig[2] = kOriginZ;
        params.tileWidth  = kTileSizeM;
        params.tileHeight = kTileSizeM;
        params.maxTiles   = kMaxTiles;
        params.maxPolys   = kMaxPolysPerTile;
        if (dtStatusFailed(g_navMesh->init(&params))) {
            dtFreeNavMesh(g_navMesh);
            g_navMesh = nullptr;
            return false;
        }
    }
    if (!g_navQuery) {
        g_navQuery = dtAllocNavMeshQuery();
        if (!g_navQuery || dtStatusFailed(g_navQuery->init(g_navMesh, 4096))) {
            dtFreeNavMeshQuery(g_navQuery);
            g_navQuery = nullptr;
            return false;
        }
    }
    if (!g_crowd) {
        g_crowd = dtAllocCrowd();
        if (!g_crowd || !g_crowd->init(kMaxCrowdAgents, 0.70f, g_navMesh)) {
            dtFreeCrowd(g_crowd);
            g_crowd = nullptr;
            return false;
        }
        // Configure tactical area weights on crowd filter 0 & standalone query filter
        g_queryFilter.setIncludeFlags(POLYFLAGS_ALL);
        g_queryFilter.setExcludeFlags(0);
        g_queryFilter.setAreaCost(POLYAREA_GROUND,          1.0f);
        g_queryFilter.setAreaCost(POLYAREA_NARROW,          1.05f);
        g_queryFilter.setAreaCost(POLYAREA_VEHICLE_BLOCKED, 1.05f);
        g_queryFilter.setAreaCost(POLYAREA_DROP_DOWN,       1.45f);
        g_queryFilter.setAreaCost(POLYAREA_VAULT,           3.20f);
        g_queryFilter.setAreaCost(POLYAREA_CLIMB_DEEP,      4.60f);
        g_queryFilter.setAreaCost(POLYAREA_DANGER,          14.0f);

        g_walkOnlyFilter.setIncludeFlags(POLYFLAGS_WALK);
        g_walkOnlyFilter.setExcludeFlags(POLYFLAGS_VAULT | POLYFLAGS_CLIMB_DEEP | POLYFLAGS_DROP_DOWN);
        g_walkOnlyFilter.setAreaCost(POLYAREA_GROUND,          1.0f);
        g_walkOnlyFilter.setAreaCost(POLYAREA_NARROW,          1.05f);
        g_walkOnlyFilter.setAreaCost(POLYAREA_VEHICLE_BLOCKED, 1.05f);
        g_walkOnlyFilter.setAreaCost(POLYAREA_DANGER,          14.0f);

        dtQueryFilter* cf = g_crowd->getEditableFilter(0);
        if (cf) {
            cf->setIncludeFlags(POLYFLAGS_ALL);
            cf->setExcludeFlags(0);
            cf->setAreaCost(POLYAREA_GROUND,          1.0f);
            cf->setAreaCost(POLYAREA_NARROW,          1.05f);
            cf->setAreaCost(POLYAREA_VEHICLE_BLOCKED, 1.05f);
            cf->setAreaCost(POLYAREA_DROP_DOWN,       1.45f);
            cf->setAreaCost(POLYAREA_VAULT,           3.20f);
            cf->setAreaCost(POLYAREA_CLIMB_DEEP,      4.60f);
            cf->setAreaCost(POLYAREA_DANGER,          14.0f);
        }

        // High-quality UE4-matched velocity obstacle avoidance profile
        dtObstacleAvoidanceParams oap{};
        oap.velBias       = 0.5f;
        oap.weightDesVel  = 2.0f;
        oap.weightCurVel  = 0.75f;
        oap.weightSide    = 0.75f;
        oap.weightToi     = 2.5f;
        oap.horizTime     = 2.2f;
        oap.gridSize      = 33;
        oap.adaptiveDivs  = 7;
        oap.adaptiveRings = 2;
        oap.adaptiveDepth = 5;
        g_crowd->setObstacleAvoidanceParams(0, &oap);
    }
    if (g_cacheLoadPending && !g_cacheLoadedForMap && !g_cacheDir.empty() && !g_mapName.empty()) {
        TryLoadDiskCache();
    }
    return true;
}

void QueueTileIfMissing(int tx, int ty, float refElevM, float priority) {
    if (tx < 0 || ty < 0 || tx >= 128 || ty >= 128) return;
    const int64_t key = PackTile(tx, ty);
    auto it = g_tileMap.find(key);
    if (it == g_tileMap.end()) {
        if (static_cast<int>(g_tileMap.size()) >= kMaxTiles - 8) return;
        TileRecord rec{};
        rec.tx = tx;
        rec.ty = ty;
        rec.refElevM = refElevM;
        rec.priority = priority;
        rec.state = TileState::Queued;
        g_tileMap.emplace(key, rec);
    } else if (it->second.state == TileState::Queued && priority < it->second.priority) {
        it->second.priority = priority;
        it->second.refElevM = refElevM;
    } else if (it->second.state == TileState::Built && !it->second.hasPolys &&
               it->second.rebuilds < 2 && priority <= 1.0f &&
               std::fabs(refElevM - it->second.refElevM) > 14.0f) {
        // Tile was earlier queued from a distant hillside/valley and built empty -> rebuild at live bot elevation!
        it->second.refElevM = refElevM;
        it->second.priority = priority;
        it->second.state    = TileState::Queued;
        it->second.rebuilds++;
    }
}

bool StartNextQueuedTile() {
    int64_t bestKey = 0;
    float bestPrio = 1e30f;
    bool found = false;
    int queuedCnt = 0;
    for (const auto& kv : g_tileMap) {
        if (kv.second.state == TileState::Queued) {
            queuedCnt++;
            if (kv.second.priority < bestPrio) {
                bestPrio = kv.second.priority;
                bestKey = kv.first;
                found = true;
            }
        }
    }
    g_stats.tilesQueued = queuedCnt;
    if (!found) return false;

    auto& rec = g_tileMap[bestKey];
    rec.state = TileState::Building;

    g_job.Clear();
    g_job.active   = true;
    g_job.tx       = rec.tx;
    g_job.ty       = rec.ty;
    g_job.refElevM = rec.refElevM;
    g_job.stage    = 0;
    g_job.cursor   = 0;
    g_job.hasFloor.fill(0);
    g_job.vehBlocked.fill(0);

    g_job.bmin[0] = kOriginX + static_cast<float>(rec.tx) * kTileSizeM;
    g_job.bmin[1] = kOriginY;
    g_job.bmin[2] = kOriginZ + static_cast<float>(rec.ty) * kTileSizeM;

    g_job.bmax[0] = g_job.bmin[0] + kTileSizeM;
    g_job.bmax[1] = kMaxY;
    g_job.bmax[2] = g_job.bmin[2] + kTileSizeM;

    rcVcopy(g_job.paddedMin, g_job.bmin);
    rcVcopy(g_job.paddedMax, g_job.bmax);
    g_job.paddedMin[0] -= static_cast<float>(kBorderSize) * kCs;
    g_job.paddedMin[2] -= static_cast<float>(kBorderSize) * kCs;
    g_job.paddedMax[0] += static_cast<float>(kBorderSize) * kCs;
    g_job.paddedMax[2] += static_cast<float>(kBorderSize) * kCs;

    g_job.hf = rcAllocHeightfield();
    if (!g_job.hf || !rcCreateHeightfield(g_rcCtx, *g_job.hf, kGridW, kGridW,
                                          g_job.paddedMin, g_job.paddedMax, kCs, kCh)) {
        g_job.Clear();
        rec.state = TileState::Built;
        return false;
    }
    return true;
}

// Exact slope-continuity vs sheer-step test between adjacent cardinal heightfield cells.
// Smooth 0..43.1 deg hillsides connect up to 3 voxels (60cm/cell), while sheer vertical
// steps (>42cm where surface normals are NOT sloped along the step) remain disconnected.
bool IsTraversableStepBetweenCells(int xA, int zA, int yA, int xB, int zB, int yB) {
    const int deltaVx = std::abs(yB - yA);
    if (deltaVx > kWalkableClimbVx) return false;
    if (deltaVx <= 1) return true; // |zB - zA| < 40cm guaranteed (< 45cm UE4 MaxStepHeight)

    const int idxA = zA * kGridW + xA;
    const int idxB = zB * kGridW + xB;
    if (!g_job.hasFloor[idxA] || !g_job.hasFloor[idxB]) {
        return deltaVx <= kMaxSheerStepVx;
    }

    // Confirm both spans represent the recorded ground floor layer (not an upper roof)
    const int floorVxA = static_cast<int>(ClampSpanY(g_job.floorZCm[idxA] * 0.01f));
    const int floorVxB = static_cast<int>(ClampSpanY(g_job.floorZCm[idxB] * 0.01f));
    if (std::abs(yA - floorVxA) > 1 || std::abs(yB - floorVxB) > 1) {
        return deltaVx <= kMaxSheerStepVx;
    }

    const float zA_cm = g_job.floorZCm[idxA];
    const float zB_cm = g_job.floorZCm[idxB];
    const float dZ = std::fabs(zB_cm - zA_cm);
    if (dZ <= kMaxSheerStepCm) return true; // <= 42cm: UE4 CMC MaxStepHeight handles cleanly
    if (dZ > 62.5f) return false;           // > 44.3 deg across 64cm cell

    // Orient horizontal delta from lower cell -> higher cell in UE4 cm (ux = -rx*100, uy = rz*100)
    const bool aLower = (zA_cm <= zB_cm);
    const int lowX  = aLower ? xA : xB;
    const int lowZ  = aLower ? zA : zB;
    const int highX = aLower ? xB : xA;
    const int highZ = aLower ? zB : zA;
    const Vec3& nLow  = g_job.floorNormal[lowZ  * kGridW + lowX];
    const Vec3& nHigh = g_job.floorNormal[highZ * kGridW + highX];

    const float dxUE = -static_cast<float>(highX - lowX) * (kCs * 100.0f);
    const float dyUE =  static_cast<float>(highZ - lowZ) * (kCs * 100.0f);

    // Predicted slope rise from tangent planes at low and high cells: dz = -(nx*dx + ny*dy)/nz
    const float predLow  = std::clamp(-(nLow.X  * dxUE + nLow.Y  * dyUE) / std::max(0.20f, nLow.Z),  0.0f, 64.0f);
    const float predHigh = std::clamp(-(nHigh.X * dxUE + nHigh.Y * dyUE) / std::max(0.20f, nHigh.Z), 0.0f, 64.0f);

    const float slopeRiseCm = 0.5f * (predLow + predHigh);
    const float sheerStepCm = dZ - slopeRiseCm;
    return sheerStepCm <= kMaxSheerStepCm;
}

void TryRecordVaultLink(void* world, const Vec3& hitPt, const Vec3& hitNormal, float baseFloorZCm, int& budget) {
    if (g_job.offCount >= kMaxOffMeshPerTile || budget < 7) return;
    // Reject walkable slopes (normal.Z >= 0.71 -> <= 44.7 deg); allow vertical fences AND steep 45-90 deg trench walls/embankments!
    if (std::fabs(hitNormal.Z) > kWallNormalMaxZ) return;
    const float nLen = std::sqrt(hitNormal.X * hitNormal.X + hitNormal.Y * hitNormal.Y);
    if (nLen < 0.45f) return;
    const float nx = hitNormal.X / nLen;
    const float ny = hitNormal.Y / nLen;

    if (IsVaultSpotBlacklisted(hitPt)) return;

    // Deduplicate nearby off-mesh vault/climb links (3.6m spacing gives dense Kursk trench exits without flooding link pool)
    // Ignore POLYAREA_DROP_DOWN links here so upward climbs & downward drops can coexist along the same rim!
    float rcMid[3];
    UE2RC(hitPt, rcMid);
    for (int i = 0; i < g_job.offCount; ++i) {
        if (g_job.offAreas[i] == POLYAREA_DROP_DOWN) continue;
        const float* v = &g_job.offVerts[i * 6];
        const float mx = (v[0] + v[3]) * 0.5f;
        const float mz = (v[2] + v[5]) * 0.5f;
        const float dx = mx - rcMid[0], dz = mz - rcMid[2];
        if (dx * dx + dz * dz < 3.6f * 3.6f) return;
    }

    // 1. Verify walkable approach floor right in front of barrier/trench face (low side A).
    //    Prefer 62cm (comfortably inside UVaultingComponent::MaxDistanceToObstacle=85cm!), fallback to 92cm.
    Vec3 sideA{};
    TraceHit floorA{};
    bool gotFloorA = false;
    static constexpr float kSideADists[2] = { 62.0f, 92.0f };
    for (float distA : kSideADists) {
        if (budget < 5) break;
        const Vec3 probeA{ hitPt.X + nx * distA, hitPt.Y + ny * distA, baseFloorZCm + 225.0f };
        TraceHit candA{};
        budget--;
        if (g_traceFn(world, probeA, { probeA.X, probeA.Y, baseFloorZCm - 150.0f }, candA) &&
            candA.blocking && !candA.startPenetrating &&
            candA.impactNormal.Z >= kWalkableSlopeCos &&
            std::fabs(candA.impactPoint.Z - baseFloorZCm) <= 55.0f) {
            sideA     = probeA;
            floorA    = candA;
            gotFloorA = true;
            break;
        }
    }
    if (!gotFloorA) return;
    const float lowZ = floorA.impactPoint.Z;
    if (g_waterCheckFn && g_waterCheckFn(sideA.X, sideA.Y, lowZ)) return;

    // 2. Check top height of barrier/crest: probe 6cm inside first (catches thin 5-15cm wooden/wire fences!),
    //    and also probe 24cm inside for thicker walls/sloped earth trench embankments, taking the higher crest.
    const Vec3 insideNear{ hitPt.X - nx * 6.0f,  hitPt.Y - ny * 6.0f,  lowZ + 255.0f };
    const Vec3 insideFar { hitPt.X - nx * 24.0f, hitPt.Y - ny * 24.0f, lowZ + 255.0f };
    TraceHit topHit{};
    budget--;
    if (!g_traceFn(world, insideNear, { insideNear.X, insideNear.Y, lowZ + 20.0f }, topHit) || !topHit.blocking) {
        budget--;
        if (!g_traceFn(world, insideFar, { insideFar.X, insideFar.Y, lowZ + 20.0f }, topHit) || !topHit.blocking) {
            return;
        }
    }
    if (topHit.startPenetrating) return; // Tall building wall / cliff (>2.55m) -> NOT vaultable/climbable!
    Vec3 inside = insideNear;
    if (topHit.impactPoint.Z - lowZ < 55.0f && budget >= 5) {
        TraceHit topHit2{};
        budget--;
        if (g_traceFn(world, insideFar, { insideFar.X, insideFar.Y, lowZ + 20.0f }, topHit2) &&
            topHit2.blocking && !topHit2.startPenetrating && topHit2.impactPoint.Z > topHit.impactPoint.Z) {
            topHit = topHit2;
            inside = insideFar;
        }
    }
    const float crestZ   = topHit.impactPoint.Z;
    const float barrierH = crestZ - lowZ;
    if (barrierH < 44.0f || barrierH > 195.0f) return;

    // 3. Sample far/top landing 96cm inside (and 135cm / 170cm for sloped 45-68 deg trench walls)
    float sideBDist = 96.0f;
    const float probeTopZ = std::max(crestZ, lowZ + 200.0f) + 100.0f;
    Vec3 sideB{ hitPt.X - nx * sideBDist, hitPt.Y - ny * sideBDist, probeTopZ };
    TraceHit floorB{};
    budget--;
    bool gotFloorB = (g_traceFn(world, sideB, { sideB.X, sideB.Y, lowZ - 150.0f }, floorB) &&
                      floorB.blocking && !floorB.startPenetrating &&
                      floorB.impactNormal.Z >= kWalkableSlopeCos);
    if (!gotFloorB) {
        static constexpr float kSideBAlts[2] = { 135.0f, 170.0f };
        for (float altDist : kSideBAlts) {
            if (budget < 4) break;
            const Vec3 sideB2{ hitPt.X - nx * altDist, hitPt.Y - ny * altDist, probeTopZ };
            TraceHit floorB2{};
            budget--;
            if (g_traceFn(world, sideB2, { sideB2.X, sideB2.Y, lowZ - 150.0f }, floorB2) &&
                floorB2.blocking && !floorB2.startPenetrating &&
                floorB2.impactNormal.Z >= kWalkableSlopeCos) {
                sideBDist = altDist;
                sideB     = sideB2;
                floorB    = floorB2;
                gotFloorB = true;
                break;
            }
        }
    }
    if (!gotFloorB) return;
    if (g_waterCheckFn && g_waterCheckFn(sideB.X, sideB.Y, floorB.impactPoint.Z)) return;

    const float stepDelta = floorB.impactPoint.Z - lowZ;

    // Classify:
    //   Type A: Flat fence / low wall bidirectional vault (both sides near ground level, clean vertical face)
    //   Type B: Step-up / ledge-climb (embankment / rock ledge / trench lip: 44..195cm higher flat top landing)
    const bool isFlatFenceVault =
        (std::fabs(hitNormal.Z) <= 0.35f) &&
        (sideBDist <= 100.0f) &&
        (floorA.impactNormal.Z >= 0.76f) &&
        (floorB.impactNormal.Z >= 0.76f) &&
        (std::fabs(floorA.impactPoint.Z - baseFloorZCm) <= 36.0f) &&
        (std::fabs(floorB.impactPoint.Z - baseFloorZCm) <= 36.0f) &&
        (std::fabs(stepDelta) <= 38.0f) &&
        (crestZ - lowZ >= 44.0f && crestZ - lowZ <= 145.0f) &&
        (crestZ - floorB.impactPoint.Z >= 44.0f && crestZ - floorB.impactPoint.Z <= 150.0f);

    const float climbTopZ = std::max(crestZ, floorB.impactPoint.Z);
    const float climbH    = climbTopZ - lowZ;
    const bool isStepUpLedgeClimb =
        !isFlatFenceVault &&
        (stepDelta >= 44.0f && stepDelta <= 195.0f) &&
        (climbH >= 44.0f && climbH <= 195.0f) &&
        (crestZ <= floorB.impactPoint.Z + 75.0f);

    if (!isFlatFenceVault && !isStepUpLedgeClimb) return;

    // 4. Verify clear arc over crest AND clear standing headroom (>=170cm) above crest & top landing
    if (budget < 3) return;
    TraceHit overHit{}, headHit{}, topHeadHit{};
    budget -= 2;
    const float overZ = climbTopZ + 42.0f;
    if (g_traceFn(world, { sideA.X, sideA.Y, overZ }, { sideB.X, sideB.Y, overZ }, overHit) && overHit.blocking) {
        return;
    }
    if (g_traceFn(world, { inside.X, inside.Y, climbTopZ + 12.0f },
                  { inside.X, inside.Y, climbTopZ + 185.0f }, headHit) && headHit.blocking) {
        return;
    }
    if (isStepUpLedgeClimb) {
        budget--;
        if (g_traceFn(world, { sideB.X, sideB.Y, floorB.impactPoint.Z + 15.0f },
                      { sideB.X, sideB.Y, floorB.impactPoint.Z + 185.0f }, topHeadHit) && topHeadHit.blocking) {
            return;
        }
    }

    float rcA[3], rcB[3];
    UE2RC({ sideA.X, sideA.Y, lowZ }, rcA);
    UE2RC({ sideB.X, sideB.Y, floorB.impactPoint.Z }, rcB);

    const bool aIn = (rcA[0] >= g_job.bmin[0] && rcA[0] <= g_job.bmax[0] && rcA[2] >= g_job.bmin[2] && rcA[2] <= g_job.bmax[2]);
    const bool bIn = (rcB[0] >= g_job.bmin[0] && rcB[0] <= g_job.bmax[0] && rcB[2] >= g_job.bmin[2] && rcB[2] <= g_job.bmax[2]);

    if (isStepUpLedgeClimb) {
        if (!aIn) return;
    } else {
        if (!aIn && !bIn) return;
    }

    const bool isDeepClimb = isStepUpLedgeClimb && (climbH > 155.0f || stepDelta > 155.0f);
    const int idx = g_job.offCount++;
    float* dst = &g_job.offVerts[idx * 6];
    if (isStepUpLedgeClimb) {
        rcVcopy(&dst[0], rcA);
        rcVcopy(&dst[3], rcB);
    } else {
        const bool aFirst = (rcA[0] < rcB[0]) || (rcA[0] == rcB[0] && rcA[2] <= rcB[2]);
        rcVcopy(&dst[0], aFirst ? rcA : rcB);
        rcVcopy(&dst[3], aFirst ? rcB : rcA);
    }
    g_job.offRad[idx]   = isStepUpLedgeClimb ? 0.56f : 0.50f;
    g_job.offFlags[idx] = isDeepClimb ? POLYFLAGS_CLIMB_DEEP : POLYFLAGS_VAULT;
    g_job.offAreas[idx] = isDeepClimb ? POLYAREA_CLIMB_DEEP  : POLYAREA_VAULT;
    g_job.offDir[idx]   = isStepUpLedgeClimb ? 0u : static_cast<uint8_t>(DT_OFFMESH_CON_BIDIR);
    g_job.offId[idx]    = g_nextOffMeshId++;

    // Companion one-way DROP-DOWN link (high -> low) for step-up ledges/trench rims without a tall parapet,
    // so infantry can both climb UP and drop/step DOWN the same embankment!
    if (isStepUpLedgeClimb && bIn && g_job.offCount < kMaxOffMeshPerTile &&
        (crestZ <= floorB.impactPoint.Z + 44.0f) &&
        !(g_waterCheckFn && g_waterCheckFn(sideA.X, sideA.Y, lowZ))) {
        bool dupDrop = false;
        const float dmx = (rcA[0] + rcB[0]) * 0.5f;
        const float dmz = (rcA[2] + rcB[2]) * 0.5f;
        for (int i = 0; i < g_job.offCount; ++i) {
            if (g_job.offAreas[i] != POLYAREA_DROP_DOWN) continue;
            const float* v = &g_job.offVerts[i * 6];
            const float mx = (v[0] + v[3]) * 0.5f;
            const float mz = (v[2] + v[5]) * 0.5f;
            const float dx = mx - dmx, dz = mz - dmz;
            if (dx * dx + dz * dz < 2.4f * 2.4f) {
                dupDrop = true;
                break;
            }
        }
        if (!dupDrop) {
            const int dIdx = g_job.offCount++;
            float* dDst = &g_job.offVerts[dIdx * 6];
            rcVcopy(&dDst[0], rcB); // high start
            rcVcopy(&dDst[3], rcA); // low landing
            g_job.offRad[dIdx]   = 0.85f;
            g_job.offFlags[dIdx] = POLYFLAGS_DROP_DOWN;
            g_job.offAreas[dIdx] = POLYAREA_DROP_DOWN;
            g_job.offDir[dIdx]   = 0u; // strictly one-way downward!
            g_job.offId[dIdx]    = g_nextOffMeshId++;
        }
    }
}

bool TryRecordDropDownLink(void* world, const Vec3& hiUE, const Vec3& lowUE, int& budget) {
    if (g_job.offCount >= kMaxOffMeshPerTile || budget < 4) return false;
    const float dropH = hiUE.Z - lowUE.Z;
    if (dropH < 44.0f || dropH > 320.0f) return false;
    if (g_waterCheckFn && g_waterCheckFn(lowUE.X, lowUE.Y, lowUE.Z)) return false;

    float rcHi[3], rcLow[3];
    UE2RC(hiUE, rcHi);
    UE2RC(lowUE, rcLow);
    // Start vertex of a one-way off-mesh link must reside inside this tile's inner bounds
    if (rcHi[0] < g_job.bmin[0] || rcHi[0] > g_job.bmax[0] ||
        rcHi[2] < g_job.bmin[2] || rcHi[2] > g_job.bmax[2]) {
        return false;
    }

    // Deduplicate against nearby drop-down links (2.4m spacing)
    const float dmx = (rcHi[0] + rcLow[0]) * 0.5f;
    const float dmz = (rcHi[2] + rcLow[2]) * 0.5f;
    for (int i = 0; i < g_job.offCount; ++i) {
        if (g_job.offAreas[i] != POLYAREA_DROP_DOWN) continue;
        const float* v = &g_job.offVerts[i * 6];
        const float mx = (v[0] + v[3]) * 0.5f;
        const float mz = (v[2] + v[5]) * 0.5f;
        const float dx = mx - dmx, dz = mz - dmz;
        if (dx * dx + dz * dz < 2.4f * 2.4f) return false;
    }

    // Verify open drop-off edge (waist +48cm and chest +125cm clear from hiUE out over lowUE)
    // and clear standing headroom (>=175cm) above the lower landing!
    TraceHit edgeLow{}, edgeHigh{}, headHit{};
    budget -= 3;
    if (g_traceFn(world, { hiUE.X, hiUE.Y, hiUE.Z + 48.0f },
                  { lowUE.X, lowUE.Y, hiUE.Z + 48.0f }, edgeLow) && edgeLow.blocking) {
        return false;
    }
    if (g_traceFn(world, { hiUE.X, hiUE.Y, hiUE.Z + 125.0f },
                  { lowUE.X, lowUE.Y, hiUE.Z + 125.0f }, edgeHigh) && edgeHigh.blocking) {
        return false;
    }
    if (g_traceFn(world, { lowUE.X, lowUE.Y, lowUE.Z + 18.0f },
                  { lowUE.X, lowUE.Y, lowUE.Z + 185.0f }, headHit) && headHit.blocking) {
        return false;
    }

    const int idx = g_job.offCount++;
    float* dst = &g_job.offVerts[idx * 6];
    rcVcopy(&dst[0], rcHi);
    rcVcopy(&dst[3], rcLow);
    g_job.offRad[idx]   = 0.90f; // comfortably spans ledge/wall erosion band so Detour always binds both ends
    g_job.offFlags[idx] = POLYFLAGS_DROP_DOWN;
    g_job.offAreas[idx] = POLYAREA_DROP_DOWN;
    g_job.offDir[idx]   = 0u; // strictly one-way downward!
    g_job.offId[idx]    = g_nextOffMeshId++;
    return true;
}

void ProbeDropDownLedgeAt(void* world, bool alongX, int lineIdx, int hiCell, int stepDir, int& budget, int64_t deadline) {
    if (g_job.offCount >= kMaxOffMeshPerTile || budget < 4 || QpcNow() >= deadline) return;
    const int idxHi = alongX ? (lineIdx * kGridW + hiCell) : (hiCell * kGridW + lineIdx);
    if (!g_job.hasFloor[idxHi]) return;

    const int ixHi = alongX ? hiCell : lineIdx;
    const int izHi = alongX ? lineIdx : hiCell;
    const float hiZ = g_job.floorZCm[idxHi];

    // Scan 1..5 cells (0.64m..3.20m) forward for a lower walkable landing across either sheer ledges
    // (trenches, rubble, embankments, balconies) OR steep 44-68 deg slopes whose intermediate cells have hasFloor=0!
    for (int dist = 1; dist <= 5; ++dist) {
        const int lowCell = hiCell + stepDir * dist;
        if (lowCell < 0 || lowCell >= kGridW) break;
        const int idxLow = alongX ? (lineIdx * kGridW + lowCell) : (lowCell * kGridW + lineIdx);
        if (!g_job.hasFloor[idxLow]) continue;

        const float lowZ  = g_job.floorZCm[idxLow];
        const float dropH = hiZ - lowZ;
        if (dropH < 44.0f || dropH > 320.0f) break;

        const int ixLow = alongX ? lowCell : lineIdx;
        const int izLow = alongX ? lineIdx : lowCell;
        // Skip if already smoothly connected as continuous walkable slope!
        if (dist == 1 && IsTraversableStepBetweenCells(
                ixHi,  izHi,  static_cast<int>(ClampSpanY(hiZ  * 0.01f)),
                ixLow, izLow, static_cast<int>(ClampSpanY(lowZ * 0.01f)))) {
            break;
        }

        // Inset start 1..2 cells back onto the uneroded high plateau (FilterLedgeSpans + rcErodeWalkableArea
        // wipe the outermost cliff-lip cells!) and push landing 1 cell out onto the uneroded lower floor!
        int startCell = hiCell;
        float startZ  = hiZ;
        for (int back = 1; back <= 2; ++back) {
            const int bc = hiCell - stepDir * back;
            if (bc < 0 || bc >= kGridW) break;
            const int bIdx = alongX ? (lineIdx * kGridW + bc) : (bc * kGridW + lineIdx);
            if (!g_job.hasFloor[bIdx] || std::fabs(g_job.floorZCm[bIdx] - hiZ) > 45.0f) break;
            startCell = bc;
            startZ    = g_job.floorZCm[bIdx];
        }
        int endCell = lowCell;
        float endZ  = lowZ;
        {
            const int fc = lowCell + stepDir;
            if (fc >= 0 && fc < kGridW) {
                const int fIdx = alongX ? (lineIdx * kGridW + fc) : (fc * kGridW + lineIdx);
                if (g_job.hasFloor[fIdx] && std::fabs(g_job.floorZCm[fIdx] - lowZ) <= 45.0f) {
                    endCell = fc;
                    endZ    = g_job.floorZCm[fIdx];
                }
            }
        }

        const int ixS = alongX ? startCell : lineIdx;
        const int izS = alongX ? lineIdx   : startCell;
        const int ixE = alongX ? endCell   : lineIdx;
        const int izE = alongX ? lineIdx   : endCell;
        const float rx0 = g_job.paddedMin[0] + (static_cast<float>(ixS) + 0.5f) * kCs;
        const float rz0 = g_job.paddedMin[2] + (static_cast<float>(izS) + 0.5f) * kCs;
        const float rx1 = g_job.paddedMin[0] + (static_cast<float>(ixE) + 0.5f) * kCs;
        const float rz1 = g_job.paddedMin[2] + (static_cast<float>(izE) + 0.5f) * kCs;
        const Vec3 hiUE { -rx0 * 100.0f, rz0 * 100.0f, startZ };
        const Vec3 lowUE{ -rx1 * 100.0f, rz1 * 100.0f, endZ   };
        TryRecordDropDownLink(world, hiUE, lowUE, budget);
        break;
    }
}

void InjectSingleCellWallAtUE(const Vec3& hitPt, float floorZCm, float heightCm) {
    if (!g_job.hf) return;
    float rc[3];
    UE2RC(hitPt, rc);
    const int ix = static_cast<int>(std::floor((rc[0] - g_job.paddedMin[0]) / kCs));
    const int iz = static_cast<int>(std::floor((rc[2] - g_job.paddedMin[2]) / kCs));
    if (ix < 0 || ix >= kGridW || iz < 0 || iz >= kGridW) return;
    const uint16_t smin = ClampSpanY((floorZCm - 20.0f) * 0.01f);
    const uint16_t smax = ClampSpanY((floorZCm + heightCm) * 0.01f);
    if (smax <= smin) return;
    rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, smin, smax, 0 /*RC_NULL_AREA*/, 0);
}

void InjectWallVoxelAtUE(const Vec3& hitPt, float floorZCm, float heightCm) {
    if (!g_job.hf) return;
    float rc[3];
    UE2RC(hitPt, rc);
    const float fx = (rc[0] - g_job.paddedMin[0]) / kCs;
    const float fz = (rc[2] - g_job.paddedMin[2]) / kCs;
    const int ix = static_cast<int>(std::floor(fx));
    const int iz = static_cast<int>(std::floor(fz));
    if (ix < 0 || ix >= kGridW || iz < 0 || iz >= kGridW) return;
    const uint16_t smin = ClampSpanY((floorZCm - 20.0f) * 0.01f);
    const uint16_t smax = ClampSpanY((floorZCm + heightCm) * 0.01f);
    if (smax <= smin) return;

    rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, smin, smax, 0 /*RC_NULL_AREA*/, 0);
    // Seal sub-cell boundary seams so diagonal thin fences/barbed-wire never leak walkable pinholes!
    const float fracX = fx - static_cast<float>(ix);
    const float fracZ = fz - static_cast<float>(iz);
    if (fracX < 0.28f && ix > 0)          rcAddSpan(g_rcCtx, *g_job.hf, ix - 1, iz, smin, smax, 0, 0);
    if (fracX > 0.72f && ix + 1 < kGridW) rcAddSpan(g_rcCtx, *g_job.hf, ix + 1, iz, smin, smax, 0, 0);
    if (fracZ < 0.28f && iz > 0)          rcAddSpan(g_rcCtx, *g_job.hf, ix, iz - 1, smin, smax, 0, 0);
    if (fracZ > 0.72f && iz + 1 < kGridW) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz + 1, smin, smax, 0, 0);
}

void MarkVehicleBlockedAtUE(const Vec3& hitPt) {
    float rc[3];
    UE2RC(hitPt, rc);
    const int ix = static_cast<int>(std::floor((rc[0] - g_job.paddedMin[0]) / kCs));
    const int iz = static_cast<int>(std::floor((rc[2] - g_job.paddedMin[2]) / kCs));
    // 2-cell (1.28m) half-width buffer around hedgerows/bocage gives tanks genuine hull clearance!
    for (int dz = -2; dz <= 2; ++dz) {
        const int nz = iz + dz;
        if (nz < 0 || nz >= kGridW) continue;
        for (int dx = -2; dx <= 2; ++dx) {
            const int nx = ix + dx;
            if (nx < 0 || nx >= kGridW) continue;
            g_job.vehBlocked[nz * kGridW + nx] = 1;
        }
    }
}

void StepStage0_VerticalColumns(void* world, int& budget, int64_t deadline) {
    // Wide 120m vertical capture window (-55m..+65m) covers steep hillsides & cliffs (Hill 400, Remagen, El Alamein)
    const float topZCm = (g_job.refElevM + 65.0f) * 100.0f;
    const float botZCm = (g_job.refElevM - 55.0f) * 100.0f;
    const float roofThreshCm = g_job.refElevM * 100.0f + 170.0f;

    while (g_job.cursor < kGridW * kGridW && budget > 0 && QpcNow() < deadline) {
        const int idx = g_job.cursor++;
        const int ix  = idx % kGridW;
        const int iz  = idx / kGridW;

        const float rx = g_job.paddedMin[0] + (static_cast<float>(ix) + 0.5f) * kCs;
        const float rz = g_job.paddedMin[2] + (static_cast<float>(iz) + 0.5f) * kCs;
        const float ux = -rx * 100.0f;
        const float uy =  rz * 100.0f;

        TraceHit h1{};
        budget--;
        if (!g_traceFn(world, { ux, uy, topZCm }, { ux, uy, botZCm }, h1) || !h1.blocking) {
            continue;
        }
        if (h1.startPenetrating) {
            // Mountain crest / steep cliff rising >65m above refElevM: probe higher sky band before blocking column!
            TraceHit hHigh{};
            if (budget > 0) {
                budget--;
                const float highTopZ = topZCm + 9500.0f;
                if (g_traceFn(world, { ux, uy, highTopZ }, { ux, uy, topZCm - 200.0f }, hHigh) &&
                    hHigh.blocking && !hHigh.startPenetrating) {
                    h1 = hHigh;
                }
            }
            if (h1.startPenetrating) {
                const uint16_t s0 = ClampSpanY(botZCm * 0.01f);
                const uint16_t s1 = ClampSpanY(topZCm * 0.01f);
                if (s1 > s0) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, s0, s1, 0, kWalkableClimbVx);
                continue;
            }
        }

        const bool h1DeepWater = (g_waterCheckFn != nullptr) && g_waterCheckFn(ux, uy, h1.impactPoint.Z);
        const uint8_t area1 = (!h1DeepWater && h1.impactNormal.Z >= kWalkableSlopeCos) ? RC_WALKABLE_AREA : 0;
        const uint16_t sy1  = ClampSpanY(h1.impactPoint.Z * 0.01f);

        // Multi-layer check: detect indoor 1st-floor rooms beneath roofs, bridges, or tree canopies!
        if (h1.impactPoint.Z > roofThreshCm && budget > 0) {
            TraceHit h2{};
            budget--;
            const float subStartZ = h1.impactPoint.Z - 38.0f;
            if (g_traceFn(world, { ux, uy, subStartZ }, { ux, uy, botZCm }, h2) && h2.blocking) {
                if (h2.startPenetrating) {
                    // Solid masonry / hill mass beneath top surface (3.2m solid earth column prevents false trench-floor cliff wipes)
                    const uint16_t sBase = (sy1 > 16) ? static_cast<uint16_t>(sy1 - 16) : 0;
                    if (sy1 > sBase) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, sBase, sy1, area1, kMaxSheerStepVx);
                    if (area1 != 0) {
                        g_job.floorZCm[idx]    = h1.impactPoint.Z;
                        g_job.floorNormal[idx] = h1.impactNormal;
                        g_job.hasFloor[idx]    = 1;
                    }
                    continue;
                }
                const float headroomCm = h1.impactPoint.Z - h2.impactPoint.Z;
                if (headroomCm >= 180.0f) {
                    // Valid indoor floor / street under roof (or submerged riverbed under bridge)!
                    const bool h2DeepWater = (g_waterCheckFn != nullptr) && g_waterCheckFn(ux, uy, h2.impactPoint.Z);
                    const uint8_t area2 = (!h2DeepWater && h2.impactNormal.Z >= kWalkableSlopeCos) ? RC_WALKABLE_AREA : 0;
                    const uint16_t sy2  = ClampSpanY(h2.impactPoint.Z * 0.01f);
                    const uint16_t sb2  = (sy2 > 16) ? static_cast<uint16_t>(sy2 - 16) : 0;
                    if (sy2 > sb2) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, sb2, sy2, area2, kMaxSheerStepVx);

                    const uint16_t sr0 = std::max<uint16_t>(static_cast<uint16_t>(sy2 + 1),
                                                            (sy1 > 2) ? static_cast<uint16_t>(sy1 - 2) : sy1);
                    if (sy1 > sr0) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, sr0, sy1, area1, kMaxSheerStepVx);

                    if (area2 != 0) {
                        g_job.floorZCm[idx]    = h2.impactPoint.Z;
                        g_job.floorNormal[idx] = h2.impactNormal;
                        g_job.hasFloor[idx]    = 1;
                    } else if (area1 != 0) {
                        g_job.floorZCm[idx]    = h1.impactPoint.Z;
                        g_job.floorNormal[idx] = h1.impactNormal;
                        g_job.hasFloor[idx]    = 1;
                    }
                    continue;
                } else {
                    // Low interior clutter / wall <1.8m clearance -> block column
                    const uint16_t sy2 = ClampSpanY(h2.impactPoint.Z * 0.01f);
                    if (sy1 > sy2) rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, sy2, sy1, 0, 0);
                    continue;
                }
            }
        }

        // Solid 3.2m (16 voxels) earth base below outdoor terrain so deep 2.0-2.5m trenches adjacent to
        // a raised rim never look like empty void under a 40cm pancake in FilterLedgeSpansSlopeAware!
        const uint16_t sBase = (sy1 > 16) ? static_cast<uint16_t>(sy1 - 16) : 0;
        if (sy1 > sBase) {
            rcAddSpan(g_rcCtx, *g_job.hf, ix, iz, sBase, sy1, area1, kMaxSheerStepVx);
        }
        if (area1 != 0) {
            g_job.floorZCm[idx]    = h1.impactPoint.Z;
            g_job.floorNormal[idx] = h1.impactNormal;
            g_job.hasFloor[idx]    = 1;
        }
    }

    if (g_job.cursor >= kGridW * kGridW) {
        g_job.stage         = 1;
        g_job.cursor        = 0;
        g_job.lineSubCursor = 0;
    }
}

void ProbeStepUpLedgeAt(void* world, bool alongX, int lineIdx, int lowCell, int stepDir, int& budget, int64_t deadline) {
    if (g_job.offCount >= kMaxOffMeshPerTile || budget < 8 || QpcNow() >= deadline) return;
    const int idxLow = alongX ? (lineIdx * kGridW + lowCell) : (lowCell * kGridW + lineIdx);
    if (!g_job.hasFloor[idxLow]) return;

    const int ixLow = alongX ? lowCell : lineIdx;
    const int izLow = alongX ? lineIdx : lowCell;
    const float lowZ = g_job.floorZCm[idxLow];

    for (int dist = 1; dist <= 3; ++dist) {
        const int hiCell = lowCell + stepDir * dist;
        if (hiCell < 0 || hiCell >= kGridW) break;
        const int idxHi = alongX ? (lineIdx * kGridW + hiCell) : (hiCell * kGridW + lineIdx);
        if (!g_job.hasFloor[idxHi]) continue;

        const float hiZ = g_job.floorZCm[idxHi];
        const float dz  = hiZ - lowZ;
        if (dz < 44.0f || dz > 195.0f) break;

        const int ixHi = alongX ? hiCell : lineIdx;
        const int izHi = alongX ? lineIdx : hiCell;
        // Skip if already directly connected as a smooth walkable slope!
        if (dist == 1 && IsTraversableStepBetweenCells(
                ixLow, izLow, static_cast<int>(ClampSpanY(lowZ * 0.01f)),
                ixHi,  izHi,  static_cast<int>(ClampSpanY(hiZ  * 0.01f)))) {
            break;
        }

        const float rx0 = g_job.paddedMin[0] + (static_cast<float>(ixLow) + 0.5f) * kCs;
        const float rz0 = g_job.paddedMin[2] + (static_cast<float>(izLow) + 0.5f) * kCs;
        const float rx1 = g_job.paddedMin[0] + (static_cast<float>(ixHi)  + 0.5f) * kCs;
        const float rz1 = g_job.paddedMin[2] + (static_cast<float>(izHi)  + 0.5f) * kCs;
        const float probeZs[2] = {
            lowZ + std::min(55.0f, dz * 0.45f),
            lowZ + std::min(108.0f, dz * 0.78f)
        };

        bool hitWall = false;
        for (int pi = 0; pi < 2 && budget >= 8 && !hitWall; ++pi) {
            TraceHit hit{};
            budget--;
            if (g_traceFn(world, { -rx0 * 100.0f, rz0 * 100.0f, probeZs[pi] },
                          { -rx1 * 100.0f, rz1 * 100.0f, probeZs[pi] }, hit) &&
                hit.blocking && !hit.startPenetrating && hit.impactNormal.Z < kWallNormalMaxZ) {
                TryRecordVaultLink(world, hit.impactPoint, hit.impactNormal, lowZ, budget);
                hitWall = true;
            }
        }
        break;
    }
}

bool SweepHorizontalLine(void* world, bool alongX, int lineIdx, int& budget, int64_t deadline) {
    constexpr int   kMaxSegCells       = 16;    // up to 10.24m linear slope segment per ray
    constexpr float kMaxSegDeviationCm = 15.0f; // break segment cleanly at hill crests & gullies

    int i = g_job.lineSubCursor;
    while (i < kGridW - 1 && budget > 0 && QpcNow() < deadline) {
        const int idx0 = alongX ? (lineIdx * kGridW + i) : (i * kGridW + lineIdx);
        if (!g_job.hasFloor[idx0]) {
            i++;
            g_job.lineSubCursor = i;
            continue;
        }

        // Check backward step-up ledge AND backward drop-down ledge/steep-slope at segment start
        if (i > 0) {
            ProbeStepUpLedgeAt(world, alongX, lineIdx, i, -1, budget, deadline);
            ProbeDropDownLedgeAt(world, alongX, lineIdx, i, -1, budget, deadline);
        }

        // Group contiguous walkable cells that follow a locally linear terrain slope!
        const float zStart = g_job.floorZCm[idx0];
        int endCell = i;
        for (int j = i + 1; j < kGridW && (j - i) <= kMaxSegCells; ++j) {
            const int idxJ    = alongX ? (lineIdx * kGridW + j)       : (j * kGridW + lineIdx);
            const int idxPrev = alongX ? (lineIdx * kGridW + (j - 1)) : ((j - 1) * kGridW + lineIdx);
            if (!g_job.hasFloor[idxJ]) break;
            if (std::fabs(g_job.floorZCm[idxJ] - g_job.floorZCm[idxPrev]) > 64.0f) break;

            // Break segment if local slope curves sharply (crest / trough > 15cm from linear chord)
            const float zCand = g_job.floorZCm[idxJ];
            const float invSpan = 1.0f / static_cast<float>(j - i);
            bool linear = true;
            for (int k = i + 1; k < j; ++k) {
                const int idxK = alongX ? (lineIdx * kGridW + k) : (k * kGridW + lineIdx);
                const float interpZ = zStart + (zCand - zStart) * (static_cast<float>(k - i) * invSpan);
                if (std::fabs(g_job.floorZCm[idxK] - interpZ) > kMaxSegDeviationCm) {
                    linear = false;
                    break;
                }
            }
            if (!linear) break;
            endCell = j;
        }

        if (endCell <= i) {
            // Single isolated cell or abrupt cliff/slope edge: probe forward for both step-up & drop-down!
            ProbeStepUpLedgeAt(world, alongX, lineIdx, i, +1, budget, deadline);
            ProbeDropDownLedgeAt(world, alongX, lineIdx, i, +1, budget, deadline);
            i++;
            g_job.lineSubCursor = i;
            continue;
        }

        const int ix0 = alongX ? i       : lineIdx;
        const int iz0 = alongX ? lineIdx : i;
        const int ix1 = alongX ? endCell : lineIdx;
        const int iz1 = alongX ? lineIdx : endCell;
        const int idxEnd = alongX ? (lineIdx * kGridW + endCell) : (endCell * kGridW + lineIdx);
        const float zEnd = g_job.floorZCm[idxEnd];

        const float rx0 = g_job.paddedMin[0] + (static_cast<float>(ix0) + 0.5f) * kCs;
        const float rz0 = g_job.paddedMin[2] + (static_cast<float>(iz0) + 0.5f) * kCs;
        const float rx1 = g_job.paddedMin[0] + (static_cast<float>(ix1) + 0.5f) * kCs;
        const float rz1 = g_job.paddedMin[2] + (static_cast<float>(iz1) + 0.5f) * kCs;

        const float segStartX = -rx0 * 100.0f;
        const float segStartY =  rz0 * 100.0f;
        const float segEndX   = -rx1 * 100.0f;
        const float segEndY   =  rz1 * 100.0f;
        const float segDx2D   = segEndX - segStartX;
        const float segDy2D   = segEndY - segStartY;
        const float segLen2DSq = std::max(1.0f, segDx2D * segDx2D + segDy2D * segDy2D);

        // Dual-band slope-following sweep: 43cm (curbs/crates/fences/barbed-wire) + 114cm (chest/hedgerows/walls)
        static constexpr float kBandHeights[2] = { 43.0f, 114.0f };
        for (int b = 0; b < 2 && budget > 0 && QpcNow() < deadline; ++b) {
            const float hOff = kBandHeights[b];
            Vec3 curStart{ segStartX, segStartY, zStart + hOff };
            const Vec3 segEnd{ segEndX, segEndY, zEnd + hOff };

            int safety = 0;
            while (budget > 0 && QpcNow() < deadline && safety++ < 8) {
                const float dx = segEnd.X - curStart.X;
                const float dy = segEnd.Y - curStart.Y;
                const float dz = segEnd.Z - curStart.Z;
                const float remLen2D = std::sqrt(dx * dx + dy * dy);
                if (remLen2D < 35.0f) break;
                const float remLen3D = std::sqrt(dx * dx + dy * dy + dz * dz);

                TraceHit hit{};
                budget--;
                if (!g_traceFn(world, curStart, segEnd, hit) || !hit.blocking) {
                    break; // Entire slope-following span at this height is 100% clear!
                }

                if (!hit.startPenetrating) {
                    const float t = std::clamp(
                        ((hit.impactPoint.X - segStartX) * segDx2D + (hit.impactPoint.Y - segStartY) * segDy2D) / segLen2DSq,
                        0.0f, 1.0f);
                    const float interpTerrainZ = zStart + (zEnd - zStart) * t;
                    const float riseAboveTerrainCm = hit.impactPoint.Z - interpTerrainZ;

                    // ONLY inject wall voxels on genuine non-walkable vertical/steep obstacles rising >= 32cm above terrain!
                    if (hit.impactNormal.Z < kWallNormalMaxZ && riseAboveTerrainCm >= 32.0f) {
                        InjectWallVoxelAtUE(hit.impactPoint, interpTerrainZ, 260.0f);
                        if (b == 0 && QpcNow() < deadline) {
                            TryRecordVaultLink(world, hit.impactPoint, hit.impactNormal, interpTerrainZ, budget);
                        }
                    }
                }

                const float step = std::max(64.0f, hit.distance + 64.0f);
                if (step >= remLen3D) break;
                const float invRem = 1.0f / remLen3D;
                curStart.X += dx * invRem * step;
                curStart.Y += dy * invRem * step;
                curStart.Z += dz * invRem * step;
            }
        }

        // Vehicle-only hedgerow/bocage sweep (ECC_Vehicle at +95cm): marks POLYAREA_VEHICLE_BLOCKED
        // so tanks automatically route around Carentan hedgerows while infantry still vault/walk freely!
        if (g_vehicleTraceFn != nullptr && budget > 0 && QpcNow() < deadline) {
            Vec3 curStart{ segStartX, segStartY, zStart + 95.0f };
            const Vec3 segEnd{ segEndX, segEndY, zEnd + 95.0f };
            int safety = 0;
            while (budget > 0 && QpcNow() < deadline && safety++ < 6) {
                const float dx = segEnd.X - curStart.X;
                const float dy = segEnd.Y - curStart.Y;
                const float dz = segEnd.Z - curStart.Z;
                const float remLen2D = std::sqrt(dx * dx + dy * dy);
                if (remLen2D < 35.0f) break;
                const float remLen3D = std::sqrt(dx * dx + dy * dy + dz * dz);

                TraceHit hit{};
                budget--;
                if (!g_vehicleTraceFn(world, curStart, segEnd, hit) || !hit.blocking) {
                    break;
                }
                if (hit.startPenetrating) {
                    // Thick Normandy bocage hedgerow / vehicle blocker encapsulating sweep start -> still mark blocked!
                    MarkVehicleBlockedAtUE(curStart);
                } else {
                    const float t = std::clamp(
                        ((hit.impactPoint.X - segStartX) * segDx2D + (hit.impactPoint.Y - segStartY) * segDy2D) / segLen2DSq,
                        0.0f, 1.0f);
                    const float interpTerrainZ = zStart + (zEnd - zStart) * t;
                    const float riseAboveTerrainCm = hit.impactPoint.Z - interpTerrainZ;
                    // Catch both vertical hedgerows AND >32.8 deg sloped earthen bocage berms (normal.Z < 0.84)
                    if (hit.impactNormal.Z < 0.84f && riseAboveTerrainCm >= 25.0f) {
                        MarkVehicleBlockedAtUE(hit.impactPoint);
                    }
                }
                const float step = std::max(64.0f, hit.distance + 64.0f);
                if (step >= remLen3D) break;
                const float invRem = 1.0f / remLen3D;
                curStart.X += dx * invRem * step;
                curStart.Y += dy * invRem * step;
                curStart.Z += dz * invRem * step;
            }
        }

        // Probe forward step-up AND forward drop-down ledge/steep-slope at segment end
        ProbeStepUpLedgeAt(world, alongX, lineIdx, endCell, +1, budget, deadline);
        ProbeDropDownLedgeAt(world, alongX, lineIdx, endCell, +1, budget, deadline);

        i = endCell + 1;
        g_job.lineSubCursor = i;
    }

    if (i >= kGridW - 1) {
        g_job.lineSubCursor = 0;
        return true;
    }
    return false;
}

void StepStage1_ThinWallsAndVaults(void* world, int& budget, int64_t deadline) {
    while (g_job.cursor < kGridW * 2 && budget > 0 && QpcNow() < deadline) {
        const int c = g_job.cursor;
        const bool lineDone = (c < kGridW)
            ? SweepHorizontalLine(world, true,  c,          budget, deadline)
            : SweepHorizontalLine(world, false, c - kGridW, budget, deadline);
        if (lineDone) {
            g_job.cursor++;
        } else {
            break;
        }
    }
    if (g_job.cursor >= kGridW * 2) {
        // Stamp consensus-confirmed runtime obstacles as a tight 1x1 cell (<= 0.64m) so valid corridors stay open!
        for (const auto& obs : g_learnedObstacles) {
            if (!obs.valid) continue;
            float rc[3];
            UE2RC(obs.uePos, rc);
            if (rc[0] >= g_job.paddedMin[0] - 0.8f && rc[0] <= g_job.paddedMax[0] + 0.8f &&
                rc[2] >= g_job.paddedMin[2] - 0.8f && rc[2] <= g_job.paddedMax[2] + 0.8f) {
                InjectSingleCellWallAtUE(obs.uePos, obs.uePos.Z - 30.0f, 260.0f);
            }
        }
        g_job.stage = 2;
    }
}

// Slope-continuous ledge filter: replaces stock rcFilterLedgeSpans (whose highest-lowest > climb check
// wiped out continuous 25-43 deg hills when cs=0.64m > ch=0.20m). Keeps 0-43 deg hillsides intact while
// marking genuine cliff drop-offs (>60cm drop or empty void) as unwalkable.
void FilterLedgeSpansSlopeAware(rcHeightfield& hf) {
    constexpr int kMaxHfHeight = 0xffff;
    const int xSize = hf.width;
    const int zSize = hf.height;

    for (int z = 0; z < zSize; ++z) {
        for (int x = 0; x < xSize; ++x) {
            for (rcSpan* span = hf.spans[x + z * xSize]; span; span = span->next) {
                if (span->area == RC_NULL_AREA) continue;

                const int floor   = static_cast<int>(span->smax);
                const int ceiling = span->next ? static_cast<int>(span->next->smin) : kMaxHfHeight;

                int  lowestNeighborDiff = kMaxHfHeight;
                bool dropOffLedge       = false;

                for (int dir = 0; dir < 4; ++dir) {
                    const int nx = x + rcGetDirOffsetX(dir);
                    const int nz = z + rcGetDirOffsetY(dir);
                    if (nx < 0 || nz < 0 || nx >= xSize || nz >= zSize) {
                        dropOffLedge = true;
                        break;
                    }

                    const rcSpan* nb = hf.spans[nx + nz * xSize];
                    int nbCeiling = nb ? static_cast<int>(nb->smin) : kMaxHfHeight;
                    if (std::min(ceiling, nbCeiling) - floor >= kWalkableHeightVx) {
                        dropOffLedge = true;
                        break;
                    }

                    for (; nb != nullptr; nb = nb->next) {
                        const int nbFloor = static_cast<int>(nb->smax);
                        nbCeiling = nb->next ? static_cast<int>(nb->next->smin) : kMaxHfHeight;
                        if (std::min(ceiling, nbCeiling) - std::max(floor, nbFloor) < kWalkableHeightVx) {
                            continue;
                        }

                        const int diff = nbFloor - floor;
                        if (diff < lowestNeighborDiff) lowestNeighborDiff = diff;
                        if (diff < -kWalkableClimbVx) {
                            dropOffLedge = true;
                            break;
                        }
                    }
                    if (dropOffLedge) break;
                }

                if (dropOffLedge || lowestNeighborDiff < -kWalkableClimbVx) {
                    span->area = RC_NULL_AREA;
                }
            }
        }
    }
}

void PruneSheerStepConnections(rcCompactHeightfield& chf) {
    const int xSize = chf.width;
    const int zSize = chf.height;
    for (int z = 0; z < zSize; ++z) {
        for (int x = 0; x < xSize; ++x) {
            const rcCompactCell& cell = chf.cells[x + z * xSize];
            for (int i = static_cast<int>(cell.index), ni = static_cast<int>(cell.index + cell.count); i < ni; ++i) {
                rcCompactSpan& span = chf.spans[i];
                for (int dir = 0; dir < 4; ++dir) {
                    const int con = rcGetCon(span, dir);
                    if (con == RC_NOT_CONNECTED) continue;
                    const int nx = x + rcGetDirOffsetX(dir);
                    const int nz = z + rcGetDirOffsetY(dir);
                    const rcCompactCell& nbCell = chf.cells[nx + nz * xSize];
                    const rcCompactSpan& nbSpan = chf.spans[static_cast<int>(nbCell.index) + con];
                    if (!IsTraversableStepBetweenCells(x, z, static_cast<int>(span.y),
                                                       nx, nz, static_cast<int>(nbSpan.y))) {
                        rcSetCon(span, dir, RC_NOT_CONNECTED);
                    }
                }
            }
        }
    }
}

void StepStage2_BuildRecastTile() {
    const int tx = g_job.tx;
    const int ty = g_job.ty;
    const int64_t key = PackTile(tx, ty);

    rcFilterLowHangingWalkableObstacles(g_rcCtx, kMaxSheerStepVx, *g_job.hf);
    FilterLedgeSpansSlopeAware(*g_job.hf);
    rcFilterWalkableLowHeightSpans(g_rcCtx, kWalkableHeightVx, *g_job.hf);

    rcCompactHeightfield* chf = rcAllocCompactHeightfield();
    rcContourSet*         cset = nullptr;
    rcPolyMesh*           pmesh = nullptr;
    rcPolyMeshDetail*     dmesh = nullptr;

    auto cleanupAll = [&]() {
        if (dmesh) rcFreePolyMeshDetail(dmesh);
        if (pmesh) rcFreePolyMesh(pmesh);
        if (cset)  rcFreeContourSet(cset);
        if (chf)   rcFreeCompactHeightfield(chf);
        g_job.Clear();
        auto it = g_tileMap.find(key);
        if (it != g_tileMap.end()) it->second.state = TileState::Built;
    };

    if (!chf || !rcBuildCompactHeightfield(g_rcCtx, kWalkableHeightVx, kWalkableClimbVx, *g_job.hf, *chf)) {
        cleanupAll();
        return;
    }
    PruneSheerStepConnections(*chf);

    // Snapshot pre-erosion walkable areas so narrow trenches / doorways (1.28-1.92m wide) that
    // would otherwise be completely wiped by bilateral 0.64m wall erosion can be rescued as POLYAREA_NARROW.
    std::vector<uint8_t> preErodeArea(static_cast<size_t>(chf->spanCount));
    if (chf->spanCount > 0) {
        std::memcpy(preErodeArea.data(), chf->areas, static_cast<size_t>(chf->spanCount));
    }

    if (!rcErodeWalkableArea(g_rcCtx, kWalkableRadiusVx, *chf)) {
        cleanupAll();
        return;
    }

    // Distance field BEFORE splitting wide/narrow areas measures exact clearance from solid obstacles/walls.
    if (!rcBuildDistanceField(g_rcCtx, *chf)) {
        cleanupAll();
        return;
    }

    // 1) Rescue eroded spans inside narrow passages/trenches (those with NO surviving wide walkable neighbor
    //    but connected to >=1 pre-erode walkable neighbor) as POLYAREA_NARROW so Kursk trenches stay meshed!
    // 2) Tag surviving wall-hugging (<2.56m from true wall -> dist < 6) or steep (>28 deg) spans as POLYAREA_NARROW
    //    so tanks (cost 24.0) stay on wide flat roads/fields while infantry (cost 1.05) walk freely!
    {
        const int xSize = chf->width;
        const int zSize = chf->height;
        std::vector<uint8_t> markNarrow(static_cast<size_t>(chf->spanCount), 0);
        std::vector<uint8_t> markVehBlocked(static_cast<size_t>(chf->spanCount), 0);
        for (int z = 0; z < zSize; ++z) {
            for (int x = 0; x < xSize; ++x) {
                const int cellIdx = x + z * xSize;
                const rcCompactCell& cell = chf->cells[cellIdx];
                const bool hasFloorN = (g_job.hasFloor[cellIdx] != 0);
                const bool isVehBlk  = (g_job.vehBlocked[cellIdx] != 0);
                const float floorNz  = hasFloorN ? g_job.floorNormal[cellIdx].Z : 1.0f;
                const int floorVx    = hasFloorN ? static_cast<int>(ClampSpanY(g_job.floorZCm[cellIdx] * 0.01f)) : -9999;

                for (int i = static_cast<int>(cell.index), ni = static_cast<int>(cell.index + cell.count); i < ni; ++i) {
                    if (chf->areas[i] == RC_WALKABLE_AREA) {
                        const bool nearWall  = (chf->dist && chf->dist[i] < 6u);
                        const bool onFloor   = hasFloorN && (std::abs(static_cast<int>(chf->spans[i].y) - floorVx) <= 1);
                        const bool steepBerm = onFloor && (floorNz < 0.84f); // >32.8 deg earthen bocage bank -> hard exclude tanks!
                        const bool steepBank = onFloor && (floorNz < 0.88f);
                        if ((isVehBlk && (!hasFloorN || std::abs(static_cast<int>(chf->spans[i].y) - floorVx) <= 2)) || steepBerm) {
                            markVehBlocked[i] = 1;
                        } else if (nearWall || steepBank) {
                            markNarrow[i] = 1;
                        }
                    } else if (preErodeArea[i] == RC_WALKABLE_AREA) {
                        const rcCompactSpan& s = chf->spans[i];
                        bool hasSurvivingWideNb = false;
                        int preWalkNb = 0;
                        for (int dir = 0; dir < 4; ++dir) {
                            const int con = rcGetCon(s, dir);
                            if (con == RC_NOT_CONNECTED) continue;
                            const int nx = x + rcGetDirOffsetX(dir);
                            const int nz = z + rcGetDirOffsetY(dir);
                            const int niSpan = static_cast<int>(chf->cells[nx + nz * xSize].index) + con;
                            if (chf->areas[niSpan] == RC_WALKABLE_AREA) {
                                hasSurvivingWideNb = true;
                                break;
                            }
                            if (preErodeArea[niSpan] == RC_WALKABLE_AREA) {
                                preWalkNb++;
                            }
                        }
                        if (!hasSurvivingWideNb && preWalkNb >= 1) {
                            if (isVehBlk) markVehBlocked[i] = 1;
                            else          markNarrow[i] = 1;
                        }
                    }
                }
            }
        }
        for (int i = 0; i < chf->spanCount; ++i) {
            if (markVehBlocked[i]) {
                chf->areas[i] = POLYAREA_VEHICLE_BLOCKED;
            } else if (markNarrow[i]) {
                chf->areas[i] = POLYAREA_NARROW;
            }
        }
    }

    if (!rcBuildLayerRegions(g_rcCtx, *chf, kBorderSize, 4 /*minRegionArea*/)) {
        cleanupAll();
        return;
    }

    cset = rcAllocContourSet();
    if (!cset || !rcBuildContours(g_rcCtx, *chf, 1.25f /*maxSimplificationError*/,
                                  static_cast<int>(12.0f / kCs) /*maxEdgeLen*/, *cset)) {
        cleanupAll();
        return;
    }
    if (cset->nconts == 0) {
        cleanupAll();
        return;
    }

    pmesh = rcAllocPolyMesh();
    if (!pmesh || !rcBuildPolyMesh(g_rcCtx, *cset, DT_VERTS_PER_POLYGON, *pmesh) || pmesh->npolys == 0) {
        cleanupAll();
        return;
    }

    dmesh = rcAllocPolyMeshDetail();
    if (!dmesh || !rcBuildPolyMeshDetail(g_rcCtx, *pmesh, *chf, kCs * 4.0f, kCh * 1.2f, *dmesh)) {
        cleanupAll();
        return;
    }

    for (int i = 0; i < pmesh->npolys; ++i) {
        if (pmesh->areas[i] == RC_WALKABLE_AREA) {
            pmesh->areas[i] = POLYAREA_GROUND;
            pmesh->flags[i] = POLYFLAGS_WALK;
        } else if (pmesh->areas[i] == POLYAREA_NARROW) {
            pmesh->flags[i] = POLYFLAGS_WALK;
        } else if (pmesh->areas[i] == POLYAREA_VEHICLE_BLOCKED) {
            // Infantry filters ignore POLYFLAGS_VEHICLE_BLOCKED (walk/vault freely); tanks hard-exclude it!
            pmesh->flags[i] = POLYFLAGS_WALK | POLYFLAGS_VEHICLE_BLOCKED;
        }
    }

    dtNavMeshCreateParams params{};
    params.verts            = pmesh->verts;
    params.vertCount        = pmesh->nverts;
    params.polys            = pmesh->polys;
    params.polyAreas        = pmesh->areas;
    params.polyFlags        = pmesh->flags;
    params.polyCount        = pmesh->npolys;
    params.nvp              = pmesh->nvp;
    params.detailMeshes     = dmesh->meshes;
    params.detailVerts      = dmesh->verts;
    params.detailVertsCount = dmesh->nverts;
    params.detailTris       = dmesh->tris;
    params.detailTriCount   = dmesh->ntris;
    params.offMeshConVerts  = g_job.offCount > 0 ? g_job.offVerts : nullptr;
    params.offMeshConRad    = g_job.offCount > 0 ? g_job.offRad   : nullptr;
    params.offMeshConDir    = g_job.offCount > 0 ? g_job.offDir   : nullptr;
    params.offMeshConAreas  = g_job.offCount > 0 ? g_job.offAreas : nullptr;
    params.offMeshConFlags  = g_job.offCount > 0 ? g_job.offFlags : nullptr;
    params.offMeshConUserID = g_job.offCount > 0 ? g_job.offId    : nullptr;
    params.offMeshConCount  = g_job.offCount;
    params.walkableHeight   = kAgentHeightM;
    params.walkableRadius   = kAgentRadiusM;
    params.walkableClimb    = kAgentMaxClimbM;
    params.tileX            = tx;
    params.tileY            = ty;
    params.tileLayer        = 0;
    rcVcopy(params.bmin, pmesh->bmin);
    rcVcopy(params.bmax, pmesh->bmax);
    params.cs               = kCs;
    params.ch               = kCh;
    params.buildBvTree      = true;

    unsigned char* navData = nullptr;
    int navDataSize = 0;
    if (dtCreateNavMeshData(&params, &navData, &navDataSize) && navData) {
        const int storedOffLinks = reinterpret_cast<const dtMeshHeader*>(navData)->offMeshConCount;
        const dtTileRef existing = g_navMesh->getTileRefAt(tx, ty, 0);
        if (existing) g_navMesh->removeTile(existing, nullptr, nullptr);
        if (dtStatusFailed(g_navMesh->addTile(navData, navDataSize, DT_TILE_FREE_DATA, 0, nullptr))) {
            dtFree(navData);
        } else {
            auto it = g_tileMap.find(key);
            if (it != g_tileMap.end()) it->second.hasPolys = true;
            if (!existing) g_stats.tilesBuilt++;
            g_stats.offMeshLinks += storedOffLinks;
            g_stats.tilesVersion++;
            g_dirtyTilesSinceSave++;
            if (g_lastSaveQpc == 0) g_lastSaveQpc = QpcNow();
        }
    }
    cleanupAll();
}

struct AsyncDiskSaveJob {
    std::wstring         dirW;
    std::wstring         tmpPathW;
    std::wstring         finalPathW;
    std::string          mapName;
    uint32_t             tileCount = 0;
    std::vector<uint8_t> payload;
    void               (*logFn)(const char*, ...) = nullptr;
};

HANDLE          g_asyncSaveThread  = nullptr;
volatile LONG   g_asyncSaveRunning = 0;
int             g_stage2DeferCount = 0;

void ExecuteDiskSaveJob(const AsyncDiskSaveJob& job) {
    const int64_t t0 = QpcNow();
    if (!job.dirW.empty()) CreateDirectoryW(job.dirW.c_str(), nullptr);

    HANDLE hFile = CreateFileW(job.tmpPathW.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        if (job.logFn) {
            job.logFn("HLLNav::DiskCache SAVE FAILED %s: CreateFileW err=%lu",
                      job.mapName.c_str(), static_cast<unsigned long>(GetLastError()));
        }
        return;
    }

    const bool ok = WriteAllBytes(hFile, job.payload.data(), static_cast<uint32_t>(job.payload.size()));
    CloseHandle(hFile);

    if (!ok) {
        DeleteFileW(job.tmpPathW.c_str());
        if (job.logFn) {
            job.logFn("HLLNav::DiskCache SAVE FAILED %s: write error", job.mapName.c_str());
        }
        return;
    }

    if (!MoveFileExW(job.tmpPathW.c_str(), job.finalPathW.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        const DWORD err = GetLastError();
        DeleteFileW(job.tmpPathW.c_str());
        if (job.logFn) {
            job.logFn("HLLNav::DiskCache SAVE FAILED %s: MoveFileExW err=%lu",
                      job.mapName.c_str(), static_cast<unsigned long>(err));
        }
        return;
    }

    if (job.logFn) {
        job.logFn("HLLNav::DiskCache SAVE %s: %u tiles (%u KB) in %.2fms (async)",
                  job.mapName.c_str(), job.tileCount,
                  static_cast<unsigned>(job.payload.size() / 1024u), QpcElapsedMs(t0));
    }
}

DWORD WINAPI AsyncDiskSaveThreadProc(LPVOID param) {
    auto* job = static_cast<AsyncDiskSaveJob*>(param);
    if (job) {
        ExecuteDiskSaveJob(*job);
        delete job;
    }
    InterlockedExchange(&g_asyncSaveRunning, 0);
    return 0;
}

void ReapAsyncSaveThread(bool waitForCompletion) {
    if (!g_asyncSaveThread) return;
    if (waitForCompletion) {
        WaitForSingleObject(g_asyncSaveThread, 5000);
        CloseHandle(g_asyncSaveThread);
        g_asyncSaveThread = nullptr;
        InterlockedExchange(&g_asyncSaveRunning, 0);
    } else if (InterlockedCompareExchange(&g_asyncSaveRunning, 0, 0) == 0) {
        if (WaitForSingleObject(g_asyncSaveThread, 0) == WAIT_OBJECT_0) {
            CloseHandle(g_asyncSaveThread);
            g_asyncSaveThread = nullptr;
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------
bool Init(FnWorldTrace traceFn, void (*logFn)(const char*, ...)) {
    g_traceFn = traceFn;
    g_logFn   = logFn;
    Reset();
    const bool ok = EnsureWorldObjects();
    if (ok && g_logFn) {
        g_logFn("HLLNav::Init PASS: Upstream Recast + Detour + DetourCrowd 3D tiled engine ready (32m tiles, cs=0.64m)");
    }
    return ok;
}

void SetWaterCheckCallback(FnWaterCheck waterFn) {
    g_waterCheckFn = waterFn;
}

bool IsPointInDeepWater(const Vec3& uePos) {
    return (g_waterCheckFn != nullptr) && g_waterCheckFn(uePos.X, uePos.Y, uePos.Z);
}

void SetVehicleTraceCallback(FnWorldTrace vehicleTraceFn) {
    g_vehicleTraceFn = vehicleTraceFn;
}

void SetCacheDir(const char* dirUtf8) {
    if (!dirUtf8 || !dirUtf8[0]) return;
    std::string dir(dirUtf8);
    for (char& ch : dir) {
        if (ch == '/') ch = '\\';
    }
    while (dir.size() > 3 && dir.back() == '\\') {
        dir.pop_back();
    }
    if (dir.empty()) return;

    const std::wstring baseW = Utf8ToWide(dir);
    if (!baseW.empty()) {
        CreateDirectoryW(baseW.c_str(), nullptr);
    }

    if (!EndsWithNavCacheDir(dir)) {
        if (dir.back() != '\\') dir.push_back('\\');
        dir += "navcache";
    }
    const std::wstring cacheW = Utf8ToWide(dir);
    if (!cacheW.empty()) {
        CreateDirectoryW(cacheW.c_str(), nullptr);
    }

    g_cacheDir = dir;

    if (!g_mapName.empty() && !g_cacheLoadedForMap) {
        if (g_navMesh) {
            TryLoadDiskCache();
        } else {
            g_cacheLoadPending = true;
        }
    }
}

void SetMapName(const char* mapNameUtf8) {
    const std::string clean = SanitizeMapName(mapNameUtf8);
    if (clean.empty()) return;

    if (clean == g_mapName) {
        if (!g_cacheLoadedForMap && !g_cacheDir.empty()) {
            if (g_navMesh) {
                TryLoadDiskCache();
            } else {
                g_cacheLoadPending = true;
            }
        }
        return;
    }

    if (g_navMesh && !g_mapName.empty() && g_dirtyTilesSinceSave > 0) {
        FlushDiskCache(true);
    } else {
        ReapAsyncSaveThread(true);
    }

    g_mapName             = clean;
    g_cacheLoadedForMap   = false;
    g_dirtyTilesSinceSave = 0;
    g_lastSaveQpc         = QpcNow();

    if (g_navMesh && !g_cacheDir.empty()) {
        TryLoadDiskCache();
    } else {
        g_cacheLoadPending = true;
    }
}

void FlushDiskCache(bool waitForCompletion) {
    ReapAsyncSaveThread(waitForCompletion);

    if (!g_navMesh || g_cacheDir.empty() || g_mapName.empty() || g_dirtyTilesSinceSave <= 0) return;

    // Never block GameThread during periodic auto-save if a previous background save is still active
    if (!waitForCompletion && (g_asyncSaveThread != nullptr || InterlockedCompareExchange(&g_asyncSaveRunning, 0, 0) != 0)) {
        return;
    }

    const dtNavMesh* constNav = g_navMesh;
    const int maxTiles = constNav->getMaxTiles();

    std::vector<const dtMeshTile*> tilesToSave;
    tilesToSave.reserve(std::min<int>(maxTiles, static_cast<int>(kMaxCachedTiles)));
    size_t totalBytes = sizeof(NavCacheHeader);
    for (int i = 0; i < maxTiles; ++i) {
        const dtMeshTile* tile = constNav->getTile(i);
        if (!tile || !tile->header || !tile->data || tile->dataSize <= 0) continue;
        if (tile->header->layer != 0) continue;
        if (static_cast<uint32_t>(tile->dataSize) >= kMaxTileDataBytes) continue;
        tilesToSave.push_back(tile);
        totalBytes += sizeof(NavCacheTileRecord) + static_cast<size_t>(tile->dataSize);
        if (tilesToSave.size() >= kMaxCachedTiles) break;
    }

    if (tilesToSave.empty()) {
        g_dirtyTilesSinceSave = 0;
        g_lastSaveQpc = QpcNow();
        return;
    }

    const std::string finalPathUtf8 = g_cacheDir + "\\" + g_mapName + ".navcache";
    const std::string tmpPathUtf8   = finalPathUtf8 + ".tmp";
    const std::wstring finalPathW   = Utf8ToWide(finalPathUtf8);
    const std::wstring tmpPathW     = Utf8ToWide(tmpPathUtf8);
    if (finalPathW.empty() || tmpPathW.empty()) return;

    // Snapshot serialized bytes on GameThread (<0.2ms memcpy), zero UObject/dtNavMesh access on worker thread!
    auto* job = new AsyncDiskSaveJob();
    job->dirW       = Utf8ToWide(g_cacheDir);
    job->tmpPathW   = tmpPathW;
    job->finalPathW = finalPathW;
    job->mapName    = g_mapName;
    job->tileCount  = static_cast<uint32_t>(tilesToSave.size());
    job->logFn      = g_logFn;
    job->payload.resize(totalBytes);

    NavCacheHeader hdr{};
    hdr.magic       = kCacheMagic;
    hdr.version     = kCacheVersion;
    hdr.tileSizeInt = kCacheTileConfig;
    hdr.orig[0]     = kOriginX;
    hdr.orig[1]     = kOriginY;
    hdr.orig[2]     = kOriginZ;
    hdr.tileWidth   = kTileSizeM;
    hdr.tileHeight  = kTileSizeM;
    hdr.tileCount   = job->tileCount;

    size_t writeOff = 0;
    std::memcpy(job->payload.data() + writeOff, &hdr, sizeof(hdr));
    writeOff += sizeof(hdr);

    for (const dtMeshTile* tile : tilesToSave) {
        NavCacheTileRecord rec{};
        rec.tx       = static_cast<int32_t>(tile->header->x);
        rec.ty       = static_cast<int32_t>(tile->header->y);
        rec.dataSize = static_cast<uint32_t>(tile->dataSize);
        std::memcpy(job->payload.data() + writeOff, &rec, sizeof(rec));
        writeOff += sizeof(rec);
        uint8_t* dstTile = job->payload.data() + writeOff;
        std::memcpy(dstTile, tile->data, rec.dataSize);
        // Sanitize disk copy so transient runtime POLYAREA_DANGER or disabled off-mesh links
        // NEVER get persisted into .navcache files across matches!
        auto* mh = reinterpret_cast<dtMeshHeader*>(dstTile);
        const size_t polysOff =
            static_cast<size_t>(dtAlign4(static_cast<int>(sizeof(dtMeshHeader)))) +
            static_cast<size_t>(dtAlign4(static_cast<int>(sizeof(float) * 3 * mh->vertCount)));
        if (polysOff + static_cast<size_t>(mh->polyCount) * sizeof(dtPoly) <= rec.dataSize) {
            auto* polys = reinterpret_cast<dtPoly*>(dstTile + polysOff);
            for (int pi = 0; pi < mh->polyCount; ++pi) {
                dtPoly& p = polys[pi];
                if (p.getArea() == POLYAREA_DANGER) {
                    p.setArea(POLYAREA_GROUND);
                }
                if (p.getType() == DT_POLYTYPE_OFFMESH_CONNECTION && p.flags == 0) {
                    p.flags = (p.getArea() == POLYAREA_CLIMB_DEEP) ? POLYFLAGS_CLIMB_DEEP : POLYFLAGS_VAULT;
                }
            }
        }
        writeOff += rec.dataSize;
    }

    g_dirtyTilesSinceSave = 0;
    g_lastSaveQpc = QpcNow();

    if (waitForCompletion) {
        ExecuteDiskSaveJob(*job);
        delete job;
        return;
    }

    InterlockedExchange(&g_asyncSaveRunning, 1);
    HANDLE hThread = CreateThread(nullptr, 0, &AsyncDiskSaveThreadProc, job, 0, nullptr);
    if (!hThread) {
        InterlockedExchange(&g_asyncSaveRunning, 0);
        ExecuteDiskSaveJob(*job);
        delete job;
        return;
    }
    g_asyncSaveThread = hThread;
}

void Reset() {
    const bool hadWorld = (g_navMesh != nullptr) || !g_tileMap.empty() || g_cacheLoadedForMap;
    if (g_navMesh && g_dirtyTilesSinceSave > 0) {
        FlushDiskCache(true);
    } else {
        ReapAsyncSaveThread(true);
    }
    g_stage2DeferCount = 0;
    g_job.Clear();
    g_tileMap.clear();
    g_extraFocusPoints.clear();
    g_extraRingPoints.clear();
    g_learnedObstacles = {};
    g_learnedObsHead = 0;
    g_pendingObstacles = {};
    g_pendingObsHead = 0;
    g_tempDangerPolys = {};
    g_tempDangerHead = 0;
    g_lastDangerSweepQpc = 0;
    g_blacklistedVaults = {};
    g_blacklistedVaultHead = 0;
    if (g_crowd)    { dtFreeCrowd(g_crowd);             g_crowd    = nullptr; }
    if (g_navQuery) { dtFreeNavMeshQuery(g_navQuery);   g_navQuery = nullptr; }
    if (g_navMesh)  { dtFreeNavMesh(g_navMesh);         g_navMesh  = nullptr; }
    if (g_rcCtx)    { delete g_rcCtx;                   g_rcCtx    = nullptr; }
    g_stats = NavStats{};
    g_nextOffMeshId = 1000;
    g_highWaterAgentIdx = 0;
    g_lastBakeMs = 0.0;
    g_lastCrowdMs = 0.0;
    g_dirtyTilesSinceSave = 0;
    g_lastSaveQpc = 0;
    if (hadWorld) {
        g_mapName.clear();
        g_cacheLoadedForMap = false;
        g_cacheLoadPending = false;
    }
}

void RequestTileFocusSingle(const Vec3& uePos) {
    if (g_extraFocusPoints.size() >= kMaxExtraFocusPoints) return;
    if (!std::isfinite(uePos.X) || !std::isfinite(uePos.Y) || !std::isfinite(uePos.Z)) return;
    g_extraFocusPoints.push_back(uePos);
}

void RequestTileFocusRing(const Vec3& uePos) {
    if (g_extraRingPoints.size() >= kMaxExtraRingPoints) return;
    if (!std::isfinite(uePos.X) || !std::isfinite(uePos.Y) || !std::isfinite(uePos.Z)) return;
    g_extraRingPoints.push_back(uePos);
}

void RequestTileFocus(const Vec3& uePos) {
    RequestTileFocusSingle(uePos);
}

void StepTileBuilder(void* world,
                     const Vec3* focusPoints, int focusCount,
                     const Vec3* goalPoints, int goalCount,
                     int rayBudget,
                     float maxBudgetMs,
                     float recentFrameMs) {
    if (!world || !g_traceFn || !EnsureWorldObjects()) {
        g_extraFocusPoints.clear();
        g_extraRingPoints.clear();
        g_lastBakeMs = 0.0;
        return;
    }

    ReapAsyncSaveThread(false);
    const int64_t tStart = QpcNow();

    // 1. Queue 32m x 32m tiles under focus points (1-ring) + extra vehicle ring/single focus points
    auto queueFocusRing = [](const Vec3& pt, float basePrio) {
        int tx = 0, ty = 0;
        WorldToTile(pt, tx, ty);
        const float elevM = pt.Z * 0.01f;
        QueueTileIfMissing(tx, ty, elevM, basePrio);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const float prio = basePrio + ((dx * dx + dy * dy == 1) ? 1.0f : 2.0f);
                QueueTileIfMissing(tx + dx, ty + dy, elevM, prio);
            }
        }
    };
    if (focusPoints && focusCount > 0) {
        for (int i = 0; i < focusCount; ++i) {
            queueFocusRing(focusPoints[i], 0.0f);
        }
    }
    for (const auto& ringPt : g_extraRingPoints) {
        queueFocusRing(ringPt, 0.4f);
    }
    g_extraRingPoints.clear();
    for (const auto& extraPt : g_extraFocusPoints) {
        int tx = 0, ty = 0;
        WorldToTile(extraPt, tx, ty);
        QueueTileIfMissing(tx, ty, extraPt.Z * 0.01f, 1.5f);
    }
    g_extraFocusPoints.clear();

    // Queue objective Strongpoint tiles
    if (goalPoints && goalCount > 0) {
        for (int g = 0; g < goalCount; ++g) {
            int gx = 0, gy = 0;
            WorldToTile(goalPoints[g], gx, gy);
            const float elevM = goalPoints[g].Z * 0.01f;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    QueueTileIfMissing(gx + dx, gy + dy, elevM, 3.0f + static_cast<float>(std::abs(dx) + std::abs(dy)));
                }
            }
        }
    }

    if (maxBudgetMs <= 0.0f) {
        g_lastBakeMs = QpcElapsedMs(tStart);
        return;
    }

    // Hard QPC wall-clock budget (warmup capped at min(maxBudgetMs * 1.5f, 1.2f) ms, zero blind ray storms)
    const float effBudgetMs = (g_stats.tilesBuilt < 12)
        ? std::min(maxBudgetMs * 1.5f, 1.2f)
        : maxBudgetMs;
    const int64_t deadline = tStart + MsToQpcTicks(static_cast<double>(effBudgetMs));

    int budget = std::max(rayBudget, 0);
    int safety = 0;
    while (QpcNow() < deadline && safety++ < 4) {
        if (!g_job.active) {
            if (budget <= 0) break;
            if (!StartNextQueuedTile()) break;
        }
        if (g_job.stage == 0) {
            if (budget <= 0) break;
            StepStage0_VerticalColumns(world, budget, deadline);
        } else if (g_job.stage == 1) {
            if (budget <= 0) break;
            StepStage1_ThinWallsAndVaults(world, budget, deadline);
        } else {
            // Defer heavy Recast tile triangulation on overloaded frames (>22ms) with anti-starvation cap
            if (recentFrameMs > 22.0f && g_stats.tilesBuilt >= 12 && g_stage2DeferCount < 6) {
                g_stage2DeferCount++;
                break;
            }
            if (safety > 1 && QpcElapsedMs(tStart) > static_cast<double>(effBudgetMs) * 0.55) {
                break; // Defer triangulation to next frame to keep strict frame budget
            }
            g_stage2DeferCount = 0;
            StepStage2_BuildRecastTile();
            break; // At most 1 Recast mesh triangulation per frame for buttery-smooth frame pacing
        }
    }

    if (g_dirtyTilesSinceSave >= kAutoSaveMinNewTiles &&
        !g_cacheDir.empty() && !g_mapName.empty() &&
        g_lastSaveQpc != 0 && QpcElapsedMs(g_lastSaveQpc) >= kAutoSaveMinIntervalMs) {
        FlushDiskCache(false);
    }

    g_lastBakeMs = QpcElapsedMs(tStart);
}

void StepCrowd(float dt) {
    if (!g_crowd) {
        g_lastCrowdMs = 0.0;
        return;
    }
    const int64_t t0 = QpcNow();
    // Periodically expire single-report temporary POLYAREA_DANGER markings back to POLYAREA_GROUND
    if (g_navMesh && (g_lastDangerSweepQpc == 0 || QpcElapsedMs(g_lastDangerSweepQpc) >= 1000.0)) {
        g_lastDangerSweepQpc = t0;
        for (auto& td : g_tempDangerPolys) {
            if (!td.valid) continue;
            if (t0 >= td.expireQpc) {
                unsigned char area = 0;
                if (dtStatusSucceed(g_navMesh->getPolyArea(td.ref, &area)) && area == POLYAREA_DANGER) {
                    g_navMesh->setPolyArea(td.ref, POLYAREA_GROUND);
                }
                td.valid = false;
                td.ref   = 0;
            }
        }
    }
    g_crowd->update(dt, nullptr);
    int active = 0;
    int newHighWater = 0;
    const int limit = std::min(g_highWaterAgentIdx, g_crowd->getAgentCount());
    for (int i = 0; i < limit; ++i) {
        const dtCrowdAgent* ag = g_crowd->getAgent(i);
        if (ag && ag->active) {
            active++;
            newHighWater = i + 1;
        }
    }
    g_highWaterAgentIdx = newHighWater;
    g_stats.activeAgents = active;
    g_lastCrowdMs = QpcElapsedMs(t0);
}

double GetLastBakeMs() { return g_lastBakeMs; }
double GetLastCrowdMs() { return g_lastCrowdMs; }

int EnsureAgent(int agentIdx, const Vec3& ueFeetPos, float maxSpeedCmPerSec) {
    if (!EnsureWorldObjects()) return -1;
    if (agentIdx >= 0 && agentIdx < g_crowd->getAgentCount()) {
        const dtCrowdAgent* ag = g_crowd->getAgent(agentIdx);
        if (ag && ag->active) {
            if (agentIdx + 1 > g_highWaterAgentIdx) g_highWaterAgentIdx = agentIdx + 1;
            return agentIdx;
        }
    }

    // Only register agent once its underlying tile (or neighbor within 4m) has walkable NavMesh polygons
    float rcPos[3], nearest[3];
    UE2RC(ueFeetPos, rcPos);
    const float ext[3] = { 4.0f, 8.0f, 4.0f };
    dtPolyRef ref = 0;
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcPos, ext, &g_queryFilter, &ref, nearest)) || ref == 0) {
        return -1;
    }

    dtCrowdAgentParams ap{};
    ap.radius                = kAgentRadiusM;
    ap.height                = kAgentHeightM;
    ap.maxAcceleration       = 18.0f;
    ap.maxSpeed              = std::max(1.5f, maxSpeedCmPerSec * 0.01f);
    ap.collisionQueryRange   = ap.radius * 10.0f;
    ap.pathOptimizationRange = ap.radius * 28.0f;
    ap.separationWeight      = 4.2f;
    ap.updateFlags           = DT_CROWD_ANTICIPATE_TURNS |
                               DT_CROWD_OBSTACLE_AVOIDANCE |
                               DT_CROWD_SEPARATION |
                               DT_CROWD_OPTIMIZE_VIS |
                               DT_CROWD_OPTIMIZE_TOPO;
    ap.obstacleAvoidanceType = 0;
    ap.queryFilterType       = 0;
    ap.userData              = nullptr;

    const int newIdx = g_crowd->addAgent(nearest, &ap);
    if (newIdx >= 0 && newIdx + 1 > g_highWaterAgentIdx) {
        g_highWaterAgentIdx = newIdx + 1;
    }
    return newIdx;
}

void RemoveAgent(int agentIdx) {
    if (!g_crowd || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return;
    g_crowd->removeAgent(agentIdx);
    if (agentIdx + 1 == g_highWaterAgentIdx) {
        while (g_highWaterAgentIdx > 0) {
            const dtCrowdAgent* ag = g_crowd->getAgent(g_highWaterAgentIdx - 1);
            if (ag && ag->active) break;
            g_highWaterAgentIdx--;
        }
    }
}

void SyncAgentTransform(int agentIdx, const Vec3& ueFeetPos, const Vec3& ueVelCmPerSec, float maxSpeedCmPerSec) {
    if (!g_crowd || !g_navQuery || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return;
    dtCrowdAgent* ag = g_crowd->getEditableAgent(agentIdx);
    if (!ag || !ag->active) return;

    const float wantSpeedM = std::max(1.2f, maxSpeedCmPerSec * 0.01f);
    if (std::fabs(ag->params.maxSpeed - wantSpeedM) > 0.15f) {
        dtCrowdAgentParams ap = ag->params;
        ap.maxSpeed = wantSpeedM;
        g_crowd->updateAgentParameters(agentIdx, &ap);
    }

    if (ag->state != DT_CROWDAGENT_STATE_WALKING) return;

    float rcPos[3];
    UE2RC(ueFeetPos, rcPos);
    const float dx = rcPos[0] - ag->npos[0];
    const float dz = rcPos[2] - ag->npos[2];
    const float drift2D = std::sqrt(dx * dx + dz * dz);
    const float driftZ  = std::fabs(rcPos[1] - ag->npos[1]);

    if (drift2D > 4.5f) {
        // Teleported / respawned: re-seat corridor onto nearest valid polygon (preferring same elevation band)
        const float tightExt[3] = { 3.5f, 1.8f, 3.5f };
        const float wideExt[3]  = { 4.5f, 8.0f, 4.5f };
        dtPolyRef ref = 0;
        float nearest[3];
        if ((dtStatusSucceed(g_navQuery->findNearestPoly(rcPos, tightExt, &g_queryFilter, &ref, nearest)) && ref != 0) ||
            (dtStatusSucceed(g_navQuery->findNearestPoly(rcPos, wideExt, &g_queryFilter, &ref, nearest)) && ref != 0)) {
            ag->corridor.reset(ref, nearest);
            dtVcopy(ag->npos, nearest);
            if (ag->targetRef != 0) {
                g_crowd->requestMoveTarget(agentIdx, ag->targetRef, ag->targetPos);
            }
        }
    } else if (driftZ > 1.15f) {
        // Vertical drop into a deep trench or multi-story floor transition: re-seat ONLY onto a polygon
        // within +/-1.15m vertically so we NEVER snap a trench-bottom soldier up onto the trench rim!
        const float vertExt[3] = { 2.0f, 1.15f, 2.0f };
        dtPolyRef ref = 0;
        float nearest[3];
        if (dtStatusSucceed(g_navQuery->findNearestPoly(rcPos, vertExt, &g_queryFilter, &ref, nearest)) &&
            ref != 0 && std::fabs(nearest[1] - rcPos[1]) <= 1.15f) {
            ag->corridor.reset(ref, nearest);
            dtVcopy(ag->npos, nearest);
            if (ag->targetRef != 0) {
                g_crowd->requestMoveTarget(agentIdx, ag->targetRef, ag->targetPos);
            }
        }
    } else if (drift2D > 0.18f) {
        // Sync abstract DetourCrowd agent onto actual UE4 CharacterMovement physics position
        if (ag->corridor.movePosition(rcPos, g_navQuery, &g_queryFilter)) {
            dtVcopy(ag->npos, ag->corridor.getPos());
        }
        // If UE4 physically vaulted across an unlinked fence/wall edge onto an adjacent polygon,
        // movePosition stops at the wall edge (remDrift > 0.85m) -> snap corridor onto landing polygon!
        const float remDrift = std::hypot(rcPos[0] - ag->npos[0], rcPos[2] - ag->npos[2]);
        if (remDrift > 0.85f) {
            const float ext[3] = { 2.4f, 1.35f, 2.4f };
            dtPolyRef ref = 0;
            float nearest[3];
            if (dtStatusSucceed(g_navQuery->findNearestPoly(rcPos, ext, &g_queryFilter, &ref, nearest)) &&
                ref != 0 && std::fabs(nearest[1] - rcPos[1]) <= 1.35f) {
                ag->corridor.reset(ref, nearest);
                dtVcopy(ag->npos, nearest);
                if (ag->targetRef != 0) {
                    g_crowd->requestMoveTarget(agentIdx, ag->targetRef, ag->targetPos);
                }
            }
        }
    }
    (void)ueVelCmPerSec;
}

bool SetAgentTarget(int agentIdx, const Vec3& ueFeetPos, const Vec3& ueGoalPos, bool forceReplan) {
    if (!g_crowd || !g_navQuery || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return false;
    const dtCrowdAgent* ag = g_crowd->getAgent(agentIdx);
    if (!ag || !ag->active) return false;

    float rcStart[3], rcGoal[3];
    UE2RC(ueFeetPos, rcStart);
    UE2RC(ueGoalPos, rcGoal);

    const float ext[3] = { 6.5f, 14.0f, 6.5f };
    dtPolyRef targetRef = 0;
    float targetPt[3]{};

    // 1. Direct projection onto goal tile if already built
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcGoal, ext, &g_queryFilter, &targetRef, targetPt)) || targetRef == 0) {
        // 2. Streaming frontier clamping: if distant goal tile is still building, project onto the furthest
        //    loaded NavMesh tile along the start->goal corridor so the bot immediately navigates forward!
        const float vx = rcGoal[0] - rcStart[0];
        const float vy = rcGoal[1] - rcStart[1];
        const float vz = rcGoal[2] - rcStart[2];
        const float dist = std::sqrt(vx * vx + vz * vz);
        if (dist > 1.0f) {
            static constexpr float kSteps[5] = { 64.0f, 44.0f, 30.0f, 20.0f, 12.0f };
            for (float stepM : kSteps) {
                if (stepM >= dist) continue;
                const float t = stepM / dist;
                const float probe[3] = { rcStart[0] + vx * t, rcStart[1] + vy * t, rcStart[2] + vz * t };
                if (dtStatusSucceed(g_navQuery->findNearestPoly(probe, ext, &g_queryFilter, &targetRef, targetPt)) && targetRef != 0) {
                    // Also queue the next tile ahead along the march corridor!
                    const float nextProbe[3] = {
                        rcStart[0] + (vx / dist) * std::min(dist, stepM + kTileSizeM),
                        rcStart[1],
                        rcStart[2] + (vz / dist) * std::min(dist, stepM + kTileSizeM)
                    };
                    const Vec3 ueNext = RC2UE(nextProbe);
                    int ntx = 0, nty = 0;
                    WorldToTile(ueNext, ntx, nty);
                    QueueTileIfMissing(ntx, nty, ueFeetPos.Z * 0.01f, 1.5f);
                    break;
                }
            }
        }
    }

    if (targetRef == 0) return false;

    // Reissuing a request clears its pending Detour path queue handle. Let
    // the current job finish while its destination is still the same.
    if (ag->targetRef == targetRef &&
        (ag->targetState == DT_CROWDAGENT_TARGET_WAITING_FOR_QUEUE ||
         ag->targetState == DT_CROWDAGENT_TARGET_WAITING_FOR_PATH ||
         ag->targetState == DT_CROWDAGENT_TARGET_REQUESTING) &&
        dtVdist2DSqr(targetPt, ag->targetPos) < 1.5f * 1.5f) return true;

    // Avoid spamming identical move requests if target moved <0.65m on same poly
    if (ag->targetState == DT_CROWDAGENT_TARGET_VALID && ag->targetRef == targetRef) {
        if (forceReplan) {
            const bool ok = g_crowd->requestMoveTarget(agentIdx, targetRef, targetPt);
            dtCrowdAgent* editAg = g_crowd->getEditableAgent(agentIdx);
            if (editAg) editAg->targetReplan = true;
            return ok;
        }
        const float dx = targetPt[0] - ag->targetPos[0];
        const float dz = targetPt[2] - ag->targetPos[2];
        if (dx * dx + dz * dz < 0.65f * 0.65f) return true;
    }
    return g_crowd->requestMoveTarget(agentIdx, targetRef, targetPt);
}

void StopAgent(int agentIdx) {
    if (!g_crowd || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return;
    g_crowd->resetMoveTarget(agentIdx);
}

AgentSteer GetAgentSteer(int agentIdx, const Vec3& ueFeetPos) {
    AgentSteer out{};
    if (!g_crowd || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return out;
    const dtCrowdAgent* ag = g_crowd->getAgent(agentIdx);
    if (!ag || !ag->active) return out;

    out.neighbors = ag->nneis;

    if (ag->targetState == DT_CROWDAGENT_TARGET_FAILED) {
        out.partialPath   = true;
        out.atCorridorEnd = true;
        return out;
    }

    const dtPolyRef corridorEndRef = ag->corridor.getLastPoly();
    const bool corridorPartial = ag->partial ||
        (ag->targetState == DT_CROWDAGENT_TARGET_VALID &&
         ag->targetRef != 0 && corridorEndRef != 0 &&
         corridorEndRef != ag->targetRef);
    out.partialPath = corridorPartial;

    if (ag->state == DT_CROWDAGENT_STATE_OFFMESH) {
        out.valid      = true;
        out.offMeshEnd = RC2UE(ag->npos);
        out.offMeshStart = ueFeetPos;
        const dtCrowdAgentAnimation* anim = g_crowd->getAgentAnimation(agentIdx);
        if (anim && anim->active) {
            out.offMeshRef   = static_cast<uint32_t>(anim->polyRef);
            out.offMeshStart = RC2UE(anim->startPos);
            out.offMeshEnd   = RC2UE(anim->endPos);
            if (g_navMesh) {
                unsigned char area = 0;
                if (dtStatusSucceed(g_navMesh->getPolyArea(anim->polyRef, &area))) {
                    if (area == POLYAREA_CLIMB_DEEP) out.offMeshDeep = true;
                    if (area == POLYAREA_DROP_DOWN)  out.offMeshDrop = true;
                }
            }
            if (out.offMeshEnd.Z < out.offMeshStart.Z - 35.0f) {
                out.offMeshDrop = true;
            }
        }
        out.offMeshStartDistCm = std::hypot(out.offMeshStart.X - ueFeetPos.X, out.offMeshStart.Y - ueFeetPos.Y);
        // Only trigger native vault/climb once soldier is actually close to the link approach vertex (<95cm);
        // for downward drop/slope links, allow slightly earlier smooth commit (<115cm).
        const float triggerDist = out.offMeshDrop ? 115.0f : 95.0f;
        out.wantOffMesh = (out.offMeshStartDistCm < triggerDist);
        const Vec3& steerTarget = out.wantOffMesh ? out.offMeshEnd : out.offMeshStart;
        const float dx = steerTarget.X - ueFeetPos.X;
        const float dy = steerTarget.Y - ueFeetPos.Y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 1.0f) {
            out.moveDir = { dx / len, dy / len, 0.0f };
            out.speedScale = 1.0f;
        }
        return out;
    }

    // If crowd agent sits >1.25m vertically away from actual UE4 feet (e.g. bot dropped into an unmeshed pit),
    // report invalid steering so local slope/trench-climb recovery can climb out instead of pulling into walls!
    {
        float rcFeet[3];
        UE2RC(ueFeetPos, rcFeet);
        if (std::fabs(rcFeet[1] - ag->npos[1]) > 1.25f) {
            out.partialPath = true;
            return out;
        }
    }

    if (ag->targetState != DT_CROWDAGENT_TARGET_VALID &&
        ag->targetState != DT_CROWDAGENT_TARGET_REQUESTING &&
        ag->targetState != DT_CROWDAGENT_TARGET_WAITING_FOR_PATH &&
        ag->targetState != DT_CROWDAGENT_TARGET_WAITING_FOR_QUEUE) {
        return out;
    }

    float dCorner = 1e9f;
    if (ag->ncorners > 0) {
        out.hasNextCorner = true;
        out.nextCorner = RC2UE(&ag->cornerVerts[0]);
        dCorner = std::hypot(out.nextCorner.X - ueFeetPos.X, out.nextCorner.Y - ueFeetPos.Y);
        if ((ag->cornerFlags[0] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) != 0) {
            out.offMeshStart       = out.nextCorner;
            out.offMeshStartDistCm = dCorner;
            if (dCorner < 110.0f) {
                unsigned char area = 0;
                bool isDrop = false;
                if (g_navMesh && dtStatusSucceed(g_navMesh->getPolyArea(ag->cornerPolys[0], &area))) {
                    if (area == POLYAREA_CLIMB_DEEP) out.offMeshDeep = true;
                    if (area == POLYAREA_DROP_DOWN)  isDrop = true;
                }
                if (isDrop || dCorner < 85.0f) {
                    out.wantOffMesh = true;
                    out.offMeshDrop = isDrop;
                    out.offMeshRef  = static_cast<uint32_t>(ag->cornerPolys[0]);
                    if (g_navMesh) {
                        const dtOffMeshConnection* con = g_navMesh->getOffMeshConnectionByRef(ag->cornerPolys[0]);
                        if (con) {
                            const Vec3 p0 = RC2UE(&con->pos[0]);
                            const Vec3 p1 = RC2UE(&con->pos[3]);
                            const float d0 = (p0.X - ueFeetPos.X) * (p0.X - ueFeetPos.X) + (p0.Y - ueFeetPos.Y) * (p0.Y - ueFeetPos.Y);
                            const float d1 = (p1.X - ueFeetPos.X) * (p1.X - ueFeetPos.X) + (p1.Y - ueFeetPos.Y) * (p1.Y - ueFeetPos.Y);
                            out.offMeshEnd = (d1 >= d0) ? p1 : p0;
                            if (out.offMeshEnd.Z < out.offMeshStart.Z - 35.0f) {
                                out.offMeshDrop = true;
                            }
                        }
                    }
                }
            }
        }
    }

    if (corridorPartial && ag->targetState == DT_CROWDAGENT_TARGET_VALID) {
        const Vec3 ueCorridorTarget = RC2UE(ag->corridor.getTarget());
        const float dCorridorEnd = std::hypot(ueCorridorTarget.X - ueFeetPos.X,
                                              ueCorridorTarget.Y - ueFeetPos.Y);
        const bool cornerAtEnd = (ag->ncorners == 0) ||
            (ag->ncorners == 1 && dCorner < 180.0f &&
             (ag->cornerFlags[0] & DT_STRAIGHTPATH_OFFMESH_CONNECTION) == 0);
        if (cornerAtEnd || dCorridorEnd < 180.0f) {
            out.atCorridorEnd = true;
            // Urgently stream 1-ring of tiles around partial island frontier!
            int ftx = 0, fty = 0;
            WorldToTile(ueCorridorTarget, ftx, fty);
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    QueueTileIfMissing(ftx + dx, fty + dy, ueFeetPos.Z * 0.01f, 0.15f);
                }
            }
        }
    }

    // Prefer RVO-adjusted velocity (ag->vel), fallback to desired velocity (ag->dvel) on initial acceleration frame
    const float* v = (ag->vel[0] * ag->vel[0] + ag->vel[2] * ag->vel[2] > 0.04f) ? ag->vel : ag->dvel;
    const Vec3 ueVel = RC2UE(v);
    const float speedCm = std::sqrt(ueVel.X * ueVel.X + ueVel.Y * ueVel.Y);
    if (speedCm > 12.0f) {
        out.valid      = true;
        out.moveDir    = { ueVel.X / speedCm, ueVel.Y / speedCm, 0.0f };
        const float maxCm = std::max(150.0f, ag->params.maxSpeed * 100.0f);
        out.speedScale = std::max(0.25f, std::min(1.0f, speedCm / maxCm));
    } else if (out.hasNextCorner) {
        const float dx = out.nextCorner.X - ueFeetPos.X;
        const float dy = out.nextCorner.Y - ueFeetPos.Y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 35.0f) {
            out.valid      = true;
            out.moveDir    = { dx / len, dy / len, 0.0f };
            out.speedScale = 1.0f;
        }
    }
    return out;
}

bool ProjectToNavMesh(const Vec3& uePos, float horizExtentCm, float vertExtentCm, Vec3& outNavPos) {
    if (!g_navQuery) return false;
    float rc[3], nearest[3];
    UE2RC(uePos, rc);
    const float ext[3] = { horizExtentCm * 0.01f, vertExtentCm * 0.01f, horizExtentCm * 0.01f };
    dtPolyRef ref = 0;
    if (dtStatusFailed(g_navQuery->findNearestPoly(rc, ext, &g_queryFilter, &ref, nearest)) || ref == 0) {
        return false;
    }
    outNavPos = RC2UE(nearest);
    return true;
}

bool NavMeshRaycast(const Vec3& ueStart, const Vec3& ueEnd, float& outHitFraction) {
    outHitFraction = 0.0f;
    if (!g_navQuery) return false;
    float rcS[3], rcE[3], nearestS[3];
    UE2RC(ueStart, rcS);
    UE2RC(ueEnd, rcE);
    const float ext[3] = { 2.5f, 5.0f, 2.5f };
    dtPolyRef startRef = 0;
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcS, ext, &g_queryFilter, &startRef, nearestS)) || startRef == 0) {
        return false;
    }
    float t = 0.0f;
    float hitNorm[3]{};
    dtPolyRef polys[32]{};
    int npolys = 0;
    if (dtStatusFailed(g_navQuery->raycast(startRef, nearestS, rcE, &g_queryFilter, &t, hitNorm, polys, &npolys, 32))) {
        return false;
    }
    outHitFraction = (t > 1.0f) ? 1.0f : t;
    return true;
}

bool HasConnectedPath(const Vec3& ueStart, const Vec3& ueGoal, bool allowVaultLinks) {
    if (!g_navQuery) return false;
    if (!std::isfinite(ueStart.X) || !std::isfinite(ueStart.Y) || !std::isfinite(ueStart.Z) ||
        !std::isfinite(ueGoal.X)  || !std::isfinite(ueGoal.Y)  || !std::isfinite(ueGoal.Z)) {
        return false;
    }

    const dtQueryFilter& filter = allowVaultLinks ? g_queryFilter : g_walkOnlyFilter;

    float rcStart[3], rcGoal[3];
    UE2RC(ueStart, rcStart);
    UE2RC(ueGoal, rcGoal);

    const float ext[3] = { 8.0f, 16.0f, 8.0f };
    dtPolyRef startRef = 0, goalRef = 0;
    float nearestStart[3]{}, nearestGoal[3]{};
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcStart, ext, &filter, &startRef, nearestStart)) || startRef == 0) {
        return false;
    }
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcGoal, ext, &filter, &goalRef, nearestGoal)) || goalRef == 0) {
        return false;
    }
    if (startRef == goalRef) return true;

    constexpr int kMaxPathPolys = 512;
    dtPolyRef pathPolys[kMaxPathPolys]{};
    int pathCount = 0;
    const dtStatus status = g_navQuery->findPath(
        startRef, goalRef, nearestStart, nearestGoal,
        &filter, pathPolys, &pathCount, kMaxPathPolys);
    if (dtStatusFailed(status) || pathCount <= 0) {
        return false;
    }
    if (dtStatusDetail(status, DT_PARTIAL_RESULT)) {
        return false;
    }
    return pathPolys[pathCount - 1] == goalRef;
}

int FindPathWaypoints(const Vec3& ueStart, const Vec3& ueGoal,
                      Vec3* outWaypoints, int maxWaypoints,
                      bool allowVaultLinks) {
    if (!g_navQuery || !outWaypoints || maxWaypoints <= 0) return 0;
    if (!std::isfinite(ueStart.X) || !std::isfinite(ueStart.Y) || !std::isfinite(ueStart.Z) ||
        !std::isfinite(ueGoal.X)  || !std::isfinite(ueGoal.Y)  || !std::isfinite(ueGoal.Z)) {
        return 0;
    }

    dtQueryFilter filter;
    if (allowVaultLinks) {
        filter.setIncludeFlags(POLYFLAGS_ALL);
        filter.setExcludeFlags(0);
        filter.setAreaCost(POLYAREA_GROUND,          1.0f);
        filter.setAreaCost(POLYAREA_NARROW,          1.05f);
        filter.setAreaCost(POLYAREA_VEHICLE_BLOCKED, 1.05f);
        filter.setAreaCost(POLYAREA_DROP_DOWN,       1.45f);
        filter.setAreaCost(POLYAREA_VAULT,           3.20f);
        filter.setAreaCost(POLYAREA_CLIMB_DEEP,      4.60f);
        filter.setAreaCost(POLYAREA_DANGER,          14.0f);
    } else {
        filter.setIncludeFlags(POLYFLAGS_WALK);
        filter.setExcludeFlags(POLYFLAGS_VAULT | POLYFLAGS_CLIMB_DEEP | POLYFLAGS_DROP_DOWN);
        filter.setAreaCost(POLYAREA_GROUND,          1.0f);
        filter.setAreaCost(POLYAREA_NARROW,          1.05f);
        filter.setAreaCost(POLYAREA_VEHICLE_BLOCKED, 1.05f);
        filter.setAreaCost(POLYAREA_DANGER,          14.0f);
    }

    float rcStart[3], rcGoal[3];
    UE2RC(ueStart, rcStart);
    UE2RC(ueGoal, rcGoal);

    const float ext[3] = { 24.0f, 15.0f, 24.0f };
    dtPolyRef startRef = 0, goalRef = 0;
    float nearestStart[3]{}, nearestGoal[3]{};
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcStart, ext, &filter, &startRef, nearestStart)) || startRef == 0) {
        return 0;
    }
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcGoal, ext, &filter, &goalRef, nearestGoal)) || goalRef == 0) {
        return 0;
    }

    constexpr int kMaxPathPolys = 256;
    dtPolyRef pathPolys[kMaxPathPolys]{};
    int pathCount = 0;
    if (dtStatusFailed(g_navQuery->findPath(startRef, goalRef, nearestStart, nearestGoal,
                                            &filter, pathPolys, &pathCount, kMaxPathPolys)) ||
        pathCount <= 0) {
        return 0;
    }

    float endPos[3]{ nearestGoal[0], nearestGoal[1], nearestGoal[2] };
    if (pathPolys[pathCount - 1] != goalRef) {
        bool overPoly = false;
        g_navQuery->closestPointOnPoly(pathPolys[pathCount - 1], nearestGoal, endPos, &overPoly);
    }

    constexpr int kMaxStraightCap = 128;
    const int straightCap = std::min(maxWaypoints, kMaxStraightCap);
    float straightPts[kMaxStraightCap * 3]{};
    int straightCount = 0;
    if (dtStatusFailed(g_navQuery->findStraightPath(nearestStart, endPos,
                                                    pathPolys, pathCount,
                                                    straightPts, nullptr, nullptr,
                                                    &straightCount, straightCap, 0)) ||
        straightCount <= 0) {
        return 0;
    }

    const int outCount = std::min(straightCount, maxWaypoints);
    for (int i = 0; i < outCount; ++i) {
        outWaypoints[i] = RC2UE(&straightPts[i * 3]);
    }
    return outCount;
}

int FindTankPathWaypoints(const Vec3& ueStart, const Vec3& ueGoal,
                          Vec3* outWaypoints, int maxWaypoints) {
    if (!g_navQuery || !outWaypoints || maxWaypoints <= 0) return 0;
    if (!std::isfinite(ueStart.X) || !std::isfinite(ueStart.Y) || !std::isfinite(ueStart.Z) ||
        !std::isfinite(ueGoal.X)  || !std::isfinite(ueGoal.Y)  || !std::isfinite(ueGoal.Z)) {
        return 0;
    }

    // Wide-body tank filter: HARD-EXCLUDE POLYFLAGS_VEHICLE_BLOCKED (Normandy hedgerows/bocage
    // detected on ECC_Vehicle + >32.8 deg steep earthen berms) so tanks ALWAYS detour via real road gaps
    // instead of cutting across 1.28m hedgerows, while infantry remain 100% unaffected!
    dtQueryFilter tankFilter;
    tankFilter.setIncludeFlags(POLYFLAGS_WALK);
    tankFilter.setExcludeFlags(POLYFLAGS_VAULT | POLYFLAGS_CLIMB_DEEP | POLYFLAGS_DROP_DOWN | POLYFLAGS_VEHICLE_BLOCKED);
    tankFilter.setAreaCost(POLYAREA_GROUND,          1.0f);
    tankFilter.setAreaCost(POLYAREA_NARROW,          32.0f);
    tankFilter.setAreaCost(POLYAREA_DANGER,          24.0f);

    // Last-resort fallback filter ONLY if start/goal sits completely enclosed inside vehicle-blocked terrain
    dtQueryFilter fallbackFilter;
    fallbackFilter.setIncludeFlags(POLYFLAGS_WALK);
    fallbackFilter.setExcludeFlags(POLYFLAGS_VAULT | POLYFLAGS_CLIMB_DEEP | POLYFLAGS_DROP_DOWN);
    fallbackFilter.setAreaCost(POLYAREA_GROUND,          1.0f);
    fallbackFilter.setAreaCost(POLYAREA_NARROW,          32.0f);
    fallbackFilter.setAreaCost(POLYAREA_DANGER,          24.0f);
    fallbackFilter.setAreaCost(POLYAREA_VEHICLE_BLOCKED, 800.0f);

    float rcStart[3], rcGoal[3];
    UE2RC(ueStart, rcStart);
    UE2RC(ueGoal, rcGoal);

    // Prefetch 3 tiles along the tank corridor ahead so streaming tiles build BEFORE tank arrives!
    {
        const float vx = rcGoal[0] - rcStart[0];
        const float vz = rcGoal[2] - rcStart[2];
        const float distM = std::hypot(vx, vz);
        if (distM > 20.0f) {
            const float invD = 1.0f / distM;
            for (float aheadM : { 32.0f, 64.0f, 96.0f }) {
                if (aheadM >= distM) break;
                const float probe[3] = {
                    rcStart[0] + vx * invD * aheadM,
                    rcStart[1],
                    rcStart[2] + vz * invD * aheadM
                };
                int ptx = 0, pty = 0;
                WorldToTile(RC2UE(probe), ptx, pty);
                QueueTileIfMissing(ptx, pty, ueStart.Z * 0.01f, 0.8f);
            }
        }
    }

    auto solveWithFilter = [&](const dtQueryFilter& flt) -> int {
        const float ext[3] = { 24.0f, 16.0f, 24.0f };
        dtPolyRef startRef = 0, goalRef = 0;
        float nearestStart[3]{}, nearestGoal[3]{};
        if (dtStatusFailed(g_navQuery->findNearestPoly(rcStart, ext, &flt, &startRef, nearestStart)) || startRef == 0) {
            return 0;
        }

        // Streaming frontier clamping: when long-range goal tile (>100-500m) is not built yet, clamp target
        // onto the furthest built NavMesh tile along start -> goal instead of returning 0 waypoints!
        if (dtStatusFailed(g_navQuery->findNearestPoly(rcGoal, ext, &flt, &goalRef, nearestGoal)) || goalRef == 0) {
            const float vx = rcGoal[0] - rcStart[0];
            const float vy = rcGoal[1] - rcStart[1];
            const float vz = rcGoal[2] - rcStart[2];
            const float distM = std::hypot(vx, vz);
            if (distM > 8.0f) {
                static constexpr float kSteps[7] = { 160.0f, 120.0f, 88.0f, 64.0f, 44.0f, 28.0f, 16.0f };
                for (float stepM : kSteps) {
                    if (stepM >= distM) continue;
                    const float t = stepM / distM;
                    const float probe[3] = { rcStart[0] + vx * t, rcStart[1] + vy * t, rcStart[2] + vz * t };
                    if (dtStatusSucceed(g_navQuery->findNearestPoly(probe, ext, &flt, &goalRef, nearestGoal)) && goalRef != 0) {
                        const float nextM = std::min(distM, stepM + kTileSizeM);
                        const float nextT = nextM / distM;
                        const float nextProbe[3] = { rcStart[0] + vx * nextT, rcStart[1] + vy * nextT, rcStart[2] + vz * nextT };
                        int ntx = 0, nty = 0;
                        WorldToTile(RC2UE(nextProbe), ntx, nty);
                        QueueTileIfMissing(ntx, nty, ueStart.Z * 0.01f, 0.5f);
                        break;
                    }
                }
            }
        }
        if (goalRef == 0) return 0;

        constexpr int kMaxPathPolys = 512;
        dtPolyRef pathPolys[kMaxPathPolys]{};
        int pathCount = 0;
        if (dtStatusFailed(g_navQuery->findPath(startRef, goalRef, nearestStart, nearestGoal,
                                                &flt, pathPolys, &pathCount, kMaxPathPolys)) ||
            pathCount <= 0) {
            return 0;
        }

        float endPos[3]{ nearestGoal[0], nearestGoal[1], nearestGoal[2] };
        if (pathPolys[pathCount - 1] != goalRef) {
            bool overPoly = false;
            g_navQuery->closestPointOnPoly(pathPolys[pathCount - 1], nearestGoal, endPos, &overPoly);
        }

        constexpr int kMaxStraightCap = 128;
        const int straightCap = std::min(maxWaypoints, kMaxStraightCap);
        float straightPts[kMaxStraightCap * 3]{};
        int straightCount = 0;
        if (dtStatusFailed(g_navQuery->findStraightPath(nearestStart, endPos,
                                                        pathPolys, pathCount,
                                                        straightPts, nullptr, nullptr,
                                                        &straightCount, straightCap, 0)) ||
            straightCount <= 0) {
            return 0;
        }

        const int outCount = std::min(straightCount, maxWaypoints);
        for (int i = 0; i < outCount; ++i) {
            outWaypoints[i] = RC2UE(&straightPts[i * 3]);
        }
        return outCount;
    };

    const int strictPts = solveWithFilter(tankFilter);
    if (strictPts >= 2) return strictPts;
    return solveWithFilter(fallbackFilter);
}

int SampleTacticalPoints(const Vec3& ueCenter, float minRadiusCm, float maxRadiusCm,
                         uint32_t& rngState, Vec3* outPoints, int maxPoints) {
    if (!g_navQuery || !outPoints || maxPoints <= 0) return 0;
    g_stats.eqsQueries++;

    float rcC[3], nearestC[3];
    UE2RC(ueCenter, rcC);
    const float ext[3] = { 4.5f, 8.0f, 4.5f };
    dtPolyRef centerRef = 0;
    if (dtStatusFailed(g_navQuery->findNearestPoly(rcC, ext, &g_queryFilter, &centerRef, nearestC)) || centerRef == 0) {
        return 0;
    }

    const float minRM = minRadiusCm * 0.01f;
    const float maxRM = maxRadiusCm * 0.01f;
    int count = 0;

    // Sample deterministic angular ring points & snap via Detour findNearestPoly + connectivity check
    for (int i = 0; i < maxPoints * 2 && count < maxPoints; ++i) {
        const float ang = (static_cast<float>(i) / static_cast<float>(maxPoints)) * 6.2831853f + NextRand01(rngState) * 0.65f;
        const float r   = minRM + NextRand01(rngState) * std::max(0.5f, maxRM - minRM);
        const float probe[3] = {
            nearestC[0] + std::cos(ang) * r,
            nearestC[1],
            nearestC[2] + std::sin(ang) * r
        };
        const float pExt[3] = { 1.8f, 4.5f, 1.8f };
        dtPolyRef pRef = 0;
        float snapped[3]{};
        if (dtStatusSucceed(g_navQuery->findNearestPoly(probe, pExt, &g_queryFilter, &pRef, snapped)) && pRef != 0) {
            const float dx = snapped[0] - nearestC[0];
            const float dz = snapped[2] - nearestC[2];
            const float d  = std::sqrt(dx * dx + dz * dz);
            if (d >= minRM * 0.65f && d <= maxRM * 1.25f) {
                // A nearest polygon can lie on an isolated roof or across
                // a fence. Reject partial paths for local tactical steps.
                if (centerRef != pRef) {
                    dtPolyRef path[48]{};
                    int pathCount = 0;
                    const auto status = g_navQuery->findPath(centerRef, pRef, nearestC, snapped,
                                                             &g_queryFilter, path, &pathCount, 48);
                    if (dtStatusFailed(status) || pathCount == 0 || path[pathCount-1] != pRef) continue;
                }
                outPoints[count++] = RC2UE(snapped);
            }
        }
    }
    return count;
}

void InvalidateTileAt(const Vec3& uePos) {
    int tx = 0, ty = 0;
    WorldToTile(uePos, tx, ty);
    const int64_t key = PackTile(tx, ty);
    auto it = g_tileMap.find(key);
    if (it != g_tileMap.end() && it->second.state == TileState::Built) {
        it->second.state    = TileState::Queued;
        it->second.refElevM = uePos.Z * 0.01f;
        it->second.priority = 0.25f;
    }
}

void ReportObstacle(const Vec3& ueFeetPos, const Vec3& ueObstaclePos, int agentIdx, float hitNormalZ) {
    if (!g_navMesh || !g_navQuery) return;

    auto reseatAgent = [&]() {
        if (!g_crowd || agentIdx < 0 || agentIdx >= g_crowd->getAgentCount()) return;
        dtCrowdAgent* ag = g_crowd->getEditableAgent(agentIdx);
        if (!ag || !ag->active) return;
        dtCrowdAgentAnimation* anim = g_crowd->getEditableAgentAnimation(agentIdx);
        if (anim) anim->active = false;
        ag->state = DT_CROWDAGENT_STATE_WALKING;
        float rcFeet[3], nearestFeet[3];
        UE2RC(ueFeetPos, rcFeet);
        const float fExt[3] = { 3.2f, 6.0f, 3.2f };
        dtPolyRef groundRef = 0;
        if (dtStatusSucceed(g_navQuery->findNearestPoly(rcFeet, fExt, &g_walkOnlyFilter, &groundRef, nearestFeet)) && groundRef != 0) {
            const dtPolyRef savedTargetRef = ag->targetRef;
            float savedTargetPos[3]{ ag->targetPos[0], ag->targetPos[1], ag->targetPos[2] };
            ag->corridor.reset(groundRef, nearestFeet);
            dtVcopy(ag->npos, nearestFeet);
            if (savedTargetRef != 0) {
                g_crowd->requestMoveTarget(agentIdx, savedTargetRef, savedTargetPos);
            }
        }
    };

    // NEVER carve, mark danger, or disable links on a walkable slope (hitNormalZ >= 0.58)!
    if (hitNormalZ >= kWallNormalMaxZ) {
        reseatAgent();
        return;
    }

    // 1. Disable any tightly-matching unvaultable Off-Mesh Link in O(1) so bots never loop on a broken vault!
    const Vec3 mid{ (ueFeetPos.X + ueObstaclePos.X) * 0.5f,
                    (ueFeetPos.Y + ueObstaclePos.Y) * 0.5f,
                    (ueFeetPos.Z + ueObstaclePos.Z) * 0.5f };

    float rcMid[3];
    UE2RC(mid, rcMid);
    int tx0 = 0, ty0 = 0;
    WorldToTile(mid, tx0, ty0);
    const dtNavMesh* constNav = g_navMesh;
    bool disabledAnyLink = false;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const dtMeshTile* tile = constNav->getTileAt(tx0 + dx, ty0 + dy, 0);
            if (!tile || !tile->header) continue;
            const dtPolyRef base = constNav->getPolyRefBase(tile);
            for (int i = 0; i < tile->header->offMeshConCount; ++i) {
                const dtOffMeshConnection* con = &tile->offMeshCons[i];
                const float midCon[3] = {
                    (con->pos[0] + con->pos[3]) * 0.5f,
                    (con->pos[1] + con->pos[4]) * 0.5f,
                    (con->pos[2] + con->pos[5]) * 0.5f
                };
                const float d0 = dtVdist2DSqr(&con->pos[0], rcMid);
                const float d1 = dtVdist2DSqr(&con->pos[3], rcMid);
                const float dm = dtVdist2DSqr(midCon, rcMid);
                if (d0 < 1.8f * 1.8f || d1 < 1.8f * 1.8f || dm < 1.8f * 1.8f) {
                    const dtPolyRef offRef = base | static_cast<dtPolyRef>(con->poly);
                    uint16_t flags = 0;
                    if (dtStatusSucceed(g_navMesh->getPolyFlags(offRef, &flags)) && flags != 0) {
                        g_navMesh->setPolyFlags(offRef, 0);
                        g_stats.offMeshDisabled++;
                        disabledAnyLink = true;
                    }
                }
            }
        }
    }
    if (disabledAnyLink && !IsVaultSpotBlacklisted(mid)) {
        g_blacklistedVaults[g_blacklistedVaultHead] = { mid, true };
        g_blacklistedVaultHead = (g_blacklistedVaultHead + 1) % static_cast<int>(g_blacklistedVaults.size());
    }

    const int64_t nowQpc = QpcNow();

    // 2. Single report marks temporary POLYAREA_DANGER only (auto-expires after 25s if not confirmed).
    float rcObs[3], snappedObs[3];
    UE2RC(ueObstaclePos, rcObs);
    const float oExt[3] = { 0.75f, 2.5f, 0.75f };
    dtPolyRef obsRef = 0;
    if (dtStatusSucceed(g_navQuery->findNearestPoly(rcObs, oExt, &g_walkOnlyFilter, &obsRef, snappedObs)) && obsRef != 0) {
        unsigned char curArea = 0;
        if (dtStatusSucceed(g_navMesh->getPolyArea(obsRef, &curArea)) &&
            (curArea == POLYAREA_GROUND || curArea == POLYAREA_DANGER)) {
            g_navMesh->setPolyArea(obsRef, POLYAREA_DANGER);
            const int64_t expireAt = nowQpc + MsToQpcTicks(25000.0);
            bool tracked = false;
            for (auto& td : g_tempDangerPolys) {
                if (td.valid && td.ref == obsRef) {
                    td.expireQpc = expireAt;
                    tracked = true;
                    break;
                }
            }
            if (!tracked) {
                g_tempDangerPolys[g_tempDangerHead] = { obsRef, expireAt, true };
                g_tempDangerHead = (g_tempDangerHead + 1) % static_cast<int>(g_tempDangerPolys.size());
            }
        }
    }

    // 3. Consensus gate before permanent 1x1 voxel carve + tile rebuild:
    //    require >= 2 distinct stall reports within 1.2m (different bots OR >= 1.5s apart).
    bool alreadyLearned = false;
    for (const auto& ex : g_learnedObstacles) {
        if (!ex.valid) continue;
        const float dx = ex.uePos.X - ueObstaclePos.X;
        const float dy = ex.uePos.Y - ueObstaclePos.Y;
        if (dx * dx + dy * dy < 110.0f * 110.0f && std::fabs(ex.uePos.Z - ueObstaclePos.Z) < 180.0f) {
            alreadyLearned = true;
            break;
        }
    }

    if (!alreadyLearned) {
        PendingObstacle* match = nullptr;
        for (auto& p : g_pendingObstacles) {
            if (!p.valid) continue;
            if (QpcElapsedMs(p.lastReportQpc) > 60000.0) {
                p.valid = false;
                continue;
            }
            const float dx = p.uePos.X - ueObstaclePos.X;
            const float dy = p.uePos.Y - ueObstaclePos.Y;
            if (dx * dx + dy * dy <= 120.0f * 120.0f && std::fabs(p.uePos.Z - ueObstaclePos.Z) < 180.0f) {
                match = &p;
                break;
            }
        }

        if (!match) {
            g_pendingObstacles[g_pendingObsHead] = { ueObstaclePos, agentIdx, nowQpc, true };
            g_pendingObsHead = (g_pendingObsHead + 1) % static_cast<int>(g_pendingObstacles.size());
        } else {
            const bool diffBot   = (agentIdx >= 0 && match->firstAgentIdx >= 0 && agentIdx != match->firstAgentIdx);
            const bool apartTime = (QpcElapsedMs(match->lastReportQpc) >= 1500.0);
            if (diffBot || apartTime) {
                // Consensus reached (>= 2 distinct reports): promote to tight 1x1 permanent obstacle + rebuild tile!
                const Vec3 confirmedPos{
                    0.5f * (match->uePos.X + ueObstaclePos.X),
                    0.5f * (match->uePos.Y + ueObstaclePos.Y),
                    0.5f * (match->uePos.Z + ueObstaclePos.Z)
                };
                match->valid = false;
                g_learnedObstacles[g_learnedObsHead] = { confirmedPos, true };
                g_learnedObsHead = (g_learnedObsHead + 1) % static_cast<int>(g_learnedObstacles.size());
                g_stats.learnedObs++;
                InvalidateTileAt(confirmedPos);
            }
        }
    }

    // 4. Re-seat the stalled agent's corridor onto solid walkable ground and trigger replan.
    reseatAgent();
}

const NavStats& GetStats() { return g_stats; }

} // namespace HLLNav
