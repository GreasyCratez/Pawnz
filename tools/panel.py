"""One ordered contract for Pawnz: the parameter list (order and ids are permanent once released), which page and Q-Link
column each parameter is on, and src/pz_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/pz_params.h and refreshes plugin.json
"""
import json
import pathlib

import gadgets as S

VERSION = "0.1.1"
UID = "Pwnz"
DESCRIPTION = (
    "A pawn shop shelf with forty-eight gadgets to play your sound through: phones, radios, toys, tape recorders, a gramophone, "
    "laptops, TVs, car speakers and station horns. Real recorded and modelled impulse responses, plus what no impulse holds: "
    "small speakers breaking up, phone lines, radio and bad codecs. Put it under a pillow or in a dryer, point an old microphone "
    "at it, stand it in a stairwell, surf between four gadgets in time, or load your own impulse responses."
)
root = pathlib.Path(__file__).resolve().parents[1]

METER = 13           # pictures of a level meter
LINES = 7            # lines of the file browser

# permanent orders: append only (gadgets, covers, microphones and rooms: tools/gadgets.py)
GADGETS = [g["name"] for g in S.GADGETS]
COVERS = [c[0] for c in S.COVERS]
MICS = [c[0] for c in S.MICS]
ROOMS = [c[0] for c in S.ROOMS]
WHEN = ["With Music", "Always"]
EVERY = ["1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars"]
ORDER = ["A B", "A B C", "A B C D", "There And Back", "Any", "A, Then Any"]
SPEAKERS = ["One", "Two"]
RINGER = ["Bell", "Chirp", "Buzz"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, dec)
refs = []       # (list, position, id) to fill in when every parameter exists


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def ref(*ids):
    """The same parameter shown on another page."""
    for id in ids:
        refs.append((slots, len(slots), id))
        slots.append(None)


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts, 0)


# ---- parameter 0: the MPC nudges it on every load ---------------------------------------------------------------------
page("HOME")
col("HOME")
add("output", "Output", 0.0, -30.0, 12.0, "dB", dec=1)

# ---- SHELF: three shelves over the same sixteen knobs -------------------------------------------------------------------
page("SHELF")
col("GADGET")
choice("gadget", "Gadget", GADGETS, 0)
add("volume", "Volume", 0.0, -12.0, 36.0, "dB", dec=1)
add("real", "Wear", 100, 0, 200)
add("mix", "Mix", 100)
col("LINE")
choice("signal", "Signal", S.SIGNALS, 0)
add("damage", "Damage", 40)
choice("noise", "Noise", S.NOISES, 0)
add("nlevel", "Noise Level", 40)
col("PLACE")
choice("cover", "Cover", COVERS)
add("cvamt", "Cover Amount", 100)
choice("mic", "Mic", MICS)
add("dist", "Mic Distance", 0)
col("ROOM")
choice("room", "Room", ROOMS)
add("rmamt", "Room Amount", 40)
add("lows", "Keep Lows", 0)
ref("output")

# ---- GUTS -----------------------------------------------------------------------------------------------------------------
page("GUTS")
col("LINE")
ref("signal", "damage")
add("drops", "Dropouts", 0)
add("tuning", "Tuning", 0, -100, 100)
col("BAND")
add("lowcut", "Low Cut", 0)
add("highcut", "High Cut", 100)
add("rate", "Rate", 100)
add("bits", "Bits", 16.0, 2.0, 16.0, "bit", dec=1)
col("SPEAKER")
ref("volume")
add("battery", "Flat Battery", 0)
add("rattle", "Rattle", 0)
add("torn", "Torn Cone", 0)
col("NOISE")
ref("noise", "nlevel")
add("ntone", "Noise Tone", 0, -100, 100)
choice("when", "Noise When", WHEN)

# ---- PLACE ----------------------------------------------------------------------------------------------------------------
page("PLACE")
col("COVER")
ref("cover", "cvamt")
add("cvsize", "Cover Size", 100, 50, 200)
add("cvtone", "Cover Tone", 0, -100, 100)
col("MIC")
ref("mic", "dist")
add("angle", "Mic Angle", 0)
add("mdrive", "Mic Drive", 0)
col("ROOM")
ref("room", "rmamt")
add("rmsize", "Room Size", 100, 50, 150)
add("decay", "Room Length", 100, 5, 100)
col("ROOM TONE")
add("pre", "Room Delay", 0, 0, 120, "ms", dec=0)
add("rmtone", "Room Tone", 0, -100, 100)
add("rmwidth", "Room Width", 100, 0, 200)
add("move", "Move", 0)

# ---- SURF -----------------------------------------------------------------------------------------------------------------
page("SURF")
col("SURF")
choice("surf", "Surf", ["Off", "On"])
choice("every", "Every", EVERY, 2)
choice("order", "Order", ORDER)
add("burst", "Static Burst", 30)
col("GADGETS")
choice("slotb", "Gadget B", GADGETS, 14)
choice("slotc", "Gadget C", GADGETS, 29)
choice("slotd", "Gadget D", GADGETS, 11)
add("chance", "Skip Chance", 0)
col("SHAPE")
add("squash", "Squash", 0)
add("low", "Low", 0.0, -12.0, 12.0, "dB", dec=1)
add("high", "High", 0.0, -12.0, 12.0, "dB", dec=1)
add("width", "Width", 100, 0, 200)
col("OUTPUT")
choice("speakers", "Speakers", SPEAKERS)
ref("lows", "mix", "output")

# ---- keys -----------------------------------------------------------------------------------------------------------------
page("KEYS")
col("KEYS")
add("power", "Power", 1, 0, 1, "", "bool")
add("knext", "Next Gadget", 0, 0, 1, "", "bool")
FILEKEYS = [("kl%d" % (i + 1), "Line %d" % (i + 1)) for i in range(LINES)] + [
    ("kup", "Page Up"), ("kdown", "Page Down"), ("kback", "Folder Back"), ("kgad", "Load Gadget"), ("kcov", "Load Cover"),
    ("kroom", "Load Room"), ("kclear", "Clear Files")]
for k, n in FILEKEYS:
    add(k, n, 0, 0, 1, "", "bool")

# ---- BENT: inert while Bend is down -----------------------------------------------------------------------------------------
page("BENT")
col("LEFT")
add("b_motor", "Motorboat", 0)
add("b_water", "Water", 0)
add("b_stick", "Stuck", 0)
add("b_cross", "Crossed", 0)
col("RIGHT")
add("b_howl", "Howl", 0)
add("b_ring", "Ringer", 0)
choice("b_tone", "Ring Tone", RINGER)
add("b_bend", "Bend", 0, 0, 1, "", "bool")

# ---- displays -----------------------------------------------------------------------------------------------------------------
page("LIVE")
col("LIVE")
add("d_now", "Now Playing", 0, 0, 1, "", "bool")
add("d_meter", "Meter", 0, 0, METER - 1, "", "int")
add("d_slot", "Surf Lamp", 0, 0, 4, "", "int")
add("d_path", "Folder", 0, 0, 1, "", "bool")
for i in range(LINES):
    add("d_l%d" % (i + 1), "File %d" % (i + 1), 0, 0, 1, "", "bool")
add("d_pick", "Picked Line", 0, 0, LINES, "", "int")
for k, n in (("gad", "Your Gadget Is"), ("cov", "Your Cover Is"), ("room", "Your Room Is")):
    add("d_" + k, n, 0, 0, 1, "", "bool")
add("d_say", "Message", 0, 0, 1, "", "bool")
# 0.1.1: a file of the Banks folder on a knob, for hosts without a touch screen. 0 = none
for k, n in (("gadget", "Gadget"), ("cover", "Cover"), ("room", "Room")):
    add("bank_" + k, "Bank " + n, 0, 0, 99, "", "int")

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "duplicate id"
assert len({p[1] for p in params}) == len(params), "duplicate name"
for lst, pos, pid in refs:
    lst[pos] = ID[pid]
LIVE0 = ID["d_now"]        # from here: displays the plugin writes
BENT0 = ID["b_motor"]
KEY0 = ID["power"]
assert params[0][0] == "output"
# (page, function key, sub page)
TABS = [("SHELF", 0, 0), ("SHELF 2", 0, 1), ("SHELF 3", 0, 2), ("GUTS", 1, 0), ("PLACE", 2, 0), ("SURF", 3, 0), ("FILES", 4, 0), ("BENT", 5, 0)]


def generate():
    p = json.loads((root / "plugin.json").read_text(encoding="utf-8"))
    p.update(name="Pawnz", manufacturer="GreasyCratez", kind="effect", version=VERSION, uid=UID, shortName="PAWNZ",
             knobs=[dict(parameter=ID["gadget"], label="Gadget"), dict(parameter=ID["volume"], label="Volume"), dict(parameter=ID["mix"], label="Mix")],
             shiftKnobs=[dict(parameter=ID["cover"], label="Cover"), dict(parameter=ID["room"], label="Room"),
                         dict(parameter=ID["damage"], label="Damage")],
             file32="VST/pawnz-arm32.so", file64="VST/pawnz-arm64.so",
             url="https://greasy.wtf/cratez", description=DESCRIPTION, license="MIT")
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n", encoding="utf-8")
    consts = dict(kLive0="k" + params[LIVE0][0], kBent0="k" + params[BENT0][0], kKey0="k" + params[KEY0][0], kMeter=METER, kLines=LINES)
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace pz {",
           "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int " + ", ".join("%s = %s" % kv for kv in consts.items()) + ";",
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (pid, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        if k == "choice":
            src.append('    case %d: return mpc::choiceParam("%s","%s",{%s},%d);' % (i, pid, name, ",".join(json.dumps(t) for t in c), v))
        elif k == "bool":
            src.append('    case %d: return mpc::boolParam("%s","%s",%s);' % (i, pid, name, "true" if v else "false"))
        elif k == "int":
            src.append('    case %d: return mpc::intParam("%s","%s",%d,%d,%d,"");' % (i, pid, name, lo, hi, v))
        else:
            src.append('    case %d: return mpc::%sParam("%s","%s",%.6ff,%.6ff,%.6ff,"",%d);' % (i, k, pid, name, lo, hi, v, dec))
    src += ["    default: return {};", "    }", "}",         # the unit is part of the value's text, so no host shows it twice
            "constexpr const char* unitOf[] = {" + ",".join('"%s"' % (a[5] if a[6] not in ("choice", "bool") else "") for a in params) + "};", "}"]
    (root / "src/pz_params.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("panel: %d parameters (%d sound and keys, %d bent, %d display), %d tabs on 6 keys"
          % (len(params), BENT0, LIVE0 - BENT0, len(params) - LIVE0, len(TABS)))


if __name__ == "__main__":
    generate()
