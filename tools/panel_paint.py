"""panel_paint.py - what is printed on Pawnz: walnut, bottle-green enamel, cream letters, paper cards and key caps (3x screen pixels).

    python tools/panel_paint.py     writes tools/chassis/print_<page>.png and key_<name>.png

The walnut is walnut.jpg beside the prints (our own, from the gear kit). Uses gc_mark.stamp for the Greasy.wtf logo (never text).
"""
import math
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gc_mark  # noqa: E402
import panel  # noqa: E402
import panel_geom as G  # noqa: E402

S = 3
OUT = os.path.join(HERE, "chassis")


def font(size, kind="semi"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "medium": "BarlowSemiCondensed-Medium.ttf",
            "black": "TitilliumWeb-Black.ttf", "hand": "SedgwickAve-Regular.ttf"}[kind]
    return ImageFont.truetype(os.path.join(HERE, "fonts", name), int(round(size * S)))


def text(d, x, y, s, size, fill=G.INK, anchor="lm", track=0.0, kind="semi"):
    f = font(size, kind)
    if not track:
        d.text((x * S, y * S), s, font=f, fill=fill, anchor=anchor)
        return f.getlength(s) / S
    w = sum(f.getlength(c) for c in s) / S + track * (len(s) - 1)
    cx = x - w / 2.0 if anchor[0] == "m" else x - w if anchor[0] == "r" else x
    for c in s:
        d.text((cx * S, y * S), c, font=f, fill=fill, anchor="l" + anchor[1])
        cx += f.getlength(c) / S + track
    return w


def frame(d, page, box, title):
    """a brass line along the top of the plate, broken by the column's name"""
    x0, y0, x1, y1 = box
    y, size = (y0 + 11, 18) if G.small(page) else (y0 + 16, 21)
    f = font(size)
    w = sum(f.getlength(c) for c in title) / S + 3.0 * (len(title) - 1)
    cx, ln = (x0 + x1) / 2.0, int(1.4 * S)
    d.line([(x0 + 26) * S, y * S, (cx - w / 2 - 12) * S, y * S], fill=G.RULE, width=ln)
    d.line([(cx + w / 2 + 12) * S, y * S, (x1 - 26) * S, y * S], fill=G.RULE, width=ln)
    text(d, cx, y, title, size, G.GOLD, "mm", 3.0)


def scale(d, page, x, y, bipolar, steps=0):
    small = G.small(page)
    r = G.size(page)[3][0] * G.PPU
    n = steps if 2 <= steps <= 12 else 11
    for i in range(n):
        a = math.radians(-G.SWEEP / 2.0 + G.SWEEP * i / (n - 1))
        major = i in (0, n - 1) or (n % 2 == 1 and i == n // 2) or 2 <= steps <= 12
        centre = bipolar and n % 2 == 1 and i == n // 2
        far = (8 if major else 6.5) if small else (12 if major else 9.5)
        p = [(x + q * math.sin(a), y - q * math.cos(a)) for q in (r + (3.5 if small else 5), r + far)]
        d.line([(p[0][0] * S, p[0][1] * S), (p[1][0] * S, p[1][1] * S)], fill=G.GOLD if centre else G.INK if major else G.SOFT,
               width=int((2.8 if centre else 1.8 if major else 1.3) * S))


def enamel(tone, seed):
    rng = np.random.default_rng(seed)
    h, w = G.H * S, G.W * S
    im = np.asarray(Image.fromarray((rng.random((h // 40, w // 40)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) - 127
    out = np.array(tone, np.float32)[None, None] + im[..., None] * .035 + (rng.random((h, w, 1)).astype(np.float32) - .5) * 4
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def walnut():
    im = Image.open(os.path.join(OUT, "walnut.jpg")).convert("RGB")
    a = np.asarray(im.resize((G.W * S, G.H * S), Image.BICUBIC), np.float32)
    a = a / a.reshape(-1, 3).mean(0) * np.array(G.WOOD, np.float32)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def header(im, d):
    gc_mark.stamp(im, 20 * S, int((G.HEADER_Y - 100 / gc_mark.ASPECT / 2) * S), 100 * S, G.INK)
    x = 134
    x += text(d, x, G.HEADER_Y, "PAWNZ", 40, G.GOLD, "lm", 3.0, "black")
    text(d, G.NOW[0] - 14, G.HEADER_Y, "PLAYING", 22, G.INK, "rm", 1.2)


def cards(d):
    for box, title, hint in zip(G.CARDS, ("YOUR GADGET", "YOUR COVER", "YOUR ROOM"),
                                ("last one on SHELF 3, up to 0.2 s", "last one on the Cover knob, 1 s", "last one on the Room knob, 1.6 s")):
        x0, y0, x1, y1 = box
        d.rectangle([(x0 - 3) * S, (y0 - 3) * S, (x1 + 3) * S, (y1 + 3) * S], fill=G.PAPER)
        text(d, x0 + 30, y0 + 28, title, 27, G.PAPERINK, "lm", 2.0)
        d.line([(x0 + 18) * S, (y0 + 50) * S, (x0 + 302) * S, (y0 + 50) * S], fill=(176, 60, 46), width=int(1.6 * S))
        text(d, x0 + 18, y1 - 22, hint, 22, (92, 76, 60), "lm", 0.0, "medium")


def paint(page, ground, plate):
    im = ground.copy()
    for x0, y0, x1, y1 in G.plates(page)[:1 if page == "FILES" else None]:
        q = tuple(int(v * S) for v in (x0 - 4, y0 - 4, x1 + 4, y1 + 4))
        im.paste(plate.crop(q), q[:2])
    d = ImageDraw.Draw(im)
    header(im, d)
    for caption, box, cells in G.columns(page):
        frame(d, page, box, caption)
        for i, cell in cells:
            p = G.parts(page, cell)
            par = panel.params[i]
            scale(d, page, p["knob"][0], p["knob"][1], par[3] == -par[4] and par[6] == "float", len(par[7]) if par[6] == "choice" else 0)
            text(d, p["name"][0], p["name"][1], G.short(i, page, caption), 22 if G.small(page) else 24, G.INK, "lm", 0.8)
    if page == "FILES":
        cards(d)
    im.save(os.path.join(OUT, "print_%s.png" % page.lower().replace(" ", "")), compress_level=1)


def key_print(name, box):
    w, h = box[2] - box[0], box[3] - box[1]
    im = Image.new("RGB", (w * S, h * S), G.BLACK)
    d = ImageDraw.Draw(im)
    cx, ink = w / 2.0, G.INK

    def poly(*pts):
        d.polygon([(a * S, b * S) for a, b in pts], fill=ink)
    if name == "power":
        r, y = 9, h / 2.0
        d.arc([(20 - r) * S, (y - r) * S, (20 + r) * S, (y + r) * S], -50, 230, fill=ink, width=int(2.6 * S))
        d.line([20 * S, (y - r - 2) * S, 20 * S, (y - 1) * S], fill=ink, width=int(2.6 * S))
        text(d, 36, y, "ON", 24, ink, "lm", 0.8)
    elif name == "knext":
        text(d, 7, h / 2.0, "NEXT", 23, ink, "lm", 0.0)
        poly((60, h / 2 - 8), (71, h / 2), (60, h / 2 + 8))
    else:
        y = h * .36
        if name == "kup":
            poly((cx - 15, y + 9), (cx, y - 11), (cx + 15, y + 9))
        elif name == "kdown":
            poly((cx - 15, y - 9), (cx, y + 11), (cx + 15, y - 9))
        elif name == "kback":
            poly((cx + 9, y - 14), (cx - 12, y), (cx + 9, y + 14))
        elif name == "kclear":
            for q in (-1, 1):
                d.line([(cx - 10) * S, (y - 10 * q) * S, (cx + 10) * S, (y + 10 * q) * S], fill=(236, 96, 72), width=int(4 * S))
        else:
            poly((cx - 13, y - 13), (cx + 13, y - 13), (cx, y + 5))
            poly((cx - 13, y + 9), (cx + 13, y + 9), (cx + 13, y + 13), (cx - 13, y + 13))
        text(d, cx, h - 22, G.KEY_TEXT[name], 24, ink, "mm", 1.0)
    im.save(os.path.join(OUT, "key_%s.png" % name))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    ground, plate = walnut(), enamel(G.PLATE, 9)
    with ThreadPoolExecutor(4) as ex:
        list(ex.map(lambda p: paint(p, ground, plate), [p for p in G.PAGES if p not in G.SHELVES[1:]]))
    for name, box in G.keys("FILES").items():
        key_print(name, box)
    print("print: %d pages" % (len(G.PAGES) - 2))
