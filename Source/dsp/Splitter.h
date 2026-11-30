#pragma once
// HITT - complementary band splitter.
//
// Produces K cumulative lowpass outputs plus the (time-aligned) full-band signal.
// Bands are formed by subtraction, so they always sum back to the input exactly:
//   band0 = low[0], band1 = low[1] - low[0], ..., bandK = full - low[K-1]
//
// Zero Latency mode : Linkwitz-Riley style 4th-order IIR lowpasses, no delay.
// Linear Phase mode : symmetric windowed-sinc FIR lowpasses; full-band path is
//                     delayed by the FIR group delay, which is reported as latency.
#include "DspUtils.h"

namespace hitt
{
template <int K>
class MultiSplitter
{
public:
    static int firHalfLengthFor (double sr) noexcept
    {
        return std::min (512, std::max (64, (int) std::lround (sr * 0.0107)));
    }

    void prepare (double sampleRate, const std::array<float, K>& cutoffsHz)
    {
        sr = sampleRate;
        cutoffs = cutoffsHz;
        half = firHalfLengthFor (sr);
        N = 2 * half + 1;

        for (int k = 0; k < K; ++k)
        {
            iirA[k].design (Biquad::Type::lowpass, sr, cutoffs[(size_t) k], 0.70710678);
            iirB[k] = iirA[k];
            designFir (k);
        }
        for (auto& h : hist) h.assign ((size_t) (2 * N), 0.0f);
        reset();
    }

    void setLinearPhase (bool lp) noexcept { linear = lp; }
    bool isLinearPhase() const noexcept { return linear; }
    int latency() const noexcept { return linear ? half : 0; }

    void reset() noexcept
    {
        for (int k = 0; k < K; ++k) { iirA[k].reset(); iirB[k].reset(); }
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        pos[0] = pos[1] = 0;
    }

    /** Process one sample of one channel. */
    inline void process (int ch, float x, float* lows, float& full) noexcept
    {
        if (! linear)
        {
            for (int k = 0; k < K; ++k)
                lows[k] = iirB[k].process (iirA[k].process (x, ch), ch);
            full = x;
            return;
        }

        auto& h = hist[(size_t) ch];
        int p = pos[ch] + 1; if (p >= N) p = 0;
        pos[ch] = p;
        h[(size_t) p] = x;
        h[(size_t) (p + N)] = x;
        const float* w = h.data() + p + 1; // oldest .. newest, length N

        for (int k = 0; k < K; ++k)
            lows[k] = dot (fir[(size_t) k].data(), w, N);

        full = w[half];
    }

private:
    static inline float dot (const float* a, const float* b, int n) noexcept
    {
        float s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;
        int i = 0;
        for (; i + 8 <= n; i += 8)
        {
            s0 += a[i] * b[i];         s1 += a[i + 1] * b[i + 1];
            s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3];
            s4 += a[i + 4] * b[i + 4]; s5 += a[i + 5] * b[i + 5];
            s6 += a[i + 6] * b[i + 6]; s7 += a[i + 7] * b[i + 7];
        }
        for (; i < n; ++i) s0 += a[i] * b[i];
        return ((s0 + s1) + (s2 + s3)) + ((s4 + s5) + (s6 + s7));
    }

    void designFir (int k)
    {
        auto& h = fir[(size_t) k];
        h.assign ((size_t) N, 0.0f);
        const double fc = std::min ((double) cutoffs[(size_t) k], sr * 0.45) / sr; // cycles/sample
        double sum = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const double m = i - half;
            const double sinc = m == 0 ? 2.0 * fc : std::sin (2.0 * 3.14159265358979323846 * fc * m) / (3.14159265358979323846 * m);
            // Blackman window
            const double w = 0.42 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * i / (N - 1))
                                  + 0.08 * std::cos (4.0 * 3.14159265358979323846 * i / (N - 1));
            h[(size_t) i] = (float) (sinc * w);
            sum += sinc * w;
        }
        for (auto& c : h) c = (float) (c / sum); // unity gain at DC
    }

    double sr = 44100.0;
    std::array<float, K> cutoffs {};
    bool linear = false;
    int half = 256, N = 513;
    Biquad iirA[K], iirB[K];
    std::array<std::vector<float>, K> fir;
    std::array<std::vector<float>, 2> hist;
    int pos[2] {};
};
} // namespace hitt
