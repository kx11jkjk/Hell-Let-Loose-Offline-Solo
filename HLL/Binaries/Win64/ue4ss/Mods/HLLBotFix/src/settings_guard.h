#pragma once

// =============================================================================
// HLLSettingsGuard — Crash & Force-Exit Resilient User Settings Guard
//
// Protects Hell Let Loose user settings in
//   %LOCALAPPDATA%\HLL\Saved\Config\WindowsNoEditor
//     - GameUserSettings.ini  (Graphics, Audio, Sensitivity, EULA, Disclaimer)
//     - Input.ini             (Keybindings)
//   %LOCALAPPDATA%\HLL\Saved\SaveGames
//     - ProgressionData.sav   (Local progression / profile state)
//
// Why settings & EULA get wiped after crash/force-exit in UE 4.25 HLL:
//   UE4 writes GameUserSettings.ini / Input.ini non-atomically (CREATE_ALWAYS
//   truncate-then-write) during Apply/Shutdown. A crash, force-kill, or exit-
//   time fault can leave GameUserSettings.ini empty, truncated, corrupted, or
//   reset to defaults (LastSeenEULAVersion=0), causing UShooterGameUserSettings
//   to wipe all user settings and re-prompt the EULA on next launch.
//
// Defense:
//   1. Atomic write-through backups inside _HLLOfflineBackup\ (tmp -> Flush ->
//      MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)).
//   2. Strictly validates live files before snapshotting (NEVER overwrites a
//      known-good backup with an empty, NUL-corrupted, or EULA-reset file!).
//   3. On pre-launch (before WinMain) and whenever a corrupt/wiped live file is
//      detected, atomically restores the last known-good backup.
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace HLLSettingsGuard {

struct GuardReport {
    bool gusBackedUp      = false;
    bool gusRestored      = false;
    bool gusValid         = false;
    bool inputBackedUp    = false;
    bool inputRestored    = false;
    bool inputValid       = false;
    bool saveBackedUp     = false;
    bool saveRestored     = false;
    bool saveValid        = false;
};

inline bool ReadWholeFileBytes(const std::wstring& path, std::string& out, size_t maxBytes = 8 * 1024 * 1024) {
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 || static_cast<uint64_t>(sz.QuadPart) > maxBytes) {
        CloseHandle(h);
        return false;
    }
    const size_t total = static_cast<size_t>(sz.QuadPart);
    out.resize(total);
    size_t gotTotal = 0;
    while (gotTotal < total) {
        DWORD chunk = 0;
        const DWORD toRead = static_cast<DWORD>(std::min<size_t>(total - gotTotal, 1048576u));
        if (!ReadFile(h, &out[gotTotal], toRead, &chunk, nullptr) || chunk == 0) {
            CloseHandle(h);
            out.clear();
            return false;
        }
        gotTotal += chunk;
    }
    CloseHandle(h);
    return true;
}

inline void EnsureDirectoryTreeW(const std::wstring& dir) {
    if (dir.empty()) return;
    size_t pos = 0;
    if (dir.size() >= 2 && dir[1] == L':') pos = 3; // skip drive root "C:\"
    while (pos < dir.size()) {
        const size_t next = dir.find_first_of(L"\\/", pos);
        const std::wstring sub = (next == std::wstring::npos) ? dir : dir.substr(0, next);
        if (!sub.empty()) CreateDirectoryW(sub.c_str(), nullptr);
        if (next == std::wstring::npos) break;
        pos = next + 1;
    }
}

inline bool WriteWholeFileAtomic(const std::wstring& dstPath, const std::string& bytes) {
    if (dstPath.empty()) return false;
    // Ensure parent directory tree exists recursively
    const size_t slash = dstPath.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        EnsureDirectoryTreeW(dstPath.substr(0, slash));
    }
    const std::wstring tmpPath = dstPath + L".hlltmp";
    HANDLE h = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    size_t sent = 0;
    bool ok = true;
    while (sent < bytes.size()) {
        DWORD wr = 0;
        const DWORD toWrite = static_cast<DWORD>(std::min<size_t>(bytes.size() - sent, 1048576u));
        if (!WriteFile(h, bytes.data() + sent, toWrite, &wr, nullptr) || wr == 0) {
            ok = false;
            break;
        }
        sent += wr;
    }
    if (ok) FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    // Clear read-only attribute on destination if set so MoveFileExW succeeds cleanly
    const DWORD dstAttrs = GetFileAttributesW(dstPath.c_str());
    if (dstAttrs != INVALID_FILE_ATTRIBUTES && (dstAttrs & FILE_ATTRIBUTE_READONLY) != 0) {
        SetFileAttributesW(dstPath.c_str(), dstAttrs & ~FILE_ATTRIBUTE_READONLY);
    }
    if (!MoveFileExW(tmpPath.c_str(), dstPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
}

// Convert UTF-16LE (with BOM) or UTF-8/ASCII INI bytes into narrow lowercase-searchable ASCII text.
// Rejects NUL-corrupted narrow files (classic abrupt crash / power-loss corruption!).
inline bool NormalizeIniText(const std::string& raw, std::string& outAscii) {
    outAscii.clear();
    if (raw.empty()) return false;
    if (raw.size() >= 2 && static_cast<uint8_t>(raw[0]) == 0xFFu && static_cast<uint8_t>(raw[1]) == 0xFEu) {
        const size_t wcnt = (raw.size() - 2u) / 2u;
        outAscii.reserve(wcnt);
        for (size_t i = 0; i < wcnt; ++i) {
            const uint16_t ch = static_cast<uint16_t>(static_cast<uint8_t>(raw[2u + i * 2u])) |
                                (static_cast<uint16_t>(static_cast<uint8_t>(raw[3u + i * 2u])) << 8);
            if (ch == 0) return false; // embedded NUL inside UTF-16LE INI -> corrupted!
            outAscii.push_back(ch < 128u ? static_cast<char>(ch) : '?');
        }
        return !outAscii.empty();
    }
    size_t start = 0;
    if (raw.size() >= 3 &&
        static_cast<uint8_t>(raw[0]) == 0xEFu &&
        static_cast<uint8_t>(raw[1]) == 0xBBu &&
        static_cast<uint8_t>(raw[2]) == 0xBFu) {
        start = 3u;
    }
    if (raw.find('\0', start) != std::string::npos) return false; // NUL-filled / corrupted!
    outAscii.assign(raw.data() + start, raw.size() - start);
    return !outAscii.empty();
}

inline bool EqualsCI(const std::string& a, const char* b) {
    size_t i = 0;
    while (i < a.size() && b[i] != '\0') {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) return false;
        ++i;
    }
    return i == a.size() && b[i] == '\0';
}

inline bool ContainsCI(const std::string& hay, const char* needle) {
    const size_t nlen = std::strlen(needle);
    if (nlen == 0 || hay.size() < nlen) return false;
    for (size_t i = 0; i + nlen <= hay.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < nlen; ++j) {
            if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
                std::tolower(static_cast<unsigned char>(needle[j]))) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

inline bool ReadIniIntKey(const std::string& text, const char* targetSection, const char* targetKey, int& outVal) {
    bool inSec = (targetSection == nullptr || targetSection[0] == '\0');
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) nl = text.size();
        size_t a = pos, b = nl;
        pos = (nl < text.size()) ? (nl + 1u) : nl;
        while (a < b && (text[a] == ' ' || text[a] == '\t' || text[a] == '\r')) ++a;
        while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t' || text[b - 1] == '\r')) --b;
        if (a >= b || text[a] == ';' || text[a] == '#') continue;
        if (text[a] == '[') {
            const size_t rb = text.find(']', a + 1u);
            if (rb != std::string::npos && rb < b) {
                std::string sec = text.substr(a + 1u, rb - (a + 1u));
                inSec = (targetSection == nullptr || targetSection[0] == '\0') || EqualsCI(sec, targetSection);
            }
            continue;
        }
        if (!inSec) continue;
        const size_t eq = text.find('=', a);
        if (eq == std::string::npos || eq >= b) continue;
        size_t ke = eq;
        while (ke > a && (text[ke - 1] == ' ' || text[ke - 1] == '\t')) --ke;
        size_t vs = eq + 1u;
        while (vs < b && (text[vs] == ' ' || text[vs] == '\t')) ++vs;
        if (ke <= a || vs >= b) continue;
        std::string key = text.substr(a, ke - a);
        if (!EqualsCI(key, targetKey)) continue;
        std::string valStr = text.substr(vs, b - vs);
        char* endPtr = nullptr;
        const long parsed = std::strtol(valStr.c_str(), &endPtr, 10);
        if (endPtr != valStr.c_str()) {
            outVal = static_cast<int>(parsed);
            return true;
        }
    }
    return false;
}

// Strict validator for GameUserSettings.ini:
//   - >= 400 bytes, non-corrupt text (no NULs)
//   - Contains [/Script/HLL.ShooterGameUserSettings]
//   - LastSeenEULAVersion >= 1
//   - HLLSettingsVersion >= 1 (ensures real configured HLL settings, not an empty/reset stub)
inline bool IsValidGameUserSettingsBytes(const std::string& raw) {
    if (raw.size() < 400u || raw.size() > 2u * 1024u * 1024u) return false;
    std::string text;
    if (!NormalizeIniText(raw, text)) return false;
    if (!ContainsCI(text, "[/Script/HLL.ShooterGameUserSettings]")) return false;
    int eulaVer = 0;
    if (!ReadIniIntKey(text, "/Script/HLL.ShooterGameUserSettings", "LastSeenEULAVersion", eulaVer) || eulaVer < 1) {
        return false;
    }
    int hllVer = 0;
    if (!ReadIniIntKey(text, "/Script/HLL.ShooterGameUserSettings", "HLLSettingsVersion", hllVer) || hllVer < 1) {
        return false;
    }
    return true;
}

// Strict validator for Input.ini:
//   - >= 128 bytes, non-corrupt text (no NULs)
//   - Contains [/Script/Engine.InputSettings] or ActionMappings=/AxisMappings=
inline bool IsValidInputIniBytes(const std::string& raw) {
    if (raw.size() < 128u || raw.size() > 4u * 1024u * 1024u) return false;
    std::string text;
    if (!NormalizeIniText(raw, text)) return false;
    return ContainsCI(text, "[/Script/Engine.InputSettings]") ||
           ContainsCI(text, "ActionMappings=") ||
           ContainsCI(text, "AxisMappings=");
}

// Validator for ProgressionData.sav (UE4 GVAS savegame magic header "GVAS" + >= 64 bytes)
inline bool IsValidSaveGameBytes(const std::string& raw) {
    return raw.size() >= 64u && raw.size() <= 4u * 1024u * 1024u &&
           raw[0] == 'G' && raw[1] == 'V' && raw[2] == 'A' && raw[3] == 'S';
}

template <typename ValidatorFn>
inline void GuardSingleFile(const std::wstring& livePath,
                            const std::wstring& bakPath,
                            ValidatorFn isValid,
                            bool allowRestore,
                            bool& outValid,
                            bool& outBackedUp,
                            bool& outRestored) {
    outValid    = false;
    outBackedUp = false;
    outRestored = false;

    std::string liveBytes;
    const bool hasLive = ReadWholeFileBytes(livePath, liveBytes);
    const bool liveOk  = hasLive && isValid(liveBytes);
    if (liveOk) {
        outValid = true;
        std::string bakBytes;
        const bool hasBak = ReadWholeFileBytes(bakPath, bakBytes);
        if (!hasBak || bakBytes != liveBytes) {
            outBackedUp = WriteWholeFileAtomic(bakPath, liveBytes);
        }
        return;
    }

    if (!allowRestore) return;

    std::string bakBytes;
    if (ReadWholeFileBytes(bakPath, bakBytes) && isValid(bakBytes)) {
        if (WriteWholeFileAtomic(livePath, bakBytes)) {
            outRestored = true;
            outValid    = true;
        }
    }
}

inline std::wstring GetDefaultHllSavedDir() {
    wchar_t localApp[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return std::wstring(localApp) + L"\\HLL\\Saved";
}

// Core entry point: works on any Saved root (default %LOCALAPPDATA%\HLL\Saved, or custom dir in unit tests!)
inline GuardReport RunGuardOnSavedDir(const std::wstring& savedDir, bool allowRestore = true) {
    GuardReport rep{};
    if (savedDir.empty()) return rep;

    const std::wstring cfgDir   = savedDir + L"\\Config\\WindowsNoEditor";
    const std::wstring bakDir   = cfgDir   + L"\\_HLLOfflineBackup";
    const std::wstring saveDir  = savedDir + L"\\SaveGames";

    const std::wstring gusLive   = cfgDir  + L"\\GameUserSettings.ini";
    const std::wstring gusBak    = bakDir  + L"\\GameUserSettings.ini.bak";
    const std::wstring inpLive   = cfgDir  + L"\\Input.ini";
    const std::wstring inpBak    = bakDir  + L"\\Input.ini.bak";
    const std::wstring savLive   = saveDir + L"\\ProgressionData.sav";
    const std::wstring savBak    = bakDir  + L"\\ProgressionData.sav.bak";

    GuardSingleFile(gusLive, gusBak, IsValidGameUserSettingsBytes, allowRestore,
                    rep.gusValid, rep.gusBackedUp, rep.gusRestored);
    GuardSingleFile(inpLive, inpBak, IsValidInputIniBytes, allowRestore,
                    rep.inputValid, rep.inputBackedUp, rep.inputRestored);
    GuardSingleFile(savLive, savBak, IsValidSaveGameBytes, allowRestore,
                    rep.saveValid, rep.saveBackedUp, rep.saveRestored);
    return rep;
}

inline GuardReport RunGuardDefault(bool allowRestore = true) {
    const std::wstring savedDir = GetDefaultHllSavedDir();
    if (savedDir.empty()) return GuardReport{};
    return RunGuardOnSavedDir(savedDir, allowRestore);
}

} // namespace HLLSettingsGuard
