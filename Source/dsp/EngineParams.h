#pragma once
// HITT - plain parameter snapshot handed to the DSP engine every block.
#include <array>
#include <algorithm>
#include <cmath>

namespace hitt
{
// Indices are stable (they name the parameters and the lock bits). BITE and VERB were added in 0.3, PITCH in 0.4.
enum ModuleIndex { kPunch = 0, kComp, kSat, kSub, kAir, kClip, kBite, kVerb, kPitch, kNumModules };

/** focus: -1 works only on the hits, 0 on everything, +1 only on the tails between hits. */
struct SlotParams   { bool on = true; float inputDb = 0.0f; float mix = 1.0f; int mode = 0; float focus = 0.0f; };
struct PunchParams  { float weight = 0, bite = 0, bloom = 0, ring = 0; };          // -1..1
struct CompParams   { float squeeze = 0.3f, speed = 0.5f, breathe = 0.4f, tilt = 0, lift = 0.5f; }; // 0..1, tilt -1..1
struct SatParams    { float edge = 0.2f, warmth = 0.4f, guard = 0.5f, age = 0, flutter = 0; }; // 0..1
struct SubParams    { float tuneHz = 50, decayMs = 400, color = 0.1f, lowCutHz = 28, duck = 0.6f, levelDb = -6, sens = 0.5f; };
struct AirParams    { float amount = 0.25f, focusHz = 8000, smooth = 0.3f, width = 0.2f; }; // 0..1
struct ClipParams   { float ceilingDb = -0.3f, soft = 0.4f, grit = 0, sheen = 0; };    // sheen -1..1
struct BiteParams   { float amount = 0.3f, lengthMs = 60, tone = 0, triggerDb = -24, width = 1.0f; }; // tone -1..1, width 0..1.5
struct VerbParams   { float size = 0.5f, decaySec = 1.2f, preDelayMs = 10, tone = 0, duck = 0.3f, width = 1.0f; }; // tone -1..1
struct PitchParams  { float semis = 0, cents = 0, body = 0, drift = 0, glideMs = 80; };  // body -1..1, drift 0..1

/** Runs after the chain: tone, density and the whole-plugin dry/wet. */
struct MasterParams
{
    float mix = 1.0f;          // 0..1, whole plugin
    float density = 0.0f;      // 0..1
    float loCutHz = 20.0f;     // 20 = off
    float lowDb = 0.0f, highDb = 0.0f;
    float hiCutHz = 20000.0f;  // 20000 = off
    int stack = 1;             // DENSITY stages: 1, 2 or 4
};

struct EngineParams
{
    std::array<SlotParams, kNumModules> slot;
    PunchParams punch;
    CompParams  comp;
    SatParams   sat;
    SubParams   sub;
    AirParams   air;
    ClipParams  clip;
    BiteParams  bite;
    VerbParams  verb;
    PitchParams pitch;
    MasterParams master;
    float inputDb = 0.0f, outputDb = 0.0f;
    bool linearPhase = false;
    std::array<int, kNumModules> order { kPitch, kPunch, kComp, kSat, kSub, kBite, kAir, kClip, kVerb };

    EngineParams()
    {
        slot[kSub].on = false; slot[kBite].on = false; slot[kVerb].on = false; slot[kVerb].mix = 0.3f;
        slot[kPitch].on = false;
    }
};

/** INTENSITY: one knob that scales how hard every module works. 1 = as set, 0 = barely, 2 = twice as hard. */
inline void applyIntensity (EngineParams& p, float k) noexcept
{
    if (k > 0.999f && k < 1.001f) return;
    k = std::clamp (k, 0.0f, 2.0f);
    auto c1 = [] (float v) { return std::clamp (v, -1.0f, 1.0f); };
    auto c01 = [] (float v) { return std::clamp (v, 0.0f, 1.0f); };
    p.punch.weight = c1 (p.punch.weight * k); p.punch.bite = c1 (p.punch.bite * k);
    p.punch.bloom = c1 (p.punch.bloom * k);   p.punch.ring = c1 (p.punch.ring * k);
    p.comp.squeeze = c01 (p.comp.squeeze * k);
    p.sat.edge = c01 (p.sat.edge * k); p.sat.warmth = c01 (p.sat.warmth * k);
    p.sat.age = c01 (p.sat.age * k);   p.sat.flutter = c01 (p.sat.flutter * k);
    p.slot[kSat].inputDb = std::clamp (p.slot[kSat].inputDb * k, -12.0f, 18.0f);
    p.slot[kClip].inputDb = std::clamp (p.slot[kClip].inputDb * k, -12.0f, 18.0f);
    p.sub.levelDb = std::clamp (p.sub.levelDb + 20.0f * std::log10 (std::max (k, 0.05f)), -40.0f, 6.0f);
    p.air.amount = c01 (p.air.amount * k);
    p.bite.amount = c01 (p.bite.amount * k);
    p.slot[kVerb].mix = c01 (p.slot[kVerb].mix * k);
    p.comp.lift = c01 (p.comp.lift * k);
    p.pitch.drift = c01 (p.pitch.drift * k);
    p.master.density = c01 (p.master.density * k);
}

/** SIMPLE mode: five big knobs, 0..1 each. 0 leaves the sound exactly as set, so old sessions are unchanged.
    Each one pushes several modules at once and switches on a module it needs, fading it in from silent. */
struct Macros { float punch = 0, body = 0, crunch = 0, shine = 0, space = 0; };

namespace macro
{
    /** A module that is off joins in at no level, so the knob fades it in without a jump. */
    inline void engage (SlotParams& s, float amount) noexcept
    {
        if (amount <= 0.0f || s.on) return;
        s.on = true;
        s.mix = std::clamp (s.mix * std::min (1.0f, amount * 2.5f), 0.0f, 1.0f);
    }
    inline float c1 (float v) noexcept  { return std::clamp (v, -1.0f, 1.0f); }
    inline float c01 (float v) noexcept { return std::clamp (v, 0.0f, 1.0f); }
}

inline void applyMacros (EngineParams& p, const Macros& k) noexcept
{
    using namespace macro;
    if (const float m = std::clamp (k.punch, 0.0f, 1.0f); m > 0.0f)      // PUNCH: snap and attack
    {
        engage (p.slot[kPunch], m); engage (p.slot[kComp], m); engage (p.slot[kClip], m);
        p.punch.bite = c1 (p.punch.bite + 0.7f * m);
        p.punch.weight = c1 (p.punch.weight + 0.35f * m);
        p.comp.squeeze = c01 (p.comp.squeeze + 0.3f * m);
        p.comp.speed = c01 (p.comp.speed - 0.3f * m);                     // slower grab lets the front of the hit through
        p.slot[kClip].inputDb = std::clamp (p.slot[kClip].inputDb + 3.0f * m, -12.0f, 18.0f);
    }
    if (const float m = std::clamp (k.body, 0.0f, 1.0f); m > 0.0f)       // BODY: weight and low end
    {
        engage (p.slot[kSub], m); engage (p.slot[kSat], m); engage (p.slot[kPunch], m);
        p.sub.levelDb = std::clamp (p.sub.levelDb + 6.0f * m, -40.0f, 6.0f);
        p.sat.warmth = c01 (p.sat.warmth + 0.4f * m);
        p.punch.weight = c1 (p.punch.weight + 0.4f * m);
        p.punch.bloom = c1 (p.punch.bloom + 0.25f * m);
        p.master.lowDb = std::clamp (p.master.lowDb + 4.0f * m, -12.0f, 12.0f);
    }
    if (const float m = std::clamp (k.crunch, 0.0f, 1.0f); m > 0.0f)     // CRUNCH: grit and drive
    {
        engage (p.slot[kSat], m); engage (p.slot[kClip], m); engage (p.slot[kBite], m);
        p.sat.edge = c01 (p.sat.edge + 0.6f * m);
        p.slot[kSat].inputDb = std::clamp (p.slot[kSat].inputDb + 9.0f * m, -12.0f, 18.0f);
        p.clip.grit = c01 (p.clip.grit + 0.5f * m);
        p.bite.amount = c01 (p.bite.amount + 0.3f * m);
        p.master.density = c01 (p.master.density + 0.5f * m);
    }
    if (const float m = std::clamp (k.shine, 0.0f, 1.0f); m > 0.0f)      // SHINE: top end and sparkle
    {
        engage (p.slot[kAir], m);
        p.air.amount = c01 (p.air.amount + 0.55f * m);
        p.air.width = c01 (p.air.width + 0.3f * m);
        p.bite.tone = c1 (p.bite.tone + 0.5f * m);
        p.master.highDb = std::clamp (p.master.highDb + 4.0f * m, -12.0f, 12.0f);
    }
    if (const float m = std::clamp (k.space, 0.0f, 1.0f); m > 0.0f)      // SPACE: room and tails
    {
        engage (p.slot[kVerb], m);
        p.slot[kVerb].mix = c01 (p.slot[kVerb].mix + 0.35f * m);
        p.verb.size = c01 (p.verb.size + 0.35f * m);
        p.verb.decaySec = std::clamp (p.verb.decaySec * (1.0f + 1.2f * m), 0.2f, 8.0f);
        p.comp.breathe = c01 (p.comp.breathe + 0.35f * m);
        p.slot[kVerb].focus = c1 (p.slot[kVerb].focus + 0.5f * m);      // the room blooms between the hits
    }
}

/** MORPH: blends two complete settings. t = 0 is a, 1 is b. Levels and amounts glide, frequencies glide
    evenly in pitch, characters and the module order change halfway. A module on in only one of them fades. */
inline EngineParams morphParams (const EngineParams& a, const EngineParams& b, float t) noexcept
{
    t = std::clamp (t, 0.0f, 1.0f);
    if (t <= 0.0f) return a;
    if (t >= 1.0f) { auto r = b; r.linearPhase = a.linearPhase; return r; }
    auto L = [t] (float x, float y) { return x + (y - x) * t; };
    auto G = [t] (float x, float y) { return std::exp (std::log (std::max (x, 1.0e-3f)) * (1.0f - t) + std::log (std::max (y, 1.0e-3f)) * t); };
    const bool late = t >= 0.5f;
    EngineParams r = late ? b : a;
    for (int m = 0; m < kNumModules; ++m)
    {
        const auto& x = a.slot[(size_t) m]; const auto& y = b.slot[(size_t) m];
        auto& s = r.slot[(size_t) m];
        s.on = x.on || y.on;
        s.mix = L (x.on ? x.mix : 0.0f, y.on ? y.mix : 0.0f);
        s.inputDb = L (x.inputDb, y.inputDb);
        s.focus = L (x.focus, y.focus);
        s.mode = late ? y.mode : x.mode;
    }
    r.punch = { L (a.punch.weight, b.punch.weight), L (a.punch.bite, b.punch.bite), L (a.punch.bloom, b.punch.bloom), L (a.punch.ring, b.punch.ring) };
    r.comp = { L (a.comp.squeeze, b.comp.squeeze), L (a.comp.speed, b.comp.speed), L (a.comp.breathe, b.comp.breathe),
               L (a.comp.tilt, b.comp.tilt), L (a.comp.lift, b.comp.lift) };
    r.sat = { L (a.sat.edge, b.sat.edge), L (a.sat.warmth, b.sat.warmth), L (a.sat.guard, b.sat.guard), L (a.sat.age, b.sat.age),
              L (a.sat.flutter, b.sat.flutter) };
    r.sub = { G (a.sub.tuneHz, b.sub.tuneHz), G (a.sub.decayMs, b.sub.decayMs), L (a.sub.color, b.sub.color), G (a.sub.lowCutHz, b.sub.lowCutHz),
              L (a.sub.duck, b.sub.duck), L (a.sub.levelDb, b.sub.levelDb), L (a.sub.sens, b.sub.sens) };
    r.air = { L (a.air.amount, b.air.amount), G (a.air.focusHz, b.air.focusHz), L (a.air.smooth, b.air.smooth), L (a.air.width, b.air.width) };
    r.clip = { L (a.clip.ceilingDb, b.clip.ceilingDb), L (a.clip.soft, b.clip.soft), L (a.clip.grit, b.clip.grit), L (a.clip.sheen, b.clip.sheen) };
    r.bite = { L (a.bite.amount, b.bite.amount), G (a.bite.lengthMs, b.bite.lengthMs), L (a.bite.tone, b.bite.tone),
               L (a.bite.triggerDb, b.bite.triggerDb), L (a.bite.width, b.bite.width) };
    r.verb = { L (a.verb.size, b.verb.size), G (a.verb.decaySec, b.verb.decaySec), L (a.verb.preDelayMs, b.verb.preDelayMs),
               L (a.verb.tone, b.verb.tone), L (a.verb.duck, b.verb.duck), L (a.verb.width, b.verb.width) };
    r.pitch = { L (a.pitch.semis, b.pitch.semis), L (a.pitch.cents, b.pitch.cents), L (a.pitch.body, b.pitch.body),
                L (a.pitch.drift, b.pitch.drift), G (a.pitch.glideMs, b.pitch.glideMs) };
    r.master.mix = L (a.master.mix, b.master.mix);
    r.master.density = L (a.master.density, b.master.density);
    r.master.loCutHz = G (a.master.loCutHz, b.master.loCutHz);
    r.master.lowDb = L (a.master.lowDb, b.master.lowDb);
    r.master.highDb = L (a.master.highDb, b.master.highDb);
    r.master.hiCutHz = G (a.master.hiCutHz, b.master.hiCutHz);
    r.inputDb = L (a.inputDb, b.inputDb);
    r.outputDb = L (a.outputDb, b.outputDb);
    r.linearPhase = a.linearPhase;   // the phase mode never morphs: it would change the latency mid-song
    return r;
}

//==============================================================================
/** Module order is stored as one integer: the permutation's index (0 .. N! - 1). */
template <int N>
struct PermutationCode
{
    static constexpr int factorial (int n) { return n <= 1 ? 1 : n * factorial (n - 1); }
    static constexpr int count = factorial (N);

    static std::array<int, N> decode (int index) noexcept
    {
        std::array<int, N> pool {}, out {};
        for (int i = 0; i < N; ++i) pool[(size_t) i] = i;
        index = std::clamp (index, 0, count - 1);
        int n = N;
        for (int i = 0; i < N; ++i)
        {
            const int f = factorial (N - 1 - i);
            const int sel = index / f;
            index %= f;
            out[(size_t) i] = pool[(size_t) sel];
            for (int j = sel; j < n - 1; ++j) pool[(size_t) j] = pool[(size_t) j + 1];
            --n;
        }
        return out;
    }

    static int encode (const std::array<int, N>& order) noexcept
    {
        std::array<int, N> pool {};
        for (int i = 0; i < N; ++i) pool[(size_t) i] = i;
        int n = N, index = 0;
        for (int i = 0; i < N; ++i)
        {
            int sel = 0;
            while (sel < n && pool[(size_t) sel] != order[(size_t) i]) ++sel;
            if (sel >= n) return -1; // not a valid permutation
            index += sel * factorial (N - 1 - i);
            for (int j = sel; j < n - 1; ++j) pool[(size_t) j] = pool[(size_t) j + 1];
            --n;
        }
        return index;
    }
};

constexpr int kNumOrders = PermutationCode<kNumModules>::count;

inline std::array<int, kNumModules> orderFromIndex (int index) noexcept { return PermutationCode<kNumModules>::decode (index); }

inline int defaultOrderIndex() noexcept { return PermutationCode<kNumModules>::encode (EngineParams().order); }

inline int indexFromOrder (const std::array<int, kNumModules>& order) noexcept
{
    const int i = PermutationCode<kNumModules>::encode (order);
    return i < 0 ? defaultOrderIndex() : i;
}

/** HITT 0.3 had eight modules (order 0..40319). Their order is kept, with PITCH placed first. */
inline int migrateOrderFrom8 (int oldIndex) noexcept
{
    const auto o8 = PermutationCode<8>::decode (oldIndex);
    std::array<int, kNumModules> o {};
    o[0] = kPitch;
    for (int i = 0; i < 8; ++i) o[(size_t) i + 1] = o8[(size_t) i];
    return indexFromOrder (o);
}

/** HITT 0.1 and 0.2 had six modules (order 0..719). Their order is kept, with PITCH first, BITE before AIR and VERB at the end. */
inline int migrateOrderFrom6 (int oldIndex) noexcept
{
    const auto o6 = PermutationCode<6>::decode (oldIndex);
    std::array<int, kNumModules> o {};
    int j = 0;
    o[(size_t) j++] = kPitch;
    for (int m : o6)
    {
        if (m == kAir) o[(size_t) j++] = kBite;
        o[(size_t) j++] = m;
    }
    o[(size_t) j] = kVerb;
    return indexFromOrder (o);
}
} // namespace hitt
