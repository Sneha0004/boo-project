// How the dialog box, the dialogue bubble and the box for writing look, and what the menu says. Shared by Windows and the
// Mac: knows nothing about windows, mice or either system. Everything here has y pointing down.
#pragma once
#include "wardrobe.h"
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class BoxStyle { bubble, bat };
inline BoxStyle styleNamed(const std::string &s) { return s == "bubble" ? BoxStyle::bubble : BoxStyle::bat; }

struct Art { int w = 0, h = 0; std::vector<uint32_t> p; };     // premultiplied BGRA, top row first
struct Extent { int w = 0, h = 0; };
struct Area { int left = 0, top = 0, right = 0, bottom = 0; };

/// The drawing, filled in, with this many columns and rows added to its straight parts.
Art stretched(BoxStyle, int wide, int tall);
/// Every pixel becomes k x k.
void enlarge(const Art &, int k, uint32_t *out);

// MARK: The dialog box

enum class MenuList { main, sizes, wardrobe, boxes };
struct MenuItem {
    int command = 0;                           // 0 with no text is a line
    std::string text;
    bool ticked = false;
    MenuList opens = MenuList::main;           // a list to open beside it, unless it is `main`
    const Accessory *shows = nullptr;          // clicking it previews Boo wearing just this
    std::optional<BoxStyle> box = {};          // shows this drawing beside the text
};

enum Command { cmdNudge = 1, cmdTwirl, cmdSleep, cmdCome, cmdSend, cmdRepeat, cmdPair, cmdUpdate, cmdFollow, cmdWander, cmdSmall, cmdMedium, cmdLarge, cmdSettings, cmdQuit,
               cmdBubble, cmdBat, cmdUndress, cmdDress = 100 };        // cmdDress + n puts on or takes off accessory n

/// Boo follows the cursor or wanders around, or neither, but never both: switching one on switches the other off.
inline void choose(bool &one, bool &other, bool on) { one = on; if (on) other = false; }

using Outfit = std::array<std::string, 3>;     // accessory files worn on neck, eyes and head
struct MenuState { bool follows, wanders, asleep; int scale; const Outfit &outfit; const std::string &box; bool paired = false, canRepeat = false; };
/// What each list says, in order.
std::vector<MenuItem> menuItems(MenuList, const MenuState &);
/// Puts on or takes off, for cmdUndress and cmdDress + n.
void changeOutfit(Outfit &, int command);
std::vector<const Accessory *> wornIn(const Outfit &);

/// A drawn box, in art pixels.
struct MenuPicture {
    Art art;
    std::vector<int> tops;                     // of each line, and where the last one ends
    int left = 0, width = 0;                   // of the text area
};
/// Screen pixels per art pixel of the dialog box, for a screen scaled this much (1.25 = 125%).
int menuPixel(double scaling);
Extent menuSize(const std::vector<MenuItem> &, BoxStyle);
int menuTextTop(BoxStyle);
MenuPicture paintMenu(const std::vector<MenuItem> &, BoxStyle, int hot, bool mirrored);
/// The line at this art pixel, or -1.
int menuItemAt(const std::vector<MenuItem> &, const std::vector<int> &tops, int left, int width, int x, int y);

/// Boo's head and shoulders in a small box. In screen pixels, k to one of the menu's art pixels.
Extent previewSize(BoxStyle, int k);
Art paintPreview(BoxStyle, const Strip &, int frame, bool mirrored, int k);

// MARK: The dialogue bubble

/// UTF-8. The footer is small print under the text, and a notice is Boo himself speaking.
struct Words { std::string text, footer; bool notice = false; };
/// Draws text in the system's own letters, on nothing. For Hindi, emoji and everything Boo's pixel font lacks.
using Lettering = std::function<Art(const std::string &, int widest, int tallest, int k, uint32_t colour)>;

/// The bubble over Boo's head: its picture and its place. Each app only has to put it on screen.
struct Balloon {
    Art art;
    int x = 0, y = 0;
    uint32_t version = 0;                      // changes with the picture
    /// Everything in screen pixels, k to one of the small letters' pixels.
    void follow(const Words &, BoxStyle, const Area &body, const Area &screen, int k, const Lettering &);
private:
    Words words;
    BoxStyle style = BoxStyle::bubble;
    int k = 0, roomW = 0, roomH = 0;
    bool mirrored = false;
    void paint(const Lettering &);
};

// MARK: Writing a message

/// Text in lines. Everything in screen pixels, from the top left of the text.
struct Sheet {
    struct Glyph { int x = 0, w = 0; char ours = 0; std::shared_ptr<const Art> art; };   // Boo's own letter, or a picture of the system's
    struct Row { int top = 0, h = 0, w = 0; std::vector<Glyph> glyphs; };
    struct Spot { int row = 0, x = 0; };
    std::vector<Row> rows;
    std::vector<Spot> spots;                   // where each character starts, and where the text ends
    std::vector<int> units;                    // the same places counted in UTF-16, as both systems do
    int height() const { return rows.back().top + rows.back().h; }
};

/// What is being written. The places are counted in UTF-16; what's between them is selected.
struct Draft {
    std::string text, note;                    // the note is small print Boo adds
    int anchor = 0, caret = 0;
    bool showsCaret = true;                    // it blinks
    bool pairing = false;                      // it's the pairing code, not a message
    bool operator==(const Draft &) const = default;
};

/// The box a message or the pairing code is written in, at Boo's head: its picture, its place, and what's where in it.
/// The keys are up to each system's own text field, which nobody sees.
struct Paper {
    enum class Button { none, send, close };
    Art art;
    int x = 0, y = 0;
    uint32_t version = 0;                      // changes with the picture
    Area caret;                                // in the picture
    Button hot = Button::none;                 // what the mouse is on

    void follow(const Draft &, BoxStyle, const Area &body, const Area &screen, int k, const Lettering &);
    Button buttonAt(int x, int y) const;
    int placeAt(int x, int y) const;           // the nearest place in the text
    int beyond(int place, int rows);           // up or down from there
    int edge(int place, bool end) const;       // of its line
private:
    Draft draft;
    Button lit = Button::none;
    BoxStyle style = BoxStyle::bubble;
    int k = 0, roomW = 0, roomH = 0, textLeft = 0, textTop = 0, scroll = 0, mayGrow = 0;
    int column = 0, columnFor = -1;            // up and down keep to one column, also past a short line
    Area send, close;
    Sheet sheet;
    bool mirrored = false;
    void paint(const Lettering &);
    size_t indexOf(int place) const;
    int nearest(int row, int x) const;
};

// MARK: Settings

/// Everything the settings box can change. Each value is a number: a switch is 0 or 1.
enum class Setting { size, weight, fullScreen, login, follows, wanders, area, sleepAfter, nap, seeThrough, cobwebs, nudges, inside };
using SettingValues = std::array<double, 13>;

/// The settings, in the same kind of box at Boo's head, one topic at a time.
struct Board {
    struct Change { Setting what; double value; bool done = true; };         // not done while a slider is still held
    enum class Key { left, right, up, down, act, topic };
    Art art;
    int x = 0, y = 0;
    uint32_t version = 0;                      // changes with the picture
    bool asksForAccess = false;                // on the Mac, looking inside windows is macOS's to allow
    std::string problem;                       // in the place of the note

    void follow(const SettingValues &, BoxStyle, const Area &body, const Area &screen, int k, const Lettering &);
    std::optional<Change> press(int x, int y);
    std::optional<Change> drag(int x);
    std::optional<Change> release();
    void hover(int x, int y);
    std::optional<Change> key(Key);
    bool isOverClose(int x, int y) const;
    void turnTo(int topic);
    void redraw() { changed = true; }
private:
    struct Line { Setting what; Area area, control; int first = 0, last = 0; };                // of the slider's knob
    SettingValues values{};
    BoxStyle style = BoxStyle::bubble;
    int k = 0, roomW = 0, roomH = 0, topic = 0, line = -1, held = -1;
    bool mirrored = false, changed = true, overClose = false;
    std::vector<Line> lines;
    std::vector<Area> topics;
    Area close;
    void paint(const Lettering &);
    bool isOn(Setting) const;                  // or does something else make it pointless?
    std::optional<Change> set(Setting, double, bool done = true);
    std::optional<Change> slide(const Line &, int x);
};
