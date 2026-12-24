"""bent_spec.py - Pawnz's BENT page: the main board of an old door intercom after a circuit bender got to it (drawn by
tools/bent_board.py, the family's shared board; this file only says what is on Pawnz's board).

The board as we imagine it: the talk / listen switch (U1), the little amplifier (U2) with its supply (C1), the bucket
memory that repeats the last thing said (U3), the line transformer (T1) and the ringer (U4). The bends:
  MOTORBOAT  the supply capacitor lifted off                 -> the amplifier starves in time with itself
  WATER      something was spilled here                      -> it bubbles
  STUCK      the write line of the memory pulled down        -> the last moment repeats
  CROSSED    the line pair next door, clipped on             -> somebody else's call
  HOWL       microphone held to the speaker                  -> feedback
  RINGER     the ringer wired to the loudness                -> it rings along
  RING TONE  three jumpers: BELL / CHIRP / BUZZ
  BEND       the toggle that switches all of it in (down = the stock intercom)
Mustard solder mask, a magpie on the three-ball sign in the copper, REV GC-122.

Q-Links in COLUMNS (the house direction): left Motorboat, Water, Stuck, Crossed; right Howl, Ringer, Ring Tone, BEND.
The layout, the mask and the mascot are registered here at import, so bent_board.py stays identical to the master.
"""
import math

import bent_board as bb

bb.MASKS.setdefault("pawn mustard", dict(sub=(54, 34, 4), pour=(116, 78, 10), hi=(140, 96, 16), hi2=(176, 126, 34),
                                         hatch=(158, 112, 26), panel=(34, 22, 6), line=(255, 246, 220), dim=(246, 230, 190),
                                         edge=(30, 18, 2), bevel=(196, 146, 50)))

_mascot_mask = bb.mascot_mask


def _magpie_mask(kind, x, y, s=1.0):
    """The sign over the door, three balls on a bracket, and a magpie on it with a ring in its beak."""
    if kind != "magpie sign":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    def ell(cx, cy, rx, ry, fill=255):
        ax, ay = T(cx, cy)
        bb._ell(d, ax, ay, rx * s, ry * s, fill)

    def poly(points, fill=255):
        d.polygon(bb.pts([T(*q) for q in points]), fill=fill)

    # the bracket: a bar with a scroll, and three rods
    poly([(6, 116), (250, 116), (250, 127), (6, 127)])
    poly([(6, 92), (18, 92), (18, 152), (6, 152)])
    ell(252, 121.5, 11, 11)
    for cx, cy in ((62, 172), (190, 172), (126, 224)):
        poly([(cx - 4, 124), (cx + 4, 124), (cx + 4, cy - 30), (cx - 4, cy - 30)])
        ell(cx, cy, 35, 35)
        ell(cx - 12, cy - 13, 8, 6, 0)                                   # the shine
    # the magpie: long tail, white shoulder and belly, a ring in its beak
    poly([(92, 84), (22, 40), (2, 14), (16, 12), (44, 30), (108, 62)])
    ell(124, 76, 44, 28)
    poly([(104, 52), (150, 46), (182, 36), (166, 76), (120, 98)])
    ell(170, 42, 23, 20)
    poly([(186, 34), (220, 44), (187, 52)])
    ell(140, 88, 24, 13, 0)
    poly([(78, 66), (124, 56), (106, 76)], 0)
    ell(175, 38, 5, 5, 0)
    dots.append((*T(176.5, 36.5), 1.7 * s))
    for q in (112, 136):
        poly([(q, 98), (q + 5, 98), (q + 8, 118), (q + 2, 118)])
    ell(222, 60, 14, 14)
    ell(222, 60, 9, 9, 0)
    poly([(214, 44), (222, 36), (230, 44), (222, 51)])
    for a in (-.9, -.3, .3):                                             # it glitters
        ux, uy = math.cos(a), math.sin(a)
        extras.append(([T(222 + 22 * ux, 52 + 22 * uy), T(222 + 34 * ux, 52 + 34 * uy)], 2.4))
    return m, extras, dots


bb.mascot_mask = _magpie_mask

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    """The two Q-Link banks as columns, top to bottom (parameter names)."""
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


C1 = (424, 104)          # the supply capacitor (MOTORBOAT)
U2 = (590, 104)          # the loudspeaker amplifier (HOWL)
VR = (862, 96)           # talk level
U1 = (446, 300)          # talk / listen switch (WATER)
U3 = (508, 468)          # the memory (STUCK)
T1 = (846, 212)          # line relay (CROSSED)
JMP = (846, 350)         # RING TONE jumpers
U4 = (800, 440)          # the ringer (RINGER)


def parts(d, lyr):
    _ = lyr
    bb.electrolytic(d, C1[0], C1[1], 24, "C1 470u")
    bb.dip(d, U2[0], U2[1], 16, 160, 58, ["AMP", "1/2 WATT"], print_size=13)
    bb.silk_text(d, (U2[0] - 80, U2[1] - 50), "U2", 14)
    bb.dip(d, T1[0], T1[1], 8, 74, 46, ["LINE"], print_size=12)
    bb.silk_text(d, (T1[0] - 38, T1[1] + 50), "K1  LINE", 12)
    bb.trimpot(d, VR[0], VR[1], 26, 150)
    bb.silk_text(d, (VR[0] - 20, VR[1] + 20), "VR1  TALK", 12)
    bb.dip(d, U1[0], U1[1], 14, 124, 52, ["TALK", "LISTEN"], print_size=12)
    bb.silk_text(d, (U1[0] - 62, U1[1] - 48), "U1", 14)
    for k in range(3):
        bb.silk_rect(d, (JMP[0] - 34 + k * 34 - 12, JMP[1] - 10, JMP[0] - 34 + k * 34 + 12, JMP[1] + 10), r=3)
    bb.silk_text(d, (JMP[0] - 50, JMP[1] + 16), "JP1  TONE", 12)
    bb.dip(d, U3[0], U3[1], 20, 180, 56, ["LAST WORDS", "4K x 4"], print_size=13)
    bb.silk_text(d, (U3[0] - 90, U3[1] - 50), "U3", 14)
    bb.dip(d, U4[0], U4[1], 16, 140, 54, ["RINGER"], print_size=13)
    bb.silk_text(d, (U4[0] - 70, U4[1] + 54), "U4  DING DONG", 12)
    bb.electrolytic(d, 774, 66, 15, "C9 220u")
    bb.film_box(d, 716, 58, 34, 18, "47n")
    bb.silk_text(d, (708, 76), "C4", 12)
    bb.resistor(d, 370, 440, 556)
    bb.silk_text(d, (398, 528), "R7", 13)


def _left(name, k, to):
    return dict(kind="knob", param=name, name=name, pad_dx=LPAD, to=to, path=bb.route_hv(lpad(k), to))


def _right(name, k, to):
    return dict(kind="knob", param=name, name=name, pad_dx=RPAD, to=to, path=bb.route_hv(rpad(k), to))


SPEC = dict(
    mask="pawn mustard",
    title="PAWNZ",
    rev="REV GC-122",
    mascot=("magpie sign", 572, 182, 0.80),
    seed=122,
    top=[_left("Motorboat", 0, (C1[0] - 16, C1[1] + 20)), _left("Water", 1, (U1[0] - 50, U1[1] - 26)),
         _left("Stuck", 2, (U3[0] - 76, U3[1] - 28)), _left("Crossed", 3, (430, 556))],
    bottom=[_right("Howl", 0, (VR[0] + 14, VR[1] - 10)), _right("Ringer", 1, (T1[0] + 34, T1[1] - 24)),
            dict(kind="seg", param="Ring Tone", name="Ring Tone", options=["Bell", "Chirp", "Buzz"]),
            dict(kind="toggle", param="Bend", name="BEND")],
    traces=[
        [(C1[0] + 26, C1[1]), (U2[0] - 82, U2[1])],
        [(U2[0] + 82, U2[1]), (T1[0] - 38, T1[1] - 10)],
        [(U2[0] - 60, U2[1] + 30), (U1[0] + 30, U1[1] - 28)],
        [(U1[0], U1[1] + 28), (U3[0] - 40, U3[1] - 28)],
        [(U3[0] + 92, U3[1]), (U4[0] - 72, U4[1])],
        [(U4[0] + 20, U4[1] - 28), (JMP[0], JMP[1] + 12)],
    ],
    parts=parts,
    tape=[(364, 420, 70, 20, -8, 113)],
    wires=[
        ((T1[0] - 24, T1[1] + 26), (806, 280), (800, 350), (U4[0] - 10, U4[1] - 28), (70, 150, 250)),            # RINGER
        ((U3[0] + 40, U3[1] - 28), (590, 420), (640, 424), (U3[0] + 76, U3[1] - 28), (60, 220, 120)),          # STUCK
        ((U4[0] - 60, U4[1] + 28), (720, 530), (660, 530), (U4[0] + 40, U4[1] + 28), (226, 60, 60)),           # CROSSED
    ],
    leads=[((U1[0] - 30, U1[1] + 28), (U1[0] + 40, U1[1] - 28), 20, 160, (40, 90, 220), 50)],                    # WATER
    glue=[(C1[0], C1[1] + 4, 34, 24)],
    kapton=[(U4[0] + 30, U4[1] + 4, 60, 14, -6, 21)],
    sticker=(884, 292),
    notes=[
        (352, 182, "lift C1 = MOTORBOAT", 18, -3),
        (362, 366, "coffee went here = WATER", 17, 2),
        (560, 398, "hold WRITE = STUCK", 17, -2),
        (640, 540, "next door's line = CROSSED", 18, 2),
        (690, 158, "no refunds", 22, -5),
        (858, 508, "ding dong", 20, -5),
    ],
    arrows=[[(900, 560), (920, 552), (944, 540)]],
    skulls=[(1150, 120, 10)],
    stars=[(356, 256)],
    tag=(862, 400),
    legend=(540, 578),
)

PRODUCT = "Pawnz"
TABS = ["SHELF", "GUTS", "PLACE", "SURF", "FILES", "BENT"]
ACTIVE = 5
DEMO = {"Motorboat": (0.5, "50 %"), "Water": (0.3, "30 %"), "Stuck": (0.6, "60 %"), "Crossed": (0.25, "25 %"),
        "Howl": (0.35, "35 %"), "Ringer": (0.2, "20 %"), "Ring Tone": (0, ""), "Bend": (1, "")}
