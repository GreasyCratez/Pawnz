// probe.cpp - measures the engine: exactness, every gadget, cover, mic, room and signal, changes, noise, bends, long runs, speed.
#include "../src/pz_engine.h"
#include "../src/pz_bank.h"
#include "music.h"
#include <chrono>
#include <complex>
#include <memory>
#include <string>
using namespace pz;
static int bad = 0;
static void check(bool ok, const char* what, double got = 0) { std::printf("  %-4s %s (%.4g)\n", ok ? "ok" : "FAIL", what, got); if (!ok) bad = 1; }
static Bank theBank;
struct Rig {
    std::unique_ptr<Engine> e{ new Engine }; float v[Count]; double beat = 0, bpm = 120; float sr; bool song = true; float yb[kBands]; Ir none; Place hp; Space hs; bool built = false;
    Rig(float fs = 44100) : sr(fs)
    {
        for (int i = 0; i < Count; ++i) v[i] = descriptor(i).def;
        for (float& b : yb) b = 1;
        e->prepare(sr); Gadgets* g = new Gadgets; for (int i = 0; i < kGadgets; ++i) g->k[i] = makeGadget(theBank.ir[0][(size_t)i], sr); e->gadgetMail.post(g); push();
    }
    void push()
    {
        e->placeMail.clean(); e->roomMail.clean(); e->set(v);
        Place p; p.cover = (int)v[kcover]; p.mic = (int)v[kmic]; p.amount = v[kcvamt]; p.size = v[kcvsize]; p.tone = v[kcvtone]; p.dist = v[kdist]; p.angle = v[kangle];
        if (!built || !(p == hp)) { e->placeMail.post(makePlace(theBank, none, yb, p, sr)); hp = p; }
        Space s; s.room = (int)v[kroom]; s.size = v[krmsize]; s.decay = v[kdecay]; s.tone = v[krmtone];
        if (!built || !(s == hs)) { e->roomMail.post(makeRoom(theBank, none, s, sr)); hs = s; }
        built = true;
    }
    Rig& set(int p, float x) { v[p] = x; push(); return *this; }
    Rig& plain() { v[ksignal] = sigClean; v[knoise] = noiNone; v[kreal] = 0; v[kvolume] = -12; push(); return *this; }
    Rig& program(const Program& p) { for (int i = 0; i < Count; ++i) v[i] = descriptor(i).def; for (auto& s : p.set) v[s.p] = s.v; push(); return *this; }
    void run(const float* l, const float* r, float* ol, float* or_, int n, int block = 128) { for (int i = 0; i < n; i += block) { const int m = std::min(block, n - i); e->process(l + i, r + i, ol + i, or_ + i, m, bpm, song, beat); beat += m / (double)sr * bpm / 60.0; } }
    Stereo play(const Stereo& s, int block = 128) { Stereo o; o.l.resize(s.l.size()); o.r.resize(s.l.size()); run(s.l.data(), s.r.data(), o.l.data(), o.r.data(), (int)s.l.size(), block); return o; }
};
static double rms(const Vec& a, size_t from = 0, size_t to = 0) { if (!to) to = a.size(); double s = 0; for (size_t i = from; i < to; ++i) s += (double)a[i] * a[i]; return std::sqrt(s / std::max<size_t>(1, to - from)); }
static double db(double x) { return 20 * std::log10(x + 1e-12); }
static double both(const Stereo& s, size_t from = 0) { return std::sqrt(0.5 * (std::pow(rms(s.l, from), 2) + std::pow(rms(s.r, from), 2))); }
static double peakOf(const Stereo& s) { double p = 0; for (float x : s.l) p = std::max(p, (double)std::fabs(x)); for (float x : s.r) p = std::max(p, (double)std::fabs(x)); return p; }
static bool finite(const Stereo& s) { for (float x : s.l) if (!std::isfinite(x)) return false; for (float x : s.r) if (!std::isfinite(x)) return false; return true; }
static Stereo sine(double hz, double sec, float a, float sr = 44100) { Stereo s; const int n = (int)(sec * sr); s.l.resize((size_t)n); for (int i = 0; i < n; ++i) s.l[(size_t)i] = a * (float)std::sin(6.283185307 * hz * i / sr); s.r = s.l; return s; }
static double tone(const Vec& a, double hz, size_t from, size_t n, double sr = 44100) { std::complex<double> z = 0; double w = 0; for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos(6.283185307 * i / n); z += h * a[from + i] * std::polar(1.0, -6.283185307 * hz * i / sr); w += h; } return 2 * std::abs(z) / w; }
static double loud(const Stereo& s, float sr = 44100)   // the ear's weighting, roughly
{
    double t = 0; for (const Vec* c : { &s.l, &s.r }) { Svf h, k; h.high(60, 0.6f, sr); k.highShelf(1500, 4, sr); for (size_t i = 0; i < c->size(); ++i) { const float y = k.tick(0, h.tick(0, (*c)[i])); if (i > (size_t)sr) t += (double)y * y; } }
    return std::sqrt(t / (2.0 * std::max<double>(1, (double)s.l.size() - sr)));
}
static const char* name(int p, int i) { static std::string s; s = descriptor(p).choices[(size_t)i]; return s.c_str(); }

static void exact()
{
    std::printf("exact\n"); const Stereo m = music(3, 44100);
    { Rig r; r.set(kpower, 0); Stereo o = r.play(m); check(o.l == m.l && o.r == m.r, "power off is the input, bit for bit"); }
    { Rig r; r.set(kmix, 0); Stereo o = r.play(m); check(o.l == m.l && o.r == m.r, "mix 0 is the input, bit for bit"); }
    { Rig a, b; for (int p = kb_motor; p < kb_bend; ++p) b.set(p, p == kb_tone ? 1.0f : 80.0f); Stereo x = a.play(m), y = b.play(m); check(x.l == y.l, "Bend off: the bends change nothing"); }
    { Rig a, b; Stereo x = a.play(m), y = b.play(m); check(x.l == y.l, "two runs are the same"); }
    { Rig a; a.play(m); a.e->restart(); a.beat = 0; Rig b; Stereo x = a.play(m), y = b.play(m); check(x.l == y.l, "a restart forgets everything"); }
    { Rig a, b; a.set(kroom, 3).set(kcover, 4); b.set(kroom, 3).set(kcover, 4); Stereo x = a.play(m, 32), y = b.play(m, 512); double e = 0; for (size_t i = 0; i < x.l.size(); ++i) e = std::max(e, (double)std::fabs(x.l[i] - y.l[i])); check(e < 0.02, "block size hardly matters (32 / 512)", e); }
    for (int g : { 1, 12, 41 })
    {   // the engine plays the impulse it was given: compare with the bank's own band powers
        double worst = 0; Rig a; a.e->keeper = false; a.plain().set(kgadget, (float)g);
        const double r1 = tone(a.play(sine(1000, 1, 0.02f)).l, 1000, 22050, 20000);
        for (int b = 6; b < 20; b += 3) { const Vec& h = theBank.ir[0][(size_t)g].c[0]; auto mag = [&](double hz) { std::complex<double> z = 0; for (size_t i = 0; i < h.size(); ++i) z += (double)h[i] * std::polar(1.0, -6.283185307 * hz * i / 44100); return std::abs(z); };
            const double hz = bandHz(b); worst = std::max(worst, std::fabs(db(tone(a.play(sine(hz, 1, 0.02f)).l, hz, 22050, 20000) / r1) - db(mag(hz) / mag(1000)))); }
        check(worst < 1.5, (std::string("follows the impulse of ") + name(kgadget, g) + ", dB").c_str(), worst);
    }
}
static void shop(int part)
{
    const Stereo m = music(5, 44100); const double in = loud(m);
    std::printf("gadgets: loudness against the input as sold / clean / volume +18 / +36, peak; third harmonic of 1 kHz at -12 dB, volume 0 / 18\n");
    for (int g = part * 12; g < (part + 1) * 12; ++g)
    {
        double q[4], pk = 0; int k = 0; bool ok = true;
        for (auto s : { std::pair<int, float>{ 0, 0.f }, { sigClean, 0.f }, { 0, 18.f }, { 0, 36.f } }) { Rig r; r.v[kgadget] = (float)g; r.v[ksignal] = (float)s.first; r.v[kvolume] = s.second; r.push(); Stereo o = r.play(m); q[k++] = db(loud(o) / in); pk = std::max(pk, peakOf(o)); ok = ok && finite(o); }
        double h[2]; k = 0; for (float vol : { 0.f, 18.f }) { Rig r; r.v[kgadget] = (float)g; r.v[ksignal] = sigClean; r.v[knoise] = noiNone; r.v[kvolume] = vol; r.push(); Stereo o = r.play(sine(1000, 1, 0.25f)); h[k++] = db(tone(o.l, 3000, 22050, 20000) / tone(o.l, 1000, 22050, 20000)); }
        std::printf("  %-18s %+5.1f %+5.1f %+5.1f %+5.1f  peak %.2f  h3 %5.0f %5.0f\n", name(kgadget, g), q[0], q[1], q[2], q[3], pk, h[0], h[1]);
        if (!ok || pk > 1.0 || q[0] < -9 || q[0] > 4) check(false, "level in reach", q[0]);
    }
}
static void places()
{
    const Stereo m = music(5, 44100); const double in = loud(m);
    std::printf("covers (100 / 50 %%), mics, distance, rooms on two gadgets: loudness against the input\n");
    auto row = [&](const char* n, std::vector<std::pair<int, float>> k) { double q[2]; int i = 0; for (int g : { 0, 25 }) { Rig r; r.v[kgadget] = (float)g; r.v[ksignal] = sigClean; for (auto& s : k) r.v[s.first] = s.second; r.push(); Stereo o = r.play(m); q[i++] = db(loud(o) / in); if (!finite(o)) check(false, "finite"); } std::printf("  %-24s %+5.1f %+5.1f\n", n, q[0], q[1]); for (double x : q) if (x < -13 || x > 4) check(false, "level in reach", x); };
    for (int c = 0; c < kCovers - 1; ++c) row(name(kcover, c), { { kcover, (float)c } });
    for (int c : { 1, 5, 18 }) row("half", { { kcover, (float)c }, { kcvamt, 50 } });
    for (int c = 1; c < kMics; ++c) row(name(kmic, c), { { kmic, (float)c } });
    for (float d : { 20.f, 50.f, 100.f }) row("distance", { { kdist, d } });
    for (int c = 1; c < kRooms - 1; ++c) { row(name(kroom, c), { { kroom, (float)c }, { krmamt, 40 } }); row("  all room", { { kroom, (float)c }, { krmamt, 100 } }); }
    row("room short", { { kroom, 14 }, { krmamt, 60 }, { kdecay, 15 } }); row("room small", { { kroom, 14 }, { krmamt, 60 }, { krmsize, 50 } });
}
static void lines()
{
    const Stereo m = music(6, 44100); const double in = loud(m);
    std::printf("signals through the smart speaker, damage 0 / 40 / 100; detuned; dropouts 100: loudness, peak\n");
    for (int s = 1; s < 14; ++s)
    {
        std::printf("  %-13s", name(ksignal, s));
        for (auto k : { std::pair<float, float>{ 0, 0 }, { 40, 0 }, { 100, 0 }, { 40, 60 }, { 40, -60 } }) { Rig r; r.v[kgadget] = 35; r.v[knoise] = noiNone; r.v[ksignal] = (float)s; r.v[kdamage] = k.first; r.v[ktuning] = k.second; r.push(); Stereo o = r.play(m); const double q = db(loud(o) / in); std::printf(" %+5.1f", q); if (!finite(o) || q < -11 || q > 5) check(false, "level in reach", q); }
        { Rig r; r.v[kgadget] = 35; r.v[knoise] = noiNone; r.v[ksignal] = (float)s; r.v[kdrops] = 100; r.push(); Stereo o = r.play(m); std::printf("  drops %+5.1f peak %.2f\n", db(loud(o) / in), peakOf(o)); }
    }
    for (auto k : { std::pair<int, float>{ krate, 30.f }, { krate, 60.f }, { kbits, 3.f }, { kbits, 6.f }, { klowcut, 60.f }, { khighcut, 40.f }, { kbattery, 50.f }, { kbattery, 100.f }, { krattle, 100.f }, { ktorn, 100.f }, { ksquash, 50.f }, { ksquash, 100.f }, { kmdrive, 100.f }, { kmove, 100.f }, { klows, 60.f }, { kspeakers, 1.f }, { kreal, 0.f }, { kreal, 200.f } })
    { Rig r; r.v[kgadget] = 25; r.v[ksignal] = sigClean; r.v[knoise] = noiNone; r.v[k.first] = k.second; r.push(); Stereo o = r.play(m); std::printf("  %-12s %5.0f %+5.1f peak %.2f\n", descriptor(k.first).name.c_str(), k.second, db(loud(o) / in), peakOf(o)); if (!finite(o)) check(false, "finite"); }
}
static void noises()
{
    std::printf("noises with no input, always on, level 40 / 100 on the smart speaker (dBFS)\n");
    Stereo q; q.l.assign(5 * 44100, 0); q.r = q.l;
    for (int k = 2; k < 12; ++k) { std::printf("  %-10s", name(knoise, k)); for (float a : { 40.f, 100.f }) { Rig r; r.v[kgadget] = 35; r.v[ksignal] = sigClean; r.v[knoise] = (float)k; r.v[kwhen] = 1; r.v[knlevel] = a; r.push(); Stereo o = r.play(q); std::printf(" %.1f (peak %.1f)", db(both(o)), db(peakOf(o))); } std::printf("\n"); }
    { Rig r; r.v[knoise] = noiHiss; r.push(); Stereo o = r.play(q); check(both(o) < 1e-5, "With Music: silent while nothing plays", both(o)); }
    double loudest = -99; int who = 0; for (int g = 0; g < kGadgets; ++g) { Rig r; r.v[kgadget] = (float)g; r.v[kwhen] = 1; r.push(); const double l = db(both(r.play(q))); if (l > loudest) { loudest = l; who = g; } } std::printf("  as sold, the loudest: %s\n", name(kgadget, who)); check(loudest < -32 && loudest > -60, "own noises stay in the background", loudest);
}
static double jump(const Vec& a, size_t from) { double j = 0; for (size_t i = from; i < a.size(); ++i) j = std::max(j, (double)std::fabs(a[i] - a[i - 1])); return j; }
static void changes()
{
    std::printf("changes on a 150 Hz tone: largest step between samples (steady one first)\n");
    const Stereo s = sine(150, 0.5, 0.25f);
    auto one = [&](const char* n, int p, std::vector<float> to) { Rig r; r.v[kgadget] = 25; r.v[ksignal] = sigClean; r.v[knoise] = noiNone; if (p == krmamt || p == kroom) r.v[kroom] = 3; r.push(); double base = jump(r.play(s).l, 2000), j = 0; for (float x : to) { r.set(p, x); Stereo o = r.play(s); j = std::max(j, jump(o.l, 1)); r.play(s); base = std::max(base, jump(r.play(s).l, 1)); } std::printf("  %-10s %.4f %.4f\n", n, base, j); check(j < 3.2 * base + 0.012, "without a click", j / base); };
    one("gadget", kgadget, { 41, 35, 13, 25 }); one("cover", kcover, { 4, 9, 0, 12 }); one("mic", kmic, { 3, 0, 8 }); one("room", kroom, { 9, 14, 1 }); one("amount", kcvamt, { 40, 90 }); one("volume", kvolume, { 12, -6 }); one("mix", kmix, { 0, 100, 40 }); one("power", kpower, { 0, 1 }); one("signal", ksignal, { 2, 6, 9, 1 }); one("room amt", krmamt, { 0, 90 }); one("output", koutput, { -12, 6 });
    { Rig r; r.v[ksurf] = 1; r.v[kevery] = 2; r.v[korder] = 2; r.v[kburst] = 0; r.v[kslotb] = 41; r.v[kslotc] = 13; r.v[kslotd] = 1; r.v[ksignal] = sigClean; r.v[knoise] = noiNone; r.push(); const Stereo m = music(4, 44100, 120); Stereo a = r.play(m); std::printf("  surf: rms by beat"); for (int b = 0; b < 8; ++b) std::printf(" %.3f", rms(a.l, (size_t)b * 22050, (size_t)(b + 1) * 22050)); std::printf("\n"); check(r.e->slotNow.load() == 3, "the fourth gadget on the last beat", r.e->slotNow.load()); r.beat = 0; Stereo b = r.play(m); double e = 0; for (size_t i = 22050; i < a.l.size(); ++i) e = std::max(e, (double)std::fabs(a.l[i] - b.l[i])); check(e < 0.2, "and the same again with the song", e); }
}
static void bent()
{
    std::printf("bends at 50 / 100: loudness, peak\n"); const Stereo m = music(6, 44100); const double in = loud(m);
    for (int p : { kb_motor, kb_water, kb_stick, kb_cross, kb_howl, kb_ring }) for (int g : { 0, 11 }) for (float a : { 50.f, 100.f }) { Rig r; r.v[kgadget] = (float)g; r.v[kb_bend] = 1; r.v[p] = a; r.v[kvolume] = 8; r.push(); Stereo o = r.play(m); std::printf("  %-10s %-12s %3.0f %+5.1f peak %.2f\n", descriptor(p).name.c_str(), name(kgadget, g), a, db(loud(o) / in), peakOf(o)); if (!finite(o)) check(false, "finite"); }
    { Rig r; r.v[kgadget] = 11; r.v[kb_bend] = 1; r.v[kb_howl] = 100; r.v[kvolume] = 36; r.push(); double p = 0; for (int i = 0; i < 12; ++i) { Stereo o = r.play(m); p = std::max(p, peakOf(o)); if (!finite(o)) p = 99; } check(p <= 1.0, "a howl for 72 s stays in bounds", p); }
}
static void bankPart(bool write)
{
    const Stereo m = music(8, 44100, 100); const double in = loud(m); std::printf("programs: loudness against the input, peak\n"); std::FILE* f = write ? std::fopen("tools/levels.json", "w") : nullptr; if (f) std::fprintf(f, "{\n"); int n = 0; const int all = (int)bank().size();
    for (const Program& p : bank()) { Rig r; r.bpm = 100; r.program(p); Stereo o = r.play(m); const double q = db(loud(o) / in); std::printf("  %-26s %+5.1f peak %.2f\n", p.name, q, peakOf(o)); if (f) std::fprintf(f, "  \"%s\": %.1f%s\n", p.name, clampf((float)(r.v[koutput] - q), -20.f, 12.f), ++n < all ? "," : ""); else if (!finite(o) || q < -3.0 || q > 2.0) check(false, "level", q); }
    if (f) { std::fprintf(f, "}\n"); std::fclose(f); }
}
static void stress()
{
    std::printf("stress: random settings, four rates\n"); Rng r; r.s = 77; double p = 0; bool ok = true; const Stereo m = music(0.4, 44100, 120, 0.8f);
    for (float fs : { 44100.f, 48000.f, 32000.f, 96000.f }) { Rig g(fs); for (int k = 0; k < 160; ++k) { for (int i = 1; i < kBent0; ++i) if (r.uni() < 0.15f && i != kpower && i != kmix && !(i >= kkl1 && i <= kkclear)) { const mpc::Param q = descriptor(i); float x = q.min + r.uni() * (q.max - q.min); if (q.kind != mpc::Param::Kind::Float) x = std::round(x); g.v[i] = x; } for (int i = kBent0; i < kLive0; ++i) { const mpc::Param q = descriptor(i); g.v[i] = i == kb_bend ? (float)(k & 1) : i == kb_tone ? (float)(k % 3) : r.uni() * q.max; } g.push(); Stereo o = g.play(m, 1 + (int)(r.uni() * 500)); ok = ok && finite(o); p = std::max(p, peakOf(o)); } }
    check(ok, "finite"); check(p <= 1.001, "never over full scale (output at 0 dB)", p);
}
static void cpu()
{
    std::printf("cpu (this computer), one core, 44.1 kHz\n"); const Stereo m = music(12, 44100);
    auto t = [&](const char* n, std::vector<std::pair<int, float>> k) { Rig r; for (auto& q : k) r.v[q.first] = q.second; r.push(); r.play(m); Stereo o; o.l.resize(m.l.size()); o.r = o.l; double worst = 0; const auto a = std::chrono::steady_clock::now(); for (size_t i = 0; i + 128 <= m.l.size(); i += 128) { const auto b = std::chrono::steady_clock::now(); r.run(&m.l[i], &m.r[i], &o.l[i], &o.r[i], 128); worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - b).count()); } const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count(); std::printf("  %-26s %.2f %%\n", n, 100 * s / 12); };
    t("default", {}); t("two speakers", { { kspeakers, 1 } }); t("cover + mic", { { kcover, 7 }, { kmic, 3 } }); t("arena", { { kroom, 14 } }); t("everything, two", { { kspeakers, 1 }, { kcover, 7 }, { kcvsize, 200 }, { kmic, 8 }, { kroom, 14 }, { ksignal, 5 }, { knoise, 11 }, { ksquash, 50 }, { kmove, 50 }, { klows, 50 }, { krattle, 50 }, { ktorn, 50 } }); t("MP3, two", { { kspeakers, 1 }, { ksignal, 12 } }); t("off", { { kpower, 0 } });
    const auto a = std::chrono::steady_clock::now(); { Rig r; } std::printf("  all gadgets made ready: %.0f ms\n", 1000 * std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
    { const auto b = std::chrono::steady_clock::now(); Ir n; float yb[kBands] = { 1 }; Place p; p.cover = 7; p.size = 200; p.mic = 8; p.dist = 50; delete makePlace(theBank, n, yb, p, 44100); std::printf("  largest cover: %.0f ms\n", 1000 * std::chrono::duration<double>(std::chrono::steady_clock::now() - b).count()); }
}
int main(int c, char** v)
{
    const std::string w = c > 1 ? v[1] : "exact";
    if (!theBank.load("Content/pawnz.irs")) { std::printf("no Content/pawnz.irs\n"); return 1; }
    if (w == "exact") exact(); for (int k = 0; k < 4; ++k) if (w == "shop" + std::to_string(k)) shop(k); if (w == "places") places(); if (w == "lines") lines(); if (w == "noises") noises(); if (w == "changes") changes(); if (w == "bent") bent(); if (w == "bank") bankPart(false); if (w == "level") bankPart(true); if (w == "stress") stress(); if (w == "cpu") cpu();
    return bad;
}
