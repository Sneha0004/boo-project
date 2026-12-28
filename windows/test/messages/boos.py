"""What the tests with real Boos share: finding their windows, waiting and taking pictures."""
import ctypes as C, os, pathlib, shutil, subprocess, sys, time
from ctypes import wintypes as W
from PIL import Image, ImageChops
u, g, k = C.WinDLL('user32', use_last_error=True), C.windll.gdi32, C.windll.kernel32
u.SetProcessDpiAwarenessContext(C.c_void_p(-4))
for f, r, a in [(u.FindWindowW, W.HWND, [W.LPCWSTR]*2), (u.FindWindowExW, W.HWND, [W.HWND, W.HWND, W.LPCWSTR, W.LPCWSTR]), (u.SendMessageW, C.c_ssize_t, [W.HWND, W.UINT, W.WPARAM, C.c_void_p]),
                (u.PostMessageW, W.BOOL, [W.HWND, W.UINT, W.WPARAM, W.LPARAM]), (u.GetWindowDC, W.HDC, [W.HWND]), (u.PrintWindow, W.BOOL, [W.HWND, W.HDC, W.UINT]),
                (g.CreateCompatibleDC, W.HDC, [W.HDC]), (g.CreateCompatibleBitmap, W.HBITMAP, [W.HDC, C.c_int, C.c_int]), (g.SelectObject, W.HGDIOBJ, [W.HDC, W.HGDIOBJ]),
                (g.GetDIBits, C.c_int, [W.HDC, W.HBITMAP, W.UINT, W.UINT, C.c_void_p, C.c_void_p, W.UINT])]: f.restype, f.argtypes = r, a
here = pathlib.Path(__file__).resolve().parent; exe = here.parents[1] / 'build' / 'Boo.exe'; out = pathlib.Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
SEND, AGAIN, UPDATE, BUBBLE, BAT, QUIT = 5, 6, 8, 16, 17, 15         # see Command in box.h
def pid(w): p = W.DWORD(); u.GetWindowThreadProcessId(w, C.byref(p)); return p.value
def main(n): return u.FindWindowW('BooMain', 'Boo ' + n)
def windows(n, cls):
    p, w, r = pid(main(n)), None, []
    while w := u.FindWindowExW(None, w, cls, None):
        if pid(w) == p and u.IsWindowVisible(w): r.append(w)
    return r
def wait(what, f, limit=12):
    t = time.time()
    while time.time() - t < limit:
        if r := f(): return r
        time.sleep(.02)
    raise AssertionError('never happened: ' + what)
def rect(w): r = W.RECT(); u.GetWindowRect(w, C.byref(r)); return r.left, r.top, r.right, r.bottom
def picture(w, name):
    l, t, r, b = rect(w); W_, H = r-l, b-t; dc = u.GetWindowDC(w); m = g.CreateCompatibleDC(dc); bm = g.CreateCompatibleBitmap(dc, W_, H); g.SelectObject(m, bm)
    assert u.PrintWindow(w, m, 2)
    head = (C.c_uint32*10)(40, W_, (-H) & 0xffffffff, 1 | 32 << 16); buf = C.create_string_buffer(W_*H*4); g.GetDIBits(m, bm, 0, H, buf, head, 0)
    im = Image.frombuffer('RGBA', (W_, H), buf, 'raw', 'BGRA', 0, 1); im.convert('RGB').save(out / (name + '.png')); return im
