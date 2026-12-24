"""What moves on Pawnz's counter: the picked gadget under its lamp, the level meter, the surf lamps, the file marker."""
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import panel
import panel_geom as G

HERE = Path(__file__).resolve().parent


@lru_cache(None)
def font(size, kind="bold"):
    name = {"semi": "BarlowSemiCondensed-SemiBold.ttf", "black": "TitilliumWeb-Black.ttf", "bold": "TitilliumWeb-Bold.ttf"}[kind]
    return ImageFont.truetype(str(HERE / "fonts" / name), size)


def strip(frames):
    w, h = frames[0].size
    im = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        im.paste(f, (0, i * h))
    return im


INKED = Image.new("RGB", (1, 1))


def glow(im, radius, gain=1.0):
    b = im.filter(ImageFilter.GaussianBlur(radius))
    if gain != 1.0:
        b.putalpha(b.getchannel("A").point(lambda v: min(255, int(v * gain))))
    b.alpha_composite(im)
    return b


@lru_cache(None)
def shelf(n):
    """one shelf from Blender (render_shelf.py), its paper tags, and the shade under the rim"""
    x0, y0, x1, y1 = G.SHELF
    w, h = x1 - x0, y1 - y0
    a = np.asarray(Image.open(HERE / "chassis" / ("shelf_%d.jpg" % n)).convert("RGB").resize((w, h), Image.LANCZOS), np.float32)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    shade = 1 - .45 * np.exp(-y / 9) - .30 * np.exp(-x / 9) - .30 * np.exp(-(w - 1 - x) / 9)
    im = Image.fromarray(np.clip(a * shade[..., None], 0, 255).astype(np.uint8)).convert("RGBA")
    for k in range(16):
        tag(im, n * 16 + k, G.PAPER, G.PAPERINK)
    return im


def tag(im, g, paper, ink, off=(0, 0)):
    """the paper tag of gadget g on the edge of its board"""
    x0, y0, x1, y1 = G.slot(g % 16)
    q, s = G.SHELF, 4
    w, h = x1 - x0 - 8, G.SHELF_EDGE - 4
    t = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(t)
    d.rounded_rectangle([0, 0, w * s - 1, h * s - 1], 3 * s, fill=tuple(paper) + (255,))
    d.rectangle([0, (h - 2) * s, w * s, h * s], fill=tuple(int(v * .82) for v in paper) + (255,))
    f = font(22 * s, "semi")
    name = panel.GADGETS[g]
    lw = int(f.getlength(name)) + 4 * s
    word = Image.new("L", (lw, h * s), 0)
    ImageDraw.Draw(word).text((2 * s, h * s // 2 - s), name, font=f, fill=255, anchor="lm")
    most = (w - 8) * s
    if lw > most:                                                       # a long name is set a little narrower
        word = word.resize((most, h * s), Image.LANCZOS)
    t.paste(Image.new("RGB", word.size, tuple(ink)), ((w * s - word.width) // 2, 0), word)
    im.alpha_composite(t.resize((w, h), Image.LANCZOS), (x0 - q[0] + 4 - off[0], y1 - q[1] - G.SHELF_EDGE + 2 - off[1]))


def picked(g):
    """gadget g with the shop lamp on it: its piece of the shelf, brighter, in a brass frame"""
    x0, y0, x1, y1 = G.slot(g % 16)
    ox, oy = x0 - G.SHELF[0], y0 - G.SHELF[1]
    w, h = x1 - x0, y1 - y0
    a = np.asarray(shelf(g // 16).crop((ox, oy, ox + w, oy + h)).convert("RGB"), np.float32)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    pool = np.exp(-(((x - w / 2) / (w * .46)) ** 2 + ((y - h * .46) / (h * .50)) ** 2) * 1.1)
    dark = 1 - a.max(2, keepdims=True) / 255                             # what shines already stays as it is
    a = a * (1 + .55 * pool[..., None] * dark) + pool[..., None] * dark * np.array((92, 62, 24), np.float32)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")
    tag(im, g, G.AMBER, (30, 20, 10), (ox, oy))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([1, 1, w - 2, h - 2], 5, outline=(255, 206, 120, 255), width=3)
    return im


def meter():
    """twelve lamps behind amber glass, the last two red"""
    w, h = G.METER
    s, out = 3, []
    for f in range(panel.METER):
        im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        step = w / (panel.METER - 1)
        for n in range(panel.METER - 1):
            c = (255, 92, 62) if n > 9 else G.AMBER
            dark = (74, 28, 20) if n > 9 else G.DIMAMBER
            d.rounded_rectangle([(n * step + 1.5) * s, 3 * s, ((n + 1) * step - 2.5) * s, (h - 3) * s], 2 * s, fill=(c if n < f else dark) + (255,))
        out.append(im.resize((w, h), Image.LANCZOS))
    return strip(out)


def surf_lamps():
    """A B C D: which gadget is sounding (0 = not surfing)"""
    w, h, s, out = 148, 26, 4, []
    for f in range(5):
        im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
        for n in range(4):
            on = n == f - 1
            lay = Image.new("RGBA", im.size, G.AMBER + (0,))
            box = [(4 + 36 * n) * s, 2 * s, (32 + 36 * n) * s, 24 * s]
            ImageDraw.Draw(lay).rounded_rectangle(box, 5 * s, fill=(G.AMBER if on else (18, 30, 25)) + (255,), outline=(120, 100, 58, 255), width=s)
            ImageDraw.Draw(lay).text(((18 + 36 * n) * s, 12.5 * s), "ABCD"[n], font=font(20 * s, "bold"), fill=(30, 20, 10) if on else G.SOFT, anchor="mm")
            im.alpha_composite(glow(lay, 2 * s) if on else lay)
        out.append(im.resize((w, h), Image.LANCZOS))
    return strip(out)


def marker():
    """a brass arrow beside the picked line of the file list"""
    w, h, out = 18, G.LINE_H * panel.LINES, []
    for f in range(panel.LINES + 1):
        im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        if f:
            y = G.LINE_H * (f - .5)
            big = Image.new("RGBA", (w * 4, 28 * 4), (0, 0, 0, 0))
            ImageDraw.Draw(big).polygon([(8, 12), (64, 56), (8, 100)], fill=G.AMBER + (255,))
            im.alpha_composite(big.resize((w, 28), Image.LANCZOS), (0, int(y - 14)))
        out.append(im)
    return strip(out)


def key_down(w, h):
    s = 3
    im = Image.new("RGBA", (w * s, h * s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([2 * s, 2 * s, (w - 2) * s, (h - 2) * s], 5 * s, fill=(255, 198, 104, 34), outline=G.AMBER + (235,), width=2 * s)
    return im.resize((w, h), Image.LANCZOS)


def power_on(w, h):
    s = 3
    im = Image.new("RGBA", (w * s, h * s), G.AMBER + (0,))
    d = ImageDraw.Draw(im)
    x, y, r = 20, h / 2 - 2, 9
    d.arc([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], -50, 230, fill=G.AMBER + (255,), width=int(2.8 * s))
    d.line([x * s, (y - r - 2) * s, x * s, (y - 1) * s], fill=G.AMBER + (255,), width=int(2.8 * s))
    return glow(im, 2.6 * s, 1.4).resize((w, h), Image.LANCZOS)
