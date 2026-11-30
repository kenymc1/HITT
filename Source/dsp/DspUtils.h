#pragma once
// HITT - small DSP building blocks shared by every module.
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>

namespace hitt
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g, float floorDb = -120.0f) noexcept
{
    return g > 1.0e-6f ? 20.0f * std::log10 (g) : floorDb;
}
inline float clampf (float x, float lo, float hi) noexcept { return std::min (hi, std::max (lo, x)); }
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * t; }

/** One-pole coefficient for a time constant in milliseconds. */
inline float timeToCoeff (float ms, double sr) noexcept
{
    if (ms <= 0.0f || sr <= 0.0) return 0.0f;
    return (float) std::exp (-1.0 / (0.001 * (double) ms * sr));
}

/** Exponential smoother, used for every gain that moves while audio plays. */
struct Smoother
{
    float value = 0.0f, target = 0.0f, coeff = 0.0f;
    void prepare (double sr, float ms) noexcept { coeff = timeToCoeff (ms, sr); }
    void reset (float v) noexcept { value = target = v; }
    void setTarget (float t) noexcept { target = t; }
    float next() noexcept { value = target + coeff * (value - target); return value; }
    bool isSettled (float eps = 1.0e-4f) const noexcept { return std::abs (value - target) < eps; }
};

/** Peak envelope follower with separate attack and release. */
struct EnvFollower
{
    float env = 0.0f, att = 0.0f, rel = 0.0f;
    void setTimes (float attackMs, float releaseMs, double sr) noexcept
    {
        att = timeToCoeff (attackMs, sr);
        rel = timeToCoeff (releaseMs, sr);
    }
    float process (float x) noexcept
    {
        const float c = x > env ? att : rel;
        env = x + c * (env - x);
        return env;
    }
    void reset() noexcept { env = 0.0f; }
};

/** RBJ biquad, transposed direct form II, up to two channels. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }

    inline float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    enum class Type { lowpass, highpass, bandpass, peak, lowShelf, highShelf };

    void design (Type t, double sr, double freq, double q, double gainDb = 0.0) noexcept
    {
        freq = std::min (freq, sr * 0.49);
        freq = std::max (freq, 5.0);
        const double w0 = 2.0 * 3.14159265358979323846 * freq / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        const double A = std::pow (10.0, gainDb / 40.0);
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;

        switch (t)
        {
            case Type::lowpass:
                B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::highpass:
                B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::bandpass: // 0 dB peak gain
                B0 = alpha; B1 = 0; B2 = -alpha;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::peak:
                B0 = 1 + alpha * A; B1 = -2 * cw; B2 = 1 - alpha * A;
                A0 = 1 + alpha / A; A1 = -2 * cw; A2 = 1 - alpha / A; break;
            case Type::lowShelf:
            {
                const double sq = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) - (A - 1) * cw + sq);
                B1 = 2 * A * ((A - 1) - (A + 1) * cw);
                B2 = A * ((A + 1) - (A - 1) * cw - sq);
                A0 = (A + 1) + (A - 1) * cw + sq;
                A1 = -2 * ((A - 1) + (A + 1) * cw);
                A2 = (A + 1) + (A - 1) * cw - sq; break;
            }
            case Type::highShelf:
            {
                const double sq = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) + (A - 1) * cw + sq);
                B1 = -2 * A * ((A - 1) + (A + 1) * cw);
                B2 = A * ((A + 1) + (A - 1) * cw - sq);
                A0 = (A + 1) - (A - 1) * cw + sq;
                A1 = 2 * ((A - 1) - (A + 1) * cw);
                A2 = (A + 1) - (A - 1) * cw - sq; break;
            }
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
};

/** First-order DC blocker. */
struct DcBlocker
{
    float r = 0.999f, x1[2] {}, y1[2] {};
    void prepare (double sr, float hz = 6.0f) noexcept { r = (float) std::exp (-2.0 * 3.14159265358979323846 * hz / sr); }
    void reset() noexcept { x1[0] = x1[1] = y1[0] = y1[1] = 0.0f; }
    inline float process (float x, int ch) noexcept
    {
        const float y = x - x1[ch] + r * y1[ch];
        x1[ch] = x; y1[ch] = y;
        return y;
    }
};

/** One-pole lowpass. */
struct OnePoleLP
{
    float a = 0.0f, z[2] {};
    void setCutoff (double sr, double hz) noexcept { a = (float) std::exp (-2.0 * 3.14159265358979323846 * std::min (hz, sr * 0.49) / sr); }
    void reset() noexcept { z[0] = z[1] = 0.0f; }
    inline float process (float x, int ch) noexcept { z[ch] = x + a * (z[ch] - x); return z[ch]; }
};

/** Integer delay line (per channel) used to keep dry paths time-aligned. */
struct IntDelay
{
    std::vector<float> buf[2];
    int size = 1, pos = 0, delay = 0;
    void prepare (int maxDelay)
    {
        size = std::max (1, maxDelay + 1);
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        pos = 0;
    }
    void setDelay (int d) noexcept { delay = std::clamp (d, 0, size - 1); }
    void reset() noexcept { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); pos = 0; }
    /** Push one sample on every channel first (call advance after the last channel). */
    inline float process (float x, int ch) noexcept
    {
        buf[ch][(size_t) pos] = x;
        int r = pos - delay; if (r < 0) r += size;
        return buf[ch][(size_t) r];
    }
    inline void advance() noexcept { if (++pos >= size) pos = 0; }
};

/** Small deterministic random generator (no allocation, audio-thread safe). */
struct FastRandom
{
    uint32_t state = 0x12345678u;
    inline float nextBipolar() noexcept
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (int32_t) state * (1.0f / 2147483648.0f);
    }
};

/** Smooth knee clipper. k = 0 is a hard clip at +-1, k = 1 is fully rounded.
    Small signals (|x| < 1-k) pass untouched. */
inline float kneeClip (float x, float k) noexcept
{
    const float a = std::abs (x);
    const float s = x < 0.0f ? -1.0f : 1.0f;
    if (k < 1.0e-4f) return s * std::min (a, 1.0f);
    if (a <= 1.0f - k) return x;
    if (a >= 1.0f + k) return s;
    const float d = a - (1.0f - k);
    return s * (a - d * d / (4.0f * k));
}
} // namespace hitt
