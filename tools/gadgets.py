"""What is in the shop: the gadgets, covers, microphones and rooms, in their permanent order (append only once released).

Each impulse is either a recording, R(file, ...), or designed here, M(...). Recordings: "Conner's Impulse Response Library",
MIT, (c) 2022 Conner (tools/ir_source/). M(...) values are drawn from how such things are built, not measured from a product:
  hp / lp   (Hz, slope in 12 dB steps)   the loudspeaker's lowest and highest notes, q the bump at the low end
  peaks     (Hz, dB, Q)                  the character: cone and grille resonances
  box       (Hz, ms to -60 dB, dB)       what keeps ringing: plastic, tin, wood
  taps      (ms, dB)                     echoes off the housing and the table
  rough     dB of small irregularities, different for every seed
"""


def R(file, ms=46, ch=None, gain=0.0, pre=0.4, lp=None, hp=None):
    return dict(kind="rec", file=file, ms=ms, ch=ch, gain=gain, pre=pre, lp=lp, hp=hp)


def M(hp=(300, 2), lp=(5000, 2), q=1.0, peaks=(), box=(), taps=(), rough=2.5, ms=40):
    return dict(kind="model", hp=hp, lp=lp, q=q, peaks=peaks, box=box, taps=taps, rough=rough, ms=ms)


# name, impulse, tough (dB the little amplifier takes before it breaks up), uneven (0..1, even harmonics), deep (Hz: below this the
# cone moves too far), rattle Hz, own signal, own noise, own noise dB
def G(name, ir, tough=6, uneven=.25, deep=300, rattle=2400, signal="Clean", noise="None", ndb=-60):
    return dict(name=name, ir=ir, tough=tough, uneven=uneven, deep=deep, rattle=rattle, signal=signal, noise=noise, ndb=ndb)


TALK = [
    G("Smartphone", R("Smartphone 2020 Speaker Dispersion.wav", 50, ch=0), 8, .1, 380, 3800),
    G("Cheap Phone", M((620, 2), (7800, 2), 1.5, [(1100, 5, 2), (2600, -4, 2), (3700, 7, 3), (6100, 4, 4)], [(1450, 14, -20)], [(.35, -9)], 3.5), 3, .15, 700, 3400),
    G("Flip Phone", M((560, 2), (3700, 3), 1.8, [(900, 6, 2.5), (1900, -3, 2), (2700, 8, 3)], [(1700, 16, -19)], [(.22, -8)], 3), 1, .3, 700, 2800, "Cell Call", "Hiss", -58),
    G("Brick Phone", M((330, 2), (3500, 3), 1.2, [(780, 4, 1.5), (1600, 5, 3), (3000, 3, 4)], [(620, 30, -24)], [(.5, -10)], 3), 3, .3, 420, 2100, "Bad Cell", "Hiss", -54),
    G("Desk Phone", M((320, 2), (3400, 3), 1.6, [(480, 3, 2), (1250, 6, 3), (2300, 5, 3.5)], [(880, 22, -22)], [(.16, -7)], 2.5), 4, .35, 380, 2500, "Landline", "Hum", -62),
    G("Candlestick", M((420, 2), (2700, 2), 2.4, [(900, 11, 5), (1750, 7, 6), (2450, 5, 6)], [(905, 55, -14), (1760, 34, -19)], [(.4, -8)], 4), 0, .6, 500, 1800, "Old Exchange", "Crackle", -52),
    G("Pay Phone", M((300, 2), (3200, 3), 1.3, [(700, 4, 2), (1500, 7, 4), (2650, 3, 4)], [(540, 40, -20), (1510, 30, -20)], [(.6, -8), (2.8, -14)], 3), 2, .4, 400, 2000, "Landline", "Street", -52),
    G("Baby Monitor", M((420, 2), (4300, 2), 1.6, [(820, 5, 2), (2100, 6, 3), (3500, -4, 3)], [(1240, 26, -20)], [(.45, -8)], 3), 1, .3, 520, 2600, "FM Radio", "Hiss", -46),
    G("Walkie-Talkie", M((480, 2), (3100, 3), 1.8, [(850, 6, 3), (1900, 8, 3), (2800, 3, 5)], [(1320, 24, -18)], [(.3, -8)], 3.5), 0, .35, 560, 2200, "Walkie", "Static", -48),
    G("CB Radio", M((280, 2), (3600, 3), 1.4, [(520, 4, 2), (1700, 6, 2), (2900, 4, 4)], [(410, 34, -20)], [(.7, -9)], 3), 1, .35, 340, 1900, "Walkie", "Static", -44),
    G("Intercom", M((390, 2), (3900, 2), 1.7, [(640, 5, 3), (1450, 6, 2.5), (3100, 5, 5)], [(760, 45, -18), (2210, 28, -24)], [(.5, -7), (1.9, -13)], 3.5), 2, .3, 440, 2300, "Landline", "Hum", -48),
    G("Megaphone", M((430, 3), (4600, 2), 2.0, [(780, 7, 3), (1300, 8, 3), (2350, 9, 4), (3800, 4, 5)], [(785, 34, -14), (1310, 26, -16), (2360, 20, -18)], [(1.4, -7), (2.8, -11), (4.2, -15)], 4), -3, .5, 520, 1700),
    G("Pocket Radio", M((340, 2), (4200, 2), 1.8, [(560, 5, 2.5), (1350, 4, 2), (2600, 6, 3), (3900, -3, 4)], [(980, 26, -18)], [(.3, -8)], 3.5), 1, .3, 420, 2500, "AM Radio", "Static", -50),
    G("Tube Radio", M((95, 1), (3800, 1), 1.3, [(150, 5, 1.5), (420, 3, 1.5), (1100, -3, 1.5), (2300, 5, 2.5)], [(148, 90, -19), (263, 60, -22), (410, 40, -24)], [(1.1, -9), (2.3, -13)], 2.5), 7, .6, 110, 900, "AM Radio", "Hum", -52),
    G("Clock Radio", M((210, 2), (5200, 2), 1.4, [(330, 5, 2), (900, -3, 1.5), (2100, 5, 2.5), (4300, 4, 4)], [(520, 36, -20)], [(.6, -8), (1.6, -14)], 3), 2, .3, 260, 2000, "FM Radio", "Hiss", -56),
    G("Taxi Radio", M((260, 2), (2900, 3), 1.5, [(460, 6, 3), (1150, 5, 2), (2500, 7, 5)], [(330, 44, -19), (1160, 22, -22)], [(.9, -9)], 3.5), -1, .45, 330, 1600, "Bad Cell", "Static", -44),
]
PLAY = [
    G("Tiny Keyboard", R("Distant Tiny Keyboard Speaker.wav", 46, gain=4), 1, .3, 480, 2700, "Toy Chip", "None"),
    G("T-Shirt Amp", R("Tiny T-Shirt Amplifier Tone 8.wav", 40, ch=0), -4, .4, 520, 2600, "Clean", "Hiss", -54),
    G("Talking Doll", M((680, 2), (3300, 3), 2.2, [(1000, 8, 4), (1850, 7, 4), (2750, 5, 5)], [(1240, 24, -16)], [(.4, -7)], 4), -2, .5, 800, 2300, "Toy Chip", "Crackle", -52),
    G("Toy Robot", M((560, 2), (5200, 2), 2.0, [(920, 8, 5), (2050, 10, 7), (3480, 8, 8), (4700, 5, 8)], [(925, 60, -13), (2060, 48, -14), (3490, 36, -17)], [(.5, -7)], 4), -1, .4, 640, 3100, "Toy Chip", "None"),
    G("Greeting Card", M((1150, 3), (6800, 2), 2.4, [(1900, 9, 4), (3300, 8, 4), (5200, 5, 5)], [(2900, 9, -18)], [(.12, -6)], 5), -5, .5, 1300, 4200, "Toy Chip", "None"),
    G("Pocket Game", M((720, 2), (7000, 2), 1.7, [(1300, 5, 2), (2500, 7, 3), (4100, -5, 3), (5600, 6, 5)], [(2520, 14, -19)], [(.25, -8)], 3.5), 1, .2, 800, 3600, "Toy Chip", "Hiss", -58),
    G("Arcade Cabinet", M((130, 2), (6200, 1), 1.6, [(190, 6, 2), (480, -4, 1.5), (1250, 4, 2), (2900, 5, 3)], [(172, 110, -18), (318, 70, -21), (640, 44, -25)], [(2.1, -9), (4.7, -13), (7.9, -17)], 3), 5, .3, 150, 1300, "Clean", "Crowd", -50),
    G("Toy Turntable", M((310, 2), (4400, 2), 1.7, [(520, 6, 3), (1500, 5, 2.5), (3000, 6, 4)], [(690, 38, -18)], [(.6, -8)], 3.5), 1, .35, 380, 2200, "Clean", "Vinyl", -44),
    G("Cassette Recorder", R("Portable Cassette Recorder Sweep Mic In Speaker Out.wav", 46, gain=3), 1, .3, 420, 2300, "Clean", "Tape", -48),
    G("Boombox", M((82, 2), (9500, 1), 1.4, [(120, 6, 1.6), (380, -4, 1.4), (1000, 3, 1.5), (3200, 5, 2), (6500, 3, 3)], [(112, 70, -22), (560, 30, -26)], [(.8, -11), (1.9, -14)], 2.5), 8, .2, 95, 1100, "FM Radio", "Hiss", -62),
    G("Loud Headphones", M((900, 1), (9000, 2), 0.9, [(2300, 5, 2), (3400, 8, 3), (6200, 6, 4), (8200, 4, 5)], [(3420, 10, -21)], [(.2, -9)], 4), 6, .1, 260, 5200),
    G("Earbud On Desk", M((1700, 2), (11000, 2), 1.3, [(2700, 7, 3), (4800, -5, 3), (6900, 8, 4)], [(2720, 9, -20)], [(.3, -6), (.95, -11)], 4.5), 3, .1, 1200, 6000),
    G("Memo Recorder", M((470, 2), (3400, 3), 1.8, [(800, 6, 3), (1700, 5, 3), (2800, 6, 4)], [(1420, 18, -20)], [(.25, -8)], 3), -1, .4, 560, 2400, "Clean", "Tape", -42),
    G("Gramophone", R("Old Cabinet Gramophone.wav", 90), 3, .6, 200, 1100, "Clean", "Vinyl", -38),
    G("Answer Machine", M((360, 2), (3300, 3), 1.6, [(610, 5, 3), (1300, 5, 2.5), (2500, 7, 4)], [(840, 28, -20)], [(.4, -8)], 3), 0, .35, 440, 2200, "Landline", "Tape", -44),
    G("Noise Machine", R("Noise Machine Front.wav", 60), 3, .25, 260, 1500, "Clean", "Rain", -44),
]
LOUD = [
    G("Thin Laptop", R("Laptop 2011 Light Speakers.wav", 46), 5, .1, 420, 4200),
    G("Beige Computer", M((260, 2), (6000, 2), 1.5, [(420, 5, 2.5), (1150, -3, 2), (2300, 6, 3), (4700, 5, 5)], [(355, 50, -19), (1080, 26, -23)], [(1.0, -8), (2.4, -13)], 3.5), 1, .3, 320, 1900, "Low MP3", "Fan", -52),
    G("Bluetooth Can", M((88, 2), (12000, 1), 1.5, [(125, 7, 1.8), (700, -3, 1.2), (2600, 3, 2), (5200, 4, 3)], [(131, 46, -22)], [(.4, -10), (1.3, -15)], 2.5), 5, .1, 110, 1500, "Bluetooth"),
    G("Smart Speaker", M((105, 2), (9500, 1), 1.3, [(160, 6, 1.6), (450, -3, 1.4), (1800, 3, 2), (4400, 3, 3)], [(210, 38, -24)], [(.9, -10), (2.1, -14)], 2), 7, .1, 125, 1400),
    G("Portable TV", M((240, 2), (5600, 2), 1.6, [(380, 6, 2.5), (1050, 3, 2), (2700, 7, 3), (4500, -3, 4)], [(610, 44, -18), (1820, 22, -23)], [(.8, -8)], 3.5), 1, .3, 300, 2000, "FM Radio", "Static", -52),
    G("Flat TV", M((170, 2), (8500, 1), 1.2, [(260, 5, 2), (800, -5, 1.5), (1900, 3, 2), (5200, 4, 3)], [(350, 30, -23)], [(1.2, -6), (3.1, -11)], 3), 6, .1, 190, 1700),
    G("Car Front", R("2002 Sedan Speakers Front.wav", 27), 9, .15, 60, 700),
    G("Car Rear", R("2002 Sedan Speakers Rear.wav", 27), 9, .15, 60, 700),
    G("Stage Wedge", R("12in 2-Way Wedge Floor Monitor.wav", 80), 11, .2, 60, 900),
    G("Practice Amp", R("Practice Bass Amp 2 -30dB.wav", 80), 4, .4, 80, 900, "Clean", "Hum", -58),
    G("Bass Combo", R("Practice Bass Amp 1 -30dB.wav", 80), 8, .35, 45, 600, "Clean", "Hum", -62),
    G("Next Car Subs", R("PA Sub 4x14 Garage Hybrid Dampened.wav", 130), 8, .3, 30, 320, "Clean", "Street", -56),
    G("School Speaker", M((210, 2), (4800, 2), 1.4, [(340, 5, 2), (850, 4, 2), (1900, 6, 3), (3600, 4, 4)], [(295, 70, -18), (870, 36, -21)], [(1.2, -8), (3.6, -12), (8.5, -15)], 3), 3, .3, 260, 1400, "Landline", "Hum", -54),
    G("Station Horn", M((360, 3), (4000, 2), 1.9, [(620, 6, 3), (1150, 8, 3), (2100, 7, 4), (3300, 4, 5)], [(625, 50, -14), (1160, 34, -17)], [(1.7, -7), (3.4, -11), (12, -11), (26, -14)], 4, 46), -1, .4, 440, 1500, "Landline", "Crowd", -48),
    G("Drive-In Speaker", M((230, 2), (3900, 2), 1.7, [(410, 7, 3), (980, 5, 3), (2200, 6, 4)], [(415, 66, -15), (1430, 40, -18), (2680, 24, -22)], [(.7, -8)], 4), 1, .45, 290, 1700, "AM Radio", "Hum", -52),
    G("Your Gadget", M((20, 1), (18000, 1), .7, rough=0, ms=6), 6, .2, 120, 2000),
]
GADGETS = TALK + PLAY + LOUD
assert len(GADGETS) == 48 and len({g["name"] for g in GADGETS}) == 48

# covers: how much of the bare sound still gets out when it is completely covered comes from the impulse itself
COVERS = [
    ("None", None),
    ("Blanket", M((60, 1), (900, 2), .7, [(180, 3, 1)], rough=1, ms=30)),
    ("Pillow", M((90, 1), (520, 2), .7, [(210, 4, 1.2)], rough=1, ms=30)),
    ("Cardboard Box", M((130, 1), (2600, 1), 1.2, [(240, 8, 3), (460, 5, 4), (900, 4, 5)], [(236, 120, -9), (455, 80, -13), (690, 60, -17), (1120, 40, -22)], [(1.8, -5), (3.9, -9), (6.2, -13)], 4, 140)),
    ("Storage Bin", R("45L Plastic Storage Bin.wav", 260)),
    ("Soda Can", R("Soda Can (12 fl oz).wav", 420)),
    ("Chip Tube", R("Snack Chip Cylinder Small.wav", 300)),
    ("Beer Keg", R("Nitro Cold Brew Keg Inside.wav", 520)),
    ("Dog Bowl", R("Small Metal Dog Bowl Mono.wav", 420)),
    ("Clay Jar", R("Ostia Antica Small Dolia Clap.wav", 320)),
    ("Lamp Shade", R("Aluminum Lamp Reflector 8.5 inch (No Clamp) Mono.wav", 520)),
    ("Drain Pipe", R("Corrugated Pipe 1.wav", 300)),
    ("Oven", R("Old Home Oven.wav", 360)),
    ("Clothes Dryer", R("Old Home Dryer.wav", 420)),
    ("Washing Machine", R("Old Home Washing Machine.wav", 420)),
    ("Toilet Bowl", R("Toilet Bowl Closed.wav", 260)),
    ("Air Vent", R("Old Home AC Intake Vent.wav", 420)),
    ("Car Trunk", M((35, 1), (420, 2), 1.4, [(62, 9, 2.5), (118, 6, 3), (260, 4, 3)], [(61, 240, -8), (117, 170, -12), (188, 110, -17)], [(4.1, -6), (9.3, -10)], 3, 260)),
    ("Next Door", M((40, 1), (260, 2), 1.0, [(75, 6, 2), (140, 4, 2)], [(74, 260, -12), (139, 180, -16)], [(7, -8), (15, -12)], 2, 220)),
    ("Underwater", M((120, 1), (700, 3), 2.2, [(330, 9, 4), (560, 7, 5)], [(331, 150, -9), (563, 110, -12), (205, 170, -15)], [(3, -7), (7.5, -10)], 4, 200)),
    ("Your Cover", None),
]
MICS = [
    ("None", None),
    ("Studio Condenser", M((35, 1), (17500, 1), .7, [(3200, 1.5, 1), (9500, 4, 1.2)], rough=.5, ms=8)),
    ("Stage Dynamic", M((90, 1), (13500, 2), .8, [(260, -2, 1), (5200, 6, 1.6), (9200, 4, 3)], rough=1, ms=10)),
    ("Old Ribbon", M((30, 1), (8800, 1), .9, [(140, 3, .8), (3000, -2, 1), (6500, -3, 1.5)], rough=1, ms=12)),
    ("Crystal", M((210, 1), (6200, 2), 1, [(1700, 4, 1.4), (3600, 9, 3), (5400, 6, 5)], [(3620, 12, -20)], rough=2.5, ms=14)),
    ("Carbon Button", M((280, 2), (3400, 2), 1.4, [(1000, 5, 2), (2300, 9, 3)], [(1020, 16, -19)], rough=3, ms=14)),
    ("Camcorder", M((170, 1), (9000, 1), .9, [(1900, 4, 1.5), (4300, 6, 2.5), (7600, -4, 3)], (), [(.18, -8)], 2.5, 10)),
    ("In A Pocket", M((60, 1), (1300, 1), .8, [(220, 4, 1.2), (2800, -6, 1)], (), [(.3, -8)], 2, 14)),
    ("Taped To It", M((60, 1), (3600, 1), 1.6, [(170, 7, 2), (620, 6, 4), (1350, 5, 5)], [(168, 70, -13), (618, 44, -15), (1360, 24, -19)], (), 4, 60)),
    ("Karaoke", M((190, 1), (8000, 2), 1.2, [(700, 3, 1.5), (2900, 8, 2.5), (5100, 6, 4)], (), [(.25, -9)], 3, 10)),
]
ROOMS = [
    ("None", None),
    ("Bedroom", R("College House Bedroom Stereo 1.wav", 700)),
    ("Bathroom", R("College House Master Bathroom.wav", 620)),
    ("Living Room", R("Old Home Living Room.wav", 600)),
    ("Big Living Room", R("College House Living Room Doorway.wav", 900, ch=(0, 1))),
    ("Towel Closet", R("Old Home Guest Bath Towel Closet.wav", 420)),
    ("Fireplace", R("Old Home Fireplace.wav", 420)),
    ("Garage", R("College House Garage Bang Snap Near.wav", 700)),
    ("Stairwell", R("College House Foyer Stairwell.wav", 1100)),
    ("Coffee Shop", R("Tall Coffee Shop Lobby.wav", 900)),
    ("Freight Elevator", R("OCCC Freight Elevator.wav", 1500)),
    ("Parking Garage", R("Firenze Parking Garage.wav", 1500)),
    ("Underpass", R("Florida SR40 Bridge Underpass.wav", 1500)),
    ("Back Alley", R("Rome Apartment Alley.wav", 1200)),
    ("Arena", R("FWCC Arena Balloon.wav", 1500)),
    ("Your Room", None),
]
SIGNALS = ["As Sold", "Clean", "Landline", "Old Exchange", "Cell Call", "Bad Cell", "Web Call", "AM Radio", "Shortwave", "FM Radio", "Walkie", "Toy Chip",
           "Low MP3", "Bluetooth"]
NOISES = ["As Sold", "None", "Hiss", "Hum", "Static", "Crackle", "Vinyl", "Tape", "Fan", "Rain", "Street", "Crowd"]
