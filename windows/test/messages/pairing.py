"""Pairs a real Boo by hand, in his own box. Needs no server. Usage: pairing.py <folder for pictures>"""
from boos import *
N = 'Test P'; home = pathlib.Path(os.environ['LOCALAPPDATA']) / ('Boo ' + N); shutil.rmtree(home, ignore_errors=True)
PAIR, ENTER, ESC, BACK = 7, 13, 27, 8
CODE = 'http://127.0.0.1:9#' + 'abcdefghijklmnopqrstuvwxyz0123456789abcdefghijkl'
def box(): w = windows(N, 'BooWriter'); return w and w[0]
def field(): return u.FindWindowExW(box(), None, 'RICHEDIT50W', None)
def settle(): time.sleep(.15); u.SendMessageW(main(N), 0, 0, None)
def text(): b = C.create_unicode_buffer(2000); u.SendMessageW(field(), 0xD, 2000, b); return b.value
def replace(s): u.SendMessageW(field(), 0xC2, 1, C.cast(C.create_unicode_buffer(s), C.c_void_p)); settle()        # what pasting does to the selection
def key(c): u.PostMessageW(field(), 0x100, c, 0); settle()
def ask(command): u.PostMessageW(main(N), 0x111, command, 0); wait('the box', box); time.sleep(.4); assert len(windows(N, 'BooWriter')) == 1
subprocess.Popen([str(exe), '--profile', N])
try:
    wait('Boo', lambda: main(N)); time.sleep(1.5); u.PostMessageW(main(N), 0x111, BUBBLE, 0)
    ask(PAIR); assert text() == ''; picture(box(), 'p1-empty')
    replace('hello'); key(ENTER); assert box(), 'a wrong code must not close it'; picture(box(), 'p2-wrong')
    u.SendMessageW(field(), 0xB1, 0, C.c_void_p(-1)); replace(CODE); picture(box(), 'p3-code'); key(ENTER); wait('saving', lambda: not box())
    ask(PAIR); assert text() == CODE, 'it should be remembered'; picture(box(), 'p4-again')
    u.PostMessageW(main(N), 0x111, BAT, 0); time.sleep(.3); picture(box(), 'p5-bat'); key(ESC); wait('closing', lambda: not box())
    ask(SEND); replace('not sent yet'); ask(PAIR); assert text() == CODE; ask(SEND); assert text() == 'not sent yet', 'pairing must not lose the message'; key(ESC)
    ask(PAIR); replace(''); assert text() == ''; key(ENTER); wait('unpairing', lambda: not box()); ask(PAIR); assert text() == '', 'emptying it should stop'; picture(box(), 'p6-stopped'); key(ESC)
    assert not u.FindWindowW('BooPrompt', None); print('ALL OK')
finally:
    if main(N): u.PostMessageW(main(N), 0x111, QUIT, 0); time.sleep(1)
    shutil.rmtree(home, ignore_errors=True)
