// The window of the dialogue bubble over Boo's head. What it says is up to the courier.
#pragma once
#include "box.h"
#include "picture.h"

/// Windows' own letters, with emoji in colour, for everything Boo's pixel font lacks.
Art lettering(const std::string &, int widest, int tallest, int k, uint32_t colour);

class Speech {
public:
    std::function<void()> clicked = [] {};
    /// Shows it, or keeps it at his head. `body` and `area` are on screen, y down.
    void follow(const Words &, BoxStyle, const RECT &body, const RECT &area, int k);
    void hide();
    bool isShowing() const { return shown; }
    HWND handle() const { return window; }
private:
    HWND window = nullptr;
    Picture picture;
    Balloon balloon;
    uint32_t drawn = 0;
    POINT at{};
    bool shown = false;
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
};
