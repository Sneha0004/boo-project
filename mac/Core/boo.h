// What the Mac app's Swift code sees of the shared code in ../windows/src.
//
// Boo himself lives in points with y pointing up, like the Mac. His menu's boxes and his bubble live in
// the screen's real pixels with y pointing down, from the top left of the main screen.
// Everything must be called on the main thread.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct { double x, y, w, h; } BooRect;
typedef struct { BooRect frame, visible; } BooScreen;
typedef struct { double x, y, direction; } BooSpot;          // +1 pushes right, -1 pushes left
typedef struct { int left, top, right, bottom; } BooArea;
typedef struct { bool visible; int x, y, w, h; uint32_t version; const uint32_t *pixels; } BooBox;   // version changes with the picture
typedef struct {
    int scale;
    double weight, sideArea, sleepAfterMinutes, napMinutes, sleepSeeThrough;
    bool follows, wanders, cobwebs, nudges, hidesInFullScreen;
} BooSettings;

/// What the shared code asks the Mac for.
typedef struct {
    int (*screens)(BooScreen *out, int room);                // the main one first; returns how many
    void (*look)(int ticket);                                // find things to nudge, then call boo_found
    bool (*stillThere)(int ticket, int index);
    /// Text in the Mac's own letters, 8k pixels tall, on nothing. Returns w * h pixels, good until the next call.
    const uint32_t *(*letters)(const char *utf8, int widest, int tallest, int k, uint32_t colour, int *w, int *h);
    const char *(*clock)(double milliseconds);               // how to write a time since 1970; good until the next call
    void (*transmit)(const char *json);                      // to the server; dropped if there is no connection
    void (*keepMail)(void);                                  // boo_mail_saved changed
} BooHost;

enum { booMenu, booList, booPreview, booSpeech, booWriter, booBoard };            // the boxes
enum { booKeyEscape, booKeyUp, booKeyDown, booKeyLeft, booKeyRight, booKeyEnter, booKeyTab };
enum { booNothing, booChanged, booOpenSettings, booQuit, booWriteMessage, booAskForPairing, booUpdateBoo };   // what boo_take_wish returns

void boo_start(BooHost host, double x, double y, uint32_t seed);

// Settings
BooSettings boo_settings(void);
void boo_set_settings(BooSettings);
const char *boo_outfit(int slot);                            // 0 neck, 1 eyes, 2 head: the accessory's file, or ""
void boo_set_outfit(int slot, const char *file);
const char *boo_dialog_style(void);
void boo_set_dialog_style(const char *);
/// Something chosen in the menu that the app has to deal with, once.
int boo_take_wish(void);

// Boo
void boo_tick(double dt, double mouseX, double mouseY, bool buttonDown);
double boo_next_update(void);
void boo_screens_changed(void);
void boo_position(double *x, double *y);
bool boo_home(double *x, double *y);
void boo_set_home(double x, double y);
BooRect boo_body(void);
double boo_opacity(void);
bool boo_is_held(void);
/// 112 x 100 pixels, premultiplied BGRA, top row first. `changed` says whether it differs from last time.
const uint32_t *boo_picture(bool *changed);
void boo_head(uint32_t out[20 * 20]);                        // for the menu bar
void boo_grab(double x, double y);
void boo_let_go(void);
void boo_click(int count);
void boo_found(int ticket, const BooSpot *spots, int count);

// The dialog box. `now` is in seconds, k in pixels per art pixel.
void boo_menu_open(BooArea beside, BooArea screen, int k, double now);
int boo_menu_pixel(double density);                          // the k to use on a screen with this many pixels per point
void boo_menu_close(void);
bool boo_menu_is_open(void);
void boo_menu_move(int box, int x, int y, double now);       // from the box's top left
void boo_menu_click(int box, int x, int y, double now);
void boo_menu_key(int key, double now);
void boo_menu_tick(int boxUnderMouse, double now);           // -1 for none; call it 20 times a second while open
BooBox boo_box(int box);

// Messages. Boo decides when to bring one; the app only has the line to the server. All text is UTF-8.
enum { booAlone, booConnecting, booOnline, booRefused };
typedef struct { bool valid, secure; const char *host; int port; const char *key; } BooPairing;
void boo_mail_restore(const char *json);                     // what boo_mail_saved gave last time, or null
const char *boo_mail_saved(void);
void boo_mail_set_device(const char *id);                    // only when boo_mail_device is empty
const char *boo_mail_device(void);
const char *boo_mail_code(void);
bool boo_mail_pair(const char *code);                        // empty for nobody; false if it isn't a pairing code
BooPairing boo_mail_pairing(void);                           // where the code leads; not valid when there is none
void boo_mail_state(int state);
const char *boo_mail_describe(void);
void boo_mail_received(const char *json);
void boo_mail_send(const char *id, const char *text);
/// Every tick, after boo_tick. `inUse` is the screen the mouse is on, in points with y up.
void boo_speech_tick(BooRect inUse, BooArea body, BooArea screen, int k, double now);
void boo_speech_hide(void);
void boo_speech_click(double now);

// A newer Boo. These are what he has to say about it, in the same order as UpdateNews.
enum { booLooking, booGetting, booUpdated, booNewest, booUnreachable, booBroken, booStuck, booUnsent };
typedef struct { bool valid; int version; const char *path, *sha256; } BooUpdate;
int boo_version(void);
const char *boo_update_page(void);
const char *boo_update_offer(void);                         // where on the page latest.json is
BooUpdate boo_update_read(const char *json);                 // latest.json; good until the next call
void boo_say(int news);

// Writing a message or the pairing code, in the same kind of box. A text field nobody sees does the typing; places in the text are
// counted in UTF-16, like NSString does. boo_speech_tick puts the box at Boo's head and draws what changed.
enum { booNoButton, booSendButton, booCloseButton };
void boo_write_open(bool pairing);                           // for the pairing code, or a message
void boo_write_refuse(void);                                 // that wasn't a pairing code: says so until it changes
void boo_write_close(void);
bool boo_write_is_open(void);
/// `anchor` to `caret` is selected, and `caret` is the end that moves.
void boo_write_draft(const char *text, int anchor, int caret, bool showsCaret);
void boo_write_hover(int button);
int boo_write_button_at(int x, int y);                       // pixels from the box's top left, here and below
int boo_write_place_at(int x, int y);
int boo_write_beyond(int place, int rows);                   // the place so many lines up or down
int boo_write_edge(int place, bool end);                     // where its line starts or ends
BooArea boo_write_caret(void);

// The settings, in the same kind of box. The changes are already made; what comes back says what's left to do.
enum { booBoardNothing, booBoardSave, booBoardLogin, booBoardAccess, booBoardClose };
void boo_board_open(void);
void boo_board_close(void);
bool boo_board_is_open(void);
/// What only macOS knows. `problem` is shown until something else is touched, and may be null.
void boo_board_state(bool opensAtLogin, bool canSeeInside, const char *problem);
void boo_board_hover(int x, int y);                          // pixels from the box's top left
int boo_board_press(int x, int y);
int boo_board_drag(int x);
int boo_board_release(int x, int y);
int boo_board_key(int key);

#ifdef __cplusplus
}
#endif
