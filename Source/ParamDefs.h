#pragma once
// HITT - every parameter, its range, default and the plain-language tooltip
// shown when you hover it. One table drives the plugin, the UI and MAGIC.
#include <vector>
#include <string>
#include "dsp/EngineParams.h"

namespace hitt
{
struct ParamDef
{
    enum Kind { Float, Bool, Choice, Int };
    std::string id;
    std::string name;
    Kind kind = Float;
    float min = 0, max = 1, def = 0, centre = 0; // centre != 0 gives a skewed knob
    std::string unit;
    int module = -1;                            // -1 = global
    std::vector<std::string> choices;
    std::string tip;
};

inline const char* moduleKey (int m)
{
    static const char* k[kNumModules] = { "punch", "comp", "sat", "sub", "air", "clip" };
    return k[m];
}
inline const char* moduleTitle (int m)
{
    static const char* k[kNumModules] = { "PUNCH", "COMP", "SATURATE", "SUB", "AIR", "CLIP" };
    return k[m];
}
inline const char* moduleBlurb (int m)
{
    static const char* k[kNumModules] = {
        "Transient shaper. Adds snap or rounds off hits, separately for the low end and the top end.",
        "Three-band compressor with level matching, so it thickens without jumping in volume.",
        "Harmonic saturation for warmth and grit. Loudness is matched automatically.",
        "Hears your kick and layers a tuned sub tone under each hit, no synth or sample needed.",
        "Adds sheen, clarity and width to the top end, while taming harsh spikes.",
        "Peak clipper for the end of the chain. Shaves peaks so the whole beat can sit louder." };
    return k[m];
}

inline std::string pid (int m, const char* suffix) { return std::string (moduleKey (m)) + "_" + suffix; }

inline const std::vector<std::string>& modeNames (int m)
{
    static const std::vector<std::string> modes[kNumModules] = {
        { "Natural", "Smooth", "Sharp", "Heavy" },
        { "Clean", "Opto", "FET", "Glue" },
        { "Clean", "Tube", "Hot Tube", "Tape", "Transistor" },
        { "Sine", "Warm", "Drop" },
        { "Silk", "Crisp", "Glass", "Vintage", "Wide" },
        { "Hard", "Soft", "Analog", "Warm", "Crisp" } };
    return modes[m];
}

inline const char* modeTip (int m, int mode)
{
    static const std::vector<std::vector<const char*>> tips = {
        { "Natural: balanced, even response to every hit.",
          "Smooth: slower and gentler, for rounding off harsh hits.",
          "Sharp: very fast, for tight, clicky attacks.",
          "Heavy: strongest effect with extra low-end weight." },
        { "Clean: fast, transparent compression that keeps the tone.",
          "Opto: smooth and musical, releases slower after big hits.",
          "FET: fast and aggressive with a touch of grit.",
          "Glue: gentle, wide-knee compression that pulls a loop together." },
        { "Clean: subtle, soft saturation that adds density.",
          "Tube: warm and round with rich even harmonics.",
          "Hot Tube: an overdriven tube, gritty and broken-up.",
          "Tape: soft, compressed saturation with tape-style top end.",
          "Transistor: harder, brighter, more aggressive edge." },
        { "Sine: a pure, deep sub tone.",
          "Warm: sub tone with added upper harmonics for small speakers.",
          "Drop: starts high and falls to pitch, like an 808." },
        { "Silk: smooth, broad high shelf.",
          "Crisp: focused presence lift around the Focus frequency.",
          "Glass: bright, high air with a little sparkle.",
          "Vintage: harmonic exciter for a classic, saturated top end.",
          "Wide: gentle lift with extra stereo width." },
        { "Hard: tight, transparent clipping, the loudest option.",
          "Soft: rounded clipping, smoother on loud peaks.",
          "Analog: slightly uneven clipping with warm harmonics.",
          "Warm: soft clipping with a darker top end.",
          "Crisp: bright, edgy clipping with extra bite." } };
    return tips[(size_t) m][(size_t) mode];
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        auto add = [&d] (ParamDef p) { d.push_back (std::move (p)); };
        auto knob = [&] (int m, const char* sfx, const char* name, float mn, float mx, float df, const char* unit,
                         const char* tip, float centre = 0)
        {
            ParamDef p; p.id = pid (m, sfx); p.name = std::string (moduleTitle (m)) + " " + name;
            p.min = mn; p.max = mx; p.def = df; p.centre = centre; p.unit = unit; p.module = m; p.tip = tip;
            add (p);
        };

        // ---- global
        { ParamDef p; p.id = "in_gain"; p.name = "Input"; p.min = -24; p.max = 24; p.def = 0; p.unit = "dB";
          p.tip = "Overall level going into HITT. Auto Cal sets this for you so the modules hit their sweet spot."; add (p); }
        { ParamDef p; p.id = "out_gain"; p.name = "Output"; p.min = -24; p.max = 24; p.def = 0; p.unit = "dB";
          p.tip = "Overall level coming out of HITT. Use it to match the bypassed level for a fair comparison."; add (p); }
        { ParamDef p; p.id = "quality"; p.name = "Phase Mode"; p.kind = ParamDef::Choice; p.choices = { "Zero Latency", "Linear Phase" };
          p.tip = "Zero Latency: no delay, best for recording and beatmaking. Linear Phase: cleaner band splits and filtering for mixing, adds a little delay that Live compensates."; add (p); }
        { ParamDef p; p.id = "order"; p.name = "Module Order"; p.kind = ParamDef::Int; p.min = 0; p.max = 719; p.def = 0;
          p.tip = "The order the six modules run in. Drag the module tiles to change it."; add (p); }

        // ---- per-module common controls
        for (int m = 0; m < kNumModules; ++m)
        {
            { ParamDef p; p.id = pid (m, "on"); p.name = std::string (moduleTitle (m)) + " On"; p.kind = ParamDef::Bool;
              p.def = m == kSub ? 0.0f : 1.0f; p.module = m;
              p.tip = std::string ("Turns ") + moduleTitle (m) + " on or off. When off, the sound passes straight through."; add (p); }
            { ParamDef p; p.id = pid (m, "in"); p.name = std::string (moduleTitle (m)) + " Input"; p.min = -12; p.max = 18; p.def = 0;
              p.unit = "dB"; p.module = m;
              p.tip = m == kClip ? "How hard you push into the clipper. More input means more clipping and a louder result."
                    : m == kSub ? "How loudly the kick detector hears your track. Raise it if quiet kicks are missed."
                    : "How hard this module is driven. The output level is compensated, so this changes the character, not the volume.";
              add (p); }
            { ParamDef p; p.id = pid (m, "mix"); p.name = std::string (moduleTitle (m)) + " Mix"; p.min = 0; p.max = 100; p.def = 100;
              p.unit = "%"; p.module = m;
              p.tip = "Blend between the untouched sound (0%) and the processed sound (100%). Below 100% is parallel processing."; add (p); }
            { ParamDef p; p.id = pid (m, "mode"); p.name = std::string (moduleTitle (m)) + " Mode"; p.kind = ParamDef::Choice;
              p.choices = modeNames (m); p.module = m; p.tip = "Character of this module. Each mode changes how it reacts."; add (p); }
        }

        // ---- PUNCH
        knob (kPunch, "weight", "Weight", -100, 100, 0, "%", "Attack of the low end. Turn up for a harder kick and 808 hit, down to soften it.");
        knob (kPunch, "bite", "Bite", -100, 100, 0, "%", "Attack of the snare, claps and hats. Turn up for more crack and snap, down to round sharp hits.");
        knob (kPunch, "bloom", "Bloom", -100, 100, 0, "%", "Sustain of the low end. Turn up for longer boom after each hit, down for a tighter, shorter low end.");
        knob (kPunch, "ring", "Ring", -100, 100, 0, "%", "Sustain of the upper drums. Turn up to bring out room and tails, down to dry them up.");
        // ---- COMP
        knob (kComp, "squeeze", "Squeeze", 0, 100, 30, "%", "How much compression. More squeeze makes the drums denser and more even.");
        knob (kComp, "speed", "Speed", 0, 100, 50, "%", "How fast it grabs each hit. Slow lets the front of the hit through for punch, fast flattens it.");
        knob (kComp, "breathe", "Breathe", 0, 100, 40, "%", "How slowly it lets go. Higher values give an audible pumping groove.");
        knob (kComp, "tilt", "Tilt", -100, 100, 0, "%", "Where the compression focuses. Left squeezes the low end more, right squeezes the top more.");
        // ---- SATURATE
        knob (kSat, "edge", "Edge", 0, 100, 20, "%", "Hardness of the distortion. Higher is grittier and more aggressive.");
        knob (kSat, "warmth", "Warmth", 0, 100, 40, "%", "Adds thick, musical even harmonics for a fuller, rounder tone.");
        knob (kSat, "guard", "Low Guard", 0, 100, 50, "%", "Keeps the deep low end clean so your kick and 808 keep their weight while the rest gets saturated.");
        knob (kSat, "age", "Age", 0, 100, 0, "%", "Rolls off the top like worn gear for a darker, older sound.");
        knob (kSat, "flutter", "Flutter", 0, 100, 0, "%", "Adds a subtle, wobbling movement to the distortion for a living, vintage texture.");
        // ---- SUB
        knob (kSub, "tune", "Tune", 30, 120, 50, "Hz", "Pitch of the added sub. Match it to your track's key or your kick's fundamental.");
        knob (kSub, "decay", "Length", 40, 2000, 400, "ms", "How long the sub rings after each kick. Short for fast patterns, long for 808 style tails.", 400);
        knob (kSub, "color", "Color", 0, 100, 10, "%", "Adds harmonics to the sub so it can be heard on phones and small speakers.");
        knob (kSub, "lowcut", "Lo Cut", 20, 80, 28, "Hz", "Removes the very lowest rumble from the sub to keep the low end clean.");
        knob (kSub, "duck", "Duck", 0, 100, 60, "%", "Lowers the sub for a moment while the kick hits so the two do not fight.");
        knob (kSub, "level", "Level", -30, 6, -6, "dB", "Volume of the added sub tone.");
        knob (kSub, "sens", "Sensitivity", 0, 100, 50, "%", "How easily a kick triggers the sub. Raise it if hits are missed, lower it if other sounds trigger it.");
        // ---- AIR
        knob (kAir, "amount", "Amount", 0, 100, 25, "%", "How much high-end lift and sheen to add.");
        knob (kAir, "focus", "Focus", 2000, 16000, 8000, "Hz", "Which part of the top end gets the lift. Lower for presence, higher for air.", 6000);
        knob (kAir, "smooth", "Smooth", 0, 100, 30, "%", "Tames harsh, spiky highs as they happen while keeping the shine.");
        knob (kAir, "width", "Width", 0, 100, 20, "%", "Widens the top end in stereo. The low end stays centred and mono-safe.");
        // ---- CLIP
        knob (kClip, "ceiling", "Ceiling", -12, 0, -0.3f, "dB", "The highest level peaks can reach. Set just below 0 dB at the end of a chain.");
        knob (kClip, "soft", "Softness", 0, 100, 40, "%", "How gently the peaks are rounded. Low is tight and punchy, high is smooth.");
        knob (kClip, "grit", "Grit", 0, 100, 0, "%", "Adds crunchy, edgy distortion to the clipped peaks.");
        knob (kClip, "sheen", "Sheen", -100, 100, 0, "%", "Shapes the tone of the clipping. Left keeps it dark and smooth, right makes it bright and crisp.");
        return d;
    }();
    return defs;
}
} // namespace hitt
