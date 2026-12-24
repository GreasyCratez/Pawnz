"""The programs. Writes src/pz_bank.h. The engine keeps every gadget at the loudness of what comes in
(pz_engine.h, the level keeper), so no program touches Output: with Mix at 0 it is your own sound.
"""
import json
import pathlib

from panel import ID, params

root = pathlib.Path(__file__).resolve().parents[1]
BANK = []


def P(name, gadget="Smartphone", **kw):
    BANK.append((name, dict(gadget=gadget, **kw)))


# ---- one gadget, as it was sold ------------------------------------------------------------------------------------------
P("On My Phone", "Smartphone")
P("Leave A Message", "Answer Machine", volume=4)
P("Hold Please", "Desk Phone", damage=45, noise="Hum", nlevel=30)
P("Number Unknown", "Pay Phone", volume=6, noise="Street", nlevel=50, room="Back Alley", rmamt=22)
P("Nineteen Twenty Three", "Gramophone", volume=6, nlevel=50, room="Living Room", rmamt=24)
P("Candlestick Call", "Candlestick", volume=6, damage=60)
P("Roger That", "Walkie-Talkie", damage=50, volume=4)
P("Breaker Breaker", "CB Radio", volume=9, damage=55, noise="Static", nlevel=46)
P("Kitchen Radio", "Pocket Radio", signal="FM Radio", damage=25, room="Living Room", rmamt=34, mic="Studio Condenser", dist=40)
P("Fireside Wireless", "Tube Radio", volume=8, damage=30, room="Fireplace", rmamt=30, nlevel=42)
P("Six Thirty Alarm", "Clock Radio", volume=9, damage=35, tuning=8)
P("Corner Boombox", "Boombox", volume=9, signal="Clean", noise="None", room="Back Alley", rmamt=26, speakers="Two")
P("Toy Keyboard", "Tiny Keyboard", volume=5)
P("Robot Friend", "Toy Robot", volume=8, damage=45)
P("Happy Birthday Card", "Greeting Card", volume=10, damage=55)
P("Pull The String", "Talking Doll", volume=8, damage=60, battery=30)
P("High Score", "Arcade Cabinet", volume=8, signal="Toy Chip", damage=20, noise="Crowd", nlevel=38)
P("Insert Cartridge", "Pocket Game", volume=6, damage=40)
P("Old Laptop Demo", "Thin Laptop", volume=8, noise="None")
P("Dial-Up Days", "Beige Computer", damage=62, volume=5, nlevel=36)
P("Rabbit Ears", "Portable TV", signal="FM Radio", tuning=22, damage=45, nlevel=46)
P("Parked Car", "Car Front", volume=6, speakers="Two", signal="FM Radio", damage=12)
P("Front Of Stage", "Stage Wedge", volume=12, noise="None", room="Arena", rmamt=26)
P("Practice Room", "Practice Amp", volume=14, room="Bedroom", rmamt=20)
P("Announcement", "Station Horn", volume=8, damage=30, room="Parking Garage", rmamt=44, nlevel=42)
P("Drive-In Movie", "Drive-In Speaker", volume=6, damage=40, noise="Rain", nlevel=36)
P("Morning Assembly", "School Speaker", volume=8, room="Stairwell", rmamt=36)
P("Protest", "Megaphone", volume=12, noise="Crowd", nlevel=46, room="Back Alley", rmamt=30)

# ---- under, in and behind things --------------------------------------------------------------------------------------------
P("Under The Pillow", "Smartphone", cover="Pillow", cvamt=80, noise="None")
P("Hiding In The Blanket", "Pocket Radio", cover="Blanket", cvamt=85, signal="AM Radio", damage=30)
P("Phone In A Cup", "Smartphone", cover="Clay Jar", cvamt=75, volume=4)
P("Soda Can Speaker", "Earbud On Desk", cover="Soda Can", cvamt=80, volume=8)
P("Tumble Dry", "Bluetooth Can", cover="Clothes Dryer", cvamt=88, move=40, noise="None", signal="Clean")
P("Neighbours", "Boombox", cover="Next Door", cvamt=70, low=-6, volume=8, signal="Clean", noise="None")
P("Trunk Rattler", "Next Car Subs", cover="Car Trunk", cvamt=36, mix=76, volume=14, rattle=50, noise="Street", nlevel=30)
P("Bathroom At The Party", "Boombox", cover="Next Door", cvamt=62, low=-3, room="Bathroom", rmamt=46, noise="Crowd", nlevel=36, signal="Clean")
P("Lost In The Pool", "Bluetooth Can", cover="Underwater", cvamt=94, signal="Clean", move=35)
P("Heating Vent", "Tube Radio", cover="Air Vent", cvamt=90, signal="Clean", noise="Fan", nlevel=34)
P("Down The Drain", "Cheap Phone", cover="Drain Pipe", cvamt=88, volume=4)
P("Oven Ready", "Smart Speaker", cover="Oven", cvamt=80, noise="None")
P("Keg Party", "Boombox", cover="Beer Keg", cvamt=72, cvsize=130, signal="Clean", noise="None")
P("Cardboard Robot", "Toy Robot", cover="Cardboard Box", cvamt=82, volume=10)

# ---- the microphone in the room ----------------------------------------------------------------------------------------------
P("Bootleg", "Stage Wedge", mic="In A Pocket", dist=70, mdrive=40, room="Arena", rmamt=60, noise="Crowd", nlevel=50, volume=10)
P("Camcorder Wedding", "Boombox", mic="Camcorder", dist=78, mdrive=25, room="Coffee Shop", rmamt=52, noise="Crowd", nlevel=38, signal="Clean", squash=40)
P("Re-Amp In The Stairs", "Practice Amp", volume=16, mic="Old Ribbon", dist=45, room="Stairwell", rmamt=48, noise="None")
P("Crystal Set", "Loud Headphones", mic="Crystal", signal="Shortwave", damage=45, noise="Static", nlevel=34)
P("Taped To The Fridge", "Clock Radio", mic="Taped To It", noise="Fan", nlevel=42, signal="Clean")
P("Karaoke Night", "Portable TV", mic="Karaoke", mdrive=45, dist=20, room="Coffee Shop", rmamt=36, signal="Clean", noise="Crowd", nlevel=34)
P("Tiny Room Drums", "Memo Recorder", mic="Stage Dynamic", room="Towel Closet", rmamt=60, squash=70, volume=14, signal="Clean", noise="None")
P("Elevator Music", "School Speaker", signal="Clean", room="Freight Elevator", rmamt=50, decay=45, noise="Hum", nlevel=28)

# ---- bad lines ---------------------------------------------------------------------------------------------------------------
P("One Bar", "Flip Phone", signal="Bad Cell", damage=62, drops=30)
P("You're Breaking Up", "Smartphone", signal="Bad Cell", damage=85, drops=55)
P("Conference Call", "Thin Laptop", signal="Web Call", damage=65, drops=26, room="Bedroom", rmamt=20, noise="Fan", nlevel=30)
P("Numbers Station", "Tube Radio", signal="Shortwave", damage=70, tuning=16, noise="Static", nlevel=50)
P("Between Stations", "Pocket Radio", signal="AM Radio", tuning=52, damage=55, noise="Static", nlevel=56)
P("Ninety Six Kilobits", "Earbud On Desk", signal="Low MP3", damage=78, noise="None", volume=-2)
P("Pairing Failed", "Bluetooth Can", signal="Bluetooth", damage=40, drops=58)
P("Eight Bit Shelf", "Pocket Game", signal="Toy Chip", damage=30, rate=46, bits=5, volume=6)

# ---- for beats: small speaker, whole low end --------------------------------------------------------------------------------------
P("Sample Shrinker", "Tube Radio", signal="Clean", noise="None", lows=0, volume=9, low=2)
P("Drums Through A Toy", "Tiny Keyboard", signal="Clean", volume=14, lows=45, mix=70, squash=35)
P("Dusty Loop", "Gramophone", noise="Vinyl", nlevel=44, lows=40, volume=8, mix=85)
P("Lo-Fi Bus", "Cassette Recorder", noise="Tape", nlevel=30, lows=55, volume=8, mix=70, speakers="Two")
P("Hook On The Phone", "Desk Phone", volume=9, squash=45, noise="None")
P("Verse From Upstairs", "Smart Speaker", cover="Next Door", cvamt=70, room="Bedroom", rmamt=22, noise="None")
P("Megaphone Bass Intact", "Megaphone", volume=12, lows=62, noise="None", squash=25)
P("Blown Boombox", "Boombox", volume=22, torn=60, rattle=45, signal="Clean", noise="Hiss", nlevel=22)
P("Dying Batteries", "Memo Recorder", battery=78, volume=10, noise="Tape", nlevel=44)

# ---- surfing -------------------------------------------------------------------------------------------------------------------------
P("Channel Surfing", "Portable TV", surf="On", every="1/2", order="Any", slotb="Clock Radio", slotc="Megaphone", slotd="Arcade Cabinet", burst=55, signal="As Sold")
P("Shelf Sequencer", "Smartphone", surf="On", every="1/8", order="A B C D", slotb="Toy Robot", slotc="Tube Radio", slotd="Greeting Card", burst=0, noise="None", signal="Clean", volume=6)
P("Call And Answer", "Desk Phone", surf="On", every="1 Bar", order="A B", slotb="Answer Machine", burst=30)
P("Big Then Small", "Stage Wedge", surf="On", every="1/4", order="A, Then Any", slotb="Tiny Keyboard", slotc="Earbud On Desk", slotd="Flip Phone", burst=0, noise="None", signal="Clean", volume=9)
P("Scanner", "CB Radio", surf="On", every="1/16", order="There And Back", slotb="Walkie-Talkie", slotc="Baby Monitor", slotd="Taxi Radio", burst=70, chance=40)

# ---- BENT ------------------------------------------------------------------------------------------------------------------------------
P("Bent: Wrong Batteries", "Toy Robot", b_bend=1, b_motor=70, volume=10)
P("Bent: Fell In The Sink", "Cheap Phone", b_bend=1, b_water=66, volume=6)
P("Bent: Stuck Button", "Talking Doll", b_bend=1, b_stick=68, volume=8)
P("Bent: Crossed Wires", "Intercom", b_bend=1, b_cross=48, volume=5)
P("Bent: Howling Bullhorn", "Megaphone", b_bend=1, b_howl=62, volume=10)
P("Bent: Somebody Get That", "Desk Phone", b_bend=1, b_ring=44, b_tone="Bell", b_cross=12)


def values():
    out = []
    for name, kw in BANK:
        kw = dict(kw)
        row = []
        for pid, x in kw.items():
            _, pname, dflt, lo, hi, _, kind, opts, _ = params[ID[pid]]
            if kind == "choice":
                x = opts.index(x) if isinstance(x, str) else x
            assert lo <= x <= hi, (name, pid, x)
            if abs(x - dflt) > 1e-6:
                row.append((ID[pid], pid, float(x)))
        out.append((name, sorted(row)))
    assert len({n for n, _ in out}) == len(out), "two programs with one name"
    assert all(len(n) <= 24 for n, _ in out), [n for n, _ in out if len(n) > 24]
    return out


def generate():
    v = values()
    s = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "pz_params.h"', "#include <vector>", "namespace pz {",
         "struct Setting { int p; float v; };", "struct Program { const char* name; std::vector<Setting> set; };",
         "inline const std::vector<Program>& bank()", "{", "    static const std::vector<Program> b = {"]
    for name, row in v:
        s.append('        { "%s", { %s } },' % (name, ", ".join("{ k%s, %sf }" % (pid, repr(x)) for _, pid, x in row)))
    s += ["    };", "    return b;", "}", "}"]
    (root / "src/pz_bank.h").write_text("\n".join(s) + "\n", encoding="utf-8")
    print("bank: %d programs" % len(v))


if __name__ == "__main__":
    generate()
