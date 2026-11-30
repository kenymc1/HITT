#include "Widgets.h"
#include "PluginProcessor.h"

namespace hitt::ui
{
const ParamDef& def (const std::string& id)
{
    for (const auto& d : paramDefs()) if (d.id == id) return d;
    jassertfalse;
    return paramDefs().front();
}

void drawGhost (juce::Graphics& g, const GhostHistory& h, int m, juce::Rectangle<float> r, int samples, float fillAlpha, float lineAlpha)
{
    samples = std::min (samples, GhostHistory::size);
    const bool hang = GhostHistory::hangs (m);
    juce::Path line;
    for (int i = 0; i < samples; ++i)
    {
        const float v = juce::jlimit (0.0f, 1.0f, h.get (m, samples - 1 - i));
        const float x = r.getX() + r.getWidth() * (float) i / (float) (samples - 1);
        const float y = hang ? r.getY() + r.getHeight() * 0.85f * v : r.getBottom() - r.getHeight() * 0.9f * v;
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    auto fill = line;
    const float base = hang ? r.getY() : r.getBottom();
    fill.lineTo (r.getRight(), base); fill.lineTo (r.getX(), base); fill.closeSubPath();
    const auto c = col::module (m);
    g.setColour (c.withAlpha (fillAlpha));
    g.fillPath (fill);
    g.setColour (c.interpolatedWith (juce::Colours::white, 0.2f).withAlpha (lineAlpha));
    g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

static juce::String shortName (const ParamDef& d)
{
    if (d.module < 0) return d.name;
    const auto n = juce::String (d.name);
    return n.fromFirstOccurrenceOf (" ", false, false);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent, bool small,
            juce::String titleOverride, float tSize)
    : isSmall (small), titleSize (tSize)
{
    const auto& d = def (paramId);
    title = titleOverride.isNotEmpty() ? titleOverride : shortName (d).toUpperCase();
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setTooltip (d.tip);
    slider.setDoubleClickReturnValue (true, d.def);
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (16);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (titleSize > 0.0f ? titleSize : (isSmall ? 11.0f : 12.0f), true));
    g.drawFittedText (title, getLocalBounds().removeFromTop (16), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
ModeSelector::ModeSelector (juce::AudioProcessorValueTreeState& s, const std::string& paramId, juce::Colour accent, int cols)
    : columns (std::max (1, cols))
{
    const auto& d = def (paramId);
    auto* param = s.getParameter (paramId);
    for (int i = 0; i < (int) d.choices.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (d.choices[(size_t) i]));
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, accent);
        b->setTooltip (modeTip (d.module, i));
        b->onClick = [this, i] { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        const int idx = juce::roundToInt (v);
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == idx, juce::dontSendNotification);
    });
    attachment->sendInitialUpdate();
}

void ModeSelector::resized()
{
    auto r = getLocalBounds();
    const int rows = rowsNeeded();
    const int h = std::min (28, r.getHeight() / std::max (1, rows));
    const int w = r.getWidth() / columns;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (juce::Rectangle<int> (r.getX() + (i % columns) * w, r.getY() + (i / columns) * h, w, h).reduced (2, 2));
}

//==============================================================================
void PowerButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float d = std::min (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (d, d);
    const bool on = getToggleState();
    g.setColour (on ? accent.withAlpha (0.25f) : col::panel);
    g.fillEllipse (c);
    g.setColour (on ? accent : (over ? col::text : col::dim));
    juce::Path p;
    const float rr = d * 0.28f;
    p.addCentredArc (c.getCentreX(), c.getCentreY(), rr, rr, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawLine (c.getCentreX(), c.getCentreY() - rr - 1.5f, c.getCentreX(), c.getCentreY() - 1.0f, 1.8f);
}

//==============================================================================
void LockButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    const auto c = on ? col::gold : (over ? col::text : col::dim.withAlpha (0.55f));
    auto body = juce::Rectangle<float> (r.getX(), r.getCentreY() - 1.0f, r.getWidth(), r.getHeight() * 0.5f + 1.0f);
    g.setColour (c);
    g.fillRoundedRectangle (body, 1.5f);
    juce::Path shackle;
    const float sw = body.getWidth() * 0.62f, sx = body.getCentreX() - sw * 0.5f, top = r.getY() + 0.8f;
    shackle.startNewSubPath (sx, body.getY());
    shackle.lineTo (sx, top + sw * 0.5f);
    shackle.addCentredArc (body.getCentreX(), top + sw * 0.5f, sw * 0.5f, sw * 0.5f, 0.0f, -juce::MathConstants<float>::halfPi,
                           juce::MathConstants<float>::halfPi);
    if (on) shackle.lineTo (sx + sw, body.getY());
    else    shackle.lineTo (sx + sw, top + sw * 0.5f + 1.5f);
    g.strokePath (shackle, juce::PathStrokeType (1.4f));
}

//==============================================================================
ModuleTile::ModuleTile (HittAudioProcessor& p, int m, std::function<void (int)> onSelect, const GhostHistory& ghosts)
    : module (m), proc (p), ghost (ghosts), select (std::move (onSelect)), power (col::module (m))
{
    setTooltip (juce::String (moduleBlurb (m)) + " Click to edit it, drag it to change the order.");
    power.setTooltip (def (pid (m, "on")).tip);
    addAndMakeVisible (power);
    powerAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, pid (m, "on"), power);
    power.onStateChange = [this] { repaint(); };
    lock.setTooltip ("Lock: keeps " + juce::String (moduleTitle (m)) + " exactly as it is while you change presets, ROLL or press MAGIC.");
    lock.onClick = [this] { proc.setLocked (module, ! proc.isLocked (module)); refreshLock(); };
    addAndMakeVisible (lock);
    refreshLock();
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModuleTile::refreshLock()
{
    const bool l = proc.isLocked (module);
    if (l != lock.getToggleState()) { lock.setToggleState (l, juce::dontSendNotification); repaint(); }
}

void ModuleTile::setActivity (float a)
{
    const bool show = ghost.anyVisible (module, 120);
    if (show || ghostShown || std::abs (a - activity) > 0.005f) repaint();
    activity = a; ghostShown = show;
}

void ModuleTile::resized()
{
    power.setBounds (getWidth() - 28, 5, 24, 24);
    lock.setBounds (getWidth() - 24, 32, 16, 18);
}

void ModuleTile::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto accent = col::module (module);
    const bool on = power.getToggleState();
    g.setColour (selected ? col::panel2.brighter (0.06f) : col::panel2);
    g.fillRoundedRectangle (r, 8.0f);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (r, 8.0f);
        g.reduceClipRegion (clip);
        drawGhost (g, ghost, module, { 3.0f, 6.0f, (float) getWidth() - 6.0f, (float) getHeight() - 10.0f }, 120, 26.0f / 255.0f, 75.0f / 255.0f);
    }
    g.setColour (selected ? accent : col::edge);
    g.drawRoundedRectangle (r, 8.0f, selected ? 2.0f : 1.0f);

    g.setColour (on ? accent : col::dim.withAlpha (0.6f));
    g.setFont (HittLookAndFeel::font (13.5f, true));
    g.drawFittedText (moduleTitle (module), r.reduced (9, 8).removeFromTop (22).withTrimmedRight (24).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);

    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (11.0f));
    const auto mode = juce::roundToInt (proc.apvts.getRawParameterValue (pid (module, "mode"))->load());
    g.drawText (on ? juce::String (modeNames (module)[(size_t) std::clamp (mode, 0, (int) modeNames (module).size() - 1)]) : "OFF",
                r.reduced (9, 8).withTrimmedTop (22).removeFromTop (16).withTrimmedRight (20), juce::Justification::centredLeft);

    auto bar = r.reduced (10, 0).removeFromBottom (14).withHeight (4.0f);
    g.setColour (col::edge);
    g.fillRoundedRectangle (bar, 2.0f);
    g.setColour (accent.withAlpha (on ? 0.9f : 0.3f));
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, activity * 2.5f)), 2.0f);

    if (dragging) { g.setColour (accent.withAlpha (0.12f)); g.fillRoundedRectangle (r, 8.0f); }
}

void ModuleTile::mouseDown (const juce::MouseEvent&) { if (select) select (module); }

void ModuleTile::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() > 5)
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragging = true; repaint();
            c->startDragging (module, this);
        }
}

void ModuleTile::mouseUp (const juce::MouseEvent&) { dragging = false; repaint(); }

//==============================================================================
ChainStrip::ChainStrip (HittAudioProcessor& p, std::function<void (int)> onSelect, const GhostHistory& ghosts) : proc (p)
{
    for (int m = 0; m < kNumModules; ++m)
    {
        tiles[(size_t) m] = std::make_unique<ModuleTile> (p, m, onSelect, ghosts);
        addAndMakeVisible (*tiles[(size_t) m]);
    }
    refresh();
}

void ChainStrip::refresh()
{
    shownOrder = proc.getOrder();
    resized();
    repaint();
}

void ChainStrip::setSelected (int m) { for (auto& t : tiles) t->setSelected (t->module == m); }

void ChainStrip::setActivities (const std::array<float, kNumModules>& a)
{
    for (auto& t : tiles) { t->setActivity (a[(size_t) t->module]); t->refreshLock(); }
    if (shownOrder != proc.getOrder()) refresh();
}

void ChainStrip::resized()
{
    const int w = (getWidth() - gap * (kNumModules - 1)) / kNumModules;
    for (int i = 0; i < kNumModules; ++i)
        tiles[(size_t) shownOrder[(size_t) i]]->setBounds (i * (w + gap), 0, w, getHeight());
}

void ChainStrip::paint (juce::Graphics& g)
{
    const int w = (getWidth() - gap * (kNumModules - 1)) / kNumModules;
    g.setColour (col::dim.withAlpha (0.7f));
    for (int i = 0; i < kNumModules - 1; ++i)
    {
        const float x = (float) ((i + 1) * w + i * gap) + gap * 0.5f, y = getHeight() * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (x - 4.0f, y - 5.0f, x - 4.0f, y + 5.0f, x + 5.0f, y);
        g.fillPath (arrow);
    }
}

int ChainStrip::slotForX (int x) const
{
    const int w = (getWidth() - gap * (kNumModules - 1)) / kNumModules;
    return juce::jlimit (0, (int) kNumModules, (x + (w + gap) / 2) / (w + gap));
}

void ChainStrip::paintOverChildren (juce::Graphics& g)
{
    if (insertIndex < 0) return;
    const int w = (getWidth() - gap * (kNumModules - 1)) / kNumModules;
    const float x = insertIndex == 0 ? 2.0f : (float) (insertIndex * w + (insertIndex - 1) * gap) + gap * 0.5f;
    g.setColour (col::gold);
    g.fillRoundedRectangle (x - 2.0f, 0.0f, 4.0f, (float) getHeight(), 2.0f);
}

void ChainStrip::itemDragMove (const SourceDetails& d)
{
    insertIndex = slotForX (d.localPosition.x);
    repaint();
}

void ChainStrip::itemDropped (const SourceDetails& d)
{
    const int m = (int) d.description;
    int target = slotForX (d.localPosition.x);
    insertIndex = -1;
    std::vector<int> o (shownOrder.begin(), shownOrder.end());
    const auto it = std::find (o.begin(), o.end(), m);
    if (it == o.end()) return;
    const int from = (int) std::distance (o.begin(), it);
    o.erase (it);
    if (from < target) --target;
    o.insert (o.begin() + juce::jlimit (0, (int) o.size(), target), m);
    std::array<int, kNumModules> na {};
    std::copy (o.begin(), o.end(), na.begin());
    proc.setOrder (na);
    refresh();
}

//==============================================================================
void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto label = r.removeFromBottom (16);
    auto valueArea = r.removeFromTop (16);
    auto bar = r.withSizeKeepingCentre (26.0f, r.getHeight() - 4.0f);
    const float frac = style == Style::level ? juce::jlimit (0.0f, 1.0f, (value + 60.0f) / 60.0f)
                                             : juce::jlimit (0.0f, 1.0f, value / maxV);
    const int n = 24; const float gap = 1.2f;
    const float seg = (bar.getHeight() - gap * (n - 1)) / n;
    const juce::Colour off (34, 30, 34);
    for (int i = 0; i < n; ++i)
    {
        const float t = ((float) i + 0.5f) / n;          // 0 at the top
        juce::Colour c = off;
        if (style == Style::flash) { if (value > 0.5f) c = colour.interpolatedWith (juce::Colours::white, 0.15f * t); }
        else if (style == Style::gr)
        {
            // blocks light from the top down, like a hardware gain reduction meter
            if (t <= frac)
                c = t < 0.6f ? juce::Colour (255, 200, 60).interpolatedWith (juce::Colour (255, 120, 20), t / 0.6f)
                             : juce::Colour (255, 120, 20).interpolatedWith (juce::Colour (230, 40, 30), (t - 0.6f) / 0.4f);
        }
        else if (1.0f - t <= frac)                       // level rises from the bottom in the module's colour
            c = colour.interpolatedWith (juce::Colours::black, 0.45f * t).interpolatedWith (juce::Colours::white, 0.2f * (1.0f - t));
        g.setColour (c);
        g.fillRoundedRectangle (bar.getX(), bar.getY() + (float) i * (seg + gap), bar.getWidth(), seg, 0.8f);
    }
    g.setColour (col::dim); g.setFont (HittLookAndFeel::font (11.0f, true));
    g.drawText (name, label, juce::Justification::centred);
    g.setColour (juce::Colour (220, 220, 228));
    juce::String txt;
    if (style == Style::flash) txt = value > 0.5f ? "HIT" : "";
    else if (style == Style::gr) txt = "-" + juce::String (value, 1);
    else txt = value <= -59.5f ? juce::String ("-inf") : juce::String (value, 1);
    g.drawText (txt, valueArea, juce::Justification::centred);
}

//==============================================================================
void BandMeters::setValues (const std::array<float, 3>& v)
{
    bool changed = false;
    for (size_t i = 0; i < 3; ++i) if (std::abs (v[i] - values[i]) > 0.05f) { values[i] = v[i]; changed = true; }
    if (changed) repaint();
}

void BandMeters::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto head = r.removeFromTop (18.0f);
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.setColour (col::dim);
    g.drawText ("BANDS", head, juce::Justification::centredLeft);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("gain reduction", head, juce::Justification::centredRight);
    const char* names[] = { "LOW", "MID", "HIGH" };
    const float rowH = r.getHeight() / 3.0f;
    const int n = 16; const float gap = 1.5f;
    for (int b = 0; b < 3; ++b)
    {
        auto row = r.removeFromTop (rowH).reduced (0.0f, 2.0f);
        g.setFont (HittLookAndFeel::font (10.5f, true));
        g.setColour (col::dim);
        g.drawText (names[b], row.removeFromLeft (36.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colour (220, 220, 228));
        g.setFont (HittLookAndFeel::font (11.0f));
        const float v = values[(size_t) b];
        g.drawText (v > 0.05f ? "-" + juce::String (v, 1) : juce::String ("0.0"), row.removeFromRight (36.0f), juce::Justification::centredRight);
        row.removeFromRight (6.0f);
        const float segW = (row.getWidth() - gap * (n - 1)) / n;
        const float frac = juce::jlimit (0.0f, 1.0f, v / 12.0f);
        for (int i = 0; i < n; ++i)
        {
            const float t = ((float) i + 0.5f) / n;
            g.setColour (t <= frac ? juce::Colour (255, 200, 60).interpolatedWith (juce::Colour (245, 110, 20), t) : juce::Colour (34, 30, 34));
            g.fillRoundedRectangle (row.getX() + (float) i * (segW + gap), row.getY() + 1.0f, segW, row.getHeight() - 2.0f, 1.0f);
        }
    }
}

//==============================================================================
ModulePanel::ModulePanel (HittAudioProcessor& p, int m, const GhostHistory& ghosts)
    : module (m), proc (p), ghost (ghosts), modes (p.apvts, pid (m, "mode"), col::module (m), 2)
{
    const auto accent = col::module (m);
    addAndMakeVisible (modes);
    modeRows = modes.rowsNeeded();
    input = std::make_unique<Knob> (p.apvts, pid (m, "in"), accent.withSaturation (0.3f), true);
    mix = std::make_unique<Knob> (p.apvts, pid (m, "mix"), accent.withSaturation (0.3f), true);
    addAndMakeVisible (*input); addAndMakeVisible (*mix);
    for (const auto& d : paramDefs())
    {
        if (d.module != m || d.kind != ParamDef::Float) continue;
        if (d.id == pid (m, "in") || d.id == pid (m, "mix")) continue;
        addAndMakeVisible (knobs.add (new Knob (p.apvts, d.id, accent)));
    }
    if (m == kComp) meter = std::make_unique<Meter> ("GR dB", accent, 18.0f);
    if (m == kClip) meter = std::make_unique<Meter> ("GR dB", accent, 12.0f);
    if (m == kSub)  meter = std::make_unique<Meter> ("KICK", accent, 1.0f, Meter::Style::flash);
    if (m == kBite) meter = std::make_unique<Meter> ("BITE dB", accent, 0.0f, Meter::Style::level);
    if (m == kVerb) meter = std::make_unique<Meter> ("VERB dB", accent, 0.0f, Meter::Style::level);
    if (meter)
    {
        meter->setTooltip (m == kSub ? "Lights up each time a kick is detected and the sub is triggered."
                         : m == kBite ? "How loud the bursts are that BITE adds on each hit."
                         : m == kVerb ? "How loud the reverb is right now."
                                      : "Gain reduction: how many dB the loudest peaks are being turned down right now.");
        addAndMakeVisible (*meter);
    }
    if (m == kComp)
    {
        bands = std::make_unique<BandMeters>();
        bands->setTooltip ("How much COMP is turning down the low, mid and high bands right now.");
        addAndMakeVisible (*bands);
    }
    if (m == kBite)
    {
        sampleButton = std::make_unique<juce::TextButton> ("LOAD YOUR SAMPLE");
        sampleButton->setTooltip ("Pick a short WAV, AIFF or FLAC file (up to 2 seconds) for BITE to layer on each hit. "
                                  "It switches BITE to Your Sample. The file is remembered with your session.");
        sampleButton->onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Pick a sample for BITE", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const auto err = proc.loadBiteSample (f);
                if (err.isNotEmpty())
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "BITE", err);
                else if (auto* mp = proc.apvts.getParameter (pid (kBite, "mode")))
                {
                    mp->beginChangeGesture();
                    mp->setValueNotifyingHost (mp->convertTo0to1 (7.0f));
                    mp->endChangeGesture();
                }
                updateMeter();
            });
        };
        addAndMakeVisible (*sampleButton);
    }
}

void ModulePanel::updateMeter()
{
    auto& mod = proc.getEngine().getSlot (module).getModule();
    if (meter) meter->setValue (mod.meterDb.load());
    if (bands)
        if (auto* c = dynamic_cast<CompModule*> (&mod))
            bands->setValues ({ c->bandGr[0].load(), c->bandGr[1].load(), c->bandGr[2].load() });
    if (sampleButton)
    {
        const auto name = proc.getBiteSampleName();
        if (name != shownSample)
        {
            shownSample = name;
            sampleButton->setButtonText (name.isEmpty() ? "LOAD YOUR SAMPLE" : "SAMPLE: " + name.toUpperCase());
        }
    }
    const bool show = ghost.anyVisible (module, 66);
    if (show || ghostShown) repaint (0, 0, getWidth(), getHeight());
    ghostShown = show;
}

void ModulePanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRoundedRectangle (r, 10.0f);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (r.reduced (1.0f), 10.0f);
        g.reduceClipRegion (clip);
        drawGhost (g, ghost, module, { 4.0f, 2.0f, r.getWidth() - 8.0f, r.getHeight() - 20.0f }, 66, 14.0f / 255.0f, 46.0f / 255.0f);
    }
    g.setColour (col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    auto left = getLocalBounds().reduced (18, 14).removeFromLeft (leftW);
    g.setColour (col::module (module));
    g.setFont (HittLookAndFeel::font (24.0f, true));
    g.drawText (moduleTitle (module), left.removeFromTop (30), juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (12.5f));
    g.drawFittedText (moduleBlurb (module), left.removeFromTop (48), juce::Justification::topLeft, 3);
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.drawText (module == kBite ? "SOURCE" : (module == kVerb ? "SPACE" : "CHARACTER"), left.removeFromTop (18), juce::Justification::centredLeft);

    // divider lines around the main knob area
    g.setColour (col::edge);
    const float x1 = (float) (18 + leftW + 10);
    const float x2 = (float) getWidth() - (meter ? 18.0f + 58.0f + 6.0f : 18.0f) - 88.0f;
    g.drawLine (x1, 24, x1, (float) getHeight() - 24, 1.0f);
    g.drawLine (x2, 24, x2, (float) getHeight() - 24, 1.0f);
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    auto left = r.removeFromLeft (leftW);
    left.removeFromTop (30 + 48 + 18);
    modes.setBounds (left.removeFromTop (28 * modeRows).withTrimmedLeft (-2).withTrimmedRight (-2));
    left.removeFromTop (10);
    if (bands) bands->setBounds (left.removeFromTop (std::min (left.getHeight(), 78)));
    if (sampleButton) sampleButton->setBounds (left.removeFromTop (28).reduced (0, 2));
    r.removeFromLeft (20);

    if (meter) { meter->setBounds (r.removeFromRight (58).reduced (0, 6)); r.removeFromRight (6); }
    auto side = r.removeFromRight (88);
    input->setBounds (side.removeFromTop (side.getHeight() / 2).withSizeKeepingCentre (80, 112));
    mix->setBounds (side.withSizeKeepingCentre (80, 112));

    r.reduce (6, 0);
    const int n = knobs.size();
    const int rows = n > 4 ? 2 : 1;
    const int perRow = (n + rows - 1) / rows;
    const int cellW = r.getWidth() / std::max (1, perRow);
    const int cellH = rows == 1 ? std::min (r.getHeight(), 150) : r.getHeight() / 2;
    auto area = r.withSizeKeepingCentre (r.getWidth(), cellH * rows);
    for (int i = 0; i < n; ++i)
    {
        const int row = i / perRow, colI = i % perRow;
        const int inRow = std::min (perRow, n - row * perRow);
        const int offset = (r.getWidth() - inRow * cellW) / 2;
        juce::Rectangle<int> cell (area.getX() + offset + colI * cellW, area.getY() + row * cellH, cellW, cellH);
        knobs[i]->setBounds (cell.withSizeKeepingCentre (std::min (cellW - 6, rows == 1 ? 104 : 96), cellH - 6));
    }
}

} // namespace hitt::ui
