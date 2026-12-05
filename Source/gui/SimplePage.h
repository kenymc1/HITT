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

/** MORPH: a wide fader from the snapshot you are on to another one. Drag it, double-click for 0%,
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
    static constexpr float inset = 10.0f, trackY = 21.0f;
private:
    float valueAt (float x) const;
    void showMenu();
    HittAudioProcessor& proc;
    juce::ParameterAttachment attach;
    float value = 0.0f;   // 0..1
    bool dragging = false, popupOpen = false, ready = true;
};

/** SIMPLE view: five big knobs that each move several modules, the whole-plugin MIX, and MORPH. */
class SimplePage final : public juce::Component
{
public:
    explicit SimplePage (HittAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    /** Called by the editor about 30 times a second. */
    void refresh();

    std::function<void()> onShowFull;
    std::function<void (const juce::String&)> onMessage;

    static constexpr int pageX = 16, pageY = 264, pageW = 968, pageH = 434;

private:
    void showTargetMenu();
    HittAudioProcessor& proc;
    juce::TextButton simpleButton { "SIMPLE" }, fullButton { "FULL" };
    juce::OwnedArray<Knob> macros;
    std::unique_ptr<Knob> mix;
    MorphBar morph;
    juce::TextButton targetButton;
    juce::ParameterAttachment targetAttach;
    int shownActive = -1, shownTarget = -1;
    bool shownReady = false;
    juce::String shownActiveName, shownTargetName;
};
} // namespace hitt::ui
