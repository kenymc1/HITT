#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HittLookAndFeel.h"
#include "ParamDefs.h"

class HittAudioProcessor;

namespace hitt::ui
{
const ParamDef& def (const std::string& id);

/** The last few seconds of each module's activity (0..1), drawn faintly behind its tile and its panel. */
struct GhostHistory
{
    static constexpr int size = 128;
    std::array<std::array<float, size>, kNumModules> values {};
    int pos = 0;
    void push (const std::array<float, kNumModules>& v)
    {
        for (int m = 0; m < kNumModules; ++m) values[(size_t) m][(size_t) pos] = v[(size_t) m];
        pos = (pos + 1) % size;
    }
    /** age 0 is the newest value. */
    float get (int m, int age) const { return values[(size_t) m][(size_t) ((pos - 1 - age + 2 * size) % size)]; }
    bool anyVisible (int m, int samples) const
    {
        for (int a = 0; a < samples; ++a) if (get (m, a) > 0.002f) return true;
        return false;
    }
    /** COMP shows gain reduction hanging down from the top; the others rise from the bottom. */
    static bool hangs (int m) { return m == kComp; }
};

/** Draws one module's ghost trace into r. */
void drawGhost (juce::Graphics&, const GhostHistory&, int module, juce::Rectangle<float> r, int samples, float fillAlpha, float lineAlpha);

/** A labelled rotary knob bound to one parameter. */
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent, bool small = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String title;
    bool isSmall;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** Row of buttons that picks a choice parameter (module character). */
class ModeSelector final : public juce::Component
{
public:
    ModeSelector (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent);
    void resized() override;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Small round power switch. */
class PowerButton final : public juce::ToggleButton
{
public:
    explicit PowerButton (juce::Colour c) : accent (c) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::Colour accent;
};

/** One draggable module tile in the signal chain. */
class ModuleTile final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModuleTile (HittAudioProcessor& p, int moduleIndex, std::function<void (int)> onSelect, const GhostHistory& ghosts);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setSelected (bool s) { selected = s; repaint(); }
    void setActivity (float a);
    const int module;
private:
    HittAudioProcessor& proc;
    const GhostHistory& ghost;
    std::function<void (int)> select;
    PowerButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttach;
    bool selected = false, dragging = false, ghostShown = false;
    float activity = 0.0f;
};

/** The chain of six tiles. Drag a tile to move it; the order is saved with the session. */
class ChainStrip final : public juce::Component, public juce::DragAndDropTarget
{
public:
    ChainStrip (HittAudioProcessor& p, std::function<void (int)> onSelect, const GhostHistory& ghosts);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void setSelected (int m);
    void setActivities (const std::array<float, kNumModules>& a);

    bool isInterestedInDragSource (const SourceDetails&) override { return true; }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override { insertIndex = -1; repaint(); }
    void itemDropped (const SourceDetails&) override;
private:
    int slotForX (int x) const;
    HittAudioProcessor& proc;
    std::array<std::unique_ptr<ModuleTile>, kNumModules> tiles;
    std::array<int, kNumModules> shownOrder {};
    int insertIndex = -1;
};

/** Gain-reduction style meter. */
class Meter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Meter (juce::String label, juce::Colour c, float maxValue) : name (std::move (label)), colour (c), maxV (maxValue) {}
    void setValue (float v) { if (std::abs (v - value) > 0.02f) { value = v; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String name; juce::Colour colour; float maxV, value = 0.0f;
};

/** Everything for one module: character, drive, its knobs and mix. */
class ModulePanel final : public juce::Component
{
public:
    ModulePanel (HittAudioProcessor& p, int moduleIndex, const GhostHistory& ghosts);
    void paint (juce::Graphics&) override;
    void resized() override;
    void updateMeter();
    const int module;
private:
    HittAudioProcessor& proc;
    const GhostHistory& ghost;
    bool ghostShown = false;
    ModeSelector modes;
    std::unique_ptr<Knob> input, mix;
    juce::OwnedArray<Knob> knobs;
    std::unique_ptr<Meter> meter;
};

} // namespace hitt::ui
