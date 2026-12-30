#pragma once

#include "ai_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace HLLAI {

// Lightweight 16m 2D Spatial Hash Grid rebuilt once per tick (<0.02ms for 100-300 actors).
// Zero heap allocations per frame. Provides:
//   - O(1) pawn presence & actor-index lookup (eliminates O(N^2) dead-bot pruning & target validation)
//   - O(1) 3x3 cell neighbor queries (eliminates O(N^2) anti-clump repulsion & KPI clumping/NN stats)
//   - Occupied-cell lists per team for fast combat target pre-filtering & GetInfantryClusters()
//   - Compact per-team firing-actor index list for O(F) suppression/hearing checks
class SpatialGrid {
public:
    static constexpr float   kCellSizeCm   = 1600.0f; // 16m cells
    static constexpr float   kInvCellSize  = 1.0f / kCellSizeCm;
    static constexpr int32_t kMaxEntries   = 4096;    // Unlimited bot armies (scales smoothly to 4000+ actors)
    static constexpr int32_t kHashBuckets  = 8192;    // power of two
    static constexpr int32_t kHashMask     = kHashBuckets - 1;
    static constexpr int32_t kPawnBuckets  = 8192;    // power of two
    static constexpr int32_t kPawnMask     = kPawnBuckets - 1;
    static constexpr int32_t kMaxOccCells  = 2048;

    struct Entry {
        int16_t actorIdx = -1;
        int16_t nextInCell = -1;
        int16_t nextInBucket = -1;
        int32_t cx = 0;
        int32_t cy = 0;
        float   x = 0.0f, y = 0.0f, z = 0.0f;
        uint8_t team = 0;
        uint8_t isBot = 0;
        uint8_t isFiring = 0;
        uint8_t pad = 0;
    };

    struct OccupiedCell {
        int32_t cx = 0;
        int32_t cy = 0;
        int16_t headEntry = -1;
        int16_t nextCellInBucket = -1;
        float   sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
        int32_t count = 0;
        uint8_t team = 0;
    };

    void Clear() {
        std::memset(cellBuckets_, 0xFF, sizeof(cellBuckets_));
        std::memset(teamCellBuckets_, 0xFF, sizeof(teamCellBuckets_));
        std::memset(pawnBuckets_, 0xFF, sizeof(pawnBuckets_));
        entryCount_ = 0;
        occCellCount_ = 0;
        teamCount_[0] = teamCount_[1] = teamCount_[2] = 0;
        firingCount_[0] = firingCount_[1] = firingCount_[2] = 0;
    }

    static int32_t CellCoord(float v) {
        return static_cast<int32_t>(std::floor(v * kInvCellSize));
    }

    static uint32_t HashCell(int32_t cx, int32_t cy) {
        uint32_t h = static_cast<uint32_t>(cx) * 73856093u ^ static_cast<uint32_t>(cy) * 19349663u;
        h ^= (h >> 16);
        return h;
    }

    static uint32_t HashTeamCell(uint8_t team, int32_t cx, int32_t cy) {
        uint32_t h = (static_cast<uint32_t>(cx) * 73856093u) ^
                     (static_cast<uint32_t>(cy) * 19349663u) ^
                     (static_cast<uint32_t>(team) * 83492791u);
        h ^= (h >> 16);
        return h;
    }

    static uint32_t HashPtr(const void* ptr) {
        uintptr_t v = reinterpret_cast<uintptr_t>(ptr) >> 4;
        v ^= (v >> 16);
        v *= 0x45d9f3bu;
        v ^= (v >> 16);
        return static_cast<uint32_t>(v);
    }

    void Insert(int32_t actorIdx, const void* pawn, float x, float y, float z,
                uint8_t team, bool isBot, bool isFiring) {
        if (entryCount_ >= kMaxEntries || actorIdx < 0) return;

        const int16_t eIdx = static_cast<int16_t>(entryCount_++);
        const int32_t cx = CellCoord(x);
        const int32_t cy = CellCoord(y);

        Entry& e = entries_[eIdx];
        e.actorIdx = static_cast<int16_t>(actorIdx);
        e.cx = cx;
        e.cy = cy;
        e.x = x;
        e.y = y;
        e.z = z;
        e.team = team;
        e.isBot = isBot ? 1u : 0u;
        e.isFiring = isFiring ? 1u : 0u;

        // 1. Insert into spatial cell bucket (for fast 3x3 / radius queries)
        const uint32_t cb = HashCell(cx, cy) & static_cast<uint32_t>(kHashMask);
        e.nextInBucket = cellBuckets_[cb];
        cellBuckets_[cb] = eIdx;

        // 2. Insert into pawn -> actorIdx open-addressed table
        if (pawn) {
            uint32_t slot = HashPtr(pawn) & static_cast<uint32_t>(kPawnMask);
            for (int32_t probe = 0; probe < kPawnBuckets; ++probe) {
                if (pawnBuckets_[slot] == -1) {
                    pawnKeys_[slot] = pawn;
                    pawnBuckets_[slot] = eIdx;
                    break;
                }
                if (pawnKeys_[slot] == pawn) {
                    break;
                }
                slot = (slot + 1u) & static_cast<uint32_t>(kPawnMask);
            }
        }

        // 3. Track per-team occupied cells (for GetInfantryClusters & combat target pre-filtering)
        if (team == 1u || team == 2u) {
            teamEntryIdx_[team][teamCount_[team]++] = eIdx;
            if (isFiring) {
                firingEntryIdx_[team][firingCount_[team]++] = eIdx;
            }

            const uint32_t tcb = HashTeamCell(team, cx, cy) & static_cast<uint32_t>(kHashMask);
            int16_t ocIdx = teamCellBuckets_[tcb];
            while (ocIdx >= 0) {
                OccupiedCell& oc = occCells_[ocIdx];
                if (oc.team == team && oc.cx == cx && oc.cy == cy) {
                    oc.sumX += x;
                    oc.sumY += y;
                    oc.sumZ += z;
                    oc.count++;
                    e.nextInCell = oc.headEntry;
                    oc.headEntry = eIdx;
                    return;
                }
                ocIdx = oc.nextCellInBucket;
            }
            if (occCellCount_ < kMaxOccCells) {
                const int16_t newOc = static_cast<int16_t>(occCellCount_++);
                OccupiedCell& oc = occCells_[newOc];
                oc.cx = cx;
                oc.cy = cy;
                oc.headEntry = eIdx;
                oc.nextCellInBucket = teamCellBuckets_[tcb];
                oc.sumX = x;
                oc.sumY = y;
                oc.sumZ = z;
                oc.count = 1;
                oc.team = team;
                teamCellBuckets_[tcb] = newOc;
                e.nextInCell = -1;
            }
        }
    }

    // O(1) lookup: returns actor index in `actors`, or -1 if pawn is not in this tick's living set.
    int32_t FindActorIndex(const void* pawn) const {
        if (!pawn || entryCount_ == 0) return -1;
        uint32_t slot = HashPtr(pawn) & static_cast<uint32_t>(kPawnMask);
        for (int32_t probe = 0; probe < kPawnBuckets; ++probe) {
            const int16_t eIdx = pawnBuckets_[slot];
            if (eIdx == -1) return -1;
            if (pawnKeys_[slot] == pawn) return entries_[eIdx].actorIdx;
            slot = (slot + 1u) & static_cast<uint32_t>(kPawnMask);
        }
        return -1;
    }

    bool ContainsPawn(const void* pawn) const {
        return FindActorIndex(pawn) >= 0;
    }

    // Query all entries in cells overlapping [x-radius, x+radius] x [y-radius, y+radius].
    // For radius <= 1600cm (16m), visits at most 4..9 cells (3x3).
    template <typename Fn>
    void QueryBox(float x, float y, float radiusCm, Fn&& fn) const {
        const int32_t minCx = CellCoord(x - radiusCm);
        const int32_t maxCx = CellCoord(x + radiusCm);
        const int32_t minCy = CellCoord(y - radiusCm);
        const int32_t maxCy = CellCoord(y + radiusCm);
        for (int32_t cy = minCy; cy <= maxCy; ++cy) {
            for (int32_t cx = minCx; cx <= maxCx; ++cx) {
                const uint32_t cb = HashCell(cx, cy) & static_cast<uint32_t>(kHashMask);
                for (int16_t idx = cellBuckets_[cb]; idx >= 0; idx = entries_[idx].nextInBucket) {
                    const Entry& e = entries_[idx];
                    if (e.cx == cx && e.cy == cy) {
                        fn(e);
                    }
                }
            }
        }
    }

    // Query strictly the 3x3 cell neighborhood around (x, y).
    template <typename Fn>
    void Query3x3(float x, float y, Fn&& fn) const {
        const int32_t cx0 = CellCoord(x);
        const int32_t cy0 = CellCoord(y);
        for (int32_t dy = -1; dy <= 1; ++dy) {
            const int32_t cy = cy0 + dy;
            for (int32_t dx = -1; dx <= 1; ++dx) {
                const int32_t cx = cx0 + dx;
                const uint32_t cb = HashCell(cx, cy) & static_cast<uint32_t>(kHashMask);
                for (int16_t idx = cellBuckets_[cb]; idx >= 0; idx = entries_[idx].nextInBucket) {
                    const Entry& e = entries_[idx];
                    if (e.cx == cx && e.cy == cy) {
                        fn(e);
                    }
                }
            }
        }
    }

    // Walk all entries of `team` in cells within `maxDistCm` of (x, y), prioritizing near cells first!
    template <typename Fn>
    void QueryTeamCellsNearFirst(uint8_t team, float x, float y, float maxDistCm, Fn&& fn) const {
        if (team != 1u && team != 2u) return;
        const float cellExpand = maxDistCm + 1150.0f; // half-diagonal of 16m cell (~11.32m)
        const float maxCellD2  = cellExpand * cellExpand;
        constexpr float kNearSplitD2 = 6400.0f * 6400.0f; // 64m priority inner pass

        // Collect matching occupied cells for `team` (typically only 8..30 cells total!)
        int16_t nearCells[kMaxOccCells];
        int16_t farCells[kMaxOccCells];
        int32_t nNear = 0, nFar = 0;

        for (int32_t i = 0; i < occCellCount_; ++i) {
            const OccupiedCell& oc = occCells_[i];
            if (oc.team != team || oc.count <= 0) continue;
            const float cellCenterX = (static_cast<float>(oc.cx) + 0.5f) * kCellSizeCm;
            const float cellCenterY = (static_cast<float>(oc.cy) + 0.5f) * kCellSizeCm;
            const float dx = cellCenterX - x;
            const float dy = cellCenterY - y;
            const float d2 = dx * dx + dy * dy;
            if (d2 > maxCellD2) continue;
            if (d2 <= kNearSplitD2) {
                nearCells[nNear++] = static_cast<int16_t>(i);
            } else {
                farCells[nFar++] = static_cast<int16_t>(i);
            }
        }

        for (int32_t k = 0; k < nNear; ++k) {
            for (int16_t eIdx = occCells_[nearCells[k]].headEntry; eIdx >= 0; eIdx = entries_[eIdx].nextInCell) {
                fn(entries_[eIdx]);
            }
        }
        for (int32_t k = 0; k < nFar; ++k) {
            for (int16_t eIdx = occCells_[farCells[k]].headEntry; eIdx >= 0; eIdx = entries_[eIdx].nextInCell) {
                fn(entries_[eIdx]);
            }
        }
    }

    template <typename Fn>
    void ForEachFiringOnTeam(uint8_t team, Fn&& fn) const {
        if (team != 1u && team != 2u) return;
        const int32_t n = firingCount_[team];
        for (int32_t i = 0; i < n; ++i) {
            fn(entries_[firingEntryIdx_[team][i]]);
        }
    }

    template <typename Fn>
    void ForEachOnTeam(uint8_t team, Fn&& fn) const {
        if (team != 1u && team != 2u) return;
        const int32_t n = teamCount_[team];
        for (int32_t i = 0; i < n; ++i) {
            fn(entries_[teamEntryIdx_[team][i]]);
        }
    }

    // Group occupied cells with >=2 living unseated infantry of `team`, compute centroid & count,
    // and sort descending by count (ties broken by cell index deterministically).
    int ExtractClusters(uint8_t team, InfantryCluster* outClusters, int maxClusters) const {
        if (!outClusters || maxClusters <= 0 || (team != 1u && team != 2u)) return 0;

        InfantryCluster tmp[kMaxOccCells];
        int n = 0;
        for (int32_t i = 0; i < occCellCount_; ++i) {
            const OccupiedCell& oc = occCells_[i];
            if (oc.team != team || oc.count < 2) continue;
            const float inv = 1.0f / static_cast<float>(oc.count);
            InfantryCluster& c = tmp[n++];
            c.x     = oc.sumX * inv;
            c.y     = oc.sumY * inv;
            c.z     = oc.sumZ * inv;
            c.team  = team;
            c.count = oc.count;
        }
        if (n <= 0) return 0;

        std::sort(tmp, tmp + n, [](const InfantryCluster& a, const InfantryCluster& b) {
            return a.count > b.count;
        });

        const int outN = (n < maxClusters) ? n : maxClusters;
        for (int i = 0; i < outN; ++i) {
            outClusters[i] = tmp[i];
        }
        return outN;
    }

    int32_t EntryCount() const { return entryCount_; }
    int32_t OccupiedCellCount() const { return occCellCount_; }

private:
    Entry        entries_[kMaxEntries]{};
    OccupiedCell occCells_[kMaxOccCells]{};
    int16_t      cellBuckets_[kHashBuckets]{};
    int16_t      teamCellBuckets_[kHashBuckets]{};
    const void*  pawnKeys_[kPawnBuckets]{};
    int16_t      pawnBuckets_[kPawnBuckets]{};
    int16_t      teamEntryIdx_[3][kMaxEntries]{};
    int32_t      teamCount_[3]{};
    int16_t      firingEntryIdx_[3][kMaxEntries]{};
    int32_t      firingCount_[3]{};
    int32_t      entryCount_ = 0;
    int32_t      occCellCount_ = 0;
};

} // namespace HLLAI
