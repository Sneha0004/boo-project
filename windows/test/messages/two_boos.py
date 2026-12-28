"""Two real Boos and the real server on this computer. Usage: two_boos.py <folder for pictures>"""
from boos import *
TRY = pathlib.Path(os.environ['LOCALAPPDATA']) / 'Boo try' / 'Test A-Test B'; A, B = 'Test A', 'Test B'
def write(n, text, shot=None):
    u.PostMessageW(main(n), 0x111, SEND, 0)
    p = wait('message window', lambda: windows(n, 'BooWriter'))[0]; f = u.FindWindowExW(p, None, 'RICHEDIT50W', None)
    u.SendMessageW(f, 0xC, 0, C.cast(C.c_wchar_p(text), C.c_void_p)); time.sleep(.3)
    if shot: picture(p, shot)
    u.PostMessageW(f, 0x100, 13, 0); wait('message window closing', lambda: not windows(n, 'BooWriter'))
def bubble(n, limit=12): return wait('bubble at ' + n, lambda: windows(n, 'BooSpeech'), limit)[0]
def click(n): time.sleep(.8); u.PostMessageW(windows(n, 'BooSpeech')[0], 0x202, 0, 0)
def gone(n): wait('bubble closing', lambda: not windows(n, 'BooSpeech'))
def cpu(n):
    h = k.OpenProcess(0x1000, False, pid(main(n))); t = [C.c_ulonglong() for _ in range(4)]; k.GetProcessTimes(W.HANDLE(h), *map(C.byref, t)); k.CloseHandle(W.HANDLE(h)); return (t[2].value + t[3].value) / 1e7
for n in (A, B): shutil.rmtree(pathlib.Path(os.environ['LOCALAPPDATA']) / ('Boo ' + n), ignore_errors=True)
shutil.rmtree(TRY, ignore_errors=True)
run = subprocess.Popen(['node', str(here / 'try-messages.mjs'), A, B])
try:
    wait('both Boos', lambda: main(A) and main(B), 30); time.sleep(2.5)
    start = time.time(); write(A, 'Good morning! 👻❤️ सुप्रभात\nDid you sleep well?', '1-writing')
    w = bubble(B); print(f'arrived and shown {time.time()-start:.1f} s after opening the message window'); time.sleep(.3); picture(w, '2-bubble')
    time.sleep(3); ghost = rect(windows(B, 'BooPicture')[0]); b = rect(w); print('Boo', ghost, 'bubble', b)
    assert b[0] < ghost[2] + 40 and b[2] > ghost[0] - 40, 'bubble is not beside Boo'
    p = windows(B, 'BooPicture')[0]; a, c = picture(p, 'boo'), picture(w, '2-bubble'); r, b = rect(p), rect(w); l, t = min(r[0], b[0]), min(r[1], b[1])
    both = Image.new('RGBA', (max(r[2], b[2]) - l, max(r[3], b[3]) - t), (96, 120, 140, 255)); both.alpha_composite(a, (r[0]-l, r[1]-t)); both.alpha_composite(c, (b[0]-l, b[1]-t)); both.convert('RGB').save(out / 'together.png')
    click(B); gone(B); picture(bubble(A), '3-read'); print('sender was told'); gone(A)
    u.PostMessageW(main(B), 0x111, AGAIN, 0); bubble(B); click(B); gone(B); print('shown again on request')
    old = main(B); u.PostMessageW(old, 0x111, QUIT, 0); wait('B quitting', lambda: not main(B))
    write(A, 'You were away. ' * 30); write(A, 'second')
    subprocess.Popen([str(exe), '--profile', B]); wait('B back', lambda: main(B))
    w = bubble(B); time.sleep(.3); picture(w, '4-long-one-more'); click(B)
    time.sleep(.6); w = bubble(B); time.sleep(.3); picture(w, '5-second'); click(B); gone(B); print('both waited for B, remembered without pairing again')
    time.sleep(8); c = [cpu(A), cpu(B)]; time.sleep(12); d = [cpu(A), cpu(B)]; print('CPU at rest', [f'{(y-x)/12*100:.2f}% of one core' for x, y in zip(c, d)])
    print('ALL OK')
finally:
    for n in (A, B):
        if main(n): u.PostMessageW(main(n), 0x111, QUIT, 0)
    try: run.wait(15)
    except subprocess.TimeoutExpired: print('launcher did not end'); subprocess.run(['taskkill', '/PID', str(run.pid), '/T', '/F'])
