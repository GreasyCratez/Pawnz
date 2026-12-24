// pz_conv.h - convolution without latency: the first 256 taps directly, the rest in FFT blocks of 256. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// The spectra of the input are kept, not those of the output, so a new impulse is right from its first sample: it is
// faded in over the old one with its whole ringing in place. The work of a long tail is spread over the block.
// Kernel::make() allocates (worker thread); Conv::run() does not.

#pragma once

#include "pz_dsp.h"
#include <vector>

namespace pz {

constexpr int kB = 256, kBins = 260;                                   // block; bins of a real 512 point FFT, padded to fours

inline F4 load4(const float* p) { F4 v; std::memcpy(&v, p, 16); return v; }
inline void store4(float* p, F4 v) { std::memcpy(p, &v, 16); }

// real FFT of 512 through a complex one of 256 (Stockham, split arrays)
class Fft
{
    static constexpr int M = kB;
    float c[8][M / 2], s[8][M / 2], tc[M + 1], ts[M + 1];
    static void pass(const float* xr, const float* xi, float* yr, float* yi, const float* wr, const float* wi, int m)
    {
        const int h = M / 2;                                           // m: how many copies share a twiddle
        if (m >= 4)
            for (int k = 0; k < h; k += m)
            {
                const F4 cw = all4(wr[k]), sw = all4(wi[k]);
                for (int j = 0; j < m; j += 4)
                {
                    const F4 ar = load4(xr + k + j), ai = load4(xi + k + j), br = load4(xr + k + j + h), bi = load4(xi + k + j + h);
                    const F4 dr = ar - br, di = ai - bi;
                    store4(yr + 2 * k + j, ar + br); store4(yi + 2 * k + j, ai + bi);
                    store4(yr + 2 * k + j + m, dr * cw - di * sw); store4(yi + 2 * k + j + m, dr * sw + di * cw);
                }
            }
        else
            for (int k = 0; k < h; k += m)
                for (int j = 0; j < m; ++j)
                {
                    const float ar = xr[k + j], ai = xi[k + j], br = xr[k + j + h], bi = xi[k + j + h], dr = ar - br, di = ai - bi;
                    yr[2 * k + j] = ar + br; yi[2 * k + j] = ai + bi;
                    yr[2 * k + j + m] = dr * wr[k] - di * wi[k]; yi[2 * k + j + m] = dr * wi[k] + di * wr[k];
                }
    }
    void complex256(float* r, float* i, float* r2, float* i2) const    // the result lands in r, i (eight passes)
    {
        for (int p = 0; p < 8; ++p) { pass(r, i, r2, i2, c[p], s[p], 1 << p); std::swap(r, r2); std::swap(i, i2); }
    }
public:
    Fft()
    {
        for (int p = 0; p < 8; ++p) for (int k = 0; k < M / 2; ++k) { const double a = -2.0 * 3.14159265358979 * (double)((k >> p) << p) / M; c[p][k] = (float)std::cos(a); s[p][k] = (float)std::sin(a); }
        for (int k = 0; k <= M; ++k) { const double a = -3.14159265358979 * k / M; tc[k] = (float)std::cos(a); ts[k] = (float)std::sin(a); }
    }
    void forward(const float* x, float* re, float* im) const           // x[512] -> 257 bins
    {
        float r[M], i[M], r2[M], i2[M];
        for (int k = 0; k < M; ++k) { r[k] = x[2 * k]; i[k] = x[2 * k + 1]; }
        complex256(r, i, r2, i2);
        for (int k = 0; k <= M; ++k)
        {
            const int a = k & (M - 1), b = (M - k) & (M - 1);
            const float er = 0.5f * (r[a] + r[b]), ei = 0.5f * (i[a] - i[b]), dr = 0.5f * (i[a] + i[b]), di = -0.5f * (r[a] - r[b]);
            re[k] = er + dr * tc[k] - di * ts[k]; im[k] = ei + dr * ts[k] + di * tc[k];
        }
        for (int k = M + 1; k < kBins; ++k) re[k] = im[k] = 0;
    }
    void inverse(const float* re, const float* im, float* x) const     // 257 bins -> x[512], scaled
    {
        float r[M], i[M], r2[M], i2[M];
        const float g = 1.0f / (float)M;
        for (int k = 0; k < M; ++k)
        {
            const float ar = re[k], ai = im[k], br = re[M - k], bi = -im[M - k];
            const float er = 0.5f * (ar + br), ei = 0.5f * (ai + bi), pr = 0.5f * (ar - br), pi = 0.5f * (ai - bi);
            const float dr = pr * tc[k] + pi * ts[k], di = pi * tc[k] - pr * ts[k];
            r[k] = (er - di) * g; i[k] = -(ei + dr) * g;                // conjugated, so the forward transform inverts
        }
        complex256(r, i, r2, i2);
        for (int k = 0; k < M; ++k) { x[2 * k] = r[k]; x[2 * k + 1] = -i[k]; }
    }
};
inline const Fft& theFft() { static const Fft f; return f; }

struct Kernel
{
    int ch = 1, parts = 0;
    std::vector<float> head, spec;                                     // head: ch * 256 taps, newest last; spec: ch * parts * (re, im)
    std::vector<float> makeup;                                         // place kernels: a level correction for every gadget
    const float* re(int c, int p) const { return &spec[(size_t)((c * parts + p) * 2 * kBins)]; }
    static Kernel* make(const std::vector<std::vector<float>>& h, int maxParts)
    {
        Kernel* k = new Kernel;
        k->ch = (int)h.size();
        size_t n = 0;
        for (auto& v : h) n = std::max(n, v.size());
        k->parts = std::min(maxParts, n > (size_t)kB ? (int)((n - 1) / (size_t)kB) : 0);
        k->head.assign((size_t)(k->ch * kB), 0.0f);
        k->spec.assign((size_t)(k->ch * k->parts * 2 * kBins), 0.0f);
        for (int c = 0; c < k->ch; ++c)
        {
            const std::vector<float>& v = h[(size_t)c];
            for (int i = 0; i < kB && i < (int)v.size(); ++i) k->head[(size_t)(c * kB + kB - 1 - i)] = v[(size_t)i];
            for (int p = 0; p < k->parts; ++p)
            {
                float x[2 * kB] = {};
                for (int i = 0; i < kB; ++i) { const size_t j = (size_t)((p + 1) * kB + i); if (j < v.size()) x[i] = v[j]; }
                float* q = &k->spec[(size_t)((c * k->parts + p) * 2 * kBins)];
                theFft().forward(x, q, q + kBins);
            }
        }
        return k;
    }
};

class Conv
{
    struct Voice { const Kernel* k = nullptr; float tail[2][kB] = {}, acc[2][2 * kBins] = {}; int done = 0; };
    Voice v[2];
    std::vector<float> X;
    int ring = 1, w = 0, pos = 0, a = 0, fade = 0, fadeLen = 128;
    float line[2 * kB] = {}, frame[2 * kB] = {};                       // the direct part's history (twice), the FFT's frame

    const float* spec(int back) const { int i = w - back; if (i < 0) i += ring; return &X[(size_t)(i * 2 * kBins)]; }
    static void mac(float* y, const float* h, const float* x)
    {
        for (int i = 0; i < kBins; i += 4)
        {
            const F4 hr = load4(h + i), hi = load4(h + kBins + i), xr = load4(x + i), xi = load4(x + kBins + i);
            store4(y + i, load4(y + i) + hr * xr - hi * xi);
            store4(y + kBins + i, load4(y + kBins + i) + hr * xi + hi * xr);
        }
    }
    void add(Voice& q, int from, int to, int shift)                    // partitions from..to-1; shift 1: for the block after this one
    {
        for (int p = from; p < to; ++p) { const float* x = spec(p - shift); for (int c = 0; c < q.k->ch; ++c) mac(q.acc[c], q.k->re(c, p), x); }
    }
    void finish(Voice& q)
    {
        float y[2 * kB];
        for (int c = 0; c < q.k->ch; ++c) { theFft().inverse(q.acc[c], q.acc[c] + kBins, y); std::memcpy(q.tail[c], y + kB, sizeof q.tail[c]); }
        std::memset(q.acc, 0, sizeof q.acc);
        q.done = 1;
    }
    void whole(Voice& q) { std::memset(q.acc, 0, sizeof q.acc); if (q.k->parts) { add(q, 0, q.k->parts, 0); finish(q); } else { std::memset(q.tail, 0, sizeof q.tail); q.done = 0; } }
    void boundary()
    {
        w = w + 1 == ring ? 0 : w + 1;
        float* x = &X[(size_t)(w * 2 * kBins)];
        theFft().forward(frame, x, x + kBins);
        std::memmove(frame, frame + kB, sizeof(float) * kB);
        for (int i = 0; i < (fade > 0 ? 2 : 1); ++i)
        {
            Voice& q = v[i == 0 ? a : 1 - a];
            if (!q.k || !q.k->parts) continue;
            add(q, std::max(1, q.done), q.k->parts, 0);                 // (whatever was left over: normally nothing)
            add(q, 0, 1, 0);
            finish(q);
        }
        pos = 0;
    }
    void slice(Voice& q, int n)
    {
        if (!q.k || q.done >= q.k->parts || q.done < 1) return;
        const int left = std::max(1, (kB - pos) / std::max(1, n)), m = std::min(q.k->parts, q.done + (q.k->parts - q.done + left - 1) / left);
        add(q, q.done, m, 1); q.done = m;
    }
public:
    void setup(int maxParts) { ring = std::max(1, maxParts); X.assign((size_t)(ring * 2 * kBins), 0.0f); clear(); v[0].k = v[1].k = nullptr; }
    void clear()
    {
        std::fill(X.begin(), X.end(), 0.0f); std::memset(line, 0, sizeof line); std::memset(frame, 0, sizeof frame);
        for (Voice& q : v) { std::memset(q.tail, 0, sizeof q.tail); std::memset(q.acc, 0, sizeof q.acc); q.done = 0; }
        pos = 0; w = 0; fade = 0;
        if (v[a].k && v[a].k->parts) v[a].done = 1;
    }
    bool busy() const { return fade > 0; }
    const Kernel* now() const { return v[a].k; }
    const Kernel* old() const { return fade > 0 ? v[1 - a].k : nullptr; }
    void hard(const Kernel* k) { fade = 0; v[a].k = k; v[1 - a].k = nullptr; if (k) whole(v[a]); }
    void to(const Kernel* k, int len)                                  // only while !busy()
    {
        if (k == v[a].k) return;
        if (!v[a].k || !k) { hard(k); return; }
        a = 1 - a; v[a].k = k; whole(v[a]); fade = fadeLen = len;
    }
    // in: n <= kChunk samples; outL (and outR when the kernel has two channels) are written
    void run(const float* in, float* outL, float* outR, int n)
    {
        int at = 0;
        while (at < n)
        {
            const int m = std::min(n - at, kB - pos);
            slice(v[a], m); if (fade > 0) slice(v[1 - a], m);
            for (int i = 0; i < m; ++i)
            {
                const int q = pos + i;
                const float x = in[at + i];
                line[q] = line[q + kB] = x;
                frame[kB + q] = x;
                float y[2] = { 0, 0 };
                one(v[a], q, y);
                if (fade > 0)
                {
                    float z[2] = { 0, 0 };
                    one(v[1 - a], q, z);
                    const float g = (float)fade / (float)fadeLen;
                    y[0] += (z[0] - y[0]) * g; y[1] += (z[1] - y[1]) * g;
                    if (--fade == 0) v[1 - a].k = nullptr;
                }
                outL[at + i] = y[0];
                if (outR) outR[at + i] = v[a].k && v[a].k->ch > 1 ? y[1] : y[0];
            }
            pos += m; at += m;
            if (pos == kB) boundary();
        }
    }
private:
    void one(const Voice& q, int at, float* y) const
    {
        if (!q.k) return;
        const float* x = line + at + 1;                                // 256 samples, the newest last
        for (int c = 0; c < q.k->ch; ++c)
        {
            const float* h = &q.k->head[(size_t)(c * kB)];
            F4 s = all4(0), t = all4(0);
            for (int i = 0; i < kB; i += 8) { s += load4(x + i) * load4(h + i); t += load4(x + i + 4) * load4(h + i + 4); }
            s += t;
            y[c] = (s[0] + s[1]) + (s[2] + s[3]) + (q.k->parts ? q.tail[c][at] : 0.0f);
        }
    }
};

}  // namespace pz
