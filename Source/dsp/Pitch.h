#pragma once
// HITT - PITCH: tunes drums up or down.
//
// It reads your audio back from a short buffer at a different speed. Each new
// hit restarts the read at the start of that hit, so the attack stays where it
// was and the body of the hit is what gets tuned. Between hits, short
// crossfades keep the read close to the present.
//
// In Zero Latency mode it adds no delay: tuning down keeps the attack exactly
// on time, tuning up lands the attack a few milliseconds late. In Linear Phase
// mode it reports 20 ms of latency, which Live compensates, so tuning up is on
// time as well.
#include "Modules.h"

namespace hitt
{
class PitchModule final : public ModuleBase
{
public:
    enum Mode { clean = 0, tape, varispeed, octaveDown, octaveUp, glide };

    void prepare (double s, int, int) override
    {
        sr = s;
        int size = 1;
        while (size < (int) (2.6 * sr)) size <<= 1;
        mask = size - 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        fast.setTimes (0.3f, 30.0f, sr);
        slow.setTimes (20.0f, 160.0f, sr);
        semiSm.prepare (sr, 30.0f);
        wowLp.setCutoff (sr, 0.8);
        tapeLp.setCutoff (sr, 13000.0);
        lastBody = 99.0f;
        setLinearPhase (false);
    }

    void setLinearPhase (bool lp) override
    {
        lat = lp ? (float) std::round (0.020 * sr) : 0.0f;
        reset();
    }

    void reset() override
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        wp = 0;
        fast.reset(); slow.reset();
        holdoff = 0;
        a = Tap { true, startDelay (1.0f, true), 0.0f, 1.0e9f };
        b = Tap {};
        xf = 1.0f; xfStep = 0.0f;
        semiSm.reset (0.0f);
        hitAge = 1.0e9f; hitDrift = 0.0f; walk = 0.0f;
        wowPh = 0.0f; flPh = 0.0f;
        lowShelf.reset(); highShelf.reset(); tapeLp.reset(); wowLp.reset();
        hits = 0;
    }

    float latency() const override { return lat; }
    int hits = 0; // number of hits detected (for tests)

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        mode = std::clamp (mode, 0, 5);
        const auto& pp = p.pitch;
        const float octave = mode == octaveDown ? -12.0f : (mode == octaveUp ? 12.0f : 0.0f);
        const float target = clampf (pp.semis + pp.cents * 0.01f + octave, -24.0f, 24.0f);
        const float glideMs = std::max (1.0f, pp.glideMs);
        semiSm.prepare (sr, mode == glide ? 30.0f : glideMs * 0.35f);
        semiSm.setTarget (target);
        const float glideC = (float) std::exp (-1.0 / (glideMs * 0.001 * sr / 3.0));
        const float drift = clampf (pp.drift, 0.0f, 1.0f);
        const float W = (float) ((mode == tape ? 0.045 : 0.035) * sr);   // how far a read may drift from the present
        const float hitTravel = (float) ((mode == varispeed ? 1.6 : 0.12) * sr);
        const float X = (float) (0.012 * sr);                              // splice crossfade
        const float walkC = (float) std::exp (-1.0 / (0.4 * sr));

        if (std::abs (pp.body - lastBody) > 0.001f)
        {
            lowShelf.design (Biquad::Type::lowShelf, sr, 220.0, 0.7, 6.0 * pp.body);
            highShelf.design (Biquad::Type::highShelf, sr, 3500.0, 0.7, -4.0 * pp.body);
            lastBody = pp.body;
        }
        const bool bodyOn = std::abs (pp.body) > 0.005f;

        for (int i = 0; i < n; ++i)
        {
            // write, and listen for hits
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) { buf[(size_t) c][(size_t) wp] = ch[c][i]; mono += ch[c][i]; }
            mono = std::abs (mono / (float) numCh);
            const float f = fast.process (mono), sl = slow.process (mono);
            bool onset = false;
            if (holdoff > 0) --holdoff;
            else if (f > 0.003f && f > sl * 2.0f) { onset = true; holdoff = (int) (0.06 * sr); ++hits; }

            // the pitch right now, in semitones
            float semis = semiSm.next();
            if (mode == glide) semis = target * (1.0f - std::pow (glideC, hitAge));
            if (drift > 0.0f)
            {
                walk = rng.nextBipolar() * 0.02f + walkC * walk;
                semis += drift * (hitDrift * 0.3f + clampf (walk * 4.0f, -1.0f, 1.0f) * 0.08f);
            }
            if (mode == tape)
            {
                wowPh += 0.55f / (float) sr; if (wowPh > 1.0f) wowPh -= 1.0f;
                flPh += 6.5f / (float) sr;   if (flPh > 1.0f) flPh -= 1.0f;
                semis += (0.04f + 0.10f * drift) * std::sin (kTwoPi * wowPh) + 0.015f * std::sin (kTwoPi * flPh);
            }
            const float r = std::exp2 (semis / 12.0f);
            hitAge += 1.0f;

            if (onset)
            {
                hitAge = 0.0f;
                hitDrift = rng.nextBipolar();
                const float rNew = mode == glide ? 1.0f : r;
                startSplice (Tap { true, startDelay (rNew, true), 0.0f, hitTravel }, (float) (0.002 * sr));
            }
            else if (xf >= 1.0f && needsSplice (a, r, X))
                startSplice (Tap { true, startDelay (r, false), 0.0f, W }, X);

            float out[2] {};
            float ga = 1.0f, gb = 0.0f;
            if (xf < 1.0f)
            {
                xf = std::min (1.0f, xf + xfStep);
                ga = std::cos (0.5f * kPi * xf); gb = std::sin (0.5f * kPi * xf);
            }
            for (int c = 0; c < numCh; ++c)
            {
                float y = ga * read (c, a.d);
                if (gb > 0.0f && b.on) y += gb * read (c, b.d);
                out[c] = y;
            }
            advance (a, r);
            if (b.on) advance (b, r);
            if (xf >= 1.0f && b.on) { a = b; b = Tap {}; }

            for (int c = 0; c < numCh; ++c)
            {
                float y = out[c];
                if (mode == tape) y = tapeLp.process (std::tanh (y * 1.2f) * (1.0f / 1.2f), c);
                if (bodyOn) y = highShelf.process (lowShelf.process (y, c), c);
                ch[c][i] = y;
            }
            wp = (wp + 1) & mask;
        }
        meterDb.store (semiSm.value);
    }

private:
    struct Tap { bool on = false; float d = 0.0f, travelled = 0.0f, maxTravel = 0.0f; };

    /** Where a new read starts. A hit read starts lined up with the hit; tuning up needs a little room to catch up. */
    float startDelay (float r, bool hit) const
    {
        const float dmin = 3.0f;
        const float up = (float) (0.012 * sr);
        if (r <= 1.0f) return lat;                                                  // tuning down never needs to wait
        if (hit) return std::max (lat, up);
        return dmin + (float) (0.035 * sr);
    }

    bool needsSplice (const Tap& t, float r, float X) const
    {
        if (r > 1.0f) return t.d < 3.0f + (r - 1.0f) * X + 1.0f;                   // caught up with the present
        return t.travelled > t.maxTravel || t.d > (float) mask - 8.0f;             // drifted far enough behind
    }

    void startSplice (Tap t, float lengthSamples)
    {
        if (! b.on && std::abs (t.d - a.d) < 0.5f)       // already reading from the same place: no crossfade needed
        {
            a.travelled = 0.0f; a.maxTravel = t.maxTravel;
            return;
        }
        if (b.on) { a = b; }      // a splice already running: jump to its end
        b = t;
        xf = 0.0f;
        xfStep = 1.0f / std::max (1.0f, lengthSamples);
    }

    static void advance (Tap& t, float r) noexcept
    {
        t.d += 1.0f - r;
        t.travelled += std::abs (1.0f - r);
        if (t.d < 0.0f) t.d = 0.0f;
    }

    float read (int c, float d) const noexcept
    {
        const auto& B = buf[(size_t) c];
        const float pos = (float) wp - d;
        const float fl = std::floor (pos);
        const float t = pos - fl;
        const int i1 = (int) fl;
        if (d < 2.0f)   // close to the present: linear, never reads past the newest sample
            return B[(size_t) (i1 & mask)] + t * (B[(size_t) ((i1 + 1) & mask)] - B[(size_t) (i1 & mask)]);
        const float y0 = B[(size_t) ((i1 - 1) & mask)], y1 = B[(size_t) (i1 & mask)];
        const float y2 = B[(size_t) ((i1 + 1) & mask)], y3 = B[(size_t) ((i1 + 2) & mask)];
        // 4-point Hermite
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    double sr = 44100.0;
    std::array<std::vector<float>, 2> buf;
    int mask = 0, wp = 0;
    float lat = 0.0f;
    EnvFollower fast, slow;
    int holdoff = 0;
    Tap a, b;
    float xf = 1.0f, xfStep = 0.0f;
    Smoother semiSm;
    float hitAge = 1.0e9f, hitDrift = 0.0f, walk = 0.0f, wowPh = 0.0f, flPh = 0.0f;
    Biquad lowShelf, highShelf;
    OnePoleLP tapeLp, wowLp;
    float lastBody = 99.0f;
    FastRandom rng;
};
} // namespace hitt
