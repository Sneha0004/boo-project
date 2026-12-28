"""Writes in a real Boo's box, the way a person would. Needs no server. Usage: writing.py <folder for pictures>"""
from boos import *
N = 'Test W'; home = pathlib.Path(os.environ['LOCALAPPDATA']) / ('Boo ' + N); shutil.rmtree(home, ignore_errors=True)
g.BitBlt.argtypes = [W.HDC] + [C.c_int]*4 + [W.HDC, C.c_int, C.c_int, W.DWORD]
UP, DOWN, HOME, END, ENTER, ESC, BACK = 0x26, 0x28, 0x24, 0x23, 13, 27, 8
def box(): w = windows(N, 'BooWriter'); return w and w[0]
def field(): return u.FindWindowExW(box(), None, 'RICHEDIT50W', None)
def settle(): time.sleep(.15); u.SendMessageW(main(N), 0, 0, None)
def typed(s):
    for c in memoryview(s.encode('utf-16-le')).cast('H'): u.PostMessageW(field(), 0x102, c, 0)
    last = None
    while last != text(): last = text(); settle()
def key(*codes):
    for c in codes: u.PostMessageW(field(), 0x100, c, 0)
    settle()
def text(): b = C.create_unicode_buffer(2000); u.SendMessageW(field(), 0xD, 2000, b); return b.value.replace('\r\n', '\n').replace('\r', '\n')
def chosen(): r = u.SendMessageW(field(), 0xB0, 0, None); return r & 0xffff, r >> 16 & 0xffff
def mouse(m, x, y): u.SendMessageW(box(), m, 0, C.c_void_p(y << 16 | x))
def tall(): l, t, r, b = rect(box()); return b - t
def screen(w, name):
    """What is really on screen there, in case Windows shows more than Boo drew."""
    l, t, r, b = rect(w); W_, H = r-l, b-t; dc = u.GetWindowDC(None); m = g.CreateCompatibleDC(dc); bm = g.CreateCompatibleBitmap(dc, W_, H); g.SelectObject(m, bm); g.BitBlt(m, 0, 0, W_, H, dc, l, t, 0xCC0020)
    head = (C.c_uint32*10)(40, W_, (-H) & 0xffffffff, 1 | 32 << 16); buf = C.create_string_buffer(W_*H*4); g.GetDIBits(m, bm, 0, H, buf, head, 0)
    im = Image.frombuffer('RGB', (W_, H), buf, 'raw', 'BGRX', 0, 1); im.save(out / (name + '.png')); return im
home.mkdir(); (home / 'settings.json').write_text('{"hidesInFullScreen": false}')     # or switching windows on this PC could hide him
subprocess.Popen([str(exe), '--profile', N, '--pair', 'http://127.0.0.1:9#abcdefghijklmnopqrstuvwx'])
try:
    wait('Boo', lambda: main(N)); time.sleep(1.5)
    u.PostMessageW(main(N), 0x111, BUBBLE, 0); u.PostMessageW(main(N), 0x111, SEND, 0); wait('the box', box); time.sleep(.3)
    picture(box(), 'w1-empty'); empty = tall(); l, t, r, b = rect(box()); wide = r - l
    ghost = rect(windows(N, 'BooPicture')[0]); assert l < ghost[2] and r > ghost[0], 'not beside Boo'
    typed('hello there, this is one line and then'); assert tall() == empty, 'grew too early'
    typed(' a second line that runs on into a third one, which still fits'); assert tall() == empty, 'three lines should fit'
    three = rect(box()); picture(box(), 'w2-three-lines'); typed(' but this is the fourth line, or it should be by now'); four = rect(box()); picture(box(), 'w2-four-lines')
    print('height of 3 lines', three[3]-three[1], 'of 4', four[3]-four[1]); assert 10 < tall() - empty < 30 and four[2] - four[0] == wide, 'the fourth line should add a line, and no width'
    assert abs(four[3] - three[3]) < 12, 'it should keep pointing at Boo'
    n = len(text()); assert chosen() == (n, n)
    key(HOME); start = chosen()[0]; assert n - 45 < start < n; key(UP); up = chosen()[0]; assert up < start; key(END); assert up < chosen()[0] <= start; key(DOWN); assert chosen()[0] > start; key(UP, UP, UP, UP, UP); assert chosen()[0] == 0; print('up, down, home and end follow the lines in the box')
    mouse(0x201, 60, 22); a = chosen(); mouse(0x200, 200, 22); mouse(0x202, 200, 22); z = chosen(); print('clicked at', a, 'dragged to', z); assert 0 < a[0] == a[1] < z[1] and z[0] == a[0]
    picture(box(), 'w3-selected'); screen(box(), 'w3-on-screen'); typed('X'); assert len(text()) == n - (z[1] - z[0]) + 1, 'typing replaces what is selected'
    undo = lambda: (u.SendMessageW(field(), 0xC7, 0, None), settle()); lengths = [len(text())]
    while lengths[-1] != n and len(lengths) < 4: undo(); lengths.append(len(text()))
    undo(); lengths.append(len(text())); print('undo', lengths); assert lengths[-2] == n and n - 10 < lengths[-1] < n, 'undo should go back a word at a time'
    u.SendMessageW(field(), 0xB1, 0, C.c_void_p(-1)); typed('good morning 👻❤️ सुप्रभात'); assert text() == 'good morning 👻❤️ सुप्रभात', text(); assert tall() < three[3]-three[1] + 12
    time.sleep(.2); picture(box(), 'w4-emoji'); real = screen(box(), 'w5-on-screen'); drawn = Image.open(out / 'w4-emoji.png')
    off = ImageChops.difference(real, drawn).crop((20, 12, wide-20, 60)).getbbox(); print('where the screen differs from the picture:', off); assert (255, 255, 255) not in {c for _, c in Image.open(out / 'w3-on-screen.png').crop((12, 12, wide-14, 60)).getcolors(9999)}, 'the text field shows through'
    key(ESC); wait('closing', lambda: not box()); u.PostMessageW(main(N), 0x111, SEND, 0); wait('the box again', box); time.sleep(.3); assert text() == 'good morning 👻❤️ सुप्रभात'; print('closing keeps what was written')
    u.PostMessageW(main(N), 0x111, BAT, 0); time.sleep(.3); picture(box(), 'w6-bat'); typed(' word' * 90); time.sleep(.3); picture(box(), 'w7-most'); most = tall(); assert len(text()) <= 500; print('tallest', most)
    key(ENTER); wait('sending', lambda: not box()); u.PostMessageW(main(N), 0x111, SEND, 0); wait('the box once more', box); time.sleep(.3); assert text() == '', 'sent, so it starts empty'
    key(ENTER); assert box(), 'nothing to send yet'
    l, t, r, b = rect(box()); print('ALL OK')
finally:
    if main(N): u.PostMessageW(main(N), 0x111, QUIT, 0); time.sleep(1)
    shutil.rmtree(home, ignore_errors=True)
