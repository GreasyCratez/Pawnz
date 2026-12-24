"""Fetches the chosen impulse responses (MIT, (c) 2022 Conner) at a fixed commit. Usage: fetch.py <target folder>"""
import sys, os, urllib.request, urllib.parse
SHA = "07cbb6f8779a4a448d02355c355f0cef8916b78d"
L = """License.md
References.md
Enclosed Spaces/Automobiles/2002 Sedan/2002 Sedan Speakers Front.wav
Enclosed Spaces/Automobiles/2002 Sedan/2002 Sedan Speakers Rear.wav
Hardware/Old Cabinet Gramophone/Old Cabinet Gramophone.wav
Hardware/Noise Machine/Noise Machine Front.wav
Hardware/Tape/Portable Cassette Recorder/Portable Cassette Recorder Sweep Mic In Speaker Out.wav
Hardware/Tape/Portable Cassette Recorder/Portable Cassette Recorder Click Mic In Speaker Out.wav
Speakers/Amplifiers/Practice Amps/Practice Bass Amp 1 -30dB.wav
Speakers/Amplifiers/Practice Amps/Practice Bass Amp 2 -30dB.wav
Speakers/Amplifiers/Tiny T-Shirt Amplifier/Tiny T-Shirt Amplifier Tone 2.wav
Speakers/Amplifiers/Tiny T-Shirt Amplifier/Tiny T-Shirt Amplifier Tone 8.wav
Speakers/Computers/Laptops/Laptop 2011 Light Speakers.wav
Speakers/Computers/Laptops/Laptop 2011 Light Outside.wav
Speakers/Miscellaneous/Contact Mic on Contact Transducer.wav
Speakers/Monitors/12in 2-Way Wedge Floor Monitor.wav
Speakers/Phones/Smartphone 2020 Speaker Dispersion.wav
Speakers/Toys and Novelty/Distant Tiny Keyboard Speaker.wav
Speakers/Subwoofers/4x14 Garage PA Sub/PA Sub 4x14 Garage Hybrid Dampened.wav
Enclosed Spaces/Old Home Appliances/Old Home Dryer.wav
Enclosed Spaces/Old Home Appliances/Old Home Oven.wav
Enclosed Spaces/Old Home Appliances/Old Home Washing Machine.wav
Objects/Containers/Storage Bins/45L Plastic Storage Bin.wav
Objects/Containers/Soda Can/Soda Can (12 fl oz).wav
Objects/Containers/Soda Can/Soda Can (7.5 fl oz).wav
Objects/Containers/Miscellaneous/Snack Chip Cylinder Small.wav
Objects/Containers/Nitro Cold Brew Keg/Nitro Cold Brew Keg Inside.wav
Objects/Containers/Metal Bowls/Small Metal Dog Bowl Mono.wav
Objects/Containers/Historical/Ostia Antica Small Dolia Clap.wav
Objects/Metallic/Lamp Reflectors/Aluminum Lamp Reflector 8.5 inch (No Clamp) Mono.wav
Objects/Pipes and Tubes/Corrugated Pipe 1.wav
Objects/Toilets/Toilet Bowl Closed.wav
Rooms/Residential/Old Home/Old Home AC Intake Vent.wav
Rooms/Residential/Old Home/Old Home Fireplace.wav
Rooms/Residential/Old Home/Old Home Guest Bath Towel Closet.wav
Rooms/Residential/Old Home/Old Home Living Room.wav
Rooms/Residential/College House/College House Bedroom Stereo 1.wav
Rooms/Residential/College House/College House Master Bathroom.wav
Rooms/Residential/College House/College House Garage Bang Snap Near.wav
Rooms/Residential/College House/College House Foyer Stairwell.wav
Rooms/Residential/College House/College House Living Room Doorway.wav
Rooms/Commercial/Parking Garages/Firenze Parking Garage.wav
Rooms/Commercial/Shops/Tall Coffee Shop/Tall Coffee Shop Lobby.wav
Rooms/Public/Convention Centers/Orange County Convention Center/OCCC Freight Elevator.wav
Rooms/Public/Convention Centers/Fort Worth Convention Center/FWCC Arena Balloon.wav
Outdoors/Residential/Apartments/Rome Apartment Alley/Rome Apartment Alley.wav
Outdoors/Public/Parks/Florida SR40 Bridge Underpass.wav""".splitlines()
out = sys.argv[1]; n = 0
for p in L:
    f = os.path.join(out, os.path.basename(p))
    if not os.path.exists(f):
        d = urllib.request.urlopen("https://raw.githubusercontent.com/itsmusician/IR-Library/%s/%s" % (SHA, urllib.parse.quote(p))).read()
        assert p.endswith(".md") or d[:4] == b"RIFF", p
        open(f, "wb").write(d)
    n += os.path.getsize(f)
print(len(L), "files", n // 1000, "KB")
