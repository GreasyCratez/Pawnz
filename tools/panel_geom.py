"""panel_geom.py - where everything sits on Pawnz's pages, in final screen pixels (1280 x 628).

The print painter (panel_paint.py), the Blender bakes (render_plates.py, render_shelf.py) and the skin (make_skin.py) all
read this one file, so the art, the hardware and the touch areas cannot drift apart. It needs only panel.py.

The shop: a walnut counter, bottle-green enamel plates with brass screws, brass-topped knobs, and above them the shelf with
sixteen gadgets, their names on paper tags along its edge.
"""
import math

import panel

W, H = 1280, 628
PPU = 100.0
TILT = 15.0
ST, CT = math.sin(math.radians(TILT)), math.cos(math.radians(TILT))
PANEL_Z = 0.42
PLATE_Z = 0.03
CHEEK = 0
SWEEP = 270.0
CAP = 0.78

HEADER_Y = 26
WOOD = (92, 58, 36)
PLATE = (30, 62, 50)              # bottle green enamel
INK = (240, 230, 204)             # cream print
SOFT = (196, 200, 178)
RULE = (150, 128, 78)             # brass lines
GOLD = (226, 184, 104)
BLACK = (22, 21, 20)
AMBER = (255, 198, 104)           # live text
DIMAMBER = (70, 48, 20)
RED = (226, 74, 52)
PAPER = (242, 232, 206)
PAPERINK = (44, 34, 28)

X0, COL_W, GAP = 16, 306, 8

# ---- the header, on every page: logo, name, what is playing, its level, the next gadget, power ------------------------------
NOW = (396, 7, 800, 45)
METER_AT, METER = (816, 13), (172, 26)
NEXT, POWER = (1084, 3, 1164, 51), (1172, 3, 1264, 51)

# ---- the shelf: two boards of eight ---------------------------------------------------------------------------------------------
SHELF = (12, 54, 1268, 328)       # 1256 x 274
SHELF_ROW, SHELF_EDGE, SHELF_PAD, SLOT_W = 137, 28, 12, 154
SHELVES = ["SHELF", "SHELF 2", "SHELF 3"]


def slot(k):
    """the place of gadget k (0-15) on its shelf"""
    x, y = SHELF[0] + SHELF_PAD + SLOT_W * (k % 8), SHELF[1] + SHELF_ROW * (k // 8)
    return (x + 1, y, x + SLOT_W - 1, y + SHELF_ROW)


# ---- the two sizes of a control ---------------------------------------------------------------------------------------------------
def small(page): return page in SHELVES


def size(page):
    """(row 0, pitch, cell height, knob radius and height)"""
    return (354, 67, 65, (0.24, 0.26)) if small(page) else (90, 131, 125, (0.36, 0.36))


def frame_box(page, c):
    x = X0 + (COL_W + GAP) * c
    return (x, 334 if small(page) else 58, x + COL_W, 624 if small(page) else 620)


def cell_rect(page, c, r):
    x0, _, x1, _ = frame_box(page, c)
    row0, pitch, h, _ = size(page)
    return (x0 + 5, row0 + pitch * r, x1 - 5, row0 + pitch * r + h)


def parts(page, cell):
    x0, y0, x1, y1 = cell
    if small(page):
        return dict(knob=(x0 + 38, y0 + 36), name=(x0 + 82, y0 + 12), window=(x0 + 80, y0 + 27, x1 - 10, y0 + 60))
    return dict(knob=(x0 + 56, y0 + 68), name=(x0 + 116, y0 + 36), window=(x0 + 112, y0 + 56, x1 - 11, y0 + 98))


# ---- FILES: a glass list, seven keys, three paper cards ------------------------------------------------------------------------------
LIST = (16, 58, 784, 620)
LIST_GLASS = (30, 72, 770, 606)
PATH_Y, LINE_Y, LINE_H, SAY_Y = 80, 118, 62, 560
CARDS = [(800, 58 + 146 * n, 1264, 58 + 146 * n + 138) for n in range(3)]
FKEY = {"kgad": (1116, 82, 1250, 170), "kcov": (1116, 228, 1250, 316), "kroom": (1116, 374, 1250, 462)}
for _n, _k in enumerate(("kup", "kdown", "kback", "kclear")):
    FKEY[_k] = (800 + 117 * _n, 508, 800 + 117 * _n + 113, 612)
KEY_TEXT = {"kup": "UP", "kdown": "DOWN", "kback": "BACK", "kclear": "CLEAR", "kgad": "LOAD", "kcov": "LOAD", "kroom": "LOAD", "knext": "NEXT", "power": "POWER"}


def keys(page):
    if page == "BENT":
        return {}
    out = {"knext": NEXT, "power": POWER}
    if page == "FILES":
        out.update(FKEY)
    return out


PAGES = [t[0] for t in panel.TABS if t[0] != "BENT"]
PREFIX = {}
NAMES = {"dist": "DISTANCE", "cvamt": "AMOUNT", "nlevel": "LEVEL", "angle": "ANGLE", "slotb": "GADGET B", "slotc": "GADGET C", "slotd": "GADGET D"}


def short(i, page="", caption=""):
    pid, name = panel.params[i][:2]
    return NAMES.get(pid, name.upper())


def columns(page):
    """[(caption, frame, [(parameter, cell)])]"""
    if page == "FILES":
        return []
    return [(caption, frame_box(page, c), [(i, cell_rect(page, c, r)) for r, i in enumerate(ids)])
            for c, (caption, ids) in enumerate(panel.pages["SHELF" if small(page) else page])]


def cells(page):
    return [q for _, _, col in columns(page) for q in col]


def plates(page):
    return [LIST] + CARDS if page == "FILES" else [box for _, box, _ in columns(page)]
