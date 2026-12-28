"""Fits every accessory to every frame and packs them, the dialog boxes and the menu font into src/wardrobe_data.h.

To add an accessory: draw it on a 56x64 transparent picture, lined up with the first idle frame
(the left end of art/idle.png), save it in art/accessories, add a line to ACCESSORIES, run this, then build.
Needs Pillow and numpy.
"""
import math, pathlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont
here = pathlib.Path(__file__).parent; art = here / 'art'

# file, name in the menu, where it is worn (one per place), what shows from behind in a twirl:
# 'round' = same from all sides, 'band' = a strap or chain right around, 'arms' = only at the sides
ACCESSORIES = [('glasses', 'Glasses', 'eyes', 'arms'), ('bow', 'Bow Tie', 'neck', 'band'),
               ('cross', 'Cross', 'neck', 'band'), ('hat', 'Cowboy Hat', 'head', 'round')]
SLOTS = ['neck', 'eyes', 'head']                              # drawn in this order
STRIPS = {'idle': 16, 'nudge': 15, 'twirl': 10, 'sleep': 9}
TURN = [0, -4, 16, 50, 110, 180, 250, -42, -12, -6]           # which way each twirl frame faces, in degrees
ERASE = 1                                                     # an otherwise impossible colour: hide the body here

load = lambda p: np.array(Image.open(p).convert('RGBA')).astype(int)
sheets = {n: load(art / f'{n}.png')[:64] for n in STRIPS}
frame = lambda n, i: sheets[n][:, i * 56:i * 56 + 56]
REF = frame('idle', 0)
TOP = np.where((REF[..., 3] > 200).sum(1) > 4)[0][0]

def widest(row):
    best, start = (0, 0), None
    for x in range(57):
        on = x < 56 and row[x, 3] > 200
        if on and start is None: start = x
        if not on and start is not None:
            if x - start > best[1] - best[0]: best = (start, x)
            start = None
    return best

def head_offset(f):
    a, b, best = REF[..., 3] > 200, f[..., 3] > 200, None
    for dy in range(-8, 10):
        for dx in range(-4, 5):
            y = max(0, TOP + dy - 3)
            e = (np.roll(a, (dy, dx), (0, 1))[y:TOP + dy + 16] ^ b[y:TOP + dy + 16]).sum() + .01 * abs(dx)
            if best is None or e < best[0]: best = (e, dx, dy)
    return best[1:]

def fit(a, behind, n, i):
    """The accessory as worn in one frame, premultiplied BGRA."""
    f, out = frame(n, i), np.zeros((64, 56), np.int64)
    colour = lambda p: 255 << 24 | int(p[0]) << 16 | int(p[1]) << 8 | int(p[2])
    dx, dy = head_offset(f); first = np.where(a[..., 3].any(1))[0][0]; edge = colour(a[a[..., 3] > 0][0])
    angle = math.radians(TURN[i]) if n == 'twirl' else 0
    hl, hr = widest(f[TOP + dy + 12]); h0 = widest(REF[TOP + 12])
    for y in range(64):
        sy = y - dy
        if not 0 <= sy < 64: continue
        l, r = widest(f[y])
        if n != 'twirl' or behind == 'round' or abs(TURN[i]) <= 20:
            move = dx
            if n == 'twirl' and behind != 'round':
                move = round((hl + hr - h0[0] - h0[1]) / 2 + (hr - hl) / 2 * math.sin(angle))
            for x in range(56):
                inside = 0 <= x - move < 56 and a[sy, x - move, 3]
                if inside and (n != 'twirl' or behind == 'round' or l <= x < r): out[y, x] = colour(a[sy, x - move])
                elif behind == 'round' and sy < 12 and l <= x < r: out[y, x] = ERASE      # no scalp above the brim
            continue
        if r - l < 8: continue
        c, R = (l + r - 1) / 2, (r - l) / 2
        l0, r0 = widest(REF[sy]); c0, R0 = (l0 + r0 - 1) / 2, (r0 - l0) / 2
        for x in range(l, r):                                 # wrap it around him like a label on a bottle
            phi = (math.asin(max(-1, min(1, (x - c) / R))) - angle + math.pi) % (2 * math.pi) - math.pi
            if abs(phi) <= math.pi / 2:
                sx = round(c0 + R0 * math.sin(phi))
                if 0 <= sx < 56 and a[sy, sx, 3]: out[y, x] = colour(a[sy, sx])
            elif behind == 'band' and sy == first + 1: out[y, x] = edge
            elif behind == 'arms' and sy == first and abs(phi) < math.radians(125): out[y, x] = edge
    return out

out = ['// Made by make_wardrobe.py. Do not edit.', '#pragma once', '#include <cstdint>']
def pack(name, values):
    pal, runs = {}, []
    for v in np.asarray(values).ravel():
        k = pal.setdefault(int(v), len(pal))
        if runs and runs[-1][1] == k and runs[-1][0] < 65535: runs[-1][0] += 1
        else: runs.append([1, k])
    out.append(f'static const uint32_t {name}_pal[]={{' + ','.join(map(hex, pal)) + '};')
    out.append(f'static const uint16_t {name}_runs[]={{' + ','.join(f'{c},{k}' for c, k in runs) + '};')

for file, _, _, behind in ACCESSORIES:
    a = load(art / 'accessories' / f'{file}.png'); assert a.shape == (64, 56, 4), f'{file}.png must be 56x64'
    for n, count in STRIPS.items(): pack(f'{file}_{n}', np.concatenate([fit(a, behind, n, i) for i in range(count)], 1))
for n in ['bubble', 'bat']:
    b = load(art / 'boxes' / f'{n}.png'); out.append(f'static const int {n}_w={b.shape[1]},{n}_h={b.shape[0]};')
    pack(n, [255 << 24 | int(r) << 16 | int(g) << 8 | int(bl) if al else 0 for r, g, bl, al in b.reshape(-1, 4)])
out.append('#define WARDROBE(X) ' + ' '.join(f'X({f},"{n}",{SLOTS.index(s)})' for f, n, s, _ in ACCESSORIES))

font = ImageFont.truetype(str(art / 'font' / 'PixelifySans.ttf'), 12); rows, widths = [], []
for code in range(32, 127):
    im = Image.new('1', (16, 14)); d = ImageDraw.Draw(im); d.fontmode = '1'; d.text((0, -1), chr(code), font=font, fill=1)
    p = np.array(im); rows.append(','.join(hex(sum(int(v) << x for x, v in enumerate(row))) for row in p)); widths.append(5 if code == 32 else round(font.getlength(chr(code))))
out.append('static const uint16_t font_rows[95][14]={' + ','.join('{' + r + '}' for r in rows) + '};')
out.append('static const uint8_t font_widths[95]={' + ','.join(map(str, widths)) + '};')
font = ImageFont.truetype(str(art / 'font' / 'Tiny5.ttf'), 8); rows, widths = [], []
for code in range(32, 127):
    im = Image.new('1', (12, 9)); d = ImageDraw.Draw(im); d.fontmode = '1'; d.text((0, 0), chr(code), font=font, fill=1)
    p = np.array(im); rows.append(','.join(hex(sum(int(v) << x for x, v in enumerate(row))) for row in p)); widths.append(round(font.getlength(chr(code))))
out.append('static const uint16_t small_rows[95][9]={' + ','.join('{' + r + '}' for r in rows) + '};')
out.append('static const uint8_t small_widths[95]={' + ','.join(map(str, widths)) + '};')
(here / 'src' / 'wardrobe_data.h').write_text('\n'.join(out) + '\n')
print('ok', (here / 'src' / 'wardrobe_data.h').stat().st_size // 1024, 'KB')
