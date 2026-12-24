// pz_engine.h - Pawnz on the audio thread. SPDX-License-Identifier: MIT. Copyright (c) 2026 GreasyCratez
//
//   in -> one loudspeaker or two -> (stuck, crossed: BENT) -> the line, call, radio or codec -> noises in the wire
//      -> the gadget's small amplifier and cone at twice the rate: sag, dead zone, breakup, rattle, torn paper
//      -> the gadget's impulse response -> hand movement -> noises in the air
//      -> cover and microphone (one impulse) -> microphone drive -> the room (two channels)
//      -> squash, low, high, width -> level keeper -> soft stop -> lows kept from the dry sound -> mix -> output
//
// Impulses come from the worker through Mail: it puts one in, the audio thread takes it when nothing is being faded and
// puts the old one back to be deleted. SURF changes gadgets inside a set that is already here, so it is exact.

#pragma once

#include "pz_ir.h"
#include "pz_params.h"
#include "pz_signal.h"
#include <atomic>

namespace pz {

template <class T> struct Mail
{
    std::atomic<T*> in{ nullptr }, out{ nullptr };
    ~Mail() { delete in.load(); delete out.load(); }
    void post(T* t) { delete in.exchange(t, std::memory_order_acq_rel); }     // worker
    void clean() { delete out.exchange(nullptr, std::memory_order_acq_rel); } // worker
    bool full() const { return out.load(std::memory_order_acquire) != nullptr; }
    T* take() { return full() ? nullptr : in.exchange(nullptr, std::memory_order_acq_rel); }  // audio
    void give(T* t) { if (t) out.store(t, std::memory_order_release); }
};
struct Gadgets { Kernel* k[kGadgets] = {}; ~Gadgets() { for (Kernel* q : k) delete q; } };

class Engine
{
public:
    Mail<Gadgets> gadgetMail; Mail<Kernel> yourMail, placeMail, roomMail;
    std::atomic<float> meter{ 0 };
    std::atomic<int> gadgetNow{ 0 }, slotNow{ 0 };
    std::atomic<bool> loaded{ false };
    float keepNow() const { return keep; }
    float quickNow() const { return quick; }
    bool keeper = true;                                                // (off only in the probe)

    ~Engine() { drop(); }
    void drop() { delete set_; set_ = nullptr; for (Kernel** k : { &your_, &place_, &room_, &placeOld_, &roomOld_, &yourOld_ }) { delete *k; *k = nullptr; } }

    void prepare(float fs)
    {
        sr = fs; line.setup(fs); nzWire.setup(fs); nzAir.setup(fs);
        for (int c = 0; c < 2; ++c) { gconv[c].setup(kGadgetParts); pconv[c].setup(kPlaceParts); }
        rconv.setup(kRoomParts);
        drop(); loaded = false;
        howlLine.assign(8192, 0.0f); stick[0].assign(kStick, 0.0f); stick[1].assign(kStick, 0.0f); hand[0].assign(1024, 0.0f); hand[1].assign(1024, 0.0f); preD.assign(16384, 0.0f);
        restart();
    }
    void restart()
    {
        line.clear(); nzWire.clear(); nzAir.clear();
        for (int c = 0; c < 2; ++c) { gconv[c].clear(); pconv[c].clear(); }
        rconv.clear();
        for (Svf* f : { &rattleF, &waterF, &lowF, &highF, &dryLow, &wetHigh }) f->clear();
        up.clear(); down.clear();
        for (auto* v : { &howlLine, &stick[0], &stick[1], &hand[0], &hand[1], &preD }) std::fill(v->begin(), v->end(), 0.0f);
        for (int c = 0; c < 2; ++c) lo_[c] = env_[c] = load_[c] = rat_[c] = dcx_[c] = dcy_[c] = 0;
        rng.s = 0xBEEF01u; moveW[0] = moveW[1] = moveW[2] = Wander(); clock = 0; hw = sw = 0; pw = 0; gateEnv = 0; keepIn = keepOut = keepInK = keepOutK = quickIn = quickOut = heldIn = age = 0; quick = 1; both_[0] = both_[1] = both_[2] = 0; even = 1; keep = 1; comp = 0; compG = compS = 1; first = true; for (float& z : ear) z = 0; crossPh = 0; stickW = stuckAt = 0; waterW = Wander(); handD[0] = 0; handG[0] = 1; rm_ = nz_ = 0; stuckLeft = 0; ringPh = ringT = motor = 0; burst = 0; lastStep = -1; manual = 0; roomOn = false; mk = 1; pow_ = pTo.power;
    }

    void set(const float* v)
    {
        P& p = pTo;
        if ((int)v[kgadget] != p.gadget) manual = 0;
        if (v[kknext] >= 0.5f && !nextDown) manual = (manual + 1) & 3;
        nextDown = v[kknext] >= 0.5f;
        p.gadget = (int)std::lround(v[kgadget]); p.slot[0] = p.gadget; p.slot[1] = (int)std::lround(v[kslotb]); p.slot[2] = (int)std::lround(v[kslotc]); p.slot[3] = (int)std::lround(v[kslotd]);
        p.out = dbGain(v[koutput]); p.volume = v[kvolume]; p.real = v[kreal] * 0.01f; p.mix = v[kmix] * 0.01f;
        p.signal = (int)std::lround(v[ksignal]);
        sig.damage = v[kdamage] * 0.01f; sig.drops = v[kdrops] * 0.01f; sig.tuning = v[ktuning] * 0.01f; sig.low = v[klowcut] * 0.01f; sig.high = v[khighcut] * 0.01f; sig.rate = v[krate] * 0.01f; sig.bits = v[kbits];
        p.noise = (int)std::lround(v[knoise]); p.nlevel = v[knlevel] * 0.01f; p.ntone = v[kntone] * 0.01f; p.always = v[kwhen] >= 0.5f;
        p.battery = v[kbattery] * 0.01f; p.rattle = v[krattle] * 0.01f; p.torn = v[ktorn] * 0.01f; p.mdrive = v[kmdrive] * 0.01f;
        p.room = (int)std::lround(v[kroom]); p.rmamt = p.room ? v[krmamt] * 0.01f : 0.0f; p.pre = v[kpre]; p.rmwidth = v[krmwidth] * 0.01f; p.move = v[kmove] * 0.01f;
        p.surf = v[ksurf] >= 0.5f; p.every = (int)std::lround(v[kevery]); p.order = (int)std::lround(v[korder]); p.burst = v[kburst] * 0.01f; p.chance = v[kchance] * 0.01f;
        p.squash = v[ksquash] * 0.01f; p.low = v[klow]; p.high = v[khigh]; p.width = v[kwidth] * 0.01f; p.two = v[kspeakers] >= 0.5f; p.lows = v[klows] * 0.01f;
        p.power = v[kpower] >= 0.5f ? 1.0f : 0.0f;
        const bool b = v[kb_bend] >= 0.5f;
        p.motor = b ? v[kb_motor] * 0.01f : 0; p.water = b ? v[kb_water] * 0.01f : 0; p.stick = b ? v[kb_stick] * 0.01f : 0; p.cross = b ? v[kb_cross] * 0.01f : 0;
        p.howl = b ? v[kb_howl] * 0.01f : 0; p.ring = b ? v[kb_ring] * 0.01f : 0; p.ringer = (int)std::lround(v[kb_tone]);
    }

    void process(const float* inL, const float* inR, float* outL, float* outR, int frames, double bpm, bool playing, double ppq)
    {
        collect();
        if (first) { pow_ = pTo.power; mix_ = pTo.mix; out_ = pTo.out; }
        float peak = 0;
        const double beat = bpm / 60.0 / sr;
        for (int at = 0; at < frames; at += kChunk)
        {
            const int n = std::min(kChunk, frames - at);
            if (playing) clock = ppq + beat * at;
            float dl[kChunk], dr[kChunk], l[kChunk], r[kChunk];
            std::memcpy(dl, inL + at, sizeof(float) * (size_t)n); std::memcpy(dr, inR + at, sizeof(float) * (size_t)n);
            for (int i = 0; i < n; ++i) { if (!std::isfinite(dl[i])) dl[i] = 0; if (!std::isfinite(dr[i])) dr[i] = 0; }
            std::memcpy(l, dl, sizeof l); std::memcpy(r, dr, sizeof r);
            const bool asleep = pow_ <= 0.0f && pTo.power <= 0.0f && !first;
            if (asleep) slept = true;
            else { if (slept) { slept = false; const float w = pow_; const double c = clock; const int m = manual; restart(); pow_ = w; clock = c; manual = m; first = false; } chunk(l, r, n, clock, bpm); }
            // mix and output
            const float dt = 1.0f / (float)n, m0 = mix_, o0 = out_, w0 = pow_;
            const float k = first ? 1.0f : coefMs(12, sr, (float)n);
            mix_ += (pTo.mix - mix_) * k; if (std::fabs(mix_ - pTo.mix) < 1e-4f) mix_ = pTo.mix;
            out_ += (pTo.out - out_) * k; if (std::fabs(out_ - pTo.out) < 1e-5f) out_ = pTo.out;
            pow_ += (pTo.power - pow_) * k; if (std::fabs(pow_ - pTo.power) < 1e-3f) pow_ = pTo.power;
            first = false;
            // where dry and wet are alike they add up to more than either: take that back
            const float e0 = even;
            if (mix_ > 0.0f && mix_ < 1.0f)
            {
                float dd = 0, ww = 0, dw = 0;
                for (int i = 0; i < n; ++i) { dd += dl[i] * dl[i] + dr[i] * dr[i]; ww += l[i] * l[i] + r[i] * r[i]; dw += dl[i] * l[i] + dr[i] * r[i]; }
                const float q = std::min(1.0f, (float)n / (0.15f * sr)), c = std::cos(1.57079633f * mix_), s = std::sin(1.57079633f * mix_);
                both_[0] += (dd - both_[0]) * q; both_[1] += (ww - both_[1]) * q; both_[2] += (dw - both_[2]) * q;
                const float apart = c * c * both_[0] + s * s * both_[1], sum = apart + 2.0f * c * s * both_[2];
                if (apart > 1e-7f) even += (clampf(std::sqrt(apart / std::max(sum, 1e-9f)), 0.7f, 1.0f) - even) * q;
            }
            else even = 1;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)(i + 1) * dt, w = lerpf(w0, pow_, t), m = lerpf(m0, mix_, t) * w, o = lerpf(1.0f, lerpf(o0, out_, t), w);
                float a = dl[i], b = dr[i];
                if (m >= 1.0f) { a = l[i]; b = r[i]; }
                else if (m > 0.0f)
                {
                    const float c = std::cos(1.57079633f * m) * lerpf(1.0f, lerpf(e0, even, t), w), q = std::sin(1.57079633f * m) * lerpf(1.0f, lerpf(e0, even, t), w);
                    a = stop(a * c + l[i] * q); b = stop(b * c + r[i] * q);
                }
                outL[at + i] = a * o; outR[at + i] = b * o;
                peak = std::max(peak, std::max(std::fabs(a * o), std::fabs(b * o)));
            }
            clock += beat * n;
        }
        const float m = meter.load(std::memory_order_relaxed);
        meter.store(std::max(peak, m * std::exp(-(float)frames / (0.25f * sr))), std::memory_order_relaxed);
    }

private:
    struct P
    {
        int gadget = 0, slot[4] = {}, signal = 0, noise = 0, room = 0, every = 2, order = 0, ringer = 0;
        float out = 1, volume = 0, real = 1, mix = 1, nlevel = 0.4f, ntone = 0, battery = 0, rattle = 0, torn = 0, mdrive = 0, rmamt = 0, pre = 0, rmwidth = 1, move = 0, burst = 0, chance = 0,
              squash = 0, low = 0, high = 0, width = 1, lows = 0, power = 1, motor = 0, water = 0, stick = 0, cross = 0, howl = 0, ring = 0;
        bool always = false, surf = false, two = false;
    } pTo;
    static constexpr int kStick = 32768;
    float sr = 48000;
    SigSet sig;
    Line line; NoiseBox nzWire, nzAir;
    Conv gconv[2], pconv[2], rconv;
    Gadgets* set_ = nullptr; Kernel *your_ = nullptr, *place_ = nullptr, *room_ = nullptr;
    Halfband up, down;
    Svf rattleF, waterF, lowF, highF, dryLow, wetHigh;
    Rng rng; Wander moveW[3], waterW;
    std::vector<float> howlLine, stick[2], hand[2], preD;
    float lo_[2] = {}, env_[2] = {}, load_[2] = {}, rat_[2] = {}, dcx_[2] = {}, dcy_[2] = {};
    float mix_ = 1, out_ = 1, pow_ = 1, gateEnv = 0, keepIn = 0, keepOut = 0, keepInK = 0, keepOutK = 0, quickIn = 0, quickOut = 0, heldIn = 0, quick = 1, age = 0, both_[3] = {}, even = 1, keep = 1, comp = 0, mk = 1, burst = 0, ringPh = 0, ringT = 0, motor = 0, G_ = 1, handD[2] = {}, handG[2] = { 1, 1 }, rm_ = 0, nz_ = 0;
    float lastLow = 99, lastHigh = 99, lastLows = -1, lastRat = -1;
    double clock = 0;
    long long lastStep = -1;
    int hw = 0, sw = 0, pw = 0, stuckLen = 0, stuckLeft = 0, stuckFrom = 0, manual = 0, seenGadget = -1, seenSignal = -1;
    bool first = true, nextDown = false, roomOn = false, slept = false;

    void collect()
    {
        if (!gadgetMail.full()) if (Gadgets* g = gadgetMail.take())
        {
            for (Conv& c : gconv) c.hard(nullptr);
            gadgetMail.give(set_); set_ = g; seenGadget = -1; loaded.store(true, std::memory_order_release);
        }
        exchange(placeMail, place_, placeOld_, pconv, 2, 256);
        exchange(roomMail, room_, roomOld_, &rconv, 1, 512);
        // the player's own gadget
        if (yourOld_) { if (!uses(yourOld_)) { if (!yourMail.full()) { yourMail.give(yourOld_); yourOld_ = nullptr; } } }
        else if (Kernel* k = yourMail.take()) { yourOld_ = your_; your_ = k; seenGadget = -1; }
    }
    Kernel *placeOld_ = nullptr, *roomOld_ = nullptr, *yourOld_ = nullptr;
    bool uses(const Kernel* k) const { for (const Conv& c : gconv) if (c.now() == k || c.old() == k) return true; return false; }
    void exchange(Mail<Kernel>& m, Kernel*& now, Kernel*& old, Conv* c, int count, int len)
    {
        for (int i = 0; i < count; ++i) if (c[i].busy()) return;
        if (old) { if (m.full()) return; m.give(old); old = nullptr; }
        if (Kernel* k = m.take()) { for (int i = 0; i < count; ++i) c[i].to(k, len); old = now; now = k; }
    }

    static uint32_t dice(long long k, uint32_t salt) { return hash32((uint32_t)k * 2654435761u + salt); }
    int slotAt(double beat)
    {
        static const float len[7] = { 0.25f, 0.5f, 1, 2, 4, 8, 16 };
        long long k = (long long)std::floor(beat / len[pTo.every] + 1e-6);
        if (k != lastStep) { if (lastStep >= 0) burst = 1; lastStep = k; }
        for (int i = 0; i < 12 && k > 0 && (float)(dice(k, 77) & 1023) < pTo.chance * 1024.0f * 0.95f; ++i) --k;
        const long long q = k < 0 ? 0 : k;
        switch (pTo.order)
        {
            case 0: return (int)(q & 1);
            case 1: return (int)(q % 3);
            case 2: return (int)(q & 3);
            case 3: { const int j = (int)(q % 6); return j < 4 ? j : 6 - j; }
            case 4: return (int)(dice(q, 5) >> 30);
            default: return (q & 1) ? 1 + (int)((dice(q, 9) >> 8) % 3) : 0;
        }
    }

    void chunk(float* l, float* r, int n, double beat, double bpm)
    {
        const P& p = pTo;
        const float dt = (float)n / sr, inv = 1.0f / (float)n;
        const bool two = p.two;
        // ---- which gadget
        const int s = p.surf ? slotAt(beat) : manual;
        if (!p.surf) lastStep = -1;
        const int gad = clampi(p.slot[s], 0, kGadgets - 1);
        const Gadget& g = kShop[gad];
        slotNow.store(s, std::memory_order_relaxed); gadgetNow.store(gad, std::memory_order_relaxed);
        const Kernel* k = gad == kGadgets - 1 && your_ ? your_ : set_ ? set_->k[gad] : nullptr;
        for (Conv& c : gconv) if (!c.busy() && c.now() != k) c.to(k, 96);
        float dryE = 0;
        for (int i = 0; i < n; ++i) dryE += l[i] * l[i] + r[i] * r[i];
        dryE /= (float)n;
        float dryK = 0; const float dryW = heard(l, r, n, ear, dryK);
        float dlow[2][kChunk];
        if (p.lows > 0.005f)
        {
            if (p.lows != lastLows) { const float hz = 40.0f * std::pow(8.0f, p.lows); dryLow.low(hz, 0.5f, sr); wetHigh.high(hz, 0.5f, sr); lastLows = p.lows; }
            std::memcpy(dlow[0], l, sizeof(float) * (size_t)n); std::memcpy(dlow[1], r, sizeof(float) * (size_t)n); dryLow.run(dlow[0], dlow[1], n);
        }
        if (!two) for (int i = 0; i < n; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]);
        const int sides = two ? 2 : 1;
        float* x[2] = { l, r };
        if (p.stick > 0) stuck(x, sides, n, dt);
        if (p.cross > 0) crossed(x, sides, n, g);
        // ---- the line
        SigSet q = sig; q.type = p.signal == sigAsSold ? g.signal : p.signal;
        line.run(l, r, two, n, q);
        // ---- noise
        gateEnv = std::max(dryE, gateEnv * std::exp(-dt / 0.12f));
        const float open = p.always ? 1.0f : smooth01((10.0f * std::log10(gateEnv + 1e-12f) + 66.0f) / 14.0f);
        const int nk = p.noise == noiAsSold ? g.noise : p.noise;
        const float nl = p.nlevel < 0.005f || nk == noiNone ? 0.0f : dbGain((p.noise == noiAsSold ? g.noiseDb + 6.0f + 8.0f * (p.real - 1.0f) : -40.0f) + 40.0f * (p.nlevel - 0.4f) * (p.nlevel > 0.4f ? 1.1f : 1.0f)) * open * (nk == noiCrackle || nk == noiVinyl ? 2.5f : 1.6f);
        float nz[kChunk] = {}, air[kChunk] = {};
        const float n0 = nz_; nz_ += (nl - nz_) * std::min(1.0f, dt * 60.0f);
        if (nz_ > 1e-6f)
        {
            const bool out = NoiseBox::outside(nk);
            (out ? nzAir : nzWire).run(nk, out ? air : nz, n, p.ntone);
            float* o = out ? air : nz;
            for (int i = 0; i < n; ++i) o[i] *= lerpf(n0, nz_, (float)i * inv);
        }
        if (burst > 0.001f) { const float a = p.burst * 0.35f, d = std::exp(-1.0f / (0.035f * sr)); if (p.surf && a > 0) for (int i = 0; i < n; ++i) { nz[i] += a * burst * rng.bi(); burst *= d; } else burst = 0; }
        if (p.ring > 0) ringer(nz, n, beat, bpm);
        // ---- amplifier and cone
        amp(x, sides, n, g, nz);
        // ---- the gadget itself
        const Kernel* pk = place_;
        const float mkTo = pk && !pk->makeup.empty() ? pk->makeup[(size_t)gad] : 1.0f, m0 = mk;
        mk += (mkTo - mk) * std::min(1.0f, dt * 90.0f);
        for (int c = 0; c < sides; ++c)
        {
            float y[kChunk]; gconv[c].run(x[c], y, nullptr, n);
            if (p.howl > 0 && c == 0) for (int i = 0; i < n; ++i) howlLine[(size_t)((hw + i) & 8191)] = y[i];
            std::memcpy(x[c], y, sizeof(float) * (size_t)n);
        }
        hw = (hw + n) & 8191;
        if (p.water > 0) water(x, sides, n, dt);
        // ---- in the hand
        float pan = 0;
        if (p.move > 0.003f || handD[0] > 0.01f) moving(x, sides, n, dt, pan);
        for (int c = 0; c < sides; ++c)
        {
            for (int i = 0; i < n; ++i) x[c][i] += air[i];
            float y[kChunk]; pconv[c].run(x[c], y, nullptr, n);
            if (place_) std::memcpy(x[c], y, sizeof(float) * (size_t)n);
            for (int i = 0; i < n; ++i) x[c][i] *= lerpf(m0, mk, (float)i * inv);
        }
        if (p.mdrive > 0.003f) { const float g1 = 1.0f + 14.0f * p.mdrive * p.mdrive, g2 = 1.0f / std::pow(g1, 0.7f), b = 0.22f * p.mdrive, b2 = softTanh(b); for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) x[c][i] = (softTanh(x[c][i] * g1 + b) - b2) * g2; }
        if (!two) std::memcpy(r, l, sizeof(float) * (size_t)n);
        roomStage(l, r, n);
        if (pan != 0) for (int i = 0; i < n; ++i) { l[i] *= 1.0f - std::max(0.0f, pan); r[i] *= 1.0f + std::min(0.0f, pan); }
        // ---- shape
        if (p.squash > 0.003f) squash(l, r, n);
        if (std::fabs(p.low) > 0.05f) { if (p.low != lastLow) { lowF.bell(140, 0.6f, p.low, sr); lastLow = p.low; } lowF.run(l, r, n); }
        if (std::fabs(p.high) > 0.05f) { if (p.high != lastHigh) { highF.highShelf(3200, p.high, sr); lastHigh = p.high; } highF.run(l, r, n); }
        if (std::fabs(p.width - 1.0f) > 0.003f) for (int i = 0; i < n; ++i) { const float m = 0.5f * (l[i] + r[i]), d = 0.5f * (l[i] - r[i]) * p.width; l[i] = m + d; r[i] = m - d; }
        if (p.lows > 0.005f) wetHigh.run(l, r, n);
        // ---- the level keeper: slowly brings the wet sound to the loudness of what came in, so that Mix never makes it louder.
        // Two ears: one hears the bass like a loudness meter, one hardly at all; small speakers are judged between them.
        float wetK = 0;
        const float wetE = heard(l, r, n, ear + 6, wetK);
        if (p.signal != seenSignal) { seenSignal = p.signal; age = 0; }                 // another line: find its level quickly
        if (dryW > 1e-7f) age += dt;
        const float ck = std::min(1.0f, dt / std::min(0.35f, 0.02f + age * 0.5f));      // quick at first, then calm
        keepIn += (dryW - keepIn) * ck; keepOut += (wetE - keepOut) * ck; keepInK += (dryK - keepInK) * ck; keepOutK += (wetK - keepOutK) * ck;
        float want = keep;
        if (!keeper) want = 1.0f;
        else if (keepOut > 1e-7f && keepIn > 1e-7f)
        {
            const float byK = keepInK / keepOutK, byEar = keepIn / keepOut;
            want = clampf(std::sqrt(0.92f * std::min(byK, std::sqrt(byK * byEar))), 0.05f, 4.0f);
        }
        // and a quicker one for single notes a housing booms on: a tail may ring on, a note may not jump out
        const float cq = std::min(1.0f, dt / 0.22f);
        quickIn += (dryK - quickIn) * cq; quickOut += (wetK - quickOut) * cq;
        heldIn = std::max(quickIn, heldIn * (1.0f - std::min(1.0f, dt / 0.9f)));
        const float now = quickOut * keep * keep, calm = keeper && now > 0.88f * heldIn && heldIn > 1e-7f ? std::max(0.12f, std::sqrt(0.88f * heldIn / now)) : 1.0f;
        const float q0 = quick;
        quick += (calm - quick) * std::min(1.0f, dt / (calm < quick ? 0.02f : 1.60f));
        const float k0 = keep;
        keep += (want - keep) * std::min(1.0f, dt / std::min(0.25f, 0.02f + age * 0.4f));
        for (int i = 0; i < n; ++i)
        {
            const float kg = lerpf(k0 * q0, keep * quick, (float)i * inv);
            float a = l[i] * kg, b = r[i] * kg;
            if (p.lows > 0.005f) { a = dlow[0][i] - a; b = dlow[1][i] - b; }
            l[i] = stop(a); r[i] = stop(b);
        }
    }
    float ear[12] = {};
    // energy with the bass counted less, as the ear does; k: the same as a loudness meter weighs it (highs up 4 dB)
    float heard(const float* l, const float* r, int n, float* z, float& k) const
    {
        const float c = coefHz(260.0f, sr), h = coefHz(1500.0f, sr), d = coefHz(45.0f, sr); float e = 0, q = 0;
        for (int i = 0; i < n; ++i)
        {
            z[0] += (l[i] - z[0]) * c; z[1] += (r[i] - z[1]) * c; z[2] += (l[i] - z[2]) * h; z[3] += (r[i] - z[3]) * h;
            z[4] += (l[i] - z[4]) * d; z[5] += (r[i] - z[5]) * d;
            const float a = l[i] - 0.7f * z[0], b = r[i] - 0.7f * z[1], u = 1.58f * l[i] - 0.58f * z[2] - z[4], v = 1.58f * r[i] - 0.58f * z[3] - z[5];
            e += a * a + b * b; q += u * u + v * v;
        }
        for (int i = 0; i < 6; ++i) z[i] = flush(z[i]);
        k = q / (float)n;
        return e / (float)n;
    }
    static float stop(float v) { if (!std::isfinite(v)) return 0; const float a = std::fabs(v); if (a <= 0.7f) return v; const float t = (a - 0.7f) / 0.25f, y = 0.7f + 0.25f * std::min(1.0f, softTanh(t)); return v < 0 ? -y : y; }
    static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

    void amp(float** x, int sides, int n, const Gadget& g, const float* nz)
    {
        const P& p = pTo;
        const float tough = g.tough - 7.0f * (p.real - 1.0f), Gto = dbGain(clampf(p.volume + 7.0f - tough, -24.0f, 54.0f)), G0 = first ? Gto : G_;
        G_ = Gto;
        const float un = 0.75f * g.uneven * p.real, bias = 0.55f * un, b0 = softTanh(bias), c1 = coefHz(g.deep, sr), im = 0.25f * un + 0.3f * p.torn;
        const float V = 1.0f - 0.55f * p.battery, dz = 0.10f * p.battery * p.battery + 0.012f * p.battery, post = 1.0f / Gto + 0.12f, post0 = 1.0f / G0 + 0.12f;
        const float rat = p.rattle + 0.10f * std::max(0.0f, p.real - 1.0f), rd = std::exp(-1.0f / (0.012f * sr)), mb = p.motor;
        const float hd = 0.004f * sr + 160.0f * p.howl, inv = 1.0f / (float)n;
        if (rat > 0.003f && g.rattle != lastRat) { rattleF.band(g.rattle, 2.6f, sr); lastRat = g.rattle; }
        for (int c = 0; c < sides; ++c)
        {
            float a[kChunk], e[kChunk], o[kChunk], rb[kChunk];
            for (int i = 0; i < n; ++i)
            {
                const float t = (float)i * inv, G = lerpf(G0, Gto, t);
                float v = x[c][i] + nz[i];
                if (p.howl > 0) { const float h = howlLine[(size_t)((hw + i - (int)hd - n) & 8191)]; v += p.howl * p.howl * 1.3f * clampf(h, -1.0f, 1.0f); }
                v *= G;
                // the cone moves too far for low notes, and takes the high ones with it
                lo_[c] += (v - lo_[c]) * c1;
                const float low = lo_[c], high = v - low, lim = 1.15f, ls = lim * softTanh(low / lim);
                v = ls + high * (1.0f - im * std::min(1.0f, ls * ls));
                rat_[c] = std::max(rat_[c] * rd, std::fabs(ls) - 0.22f);
                rb[i] = rat > 0.003f ? rat * 1.6f * std::max(0.0f, rat_[c]) * rng.bi() : 0.0f;
                if (p.torn > 0 && v > 0.25f) v += p.torn * (v - 0.25f) * (0.9f * rng.bi() - 0.55f);
                if (dz > 0) v = v > dz ? v - dz : v < -dz ? v + dz : v * 0.1f;
                a[i] = v;
            }
            // sag: the load pulls the supply down
            float ld = 0; for (int i = 0; i < n; ++i) ld += std::fabs(a[i]);
            load_[c] += (std::min(1.5f, ld * inv) - load_[c]) * coefMs(45, sr, (float)n);
            float sup = V * (1.0f - 0.45f * p.battery * std::min(1.0f, load_[c]));
            if (mb > 0 && c == 0) { motor += (float)n / sr * (3.0f + 15.0f * std::min(1.0f, load_[0])) ; motor -= std::floor(motor); }
            if (mb > 0) sup *= 1.0f - mb * 0.96f * smooth01((motor < 0.55f ? motor / 0.55f : (1.0f - motor) / 0.45f) * 1.6f - 0.3f);
            sup = std::max(0.03f, sup);
            up.up(c, a, e, o, n);
            const float is = 1.0f / sup;
            for (int i = 0; i < n; ++i) { e[i] = sup * (softTanh(e[i] * is + bias) - b0); o[i] = sup * (softTanh(o[i] * is + bias) - b0); }
            down.down(c, e, o, x[c], n);
            for (int i = 0; i < n; ++i)
            {
                float v = x[c][i];
                if (rat > 0.003f) v += rattleF.tick(c, rb[i]);
                const float q = v - dcx_[c] + 0.9975f * dcy_[c]; dcx_[c] = v; dcy_[c] = q;
                x[c][i] = q * lerpf(post0, post, (float)i * inv);
            }
            dcy_[c] = flush(dcy_[c]); lo_[c] = flush(lo_[c]);
        }
    }
    void moving(float** x, int sides, int n, float dt, float& pan)
    {
        const float m = pTo.move, a = moveW[0].step(rng, 0.9f + 1.2f * m, dt), b = moveW[1].step(rng, 0.6f, dt), c2 = moveW[2].step(rng, 1.7f, dt);
        const float d = m * (0.0011f * (1.0f + a) + 0.0002f * c2) * sr, g = dbGain(-3.5f * m * (1.0f + b));
        const float d0 = handD[0], g0 = handG[0];
        handD[0] = std::max(0.0f, d); handG[0] = g; pan = 0.5f * m * a;
        for (int c = 0; c < sides; ++c)
            for (int i = 0; i < n; ++i)
            {
                std::vector<float>& h = hand[c]; h[(size_t)((sw + i) & 1023)] = x[c][i];
                const float t = (float)i / (float)n, q = lerpf(d0, handD[0], t); const int j = (int)q; const float f = q - (float)j;
                const float u = h[(size_t)((sw + i - j) & 1023)], v = h[(size_t)((sw + i - j - 1) & 1023)];
                x[c][i] = (u + (v - u) * f) * lerpf(g0, g, t);
            }
        sw = (sw + n) & 1023;
    }
    void roomStage(float* l, float* r, int n)
    {
        const float to = pTo.rmamt, r0 = rm_;
        rm_ += (to - rm_) * coefMs(20, sr, (float)n); if (std::fabs(rm_ - to) < 1e-4f) rm_ = to;
        if (rm_ <= 0 && r0 <= 0) { roomOn = false; return; }
        if (!roomOn) { rconv.clear(); std::fill(preD.begin(), preD.end(), 0.0f); roomOn = true; }
        float in[kChunk], a[kChunk], b[kChunk];
        const int d = std::min(16000, (int)(pTo.pre * 0.001f * sr));
        for (int i = 0; i < n; ++i) { preD[(size_t)((pw + i) & 16383)] = 0.5f * (l[i] + r[i]); in[i] = preD[(size_t)((pw + i - d) & 16383)]; }
        pw = (pw + n) & 16383;
        rconv.run(in, a, b, n);
        const float w = pTo.rmwidth;
        for (int i = 0; i < n; ++i)
        {
            const float t = lerpf(r0, rm_, (float)i / (float)n), dg = std::sqrt(1.0f - t * t * 0.999f), m = 0.5f * (a[i] + b[i]), s = 0.5f * (a[i] - b[i]) * w;
            l[i] = l[i] * dg + t * (m + s); r[i] = r[i] * dg + t * (m - s);
        }
    }
    void squash(float* l, float* r, int n)
    {
        const float q = pTo.squash, thr = -14.0f - 26.0f * q, ratio = 1.0f - 1.0f / (1.5f + 10.0f * q), at = coefMs(3.0f, sr), rl = coefMs(140.0f - 80.0f * q, sr), up2 = dbGain((13.0f + 9.0f * q) * q);
        for (int i = 0; i < n; ++i)
        {
            const float e = std::max(l[i] * l[i], r[i] * r[i]);
            comp += (e - comp) * (e > comp ? at : rl);
            if ((i & 7) == 0) { const float db = 10.0f * std::log10(comp + 1e-10f); compG = dbGain(-std::max(0.0f, db - thr) * ratio) * up2; }
            compS += (compG - compS) * 0.05f;
            l[i] *= compS; r[i] *= compS;
        }
    }
    float compG = 1, compS = 1;

    // ---- BENT ----
    void stuck(float** x, int sides, int n, float dt)
    {
        for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) stick[c][(size_t)((stickW + i) & (kStick - 1))] = x[c][i];
        if (stuckLeft <= 0 && rng.uni() < dt * (0.25f + 3.5f * pTo.stick * pTo.stick)) { stuckLen = (int)((0.025f + 0.2f * rng.uni() * rng.uni()) * sr); stuckLeft = stuckLen * (2 + (int)(rng.uni() * (2.0f + 7.0f * pTo.stick))); stuckFrom = stickW - stuckLen; stuckAt = 0; }
        for (int i = 0; i < n && stuckLeft > 0; ++i, --stuckLeft)
        {
            const float edge = std::min(1.0f, (float)std::min(stuckAt, stuckLen - stuckAt) / 48.0f);
            for (int c = 0; c < sides; ++c) x[c][i] = stick[c][(size_t)((stuckFrom + stuckAt) & (kStick - 1))] * edge;
            if (++stuckAt >= stuckLen) stuckAt = 0;
        }
        stickW = (stickW + n) & (kStick - 1);
    }
    int stickW = 0, stuckAt = 0;
    void crossed(float** x, int sides, int n, const Gadget& g)
    {
        const float a = pTo.cross;
        for (int i = 0; i < n; ++i)
        {
            const float e = std::fabs(x[0][i]); env_[0] += (e - env_[0]) * (e > env_[0] ? 0.02f : 0.0006f);
            crossPh += (g.rattle * (0.12f + 0.9f * a) * (0.6f + 1.8f * std::min(1.0f, env_[0]))) / sr; crossPh -= std::floor(crossPh);
            const float o = crossPh < 0.5f ? 1.0f : -1.0f;
            for (int c = 0; c < sides; ++c) x[c][i] = lerpf(x[c][i], x[c][i] * o, std::min(1.0f, 1.3f * a)) + a * 0.10f * o * std::min(1.0f, 4.0f * env_[0]);
        }
    }
    float crossPh = 0;
    void ringer(float* nz, int n, double beat, double bpm)
    {
        // rings for the first beat and a half of every other bar
        const double b = beat - std::floor(beat / 8.0) * 8.0; (void)bpm;
        const bool on = b < 1.5 && (b < 0.65 || b > 0.85);
        const float a = pTo.ring * pTo.ring * 0.5f;
        for (int i = 0; i < n; ++i)
        {
            ringT += ((on ? 1.0f : 0.0f) - ringT) * (on ? 0.01f : pTo.ringer == 0 ? 0.00008f : 0.004f);
            if (ringT < 0.0005f) continue;
            ringPh += 1.0f / sr; if (ringPh > 60.0f) ringPh = 0;
            float y;
            if (pTo.ringer == 0) { const float h = ringPh * 21.0f, s = h - std::floor(h); y = (std::sin(kTwoPi * 1417.0f * ringPh) + 0.7f * std::sin(kTwoPi * 1893.0f * ringPh) + 0.4f * std::sin(kTwoPi * 3121.0f * ringPh)) * (1.0f - 0.7f * s); }
            else if (pTo.ringer == 1) { const float h = ringPh * 14.0f, s = h - std::floor(h); y = 1.3f * std::sin(kTwoPi * (s < 0.5f ? 1320.0f : 1760.0f) * ringPh); }
            else { const float h = ringPh * 154.0f, s = h - std::floor(h), k = ringPh * 24.0f; y = (s < 0.3f ? 1.4f : -0.6f) * (k - std::floor(k) < 0.6f ? 1.0f : 0.25f); }
            nz[i] += a * y * ringT;
        }
    }
    void water(float** x, int sides, int n, float dt)
    {
        const float a = pTo.water, w = waterW.step(rng, 2.0f + 9.0f * a, dt), hz = 5200.0f * std::pow(0.06f, a) * std::pow(2.0f, 1.8f * a * w);
        waterF.low(hz, 0.8f + 5.0f * a, sr);
        float t[kChunk]; float* r = sides > 1 ? x[1] : t; if (sides < 2) std::memcpy(t, x[0], sizeof(float) * (size_t)n);
        waterF.run(x[0], r, n);
        const float g = 1.0f / (1.0f + 1.2f * a), wob = 1.0f + 0.5f * a * w;
        for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) x[c][i] *= g * wob;
    }
};

}  // namespace pz
