// pz_signal.h - the way the sound arrives: telephone lines, calls, radio, cheap chips and codecs, dropouts, and the shop's
// background noises. SPDX-License-Identifier: MIT. Copyright (c) 2026 GreasyCratez. Nothing here allocates after setup().

#pragma once

#include "pz_conv.h"
#include "pz_shop.h"

namespace pz {

struct SigSet { int type = sigClean; float damage = 0.4f, drops = 0, tuning = 0, low = 0, high = 1, rate = 1, bits = 16; };
struct SigKind { float lo, hi, trim; bool radio, digital; };
static const SigKind kSig[] = {                                       // trim (dB): measured with tests/probe.cpp
    { 0, 0, 0, false, false }, { 0, 0, 0, false, false },              // As Sold (never reached), Clean
    { 300, 3400, 2.5f, false, false }, { 380, 2500, 1.0f, false, false },
    { 220, 3500, 0.0f, false, true }, { 300, 3200, 0.0f, false, true }, { 90, 7000, 0.5f, false, true },
    { 110, 4400, 1.0f, true, false }, { 180, 3300, 4.5f, true, false }, { 40, 14500, 0.0f, true, false },
    { 420, 2900, -8.0f, true, false }, { 60, 5200, 0.5f, false, true }, { 30, 15500, 0.5f, false, true }, { 25, 15000, 0.0f, false, true } };

// speech coder in small: eight poles from the last 20 ms, and every third sample of what is left, coarsely
struct Voice8k
{
    static constexpr int B = 40, H = 160, O = 8;
    float hist[H + B] = {}, out[B] = {}, last[H] = {}, sy[O] = {}, ax[O] = {};
    int n = 0, block = 0, lost = 0, lp = 0;
    float keep = 1, lastG = 1;
    void clear() { *this = Voice8k(); }
    float tick(float x, float coarse, float loss, Rng& r)
    {
        const float y = out[n];
        hist[H + n] = x;
        if (++n == B) { n = 0; run(coarse, loss, r); }
        return y;
    }
    void run(float coarse, float loss, Rng& r)
    {
        double ac[O + 1]; float a[O + 1] = { 1 };
        for (int k = 0; k <= O; ++k) { double s = 0; for (int i = B + k; i < H + B; ++i) s += (double)hist[i] * hist[i - k]; ac[k] = s * std::exp(-0.5 * (0.047 * k) * (0.047 * k)); }
        ac[0] = ac[0] * 1.0004 + 1e-9;
        double e = ac[0];
        for (int i = 1; i <= O; ++i)
        {
            double k = ac[i]; for (int j = 1; j < i; ++j) k += (double)a[j] * ac[i - j];
            k = clampd(-k / e, -0.98, 0.98);
            const float q = clampf((float)(std::round(k * (20.0 - 12.0 * coarse)) / (20.0 - 12.0 * coarse)), -0.93f, 0.93f);    // coefficients in few steps
            float t[O + 1]; for (int j = 0; j <= O; ++j) t[j] = a[j];
            for (int j = 1; j < i; ++j) a[j] = t[j] + q * t[i - j];
            a[i] = q; e *= 1.0 - (double)q * q;
        }
        float res[B], big = 0; double en[3] = {};
        for (int i = 0; i < B; ++i) { float s = hist[H + i]; for (int j = 1; j <= O; ++j) s += a[j] * hist[H + i - j]; res[i] = s; en[i % 3] += (double)s * s; }
        const int g = en[0] >= en[1] ? (en[0] >= en[2] ? 0 : 2) : (en[1] >= en[2] ? 1 : 2);
        for (int i = g; i < B; i += 3) big = std::max(big, std::fabs(res[i]));
        const float steps = 3.5f - 2.0f * coarse, st = big / steps + 1e-9f;
        const bool gone = lost > 0;
        for (int i = 0; i < B; ++i)
        {
            const float ex = i % 3 == g ? std::round(res[i] / st) * st * 1.55f : 0.0f;
            float s = ex; for (int j = 0; j < O; ++j) s -= a[j + 1] * sy[j];
            s = clampf(s, -4.0f, 4.0f);
            for (int j = O - 1; j > 0; --j) sy[j] = sy[j - 1];
            sy[0] = flush(s);
            if (gone) { out[i] = last[lp] * keep; lp = (lp + 1) % H; keep *= 0.9975f; }              // a missing frame: the last one again
            else { out[i] = s; last[lp] = s; lp = (lp + 1) % H; }
        }
        if (!gone)
        {   // as loud as what went in: no pops from a filter that rings
            float ei = 1e-9f, eo = 1e-9f;
            for (int i = 0; i < B; ++i) { ei += hist[H + i] * hist[H + i]; eo += out[i] * out[i]; }
            const float g = std::min(1.25f, std::sqrt(ei / eo));
            for (int i = 0; i < B; ++i) { out[i] *= lerpf(lastG, g, (float)(i + 1) / B); last[(lp + H - B + i) % H] = out[i]; }
            lastG = g;
        }
        std::memmove(hist, hist + B, sizeof(float) * H);
        if (++block == 4) { block = 0; if (lost > 0) --lost; else if (r.uni() < loss) { lost = 1 + (int)(r.uni() * 3.0f * loss + r.uni()); keep = 0.92f; } if (lost == 0) keep = 1; }
    }
};

// what a lossy music codec leaves: only the strongest lines of every band, held or dropped from frame to frame
struct Holes
{
    float in[2 * kB] = {}, tail[kB] = {}, out[kB] = {}, on[kBins] = {}, win[2 * kB];
    int n = 0;
    Holes() { for (int i = 0; i < 2 * kB; ++i) win[i] = std::sin(kPi * ((float)i + 0.5f) / (2.0f * kB)); }
    void clear() { std::memset(in, 0, sizeof in); std::memset(tail, 0, sizeof tail); std::memset(out, 0, sizeof out); std::memset(on, 0, sizeof on); n = 0; }
    float tick(float x, float harm)
    {
        const float y = out[n];
        in[kB + n] = x;
        if (++n < kB) return y;
        n = 0;
        float t[2 * kB], re[kBins], im[kBins], m[kB + 1];
        for (int i = 0; i < 2 * kB; ++i) t[i] = in[i] * win[i];
        theFft().forward(t, re, im);
        for (int k = 0; k <= kB; ++k) m[k] = re[k] * re[k] + im[k] * im[k];
        const int top = (int)(kB * (0.74f - 0.42f * harm));
        for (int a = 1, w = 3; a <= kB; a += w, w = std::max(3, a / 5))
        {
            const int b = std::min(kB + 1, a + w);
            float big = 0, mean = 0;
            for (int k = a; k < b; ++k) { big = std::max(big, m[k]); mean += m[k]; }
            mean /= (float)(b - a);
            const float thr = lerpf(mean * 0.15f, big * 0.55f, harm) * (1.0f + 1.5f * (float)a / kB);
            const float st = std::sqrt(big) * (0.12f + 0.75f * harm) + 1e-9f;
            for (int k = a; k < b; ++k)
            {
                const bool stay = k < top && m[k] >= thr * (on[k] > 0.5f ? 0.6f : 1.0f);
                on[k] = stay ? 1.0f : 0.0f;
                if (!stay) { re[k] = im[k] = 0; continue; }
                const float g = std::sqrt(m[k]) + 1e-12f, q = std::max(1.0f, std::round(g / st)) * st / g;  // its strength in few steps
                re[k] *= q; im[k] *= q;
            }
        }
        theFft().inverse(re, im, t);
        for (int i = 0; i < kB; ++i) { out[i] = clampf(tail[i] + t[i] * win[i], -4.0f, 4.0f); tail[i] = t[kB + i] * win[kB + i]; in[i] = in[kB + i]; }
        return y;
    }
};

class Line
{
    static constexpr int kLoop = 8192;
    struct Ch { Voice8k voice; Holes holes; float y0 = 0, y1 = 0, hold = 0, agc = 1, env = 0, dc = 0, dcx = 0, dl[1024] = {}, loop[kLoop] = {}; } ch[2];
    Svf hp, lp, lp2, uhp, ulp;
    Rng rng, cr;                                                       // cr: the same dice for both sides
    Wander fadeW, pathW, whW;
    float sr = 48000, ph = 0, cph = 0, whistle = 0, fadeG = 1, dropG = 1, dropTo = 1, dropLeft = 0, gate = 0, sq = 0, sqEnv = 0, xf = 1; int wait = 0;
    int w = 0, lw = 0, loopLen = 0, loopAt = 0, now = -1;
    float lastLo = -1, lastHi = -1, lastUl = -1, lastUh = -1;
public:
    void setup(float s) { sr = s; clear(); lastLo = lastHi = lastUl = lastUh = -1; }
    void clear()
    {
        for (Ch& c : ch) { c.voice.clear(); c.holes.clear(); c.y0 = c.y1 = c.hold = c.env = c.dc = c.dcx = 0; c.agc = 1; std::memset(c.dl, 0, sizeof c.dl); std::memset(c.loop, 0, sizeof c.loop); }
        hp.clear(); lp.clear(); lp2.clear(); uhp.clear(); ulp.clear();
        ph = cph = whistle = 0; dropG = dropTo = 1; dropLeft = 0; sq = sqEnv = 0; loopLen = 0; w = lw = 0; rng.s = 0x51AB17u; cr.s = 0xC0FFEEu;
    }
    // L, R in place; two: both sides are used
    void run(float* L, float* R, bool two, int n, const SigSet& s)
    {
        float* x[2] = { L, R };
        const int sides = two ? 2 : 1;
        if (now < 0) now = s.type;
        const float dt = (float)n / sr;
        const bool change = now != s.type;
        const SigKind& k = kSig[now];
        const float dmg = s.damage, tun = std::fabs(s.tuning);
        if (now != sigClean)
        {
            const float sh = k.radio ? 1.0f : std::pow(2.0f, 1.2f * s.tuning), lo = k.lo * sh, hi = std::min(0.45f * sr, k.hi * sh * (k.radio ? 1.0f - 0.35f * tun : 1.0f) * (now == sigLowMP3 ? 1.0f : 1.15f - 0.3f * dmg));
            if (lo != lastLo) { hp.high(lo, 0.8f, sr); lastLo = lo; }
            if (hi != lastHi) { lp.low(hi, 0.62f, sr); lp2.low(hi, 1.1f, sr); lastHi = hi; }
            float *r = two ? R : L;
            float copy[kChunk]; if (!two) { std::memcpy(copy, L, sizeof(float) * (size_t)n); r = copy; }
            hp.run(L, r, n); lp.run(L, r, n);
            kindOf(x, sides, n, s, dt);
            if (!two) std::memcpy(copy, L, sizeof(float) * (size_t)n);
            lp2.run(L, r, n);
            const float g = dbGain(k.trim);
            for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) x[c][i] *= g;
        }
        crush(x, sides, n, s);
        cuts(L, two ? R : L, two, n, s);
        drop(x, sides, n, s, dt);
        // a change of line: out, everything forgotten, in again
        const float step = 1.0f / (0.003f * sr);
        if (change || xf < 1.0f)
        {
            for (int i = 0; i < n; ++i) { if (!change && wait > 0) --wait; else xf = clampf(xf + (change ? -step : step), 0.0f, 1.0f); for (int c = 0; c < sides; ++c) x[c][i] *= xf; }
            if (change && xf <= 0.0f)
            {
                now = s.type; wait = now == sigCellCall || now == sigBadCell || now == sigWebCall ? (int)(0.024f * sr) : 0;   // a call needs a moment to speak
                hp.clear(); lp.clear(); lp2.clear(); lastLo = lastHi = -1; sq = 0; sqEnv = 0;
                for (Ch& c : ch) { c.voice.clear(); c.holes.clear(); c.y0 = c.y1 = c.env = c.dc = c.dcx = 0; c.agc = 1; }
            }
        }
    }
private:
    static float mu(float x, float steps)
    {
        const float a = std::min(1.0f, std::fabs(x)), y = std::log1p(255.0f * a) * 0.180337f;            // / ln 256
        const float q = std::floor(y * steps + 0.5f) / steps, v = (std::exp(q * 5.5451774f) - 1.0f) * (1.0f / 255.0f);
        return x < 0 ? -v : v;
    }
    void kindOf(float** x, int sides, int n, const SigSet& s, float dt)
    {
        const float d = s.damage, tun = std::fabs(s.tuning);
        const float fade = fadeW.step(cr, 0.35f + 1.2f * d, dt), path = pathW.step(cr, 0.21f, dt);
        switch (now)
        {
        case sigLandline: case sigOldExchange:
        {
            const bool old = now == sigOldExchange;
            const float inc = 8000.0f / sr, steps = old ? 200.0f : 128.0f - 104.0f * d * d;
            for (int i = 0; i < n; ++i)
            {
                ph += inc; const bool t = ph >= 1.0f; if (t) ph -= 1.0f;
                for (int c = 0; c < sides; ++c)
                {
                    Ch& q = ch[c]; float v = x[c][i];
                    if (old)
                    {   // carbon: resistance follows pressure: compressed, lopsided, and the grains shift
                        v *= 2.0f + 3.0f * d; const float g = 1.0f + 0.35f * d * rng.bi() * std::min(1.0f, std::fabs(v));
                        v = (v / (1.0f + std::fabs(v)) + 0.32f * v * v / (1.0f + v * v)) * g * (0.75f - 0.25f * d);
                        const float o = v - q.dcx + 0.995f * q.dc; q.dcx = v; q.dc = flush(o); x[c][i] = o;
                    }
                    else { if (t) { q.y0 = q.y1; q.y1 = mu(v * 1.2f, steps) * 0.8333f; } x[c][i] = q.y0 + (q.y1 - q.y0) * ph; }
                }
            }
            break;
        }
        case sigCellCall: case sigBadCell:
        {
            const float inc = 8000.0f / sr, loss = now == sigBadCell ? 0.04f + 0.3f * d : 0.05f * d * d;
            for (int i = 0; i < n; ++i)
            {
                ph += inc; const bool t = ph >= 1.0f; if (t) ph -= 1.0f;
                for (int c = 0; c < sides; ++c)
                {
                    Ch& q = ch[c];
                    if (t) { q.y0 = q.y1; q.y1 = q.voice.tick(x[c][i], now == sigBadCell ? 0.35f + 0.65f * d : 0.75f * d, loss, rng); }
                    x[c][i] = q.y0 + (q.y1 - q.y0) * ph;
                }
            }
            break;
        }
        case sigWebCall: case sigLowMP3: case sigBluetooth:
        {
            const float h = now == sigLowMP3 ? 0.18f + 0.82f * d : now == sigWebCall ? 0.1f + 0.6f * d : 0.25f * d;
            for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) x[c][i] = ch[c].holes.tick(x[c][i], h);
            break;
        }
        case sigAMRadio: case sigShortwave:
        {
            const bool sw = now == sigShortwave;
            const float depth = sw ? 0.35f + 0.6f * d : 0.5f * d, g1 = 1.0f - depth * (0.5f + 0.5f * fade), m = 0.75f + 1.5f * d + tun, wf = tun * 2600.0f + (sw ? 700.0f + 500.0f * whW.step(cr, 0.12f, dt) : 0.0f);
            const float wa = (tun > 0.02f ? 0.007f + 0.014f * tun : 0.0f) + (sw ? 0.007f * d : 0.0f), del = (0.4f + 1.4f * (1.0f + path)) * 0.001f * sr, pa = sw ? 0.55f + 0.4f * d : 0.0f;
            const float dg = (g1 - fadeG) / (float)n;
            for (int i = 0; i < n; ++i)
            {
                fadeG += dg; whistle += wf / sr; whistle -= std::floor(whistle);
                const float wh = wa * std::sin(kTwoPi * whistle);
                for (int c = 0; c < sides; ++c)
                {
                    Ch& q = ch[c]; float v = x[c][i];
                    q.dl[(w + i) & 1023] = v;
                    if (pa > 0) { const int j = (int)del; const float f = del - (float)j, a = q.dl[(w + i - j) & 1023], b = q.dl[(w + i - j - 1) & 1023]; v = 0.8f * (v + pa * (a + (b - a) * f)); }
                    v = std::max(-1.0f, m * v * 1.4f); v = v > 1.2f ? 1.2f + softTanh(v - 1.2f) * 0.5f : v;             // over-modulated: flat at the bottom
                    v = lerpf(v, std::fabs(v) - 0.3f, 0.5f * tun) / (m * 1.4f);
                    const float o = v - q.dcx + 0.996f * q.dc; q.dcx = v; q.dc = flush(o);
                    x[c][i] = o * fadeG * (1.0f - 0.3f * tun) + wh;
                }
            }
            w = (w + n) & 1023;
            break;
        }
        case sigFMRadio:
        {
            const float c1 = coefHz(2100.0f, sr), lim = 0.55f - 0.35f * d, burst = std::max(0.0f, fade * fade * d + tun * 0.8f - 0.25f), del = (0.05f + 0.35f * (1.0f + path) * (d + tun)) * 0.001f * sr;
            for (int i = 0; i < n; ++i)
            {
                const float sp = burst > 0 && rng.uni() < 0.02f * burst ? rng.bi() * burst : 0.0f;
                for (int c = 0; c < sides; ++c)
                {
                    Ch& q = ch[c]; float v = x[c][i];
                    q.hold += (v - q.hold) * c1; float hi = v - q.hold;                                                  // pre-emphasised treble hits the limiter first
                    hi = lim * softTanh(hi / lim);
                    v = q.hold + hi;
                    q.dl[(w + i) & 1023] = v; const int j = (int)del; const float f = del - (float)j, a = q.dl[(w + i - j) & 1023], b = q.dl[(w + i - j - 1) & 1023], e = a + (b - a) * f;
                    v += 0.5f * (d + tun) * e * std::fabs(e) - 0.2f * d * e + sp;
                    x[c][i] = v + tun * 0.12f * rng.bi();
                }
            }
            w = (w + n) & 1023;
            break;
        }
        case sigWalkie:
        {
            const float at = coefMs(2, sr), rl = coefMs(120, sr), sd = std::exp(-1.0f / (0.055f * sr));
            for (int i = 0; i < n; ++i)
            {
                float pk = 0;
                for (int c = 0; c < sides; ++c)
                {
                    Ch& q = ch[c]; const float v = x[c][i], a = std::fabs(v);
                    q.env += (a - q.env) * (a > q.env ? at : rl); pk = std::max(pk, q.env);
                    const float g = 0.42f / std::max(0.035f, q.env); x[c][i] = 0.42f * softTanh(v * g * (1.6f + 2.5f * d)) * (0.75f - 0.2f * d);
                }
                // the squelch: when the talking stops, a breath of static before it shuts
                if (pk > 0.02f) { sqEnv = 1; } else if (sqEnv > 0.5f && pk < 0.008f) { sqEnv = 0; sq = 0.18f + 0.3f * d; gate = 0.14f * sr; }
                if (gate > 0) { gate -= 1; const float z = rng.bi() * sq; for (int c = 0; c < sides; ++c) x[c][i] += z; } else sq *= sd;
                if (sqEnv < 0.5f && gate <= 0) for (int c = 0; c < sides; ++c) x[c][i] *= 0.05f;
            }
            break;
        }
        case sigToyChip:
        {
            const float inc = (11025.0f - 6500.0f * d) / sr, st = std::pow(2.0f, 6.0f - 3.2f * d);
            for (int i = 0; i < n; ++i)
            {
                ph += inc; const bool t = ph >= 1.0f; if (t) ph -= std::floor(ph);
                for (int c = 0; c < sides; ++c) { Ch& q = ch[c]; if (t) q.y1 = std::floor(clampf(x[c][i] * 1.6f, -1.0f, 1.0f) * st + 0.5f) / (st * 1.6f); x[c][i] = q.y1; }
            }
            break;
        }
        default: break;
        }
    }
    void crush(float** x, int sides, int n, const SigSet& s)
    {
        if (s.rate > 0.995f && s.bits > 15.95f) return;
        const float inc = std::min(1.0f, 1100.0f * std::pow(44.0f, s.rate) / sr), st = std::pow(2.0f, s.bits - 1.0f);
        for (int i = 0; i < n; ++i)
        {
            cph += inc; const bool t = cph >= 1.0f; if (t) cph -= std::floor(cph);
            for (int c = 0; c < sides; ++c) { Ch& q = ch[c]; if (t || inc >= 1.0f) q.y0 = s.bits > 15.95f ? x[c][i] : std::floor(x[c][i] * st + 0.5f) / st; x[c][i] = q.y0; }
        }
    }
    void cuts(float* L, float* R, bool two, int n, const SigSet& s)
    {
        float t[kChunk]; float* r = R; if (!two) { std::memcpy(t, L, sizeof(float) * (size_t)n); r = t; }
        if (s.low > 0.005f) { if (s.low != lastUl) { uhp.high(20.0f * std::pow(100.0f, s.low), 0.75f, sr); lastUl = s.low; } uhp.run(L, r, n); }
        if (!two) std::memcpy(t, L, sizeof(float) * (size_t)n);
        if (s.high < 0.995f) { if (s.high != lastUh) { ulp.low(20000.0f * std::pow(0.03f, 1.0f - s.high), 0.75f, sr); lastUh = s.high; } ulp.run(L, r, n); }
    }
    void drop(float** x, int sides, int n, const SigSet& s, float dt)
    {
        const bool dig = kSig[now].digital;
        for (int c = 0; c < sides; ++c) for (int i = 0; i < n; ++i) ch[c].loop[(lw + i) & (kLoop - 1)] = x[c][i];
        if (dropLeft > 0) { dropLeft -= dt; if (dropLeft <= 0) { dropTo = 1; } }
        else if (s.drops > 0.005f && cr.uni() < dt * (0.4f + 9.0f * s.drops * s.drops))
        {
            dropLeft = (0.02f + 0.16f * cr.uni() * cr.uni()) * (0.6f + s.drops); dropTo = 0;
            loopLen = dig && cr.uni() < 0.6f ? (int)((0.006f + 0.03f * cr.uni()) * sr) : 0; loopAt = lw;
        }
        if (dropTo < 1 || dropG < 0.9999f)
        {
            const float g = coefMs(dig ? 1.0f : 9.0f, sr);
            for (int i = 0; i < n; ++i)
            {
                dropG += (dropTo - dropG) * g;
                for (int c = 0; c < sides; ++c)
                {
                    const float z = loopLen > 0 ? ch[c].loop[(loopAt - loopLen + ((lw + i - loopAt) & (kLoop - 1)) % loopLen) & (kLoop - 1)] : 0.0f;
                    x[c][i] = x[c][i] * dropG + z * (1.0f - dropG);
                }
            }
        }
        lw = (lw + n) & (kLoop - 1);
    }
};

// ---- the noises ------------------------------------------------------------------------------------------------------------
class NoiseBox
{
    Rng r;
    float sr = 48000, p1 = 0, lp[6] = {}, pop = 0, popG = 0, burst = 0, rev = 0, car = 1, carS = 1, tl = 0;
    Wander a, b, sy[4], pi[4];
    Svf f[4];
    struct Drop { float ph = 0, f = 0, g = 0; } dr[6];
    float crackle(float rate, float amp) { if (r.uni() < rate / sr) { popG = amp * (0.2f + r.uni() * r.uni() * 2.0f); pop = r.bi() > 0 ? 1.0f : -1.0f; } const float y = popG * pop * (0.4f + 0.6f * r.bi()); popG *= 1.0f - 2600.0f / sr; return y; }
public:
    static bool outside(int k) { return k >= noiFan; }                  // in the air (heard by the microphone), not in the wire
    void setup(float s) { sr = s; clear(); }
    void clear() { r.s = 0x1234567u; std::memset(lp, 0, sizeof lp); popG = 0; burst = 0; for (Svf& q : f) q.clear(); for (Drop& d : dr) d.g = 0; car = 1; }
    void run(int kind, float* o, int n, float tone)
    {
        const float dt = (float)n / sr, w1 = a.step(r, 0.7f, dt), w2 = b.step(r, 0.13f, dt);
        switch (kind)
        {
        case noiHiss: for (int i = 0; i < n; ++i) { const float w = r.bi(); lp[0] += (w - lp[0]) * 0.55f; o[i] = 0.5f * w + 0.25f * lp[0]; } break;
        case noiHum:
            for (int i = 0; i < n; ++i) { p1 += 60.0f / sr; if (p1 >= 1) p1 -= 1; const float s = std::sin(kTwoPi * p1), q = s * s; o[i] = 0.5f * s + 0.5f * s * (3 - 4 * q) * 0.5f + 0.35f * (p1 < 0.06f ? 1.0f - p1 * 16.0f : 0.0f) - 0.01f + 0.3f * softTanh(6.0f * s * (3 - 4 * q)) * 0.3f; }
            break;
        case noiStatic:
        {
            const float g = 0.45f + 0.35f * w1 + 0.2f * w2;
            for (int i = 0; i < n; ++i) { if (r.uni() < 5.0f / sr) burst = 0.5f + r.uni(); burst *= 1.0f - 60.0f / sr; const float w = r.bi(); lp[0] += (w - lp[0]) * 0.35f; o[i] = lp[0] * (g + 1.4f * burst) + crackle(26.0f, 0.9f); }
            break;
        }
        case noiCrackle: for (int i = 0; i < n; ++i) o[i] = crackle(34.0f + 26.0f * w1, 1.5f) + 0.02f * r.bi(); break;
        case noiVinyl:
            for (int i = 0; i < n; ++i)
            {
                rev += 1.3f / sr; if (rev >= 1) { rev -= 1; popG = 1.1f; pop = 1; }
                const float w = r.bi(); lp[0] += (w - lp[0]) * 0.006f; lp[1] += (w - lp[1]) * 0.4f;
                o[i] = crackle(16.0f, 1.2f) + 0.10f * lp[1] * (0.8f + 0.4f * std::sin(kTwoPi * rev)) + 2.2f * lp[0];
            }
            break;
        case noiTape: { const float g = 0.42f + 0.05f * w1; for (int i = 0; i < n; ++i) { const float w = r.bi(); lp[0] += (w - lp[0]) * 0.45f; lp[1] += (lp[0] - lp[1]) * 0.02f; p1 += 50.0f / sr; if (p1 >= 1) p1 -= 1; o[i] = g * (lp[0] - lp[1]) + 0.05f * std::sin(kTwoPi * p1); } break; }
        case noiFan:
            for (int i = 0; i < n; ++i) { p1 += (112.0f + 2.0f * w1) / sr; if (p1 >= 1) p1 -= 1; const float w = r.bi(); lp[0] += (w - lp[0]) * 0.09f; lp[1] += (lp[0] - lp[1]) * 0.12f; o[i] = 1.5f * lp[1] * (0.85f + 0.15f * std::sin(kTwoPi * p1)) + 0.10f * std::sin(kTwoPi * p1) + 0.05f * std::sin(2 * kTwoPi * p1); }
            break;
        case noiRain:
            for (int i = 0; i < n; ++i)
            {
                if (r.uni() < 70.0f / sr) { Drop& d = dr[r.next() % 6]; d.f = 900.0f + 4200.0f * r.uni() * r.uni(); d.g = 0.06f + 0.5f * r.uni() * r.uni() * r.uni(); d.ph = 0; }
                const float w = r.bi(); lp[0] += (w - lp[0]) * 0.5f; lp[1] += (w - lp[1]) * 0.05f; float y = (0.26f + 0.05f * w2) * (lp[0] - lp[1]);
                for (Drop& d : dr) if (d.g > 0.0005f) { d.ph += d.f / sr; d.f *= 1.0f + 6.0f / sr; y += d.g * std::sin(kTwoPi * d.ph); d.g *= 1.0f - 190.0f / sr; }
                o[i] = y;
            }
            break;
        case noiStreet:
        {   // the town far away, and now and then a car
            car += dt * carS; if (car > 1.0f) { if (r.uni() < dt * 0.35f) { car = -1.0f; carS = 0.25f + 0.35f * r.uni(); } else car = 1.0f; }
            const float c = std::max(0.0f, 1.0f - car * car), g = c * c, c1 = 0.012f + 0.06f * g * (car < 0 ? 1.15f : 0.85f);
            for (int i = 0; i < n; ++i) { const float w = r.bi(); lp[0] += (w - lp[0]) * 0.012f; lp[1] += (w - lp[1]) * c1; lp[2] += (w - lp[2]) * 0.2f; o[i] = (2.4f + 0.8f * w2) * lp[0] + 3.0f * g * lp[1] + 0.025f * lp[2]; }
            break;
        }
        case noiCrowd:
        {   // four people who are never quite understood
            static const float fo[4] = { 520, 760, 1150, 1750 }, pt[4] = { 104, 131, 187, 214 };
            float g[4];
            for (int k = 0; k < 4; ++k) { const float s = sy[k].step(r, 3.3f + 0.6f * (float)k, dt), q = pi[k].step(r, 1.9f, dt); g[k] = smooth01(0.35f + 0.9f * s); f[k].band(fo[k] * std::pow(2.0f, 0.5f * q), 3.5f, sr); lp[2 + k] = pt[k] * (1.0f + 0.16f * q); }
            for (int i = 0; i < n; ++i)
            {
                const float w = r.bi(); lp[0] += (w - lp[0]) * 0.07f; float y = 0.5f * lp[0];
                for (int k = 0; k < 4; ++k) { dr[k].ph += lp[2 + k] / sr; if (dr[k].ph >= 1) dr[k].ph -= 1; y += 1.1f * f[k].tick(0, g[k] * (dr[k].ph - 0.5f + 0.35f * w)); }
                o[i] = y;
            }
            break;
        }
        default: std::memset(o, 0, sizeof(float) * (size_t)n); return;
        }
        if (std::fabs(tone) > 0.005f) { const float c = coefHz(1200.0f, sr), lo = dbGain(-10.0f * tone), hi = dbGain(10.0f * tone); for (int i = 0; i < n; ++i) { tl += (o[i] - tl) * c; o[i] = lo * tl + hi * (o[i] - tl); } }
    }
};

}  // namespace pz
