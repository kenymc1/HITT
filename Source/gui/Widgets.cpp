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
    : id (paramId), isSmall (small), titleSize (tSize)
{
    const auto& d = def (paramId);
    title = titleOverride.isNotEmpty() ? titleOverride : shortName (d).toUpperCase();
    baseTip = d.tip;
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

void Knob::enableMove (HittAudioProcessor& p)
{
    if (! HittAudioProcessor::canBeMoved (id)) return;
    proc = &p;
    enableMidi (p);
    refreshMove();
}

void Knob::enableMidi (HittAudioProcessor& p)
{
    midiProc = &p;
    slider.onPopup = [this] { showMenu(); };
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    if (proc == nullptr) return;
    const int k = shownSource >= 0 ? proc->findMove (id) : -1;
    if (k < 0 && ! dropHover) return;

    // the knob's circle, as the look and feel draws it
    const auto layout = slider.getLookAndFeel().getSliderLayout (slider);
    auto b = layout.sliderBounds.translated (slider.getX(), slider.getY()).toFloat().reduced (4.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const auto rot = slider.getRotaryParameters();
    const float a0 = rot.startAngleRadians, a1 = rot.endAngleRadians;
    auto angleAt = [&] (float v) { return a0 + juce::jlimit (0.0f, 1.0f, v) * (a1 - a0); };

    if (dropHover)
    {
        g.setColour (col::gold.withAlpha (0.9f));
        g.drawEllipse (c.x - r - 1.5f, c.y - r - 1.5f, (r + 1.5f) * 2.0f, (r + 1.5f) * 2.0f, 2.0f);
        if (k < 0) return;
    }

    const auto& mv = proc->getMove (k);
    const auto colour = col::moveSource (mv.source);
    const float base = (float) slider.valueToProportionOfLength (slider.getValue());
    const float lo = mv.source == HittAudioProcessor::moveLfo ? base - std::abs (mv.depth) : std::min (base, base + mv.depth);
    const float hi = mv.source == HittAudioProcessor::moveLfo ? base + std::abs (mv.depth) : std::max (base, base + mv.depth);
    const float ringR = r + 0.5f;
    juce::Path range;
    range.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, angleAt (lo), angleAt (hi) + 0.001f, true);
    g.setColour (colour.withAlpha (0.85f));
    g.strokePath (range, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float now = angleAt (proc->getMovedValue (k));
    const juce::Point<float> dot (c.x + ringR * std::sin (now), c.y - ringR * std::cos (now));
    g.setColour (colour.brighter (0.4f));
    g.fillEllipse (dot.x - 3.2f, dot.y - 3.2f, 6.4f, 6.4f);
    g.setColour (col::bg);
    g.drawEllipse (dot.x - 3.2f, dot.y - 3.2f, 6.4f, 6.4f, 1.0f);
}

void Knob::refreshMove()
{
    if (proc == nullptr) return;
    const int k = proc->findMove (id);
    const int src = k >= 0 ? proc->getMove (k).source : -1;
    const float depth = k >= 0 ? proc->getMove (k).depth : 0.0f;
    const float moved = k >= 0 ? proc->getMovedValue (k) : -1.0f;
    if (src != shownSource || depth != shownDepth)
    {
        shownSource = src; shownDepth = depth;
        slider.setTooltip (src < 0 ? baseTip
                                   : baseTip + " MOVE: " + (src == HittAudioProcessor::moveLfo ? "LFO" : "GROOVE") + ", depth "
                                       + juce::String (juce::roundToInt (depth * 100.0f)) + "%. Right-click to change it or take it off.");
        repaint();
    }
    if (k >= 0 && std::abs (moved - shownMoved) > 0.002f) { shownMoved = moved; repaint(); }
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return proc != nullptr && d.description.isString() && d.description.toString().startsWith ("move:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    if (proc == nullptr) return;
    const int src = d.description.toString().getTrailingIntValue();
    const auto err = proc->assignMove (id, src);
    if (onMessage)
        onMessage (err.isNotEmpty() ? err
                                    : title + " now moves with " + (src == HittAudioProcessor::moveLfo ? "the LFO" : "your GROOVE")
                                        + ". Right-click the knob to set how far it moves, or to take it off.");
    refreshMove();
    repaint();
}

void Knob::showMenu()
{
    if (midiProc == nullptr) return;
    const int k = proc != nullptr ? proc->findMove (id) : -1;
    const int src = k >= 0 ? proc->getMove (k).source : -1;
    const float depth = k >= 0 ? proc->getMove (k).depth : 0.0f;
    juce::PopupMenu m;
    // MIDI learn first, so a controller knob is one click away
    const auto mapped = midiProc->midiLabel (id);
    m.addSectionHeader ("MIDI  " + title);
    if (midiProc->learningParam() == id) m.addItem (6, "Cancel MIDI Learn");
    else m.addItem (4, mapped.isEmpty() ? "MIDI Learn" : "MIDI Learn again");
    if (mapped.isNotEmpty()) m.addItem (5, "Forget MIDI (" + mapped + ")");
    if (proc != nullptr)
    {
        m.addSectionHeader ("MOVE  " + title);
        m.addItem (1, "Move with GROOVE (follows your hits)", true, src == HittAudioProcessor::moveGroove);
        m.addItem (2, "Move with LFO (in time with the song)", true, src == HittAudioProcessor::moveLfo);
    }
    if (k >= 0)
    {
        juce::PopupMenu dm;
        for (int v : { 100, 75, 50, 35, 25, 10, -10, -25, -50, -100 })
            dm.addItem (1000 + v, (v > 0 ? "+" : "") + juce::String (v) + "%", true, std::abs (depth * 100.0f - (float) v) < 0.5f);
        m.addSubMenu ("How far it moves", dm);
        m.addSeparator();
        m.addItem (3, "Take MOVE off this knob");
    }
    juce::Component::SafePointer<Knob> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slider), [safe] (int r)
    {
        if (safe == nullptr || safe->midiProc == nullptr || r == 0) return;
        if (r >= 4 && r <= 6)
        {
            auto& mp = *safe->midiProc;
            if (r == 4)
            {
                mp.startMidiLearn (safe->id);
                if (safe->onMessage) safe->onMessage ("MIDI LEARN: move a knob or fader on your controller to take over " + safe->title + ".");
            }
            else if (r == 5)
            {
                mp.forgetMidi (safe->id);
                if (safe->onMessage) safe->onMessage (safe->title + " no longer follows your controller.");
            }
            else mp.cancelMidiLearn();
            return;
        }
        if (safe->proc == nullptr) return;
        auto& p = *safe->proc;
        if (r == 1 || r == 2)
        {
            const int s = r == 2 ? HittAudioProcessor::moveLfo : HittAudioProcessor::moveGroove;
            const int existing = p.findMove (safe->id);
            const float keep = existing >= 0 ? p.getMove (existing).depth : 0.0f;
            const auto err = p.assignMove (safe->id, s);
            if (err.isEmpty() && existing >= 0) p.setMoveDepth (safe->id, keep);
            if (err.isNotEmpty() && safe->onMessage) safe->onMessage (err);
        }
        else if (r == 3) p.removeMove (safe->id);
        else if (r >= 900) p.setMoveDepth (safe->id, (float) (r - 1000) * 0.01f);
        safe->refreshMove();
        safe->repaint();
    });
}

//==============================================================================
MoveChip::MoveChip (HittAudioProcessor& p, int src) : source (src), proc (p)
{
    setTooltip (src == HittAudioProcessor::moveLfo
                    ? "LFO: a wobble locked to your song's tempo. Drag it onto any knob to make that knob move in time. "
                      "Pick the speed and shape next to it."
                    : "GROOVE: follows your drums. Drag it onto any knob and that knob rises with every hit and falls back in between. "
                      "Right-click to make it tighter or smoother.");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void MoveChip::refresh()
{
    float v = proc.getSourceValue (source);
    if (source == HittAudioProcessor::moveLfo) v = 0.5f * (v + 1.0f);
    if (std::abs (v - shown) > 0.01f) { shown = v; repaint(); }
}

void MoveChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = col::moveSource (source);
    g.setColour (c.withAlpha (dragging ? 0.3f : 0.14f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (c.withAlpha (0.25f + 0.6f * shown));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.4f);
    // a live dot that glows with the source
    const float d = 7.0f;
    const auto dotR = juce::Rectangle<float> (r.getX() + 9.0f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (c.withAlpha (0.25f + 0.75f * shown));
    g.fillEllipse (dotR);
    g.setColour (c.interpolatedWith (juce::Colours::white, 0.25f));
    g.setFont (HittLookAndFeel::font (11.5f, true));
    g.drawText (source == HittAudioProcessor::moveLfo ? "LFO" : "GROOVE", r.withTrimmedLeft (20.0f).withTrimmedRight (6.0f),
                juce::Justification::centred);
}

void MoveChip::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || source != HittAudioProcessor::moveGroove) return;
    auto* param = proc.apvts.getParameter ("move_groove_smooth");
    if (param == nullptr) return;
    const float now = param->convertFrom0to1 (param->getValue());
    juce::PopupMenu m;
    m.addSectionHeader ("GROOVE");
    m.addItem (1, "Tight (snaps back fast)", true, now < 25.0f);
    m.addItem (2, "Medium", true, now >= 25.0f && now < 60.0f);
    m.addItem (3, "Smooth (slow and flowing)", true, now >= 60.0f);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [param] (int r)
    {
        if (r == 0) return;
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (r == 1 ? 10.0f : (r == 2 ? 40.0f : 80.0f)));
        param->endChangeGesture();
    });
}

void MoveChip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || dragging || e.getDistanceFromDragStart() < 4) return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true; repaint();
        c->startDragging (juce::var ("move:" + juce::String (source)), this);
    }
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
    g.drawText ("down / up dB", head, juce::Justification::centredRight);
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
        g.drawText (v > 0.05f ? "-" + juce::String (v, 1) : (v < -0.05f ? "+" + juce::String (-v, 1) : juce::String ("0.0")),
                    row.removeFromRight (36.0f), juce::Justification::centredRight);
        row.removeFromRight (6.0f);
        const float segW = (row.getWidth() - gap * (n - 1)) / n;
        const float frac = juce::jlimit (0.0f, 1.0f, std::abs (v) / 12.0f);
        const bool lifted = v < 0.0f;   // the upward styles raise the quiet parts: green
        for (int i = 0; i < n; ++i)
        {
            const float t = ((float) i + 0.5f) / n;
            const auto on = lifted ? col::groove.interpolatedWith (juce::Colour (150, 240, 120), t)
                                   : juce::Colour (255, 200, 60).interpolatedWith (juce::Colour (245, 110, 20), t);
            g.setColour (t <= frac ? on : juce::Colour (34, 30, 34));
            g.fillRoundedRectangle (row.getX() + (float) i * (segW + gap), row.getY() + 1.0f, segW, row.getHeight() - 2.0f, 1.0f);
        }
    }
}

//==============================================================================
ModulePanel::ModulePanel (HittAudioProcessor& p, int m, const GhostHistory& ghosts)
    : module (m), proc (p), ghost (ghosts), modes (p.apvts, pid (m, "mode"), col::module (m), 2),
      grooveChip (p, HittAudioProcessor::moveGroove), lfoChip (p, HittAudioProcessor::moveLfo)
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
        if (d.id == pid (m, "in") || d.id == pid (m, "mix") || d.id == pid (m, "zone")) continue;
        addAndMakeVisible (knobs.add (new Knob (p.apvts, d.id, accent)));
    }
    auto relay = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    for (auto* k : knobs) { k->enableMove (p); k->onMessage = relay; }
    for (auto* k : { input.get(), mix.get() }) { k->enableMove (p); k->onMessage = relay; }

    // FOCUS
    focus.setSliderStyle (juce::Slider::LinearHorizontal);
    focus.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    focus.setColour (juce::Slider::trackColourId, accent.withAlpha (0.75f));
    focus.setColour (juce::Slider::backgroundColourId, col::edge);
    focus.setColour (juce::Slider::thumbColourId, col::text);
    focus.setTooltip (def (pid (m, "zone")).tip);
    focus.setDoubleClickReturnValue (true, 0.0);
    focus.onValueChange = [this] { repaint (focusArea.expanded (2)); };
    addAndMakeVisible (focus);
    focusAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, pid (m, "zone"), focus);

    // MOVE
    addAndMakeVisible (grooveChip);
    addAndMakeVisible (lfoChip);
    for (auto [box, id] : { std::pair { &lfoRate, "move_lfo_rate" }, { &lfoShape, "move_lfo_shape" } })
    {
        const auto& d = def (id);
        for (int i = 0; i < (int) d.choices.size(); ++i) box->addItem (d.choices[(size_t) i], i + 1);
        box->setTooltip (d.tip);
        box->setColour (juce::ComboBox::backgroundColourId, col::panel2);
        box->setColour (juce::ComboBox::outlineColourId, col::edge);
        box->setColour (juce::ComboBox::textColourId, col::text);
        box->setColour (juce::ComboBox::arrowColourId, col::lfo);
        addAndMakeVisible (*box);
    }
    rateAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "move_lfo_rate", lfoRate);
    shapeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "move_lfo_shape", lfoShape);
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
    for (auto* k : knobs) k->refreshMove();
    input->refreshMove(); mix->refreshMove();
    grooveChip.refresh(); lfoChip.refresh();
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
        drawGhost (g, ghost, module, { 4.0f, 2.0f, r.getWidth() - 8.0f, r.getHeight() - (float) (14 + bottomH + 10) }, 66, 14.0f / 255.0f, 46.0f / 255.0f);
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
    const float bottomY = (float) (getHeight() - 14 - bottomH - 8);
    g.drawLine (x1, 24, x1, bottomY - 8.0f, 1.0f);
    g.drawLine (x2, 24, x2, bottomY - 8.0f, 1.0f);
    g.drawLine (18.0f, bottomY, (float) getWidth() - 18.0f, bottomY, 1.0f);
    g.drawLine ((float) moveArea.getX() - 12.0f, bottomY + 8.0f, (float) moveArea.getX() - 12.0f, (float) getHeight() - 12.0f, 1.0f);

    // FOCUS: where the module works, from the hits to the tails
    const float fv = (float) focus.getValue();
    auto fa = focusArea;
    auto head = fa.removeFromTop (16);
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.setColour (col::text.withAlpha (0.85f));
    g.drawText ("FOCUS", head, juce::Justification::centredLeft);
    g.setColour (std::abs (fv) < 0.5f ? col::dim : col::module (module));
    g.drawText (std::abs (fv) < 0.5f ? juce::String ("WHOLE SOUND")
                                     : (fv < 0 ? "HITS " : "TAILS ") + juce::String (juce::roundToInt (std::abs (fv))) + "%",
                head, juce::Justification::centredRight);
    g.setFont (HittLookAndFeel::font (10.5f, true));
    g.setColour (fv < -0.5f ? col::text : col::dim);
    g.drawText ("HITS", fa.removeFromLeft (36), juce::Justification::centredLeft);
    g.setColour (fv > 0.5f ? col::text : col::dim);
    g.drawText ("TAILS", fa.removeFromRight (40), juce::Justification::centredRight);

    // MOVE
    auto ma = moveArea;
    auto mh = ma.removeFromTop (16);
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.setColour (col::text.withAlpha (0.85f));
    g.drawText ("MOVE", mh, juce::Justification::centredLeft);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.setColour (col::dim);
    g.drawText ("drag onto any knob", mh.withTrimmedLeft (46), juce::Justification::centredLeft);
    g.drawText ("LFO speed and shape", mh, juce::Justification::centredRight);
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced (18, 14);
    auto bottom = r.removeFromBottom (bottomH);
    r.removeFromBottom (16);
    focusArea = bottom.removeFromLeft (300);
    bottom.removeFromLeft (24);
    moveArea = bottom;
    {
        auto fa = focusArea.withTrimmedTop (16);
        focus.setBounds (fa.reduced (40, 0).withSizeKeepingCentre (fa.getWidth() - 80, 26));
        auto ma = moveArea.withTrimmedTop (18);
        grooveChip.setBounds (ma.removeFromLeft (92).withSizeKeepingCentre (92, 26));
        ma.removeFromLeft (6);
        lfoChip.setBounds (ma.removeFromLeft (68).withSizeKeepingCentre (68, 26));
        lfoShape.setBounds (ma.removeFromRight (104).withSizeKeepingCentre (104, 26));
        ma.removeFromRight (6);
        lfoRate.setBounds (ma.removeFromRight (82).withSizeKeepingCentre (82, 26));
    }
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
