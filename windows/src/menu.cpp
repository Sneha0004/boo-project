#include "menu.h"
#include <algorithm>
#include <cmath>

static PixelMenu *current = nullptr;

SIZE PixelMenu::sizeOf(const Box &b) const {
    Extent size = menuSize(b.items, setup.style());
    return {size.w * k, size.h * k};
}

void PixelMenu::draw(Box &b, POINT at) {
    MenuPicture m = paintMenu(b.items, setup.style(), b.hot, b.mirrored);
    b.left = m.left;
    b.width = m.width;
    b.tops = std::move(m.tops);
    if (!b.picture.resize(m.art.w * k, m.art.h * k)) return;
    enlarge(m.art, k, b.picture.bits);
    b.area = {at.x, at.y, at.x + b.picture.w, at.y + b.picture.h};
    drawnAt = GetTickCount64();
    b.picture.showIn(b.window, at, 255);
}

/// The one and only preview: Boo in whatever is lit up in Dress Up, whether he's wearing it or not.
void PixelMenu::tryOn() {
    if (!list.shown || listed != List::wardrobe || list.hot < 0) return;
    const Accessory *what = list.items[list.hot].shows;
    if (!what) return hide(preview);
    sample.wear({what});
    previewFrame = Sprites::idle.looks[int((GetTickCount64() - openedAt) / 200) % Sprites::idle.frames];
    showPreview();
}

/// A small box with Boo's head and shoulders.
void PixelMenu::showPreview() {
    Extent size = previewSize(setup.style(), k);
    int w = size.w, h = size.h, lap = 2 * k;
    RECT screen = workArea();
    preview.mirrored = false;
    int x = list.area.right + lap;
    if (list.mirrored || x + w > screen.right) {
        x = std::min(list.area.left, main.area.left) - lap - w;
        preview.mirrored = true;
    }
    int y = (list.area.top + list.area.bottom - h) / 2;
    x = std::max<int>(screen.left, std::min<int>(x, screen.right - w));
    y = std::max<int>(screen.top, std::min<int>(y, screen.bottom - h));

    if (!preview.picture.resize(w, h)) return;
    Art a = paintPreview(setup.style(), sample.on(Sprites::idle), previewFrame, preview.mirrored, k);
    std::copy(a.p.begin(), a.p.end(), preview.picture.bits);
    preview.area = {x, y, x + w, y + h};
    drawnAt = GetTickCount64();
    preview.picture.showIn(preview.window, {x, y}, 255);
    if (!preview.shown) SetWindowPos(preview.window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    preview.shown = true;
}

RECT PixelMenu::workArea() const {
    MONITORINFO info{sizeof info};
    GetMonitorInfoW(MonitorFromRect(&setup.anchor, MONITOR_DEFAULTTONEAREST), &info);
    return info.rcWork;
}

/// Beside something, on the right if there's room and otherwise on the left, never over an open box.
void PixelMenu::show(Box &b, const RECT &beside, int y) {
    RECT screen = workArea();
    SIZE size = sizeOf(b);
    int lap = &b == &main ? 0 : 3 * k, x = beside.right - lap;
    b.mirrored = false;
    bool covers = false;                                         // the boxes may already be fanning out to the left
    for (Box *other : {&main, &list}) 
        if (other != &b && other->shown && !EqualRect(&other->area, &beside) && other->area.left < x + size.cx && other->area.right > x + lap) covers = true;
    if (covers || x + size.cx > screen.right) {
        int edge = beside.left;
        for (Box *other : {&main, &list}) if (other != &b && other->shown) edge = std::min<int>(edge, other->area.left);
        x = edge - size.cx + lap;
        b.mirrored = true;
    }
    x = std::max<int>(screen.left, std::min<int>(x, screen.right - size.cx));
    y = std::max<int>(screen.top, std::min<int>(y, screen.bottom - size.cy));
    draw(b, {x, y});
    if (!b.shown) SetWindowPos(b.window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    b.shown = true;
}

void PixelMenu::hide(Box &b) {
    if (b.shown) ShowWindow(b.window, SW_HIDE);
    b.shown = false;
    b.hot = -1;
}

void PixelMenu::createWindows() {
    HINSTANCE app = GetModuleHandleW(nullptr);
    WNDCLASSEXW c{sizeof c};
    c.lpfnWndProc = procedure;
    c.hInstance = app;
    c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_HAND));
    c.lpszClassName = L"BooMenu";
    RegisterClassExW(&c);                                        // fails quietly the second time
    for (Box *b : {&main, &list, &preview})
        b->window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | (b == &main ? 0 : WS_EX_NOACTIVATE), L"BooMenu", L"Boo",
                                    WS_POPUP, 0, 0, 1, 1, b == &main ? nullptr : main.window, nullptr, app, nullptr);
}

void PixelMenu::open(Setup s) {
    if (isOpen_) return;
    setup = std::move(s);
    current = this;
    createWindows();
    isOpen_ = true;
    inList = false;
    openedAt = GetTickCount64();
    GetCursorPos(&lastMouse);
    GetAsyncKeyState(VK_ESCAPE);                                 // forget one pressed before this
    before = GetForegroundWindow();

    main.items = setup.items(List::main);
    RECT screen = workArea();
    // Go to Boo's screen first, to know its scaling.
    SetWindowPos(main.window, nullptr, setup.anchor.left, setup.anchor.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    k = menuPixel(GetDpiForWindow(main.window) / 96.0);
    while (k > 1 && sizeOf(main).cy > screen.bottom - screen.top) k--;
    SIZE size = sizeOf(main);
    int head = setup.anchor.top + (setup.anchor.bottom - setup.anchor.top) / 4;
    show(main, setup.anchor, head - size.cy);
    SetForegroundWindow(main.window);
    SetTimer(main.window, 1, 50, nullptr);
}

void PixelMenu::close() {
    if (!isOpen_) return;
    isOpen_ = false;
    HWND now = GetForegroundWindow();
    bool front = now == main.window || now == list.window || now == preview.window;
    HWND previous = before;
    for (Box *b : {&preview, &list, &main}) {
        HWND w = b->window;
        ShowWindow(w, SW_HIDE);
        b->picture.clear();
        *b = {};
        DestroyWindow(w);
    }
    listed = List::main;
    if (front && previous && IsWindow(previous)) SetForegroundWindow(previous);
    if (setup.closed) setup.closed();
}

int PixelMenu::itemAt(const Box &b, int x, int y) const {
    return &b == &preview ? -1 : menuItemAt(b.items, b.tops, b.left, b.width, x / k, y / k);
}

void PixelMenu::hover(Box &b, int item) {
    if (item == b.hot) return;
    b.hot = item;
    hotSince = GetTickCount64();
    draw(b, {b.area.left, b.area.top});
    if (&b == &list && item >= 0 && main.hot != listedFrom) {     // the pointer brushed past another line on its way here
        main.hot = listedFrom;
        draw(main, {main.area.left, main.area.top});
    }
    if (&b == &list) tryOn();
    if (&b == &main && !list.shown && item >= 0 && b.items[item].opens != List::main) openList(b.items[item].opens, item);
}

void PixelMenu::openList(List what, int item) {
    if (list.shown && listed == what) return;
    hide(preview);
    list.hot = -1;
    list.items = setup.items(what);
    listed = what;
    listedFrom = item;
    show(list, main.area, main.area.top + (main.tops[item] - menuTextTop(setup.style())) * k);
}

/// Something was chosen and may have changed what the boxes say, or look like.
void PixelMenu::refresh() {
    int hotMain = main.hot, hotList = list.hot;
    main.items = setup.items(List::main);
    if (list.shown) list.items = setup.items(listed);
    main.hot = hotMain;
    SIZE size = sizeOf(main);
    draw(main, {main.mirrored ? main.area.right - size.cx : main.area.left, std::max<LONG>(workArea().top, main.area.bottom - size.cy)});
    if (!list.shown || hotMain < 0) return;
    list.hot = hotList;
    show(list, main.area, main.area.top + (main.tops[hotMain] - menuTextTop(setup.style())) * k);
}

void PixelMenu::pick(Box &b) {
    if (b.hot < 0) return;
    Item item = b.items[b.hot];
    if (item.opens != List::main) {
        openList(item.opens, b.hot);
        return;
    }
    if (&b == &list && listed != List::sizes) {                  // stays open, to try on more
        setup.choose(item.command);
        if (!isOpen_) return;
        refresh();
        tryOn();
        return;
    }
    auto choose = setup.choose;
    close();                                                     // first, so "nudge" sees the window you were in
    choose(item.command);
}

void PixelMenu::key(WPARAM code) {
    Box &b = inList && list.shown ? list : main;
    int count = int(b.items.size());
    switch (code) {
    case VK_ESCAPE: close(); return;
    case VK_UP: case VK_DOWN: {
        int step = code == VK_UP ? -1 : 1, i = b.hot < 0 ? (step > 0 ? -1 : 0) : b.hot;
        do i = (i + step + count) % count; while (b.items[i].text.empty());
        if (&b == &main && list.shown) { hide(preview); hide(list); }
        b.hot = i;
        draw(b, {b.area.left, b.area.top});
        if (&b == &list) tryOn();
        return;
    }
    case VK_RIGHT: case VK_RETURN: case VK_SPACE:
        if (&b == &main && b.hot >= 0 && b.items[b.hot].opens != List::main) {
            openList(b.items[b.hot].opens, b.hot);
            inList = true;
            hover(list, 0);
        } else if (code != VK_RIGHT) pick(b);
        return;
    case VK_LEFT:
        if (inList) { inList = false; hide(preview); hide(list); }
        return;
    }
}

void PixelMenu::tick() {
    POINT p;
    if (!GetCursorPos(&p)) return;
    HWND under = WindowFromPoint(p);
    if (!main.window) return;
    bool ours = under == main.window || under == list.window || under == preview.window;
    // Normally losing the focus closes it. This is for when Windows never gave it the focus.
    // The lowest bit says it was pressed and let go since the last look.
    int buttons = GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON);
    if (!ours && GetTickCount64() - openedAt > 300 && (buttons & 0x8001)) return close();
    if (GetAsyncKeyState(VK_ESCAPE) & 0x8001) return close();    // even if the keyboard is still with another window
    // Crossing other lines on the way to the open list shouldn't close it, so wait a moment.
    if (under == main.window && list.shown && main.hot >= 0 && GetTickCount64() - hotSince > 220) {
        List wanted = main.items[main.hot].opens;
        if (wanted == List::main) { hide(preview); hide(list); inList = false; }
        else if (wanted != listed) openList(wanted, main.hot);
    }
    if (preview.shown) {
        int f = Sprites::idle.looks[int((GetTickCount64() - openedAt) / 200) % Sprites::idle.frames];
        if (f != previewFrame) { previewFrame = f; showPreview(); }
    }
}

LRESULT PixelMenu::handle(Box &b, UINT m, WPARAM wp, LPARAM lp) {
    int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
    switch (m) {
    case WM_MOUSEACTIVATE: return &b == &main ? MA_ACTIVATE : MA_NOACTIVATE;
    case WM_MOUSEMOVE: {
        POINT p;
        if (!GetCursorPos(&p) || (p.x == lastMouse.x && p.y == lastMouse.y)) return 0;
        lastMouse = p;
        int i = itemAt(b, x, y);
        if (i >= 0) { inList = &b == &list; hover(b, i); }
        return 0;
    }
    case WM_LBUTTONUP: case WM_RBUTTONUP: {
        int i = itemAt(b, x, y);
        if (i >= 0) { hover(b, i); pick(b); }
        return 0;
    }
    case WM_KEYDOWN: key(wp); return 0;
    case WM_TIMER: tick(); return 0;
    case WM_ACTIVATE: if (LOWORD(wp) == WA_INACTIVE) PostMessageW(b.window, WM_APP, 0, 0); return 0;
    case WM_APP: {                                               // unless it only went to one of our other boxes
        HWND front = GetForegroundWindow();
        if (front && front != main.window && front != list.window && front != preview.window) {
            // Drawing a box can make some desktops move the focus. If nobody clicked anything, take it back.
            bool clicked = (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8001;
            if (!clicked && GetTickCount64() - drawnAt < 250) SetForegroundWindow(main.window); else close();
        }
        return 0;
    }
    }
    return DefWindowProcW(b.window, m, wp, lp);
}

LRESULT CALLBACK PixelMenu::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (current && current->isOpen_)
        for (Box *b : {&current->main, &current->list, &current->preview})
            if (b->window == w) return current->handle(*b, m, wp, lp);
    return DefWindowProcW(w, m, wp, lp);
}
