// pz_dsp.h - the small parts Pawnz is built from. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Everything here works on two channels and on chunks of at most kChunk samples. Nothing allocates.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace pz {

constexpr int kChunk = 32;
constexpr float kPi = 3.14159265358979f, kTwoPi = 6.28318530717959f, kTiny = 1e-18f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float dbGain(float db) { return std::exp(db * 0.115129255f); }
inline float smooth01(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
inline float softTanh(float x) { x = clampf(x, -3.0f, 3.0f); const float q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }
inline float coefMs(float ms, float sr, float n = 1.0f) { return 1.0f - std::exp(-n / (std::max(0.01f, ms) * 0.001f * sr)); }
inline float coefHz(float hz, float sr) { return 1.0f - std::exp(-kTwoPi * std::min(hz, 0.45f * sr) / sr); }
inline float flush(float x) { return (std::fabs(x) < 1e-20f || !std::isfinite(x)) ? 0.0f : x; }

// Four floats at once, the way both NEON and SSE like them (a compiler extension, no intrinsics).
typedef float F4 __attribute__((vector_size(16)));
inline F4 all4(float x) { return F4{ x, x, x, x }; }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }              // 0..1
    float bi() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }           // -1..1
};
inline uint32_t hash32(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16); }

// a slow random line: new targets at `hz`, joined by smooth curves. -1..1
struct Wander {
    float a = 0, b = 0, t = 1;
    float step(Rng& r, float hz, float dt)
    {
        t += hz * dt;
        if (t >= 1.0f) { t -= std::floor(t); a = b; b = r.bi(); }
        return a + (b - a) * smooth01(t);
    }
};

// Two-channel state variable filter (A. Simper's trapezoidal form): safe to sweep.
struct Svf {
    float s1[2] = {}, s2[2] = {}, a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    void clear() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    void core(float g, float k) { a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    static float warp(float hz, float sr) { return std::tan(kPi * clampf(hz, 8.0f, 0.46f * sr) / sr); }
    void low(float hz, float q, float sr) { core(warp(hz, sr), 1.0f / q); m0 = 0; m1 = 0; m2 = 1; }
    void high(float hz, float q, float sr) { const float k = 1.0f / q; core(warp(hz, sr), k); m0 = 1; m1 = -k; m2 = -1; }
    void band(float hz, float q, float sr) { const float k = 1.0f / q; core(warp(hz, sr), k); m0 = 0; m1 = k; m2 = 0; }
    void bell(float hz, float q, float db, float sr)
    {
        const float A = std::exp(db * 0.0575646273f), k = 1.0f / (q * A);
        core(warp(hz, sr), k); m0 = 1; m1 = k * (A * A - 1.0f); m2 = 0;
    }
    void highShelf(float hz, float db, float sr)
    {
        const float A = std::exp(db * 0.0575646273f), k = 1.41421356f;
        core(warp(hz, sr) * std::sqrt(A), k); m0 = A * A; m1 = k * (1.0f - A) * A; m2 = 1.0f - A * A;
    }
    inline float tick(int c, float x)
    {
        const float v3 = x - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
        s1[c] = 2.0f * v1 - s1[c]; s2[c] = 2.0f * v2 - s2[c];
        return m0 * x + m1 * v1 + m2 * v2;
    }
    void run(float* L, float* R, int n)
    {
        F4 p = { s1[0], s1[1], 0, 0 }, q = { s2[0], s2[1], 0, 0 };
        const F4 A1 = all4(a1), A2 = all4(a2), A3 = all4(a3), M0 = all4(m0), M1 = all4(m1), M2 = all4(m2);
        for (int i = 0; i < n; ++i)
        {
            const F4 x = { L[i], R[i], 0, 0 }, v3 = x - q, v1 = A1 * p + A2 * v3, v2 = q + A2 * p + A3 * v3;
            p = v1 + v1 - p; q = v2 + v2 - q;
            const F4 y = M0 * x + M1 * v1 + M2 * v2;
            L[i] = y[0]; R[i] = y[1];
        }
        s1[0] = p[0]; s1[1] = p[1]; s2[0] = q[0]; s2[1] = q[1];
        for (int c = 0; c < 2; ++c) { s1[c] = flush(s1[c]); s2[c] = flush(s2[c]); }
    }
};

// First-order shelf and its exact inverse: what the record amplifier adds, the playback amplifier takes away again.
struct Emphasis {
    float b0 = 1, b1 = 0, a1 = 0, z[2] = {}, y[2] = {}, u[2] = {}, v[2] = {};
    void set(float hz, float gain, float sr)                           // gain above hz, 1 below
    {
        const float w = std::tan(kPi * std::min(hz, 0.4f * sr) / sr);   // H = (1 + g s) / (1 + s), s normalised to w / gain^.5
        const float p = w * std::sqrt(gain), q = w / std::sqrt(gain);    // pole and zero, so the middle stays put
        const float d = 1.0f / (1.0f + p);
        b0 = (p / q) * (1.0f + q) * d; b1 = (p / q) * (q - 1.0f) * d; a1 = (p - 1.0f) * d;
    }
    void clear() { for (int c = 0; c < 2; ++c) z[c] = y[c] = u[c] = v[c] = 0; }
    inline float pre(int c, float x) { const float o = b0 * x + b1 * z[c] - a1 * y[c]; z[c] = x; y[c] = o; return o; }
    inline float de(int c, float x) { const float o = (x + a1 * u[c] - b1 * v[c]) / b0; u[c] = x; v[c] = o; return o; }
};

// Halfband resampler by two, linear phase; up and down together delay by kHbDelay samples.
constexpr int kHb = 6, kHbDelay = 2 * kHb - 1;
struct Halfband {
    float c[kHb], x[2][64] = {}, e[2][64] = {}, o[2][64] = {};
    Halfband()
    {
        float sum = 0;
        for (int k = 0; k < kHb; ++k)
        {
            const float t = (float)k + 0.5f, w = 0.5f + 0.5f * std::cos(kPi * t / ((float)kHb + 0.35f));
            c[k] = std::sin(kPi * t) / (kPi * t) * std::pow(w, 0.72f);
            sum += 2.0f * c[k];
        }
        for (float& q : c) q /= sum;
    }
    void clear() { std::memset(x, 0, sizeof x); std::memset(e, 0, sizeof e); std::memset(o, 0, sizeof o); }
    void fill(float v) { for (int c2 = 0; c2 < 2; ++c2) for (int i = 0; i < 64; ++i) e[c2][i] = o[c2][i] = v; }
    void up(int ch, const float* in, float* even, float* odd, int n)
    {
        float* h = x[ch];
        std::memcpy(h + 2 * kHb, in, sizeof(float) * (size_t)n);
        const float* p = h + kHb;                                       // p[i] = the input kHb samples ago
        for (int i = 0; i < n; ++i)
        {
            float s = 0;
            for (int k = 0; k < kHb; ++k) s += c[k] * (p[i - k] + p[i + 1 + k]);
            even[i] = p[i]; odd[i] = s;
        }
        std::memmove(h, h + n, sizeof(float) * 2 * kHb);
    }
    void down(int ch, const float* even, const float* odd, float* out, int n)
    {
        float *he = e[ch], *ho = o[ch];
        std::memcpy(he + 2 * kHb, even, sizeof(float) * (size_t)n);
        std::memcpy(ho + 2 * kHb, odd, sizeof(float) * (size_t)n);
        const float *pe = he + kHb + 1, *po = ho + kHb + 1;
        for (int i = 0; i < n; ++i)
        {
            float s = 0;
            for (int k = 0; k < kHb; ++k) s += c[k] * (po[i - 1 - k] + po[i + k]);
            out[i] = 0.5f * (pe[i] + s);
        }
        std::memmove(he, he + n, sizeof(float) * 2 * kHb);
        std::memmove(ho, ho + n, sizeof(float) * 2 * kHb);
    }
};

}  // namespace pz
