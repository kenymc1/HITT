#include "HittLookAndFeel.h"
#include "BinaryData.h"

namespace hitt::ui
{
HittLookAndFeel::HittLookAndFeel()
{
    if (auto tf = typeface (Weight::regular)) setDefaultSansSerifTypeface (tf);
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::TextButton::buttonColourId, col::panel2);
    setColour (juce::TextButton::buttonOnColourId, col::gold);
    setColour (juce::TextButton::textColourOffId, col::dim);
    setColour (juce::TextButton::textColourOnId, col::bg);
    setColour (juce::TooltipWindow::backgroundColourId, col::panel2);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::gold.withAlpha (0.6f));
}

juce::Typeface::Ptr HittLookAndFeel::typeface (Weight w)
{
    static juce::Typeface::Ptr faces[6];
    auto& f = faces[(int) w];
    if (f == nullptr)
    {
        switch (w)
        {
            case Weight::regular:      f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize); break;
            case Weight::medium:       f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize); break;
            case Weight::bold:         f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf, BinaryData::InterBold_otfSize); break;
            case Weight::extraBold:    f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterExtraBold_otf, BinaryData::InterExtraBold_otfSize); break;
            case Weight::displayBlack: f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterDisplayBlack_otf, BinaryData::InterDisplayBlack_otfSize); break;
            case Weight::light:        f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterLight_otf, BinaryData::InterLight_otfSize); break;
        }
    }
    return f;
}

juce::Font HittLookAndFeel::font (float size, bool bold)
{
    if (auto tf = typeface (bold ? Weight::bold : Weight::regular))
        return juce::Font (juce::FontOptions (tf).withHeight (size));
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font HittLookAndFeel::inter (Weight w, float emSize, float tracking)
{
    auto tf = typeface (w);
    auto o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    o = o.withPointHeight (emSize);
    if (tracking != 0.0f) o = o.withKerningFactor (tracking / emSize);
    return juce::Font (o);
}

void HittLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float track = std::max (3.0f, r * 0.13f);
    const float angle = a0 + pos * (a1 - a0);

    // outer track
    juce::Path bgArc;
    bgArc.addCentredArc (c.x, c.y, r - track, r - track, 0.0f, a0, a1, true);
    g.setColour (col::edge);
    g.strokePath (bgArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (bipolar knobs fill from the centre)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-3;
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    juce::Path valArc;
    valArc.addCentredArc (c.x, c.y, r - track, r - track, 0.0f, std::min (from, angle), std::max (from, angle), true);
    g.setColour (accent);
    g.strokePath (valArc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // body
    const float br = r - track * 2.4f;
    juce::ColourGradient grad (col::panel2.brighter (0.25f), c.x, c.y - br, col::panel.darker (0.4f), c.x, c.y + br, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (col::edge.brighter (0.2f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

    // pointer
    juce::Path ptr;
    ptr.addRoundedRectangle (-track * 0.4f, -br + 3.0f, track * 0.8f, br * 0.5f, track * 0.4f);
    g.setColour (s.isMouseOverOrDragging() ? accent.brighter (0.3f) : col::text);
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

juce::Label* HittLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (12.5f));
    l->setColour (juce::Label::textColourId, col::dim);
    l->setColour (juce::Label::outlineWhenEditingColourId, col::gold);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void HittLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    auto accent = b.findColour (juce::TextButton::buttonOnColourId);
    auto fill = on ? accent : base;
    if (over) fill = fill.brighter (0.12f);
    if (down) fill = fill.darker (0.15f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? accent.brighter (0.3f) : col::edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void HittLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 1);
}

juce::Font HittLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (std::min (14.0f, h * 0.5f), true);
}

juce::Rectangle<int> HittLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::AttributedString s; s.append (text, font (13.0f), col::text);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 300.0f);
    const int w = (int) tl.getWidth() + 20, h = (int) tl.getHeight() + 14;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 18, w, h).constrainedWithin (parent);
}

void HittLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (col::panel2); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::gold.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    juce::AttributedString s; s.append (text, font (13.0f), col::text);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 300.0f);
    tl.draw (g, r.reduced (10.0f, 7.0f));
}
} // namespace hitt::ui
