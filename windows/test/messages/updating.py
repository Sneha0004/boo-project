"""A real Boo updates himself from a page on this computer. Usage: updating.py <folder for pictures>"""
from boos import *
import hashlib, http.server, json, re, threading
N = 'Test U'; home = pathlib.Path(os.environ['LOCALAPPDATA']) / ('Boo ' + N); shutil.rmtree(home, ignore_errors=True)
place = exe.parent / 'updating'; shutil.rmtree(place, ignore_errors=True); place.mkdir(); mine = place / 'Boo.exe'; shutil.copy(exe, mine)
now = int(re.search(r'booVersion = (\d+)', (here.parents[1] / 'src' / 'update.h').read_text()).group(1))
new = exe.read_bytes() + b'newer'; good = hashlib.sha256(new).hexdigest(); offer, asked = {}, []
goes = {'/latest/download/latest.json': '/kept/latest.json', '/download/v9/Boo.exe': '/kept/Boo.exe'}
class Page(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        asked.append(self.path); body = {'/kept/latest.json': json.dumps(offer).encode(), '/kept/Boo.exe': new}.get(self.path) if offer else None
        if offer and self.path in goes: self.send_response(302); self.send_header('Location', goes[self.path]); self.send_header('Content-Length', '0'); self.end_headers(); return      # as GitHub does
        self.send_response(200 if body else 404); self.send_header('Content-Length', str(len(body or b''))); self.end_headers(); self.wfile.write(body or b'')
    def log_message(self, *a): pass
server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Page); threading.Thread(target=server.serve_forever, daemon=True).start()
def page(version, sha): offer.clear(); offer.update(version=version, windows=dict(path='download/v9/Boo.exe', sha256=sha))
def ask(name, requests):
    asked.clear(); u.PostMessageW(main(N), 0x111, UPDATE, 0); wait('asking', lambda: len(asked) >= max(requests, 1)); time.sleep(1); picture(windows(N, 'BooSpeech')[0], name)
    assert asked == {0: ['/latest/download/latest.json'], 2: ['/latest/download/latest.json', '/kept/latest.json'], 4: ['/latest/download/latest.json', '/kept/latest.json', '/download/v9/Boo.exe', '/kept/Boo.exe']}[requests] and mine.read_bytes() == exe.read_bytes() and not (place / 'Boo.exe.new').exists()
subprocess.Popen([str(mine), '--profile', N, '--updates', f'http://127.0.0.1:{server.server_port}/'])
try:
    wait('Boo', lambda: main(N)); time.sleep(1.5); assert not asked, 'it must not look by itself'
    ask('u1-unreachable', 0); page(now, good); ask('u2-newest', 2); page(now + 1, '0' * 64); ask('u3-broken', 4); print('stays as it is when there is nothing newer, no page or a broken file')
    u.PostMessageW(main(N), 0x111, SEND, 0); w = wait('the box', lambda: windows(N, 'BooWriter'))[0]; time.sleep(.3); u.PostMessageW(u.FindWindowExW(w, None, 'RICHEDIT50W', None), 0x102, ord('x'), 0); time.sleep(.3)
    page(now + 1, good); asked.clear(); u.PostMessageW(main(N), 0x111, UPDATE, 0); time.sleep(1); picture(w, 'u4-unsent'); assert not asked, 'the message would be lost'
    f = u.FindWindowExW(w, None, 'RICHEDIT50W', None); u.PostMessageW(f, 0x100, 8, 0); time.sleep(.3); u.PostMessageW(f, 0x100, 27, 0); time.sleep(.5)
    old, before = main(N), pid(main(N)); u.PostMessageW(old, 0x111, UPDATE, 0)
    wait('the new Boo', lambda: main(N) and pid(main(N)) != before, 25); wait('his bubble', lambda: windows(N, 'BooSpeech')); time.sleep(.3); picture(windows(N, 'BooSpeech')[0], 'u5-done')
    assert mine.read_bytes() == new and sorted(p.name for p in place.iterdir()) == ['Boo.exe'], 'only the new one should be left'
    print('replaced itself, restarted and cleaned up'); print('ALL OK')
finally:
    if main(N): u.PostMessageW(main(N), 0x111, QUIT, 0); time.sleep(1.5)
    server.shutdown(); shutil.rmtree(home, ignore_errors=True); shutil.rmtree(place, ignore_errors=True)
