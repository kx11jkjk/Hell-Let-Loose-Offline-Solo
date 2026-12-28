#pragma once

#include <cstdint>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace HLLPerf {

enum class Section : int {
    FrameTotal = 0, InfGrid, InfBrain, InfCrowd, InfLoco, InfSig,
    NavBake, ArmorDir, TankCrew, TankFcs, TankTotal, Count
};

namespace detail {

inline int64_t QpcNow() {
    LARGE_INTEGER li{};
    ::QueryPerformanceCounter(&li);
    return static_cast<int64_t>(li.QuadPart);
}

inline double QpcUsPerTick() {
    static const double s_usPerTick = []() -> double {
        LARGE_INTEGER freq{};
        ::QueryPerformanceFrequency(&freq);
        return (freq.QuadPart > 0) ? (1000000.0 / static_cast<double>(freq.QuadPart)) : 0.0;
    }();
    return s_usPerTick;
}

inline double QpcTicksToUs(int64_t ticks) {
    return (ticks > 0) ? (static_cast<double>(ticks) * QpcUsPerTick()) : 0.0;
}

struct State {
    double  secUs[static_cast<int>(Section::Count)]{};
    double  sumFrameMs     = 0.0;
    double  recentFrameMs  = 16.67;
    int64_t frameStartQpc  = 0;
    int64_t prevFrameQpc   = 0;
    int64_t windowStartQpc = 0;
    int32_t frameCount     = 0;
    bool    hasRecent      = false;
};

inline State g_state{};

} // namespace detail

inline void BeginFrame() {
    const int64_t now = detail::QpcNow();
    detail::State& st = detail::g_state;
    st.frameStartQpc = now;
    if (st.windowStartQpc == 0) {
        st.windowStartQpc = now;
    }
}

inline void AddUs(Section sec, double us) {
    const int idx = static_cast<int>(sec);
    if (idx < 0 || idx >= static_cast<int>(Section::Count)) return;
    if (us > 0.0) {
        detail::g_state.secUs[idx] += us;
    }
}

inline double GetRecentFrameMs() {
    return detail::g_state.recentFrameMs;
}

inline void EndFrame(float dtSec, int activeBots, int activeTanks, void (*logFn)(const char*, ...)) {
    const int64_t now = detail::QpcNow();
    detail::State& st = detail::g_state;

    if (st.frameStartQpc != 0) {
        const double modUs = detail::QpcTicksToUs(now - st.frameStartQpc);
        st.secUs[static_cast<int>(Section::FrameTotal)] += modUs;
        st.frameStartQpc = 0;
    }

    double frameMs = (dtSec > 0.0005f && dtSec < 0.5f) ? (static_cast<double>(dtSec) * 1000.0) : 16.67;
    if (st.prevFrameQpc != 0) {
        const double wallMs = detail::QpcTicksToUs(now - st.prevFrameQpc) * 0.001;
        if (wallMs >= 0.5 && wallMs <= 500.0) {
            frameMs = wallMs;
        }
    }
    st.prevFrameQpc = now;

    if (!st.hasRecent) {
        st.recentFrameMs = frameMs;
        st.hasRecent = true;
    } else {
        st.recentFrameMs = st.recentFrameMs * 0.85 + frameMs * 0.15;
    }

    st.sumFrameMs += frameMs;
    ++st.frameCount;

    if (st.windowStartQpc == 0) {
        st.windowStartQpc = now;
        return;
    }

    const double windowSec = detail::QpcTicksToUs(now - st.windowStartQpc) * 1e-6;
    if (windowSec >= 5.0 && st.frameCount > 0) {
        const double invFrames = 1.0 / static_cast<double>(st.frameCount);
        const double avgFrameMs = st.sumFrameMs * invFrames;
        const double fps = (avgFrameMs > 0.01) ? (1000.0 / avgFrameMs) : 0.0;
        const double invMs = invFrames * 0.001;

        if (logFn) {
            logFn("HLLPerf: fps=%.1f frame=%.2fms | mod=%.2fms "
                  "(infGrid=%.2f brain=%.2f crowd=%.2f loco=%.2f sig=%.2f nav=%.2f "
                  "armorDir=%.2f tankCrew=%.2f tankFcs=%.2f tankTot=%.2f) bots=%d tanks=%d",
                  fps,
                  avgFrameMs,
                  st.secUs[static_cast<int>(Section::FrameTotal)] * invMs,
                  st.secUs[static_cast<int>(Section::InfGrid)]    * invMs,
                  st.secUs[static_cast<int>(Section::InfBrain)]   * invMs,
                  st.secUs[static_cast<int>(Section::InfCrowd)]   * invMs,
                  st.secUs[static_cast<int>(Section::InfLoco)]    * invMs,
                  st.secUs[static_cast<int>(Section::InfSig)]     * invMs,
                  st.secUs[static_cast<int>(Section::NavBake)]    * invMs,
                  st.secUs[static_cast<int>(Section::ArmorDir)]   * invMs,
                  st.secUs[static_cast<int>(Section::TankCrew)]   * invMs,
                  st.secUs[static_cast<int>(Section::TankFcs)]    * invMs,
                  st.secUs[static_cast<int>(Section::TankTotal)]  * invMs,
                  activeBots,
                  activeTanks);
        }

        for (int i = 0; i < static_cast<int>(Section::Count); ++i) {
            st.secUs[i] = 0.0;
        }
        st.sumFrameMs = 0.0;
        st.frameCount = 0;
        st.windowStartQpc = now;
    }
}

struct ScopedTimer {
    Section sec;
    int64_t t0;
    explicit ScopedTimer(Section s) : sec(s), t0(detail::QpcNow()) {}
    ~ScopedTimer() {
        AddUs(sec, detail::QpcTicksToUs(detail::QpcNow() - t0));
    }
    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
};

} // namespace HLLPerf
