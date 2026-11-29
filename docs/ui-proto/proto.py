#!/usr/bin/env python3
"""Michanisma UI proportion study.

Renders a 128x64 logical screen at 6x nearest-neighbour so the pixel
grid is visible. This is a *specimen*, not the final glyph set: it exists
to lock the metrics (advance widths, cap height, row pitch, dither greys)
before the real font is drawn.

Design targets (Elektron-class instrument display):
  * 128x64 logical pixels, 1x authored, integer-scaled on device
  * proportional 1px-stroke glyphs, cap height 7, 1px tracking
  * most glyphs 4px wide, M/W 5px, I/J/L/T 3px, punct 1-2px
  * 6 parameter rows at 8px pitch, one inverted selected row
  * TRUE greys for text (a 1px stroke cannot survive dithering);
    dither is reserved for large areas: bar tracks, disabled blocks
  * no anti-aliasing anywhere
"""

from PIL import Image

W, H = 128, 64
SCALE = 6

# Font is the canonical generator source, not a copy.
import pathlib as _pl
import sys as _sys
_sys.path.insert(0, str(_pl.Path(__file__).resolve().parents[2] / "tools/fontgen"))
from font import F, advance, text_width  # noqa: E402


class Screen:
    """4-level canvas: 0 = black, 1 = white, 2 = grey, 3 = dark grey, 4 = dither."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [[0] * w for _ in range(h)]

    def put(self, x, y, v):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = v

    def fill(self, x, y, w, h, v):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, v)

    def inv(self, x, y, w, h):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if 0 <= xx < self.w and 0 <= yy < self.h:
                    self.px[yy][xx] = 1 if self.px[yy][xx] == 0 else 0

    def hline(self, x, y, w, v=1):
        self.fill(x, y, w, 1, v)

    def text(self, x, y, s, v=1, scale=1):
        cx = x
        for ch in s:
            art = F.get(ch)
            if art is None:
                art = ["##", "##", "##", "##", "##", "##", "##"]
            for gy, row in enumerate(art):
                for gx, c in enumerate(row):
                    if c == "#":
                        if scale == 1:
                            self.put(cx + gx, y + gy, v)
                        else:
                            self.fill(cx + gx * scale, y + gy * scale, scale, scale, v)
            cx += advance(ch)
        return cx

    def text_right(self, right, y, s, v=1, scale=1):
        self.text(right - text_width(s) * scale, y, s, v, scale)

    PALETTE = {
        0: (0, 0, 0),
        1: (235, 238, 240),
        2: (112, 117, 124),
        3: (54, 57, 62),
        4: (235, 238, 240),
    }

    def to_image(self):
        img = Image.new("RGB", (self.w, self.h), (0, 0, 0))
        pix = img.load()
        for y in range(self.h):
            for x in range(self.w):
                v = self.px[y][x]
                if v == 4:
                    v = 2 if (x + y) % 2 == 0 else 0  # 50% checker for areas
                pix[x, y] = self.PALETTE[v]
        return img


def upscale(img, s):
    return img.resize((img.width * s, img.height * s), Image.NEAREST)


# ------------------------------------------------------------ screens
def param_page():
    s = Screen(W, H)

    # Header 9px: pattern inverted, name dim, tempo right.
    tag = "A01"
    s.fill(2, 1, text_width(tag) + 4, 7, 1)
    s.text(4, 1, tag, 0)
    s.text(4 + text_width(tag) + 6, 1, "PATTERN", 2)
    s.text_right(126, 1, "120.0", 1)

    # Six parameter rows at 8px pitch, 9..55. Elektron row grammar:
    # NAME ───── bar ───── VALUE. Selected row inverts across the full width.
    rows = [
        ("CUT", "64", 0.50),
        ("RES", "12", 0.09),
        ("ATK", "0", 0.0),
        ("DEC", "48", 0.37),
        ("SUS", "100", 0.78),
        ("REL", "22", 0.17),
    ]
    for i, (name, val, norm) in enumerate(rows):
        y = 9 + i * 8
        sel = i == 0
        if sel:
            s.fill(0, y, W, 8, 1)
        ink = 0 if sel else 1
        dim = 0 if sel else 2
        s.text(4, y, name, dim)
        s.text_right(124, y, val, ink)

        bx, bw = 34, 62
        s.hline(bx, y + 3, bw, ink if sel else 3)
        fillw = int(bw * norm)
        if fillw:
            s.fill(bx, y + 2, fillw, 3, ink)

    # Footer 8px: page tabs, active inverted; track count right.
    tabs = [("SRC", True), ("FLT", False), ("AMP", False), ("LFO", False), ("FX", False)]
    x = 4
    for label, active in tabs:
        w = text_width(label)
        if active:
            s.fill(x - 1, 56, w + 2, 8, 1)
            s.text(x, 57, label, 0)
        else:
            s.text(x, 57, label, 2)
        x += w + 6
    s.text_right(126, 57, "T1/8", 2)
    return s


def popup_page():
    s = param_page()
    # Value popup: 1px box, big 2x value, name underneath. Elektron shows
    # this in place of the param list while the encoder moves; it vanishes
    # instantly ~900ms after the last tick.
    bw, bh = 74, 34
    bx, by = (W - bw) // 2, 14
    s.fill(bx, by, bw, bh, 0)
    for off in range(bw):
        s.put(bx + off, by, 1)
        s.put(bx + off, by + bh - 1, 1)
    for off in range(bh):
        s.put(bx, by + off, 1)
        s.put(bx + bw - 1, by + off, 1)

    s.text(bx + 5, by + 3, "CUTOFF", 2)
    s.text_right(bx + bw - 5, by + 3, "LP", 2)

    big = "64"
    sc = 2
    s.text(bx + (bw - text_width(big) * sc) // 2, by + 12, big, 1, sc)

    # Position bar under the value.
    s.hline(bx + 8, by + 29, bw - 16, 3)
    s.fill(bx + 8, by + 28, int((bw - 16) * 0.5), 3, 1)
    return s


def font_specimen():
    s = Screen(128, 34)
    s.text(2, 2, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 1)
    s.text(2, 12, "0123456789 .,:/-+%()<>", 1)
    s.text(2, 22, "MICHANISMA 128X64 4PX", 2)
    return s


if __name__ == "__main__":
    a = upscale(param_page().to_image(), SCALE)
    b = upscale(popup_page().to_image(), SCALE)
    c = upscale(font_specimen().to_image(), SCALE)

    pad = 16
    sheet = Image.new("RGB", (a.width * 2 + pad * 3, a.height + c.height + pad * 3), (18, 18, 18))
    sheet.paste(a, (pad, pad))
    sheet.paste(b, (a.width + pad * 2, pad))
    sheet.paste(c, (pad, a.height + pad * 2))
    sheet.save("michanisma-ui-study.png")

    # Also dump the raw 128x64 frames for golden comparison later.
    param_page().to_image().save("frame-param.png")
    popup_page().to_image().save("frame-popup.png")
    print("wrote michanisma-ui-study.png")
