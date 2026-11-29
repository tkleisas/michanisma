#!/usr/bin/env python3
"""Phone layout proposal: track column left, screen centre, jog right,
16 step pads, 2-octave keyboard underneath.

Drawn at 2x: 800x360 dp -> 1600x720 px. The LCD is the real 128x64 frame
scaled 7x, not a redrawing. Panel text is silkscreen sans, deliberately not
the display font.
"""

import pathlib
from PIL import Image, ImageDraw, ImageFont

DP = 2
W, H = 800 * DP, 360 * DP

BASE = (10, 10, 10)
PANEL = (20, 20, 20)
PAD = (16, 17, 18)
LINE = (42, 45, 49)
LINE_HI = (58, 63, 69)
INK = (235, 238, 240)
DIM = (112, 117, 124)
ACCENT = (168, 206, 214)
KEY_WHITE = (216, 218, 220)
KEY_BLACK = (14, 15, 16)

FONT_DIR = pathlib.Path("/usr/share/fonts/truetype/dejavu")
SANS = FONT_DIR / "DejaVuSans.ttf"
SANS_B = FONT_DIR / "DejaVuSans-Bold.ttf"
SANS_C = FONT_DIR / "DejaVuSansCondensed.ttf"


def font(path, px):
    return ImageFont.truetype(str(path), px)


img = Image.new("RGB", (W, H), BASE)
d = ImageDraw.Draw(img)


def rect(x, y, w, h, fill, outline=None, ow=2):
    d.rectangle([x, y, x + w - 1, y + h - 1], fill=fill)
    if outline:
        for i in range(ow):
            d.rectangle([x + i, y + i, x + w - 1 - i, y + h - 1 - i], outline=outline)


def label(text, x, y, f, color=INK, anchor="mm"):
    d.text((x, y), text, font=f, fill=color, anchor=anchor)


# ---------------------------------------------------------------- panel
# outer bezel
rect(0, 0, W, H, BASE)

# ---------------------------------------------------------------- track column
TX, TY, TW, TH = 16, 16, 88, 680
rect(TX, TY, TW, TH, PANEL, LINE)

btn_h = 60
gap = 4
y = TY + 8
for i in range(8):
    active = i == 0
    rect(TX + 8, y, TW - 16, btn_h, INK if active else PAD,
         INK if active else LINE)
    label(f"T{i + 1}", TX + 16, y + btn_h // 2 + 1,
          font(SANS_B, 24), BASE if active else DIM, anchor="lm")
    if i == 7:
        # machine badge: sampler
        label("S", TX + TW - 14, y + 16, font(SANS_C, 15),
              INK if active else ACCENT)
    y += btn_h + gap

# transport
py = 16 + 680 - 148
rect(TX + 8, py, TW - 16, 64, PAD, LINE)
d.polygon([(TX + 38, py + 18), (TX + 38, py + 46), (TX + 60, py + 32)], fill=INK)
rect(TX + 8, py + 72, TW - 16, 64, PAD, LINE)
d.ellipse([TX + 34, py + 92, TX + 58, py + 116], fill=(190, 84, 84))

# ---------------------------------------------------------------- LCD
LX, LY = 116, 16
PADPIX = 5 * DP
LW = 128 * 7 + PADPIX * 2
LH = 64 * 7 + PADPIX * 2
rect(LX, LY, LW, LH, PANEL, LINE)
lcd = Image.open(pathlib.Path(__file__).parent / "lcd-frame.png")
lcd = lcd.resize((128 * 7, 64 * 7), Image.NEAREST)
img.paste(lcd, (LX + PADPIX, LY + PADPIX))

# ---------------------------------------------------------------- jog column
JX = 1584 - 480
JW = 480
JY = 16
# jog body
cx, cy = JX + JW // 2, JY + 192
r = 180
d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(13, 15, 17),
          outline=LINE, width=2)
d.ellipse([cx - r + 12, cy - r + 12, cx + r - 12, cy + r - 12],
          outline=(27, 30, 34), width=6)
# 24 detent marks
import math
for i in range(24):
    a = (i / 24) * 2 * math.pi - math.pi / 2
    major = i % 6 == 0
    r0 = r * (0.80 if major else 0.87)
    r1 = r * 0.95
    col = ACCENT if major else LINE_HI
    d.line([(cx + math.cos(a) * r0, cy + math.sin(a) * r0),
            (cx + math.cos(a) * r1, cy + math.sin(a) * r1)],
           fill=col, width=3 if major else 2)
# row dots (bottom arc)
for i in range(6):
    a = math.pi * (0.22 + 0.56 * i / 5)
    lit = i == 1
    rr = 7 if lit else 4
    d.ellipse([cx + math.cos(a) * r * 0.60 - rr,
               cy - r * 0 + math.sin(a) * r * 0.60 - rr,
               cx + math.cos(a) * r * 0.60 + rr,
               cy + math.sin(a) * r * 0.60 + rr],
              fill=ACCENT if lit else LINE_HI)
# hub and notch
d.ellipse([cx - r * 0.48, cy - r * 0.48, cx + r * 0.48, cy + r * 0.48],
          fill=(21, 24, 27), outline=LINE, width=2)
na = -math.pi / 2 + 0.25
d.line([(cx + math.cos(na) * r * 0.14, cy + math.sin(na) * r * 0.14),
        (cx + math.cos(na) * r * 0.44, cy + math.sin(na) * r * 0.44)],
       fill=ACCENT, width=4)
d.ellipse([cx - 4, cy - 4, cx + 4, cy + 4], fill=DIM)

# FINE
rect(JX + 50, JY + 402, 380, 56, PAD, LINE)
label("FINE", JX + 240, JY + 430, font(SANS_C, 20), DIM)

# ---------------------------------------------------------------- steps
SX, SY = 116, 496
SW, SH = 1468, 76
count = 16
sgap = 6
pw = (SW - sgap * (count - 1)) // count
active_steps = {0, 4, 8, 12}
playhead = 8
for i in range(count):
    x = SX + i * (pw + sgap)
    on = i in active_steps
    head = i == playhead
    rect(x, SY, pw, SH, INK if on else PAD, ACCENT if head else LINE,
         2 if head else 1)
    if i % 4 == 0:
        label(str(i + 1), x + 12, SY + SH - 14, font(SANS_C, 16),
              BASE if on else DIM, anchor="lm")

# ---------------------------------------------------------------- keyboard
KX, KY = 116, 584
KW, KH = 1468, 112
# octave buttons
rect(KX, KY, 100, KH, PAD, LINE)
label("OCT", KX + 50, KY + 30, font(SANS_C, 16), DIM)
label("\u2212", KX + 50, KY + 70, font(SANS_C, 34), INK)
rect(KX + 108, KY, 100, KH, PAD, LINE)
label("OCT", KX + 158, KY + 30, font(SANS_C, 16), DIM)
label("+", KX + 158, KY + 68, font(SANS_C, 32), INK)

kstart = KX + 224
kwidth = KX + KW - kstart
whites = ["C", "D", "E", "F", "G", "A", "B",
          "C", "D", "E", "F", "G", "A", "B", "C"]
ww = kwidth / len(whites)
for i, name in enumerate(whites):
    x = kstart + i * ww
    rect(int(x) + 1, KY, int(ww) - 2, KH, KEY_WHITE, (0, 0, 0), 2)
    if name == "C":
        octv = 3 + i // 7
        label(f"C{octv}", int(x + ww / 2), KY + KH - 18,
              font(SANS_C, 16), (70, 70, 70))
# pressed white key (G4 = white index 11)
px = kstart + 11 * ww
rect(int(px) + 1, KY, int(ww) - 2, KH, (205, 233, 239), (0, 0, 0), 2)

# black keys
for i in [0, 1, 3, 4, 5, 7, 8, 10, 11, 12]:
    bw = ww * 0.62
    x = kstart + (i + 1) * ww - bw / 2
    rect(int(x), KY, int(bw), int(KH * 0.62), KEY_BLACK, (90, 94, 99), 2)

img.save(pathlib.Path(__file__).parent / "layout-proposal.png")
print("wrote layout-proposal.png")
