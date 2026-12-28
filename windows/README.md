# Boo for Windows, source

Native C++, no dependencies. `src/ghost.cpp` is a line-by-line port of `Ghost.swift`.

Build: `pip install ziglang`, then `python build.py`. The result is `build/Boo.exe`.

Settings are saved in `%LOCALAPPDATA%\Boo\settings.json`.

After changing the sprites: `python make_sprites_data.py <folder with idle.png, nudge.png, twirl.png, sleep.png>` (needs Pillow), then build.

New accessory: save a 56x64 transparent PNG, lined up with the first frame of `art/idle.png`, in `art/accessories`, add a line to `ACCESSORIES` in `make_wardrobe.py`, run it (needs Pillow and numpy), then build. It is fitted to every animation and appears in Dress Up by itself.

The menu font is Pixelify Sans and the bubble font is Tiny5 (both SIL Open Font License, see `art/font`).

`test/test.cpp` checks how he behaves. `test/check.py` compares the drawings with the original app's, which aren't in this copy.
