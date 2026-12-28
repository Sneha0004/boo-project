#include "box.h"
#include "wardrobe_data.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace {
const uint32_t ink = 0xff1b1521, light = 0xffe8dce4, bar = 0xffb9afb2, rule = 0xff544858, pink = 0xffff6b8f, red = 0xffbe2850;
const int rowHeight = 12, ruleHeight = 5, choiceHeight = 38;
const int portraitLeft = 13, portraitTop = 4, portraitWidth = 30, portraitHeight = 37;   // head and shoulders

int textWidth(const std::string &s) {
    int w = 0;
    for (char c : s) if (c >= 32 && c < 127) w += font_widths[c - 32];
    return w;
}

int heightOf(const MenuItem &i) { return i.text.empty() ? ruleHeight : i.box ? choiceHeight : rowHeight; }

Extent textArea(const std::vector<MenuItem> &items) {
    Extent size{0, 2};
    for (auto &i : items) {
        size.w = std::max(size.w, textWidth(i.text) + 16 + (i.box ? bat_w + 8 : 0));
        size.h += heightOf(i);
    }
    return size;
}

/// A box with room for this much text.
Art frame(BoxStyle style, int tw, int th) {
    return style == BoxStyle::bubble ? stretched(style, std::max(0, tw + 11 - bubble_w), std::max(0, th - 4))
                                     : stretched(style, std::max(0, (tw + 18 - bat_w + 1) / 2), std::max(0, th - 6));
}

/// The small boxes are drawn in pixels as big as Boo's own; what's inside is a little finer.
int bigPixel(int k) { return std::max(1, int(std::round(1.5 * k))); }

/// A small box with room for this many screen pixels inside.
struct Small { Art art; int big, needH; };
Small small(BoxStyle style, int innerW, int innerH, int k) {
    int big = bigPixel(k), needW = (innerW + big - 1) / big, needH = (innerH + big - 1) / big;
    bool bubble = style == BoxStyle::bubble;
    return {bubble ? stretched(style, std::max(0, needW - bubble_w), std::max(0, needH + 10 - bubble_h))
                   : stretched(style, std::max(0, (needW + 14 - bat_w + 1) / 2), std::max(0, needH - 9)), big, needH};
}

/// Scales it up, turned round if need be so the tail still points at Boo, and says where the inside is.
Art spread(const Small &s, BoxStyle style, bool mirrored, int &left, int &top, int &innerW, int &innerH) {
    bool bubble = style == BoxStyle::bubble;
    const Art &a = s.art;
    Art out{a.w * s.big, a.h * s.big, {}};
    out.p.resize(out.w * out.h);
    for (int y = 0; y < out.h; y++) for (int x = 0; x < out.w; x++) {
        int from = x / s.big;
        out.p[y * out.w + x] = a.p[y / s.big * a.w + (mirrored && bubble ? a.w - 1 - from : from)];
    }
    innerW = (a.w - (bubble ? 9 : 14)) * s.big;
    innerH = bubble ? (a.h - 10) * s.big : std::max(s.needH, 9) * s.big;
    left = (bubble ? 4 : 7) * s.big;
    top = (bubble ? 3 : 12) * s.big;
    if (mirrored && bubble) left = out.w - left - innerW;
    return out;
}
} // namespace

/// Stretches the drawing to fit: only its straight parts get longer, the corners, ears and tail stay as drawn.
Art stretched(BoxStyle style, int wide, int tall) {
    bool bubble = style == BoxStyle::bubble;
    int w = bubble ? bubble_w : bat_w, h = bubble ? bubble_h : bat_h;
    std::vector<uint32_t> drawn;
    drawn.reserve(w * h);
    auto unroll = [&](const uint32_t *pal, const uint16_t *runs, size_t n) {
        for (size_t i = 0; i < n; i += 2) drawn.insert(drawn.end(), runs[i], pal[runs[i + 1]]);
    };
    if (bubble) unroll(bubble_pal, bubble_runs, std::size(bubble_runs));
    else unroll(bat_pal, bat_runs, std::size(bat_runs));

    std::vector<int> columns, rows;
    int row = bubble ? 7 : 14;
    for (int x = 0; x < w; x++) columns.insert(columns.end(), 1 + ((bubble ? x == 14 : x == 8 || x == 45) ? wide : 0), x);
    for (int y = 0; y < h; y++) rows.insert(rows.end(), 1 + (y == row ? tall : 0), y);

    Art a{int(columns.size()), int(rows.size()), {}};
    a.p.resize(a.w * a.h);
    for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) a.p[y * a.w + x] = drawn[rows[y] * w + columns[x]];

    // Fill the inside: everything the outside can't reach.
    std::vector<char> outside((a.w + 2) * (a.h + 2));
    std::vector<int> open{0};
    outside[0] = 1;
    while (!open.empty()) {
        int at = open.back(), x = at % (a.w + 2), y = at / (a.w + 2);
        open.pop_back();
        for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            int i = x + dx, j = y + dy;
            if (i < 0 || j < 0 || i > a.w + 1 || j > a.h + 1 || outside[j * (a.w + 2) + i]) continue;
            if (i >= 1 && j >= 1 && i <= a.w && j <= a.h && a.p[(j - 1) * a.w + i - 1]) continue;
            outside[j * (a.w + 2) + i] = 1;
            open.push_back(j * (a.w + 2) + i);
        }
    }
    for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++)
        if (!a.p[y * a.w + x] && !outside[(y + 1) * (a.w + 2) + x + 1]) a.p[y * a.w + x] = ink;
    return a;
}

void enlarge(const Art &a, int k, uint32_t *bits) {
    int w = a.w * k;
    for (int r = 0; r < a.h; r++) {
        uint32_t *row = bits + r * k * w, *out = row;
        for (int x = 0; x < a.w; x++) out = std::fill_n(out, k, a.p[r * a.w + x]);
        for (int i = 1; i < k; i++) std::copy_n(row, w, row + i * w);
    }
}

// MARK: What the menu says

std::vector<MenuItem> menuItems(MenuList list, const MenuState &s) {
    std::vector<MenuItem> items;
    switch (list) {
    case MenuList::sizes:
        for (int i = 0; i < 3; i++) items.push_back({cmdSmall + i, std::array{"Small", "Medium", "Large"}[i], s.scale == i + 2});
        break;
    case MenuList::wardrobe:
        for (size_t i = 0; i < wardrobe().size(); i++) {
            auto &a = wardrobe()[i];
            items.push_back({cmdDress + int(i), a.name, s.outfit[a.slot] == a.file});
            items.back().shows = &a;
        }
        items.push_back({cmdUndress, "Nothing", !std::any_of(s.outfit.begin(), s.outfit.end(), [](auto &o) { return !o.empty(); })});
        break;
    case MenuList::boxes:
        items = {{cmdBubble, "Bubble", s.box == "bubble"}, {cmdBat, "Bat", s.box != "bubble"}};
        for (int i = 0; i < 2; i++) { items[i].box = i ? BoxStyle::bat : BoxStyle::bubble; }
        break;
    case MenuList::main:
        items = {{cmdFollow, "Follow My Cursor", s.follows}, {cmdWander, "Wander Around", s.wanders},
                 {0, "Size", false, MenuList::sizes}, {0, "Dress Up", false, MenuList::wardrobe}, {0, "Dialog Box", false, MenuList::boxes}, {},
                 {cmdNudge, "Nudge Something"}, {cmdTwirl, "Twirl"}, {cmdSleep, s.asleep ? "Wake Up" : "Go to Sleep"},
                 {cmdCome, "Come Here"}, {}, {cmdUpdate, "Update Boo"}, {cmdSettings, "Settings"}, {cmdQuit, "Quit Boo"}};
        break;
    }
    if (list == MenuList::main) {
        // Messages go first, on their own. Everything below keeps its order.
        std::vector<MenuItem> first{{s.paired ? cmdSend : cmdPair, s.paired ? "Send a Message" : "Pair with Someone"}};
        if (s.canRepeat) first.push_back({cmdRepeat, "Show Last Message"});
        first.push_back({});
        items.insert(items.begin(), first.begin(), first.end());
        if (s.paired) items.insert(items.end() - 3, {cmdPair, "Pairing"});
    }
    return items;
}

void changeOutfit(Outfit &outfit, int command) {
    if (command == cmdUndress) outfit = {};
    if (command < cmdDress || size_t(command - cmdDress) >= wardrobe().size()) return;
    auto &a = wardrobe()[command - cmdDress];
    auto &place = outfit[a.slot];
    place = place == a.file ? "" : a.file;
}

std::vector<const Accessory *> wornIn(const Outfit &outfit) {
    std::vector<const Accessory *> worn;
    for (auto &a : wardrobe()) if (outfit[a.slot] == a.file) worn.push_back(&a);
    return worn;
}

// MARK: Drawing the dialog box

int menuPixel(double scaling) { return std::max(1, int(std::round(1.6 * scaling))); }

int menuTextTop(BoxStyle style) { return style == BoxStyle::bubble ? 5 : 13; }

Extent menuSize(const std::vector<MenuItem> &items, BoxStyle style) {
    Extent text = textArea(items);
    Art a = frame(style, text.w, text.h);
    return {a.w, a.h};
}

MenuPicture paintMenu(const std::vector<MenuItem> &items, BoxStyle style, int hot, bool mirrored) {
    Extent text = textArea(items);
    MenuPicture m{frame(style, text.w, text.h), {}, style == BoxStyle::bubble ? 5 : 9, 0};
    Art &a = m.art;
    int tw = m.width = a.w - (style == BoxStyle::bubble ? 11 : 18), y = menuTextTop(style);
    if (mirrored && style == BoxStyle::bubble) {                 // so the tail still points at Boo
        for (int r = 0; r < a.h; r++) std::reverse(a.p.begin() + r * a.w, a.p.begin() + (r + 1) * a.w);
        m.left = a.w - m.left - tw;
    }
    int left = m.left;
    auto dot = [&](int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < a.w && y < a.h) a.p[y * a.w + x] = c; };
    auto write = [&](int x, int y, const std::string &s, uint32_t c) {
        for (char ch : s) {
            if (ch < 32 || ch >= 127) continue;
            for (int r = 0; r < 14; r++) for (int i = 0; i < 16; i++) if (font_rows[ch - 32][r] >> i & 1) dot(x + i, y + r, c);
            x += font_widths[ch - 32];
        }
    };

    for (size_t i = 0; i < items.size(); i++) {
        auto &item = items[i];
        m.tops.push_back(y);
        if (item.text.empty()) {
            for (int x = left + 3; x < left + tw - 3; x++) dot(x, y + 2, rule);
            y += ruleHeight;
            continue;
        }
        bool on = int(i) == hot;
        int tall = heightOf(item), middle = y + (tall - rowHeight) / 2 - 1;
        if (on) for (int r = 0; r < tall; r++) for (int x = 0; x < tw; x++)
            if ((r && r < tall - 1) || (x && x < tw - 1)) dot(left + x, y + r, item.box ? rule : bar);
        uint32_t c = on && !item.box ? ink : light;
        if (item.box) {                                          // the drawing itself, as drawn
            Art sample = stretched(*item.box, 0, 0);
            int x0 = left + 11 + (bat_w - sample.w) / 2, y0 = y + (tall - sample.h) / 2;
            for (int j = 0; j < sample.h; j++) for (int i = 0; i < sample.w; i++)
                if (uint32_t p = sample.p[j * sample.w + i]) dot(x0 + i, y0 + j, p);
        }
        write(left + 10 + (item.box ? bat_w + 8 : 0), middle, item.text, c);
        if (item.ticked) {
            const char *const *heart = emotePixels(Emote::heart, 0);
            for (int r = 0; heart[r]; r++) for (int x = 0; heart[r][x]; x++) if (heart[r][x] == '#') dot(left + 3 + x, middle + 4 + r, on && !item.box ? red : pink);
        }
        if (item.opens != MenuList::main) for (int x = 0; x < 3; x++) for (int r = x; r < 5 - x; r++) dot(left + tw - 6 + x, y + 3 + r, c);
        y += tall;
    }
    m.tops.push_back(y);
    return m;
}

int menuItemAt(const std::vector<MenuItem> &items, const std::vector<int> &tops, int left, int width, int x, int y) {
    if (x < left - 3 || x >= left + width + 3) return -1;
    for (size_t i = 0; i + 1 < tops.size(); i++)
        if (y >= tops[i] && y < tops[i + 1]) return items[i].text.empty() ? -1 : int(i);
    return -1;
}

static Small previewBox(BoxStyle style, int k) {
    return small(style, portraitWidth * k + (style == BoxStyle::bubble ? 8 * bigPixel(k) : 0), portraitHeight * k, k);
}

Extent previewSize(BoxStyle style, int k) {
    Small s = previewBox(style, k);
    return {s.art.w * s.big, s.art.h * s.big};
}

Art paintPreview(BoxStyle style, const Strip &strip, int frame, bool mirrored, int k) {
    int left, top, innerW, innerH;
    Art out = spread(previewBox(style, k), style, mirrored, left, top, innerW, innerH);
    int x0 = left + (innerW - portraitWidth * k) / 2, y0 = top + (innerH - portraitHeight * k) / 2;
    for (int j = 0; j < portraitHeight * k; j++) for (int i = 0; i < portraitWidth * k; i++) {
        uint32_t p = strip.body(std::max(frame, 0), portraitLeft + i / k, portraitTop + j / k);
        if (p >> 24 > 200 && x0 + i >= 0 && x0 + i < out.w && y0 + j >= 0 && y0 + j < out.h) out.p[(y0 + j) * out.w + x0 + i] = p | 0xff000000;
    }
    return out;
}

// MARK: The dialogue bubble

static std::u32string decode(const std::string &s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i++];
        int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        char32_t v = more ? c & (0x3f >> more) : c;
        while (more-- && i < s.size()) v = v << 6 | (s[i++] & 0x3f);
        out += v;
    }
    return out;
}

static std::string encode(const std::u32string &s) {
    std::string out;
    for (char32_t c : s) {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xc0 | c >> 6); out += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { out += char(0xe0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
        else { out += char(0xf0 | c >> 18); out += char(0x80 | (c >> 12 & 63)); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
    }
    return out;
}

static bool within(char32_t c, std::initializer_list<std::pair<char32_t, char32_t>> ranges) {
    for (auto [from, to] : ranges) if (c >= from && c <= to) return true;
    return false;
}
static bool isBlank(char32_t c) { return c == ' ' || c == '\t' || c == 0xa0 || c == 0x2009 || c == 0x202f; }
static bool isRightToLeft(char32_t c) { return within(c, {{0x590, 0x8ff}, {0xfb1d, 0xfdff}, {0xfe70, 0xfefe}}); }
/// Letters written without spaces between words, so a line may end after any of them.
static bool standsAlone(char32_t c) { return within(c, {{0x2e80, 0x9fff}, {0xac00, 0xd7af}, {0xff00, 0xffef}, {0x20000, 0x3ffff}}); }
static bool isIndic(char32_t c) { return c >= 0x900 && c < 0xd80; }
/// Belongs to the character before it: accents, vowel signs, skin tones.
static bool extends(char32_t c) {
    if (isIndic(c)) { int i = c & 0x7f; return i <= 3 || i == 0x3a || i == 0x3b || i == 0x3c || (i >= 0x3e && i <= 0x4f) || (i >= 0x51 && i <= 0x57) || i == 0x62 || i == 0x63; }
    return within(c, {{0x300, 0x36f}, {0x200d, 0x200d}, {0x20d0, 0x20ff}, {0xfe00, 0xfe0f}, {0x1f3fb, 0x1f3ff}, {0xe0020, 0xe007f}});
}
static bool isEmoji(const std::u32string &t, size_t i) {
    if (i + 1 < t.size() && (t[i + 1] == 0xfe0f || t[i + 1] == 0x20e3)) return true;
    return within(t[i], {{0x1f000, 0x1faff}, {0x2600, 0x27bf}, {0x2300, 0x23ff}, {0x2b00, 0x2bff}});
}
/// Where the next character starts, as a person counts them: a family is one emoji.
static size_t after(const std::u32string &t, size_t i) {
    auto flag = [&](size_t n) { return n < t.size() && within(t[n], {{0x1f1e6, 0x1f1ff}}); };
    size_t j = flag(i) && flag(i + 1) ? i + 2 : i + 1;
    while (j < t.size() && t[j] != '\n' && (extends(t[j]) || t[j - 1] == 0x200d || (isIndic(t[j]) && isIndic(t[j - 1]) && (t[j - 1] & 0x7f) == 0x4d))) j++;
    return j;
}
/// How Boo's own letters write this one, or nothing if they can't.
static const char *inOurs(char32_t c) {
    static char one[2];
    switch (c) {
    case 0x2018: case 0x2019: return "'";
    case 0x201c: case 0x201d: return "\"";
    case 0x2013: case 0x2014: return "-";
    case 0x2026: return "...";
    case 0x200b: case 0x200e: case 0x200f: case 0xfeff: case '\r': return "";
    }
    if (isBlank(c)) return " ";
    if (c < 32 || c > 126) return nullptr;
    one[0] = char(c);
    return one;
}

/// A word or an emoji in the system's letters. Kept for a while, since writing asks for the same ones at every key.
static std::shared_ptr<const Art> systemLetters(const std::u32string &s, int k, uint32_t colour, const Lettering &other) {
    static std::map<std::tuple<std::u32string, int, uint32_t>, std::shared_ptr<const Art>> kept;
    if (kept.size() > 400) kept.clear();
    auto &found = kept[{s, k, colour}];
    if (!found) {
        Art a = other(encode(s), 4000 * k, 40 * k, k, colour);
        found = std::make_shared<Art>(a.w ? std::move(a) : Art{4 * k, 9 * k, std::vector<uint32_t>(size_t(36) * k * k)});
    }
    return found;
}

/// Puts text in lines: Boo's own pixel letters where they'll do, the system's for Hindi, emoji and the rest.
static Sheet arrange(const std::string &text, int room, int k, uint32_t colour, const Lettering &other) {
    const std::u32string t = decode(text);
    Sheet s;
    s.spots.resize(t.size() + 1);
    s.rows.emplace_back();
    int x = 0, unit = 0;
    for (char32_t c : t) { s.units.push_back(unit); unit += c > 0xffff ? 2 : 1; }
    s.units.push_back(unit);
    auto here = [&] { return Sheet::Spot{int(s.rows.size()) - 1, x}; };
    auto newRow = [&] { s.rows.emplace_back(); x = 0; };
    auto put = [&](int w, char ours, std::shared_ptr<const Art> art) {
        s.rows.back().glyphs.push_back({x, w, ours, std::move(art)});
        x += w;
        s.rows.back().w = x;
    };
    auto width = [&](size_t i) { int w = 0; for (const char *c = inOurs(t[i]); *c; c++) w += small_widths[*c - 32] * k; return w; };
    std::function<void(size_t, size_t)> foreign = [&](size_t from, size_t to) {
        auto art = systemLetters(t.substr(from, to - from), k, colour, other);
        std::vector<size_t> parts;
        for (size_t i = from; i < to; i = after(t, i)) parts.push_back(i);
        if (art->w > room && parts.size() > 1) {                 // longer than a whole line
            foreign(from, parts[parts.size() / 2]);
            return foreign(parts[parts.size() / 2], to);
        }
        if (x && x + art->w > room) newRow();
        for (size_t n = 0; n < parts.size(); n++)
            for (size_t i = parts[n]; i < (n + 1 < parts.size() ? parts[n + 1] : to); i++) s.spots[i] = {here().row, x + int(art->w * n / parts.size())};
        put(art->w, 0, art);
    };
    for (size_t i = 0; i < t.size();) {
        if (t[i] == '\n') { s.spots[i++] = here(); newRow(); continue; }
        if (isBlank(t[i])) { s.spots[i++] = here(); x += small_widths[0] * k; continue; }        // may hang over the end
        size_t j = after(t, i);
        if (isEmoji(t, i) || standsAlone(t[i])) { foreign(i, j); i = j; continue; }
        j = i;
        bool plain = true;
        int w = 0;
        for (; j < t.size() && t[j] != '\n' && !isBlank(t[j]) && !isEmoji(t, j) && !standsAlone(t[j]); j++)
            if (inOurs(t[j])) w += width(j); else plain = false;
        if (!plain) { foreign(i, j); i = j; continue; }
        if (x && x + w > room) newRow();
        for (; i < j; i++) {
            if (x && x + width(i) > room) newRow();              // a word wider than a whole line
            s.spots[i] = here();
            std::string letters = inOurs(t[i]);
            for (char c : letters) put(small_widths[c - 32] * k, c, nullptr);
        }
    }
    s.spots[t.size()] = here();
    int top = 0;
    for (auto &r : s.rows) {
        r.top = top;
        r.h = 9 * k;
        for (auto &g : r.glyphs) if (g.art) r.h = std::max(r.h, g.art->h);
        top += r.h;
    }
    return s;
}

/// Puts one picture on another, inside `where`.
static void stamp(Art &to, const Art &t, int x0, int y0, Area where) {
    where = {std::max(where.left, 0), std::max(where.top, 0), std::min(where.right, to.w), std::min(where.bottom, to.h)};
    for (int j = std::max(0, where.top - y0); j < t.h && y0 + j < where.bottom; j++)
        for (int i = std::max(0, where.left - x0); i < t.w && x0 + i < where.right; i++) {
            uint32_t c = t.p[j * t.w + i], rest = 255 - (c >> 24);
            if (rest == 255) continue;
            uint32_t &p = to.p[(y0 + j) * to.w + x0 + i], sum = 0;
            for (int shift = 0; shift < 32; shift += 8)
                sum |= std::min<uint32_t>(255, (c >> shift & 255) + (p >> shift & 255) * rest / 255) << shift;
            p = sum;
        }
}

static Art drawn(const Sheet &s, int k, uint32_t colour) {
    int w = k;
    for (auto &r : s.rows) w = std::max(w, r.w);
    Art t{w, s.height(), {}};
    t.p.resize(size_t(t.w) * t.h);
    for (auto &r : s.rows) for (auto &g : r.glyphs) {
        if (g.art) { stamp(t, *g.art, g.x, r.top + (r.h - g.art->h) / 2, {0, 0, t.w, t.h}); continue; }
        int top = r.top + (r.h - 9 * k) / 2;
        for (int j = 0; j < 9 * k; j++) for (int i = 0; i < 12 * k && g.x + i < t.w; i++)
            if (small_rows[g.ours - 32][j / k] >> (i / k) & 1) t.p[(top + j) * t.w + g.x + i] = colour;
    }
    return t;
}

/// Text that fits: what's too much ends in dots.
static Art lay(const std::string &text, int widest, int tallest, int k, uint32_t colour, const Lettering &other) {
    // Arabic and Hebrew run the other way, which only the system knows how to do.
    for (char32_t c : decode(text)) if (isRightToLeft(c)) return other(text, widest, tallest, k, colour);
    Sheet s = arrange(text, widest, k, colour, other);
    if (s.height() > tallest && s.rows.size() > 1) {
        while (s.rows.size() > 1 && s.height() > tallest) s.rows.pop_back();
        auto &r = s.rows.back();
        const int dot = small_widths['.' - 32] * k;
        while (!r.glyphs.empty() && r.w + 3 * dot > widest) { r.w = r.glyphs.back().x; r.glyphs.pop_back(); }
        for (int i = 0; i < 3; i++) { r.glyphs.push_back({r.w, dot, '.', nullptr}); r.w += dot; }
    }
    return drawn(s, k, colour);
}

/// Over Boo's head with the tail pointing at him, or beside it when there's no room above. `more` is what it may still grow.
static void settle(const Art &art, bool bubble, bool flip, const Area &body, const Area &screen, int k, int more, int &x, int &y) {
    int middle = (body.left + body.right) / 2;
    x = bubble ? (flip ? middle - art.w + 4 * k : middle - 4 * k) : middle - art.w / 2;
    y = body.top - art.h + (bubble ? 2 * k : 0);
    if (y - more < screen.top) {
        y = std::max(screen.top, std::min(body.top, screen.bottom - art.h - more));
        x = body.right + art.w <= screen.right ? body.right : body.left - art.w;
    }
    x = std::clamp(x, screen.left, std::max(screen.left, screen.right - art.w));
}
static bool pointsLeft(const Art &art, BoxStyle style, const Area &body, const Area &screen) {
    return style == BoxStyle::bubble && (body.left + body.right) / 2 + art.w > screen.right;
}

void Balloon::paint(const Lettering &other) {
    const bool bubble = style == BoxStyle::bubble;
    const int edges = 30 * bigPixel(k);        // more than either drawing needs around the text
    const int mostW = std::max(40 * k, roomW - edges);
    Art under;
    if (!words.footer.empty()) under = lay(words.footer, std::min(170 * k, mostW), 18 * k, k, 0xffaa9ea8, other);
    const int gap = under.h ? 2 * k : 0, mostH = std::max(9 * k, roomH - edges - gap - under.h);
    Art text;
    for (int wide : {84, 120, 170, 230}) {     // narrow for a few words, wider when it would get tall
        text = lay(words.text, std::min(wide * k, mostW), mostH, k, words.notice ? 0xffff8fab : light, other);
        if (text.h <= 48 * k) break;
    }
    int textW = std::max(text.w, under.w), textH = text.h + gap + under.h, left, top, innerW, innerH;
    art = spread(small(style, textW + 4 * k + (bubble ? 9 * bigPixel(k) : 0), textH + 2 * k, k), style, mirrored, left, top, innerW, innerH);
    auto put = [&](const Art &t, int y0) { stamp(art, t, bubble ? left + 2 * k : left + (innerW - t.w) / 2, y0, {0, 0, art.w, art.h}); };
    int y = top + (innerH - textH) / 2;
    put(text, y);
    put(under, y + text.h + gap);
    version++;
}

void Balloon::follow(const Words &w, BoxStyle s, const Area &body, const Area &screen, int size, const Lettering &other) {
    int acrossW = screen.right - screen.left, acrossH = screen.bottom - screen.top;
    if (!version || w.text != words.text || w.footer != words.footer || w.notice != words.notice || s != style || size != k || acrossW != roomW || acrossH != roomH) {
        words = w;
        style = s;
        k = size;
        roomW = acrossW;
        roomH = acrossH;
        paint(other);
    }
    if (bool flip = pointsLeft(art, style, body, screen); flip != mirrored) { mirrored = flip; paint(other); }
    settle(art, style == BoxStyle::bubble, mirrored, body, screen, k, 0, x, y);
}

// MARK: Writing a message

void Paper::paint(const Lettering &other) {
    const bool bubble = style == BoxStyle::bubble;
    const uint32_t dim = 0xffaa9ea8;
    const int edges = 30 * bigPixel(k), room = std::min(150 * k, std::max(40 * k, roomW - edges));
    sheet = arrange(draft.text, room, k, light, other);

    // What the code is for goes above it.
    Art intro;
    if (draft.pairing) intro = lay("Both Boos need the same code. Anyone who has it can read and send your messages, so share it only with your person. Empty it to stop.",
                                   room, 63 * k, k, dim, other);
    const int over = intro.h ? intro.h + 4 * k : 0;

    // Three lines to begin with. From the fourth on the box grows, and past ten the text scrolls.
    Art note;
    if (!draft.note.empty()) note = lay(draft.note, room, 27 * k, k, 0xffff8fab, other);
    const int under = 3 * k + 9 * k + (note.h ? note.h + k : 0), others = over + under;
    const int least = 27 * k, most = std::max(least, std::min(90 * k, roomH - edges - others)), tall = std::clamp(sheet.height(), least, most);
    mayGrow = most - tall;
    const size_t at = indexOf(draft.caret);
    const Sheet::Spot spot = sheet.spots[at];
    const Sheet::Row &row = sheet.rows[spot.row];
    scroll = std::clamp(scroll, std::max(0, row.top + row.h - tall), row.top);
    scroll = std::clamp(scroll, 0, std::max(0, sheet.height() - tall));

    int left, top, innerW, innerH;
    art = spread(small(style, room + 4 * k + (bubble ? 9 * bigPixel(k) : 0), tall + others + 2 * k, k), style, mirrored, left, top, innerW, innerH);
    textLeft = bubble ? left + 2 * k : left + (innerW - room) / 2;
    textTop = top + (innerH - tall - others) / 2 + over;
    if (intro.h) stamp(art, intro, textLeft, textTop - over, {0, 0, art.w, art.h});
    const Area page{textLeft - 2 * k, textTop, textLeft + room + 2 * k, textTop + tall};
    auto fill = [&](Area a, uint32_t c) {
        a = {std::max(a.left, page.left), std::max(a.top, page.top), std::min(a.right, page.right), std::min(a.bottom, page.bottom)};
        for (int j = a.top; j < a.bottom; j++) for (int i = a.left; i < a.right; i++) art.p[j * art.w + i] = c;
    };

    const size_t from = std::min(at, indexOf(draft.anchor)), to = std::max(at, indexOf(draft.anchor));
    for (int r = sheet.spots[from].row; from != to && r <= sheet.spots[to].row; r++) {
        auto &line = sheet.rows[r];
        int a = r == sheet.spots[from].row ? sheet.spots[from].x : 0, z = r == sheet.spots[to].row ? sheet.spots[to].x : line.w + 2 * k, y0 = textTop + line.top - scroll;
        fill({textLeft + a - k, y0, textLeft + z, y0 + line.h}, 0xff6a5a80);
    }
    if (draft.text.empty()) stamp(art, lay(draft.pairing ? "Paste the code here..." : "Write something...", room, 9 * k, k, 0xff74687a, other), textLeft, textTop, page);
    else stamp(art, drawn(sheet, k, light), textLeft, textTop - scroll, page);
    const int caretTop = textTop + row.top - scroll + (row.h - 9 * k) / 2, caretX = textLeft + std::min(spot.x, room + k) - k;
    caret = {caretX, caretTop, caretX + k, caretTop + 9 * k};
    if (draft.showsCaret && from == to) fill(caret, light);

    int y0 = textTop + tall + 3 * k;
    if (note.h) { stamp(art, note, textLeft, y0, {0, 0, art.w, art.h}); y0 += note.h + k; }
    const bool ready = draft.pairing || draft.text.find_first_not_of(" \n\t") != std::string::npos;
    Art first = lay(draft.pairing ? "Enter to save" : "Enter to send", room, 9 * k, k, ready && hot == Button::send ? 0xffffffff : ready ? light : 0xff74687a, other);
    Art last = lay("Esc to close", room, 9 * k, k, hot == Button::close ? 0xffffffff : dim, other);
    stamp(art, first, textLeft, y0, {0, 0, art.w, art.h});
    stamp(art, last, textLeft + room - last.w, y0, {0, 0, art.w, art.h});
    send = {textLeft - 2 * k, y0 - 2 * k, textLeft + first.w + 2 * k, y0 + 11 * k};
    close = {textLeft + room - last.w - 2 * k, y0 - 2 * k, textLeft + room + 2 * k, y0 + 11 * k};
    lit = hot;
    version++;
}

void Paper::follow(const Draft &d, BoxStyle s, const Area &body, const Area &screen, int size, const Lettering &other) {
    int acrossW = screen.right - screen.left, acrossH = screen.bottom - screen.top;
    if (!version || !(d == draft) || hot != lit || s != style || size != k || acrossW != roomW || acrossH != roomH) {
        draft = d;
        style = s;
        k = size;
        roomW = acrossW;
        roomH = acrossH;
        paint(other);
    }
    if (bool flip = pointsLeft(art, style, body, screen); flip != mirrored) { mirrored = flip; paint(other); }
    settle(art, style == BoxStyle::bubble, mirrored, body, screen, k, mayGrow, x, y);
}

size_t Paper::indexOf(int place) const {
    return std::min<size_t>(std::lower_bound(sheet.units.begin(), sheet.units.end(), place) - sheet.units.begin(), sheet.units.size() - 1);
}
int Paper::nearest(int row, int x0) const {
    int best = -1, off = 0;
    for (size_t i = 0; i < sheet.spots.size(); i++) {
        if (sheet.spots[i].row != row) continue;
        int d = std::abs(sheet.spots[i].x - x0);
        if (best < 0 || d < off) { best = int(i); off = d; }
    }
    return best < 0 ? 0 : sheet.units[best];
}
int Paper::placeAt(int px, int py) const {
    int y0 = py - textTop + scroll, row = 0;
    while (row + 1 < int(sheet.rows.size()) && y0 >= sheet.rows[row + 1].top) row++;
    return nearest(row, px - textLeft);
}
int Paper::beyond(int place, int rows) {
    Sheet::Spot spot = sheet.spots[indexOf(place)];
    if (columnFor != place) column = spot.x;
    int row = spot.row + rows;
    columnFor = row < 0 ? 0 : row >= int(sheet.rows.size()) ? sheet.units.back() : nearest(row, column);
    return columnFor;
}
int Paper::edge(int place, bool end) const {
    int row = sheet.spots[indexOf(place)].row;
    return nearest(row, end ? 1 << 28 : 0);
}
Paper::Button Paper::buttonAt(int px, int py) const {
    auto in = [&](const Area &a) { return px >= a.left && px < a.right && py >= a.top && py < a.bottom; };
    return in(send) ? Button::send : in(close) ? Button::close : Button::none;
}

// MARK: Settings

namespace {
enum class Control { sizes, slider, toggle, steps };
struct Knob { Setting what; Control control; const char *label; double lo = 0, hi = 1; };
struct Topic { const char *name; std::vector<Knob> knobs; const char *note = nullptr, *other = nullptr; };       // `other` on the Mac
using enum Setting;
const std::vector<Topic> &allTopics() {
    static const std::vector<Topic> all{
        {"Boo", {{size, Control::sizes, "Size", 2, 4}, {weight, Control::slider, "Weight", 0.5, 3}, {fullScreen, Control::toggle, "Hide in full screen"},
                 {login, Control::toggle, "Open at login"}}},
        {"Moving", {{follows, Control::toggle, "Follow my cursor"}, {wanders, Control::toggle, "Wander around"}, {area, Control::slider, "Area on each side", 0.05, 0.5}},
         "Boo mostly keeps to this much of the screen on the left and right. Drag him anywhere else and he stays around there."},
        {"Sleeping", {{sleepAfter, Control::steps, "Fall asleep after"}, {nap, Control::steps, "Wake up after"}, {seeThrough, Control::slider, "See-through while asleep", 0, 0.8},
                      {cobwebs, Control::toggle, "Gather cobwebs"}}},
        {"Nudging", {{nudges, Control::toggle, "Nudge something after waking up"}, {inside, Control::toggle, "Buttons and text"}},
         "With this off, Boo nudges only windows and the edge of the screen. He sees where buttons and text are, not what they say.",
         "Without access, Boo nudges only windows and the edge of the screen. He sees where buttons and text are, not what they say."}};
    return all;
}
const Knob &knobFor(Setting s) {
    for (auto &t : allTopics()) for (auto &n : t.knobs) if (n.what == s) return n;
    return allTopics()[0].knobs[0];
}
struct Step { int value; const char *words; };
const std::vector<Step> &stepsOf(Setting s) {
    static const std::vector<Step> after{{1, "1 minute"}, {5, "5 minutes"}, {10, "10 minutes"}, {15, "15 minutes"}, {30, "30 minutes"}, {0, "Never"}},
        naps{{2, "2-4 minutes"}, {5, "5-10 minutes"}, {10, "10-20 minutes"}, {20, "20-40 minutes"}, {0, "When I wake him"}};
    return s == sleepAfter ? after : naps;
}
bool within(const Area &a, int x, int y) { return x >= a.left && x < a.right && y >= a.top && y < a.bottom; }
}

bool Board::isOn(Setting s) const {
    auto on = [&](Setting t) { return values[size_t(t)] != 0; };
    if (s == wanders) return !on(follows);
    if (s == area) return !on(follows) && on(wanders);
    if (s == nap || s == seeThrough || s == cobwebs) return on(sleepAfter);
    return true;
}

void Board::paint(const Lettering &other) {
    const bool bubble = style == BoxStyle::bubble;
    const uint32_t dim = 0xffaa9ea8, off = 0xff74687a;
    const int edges = 30 * bigPixel(k), room = std::min(172 * k, std::max(120 * k, roomW - edges));
    const int nameH = 13 * k, gap = 5 * k, rowH = 13 * k;
    int rowsH = 0;                                               // as tall as the tallest topic, so it doesn't jump about
    for (auto &t : allTopics()) rowsH = std::max(rowsH, int(t.knobs.size()) * rowH + (t.note ? 31 * k : 0));
    const int inside_ = nameH + gap + rowsH + 2 * k + 9 * k;

    int left, top, innerW, innerH;
    art = spread(small(style, room + 4 * k + (bubble ? 9 * bigPixel(k) : 0), inside_ + 2 * k, k), style, mirrored, left, top, innerW, innerH);
    left = bubble ? left + 2 * k : left + (innerW - room) / 2;
    const int right = left + room;
    top += (innerH - inside_) / 2;
    const Area all{0, 0, art.w, art.h};
    auto fill = [&](int x0, int y0, int w, int h, uint32_t c) {
        for (int j = std::max(0, y0); j < std::min(art.h, y0 + h); j++) for (int i = std::max(0, x0); i < std::min(art.w, x0 + w); i++) art.p[j * art.w + i] = c;
    };
    auto bigger = [&](int x0, int y0, const char *s, uint32_t c) {          // the menu's letters
        for (; *s; s++) {
            for (int r = 0; r < 14; r++) for (int i = 0; i < 16; i++) if (font_rows[*s - 32][r] >> i & 1) fill(x0 + i * k, y0 + r * k, k, k, c);
            x0 += font_widths[*s - 32] * k;
        }
    };
    auto words = [&](int x0, int y0, const std::string &s, uint32_t c, int align = 0) {        // -1 ends there, 0 starts, 1 centred
        Art a = lay(s, room, 9 * k, k, c, other);
        x0 -= align < 0 ? a.w : align > 0 ? a.w / 2 : 0;
        stamp(art, a, x0, y0, all);
        return a.w;
    };
    auto heart = [&](int x0, int y0, uint32_t c) {
        const char *const *h = emotePixels(Emote::heart, 0);
        for (int r = 0; h[r]; r++) for (int i = 0; h[r][i]; i++) if (h[r][i] == '#') fill(x0 + i * k, y0 + r * k, k, k, c);
    };
    auto arrow = [&](int x0, int y0, bool back, uint32_t c) {               // as in the menu
        for (int i = 0; i < 3; i++) fill(x0 + (back ? 2 - i : i) * k, y0 + i * k, k, (5 - 2 * i) * k, c);
    };

    // The topics, spread over the whole width.
    topics.clear();
    int total = 0;
    for (auto &t : allTopics()) total += textWidth(t.name) * k;
    const int between = (room - total) / int(allTopics().size());
    int x0 = left;
    for (size_t i = 0; i < allTopics().size(); i++) {
        const char *name = allTopics()[i].name;
        int w = textWidth(name) * k + between;
        const bool here = int(i) == topic;
        if (here) fill(x0, top, w, nameH, bar);
        bigger(x0 + between / 2, top - k, name, here ? ink : dim);
        topics.push_back({x0, top - 2 * k, x0 + w, top + nameH + 2 * k});
        x0 += w;
    }
    int y0 = top + nameH + gap;
    fill(left, top + nameH, room, k, bar);

    lines.clear();
    const Topic &t = allTopics()[topic];
    for (auto &n : t.knobs) {
        const bool on = isOn(n.what);
        const double v = values[size_t(n.what)];
        const uint32_t c = on ? light : off, strong = on ? pink : off;
        Line l{n.what, {left - 2 * k, y0, right + 2 * k, y0 + rowH}, {}};
        if (on && int(lines.size()) == line) fill(l.area.left, y0, l.area.right - l.area.left, rowH, 0xff352b3c);
        const int text = y0 + 2 * k;
        words(left, text, n.label, c);
        if (n.control == Control::toggle && n.what == inside && asksForAccess) {
            int w = words(right, text, v ? "Allowed" : "Allow...", v ? dim : strong, -1);
            l.control = {right - w - 3 * k, y0, right + 2 * k, y0 + rowH};
        } else if (n.control == Control::toggle) {
            heart(right - 7 * k, y0 + 4 * k, v ? strong : 0xff544858);
            l.control = l.area;
        } else if (n.control == Control::sizes) {
            int at = right;
            for (int i = 2; i >= 0; i--) {
                const char *name = std::array{"Small", "Medium", "Large"}[i];
                int w = lay(name, room, 9 * k, k, c, other).w + 6 * k;
                at -= w;
                const bool chosen = int(v) == i + 2;
                if (chosen) fill(at, y0 + k, w, 11 * k, bar);
                words(at + 3 * k, text, name, chosen ? ink : c);
                (i == 0 ? l.control.left : i == 1 ? l.first : l.last) = at;
            }
            l.control = {l.control.left, y0, right + 2 * k, y0 + rowH};
        } else if (n.control == Control::steps) {
            const auto &steps = stepsOf(n.what);
            std::string shown = std::to_string(int(v)) + " minutes";
            for (auto &s : steps) if (s.value == int(v)) shown = s.words;
            const int wide = 74 * k;
            words(right - wide / 2, text, shown, c, 1);
            arrow(right - wide, y0 + 4 * k, true, strong);
            arrow(right - 3 * k, y0 + 4 * k, false, strong);
            l.control = {right - wide - 3 * k, y0, right + 2 * k, y0 + rowH};
        } else {
            const bool heavy = n.what == weight;
            int end = right - 24 * k;
            if (heavy) { words(right, text, "Heavy", on ? dim : off, -1); end = right - 28 * k; }
            else words(right, text, std::to_string(int(std::round(v * 100))) + "%", on ? dim : off, -1);
            l.last = end;
            l.first = end - 46 * k;
            if (heavy) words(l.first - 6 * k, text, "Light", on ? dim : off, -1);
            const int at = l.first + int(std::round((l.last - l.first) / k * std::clamp((v - n.lo) / (n.hi - n.lo), 0.0, 1.0))) * k;
            fill(l.first, y0 + 6 * k, l.last - l.first, k, 0xff74687a);
            fill(l.first, y0 + 6 * k, at - l.first, k, strong);
            heart(at - 3 * k, y0 + 4 * k, strong);
            l.control = {l.first - 5 * k, y0, l.last + 5 * k, y0 + rowH};
        }
        lines.push_back(l);
        y0 += rowH;
    }
    const std::string note = !problem.empty() ? problem : !t.note ? "" : asksForAccess && t.other ? t.other : t.note;
    if (!note.empty()) stamp(art, lay(note, room, 27 * k, k, problem.empty() ? dim : 0xffff8fab, other), left, y0 + 3 * k, all);
    const int foot = top + nameH + gap + rowsH + 2 * k;
    int w = words(right, foot, "Esc to close", overClose ? 0xffffffff : dim, -1);
    close = {right - w - 2 * k, foot - k, right + 2 * k, foot + 10 * k};
    changed = false;
    version++;
}

void Board::follow(const SettingValues &v, BoxStyle s, const Area &body, const Area &screen, int size_, const Lettering &other) {
    int acrossW = screen.right - screen.left, acrossH = screen.bottom - screen.top;
    if (art.p.empty() || changed || v != values || s != style || size_ != k || acrossW != roomW || acrossH != roomH) {
        values = v;
        style = s;
        k = size_;
        roomW = acrossW;
        roomH = acrossH;
        paint(other);
    }
    if (bool flip = pointsLeft(art, style, body, screen); flip != mirrored) { mirrored = flip; paint(other); }
    settle(art, style == BoxStyle::bubble, mirrored, body, screen, k, 0, x, y);
}

std::optional<Board::Change> Board::set(Setting s, double v, bool done) {
    if (values[size_t(s)] == v) return {};
    values[size_t(s)] = v;
    changed = true;
    problem.clear();
    return Change{s, v, done};
}

std::optional<Board::Change> Board::slide(const Line &l, int px) {
    const Knob &n = knobFor(l.what);
    double v = n.lo + (n.hi - n.lo) * (px - l.first) / std::max(1, l.last - l.first);
    return set(l.what, std::clamp(std::round(v * 100) / 100, n.lo, n.hi), false);
}

/// The next or the one before, round and round. Someone may have saved a number that isn't in the list.
static double stepped(Setting s, double v, int by) {
    auto &steps = stepsOf(s);
    const int n = int(steps.size());
    for (int i = 0; i < n; i++) if (steps[i].value == int(v)) return steps[(i + by + n) % n].value;
    int above = 0;
    while (above < n - 1 && steps[above].value < v) above++;
    return steps[by > 0 ? above : std::max(0, above - 1)].value;
}

std::optional<Board::Change> Board::press(int px, int py) {
    held = -1;
    for (size_t i = 0; i < topics.size(); i++) if (within(topics[i], px, py)) { turnTo(int(i)); return {}; }
    for (size_t i = 0; i < lines.size(); i++) {
        const Line &l = lines[i];
        if (!within(l.control, px, py) || !isOn(l.what)) continue;
        const double v = values[size_t(l.what)];
        switch (knobFor(l.what).control) {
        case Control::toggle:
            if (l.what == inside && asksForAccess) return v ? std::nullopt : std::optional(Change{inside, 1});     // up to macOS
            return set(l.what, v ? 0 : 1);
        case Control::sizes: return set(l.what, px >= l.last ? 4 : px >= l.first ? 3 : 2);
        case Control::steps: return set(l.what, stepped(l.what, v, px < (l.control.left + l.control.right) / 2 ? -1 : 1));
        case Control::slider: held = int(i); return slide(l, px);
        }
    }
    return {};
}

std::optional<Board::Change> Board::drag(int px) { return held < 0 ? std::nullopt : slide(lines[held], px); }

std::optional<Board::Change> Board::release() {
    if (held < 0) return {};
    const Setting s = lines[held].what;
    held = -1;
    return Change{s, values[size_t(s)]};
}

void Board::hover(int px, int py) {
    int now = -1;
    for (size_t i = 0; i < lines.size(); i++) if (within(lines[i].area, px, py) && isOn(lines[i].what)) now = int(i);
    if (held >= 0) now = held;
    const bool over = isOverClose(px, py);
    if (now == line && over == overClose) return;
    line = now;
    overClose = over;
    changed = true;
}

bool Board::isOverClose(int px, int py) const { return within(close, px, py); }

void Board::turnTo(int t) {
    const int n = int(allTopics().size());
    topic = (t % n + n) % n;
    line = held = -1;
    problem.clear();
    changed = true;
}

std::optional<Board::Change> Board::key(Key k_) {
    const int n = int(lines.size());
    if (k_ == Key::topic) { turnTo(topic + 1); return {}; }
    if (k_ == Key::up || k_ == Key::down) {
        const int by = k_ == Key::up ? -1 : 1;
        int at = line < 0 ? (by > 0 ? -1 : n) : line;
        do at += by; while (at >= 0 && at < n && !isOn(lines[at].what));
        if (at >= 0 && at < n) { line = at; changed = true; }
        return {};
    }
    const int by = k_ == Key::left ? -1 : 1;
    if (line < 0 || line >= n) { if (k_ != Key::act) turnTo(topic + by); return {}; }
    const Setting s = lines[line].what;
    const Knob &knob = knobFor(s);
    const double v = values[size_t(s)];
    if (!isOn(s)) return {};
    if (knob.control == Control::toggle) {
        if (k_ != Key::act) return {};
        if (s == inside && asksForAccess) return v ? std::nullopt : std::optional(Change{inside, 1});
        return set(s, v ? 0 : 1);
    }
    if (knob.control == Control::steps) return set(s, stepped(s, v, by));
    if (k_ == Key::act) return {};
    return set(s, std::clamp(v + by * (knob.control == Control::slider ? 0.05 : 1), knob.lo, knob.hi));
}
