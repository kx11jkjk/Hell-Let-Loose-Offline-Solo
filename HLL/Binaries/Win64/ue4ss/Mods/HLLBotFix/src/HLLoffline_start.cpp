// =============================================================================
// HLLoffline_start.cpp — Unified Steam + Epic Native C++ Offline Launcher
//
// Replaces the 51.3 MB PyInstaller+Frida launcher with a tiny (~90 KB) static
// Win32 native launcher with ZERO runtime dependencies and full UTF-16 support
// for non-ASCII / Chinese install paths (e.g. E:\游戏\HellLetLooseG0WU4).
//
// Features:
//   - Auto-detects Steam (HLL\Binaries\Win64\HLL-Win64-Shipping.exe) OR
//     Epic (HLL\Binaries\Win64\HLLEpicGamesStore-Win64-Shipping.exe).
//   - Steam mode: verifies steam.exe is running, reads active SteamID64 +
//     PersonaName (graceful local fallback in Steam Offline Mode), sets
//     SteamAppId=686810 / SteamGameId=686810 / SteamClientLaunch=1.
//   - Epic mode: requires NEITHER Steam NOR Epic Games Launcher; derives
//     deterministic local 32-hex EpicAccountId + ProductUserId (0002...) +
//     Windows username and passes -EpicPortal -AUTH_LOGIN=local
//     -AUTH_PASSWORD=offline -AUTH_TYPE=exchangecode.
//   - Spawns game CREATE_SUSPENDED, injects HLLoffline_shim.dll, executes
//     HLLOfflineShimInit outside loader lock before WinMain, then resumes
//     the game thread and exits cleanly.
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "settings_guard.h"

namespace {

// ---------------------------------------------------------------------------
// Minimal built-in SHA-256 (FIPS 180-4) — zero OpenSSL / CNG dependency
// ---------------------------------------------------------------------------
struct Sha256 {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t  buf[64];
    size_t   buflen;

    static inline uint32_t Rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); }

    void Init() {
        state[0] = 0x6a09e667u; state[1] = 0xbb67ae85u;
        state[2] = 0x3c6ef372u; state[3] = 0xa54ff53au;
        state[4] = 0x510e527fu; state[5] = 0x9b05688cu;
        state[6] = 0x1f83d9abu; state[7] = 0x5be0cd19u;
        bitlen = 0; buflen = 0;
    }

    void Transform(const uint8_t block[64]) {
        static constexpr uint32_t K[64] = {
            0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
            0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
            0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
            0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
            0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
            0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
            0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
            0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
        };
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[i*4]) << 24) |
                   (static_cast<uint32_t>(block[i*4+1]) << 16) |
                   (static_cast<uint32_t>(block[i*4+2]) << 8) |
                   static_cast<uint32_t>(block[i*4+3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = Rotr(w[i-15], 7) ^ Rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            const uint32_t s1 = Rotr(w[i-2], 17) ^ Rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        uint32_t a=state[0], b=state[1], c=state[2], d=state[3];
        uint32_t e=state[4], f=state[5], g=state[6], h=state[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t t1 = h + S1 + ch + K[i] + w[i];
            const uint32_t S0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
        state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
    }

    void Update(const void* data, size_t len) {
        const auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < len; ++i) {
            buf[buflen++] = p[i];
            if (buflen == 64) {
                Transform(buf);
                bitlen += 512;
                buflen = 0;
            }
        }
    }

    void Final(uint8_t out[32]) {
        bitlen += static_cast<uint64_t>(buflen) * 8ULL;
        buf[buflen++] = 0x80;
        if (buflen > 56) {
            while (buflen < 64) buf[buflen++] = 0;
            Transform(buf);
            buflen = 0;
        }
        while (buflen < 56) buf[buflen++] = 0;
        for (int i = 7; i >= 0; --i) {
            buf[buflen++] = static_cast<uint8_t>((bitlen >> (i * 8)) & 0xFFu);
        }
        Transform(buf);
        for (int i = 0; i < 8; ++i) {
            out[i*4]   = static_cast<uint8_t>((state[i] >> 24) & 0xFFu);
            out[i*4+1] = static_cast<uint8_t>((state[i] >> 16) & 0xFFu);
            out[i*4+2] = static_cast<uint8_t>((state[i] >> 8) & 0xFFu);
            out[i*4+3] = static_cast<uint8_t>(state[i] & 0xFFu);
        }
    }
};

std::string Sha256Hex(const std::string& input) {
    Sha256 ctx;
    ctx.Init();
    ctx.Update(input.data(), input.size());
    uint8_t digest[32];
    ctx.Final(digest);
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out(64, '0');
    for (int i = 0; i < 32; ++i) {
        out[i * 2]     = kHex[(digest[i] >> 4) & 0xFu];
        out[i * 2 + 1] = kHex[digest[i] & 0xFu];
    }
    return out;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], n);
    return out;
}

bool FileExistsW(const std::wstring& path) {
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

std::wstring g_logPath;

void LogLine(const char* fmt, ...) {
    if (g_logPath.empty()) return;
    char body[768];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[896];
    int len = std::snprintf(line, sizeof(line),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [Launcher] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    if (len <= 0) return;
    if (static_cast<size_t>(len) >= sizeof(line)) len = static_cast<int>(sizeof(line) - 1);

    HANDLE h = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(h);
    }
}

void ShowErrorBox(const wchar_t* msg) {
    LogLine("ERROR_BOX: %s", WideToUtf8(msg).c_str());
    MessageBoxW(nullptr, msg, L"Hell Let Loose \u5355\u673A\u79BB\u7EBF\u542F\u52A8\u5668 / Offline Launcher",
                MB_OK | MB_ICONERROR);
}

bool IsProcessRunningW(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

bool ReadRegDword(HKEY root, const wchar_t* subKey, const wchar_t* valName, DWORD& outVal) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
    DWORD type = 0, sz = sizeof(outVal);
    const bool ok = (RegQueryValueExW(hKey, valName, nullptr, &type,
                        reinterpret_cast<LPBYTE>(&outVal), &sz) == ERROR_SUCCESS) && (type == REG_DWORD);
    RegCloseKey(hKey);
    return ok;
}

bool ReadRegString(HKEY root, const wchar_t* subKey, const wchar_t* valName, std::wstring& outVal) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ | KEY_WOW64_64KEY, &hKey) != ERROR_SUCCESS) {
        if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
    }
    wchar_t buf[512] = {};
    DWORD type = 0, sz = sizeof(buf) - sizeof(wchar_t);
    const bool ok = (RegQueryValueExW(hKey, valName, nullptr, &type,
                        reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS) &&
                    (type == REG_SZ || type == REG_EXPAND_SZ);
    RegCloseKey(hKey);
    if (ok) outVal = buf;
    return ok;
}

std::wstring TryReadSteamPersona(uint64_t steamId64) {
    std::wstring steamPath;
    if (!ReadRegString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", steamPath) || steamPath.empty()) {
        return {};
    }
    std::wstring vdfPath = steamPath + L"\\config\\loginusers.vdf";
    HANDLE h = CreateFileW(vdfPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    const DWORD fsz = GetFileSize(h, nullptr);
    std::string content;
    if (fsz > 0 && fsz < 4 * 1024 * 1024) {
        content.resize(fsz);
        DWORD rd = 0;
        if (!ReadFile(h, &content[0], fsz, &rd, nullptr)) content.clear();
        else content.resize(rd);
    }
    CloseHandle(h);
    if (content.empty()) return {};

    char idBuf[32];
    std::snprintf(idBuf, sizeof(idBuf), "\"%llu\"", static_cast<unsigned long long>(steamId64));
    const size_t pos = content.find(idBuf);
    if (pos == std::string::npos) return {};
    const size_t openB = content.find('{', pos);
    const size_t closeB = (openB != std::string::npos) ? content.find('}', openB) : std::string::npos;
    if (openB == std::string::npos || closeB == std::string::npos) return {};
    const std::string block = content.substr(openB, closeB - openB);

    const size_t pKey = block.find("\"PersonaName\"");
    if (pKey == std::string::npos) return {};
    const size_t q1 = block.find('"', pKey + 13);
    const size_t q2 = (q1 != std::string::npos) ? block.find('"', q1 + 1) : std::string::npos;
    if (q1 == std::string::npos || q2 == std::string::npos || q2 <= q1 + 1) return {};
    return Utf8ToWide(block.substr(q1 + 1, q2 - q1 - 1));
}

std::string GetMachineUserSeed() {
    std::wstring guid;
    ReadRegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", guid);
    wchar_t user[128] = {};
    DWORD ulen = 128;
    GetUserNameW(user, &ulen);
    wchar_t comp[128] = {};
    DWORD clen = 128;
    GetComputerNameW(comp, &clen);
    return WideToUtf8(guid) + ":" + WideToUtf8(comp) + ":" + WideToUtf8(user);
}

std::wstring GetDefaultPlayerName() {
    wchar_t user[128] = {};
    DWORD ulen = 128;
    if (GetUserNameW(user, &ulen) && user[0] != L'\0') {
        return user;
    }
    return L"OfflinePlayer";
}

// Compute RVA of exported symbol in a local DLL without running its DllMain
uintptr_t ResolveDllExportRva(const std::wstring& dllPath, const char* exportName) {
    HMODULE hMod = LoadLibraryExW(dllPath.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!hMod) return 0;
    FARPROC proc = GetProcAddress(hMod, exportName);
    const uintptr_t rva = proc ? (reinterpret_cast<uintptr_t>(proc) - reinterpret_cast<uintptr_t>(hMod)) : 0;
    FreeLibrary(hMod);
    return rva;
}

uintptr_t FindRemoteModuleBase(DWORD pid, const wchar_t* moduleFileName) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snap != INVALID_HANDLE_VALUE) {
            MODULEENTRY32W me{};
            me.dwSize = sizeof(me);
            if (Module32FirstW(snap, &me)) {
                do {
                    if (_wcsicmp(me.szModule, moduleFileName) == 0) {
                        const uintptr_t base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
                        CloseHandle(snap);
                        return base;
                    }
                } while (Module32NextW(snap, &me));
            }
            CloseHandle(snap);
        }
        Sleep(25);
    }
    return 0;
}

bool InjectAndInitShim(HANDLE hProcess, DWORD pid, const std::wstring& shimPath) {
    const uintptr_t initRva = ResolveDllExportRva(shimPath, "HLLOfflineShimInit");
    if (initRva == 0) {
        LogLine("ERROR: HLLOfflineShimInit export not found in %s", WideToUtf8(shimPath).c_str());
        return false;
    }

    const size_t pathBytes = (shimPath.size() + 1) * sizeof(wchar_t);
    void* remotePath = VirtualAllocEx(hProcess, nullptr, pathBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remotePath) {
        LogLine("ERROR: VirtualAllocEx failed (err=%lu)", GetLastError());
        return false;
    }
    SIZE_T written = 0;
    if (!WriteProcessMemory(hProcess, remotePath, shimPath.c_str(), pathBytes, &written)) {
        LogLine("ERROR: WriteProcessMemory failed (err=%lu)", GetLastError());
        VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
        return false;
    }

    HMODULE hK32 = GetModuleHandleW(L"kernel32.dll");
    auto pLoadLibraryW = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        reinterpret_cast<void*>(GetProcAddress(hK32, "LoadLibraryW")));
    if (!pLoadLibraryW) {
        VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
        return false;
    }

    HANDLE hLoadThread = CreateRemoteThread(hProcess, nullptr, 0, pLoadLibraryW, remotePath, 0, nullptr);
    if (!hLoadThread) {
        LogLine("ERROR: CreateRemoteThread(LoadLibraryW) failed (err=%lu)", GetLastError());
        VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);
        return false;
    }
    WaitForSingleObject(hLoadThread, 15000);
    CloseHandle(hLoadThread);
    VirtualFreeEx(hProcess, remotePath, 0, MEM_RELEASE);

    const wchar_t* baseName = std::wcsrchr(shimPath.c_str(), L'\\');
    baseName = baseName ? (baseName + 1) : shimPath.c_str();
    const uintptr_t remoteBase = FindRemoteModuleBase(pid, baseName);
    if (remoteBase == 0) {
        LogLine("ERROR: Shim DLL did not appear in remote module list");
        return false;
    }

    auto pRemoteInit = reinterpret_cast<LPTHREAD_START_ROUTINE>(remoteBase + initRva);
    HANDLE hInitThread = CreateRemoteThread(hProcess, nullptr, 0, pRemoteInit, nullptr, 0, nullptr);
    if (!hInitThread) {
        LogLine("ERROR: CreateRemoteThread(HLLOfflineShimInit) failed (err=%lu)", GetLastError());
        return false;
    }
    const DWORD waitRes = WaitForSingleObject(hInitThread, 15000);
    DWORD exitCode = 0;
    GetExitCodeThread(hInitThread, &exitCode);
    CloseHandle(hInitThread);

    LogLine("Remote HLLOfflineShimInit finished: wait=%lu exitCode=%lu remoteBase=0x%llX",
        waitRes, exitCode, static_cast<unsigned long long>(remoteBase));
    return (waitRes == WAIT_OBJECT_0 && exitCode == 1u);
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t selfPath[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, selfPath, MAX_PATH) == 0) return 1;
    std::wstring rootDir(selfPath);
    const size_t lastSlash = rootDir.find_last_of(L"\\/");
    if (lastSlash != std::wstring::npos) rootDir.resize(lastSlash);

    const std::wstring binDir   = rootDir + L"\\HLL\\Binaries\\Win64";
    const std::wstring modDir   = binDir  + L"\\ue4ss\\Mods\\HLLBotFix";
    const std::wstring steamExe = binDir  + L"\\HLL-Win64-Shipping.exe";
    const std::wstring epicExe  = binDir  + L"\\HLLEpicGamesStore-Win64-Shipping.exe";

    g_logPath = modDir + L"\\offline_launcher.log";
    // Truncate stale log at start of each launch
    {
        HANDLE h = CreateFileW(g_logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }

    // Parse optional CLI flags (--epic / --steam / --port / --name / --lan-host / --lan-join / --pve-server / --map / --allow-multi)
    bool forceSteam   = false;
    bool forceEpic    = false;
    bool allowMulti   = false;
    bool cliLanHost   = false;
    bool cliPvEServer = false;
    int  cliPort      = 0;
    std::wstring cliLanJoin;
    std::wstring cliPlayerName;
    std::wstring cliMapPath;
    std::wstring extraArgs;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            if (_wcsicmp(argv[i], L"--epic") == 0)        { forceEpic = true; continue; }
            if (_wcsicmp(argv[i], L"--steam") == 0)       { forceSteam = true; continue; }
            if (_wcsicmp(argv[i], L"--allow-multi") == 0) { allowMulti = true; continue; }
            if (_wcsicmp(argv[i], L"--lan-host") == 0)    { cliLanHost = true; continue; }
            if (_wcsicmp(argv[i], L"--pve-server") == 0)  { cliPvEServer = true; cliLanHost = true; continue; }
            if (_wcsicmp(argv[i], L"--port") == 0 && i + 1 < argc) {
                cliPort = _wtoi(argv[++i]);
                continue;
            }
            if (_wcsicmp(argv[i], L"--lan-join") == 0 && i + 1 < argc) {
                cliLanJoin = argv[++i];
                allowMulti = true;
                continue;
            }
            if (_wcsicmp(argv[i], L"--name") == 0 && i + 1 < argc) {
                cliPlayerName = argv[++i];
                continue;
            }
            if (_wcsicmp(argv[i], L"--map") == 0 && i + 1 < argc) {
                cliMapPath = argv[++i];
                continue;
            }
            if (!extraArgs.empty()) extraArgs += L' ';
            const std::wstring arg(argv[i]);
            if (arg.find(L' ') != std::wstring::npos && arg.front() != L'"') {
                extraArgs += L'"' + arg + L'"';
            } else {
                extraArgs += arg;
            }
        }
        LocalFree(argv);
    }

    const std::wstring soloIniPath = modDir + L"\\solo.ini";
    const int iniLanEnabled = GetPrivateProfileIntW(L"Solo", L"LanEnabled", 0, soloIniPath.c_str());
    const int iniPvEMode    = GetPrivateProfileIntW(L"Solo", L"PvEServerMode", 0, soloIniPath.c_str());
    int       lanPort       = GetPrivateProfileIntW(L"Solo", L"LanPort", 7777, soloIniPath.c_str());
    if (cliPort >= 1024 && cliPort <= 65535) lanPort = cliPort;
    if (lanPort < 1024 || lanPort > 65535) lanPort = 7777;
    wchar_t iniNameBuf[128] = {};
    GetPrivateProfileStringW(L"Solo", L"LanPlayerName", L"", iniNameBuf, 128, soloIniPath.c_str());
    const bool hasJoinFile = FileExistsW(modDir + L"\\lan_join.txt");
    const bool isLanClient = !cliLanJoin.empty() || hasJoinFile;
    const bool isLanHost   = !isLanClient && (cliLanHost || cliPvEServer || iniLanEnabled != 0 || iniPvEMode != 0);
    if (isLanClient || isLanHost) allowMulti = true;

    const bool hasSteam = FileExistsW(steamExe);
    const bool hasEpic  = FileExistsW(epicExe);
    bool isEpic = false;
    std::wstring targetExe;

    if (forceEpic && hasEpic)        { isEpic = true;  targetExe = epicExe; }
    else if (forceSteam && hasSteam) { isEpic = false; targetExe = steamExe; }
    else if (hasSteam && !hasEpic)   { isEpic = false; targetExe = steamExe; }
    else if (hasEpic && !hasSteam)   { isEpic = true;  targetExe = epicExe; }
    else if (hasSteam && hasEpic)    { isEpic = !FileExistsW(rootDir + L"\\HLL.exe"); targetExe = isEpic ? epicExe : steamExe; }

    LogLine("Start: root=%s hasSteam=%d hasEpic=%d selected=%s lanHost=%d lanClient=%d pve=%d port=%d",
        WideToUtf8(rootDir).c_str(), hasSteam ? 1 : 0, hasEpic ? 1 : 0, isEpic ? "epic" : "steam",
        isLanHost ? 1 : 0, isLanClient ? 1 : 0, (cliPvEServer || iniPvEMode != 0) ? 1 : 0, lanPort);

    // Pre-launch crash-resilient settings & EULA guard (runs BEFORE game EXE starts WinMain!)
    {
        const HLLSettingsGuard::GuardReport sg = HLLSettingsGuard::RunGuardDefault(true);
        LogLine("[SettingsGuard] PreLaunch: gus(valid=%d bak=%d rest=%d) input(valid=%d bak=%d rest=%d) save(valid=%d bak=%d rest=%d)",
            sg.gusValid ? 1 : 0, sg.gusBackedUp ? 1 : 0, sg.gusRestored ? 1 : 0,
            sg.inputValid ? 1 : 0, sg.inputBackedUp ? 1 : 0, sg.inputRestored ? 1 : 0,
            sg.saveValid ? 1 : 0, sg.saveBackedUp ? 1 : 0, sg.saveRestored ? 1 : 0);
    }

    if (targetExe.empty()) {
        ShowErrorBox(
            L"\u627E\u4E0D\u5230\u6E38\u620F\u53EF\u6267\u884C\u6587\u4EF6\u3002\n"
            L"\u8BF7\u786E\u8BA4\u5DF2\u5C06\u6574\u5408\u5305\u89E3\u538B\u8986\u76D6\u5230 Hell Let Loose \u6E38\u620F\u6839\u76EE\u5F55\n"
            L"(Steam: \u542B HLL.exe\uFF1B Epic: \u542B HLLEpicGamesStore.exe)\u3002\n\n"
            L"Could not find HLL-Win64-Shipping.exe (Steam) or HLLEpicGamesStore-Win64-Shipping.exe (Epic).");
        return 1;
    }

    // Write lan_join.txt / quick_launch.txt if requested via CLI
    if (!cliLanJoin.empty()) {
        const std::string utfJoin = WideToUtf8(cliLanJoin) + "\n";
        HANDLE hf = CreateFileW((modDir + L"\\lan_join.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf != INVALID_HANDLE_VALUE) {
            DWORD wr = 0;
            WriteFile(hf, utfJoin.data(), static_cast<DWORD>(utfJoin.size()), &wr, nullptr);
            CloseHandle(hf);
        }
    }
    if (!cliMapPath.empty()) {
        const std::string utfMap = WideToUtf8(cliMapPath) + "\n";
        HANDLE hf = CreateFileW((modDir + L"\\quick_launch.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                                nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf != INVALID_HANDLE_VALUE) {
            DWORD wr = 0;
            WriteFile(hf, utfMap.data(), static_cast<DWORD>(utfMap.size()), &wr, nullptr);
            CloseHandle(hf);
        }
    }

    if (!allowMulti &&
        (IsProcessRunningW(L"HLL-Win64-Shipping.exe") ||
         IsProcessRunningW(L"HLLEpicGamesStore-Win64-Shipping.exe"))) {
        ShowErrorBox(
            L"\u6E38\u620F\u5DF2\u7ECF\u5728\u8FD0\u884C\uFF0C\u8BF7\u5148\u6B63\u5E38\u9000\u51FA\u6E38\u620F\u3002\n\n"
            L"Hell Let Loose is already running. Please close it first.");
        return 1;
    }

    std::wstring shimPath = modDir + L"\\dlls\\HLLoffline_shim.dll";
    if (!FileExistsW(shimPath)) {
        const std::wstring altShim = rootDir + L"\\HLLoffline_shim.dll";
        if (FileExistsW(altShim)) shimPath = altShim;
    }
    if (!FileExistsW(shimPath)) {
        ShowErrorBox(
            L"\u7F3A\u5C11 HLLoffline_shim.dll\uFF0C\u8BF7\u91CD\u65B0\u89E3\u538B\u5B8C\u6574\u6574\u5408\u5305\u3002\n\n"
            L"Missing HLLoffline_shim.dll in HLL\\Binaries\\Win64\\ue4ss\\Mods\\HLLBotFix\\dlls\\.");
        return 1;
    }

    if (!FileExistsW(binDir + L"\\dwmapi.dll")) {
        LogLine("WARNING: dwmapi.dll not present in %s (UE4SS mods will not load if renamed for online play)",
            WideToUtf8(binDir).c_str());
    }

    // Build deterministic local identity (Steam uses active SteamID64 when logged in; Epic needs neither client!)
    std::string puidStr;
    std::string eaidStr;
    std::wstring displayName = GetDefaultPlayerName();
    if (iniNameBuf[0] != L'\0') displayName = iniNameBuf;
    if (!cliPlayerName.empty()) displayName = cliPlayerName;

    if (!isEpic) {
        if (!IsProcessRunningW(L"steam.exe")) {
            ShowErrorBox(
                L"Steam \u6CA1\u6709\u8FD0\u884C\uFF0C\u8BF7\u5148\u542F\u52A8\u5E76\u767B\u5F55 Steam \u5BA2\u6237\u7AEF\u3002\n"
                L"(Epic \u7248\u672C\u65E0\u9700\u542F\u52A8 Steam \u6216 Epic \u5BA2\u6237\u7AEF\u5373\u53EF\u76F4\u63A5\u542F\u52A8)\n\n"
                L"Steam is not running. Please start and sign in to Steam first.");
            return 1;
        }
        DWORD activeUser = 0;
        if (ReadRegDword(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser", activeUser) && activeUser != 0) {
            const uint64_t steamId64 = 76561197960265728ULL + static_cast<uint64_t>(activeUser);
            const std::string nameSalt = cliPlayerName.empty() ? "" : (":" + WideToUtf8(cliPlayerName));
            const std::string seed = "HLL_LOCAL:" + std::to_string(steamId64) + nameSalt;
            puidStr = "0002" + Sha256Hex(seed).substr(0, 28);
            eaidStr = Sha256Hex("HLL_EAID:" + std::to_string(steamId64) + nameSalt).substr(0, 32);
            if (cliPlayerName.empty() && iniNameBuf[0] == L'\0') {
                const std::wstring persona = TryReadSteamPersona(steamId64);
                if (!persona.empty()) displayName = persona;
            }
            LogLine("Steam identity: SteamID64=%llu Persona=%s",
                static_cast<unsigned long long>(steamId64), WideToUtf8(displayName).c_str());
        } else {
            const std::string seed = "HLL_LOCAL_FALLBACK:" + GetMachineUserSeed() + ":" + WideToUtf8(displayName);
            puidStr = "0002" + Sha256Hex(seed).substr(0, 28);
            eaidStr = Sha256Hex("HLL_EAID_FALLBACK:" + seed).substr(0, 32);
            LogLine("Steam ActiveUser=0 (offline mode); using deterministic local fallback identity");
        }
        SetEnvironmentVariableW(L"SteamAppId",        L"686810");
        SetEnvironmentVariableW(L"SteamGameId",       L"686810");
        SetEnvironmentVariableW(L"SteamClientLaunch", L"1");
    } else {
        const std::string seed = GetMachineUserSeed() + ":" + WideToUtf8(displayName);
        puidStr = "0002" + Sha256Hex("HLL_LOCAL_EPIC_PUID:" + seed).substr(0, 28);
        eaidStr = Sha256Hex("HLL_LOCAL_EPIC_EAID:" + seed).substr(0, 32);
        LogLine("Epic standalone offline identity: name=%s PUID=%s EAID=%s (no Steam/Epic client required)",
            WideToUtf8(displayName).c_str(), puidStr.c_str(), eaidStr.c_str());
        // Ensure no stale Steam env vars leak into Epic process
        SetEnvironmentVariableW(L"SteamAppId",        nullptr);
        SetEnvironmentVariableW(L"SteamGameId",       nullptr);
        SetEnvironmentVariableW(L"SteamClientLaunch", nullptr);
    }

    SetEnvironmentVariableW(L"HLL_OFFLINE_PLATFORM", isEpic ? L"epic" : L"steam");
    SetEnvironmentVariableA("HLL_OFFLINE_PUID", puidStr.c_str());
    SetEnvironmentVariableA("HLL_OFFLINE_EAID", eaidStr.c_str());
    SetEnvironmentVariableW(L"HLL_OFFLINE_NAME", displayName.c_str());
    SetEnvironmentVariableW(L"HLL_OFFLINE_LOG",  g_logPath.c_str());
    if (allowMulti) SetEnvironmentVariableW(L"HLL_ALLOW_MULTI", L"1");
    if (cliPvEServer || iniPvEMode != 0) SetEnvironmentVariableW(L"HLL_PVE_SERVER", L"1");

    // Build command line (Epic requires -EpicPortal + exchange-code params; LAN/PvE host binds -Port=<N>)
    std::wstring cmdLine = L"\"" + targetExe + L"\"";
    if (isEpic) {
        cmdLine += L" -EpicPortal -AUTH_LOGIN=local -AUTH_PASSWORD=offline -AUTH_TYPE=exchangecode";
    }
    if (isLanHost) {
        cmdLine += L" -Port=" + std::to_wstring(lanPort);
    }
    if (!extraArgs.empty()) {
        cmdLine += L" " + extraArgs;
    }

    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    LogLine("Spawning suspended: exe=%s cwd=%s", WideToUtf8(targetExe).c_str(), WideToUtf8(binDir).c_str());
    if (!CreateProcessW(targetExe.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                        CREATE_SUSPENDED, nullptr, binDir.c_str(), &si, &pi)) {
        const DWORD err = GetLastError();
        LogLine("ERROR: CreateProcessW failed (err=%lu)", err);
        ShowErrorBox(L"\u542F\u52A8\u6E38\u620F\u8FDB\u7A0B\u5931\u8D25\uFF0C\u8BF7\u68C0\u67E5\u6743\u9650\u6216\u6740\u6BD2\u8F6F\u4EF6\u62E6\u622A\u3002\n\nFailed to start game process.");
        return 1;
    }

    if (!InjectAndInitShim(pi.hProcess, pi.dwProcessId, shimPath)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        ShowErrorBox(
            L"\u79BB\u7EBF\u8BA4\u8BC1\u6A21\u5757\u521D\u59CB\u5316\u5931\u8D25\uFF0C\u8BF7\u67E5\u770B HLLBotFix\\offline_launcher.log\u3002\n\n"
            L"Offline shim initialization failed. See offline_launcher.log.");
        return 1;
    }

    ResumeThread(pi.hThread);
    LogLine("Game thread resumed cleanly (pid=%lu). Launcher exiting.", pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
