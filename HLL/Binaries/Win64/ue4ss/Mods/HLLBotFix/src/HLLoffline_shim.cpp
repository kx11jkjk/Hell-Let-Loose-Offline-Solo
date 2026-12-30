// =============================================================================
// HLLoffline_shim.cpp — Unified Steam + Epic Zero-Dependency Offline Shim DLL
//
// Loaded into HLL-Win64-Shipping.exe (Steam) or
// HLLEpicGamesStore-Win64-Shipping.exe (Epic) BEFORE WinMain by
// HLLoffline_start.exe (CREATE_SUSPENDED -> LoadLibraryW -> HLLOfflineShimInit
// -> ResumeThread).
//
// Design:
//   1. Blocks outbound WinHTTP (winhttp.dll!WinHttpSendRequest) process-wide
//      so zero telemetry/backend/matchmaking traffic escapes and UE4 enters
//      offline mode cleanly without hanging on HTTP timeouts.
//   2. Pre-binds ALL Delay-Load IAT slots for EOSSDK-Win64-Shipping.dll inside
//      the game executable before WinMain (100% RVA-independent, zero Frida,
//      zero race conditions, works identically on Steam & Epic).
//   3. Stubs EOS AntiCheatClient & EOS_Connect_Login on BOTH platforms, and
//      additionally completes the full Epic EAS login chain on Epic
//      (EOS_Auth_Login -> EOS_Auth_GetLoginStatus -> EOS_Auth_CopyUserAuthToken
//       -> EOS_Connect_Login -> EOS_UserInfo_QueryUserInfo/CopyUserInfo ->
//       EOS_Ecom_QueryOwnership/QueryEntitlements), draining queued callbacks
//      safely on the game thread inside EOS_Platform_Tick.
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace {

// ---------------------------------------------------------------------------
// Config & State (populated from environment variables set by HLLoffline_start)
// ---------------------------------------------------------------------------
constexpr size_t kMaxPendingCallbacks = 64;

enum class PendingKind : uint8_t {
    AuthLogin = 1,
    ConnectLogin = 2,
    ConnectCreateUser = 3,
    UserInfoQuery = 4,
    EcomOwnership = 5,
    EcomEntitlements = 6,
};

using FnEosCallback = void(*)(const void* callbackInfo);

struct PendingCallback {
    PendingKind   kind       = PendingKind::ConnectLogin;
    FnEosCallback fn         = nullptr;
    void*         clientData = nullptr;
    void*         targetId   = nullptr;
};

// Binary-verified EOS C SDK x64 struct layouts (EOSSDK-Win64-Shipping.dll + Epic EXE)
struct alignas(8) EosAuthLoginCallbackInfo {
    int32_t ResultCode;           // +0x00 (0 = EOS_Success)
    int32_t _pad0;                // +0x04
    void*   ClientData;           // +0x08
    void*   LocalUserId;          // +0x10 (EOS_EpicAccountId)
    void*   PinGrantInfo;         // +0x18
    void*   ContinuanceToken;     // +0x20
    void*   AccountRestricted;    // +0x28
    void*   SelectedAccountId;    // +0x30 (EOS_EpicAccountId)
};

struct alignas(8) EosAuthToken {
    int32_t     ApiVersion;       // +0x00 (= 2)
    int32_t     _pad0;            // +0x04
    const char* App;              // +0x08
    const char* ClientId;         // +0x10
    void*       AccountId;        // +0x18 (EOS_EpicAccountId)
    const char* AccessToken;      // +0x20 (verified @ 0x008CBBA8 & 0x008AF462)
    double      ExpiresIn;        // +0x28
    const char* ExpiresAt;        // +0x30
    int32_t     AuthType;         // +0x38 (0 = EOS_AT_User)
    int32_t     _pad1;            // +0x3C
    const char* RefreshToken;     // +0x40
    double      RefreshExpiresIn; // +0x48
    const char* RefreshExpiresAt; // +0x50
};
static_assert(offsetof(EosAuthToken, AccessToken) == 0x20, "EOS_Auth_Token::AccessToken offset mismatch");

struct alignas(8) EosConnectLoginCallbackInfo {
    int32_t ResultCode;           // +0x00 (0 = EOS_Success)
    int32_t _pad0;                // +0x04
    void*   ClientData;           // +0x08
    void*   LocalUserId;          // +0x10 (EOS_ProductUserId)
    void*   ContinuanceToken;     // +0x18
};

struct alignas(8) EosUserInfoQueryCallbackInfo {
    int32_t ResultCode;           // +0x00 (0 = EOS_Success)
    int32_t _pad0;                // +0x04
    void*   ClientData;           // +0x08
    void*   LocalUserId;          // +0x10 (EOS_EpicAccountId)
    void*   TargetUserId;         // +0x18 (EOS_EpicAccountId)
};

struct alignas(8) EosUserInfo {
    int32_t     ApiVersion;        // +0x00 (= 3)
    int32_t     _pad0;             // +0x04
    void*       UserId;            // +0x08 (EOS_EpicAccountId)
    const char* Country;           // +0x10
    const char* DisplayName;       // +0x18 (verified @ 0x008D4DCA)
    const char* PreferredLanguage; // +0x20
    const char* Nickname;          // +0x28
    const char* DisplayNameSanitized; // +0x30
};
static_assert(offsetof(EosUserInfo, DisplayName) == 0x18, "EOS_UserInfo::DisplayName offset mismatch");

struct alignas(8) EosEcomOwnershipCallbackInfo {
    int32_t  ResultCode;           // +0x00 (0 = EOS_Success)
    int32_t  _pad0;                // +0x04
    void*    ClientData;           // +0x08
    void*    LocalUserId;          // +0x10 (EOS_EpicAccountId)
    void*    ItemOwnership;        // +0x18
    uint32_t ItemOwnershipCount;   // +0x20 (verified @ 0x008AA581)
    uint32_t _pad1;                // +0x24
};
static_assert(offsetof(EosEcomOwnershipCallbackInfo, ItemOwnershipCount) == 0x20,
              "EOS_Ecom_QueryOwnershipCallbackInfo::ItemOwnershipCount offset mismatch");

struct alignas(8) EosEcomEntitlementsCallbackInfo {
    int32_t ResultCode;            // +0x00 (0 = EOS_Success)
    int32_t _pad0;                 // +0x04
    void*   ClientData;            // +0x08
    void*   LocalUserId;           // +0x10 (EOS_EpicAccountId)
};

// Delay-Load descriptor (PE32+ Data Directory index 13)
struct ImgDelayDescr {
    uint32_t grAttrs;
    uint32_t rvaDLLName;
    uint32_t rvaHmod;
    uint32_t rvaIAT;
    uint32_t rvaINT;
    uint32_t rvaBoundIAT;
    uint32_t rvaUnloadIAT;
    uint32_t dwTimeStamp;
};
static_assert(sizeof(ImgDelayDescr) == 32, "ImgDelayDescr must be 32 bytes");

using FnEosPlatformTick    = void(*)(void* handle);
using FnEosIdFromString    = void*(*)(const char* idStr);
using FnEosReleasePtr      = void(*)(void* ptr);

CRITICAL_SECTION g_lock{};
bool             g_lockInit      = false;
bool             g_initialized   = false;
bool             g_isEpicMode    = false;

wchar_t          g_logPath[MAX_PATH] = {};
char             g_puidStr[64]       = "00020000000000000000000000000001";
char             g_eaidStr[64]       = "00010000000000000000000000000001";
char             g_displayName[128]  = "OfflinePlayer";

FnEosPlatformTick g_origEosPlatformTick       = nullptr;
FnEosIdFromString g_fnProductUserIdFromString = nullptr;
FnEosIdFromString g_fnEpicAccountIdFromString = nullptr;
FnEosReleasePtr   g_origAuthTokenRelease      = nullptr;
FnEosReleasePtr   g_origUserInfoRelease       = nullptr;

alignas(16) uint8_t g_fakeAcHandleBuf[32]   = { 0x41, 0x43 };
alignas(16) uint8_t g_fallbackPuidBuf[32]   = { 0x50, 0x55 };
alignas(16) uint8_t g_fallbackEaidBuf[32]   = { 0x45, 0x41 };

void*            g_fakeProductUserId = nullptr;
void*            g_fakeEpicAccountId = nullptr;
bool             g_idsResolved       = false;

EosAuthToken     g_fakeAuthToken{};
EosUserInfo      g_fakeUserInfo{};

PendingCallback  g_pending[kMaxPendingCallbacks]{};
size_t           g_pendingCount = 0;

volatile LONG    g_winHttpBlockedCount = 0;
volatile LONG    g_tickLoggedFirst     = 0;
volatile LONG    g_acStubCalls         = 0;

// ---------------------------------------------------------------------------
// UTF-16 safe logging to HLLBotFix\offline_launcher.log
// ---------------------------------------------------------------------------
void ShimLog(const char* fmt, ...) {
    if (g_logPath[0] == L'\0') return;
    char body[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[640];
    int len = std::snprintf(line, sizeof(line),
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [OfflineShim] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);
    if (len <= 0) return;
    if (static_cast<size_t>(len) >= sizeof(line)) len = static_cast<int>(sizeof(line) - 1);

    if (g_lockInit) EnterCriticalSection(&g_lock);
    HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line, static_cast<DWORD>(len), &written, nullptr);
        CloseHandle(h);
    }
    if (g_lockInit) LeaveCriticalSection(&g_lock);
}

void EnsureFakeIds() {
    if (g_idsResolved) return;
    if (g_lockInit) EnterCriticalSection(&g_lock);
    if (!g_idsResolved) {
        if (g_fnProductUserIdFromString) {
            g_fakeProductUserId = g_fnProductUserIdFromString(g_puidStr);
        }
        if (!g_fakeProductUserId) g_fakeProductUserId = g_fallbackPuidBuf;

        if (g_fnEpicAccountIdFromString) {
            g_fakeEpicAccountId = g_fnEpicAccountIdFromString(g_eaidStr);
        }
        if (!g_fakeEpicAccountId) g_fakeEpicAccountId = g_fallbackEaidBuf;

        g_fakeAuthToken.ApiVersion       = 2;
        g_fakeAuthToken.App              = "HLL";
        g_fakeAuthToken.ClientId         = "offline";
        g_fakeAuthToken.AccountId        = g_fakeEpicAccountId;
        g_fakeAuthToken.AccessToken      = "eyJhbGciOiJub25lIn0.eyJzdWIiOiJsb2NhbG9mZmxpbmUifQ.offline";
        g_fakeAuthToken.ExpiresIn        = 86400.0;
        g_fakeAuthToken.ExpiresAt        = "2099-01-01T00:00:00.000Z";
        g_fakeAuthToken.AuthType         = 0;
        g_fakeAuthToken.RefreshToken     = "offline_refresh";
        g_fakeAuthToken.RefreshExpiresIn = 86400.0;
        g_fakeAuthToken.RefreshExpiresAt = "2099-01-01T00:00:00.000Z";

        g_fakeUserInfo.ApiVersion           = 3;
        g_fakeUserInfo.UserId               = g_fakeEpicAccountId;
        g_fakeUserInfo.Country              = "US";
        g_fakeUserInfo.DisplayName          = g_displayName;
        g_fakeUserInfo.PreferredLanguage    = "en";
        g_fakeUserInfo.Nickname             = g_displayName;
        g_fakeUserInfo.DisplayNameSanitized = g_displayName;

        g_idsResolved = true;
        ShimLog("Resolved local EOS IDs: PUID=%s (0x%p) EAID=%s (0x%p) name=%s epicMode=%d",
            g_puidStr, g_fakeProductUserId, g_eaidStr, g_fakeEpicAccountId,
            g_displayName, g_isEpicMode ? 1 : 0);
    }
    if (g_lockInit) LeaveCriticalSection(&g_lock);
}

void QueueCallback(PendingKind kind, FnEosCallback fn, void* clientData, void* targetId = nullptr) {
    if (!fn) return;
    if (g_lockInit) EnterCriticalSection(&g_lock);
    if (g_pendingCount < kMaxPendingCallbacks) {
        g_pending[g_pendingCount++] = PendingCallback{ kind, fn, clientData, targetId };
    }
    if (g_lockInit) LeaveCriticalSection(&g_lock);
}

void FlushPendingCallbacks() {
    PendingCallback local[kMaxPendingCallbacks];
    size_t count = 0;

    if (g_lockInit) EnterCriticalSection(&g_lock);
    if (g_pendingCount > 0) {
        count = g_pendingCount;
        std::memcpy(local, g_pending, count * sizeof(PendingCallback));
        g_pendingCount = 0;
    }
    if (g_lockInit) LeaveCriticalSection(&g_lock);

    if (count == 0) return;
    EnsureFakeIds();

    for (size_t i = 0; i < count; ++i) {
        const PendingCallback& cb = local[i];
        if (!cb.fn) continue;
        switch (cb.kind) {
            case PendingKind::AuthLogin: {
                EosAuthLoginCallbackInfo info{};
                info.ResultCode        = 0;
                info.ClientData        = cb.clientData;
                info.LocalUserId       = g_fakeEpicAccountId;
                info.SelectedAccountId = g_fakeEpicAccountId;
                ShimLog("Firing EOS_Auth_Login completion (0x%p, EAID=0x%p)",
                    reinterpret_cast<void*>(cb.fn), g_fakeEpicAccountId);
                cb.fn(&info);
                break;
            }
            case PendingKind::ConnectLogin:
            case PendingKind::ConnectCreateUser: {
                EosConnectLoginCallbackInfo info{};
                info.ResultCode  = 0;
                info.ClientData  = cb.clientData;
                info.LocalUserId = g_fakeProductUserId;
                ShimLog("Firing %s completion (0x%p, PUID=0x%p)",
                    cb.kind == PendingKind::ConnectLogin ? "EOS_Connect_Login" : "EOS_Connect_CreateUser",
                    reinterpret_cast<void*>(cb.fn), g_fakeProductUserId);
                cb.fn(&info);
                break;
            }
            case PendingKind::UserInfoQuery: {
                EosUserInfoQueryCallbackInfo info{};
                info.ResultCode   = 0;
                info.ClientData   = cb.clientData;
                info.LocalUserId  = g_fakeEpicAccountId;
                info.TargetUserId = cb.targetId ? cb.targetId : g_fakeEpicAccountId;
                ShimLog("Firing EOS_UserInfo_QueryUserInfo completion (0x%p)",
                    reinterpret_cast<void*>(cb.fn));
                cb.fn(&info);
                break;
            }
            case PendingKind::EcomOwnership: {
                EosEcomOwnershipCallbackInfo info{};
                info.ResultCode         = 0;
                info.ClientData         = cb.clientData;
                info.LocalUserId        = g_fakeEpicAccountId;
                info.ItemOwnership      = nullptr;
                info.ItemOwnershipCount = 0;
                ShimLog("Firing EOS_Ecom_QueryOwnership completion (0x%p)",
                    reinterpret_cast<void*>(cb.fn));
                cb.fn(&info);
                break;
            }
            case PendingKind::EcomEntitlements: {
                EosEcomEntitlementsCallbackInfo info{};
                info.ResultCode  = 0;
                info.ClientData  = cb.clientData;
                info.LocalUserId = g_fakeEpicAccountId;
                ShimLog("Firing EOS_Ecom_QueryEntitlements completion (0x%p)",
                    reinterpret_cast<void*>(cb.fn));
                cb.fn(&info);
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// WinHTTP Hook (process-wide outbound HTTP isolation)
// ---------------------------------------------------------------------------
BOOL WINAPI Hook_WinHttpSendRequest(
    void* /*hRequest*/, const wchar_t* /*lpszHeaders*/, DWORD /*dwHeadersLength*/,
    void* /*lpOptional*/, DWORD /*dwOptionalLength*/, DWORD /*dwTotalLength*/,
    uintptr_t /*dwContext*/) {
    const LONG n = InterlockedIncrement(&g_winHttpBlockedCount);
    if (n <= 5) {
        ShimLog("WinHttpSendRequest blocked (#%ld)", n);
    }
    SetLastError(12029); // ERROR_WINHTTP_CANNOT_CONNECT
    return FALSE;
}

// ---------------------------------------------------------------------------
// EOS Hooks
// ---------------------------------------------------------------------------
void Hook_EOS_Platform_Tick(void* handle) {
    if (InterlockedCompareExchange(&g_tickLoggedFirst, 1, 0) == 0) {
        ShimLog("EOS_Platform_Tick first call (handle=0x%p)", handle);
    }
    if (g_origEosPlatformTick) {
        g_origEosPlatformTick(handle);
    }
    FlushPendingCallbacks();
}

void* Hook_EOS_Platform_GetAntiCheatClientInterface(void* /*handle*/) {
    const LONG n = InterlockedIncrement(&g_acStubCalls);
    if (n <= 3) {
        ShimLog("EOS_Platform_GetAntiCheatClientInterface -> fake handle 0x%p (#%ld)",
            g_fakeAcHandleBuf, n);
    }
    return g_fakeAcHandleBuf;
}

int32_t  Hook_EOS_AcReturnZero()   { return 0; }
void     Hook_EOS_AcReturnVoid()   {}
uint64_t Hook_EOS_AcReturnOne()    { return 1ULL; }

void Hook_EOS_Auth_Login(void* /*handle*/, const void* /*options*/,
                         void* clientData, FnEosCallback completion) {
    if (!g_isEpicMode) {
        ShimLog("EOS_Auth_Login suppressed on Steam mode (completion=0x%p)",
            reinterpret_cast<void*>(completion));
        return;
    }
    EnsureFakeIds();
    ShimLog("EOS_Auth_Login intercepted on Epic mode -> queueing success (completion=0x%p)",
        reinterpret_cast<void*>(completion));
    QueueCallback(PendingKind::AuthLogin, completion, clientData);
}

int32_t Hook_EOS_Auth_GetLoginStatus(void* /*handle*/, void* /*localUserId*/) {
    return g_isEpicMode ? 2 : 0; // EOS_LS_LoggedIn (2) on Epic
}

int32_t Hook_EOS_Auth_CopyUserAuthToken(void* /*handle*/, const void* /*options*/,
                                        void* /*localUserId*/, EosAuthToken** outToken) {
    if (!g_isEpicMode || !outToken) return 18; // EOS_NotFound
    EnsureFakeIds();
    *outToken = &g_fakeAuthToken;
    ShimLog("EOS_Auth_CopyUserAuthToken -> static local token (0x%p)", *outToken);
    return 0; // EOS_Success
}

void Hook_EOS_Auth_Token_Release(void* token) {
    if (!token || token == &g_fakeAuthToken) return;
    if (g_origAuthTokenRelease) g_origAuthTokenRelease(token);
}

int32_t Hook_EOS_Auth_GetLoggedInAccountsCount(void* /*handle*/) {
    return g_isEpicMode ? 1 : 0;
}

void* Hook_EOS_Auth_GetLoggedInAccountByIndex(void* /*handle*/, int32_t index) {
    if (!g_isEpicMode || index != 0) return nullptr;
    EnsureFakeIds();
    return g_fakeEpicAccountId;
}

void Hook_EOS_Connect_Login(void* /*handle*/, const void* /*options*/,
                            void* clientData, FnEosCallback completion) {
    EnsureFakeIds();
    ShimLog("EOS_Connect_Login intercepted -> queueing success (completion=0x%p)",
        reinterpret_cast<void*>(completion));
    QueueCallback(PendingKind::ConnectLogin, completion, clientData);
}

void Hook_EOS_Connect_CreateUser(void* /*handle*/, const void* /*options*/,
                                 void* clientData, FnEosCallback completion) {
    if (!g_isEpicMode) {
        ShimLog("EOS_Connect_CreateUser suppressed on Steam mode");
        return;
    }
    EnsureFakeIds();
    ShimLog("EOS_Connect_CreateUser intercepted on Epic -> queueing success");
    QueueCallback(PendingKind::ConnectCreateUser, completion, clientData);
}

void Hook_EOS_UserInfo_QueryUserInfo(void* /*handle*/, const void* options,
                                     void* clientData, FnEosCallback completion) {
    if (!g_isEpicMode) return;
    EnsureFakeIds();
    void* targetId = g_fakeEpicAccountId;
    if (options) {
        // EOS_UserInfo_QueryUserInfoOptions: +0x00 ApiVersion, +0x08 LocalUserId, +0x10 TargetUserId
        void* optTarget = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(options) + 0x10);
        if (optTarget) targetId = optTarget;
    }
    QueueCallback(PendingKind::UserInfoQuery, completion, clientData, targetId);
}

int32_t Hook_EOS_UserInfo_CopyUserInfo(void* /*handle*/, const void* /*options*/,
                                       EosUserInfo** outUserInfo) {
    if (!g_isEpicMode || !outUserInfo) return 18;
    EnsureFakeIds();
    *outUserInfo = &g_fakeUserInfo;
    return 0;
}

void Hook_EOS_UserInfo_Release(void* userInfo) {
    if (!userInfo || userInfo == &g_fakeUserInfo) return;
    if (g_origUserInfoRelease) g_origUserInfoRelease(userInfo);
}

void Hook_EOS_Ecom_QueryOwnership(void* /*handle*/, const void* /*options*/,
                                  void* clientData, FnEosCallback completion) {
    if (!g_isEpicMode) return;
    EnsureFakeIds();
    QueueCallback(PendingKind::EcomOwnership, completion, clientData);
}

void Hook_EOS_Ecom_QueryEntitlements(void* /*handle*/, const void* /*options*/,
                                     void* clientData, FnEosCallback completion) {
    if (!g_isEpicMode) return;
    EnsureFakeIds();
    QueueCallback(PendingKind::EcomEntitlements, completion, clientData);
}

void* LookupEosHook(const char* name) {
    if (!name) return nullptr;
    if (std::strcmp(name, "EOS_Platform_Tick") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Platform_Tick);
    if (std::strcmp(name, "EOS_Platform_GetAntiCheatClientInterface") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Platform_GetAntiCheatClientInterface);
    if (std::strcmp(name, "EOS_Auth_Login") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_Login);
    if (std::strcmp(name, "EOS_Auth_GetLoginStatus") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_GetLoginStatus);
    if (std::strcmp(name, "EOS_Auth_CopyUserAuthToken") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_CopyUserAuthToken);
    if (std::strcmp(name, "EOS_Auth_Token_Release") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_Token_Release);
    if (std::strcmp(name, "EOS_Auth_GetLoggedInAccountsCount") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_GetLoggedInAccountsCount);
    if (std::strcmp(name, "EOS_Auth_GetLoggedInAccountByIndex") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Auth_GetLoggedInAccountByIndex);
    if (std::strcmp(name, "EOS_Connect_Login") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Connect_Login);
    if (std::strcmp(name, "EOS_Connect_CreateUser") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Connect_CreateUser);
    if (std::strcmp(name, "EOS_UserInfo_QueryUserInfo") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_UserInfo_QueryUserInfo);
    if (std::strcmp(name, "EOS_UserInfo_CopyUserInfo") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_UserInfo_CopyUserInfo);
    if (std::strcmp(name, "EOS_UserInfo_Release") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_UserInfo_Release);
    if (std::strcmp(name, "EOS_Ecom_QueryOwnership") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Ecom_QueryOwnership);
    if (std::strcmp(name, "EOS_Ecom_QueryEntitlements") == 0)
        return reinterpret_cast<void*>(&Hook_EOS_Ecom_QueryEntitlements);

    // All EOS_AntiCheatClient_* stubs
    if (std::strncmp(name, "EOS_AntiCheatClient_", 20) == 0) {
        const char* sub = name + 20;
        if (std::strncmp(sub, "AddNotify", 9) == 0)
            return reinterpret_cast<void*>(&Hook_EOS_AcReturnOne);
        if (std::strncmp(sub, "RemoveNotify", 12) == 0)
            return reinterpret_cast<void*>(&Hook_EOS_AcReturnVoid);
        return reinterpret_cast<void*>(&Hook_EOS_AcReturnZero);
    }
    return nullptr;
}

bool WriteAbsJump14(void* targetFn, void* replacement) {
    if (!targetFn || !replacement) return false;
    DWORD oldProt = 0;
    if (!VirtualProtect(targetFn, 14, PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    uint8_t jmp[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
    const uint64_t dst = reinterpret_cast<uint64_t>(replacement);
    std::memcpy(jmp + 6, &dst, sizeof(dst));
    std::memcpy(targetFn, jmp, sizeof(jmp));
    DWORD dummy = 0;
    VirtualProtect(targetFn, 14, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), targetFn, 14);
    return true;
}

bool InstallWinHttpBlock() {
    HMODULE hWinHttp = GetModuleHandleW(L"winhttp.dll");
    if (!hWinHttp) hWinHttp = LoadLibraryW(L"winhttp.dll");
    if (!hWinHttp) {
        ShimLog("WARNING: winhttp.dll could not be loaded (err=%lu)", GetLastError());
        return false;
    }
    void* pSend = reinterpret_cast<void*>(GetProcAddress(hWinHttp, "WinHttpSendRequest"));
    if (!pSend) {
        ShimLog("WARNING: WinHttpSendRequest export not found");
        return false;
    }
    const bool ok = WriteAbsJump14(pSend, reinterpret_cast<void*>(&Hook_WinHttpSendRequest));
    ShimLog("WinHttpSendRequest process-wide block: %s (addr=0x%p)", ok ? "OK" : "FAIL", pSend);
    return ok;
}

bool PrebindEosDelayLoadIat() {
    HMODULE hExe = GetModuleHandleW(nullptr);
    if (!hExe) return false;

    const auto exeBase = reinterpret_cast<uintptr_t>(hExe);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(exeBase);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(exeBase + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
    if (dir.VirtualAddress == 0 || dir.Size < sizeof(ImgDelayDescr)) {
        ShimLog("ERROR: No delay-import directory found in game EXE");
        return false;
    }

    // Load EOSSDK-Win64-Shipping.dll from the game EXE's own directory first (Chinese path safe!)
    wchar_t eosPath[MAX_PATH] = {};
    HMODULE hEos = GetModuleHandleW(L"EOSSDK-Win64-Shipping.dll");
    if (!hEos) {
        if (GetModuleFileNameW(hExe, eosPath, MAX_PATH) > 0) {
            wchar_t* slash = std::wcsrchr(eosPath, L'\\');
            if (slash) {
                *(slash + 1) = L'\0';
                std::wcsncat(eosPath, L"EOSSDK-Win64-Shipping.dll", MAX_PATH - std::wcslen(eosPath) - 1);
                hEos = LoadLibraryW(eosPath);
            }
        }
        if (!hEos) hEos = LoadLibraryW(L"EOSSDK-Win64-Shipping.dll");
    }
    if (!hEos) {
        ShimLog("ERROR: Failed to load EOSSDK-Win64-Shipping.dll (err=%lu)", GetLastError());
        return false;
    }

    g_origEosPlatformTick       = reinterpret_cast<FnEosPlatformTick>(reinterpret_cast<void*>(GetProcAddress(hEos, "EOS_Platform_Tick")));
    g_fnProductUserIdFromString = reinterpret_cast<FnEosIdFromString>(reinterpret_cast<void*>(GetProcAddress(hEos, "EOS_ProductUserId_FromString")));
    g_fnEpicAccountIdFromString = reinterpret_cast<FnEosIdFromString>(reinterpret_cast<void*>(GetProcAddress(hEos, "EOS_EpicAccountId_FromString")));
    g_origAuthTokenRelease      = reinterpret_cast<FnEosReleasePtr>(reinterpret_cast<void*>(GetProcAddress(hEos, "EOS_Auth_Token_Release")));
    g_origUserInfoRelease       = reinterpret_cast<FnEosReleasePtr>(reinterpret_cast<void*>(GetProcAddress(hEos, "EOS_UserInfo_Release")));

    const auto* desc = reinterpret_cast<const ImgDelayDescr*>(exeBase + dir.VirtualAddress);
    int totalBound = 0;
    int totalHooked = 0;
    bool foundEos = false;

    for (; desc->rvaDLLName != 0; ++desc) {
        const char* dllName = reinterpret_cast<const char*>(exeBase + desc->rvaDLLName);
        if (_stricmp(dllName, "EOSSDK-Win64-Shipping.dll") != 0) continue;
        foundEos = true;

        // Mark delay-load module handle populated so __delayLoadHelper2 is never triggered
        if (desc->rvaHmod != 0) {
            auto* hmodSlot = reinterpret_cast<HMODULE*>(exeBase + desc->rvaHmod);
            DWORD oldProt = 0;
            if (VirtualProtect(hmodSlot, sizeof(HMODULE), PAGE_READWRITE, &oldProt)) {
                *hmodSlot = hEos;
                DWORD dummy = 0;
                VirtualProtect(hmodSlot, sizeof(HMODULE), oldProt, &dummy);
            }
        }

        const auto* nameTable = reinterpret_cast<const uint64_t*>(exeBase + desc->rvaINT);
        auto*       iatTable  = reinterpret_cast<void**>(exeBase + desc->rvaIAT);

        for (size_t i = 0; nameTable[i] != 0; ++i) {
            if ((nameTable[i] & (1ULL << 63)) != 0) continue; // ordinal import
            const char* fnName = reinterpret_cast<const char*>(exeBase + (nameTable[i] & 0x7FFFFFFFULL) + 2);
            void* hookFn = LookupEosHook(fnName);
            void* target = hookFn ? hookFn : reinterpret_cast<void*>(GetProcAddress(hEos, fnName));
            if (!target) continue;

            DWORD oldProt = 0;
            if (VirtualProtect(&iatTable[i], sizeof(void*), PAGE_READWRITE, &oldProt)) {
                iatTable[i] = target;
                DWORD dummy = 0;
                VirtualProtect(&iatTable[i], sizeof(void*), oldProt, &dummy);
                ++totalBound;
                if (hookFn) ++totalHooked;
            }
        }
        break;
    }

    ShimLog("EOS Delay-Load IAT pre-bind: found=%d bound=%d hooked=%d eosBase=0x%p",
        foundEos ? 1 : 0, totalBound, totalHooked, reinterpret_cast<void*>(hEos));
    return foundEos && totalHooked > 0;
}

bool             g_allowMultiInst = false;
using FnCreateMutexW   = HANDLE(WINAPI*)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR);
using FnCreateMutexExW = HANDLE(WINAPI*)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
FnCreateMutexW            g_origCreateMutexW   = nullptr;
FnCreateMutexExW          g_origCreateMutexExW = nullptr;
volatile LONG             g_mutexLogCount      = 0;

bool ShouldNamespaceMutex(const wchar_t* name) {
    if (!name || !name[0]) return false;
    // Namespace UE4 / HLL single-instance named mutexes when HLL_ALLOW_MULTI=1 (local LAN/PvE multi-instance)
    wchar_t low[256] = {};
    for (size_t i = 0; i < 255 && name[i]; ++i) {
        wchar_t c = name[i];
        low[i] = (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c + 32) : c;
    }
    return (std::wcsstr(low, L"unreal") != nullptr ||
            std::wcsstr(low, L"ue4") != nullptr ||
            std::wcsstr(low, L"hll") != nullptr ||
            std::wcsstr(low, L"hellletloose") != nullptr ||
            std::wcsstr(low, L"instance") != nullptr);
}

HANDLE WINAPI Hook_CreateMutexW(LPSECURITY_ATTRIBUTES lpAttr, BOOL bInitialOwner, LPCWSTR lpName) {
    auto fn = g_origCreateMutexW ? g_origCreateMutexW : &CreateMutexW;
    if (g_allowMultiInst && lpName && lpName[0]) {
        const LONG n = InterlockedIncrement(&g_mutexLogCount);
        const bool renamed = ShouldNamespaceMutex(lpName);
        if (n <= 12) {
            char utf[256] = {};
            WideCharToMultiByte(CP_UTF8, 0, lpName, -1, utf, sizeof(utf) - 1, nullptr, nullptr);
            ShimLog("CreateMutexW name='%s' renamed=%d", utf, renamed ? 1 : 0);
        }
        if (renamed) {
            wchar_t uniq[320] = {};
            std::swprintf(uniq, 320, L"%ls_P%lu", lpName, GetCurrentProcessId());
            return fn(lpAttr, bInitialOwner, uniq);
        }
    }
    return fn(lpAttr, bInitialOwner, lpName);
}

HANDLE WINAPI Hook_CreateMutexExW(LPSECURITY_ATTRIBUTES lpAttr, LPCWSTR lpName, DWORD dwFlags, DWORD dwAccess) {
    if (!g_origCreateMutexExW) return nullptr;
    if (g_allowMultiInst && lpName && lpName[0]) {
        const LONG n = InterlockedIncrement(&g_mutexLogCount);
        const bool renamed = ShouldNamespaceMutex(lpName);
        if (n <= 12) {
            char utf[256] = {};
            WideCharToMultiByte(CP_UTF8, 0, lpName, -1, utf, sizeof(utf) - 1, nullptr, nullptr);
            ShimLog("CreateMutexExW name='%s' renamed=%d", utf, renamed ? 1 : 0);
        }
        if (renamed) {
            wchar_t uniq[320] = {};
            std::swprintf(uniq, 320, L"%ls_P%lu", lpName, GetCurrentProcessId());
            return g_origCreateMutexExW(lpAttr, uniq, dwFlags, dwAccess);
        }
    }
    return g_origCreateMutexExW(lpAttr, lpName, dwFlags, dwAccess);
}

bool InstallMultiInstanceMutexHook() {
    if (!g_allowMultiInst) return true;
    HMODULE hExe = GetModuleHandleW(nullptr);
    if (!hExe) return false;
    auto* base = reinterpret_cast<uint8_t*>(hExe);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0 || dir.Size == 0) return false;

    int hooked = 0;
    const auto* imp = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; imp->Name != 0; ++imp) {
        const char* dll = reinterpret_cast<const char*>(base + imp->Name);
        if (_stricmp(dll, "KERNEL32.dll") != 0 && _stricmp(dll, "API-MS-WIN-CORE-SYNCH-L1-1-0.dll") != 0) continue;
        const auto* origFirst = reinterpret_cast<const uint64_t*>(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        auto*       first     = reinterpret_cast<void**>(base + imp->FirstThunk);
        for (size_t i = 0; origFirst[i] != 0; ++i) {
            if ((origFirst[i] & (1ULL << 63)) != 0) continue;
            const char* fnName = reinterpret_cast<const char*>(base + (origFirst[i] & 0x7FFFFFFFULL) + 2);
            void* replacement = nullptr;
            if (std::strcmp(fnName, "CreateMutexW") == 0) {
                g_origCreateMutexW = reinterpret_cast<FnCreateMutexW>(first[i]);
                replacement = reinterpret_cast<void*>(&Hook_CreateMutexW);
            } else if (std::strcmp(fnName, "CreateMutexExW") == 0) {
                g_origCreateMutexExW = reinterpret_cast<FnCreateMutexExW>(first[i]);
                replacement = reinterpret_cast<void*>(&Hook_CreateMutexExW);
            }
            if (replacement) {
                DWORD oldProt = 0;
                if (VirtualProtect(&first[i], sizeof(void*), PAGE_READWRITE, &oldProt)) {
                    first[i] = replacement;
                    DWORD dummy = 0;
                    VirtualProtect(&first[i], sizeof(void*), oldProt, &dummy);
                    ++hooked;
                }
            }
        }
    }
    ShimLog("Multi-instance CreateMutex IAT hook: hooked=%d", hooked);
    return hooked > 0;
}

void ReadEnvConfig() {
    wchar_t bufW[MAX_PATH] = {};
    if (GetEnvironmentVariableW(L"HLL_ALLOW_MULTI", bufW, 16) > 0 && bufW[0] == L'1') {
        g_allowMultiInst = true;
    }
    if (GetEnvironmentVariableW(L"HLL_OFFLINE_LOG", bufW, MAX_PATH) > 0) {
        std::wcsncpy(g_logPath, bufW, MAX_PATH - 1);
        g_logPath[MAX_PATH - 1] = L'\0';
    } else {
        HMODULE hExe = GetModuleHandleW(nullptr);
        if (GetModuleFileNameW(hExe, bufW, MAX_PATH) > 0) {
            wchar_t* slash = std::wcsrchr(bufW, L'\\');
            if (slash) {
                *slash = L'\0';
                std::swprintf(g_logPath, MAX_PATH, L"%ls\\ue4ss\\Mods\\HLLBotFix\\offline_launcher.log", bufW);
            }
        }
    }

    char bufA[128] = {};
    if (GetEnvironmentVariableA("HLL_OFFLINE_PLATFORM", bufA, sizeof(bufA)) > 0) {
        g_isEpicMode = (_stricmp(bufA, "epic") == 0);
    } else {
        // Fallback auto-detect by executable filename
        wchar_t exeName[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, exeName, MAX_PATH) > 0) {
            g_isEpicMode = (std::wcsstr(exeName, L"HLLEpicGamesStore") != nullptr);
        }
    }

    if (GetEnvironmentVariableA("HLL_OFFLINE_PUID", bufA, sizeof(bufA)) == 32) {
        std::memcpy(g_puidStr, bufA, 33);
    }
    if (GetEnvironmentVariableA("HLL_OFFLINE_EAID", bufA, sizeof(bufA)) == 32) {
        std::memcpy(g_eaidStr, bufA, 33);
    }
    wchar_t nameW[128] = {};
    if (GetEnvironmentVariableW(L"HLL_OFFLINE_NAME", nameW, 128) > 0) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, nameW, -1, g_displayName, sizeof(g_displayName), nullptr, nullptr);
        if (n <= 1) std::strncpy(g_displayName, "OfflinePlayer", sizeof(g_displayName) - 1);
    }
}

} // namespace

extern "C" __declspec(dllexport) DWORD WINAPI HLLOfflineShimInit(LPVOID /*unused*/) {
    if (g_initialized) return 1;
    if (!g_lockInit) {
        InitializeCriticalSection(&g_lock);
        g_lockInit = true;
    }
    ReadEnvConfig();
    ShimLog("HLLOfflineShimInit start (pid=%lu platform=%s puid=%s)",
        GetCurrentProcessId(), g_isEpicMode ? "epic" : "steam", g_puidStr);

    const bool httpOk  = InstallWinHttpBlock();
    const bool eosOk   = PrebindEosDelayLoadIat();
    const bool multiOk = InstallMultiInstanceMutexHook();
    g_initialized = true;
    ShimLog("HLLOfflineShimInit done (httpOk=%d eosOk=%d multiOk=%d)",
        httpOk ? 1 : 0, eosOk ? 1 : 0, multiOk ? 1 : 0);
    return (httpOk && eosOk) ? 1u : 0u;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID /*lpvReserved*/) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (g_lockInit) {
            DeleteCriticalSection(&g_lock);
            g_lockInit = false;
        }
    }
    return TRUE;
}
