// Everything that is remembered, and the box to change it in.
#pragma once
#include "win.h"
#include "box.h"
#include "ghost.h"
#include "picture.h"
#include <array>
#include <string>

struct Settings {
    int scale = 3;
    double weight = 1.25;
    bool hidesInFullScreen = true;
    bool follows = false;
    bool wanders = true;
    double sideArea = 0.15;
    int sleepAfterMinutes = 5;         // 0 = never
    int napMinutes = 5;                // naps last between this and twice this; 0 = until woken
    double sleepSeeThrough = 0.3;
    bool cobwebs = true;
    bool nudges = true;
    bool seesInside = true;            // may nudge buttons and text, not just windows
    std::array<std::string, 3> outfit;  // accessory files worn on neck, eyes and head
    std::string box = "bubble";           // what the menu looks like: "bat" or "bubble"
    std::optional<Point> position, home;

    void load();
    void save() const;
};

namespace OpenAtLogin {
bool isOn();                           // also asks whether Task Manager has switched it off
bool set(bool on);
void repair();                         // the .exe may have been moved since
}

/// The settings, in the same kind of box as everything else. How it looks and what it does is up to `Board` in box.h.
class SettingsBox {
public:
    std::function<void()> changed = [] {};     // a setting
    std::function<void()> moved = [] {};       // opened or closed
    /// Appears at the next `follow`, or comes to the front.
    void open(Settings &);
    void close();
    bool isOpen() const { return window; }
    /// Shows it, or keeps it at his head. `body` and `area` are on screen, y down.
    void follow(BoxStyle, const RECT &body, const RECT &area, int k);
    void hide();
    HWND handle() const { return window; }
private:
    HWND window = nullptr, before = nullptr;
    Settings *settings = nullptr;
    Picture picture;
    Board board;
    BoxStyle style = BoxStyle::bubble;
    Area body, area;
    int k = 0;
    uint32_t drawn = 0;
    POINT at{}, mouse{};
    bool shown = false, login = false, unsaved = false, pressedClose = false;

    void refresh();
    bool mouseMoved();
    void take(std::optional<Board::Change>);
    LRESULT handle(UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
};
