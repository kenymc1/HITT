#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/EngineParams.h"

namespace hitt::ui
{
namespace col
{
    const juce::Colour bg       { 0xff0f0f12 };
    const juce::Colour panel    { 0xff18181e };
    const juce::Colour panel2   { 0xff22222a };
    const juce::Colour edge     { 0xff2e2e38 };
    const juce::Colour text     { 0xffededf0 };
    const juce::Colour dim      { 0xff8a8a96 };
    const juce::Colour gold     { 0xfff5b700 };
    const juce::Colour groove   { 0xff3ddc97 };   // MOVE: GROOVE
    const juce::Colour lfo      { 0xff8fa8ff };   // MOVE: LFO
    inline juce::Colour moveSource (int s) { return s == 1 ? lfo : groove; }
    inline juce::Colour module (int m)
    {
        static const juce::Colour c[kNumModules] = { juce::Colour (0xffff6b35), juce::Colour (0xff2ec4b6), juce::Colour (0xffe63946),
                                                     juce::Colour (0xff9b5de5), juce::Colour (0xff4cc9f0), juce::Colour (0xfff7d046),
                                                     juce::Colour (214, 214, 232), juce::Colour (132, 214, 92),
                                                     juce::Colour (255, 95, 170) };
        return c[std::clamp (m, 0, kNumModules - 1)];
    }
}

class HittLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HittLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;

    /** UI font (Inter, embedded). size is the JUCE height, as before. */
    static juce::Font font (float size, bool bold = false);

    /** Inter at a given em size (point height), for the header, analyser and meters. */
    enum class Weight { regular, medium, bold, extraBold, displayBlack, light };
    static juce::Font inter (Weight w, float emSize, float tracking = 0.0f);
    static juce::Typeface::Ptr typeface (Weight w);
};
} // namespace hitt::ui
