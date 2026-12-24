"""Makes every impulse of the shop and packs them: python tools/irs.py -> Content/pawnz.irs (44.1 kHz, 16 bit), src/pz_shop.h, build/irs.json.

File: "PZIR", version, count; for each: kind (0 gadget, 1 cover, 2 mic, 3 room), index, channels, length, scale (float), offset; then the samples.
"""
import json
import struct
import sys
from pathlib import Path

import numpy as np
from scipy import signal

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path[:0] = [str(HERE), str(HERE / "ir_source")]
import gadgets as S  # noqa: E402
from survey import read  # noqa: E402

FS = 44100
SRC = HERE / "ir_source"


def peaking(f, db, q):
    A, w = 10 ** (db / 40), 2 * np.pi * min(f, .47 * FS) / FS
    a = np.sin(w) / (2 * q)
    return np.array([[1 + a * A, -2 * np.cos(w), 1 - a * A, 1 + a / A, -2 * np.cos(w), 1 - a / A]]) / (1 + a / A)


def model(m, seed):
    n = int(m["ms"] * FS / 1000) + 400
    x = np.zeros(n)
    x[0] = 1
    rng = np.random.default_rng(1000 + seed)
    f, k = m["hp"]
    for j in range(k):
        x = signal.lfilter(*rbj("hp", f, m["q"] if j == 0 else .7), x)
    f, k = m["lp"]
    for j in range(k):
        x = signal.lfilter(*rbj("lp", min(f, 19000), .75), x)
    for f, db, q in m["peaks"]:
        s = peaking(f, db, q)
        x = signal.sosfilt(s, x)
    if m["rough"]:
        for f in np.geomspace(max(150, m["hp"][0] * .8), min(15000, m["lp"][0] * 1.6), 16) * rng.uniform(.93, 1.07, 16):
            x = signal.sosfilt(peaking(f, rng.normal(0, m["rough"]), rng.uniform(4, 11)), x)
    t = np.arange(n) / FS
    dry = x.copy()
    for f, ms, db in m["box"]:                    # a mode struck by the sound: the source through a decaying sine
        r = np.exp(-6.91 * t / (ms / 1000)) * np.sin(2 * np.pi * f * t)
        r /= np.sqrt(np.sum(r ** 2))
        x += 10 ** ((db + 8) / 20) * np.sqrt(np.sum(dry ** 2)) * r
    for ms, db in m["taps"]:
        d = ms * FS / 1000
        i, fr = int(d), d - int(d)
        y = np.zeros(n)
        y[i:] = dry[:n - i] * (1 - fr)
        y[i + 1:] += dry[:n - i - 1] * fr
        x += 10 ** (db / 20) * signal.lfilter([.55], [1, -.45], y) * rng.choice([1, 1, -1])
    if m["hp"][0] > 60:                            # echoes and ringing must not bring back bass the cone cannot make
        x = signal.sosfilt(signal.butter(4, m["hp"][0] * .72, "hp", fs=FS, output="sos"), x)
    return fade(x[:int(m["ms"] * FS / 1000)])[:, None]


def rbj(kind, f, q):
    w = 2 * np.pi * min(f, .46 * FS) / FS
    a, c = np.sin(w) / (2 * q), np.cos(w)
    b = [(1 - c) / 2, 1 - c, (1 - c) / 2] if kind == "lp" else [(1 + c) / 2, -(1 + c), (1 + c) / 2]
    return np.array(b) / (1 + a), np.array([1 + a, -2 * c, 1 - a]) / (1 + a)


def fade(x, part=.35):
    n = len(x)
    k = int(n * part)
    w = np.ones(n)
    w[n - k:] = .5 + .5 * np.cos(np.pi * np.arange(k) / k)
    return x * (w if x.ndim == 1 else w[:, None])


def recorded(m, stereo):
    r, x = read(str(SRC / "itsmusician" / m["file"])) if (SRC / "itsmusician" / m["file"]).exists() else read(str(SRC / "freesound" / m["file"]))
    ch = m["ch"]
    if stereo:
        x = x[:, list(ch or (0, min(1, x.shape[1] - 1)))]
    else:
        x = x[:, [ch]] if isinstance(ch, int) else x[:, :1] if x.shape[1] == 1 else x.mean(1, keepdims=True)
    if r != FS:
        g = np.gcd(r, FS)
        x = signal.resample_poly(x, FS // g, r // g, axis=0, window=("kaiser", 9.0))
    e = np.abs(x).max(1)
    at = max(0, int(np.argmax(e > .12 * e.max())) - int(m["pre"] * FS / 1000))
    x = x[at:at + int(m["ms"] * FS / 1000)].copy()
    k = min(12, len(x))
    x[:k] *= np.linspace(0, 1, k)[:, None] ** .5
    x = signal.sosfilt(signal.butter(2, 22, "hp", fs=FS, output="sos"), x, axis=0)
    return fade(x)


def loudness_weight(f):
    """Music's average spectrum (falls 5.5 dB an octave above 100 Hz) times the ear's weighting, power."""
    f = np.maximum(f, 20)
    music = np.where(f < 100, 1.0, (100 / f) ** (5.5 / 3.01))
    ear = 1 / (1 + (60 / f) ** 4) * (1 + .6 * (f > 1500))
    return music * ear * (f < 16000)


def level(x):
    n = max(1 << 15, 2 * len(x))
    f = np.fft.rfftfreq(n, 1 / FS)
    p = (np.abs(np.fft.rfft(x, n, axis=0)) ** 2).mean(1)
    w = loudness_weight(f)
    return np.sqrt((p * w).sum() / w.sum())


BANDS = 25


def bands(x):
    f = np.fft.rfftfreq(1 << 14, 1 / FS)
    p = (np.abs(np.fft.rfft(x, 1 << 14, axis=0)) ** 2).mean(1)
    return [p[(f > c / 1.1225) & (f <= c * 1.1225)].mean() for c in 63 * 2 ** (np.arange(BANDS) / 3.0)]


def main():
    out, sheet = [], []
    for kind, items in enumerate(([(g["name"], g["ir"]) for g in S.GADGETS], S.COVERS, S.MICS, S.ROOMS)):
        for i, (name, m) in enumerate(items):
            if m is None:
                continue
            x = model(m, 100 * kind + i) if m["kind"] == "model" else recorded(m, kind == 3)
            lv = level(x)
            x = x / lv * 10 ** (m.get("gain", 0) / 20)
            if kind == 0:                          # a boost over 20 dB in the band it plays would only be noise and clipping
                n = 1 << 15
                top = np.abs(np.fft.rfft(x[:, 0], n)).max()
                x *= min(1.0, 10 ** (20 / 20) / top)
            pk = np.abs(x).max()
            out.append((kind, i, x.shape[1], len(x), pk / 32767, np.round(x / pk * 32767).astype("<i2")))
            S_ = np.abs(np.fft.rfft(x.mean(1), 1 << 15)) ** 2
            q = np.fft.rfftfreq(1 << 15, 1 / FS)
            b = [10 * np.log10(S_[(q > c / 1.19) & (q < c * 1.19)].mean() + 1e-12) for c in (63, 125, 250, 500, 1000, 2000, 4000, 8000, 14000)]
            sheet.append(dict(kind=kind, i=i, name=name, src=m["kind"], n=len(x), raw=20 * np.log10(lv), bands=b))
            print("%d %2d %-18s %-5s %5.0f ms | %s" % (kind, i, name, m["kind"], len(x) / 44.1, " ".join("%4.0f" % v for v in b)))
    head = struct.pack("<4sII", b"PZIR", 1, len(out))
    at = len(head) + 24 * len(out)
    blob = b""
    for kind, i, c, n, sc, d in out:
        head += struct.pack("<IIIIfI", kind, i, c, n, sc, at + len(blob))
        blob += d.tobytes()
    (ROOT / "Content").mkdir(exist_ok=True)
    (ROOT / "build").mkdir(exist_ok=True)
    (ROOT / "Content/pawnz.irs").write_bytes(head + blob)
    (ROOT / "build/irs.json").write_text(json.dumps(sheet))
    sg, ns = S.SIGNALS, S.NOISES
    src = ["// Written by tools/irs.py from tools/gadgets.py: do not edit.", "#pragma once", "namespace pz {",
           "struct Gadget { float tough, uneven, deep, rattle; int signal, noise; float noiseDb; };",
           "constexpr int kGadgets = %d, kCovers = %d, kMics = %d, kRooms = %d;" % (len(S.GADGETS), len(S.COVERS), len(S.MICS), len(S.ROOMS)),
           "enum Signal { " + ", ".join("sig" + s.replace(" ", "") for s in sg) + " };", "enum Noise { " + ", ".join("noi" + s.replace(" ", "") for s in ns) + " };",
           "static const Gadget kShop[kGadgets] = {"]
    for g in S.GADGETS:
        src.append("    { %.1ff, %.2ff, %.1ff, %.1ff, %d, %d, %.1ff },   // %s" % (g["tough"], g["uneven"], g["deep"], g["rattle"], sg.index(g["signal"]), ns.index(g["noise"]), g["ndb"], g["name"]))
    fb = 63 * 2 ** (np.arange(BANDS) / 3.0)
    w = loudness_weight(fb) * fb                     # one weight per third of an octave
    src += ["};", "constexpr int kBands = %d;                  // thirds of an octave from 63 Hz" % BANDS,
            "static const float kBandWeight[kBands] = { " + ", ".join("%.5ff" % v for v in w / w.sum()) + " };",
            "static const float kBandPower[kGadgets][kBands] = {"]
    for kind, i, c, n, sc, d in out:
        if kind == 0:
            src.append("    { " + ", ".join("%.4gf" % v if "." in "%.4g" % v or "e" in "%.4g" % v else "%.4g.0f" % v for v in bands(d.astype(float) * sc)) + " },")
    src += ["};", "}"]
    (ROOT / "src/pz_shop.h").write_text("\n".join(src) + "\n", encoding="utf-8")
    print("irs: %d impulses, %.1f MB; recorded %d" % (len(out), (len(head) + len(blob)) / 1e6, sum(s["src"] == "rec" for s in sheet)))


if __name__ == "__main__":
    main()
