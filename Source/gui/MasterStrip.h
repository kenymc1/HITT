#pragma once
#include "Widgets.h"

namespace hitt::ui
{
/** The MASTER strip on the right: the big whole-plugin MIX, DENSITY (1x, 2x or 4x) and the vintage EQ.
    It works after the whole chain, so it shapes everything HITT does. */
class MasterStrip final : public juce::Component
{
public:
    explicit MasterStrip (HittAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshMoves();
    std::function<void (const juce::String&)> onMessage;
private:
    std::unique_ptr<Knob> mix, density, loCut, low, high, hiCut;
    juce::TextButton stack1 { "1x" }, stack2 { "2x" }, stack4 { "4x" };
    std::unique_ptr<juce::ParameterAttachment> stackAttach;
};
} // namespace hitt::ui
