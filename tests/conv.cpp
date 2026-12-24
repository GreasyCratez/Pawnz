// The block convolver against the sum written out, with changes of impulse in the middle.
#include "../src/pz_conv.h"
#include <cstdio>
using namespace pz;
int main()
{
    Rng r; int bad = 0;
    auto noise = [&](int n, float d) { std::vector<float> v((size_t)n); for (int i = 0; i < n; ++i) v[(size_t)i] = r.bi() * std::exp(-(float)i / d) * 0.2f; return v; };
    for (int len : { 40, 256, 257, 700, 2300, 60000 })
    {
        std::vector<std::vector<float>> A = { noise(len, len * .3f), noise(len, len * .3f) }, B = { noise(len + 300, len * .2f), noise(len + 300, len * .2f) };
        Kernel *ka = Kernel::make(A, 300), *kb = Kernel::make(B, 300);
        Conv* c = new Conv; c->setup(300); c->hard(ka);
        const int N = 9000, sw = 5003; std::vector<float> x((size_t)N), L((size_t)N), R((size_t)N);
        for (float& q : x) q = r.bi();
        int at = 0;
        while (at < N) { if (at == sw) c->to(kb, 128); int n = 1 + (int)(r.uni() * 31.9f); if (at < sw) n = std::min(n, sw - at); n = std::min(n, N - at); c->run(&x[(size_t)at], &L[(size_t)at], &R[(size_t)at], n); at += n; }
        double e = 0, p = 0;
        for (int i = 0; i < N; i += 7)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto sum = [&](const std::vector<float>& h) { double y = 0; for (int k = 0; k <= i && k < (int)h.size(); ++k) y += (double)h[(size_t)k] * x[(size_t)(i - k)]; return y; };
                double y = i < sw ? sum(A[(size_t)ch]) : sum(B[(size_t)ch]);
                if (i >= sw && i < sw + 128) { const double g = (128 - (i - sw)) / 128.0; y += (sum(A[(size_t)ch]) - y) * g; }
                e = std::max(e, std::fabs(y - (ch ? R : L)[(size_t)i])); p = std::max(p, std::fabs(y));
            }
        std::printf("%6d taps: largest error %.2e of %.2f\n", len, e, p);
        if (e > 2e-5 * p + 1e-6) ++bad;
        delete c; delete ka; delete kb;
    }
    std::printf(bad ? "CONV: FAILED\n" : "CONV: ok\n");
    return bad;
}
