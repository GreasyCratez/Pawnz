"""Pawnz's skin: live controls over the Blender plates and shelves.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview
"""
import argparse
import json
import os
import sys
from pathlib import Path
from PIL import Image, ImageDraw

here = Path(__file__).resolve().parent
sdk = Path(os.getenv("MPC_SDK", here.parents[2]))
sys.path.insert(0, str(sdk / "tools"))
from gen_ui import (  # noqa: E402
    Obj, obj, entry, component_definition as comp, action,
    knob_filmstrip_data, overlay_component, knob_overlay_data, dump_json,
)
import art, gc_mark, panel  # noqa: E402  # gc_mark prints the Greasy.wtf logo via panel_paint.py
import panel_geom as G  # noqa: E402
import bent_board, bent_spec  # noqa: E402  # the BENT page, shared look across the GreasyCratez family
from knob_indent_line import indent_line_strip  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("params", type=Path)
ap.add_argument("out", type=Path)
ap.add_argument("--preview", type=Path, required=True)
args = ap.parse_args()
for path in (args.out, args.preview):
    path.mkdir(parents=True, exist_ok=True)

P = json.loads(args.params.read_text(encoding="utf-8"))["params"]
assert len(P) == len(panel.params) and all(p["name"] == q[1] for p, q in zip(P, panel.params)), \
    "panel.py and build/params.json disagree"

ID = panel.ID
CHASSIS = here / "chassis"
PTR = {k: json.loads((CHASSIS / ("pointer_%s.json" % k)).read_text(encoding="utf-8")) for k in ("small", "big")}

WARM = G.AMBER                     # live text
FOCUS = (255, 214, 140)
KNOB_BOX = {"small": 54, "big": 80}
POINTER_FRAMES = 101

# what the previews show in the places the plugin fills in while it plays
TEXT = {"d_now": P[ID["gadget"]]["display"], "d_path": "Pawnz IRs / Phones", "d_say": "Pick a WAV, then load it",
        "d_gad": "Grandpa's Shortwave", "d_cov": "Nothing loaded yet", "d_room": "Stairwell At Work"}
TEXT.update({"d_l%d" % (n + 1): t for n, t in enumerate(("Radios", "Toys", "Grandpa's Shortwave", "Hallway Phone", "Kitchen Radio", "Old Camcorder", "School Bell PA"))})
SHOW = {ID["d_meter"]: 8 / 12.0, ID["d_slot"]: 1 / 4.0, ID["d_pick"]: 3 / 7.0}


def handle(i): return "Parameter %d" % i
def rect(*v): return " ".join(str(int(round(x))) for x in v)
def argb(c): return "ff%02x%02x%02x" % tuple(c[:3])
def norm(i): return SHOW.get(i, P[i]["default"])


assets = {}
defs = {"knob overlay": overlay_component("KnobOverlay", knob_overlay_data(False), "ff101418")}
tabs, links, touch = [], [], []
ACTS = [
    action("Mouse Down", "Q-Link", "Data", ""),
    action("Double Click", "Show Overlay", "Data", "knob overlay"),
    action("Enter Pressed", "Show Overlay", "Data", "knob overlay"),
]


def asset(name, make):
    if name not in assets:
        assets[name] = make()
    return name


def frame_of(name, frames, v):
    im = assets[name]
    h = im.height // frames
    f = min(frames - 1, max(0, int(round(v * (frames - 1)))))
    return im.crop((0, f * h, im.width, (f + 1) * h))


def shown(i):
    return TEXT.get(panel.params[i][0], P[i]["display"])


def value_label(col, size, just="left"):
    return obj(
        ("version", 1),
        ("textStyle", obj(
            ("version", 1),
            ("font", obj(("version", 1), ("name", "Titillium Web"), ("style", "SemiBold"), ("height", float(size)))),
            ("colour", argb(col)),
            ("justification", just + " verticallyCentred"),
            ("case", "Original"),
        )),
        ("type", "Value"),
        ("handleName", "Data"),
    )


def focus(w, h, col):
    return entry(
        "focus", "Focus",
        obj(("version", 1), ("backgroundColour", "10ffffff"), ("outlineColour", argb(col)),
            ("backgroundInset", 1.0), ("outlineThickness", 2.0)),
        rect(0, 0, w, h), "No", "Show", "WhenFocussed",
    )


def film(file, frames, animated=False):
    pairs = [("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
             ("image", file), ("numFrames", frames), ("handleName", "Data")]
    if animated:
        pairs.append(("animated", True))
    return Obj(pairs)


def picture(name, file, frames, i, x, y):
    im = assets[file]
    w, h = im.width, im.height // frames
    kids.append(entry(name, "Image", film(file, frames), rect(x, y, w, h), "No", "Show", "Always",
                      remap=[("Data", handle(i))]))
    fg.alpha_composite(frame_of(file, frames, norm(i)), (int(x), int(y)))


def still(name, file, x, y):
    im = assets[file]
    kids.append(entry(name, "Image", obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", file)),
                      rect(x, y, im.width, im.height), "No", "Show", "Always"))
    fg.alpha_composite(im, (int(x), int(y)))


def pointer_strip(kind):
    z, p = KNOB_BOX[kind], PTR[kind]
    c = z / 2.0
    return indent_line_strip(
        z, POINTER_FRAMES, (c, c + p["dy"]), (p["rx"], 0), (0, -p["ry"]),
        sweep=G.SWEEP, rho=(0.02, 1.02), width=0.24, depth=1.0, paint=(250, 244, 226),
    )


def live_text(x, y, w, h, s, size, col, just="left"):
    at = {"left": (x, "lm"), "horizontallyCentred": (x + w / 2.0, "mm"), "right": (x + w, "rm")}[just]
    ImageDraw.Draw(fg).text((at[0], y + h / 2.0), s, font=art.font(int(round(size * 0.72)), "bold"), fill=col, anchor=at[1])


def label(i, x, y, w, h, size, col=WARM, just="left"):
    kids.append(entry(P[i]["name"], "Label", value_label(col, size, just), rect(x, y, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
    live_text(x, y, w, h, shown(i), size, col, just)


def cell(name, i, q, col):
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    kind = "small" if G.small(name) else "big"
    p = G.parts(name, q)
    kx, ky = p["knob"]
    wx0, wy0, wx1, wy1 = p["window"]
    file, frames, z = asset("pointer_%s.png" % kind, lambda: pointer_strip(kind)), POINTER_FRAMES, KNOB_BOX[kind]
    text_w = wx1 - wx0 - 12
    size = 26 if kind == "small" else 27
    key = "cell " + kind
    if key not in defs:
        defs[key] = comp(
            ACTS,
            [
                focus(w, h, FOCUS),
                entry("knob", "Knob", knob_filmstrip_data(file, frames),
                      rect(kx - x0 - z / 2, ky - y0 - z / 2, z, z), "No", "Show", "Always"),
                entry("value", "Label", value_label(col, size), rect(wx0 - x0 + 8, wy0 - y0, text_w, wy1 - wy0), "No", "Show", "Always"),
            ],
            "00000000",
        )
    kids.append(entry(P[i]["name"], key, obj(("version", 1), ("handleName", "Data")),
                      rect(x0, y0, w, h), "Yes", "Hide", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))
    live_text(wx0 + 8, wy0, text_w, wy1 - wy0, shown(i), size, col)
    fg.alpha_composite(frame_of(file, frames, norm(i)), (int(kx - z / 2), int(ky - z / 2)))


def begin(name):
    global bg, fg, kids
    bg = Image.open(CHASSIS / ("plate_%s.png" % ("shelf" if G.small(name) else name.lower()))).convert("RGBA")
    assert bg.size == (G.W, G.H)
    fg = Image.new("RGBA", bg.size)
    kids = []


def qmap(groups):
    q = {13 + c - 4 * r: v for c, col in enumerate(groups) for r, v in enumerate(col)}
    return Obj(("Q-Link %d" % n, q.get(n, -1)) for n in range(1, 17))


def finish(name, groups, boxes):
    num = len(tabs)
    _, key, sub = panel.TABS[num]
    assert panel.TABS[num][0] == name
    file = "page_%d.png" % num
    assets[file] = bg.convert("RGB")
    tabs.append(obj(
        ("version", 1),
        ("tabName", name),
        ("fnKeyIndex", key),
        ("fnKeySubIndex", sub),
        ("componentDefinition", comp([], kids, "ff3a2618", bg_image=file)),
        ("qlinkBoundsData", boxes),
    ))
    links.append(obj(("Tab", key + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    im = bg.copy()
    im.alpha_composite(fg)
    im.convert("RGB").save(args.preview / ("%d-%s.png" % (num + 1, name)))
    d = ImageDraw.Draw(im)
    for b in boxes:
        x, y, w, h = map(int, b.split())
        d.rounded_rectangle((x, y, x + w, y + h), 6, outline=(220, 60, 30), width=2)
    im.convert("RGB").save(args.preview / ("%d-%s (Q-Link frames).png" % (num + 1, name)))


def button(what, i, q, on, off, id_=1, group=1):
    """a picture that is there when the button is lit; the whole rectangle takes the touch"""
    x0, y0, x1, y1 = q
    w, h = x1 - x0, y1 - y0
    data = obj(("version", 2), ("onImage", on), ("offImage", off), ("buttonId", id_), ("numButtonsInGroup", group),
               ("handleName", "Data"), ("gestureBehaviour", "Instant"))
    kids.append(entry(what, "Button", data, rect(x0, y0, w, h), "No", "Show", "Always", remap=[("Data", handle(i))]))
    touch.append((len(tabs), P[i]["name"], x0, y0, w, h))


def clear(w, h):
    return asset("clear_%dx%d.png" % (w, h), lambda: Image.new("RGBA", (w, h), (0, 0, 0, 0)))


def key(pid, q):
    """a whole key cap is the touch area; the cap itself is in the plate"""
    w, h = q[2] - q[0], q[3] - q[1]
    on = asset("power_on.png", lambda: art.power_on(w, h)) if pid == "power" else asset("key_%dx%d.png" % (w, h), lambda: art.key_down(w, h))
    # the file keys work on every flip, so they never stay lit
    button(P[ID[pid]]["name"], ID[pid], q, on if pid in ("power", "knext") else clear(w, h), clear(w, h))
    if norm(ID[pid]) >= .5:
        fg.alpha_composite(assets[on], q[:2])


def head():
    x0, y0, x1, y1 = G.NOW
    label(ID["d_now"], x0 + 10, y0, x1 - x0 - 16, y1 - y0, 32)
    picture("meter", asset("meter.png", art.meter), panel.METER, ID["d_meter"], *G.METER_AT)


def shelf(n):
    """sixteen gadgets; the picked one stands under the lamp"""
    bg.alpha_composite(art.shelf(n), G.SHELF[:2])
    now = int(round(norm(ID["gadget"]) * (len(panel.GADGETS) - 1)))
    for k in range(16):
        g, q = n * 16 + k, G.slot(k)
        w, h = q[2] - q[0], q[3] - q[1]
        on = asset("gadget_%02d.png" % g, lambda: art.picked(g))
        button(panel.GADGETS[g], ID["gadget"], q, on, clear(w, h), g, len(panel.GADGETS))
        if g == now:
            fg.alpha_composite(assets[on], q[:2])


def files():
    x0, y0, x1, y1 = G.LIST_GLASS
    d = ImageDraw.Draw(bg)
    label(ID["d_path"], x0 + 14, G.PATH_Y, x1 - x0 - 28, 34, 27, G.SOFT)
    for n in range(panel.LINES + 1):
        y = G.LINE_Y + G.LINE_H * n
        d.line([x0 + 8, y, x1 - 9, y], fill=(66, 48, 28))
    for n in range(panel.LINES):
        y = G.LINE_Y + G.LINE_H * n
        label(ID["d_l1"] + n, x0 + 36, y, x1 - x0 - 48, G.LINE_H, 32)
        button("Line %d" % (n + 1), ID["kl1"] + n, (x0 + 34, y, x1 - 4, y + G.LINE_H), clear(x1 - x0 - 38, G.LINE_H), clear(x1 - x0 - 38, G.LINE_H))
    picture("marker", asset("marker.png", art.marker), panel.LINES + 1, ID["d_pick"], x0 + 12, G.LINE_Y)
    label(ID["d_say"], x0 + 14, G.SAY_Y, x1 - x0 - 28, 38, 27, G.GOLD)
    for pid, (cx0, cy0, _, _) in zip(("d_gad", "d_cov", "d_room"), G.CARDS):
        label(ID[pid], cx0 + 18, cy0 + 54, 290, 42, 28, G.PAPERINK)


def surf():
    q = G.cells("SURF")[0][1]
    picture("surf lamps", asset("surf.png", art.surf_lamps), 5, ID["d_slot"], q[0] + 112, q[1] + 101)


def grow_seg_key(e):
    """The board's three-way keys are 40 px tall: give the finger 48."""
    if dict(dict(e)["componentData"])["name"].startswith("Field "):
        b = dict(e)["bounds"]
        for i, (k, v) in enumerate(b):
            if k == "bounds":
                x, y, w, h = map(int, v.split())
                b[i] = ("bounds", "%d %d %d %d" % (x, y - 4, w, h + 8))


def bent_page():
    """the circuit-bent board"""
    num = len(tabs)
    _, fkey, sub = panel.TABS[num]
    by_name = {p["name"]: p["index"] for p in P}
    board = bent_board.render_page(bent_spec.SPEC)
    file = "page_%d.png" % num
    assets[file] = board.convert("RGB")
    own = bent_board.make_assets(bent_spec.SPEC)
    for n, im in own.items():
        assets[n if n.endswith(".png") else n + ".png"] = im
    bdefs, children, rects = bent_board.tui_page(bent_spec.SPEC, lambda n: handle(by_name[n]))
    defs.update(bdefs)
    for e in children:
        grow_seg_key(e)
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", fkey), ("fnKeySubIndex", sub),
                    ("componentDefinition", comp([], children, "ff0a1050", bg_image=file)), ("qlinkBoundsData", rects)))
    groups = [[by_name[n] for n in col] for col in bent_spec.qlink_columns(bent_spec.SPEC)]
    links.append(obj(("Tab", fkey + 1), ("SubTab", sub + 1), ("Bank Direction", "Column"), ("Q-Links", qmap(groups))))
    for col in groups:
        for i in col:
            placed_bent.add(P[i]["name"])
    bent_board.page_with_widgets(board, bent_spec.SPEC, own, bent_spec.DEMO).convert("RGB").save(args.preview / ("%d-BENT.png" % (num + 1)))


def build_page(name):
    begin(name)
    if G.small(name):
        shelf(G.SHELVES.index(name))
    {"FILES": files, "SURF": surf}.get(name, lambda: None)()
    head()
    for pid, q in G.keys(name).items():
        key(pid, q)
    groups, boxes = [], []
    row0, pitch, h, _ = G.size(name)
    for caption, (fx0, fy0, fx1, fy1), col in G.columns(name):
        for i, q in col:
            cell(name, i, q, WARM)
        groups.append([i for i, _ in col])
        boxes.append(rect(fx0 + 3, row0 - 1, fx1 - fx0 - 6, pitch * (len(col) - 1) + h + 2))
    if name == "FILES":                                                    # the knobs stay useful while you listen to a file
        groups = [[ID[k] for k in col] for col in [["bank_gadget", "bank_cover", "bank_room", "mix"]] + PROGRAM_MODE[1:]]   # the Bank knobs load without a touch
    finish(name, groups, boxes)


# the 16 knobs in the MPC's Program mode: the same as on SHELF
PROGRAM_MODE = [["gadget", "volume", "real", "mix"], ["signal", "damage", "noise", "nlevel"], ["cover", "cvamt", "mic", "dist"], ["room", "rmamt", "lows", "output"]]
placed_bent = set()
for name in G.PAGES:
    build_page(name)
bent_page()

# Overlap & completeness checks
for a in range(len(touch)):
    for b in range(a + 1, len(touch)):
        ta, na, ax, ay, aw, ah = touch[a]
        tb, nb, bx, by, bw, bh = touch[b]
        if ta == tb and ax < bx + bw and bx < ax + aw and ay < by + bh and by < ay + ah:
            sys.exit("touch areas overlap on page %d: %s / %s" % (ta + 1, na, nb))

placed = {n for _, n, *_ in touch} | placed_bent
missing = [p[1] for p in panel.params[:panel.LIVE0] if p[1] not in placed]
assert not missing, "not on any page: %s" % missing
assert len(tabs) == len(panel.TABS)

total = 0
for name, im in assets.items():
    im.save(args.out / name, optimize=True)
    if not name.startswith("page_"):
        total += im.width * im.height * 4
print("skin: %d images, strips unpack to %.1f MB (pages %.1f MB)" %
      (len(assets), total / 1e6, len(tabs) * 1280 * 628 * 4 / 1e6))

strings = [obj(("key", handle(p["index"])), ("value", p["choices"]))
           for p in P if p["choices"] and panel.params[p["index"]][6] == "choice"]
info = obj(("version", 1), ("type", "CompleteDescription"))
tui = obj(
    ("version", 1),
    ("componentDefinitions", obj(
        ("version", 2),
        ("importFiles", []),
        ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]),
    )),
    ("replacementStrings", strings),
    ("info", info),
    ("tabs", tabs),
)
q = obj(
    ("version", 4),
    ("info", info),
    ("Screen Mode Q-Links", obj(("version", 4), ("map", links))),
    ("Program Mode Q-Links", qmap([[ID[k] for k in col] for col in PROGRAM_MODE])),
)
for fn, data in (("TUI", obj(("pageData", tui))), ("Q-Links", q)):
    (args.out / (fn + ".json")).write_text(dump_json(data) + "\n", encoding="utf-8")
