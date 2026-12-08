#!/usr/bin/env python3
"""Generates the in-game side menu overlay (RetroArch image overlay) used by galla-gamemenu.

  gen-gamemenu.py <outdir>

Writes into <outdir>: gamemenu.cfg and four PNGs, one per overlay screen:
  hidden.png                      nothing (overlay 0, the state while a game runs)
  resume.png restart.png quit.png the left-hand panel with that entry highlighted (overlays 1..3)
The order matters: galla-gamemenu steps through them with RetroArch's OVERLAY_NEXT, so it must match OVERLAYS and
the "1 + item" numbering in src/galla-gamemenu.c.

Drawn on the launcher's 240x240 canvas with its pixel font and red/black palette, then scaled 3x (nearest) to the
Rotate's 720x720 screen, so the overlay needs no scaling (RetroArch would smooth it) and looks like the launcher.
Needs Pillow. The font is read from gen-pixel-assets.py next to galla-ui so the two never drift apart.
"""
import os
import sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SCALE = 3
LOGICAL = 240
PANEL_W = 104

# launcher palette (K_* in galla-ui.c, untinted)
BLACK, WHITE, DIM, MUTE = (8, 0, 3), (255, 244, 244), (216, 168, 172), (150, 84, 92)
RED, REDL, REDM, REDD = (232, 40, 52), (255, 112, 120), (150, 18, 32), (74, 8, 18)

ITEMS = [("resume", "RESUME"), ("restart", "RESTART"), ("quit", "QUIT")]


def load_font():
    src_path = os.path.join(HERE, "..", "..", "galla-ui", "tools", "gen-pixel-assets.py")
    src = open(src_path).read()
    src = src[:src.index("ASCII = [")]          # glyph table only; the rest of that file writes the C header
    ns = {}
    exec(compile(src, src_path, "exec"), ns)
    return ns["F"]


FONT = load_font()


def text(img, x, y, s, col, scale=1):
    for ch in s:
        for row, bits in enumerate(FONT.get(ch, FONT[" "])):
            for bit, b in enumerate(bits):
                if b == "1":
                    px, py = x + bit * scale, y + row * scale
                    for dy in range(scale):
                        for dx in range(scale):
                            img.putpixel((px + dx, py + dy), col + (255,))
        x += 6 * scale
    return x


def rect(img, x, y, w, h, col):
    for yy in range(y, y + h):
        for xx in range(x, x + w):
            img.putpixel((xx, yy), col)


def screen(selected):
    img = Image.new("RGBA", (LOGICAL, LOGICAL), (0, 0, 0, 0))
    rect(img, 0, 0, LOGICAL, LOGICAL, BLACK + (110,))            # dim the paused game
    rect(img, 0, 0, PANEL_W, LOGICAL, BLACK + (238,))            # the panel
    rect(img, PANEL_W - 2, 0, 1, LOGICAL, RED + (255,))          # accent edge
    rect(img, PANEL_W - 1, 0, 1, LOGICAL, REDD + (255,))
    text(img, 10, 14, "PAUSED", WHITE, 2)
    rect(img, 10, 32, PANEL_W - 22, 2, RED + (255,))
    for i, (_, label) in enumerate(ITEMS):
        y = 52 + i * 30
        if i == selected:
            rect(img, 4, y - 6, PANEL_W - 9, 26, RED + (255,))
            rect(img, 4, y + 18, PANEL_W - 9, 2, REDM + (255,))
            text(img, 10, y, label, WHITE, 2)
        else:
            text(img, 10, y, label, DIM, 2)
    text(img, 10, 200, "UP/DOWN MOVE", MUTE, 1)
    text(img, 10, 212, "A SELECT", MUTE, 1)
    text(img, 10, 224, "B RESUME", MUTE, 1)
    return img.resize((LOGICAL * SCALE, LOGICAL * SCALE), Image.NEAREST)


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    Image.new("RGBA", (16, 16), (0, 0, 0, 0)).save(os.path.join(out, "hidden.png"), optimize=True)
    for i, (name, _) in enumerate(ITEMS):
        screen(i).save(os.path.join(out, name + ".png"), optimize=True)
    names = ["hidden"] + [n for n, _ in ITEMS]
    cfg = ["overlays = %d" % len(names), ""]
    for i, n in enumerate(names):
        cfg += ['overlay%d_overlay = "%s.png"' % (i, n),
                'overlay%d_name = "%s"' % (i, n),
                "overlay%d_full_screen = true" % i,
                "overlay%d_descs = 0" % i, ""]
    open(os.path.join(out, "gamemenu.cfg"), "w").write("\n".join(cfg))


if __name__ == "__main__":
    main()
