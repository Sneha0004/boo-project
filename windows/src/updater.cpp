#include "updater.h"
#include "profile.h"
#include <bcrypt.h>
#include <memory>
#include <winhttp.h>

static std::wstring ownPath() {
    std::wstring s(32768, 0);
    s.resize(GetModuleFileNameW(nullptr, s.data(), DWORD(s.size())));
    return s;
}

/// Everything at this address, or nothing if it didn't work.
static std::string fetch(const std::string &address, size_t most) {
    std::wstring url(address.begin(), address.end()), host(300, 0), path(600, 0);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof parts;
    parts.lpszHostName = host.data();
    parts.dwHostNameLength = DWORD(host.size());
    parts.lpszUrlPath = path.data();
    parts.dwUrlPathLength = DWORD(path.size());
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts)) return {};
    std::string data;
    HINTERNET session = WinHttpOpen(L"Boo", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    HINTERNET connection = session ? WinHttpConnect(session, host.c_str(), parts.nPort, 0) : nullptr;
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, nullptr, nullptr,
                                                        parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    bool good = false;
    if (request) {
        WinHttpSetTimeouts(request, 15000, 15000, 30000, 30000);
        // GitHub sends us on to where it keeps the files. Never from a safe line to an open one.
        DWORD safely = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP, off = WINHTTP_DISABLE_AUTHENTICATION, status = 0, size = sizeof status;
        WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &safely, sizeof safely);
        WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
        good = WinHttpSendRequest(request, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr) &&
               WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr) && status == 200;
        char buffer[16384];
        for (DWORD n = 1; good && n;) {
            good = WinHttpReadData(request, buffer, sizeof buffer, &n) && data.size() + n <= most;
            if (good) data.append(buffer, n);
        }
    }
    for (HINTERNET h : {request, connection, session}) if (h) WinHttpCloseHandle(h);
    return good ? data : std::string();
}

static std::string sha256(const std::string &data) {
    BYTE sum[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<BYTE *>(const_cast<char *>(data.data())), ULONG(data.size()), sum, sizeof sum) != 0) return {};
    std::string s;
    for (BYTE b : sum) { s += "0123456789abcdef"[b >> 4]; s += "0123456789abcdef"[b & 15]; }
    return s;
}

static bool write(const std::wstring &path, const std::string &data) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(f, data.data(), DWORD(data.size()), &n, nullptr) && n == data.size() && FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}

namespace {
struct Job { HWND receiver; UINT message; std::string page; };

UpdateNews look(const Job &job) {
    std::string json = fetch(job.page + updateOffer, 64 * 1024);
    if (json.empty()) return UpdateNews::unreachable;
    Update u;
    if (!Update::read(json, "windows", u)) return UpdateNews::broken;
    if (u.version <= booVersion) return UpdateNews::newest;
    PostMessageW(job.receiver, job.message, WPARAM(UpdateNews::getting), 0);
    std::string app = fetch(job.page + u.path, 50u << 20);
    if (app.empty()) return UpdateNews::unreachable;
    if (sha256(app) != u.sha256 || !app.starts_with("MZ")) return UpdateNews::broken;
    return write(ownPath() + L".new", app) ? UpdateNews::done : UpdateNews::stuck;
}
}

void Updater::start(HWND receiver, UINT message) {
    if (busy) return;
    busy = true;
    HANDLE thread = CreateThread(nullptr, 0, [](void *p) -> DWORD {
        std::unique_ptr<Job> job(static_cast<Job *>(p));
        UpdateNews news = look(*job);
        PostMessageW(job->receiver, job->message, WPARAM(news), 0);
        return 0;
    }, new Job{receiver, message, page}, 0, nullptr);
    if (thread) CloseHandle(thread);
    else busy = false;
}

bool Updater::swap() {
    // A running program can't be overwritten, but it can be renamed.
    std::wstring path = ownPath(), fresh = path + L".new", old = path + L".old";
    DeleteFileW(old.c_str());
    if (!MoveFileExW(path.c_str(), old.c_str(), 0)) return false;
    STARTUPINFOW how{sizeof how};
    PROCESS_INFORMATION started{};
    std::wstring line = L"\"" + path + L"\" --updated " + std::to_wstring(GetCurrentProcessId());
    if (!Profile::name.empty()) line += L" --profile \"" + Profile::name + L"\"";
    if (MoveFileExW(fresh.c_str(), path.c_str(), 0) && CreateProcessW(path.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &started)) {
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
        return true;
    }
    MoveFileExW(old.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);     // as it was
    return false;
}

void Updater::arrive(DWORD oldProcess) {
    if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, oldProcess)) {
        WaitForSingleObject(p, 15000);
        CloseHandle(p);
    }
    std::wstring old = ownPath() + L".old";
    for (int i = 0; i < 20 && !DeleteFileW(old.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND; i++) Sleep(100);
}
