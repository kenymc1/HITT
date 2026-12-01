// Drives HITT's processor directly: MIDI learn a knob, then move it from a CC.
#include "PluginProcessor.h"
#include <cstdio>
static int checks = 0, failures = 0;
#define CHECK(c, ...) do { ++checks; std::printf ((c) ? "  ok: " : "  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); if (! (c)) ++failures; } while (0)
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    HittAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> b (2, 512);
    auto cc = [&] (int ch, int num, int val) { b.clear(); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (ch, num, val), 0); p.processBlock (b, m); };
    auto* comp = p.apvts.getParameter ("comp_squeeze");
    p.startMidiLearn ("comp_squeeze");
    CHECK (p.learningParam() == "comp_squeeze", "waits for a CC after MIDI Learn");
    cc (2, 74, 127);
    CHECK (p.learningParam().empty() && p.lastLearned() == "comp_squeeze" && p.learnCount() == 1, "the first CC is learned");
    CHECK (p.midiLabel ("comp_squeeze") == "CC 74, channel 2", "label: %s", p.midiLabel ("comp_squeeze").toRawUTF8());
    cc (2, 74, 0);
    CHECK (comp->getValue() < 0.01f, "CC 74 at 0 turns Squeeze down (%.2f)", comp->getValue());
    cc (2, 74, 64);
    CHECK (std::abs (comp->getValue() - 64.0f / 127.0f) < 0.01f, "CC 74 at 64 sets Squeeze half way (%.2f)", comp->getValue());
    cc (1, 74, 127);
    CHECK (comp->getValue() < 0.6f, "the same CC on another channel does nothing");
    p.startMidiLearn ("comp_squeeze");
    cc (1, 20, 10);
    CHECK (p.midiLabel ("comp_squeeze") == "CC 20, channel 1", "learning again replaces the old CC (%s)", p.midiLabel ("comp_squeeze").toRawUTF8());
    juce::MemoryBlock st; p.getStateInformation (st);
    HittAudioProcessor q;
    q.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (q.midiLabel ("comp_squeeze") == "CC 20, channel 1", "MIDI learn comes back with the set");
    q.forgetMidi ("comp_squeeze");
    CHECK (q.midiLabel ("comp_squeeze").isEmpty(), "Forget MIDI clears it");
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
