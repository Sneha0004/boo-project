#include "speech.h"
#include "post.h"
#include <algorithm>
#include <cmath>
#include <d2d1.h>
#include <dwrite.h>

template <class T> static void drop(T *&p) { if (p) p->Release(); p = nullptr; }

Art lettering(const std::string &text, int widest, int tallest, int k, uint32_t colour) {
    // Loaded only when a message needs them: they are the heavy part.
    using MakeDrawing = HRESULT(WINAPI *)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS *, void **);
    using MakeWriting = HRESULT(WINAPI *)(DWRITE_FACTORY_TYPE, REFIID, IUnknown **);
    static HMODULE d = LoadLibraryExW(L"d2d1.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), w = LoadLibraryExW(L"dwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto makeDrawing = d ? reinterpret_cast<MakeDrawing>(reinterpret_cast<void *>(GetProcAddress(d, "D2D1CreateFactory"))) : nullptr;
    auto makeWriting = w ? reinterpret_cast<MakeWriting>(reinterpret_cast<void *>(GetProcAddress(w, "DWriteCreateFactory"))) : nullptr;
    Art art;
    if (!makeDrawing || !makeWriting) return art;

    ID2D1Factory *drawing = nullptr;
    IDWriteFactory *writing = nullptr;
    IDWriteTextFormat *format = nullptr;
    IDWriteTextLayout *layout = nullptr;
    ID2D1DCRenderTarget *target = nullptr;
    ID2D1SolidColorBrush *brush = nullptr;
    Picture picture;
    std::wstring s = wide(text);
    makeDrawing(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, reinterpret_cast<void **>(&drawing));
    makeWriting(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown **>(&writing));
    if (writing) writing->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, float(8 * k), L"", &format);
    if (format) writing->CreateTextLayout(s.c_str(), UINT32(s.size()), format, float(widest), float(tallest), &layout);
    if (layout && drawing) {
        DWRITE_TEXT_METRICS m{};
        layout->GetMetrics(&m);
        int width = std::clamp(int(std::ceil(m.left + m.width)) + 1, 1, widest), height = std::clamp(int(std::ceil(m.height)), 1, tallest);
        D2D1_RENDER_TARGET_PROPERTIES p{};
        p.type = D2D1_RENDER_TARGET_TYPE_SOFTWARE;     // a still picture isn't worth waking the graphics card for
        p.pixelFormat = {DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED};
        p.dpiX = p.dpiY = 96;
        drawing->CreateDCRenderTarget(&p, &target);
        RECT all{0, 0, width, height};
        if (target && picture.resize(width, height) && SUCCEEDED(target->BindDC(picture.dc, &all))) {
            D2D1_COLOR_F c{float(colour >> 16 & 255) / 255, float(colour >> 8 & 255) / 255, float(colour & 255) / 255, 1}, nothing{0, 0, 0, 0};
            target->BeginDraw();
            target->Clear(&nothing);
            target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            target->CreateSolidColorBrush(&c, nullptr, &brush);
            // Clipped, for the message that is taller than the screen. 4: emoji in colour.
            if (brush) target->DrawTextLayout({0, 0}, layout, brush, D2D1_DRAW_TEXT_OPTIONS(D2D1_DRAW_TEXT_OPTIONS_CLIP | 4));
            if (SUCCEEDED(target->EndDraw())) {
                GdiFlush();
                art = {width, height, {picture.bits, picture.bits + size_t(width) * height}};
            }
        }
    }
    picture.clear();
    drop(brush);
    drop(target);
    drop(layout);
    drop(format);
    drop(writing);
    drop(drawing);
    return art;
}

void Speech::follow(const Words &words, BoxStyle style, const RECT &body, const RECT &area, int k) {
    if (!window) {
        WNDCLASSEXW c{sizeof c};
        c.lpfnWndProc = procedure;
        c.hInstance = GetModuleHandleW(nullptr);
        c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_HAND));
        c.lpszClassName = L"BooSpeech";
        RegisterClassExW(&c);
        window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"Boo", WS_POPUP,
                                 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
        if (!window) return;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    }
    auto box = [](const RECT &r) { return Area{int(r.left), int(r.top), int(r.right), int(r.bottom)}; };
    balloon.follow(words, style, box(body), box(area), k, lettering);
    POINT place{balloon.x, balloon.y};
    if (balloon.version != drawn) {
        if (!picture.resize(balloon.art.w, balloon.art.h)) return;
        std::copy(balloon.art.p.begin(), balloon.art.p.end(), picture.bits);
        if (!picture.showIn(window, place, 255)) return;
        drawn = balloon.version;
        at = place;
    } else if (place.x != at.x || place.y != at.y) {
        SetWindowPos(window, nullptr, place.x, place.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        at = place;
    }
    if (shown) return;
    shown = true;
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
}

void Speech::hide() {
    if (!shown) return;
    shown = false;
    ShowWindow(window, SW_HIDE);
}

LRESULT CALLBACK Speech::procedure(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    auto *self = reinterpret_cast<Speech *>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if ((m == WM_LBUTTONUP || m == WM_RBUTTONUP) && self && self->shown) { self->clicked(); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}
