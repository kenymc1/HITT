// HITT - DSP unit tests. Run: ./HittDspTests  (exit code 0 = all passed)
#include "dsp/Engine.h"
#include "Magic.h"
#include <cstdio>
#include <chrono>
#include <random>

using namespace hitt;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("   [%s:%d]\n", __FILE__, __LINE__); } } while (0)

static constexpr double kSR = 48000.0;

// ---- synthetic drum loop: 4 bars at 120 bpm (kick, snare, hats)
static juce::AudioBuffer<float> makeDrumLoop (double sr, float seconds, float gainDb = -6.0f, bool withKick = true)
{
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    const int beat = (int) (sr * 0.5);
    for (int start = 0; start < n; start += beat / 2)
    {
        const int step = start / (beat / 2);
        const bool kick = withKick && (step % 4 == 0 || step % 8 == 5);
        const bool snare = step % 4 == 2;
        for (int i = 0; i < (int) (sr * 0.6) && start + i < n; ++i)
        {
            const float t = (float) i / (float) sr;
            float s = 0.0f;
            if (kick)
            {
                const float f = 55.0f * (1.0f + 2.0f * std::exp (-t / 0.03f));
                s += 0.9f * std::sin (kTwoPi * f * t) * std::exp (-t / 0.18f);
                if (i < 60) s += 0.3f * u (rng) * (1.0f - i / 60.0f);
            }
            if (snare && t < 0.25f) s += (0.5f * u (rng) + 0.3f * std::sin (kTwoPi * 200.0f * t)) * std::exp (-t / 0.06f);
            if (t < 0.05f) s += 0.15f * u (rng) * std::exp (-t / 0.012f); // hat
            const float pan = 0.1f * u (rng);
            b.addSample (0, start + i, s * (1.0f - pan));
            b.addSample (1, start + i, s * (1.0f + pan));
        }
    }
    b.applyGain (dbToGain (gainDb));
    return b;
}

static void bandLimit (juce::AudioBuffer<float>& b, double sr)
{
    Biquad f1, f2; f1.design (Biquad::Type::lowpass, sr, 12000.0, 0.707); f2 = f1;
    for (int c = 0; c < b.getNumChannels(); ++c)
    { f1.reset(); f2.reset();
      for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (c, i, f2.process (f1.process (b.getSample (c, i), c), c)); }
}

static void render (Engine& e, juce::AudioBuffer<float>& buf, const EngineParams& p, int block = 256)
{
    for (int s = 0; s < buf.getNumSamples(); s += block)
    {
        const int n = std::min (block, buf.getNumSamples() - s);
        juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), buf.getNumChannels(), s, n);
        e.process (view, p);
    }
}

static float rmsDb (const juce::AudioBuffer<float>& b, int from = 0)
{
    double s = 0; int cnt = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = from; i < b.getNumSamples(); ++i) { s += (double) b.getSample (c, i) * b.getSample (c, i); ++cnt; }
    return gainToDb ((float) std::sqrt (s / std::max (1, cnt)));
}
static float peakDb (const juce::AudioBuffer<float>& b, int from = 0)
{
    float p = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = from; i < b.getNumSamples(); ++i) p = std::max (p, std::abs (b.getSample (c, i)));
    return gainToDb (p);
}
static bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}
// energy in a narrow band around freq (two cascaded bandpasses)
static float bandDb (const juce::AudioBuffer<float>& b, float freq, double sr)
{
    Biquad f1, f2;
    f1.design (Biquad::Type::bandpass, sr, freq, 6.0); f2 = f1;
    double e = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float y = f2.process (f1.process (0.5f * (b.getSample (0, i) + b.getSample (1, i)), 0), 0);
        e += (double) y * y;
    }
    return (float) (10.0 * std::log10 (e / b.getNumSamples() + 1e-20));
}

static EngineParams neutral (bool lp)
{
    EngineParams p;
    p.linearPhase = lp;
    for (auto& s : p.slot) { s.on = true; s.inputDb = 0; s.mix = 1; s.mode = 0; }
    p.punch = {};
    p.comp.squeeze = 0;
    p.sat.edge = 0; p.sat.warmth = 0; p.sat.guard = 0;
    p.air.amount = 0; p.air.width = 0; p.air.smooth = 0;
    p.clip.ceilingDb = 0; p.clip.soft = 0; p.clip.grit = 0; p.clip.sheen = 0;
    p.slot[kSub].on = false;
    return p;
}

int main()
{
    std::printf ("HITT DSP tests\n");

    // 1. module order encoding
    {
        bool ok = true;
        for (int i = 0; i < 720; ++i) if (indexFromOrder (orderFromIndex (i)) != i) ok = false;
        CHECK (ok, "order index round trip");
        CHECK (orderFromIndex (0) == (std::array<int, 6> { 0, 1, 2, 3, 4, 5 }), "default order is identity");
    }

    for (int lp = 0; lp < 2; ++lp)
    {
        std::printf ("[%s]\n", lp ? "Linear Phase" : "Zero Latency");
        Engine e; e.prepare (kSR, 512, 2);
        const int L = e.getLatencySamples (lp == 1);
        std::printf ("  reported latency: %d samples (%.2f ms)\n", L, L * 1000.0 / kSR);
        if (lp) CHECK (L > 0 && L < 3000, "linear phase reports a latency");
        else    CHECK (L == 0, "zero latency reports zero");

        // 2. silence stays silent (everything on, sub on)
        {
            auto p = neutral (lp); p.slot[kSub].on = true; p.sat.flutter = 1.0f; p.sat.age = 0.5f;
            p.comp.squeeze = 0.8f; p.air.amount = 1; p.air.width = 1;
            juce::AudioBuffer<float> b (2, 48000); b.clear();
            render (e, b, p);
            CHECK (allFinite (b) && peakDb (b) < -100.0f, "silence in gives silence out (peak %.1f dB)", peakDb (b));
        }

        // 3. everything off = delayed copy of the input
        {
            e.reset();
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            auto in = makeDrumLoop (kSR, 2.0f);
            auto out = in; render (e, out, p);
            float maxErr = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = L + 1000; i < in.getNumSamples(); ++i)
                    maxErr = std::max (maxErr, std::abs (out.getSample (c, i) - in.getSample (c, i - L)));
            CHECK (maxErr < 1.0e-4f, "all modules off = input delayed by reported latency (max err %g)", maxErr);
        }

        // 4. mix at 0% on every module = dry signal
        {
            e.reset();
            auto p = neutral (lp); for (auto& s : p.slot) s.mix = 0; p.comp.squeeze = 0.9f; p.clip.ceilingDb = -12;
            p.slot[kSat].on = p.slot[kClip].on = lp == 1; // zero latency: these two align their dry path fractionally
            const int D = L;
            auto in = makeDrumLoop (kSR, 2.0f);
            auto out = in; render (e, out, p);
            float maxErr = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = L + 24000; i < in.getNumSamples(); ++i)
                    maxErr = std::max (maxErr, std::abs (out.getSample (c, i) - in.getSample (c, i - D)));
            CHECK (maxErr < 1.0e-4f, "0%% mix = dry signal (max err %g)", maxErr);
        }

        // 5. transparent settings with everything on: output lines up with reported latency
        {
            e.reset();
            auto p = neutral (lp);
            auto in = makeDrumLoop (kSR, 3.0f, -30.0f); bandLimit (in, kSR);
            auto out = in; render (e, out, p);
            int bestLag = 0; double best = -1;
            for (int lag = 0; lag <= L + 64; ++lag)
            {
                double xy = 0, xx = 0, yy = 0;
                for (int i = 48000; i < 120000; ++i)
                {
                    const double x = in.getSample (0, i - lag), y = out.getSample (0, i);
                    xy += x * y; xx += x * x; yy += y * y;
                }
                const double r = xy / std::sqrt (xx * yy + 1e-20);
                if (r > best) { best = r; bestLag = lag; }
            }
            std::printf ("  transparent chain: best lag %d, correlation %.4f\n", bestLag, best);
            if (lp) for (int lag = L - 3; lag <= L + 3; ++lag)
            {
                double xy = 0, xx = 0, yy = 0;
                for (int i = 48000; i < 120000; ++i) { const double x = in.getSample (0, i - lag), y = out.getSample (0, i); xy += x * y; xx += x * x; yy += y * y; }
                std::printf ("    lag %d r=%.5f\n", lag, xy / std::sqrt (xx * yy + 1e-20));
            }
            if (lp) CHECK (bestLag == L, "wet signal aligned with reported latency (lag %d vs %d)", bestLag, L);
            else    CHECK (bestLag <= 6, "zero latency wet signal within 6 samples (lag %d)", bestLag);
            CHECK (best > 0.97, "transparent chain stays clean (corr %.4f)", best);
        }

        // 5b. each module on its own lines up with its own latency
        if (lp)
            for (int m = 0; m < kNumModules; ++m)
            {
                Engine one; one.prepare (kSR, 512, 2);
                auto p = neutral (true); for (auto& s : p.slot) s.on = false; p.slot[(size_t) m].on = m != kSub;
                auto in = makeDrumLoop (kSR, 2.0f, -30.0f); bandLimit (in, kSR);
                auto out = in; render (one, out, p);
                const int Lm = one.getLatencySamples (true);
                int bestLag = 0; double best = -1;
                for (int lag = std::max (0, Lm - 8); lag <= Lm + 8; ++lag)
                {
                    double xy = 0, xx = 0, yy = 0;
                    for (int i = 48000; i < 90000; ++i)
                    { const double x = in.getSample (0, i - lag), y = out.getSample (0, i); xy += x * y; xx += x * x; yy += y * y; }
                    const double r = xy / std::sqrt (xx * yy + 1e-20);
                    if (r > best) { best = r; bestLag = lag; }
                }
                std::printf ("  %-9s alone: lag %d (reported %d) r=%.5f\n", moduleTitle (m), bestLag, Lm, best);
                CHECK (bestLag == Lm, "%s alone aligned (lag %d vs %d)", moduleTitle (m), bestLag, Lm);
            }

        // 6. each module audibly changes the sound when pushed
        for (int m = 0; m < kNumModules; ++m)
        {
            e.reset();
            auto p = neutral (lp);
            for (auto& s : p.slot) s.on = false;
            p.slot[(size_t) m].on = true;
            switch (m)
            {
                case kPunch: p.punch = { 1.0f, 1.0f, -0.5f, -0.5f }; break;
                case kComp:  p.comp.squeeze = 0.9f; p.comp.speed = 0.9f; break;
                case kSat:   p.slot[kSat].mode = 2; p.sat.edge = 0.8f; p.slot[kSat].inputDb = 12; break;
                case kSub:   p.sub.levelDb = 0; break;
                case kAir:   p.air.amount = 1; p.air.width = 1; break;
                case kClip:  p.clip.ceilingDb = -9; break;
            }
            auto in = makeDrumLoop (kSR, 2.0f);
            auto out = in; render (e, out, p);
            double diff = 0, ref = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = L + 4800; i < in.getNumSamples(); ++i)
                {
                    const double d = out.getSample (c, i) - in.getSample (c, i - L);
                    diff += d * d; ref += (double) in.getSample (c, i - L) * in.getSample (c, i - L);
                }
            const float changeDb = (float) (10.0 * std::log10 (diff / ref + 1e-20));
            std::printf ("  %-9s difference from dry: %6.1f dB, activity %.2f\n", moduleTitle (m), changeDb,
                         e.getSlot (m).activity.load());
            CHECK (allFinite (out), "%s output finite", moduleTitle (m));
            CHECK (changeDb > -30.0f, "%s changes the sound", moduleTitle (m));
        }

        // 7. COMP keeps loudness close to the input (automatic gain match)
        {
            e.reset();
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kComp].on = true; p.comp.squeeze = 0.8f;
            for (int mode = 0; mode < 4; ++mode)
            {
                e.reset(); p.slot[kComp].mode = mode;
                auto in = makeDrumLoop (kSR, 6.0f);
                auto out = in; render (e, out, p);
                const float d = rmsDb (out, 96000) - rmsDb (in, 96000);
                std::printf ("  COMP mode %d level change %+.2f dB, GR %.1f dB\n", mode, d, e.getSlot (kComp).getModule().meterDb.load());
                CHECK (std::abs (d) < 1.5f, "COMP mode %d gain matched (%+.2f dB)", mode, d);
            }
        }

        // 8. SATURATE compensates loudness in every mode
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kSat].on = true; p.slot[kSat].inputDb = 9; p.sat.edge = 0.5f; p.sat.warmth = 0.6f; p.sat.guard = 0.5f;
            for (int mode = 0; mode < 5; ++mode)
            {
                e.reset(); p.slot[kSat].mode = mode;
                auto in = makeDrumLoop (kSR, 6.0f);
                auto out = in; render (e, out, p);
                const float d = rmsDb (out, 96000) - rmsDb (in, 96000);
                std::printf ("  SAT mode %d level change %+.2f dB\n", mode, d);
                CHECK (std::abs (d) < 2.0f, "SAT mode %d loudness compensated (%+.2f dB)", mode, d);
            }
        }

        // 9. CLIP never goes above its ceiling
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kClip].on = true; p.slot[kClip].inputDb = 12; p.clip.ceilingDb = -1.0f; p.clip.grit = 0.5f; p.clip.sheen = 0.7f;
            for (int mode = 0; mode < 5; ++mode)
            {
                e.reset(); p.slot[kClip].mode = mode;
                auto in = makeDrumLoop (kSR, 2.0f, 0.0f);
                auto out = in; render (e, out, p);
                const float pk = peakDb (out);
                CHECK (pk <= -1.0f + 0.01f, "CLIP mode %d respects ceiling (peak %.3f dB)", mode, pk);
                CHECK (e.getSlot (kClip).getModule().meterDb.load() > 0.5f, "CLIP mode %d meter shows reduction", mode);
            }
        }

        // 10. SUB adds energy at its tuned pitch under the kicks
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.sub.tuneHz = 35; p.sub.levelDb = 0; p.sub.decayMs = 1200;
            auto in = makeDrumLoop (kSR, 4.0f);
            e.reset(); p.slot[kSub].on = false;
            auto off = in; render (e, off, p);
            e.reset(); p.slot[kSub].on = true;
            auto on = in; render (e, on, p);
            const float gain = bandDb (on, 35, kSR) - bandDb (off, 35, kSR);
            std::printf ("  SUB energy at 35 Hz: %+.1f dB, kicks detected %d (loop has 6)\n", gain,
                         static_cast<SubModule&> (e.getSlot (kSub).getModule()).triggerCount);
            CHECK (gain > 6.0f, "SUB adds energy at the tuned pitch (%+.1f dB)", gain);

            // no kicks -> no sub
            const int before = static_cast<SubModule&> (e.getSlot (kSub).getModule()).triggerCount;
            e.reset();
            auto noKick = makeDrumLoop (kSR, 4.0f, -6.0f, false);
            auto nk = noKick; render (e, nk, p);
            const float g2 = bandDb (nk, 35, kSR) - bandDb (noKick, 35, kSR);
            const int falseHits = static_cast<SubModule&> (e.getSlot (kSub).getModule()).triggerCount - before;
            CHECK (g2 < 3.0f && falseHits <= 1, "SUB stays quiet without kicks (%+.1f dB, %d false hits)", g2, falseHits);
        }

        // 11. mono works
        {
            Engine m; m.prepare (kSR, 512, 1);
            auto p = neutral (lp); p.slot[kSub].on = true; p.comp.squeeze = 0.5f; p.air.width = 1;
            auto st = makeDrumLoop (kSR, 1.0f);
            juce::AudioBuffer<float> mono (1, st.getNumSamples()); mono.copyFrom (0, 0, st, 0, 0, st.getNumSamples());
            render (m, mono, p);
            CHECK (allFinite (mono) && rmsDb (mono) > -60.0f, "mono processing");
        }

        // 12. odd block sizes and big host blocks
        {
            e.reset();
            auto p = neutral (lp); p.comp.squeeze = 0.5f; p.slot[kSub].on = true;
            auto a = makeDrumLoop (kSR, 1.0f);
            juce::AudioBuffer<float> big (a);
            render (e, big, p, 2048);   // larger than the prepared max block
            e.reset();
            auto small = a; render (e, small, p, 37);
            CHECK (allFinite (big) && allFinite (small), "odd and oversized blocks");
        }

        // 13. moving the module order mid-stream stays finite and click-free-ish
        {
            e.reset();
            auto p = neutral (lp); p.comp.squeeze = 0.5f;
            auto a = makeDrumLoop (kSR, 2.0f);
            for (int s = 0, k = 0; s < a.getNumSamples(); s += 256, ++k)
            {
                p.order = orderFromIndex ((k / 20) * 37 % 720);
                const int n = std::min (256, a.getNumSamples() - s);
                juce::AudioBuffer<float> view (a.getArrayOfWritePointers(), 2, s, n);
                e.process (view, p);
            }
            CHECK (allFinite (a) && peakDb (a) < 6.0f, "reordering while playing");
        }

        // 14. speed
        {
            e.reset();
            EngineParams p; p.linearPhase = lp; p.slot[kSub].on = true;
            for (auto& s : p.slot) s.on = true;
            auto a = makeDrumLoop (kSR, 10.0f);
            const auto t0 = std::chrono::steady_clock::now();
            render (e, a, p, 512);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("  CPU: 10 s of stereo audio in %.3f s (%.1f%% of one core)\n", secs, secs * 10.0);
            CHECK (secs < 5.0, "runs faster than real time");
        }
    }

    // 15. MAGIC creates valid settings across more than 50 parameters
    {
        const auto& defs = paramDefs();
        MagicInput mi; mi.hasSignal = true; mi.rmsDb = -18; mi.peakDb = -4; mi.lowRatio = 0.2f; mi.highRatio = 0.02f; mi.onsetsPerSec = 4;
        bool inRange = true, known = true;
        size_t count = 0;
        for (uint32_t seed = 1; seed < 200; ++seed)
        {
            auto vals = generateMagic (mi, seed);
            count = vals.size();
            for (auto& [id, v] : vals)
            {
                auto it = std::find_if (defs.begin(), defs.end(), [&] (const ParamDef& d) { return d.id == id; });
                if (it == defs.end()) { known = false; std::printf ("  unknown id %s\n", id.c_str()); continue; }
                float mx = it->kind == ParamDef::Choice ? (float) it->choices.size() - 1 : it->kind == ParamDef::Bool ? 1.0f : it->max;
                float mn = it->kind == ParamDef::Float || it->kind == ParamDef::Int ? it->min : 0.0f;
                if (v < mn - 1e-3f || v > mx + 1e-3f) { inRange = false; std::printf ("  %s=%g out of range\n", id.c_str(), v); }
                if (id == "order" && orderFromIndex ((int) v)[5] != kClip) inRange = false;
            }
        }
        std::printf ("MAGIC sets %zu parameters, %zu parameters total\n", count, defs.size());
        CHECK (known, "MAGIC uses real parameter ids");
        CHECK (inRange, "MAGIC values within range, CLIP kept last");
        CHECK (count > 50, "MAGIC covers more than 50 parameters");
        // steered by audio: a thin loop is more likely to get SUB
        int subThin = 0, subFat = 0;
        MagicInput fat = mi; fat.lowRatio = 0.6f;
        for (uint32_t seed = 1; seed < 200; ++seed)
        {
            for (auto& [id, v] : generateMagic (mi, seed)) if (id == "sub_on") subThin += (int) v;
            for (auto& [id, v] : generateMagic (fat, seed)) if (id == "sub_on") subFat += (int) v;
        }
        CHECK (subThin > subFat * 2, "MAGIC listens to the audio (sub on: thin %d vs bass-heavy %d)", subThin, subFat);
    }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
