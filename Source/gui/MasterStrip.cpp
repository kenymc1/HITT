#include "MasterStrip.h"
#include "PluginProcessor.h"

namespace hitt::ui
{
MasterStrip::MasterStrip (HittAudioProcessor& p)
{
    auto& s = p.apvts;
    const juce::Colour eq (220, 190, 120);
    mix     = std::make_unique<Knob> (s, "master_mix", col::gold, false, "MIX", 14.0f);
    density = std::make_unique<Knob> (s, "master_density", col::gold, true, "DENSITY", 10.5f);
    loCut   = std::make_unique<Knob> (s, "eq_locut", eq, true, "LO CUT", 9.5f);
    low     = std::make_unique<Knob> (s, "eq_low", eq, true, "LOW", 9.5f);
    high    = std::make_unique<Knob> (s, "eq_high", eq, true, "HIGH", 9.5f);
    hiCut   = std::make_unique<Knob> (s, "eq_hicut", eq, true, "HI CUT", 9.5f);
    for (auto* k : { mix.get(), density.get(), loCut.get(), low.get(), high.get(), hiCut.get() })
    {
        addAndMakeVisible (*k);
        k->enableMove (p);
        k->onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    }

    const auto& sd = def ("master_stack");
    juce::TextButton* stacks[] = { &stack1, &stack2, &stack4 };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = stacks[i];
        b->setColour (juce::TextButton::buttonOnColourId, col::gold);
        b->setTooltip (sd.tip);
        b->onClick = [this, i] { stackAttach->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (*b);
    }
    stackAttach = std::make_unique<juce::ParameterAttachment> (*s.getParameter ("master_stack"), [this] (float v)
    {
        const int i = juce::roundToInt (v);
        stack1.setToggleState (i == 0, juce::dontSendNotification);
        stack2.setToggleState (i == 1, juce::dontSendNotification);
        stack4.setToggleState (i == 2, juce::dontSendNotification);
    });
    stackAttach->sendInitialUpdate();
}

void MasterStrip::refreshMoves()
{
    for (auto* k : { mix.get(), density.get(), loCut.get(), low.get(), high.get(), hiCut.get() }) k->refreshMove();
}

void MasterStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    juce::ColourGradient bg (juce::Colour (34, 28, 20), 0.0f, 0.0f, juce::Colour (22, 20, 22), 0.0f, r.getHeight(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::gold.withAlpha (0.45f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    using W = HittLookAndFeel::Weight;
    g.setColour (juce::Colour (236, 226, 200));
    g.setFont (HittLookAndFeel::inter (W::extraBold, 10.5f, 2.2f));
    g.drawText ("MASTER", 14, 8, 100, 16, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("after the chain", 80, 8, (int) r.getWidth() - 94, 16, juce::Justification::centredRight);

    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("whole plugin, wet and dry", 0, 134, (int) r.getWidth(), 14, juce::Justification::centred);

    g.setColour (col::edge);
    g.drawHorizontalLine (153, 12.0f, r.getWidth() - 12.0f);
    g.drawHorizontalLine (262, 12.0f, r.getWidth() - 12.0f);

    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawFittedText ("Thickens and glues the whole beat. Peaks stay under 0 dB.",
                      juce::Rectangle<int> (82, 162, (int) r.getWidth() - 94, 48), juce::Justification::centredLeft, 3);
    g.setFont (HittLookAndFeel::font (10.0f, true));
    g.drawText ("STAGES", 14, 220, 60, 14, juce::Justification::centredLeft);
    g.setFont (HittLookAndFeel::font (10.0f));
    g.drawText ("stack it for more", 60, 220, (int) r.getWidth() - 74, 14, juce::Justification::centredRight);

    g.setColour (juce::Colour (236, 226, 200));
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.drawText ("EQ", 14, 268, 30, 14, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.0f));
    g.drawText ("VINTAGE", 36, 268, 80, 14, juce::Justification::centredLeft);
}

void MasterStrip::resized()
{
    const int w = getWidth();
    mix->setBounds ((w - 112) / 2, 22, 112, 114);
    density->setBounds (8, 156, 72, 62);
    const int bw = (w - 28 - 8) / 3;
    stack1.setBounds (14, 236, bw, 22);
    stack2.setBounds (14 + bw + 4, 236, bw, 22);
    stack4.setBounds (14 + 2 * (bw + 4), 236, bw, 22);
    const int kw = (w - 12) / 4;
    int x = 6;
    for (auto* k : { loCut.get(), low.get(), high.get(), hiCut.get() })
    {
        k->setBounds (x, 284, kw, 66);
        x += kw;
    }
}
} // namespace hitt::ui
