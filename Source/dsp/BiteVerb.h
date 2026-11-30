#pragma once
// HITT - BITE (a noise or sample burst on every snare and hat) and VERB (room and reverb).
// Both are added in 0.3. Like every module they process in place; the ModuleSlot handles
// input, mix and bypass. Each adds to the dry sound, so the module MIX sets how much you hear.
#include "Modules.h"
#include <memory>

namespace hitt
{
//==============================================================================
/** A sound the user loaded for BITE's "Your Sample" source (mono, at its own sample rate). */
struct BiteSample
{
    std::vector<float> data;
    double rate = 44100.0;
};

/** Pink noise (Paul Kellet's economy filter). */
struct PinkNoise
{
    float b0 = 0, b1 = 0, b2 = 0;
    inline float process (float white) noexcept
    {
        b0 = 0.99765f * b0 + white * 0.0990460f;
        b1 = 0.96300f * b1 + white * 0.2965164f;
        b2 = 0.57000f * b2 + white * 1.0526913f;
        return (b0 + b1 + b2 + white * 0.1848f) * 0.25f;
    }
    void reset() noexcept { b0 = b1 = b2 = 0; }
};

//==============================================================================
// BITE - listens for snares and hats and layers a short burst of noise or a sample on each one.
class BiteModule final : public ModuleBase
{
public:
    enum Source { white = 0, pink, tapeHiss, vinyl, clap, shaker, crunch, userSample, numSources };

    ~BiteModule() override
    {
        delete pending.exchange (nullptr);
        delete garbage.exchange (nullptr);
        delete current;
    }

    void prepare (double s, int, int) override
    {
        sr = s;
        det1.design (Biquad::Type::highpass, sr, 1500.0, 0.707);
        det2 = det1;
        fast.setTimes (0.2f, 12.0f, sr);
        slow.setTimes (20.0f, 140.0f, sr);
        program.setTimes (5.0f, 400.0f, sr);
        lastMode = -1; lastTone = 99.0f;
        reset();
    }
    void setLinearPhase (bool) override {}
    float latency() const override { return 0.0f; }
    void reset() override
    {
        det1.reset(); det2.reset(); fast.reset(); slow.reset(); program.reset();
        for (auto* f : { &srcA, &srcB, &srcA2, &srcB2, &toneLp, &toneHp }) f->reset();
        pinkA.reset(); pinkB.reset();
        env = 0; amp = 0; t = 1.0e3f; holdoff = 0; attack = 1; pos = 1.0e9; held = { 0, 0 }; holdCount = 0;
        meterDb.store (-60.0f);
    }

    /** Message thread: hand over a new user sample (nullptr clears it). */
    void setSample (std::unique_ptr<BiteSample> s)
    {
        delete pending.exchange (s != nullptr ? s.release() : new BiteSample());
    }
    /** Message thread: frees a sample the audio thread has finished with. */
    void collectGarbage() { delete garbage.exchange (nullptr); }
    bool hasSample() const noexcept { return hasUserSample.load(); }

    int triggerCount = 0; // hits that fired a burst (for tests)

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        // pick up a newly loaded sample (the old one is freed on the message thread)
        if (pending.load (std::memory_order_acquire) != nullptr && garbage.load (std::memory_order_acquire) == nullptr)
            if (auto* fresh = pending.exchange (nullptr))
            {
                garbage.store (current);
                if (fresh->data.empty()) { delete fresh; fresh = nullptr; }
                current = fresh;
                hasUserSample.store (current != nullptr);
                pos = 1.0e9;
            }

        const auto& b = p.bite;
        mode = std::clamp (mode, 0, (int) numSources - 1);
        if (mode != lastMode) designSource (mode);
        if (std::abs (b.tone - lastTone) > 0.005f) designTone (b.tone);

        const float thr = dbToGain (b.triggerDb);
        const float decayC = (float) std::exp (-6.9 / (std::max (5.0f, b.lengthMs) * 0.001 * sr));
        const float attackStep = 1.0f / (0.0007f * (float) sr);
        const float width = clampf (b.width, 0.0f, 1.5f) * 0.7f;
        const float norm = 1.0f / std::sqrt (1.0f + width * width);
        const float gain = 2.2f * b.amount;
        const float dt = 1.0f / (float) sr;
        float peak = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) mono += ch[c][i];
            mono = mono / (float) numCh * detectorGain;
            const float hi = std::abs (det2.process (det1.process (mono, 0), 0));
            const float f = fast.process (hi), sl = slow.process (hi);
            const float prog = program.process (std::abs (mono));

            // a snare or hat: a sudden rise in the top end, above the trigger level
            if (holdoff > 0) --holdoff;
            else if (f > thr && f > sl * 1.7f)
            {
                amp = clampf (f, 0.0f, 1.0f);
                attack = 0.0f; t = 0.0f; pos = 0.0;
                holdoff = (int) (0.03 * sr);
                ++triggerCount;
            }
            if (attack < 1.0f) { attack = std::min (1.0f, attack + attackStep); env = amp * attack; }
            else env *= decayC;

            float a = 0.0f, s = 0.0f;
            const float shape = envelopeShape (mode);
            generate (mode, a, s, prog * b.amount);
            a = toneHp.process (toneLp.process (a, 0), 0);
            s = toneHp.process (toneLp.process (s, 1), 1);
            const float e = env * shape * gain;
            const float mid = a * e + bed, side = s * e * width;
            bed = 0.0f;
            t += dt;

            if (numCh > 1)
            {
                const float l = (mid + side) * norm, r = (mid - side) * norm;
                ch[0][i] += l; ch[1][i] += r;
                peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
            }
            else
            {
                ch[0][i] += mid;
                peak = std::max (peak, std::abs (mid));
            }
        }
        meterDb.store (std::max (-60.0f, gainToDb (peak)));
    }

private:
    float rnd() noexcept { return rng.nextBipolar(); }

    /** Extra envelope shaping for the clap (three quick hits) and the shaker (soft attack). */
    float envelopeShape (int mode) const noexcept
    {
        if (mode == clap)
        {
            const float ms = t * 1000.0f;
            if (ms < 22.0f) { const float local = std::fmod (ms, 7.5f); return 1.4f * std::exp (-local / 2.2f); }
            return 1.0f;
        }
        if (mode == shaker) return std::min (1.0f, t / 0.008f);
        return 1.0f;
    }

    /** One sample of the burst source: a is the main signal, s a decorrelated copy for width. */
    void generate (int mode, float& a, float& s, float bedLevel) noexcept
    {
        switch (mode)
        {
            case white: a = rnd() * 0.58f; s = rnd() * 0.58f; break;
            case pink:  a = pinkA.process (rnd()) * 1.6f; s = pinkB.process (rnd()) * 1.6f; break;
            case tapeHiss:
            {
                a = srcA2.process (srcA.process (pinkA.process (rnd()), 0), 0) * 2.4f;
                s = srcB2.process (srcB.process (pinkB.process (rnd()), 1), 1) * 2.4f;
                bed = a * bedLevel * 0.05f;      // a quiet hiss that rides with the music
                break;
            }
            case vinyl:
            {
                auto crackle = [this] (float density) { const float r = rnd(); return std::abs (r) > 1.0f - density ? rnd() * 3.0f : 0.0f; };
                a = srcA.process (crackle (0.02f) + rnd() * 0.05f, 0);
                s = srcB.process (crackle (0.02f) + rnd() * 0.05f, 1);
                bed = srcA2.process (crackle (0.0006f), 0) * bedLevel * 0.6f;   // crackle between the hits
                break;
            }
            case clap:   a = srcA2.process (srcA.process (rnd(), 0), 0) * 2.0f; s = srcB2.process (srcB.process (rnd(), 1), 1) * 2.0f; break;
            case shaker: a = srcA2.process (srcA.process (rnd(), 0), 0) * 0.9f; s = srcB2.process (srcB.process (rnd(), 1), 1) * 0.9f; break;
            case crunch:
            {
                if (holdCount <= 0) { held = { rnd(), rnd() }; holdCount = 6; }
                --holdCount;
                auto bits = [] (float x) { return std::round (x * 7.0f) / 7.0f; };
                a = srcA.process (bits (held[0]), 0) * 0.9f; s = srcB.process (bits (held[1]), 1) * 0.9f;
                break;
            }
            case userSample:
            default:
            {
                a = s = 0.0f;
                if (current == nullptr || pos >= (double) current->data.size()) break;
                const auto& d = current->data;
                const int i0 = (int) pos; const float fr = (float) (pos - i0);
                const float x0 = d[(size_t) i0], x1 = i0 + 1 < (int) d.size() ? d[(size_t) i0 + 1] : 0.0f;
                a = x0 + fr * (x1 - x0);
                const int j = i0 - (int) (current->rate * 0.007);   // 7 ms later copy for width
                s = j >= 0 ? d[(size_t) j] - a : -a;
                pos += current->rate / sr;
                break;
            }
        }
    }

    void designSource (int mode)
    {
        using T = Biquad::Type;
        switch (mode)
        {
            case tapeHiss: srcA.design (T::highpass, sr, 2500.0, 0.6); srcA2.design (T::lowpass, sr, 9000.0, 0.6); break;
            case vinyl:    srcA.design (T::highpass, sr, 900.0, 0.7);  srcA2.design (T::highpass, sr, 1500.0, 0.7); break;
            case clap:     srcA.design (T::bandpass, sr, 1150.0, 1.3); srcA2.design (T::highpass, sr, 500.0, 0.7); break;
            case shaker:   srcA.design (T::highpass, sr, 5000.0, 0.7); srcA2.design (T::lowpass, sr, 14000.0, 0.7); break;
            case crunch:   srcA.design (T::bandpass, sr, 2200.0, 0.8); srcA2.design (T::lowpass, sr, 20000.0, 0.7); break;
            default:       srcA.design (T::highpass, sr, 30.0, 0.7);   srcA2.design (T::lowpass, sr, 20000.0, 0.7); break;
        }
        srcB = srcA; srcB2 = srcA2;
        for (auto* f : { &srcA, &srcB, &srcA2, &srcB2 }) f->reset();
        lastMode = mode;
    }

    void designTone (float tone)
    {
        using T = Biquad::Type;
        const double lp = tone < 0.0f ? 18000.0 * std::pow (1500.0 / 18000.0, (double) -tone) : 20000.0;
        const double hp = tone > 0.0f ? 60.0 * std::pow (4000.0 / 60.0, (double) tone) : 20.0;
        toneLp.design (T::lowpass, sr, lp, 0.707);
        toneHp.design (T::highpass, sr, hp, 0.707);
        lastTone = tone;
    }

    double sr = 44100.0;
    Biquad det1, det2, srcA, srcB, srcA2, srcB2, toneLp, toneHp;
    EnvFollower fast, slow, program;
    PinkNoise pinkA, pinkB;
    FastRandom rng;
    float env = 0, amp = 0, attack = 1, t = 1.0e3f, bed = 0, lastTone = 99.0f;
    int holdoff = 0, lastMode = -1, holdCount = 0;
    std::array<float, 2> held {};
    double pos = 1.0e9;

    BiteSample* current = nullptr;
    std::atomic<BiteSample*> pending { nullptr }, garbage { nullptr };
    std::atomic<bool> hasUserSample { false };
};

//==============================================================================
// VERB - a feedback delay network reverb with eight characters, from a small booth to a hall,
// plus gated and reverse-swell styles. It ducks under the drums and keeps the low end clean.
class VerbModule final : public ModuleBase
{
public:
    static constexpr int lines = 8;

    void prepare (double s, int, int) override
    {
        sr = s;
        const int maxLine = (int) (0.16 * sr * 1.6) + 8;
        for (auto& l : line) { l.buf.assign ((size_t) maxLine, 0.0f); }
        preBuf.assign ((size_t) (0.26 * sr) + 4, 0.0f);
        for (auto& d : diff) d.buf.assign ((size_t) (0.02 * sr) + 4, 0.0f);
        for (auto& d : spring) d.buf.assign ((size_t) (0.004 * sr) + 4, 0.0f);
        erBuf.assign ((size_t) (0.09 * sr) + 4, 0.0f);
        lowCut.design (Biquad::Type::highpass, sr, 140.0, 0.6);
        duckEnv.setTimes (4.0f, 160.0f, sr);
        hitFast.setTimes (0.5f, 15.0f, sr);
        hitSlow.setTimes (20.0f, 150.0f, sr);
        lastStyle = -1; lastTone = 99.0f;
        reset();
    }
    void setLinearPhase (bool) override {}
    float latency() const override { return 0.0f; }
    void reset() override
    {
        for (auto& l : line) { std::fill (l.buf.begin(), l.buf.end(), 0.0f); l.w = 0; l.lp = 0; }
        std::fill (preBuf.begin(), preBuf.end(), 0.0f); preW = 0;
        std::fill (erBuf.begin(), erBuf.end(), 0.0f); erW = 0;
        for (auto& d : diff) { std::fill (d.buf.begin(), d.buf.end(), 0.0f); d.w = 0; }
        for (auto& d : spring) { std::fill (d.buf.begin(), d.buf.end(), 0.0f); d.w = 0; }
        lowCut.reset(); outShelf.reset(); springBp.reset();
        duckEnv.reset(); hitFast.reset(); hitSlow.reset();
        gate = 0; gateHold = 0; swell = 0; tailCut = 0; swellRun = false; lfo = 0;
        meterDb.store (-60.0f);
    }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        const auto& v = p.verb;
        mode = std::clamp (mode, 0, 7);
        if (mode != lastStyle) designStyle (mode);
        if (std::abs (v.tone - lastTone) > 0.005f || mode != lastStyleTone) designTone (v.tone, mode);

        static constexpr float baseMs[lines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
        const float sizeK = st.size * lerpf (0.5f, 1.5f, clampf (v.size, 0.0f, 1.0f));
        const float rt = std::max (0.1f, v.decaySec);
        float len[lines], fb[lines];
        for (int k = 0; k < lines; ++k)
        {
            len[k] = std::min ((float) line[(size_t) k].buf.size() - 4.0f, baseMs[k] * 0.001f * sizeK * (float) sr);
            fb[k] = std::pow (10.0f, -3.0f * len[k] / (rt * (float) sr));
        }
        const float pre = clampf (v.preDelayMs, 0.0f, 250.0f) * 0.001f * (float) sr;
        const float widthK = clampf (v.width, 0.0f, 1.5f);
        const float duck = clampf (v.duck, 0.0f, 1.0f);
        const float lfoStep = 0.6f / (float) sr;
        const float modDepth = 0.0004f * (float) sr * st.mod;
        const float holdSamples = (0.08f + 0.35f * v.size) * (float) sr;
        const float swellStep = 1.0f / ((0.12f + 0.4f * std::min (rt, 3.0f) / 3.0f) * (float) sr);
        float peak = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            const float inL = ch[0][i], inR = numCh > 1 ? ch[1][i] : inL;
            const float mono = 0.5f * (inL + inR);

            // pre-delay
            preBuf[(size_t) preW] = mono;
            float x = read (preBuf, preW, pre);
            if (++preW >= (int) preBuf.size()) preW = 0;

            // spring: a chain of tight allpasses for the boingy chirp
            if (mode == 5)
            {
                for (auto& d : spring) x = d.process (x, d.len, 0.72f);
                x = springBp.process (x, 0);
            }
            // input diffusion
            for (int k = 0; k < 4; ++k) x = diff[(size_t) k].process (x, diff[(size_t) k].len, st.diffusion);

            // early reflections (rooms only)
            float erL = 0, erR = 0;
            if (st.early > 0.0f)
            {
                erBuf[(size_t) erW] = x;
                static constexpr float tapMs[6] = { 4.3f, 7.9f, 12.1f, 17.3f, 23.9f, 31.7f };
                for (int k = 0; k < 6; ++k)
                {
                    const float tap = read (erBuf, erW, tapMs[k] * 0.001f * (float) sr * std::min (sizeK, 2.0f)) * (0.9f - 0.12f * (float) k);
                    if (k % 2 == 0) erL += tap; else erR += tap;
                }
                erL *= st.early; erR *= st.early;
                if (++erW >= (int) erBuf.size()) erW = 0;
            }

            // the network: read, mix through a Householder matrix, damp, write back
            lfo += lfoStep; if (lfo >= 1.0f) lfo -= 1.0f;
            const float m1 = std::sin (kTwoPi * lfo), m2 = std::cos (kTwoPi * lfo);
            float o[lines], sum = 0.0f;
            for (int k = 0; k < lines; ++k)
            {
                const float mod = k == 1 ? m1 * modDepth : (k == 6 ? m2 * modDepth : 0.0f);
                auto& L = line[(size_t) k];
                float y = read (L.buf, L.w, len[k] + mod + 1.0f);
                L.lp = y + damp * (L.lp - y);
                o[k] = L.lp * fb[k];
                sum += o[k];
            }
            const float h = sum * (2.0f / lines);
            float wetL = 0, wetR = 0;
            for (int k = 0; k < lines; ++k)
            {
                auto& L = line[(size_t) k];
                const float in = (k & 1) ? x : -x;
                L.buf[(size_t) L.w] = o[k] - h + in * 0.5f;
                if (++L.w >= (int) L.buf.size()) L.w = 0;
                if (k < 4) wetL += o[k] * ((k & 1) ? 1.0f : -1.0f);
                else       wetR += o[k] * ((k & 1) ? -1.0f : 1.0f);
            }
            wetL = wetL * 0.45f + erL; wetR = wetR * 0.45f + erR;

            // tone and a clean low end
            wetL = lowCut.process (outShelf.process (wetL, 0), 0);
            wetR = lowCut.process (outShelf.process (wetR, 1), 1);

            // gated and reverse styles follow the hits
            const float lvl = std::abs (mono);
            const float hf = hitFast.process (lvl), hs = hitSlow.process (lvl);
            const bool hit = hf > 0.02f && hf > hs * 1.6f;
            if (mode == 6)
            {
                if (hit) gateHold = holdSamples;
                gate = gateHold > 0.0f ? std::min (1.0f, gate + 0.01f) : gate * 0.997f;
                gateHold -= 1.0f;
                wetL *= gate; wetR *= gate;
            }
            else if (mode == 7)
            {
                // the tail swells up after each hit, then cuts off, like a reversed reverb
                if (hit && ! swellRun) { swellRun = true; swell = 0.0f; }
                float shape;
                if (swellRun) { swell += swellStep; shape = swell * swell; if (swell >= 1.0f) { swellRun = false; tailCut = 1.0f; } }
                else { tailCut *= 0.996f; shape = tailCut; }
                wetL *= shape * 1.6f; wetR *= shape * 1.6f;
            }

            // duck under the drums, then width
            const float d = duckEnv.process (lvl);
            const float g = 1.0f - duck * clampf (d * 5.0f, 0.0f, 0.9f);
            float mid = 0.5f * (wetL + wetR) * g, side = 0.5f * (wetL - wetR) * g * widthK;
            wetL = mid + side; wetR = mid - side;

            if (numCh > 1) { ch[0][i] = inL + wetL; ch[1][i] = inR + wetR; }
            else ch[0][i] = inL + mid;
            peak = std::max (peak, std::max (std::abs (wetL), std::abs (wetR)));
        }
        meterDb.store (std::max (-60.0f, gainToDb (peak)));
    }

private:
    struct Line { std::vector<float> buf; int w = 0; float lp = 0; };
    struct Allpass
    {
        std::vector<float> buf; int w = 0; int len = 1;
        inline float process (float x, int d, float g) noexcept
        {
            int r = w - d; if (r < 0) r += (int) buf.size();
            const float delayed = buf[(size_t) r];
            const float v = x + g * delayed;
            buf[(size_t) w] = v;
            if (++w >= (int) buf.size()) w = 0;
            return delayed - g * v;
        }
    };
    struct Style { float size, diffusion, early, mod, dampHz; };

    static inline float read (const std::vector<float>& b, int w, float delay) noexcept
    {
        const int size = (int) b.size();
        float rp = (float) w - delay;
        while (rp < 0.0f) rp += (float) size;
        int i0 = (int) rp; const float fr = rp - (float) i0;
        if (i0 >= size) i0 -= size; // float rounding can land exactly on the end
        const int i1 = i0 + 1 >= size ? 0 : i0 + 1;
        return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
    }

    void designStyle (int mode)
    {
        static const Style styles[8] = {
            { 0.30f, 0.50f, 0.55f, 0.3f, 9000.0f },   // Booth
            { 0.50f, 0.60f, 0.40f, 0.5f, 10000.0f },  // Studio
            { 0.85f, 0.70f, 0.30f, 0.7f, 9000.0f },   // Big Room
            { 1.30f, 0.72f, 0.12f, 1.0f, 7500.0f },   // Hall
            { 0.70f, 0.75f, 0.00f, 0.8f, 14000.0f },  // Plate
            { 0.40f, 0.55f, 0.00f, 0.2f, 5000.0f },   // Spring
            { 0.80f, 0.70f, 0.25f, 0.6f, 10000.0f },  // Gated
            { 1.00f, 0.72f, 0.00f, 0.8f, 9000.0f } }; // Reverse
        st = styles[mode];
        static constexpr float diffMs[4] = { 4.77f, 3.59f, 12.7f, 9.31f };
        for (int k = 0; k < 4; ++k) diff[(size_t) k].len = std::max (1, (int) (diffMs[k] * 0.001 * sr * (mode == 4 ? 1.3 : 1.0)));
        static constexpr float springMs[6] = { 0.31f, 0.47f, 0.73f, 1.09f, 1.61f, 2.39f };
        for (int k = 0; k < 6; ++k) spring[(size_t) k].len = std::max (1, (int) (springMs[k] * 0.001 * sr));
        springBp.design (Biquad::Type::bandpass, sr, 1400.0, 0.5);
        lastStyle = mode;
    }

    void designTone (float tone, int mode)
    {
        // TONE moves the damping inside the tail and tilts the top end of the wet sound
        const double hz = std::clamp ((double) st.dampHz * std::pow (2.0, (double) tone * 1.3), 1500.0, 18000.0);
        damp = (float) std::exp (-2.0 * 3.14159265358979323846 * hz / sr);
        outShelf.design (Biquad::Type::highShelf, sr, 4000.0, 0.7, (double) tone * 6.0);
        lastTone = tone; lastStyleTone = mode;
    }

    double sr = 44100.0;
    std::array<Line, lines> line;
    std::array<Allpass, 4> diff;
    std::array<Allpass, 6> spring;
    std::vector<float> preBuf, erBuf;
    int preW = 0, erW = 0;
    Biquad lowCut, outShelf, springBp;
    EnvFollower duckEnv, hitFast, hitSlow;
    Style st { 0.5f, 0.6f, 0.4f, 0.5f, 10000.0f };
    float damp = 0.5f, lastTone = 99.0f, gate = 0, gateHold = 0, swell = 0, tailCut = 0, lfo = 0;
    bool swellRun = false;
    int lastStyle = -1, lastStyleTone = -1;
};
} // namespace hitt
