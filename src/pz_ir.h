// pz_ir.h - from impulse responses to what the convolver runs: the shop's own bank (Content/pawnz.irs), the player's
// files, covers stretched and mixed with a microphone, rooms stretched and shortened. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez. Worker thread and prepare() only: everything here allocates.

#pragma once

#include "pz_conv.h"
#include "pz_files.h"
#include "pz_shop.h"

namespace pz {

typedef std::vector<float> Vec;
struct Ir { Vec c[2]; float rate = 44100; bool ok() const { return !c[0].empty(); } int channels() const { return c[1].empty() ? 1 : 2; } };

inline float bandHz(int b) { return 63.0f * std::pow(2.0f, (float)b / 3.0f); }

// x at `step` samples of x per sample of the result; the treble that would fold is taken off first (longer sinc)
inline Vec resample(const Vec& x, double step)
{
    if (std::fabs(step - 1.0) < 1e-9 || x.empty()) return x;
    const double cut = std::min(1.0, 1.0 / step) * 0.94, half = 14.0 / cut;
    const int n = std::max(1, (int)((double)x.size() / step)), tab = 128;
    std::vector<float> s((size_t)((int)(half + 2) * tab + 2));
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double)i / tab, u = t / half;
        const double w = u < 1 ? 0.42 + 0.5 * std::cos(3.14159265358979 * u) + 0.08 * std::cos(6.28318530717959 * u) : 0.0;
        s[i] = (float)(w * cut * (t < 1e-9 ? 1.0 : std::sin(3.14159265358979 * t * cut) / (3.14159265358979 * t * cut)));
    }
    Vec y((size_t)n);
    for (int i = 0; i < n; ++i)
    {
        const double p = i * step;
        const int a = std::max(0, (int)std::ceil(p - half)), b = std::min((int)x.size() - 1, (int)std::floor(p + half));
        double q = 0;
        for (int k = a; k <= b; ++k) { const double t = std::fabs(k - p) * tab; const int j = (int)t; q += x[(size_t)k] * (s[(size_t)j] + (s[(size_t)j + 1] - s[(size_t)j]) * (float)(t - j)); }
        y[(size_t)i] = (float)(q * step);                               // the same loudness at every rate
    }
    return y;
}

struct Bank
{
    std::vector<Ir> ir[4];                                             // gadgets, covers, microphones, rooms
    bool load(const std::string& path)
    {
        const int count[4] = { kGadgets, kCovers, kMics, kRooms };
        for (int k = 0; k < 4; ++k) ir[k].assign((size_t)count[k], Ir());
        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        std::fseek(f, 0, SEEK_END); const long size = std::ftell(f); std::fseek(f, 0, SEEK_SET);
        std::vector<uint8_t> d((size_t)std::max(0L, size));
        const bool all = size > 12 && std::fread(d.data(), 1, d.size(), f) == d.size();
        std::fclose(f);
        if (!all || std::memcmp(d.data(), "PZIR", 4) != 0) return false;
        auto u32 = [&](size_t at) { uint32_t v; std::memcpy(&v, &d[at], 4); return v; };
        const uint32_t n = u32(8);
        if (u32(4) != 1 || 12 + 24 * (size_t)n > d.size()) return false;
        for (uint32_t i = 0; i < n; ++i)
        {
            const size_t h = 12 + 24 * (size_t)i;
            const uint32_t kind = u32(h), index = u32(h + 4), ch = u32(h + 8), len = u32(h + 12), off = u32(h + 20);
            float scale; std::memcpy(&scale, &d[h + 16], 4);
            if (kind > 3 || index >= ir[kind].size() || ch < 1 || ch > 2 || (size_t)off + (size_t)ch * len * 2 > d.size()) return false;
            for (uint32_t c = 0; c < ch; ++c)
            {
                Vec& v = ir[kind][index].c[c]; v.resize(len);
                for (uint32_t k = 0; k < len; ++k) { int16_t q; std::memcpy(&q, &d[off + 2 * (k * ch + c)], 2); v[k] = scale * (float)q; }
            }
        }
        return true;
    }
};

// power in thirds of an octave (8192 points; rates near 44100)
inline void bandPower(const Vec& h, float rate, float* out)
{
    const int N = 8192;
    static thread_local std::vector<float> re, im, cs, sn;
    if (cs.empty()) { cs.resize((size_t)N / 2); sn.resize((size_t)N / 2); for (int i = 0; i < N / 2; ++i) { cs[(size_t)i] = (float)std::cos(kTwoPi * i / N); sn[(size_t)i] = (float)-std::sin(kTwoPi * i / N); } }
    re.assign((size_t)N, 0.0f); im.assign((size_t)N, 0.0f);
    for (size_t i = 0; i < h.size(); ++i) re[i % (size_t)N] += h[i];
    for (int i = 1, j = 0; i < N; ++i) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) std::swap(re[(size_t)i], re[(size_t)j]); }
    for (int len = 2; len <= N; len <<= 1)
        for (int i = 0; i < N; i += len)
            for (int k = 0; k < len / 2; ++k)
            {
                const size_t p = (size_t)(i + k), q = p + (size_t)len / 2, t = (size_t)(k * (N / len));
                const float xr = re[q] * cs[t] - im[q] * sn[t], xi = re[q] * sn[t] + im[q] * cs[t];
                re[q] = re[p] - xr; im[q] = im[p] - xi; re[p] += xr; im[p] += xi;
            }
    for (int b = 0; b < kBands; ++b)
    {
        const float c = bandHz(b), hz = rate / (float)N;
        const int a = std::max(1, (int)std::ceil(c / 1.1225f / hz)), z = std::min(N / 2 - 1, std::max(a, (int)std::floor(c * 1.1225f / hz)));
        double s = 0;
        for (int i = a; i <= z; ++i) s += (double)re[(size_t)i] * re[(size_t)i] + (double)im[(size_t)i] * im[(size_t)i];
        out[b] = a <= z ? (float)(s / (z - a + 1)) : 0.0f;
    }
}
inline float loudness(const float* p, const float* q = nullptr)          // of one impulse, or of two in a row
{
    double s = 0;
    for (int b = 0; b < kBands; ++b) s += (double)kBandWeight[b] * p[b] * (q ? q[b] : 1.0f);
    return (float)std::sqrt(s);
}

inline void onePole(Vec& v, float hz, float rate, bool high) { const float c = coefHz(hz, rate); float s = 0; for (float& x : v) { s += (x - s) * c; x = high ? x - s : s; } }
inline void tilt(Vec& v, float t, float rate)                            // -1 dark .. 1 bright
{
    if (std::fabs(t) < 0.005f) return;
    const float c = coefHz(900.0f, rate), lo = dbGain(-9.0f * t), hi = dbGain(11.0f * t);
    float s = 0;
    for (float& x : v) { s += (x - s) * c; x = s * lo + (x - s) * hi; }
}
inline void scale(Vec& v, float g) { for (float& x : v) x *= g; }
inline void fadeEnd(Vec& v, float part) { const size_t n = v.size(), k = std::max<size_t>(1, (size_t)((float)n * part)); for (size_t i = 0; i < k && i < n; ++i) v[n - 1 - i] *= 0.5f - 0.5f * std::cos(kPi * ((float)i + 0.5f) / (float)k); }

// a player's file: cut to its first sound, no longer than `ms`, as loud as the shop's own
inline Ir fromFile(const Audio& a, float ms, bool stereo)
{
    Ir o; o.rate = a.rate;
    float pk = 0;
    for (float x : a.l) pk = std::max(pk, std::fabs(x));
    for (float x : a.r) pk = std::max(pk, std::fabs(x));
    size_t at = 0;
    while (at < a.l.size() && std::fabs(a.l[at]) < 0.1f * pk && (a.r.empty() || std::fabs(a.r[at]) < 0.1f * pk)) ++at;
    at -= std::min(at, (size_t)(0.0005f * a.rate));
    const size_t n = std::min(a.l.size() - at, (size_t)(ms * 0.001f * a.rate));
    o.c[0].assign(a.l.begin() + (long)at, a.l.begin() + (long)(at + n));
    if (!a.r.empty())
    {
        Vec r(a.r.begin() + (long)at, a.r.begin() + (long)(at + n));
        if (stereo) o.c[1] = r; else for (size_t i = 0; i < n; ++i) o.c[0][i] = 0.5f * (o.c[0][i] + r[i]);
    }
    float p[kBands], l = 0;
    for (int c = 0; c < o.channels(); ++c) { if (n * 4 > (size_t)(ms * 0.001f * a.rate) * 3) fadeEnd(o.c[c], 0.25f); bandPower(o.c[c], a.rate, p); l += loudness(p); }
    l /= (float)o.channels();
    for (int c = 0; c < o.channels(); ++c) { scale(o.c[c], 1.0f / std::max(1e-9f, l)); }
    pk = 0; for (float x : o.c[0]) pk = std::max(pk, std::fabs(x));
    if (pk > 4.0f) for (int c = 0; c < o.channels(); ++c) scale(o.c[c], 4.0f / pk);
    return o;
}

inline Vec convolve(const Vec& a, const Vec& b)                          // b is short
{
    if (a.empty() || b.empty()) return a.empty() ? b : a;
    Vec y(a.size() + b.size() - 1, 0.0f);
    for (size_t j = 0; j < b.size(); ++j) { const float g = b[j]; if (g == 0.0f) continue; float* o = &y[j]; const float* x = a.data(); for (size_t i = 0; i < a.size(); ++i) o[i] += g * x[i]; }
    return y;
}

struct Place { int cover = 0, mic = 0; float amount = 100, size = 100, tone = 0, dist = 0, angle = 0; uint32_t serial = 0;
    bool operator==(const Place& o) const { return cover == o.cover && mic == o.mic && amount == o.amount && size == o.size && tone == o.tone && dist == o.dist && angle == o.angle && serial == o.serial; }
    bool bare() const { return (cover == 0 || amount < 0.5f) && mic == 0 && dist < 0.5f && angle < 0.5f; } };
struct Space { int room = 0; float size = 100, decay = 100, tone = 0; uint32_t serial = 0;
    bool operator==(const Space& o) const { return room == o.room && size == o.size && decay == o.decay && tone == o.tone && serial == o.serial; } };

constexpr int kPlaceParts = 190, kRoomParts = 285, kGadgetParts = 40;

inline Kernel* makeGadget(const Ir& g, float fs) { return Kernel::make({ resample(g.c[0], g.rate / fs) }, kGadgetParts); }

inline Kernel* makePlace(const Bank& b, const Ir& yours, const float* yourBands, const Place& p, float fs)
{
    Vec h(1, 1.0f);
    const Ir* cv = p.cover == kCovers - 1 ? &yours : p.cover > 0 ? &b.ir[1][(size_t)p.cover] : nullptr;
    const float am = clampf(p.amount * 0.01f, 0.0f, 1.0f);
    if (cv && cv->ok() && am > 0.0f)
    {
        h = resample(cv->c[0], cv->rate / fs * 100.0 / (double)clampf(p.size, 50.0f, 200.0f));
        tilt(h, p.tone * 0.01f, fs);
        float q[kBands]; bandPower(h, fs, q); scale(h, 1.0f / std::max(1e-6f, loudness(q)));
        const float dry = 1.0f - am;                                     // the part of the sound that finds its way round
        scale(h, std::sqrt(1.0f - dry * dry)); 
        const size_t at = std::min(h.size() - 1, (size_t)(0.0004f * fs));
        if (dry > 0.0f) h[at] += dry;
    }
    if (p.dist > 0.5f)
    {   // near: bass comes up; further away: the air takes the treble, and the table and the wall send copies
        const float d = 0.05f * std::pow(60.0f, p.dist * 0.01f), wet = smooth01(p.dist * 0.018f);
        Vec t((size_t)(0.024f * fs), 0.0f); t[0] = 1.0f;
        const float high[3] = { 0.35f, 0.9f, 1.7f }, gain[3] = { 0.62f, -0.36f, 0.3f };
        for (int k = 0; k < 3; ++k)
        {
            const float path = std::sqrt(d * d + 4.0f * high[k] * high[k] * smooth01(d)) + 0.02f * (float)(k + 1), at = clampf((path - d) / 343.0f * fs, 1.0f, (float)t.size() - 3.0f);
            const int i = (int)at; const float f = at - (float)i, g = gain[k] * wet * clampf(d / path, 0.0f, 1.0f);
            t[(size_t)i] += g * (1 - f); t[(size_t)i + 1] += g * f;
        }
        const float hz = 19000.0f * std::pow(0.24f, p.dist * 0.01f); if (hz < 0.42f * fs) onePole(t, hz, fs, false);
        h = convolve(h.size() > t.size() ? h : t, h.size() > t.size() ? t : h);
    }
    if (p.angle > 0.5f) { const float hz = 16000.0f * std::pow(0.075f, p.angle * 0.01f), g = 0.18f; Vec q = h; onePole(q, hz, fs, false); onePole(q, hz * 1.6f, fs, false); for (size_t i = 0; i < h.size(); ++i) h[i] = q[i] + g * h[i] * (1.0f - 0.7f * p.angle * 0.01f); }
    if (p.mic > 0 && b.ir[2][(size_t)p.mic].ok()) h = convolve(h, resample(b.ir[2][(size_t)p.mic].c[0], 44100.0 / fs));
    float q[kBands]; bandPower(h, fs, q);
    std::vector<float> mk((size_t)kGadgets, 1.0f);
    for (int g = 0; g < kGadgets; ++g) mk[(size_t)g] = clampf(loudness(g == kGadgets - 1 ? yourBands : kBandPower[g]) / std::max(1e-6f, loudness(g == kGadgets - 1 ? yourBands : kBandPower[g], q)), 0.05f, 12.0f);
    Kernel* k = Kernel::make({ h }, kPlaceParts);
    k->makeup = mk;
    return k;
}

inline Kernel* makeRoom(const Bank& b, const Ir& yours, const Space& s, float fs)
{
    const Ir* r = s.room == kRooms - 1 ? &yours : s.room > 0 ? &b.ir[3][(size_t)s.room] : nullptr;
    if (!r || !r->ok()) return Kernel::make({ Vec(1, 0.0f), Vec(1, 0.0f) }, 0);
    std::vector<Vec> h(2);
    float l = 0;
    for (int c = 0; c < 2; ++c)
    {
        h[(size_t)c] = c == 1 && r->channels() == 1 ? h[0] : resample(r->c[c], r->rate / fs * 100.0 / (double)clampf(s.size, 40.0f, 160.0f));
        Vec& v = h[(size_t)c];
        if (c == 1 && r->channels() == 1)
        {   // a room taken with one microphone: spread its tail by delaying four bands of it a little on one side
            float z[4] = {}; const float a[2] = { 0.62f, -0.53f }; const int d[2] = { (int)(0.0067f * fs), (int)(0.0113f * fs) };
            (void)z;
            for (int k = 0; k < 2; ++k) { Vec y(v.size(), 0.0f); for (size_t i = 0; i < v.size(); ++i) { const float xd = i >= (size_t)d[k] ? v[i - (size_t)d[k]] : 0.0f, yd = i >= (size_t)d[k] ? y[i - (size_t)d[k]] : 0.0f; y[i] = -a[k] * v[i] + xd + a[k] * yd; } v = y; }
        }
        if (s.decay < 99.5f) { const float n = (float)v.size(), t = std::max(0.02f * fs, n * std::pow(s.decay * 0.01f, 1.2f)); for (size_t i = 0; i < v.size(); ++i) v[i] *= std::exp(-3.5f * (float)i / t + 3.5f * (float)i / n * 0.3f); if ((float)v.size() > 1.6f * t) v.resize((size_t)(1.6f * t)); fadeEnd(v, 0.3f); }
        onePole(v, 45.0f, fs, true);
        tilt(v, s.tone * 0.01f, fs);
        float q[kBands]; bandPower(v, fs, q); l += 0.5f * loudness(q);
    }
    for (Vec& v : h) scale(v, 1.0f / std::max(1e-6f, l));
    for (Vec& v : h) if (v.size() > (size_t)((kRoomParts + 1) * kB)) { v.resize((size_t)((kRoomParts + 1) * kB)); fadeEnd(v, 0.2f); }
    return Kernel::make(h, kRoomParts);
}

}  // namespace pz
