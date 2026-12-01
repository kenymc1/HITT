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

/** A rotary slider that hands a right-click to its owner (for the MOVE menu). */
class MoveSlider final : public juce::Slider
{
public:
    std::function<void()> onPopup;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onPopup) { popupOpen = true; onPopup(); return; }
        popupOpen = false;
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! popupOpen) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! popupOpen) juce::Slider::mouseUp (e); popupOpen = false; }
private:
    bool popupOpen = false;
};

/** A labelled rotary knob bound to one parameter. With MOVE enabled, GROOVE and LFO can be dropped on it. */
class Knob final : public juce::Component, public juce::DragAndDropTarget
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent, bool small = false,
          juce::String titleOverride = {}, float titleSize = 0.0f);
    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;

    /** Lets MOVE drive this knob: drop GROOVE or LFO on it, right-click for depth or to take it off. */
    void enableMove (HittAudioProcessor& p);
    /** Lets you MIDI learn this knob from its right-click menu. enableMove turns this on too. */
    void enableMidi (HittAudioProcessor& p);
    /** Repaints the MOVE ring when the movement changed. Call from a timer. */
    void refreshMove();

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    MoveSlider slider;
    const std::string id;
    std::function<void (const juce::String&)> onMessage;
private:
    void showMenu();
    juce::String title, baseTip;
    HittAudioProcessor* midiProc = nullptr;
    bool isSmall;
    float titleSize;
    HittAudioProcessor* proc = nullptr;
    bool dropHover = false;
    int shownSource = -1;
    float shownMoved = -1.0f, shownDepth = 0.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** GROOVE or LFO: drag it onto a knob to make that knob move. It glows with its source. */
class MoveChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MoveChip (HittAudioProcessor& p, int source);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void refresh();
    const int source;
private:
    HittAudioProcessor& proc;
    float shown = 0.0f;
    bool dragging = false;
};

/** Grid of buttons that picks a choice parameter (module character). */
class ModeSelector final : public juce::Component
{
public:
    ModeSelector (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent, int columns = 2);
    void resized() override;
    int rowsNeeded() const { return (buttons.size() + columns - 1) / columns; }
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int columns;
};

/** Small padlock: a locked module keeps its settings while you browse presets, ROLL or press MAGIC. */
class LockButton final : public juce::Button
{
public:
    LockButton() : juce::Button ("lock") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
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
    void refreshLock();
    const int module;
private:
    HittAudioProcessor& proc;
    const GhostHistory& ghost;
    std::function<void (int)> select;
    PowerButton power;
    LockButton lock;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttach;
    bool selected = false, dragging = false, ghostShown = false;
    float activity = 0.0f;
};

/** The chain of nine tiles. Drag a tile to move it; the order is saved with the session. */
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
    static constexpr int gap = 14;

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.isInt(); }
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

/** Block meter. GR hangs down from the top (gain reduction), level rises from the bottom (dB, -60..0),
    flash lights up on each detected hit. */
class Meter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Style { gr, level, flash };
    Meter (juce::String label, juce::Colour c, float maxValue, Style st = Style::gr)
        : name (std::move (label)), colour (c), maxV (maxValue), style (st) {}
    void setValue (float v) { if (std::abs (v - value) > 0.02f) { value = v; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String name; juce::Colour colour; float maxV, value = 0.0f; Style style;
};

/** COMP's three bands: how much each one is being turned down (or lifted, in the upward styles) right now. */
class BandMeters final : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setValues (const std::array<float, 3>& v);
    void paint (juce::Graphics&) override;
private:
    std::array<float, 3> values {};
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
    std::function<void (const juce::String&)> onMessage;
    static constexpr int bottomH = 46;
private:
    HittAudioProcessor& proc;
    const GhostHistory& ghost;
    bool ghostShown = false;
    ModeSelector modes;
    std::unique_ptr<Knob> input, mix;
    juce::OwnedArray<Knob> knobs;
    // FOCUS: hits <-> tails
    juce::Slider focus;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> focusAttach;
    // MOVE: the two sources and the LFO's rate and shape
    MoveChip grooveChip, lfoChip;
    juce::ComboBox lfoRate, lfoShape;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAttach, shapeAttach;
    juce::Rectangle<int> focusArea, moveArea;
    std::unique_ptr<Meter> meter;
    std::unique_ptr<BandMeters> bands;
    std::unique_ptr<juce::TextButton> sampleButton;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String shownSample;
    int modeRows = 1;
    static constexpr int leftW = 226;
};

} // namespace hitt::ui
