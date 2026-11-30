#pragma once
#include "Widgets.h"

namespace hitt::ui
{
/** The MASTER strip on the right: the big whole-plugin MIX, DENSITY and the vintage EQ.
    It works after the whole chain, so it shapes everything HITT does. */
class MasterStrip final : public juce::Component
{
public:
    explicit MasterStrip (juce::AudioProcessorValueTreeState& s);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    std::unique_ptr<Knob> mix, density, loCut, low, high, hiCut;
};
} // namespace hitt::ui
