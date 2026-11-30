#pragma once
// HITT - MAGIC: builds a fresh combination of settings across every module,
// steered by what the incoming audio sounds like (balance, peakiness, density).
#include <random>
#include <utility>
#include "ParamDefs.h"
#include "dsp/DspUtils.h"

namespace hitt
{
struct MagicInput
{
    bool hasSignal = false;
    float rmsDb = -100, peakDb = -100; // input level
    float lowRatio = 0.3f;             // share of energy below 150 Hz
    float highRatio = 0.05f;           // share of energy above 5 kHz
    float onsetsPerSec = 2.0f;         // hit density
    std::array<int, kNumModules> currentOrder = EngineParams().order;
};

using ParamValues = std::vector<std::pair<std::string, float>>; // id, plain value

inline ParamValues generateMagic (const MagicInput& in, uint32_t seed)
{
    std::mt19937 rng (seed);
    auto uni = [&] (float a, float b) { return std::uniform_real_distribution<float> (a, b) (rng); };
    auto around = [&] (float centre, float spread, float lo, float hi) { return clampf (centre + uni (-spread, spread), lo, hi); };
    auto chance = [&] (float p) { return uni (0.0f, 1.0f) < p; };
    auto pick = [&] (int n) { return std::uniform_int_distribution<int> (0, n - 1) (rng); };

    // What the audio tells us (sensible guesses when nothing is playing)
    const float crest = in.hasSignal ? clampf (in.peakDb - in.rmsDb, 3.0f, 30.0f) : 14.0f;
    const float spiky = clampf ((crest - 10.0f) / 12.0f, 0.0f, 1.0f);   // 0 squashed .. 1 very peaky
    const float lows = in.hasSignal ? clampf (in.lowRatio / 0.6f, 0.0f, 1.0f) : 0.5f; // 1 = bass heavy
    const float highs = in.hasSignal ? clampf (in.highRatio / 0.15f, 0.0f, 1.0f) : 0.4f; // 1 = bright
    const float rate = in.hasSignal ? clampf (in.onsetsPerSec, 0.5f, 12.0f) : 3.0f;

    ParamValues v;
    auto set = [&] (const std::string& id, float x) { v.emplace_back (id, x); };

    // PUNCH: thin or squashed material gets more attack
    set ("punch_on", 1);
    set ("punch_mode", (float) pick (4));
    set ("punch_weight", around (40 * (1 - lows) + 10, 25, -60, 90));
    set ("punch_bite", around (45 * (1 - spiky) + 10, 25, -50, 90));
    set ("punch_bloom", around (lows > 0.7f ? -20 : 10, 25, -70, 60));
    set ("punch_ring", around (-10, 25, -70, 50));
    set ("punch_in", around (0, 3, -6, 6));
    set ("punch_mix", around (90, 10, 60, 100));

    // COMP: peaky material gets more squeeze
    set ("comp_on", 1);
    set ("comp_mode", (float) pick (4));
    set ("comp_squeeze", around (25 + 35 * spiky, 15, 5, 85));
    set ("comp_speed", around (45, 30, 0, 100));
    set ("comp_breathe", around (rate > 5 ? 25 : 45, 25, 0, 100));
    set ("comp_tilt", around ((lows - 0.5f) * 80, 30, -100, 100));
    set ("comp_in", around (0, 3, -6, 6));
    set ("comp_mix", around (75, 20, 40, 100));

    // SATURATE: bass-heavy material keeps its lows clean
    set ("sat_on", 1);
    set ("sat_mode", (float) pick (5));
    set ("sat_edge", around (30, 25, 0, 90));
    set ("sat_warmth", around (45, 30, 0, 100));
    set ("sat_guard", around (30 + 55 * lows, 15, 0, 100));
    set ("sat_age", chance (0.35f) ? uni (5, 40) : 0.0f);
    set ("sat_flutter", chance (0.25f) ? uni (5, 35) : 0.0f);
    set ("sat_in", around (3, 5, -6, 12));
    set ("sat_mix", around (70, 25, 30, 100));

    // SUB: switch on when the low end is light
    const bool wantSub = lows < 0.45f ? chance (0.85f) : chance (0.2f);
    set ("sub_on", wantSub ? 1.0f : 0.0f);
    set ("sub_mode", (float) pick (3));
    set ("sub_tune", around (50, 12, 35, 80));
    set ("sub_decay", clampf (uni (0.6f, 1.2f) * 1000.0f / rate, 80, 1400));
    set ("sub_color", around (20, 20, 0, 70));
    set ("sub_lowcut", around (28, 6, 20, 45));
    set ("sub_duck", around (60, 25, 10, 100));
    set ("sub_level", around (-8, 4, -20, 0));
    set ("sub_sens", around (50, 20, 15, 90));

    // AIR: dull material gets more lift, bright material more smoothing
    set ("air_on", highs > 0.9f ? (chance (0.4f) ? 1.0f : 0.0f) : 1.0f);
    set ("air_mode", (float) pick (5));
    set ("air_amount", around (45 * (1 - highs) + 10, 15, 0, 80));
    set ("air_focus", around (8000, 3500, 3000, 14000));
    set ("air_smooth", around (20 + 50 * highs, 15, 0, 100));
    set ("air_width", around (25, 20, 0, 70));
    set ("air_in", 0);
    set ("air_mix", around (90, 10, 60, 100));

    // CLIP: always last line of defence
    set ("clip_on", 1);
    set ("clip_mode", (float) pick (5));
    set ("clip_ceiling", around (-0.6f, 0.4f, -1.5f, -0.1f));
    set ("clip_soft", around (40, 30, 0, 100));
    set ("clip_grit", chance (0.3f) ? uni (5, 40) : 0.0f);
    set ("clip_sheen", around (0, 40, -80, 80));
    set ("clip_in", around (2 + 3 * spiky, 2, 0, 8));
    set ("clip_mix", 100);

    // BITE: now and then a little crack on the snares
    const bool wantBite = chance (highs < 0.3f ? 0.35f : 0.15f);
    set ("bite_on", wantBite ? 1.0f : 0.0f);
    set ("bite_mode", (float) (chance (0.5f) ? pick (2) : pick (7)));
    set ("bite_amount", around (20, 12, 5, 50));
    set ("bite_length", around (60, 30, 20, 150));
    set ("bite_tone", around (0, 30, -60, 60));
    set ("bite_trigger", around (-24, 6, -40, -12));
    set ("bite_width", around (100, 30, 40, 150));

    // VERB: sometimes a short room behind the drums, ducked so the hits stay upfront
    set ("verb_on", chance (0.3f) ? 1.0f : 0.0f);
    set ("verb_mode", (float) pick (3));
    set ("verb_mix", around (18, 8, 6, 35));
    set ("verb_size", around (45, 20, 10, 80));
    set ("verb_decay", around (900, 400, 300, 1800));
    set ("verb_duck", around (50, 20, 20, 90));

    // Routing: keep the user's order most of the time, sometimes try a classic alternative
    auto order = in.currentOrder;
    if (chance (0.3f))
    {
        auto posOf = [&] (int m) { for (int i = 0; i < kNumModules; ++i) if (order[(size_t) i] == m) return i; return 0; };
        std::swap (order[(size_t) posOf (kSat)], order[(size_t) posOf (kComp)]);
    }
    // CLIP and VERB stay at the end when MAGIC moves things
    {
        std::array<int, kNumModules> o2 {}; int j = 0;
        for (int m : order) if (m != kClip && m != kVerb) o2[(size_t) j++] = m;
        o2[kNumModules - 2] = kClip; o2[kNumModules - 1] = kVerb; order = o2;
    }
    set ("order", (float) indexFromOrder (order));
    return v;
}
} // namespace hitt
