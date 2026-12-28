#include "settings.h"
#include "profile.h"
#include "speech.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <shlobj.h>

// MARK: Saving

std::wstring Profile::folder() {
    wchar_t *path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) result = std::wstring(path) + L"\\" + Profile::title();
    CoTaskMemFree(path);
    return result;
}

/// What follows "name": in our own flat JSON file, or null.
static const char *valueOf(const std::string &json, const char *name) {
    size_t at = json.find("\"" + std::string(name) + "\"");
    if (at == std::string::npos || (at = json.find(':', at)) == std::string::npos) return nullptr;
    at = json.find_first_not_of(" \t\r\n", at + 1);
    return at == std::string::npos ? nullptr : json.c_str() + at;
}

void Settings::load() {
    std::string json;
    if (FILE *f = _wfopen((Profile::folder() + L"\\settings.json").c_str(), L"rb")) {
        char buffer[4096];
        json.assign(buffer, fread(buffer, 1, sizeof buffer, f));
        fclose(f);
    }
    auto number = [&](const char *n, auto &v, double lo, double hi) {
        if (auto s = valueOf(json, n)) v = std::remove_reference_t<decltype(v)>(std::clamp(atof(s), lo, hi));
    };
    auto flag = [&](const char *n, bool &v) { if (auto s = valueOf(json, n)) v = *s == 't'; };
    auto point = [&](const char *n, std::optional<Point> &v) {
        Point p;
        auto s = valueOf(json, n);
        if (s && sscanf(s, "[%lf ,%lf", &p.x, &p.y) == 2 && std::fabs(p.x) < 1e6 && std::fabs(p.y) < 1e6) v = p;
    };
    number("scale", scale, 2, 4);
    number("weight", weight, 0.5, 3);
    number("sideArea", sideArea, 0.05, 0.5);
    number("sleepAfterMinutes", sleepAfterMinutes, 0, 1440);
    number("napMinutes", napMinutes, 0, 1440);
    number("sleepSeeThrough", sleepSeeThrough, 0, 0.8);
    flag("hidesInFullScreen", hidesInFullScreen);
    flag("follows", follows);
    flag("wanders", wanders);
    if (follows) wanders = false;                                // older versions could save both
    flag("cobwebs", cobwebs);
    flag("nudges", nudges);
    flag("seesInside", seesInside);
    auto word = [&](const char *n, std::string &v) {
        auto s = valueOf(json, n);
        if (s && *s == '"') if (auto end = strchr(s + 1, '"')) v.assign(s + 1, end);
    };
    word("neck", outfit[0]);
    word("eyes", outfit[1]);
    word("head", outfit[2]);
    word("dialogStyle", box);
    point("position", position);
    point("home", home);
}

void Settings::save() const {
    auto dir = Profile::folder();
    if (dir.empty()) return;
    CreateDirectoryW(dir.c_str(), nullptr);
    auto path = dir + L"\\settings.json", fresh = path + L".new";
    FILE *f = _wfopen(fresh.c_str(), L"wb");
    if (!f) return;
    auto yes = [](bool b) { return b ? "true" : "false"; };
    auto point = [](const std::optional<Point> &p) {
        char s[80] = "null";
        if (p) snprintf(s, sizeof s, "[%.2f, %.2f]", p->x, p->y);
        return std::string(s);
    };
    fprintf(f, "{\n  \"scale\": %d,\n  \"weight\": %.2f,\n  \"hidesInFullScreen\": %s,\n  \"follows\": %s,\n  \"wanders\": %s,\n"
               "  \"sideArea\": %.2f,\n  \"sleepAfterMinutes\": %d,\n  \"napMinutes\": %d,\n  \"sleepSeeThrough\": %.2f,\n"
               "  \"cobwebs\": %s,\n  \"nudges\": %s,\n  \"seesInside\": %s,\n"
               "  \"neck\": \"%s\",\n  \"eyes\": \"%s\",\n  \"head\": \"%s\",\n  \"dialogStyle\": \"%s\",\n  \"position\": %s,\n  \"home\": %s\n}\n",
            scale, weight, yes(hidesInFullScreen), yes(follows), yes(wanders), sideArea, sleepAfterMinutes, napMinutes,
            sleepSeeThrough, yes(cobwebs), yes(nudges), yes(seesInside), outfit[0].c_str(), outfit[1].c_str(), outfit[2].c_str(), box.c_str(), point(position).c_str(), point(home).c_str());
    bool ok = !ferror(f);
    if (fclose(f) == 0 && ok) MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}

// MARK: Open at login

static const wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t approvedKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

static std::wstring command() {
    wchar_t path[1024];
    DWORD n = GetModuleFileNameW(nullptr, path, 1024);
    return L"\"" + std::wstring(path, n) + L"\"" + (Profile::name.empty() ? L"" : L" --profile \"" + Profile::name + L"\"");
}

static bool writeCommand() {
    auto c = command();
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, Profile::title().c_str(), REG_SZ, c.c_str(), DWORD((c.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool OpenAtLogin::isOn() {
    if (RegGetValueW(HKEY_CURRENT_USER, runKey, Profile::title().c_str(), RRF_RT_REG_SZ, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return false;
    BYTE state[64];
    DWORD size = sizeof state;
    // Task Manager switches an entry off here, without removing it: odd means off.
    return RegGetValueW(HKEY_CURRENT_USER, approvedKey, Profile::title().c_str(), RRF_RT_REG_BINARY, nullptr, state, &size) != ERROR_SUCCESS ||
           size == 0 || !(state[0] & 1);
}

bool OpenAtLogin::set(bool on) {
    if (!on) return RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, Profile::title().c_str()) == ERROR_SUCCESS;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, approvedKey, Profile::title().c_str());
    return writeCommand();
}

void OpenAtLogin::repair() {
    if (RegGetValueW(HKEY_CURRENT_USER, runKey, Profile::title().c_str(), RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS) writeCommand();
}

// MARK: The box

static SettingValues valuesOf(const Settings &s, bool login) {
    return {double(s.scale), s.weight, double(s.hidesInFullScreen), double(login), double(s.follows), double(s.wanders), s.sideArea, double(s.sleepAfterMinutes),
            double(s.napMinutes), s.sleepSeeThrough, double(s.cobwebs), double(s.nudges), double(s.seesInside)};
}

void SettingsBox::open(Settings &s) {
    settings = &s;
    login = OpenAtLogin::isOn();
    if (window) { SetForegroundWindow(window); return; }
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = procedure;
    c.hInstance = GetModuleHandleW(nullptr);
    c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    c.lpszClassName = L"BooSettings";
    RegisterClassExW(&c);
    GetCursorPos(&mouse);
    before = GetForegroundWindow();
    window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c.lpszClassName, L"Boo Settings", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
    if (!window) return;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    moved();
}

void SettingsBox::close() {
    if (!window) return;
    if (unsaved) settings->save();
    if (GetForegroundWindow() == window && IsWindow(before)) SetForegroundWindow(before);     // back to what you were doing
    HWND old = window;
    window = before = nullptr;
    DestroyWindow(old);
    picture.clear();
    board = {};
    drawn = 0;
    shown = unsaved = pressedClose = false;
    moved();
}

void SettingsBox::follow(BoxStyle s, const RECT &b, const RECT &a, int size) {
    if (!window) return;
    auto box = [](const RECT &r) { return Area{int(r.left), int(r.top), int(r.right), int(r.bottom)}; };
    style = s;
    body = box(b);
    area = box(a);
    k = size;
    refresh();
    if (shown) return;
    shown = true;
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    SetForegroundWindow(window);
}

void SettingsBox::hide() {
    if (!shown) return;
    shown = false;
    ShowWindow(window, SW_HIDE);
}

void SettingsBox::refresh() {
    if (!window || !k) return;                                   // not placed yet
    board.follow(valuesOf(*settings, login), style, body, area, k, lettering);
    POINT place{board.x, board.y};
    if (board.version != drawn) {
        if (!picture.resize(board.art.w, board.art.h)) return;
        std::copy(board.art.p.begin(), board.art.p.end(), picture.bits);
        if (!picture.showIn(window, place, 255)) return;
        drawn = board.version;
    } else if (place.x != at.x || place.y != at.y) {
        SetWindowPos(window, nullptr, place.x, place.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    at = place;
}

void SettingsBox::take(std::optional<Board::Change> c) {
    if (c) {
        Settings &s = *settings;
        const double v = c->value;
        const bool on = v != 0;
        switch (c->what) {
        case Setting::size: s.scale = int(v); break;
        case Setting::weight: s.weight = v; break;
        case Setting::fullScreen: s.hidesInFullScreen = on; break;
        case Setting::login:
            if (!OpenAtLogin::set(on)) board.problem = "Windows didn't allow that.";
            login = OpenAtLogin::isOn();
            break;
        case Setting::follows: choose(s.follows, s.wanders, on); break;
        case Setting::wanders: choose(s.wanders, s.follows, on); break;
        case Setting::area: s.sideArea = v; break;
        case Setting::sleepAfter: s.sleepAfterMinutes = int(v); break;
        case Setting::nap: s.napMinutes = int(v); break;
        case Setting::seeThrough: s.sleepSeeThrough = v; break;
        case Setting::cobwebs: s.cobwebs = on; break;
        case Setting::nudges: s.nudges = on; break;
        case Setting::inside: s.seesInside = on; break;
        }
        unsaved = !c->done;
        if (c->done) s.save();
        changed();
    }
    refresh();
}

LRESULT CALLBACK SettingsBox::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<SettingsBox *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    return self && self->window == w ? self->handle(m, wp, lp) : DefWindowProcW(w, m, wp, lp);
}

/// Windows also says the mouse moved, or left, when only a window did. A mouse at rest must not take the line from the arrow keys.
bool SettingsBox::mouseMoved() {
    POINT p;
    if (!GetCursorPos(&p) || (p.x == mouse.x && p.y == mouse.y)) return false;
    mouse = p;
    return true;
}

LRESULT SettingsBox::handle(UINT m, WPARAM wp, LPARAM lp) {
    const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    switch (m) {
    case WM_LBUTTONDOWN:
        SetForegroundWindow(window);
        SetCapture(window);
        pressedClose = board.isOverClose(x, y);
        if (!pressedClose) take(board.press(x, y));
        return 0;
    case WM_MOUSEMOVE: {
        auto c = GetCapture() == window ? board.drag(x) : std::nullopt;
        if (mouseMoved()) {
            TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, window, 0};
            TrackMouseEvent(&e);
            board.hover(x, y);
        }
        take(c);
        return 0;
    }
    case WM_MOUSELEAVE: if (mouseMoved()) { board.hover(-1, -1); refresh(); } return 0;
    case WM_LBUTTONUP: {
        const bool closes = pressedClose && board.isOverClose(x, y);
        ReleaseCapture();
        if (closes) close();
        return 0;
    }
    case WM_CAPTURECHANGED: pressedClose = false; take(board.release()); return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_ESCAPE: close(); break;
        case VK_TAB: take(board.key(Board::Key::topic)); break;
        case VK_LEFT: take(board.key(Board::Key::left)); break;
        case VK_RIGHT: take(board.key(Board::Key::right)); break;
        case VK_UP: take(board.key(Board::Key::up)); break;
        case VK_DOWN: take(board.key(Board::Key::down)); break;
        case VK_SPACE: case VK_RETURN: take(board.key(Board::Key::act)); break;
        }
        return 0;
    case WM_ACTIVATE: login = OpenAtLogin::isOn(); refresh(); return 0;
    case WM_CLOSE: close(); return 0;
    }
    return DefWindowProcW(window, m, wp, lp);
}
