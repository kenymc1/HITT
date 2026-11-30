#pragma once
// HITT - factory presets. Each one lists only what differs from the default settings.
// Values are in the units you see on the knobs (%, dB, Hz, ms); characters are counted from 0.
#include <vector>
#include <string>
#include <utility>

namespace hitt
{
struct FactoryPreset
{
    const char* name;
    const char* category;   // Kick, Snare, Drum Bus, 808, Lo-Fi, Big Rooms
    const char* style;      // Punchy, Clean, Dirty, Roomy, Lo-Fi, Huge
    std::vector<std::pair<std::string, float>> values;
};

inline const std::vector<const char*>& presetCategories()
{
    static const std::vector<const char*> c { "All", "Favourites", "Kick", "Snare", "Drum Bus", "808", "Lo-Fi", "Big Rooms", "Yours" };
    return c;
}

inline const std::vector<const char*>& presetStyles()
{
    static const std::vector<const char*> s { "Punchy", "Clean", "Dirty", "Roomy", "Lo-Fi", "Huge" };
    return s;
}

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> p {
        { "Default", "Drum Bus", "Clean", {} },

        // ---- New in 0.4: PITCH, FOCUS, the upward COMP, SUB Growl and DENSITY stacking
        { "Deep Tuned Kick", "Kick", "Huge", { { "pitch_on", 1 }, { "pitch_semis", -3 }, { "pitch_body", 30 }, { "punch_weight", 30 },
            { "comp_squeeze", 25 }, { "clip_in", 2 } } },
        { "Growl 808", "808", "Dirty", { { "sub_on", 1 }, { "sub_mode", 3 }, { "sub_color", 40 }, { "sub_tune", 45 }, { "sub_level", -6 },
            { "sat_edge", 25 }, { "clip_in", 3 } } },
        { "Ghost Note Lift", "Drum Bus", "Roomy", { { "comp_mode", 5 }, { "comp_lift", 70 }, { "comp_squeeze", 30 }, { "air_amount", 25 } } },
        { "Tape Warble", "Lo-Fi", "Lo-Fi", { { "pitch_on", 1 }, { "pitch_mode", 1 }, { "pitch_semis", -1 }, { "pitch_drift", 40 },
            { "sat_mode", 3 }, { "sat_in", 4 }, { "air_amount", 0 }, { "eq_hicut", 9000 } } },
        { "Wall of Drums", "Drum Bus", "Huge", { { "comp_mode", 3 }, { "comp_squeeze", 35 }, { "master_density", 45 }, { "master_stack", 2 } } },
        { "Tail Crush", "Drum Bus", "Dirty", { { "sat_mode", 2 }, { "sat_in", 9 }, { "sat_zone", 70 }, { "sat_mix", 70 }, { "clip_in", 2 } } },

        // ---- Drum Bus
        { "Trap Knock", "Drum Bus", "Punchy", { { "punch_weight", 35 }, { "punch_bite", 30 }, { "comp_mode", 2 }, { "comp_squeeze", 40 },
            { "sat_mode", 1 }, { "sat_in", 4 }, { "sat_mix", 60 }, { "air_amount", 30 }, { "clip_in", 3 }, { "master_density", 25 } } },
        { "Glue Bus", "Drum Bus", "Clean", { { "comp_mode", 3 }, { "comp_squeeze", 45 }, { "comp_speed", 30 }, { "comp_breathe", 50 },
            { "sat_edge", 10 }, { "sat_warmth", 30 }, { "air_amount", 20 }, { "clip_in", 1 } } },
        { "Boom Bap Bus", "Drum Bus", "Dirty", { { "sat_mode", 3 }, { "sat_in", 6 }, { "sat_age", 30 }, { "comp_mode", 1 }, { "comp_squeeze", 50 },
            { "punch_bite", 20 }, { "eq_hicut", 12000 }, { "eq_low", 2 } } },
        { "Clean Polish", "Drum Bus", "Clean", { { "comp_squeeze", 25 }, { "air_amount", 35 }, { "clip_soft", 60 }, { "punch_bite", 15 } } },
        { "Smash Room", "Drum Bus", "Huge", { { "comp_mode", 2 }, { "comp_squeeze", 85 }, { "comp_speed", 80 }, { "comp_breathe", 30 },
            { "comp_mix", 55 }, { "verb_on", 1 }, { "verb_mode", 2 }, { "verb_mix", 18 }, { "verb_decay", 900 }, { "verb_size", 60 },
            { "master_density", 40 } } },

        // ---- Kick
        { "Kick Slam", "Kick", "Punchy", { { "punch_weight", 60 }, { "punch_bloom", -20 }, { "comp_squeeze", 30 }, { "comp_speed", 20 },
            { "sat_mode", 1 }, { "sat_in", 3 }, { "clip_in", 4 } } },
        { "Sub Kick", "Kick", "Huge", { { "sub_on", 1 }, { "sub_tune", 45 }, { "sub_decay", 350 }, { "sub_level", -4 }, { "punch_weight", 40 },
            { "sat_guard", 80 } } },
        { "Soft Thump", "Kick", "Clean", { { "punch_mode", 1 }, { "punch_weight", -20 }, { "punch_bloom", 25 }, { "comp_mode", 1 },
            { "comp_squeeze", 30 }, { "eq_hicut", 9000 } } },

        // ---- Snare
        { "Snare Crack", "Snare", "Punchy", { { "punch_bite", 60 }, { "punch_ring", -10 }, { "bite_on", 1 }, { "bite_mode", 0 },
            { "bite_amount", 30 }, { "bite_length", 70 }, { "bite_trigger", -30 }, { "bite_tone", 20 }, { "air_amount", 40 }, { "air_mode", 1 } } },
        { "Plate Snare", "Snare", "Roomy", { { "verb_on", 1 }, { "verb_mode", 4 }, { "verb_mix", 30 }, { "verb_decay", 1600 },
            { "verb_predelay", 20 }, { "verb_tone", 10 }, { "punch_bite", 30 } } },
        { "Gated 80s", "Snare", "Huge", { { "verb_on", 1 }, { "verb_mode", 6 }, { "verb_mix", 45 }, { "verb_size", 70 }, { "verb_decay", 2500 },
            { "comp_mode", 2 }, { "comp_squeeze", 50 }, { "punch_bite", 30 } } },
        { "Clap Stack", "Snare", "Punchy", { { "bite_on", 1 }, { "bite_mode", 4 }, { "bite_amount", 45 }, { "bite_length", 120 },
            { "bite_trigger", -28 }, { "bite_width", 120 }, { "verb_on", 1 }, { "verb_mode", 1 }, { "verb_mix", 15 } } },

        // ---- 808
        { "808 Weight", "808", "Huge", { { "sat_mode", 1 }, { "sat_in", 6 }, { "sat_guard", 20 }, { "sat_warmth", 70 }, { "comp_mode", 3 },
            { "comp_squeeze", 35 }, { "clip_in", 3 }, { "eq_low", 2 } } },
        { "808 Grit", "808", "Dirty", { { "sat_mode", 2 }, { "sat_in", 8 }, { "sat_edge", 50 }, { "sat_guard", 40 }, { "clip_mode", 2 },
            { "clip_grit", 20 } } },
        { "Phone Speaker 808", "808", "Punchy", { { "sat_mode", 4 }, { "sat_in", 6 }, { "sat_warmth", 70 }, { "sat_guard", 0 }, { "air_amount", 20 } } },

        // ---- Lo-Fi
        { "Lo-Fi Tape", "Lo-Fi", "Lo-Fi", { { "sat_mode", 3 }, { "sat_in", 6 }, { "sat_age", 55 }, { "sat_flutter", 40 }, { "sat_warmth", 55 },
            { "bite_on", 1 }, { "bite_mode", 2 }, { "bite_amount", 30 }, { "bite_length", 60 }, { "bite_tone", 10 }, { "bite_trigger", -18 },
            { "bite_width", 110 }, { "comp_mode", 3 }, { "comp_squeeze", 35 }, { "air_on", 0 }, { "eq_locut", 40 }, { "eq_hicut", 9000 },
            { "master_density", 30 } } },
        { "Basement Tape", "Lo-Fi", "Lo-Fi", { { "sat_mode", 3 }, { "sat_in", 5 }, { "sat_age", 70 }, { "sat_flutter", 55 }, { "eq_hicut", 6500 },
            { "bite_on", 1 }, { "bite_mode", 2 }, { "bite_amount", 20 }, { "verb_on", 1 }, { "verb_mode", 0 }, { "verb_mix", 15 } } },
        { "Dusty Breaks", "Lo-Fi", "Dirty", { { "bite_on", 1 }, { "bite_mode", 3 }, { "bite_amount", 40 }, { "sat_mode", 1 }, { "sat_in", 5 },
            { "sat_age", 35 }, { "comp_mode", 1 }, { "comp_squeeze", 45 }, { "eq_hicut", 10000 }, { "eq_locut", 60 } } },
        { "Cassette Kit", "Lo-Fi", "Lo-Fi", { { "sat_mode", 3 }, { "sat_age", 80 }, { "sat_flutter", 70 }, { "eq_hicut", 5000 }, { "eq_low", 3 },
            { "comp_mode", 3 }, { "comp_squeeze", 40 } } },
        { "Old Sampler", "Lo-Fi", "Lo-Fi", { { "bite_on", 1 }, { "bite_mode", 6 }, { "bite_amount", 35 }, { "sat_mode", 4 }, { "sat_in", 4 },
            { "eq_hicut", 8000 }, { "clip_mode", 3 } } },
        { "Bedroom Beats", "Lo-Fi", "Lo-Fi", { { "sat_mode", 3 }, { "sat_age", 40 }, { "verb_on", 1 }, { "verb_mode", 0 }, { "verb_mix", 20 },
            { "bite_on", 1 }, { "bite_mode", 3 }, { "bite_amount", 15 }, { "master_mix", 80 } } },

        // ---- Big Rooms
        { "Live Room", "Big Rooms", "Roomy", { { "verb_on", 1 }, { "verb_mode", 1 }, { "verb_mix", 25 }, { "verb_decay", 900 }, { "verb_size", 55 },
            { "comp_squeeze", 35 } } },
        { "Arena Drums", "Big Rooms", "Huge", { { "verb_on", 1 }, { "verb_mode", 3 }, { "verb_mix", 25 }, { "verb_decay", 2800 },
            { "verb_predelay", 30 }, { "verb_duck", 50 }, { "punch_bite", 25 }, { "master_density", 25 } } },
        { "Reverse Swell", "Big Rooms", "Roomy", { { "verb_on", 1 }, { "verb_mode", 7 }, { "verb_mix", 40 }, { "verb_decay", 2000 } } },
        { "Spring Shack", "Big Rooms", "Dirty", { { "verb_on", 1 }, { "verb_mode", 5 }, { "verb_mix", 30 }, { "sat_mode", 1 }, { "sat_in", 3 } } },
    };
    return p;
}
} // namespace hitt
