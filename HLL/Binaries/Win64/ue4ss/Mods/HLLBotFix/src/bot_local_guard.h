#pragma once

namespace HLLBotFix {

struct ScopedSuppressBotLocalCtrl {
    ScopedSuppressBotLocalCtrl();
    ~ScopedSuppressBotLocalCtrl();
    ScopedSuppressBotLocalCtrl(const ScopedSuppressBotLocalCtrl&) = delete;
    ScopedSuppressBotLocalCtrl& operator=(const ScopedSuppressBotLocalCtrl&) = delete;
};

} // namespace HLLBotFix
