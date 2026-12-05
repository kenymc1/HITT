// HITT - DSP unit tests. Run: ./HittDspTests  (exit code 0 = all passed)
#include "dsp/Engine.h"
#include "Magic.h"
#include "Presets.h"
#include <cstdio>
#include <cstdlib>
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
    p.bite.amount = 0;
    p.slot[kVerb].on = false;
    return p;
}

int main()
{
    std::printf ("HITT DSP tests\n");

    // 1. module order encoding
    {
        bool ok = true;
        for (int i = 0; i < kNumOrders; ++i) if (indexFromOrder (orderFromIndex (i)) != i) ok = false;
        CHECK (ok, "order index round trip (%d orders)", kNumOrders);
        CHECK (orderFromIndex (0) == (std::array<int, kNumModules> { 0, 1, 2, 3, 4, 5, 6, 7, 8 }), "index 0 is the identity");
        CHECK (orderFromIndex (defaultOrderIndex()) == EngineParams().order, "default order decodes");
        // 0.2 sessions: the old order is kept, BITE goes before AIR, VERB at the end
        CHECK (orderFromIndex (migrateOrderFrom6 (0)) == EngineParams().order, "0.2 default order migrates to the 0.4 default");
        const auto m = migrateOrderFrom6 (PermutationCode<6>::encode ({ kClip, kAir, kSat, kSub, kComp, kPunch }));
        CHECK (orderFromIndex (m) == (std::array<int, kNumModules> { kPitch, kClip, kBite, kAir, kSat, kSub, kComp, kPunch, kVerb }), "0.2 custom order migrates");
        // 0.3 sessions: the 8-module order is kept and PITCH goes first
        CHECK (orderFromIndex (migrateOrderFrom8 (PermutationCode<8>::encode ({ kVerb, kClip, kBite, kAir, kSat, kSub, kComp, kPunch })))
                 == (std::array<int, kNumModules> { kPitch, kVerb, kClip, kBite, kAir, kSat, kSub, kComp, kPunch }), "0.3 custom order migrates");
        // INTENSITY at 100% changes nothing
        EngineParams a, b; applyIntensity (b, 1.0f);
        CHECK (a.comp.squeeze == b.comp.squeeze && a.sat.edge == b.sat.edge && a.sub.levelDb == b.sub.levelDb, "INTENSITY 100%% is neutral");
        applyIntensity (b, 2.0f);
        CHECK (b.comp.squeeze > a.comp.squeeze && b.air.amount > a.air.amount, "INTENSITY 200%% pushes the modules harder");

        // SIMPLE macros at 0 change nothing (old sessions sound the same)
        {
            EngineParams x, y; applyMacros (y, {});
            bool same = x.comp.squeeze == y.comp.squeeze && x.sat.edge == y.sat.edge && x.sub.levelDb == y.sub.levelDb
                     && x.air.amount == y.air.amount && x.punch.bite == y.punch.bite && x.clip.grit == y.clip.grit;
            for (int m = 0; m < kNumModules; ++m) same = same && x.slot[(size_t) m].on == y.slot[(size_t) m].on && x.slot[(size_t) m].mix == y.slot[(size_t) m].mix;
            CHECK (same, "SIMPLE macros at 0 are neutral");
            Macros k; k.punch = 1; k.body = 1; k.crunch = 1; k.shine = 1; k.space = 1;
            applyMacros (y, k);
            CHECK (y.punch.bite > x.punch.bite && y.sub.levelDb > x.sub.levelDb && y.sat.edge > x.sat.edge && y.air.amount > x.air.amount,
                   "SIMPLE macros push their modules");
            CHECK (y.slot[kSub].on && y.slot[kBite].on && y.slot[kVerb].on, "SIMPLE macros switch on the modules they need");
        }
        // MORPH: ends match the two settings, the middle sits between
        {
            EngineParams x, y;
            y.comp.squeeze = 0.9f; y.sub.tuneHz = 80; y.slot[kVerb].on = true; y.slot[kVerb].mix = 0.6f; y.slot[kSat].mode = 2;
            const auto t0 = morphParams (x, y, 0.0f), t1 = morphParams (x, y, 1.0f), h = morphParams (x, y, 0.5f);
            CHECK (t0.comp.squeeze == x.comp.squeeze && t0.sub.tuneHz == x.sub.tuneHz && t0.slot[kVerb].on == x.slot[kVerb].on, "MORPH at 0 is the current setting");
            CHECK (std::abs (t1.comp.squeeze - y.comp.squeeze) < 1e-6f && std::abs (t1.sub.tuneHz - y.sub.tuneHz) < 1e-3f
                     && t1.slot[kVerb].on && std::abs (t1.slot[kVerb].mix - 0.6f) < 1e-6f, "MORPH at 100%% is the target snapshot");
            CHECK (h.comp.squeeze > x.comp.squeeze && h.comp.squeeze < y.comp.squeeze && h.sub.tuneHz > x.sub.tuneHz && h.sub.tuneHz < y.sub.tuneHz
                     && h.slot[kVerb].on && h.slot[kVerb].mix > 0 && h.slot[kVerb].mix < 0.6f, "MORPH halfway sits between and fades VERB in");
            CHECK (morphParams (x, y, 1.0f).linearPhase == x.linearPhase, "MORPH never changes the phase mode (no latency jump)");
        }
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
                case kBite:  p.bite.amount = 0.8f; p.bite.triggerDb = -40; break;
                case kVerb:  p.verb.decaySec = 2.0f; break;
                case kPitch: p.pitch.semis = -5; break;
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

        // 10b. BITE fires on snares and hats, not on kicks
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kBite].on = true; p.bite.amount = 0.6f; p.bite.triggerDb = -36;
            auto& bite = static_cast<BiteModule&> (e.getSlot (kBite).getModule());
            for (int mode = 0; mode < BiteModule::numSources; ++mode)
            {
                e.reset(); p.slot[kBite].mode = mode;
                const int before = bite.triggerCount;
                auto in = makeDrumLoop (kSR, 2.0f);
                auto out = in; render (e, out, p);
                double diff = 0;
                for (int c = 0; c < 2; ++c)
                    for (int i = L; i < in.getNumSamples(); ++i) { const double d = out.getSample (c, i) - in.getSample (c, i - L); diff += d * d; }
                const bool silentSource = mode == BiteModule::userSample;   // nothing loaded yet
                CHECK (allFinite (out) && (silentSource ? diff < 1e-9 : diff > 1e-3), "BITE source %d adds a burst (%g)", mode, diff);
                if (mode == 0) std::printf ("  BITE fired %d times on a loop with 8 snare and hat steps per second\n", bite.triggerCount - before);
                if (mode == 0) CHECK (bite.triggerCount - before >= 8, "BITE fires on the snares and hats (%d)", bite.triggerCount - before);
            }
            // a pure kick (a low sine thump) does not fire it
            e.reset(); p.slot[kBite].mode = 0;
            const int before = bite.triggerCount;
            juce::AudioBuffer<float> kick (2, 96000); kick.clear();
            for (int s = 0; s < 96000; s += 24000)
                for (int i = 0; i < 12000; ++i)
                {
                    const float t = (float) i / (float) kSR;
                    const float x = 0.7f * std::sin (kTwoPi * 50.0f * t) * std::exp (-t / 0.15f) * std::min (1.0f, t / 0.004f);
                    kick.setSample (0, s + i, x); kick.setSample (1, s + i, x);
                }
            render (e, kick, p);
            CHECK (bite.triggerCount - before <= 1, "BITE ignores a clean kick (%d hits)", bite.triggerCount - before);
        }

        // 10c. VERB: every style leaves a tail after the hits, stays finite, and is silent on silence
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kVerb].on = true; p.slot[kVerb].mix = 1.0f; p.verb.decaySec = 1.5f; p.verb.duck = 0.0f;
            for (int mode = 0; mode < 8; ++mode)
            {
                e.reset(); p.slot[kVerb].mode = mode;
                juce::AudioBuffer<float> b (2, 96000); b.clear();
                auto loop = makeDrumLoop (kSR, 1.0f);
                for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, loop, c, 0, 48000);
                render (e, b, p);
                double tail = 0; for (int i = 48000 + 4800; i < 96000; ++i) tail += (double) b.getSample (0, i) * b.getSample (0, i);
                const float tailDb = (float) (10.0 * std::log10 (tail / 43200.0 + 1e-20));
                std::printf ("  VERB style %d tail %.1f dB, wet peak %.1f dB\n", mode, tailDb, e.getSlot (kVerb).getModule().meterDb.load());
                CHECK (allFinite (b) && peakDb (b) < 12.0f, "VERB style %d finite", mode);
                CHECK (mode >= 6 || tailDb > -70.0f, "VERB style %d leaves a tail (%.1f dB)", mode, tailDb);
            }
        }

        // 10c2. VERB impulse response: the tail rings at a sensible level and dies at about the DECAY time
        if (! lp)
        {
            VerbModule v; v.prepare (kSR, 512, 2);
            EngineParams p; p.verb.decaySec = 1.5f; p.verb.duck = 0;
            const int N = 96000;
            std::vector<float> l ((size_t) N, 0.f), r ((size_t) N, 0.f); l[0] = r[0] = 1.0f;
            for (int s0 = 0; s0 < N; s0 += 512) { float* ch[2] = { l.data() + s0, r.data() + s0 }; v.process (ch, 2, std::min (512, N - s0), p, 1); }
            l[0] -= 1.0f;
            auto win = [&] (int a) { double en = 0; for (int i = a; i < a + 9600; ++i) en += (double) l[(size_t) i] * l[(size_t) i]; return 10.0 * std::log10 (en + 1e-30); };
            const double e1 = win (9600), e5 = win (48000);
            const double rt60 = 60.0 / ((e1 - e5) / 0.8);
            std::printf ("  VERB impulse: %.1f dB at 200 ms, RT60 about %.2f s (set 1.5 s)\n", e1, rt60);
            CHECK (e1 > -30.0 && e1 < 6.0, "VERB tail level sensible (%.1f dB)", e1);
            CHECK (rt60 > 1.0 && rt60 < 2.2, "VERB decay follows DECAY (%.2f s)", rt60);
        }

        // 10d. MASTER: MIX at 0% gives back the untouched input, lined up in time, with everything pushed
        {
            e.reset();
            EngineParams p; p.linearPhase = lp;
            for (auto& s : p.slot) s.on = true;
            p.comp.squeeze = 0.9f; p.master.density = 1.0f; p.master.lowDb = 6; p.inputDb = 6; p.outputDb = -6;
            p.master.mix = 0.0f;
            auto in = makeDrumLoop (kSR, 2.0f);
            auto out = in; render (e, out, p);
            float maxErr = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = L + 1000; i < in.getNumSamples(); ++i)
                    maxErr = std::max (maxErr, std::abs (out.getSample (c, i) - in.getSample (c, i - L)));
            CHECK (maxErr < 1.0e-4f, "MASTER MIX 0%% = untouched input delayed by the reported latency (max err %g)", maxErr);
        }

        // 10e. MASTER: DENSITY keeps peaks under 0 dBFS and makes it louder; EQ shelves move the right end
        {
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            auto in = makeDrumLoop (kSR, 3.0f, 0.0f);
            e.reset(); auto dry = in; render (e, dry, p);
            p.master.density = 1.0f;
            e.reset(); auto dense = in; render (e, dense, p);
            std::printf ("  DENSITY: level %+.1f dB, peak %.2f dBFS\n", rmsDb (dense, 48000) - rmsDb (dry, 48000), peakDb (dense));
            CHECK (peakDb (dense) <= 0.05f && rmsDb (dense, 48000) > rmsDb (dry, 48000) + 1.0f, "DENSITY: denser and louder, peaks held under 0 dBFS");
            p.master.density = 0.0f; p.master.lowDb = 6.0f; p.master.highDb = -6.0f;
            e.reset(); auto eq = in; render (e, eq, p);
            const float lo = bandDb (eq, 60, kSR) - bandDb (dry, 60, kSR), hi = bandDb (eq, 16000, kSR) - bandDb (dry, 16000, kSR);
            std::printf ("  EQ: low shelf %+.1f dB at 60 Hz, high shelf %+.1f dB at 16 kHz\n", lo, hi);
            CHECK (lo > 3.5f && hi < -4.0f, "EQ shelves boost and cut where they should");
            p.master.lowDb = 0; p.master.highDb = 0; p.master.loCutHz = 200; p.master.hiCutHz = 3000;
            e.reset(); auto cut = in; render (e, cut, p);
            CHECK (bandDb (cut, 50, kSR) < bandDb (dry, 50, kSR) - 12.0f && bandDb (cut, 10000, kSR) < bandDb (dry, 10000, kSR) - 12.0f,
                   "LO CUT and HI CUT roll off the ends");
        }

        // 10f. COMP band meters show where it squeezes
        {
            e.reset();
            auto p = neutral (lp); for (auto& s : p.slot) s.on = false;
            p.slot[kComp].on = true; p.comp.squeeze = 0.8f;
            auto in = makeDrumLoop (kSR, 1.0f, 0.0f);
            render (e, in, p);
            auto& comp = static_cast<CompModule&> (e.getSlot (kComp).getModule());
            float mx = 0; for (auto& g : comp.bandGr) mx = std::max (mx, g.load());
            CHECK (mx > 0.5f, "COMP band meters read gain reduction (%.1f dB)", mx);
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
                if (id == "order" && (orderFromIndex ((int) v)[kNumModules - 2] != kClip || orderFromIndex ((int) v)[kNumModules - 1] != kVerb)) inRange = false;
            }
        }
        std::printf ("MAGIC sets %zu parameters, %zu parameters total\n", count, defs.size());
        CHECK (known, "MAGIC uses real parameter ids");
        CHECK (inRange, "MAGIC values within range, CLIP and VERB kept at the end");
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

    // 15b. every factory preset uses real parameters, inside their ranges
    {
        bool ok = true;
        for (const auto& fp : factoryPresets())
            for (const auto& [id, v] : fp.values)
            {
                auto it = std::find_if (paramDefs().begin(), paramDefs().end(), [&] (const ParamDef& d) { return d.id == id; });
                if (it == paramDefs().end()) { ok = false; std::printf ("  %s: unknown id %s\n", fp.name, id.c_str()); continue; }
                const float mx = it->kind == ParamDef::Choice ? (float) it->choices.size() - 1 : it->kind == ParamDef::Bool ? 1.0f : it->max;
                const float mn = it->kind == ParamDef::Choice || it->kind == ParamDef::Bool ? 0.0f : it->min;
                if (v < mn || v > mx) { ok = false; std::printf ("  %s: %s=%g out of range\n", fp.name, id.c_str(), v); }
            }
        CHECK (ok, "%zu factory presets use real parameters within range", factoryPresets().size());
    }

    // 16. 0.4: PITCH, FOCUS, COMP lift, SUB Growl, DENSITY stacking, GROOVE follower
    {
        const int hitEvery = 12000;   // 4 hits a second
        auto makeHits = [&] (float freq, float decaySec, float seconds)
        {
            juce::AudioBuffer<float> b (2, (int) (kSR * seconds)); b.clear();
            for (int start = 2400; start < b.getNumSamples(); start += hitEvery)
                for (int i = 0; i < hitEvery && start + i < b.getNumSamples(); ++i)
                {
                    const float t = (float) i / (float) kSR;
                    const float v = 0.5f * std::sin (kTwoPi * freq * t) * std::exp (-t / decaySec);
                    b.setSample (0, start + i, v); b.setSample (1, start + i, v);
                }
            return b;
        };
        auto only = [] (int m) { auto p = neutral (false); for (auto& s : p.slot) s.on = false; p.slot[(size_t) m].on = true; return p; };

        // PITCH moves the pitch, down and up
        for (const float semis : { -12.0f, 7.0f })
            for (int mode : { 0, 1, 2 })
            {
                Engine e; e.prepare (kSR, 512, 2);
                auto p = only (kPitch); p.slot[kPitch].mode = mode; p.pitch.semis = semis;
                auto in = makeHits (440.0f, 0.12f, 3.0f);
                auto out = in; render (e, out, p);
                const float target = 440.0f * std::exp2 (semis / 12.0f);
                const float atTarget = bandDb (out, target, kSR) - bandDb (in, target, kSR);
                const float atOld = bandDb (out, 440.0f, kSR) - bandDb (in, 440.0f, kSR);
                std::printf ("  PITCH %+.0f st mode %d: %.0f Hz %+.1f dB, 440 Hz %+.1f dB\n", semis, mode, target, atTarget, atOld);
                CHECK (allFinite (out), "PITCH output finite");
                CHECK (atTarget > 15.0f && atOld < -6.0f, "PITCH %+.0f st (mode %d) lands on the new pitch", semis, mode);
            }

        // PITCH keeps each hit's attack on time (Zero Latency, tuning down)
        {
            Engine e; e.prepare (kSR, 512, 2);
            auto p = only (kPitch); p.pitch.semis = -5;
            auto in = makeHits (200.0f, 0.05f, 3.0f);
            auto out = in; render (e, out, p);
            int worst = 0, hitsSeen = 0;
            for (int start = 2400 + hitEvery * 2; start < in.getNumSamples() - hitEvery; start += hitEvery)
            {
                int k = start - 200;
                while (k < start + 2000 && std::abs (out.getSample (0, k)) < 0.1f) ++k;
                worst = std::max (worst, std::abs (k - start)); ++hitsSeen;
            }
            std::printf ("  PITCH attack timing: worst %d samples over %d hits\n", worst, hitsSeen);
            CHECK (worst <= 48, "PITCH keeps the attack within 1 ms (%d samples)", worst);
            CHECK (e.getLatencySamples (false) == 0, "PITCH adds no latency in Zero Latency");
        }

        // FOCUS: SAT on the hits only, or the tails only
        {
            auto changeIn = [&] (float focus, bool hitPart)
            {
                Engine e; e.prepare (kSR, 512, 2);
                auto p = only (kSat); p.slot[kSat].mode = 2; p.sat.edge = 0.9f; p.slot[kSat].inputDb = 12; p.slot[kSat].focus = focus;
                auto in = makeHits (150.0f, 0.15f, 3.0f);
                auto out = in; render (e, out, p);
                double d = 0, r = 0;
                for (int start = 2400 + hitEvery * 2; start < in.getNumSamples() - hitEvery; start += hitEvery)
                {
                    const int a = hitPart ? start : start + 4800, b = hitPart ? start + 480 : start + 9600;
                    for (int i = a; i < b; ++i) { const double x = in.getSample (0, i), y = out.getSample (0, i); d += (y - x) * (y - x); r += x * x; }
                }
                return (float) (10.0 * std::log10 (d / r + 1e-20));
            };
            const float hH = changeIn (-1.0f, true), hT = changeIn (-1.0f, false);
            const float tH = changeIn (1.0f, true), tT = changeIn (1.0f, false);
            std::printf ("  FOCUS hits: hit %.1f dB tail %.1f dB | FOCUS tails: hit %.1f dB tail %.1f dB\n", hH, hT, tH, tT);
            CHECK (hH > hT + 10.0f, "FOCUS -100%% works on the hits");
            CHECK (tT > tH + 10.0f, "FOCUS +100%% works on the tails");
        }

        // COMP Upward lifts the quiet tails against the hits
        for (int mode : { 4, 5 })
        {
            Engine e; e.prepare (kSR, 512, 2);
            auto p = only (kComp); p.slot[kComp].mode = mode; p.comp.lift = 1.0f; p.comp.squeeze = 0.5f;
            auto in = makeHits (180.0f, 0.06f, 4.0f);
            in.applyGain (0.5f);
            auto out = in; render (e, out, p);
            auto seg = [&] (const juce::AudioBuffer<float>& b, int off, int len)
            {
                double s = 0; int c = 0;
                for (int start = 2400 + hitEvery * 4; start < b.getNumSamples() - hitEvery; start += hitEvery)
                    for (int i = start + off; i < start + off + len; ++i) { s += (double) b.getSample (0, i) * b.getSample (0, i); ++c; }
                return (float) (10.0 * std::log10 (s / c + 1e-20));
            };
            const float inRatio = seg (in, 7200, 2400) - seg (in, 0, 960);
            const float outRatio = seg (out, 7200, 2400) - seg (out, 0, 960);
            std::printf ("  COMP %s: tail vs hit %.1f dB -> %.1f dB\n", mode == 4 ? "Upward" : "Up + Down", inRatio, outRatio);
            CHECK (allFinite (out), "COMP upward output finite");
            CHECK (outRatio > inRatio + 4.0f, "COMP %s lifts the tails", mode == 4 ? "Upward" : "Up + Down");
        }

        // SUB Growl adds harmonics on top of the sine
        {
            float h[2] {};
            for (int g = 0; g < 2; ++g)
            {
                Engine e; e.prepare (kSR, 512, 2);
                auto p = only (kSub); p.slot[kSub].mode = g ? 3 : 0; p.sub.levelDb = 0; p.sub.color = 0.15f;
                const auto in = makeDrumLoop (kSR, 3.0f);
                auto out = in; render (e, out, p);
                CHECK (allFinite (out), "SUB output finite");
                out.addFrom (0, 0, in, 0, 0, in.getNumSamples(), -1.0f); out.addFrom (1, 0, in, 1, 0, in.getNumSamples(), -1.0f); // the sub on its own
                const float harm = gainToDb (std::sqrt (dbToGain (bandDb (out, 100.0f, kSR)) + dbToGain (bandDb (out, 150.0f, kSR))));
                h[g] = 2.0f * harm - bandDb (out, 50.0f, kSR);
            }
            std::printf ("  SUB harmonics vs 50 Hz: clean %.1f dB, Growl %.1f dB\n", h[0], h[1]);
            CHECK (h[1] > h[0] + 6.0f, "SUB Growl is richer than the clean sub");
        }

        // DENSITY 1x / 2x / 4x: more stages, denser and still under control
        {
            float crest[3] {}, pk[3] {};
            const int stacks[3] { 1, 2, 4 };
            for (int k = 0; k < 3; ++k)
            {
                Engine e; e.prepare (kSR, 512, 2);
                auto p = neutral (false); for (auto& s : p.slot) s.on = false;
                p.master.density = 0.7f; p.master.stack = stacks[k];
                auto out = makeDrumLoop (kSR, 4.0f); out.applyGain (2.0f); render (e, out, p);
                CHECK (allFinite (out), "DENSITY %dx output finite", stacks[k]);
                pk[k] = peakDb (out, 48000); crest[k] = pk[k] - rmsDb (out, 48000);
            }
            std::printf ("  DENSITY crest factor: 1x %.1f dB, 2x %.1f dB, 4x %.1f dB (peaks %.1f %.1f %.1f dBFS)\n",
                         crest[0], crest[1], crest[2], pk[0], pk[1], pk[2]);
            CHECK (crest[1] < crest[0] - 0.3f && crest[2] < crest[1] - 0.3f, "each DENSITY stage makes the sound denser");
            CHECK (pk[2] < 1.0f, "DENSITY 4x stays under control (%.1f dBFS)", pk[2]);
        }

        // GROOVE follower: high on the hits, low between them
        {
            GrooveFollower g; g.prepare (kSR);
            auto in = makeHits (150.0f, 0.04f, 3.0f);
            float onHit = 0, between = 1;
            for (int s = 0; s < in.getNumSamples(); s += 256)
            {
                const float* ptrs[2] { in.getReadPointer (0, s), in.getReadPointer (1, s) };
                const auto v = g.process (ptrs, 2, std::min (256, in.getNumSamples() - s), 0.2f);
                const int pos = s % hitEvery;
                if (s > kSR) { if (pos > 2400 && pos < 2400 + 512) onHit = std::max (onHit, v); if (pos > 2400 + 9000 && pos < 2400 + 9600) between = std::min (between, v); }
            }
            std::printf ("  GROOVE follower: %.2f on the hits, %.2f between them\n", onHit, between);
            CHECK (onHit > 0.7f && between < 0.3f, "GROOVE follows the hits");
        }
    }

    // SIMPLE and MORPH through the engine: macros at 0 render the same, macros up stay clean
    {
        auto in = makeDrumLoop (kSR, 2.0f);
        Engine e1; e1.prepare (kSR, 512, 2);
        Engine e2; e2.prepare (kSR, 512, 2);
        EngineParams plain, zero; applyMacros (zero, {});
        auto o1 = in, o2 = in; render (e1, o1, plain); render (e2, o2, zero);
        float maxErr = 0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) maxErr = std::max (maxErr, std::abs (o1.getSample (c, i) - o2.getSample (c, i)));
        CHECK (maxErr == 0.0f, "SIMPLE macros at 0 render bit-identical (max diff %g)", maxErr);

        for (int which = 0; which < 5; ++which)
        {
            Engine e3; e3.prepare (kSR, 512, 2);
            EngineParams p; Macros k;
            float* f[] { &k.punch, &k.body, &k.crunch, &k.shine, &k.space };
            *f[which] = 1.0f; applyMacros (p, k); applyIntensity (p, 2.0f);
            auto o3 = in; render (e3, o3, p);
            float diff = 0;
            for (int i = 0; i < in.getNumSamples(); ++i) diff = std::max (diff, std::abs (o3.getSample (0, i) - o1.getSample (0, i)));
            static const char* names[] { "PUNCH", "BODY", "CRUNCH", "SHINE", "SPACE" };
            CHECK (allFinite (o3) && peakDb (o3) < 6.0f && diff > 1e-3f, "SIMPLE %s at 100%% (INTENSITY 200%%) changes the sound and stays finite (peak %.1f dB)", names[which], peakDb (o3));
        }

        // MORPH swept 0 to 100% over the loop stays finite
        Engine e4; e4.prepare (kSR, 512, 2);
        EngineParams a, b; b.comp.squeeze = 0.9f; b.slot[kVerb].on = true; b.slot[kVerb].mix = 0.5f; b.slot[kSat].mode = 3; b.sub.tuneHz = 70; b.slot[kSub].on = true;
        auto o4 = in;
        for (int s = 0; s < o4.getNumSamples(); s += 256)
        {
            const int n = std::min (256, o4.getNumSamples() - s);
            juce::AudioBuffer<float> blk (o4.getArrayOfWritePointers(), 2, s, n);
            e4.process (blk, morphParams (a, b, (float) s / o4.getNumSamples()));
        }
        CHECK (allFinite (o4) && peakDb (o4) < 6.0f, "MORPH swept 0 to 100%% stays clean (peak %.1f dB)", peakDb (o4));
    }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
