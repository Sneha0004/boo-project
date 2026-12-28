#include "writer.h"
#include "post.h"
#include "speech.h"
#include <algorithm>
#include <richedit.h>
#include <richole.h>
#include <tom.h>

// A real text field does the writing: keys, undo, copying, Hindi, emoji. It sits just below the box,
// under the text cursor. There it's never seen, not even in a layered window, and what Windows opens
// at the cursor, like the emoji panel, doesn't cover the words.

static const UINT_PTR blink = 1;

/// One UTF-16 unit for each place in the field, so places mean the same here and there.
std::wstring Writer::content() const {
    GETTEXTLENGTHEX size{GTL_NUMCHARS | GTL_PRECISE, 1200};
    int n = int(SendMessageW(field, EM_GETTEXTLENGTHEX, WPARAM(&size), 0));
    std::wstring s(size_t(std::max(n, 0)) + 1, 0);
    GETTEXTEX how{DWORD(s.size() * sizeof(wchar_t)), GT_DEFAULT, 1200, nullptr, nullptr};
    s.resize(size_t(SendMessageW(field, EM_GETTEXTEX, WPARAM(&how), LPARAM(s.data()))));
    for (auto &c : s) if (c == L'\r' || c == L'\v') c = L'\n';
    return s;
}

void Writer::read() {
    draft.text = utf8(content());
    CHARRANGE r{};
    SendMessageW(field, EM_EXGETSEL, 0, LPARAM(&r));
    draft.anchor = r.cpMin;
    draft.caret = r.cpMax;
    ITextSelection *selection = nullptr;
    if (document && SUCCEEDED(document->GetSelection(&selection)) && selection) {
        long flags = 0;
        selection->GetFlags(&flags);
        if (flags & tomSelStartActive) std::swap(draft.anchor, draft.caret);
        selection->Release();
    }
}

void Writer::select(int anchor, int caret) {
    SendMessageW(field, EM_STOPGROUPTYPING, 0, 0);
    ITextSelection *selection = nullptr;
    if (document && SUCCEEDED(document->GetSelection(&selection)) && selection) {
        selection->SetRange(anchor, caret);                      // the second one is the end that moves
        selection->Release();
    }
    awaken();
}

/// The text cursor shows at once after every key, and then blinks.
void Writer::awaken() {
    draft.showsCaret = GetFocus() == field;
    UINT time = GetCaretBlinkTime();
    if (draft.showsCaret && time != INFINITE) SetTimer(window, blink, time, nullptr);
    else KillTimer(window, blink);
    refresh();
}

void Writer::refresh() {
    if (!window || !k || area.right <= area.left) return;        // not placed yet
    read();
    paper.follow(draft, style, body, area, k, lettering);
    POINT place{paper.x, paper.y};
    if (paper.version != drawn) {
        if (!picture.resize(paper.art.w, paper.art.h)) return;
        std::copy(paper.art.p.begin(), paper.art.p.end(), picture.bits);
        if (!picture.showIn(window, place, 255)) return;
        drawn = paper.version;
        SetWindowPos(field, nullptr, paper.caret.left, paper.art.h, 9 * k, 9 * k, SWP_NOZORDER | SWP_NOACTIVATE);
    } else if (place.x != at.x || place.y != at.y) {
        SetWindowPos(window, nullptr, place.x, place.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
    at = place;
}

void Writer::follow(const std::string &note, BoxStyle s, const RECT &b, const RECT &a, int size) {
    if (!window) return;
    auto box = [](const RECT &r) { return Area{int(r.left), int(r.top), int(r.right), int(r.bottom)}; };
    draft.note = problem.empty() ? note : problem;
    style = s;
    body = box(b);
    area = box(a);
    k = size;
    refresh();
    if (shown) return;
    shown = true;
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    SetForegroundWindow(window);
    SetFocus(field);
}

void Writer::hide() {
    if (!shown) return;
    shown = false;
    ShowWindow(window, SW_HIDE);
}

void Writer::open() {
    if (window) {
        SetForegroundWindow(window);
        SetFocus(field);
        return;
    }
    static HMODULE rich = LoadLibraryExW(L"msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!rich) return;
    WNDCLASSEXW c{sizeof c};
    c.style = CS_DBLCLKS;
    c.lpfnWndProc = procedure;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"BooWriter";
    RegisterClassExW(&c);
    before = GetForegroundWindow();
    window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, c.lpszClassName, draft.pairing ? L"Pairing" : L"Send a Message", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
    if (!window) return;
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    field = CreateWindowExW(0, L"RICHEDIT50W", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL,
                            0, 1, 1, 1, window, nullptr, c.hInstance, nullptr);
    if (!field) { DestroyWindow(window); window = nullptr; return; }
    SendMessageW(field, EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO, 0);
    SendMessageW(field, EM_EXLIMITTEXT, 0, 500);
    SendMessageW(field, EM_SETTARGETDEVICE, 0, 1);               // no lines of its own: `Paper` decides where they end
    SetWindowTextW(field, kept.c_str());
    IUnknown *access = nullptr;
    const GUID documents{0x8cc497c0, 0xa1df, 0x11ce, {0x80, 0x98, 0x00, 0xaa, 0x00, 0x47, 0xbe, 0x5d}};
    SendMessageW(field, EM_GETOLEINTERFACE, 0, LPARAM(&access));
    if (access) {
        access->QueryInterface(documents, reinterpret_cast<void **>(&document));
        access->Release();
    }
    SetWindowLongPtrW(field, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    original = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(field, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(fieldProcedure)));
    SendMessageW(field, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
    select(int(kept.size()), int(kept.size()));
    changed();
}

void Writer::open(const std::wstring &start) {
    if (!window) kept = start;
    open();
    if (window) select(0, int(content().size()));
}

void Writer::close() {
    if (!window) return;
    kept = content();
    if (GetForegroundWindow() == window && IsWindow(before)) SetForegroundWindow(before);     // back to what you were doing
    HWND old = window;
    if (document) document->Release();
    document = nullptr;
    SetWindowLongPtrW(field, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original));
    window = field = before = nullptr;                           // first, so nothing arrives half closed
    DestroyWindow(old);
    picture.clear();
    paper = {};
    draft = {.pairing = draft.pairing};
    problem.clear();
    area = {};
    drawn = 0;
    shown = selecting = false;
    pressed = Paper::Button::none;
    changed();
}

void Writer::submit() {
    std::wstring s = content();
    size_t a = s.find_first_not_of(L" \t\n"), b = s.find_last_not_of(L" \t\n");
    if (a == std::wstring::npos && !draft.pairing) return;
    s = a == std::wstring::npos ? L"" : s.substr(a, b - a + 1);
    problem = check(s);
    if (!problem.empty()) { draft.note = problem; return refresh(); }
    close();
    kept.clear();
    send(s);
}

/// The keys that depend on where the lines end. The field does all others.
bool Writer::key(WPARAM code) {
    const bool shift = GetKeyState(VK_SHIFT) < 0, control = GetKeyState(VK_CONTROL) < 0;
    if (code == VK_ESCAPE) { close(); return true; }
    if (code == VK_RETURN && (!shift || draft.pairing)) { submit(); return true; }
    if (control || (code != VK_UP && code != VK_DOWN && code != VK_HOME && code != VK_END)) return false;
    refresh();
    int to = code == VK_UP ? paper.beyond(draft.caret, -1) : code == VK_DOWN ? paper.beyond(draft.caret, 1) : paper.edge(draft.caret, code == VK_END);
    select(shift ? draft.anchor : to, to);
    return true;
}

LRESULT CALLBACK Writer::fieldProcedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<Writer *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (!self || self->field != w) return DefWindowProcW(w, m, wp, lp);
    if (m == WM_KEYDOWN && self->key(wp)) return 0;
    if (m == WM_CHAR && (wp == L'\r' || wp == L'\n' || wp == 27) && (GetKeyState(VK_SHIFT) >= 0 || self->draft.pairing)) return 0;
    if (m == WM_CHAR && wp == L' ') SendMessageW(w, EM_STOPGROUPTYPING, 0, 0);        // undo goes back a word, not the whole message
    WNDPROC original = self->original;
    LRESULT result = CallWindowProcW(original, w, m, wp, lp);
    if ((m == WM_SETFOCUS || m == WM_KILLFOCUS) && self->field == w) self->awaken();
    return result;
}

LRESULT CALLBACK Writer::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto *self = reinterpret_cast<Writer *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    return self && self->window == w && self->field ? self->handle(m, wp, lp) : DefWindowProcW(w, m, wp, lp);
}

LRESULT Writer::handle(UINT m, WPARAM wp, LPARAM lp) {
    const int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    switch (m) {
    case WM_COMMAND:
        if (HIWORD(wp) != EN_CHANGE) return 0;
        awaken();
        if (!problem.empty()) { problem.clear(); changed(); }
        return 0;
    case WM_NOTIFY: if (reinterpret_cast<NMHDR *>(lp)->code == EN_SELCHANGE) awaken(); return 0;
    case WM_TIMER: draft.showsCaret = !draft.showsCaret; refresh(); return 0;
    case WM_SETFOCUS: SetFocus(field); return 0;
    case WM_ACTIVATE: if (LOWORD(wp)) SetFocus(field); return 0;
    case WM_CLOSE: close(); return 0;
    case WM_SETCURSOR: {
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(window, &p);
        bool button = paper.buttonAt(p.x, p.y) != Paper::Button::none;
        SetCursor(LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(button ? IDC_HAND : IDC_IBEAM)));
        return TRUE;
    }
    case WM_LBUTTONDOWN:
        SetFocus(field);
        SetCapture(window);
        pressed = paper.buttonAt(x, y);
        if (pressed != Paper::Button::none) return 0;
        selecting = true;
        select(GetKeyState(VK_SHIFT) < 0 ? draft.anchor : paper.placeAt(x, y), paper.placeAt(x, y));
        return 0;
    case WM_LBUTTONDBLCLK: {                                     // a whole word
        ITextSelection *selection = nullptr;
        if (paper.buttonAt(x, y) == Paper::Button::none && document && SUCCEEDED(document->GetSelection(&selection)) && selection) {
            long moved = 0;
            selection->Expand(tomWord, &moved);
            selection->Release();
            awaken();
        }
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (selecting) { select(draft.anchor, paper.placeAt(x, y)); return 0; }
        TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, window, 0};
        TrackMouseEvent(&e);
        if (auto on = paper.buttonAt(x, y); on != paper.hot) { paper.hot = on; refresh(); }
        return 0;
    }
    case WM_MOUSELEAVE: paper.hot = Paper::Button::none; refresh(); return 0;
    case WM_LBUTTONUP: {
        auto on = pressed;
        ReleaseCapture();
        if (on == Paper::Button::none || on != paper.buttonAt(x, y)) return 0;
        if (on == Paper::Button::send) submit(); else close();
        return 0;
    }
    case WM_CAPTURECHANGED: selecting = false; pressed = Paper::Button::none; return 0;
    }
    return DefWindowProcW(window, m, wp, lp);
}
