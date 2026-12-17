"""Draws the TauPatch banner (docs/images/banner.png, 1920x1080) for GitHub and Nexus.

Original artwork in the menu's holographic blue: no game logo, font or image is used.
Needs Pillow and the Windows fonts Bahnschrift and Segoe UI.
    python tools/art/banner.py [version]
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H, SS = 1920, 1080, 2  # drawn at 2x, then scaled down for smooth edges
VERSION = sys.argv[1] if len(sys.argv) > 1 else "0.1.0"
FONTS = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts")
OUT = os.path.join(os.path.dirname(__file__), "..", "..", "docs", "images", "banner.png")

ACCENT = (92, 204, 255)
ACCENT_DIM = (51, 133, 184)
TEXT = (224, 240, 247)
TEXT_DIM = (133, 158, 176)


def S(v):
    return int(v * SS)


def font(name, size, variation=None):
    f = ImageFont.truetype(os.path.join(FONTS, name), S(size))
    if variation:
        f.set_variation_by_name(variation)
    return f


def spaced(draw, xy, text, fnt, fill, spacing):
    x, y = xy
    for ch in text:
        draw.text((x, y), ch, font=fnt, fill=fill)
        x += draw.textlength(ch, font=fnt) + S(spacing)
    return x


def glow_layer(size, paint, radius, strength=1):
    layer = Image.new("RGBA", size, (0, 0, 0, 0))
    paint(ImageDraw.Draw(layer))
    blurred = layer.filter(ImageFilter.GaussianBlur(S(radius)))
    for _ in range(strength - 1):
        blurred = Image.alpha_composite(blurred, blurred)
    return blurred, layer


def background():
    img = Image.new("RGBA", (S(W), S(H)), (2, 6, 10, 255))
    px = ImageDraw.Draw(img)
    # radial light behind the title
    cx, cy, r = S(620), S(470), S(1100)
    for i in range(60, 0, -1):
        t = i / 60
        c = (int(4 + 18 * (1 - t)), int(14 + 40 * (1 - t)), int(22 + 60 * (1 - t)), 255)
        px.ellipse((cx - r * t, cy - r * t * 0.75, cx + r * t, cy + r * t * 0.75), fill=c)
    img = img.filter(ImageFilter.GaussianBlur(S(40)))
    grid = Image.new("RGBA", img.size, (0, 0, 0, 0))
    g = ImageDraw.Draw(grid)
    step = S(48)
    for x in range(0, img.width, step):
        g.line((x, 0, x, img.height), fill=ACCENT + (10,), width=1)
    for y in range(0, img.height, step):
        g.line((0, y, img.width, y), fill=ACCENT + (10,), width=1)
    for y in range(0, img.height, S(4)):  # scanlines
        g.line((0, y, img.width, y), fill=(0, 0, 0, 40), width=S(1))
    return Image.alpha_composite(img, grid)


def emblem(img):
    """Geometric tau mark in a hexagon frame, top right of the title."""
    cx, cy = S(1500), S(330)

    def hexagon(r):
        return [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))) for a in range(-90, 270, 60)]

    def paint(d):
        outer, inner = hexagon(S(185)), hexagon(S(160))
        d.polygon(outer, outline=ACCENT + (170,), width=S(3))
        d.polygon(inner, outline=ACCENT + (45,), width=S(1))
        for x, y in outer:  # small squares on the corners
            d.rectangle((x - S(5), y - S(5), x + S(5), y + S(5)), fill=ACCENT + (220,))
        # tau built from straight bars: top bar, stem, short foot to the right
        t = S(24)
        top, bottom = cy - S(70), cy + S(78)
        d.rectangle((cx - S(88), top, cx + S(88), top + t), fill=ACCENT + (255,))
        d.rectangle((cx - S(16) - t // 2, top + t, cx - S(16) + t // 2, bottom), fill=ACCENT + (255,))
        d.polygon([(cx - S(16) - t // 2, bottom), (cx - S(16) + t // 2, bottom - t), (cx + S(34), bottom - t),
                   (cx + S(34), bottom)], fill=ACCENT + (255,))
    blur, sharp = glow_layer(img.size, paint, 16)
    img.alpha_composite(blur)
    img.alpha_composite(sharp)


def menu_mock(img):
    """Abstract F1 menu panel, bottom right."""
    x0, y0, x1, y1 = S(1190), S(560), S(1810), S(960)
    panel = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(panel)
    d.rectangle((x0, y0, x1, y1), fill=(5, 13, 20, 230), outline=ACCENT + (110,), width=S(2))
    d.rectangle((x0, y0, x1, y0 + S(40)), fill=(8, 26, 38, 255))
    f = font("bahnschrift.ttf", 17, "SemiBold")
    spaced(d, (x0 + S(16), y0 + S(10)), "TAUPATCH  " + VERSION, f, TEXT, 2)
    side = x0 + S(150)
    d.line((side, y0 + S(40), side, y1 - S(40)), fill=ACCENT + (60,), width=S(1))
    fs = font("bahnschrift.ttf", 17)
    for i, name in enumerate(["Display", "Controls", "Performance", "Game", "Status", "About"]):
        y = y0 + S(58) + i * S(40)
        if i == 2:
            d.rectangle((x0 + S(6), y - S(6), side - S(8), y + S(28)), fill=ACCENT + (40,))
            d.rectangle((x0 + S(6), y - S(6), x0 + S(10), y + S(28)), fill=ACCENT + (255,))
        d.text((x0 + S(22), y), name, font=fs, fill=TEXT if i == 2 else TEXT_DIM)
    fh = font("bahnschrift.ttf", 15, "SemiBold")
    fo = font("bahnschrift.ttf", 17)
    fd = font("segoeui.ttf", 13)
    y = y0 + S(56)
    for header, items in [("SYNC", [("Fix V-Sync", "Syncs to your monitor, not 30 fps", True)]),
                          ("HIGH FRAME RATES", [("Precise frame time", "Removes small stutters", False),
                                                ("Fix physics", "Ragdolls behave as at 30 fps", False)])]:
        spaced(d, (side + S(22), y), header, fh, ACCENT, 2)
        y += S(24)
        d.line((side + S(22), y, x1 - S(22), y), fill=ACCENT + (90,), width=S(1))
        y += S(14)
        for label, desc, restart in items:
            bx = side + S(22)
            d.rectangle((bx, y + S(2), bx + S(18), y + S(20)), outline=ACCENT + (180,), width=S(2))
            d.line((bx + S(4), y + S(11), bx + S(8), y + S(16), bx + S(15), y + S(5)), fill=ACCENT, width=S(3))
            d.text((bx + S(30), y), label, font=fo, fill=TEXT)
            if restart:
                d.text((bx + S(30) + d.textlength(label, font=fo) + S(12), y + S(3)), "RESTART", font=fd, fill=ACCENT_DIM)
            d.text((bx + S(30), y + S(26)), desc, font=fd, fill=TEXT_DIM)
            y += S(58)
        y += S(8)
    d.line((x0, y1 - S(40), x1, y1 - S(40)), fill=ACCENT + (60,), width=S(1))
    d.text((x0 + S(16), y1 - S(30)), "11 fixes active   |   280 fps   |   settings saved", font=fd, fill=TEXT_DIM)
    blur = panel.filter(ImageFilter.GaussianBlur(S(18)))
    img.alpha_composite(Image.eval(blur, lambda v: v // 2))
    img.alpha_composite(panel)


def text_block(img):
    d = ImageDraw.Draw(img)
    x = S(140)
    spaced(d, (x, S(250)), "DEAD SPACE 3   \u00b7   COMMUNITY PATCH", font("bahnschrift.ttf", 26, "SemiBold"), ACCENT, 6)

    title = font("bahnschrift.ttf", 170, "Bold")
    def paint(dd):
        spaced(dd, (x - S(6), S(285)), "TAUPATCH", title, ACCENT + (255,), 10)
    blur, _ = glow_layer(img.size, paint, 22, 2)
    img.alpha_composite(blur)
    d = ImageDraw.Draw(img)
    end = spaced(d, (x - S(6), S(285)), "TAUPATCH", title, TEXT, 10)

    y = S(495)
    d.line((x, y, x + S(70), y), fill=ACCENT, width=S(4))
    d.line((x + S(84), y, end, y), fill=ACCENT + (90,), width=S(2))
    d.text((x, S(520)), "High frame rate and high resolution fixes,", font=font("segoeuil.ttf", 38), fill=TEXT)
    d.text((x, S(568)), "with an in-game menu.", font=font("segoeuil.ttf", 38), fill=TEXT)

    features = ["Real V-Sync at your refresh rate", "Raw mouse input", "Precise frame time",
                "Even mouse axes", "Physics tuned to the frame rate", "Readable subtitles",
                "16x anisotropic filtering", "4GB patch in one click"]
    ff = font("segoeui.ttf", 24)
    for i, feat in enumerate(features):
        cx = x + (i % 2) * S(470)
        cy = S(680) + (i // 2) * S(52)
        d.polygon([(cx, cy + S(9)), (cx + S(8), cy + S(17)), (cx, cy + S(25)), (cx - S(8), cy + S(17))], fill=ACCENT)
        d.text((cx + S(22), cy), feat, font=ff, fill=TEXT)

    fb = font("bahnschrift.ttf", 20, "SemiBold")
    bx = x
    for tag in ["v" + VERSION, "PRESS F1", "GAME FILES UNTOUCHED"]:
        w = d.textlength(tag, font=fb) + S(2) * (len(tag) - 1) + S(32)
        d.rectangle((bx, S(925), bx + w, S(965)), outline=ACCENT + (160,), width=S(2))
        spaced(d, (bx + S(16), S(933)), tag, fb, TEXT, 2)
        bx += w + S(16)


def corners(img):
    d = ImageDraw.Draw(img)
    m, L = S(40), S(70)
    for (cx, cy, dx, dy) in [(m, m, 1, 1), (S(W) - m, m, -1, 1), (m, S(H) - m, 1, -1), (S(W) - m, S(H) - m, -1, -1)]:
        d.line((cx, cy, cx + dx * L, cy), fill=ACCENT + (150,), width=S(3))
        d.line((cx, cy, cx, cy + dy * L), fill=ACCENT + (150,), width=S(3))


def main():
    img = background()
    emblem(img)
    menu_mock(img)
    text_block(img)
    corners(img)
    out = img.resize((W, H), Image.LANCZOS).convert("RGB")
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    out.save(OUT, optimize=True)
    print(os.path.abspath(OUT))


if __name__ == "__main__":
    main()
