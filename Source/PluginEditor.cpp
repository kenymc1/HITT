#include "PluginEditor.h"

using namespace hitt;
using namespace hitt::ui;

static const juce::String defaultHint = "Hover over any control to see what it does. Click a module to edit it, drag it to change the order. "
                                        "The lock keeps a module as it is while you browse presets.";
static const juce::String simpleHint = "SIMPLE: each big knob moves several modules at once. Tap FULL any time to fine tune them, "
                                       "nothing you set here is lost.";

HittAudioProcessorEditor::HittAudioProcessorEditor (HittAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), topDisplay (p), browser (p), presetBar (p, browser),
      chain (p, [this] (int m) { selectModule (m); }, ghosts), master (p),
      simplePage (p)
{
    setLookAndFeel (&lnf);
    tooltipWindow.setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setSize (designW, designH);
    content.addMouseListener (this, true);

    // phase mode
    for (auto* b : { &zeroLatency, &linearPhase })
    {
        b->setColour (juce::TextButton::buttonOnColourId, col::gold);
        b->setTooltip (def ("quality").tip);
        content.addAndMakeVisible (*b);
    }
    qualityAttach = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("quality"), [this] (float v)
    {
        zeroLatency.setToggleState (v < 0.5f, juce::dontSendNotification);
        linearPhase.setToggleState (v >= 0.5f, juce::dontSendNotification);
    });
    qualityAttach->sendInitialUpdate();
    zeroLatency.onClick = [this] { qualityAttach->setValueAsCompleteGesture (0.0f); };
    linearPhase.onClick = [this] { qualityAttach->setValueAsCompleteGesture (1.0f); };

    calButton.setTooltip ("Auto Cal: press it, then play 5 seconds of your beat. HITT sets the Input so the modules hit "
                          "their sweet spot, and the Output so the result is as loud as what came in.");
    calButton.setColour (juce::TextButton::buttonOnColourId, col::module (kAir));
    calButton.onClick = [this]
    {
        const auto st = proc.getCalState();
        if (st == HittAudioProcessor::CalState::waiting || st == HittAudioProcessor::CalState::listening)
        { proc.cancelCalibration(); showMessage ("Auto Cal cancelled."); }
        else proc.startCalibration();
    };
    magicButton.setTooltip ("MAGIC: builds a fresh set of settings across all nine modules, tuned to the audio playing "
                            "right now. Locked modules stay as they are. Press again for another idea, or UNDO to go back.");
    magicButton.setColour (juce::TextButton::buttonColourId, col::gold.withAlpha (0.18f));
    magicButton.setColour (juce::TextButton::textColourOffId, col::gold);
    magicButton.onClick = [this]
    {
        const bool heard = proc.getEngine().analysis.hasSignal.load();
        proc.runMagic();
        showMessage (heard ? "MAGIC built new settings from your audio. Press again for another take, or UNDO."
                           : "MAGIC built new settings. Play audio while you press it for results tuned to your beat.");
    };
    for (auto* b : { &calButton, &magicButton }) content.addAndMakeVisible (*b);

    intensityKnob = std::make_unique<Knob> (p.apvts, "intensity", col::gold, true, "INTENSITY");
    inKnob = std::make_unique<Knob> (p.apvts, "in_gain", col::gold.withSaturation (0.25f), true);
    outKnob = std::make_unique<Knob> (p.apvts, "out_gain", col::gold.withSaturation (0.25f), true);
    for (auto* k : { intensityKnob.get(), inKnob.get(), outKnob.get() })
    {
        k->enableMidi (p);
        k->onMessage = [this] (const juce::String& t) { showMessage (t); };
        content.addAndMakeVisible (*k);
    }
    shownLearnCount = p.learnCount();

    content.addAndMakeVisible (topDisplay);
    content.addAndMakeVisible (presetBar);
    content.addAndMakeVisible (chain);
    for (int m = 0; m < kNumModules; ++m)
    {
        auto* pnl = panels.add (new ModulePanel (p, m, ghosts));
        pnl->onMessage = [this] (const juce::String& t) { showMessage (t); };
        content.addChildComponent (pnl);
    }
    content.addAndMakeVisible (master);
    master.onMessage = [this] (const juce::String& t) { showMessage (t); };
    content.addChildComponent (simplePage);
    simplePage.onShowFull = [this] { setSimpleView (false); };
    simplePage.onMessage = [this] (const juce::String& t) { showMessage (t); };
    simpleViewButton.setColour (juce::TextButton::buttonColourId, col::gold.withAlpha (0.18f));
    simpleViewButton.setColour (juce::TextButton::textColourOffId, col::gold);
    simpleViewButton.setTooltip ("SIMPLE: five big knobs, each one moves several modules at once. Your settings here stay as they are.");
    simpleViewButton.onClick = [this] { setSimpleView (true); };
    content.addChildComponent (simpleViewButton);
    content.addChildComponent (browser);

    // the HITT logo opens About: the version, and how to use HITT with a MIDI controller
    logoHotspot.setTooltip ("About HITT: the version, and how to use HITT with a MIDI controller.");
    logoHotspot.onClick = [this] { if (about != nullptr) about->show(); };
    content.addAndMakeVisible (logoHotspot);
    about = std::make_unique<mcea::AboutSplash> (makeAboutInfo());
    content.addChildComponent (*about);
    presetBar.onMessage = [this] (const juce::String& t) { showMessage (t); };
    browser.onMessage = [this] (const juce::String& t) { showMessage (t); };

    selectModule ((int) p.apvts.state.getProperty ("uiModule", 0));
    setSimpleView (p.isSimpleView());

    const int w = juce::jlimit (designW * 6 / 10, designW * 2, (int) p.apvts.state.getProperty ("uiWidth", designW));
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    setSize (w, w * designH / designW);
    sizeReady = true;
    startTimerHz (30);
}

HittAudioProcessorEditor::~HittAudioProcessorEditor()
{
    stopTimer();
    content.removeMouseListener (this);
    tooltipWindow.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void HittAudioProcessorEditor::selectModule (int m)
{
    selected = juce::jlimit (0, kNumModules - 1, m);
    for (auto* pnl : panels) pnl->setVisible (! proc.isSimpleView() && pnl->module == selected);
    chain.setSelected (selected);
    proc.apvts.state.setProperty ("uiModule", selected, nullptr);
}

void HittAudioProcessorEditor::setSimpleView (bool simple)
{
    proc.setSimpleView (simple);
    simplePage.setVisible (simple);
    simpleViewButton.setVisible (! simple);
    chain.setVisible (! simple);
    master.setVisible (! simple);
    for (auto* pnl : panels) pnl->setVisible (! simple && pnl->module == selected);
    topDisplay.setSimple (simple);
    content.repaint();
}

void HittAudioProcessorEditor::showMessage (const juce::String& text, double seconds)
{
    statusText = text;
    statusUntil = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    content.repaint();
}

void HittAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

void HittAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) designW;
    content.setTransform (juce::AffineTransform::scale (scale));
    if (sizeReady) proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);

    // layout in design coordinates
    zeroLatency.setBounds (331, 22, 110, 30);
    linearPhase.setBounds (447, 22, 110, 30);
    calButton.setBounds (580, 22, 112, 30);
    magicButton.setBounds (700, 22, 90, 30);
    intensityKnob->setBounds (802, 4, 66, 70);
    inKnob->setBounds (870, 4, 62, 70);
    outKnob->setBounds (933, 4, 62, 70);
    presetBar.setBounds (PresetBar::barX, PresetBar::barY, PresetBar::barW, PresetBar::barH);
    topDisplay.setBounds (18, 116, (int) TopDisplay::width, (int) TopDisplay::height);
    chain.setBounds (16, 260, designW - 32, 70);
    for (auto* pnl : panels) pnl->setBounds (16, 338, 772, 360);
    master.setBounds (796, 338, 188, 360);
    simplePage.setBounds (SimplePage::pageX, SimplePage::pageY, SimplePage::pageW, SimplePage::pageH);
    simpleViewButton.setBounds (PresetBar::barX + 784, PresetBar::barY, 68, PresetBar::barH);
    browser.setBounds (0, 0, designW, designH);
    logoHotspot.setBounds (10, 4, 300, 64);
    if (about != nullptr) about->setBounds (0, 0, designW, designH);
}

mcea::AboutInfo HittAudioProcessorEditor::makeAboutInfo()
{
    using W = HittLookAndFeel::Weight;
    mcea::AboutInfo i;
    i.name = "HITT";
    i.version = JucePlugin_VersionString;
    // the logo as it sits at the top left (the word and DRUM FX PROCESSOR), centred in the card
    i.drawLogo = [this] (juce::Graphics& g, juce::Rectangle<float> box)
    {
        const juce::Rectangle<float> logo (12.0f, 8.0f, 296.0f, 44.0f);
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::translation (box.getCentreX() - logo.getCentreX(), box.getCentreY() - logo.getCentreY()));
        content.paintLogo (g);
    };
    juce::StringArray eight;
    for (size_t k = 0; k < 8 && k < paramDefs().size(); ++k) eight.add (paramDefs()[k].name);
    i.tips = mcea::standardMidiTips ("HITT", eight,
        "Right-click any control and pick MIDI Learn, then turn a knob, fader or button on your controller.",
        "Right-click a control and pick Forget MIDI to let go of its knob.");
    auto& s = i.style;
    s.card = col::panel; s.edge = col::edge.brighter (0.25f);
    s.ink = col::text; s.label = col::text.withAlpha (0.72f); s.muted = col::dim;
    s.heading = col::gold; s.accentLo = juce::Colour (214, 120, 0); s.accentHi = juce::Colour (255, 222, 110);
    s.font = [] (mcea::AboutWeight w, float size, float tracking)
    {
        const W hw = w == mcea::AboutWeight::regular ? W::regular : w == mcea::AboutWeight::medium ? W::medium
                   : w == mcea::AboutWeight::bold ? W::bold : W::extraBold;
        return HittLookAndFeel::inter (hw, size, tracking);
    };
    // the McEastlandAudio badge from the bottom of the window, moved into the card
    s.drawCompanyLogo = [this] (juce::Graphics& g, float cx, float cy)
    {
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::translation (cx - designW * 0.5f, cy - 756.0f));
        content.paintBadge (g);
    };
    return i;
}

void HittAudioProcessorEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    paintLogo (g);
    g.setColour (col::edge);
    g.drawHorizontalLine (76, 16.0f, (float) getWidth() - 16.0f);

    // info bar
    auto bar = juce::Rectangle<int> (16, infoY, getWidth() - 32, 28);
    g.setColour (col::panel); g.fillRoundedRectangle (bar.toFloat(), 6.0f);
    const bool status = juce::Time::getMillisecondCounterHiRes() < owner.statusUntil;
    g.setColour (status ? col::gold : col::text.withAlpha (0.85f));
    g.setFont (HittLookAndFeel::font (12.5f));
    const auto& text = status ? owner.statusText : (owner.hoverText.isNotEmpty() ? owner.hoverText
                                                         : (owner.proc.isSimpleView() ? simpleHint : defaultHint));
    g.drawFittedText (text, bar.reduced (12, 2), juce::Justification::centredLeft, 2);

    paintBadge (g);
}

void HittAudioProcessorEditor::Content::paintBadge (juce::Graphics& g)
{
    // the McEastlandAudio logo (style C), centred at the bottom: McEastland bold in gold, Audio light,
    // one word, with one-colour level bars on each side that shrink outward
    using W = HittLookAndFeel::Weight;
    const float cx = (float) getWidth() * 0.5f, cy = 756.0f, h = 9.5f;
    const auto fb = HittLookAndFeel::inter (W::extraBold, h * 1.38f), fl = HittLookAndFeel::inter (W::light, h * 1.38f);
    const float w1 = juce::GlyphArrangement::getStringWidth (fb, "McEastland");
    const float w2 = juce::GlyphArrangement::getStringWidth (fl, "Audio");
    const float tw = w1 + w2, x = cx - tw * 0.5f;
    const float base = cy + fb.getAscent() * 0.36f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (255, 228, 140), 0.0f, cy - 6.0f, juce::Colour (225, 140, 10), 0.0f, cy + 6.0f, false));
    g.setFont (fb);
    g.drawSingleLineText ("McEastland", juce::roundToInt (x), juce::roundToInt (base));
    g.setColour (juce::Colour (196, 196, 206));
    g.setFont (fl);
    g.drawSingleLineText ("Audio", juce::roundToInt (x + w1), juce::roundToInt (base));

    static const float heights[] = { 1.0f, 0.8f, 0.66f, 0.92f, 0.55f, 0.7f, 0.42f };   // nearest the word first
    const float bw = h * 0.22f, gap = h * 0.2f, pad = h * 0.55f, mh = h * 1.15f;
    const juce::Colour bright (255, 214, 110), deep (150, 88, 6);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 7; ++i)
        {
            const float hh = heights[i] * mh * (1.0f - 0.06f * (float) i);
            const float xc = side < 0 ? cx - tw * 0.5f - pad - (float) i * (bw + gap) - bw * 0.5f
                                      : cx + tw * 0.5f + pad + (float) i * (bw + gap) + bw * 0.5f;
            const float fade = 1.0f - 0.1f * (float) i;
            juce::ColourGradient gr (deep.withMultipliedAlpha (fade), xc, cy - mh * 0.5f, deep.withMultipliedAlpha (fade), xc, cy + mh * 0.5f, false);
            gr.addColour (0.5, bright.withMultipliedAlpha (fade));
            g.setGradientFill (gr);
            g.fillRect (xc - bw * 0.5f, cy - hh * 0.5f, bw, hh);
        }
}

void HittAudioProcessorEditor::Content::paintLogo (juce::Graphics& g)
{
    using W = HittLookAndFeel::Weight;
    const juce::Colour bg (15, 15, 18);

    // HITT in gold, leaning forward, with a soft glow
    const auto f = HittLookAndFeel::inter (W::displayBlack, 40.0f);
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, "HITT", 18.0f, 12.0f + f.getAscent());
    juce::Path word;
    ga.createPath (word);
    const auto bounds = word.getBounds();
    const float top = bounds.getY(), bot = bounds.getBottom();
    word.applyTransform (juce::AffineTransform::shear (-0.14f, 0.0f).translated (0.14f * 12.0f, 0.0f));
    juce::DropShadow (juce::Colour (245, 150, 0).withAlpha (0.45f), 16, {}).drawForPath (g, word);
    juce::ColourGradient gold (juce::Colour (255, 222, 110), 0.0f, top, juce::Colour (214, 120, 0), 0.0f, bot, false);
    g.setGradientFill (gold);
    g.fillPath (word);

    // a drum hit cut through the letters
    const float mid = (top + bot) * 0.5f;
    const float pts[][2] = { { 12, 0 }, { 38, 0 }, { 44, 0 }, { 50, -17 }, { 57, 15 }, { 63, -8 }, { 68, 5 }, { 73, -1 }, { 78, 0 }, { 122, 0 } };
    juce::Path spike;
    for (int i = 0; i < 10; ++i)
        if (i == 0) spike.startNewSubPath (pts[i][0], mid + pts[i][1]); else spike.lineTo (pts[i][0], mid + pts[i][1]);
    g.setColour (bg);
    g.strokePath (spike, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path lit;
    juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (lit, spike);
    juce::DropShadow (juce::Colour (255, 228, 160).withAlpha (0.9f), 6, {}).drawForPath (g, lit);
    g.setColour (juce::Colour (255, 248, 220));
    g.fillPath (lit);

    // DRUM FX PROCESSOR and a gold rule
    auto spaced = [&g] (const juce::String& text, float x, float y, const juce::Font& fnt, float tracking)
    {
        g.setFont (fnt);
        for (auto ch : text)
        {
            const juce::String s = juce::String::charToString (ch);
            g.drawSingleLineText (s, juce::roundToInt (x), juce::roundToInt (y + fnt.getAscent()));
            x += juce::GlyphArrangement::getStringWidth (fnt, s) + tracking;
        }
        return x;
    };
    // DRUM FX PROCESSOR over a gold rule
    g.setColour (juce::Colour (236, 236, 240));
    const float tagEnd = spaced ("DRUM FX PROCESSOR", 136.0f, 24.0f, HittLookAndFeel::inter (W::bold, 11.0f), 1.8f);
    const float ruleW = std::max (150.0f, tagEnd - 136.0f);
    g.setColour (juce::Colour (70, 60, 40));  g.fillRect (136.0f, 43.5f, ruleW, 1.0f);
    g.setColour (col::gold);                  g.fillRect (136.0f, 43.5f, 64.0f, 1.0f);
    juce::Path diamond;
    diamond.addQuadrilateral (203.0f, 41.0f, 206.0f, 44.0f, 203.0f, 47.0f, 200.0f, 44.0f);
    g.fillPath (diamond);
}

void HittAudioProcessorEditor::mouseEnter (const juce::MouseEvent& e)
{
    juce::String tip;
    for (auto* c = e.eventComponent; c != nullptr && c != &content; c = c->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (c))
            if ((tip = tc->getTooltip()).isNotEmpty()) break;
    if (tip != hoverText) { hoverText = tip; content.repaint (0, infoY - 4, designW, 40); }
}

void HittAudioProcessorEditor::mouseExit (const juce::MouseEvent& e)
{
    if (e.eventComponent == &content || ! content.isMouseOverOrDragging (true))
    { hoverText = {}; content.repaint (0, infoY - 4, designW, 40); }
}

void HittAudioProcessorEditor::timerCallback()
{
    auto& eng = proc.getEngine();
    std::array<float, kNumModules> act {};
    float total = 0.0f;
    for (int m = 0; m < kNumModules; ++m)
    {
        act[(size_t) m] = eng.getSlot (m).activity.load();
        total += act[(size_t) m];
    }
    juce::ignoreUnused (total);
    std::array<float, kNumModules> level {}, ghost {};
    for (int m = 0; m < kNumModules; ++m)
    {
        level[(size_t) m] = juce::jlimit (0.0f, 1.0f, act[(size_t) m] * 2.5f);
        ghost[(size_t) m] = GhostHistory::hangs (m) ? juce::jlimit (0.0f, 1.0f, eng.getSlot (m).getModule().meterDb.load() / 12.0f)
                                                    : level[(size_t) m];
    }
    ghosts.push (ghost);
    topDisplay.update (level);
    chain.setActivities (act);
    for (auto* pnl : panels) if (pnl->isVisible()) pnl->updateMeter();
    master.refreshMoves();
    if (simplePage.isVisible()) simplePage.refresh();
    presetBar.refresh();

    // MIDI learn: say what is waiting, then what was learned
    if (proc.learnCount() != shownLearnCount)
    {
        shownLearnCount = proc.learnCount();
        const auto id = proc.lastLearned();
        if (! id.empty())
            showMessage (juce::String (def (id).name) + " now follows your controller's " + proc.midiLabel (id) + ".", 4.0);
    }
    else if (! proc.learningParam().empty())
        showMessage ("MIDI LEARN: move a knob or fader on your controller to take over " + juce::String (def (proc.learningParam()).name)
                     + ". Right-click the knob again to cancel.", 0.5);

    // Auto Cal feedback
    using CS = HittAudioProcessor::CalState;
    const auto st = proc.getCalState();
    switch (st)
    {
        case CS::waiting:   calButton.setButtonText ("PLAY BEAT..."); calButton.setToggleState (true, juce::dontSendNotification); break;
        case CS::listening: calButton.setButtonText ("LISTENING " + juce::String (juce::roundToInt (proc.getCalProgress() * 100)) + "%");
                            calButton.setToggleState (true, juce::dontSendNotification); break;
        case CS::analysing: calButton.setButtonText ("ANALYSING"); break;
        default:            calButton.setButtonText ("AUTO CAL"); calButton.setToggleState (false, juce::dontSendNotification); break;
    }
    if ((int) st != lastCalState)
    {
        if (st == CS::waiting || st == CS::applied || st == CS::failed) showMessage (proc.getCalMessage(), st == CS::waiting ? 30.0 : 8.0);
        lastCalState = (int) st;
    }
    if (statusUntil > 0.0 && juce::Time::getMillisecondCounterHiRes() > statusUntil)
    { statusUntil = 0.0; content.repaint (0, infoY - 4, designW, 40); }
}
