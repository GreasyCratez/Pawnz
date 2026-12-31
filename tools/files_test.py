"""The player's own impulse responses, end to end, on Linux (WSL from Windows): the plugin in an MPC-like folder tree."""
import math, os, random, shutil, struct, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parents[1]; sdk = root.parents[1]
sys.path.insert(0, str(sdk / "tools"))
from build import find_zig  # noqa: E402
os.chdir(root)
base = Path("build/linux"); shutil.rmtree(base, ignore_errors=True)
plug = base / "drive/VST2 Plugins/GreasyCratez - VST - Pawnz"; mine = base / "drive/Pawnz IRs"
(plug / "VST").mkdir(parents=True)
for d in ("Deep", "Many"):
    (mine / d).mkdir(parents=True)
shutil.copytree("Content", plug / "Content")


def wav(path, rate, bits, ch, f, sec):
    out = bytearray()
    for i in range(int(rate * sec)):
        v = max(-1, min(1, f(i / rate)))
        out += (struct.pack("<f", v) if bits == 32 else struct.pack("<i", int(v * (2 ** (bits - 1) - 1)))[:bits // 8]) * ch
    b = bits // 8 * ch
    path.write_bytes(b"RIFF" + struct.pack("<I", 36 + len(out)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 3 if bits == 32 else 1, ch, rate, rate * b, b, bits) + b"data" + struct.pack("<I", len(out)) + bytes(out))


rnd = random.Random(4)
wav(mine / "Echo.wav", 44100, 16, 1, lambda t: math.sin(6000 * t) * math.exp(-t * 90), .15)
wav(mine / "Float.wav", 48000, 32, 1, lambda t: rnd.uniform(-1, 1) * math.exp(-t * 40) * .8, .3)
wav(mine / "Deep/Hall 96k.wav", 96000, 24, 2, lambda t: rnd.uniform(-1, 1) * math.exp(-t * 6), 1.2)
for n in range(12):
    wav(mine / "Many" / ("%02d.wav" % n), 44100, 16, 1, lambda t: math.exp(-t * 300), .05)
banks = plug / "Content/Banks"                              # the Bank knobs: 1 Alpha, 2 Beta, 3 a broken one, 4 Own
(banks / "More").mkdir(parents=True, exist_ok=True); (plug / "Banks").mkdir()
shutil.copy(mine / "Echo.wav", banks / "Alpha.wav"); shutil.copy(mine / "Float.wav", banks / "More/Beta.wav")
(banks / "More/Junk.wav").write_bytes(b"RIFF\x10\0\0\0WAVEjunkjunkjunk"); shutil.copy(mine / "Echo.wav", plug / "Banks/Own.wav")
(mine / "Broken.wav").write_bytes(b"RIFF\x10\0\0\0WAVEjunkjunkjunk"); (mine / "notes.txt").write_text("x"); (mine / "song.mp3").write_bytes(b"x")
zig = find_zig(); inc = "-I" + str(sdk / "framework")
jobs = [subprocess.Popen(zig + ["c++", "-std=c++17", "-O2", "-target", "x86_64-linux-gnu.2.31", inc] + a) for a in
        (["-shared", "-fPIC", "-o", str(plug / "VST/pawnz.so"), "src/Pawnz.cpp", "-lpthread"], ["-o", str(base / "files_test"), "tests/files_test.cpp", "-ldl", "-lpthread"])]
assert not any([j.wait() for j in jobs])
cmd = ["./files_test", "drive/VST2 Plugins/GreasyCratez - VST - Pawnz/VST/pawnz.so", "drive"]
sys.exit(subprocess.run((["wsl", "--"] if os.name == "nt" else []) + cmd, cwd=base).returncode)
