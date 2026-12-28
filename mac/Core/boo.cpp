// Joins the shared code in ../windows/src to the Mac app: Boo, his menu and his messages, without any
// windows. menu.cpp and main.cpp are the Windows counterparts; keep the behaviour alike.
#include "boo.h"
#include "../../windows/src/courier.h"
#include "../../windows/src/renderer.h"
#include "../../windows/src/update.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <utility>

namespace {

BooHost host;
std::unique_ptr<Ghost> ghost;
Renderer renderer;
BooSettings settings{3, 1.25, 0.15, 5, 5, 0.3, false, true, true, true, true};
Outfit outfit;
std::string dialogStyle = "bubble";
int wish = booNothing;
Point mouse;
int ticket = 0;
Ghost::Found waiting;

BoxStyle style() { return styleNamed(dialogStyle); }
void keepStill();

Courier courier;
Balloon balloon;
bool speechShown = false;
Paper paper;
Draft draft;
bool writing = false, paperShown = false, refused = false;
Board board;
bool boarding = false, boardShown = false, opensAtLogin = false, canSeeInside = false, pressedClose = false;

// MARK: The dialog box, as in menu.cpp

struct Box {
    std::vector<MenuItem> items;
    std::vector<int> tops;                     // art pixels
    int left = 0, width = 0, hot = -1;
    Area area;                                 // on screen
    bool shown = false, mirrored = false;
    uint32_t version = 0;
    std::vector<uint32_t> pixels;
};

struct Menu {
    Box main, list, preview;
    MenuList listed = MenuList::main;
    int listedFrom = -1, k = 2, previewFrame = -1;
    Clothes sample;
    bool isOpen = false, inList = false;
    double openedAt = 0, hotSince = 0, now = 0;
    Area anchor, screen;

    std::vector<MenuItem> items(MenuList l) const { return menuItems(l, {settings.follows, settings.wanders, ghost->isAsleep(), settings.scale, outfit, dialogStyle, courier.isPaired(), courier.canRepeat()}); }
    Extent sizeOf(const Box &b) const { Extent e = menuSize(b.items, style()); return {e.w * k, e.h * k}; }

    void draw(Box &b, int x, int y) {
        MenuPicture m = paintMenu(b.items, style(), b.hot, b.mirrored);
        b.left = m.left;
        b.width = m.width;
        b.tops = std::move(m.tops);
        b.pixels.resize(size_t(m.art.w) * k * m.art.h * k);
        enlarge(m.art, k, b.pixels.data());
        b.area = {x, y, x + m.art.w * k, y + m.art.h * k};
        b.version++;
    }
    void redraw(Box &b) { draw(b, b.area.left, b.area.top); }

    /// Beside something, on the right if there's room and otherwise on the left, never over an open box.
    void show(Box &b, const Area beside, int y) {
        Extent size = sizeOf(b);
        int lap = &b == &main ? 0 : 3 * k, x = beside.right - lap;
        b.mirrored = false;
        if (x + size.w > screen.right) {
            x = beside.left - size.w + lap;
            b.mirrored = true;
        }
        x = std::max(screen.left, std::min(x, screen.right - size.w));
        y = std::max(screen.top, std::min(y, screen.bottom - size.h));
        draw(b, x, y);
        b.shown = true;
    }
    void hide(Box &b) { b.shown = false; b.hot = -1; }

    void showPreview() {
        Extent size = previewSize(style(), k);
        int lap = 2 * k, x = list.area.right + lap;
        preview.mirrored = false;
        if (list.mirrored || x + size.w > screen.right) {
            x = std::min(list.area.left, main.area.left) - lap - size.w;
            preview.mirrored = true;
        }
        int y = (list.area.top + list.area.bottom - size.h) / 2;
        x = std::max(screen.left, std::min(x, screen.right - size.w));
        y = std::max(screen.top, std::min(y, screen.bottom - size.h));
        preview.pixels = paintPreview(style(), sample.on(Sprites::idle), previewFrame, preview.mirrored, k).p;
        preview.area = {x, y, x + size.w, y + size.h};
        preview.version++;
        preview.shown = true;
    }
    /// The one and only preview: Boo in whatever is lit up in Dress Up, whether he's wearing it or not.
    void tryOn() {
        if (!list.shown || listed != MenuList::wardrobe || list.hot < 0) return;
        const Accessory *what = list.items[list.hot].shows;
        if (!what) return hide(preview);
        sample.wear({what});
        previewFrame = frameNow();
        showPreview();
    }
    int frameNow() const { return Sprites::idle.looks[int((now - openedAt) * 5) % Sprites::idle.frames]; }

    void open() {
        isOpen = true;
        inList = false;
        openedAt = now;
        main.items = items(MenuList::main);
        while (k > 1 && sizeOf(main).h > screen.bottom - screen.top) k--;
        show(main, anchor, anchor.top + (anchor.bottom - anchor.top) / 4 - sizeOf(main).h);
    }
    void close() {
        if (!isOpen) return;
        isOpen = false;
        for (Box *b : {&main, &list, &preview}) { uint32_t v = b->version; *b = {}; b->version = v + 1; }
        listed = MenuList::main;
        keepStill();
    }

    void hover(Box &b, int item) {
        if (item == b.hot) return;
        b.hot = item;
        hotSince = now;
        redraw(b);
        if (&b == &list && item >= 0 && main.hot != listedFrom) {   // the pointer brushed past another line on its way here
            main.hot = listedFrom;
            redraw(main);
        }
        if (&b == &list) tryOn();
        if (&b == &main && !list.shown && item >= 0 && b.items[item].opens != MenuList::main) openList(b.items[item].opens, item);
    }
    void openList(MenuList what, int item) {
        if (list.shown && listed == what) return;
        hide(preview);
        list.hot = -1;
        list.items = items(what);
        listed = what;
        listedFrom = item;
        show(list, main.area, main.area.top + (main.tops[item] - menuTextTop(style())) * k);
    }
    /// Something was chosen and may have changed what the boxes say, or look like.
    void refresh() {
        int hotMain = main.hot;
        main.items = items(MenuList::main);
        if (list.shown) list.items = items(listed);
        Extent size = sizeOf(main);
        draw(main, main.mirrored ? main.area.right - size.w : main.area.left, std::max(screen.top, main.area.bottom - size.h));
        if (list.shown && hotMain >= 0) show(list, main.area, main.area.top + (main.tops[hotMain] - menuTextTop(style())) * k);
    }
    void pick(Box &b);

    void key(int code) {
        Box &b = inList && list.shown ? list : main;
        int count = int(b.items.size());
        switch (code) {
        case booKeyEscape: close(); return;
        case booKeyUp: case booKeyDown: {
            int step = code == booKeyUp ? -1 : 1, i = b.hot < 0 ? (step > 0 ? -1 : 0) : b.hot;
            do i = (i + step + count) % count; while (b.items[i].text.empty());
            if (&b == &main && list.shown) { hide(preview); hide(list); }
            b.hot = i;
            redraw(b);
            if (&b == &list) tryOn();
            return;
        }
        case booKeyRight: case booKeyEnter:
            if (&b == &main && b.hot >= 0 && b.items[b.hot].opens != MenuList::main) {
                openList(b.items[b.hot].opens, b.hot);
                inList = true;
                hover(list, 0);
            } else if (code == booKeyEnter) pick(b);
            return;
        case booKeyLeft:
            if (inList) { inList = false; hide(preview); hide(list); }
            return;
        }
    }
    void tick(int under) {
        // Crossing other lines on the way to the open list shouldn't close it, so wait a moment.
        if (under == booMenu && list.shown && main.hot >= 0 && now - hotSince > 0.22) {
            MenuList wanted = main.items[main.hot].opens;
            if (wanted == MenuList::main) { hide(preview); hide(list); inList = false; }
            else if (wanted != listed) openList(wanted, main.hot);
        }
        if (preview.shown) {
            int f = frameNow();
            if (f != previewFrame) { previewFrame = f; showPreview(); }
        }
    }
} menu;

void keepStill() { ghost->attend(menu.isOpen || writing || boarding); }

void applySettings() {
    double scale = std::clamp(settings.scale, 2, 4);
    // These interrupt what the ghost is doing, so only touch them when they changed.
    if (ghost->scale != scale) ghost->setScale(scale, 1);
    if (ghost->follows() != settings.follows) ghost->setFollows(settings.follows);
    if (ghost->wanders() != settings.wanders) ghost->setWanders(settings.wanders);
    ghost->sideShare = std::clamp(settings.sideArea, 0.05, 0.5);
    ghost->weight = std::clamp(settings.weight, 0.5, 3.0);
    ghost->sleepAfter = settings.sleepAfterMinutes > 0 ? settings.sleepAfterMinutes * 60 : Ghost::forever;
    if (settings.napMinutes > 0) ghost->napLengths = {settings.napMinutes * 60, settings.napMinutes * 120};
    else ghost->napLengths.reset();
    ghost->sleepingOpacity = 1 - std::clamp(settings.sleepSeeThrough, 0.0, 0.8);
    ghost->gathersCobwebs = settings.cobwebs;
    ghost->nudgesAfterWaking = settings.nudges;
}

void run(int command) {
    switch (command) {
    case cmdNudge: ghost->nudgeSomething(); return;
    case cmdTwirl: ghost->wake(); ghost->twirl(); return;
    case cmdSleep: if (ghost->isAsleep()) ghost->wake(); else ghost->sleep(); return;
    case cmdCome: ghost->come(mouse); return;
    case cmdSend: wish = booWriteMessage; return;
    case cmdPair: wish = booAskForPairing; return;
    case cmdUpdate: wish = booUpdateBoo; return;
    case cmdRepeat: courier.repeat(); return;
    case cmdSettings: wish = booOpenSettings; return;
    case cmdQuit: wish = booQuit; return;
    case cmdFollow: choose(settings.follows, settings.wanders, !settings.follows); break;
    case cmdWander: choose(settings.wanders, settings.follows, !settings.wanders); break;
    case cmdSmall: case cmdMedium: case cmdLarge: settings.scale = command - cmdSmall + 2; break;
    case cmdBubble: dialogStyle = "bubble"; break;
    case cmdBat: dialogStyle = "bat"; break;
    }
    if (command >= cmdUndress) { changeOutfit(outfit, command); renderer.dress(wornIn(outfit)); }
    applySettings();
    wish = booChanged;
}

void Menu::pick(Box &b) {
    if (b.hot < 0) return;
    MenuItem item = b.items[b.hot];
    if (item.opens != MenuList::main) return openList(item.opens, b.hot);
    if (&b != &list || listed == MenuList::sizes) {
        close();                                                 // first, so "nudge" sees the window you were in
        return run(item.command);
    }
    run(item.command);                                           // stays open, to try on more
    refresh();
    tryOn();
}

Box *boxOf(int which) { return which == booMenu ? &menu.main : which == booList ? &menu.list : which == booPreview ? &menu.preview : nullptr; }
Area area(BooArea a) { return {a.left, a.top, a.right, a.bottom}; }
Rect rect(BooRect r) { return {r.x, r.y, r.w, r.h}; }

Art lettering(const std::string &s, int widest, int tallest, int k, uint32_t colour) {
    Art a;
    const uint32_t *p = host.letters(s.c_str(), widest, tallest, k, colour, &a.w, &a.h);
    if (!p || a.w <= 0 || a.h <= 0) return {};
    a.p.assign(p, p + size_t(a.w) * a.h);
    return a;
}
} // namespace

void boo_start(BooHost h, double x, double y, uint32_t seed) {
    host = h;
    ghost = std::make_unique<Ghost>(Point{x, y}, [] {
        BooScreen found[16];
        int n = std::min(host.screens(found, 16), 16);
        std::vector<Screen> all;
        for (int i = 0; i < n; i++) all.push_back({rect(found[i].frame), rect(found[i].visible)});
        return all;
    }, seed);
    ghost->lookAround = [](Ghost::Found done) { waiting = std::move(done); host.look(++ticket); };
    courier.clock = [](double ms) { const char *s = host.clock(ms); return std::string(s ? s : ""); };
    courier.box.transmit = [](const std::string &s) { host.transmit(s.c_str()); };
    courier.box.changed = [] { host.keepMail(); };
    applySettings();
}

BooSettings boo_settings(void) { return settings; }
void boo_set_settings(BooSettings s) {
    settings = s;
    if (s.follows) settings.wanders = false;                     // older versions could save both
    applySettings();
}
const char *boo_outfit(int slot) { return outfit[std::clamp(slot, 0, 2)].c_str(); }
void boo_set_outfit(int slot, const char *file) {
    if (slot < 0 || slot > 2) return;
    outfit[slot] = file ? file : "";
    renderer.dress(wornIn(outfit));
}
const char *boo_dialog_style(void) { return dialogStyle.c_str(); }
void boo_set_dialog_style(const char *s) { if (s && *s) dialogStyle = s; }
int boo_take_wish(void) { return std::exchange(wish, int(booNothing)); }

void boo_tick(double dt, double x, double y, bool buttonDown) { mouse = {x, y}; ghost->tick(dt, mouse, buttonDown); }
double boo_next_update(void) { return ghost->nextUpdate(); }
void boo_screens_changed(void) { menu.close(); ghost->refreshScreens(); }
void boo_position(double *x, double *y) { *x = ghost->position.x; *y = ghost->position.y; }
bool boo_home(double *x, double *y) {
    if (!ghost->home) return false;
    *x = ghost->home->x;
    *y = ghost->home->y;
    return true;
}
void boo_set_home(double x, double y) { ghost->home = Point{x, y}; }
BooRect boo_body(void) { Rect r = ghost->bodyRect(); return {r.x, r.y, r.w, r.h}; }
double boo_opacity(void) { return ghost->opacity(); }
bool boo_is_held(void) { return ghost->isHeld(); }
const uint32_t *boo_picture(bool *changed) {
    Renderer::Area where;
    *changed = renderer.refresh(*ghost, where);
    return renderer.pixels;
}
void boo_head(uint32_t *out) { for (int y = 0; y < 20; y++) for (int x = 0; x < 20; x++) *out++ = Sprites::idle.body(0, 17 + x, 9 + y); }
void boo_grab(double x, double y) { ghost->grab({x, y}); }
void boo_let_go(void) { ghost->letGo(); }
void boo_click(int count) {
    if (count == 2 && !ghost->isAsleep()) ghost->twirl();
    else ghost->poke();
}
void boo_found(int which, const BooSpot *spots, int count) {
    if (which != ticket || !waiting) return;
    std::vector<NudgeTarget> targets;
    for (int i = 0; i < count; i++)
        targets.push_back({{spots[i].x, spots[i].y}, spots[i].direction, [which, i] { return host.stillThere(which, i); }});
    auto done = std::move(waiting);
    waiting = nullptr;
    done(std::move(targets));
}

void boo_menu_open(BooArea beside, BooArea screen, int k, double now) {
    if (menu.isOpen) return;
    menu.anchor = area(beside);
    menu.screen = area(screen);
    menu.k = std::max(1, k);
    menu.now = now;
    menu.open();
    keepStill();                                                 // no strolling off while being talked to
}
int boo_menu_pixel(double density) { return menuPixel(density); }
void boo_menu_close(void) { menu.close(); }
bool boo_menu_is_open(void) { return menu.isOpen; }
static int lineAt(Box &b, int x, int y) { return &b == &menu.preview || !b.shown || x < 0 || y < 0 ? -1 : menuItemAt(b.items, b.tops, b.left, b.width, x / menu.k, y / menu.k); }
void boo_menu_move(int box, int x, int y, double now) {
    Box *b = boxOf(box);
    menu.now = now;
    int i = b && menu.isOpen ? lineAt(*b, x, y) : -1;
    if (i >= 0) { menu.inList = b == &menu.list; menu.hover(*b, i); }
}
void boo_menu_click(int box, int x, int y, double now) {
    Box *b = boxOf(box);
    menu.now = now;
    int i = b && menu.isOpen ? lineAt(*b, x, y) : -1;
    if (i >= 0) { menu.hover(*b, i); menu.pick(*b); }
}
void boo_menu_key(int key, double now) { menu.now = now; if (menu.isOpen) menu.key(key); }
void boo_menu_tick(int under, double now) { menu.now = now; if (menu.isOpen) menu.tick(under); }
BooBox boo_box(int which) {
    if (which == booSpeech) return {speechShown, balloon.x, balloon.y, balloon.art.w, balloon.art.h, balloon.version, balloon.art.p.data()};
    if (which == booWriter) return {paperShown, paper.x, paper.y, paper.art.w, paper.art.h, paper.version, paper.art.p.data()};
    if (which == booBoard) return {boardShown, board.x, board.y, board.art.w, board.art.h, board.version, board.art.p.data()};
    Box *b = boxOf(which);
    if (!b) return {};
    return {b->shown, b->area.left, b->area.top, b->area.right - b->area.left, b->area.bottom - b->area.top, b->version, b->pixels.data()};
}

// MARK: Messages

void boo_mail_restore(const char *json) { if (json) courier.box.restore(json); }
const char *boo_mail_saved(void) { static std::string s; s = courier.box.saved(); return s.c_str(); }
void boo_mail_set_device(const char *id) { if (id && courier.box.device.empty()) courier.box.device = id; }
const char *boo_mail_device(void) { return courier.box.device.c_str(); }
const char *boo_mail_code(void) { return courier.box.code.c_str(); }
bool boo_mail_pair(const char *code) { return courier.pair(code ? code : ""); }
BooPairing boo_mail_pairing(void) {
    static Pairing p;
    if (!Pairing::read(courier.box.code, p)) return {};
    return {true, p.secure, p.host.c_str(), p.port, p.key.c_str()};
}
void boo_mail_state(int state) { courier.state = Courier::State(std::clamp(state, int(booAlone), int(booRefused))); }
const char *boo_mail_describe(void) { return courier.describe(); }
void boo_mail_received(const char *json) { if (json) courier.box.receive(json); }
void boo_mail_send(const char *id, const char *text) {
    if (!id || !text || !*text) return;
    courier.box.send(id, text);
    ghost->wake();
    ghost->poke();                                               // he took the message
}
void boo_speech_tick(BooRect inUse, BooArea body, BooArea screen, int k, double now) {
    if (boarding) {
        speechShown = false;
        board.follow({double(settings.scale), settings.weight, double(settings.hidesInFullScreen), double(opensAtLogin), double(settings.follows), double(settings.wanders),
                      settings.sideArea, settings.sleepAfterMinutes, settings.napMinutes, settings.sleepSeeThrough, double(settings.cobwebs), double(settings.nudges),
                      double(canSeeInside)}, style(), area(body), area(screen), std::max(1, k), lettering);
        boardShown = true;
        return;
    }
    if (writing) {                                               // one at a time: new messages wait
        speechShown = false;
        draft.note = refused ? notACode : draft.pairing ? courier.pairingNote() : courier.note();
        paper.follow(draft, style(), area(body), area(screen), std::max(1, k), lettering);
        paperShown = true;
        return;
    }
    courier.tick(*ghost, rect(inUse), now);
    if (!courier.isSpeaking()) { speechShown = false; return; }
    if (menu.isOpen) return;                                     // it would cover the menu
    balloon.follow(courier.words(), style(), area(body), area(screen), std::max(1, k), lettering);
    speechShown = true;
}
void boo_speech_hide(void) { speechShown = paperShown = boardShown = false; }
void boo_speech_click(double now) { if (speechShown) courier.click(*ghost, now); }

// MARK: A newer Boo

int boo_version(void) { return booVersion; }
const char *boo_update_page(void) { return updatePage; }
const char *boo_update_offer(void) { return updateOffer; }
BooUpdate boo_update_read(const char *json) {
    static Update u;
    if (!json || !Update::read(json, "mac", u)) return {};
    return {true, u.version, u.path.c_str(), u.sha256.c_str()};
}
void boo_say(int news) { courier.announce(say(UpdateNews(std::clamp(news, int(booLooking), int(booUnsent))))); }

// MARK: Writing, as in writer.cpp

void boo_write_open(bool pairing) { writing = true; draft.pairing = pairing; keepStill(); }
void boo_write_refuse(void) { refused = true; }
void boo_write_close(void) {
    uint32_t version = paper.version;
    writing = paperShown = refused = false;
    paper = {};
    paper.version = version;                                     // so the next picture counts as new
    draft = {};
    keepStill();
}
bool boo_write_is_open(void) { return writing; }
void boo_write_draft(const char *text, int anchor, int caret, bool showsCaret) {
    if (draft.text != (text ? text : "")) refused = false;
    draft.text = text ? text : "";
    draft.anchor = anchor;
    draft.caret = caret;
    draft.showsCaret = showsCaret;
}
void boo_write_hover(int button) { paper.hot = Paper::Button(std::clamp(button, int(booNoButton), int(booCloseButton))); }
int boo_write_button_at(int x, int y) { return int(paper.buttonAt(x, y)); }
int boo_write_place_at(int x, int y) { return paperShown ? paper.placeAt(x, y) : 0; }
int boo_write_beyond(int place, int rows) { return paperShown ? paper.beyond(place, rows) : place; }
int boo_write_edge(int place, bool end) { return paperShown ? paper.edge(place, end) : place; }
BooArea boo_write_caret(void) { return {paper.caret.left, paper.caret.top, paper.caret.right, paper.caret.bottom}; }

// MARK: The settings, as in settings.cpp

static int take(std::optional<Board::Change> c) {
    if (!c) return booBoardNothing;
    const double v = c->value;
    const bool on = v != 0;
    switch (c->what) {
    case Setting::size: settings.scale = int(v); break;
    case Setting::weight: settings.weight = v; break;
    case Setting::fullScreen: settings.hidesInFullScreen = on; break;
    case Setting::login: return booBoardLogin;
    case Setting::follows: choose(settings.follows, settings.wanders, on); break;
    case Setting::wanders: choose(settings.wanders, settings.follows, on); break;
    case Setting::area: settings.sideArea = v; break;
    case Setting::sleepAfter: settings.sleepAfterMinutes = v; break;
    case Setting::nap: settings.napMinutes = v; break;
    case Setting::seeThrough: settings.sleepSeeThrough = v; break;
    case Setting::cobwebs: settings.cobwebs = on; break;
    case Setting::nudges: settings.nudges = on; break;
    case Setting::inside: return booBoardAccess;
    }
    applySettings();
    return c->done ? booBoardSave : booBoardNothing;
}

void boo_board_open(void) { boarding = true; board.asksForAccess = true; keepStill(); }
void boo_board_close(void) {
    uint32_t version = board.version;
    boarding = boardShown = pressedClose = false;
    board = {};
    board.version = version;                                     // so the next picture counts as new
    keepStill();
}
bool boo_board_is_open(void) { return boarding; }
void boo_board_state(bool login, bool inside, const char *problem) {
    opensAtLogin = login;
    canSeeInside = inside;
    board.problem = problem ? problem : "";
    board.redraw();
}
void boo_board_hover(int x, int y) { board.hover(x, y); }
int boo_board_press(int x, int y) {
    pressedClose = board.isOverClose(x, y);
    return pressedClose ? int(booBoardNothing) : take(board.press(x, y));
}
int boo_board_drag(int x) { return take(board.drag(x)); }
int boo_board_release(int x, int y) {
    if (std::exchange(pressedClose, false) && board.isOverClose(x, y)) return booBoardClose;
    return take(board.release());
}
int boo_board_key(int key) {
    switch (key) {
    case booKeyEscape: return booBoardClose;
    case booKeyUp: return take(board.key(Board::Key::up));
    case booKeyDown: return take(board.key(Board::Key::down));
    case booKeyLeft: return take(board.key(Board::Key::left));
    case booKeyRight: return take(board.key(Board::Key::right));
    case booKeyEnter: return take(board.key(Board::Key::act));
    case booKeyTab: return take(board.key(Board::Key::topic));
    }
    return booBoardNothing;
}
