#include "PluginEditor.h"

using namespace hitt;
using namespace hitt::ui;

static const juce::String defaultHint = "Hover over any control to see what it does. Click a module to edit it, drag it to change the order.";

HittAudioProcessorEditor::HittAudioProcessorEditor (HittAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), topDisplay (p),
      chain (p, [this] (int m) { selectModule (m); }, ghosts)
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
    magicButton.setTooltip ("MAGIC: builds a fresh set of settings across all six modules, tuned to the audio playing "
                            "right now. Press again for another idea, or UNDO to go back.");
    magicButton.setColour (juce::TextButton::buttonColourId, col::gold.withAlpha (0.18f));
    magicButton.setColour (juce::TextButton::textColourOffId, col::gold);
    magicButton.onClick = [this]
    {
        const bool heard = proc.getEngine().analysis.hasSignal.load();
        proc.runMagic();
        showMessage (heard ? "MAGIC built new settings from your audio. Press again for another take, or UNDO."
                           : "MAGIC built new settings. Play audio while you press it for results tuned to your beat.");
    };
    undoButton.setTooltip ("Puts back the settings you had before the last MAGIC.");
    undoButton.onClick = [this] { proc.undoMagic(); showMessage ("Settings from before MAGIC restored."); };
    for (auto* b : { &calButton, &magicButton, &undoButton }) content.addAndMakeVisible (*b);

    inKnob = std::make_unique<Knob> (p.apvts, "in_gain", col::gold, true);
    outKnob = std::make_unique<Knob> (p.apvts, "out_gain", col::gold, true);
    content.addAndMakeVisible (*inKnob);
    content.addAndMakeVisible (*outKnob);

    content.addAndMakeVisible (topDisplay);
    content.addAndMakeVisible (chain);
    for (int m = 0; m < kNumModules; ++m)
        content.addChildComponent (panels.add (new ModulePanel (p, m, ghosts)));

    selectModule ((int) p.apvts.state.getProperty ("uiModule", 0));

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
    for (auto* pnl : panels) pnl->setVisible (pnl->module == selected);
    chain.setSelected (selected);
    proc.apvts.state.setProperty ("uiModule", selected, nullptr);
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
    zeroLatency.setBounds (330, 22, 112, 30);
    linearPhase.setBounds (446, 22, 112, 30);
    calButton.setBounds (580, 22, 112, 30);
    magicButton.setBounds (700, 22, 92, 30);
    undoButton.setBounds (796, 22, 58, 30);
    inKnob->setBounds (868, 4, 62, 70);
    outKnob->setBounds (932, 4, 62, 70);
    topDisplay.setBounds (juce::Rectangle<float> (TopDisplay::originX, TopDisplay::originY, TopDisplay::width, TopDisplay::height).toNearestInt());
    chain.setBounds (16, 232, designW - 32, 70);
    for (auto* pnl : panels) pnl->setBounds (16, 310, designW - 32, 300);
}

void HittAudioProcessorEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    paintLogo (g);
    g.setColour (col::edge);
    g.drawHorizontalLine (76, 16.0f, (float) getWidth() - 16.0f);

    // info bar
    auto bar = juce::Rectangle<int> (16, 624, getWidth() - 32, 28);
    g.setColour (col::panel); g.fillRoundedRectangle (bar.toFloat(), 6.0f);
    const bool status = juce::Time::getMillisecondCounterHiRes() < owner.statusUntil;
    g.setColour (status ? col::gold : col::text.withAlpha (0.85f));
    g.setFont (HittLookAndFeel::font (12.5f));
    const auto& text = status ? owner.statusText : (owner.hoverText.isNotEmpty() ? owner.hoverText : defaultHint);
    g.drawFittedText (text, bar.reduced (12, 2), juce::Justification::centredLeft, 2);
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

    // DRUM PROCESSOR, a gold rule, and McEASTLAND MEDIA GROUP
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
    g.setColour (juce::Colour (236, 236, 240));
    spaced ("DRUM PROCESSOR", 136.0f, 17.0f, HittLookAndFeel::inter (W::bold, 10.5f), 1.6f);

    g.setColour (juce::Colour (70, 60, 40));  g.fillRect (136.0f, 35.5f, 180.0f, 1.0f);
    g.setColour (col::gold);                  g.fillRect (136.0f, 35.5f, 60.0f, 1.0f);
    juce::Path diamond;
    diamond.addQuadrilateral (199.0f, 33.0f, 202.0f, 36.0f, 199.0f, 39.0f, 196.0f, 36.0f);
    g.fillPath (diamond);

    g.setGradientFill (juce::ColourGradient (juce::Colour (255, 228, 140), 0.0f, 44.0f, juce::Colour (225, 140, 10), 0.0f, 56.0f, false));
    const float x = spaced ("McEASTLAND", 136.0f, 43.0f, HittLookAndFeel::inter (W::extraBold, 10.5f), 1.3f);
    g.setColour (juce::Colour (170, 170, 182));
    spaced ("MEDIA GROUP", x + 5.0f, 43.0f, HittLookAndFeel::inter (W::medium, 10.5f), 1.3f);
}

void HittAudioProcessorEditor::mouseEnter (const juce::MouseEvent& e)
{
    juce::String tip;
    for (auto* c = e.eventComponent; c != nullptr && c != &content; c = c->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (c))
            if ((tip = tc->getTooltip()).isNotEmpty()) break;
    if (tip != hoverText) { hoverText = tip; content.repaint (0, 620, designW, 40); }
}

void HittAudioProcessorEditor::mouseExit (const juce::MouseEvent& e)
{
    if (e.eventComponent == &content || ! content.isMouseOverOrDragging (true))
    { hoverText = {}; content.repaint (0, 620, designW, 40); }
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
    undoButton.setEnabled (proc.canUndoMagic());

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
    { statusUntil = 0.0; content.repaint (0, 620, designW, 40); }
}
