// Boo's own menu: pixel dialog boxes instead of the grey Windows one.
//
// At most three boxes: the menu, one list beside it, and one small preview of whatever is
// pointed at in Dress Up. There is only ever one preview, however many accessories there are.
#pragma once
#include "picture.h"
#include "box.h"

class PixelMenu {
public:
    using List = MenuList;
    using Item = MenuItem;
    struct Setup {
        RECT anchor;                           // open beside this
        std::function<BoxStyle()> style;
        std::function<std::vector<Item>(List)> items;
        std::function<void(int)> choose;
        std::function<void()> closed;
    };

    void open(Setup);
    void close();
    bool isOpen() const { return isOpen_; }

private:
    struct Box {
        HWND window = nullptr;
        Picture picture;
        RECT area{};                           // on screen
        std::vector<Item> items;
        std::vector<int> tops;                 // art pixels
        int left = 0, width = 0;               // of the text area, art pixels
        int hot = -1;
        bool shown = false, mirrored = false;
    };

    Setup setup;
    Box main, list, preview;
    List listed = List::main;
    int listedFrom = -1;                       // the line in the menu that opened it
    Clothes sample;
    bool isOpen_ = false;
    int k = 2;                                 // screen pixels per art pixel
    int previewFrame = -1;
    ULONGLONG openedAt = 0, hotSince = 0, drawnAt = 0;
    HWND before = nullptr;
    POINT lastMouse{};
    bool inList = false;                       // where the arrow keys go

    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(Box &, UINT, WPARAM, LPARAM);
    void createWindows();
    void draw(Box &, POINT at);
    SIZE sizeOf(const Box &) const;
    void show(Box &, const RECT &beside, int y);
    void hide(Box &);
    void hover(Box &, int item);
    void openList(List, int y);
    void showPreview();
    void tryOn();
    void pick(Box &);
    void key(WPARAM);
    void refresh();
    void tick();
    int itemAt(const Box &, int x, int y) const;
    RECT workArea() const;
};
