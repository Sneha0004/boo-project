// Plays the Mac app without a Mac: everything Swift would do, through Core/boo.h.
// Build and run: see mac/README.md. With a folder as argument it also writes what's on screen as .raw files.
#include "../Core/boo.h"
#include "../../windows/src/box.h"
#include "../../windows/src/ghost.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAILED line %d: %s\n", __LINE__, #c); } } while (0)

static const double W = 1440, H = 900;
static double t = 100;
static int askedToLook = 0;
static bool standing = true;
static const char *folder = nullptr;

static int screens(BooScreen *out, int) { out[0] = {{0, 0, W, H}, {0, 70, W, H - 95}}; return 1; }
static void look(int ticket) { askedToLook = ticket; }
static bool stillThere(int, int) { return standing; }
static std::vector<std::string> sent;
static int kept = 0, lettersAsked = 0;
/// Pretend letters: a solid block, as wide as the text is long.
static const uint32_t *letters(const char *s, int widest, int tallest, int k, uint32_t colour, int *w, int *h) {
    static std::vector<uint32_t> block;
    lettersAsked++;
    *w = std::min(widest, int(strlen(s)) * 3 * k); *h = std::min(tallest, 10 * k);
    block.assign(*w * *h, colour);
    return block.data();
}
static const char *clockText(double) { return "21:05"; }
static const BooHost host{screens, look, stillThere, letters, clockText, [](const char *s) { sent.push_back(s); }, [] { kept++; }};
static const BooArea all{0, 25, int(W), int(H) - 70};

static BooArea body() { BooRect b = boo_body(); return {int(b.x), int(H - b.y - b.h), int(b.x + b.w), int(H - b.y)}; }
static void run(double seconds) {
    for (double end = t + seconds; t < end; t += 1 / 30.0) {
        boo_tick(1 / 30.0, -999, -999, false);
        boo_speech_tick({0, 70, W, H - 95}, body(), all, 2, t);
    }
}
static void open(int k = 2) { boo_menu_open(body(), all, k, t); }
/// The middle of a line, found the way a person would: by its place in the list.
static void at(int box, MenuList list, int line, int &x, int &y, int k = 2) {
    Outfit none; std::string style = boo_dialog_style();
    auto items = menuItems(list, {false, false, false, 3, none, style});
    auto p = paintMenu(items, styleNamed(style), -1, false);
    x = (p.art.w / 2) * k; if (list == MenuList::main) line += 2;                       // messages come first, with a line under them
    y = (p.tops[line] + p.tops[line + 1]) / 2 * k;
    (void)box;
    (void)line;
}
static void hover(int box, MenuList list, int line) { int x, y; at(box, list, line, x, y); t += 0.1; boo_menu_move(box, x, y, t); }
static void click(int box, MenuList list, int line) { int x, y; at(box, list, line, x, y); t += 0.1; boo_menu_move(box, x, y, t); boo_menu_click(box, x, y, t); }
static bool overlap(BooBox a, BooBox b, int slack) { return a.x + slack < b.x + b.w && b.x + slack < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
static bool inside(BooBox b) { return b.x >= all.left && b.y >= all.top && b.x + b.w <= all.right && b.y + b.h <= all.bottom; }
static void save(const char *name) {
    if (!folder) return;
    std::vector<uint32_t> s(int(W) * int(H), 0xff808080);
    auto put = [&](int x0, int y0, int w, int h, const uint32_t *p, int scale) {
        for (int y = 0; y < h * scale; y++) for (int x = 0; x < w * scale; x++) {
            uint32_t c = p[y / scale * w + x / scale]; int X = x0 + x, Y = y0 + y;
            if (X < 0 || Y < 0 || X >= W || Y >= H || !(c >> 24)) continue;
            uint32_t &d = s[Y * int(W) + X], rest = 255 - (c >> 24), o = 0;
            for (int i = 0; i < 32; i += 8) o |= std::min(255u, ((c >> i) & 255) + ((d >> i) & 255) * rest / 255) << i;
            d = o;
        }
    };
    bool changed; double x, y; boo_position(&x, &y); int scale = boo_settings().scale;
    const uint32_t *p = boo_picture(&changed);
    put(int(std::round(x - 56 * scale)), int(H - std::round(y - 33 * scale)) - 100 * scale, 112, 100, p, scale);
    for (int b = 0; b < 5; b++) { BooBox box = boo_box(b); if (box.visible) put(box.x, box.y, box.w, box.h, box.pixels, 1); }
    FILE *f = fopen((std::string(folder) + "/" + name + ".raw").c_str(), "wb"); fwrite(s.data(), 4, s.size(), f); fclose(f);
}

int main(int count, char **args) {
    if (count > 1) folder = args[1];
    boo_start(host, 500, 300, 7);
    BooSettings s = boo_settings();
    s.wanders = false; s.sleepAfterMinutes = 0; boo_set_settings(s);
    run(1);
    bool changed;
    boo_picture(&changed);
    CHECK(changed);
    boo_picture(&changed);
    CHECK(!changed);                                             // nothing is drawn twice

    // The menu opens beside him, lines light up, and lists open next to it.
    open();
    CHECK(boo_menu_is_open() && boo_box(booMenu).visible && !boo_box(booList).visible && inside(boo_box(booMenu)));
    uint32_t v = boo_box(booMenu).version;
    hover(booMenu, MenuList::main, 0);
    CHECK(boo_box(booMenu).version != v);
    boo_menu_move(booMenu, 40, 2, t);                            // the edge isn't a line
    hover(booMenu, MenuList::main, 3);
    CHECK(boo_box(booList).visible && !overlap(boo_box(booMenu), boo_box(booList), 8));
    save("dress-up");

    // Pointing at an accessory shows him in it without putting it on.
    CHECK(!boo_box(booPreview).visible);
    hover(booList, MenuList::wardrobe, 3);
    CHECK(boo_box(booPreview).visible && inside(boo_box(booPreview)) && !*boo_outfit(2) && boo_take_wish() == booNothing);
    v = boo_box(booPreview).version;
    hover(booList, MenuList::wardrobe, 1);
    CHECK(boo_box(booPreview).version != v && !*boo_outfit(0));
    save("pointing-at-bow-tie");
    hover(booList, MenuList::wardrobe, 4);
    CHECK(!boo_box(booPreview).visible);                         // "Nothing" has nothing to show

    // Clicking puts it on; clicking it again takes it off.
    click(booList, MenuList::wardrobe, 1);
    CHECK(!strcmp(boo_outfit(0), "bow") && boo_take_wish() == booChanged && boo_take_wish() == booNothing);
    CHECK(boo_menu_is_open() && boo_box(booPreview).visible && inside(boo_box(booPreview)));
    click(booList, MenuList::wardrobe, 3);
    CHECK(!strcmp(boo_outfit(2), "hat") && !strcmp(boo_outfit(0), "bow"));
    boo_picture(&changed);
    CHECK(changed);
    save("bow-tie-and-hat");
    click(booList, MenuList::wardrobe, 2);                       // the cross takes the bow tie's place
    CHECK(!strcmp(boo_outfit(0), "cross"));
    click(booList, MenuList::wardrobe, 2);
    CHECK(!*boo_outfit(0) && boo_box(booPreview).visible);          // still pointing at it
    click(booList, MenuList::wardrobe, 4);
    CHECK(!*boo_outfit(2));
    boo_take_wish();

    // Brushing past another line doesn't close the list at once, resting on it does.
    hover(booMenu, MenuList::main, 4);
    boo_menu_tick(booMenu, t + 0.1);
    int before = boo_box(booList).h;
    boo_menu_tick(booMenu, t + 0.3);
    CHECK(boo_box(booList).h != before);
    // The drawings, and the whole menu changing style.
    save("dialog-box-list");
    click(booList, MenuList::boxes, 1);
    CHECK(!strcmp(boo_dialog_style(), "bat") && boo_take_wish() == booChanged && boo_menu_is_open());
    save("bat");
    click(booList, MenuList::boxes, 0);
    CHECK(!strcmp(boo_dialog_style(), "bubble"));
    boo_menu_close();
    CHECK(!boo_menu_is_open() && !boo_box(booMenu).visible && !boo_box(booList).visible);

    // Choosing a size, quitting and opening the settings close it.
    open(); hover(booMenu, MenuList::main, 2); click(booList, MenuList::sizes, 2);
    CHECK(!boo_menu_is_open() && boo_settings().scale == 4);
    s = boo_settings(); s.scale = 3; boo_set_settings(s); boo_take_wish();
    open(); click(booMenu, MenuList::main, 12); CHECK(!boo_menu_is_open() && boo_take_wish() == booOpenSettings);
    open(); click(booMenu, MenuList::main, 13); CHECK(boo_take_wish() == booQuit);
    open(); click(booMenu, MenuList::main, 0); CHECK(boo_settings().follows && boo_take_wish() == booChanged);
    s = boo_settings(); s.follows = false; boo_set_settings(s);

    // Arrow keys: down to Size, into it, choose Small, out with Escape.
    open();
    for (int i = 0; i < 4; i++) boo_menu_key(booKeyDown, t);
    boo_menu_key(booKeyRight, t); CHECK(boo_box(booList).visible);
    boo_menu_key(booKeyLeft, t); CHECK(!boo_box(booList).visible);
    boo_menu_key(booKeyRight, t); boo_menu_key(booKeyEnter, t); CHECK(boo_settings().scale == 2 && !boo_menu_is_open());
    open(); boo_menu_key(booKeyEscape, t); CHECK(!boo_menu_is_open());
    s = boo_settings(); s.scale = 3; boo_set_settings(s); boo_take_wish();

    // From the menu bar, at the right edge: everything turns to the left and stays on screen.
    boo_menu_open({1400, 12, 1400, 12}, all, 2, t);
    hover(booMenu, MenuList::main, 3); click(booList, MenuList::wardrobe, 0);
    CHECK(inside(boo_box(booMenu)) && inside(boo_box(booList)) && inside(boo_box(booPreview)));
    CHECK(!overlap(boo_box(booMenu), boo_box(booList), 8) && !overlap(boo_box(booList), boo_box(booPreview), 0));
    save("menu-bar");
    boo_menu_close(); boo_set_outfit(1, "");
    boo_menu_open(body(), {0, 0, 1440, 200}, 4, t);              // a tiny screen: smaller pixels rather than off the edge
    CHECK(boo_box(booMenu).h <= 400); boo_menu_close();

    // The dialog box stays small, whatever the screen's scaling.
    CHECK(boo_menu_pixel(1) == 2 && boo_menu_pixel(1.25) == 2 && boo_menu_pixel(1.5) == 2 && boo_menu_pixel(2) == 3);

    // Nudging: he asks what's there, goes, and stops if it's gone.
    open(); click(booMenu, MenuList::main, 6);
    CHECK(askedToLook > 0);
    BooSpot spot{700, 320, 1};
    boo_found(askedToLook - 1, &spot, 1);                        // an old answer
    boo_found(askedToLook, &spot, 1);
    run(12);
    double x, y; boo_position(&x, &y);
    CHECK(std::fabs(x - 661) < 60 && std::fabs(y - 320) < 40);

    // Pairing: only a real code will do, and then the menu offers to send something.
    open(); click(booMenu, MenuList::main, -2); CHECK(!boo_menu_is_open() && boo_take_wish() == booAskForPairing);
    for (auto bad : {"hello", "https://boo.example#short", "http://boo.example#123456789012345678901234", "https://a@b#123456789012345678901234",
                     "https://boo.example/x#123456789012345678901234", "ftp://boo.example#123456789012345678901234", "https://boo.example:0#123456789012345678901234"})
        CHECK(!boo_mail_pair(bad));
    CHECK(!boo_mail_pairing().valid && boo_mail_pair(" https://boo.example#123456789012345678901234\n"));
    BooPairing p = boo_mail_pairing();
    CHECK(p.valid && p.secure && p.port == 443 && !strcmp(p.host, "boo.example") && !strcmp(p.key, "123456789012345678901234") && kept > 0);
    boo_mail_set_device("device-1"); boo_mail_set_device("device-2"); CHECK(!strcmp(boo_mail_device(), "device-1"));
    boo_mail_state(booOnline);
    open(); click(booMenu, MenuList::main, -2); CHECK(boo_take_wish() == booWriteMessage);
    boo_mail_send("id-000001", "hello you"); CHECK(sent.size() == 1 && strstr(sent[0].c_str(), "hello you") && strstr(boo_mail_saved(), "hello you"));
    boo_mail_received(R"({"type":"sent","id":"id-000001"})"); CHECK(!strstr(boo_mail_saved(), "hello you"));

    // A message: he comes out with it, waits for a click, tells the server it was read and goes back.
    run(4);
    double fromX, y0; boo_position(&fromX, &y0);
    boo_mail_received(R"({"type":"message","message":{"id":"m-1","text":"good morning! did you sleep well?","at":5}})");
    boo_mail_received(R"({"type":"message","message":{"id":"m-2","text":"\u0928\u092e\u0938\u094d\u0924\u0947 \ud83d\udc7b","at":6}})");
    CHECK(!boo_box(booSpeech).visible);                          // not before he's there
    run(7);
    boo_position(&x, &y); CHECK(boo_box(booSpeech).visible && inside(boo_box(booSpeech)) && std::fabs(x - fromX) > 100 && lettersAsked == 0);
    save("message");
    run(120); CHECK(boo_box(booSpeech).visible);                 // it doesn't go away by itself
    sent.clear(); boo_speech_click(t); CHECK(sent.size() == 1 && strstr(sent[0].c_str(), "seen") && strstr(sent[0].c_str(), "m-1"));
    run(7); CHECK(boo_box(booSpeech).visible && lettersAsked > 0);  // the second, in the system's letters
    boo_speech_click(t); run(0.2); CHECK(!boo_box(booSpeech).visible);
    run(8); boo_position(&x, &y); CHECK(std::fabs(x - fromX) < 30);
    open(); CHECK(boo_box(booMenu).visible); boo_menu_key(booKeyDown, t); boo_menu_key(booKeyDown, t); boo_menu_key(booKeyEnter, t);
    sent.clear(); run(7); CHECK(boo_box(booSpeech).visible); boo_speech_click(t); run(.2); CHECK(sent.empty() && !boo_box(booSpeech).visible);   // "Show Last Message"
    boo_mail_send("id-000002", "bye"); boo_mail_received(R"({"type":"sent","id":"id-000002"})"); boo_mail_received(R"({"type":"seen","id":"id-000002"})");
    run(2.5); CHECK(boo_box(booSpeech).visible); save("read"); run(6); CHECK(!boo_box(booSpeech).visible);   // "Your message was read", for a moment
    // Writing: a box in the same style at his head. Three lines fit; from the fourth on it gets taller, not wider.
    auto write = [&](const std::string &s, int anchor = -1, int caret = -1) { int n = int(s.size()); boo_write_draft(s.c_str(), anchor < 0 ? n : anchor, caret < 0 ? n : caret, true); run(0.1); return boo_box(booWriter); };
    boo_write_open(false); run(0.1); BooBox w = boo_box(booWriter); CHECK(w.visible && inside(w)); int empty = w.h, wide = w.w; v = w.version;
    run(1); CHECK(boo_box(booWriter).version == v);              // nothing is drawn twice
    w = write("one\ntwo\nthree"); CHECK(w.h == empty && w.w == wide);
    w = write("one\ntwo\nthree\nfour"); CHECK(w.h > empty && w.h < empty + 30 && w.w == wide && inside(w)); save("writing");
    std::string lines; for (int i = 0; i < 30; i++) lines += "line " + std::to_string(i) + "\n";
    w = write(lines); int most = w.h; CHECK(most > empty + 80 && inside(w)); w = write(lines + lines); CHECK(w.h == most);   // then it scrolls
    write("one two\nthree\nfour five");                          // places: 0..7, 8..13, 14..23
    CHECK(boo_write_edge(16, false) == 14 && boo_write_edge(16, true) == 23 && boo_write_edge(3, true) == 7);
    int down = boo_write_beyond(6, 1); CHECK(down >= 8 && down <= 13); down = boo_write_beyond(down, 1); CHECK(down >= 19 && down <= 21);
    CHECK(boo_write_beyond(2, -1) == 0 && boo_write_beyond(20, 1) == 23);
    write("hello there", 0, 5); BooArea c = boo_write_caret(); CHECK(boo_write_place_at(c.left, (c.top + c.bottom) / 2) == 5);
    w = boo_box(booWriter); int sendX = -1, closeX = -1, buttonY = 0;
    for (int y = 0; y < w.h; y += 4) for (int x = 0; x < w.w; x += 4) { int b = boo_write_button_at(x, y); if (b) (b == booSendButton ? sendX : closeX) = x, buttonY = y; }
    CHECK(sendX > 0 && closeX > sendX && buttonY > w.h / 2);
    v = boo_box(booWriter).version; boo_write_hover(booCloseButton); run(0.1); CHECK(boo_box(booWriter).version != v); boo_write_hover(booNoButton);
    write("caf\xc3\xa9 \xf0\x9f\x91\xbb"); CHECK(boo_write_edge(0, true) == 7);   // an emoji takes two places, as in NSString
    boo_set_dialog_style("bat"); run(0.1); CHECK(inside(boo_box(booWriter))); save("writing-bat"); boo_set_dialog_style("bubble");
    // Boo stays put, and a new message waits until the writing is done.
    double wasX; boo_position(&wasX, &y); boo_mail_received(R"({"type":"message","message":{"id":"m-3","text":"are you there?","at":7}})");
    run(10); boo_position(&x, &y); CHECK(std::fabs(x - wasX) < 5 && !boo_box(booSpeech).visible && boo_box(booWriter).h > empty);
    boo_write_close(); CHECK(!boo_box(booWriter).visible); run(7); CHECK(boo_box(booSpeech).visible); boo_speech_click(t); run(8);
    boo_write_open(false); run(0.1); CHECK(boo_box(booWriter).visible && boo_box(booWriter).h == empty); boo_write_close(); run(0.1);

    // The pairing code goes in the same box, with a few words above it. A wrong one is refused until it changes.
    boo_write_open(true); w = write("https://boo.example.workers.dev#abcdefghijklmnopqrstuvwxyz0123456789"); CHECK(w.visible && inside(w) && w.w == wide && w.h > empty); save("pairing-bubble");
    c = boo_write_caret(); CHECK(boo_write_place_at(c.left, (c.top + c.bottom) / 2) == 68);
    v = w.version; boo_write_refuse(); run(0.1); CHECK(boo_box(booWriter).version != v); save("pairing-refused"); v = boo_box(booWriter).version;
    write(""); CHECK(boo_box(booWriter).version != v); boo_set_dialog_style("bat"); run(0.1); CHECK(inside(boo_box(booWriter))); save("pairing-bat"); boo_set_dialog_style("bubble");
    boo_write_close(); run(0.1); boo_write_open(false); run(0.1); CHECK(boo_box(booWriter).h == empty); boo_write_close(); run(0.1);

    CHECK(boo_mail_pair("") && !boo_mail_pairing().valid); boo_mail_state(booAlone); run(8);

    // The settings: every switch, bar and arrow, by mouse and by keys.
    open(); click(booMenu, MenuList::main, 12); CHECK(boo_take_wish() == booOpenSettings);
    BooSettings kept = boo_settings(); const BooSettings original = kept; kept.follows = false; kept.wanders = kept.cobwebs = true; kept.sleepAfterMinutes = kept.napMinutes = 5; boo_set_settings(kept); boo_board_state(false, false, nullptr); boo_board_open(); run(0.1); BooBox bd = boo_box(booBoard); CHECK(bd.visible && inside(bd)); save("settings-bubble");
    v = bd.version; run(1); CHECK(boo_box(booBoard).version == v);                  // nothing is drawn twice
    // Presses everywhere on each topic and sees what can be changed.
    std::set<std::string> touched; int logins = 0, access = 0, closes = 0;
    for (int topic = 0; topic < 4; topic++) {
        for (int y = 0; y < bd.h; y += 6) for (int x = 0; x < bd.w; x += 6) {
            if (y < 40) continue;                                                    // the topics themselves
            boo_set_settings(kept); run(0.02); BooSettings a = kept; int got = boo_board_press(x, y), let = boo_board_release(x, y); BooSettings b = boo_settings();
            logins += got == booBoardLogin; access += got == booBoardAccess; closes += let == booBoardClose;
            auto saw = [&](const char *n, double p, double q) { if (p != q) { touched.insert(n); CHECK(got == booBoardSave || let == booBoardSave); } };
            saw("size", a.scale, b.scale); saw("weight", a.weight, b.weight); saw("area", a.sideArea, b.sideArea); saw("after", a.sleepAfterMinutes, b.sleepAfterMinutes); saw("nap", a.napMinutes, b.napMinutes);
            saw("see", a.sleepSeeThrough, b.sleepSeeThrough); saw("follows", a.follows, b.follows); saw("wanders", a.wanders, b.wanders); saw("webs", a.cobwebs, b.cobwebs); saw("nudges", a.nudges, b.nudges); saw("full", a.hidesInFullScreen, b.hidesInFullScreen);
            CHECK(!(b.follows && b.wanders) && b.scale >= 2 && b.scale <= 4 && b.weight >= 0.5 && b.weight <= 3 && b.sideArea >= 0.05 && b.sideArea <= 0.5 && b.sleepSeeThrough >= 0 && b.sleepSeeThrough <= 0.8);
        }
        boo_board_key(booKeyTab); run(0.05); CHECK(inside(boo_box(booBoard)) && boo_box(booBoard).h == bd.h);
    }
    if (touched.size() != 11 || !logins || !access || !closes) { for (auto &n : touched) printf("%s ", n.c_str()); printf("login %d access %d close %d\n", logins, access, closes); }
    CHECK(touched.size() == 11 && logins && access && closes);
    boo_set_settings(kept); run(0.1); v = boo_box(booBoard).version; boo_board_state(true, true, "No."); run(0.1); CHECK(boo_box(booBoard).version != v);
    boo_board_key(booKeyDown); boo_board_key(booKeyRight); CHECK(boo_settings().scale == std::min(4, kept.scale + 1)); boo_board_key(booKeyDown); boo_board_key(booKeyLeft); CHECK(std::fabs(boo_settings().weight - (kept.weight - 0.05)) < 1e-9);
    boo_set_dialog_style("bat"); run(0.1); CHECK(inside(boo_box(booBoard))); save("settings-bat"); boo_set_dialog_style("bubble");
    kept.sleepAfterMinutes = 7; boo_set_settings(kept); run(0.1); boo_board_key(booKeyTab); boo_board_key(booKeyTab); run(0.1);        // a number that isn't in the list
    boo_board_key(booKeyDown); boo_board_key(booKeyRight); CHECK(boo_settings().sleepAfterMinutes == 10); for (int m : {5, 1, 0, 30}) { boo_board_key(booKeyLeft); CHECK(boo_settings().sleepAfterMinutes == m); }
    boo_set_settings(original);
    CHECK(boo_board_key(booKeyEscape) == booBoardClose); boo_board_close(); run(0.1); CHECK(!boo_box(booBoard).visible);

    // Following and wandering switch each other off, in the menu too, and older saved settings with both are put right.
    { BooSettings both = boo_settings(); const BooSettings original = both; both.follows = both.wanders = true; boo_set_settings(both); CHECK(boo_settings().follows && !boo_settings().wanders);
      open(); click(booMenu, MenuList::main, 1); CHECK(!boo_settings().follows && boo_settings().wanders); if (boo_menu_is_open()) boo_menu_close();
      open(); click(booMenu, MenuList::main, 0); CHECK(boo_settings().follows && !boo_settings().wanders); if (boo_menu_is_open()) boo_menu_close();
      open(); click(booMenu, MenuList::main, 0); CHECK(!boo_settings().follows && !boo_settings().wanders); if (boo_menu_is_open()) boo_menu_close();
      boo_take_wish(); boo_set_settings(original); run(0.1); }

    // Updating: only a sensible offer counts, and he says what's going on.
    open(); click(booMenu, MenuList::main, 11); CHECK(boo_take_wish() == booUpdateBoo);
    std::string sum(64, 'a');
    auto offer = [&](const std::string &version, const std::string &path, const std::string &sha) { return boo_update_read((R"({"version":)" + version + R"(,"mac":{"path":")" + path + R"(","sha256":")" + sha + R"("}})").c_str()); };
    BooUpdate u = offer("12", "12/Boo-mac.zip", sum); CHECK(u.valid && u.version == 12 && !strcmp(u.path, "12/Boo-mac.zip") && sum == u.sha256);
    CHECK(!offer("12", "../Boo.zip", sum).valid && !offer("12", "/Boo.zip", sum).valid && !offer("12", "a@b", sum).valid && !offer("12", "a.zip", "abc").valid && !offer("0", "a.zip", sum).valid && !boo_update_read("<html>").valid);
    boo_say(booLooking); run(0.1); CHECK(boo_box(booSpeech).visible); v = boo_box(booSpeech).version; boo_say(booNewest); run(0.1); CHECK(boo_box(booSpeech).version != v); run(6); CHECK(!boo_box(booSpeech).visible);

    // Picking him up and putting him down.
    boo_position(&x, &y); boo_grab(x, y); CHECK(boo_is_held());
    boo_tick(1 / 60.0, x + 50, y, true); boo_let_go(); CHECK(!boo_is_held());
    CHECK(boo_home(&x, &y));
    uint32_t head[400]; boo_head(head); int solid = 0; for (uint32_t p : head) solid += p >> 24 == 255; CHECK(solid > 150);

    printf("%s\n", failures ? "PROBLEMS" : "mac core ok");
    return failures != 0;
}
