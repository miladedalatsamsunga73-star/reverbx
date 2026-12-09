"""Draw a mock-up of the ReverbX window (980x700).

Geometry follows Source/PluginEditor.cpp: inset (26, 14), header 40 px,
wave 160 px, gap 16, mode pills 32 px, gap 22, middle band 200 px,
bottom row 90 px, then the last row of 5 capsules. This is a drawing of the
layout, not a screenshot of a built plugin.
"""

import math

from PIL import Image, ImageDraw, ImageFont

W, H = 980, 700
S = 2

BG = (5, 7, 13)
PANEL_TOP = (10, 15, 26)
PANEL_BOTTOM = (5, 7, 13)
GLASS = (17, 24, 39)
ACCENT = (34, 211, 238)
ACCENT_SOFT = (167, 139, 250)
TEXT = (241, 245, 249)
DIM = (148, 163, 184)

img = Image.new("RGB", (W * S, H * S), BG)
d = ImageDraw.Draw(img)


def font(size):
    try:
        return ImageFont.load_default(size=size * S)
    except TypeError:
        return ImageFont.load_default()


def text(x, y, value, size, colour=TEXT):
    d.text((x * S, y * S), value, font=font(size), fill=colour)


def text_box(x, y, w, h, value, size, colour=TEXT, align="left"):
    f = font(size)
    bb = d.textbbox((0, 0), value, font=f)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    px = x * S
    if align == "right":
        px = (x + w) * S - tw - bb[0]
    elif align == "center":
        px = x * S + (w * S - tw) / 2 - bb[0]
    py = y * S + (h * S - th) / 2 - bb[1]
    d.text((px, py), value, font=f, fill=colour)


# window
d.rounded_rectangle([10 * S, 10 * S, (W - 10) * S, (H - 10) * S], radius=16 * S, fill=PANEL_TOP)
d.rounded_rectangle([10 * S, 10 * S, (W - 10) * S, (H - 10) * S], radius=16 * S,
                    outline=(255, 255, 255, 20), width=max(1, S // 2))

# header
text_box(26, 14, 58, 40, "PRESET", 12, DIM)
d.rounded_rectangle([84 * S, 21 * S, 264 * S, 47 * S], radius=5 * S, fill=GLASS,
                    outline=(63, 169, 255, 110), width=max(1, S // 2))
text(94, 27, "Cinematic Hall", 13)
d.polygon([(246 * S, 32 * S), (256 * S, 32 * S), (251 * S, 39 * S)], fill=ACCENT)

text_box(0, 14, W, 30, "REVERBX", 26, TEXT, align="center")
text_box(0, 40, W, 14, "DEEP CINEMATIC REVERB", 11, DIM, align="center")

d.rounded_rectangle([(W - 122) * S, 21 * S, (W - 26) * S, 47 * S], radius=13 * S,
                    outline=(255, 255, 255, 30), width=max(1, S // 2))
text_box(W - 122, 21, 96, 26, "BYPASS", 13, DIM, align="center")

d.line([26 * S, 58 * S, (W - 26) * S, 58 * S], fill=(255, 255, 255, 16), width=max(1, S // 2))

# wave display
wx, wy, ww, wh = 26, 62, W - 52, 160
d.rounded_rectangle([wx * S, wy * S, (wx + ww) * S, (wy + wh) * S], radius=14 * S,
                    fill=(5, 7, 13), outline=(255, 255, 255, 16), width=max(1, S // 2))
cy = wy + wh / 2
wave_mask = Image.new("L", img.size, 0)
ImageDraw.Draw(wave_mask).rounded_rectangle(
    [wx * S, wy * S, (wx + ww) * S, (wy + wh) * S], radius=14 * S, fill=255)
wave_layer = Image.new("RGB", img.size, (5, 7, 13))
wd = ImageDraw.Draw(wave_layer)
for layer in range(-4, 5):
    alpha = 0.55 - abs(layer) * 0.075
    colour = ACCENT_SOFT if layer == 0 else (
        int(ACCENT[0]), int(ACCENT[1]), int(ACCENT[2]))
    pts = []
    for px in range(wx + 2, wx + ww - 2, 3):
        t = (px - wx) / ww * math.pi * 2 * 1.15
        amp = 34
        y = (cy + layer * amp * 0.42
             + math.sin(t * 0.85 + layer * 0.22) * amp * 0.55
             + math.sin(t * 2.3 + 1.0 + layer * 0.5) * amp * 0.16)
        pts.append((px * S, y * S))
    wd.line(pts, fill=colour, width=2 if layer == 0 else 1, joint="curve")
img.paste(wave_layer, (0, 0), wave_mask)
d = ImageDraw.Draw(img)

# mode pills
pill_w, pill_gap, pill_h = 112, 6, 32
total = 5 * pill_w + 4 * pill_gap
px0 = (W - total) // 2
py0 = 238
names = ["ROOM", "PLATE 1", "PLATE 2", "HALL", "SHIMMER"]
for i, name in enumerate(names):
    x = px0 + i * (pill_w + pill_gap)
    on = i == 3
    d.rounded_rectangle([x * S, py0 * S, (x + pill_w) * S, (py0 + pill_h) * S],
                        radius=pill_h // 2 * S,
                        fill=ACCENT if on else None,
                        outline=None if on else (255, 255, 255, 26),
                        width=max(1, S // 2))
    text_box(x, py0, pill_w, pill_h, name, 13, TEXT if on else DIM, align="center")


def capsule(x, y, w, h, name, value, frac):
    d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], radius=12 * S, fill=GLASS,
                        outline=(255, 255, 255, 16), width=max(1, S // 2))
    if frac > 0.01:
        d.rounded_rectangle([x * S, y * S, (x + max(24, w * frac)) * S, (y + h) * S], radius=12 * S,
                            fill=(20, 55, 70))
    text(x + 16, y + h / 2 - 8, name, 13, TEXT)
    text_box(x, y, w - 16, h, value, 13, TEXT, align="right")


# left column
lx, lw = 26, 290
capsule(lx, 292, lw, 46, "PRE-DELAY", "48.0 ms", 0.2)
capsule(lx, 350, lw, 46, "DECAY", "18.0 s", 0.55)
capsule(lx, 408, lw, 46, "SIZE", "0.88", 0.88)

# right column
rx = W - 26 - 290
capsule(rx, 292, 290, 46, "DIFFUSION", "0.86", 0.86)
capsule(rx, 350, 290, 46, "MOD RATE", "0.42 Hz", 0.18)
capsule(rx, 408, 290, 46, "MOD DEPTH", "0.50", 0.5)

# centre mix knob
k = 170
kx, ky = (W - k) // 2, 290
d.ellipse([kx * S, ky * S, (kx + k) * S, (ky + k) * S], fill=(10, 15, 26))
level = 0.55
fy = ky + k - k * level
d.ellipse([kx * S, ky * S, (kx + k) * S, (ky + k) * S], fill=None)
# waterline fill
mask = Image.new("L", img.size, 0)
md = ImageDraw.Draw(mask)
md.ellipse([kx * S, ky * S, (kx + k) * S, (ky + k) * S], fill=255)
layer = Image.new("RGB", img.size, (34, 211, 238))
ld = ImageDraw.Draw(layer)
ld.rectangle([kx * S, fy * S, (kx + k) * S, (ky + k) * S], fill=(34, 211, 238))
img.paste(layer, (0, 0), mask)
d = ImageDraw.Draw(img)
d.ellipse([kx * S, ky * S, (kx + k) * S, (ky + k) * S], outline=(255, 255, 255, 24),
          width=max(1, S // 2))
text_box(kx, ky, k, k, "55%", 34, TEXT, align="center")
text_box(kx, ky + 30, k, k, "MIX", 12, TEXT, align="center")

# bottom row: low cut curve, ducking, high cut curve
by = 520


def curve(x, y, w, h, title, value, low):
    text(x, y, title, 12, DIM)
    text_box(x, y, w, 16, value, 12, TEXT, align="right")
    py = y + 24
    pts = []
    for i in range(49):
        t = i / 48
        g = 1 / (1 + (0.09 / max(0.001, t)) ** 3) if low else 1 / (1 + (t / 0.92) ** 6)
        pts.append(((x + t * w) * S, (py + h - 24 - g * (h - 30)) * S))
    d.line(pts, fill=ACCENT, width=2, joint="curve")
    dot_t = 0.28 if low else 0.6
    dot_y = py + h - 24 - (1 / (1 + (0.09 / dot_t) ** 3) if low else 1 / (1 + (dot_t / 0.92) ** 6)) * (h - 30)
    dotx = x + dot_t * w
    d.ellipse([dotx * S - 4 * S, (dot_y - 4) * S, dotx * S + 4 * S, (dot_y + 4) * S],
              fill=ACCENT_SOFT)


curve(26, by, 260, 86, "LOW CUT", "55 Hz", True)
curve(W - 26 - 260, by, 260, 86, "HIGH CUT", "7.2 kHz", False)
capsule(340, by + 20, 300, 46, "DUCKING", "0.25", 0.25)

# last row
row_y = by + 98
count, gap = 5, 10
cell = (W - 52 - (count - 1) * gap) // count
extras = [("SHIMMER", "0.18", 0.18), ("PULSE", "0.00", 0.0), ("PULSE RATE", "1.00 Hz", 0.3),
          ("CLEAN", "0.00", 0.0), ("OUTPUT", "0.0 dB", 0.5)]
for i, (name, value, frac) in enumerate(extras):
    x = 26 + i * (cell + gap)
    capsule(x, row_y, cell, 46, name, value, frac)

img.save("docs/ui-mockup.png")
print("saved docs/ui-mockup.png", img.size)
