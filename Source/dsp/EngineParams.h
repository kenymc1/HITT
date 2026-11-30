#pragma once
// HITT - plain parameter snapshot handed to the DSP engine every block.
#include <array>

namespace hitt
{
enum ModuleIndex { kPunch = 0, kComp, kSat, kSub, kAir, kClip, kNumModules };

struct SlotParams   { bool on = true; float inputDb = 0.0f; float mix = 1.0f; int mode = 0; };
struct PunchParams  { float weight = 0, bite = 0, bloom = 0, ring = 0; };          // -1..1
struct CompParams   { float squeeze = 0.3f, speed = 0.5f, breathe = 0.4f, tilt = 0; }; // 0..1, tilt -1..1
struct SatParams    { float edge = 0.2f, warmth = 0.4f, guard = 0.5f, age = 0, flutter = 0; }; // 0..1
struct SubParams    { float tuneHz = 50, decayMs = 400, color = 0.1f, lowCutHz = 28, duck = 0.6f, levelDb = -6, sens = 0.5f; };
struct AirParams    { float amount = 0.25f, focusHz = 8000, smooth = 0.3f, width = 0.2f; }; // 0..1
struct ClipParams   { float ceilingDb = -0.3f, soft = 0.4f, grit = 0, sheen = 0; };    // sheen -1..1

struct EngineParams
{
    std::array<SlotParams, kNumModules> slot;
    PunchParams punch;
    CompParams  comp;
    SatParams   sat;
    SubParams   sub;
    AirParams   air;
    ClipParams  clip;
    float inputDb = 0.0f, outputDb = 0.0f;
    bool linearPhase = false;
    std::array<int, kNumModules> order { 0, 1, 2, 3, 4, 5 };

    EngineParams() { slot[kSub].on = false; }
};

/** Module order is stored as one integer (0..719): the permutation's index. */
inline std::array<int, kNumModules> orderFromIndex (int index) noexcept
{
    std::array<int, kNumModules> pool { 0, 1, 2, 3, 4, 5 }, out {};
    int fact[kNumModules] = { 120, 24, 6, 2, 1, 1 };
    index = index < 0 ? 0 : (index > 719 ? 719 : index);
    int n = kNumModules;
    for (int i = 0; i < kNumModules; ++i)
    {
        const int f = fact[i];
        const int sel = index / f;
        index %= f;
        out[(size_t) i] = pool[(size_t) sel];
        for (int j = sel; j < n - 1; ++j) pool[(size_t) j] = pool[(size_t) j + 1];
        --n;
    }
    return out;
}

inline int indexFromOrder (const std::array<int, kNumModules>& order) noexcept
{
    std::array<int, kNumModules> pool { 0, 1, 2, 3, 4, 5 };
    int fact[kNumModules] = { 120, 24, 6, 2, 1, 1 };
    int n = kNumModules, index = 0;
    for (int i = 0; i < kNumModules; ++i)
    {
        int sel = 0;
        while (sel < n && pool[(size_t) sel] != order[(size_t) i]) ++sel;
        if (sel >= n) return 0; // not a valid permutation
        index += sel * fact[i];
        for (int j = sel; j < n - 1; ++j) pool[(size_t) j] = pool[(size_t) j + 1];
        --n;
    }
    return index;
}
} // namespace hitt
