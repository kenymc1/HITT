#pragma once
// HITT - every parameter, its range, default and the plain-language tooltip
// shown when you hover it. One table drives the plugin, the UI and MAGIC.
#include <vector>
#include <algorithm>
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
    float step = 0;                             // step != 0 snaps the knob (PITCH moves in semitones)
    std::string unit;
    int module = -1;                            // -1 = global
    std::vector<std::string> choices;
    std::string tip;
};

inline const char* moduleKey (int m)
{
    static const char* k[kNumModules] = { "punch", "comp", "sat", "sub", "air", "clip", "bite", "verb", "pitch" };
    return k[m];
}
inline const char* moduleTitle (int m)
{
    static const char* k[kNumModules] = { "PUNCH", "COMP", "SATURATE", "SUB", "AIR", "CLIP", "BITE", "VERB", "PITCH" };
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
        "Peak clipper for the end of the chain. Shaves peaks so the whole beat can sit louder.",
        "Layers a short burst of noise or a sample on every snare and hat, for crack, grit or lo-fi hiss.",
        "Room and reverb for drums, from a tight booth to a big hall. Ducks under the hits and keeps the lows clean.",
        "Tunes your drums up or down. Each hit keeps its attack, while the body of the hit moves to the new pitch." };
    return k[m];
}

inline std::string pid (int m, const char* suffix) { return std::string (moduleKey (m)) + "_" + suffix; }

inline const std::vector<std::string>& modeNames (int m)
{
    static const std::vector<std::string> modes[kNumModules] = {
        { "Natural", "Smooth", "Sharp", "Heavy" },
        { "Clean", "Opto", "FET", "Glue", "Upward", "Up + Down" },
        { "Clean", "Tube", "Hot Tube", "Tape", "Transistor" },
        { "Sine", "Warm", "Drop", "Growl" },
        { "Silk", "Crisp", "Glass", "Vintage", "Wide" },
        { "Hard", "Soft", "Analog", "Warm", "Crisp" },
        { "White", "Pink", "Tape Hiss", "Vinyl", "Clap", "Shaker", "Crunch", "Your Sample" },
        { "Booth", "Studio", "Big Room", "Hall", "Plate", "Spring", "Gated", "Reverse" },
        { "Clean", "Tape", "Varispeed", "Octave Down", "Octave Up", "Glide" } };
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
          "Glue: gentle, wide-knee compression that pulls a loop together.",
          "Upward: leaves the hits alone and raises the quiet detail between them, like ghost notes and room. LIFT sets how much.",
          "Up + Down: squeezes the loud hits and lifts the quiet detail at the same time, for a dense, even beat." },
        { "Clean: subtle, soft saturation that adds density.",
          "Tube: warm and round with rich even harmonics.",
          "Hot Tube: an overdriven tube, gritty and broken-up.",
          "Tape: soft, compressed saturation with tape-style top end.",
          "Transistor: harder, brighter, more aggressive edge." },
        { "Sine: a pure, deep sub tone.",
          "Warm: sub tone with added upper harmonics for small speakers.",
          "Drop: starts high and falls to pitch, like an 808.",
          "Growl: a sub driven hard into saturation, like a distorted 808. Color sets how dirty it gets." },
        { "Silk: smooth, broad high shelf.",
          "Crisp: focused presence lift around the Freq setting.",
          "Glass: bright, high air with a little sparkle.",
          "Vintage: harmonic exciter for a classic, saturated top end.",
          "Wide: gentle lift with extra stereo width." },
        { "Hard: tight, transparent clipping, the loudest option.",
          "Soft: rounded clipping, smoother on loud peaks.",
          "Analog: slightly uneven clipping with warm harmonics.",
          "Warm: soft clipping with a darker top end.",
          "Crisp: bright, edgy clipping with extra bite." },
        { "White: bright, even noise for extra crack.",
          "Pink: softer, fuller noise that sits lower.",
          "Tape Hiss: airy hiss on every hit, plus a quiet bed of hiss that rides with your drums.",
          "Vinyl: dusty crackle on the hits, and a little crackle in between.",
          "Clap: a short three-hit clap layered on the snare.",
          "Shaker: a soft, swishy shaker on every hit.",
          "Crunch: gritty, bit-crushed noise for a dirty sampler feel.",
          "Your Sample: load your own one-shot (a WAV or AIFF file) with the button below the sources." },
        { "Booth: a small, dry room. Adds space without sounding like reverb.",
          "Studio: a natural live room for drums.",
          "Big Room: a large, punchy room with lots of early bounce.",
          "Hall: long, smooth and wide.",
          "Plate: bright, dense and classic on snares.",
          "Spring: boingy, vintage spring tank.",
          "Gated: a big room that cuts off sharply after each hit, the 80s snare sound.",
          "Reverse: the tail swells up after each hit, then cuts off." },
        { "Clean: the most natural tuning, for kicks, snares and toms.",
          "Tape: tuning with a little tape wobble and warmth. DRIFT adds more wobble.",
          "Varispeed: like slowing a sampler down or speeding it up. Lower is longer and boomier, higher is shorter.",
          "Octave Down: a full octave lower, plus whatever PITCH adds. Big, heavy hits.",
          "Octave Up: a full octave higher, plus whatever PITCH adds. Small, snappy hits.",
          "Glide: each hit starts at its own pitch and slides to PITCH over the GLIDE time, like an 808 drop." } };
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
        { ParamDef p; p.id = "order"; p.name = "Module Order"; p.kind = ParamDef::Int; p.min = 0; p.max = (float) (kNumOrders - 1);
          p.def = (float) defaultOrderIndex();
          p.tip = "The order the modules run in. Drag the module tiles to change it."; add (p); }
        { ParamDef p; p.id = "intensity"; p.name = "Intensity"; p.min = 0; p.max = 200; p.def = 100; p.unit = "%";
          p.tip = "Turns every module up or down at once. 100% is the sound as set, lower is gentler, higher pushes everything harder."; add (p); }

        // ---- SIMPLE mode: five big knobs, each pushing several modules (0% leaves the sound as set)
        { ParamDef p; p.id = "simple_punch"; p.name = "Simple Punch"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "PUNCH: more snap and attack. Pushes PUNCH, COMP and CLIP together. 0% leaves the sound as set."; add (p); }
        { ParamDef p; p.id = "simple_body"; p.name = "Simple Body"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "BODY: more weight and low end. Brings in SUB, SATURATE warmth, PUNCH weight and the LOW EQ. 0% leaves the sound as set."; add (p); }
        { ParamDef p; p.id = "simple_crunch"; p.name = "Simple Crunch"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "CRUNCH: grit and drive. Pushes SATURATE, CLIP grit, BITE and DENSITY. 0% leaves the sound as set."; add (p); }
        { ParamDef p; p.id = "simple_shine"; p.name = "Simple Shine"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "SHINE: top end and sparkle. Lifts AIR, brightens BITE and raises the HIGH EQ. 0% leaves the sound as set."; add (p); }
        { ParamDef p; p.id = "simple_space"; p.name = "Simple Space"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "SPACE: room and tails. Brings in VERB, lets COMP breathe longer and blooms the room between the hits. 0% leaves the sound as set."; add (p); }

        // ---- MORPH: blend from the snapshot you are on to another one (ride it, record it as automation)
        { ParamDef p; p.id = "morph"; p.name = "Morph"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "MORPH: blends from the snapshot you are on (0%) to the snapshot on the right (100%). Ride it and record it as automation."; add (p); }
        { ParamDef p; p.id = "morph_to"; p.name = "Morph To"; p.kind = ParamDef::Choice; p.choices = { "A", "B", "C", "D" }; p.def = 1;
          p.tip = "The snapshot MORPH blends towards. Fill it first: pick it with the snapshot buttons, or press COPY."; add (p); }

        // ---- MASTER strip (after the chain)
        { ParamDef p; p.id = "master_mix"; p.name = "Mix"; p.min = 0; p.max = 100; p.def = 100; p.unit = "%";
          p.tip = "Blends the whole plugin: 0% is your untouched drums, 100% is everything HITT does. Lined up in time, so it never smears."; add (p); }
        { ParamDef p; p.id = "master_density"; p.name = "Density"; p.min = 0; p.max = 100; p.def = 0; p.unit = "%";
          p.tip = "Pushes the whole chain into a soft saturator and a fast limiter, for weight and loudness."; add (p); }
        { ParamDef p; p.id = "master_stack"; p.name = "Density Stack"; p.kind = ParamDef::Choice; p.choices = { "1x", "2x", "4x" };
          p.tip = "Runs DENSITY once, twice or four times in a row. More passes give a thicker, more squashed sound. Peaks still stay under 0 dB."; add (p); }
        { ParamDef p; p.id = "eq_locut"; p.name = "EQ Lo Cut"; p.min = 20; p.max = 300; p.def = 20; p.centre = 60; p.unit = "Hz";
          p.tip = "Removes rumble below this frequency. All the way left is off."; add (p); }
        { ParamDef p; p.id = "eq_low"; p.name = "EQ Low"; p.min = -12; p.max = 12; p.def = 0; p.unit = "dB";
          p.tip = "A broad, vintage-style low shelf. Turn up for more weight, down to clean up the bottom."; add (p); }
        { ParamDef p; p.id = "eq_high"; p.name = "EQ High"; p.min = -12; p.max = 12; p.def = 0; p.unit = "dB";
          p.tip = "A smooth, vintage-style high shelf. Turn up for air, down to take the edge off."; add (p); }
        { ParamDef p; p.id = "eq_hicut"; p.name = "EQ Hi Cut"; p.min = 2000; p.max = 20000; p.def = 20000; p.centre = 8000; p.unit = "Hz";
          p.tip = "Rolls off the top above this frequency, for a darker, older sound. All the way right is off."; add (p); }

        // ---- MOVE: two sources you drag onto knobs
        { ParamDef p; p.id = "move_lfo_rate"; p.name = "LFO Rate"; p.kind = ParamDef::Choice;
          p.choices = { "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" }; p.def = 2;
          p.tip = "How fast the LFO moves, locked to your song's tempo."; add (p); }
        { ParamDef p; p.id = "move_lfo_shape"; p.name = "LFO Shape"; p.kind = ParamDef::Choice;
          p.choices = { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Random" };
          p.tip = "The shape of the LFO's movement."; add (p); }
        { ParamDef p; p.id = "move_groove_smooth"; p.name = "Groove Smooth"; p.min = 0; p.max = 100; p.def = 40; p.unit = "%";
          p.tip = "How slowly GROOVE lets go after each hit. Low follows every hit tightly, high gives a slower swell."; add (p); }

        // ---- per-module common controls
        for (int m = 0; m < kNumModules; ++m)
        {
            { ParamDef p; p.id = pid (m, "on"); p.name = std::string (moduleTitle (m)) + " On"; p.kind = ParamDef::Bool;
              p.def = (m == kSub || m == kBite || m == kVerb || m == kPitch) ? 0.0f : 1.0f; p.module = m;
              p.tip = std::string ("Turns ") + moduleTitle (m) + " on or off. When off, the sound passes straight through."; add (p); }
            { ParamDef p; p.id = pid (m, "in"); p.name = std::string (moduleTitle (m)) + " Input"; p.min = -12; p.max = 18; p.def = 0;
              p.unit = "dB"; p.module = m;
              p.tip = m == kClip ? "How hard you push into the clipper. More input means more clipping and a louder result."
                    : m == kSub ? "How loudly the kick detector hears your track. Raise it if quiet kicks are missed."
                    : m == kBite ? "How loudly the hit detector hears your track. Raise it if quiet snares and hats are missed."
                    : m == kVerb ? "How much of your drums is sent into the reverb. The dry sound stays as it is."
                    : m == kPitch ? "How hard the tape is driven in Tape mode. The level is compensated."
                    : "How hard this module is driven. The output level is compensated, so this changes the character, not the volume.";
              add (p); }
            { ParamDef p; p.id = pid (m, "mix"); p.name = std::string (moduleTitle (m)) + " Mix"; p.min = 0; p.max = 100; p.def = m == kVerb ? 30.0f : 100.0f;
              p.unit = "%"; p.module = m;
              p.tip = m == kVerb ? "How loud the reverb is under your drums."
                    : m == kBite ? "How loud the burst is under your drums."
                    : "Blend between the untouched sound (0%) and the processed sound (100%). Below 100% is parallel processing."; add (p); }
            { ParamDef p; p.id = pid (m, "mode"); p.name = std::string (moduleTitle (m)) + " Mode"; p.kind = ParamDef::Choice;
              p.choices = modeNames (m); p.module = m; p.tip = "Character of this module. Each mode changes how it reacts."; add (p); }
            { ParamDef p; p.id = pid (m, "zone"); p.name = std::string (moduleTitle (m)) + " Focus"; p.min = -100; p.max = 100; p.def = 0;
              p.unit = "%"; p.module = m;
              p.tip = "FOCUS: slide left and this module works mostly on the hits, slide right and it works mostly on the tails "
                      "between them. In the middle it works on everything."; add (p); }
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
        knob (kComp, "lift", "Lift", 0, 100, 50, "%", "Raises the quiet detail between hits, like ghost notes and room. Works in the Upward and Up + Down characters.");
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
        knob (kAir, "focus", "Freq", 2000, 16000, 8000, "Hz", "Which part of the top end gets the lift. Lower for presence, higher for air.", 6000);
        knob (kAir, "smooth", "Smooth", 0, 100, 30, "%", "Tames harsh, spiky highs as they happen while keeping the shine.");
        knob (kAir, "width", "Width", 0, 100, 20, "%", "Widens the top end in stereo. The low end stays centred and mono-safe.");
        // ---- CLIP
        knob (kClip, "ceiling", "Ceiling", -12, 0, -0.3f, "dB", "The highest level peaks can reach. Set just below 0 dB at the end of a chain.");
        knob (kClip, "soft", "Softness", 0, 100, 40, "%", "How gently the peaks are rounded. Low is tight and punchy, high is smooth.");
        knob (kClip, "grit", "Grit", 0, 100, 0, "%", "Adds crunchy, edgy distortion to the clipped peaks.");
        knob (kClip, "sheen", "Sheen", -100, 100, 0, "%", "Shapes the tone of the clipping. Left keeps it dark and smooth, right makes it bright and crisp.");
        // ---- BITE
        knob (kBite, "amount", "Amount", 0, 100, 30, "%", "How loud the burst is compared with each hit.");
        knob (kBite, "length", "Length", 5, 500, 60, "ms", "How long each burst rings out.", 60);
        knob (kBite, "tone", "Tone", -100, 100, 0, "%", "Left makes the burst darker, right makes it brighter and thinner.");
        knob (kBite, "trigger", "Trigger", -48, 0, -24, "dB", "How hard a hit must be to fire the burst. Higher keeps quiet ghost notes and hat spill clean.");
        knob (kBite, "width", "Width", 0, 150, 100, "%", "How wide the burst is in stereo. 0% is mono.");
        // ---- VERB
        knob (kVerb, "size", "Size", 0, 100, 50, "%", "How big the space is.");
        knob (kVerb, "decay", "Decay", 200, 8000, 1200, "ms", "How long the tail lasts.", 1500);
        knob (kVerb, "predelay", "Pre-Delay", 0, 200, 10, "ms", "A short gap before the reverb starts, so the hit stays upfront.", 40);
        knob (kVerb, "tone", "Tone", -100, 100, 0, "%", "Left makes the reverb darker, right makes it brighter.");
        knob (kVerb, "duck", "Duck", 0, 100, 30, "%", "Turns the reverb down while the drums hit and lets it bloom in the gaps.");
        knob (kVerb, "width", "Width", 0, 150, 100, "%", "How wide the reverb is in stereo. 0% is mono.");
        // ---- PITCH
        knob (kPitch, "semis", "Pitch", -12, 12, 0, "st", "How far to tune, in semitones. Down for deeper, fatter hits, up for smaller, snappier ones.");
        d.back().step = 1.0f;
        knob (kPitch, "fine", "Fine", -100, 100, 0, "ct", "Fine tuning in cents, to land a kick or 808 exactly on your song's key.");
        knob (kPitch, "body", "Body", -100, 100, 0, "%", "Right gives the tuned hit more chest and weight, left makes it thinner and lighter.");
        knob (kPitch, "drift", "Drift", 0, 100, 0, "%", "Each hit lands a little sharp or flat, like a real drum that is never tuned twice the same.");
        knob (kPitch, "glide", "Glide", 5, 1000, 80, "ms", "How quickly the pitch moves when you turn PITCH. In Glide mode, how long each hit takes to slide to PITCH.", 120);

        // The first eight land on a controller's eight knobs in the host's device view
        // (Ableton Live's first page of controls, an S49's knobs). Saved sets, presets, snapshots and MOVE
        // all find parameters by id, so the order is free to change.
        static const char* const firstEight[] = { "intensity", "master_mix", "master_density", "punch_weight",
                                                  "punch_bite", "comp_squeeze", "sat_warmth", "air_amount" };
        auto rank = [] (const ParamDef& p)
        {
            for (int i = 0; i < 8; ++i) if (p.id == firstEight[i]) return i;
            return 8;
        };
        std::stable_sort (d.begin(), d.end(), [&] (const ParamDef& a, const ParamDef& b) { return rank (a) < rank (b); });
        return d;
    }();
    return defs;
}
} // namespace hitt
