#pragma once
#include "Widgets.h"

class HittAudioProcessor;

namespace hitt::ui
{
/** The five SIMPLE knobs: their parameter, title, colour, one line, and the modules each one moves. */
struct MacroInfo
{
    const char* id;
    const char* title;
    juce::Colour colour;
    const char* blurb;
    std::vector<std::pair<juce::String, juce::Colour>> drives;
    std::vector<int> modules;   // for the meters: the modules it moves, the main one first
};
const std::vector<MacroInfo>& macroInfos();

/** MORPH: a slim fader from the snapshot you are on to another one. Drag it, double-click for 0%,
    right-click to MIDI learn it. It is one parameter, so the host records it as automation. */
class MorphBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MorphBar (HittAudioProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void setReady (bool r) { if (r != ready) { ready = r; repaint(); } }
    std::function<void (const juce::String&)> onMessage;
    static constexpr float inset = 10.0f;
private:
    float valueAt (float x) const;
    void showMenu();
    HittAudioProcessor& proc;
    juce::ParameterAttachment attach;
    float value = 0.0f;   // 0..1
    bool dragging = false, popupOpen = false, ready = true;
};

/** The strip under the analyser, in both views: the SIMPLE and FULL switch, then MORPH. */
class ViewBar final : public juce::Component
{
public:
    explicit ViewBar (HittAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    /** Called by the editor about 30 times a second. */
    void refresh();
    void setSimple (bool simple);

    std::function<void (bool simple)> onSetView;
    std::function<void (const juce::String&)> onMessage;

    static constexpr int barX = 16, barY = 260, barW = 968, barH = 32;
    static constexpr int morphX = 192;   // where the MORPH strip starts

private:
    void showTargetMenu();
    HittAudioProcessor& proc;
    juce::TextButton simpleButton { "SIMPLE" }, fullButton { "FULL" };
    MorphBar morph;
    juce::TextButton targetButton;
    juce::ParameterAttachment targetAttach;
    int shownActive = -1, shownTarget = -1, shownPct = -1;
    bool shownReady = false;
    juce::String shownTargetName;
};

/** SIMPLE view: five big knobs that each move several modules, and the whole-plugin MIX. */
class SimplePage final : public juce::Component
{
public:
    explicit SimplePage (HittAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    /** Called by the editor about 30 times a second. */
    void refresh();

    std::function<void (const juce::String&)> onMessage;

    static constexpr int pageX = 16, pageY = 300, pageW = 968, pageH = 438;

private:
    HittAudioProcessor& proc;
    juce::OwnedArray<Knob> macros;
    std::unique_ptr<Knob> mix;
};
} // namespace hitt::ui
