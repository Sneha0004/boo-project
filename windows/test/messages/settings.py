"""Changes settings in a real Boo's box, by mouse and by keys. Needs no server. Usage: settings.py <folder for pictures>"""
from boos import *
import json, winreg
N = 'Test S'; home = pathlib.Path(os.environ['LOCALAPPDATA']) / ('Boo ' + N); shutil.rmtree(home, ignore_errors=True)
SETTINGS, TAB, ESC, LEFT, UP, RIGHT, DOWN, SPACE = 14, 9, 27, 0x25, 0x26, 0x27, 0x28, 0x20
def box(): w = windows(N, 'BooSettings'); return w and w[0]
def settle(): time.sleep(.12); u.SendMessageW(main(N), 0, 0, None)
def saved(): return json.loads((home / 'settings.json').read_text())
def at(x, y): return C.c_void_p(int(y) << 16 | int(x))
def click(x, y): u.SendMessageW(box(), 0x201, 1, at(x, y)); u.SendMessageW(box(), 0x202, 0, at(x, y)); settle()
def key(*codes):
    for c in codes: u.SendMessageW(box(), 0x100, c, None)
    settle()
def loginEntry():
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\Microsoft\Windows\CurrentVersion\Run') as k:
        try: return winreg.QueryValueEx(k, 'Boo ' + N)[0]
        except FileNotFoundError: return None
def open_(): u.PostMessageW(main(N), 0x111, SETTINGS, 0); wait('the box', box); time.sleep(.3)
home.mkdir(); (home / 'settings.json').write_text('{"hidesInFullScreen": false}')     # or switching windows on this PC could hide him
subprocess.Popen([str(exe), '--profile', N])
try:
    wait('Boo', lambda: main(N)); time.sleep(1.5); u.PostMessageW(main(N), 0x111, BUBBLE, 0); open_()
    assert len(windows(N, 'BooSettings')) == 1; picture(box(), 's1-boo'); l, t, r, b = rect(box()); wide, tall = r - l, b - t; print('size', wide, tall)
    ghost = rect(windows(N, 'BooPicture')[0]); assert l < ghost[2] and r > ghost[0], 'not beside Boo'
    key(DOWN, RIGHT); assert saved()['scale'] == 4; key(LEFT, LEFT); assert saved()['scale'] == 2; key(RIGHT); assert saved()['scale'] == 3; print('size changes, and is saved')
    key(DOWN, RIGHT); assert saved()['weight'] == 1.3; key(DOWN, SPACE); assert saved()['hidesInFullScreen'] is True; key(SPACE); assert saved()['hidesInFullScreen'] is False
    key(DOWN, SPACE); assert '--profile "' + N in loginEntry(); picture(box(), 's2-login'); key(SPACE); assert loginEntry() is None; print('opening at login goes on and off')
    key(TAB); picture(box(), 's3-moving'); key(DOWN, SPACE); assert saved()['follows'] is True and saved()['wanders'] is False; picture(box(), 's4-following'); key(DOWN, SPACE); assert saved()['wanders'] is True and saved()['follows'] is False
    FOLLOW, WANDER = 9, 10
    for command, both in [(FOLLOW, (True, False)), (WANDER, (False, True)), (WANDER, (False, False)), (WANDER, (False, True))]:
        u.PostMessageW(main(N), 0x111, command, 0); settle(); assert (saved()['follows'], saved()['wanders']) == both, (command, both)
    print('following and wandering switch each other off')
    # By mouse: hold the bar of "Area on each side" and pull it, then let go. From the bottom up, as clicking the switches above would lock it.
    before = saved()['sideArea']; y = next(y for y in range(tall - 30, 60, -4) if [u.SendMessageW(box(), 0x201, 1, at(wide * .66, y)), u.SendMessageW(box(), 0x200, 1, at(wide * .75, y)), u.SendMessageW(box(), 0x202, 0, at(wide * .75, y)), settle()] and saved()['sideArea'] != before)
    one = saved()['sideArea']; u.SendMessageW(box(), 0x201, 1, at(wide * .66, y)); u.SendMessageW(box(), 0x200, 1, at(5000, y)); held = saved()['sideArea']; u.SendMessageW(box(), 0x202, 0, at(5000, y)); settle()
    assert held == one and saved()['sideArea'] == .5, (one, held, saved()['sideArea']); print('the bar slides, stops at its end, and is saved when let go')
    key(TAB); key(DOWN, RIGHT); assert saved()['sleepAfterMinutes'] == 10; key(LEFT, LEFT, LEFT); assert saved()['sleepAfterMinutes'] == 0; picture(box(), 's5-never'); key(RIGHT, RIGHT); assert saved()['sleepAfterMinutes'] == 5
    u.PostMessageW(main(N), 0x111, BAT, 0); time.sleep(.3); picture(box(), 's6-bat'); key(TAB); picture(box(), 's7-nudging'); key(DOWN, DOWN, SPACE); assert saved()['seesInside'] is False
    u.PostMessageW(main(N), 0x111, SEND, 0); wait('writing', lambda: windows(N, 'BooWriter')); assert not box(), 'one at a time'; open_(); assert not windows(N, 'BooWriter')
    l, t, r, b = rect(box()); w_, h_ = r - l, b - t
    for y in range(int(h_ * .7), h_, 6):                          # below the switches
        if box(): click(w_ * .85, y)
    assert not box(), 'Esc to close can be clicked'; open_(); key(ESC); wait('closing', lambda: not box()); print('ALL OK')
except BaseException:
    p = W.POINT(); u.GetCursorPos(C.byref(p)); over = C.create_unicode_buffer(80); u.GetClassNameW(u.WindowFromPoint(p), over, 80)
    print('went wrong with the mouse over', over.value, 'and saved', saved() if (home / 'settings.json').exists() else None); raise
finally:
    if main(N): u.PostMessageW(main(N), 0x111, QUIT, 0); time.sleep(1)
    shutil.rmtree(home, ignore_errors=True)
