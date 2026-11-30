#pragma once
// HITT - the processing modules (BITE and VERB live in BiteVerb.h).
//
// Every module processes its audio in place ("wet" only). The ModuleSlot in
// Engine.h wraps each one with input drive, dry/wet mix, bypass and a dry path
// that is delayed by the module's latency so parallel mixing never smears.
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include "DspUtils.h"
#include "Splitter.h"
#include "EngineParams.h"

namespace hitt
{
class ModuleBase
{
public:
    virtual ~ModuleBase() = default;
    virtual void prepare (double sampleRate, int maxBlock, int numChannels) = 0;
    virtual void setLinearPhase (bool lp) = 0;
    virtual void reset() = 0;
    /** Latency in samples at the base rate for the current phase mode. */
    virtual float latency() const = 0;
    virtual void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) = 0;

    float detectorGain = 1.0f;          // used by SUB (Input only drives its kick detector)
    std::atomic<float> meterDb { 0.0f }; // gain reduction (COMP, CLIP) or trigger flash (SUB)
};

//==============================================================================
// PUNCH - two-band transient shaper (attack and sustain per band).
class PunchModule final : public ModuleBase
{
public:
    void prepare (double s, int, int) override
    {
        sr = s;
        split.prepare (sr, { 160.0f });
        for (auto& g : gainSm) g.prepare (sr, 0.3f);
        curMode = -1;
        reset();
    }
    void setLinearPhase (bool lp) override { split.setLinearPhase (lp); reset(); }
    void reset() override
    {
        split.reset();
        for (auto& d : det) { d.aFast.reset(); d.aSlow.reset(); d.sFast.reset(); d.sSlow.reset(); }
        for (auto& g : gainSm) g.reset (1.0f);
    }
    float latency() const override { return (float) split.latency(); }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        if (mode != curMode) setMode (mode);
        const float att[2] = { p.punch.weight, p.punch.bite };
        const float sus[2] = { p.punch.bloom, p.punch.ring };
        const float bandScale[2] = { mode == 3 ? 1.35f : 1.0f, mode == 1 ? 0.8f : 1.0f };

        for (int i = 0; i < n; ++i)
        {
            float band[2][2] {};
            for (int c = 0; c < numCh; ++c)
            {
                float low, full;
                split.process (c, ch[c][i], &low, full);
                band[0][c] = low;
                band[1][c] = full - low;
            }
            float g[2];
            for (int b = 0; b < 2; ++b)
            {
                float lvl = std::abs (band[b][0]);
                if (numCh > 1) lvl = std::max (lvl, std::abs (band[b][1]));
                auto& d = det[b];
                const float aF = d.aFast.process (lvl), aS = d.aSlow.process (lvl);
                const float sF = d.sFast.process (lvl), sS = d.sSlow.process (lvl);
                float gDb = 0.0f;
                if (aS > 1.0e-5f)
                {
                    const float tDb = std::max (0.0f, gainToDb (aF) - gainToDb (aS));
                    const float sDb = std::max (0.0f, gainToDb (sS) - gainToDb (sF));
                    gDb = sens * bandScale[b] * (att[b] * tDb * 0.9f + sus[b] * sDb * 0.6f);
                    gDb = clampf (gDb, -24.0f, 15.0f);
                }
                gainSm[b].setTarget (dbToGain (gDb));
                g[b] = gainSm[b].next();
            }
            for (int c = 0; c < numCh; ++c)
                ch[c][i] = band[0][c] * g[0] + band[1][c] * g[1];
        }
    }

private:
    void setMode (int m)
    {
        // fast attack, slow attack, release, sustain fast release, sustain slow release, sensitivity
        static constexpr float t[4][6] = {
            { 0.2f, 12.0f, 60.0f, 25.0f, 250.0f, 1.0f },  // Natural
            { 1.5f, 20.0f, 80.0f, 40.0f, 350.0f, 0.7f },  // Smooth
            { 0.05f, 6.0f, 40.0f, 15.0f, 180.0f, 1.3f },  // Sharp
            { 0.3f, 15.0f, 60.0f, 30.0f, 300.0f, 1.5f } };// Heavy
        m = std::clamp (m, 0, 3);
        for (auto& d : det)
        {
            d.aFast.setTimes (t[m][0], t[m][2], sr);
            d.aSlow.setTimes (t[m][1], t[m][2], sr);
            d.sFast.setTimes (0.1f, t[m][3], sr);
            d.sSlow.setTimes (0.1f, t[m][4], sr);
        }
        sens = t[m][5];
        curMode = m;
    }

    struct Det { EnvFollower aFast, aSlow, sFast, sSlow; };
    double sr = 44100.0;
    MultiSplitter<1> split;
    Det det[2];
    Smoother gainSm[2];
    float sens = 1.0f;
    int curMode = -1;
};

//==============================================================================
// COMP - three-band compressor with hardware-style characters and automatic
// loudness matching (makeup gain follows the measured level difference).
class CompModule final : public ModuleBase
{
public:
    void prepare (double s, int, int) override
    {
        sr = s;
        split.prepare (sr, { 120.0f, 2500.0f });
        inMs.setTimes (300.0f, 300.0f, sr);
        outMs.setTimes (300.0f, 300.0f, sr);
        makeup.prepare (sr, 150.0f);
        rmsCoeff = timeToCoeff (8.0f, sr);
        reset();
    }
    void setLinearPhase (bool lp) override { split.setLinearPhase (lp); reset(); }
    void reset() override
    {
        split.reset();
        for (auto& b : bands) { b.state = 0; b.ms = 0; b.up = 0; b.pk = 0; }
        inMs.reset(); outMs.reset();
        makeup.reset (1.0f);
    }
    float latency() const override { return (float) split.latency(); }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        mode = std::clamp (mode, 0, 5);
        // character: ratio scale, knee dB, attack scale, release scale, rms detect, colour
        static constexpr float ch_[6][6] = {
            { 1.0f, 2.0f, 1.0f, 1.0f, 0.0f, 0.0f },   // Clean (VCA)
            { 0.7f, 8.0f, 2.0f, 1.3f, 1.0f, 0.0f },   // Opto
            { 1.5f, 3.0f, 0.3f, 0.8f, 0.0f, 1.0f },   // FET
            { 0.5f, 10.0f, 1.5f, 1.2f, 1.0f, 0.0f },  // Glue
            { 1.0f, 6.0f, 1.0f, 1.0f, 1.0f, 0.0f },   // Upward: only lifts the quiet parts
            { 1.0f, 4.0f, 1.0f, 1.0f, 0.0f, 0.0f } }; // Up + Down
        const auto& c_ = ch_[mode];
        const bool upward = mode >= 4;
        const float sq = mode == 4 ? 0.0f : p.comp.squeeze;
        const float lift = upward ? clampf (p.comp.lift, 0.0f, 1.0f) : 0.0f;
        const float tilt = p.comp.tilt;
        const float amt[3] = { clampf (1.0f - tilt, 0.0f, 2.0f), 1.0f, clampf (1.0f + tilt, 0.0f, 2.0f) };
        const float attMs = lerpf (40.0f, 0.2f, std::pow (p.comp.speed, 0.7f)) * c_[2];
        const float relMs = lerpf (50.0f, 900.0f, std::pow (p.comp.breathe, 1.3f)) * c_[3];
        const float attC = timeToCoeff (attMs, sr);
        const float relFastC = timeToCoeff (relMs, sr);
        const float relSlowC = timeToCoeff (relMs * (mode == 1 ? 3.0f : 1.0f), sr);
        const float knee = c_[1];
        const bool rms = c_[4] > 0.5f, colour = c_[5] > 0.5f;

        float thr[3], slope[3], upThr[3], upMax[3], upSlope[3];
        for (int b = 0; b < 3; ++b)
        {
            const float a = std::min (1.2f, sq * amt[b]);
            thr[b] = -6.0f - 30.0f * a;
            const float ratio = 1.0f + 6.0f * a * c_[0];
            slope[b] = 1.0f / ratio - 1.0f; // negative
            // LIFT: everything quieter than the upward threshold is raised (up to upMax dB), silence is left alone
            const float l = std::min (1.2f, lift * amt[b]);
            upThr[b] = -14.0f - 10.0f * l;
            upMax[b] = 18.0f * l;
            upSlope[b] = 0.5f + 0.4f * l;
        }
        const float liftOffC = timeToCoeff (0.3f, sr), pkRelC = timeToCoeff (12.0f, sr);
        const float liftUpC = timeToCoeff (clampf (relMs * 0.2f, 15.0f, 120.0f), sr);   // how fast the lift comes in after a hit

        float maxGr = 0.0f, bandMax[3] {};
        for (int i = 0; i < n; ++i)
        {
            float bnd[3][2] {};
            float monoIn = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                float lows[2], full;
                split.process (c, ch[c][i], lows, full);
                bnd[0][c] = lows[0];
                bnd[1][c] = lows[1] - lows[0];
                bnd[2][c] = full - lows[1];
                monoIn += full * full;
            }
            monoIn /= (float) numCh;

            float monoOut = 0.0f;
            float out[2] {};
            for (int b = 0; b < 3; ++b)
            {
                auto& B = bands[b];
                float lvl = std::abs (bnd[b][0]);
                if (numCh > 1) lvl = std::max (lvl, std::abs (bnd[b][1]));
                B.pk = lvl > B.pk ? lvl : lvl + pkRelC * (B.pk - lvl);     // peak level for the lift, so it never boosts a hit
                if (rms)
                {
                    B.ms = lvl * lvl + rmsCoeff * (B.ms - lvl * lvl);
                    lvl = std::sqrt (B.ms) * 1.41f;
                }
                const float lvlDb = gainToDb (lvl);
                const float over = lvlDb - thr[b];
                float gr = 0.0f; // positive dB of reduction, negative dB of lift
                if (sq <= 0.0f || 2.0f * over <= -knee) gr = 0.0f;
                else if (2.0f * std::abs (over) <= knee) { const float t = over + knee * 0.5f; gr = -slope[b] * t * t / (2.0f * knee); }
                else gr = -slope[b] * over;
                float up = 0.0f; // dB of lift
                if (upMax[b] > 0.0f)
                {
                    const float pkDb = gainToDb (B.pk);
                    const float under = upThr[b] - pkDb;
                    if (under > 0.0f)
                    {
                        const float floorFade = clampf ((pkDb + 78.0f) / 12.0f, 0.0f, 1.0f); // no lift for silence and noise
                        up = std::min (upMax[b], under * upSlope[b]) * floorFade;
                    }
                }

                if (gr > B.state) B.state = gr + attC * (B.state - gr);
                else
                {
                    const float rc = lerpf (relFastC, relSlowC, clampf (B.state / 12.0f, 0.0f, 1.0f));
                    B.state = gr + rc * (B.state - gr);
                }
                // the lift leaves as fast as a hit arrives and comes back in the tail
                B.up = up < B.up ? up + liftOffC * (B.up - up) : up + liftUpC * (B.up - up);
                const float total = B.state - B.up;
                maxGr = std::max (maxGr, B.state);
                if (std::abs (total) > std::abs (bandMax[b])) bandMax[b] = total;
                const float g = dbToGain (-total);
                for (int c = 0; c < numCh; ++c)
                {
                    float y = bnd[b][c] * g;
                    if (colour) y = std::tanh (y * 1.4f) * (1.0f / 1.4f);
                    out[c] += y;
                }
            }
            for (int c = 0; c < numCh; ++c) monoOut += out[c] * out[c];
            monoOut /= (float) numCh;

            const float iMs = inMs.process (monoIn);
            const float oMs = outMs.process (monoOut);
            if (iMs > 1.0e-8f && oMs > 1.0e-10f)
                makeup.setTarget (clampf (std::sqrt (iMs / oMs), 0.5f, 6.0f));
            const float mk = makeup.next();
            for (int c = 0; c < numCh; ++c) ch[c][i] = out[c] * mk;
        }
        meterDb.store (maxGr);
        for (int b = 0; b < 3; ++b) bandGr[(size_t) b].store (bandMax[b]);
    }

    /** Gain change of the LOW, MID and HIGH bands in dB, for the band meters: positive is turned down, negative is lifted. */
    std::array<std::atomic<float>, 3> bandGr {};

private:
    struct Band { float state = 0, ms = 0, up = 0, pk = 0; };
    double sr = 44100.0;
    MultiSplitter<2> split;
    Band bands[3];
    EnvFollower inMs, outMs;
    Smoother makeup;
    float rmsCoeff = 0.0f;
};

//==============================================================================
// Shared helpers for the oversampled modules.
struct OversamplerPair
{
    std::unique_ptr<juce::dsp::Oversampling<float>> zl, lp;
    juce::dsp::Oversampling<float>* active = nullptr;

    void prepare (int numCh, int maxBlock)
    {
        zl = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, 1,
                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
        lp = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) numCh, 2,
                 juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        zl->initProcessing ((size_t) maxBlock);
        lp->initProcessing ((size_t) maxBlock);
        active = zl.get();
    }
    void select (bool linear) { active = linear ? lp.get() : zl.get(); active->reset(); }
    void reset() { if (zl) zl->reset(); if (lp) lp->reset(); }
    float latency() const { return active ? active->getLatencyInSamples() : 0.0f; }
    int factor() const { return active ? (int) active->getOversamplingFactor() : 1; }
};

//==============================================================================
// SATURATE - oversampled waveshaping with five characters and loudness matching.
class SatModule final : public ModuleBase
{
public:
    void prepare (double s, int maxBlock, int numChannels) override
    {
        sr = s; nch = numChannels;
        split.prepare (sr, { 150.0f });
        os.prepare (numChannels, maxBlock);
        satBuf.setSize (numChannels, maxBlock);
        lowBuf.setSize (numChannels, maxBlock);
        lowDelay.prepare ({ sr, (juce::uint32) maxBlock, (juce::uint32) numChannels });
        lowDelay.setMaximumDelayInSamples (512);
        driveMul.assign ((size_t) maxBlock, 1.0f);
        biasAdd.assign ((size_t) maxBlock, 0.0f);
        dc.prepare (sr, 5.0f);
        inW1.design (Biquad::Type::highpass, sr, 60.0, 0.707);
        inW2.design (Biquad::Type::highShelf, sr, 1500.0, 0.707, 4.0);
        outW1 = inW1; outW2 = inW2;
        inMs.setTimes (400.0f, 400.0f, sr); outMs.setTimes (400.0f, 400.0f, sr);
        loud.prepare (sr, 120.0f);
        noiseLp.setCutoff (sr, 8.0);
        setLinearPhase (false);
    }
    void setLinearPhase (bool lp) override
    {
        split.setLinearPhase (lp);
        os.select (lp);
        const double osr = sr * os.factor();
        preEmph.design (Biquad::Type::highShelf, osr, 3000.0, 0.707, 4.0);
        deEmph.design (Biquad::Type::highShelf, osr, 3000.0, 0.707, -4.0);
        reset();
    }
    void reset() override
    {
        split.reset(); os.reset(); lowDelay.reset(); dc.reset(); ageLp.reset();
        preEmph.reset(); deEmph.reset(); inW1.reset(); inW2.reset(); outW1.reset(); outW2.reset();
        inMs.reset(); outMs.reset(); loud.reset (1.0f); noiseLp.reset();
        lowDelay.setDelay (os.latency());
    }
    float latency() const override { return (float) split.latency() + os.latency(); }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        mode = std::clamp (mode, 0, 4);
        const auto& sp = p.sat;
        const float g = sp.guard;

        // 1. split off the lows that Low Guard keeps clean
        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                float low, full;
                split.process (c, ch[c][i], &low, full);
                satBuf.setSample (c, i, full - g * low);
                lowBuf.setSample (c, i, low);
                mono += full;
            }
            mono /= (float) numCh;
            const float w = inW2.process (inW1.process (mono, 0), 0);
            inMs.process (w * w);
        }

        // 2. flutter modulation (slow, irregular drive wobble)
        const float fl = sp.flutter;
        for (int i = 0; i < n; ++i)
        {
            ph1 += 6.1f / (float) sr; if (ph1 > 1.0f) ph1 -= 1.0f;
            ph2 += 9.7f / (float) sr; if (ph2 > 1.0f) ph2 -= 1.0f;
            const float nz = noiseLp.process (rng.nextBipolar(), 0) * 6.0f;
            const float lfo = 0.5f * std::sin (kTwoPi * ph1) + 0.3f * std::sin (kTwoPi * ph2) + 0.4f * nz;
            driveMul[(size_t) i] = fl > 0.0f ? dbToGain (fl * 7.0f * lfo) : 1.0f;
            biasAdd[(size_t) i] = fl * 0.12f * lfo;
        }

        // 3. shaping at the oversampled rate
        const float e = sp.edge, wm = sp.warmth;
        static constexpr float drives[5] = { 1.0f, 1.6f, 3.5f, 1.3f, 2.2f };
        const float d = drives[mode];
        float bias = 0, wT = 0, wS = 0, wH = 0, kS = 1.0f;
        switch (mode)
        {
            case 0: bias = 0.04f * wm;          wS = 1.0f - 0.6f * e; wH = 0.6f * e; break;              // Clean
            case 1: bias = 0.10f + 0.35f * wm;  wT = 1.0f - 0.5f * e; wH = 0.5f * e; break;              // Tube
            case 2: bias = 0.25f + 0.45f * wm;  wT = 1.0f - 0.8f * e; wH = 0.8f * e; break;              // Hot Tube
            case 3: bias = 0.03f + 0.12f * wm;  wS = 1.0f - 0.4f * e; wH = 0.4f * e; kS = 0.8f; break;   // Tape
            default: bias = 0.02f + 0.10f * wm; wT = 0.5f - 0.4f * e; wH = 0.5f + 0.4f * e; break;       // Transistor
        }
        auto shape = [=] (float v) noexcept
        {
            float y = 0.0f;
            if (wT > 0.0f) y += wT * std::tanh (v);
            if (wS > 0.0f) y += wS * kneeClip (v, kS);
            if (wH > 0.0f) y += wH * clampf (v, -1.0f, 1.0f);
            return y;
        };

        float* ptrs[2] = { satBuf.getWritePointer (0), nch > 1 ? satBuf.getWritePointer (1) : nullptr };
        juce::dsp::AudioBlock<float> block (ptrs, (size_t) numCh, (size_t) n);
        auto up = os.active->processSamplesUp (juce::dsp::AudioBlock<const float> (block));
        const int F = (int) up.getNumSamples() / std::max (1, n);
        const bool tape = mode == 3;
        for (int c = 0; c < numCh; ++c)
        {
            float* u = up.getChannelPointer ((size_t) c);
            for (int j = 0; j < (int) up.getNumSamples(); ++j)
            {
                const int i = std::min (n - 1, j / std::max (1, F));
                float x = u[j];
                if (tape) x = preEmph.process (x, c);
                const float dd = d * driveMul[(size_t) i];
                const float b = bias + biasAdd[(size_t) i];
                float y = (shape (dd * x + b) - shape (b)) / dd;
                if (tape) y = deEmph.process (y, c);
                u[j] = y;
            }
        }
        os.active->processSamplesDown (block);

        // 4. age, add the protected lows back, loudness match
        const float ageBlend = std::min (1.0f, sp.age * 3.0f);
        if (sp.age > 0.0f) ageLp.setCutoff (sr, 12000.0 - 8000.0 * sp.age);
        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            float y[2] {};
            for (int c = 0; c < numCh; ++c)
            {
                float v = dc.process (satBuf.getSample (c, i), c);
                if (ageBlend > 0.0f) v += ageBlend * (ageLp.process (v, c) - v);
                lowDelay.pushSample (c, lowBuf.getSample (c, i));
                v += g * lowDelay.popSample (c);
                y[c] = v;
                mono += v;
            }
            mono /= (float) numCh;
            const float w = outW2.process (outW1.process (mono, 0), 0);
            const float oMs = outMs.process (w * w);
            const float iMs = inMs.env;
            if (iMs > 1.0e-8f && oMs > 1.0e-10f)
                loud.setTarget (clampf (std::sqrt (iMs / oMs), 0.125f, 4.0f));
            const float lg = loud.next();
            for (int c = 0; c < numCh; ++c) ch[c][i] = y[c] * lg;
        }
    }

private:
    double sr = 44100.0;
    int nch = 2;
    MultiSplitter<1> split;
    OversamplerPair os;
    juce::AudioBuffer<float> satBuf, lowBuf;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> lowDelay { 512 };
    std::vector<float> driveMul, biasAdd;
    Biquad preEmph, deEmph, inW1, inW2, outW1, outW2;
    EnvFollower inMs, outMs;
    Smoother loud;
    DcBlocker dc;
    OnePoleLP ageLp, noiseLp;
    FastRandom rng;
    float ph1 = 0, ph2 = 0.37f;
};

//==============================================================================
// SUB - detects kick hits and layers a tuned sub tone under them.
class SubModule final : public ModuleBase
{
public:
    void prepare (double s, int, int) override
    {
        sr = s;
        detLp.design (Biquad::Type::lowpass, sr, 100.0, 0.707);
        detLp2 = detLp;
        fast.setTimes (0.3f, 15.0f, sr);
        broad.setTimes (0.3f, 15.0f, sr);
        slow.setTimes (12.0f, 120.0f, sr);
        duckC = timeToCoeff (30.0f, sr);
        releaseC = timeToCoeff (3.0f, sr);
        level.prepare (sr, 20.0f);
        lastLowCut = -1.0f;
        reset();
    }
    void setLinearPhase (bool) override { reset(); }
    void reset() override
    {
        detLp.reset(); detLp2.reset(); hp.reset(); fast.reset(); slow.reset(); broad.reset();
        for (auto& v : voices) v = Voice {};
        duckEnv = 0; holdoff = 0; flash = 0;
        level.reset (0.0f);
    }
    float latency() const override { return 0.0f; }
    int triggerCount = 0; // number of kicks detected (for tests)

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        const auto& s = p.sub;
        mode = std::clamp (mode, 0, 3);
        if (std::abs (s.lowCutHz - lastLowCut) > 0.01f)
        {
            hp.design (Biquad::Type::highpass, sr, s.lowCutHz, 0.707);
            lastLowCut = s.lowCutHz;
        }
        const float thr = dbToGain (-12.0f - 36.0f * s.sens);
        const float ratio = 2.2f - 1.0f * s.sens;
        const float decayC = (float) std::exp (-6.9 / (std::max (10.0f, s.decayMs) * 0.001 * sr));
        const float colK = 1.0f + 9.0f * s.color;
        const float colNorm = 1.0f / std::tanh (colK);
        const float growlK = 6.0f + 14.0f * s.color, growlBias = 0.25f;
        const float growlNorm = 0.8f / std::tanh (growlK), growlDc = std::tanh (growlK * growlBias);
        level.setTarget (dbToGain (s.levelDb));
        const float atkSamples = 0.0015f * (float) sr;
        const float dt = 1.0f / (float) sr;

        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) mono += ch[c][i];
            mono = mono / (float) numCh * detectorGain;
            const float lvl = std::abs (detLp2.process (detLp.process (mono, 0), 0));
            const float f = fast.process (lvl), sl = slow.process (lvl);
            const float bb = broad.process (std::abs (mono));

            // a kick: a sudden rise in the lows that dominates the whole spectrum
            if (holdoff > 0) --holdoff;
            else if (f > thr && f > sl * ratio && f > 0.35f * bb)
            {
                voices[1] = voices[0];
                voices[1].releasing = true;
                voices[0] = Voice {};
                voices[0].active = true;
                voices[0].vel = clampf (std::sqrt (f * 2.0f), 0.4f, 1.0f);
                duckEnv = 1.0f;
                ++triggerCount;
                holdoff = (int) (0.1 * sr);
                flash = 1.0f;
            }

            float sub = 0.0f;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                const float drop = mode == 2 ? 1.0f * std::exp (-v.t / 0.035f)
                                 : mode == 3 ? 0.45f * std::exp (-v.t / 0.025f)
                                             : 0.03f * std::exp (-v.t / 0.02f);
                const float freq = s.tuneHz * (1.0f + drop);
                v.phase += freq * dt;
                if (v.phase >= 1.0f) v.phase -= 1.0f;
                float w = std::sin (kTwoPi * v.phase);
                if (mode == 1) w = 0.85f * w + 0.3f * std::sin (2.0f * kTwoPi * v.phase) * std::abs (w);
                if (mode == 3)
                {
                    // Growl: a sub driven hard into uneven saturation, like a distorted 808
                    const float x = w + 0.5f * std::sin (2.0f * kTwoPi * v.phase + 0.6f);
                    w = (std::tanh (growlK * (x + growlBias)) - growlDc) * growlNorm;
                }
                else if (s.color > 0.0f) w = std::tanh (colK * w) * colNorm;
                const float atk = std::min (1.0f, v.samples / atkSamples);
                sub += w * v.amp * v.vel * atk;
                v.amp *= v.releasing ? releaseC : decayC;
                v.t += dt; v.samples += 1.0f;
                if (v.amp < 1.0e-4f) v.active = false;
            }
            sub = hp.process (sub, 0);
            const float duckGain = 1.0f - s.duck * duckEnv;
            duckEnv *= duckC;
            sub *= duckGain * level.next() * 0.5f;
            for (int c = 0; c < numCh; ++c) ch[c][i] += sub;
        }
        flash *= 0.5f;
        meterDb.store (flash > 0.01f ? 1.0f : 0.0f);
    }

private:
    struct Voice { bool active = false, releasing = false; float phase = 0, amp = 1, vel = 1, t = 0, samples = 0; };
    double sr = 44100.0;
    Biquad detLp, detLp2, hp;
    EnvFollower fast, slow, broad;
    Voice voices[2];
    float duckEnv = 0, duckC = 0, releaseC = 0, flash = 0, lastLowCut = -1;
    int holdoff = 0;
    Smoother level;
};

//==============================================================================
// AIR - dynamic high-end lift, harmonic exciter and high-frequency widening.
class AirModule final : public ModuleBase
{
public:
    void prepare (double s, int, int) override
    {
        sr = s;
        widthHp.design (Biquad::Type::highpass, sr, 1500.0, 0.707);
        fast.setTimes (0.5f, 30.0f, sr);
        slow.setTimes (20.0f, 150.0f, sr);
        dynSm.prepare (sr, 2.0f);
        const int m1 = std::max (1, (int) (0.00053 * sr)), m2 = std::max (1, (int) (0.00117 * sr));
        ap1.assign ((size_t) m1, 0.0f); ap2.assign ((size_t) m2, 0.0f);
        lastFocus = -1; lastMode = -1;
        reset();
    }
    void setLinearPhase (bool) override { reset(); }
    void reset() override
    {
        band.reset(); excHp.reset(); widthHp.reset(); fast.reset(); slow.reset();
        dynSm.reset (1.0f);
        std::fill (ap1.begin(), ap1.end(), 0.0f); std::fill (ap2.begin(), ap2.end(), 0.0f);
        i1 = i2 = 0;
    }
    float latency() const override { return 0.0f; }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        mode = std::clamp (mode, 0, 4);
        const auto& a = p.air;
        //                          boost dB, exciter, width scale
        static constexpr float md[5][3] = { { 8, 0.10f, 1.0f },   // Silk
                                            { 7, 0.15f, 0.8f },   // Crisp
                                            { 9, 0.25f, 1.0f },   // Glass
                                            { 6, 0.60f, 0.7f },   // Vintage
                                            { 5, 0.10f, 1.6f } }; // Wide
        if (std::abs (a.focusHz - lastFocus) > 1.0f || mode != lastMode)
        {
            const double f = a.focusHz;
            switch (mode)
            {
                case 0: band.design (Biquad::Type::highpass, sr, f, 0.5); break;
                case 1: band.design (Biquad::Type::bandpass, sr, f, 0.9); break;
                case 2: band.design (Biquad::Type::highpass, sr, f * 1.4, 0.7); break;
                case 3: band.design (Biquad::Type::highpass, sr, f, 0.6); break;
                default: band.design (Biquad::Type::highpass, sr, f, 0.5); break;
            }
            excHp.design (Biquad::Type::highpass, sr, f, 0.707);
            lastFocus = a.focusHz; lastMode = mode;
        }
        const float G = dbToGain (a.amount * md[mode][0]) - 1.0f;
        const float exc = a.amount * md[mode][1] * 2.0f;
        const float wid = a.width * md[mode][2];
        const float sm = a.smooth;

        for (int i = 0; i < n; ++i)
        {
            float bnd[2] {}, hfw[2] {};
            float lvl = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                bnd[c] = band.process (ch[c][i], c);
                hfw[c] = widthHp.process (ch[c][i], c);
                lvl = std::max (lvl, std::abs (bnd[c]));
            }
            const float f = fast.process (lvl), s = slow.process (lvl);
            const float harsh = s > 1.0e-6f ? std::max (0.0f, f / s - 1.2f) : 0.0f;
            dynSm.setTarget (1.0f / (1.0f + sm * 4.0f * harsh));
            const float dyn = dynSm.next();
            const float gt = G * dyn - sm * 0.5f * (1.0f - dyn);

            for (int c = 0; c < numCh; ++c)
            {
                float y = ch[c][i] + gt * bnd[c];
                if (exc > 0.0f)
                {
                    const float harm = std::tanh (3.0f * bnd[c]) * (1.0f / 3.0f) - bnd[c];
                    y -= exc * excHp.process (harm, c) * dyn;
                }
                ch[c][i] = y;
            }

            if (numCh > 1 && wid > 0.0f)
            {
                const float hm = 0.5f * (hfw[0] + hfw[1]);
                const float hs = 0.5f * (hfw[0] - hfw[1]);
                // two short Schroeder allpasses decorrelate the mid to create side
                float v1 = ap1[(size_t) i1]; float y1 = -0.6f * hm + v1; ap1[(size_t) i1] = hm + 0.6f * y1;
                if (++i1 >= (int) ap1.size()) i1 = 0;
                float v2 = ap2[(size_t) i2]; float y2 = -0.6f * y1 + v2; ap2[(size_t) i2] = y1 + 0.6f * y2;
                if (++i2 >= (int) ap2.size()) i2 = 0;
                const float addSide = wid * 0.6f * y2 + wid * 0.5f * hs;
                ch[0][i] += addSide;
                ch[1][i] -= addSide;
            }
        }
    }

private:
    double sr = 44100.0;
    Biquad band, excHp, widthHp;
    EnvFollower fast, slow;
    Smoother dynSm;
    std::vector<float> ap1, ap2;
    int i1 = 0, i2 = 0;
    float lastFocus = -1; int lastMode = -1;
};

//==============================================================================
// CLIP - oversampled peak clipper with five tones and a gain reduction meter.
class ClipModule final : public ModuleBase
{
public:
    void prepare (double s, int maxBlock, int numChannels) override
    {
        sr = s; nch = numChannels;
        os.prepare (numChannels, maxBlock);
        dc.prepare (sr, 5.0f);
        warmLp.design (Biquad::Type::lowpass, sr, 10000.0, 0.6);
        lastSheen = 99.0f;
        setLinearPhase (false);
    }
    void setLinearPhase (bool lp) override { os.select (lp); lastSheen = 99.0f; reset(); }
    void reset() override { os.reset(); dc.reset(); pre.reset(); post.reset(); warmLp.reset(); grDisplay = 0; }
    float latency() const override { return os.latency(); }

    void process (float* const* ch, int numCh, int n, const EngineParams& p, int mode) override
    {
        mode = std::clamp (mode, 0, 4);
        const auto& cp = p.clip;
        const float c = dbToGain (cp.ceilingDb);
        const float inv = 1.0f / c;
        float k = 0, bias = 0, gritScale = 1.0f, sheenOffset = 0.0f;
        switch (mode)
        {
            case 0: k = 0.0f + cp.soft * 0.4f; break;                         // Hard
            case 1: k = 0.5f + cp.soft * 0.5f; break;                         // Soft
            case 2: k = 0.3f + cp.soft * 0.5f; bias = 0.12f; break;           // Analog
            case 3: k = 0.6f + cp.soft * 0.4f; break;                         // Warm
            default: k = cp.soft * 0.3f; gritScale = 1.5f; sheenOffset = 3.0f; break; // Crisp
        }
        const float gr = clampf (cp.grit * gritScale, 0.0f, 1.0f);
        const float sheenDb = cp.sheen * 6.0f + sheenOffset;
        if (std::abs (sheenDb - lastSheen) > 0.01f)
        {
            const double osr = sr * os.factor();
            pre.design (Biquad::Type::highShelf, osr, 2000.0, 0.5, sheenDb);
            post.design (Biquad::Type::highShelf, osr, 2000.0, 0.5, -sheenDb);
            lastSheen = sheenDb;
        }
        const bool emph = std::abs (sheenDb) > 0.01f;
        auto shape = [=] (float u) noexcept { return (1.0f - gr) * kneeClip (u, k) + gr * kneeClip (2.0f * u, k * 0.5f); };
        const float dcTerm = shape (bias);

        float peakIn = 0.0f;
        for (int cc = 0; cc < numCh; ++cc)
            for (int i = 0; i < n; ++i) peakIn = std::max (peakIn, std::abs (ch[cc][i]));

        juce::dsp::AudioBlock<float> block (ch, (size_t) numCh, (size_t) n);
        auto up = os.active->processSamplesUp (juce::dsp::AudioBlock<const float> (block));
        for (int cc = 0; cc < numCh; ++cc)
        {
            float* u = up.getChannelPointer ((size_t) cc);
            for (size_t j = 0; j < up.getNumSamples(); ++j)
            {
                float x = u[j];
                if (emph) x = pre.process (x, cc);
                float y = c * (shape (x * inv + bias) - dcTerm);
                if (emph) y = post.process (y, cc);
                u[j] = y;
            }
        }
        os.active->processSamplesDown (block);

        float peakOut = 0.0f;
        for (int cc = 0; cc < numCh; ++cc)
            for (int i = 0; i < n; ++i)
            {
                float y = ch[cc][i];
                if (bias > 0.0f) y = dc.process (y, cc);
                if (mode == 3) y = warmLp.process (y, cc);
                y = clampf (y, -c, c); // final safety: never above the ceiling
                ch[cc][i] = y;
                peakOut = std::max (peakOut, std::abs (y));
            }

        const float g = peakIn > 1.0e-5f ? std::max (0.0f, gainToDb (peakIn) - gainToDb (peakOut)) : 0.0f;
        grDisplay = std::max (g, grDisplay * (float) std::exp (-n / (0.3 * sr)));
        meterDb.store (grDisplay);
    }

private:
    double sr = 44100.0;
    int nch = 2;
    OversamplerPair os;
    Biquad pre, post, warmLp;
    DcBlocker dc;
    float lastSheen = 99.0f, grDisplay = 0.0f;
};
} // namespace hitt
