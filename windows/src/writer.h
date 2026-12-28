// The window a message is written in: the same box Boo speaks in. How it looks is up to `Paper` in box.h.
// The one window at Boo's side that takes the keyboard.
#pragma once
#include "box.h"
#include "picture.h"
#include <string>

struct ITextDocument;

class Writer {
public:
    std::function<void(const std::wstring &)> send = [](auto &) {};
    std::function<void()> changed = [] {};     // opened or closed
    /// Appears at the next `follow`. What was written but not sent is still there.
    void open();
    void close();
    bool isOpen() const { return window; }
    bool hasText() const { return (window ? content() : kept).find_first_not_of(L" \t\n") != std::wstring::npos; }
    /// Shows it, or keeps it at his head. `body` and `area` are on screen, y down.
    void follow(const std::string &note, BoxStyle, const RECT &body, const RECT &area, int k);
    void hide();
    HWND handle() const { return window; }
private:
    HWND window = nullptr, field = nullptr, before = nullptr;
    ITextDocument *document = nullptr;
    WNDPROC original = nullptr;
    Picture picture;
    Paper paper;
    Draft draft;
    BoxStyle style = BoxStyle::bubble;
    Area body, area;
    int k = 1;
    uint32_t drawn = 0;
    POINT at{};
    std::wstring kept;                         // written but not sent
    bool shown = false, selecting = false;
    Paper::Button pressed = Paper::Button::none;

    std::wstring content() const;
    void read();
    void refresh();
    void awaken();
    void select(int anchor, int caret);
    void submit();
    bool key(WPARAM);
    LRESULT handle(UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK fieldProcedure(HWND, UINT, WPARAM, LPARAM);
};
