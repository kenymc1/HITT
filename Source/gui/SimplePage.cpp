#include "SimplePage.h"
#include "PluginProcessor.h"

namespace hitt::ui
{
using W = HittLookAndFeel::Weight;

const std::vector<MacroInfo>& macroInfos()
{
    static const std::vector<MacroInfo> infos = []
    {
        const auto m = [] (int k) { return col::module (k); };
        const juce::Colour eq = col::gold, focus (200, 200, 210);
        std::vector<MacroInfo> v;
        v.push_back ({ "simple_punch", "PUNCH", m (kPunch), "Snap and attack",
                       { { "PUNCH", m (kPunch) }, { "COMP", m (kComp) }, { "CLIP", m (kClip) } }, { kPunch, kComp, kClip } });
        v.push_back ({ "simple_body", "BODY", m (kSub), "Weight and low end",
                       { { "SUB", m (kSub) }, { "SAT", m (kSat) }, { "PUNCH", m (kPunch) }, { "EQ", eq } }, { kSub, kSat, kPunch } });
        v.push_back ({ "simple_crunch", "CRUNCH", m (kSat), "Grit and drive",
                       { { "SAT", m (kSat) }, { "CLIP", m (kClip) }, { "BITE", m (kBite) }, { "DENSITY", eq } }, { kSat, kClip, kBite } });
        v.push_back ({ "simple_shine", "SHINE", m (kAir), "Top end and sparkle",
                       { { "AIR", m (kAir) }, { "BITE", m (kBite) }, { "EQ", eq } }, { kAir, kBite } });
        v.push_back ({ "simple_space", "SPACE", m (kVerb), "Room and tails",
                       { { "VERB", m (kVerb) }, { "COMP", m (kComp) }, { "FOCUS", focus } }, { kVerb, kComp } });
        return v;
    }();
    return infos;
}

static void spacedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, const juce::Font& f, float tracking,
                        juce::Justification j)
{
    float total = 0.0f;
    for (auto ch : text) total += juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (ch)) + tracking;
    total -= tracking;
    float x = j.testFlags (juce::Justification::horizontallyCentred) ? r.getCentreX() - total * 0.5f
            : j.testFlags (juce::Justification::right) ? r.getRight() - total : r.getX();
    const float base = r.getCentreY() + (f.getAscent() - f.getDescent()) * 0.5f;
    g.setFont (f);
    for (auto ch : text)
    {
        const auto s = juce::String::charToString (ch);
        g.drawSingleLineText (s, juce::roundToInt (x), juce::roundToInt (base));
        x += juce::GlyphArrangement::getStringWidth (f, s) + tracking;
    }
}

//==============================================================================
MorphBar::MorphBar (HittAudioProcessor& p)
    : proc (p),
      attach (*p.apvts.getParameter ("morph"), [this] (float v) { value = juce::jlimit (0.0f, 1.0f, v * 0.01f); repaint(); })
{
    attach.sendInitialUpdate();
    setTooltip (def ("morph").tip + " Double-click for 0%. Right-click to MIDI learn it.");
}

float MorphBar::valueAt (float x) const
{
    return juce::jlimit (0.0f, 1.0f, (x - inset) / ((float) getWidth() - 2.0f * inset));
}

void MorphBar::mouseDown (const juce::MouseEvent& e)
{
    popupOpen = e.mods.isPopupMenu();
    if (popupOpen) { showMenu(); return; }
    dragging = true;
    attach.beginGesture();
    attach.setValueAsPartOfGesture (valueAt ((float) e.x) * 100.0f);
}

void MorphBar::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) attach.setValueAsPartOfGesture (valueAt ((float) e.x) * 100.0f);
}

void MorphBar::mouseUp (const juce::MouseEvent&)
{
    if (dragging) attach.endGesture();
    dragging = false;
}

void MorphBar::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) attach.setValueAsCompleteGesture (0.0f);
}

void MorphBar::showMenu()
{
    juce::PopupMenu m;
    const auto mapped = proc.midiLabel ("morph");
    m.addSectionHeader ("MIDI  MORPH");
    if (proc.learningParam() == "morph") m.addItem (3, "Cancel MIDI Learn");
    else m.addItem (1, mapped.isEmpty() ? "MIDI Learn" : "MIDI Learn again");
    if (mapped.isNotEmpty()) m.addItem (2, "Forget MIDI (" + mapped + ")");
    juce::Component::SafePointer<MorphBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (r == 1)
        {
            p.startMidiLearn ("morph");
            if (safe->onMessage) safe->onMessage ("MIDI LEARN: move a fader or knob on your controller to take over MORPH.");
        }
        else if (r == 2) { p.forgetMidi ("morph"); if (safe->onMessage) safe->onMessage ("MORPH no longer follows your controller."); }
        else p.cancelMidiLearn();
    });
}

void MorphBar::paint (juce::Graphics& g)
{
    const float x0 = inset, x1 = (float) getWidth() - inset, w = x1 - x0, cy = (float) getHeight() * 0.5f;
    const float a = ready ? 1.0f : 0.4f;
    // track, with small marks at 25, 50 and 75
    const juce::Rectangle<float> track (x0, cy - 2.5f, w, 5.0f);
    g.setColour (col::edge);
    g.fillRoundedRectangle (track, 2.5f);
    g.setColour (juce::Colour (78, 78, 92));
    for (int k = 1; k < 4; ++k)
        g.fillRect (x0 + w * (float) k / 4.0f - 0.5f, cy + 5.0f, 1.0f, 4.0f);
    // the gold fill up to the thumb
    const float xt = x0 + w * value;
    if (value > 0.0f)
    {
        g.setGradientFill (juce::ColourGradient (col::gold.withMultipliedAlpha (a), x0, 0.0f,
                                                 juce::Colour (255, 214, 120).withMultipliedAlpha (a), xt, 0.0f, false));
        g.fillRoundedRectangle (track.withWidth (std::max (5.0f, xt - x0)), 2.5f);
    }
    g.setColour (col::text.withMultipliedAlpha (ready ? 1.0f : 0.6f));
    g.fillEllipse (xt - 7.0f, cy - 7.0f, 14.0f, 14.0f);
    g.setColour (col::gold.withMultipliedAlpha (a));
    g.drawEllipse (xt - 6.0f, cy - 6.0f, 12.0f, 12.0f, 2.2f);
}

//==============================================================================
ViewBar::ViewBar (HittAudioProcessor& p)
    : proc (p), morph (p),
      targetAttach (*p.apvts.getParameter ("morph_to"), [this] (float) { shownTarget = -1; refresh(); })
{
    for (auto* b : { &simpleButton, &fullButton })
    {
        b->setColour (juce::TextButton::buttonOnColourId, col::gold);
        b->setColour (juce::TextButton::textColourOnId, juce::Colour (20, 16, 8));
        b->setClickingTogglesState (false);
        addAndMakeVisible (*b);
    }
    simpleButton.setTooltip ("SIMPLE: five big knobs, each one moves several modules at once. Your settings in FULL stay as they are.");
    fullButton.setTooltip ("FULL: every module and every setting. Nothing you set in SIMPLE is lost.");
    simpleButton.onClick = [this] { if (onSetView) onSetView (true); };
    fullButton.onClick = [this] { if (onSetView) onSetView (false); };

    morph.onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    addAndMakeVisible (morph);
    targetButton.setColour (juce::TextButton::buttonColourId, col::panel2);
    targetButton.setColour (juce::TextButton::textColourOffId, col::text);
    targetButton.onClick = [this] { showTargetMenu(); };
    addAndMakeVisible (targetButton);
    targetAttach.sendInitialUpdate();
}

void ViewBar::setSimple (bool simple)
{
    simpleButton.setToggleState (simple, juce::dontSendNotification);
    fullButton.setToggleState (! simple, juce::dontSendNotification);
}

void ViewBar::showTargetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("MORPH TO");
    const int active = proc.getActiveSnapshot(), target = proc.getMorphTarget();
    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; ++i)
    {
        juce::String text (letters[i]);
        if (i == active) text << "   (you are on it)";
        else if (! proc.snapshotHasData (i)) text << "   (empty)";
        else if (proc.getSnapshotName (i).isNotEmpty()) text << "   " << proc.getSnapshotName (i);
        m.addItem (i + 1, text, i != active, i == target);
    }
    juce::Component::SafePointer<ViewBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&targetButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        safe->targetAttach.setValueAsCompleteGesture ((float) (r - 1));
        if (! safe->proc.snapshotHasData (r - 1) && safe->onMessage)
            safe->onMessage ("That snapshot is empty. Pick it with the snapshot buttons and set a sound, or press COPY, then come back.");
    });
}

void ViewBar::refresh()
{
    const int active = proc.getActiveSnapshot(), target = proc.getMorphTarget();
    const bool ready = proc.morphTargetReady();
    const int pct = juce::roundToInt (proc.apvts.getRawParameterValue ("morph")->load());
    const auto targetName = target == active ? juce::String ("you are on it")
                          : proc.snapshotHasData (target) ? proc.getSnapshotName (target) : juce::String ("empty");
    if (active == shownActive && target == shownTarget && ready == shownReady && pct == shownPct && targetName == shownTargetName)
        return;
    shownActive = active; shownTarget = target; shownReady = ready; shownPct = pct; shownTargetName = targetName;
    const char* letters[] = { "A", "B", "C", "D" };
    targetButton.setButtonText (letters[juce::jlimit (0, 3, target)]);
    targetButton.setTooltip ("MORPH TO: the snapshot MORPH blends to at 100%. Now " + juce::String (letters[juce::jlimit (0, 3, target)])
                             + " (" + targetName + "). Click to pick another.");
    morph.setReady (ready);
    morph.setTooltip (ready ? def ("morph").tip + " Double-click for 0%. Right-click to MIDI learn it."
                            : juce::String ("MORPH needs a second snapshot to blend to. Click the letter on the right to pick one, "
                                            "or fill one with COPY in the snapshot buttons above."));
    repaint();
}

void ViewBar::resized()
{
    simpleButton.setBounds (0, 0, 86, barH);
    fullButton.setBounds (90, 0, 86, barH);
    morph.setBounds (morphX + 102, 0, 566, barH);
    targetButton.setBounds (morphX + 674, 5, 30, 22);
}

void ViewBar::paint (juce::Graphics& g)
{
    const juce::Rectangle<float> strip ((float) morphX, 0.0f, (float) (barW - morphX), (float) barH);
    g.setColour (col::panel);
    g.fillRoundedRectangle (strip, 7.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (strip.reduced (0.5f), 7.0f, 1.0f);
    g.setColour (col::text);
    spacedText (g, "MORPH", { (float) morphX + 12.0f, 0.0f, 60.0f, (float) barH }, HittLookAndFeel::inter (W::bold, 11.0f), 1.4f,
                juce::Justification::left);

    // the snapshot you are on (pick it with the snapshot buttons above)
    const char* letters[] = { "A", "B", "C", "D" };
    const juce::Rectangle<float> ac ((float) morphX + 70.0f, 5.0f, 30.0f, 22.0f);
    g.setColour (col::gold.interpolatedWith (col::panel2, 0.82f));
    g.fillRoundedRectangle (ac, 5.0f);
    g.setColour (col::gold.interpolatedWith (col::edge, 0.35f));
    g.drawRoundedRectangle (ac.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (col::gold);
    g.setFont (HittLookAndFeel::inter (W::bold, 13.0f));
    g.drawText (letters[juce::jlimit (0, 3, shownActive)], ac, juce::Justification::centred);

    // how far it is
    g.setColour (shownReady ? col::gold : col::dim);
    g.setFont (HittLookAndFeel::inter (W::bold, 11.5f));
    g.drawText (juce::String (juce::jmax (0, shownPct)) + "%", juce::Rectangle<int> (morphX + 708, 0, barW - morphX - 718, barH),
                juce::Justification::centredRight);
}

//==============================================================================
SimplePage::SimplePage (HittAudioProcessor& p)
    : proc (p)
{
    for (const auto& m : macroInfos())
    {
        auto* k = macros.add (new Knob (p.apvts, m.id, m.colour, false, " "));
        k->enableMove (p);
        k->onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
        addAndMakeVisible (k);
    }
    mix = std::make_unique<Knob> (p.apvts, "master_mix", col::gold, false, "MIX", 15.0f);
    mix->enableMove (p);
    mix->onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    addAndMakeVisible (*mix);
}

void SimplePage::refresh()
{
    for (auto* k : macros) k->refreshMove();
    mix->refreshMove();
}

void SimplePage::resized()
{
    const float colw = (760.0f - 12.0f) / 5.0f;
    for (int i = 0; i < macros.size(); ++i)
    {
        const int cx = juce::roundToInt (12.0f + colw * ((float) i + 0.5f));
        macros[i]->setBounds (cx - 72, 84, 144, 200);
    }
    mix->setBounds (874 - 78, 78, 156, 214);
}

void SimplePage::paint (juce::Graphics& g)
{
    // ---- the five big knobs
    const juce::Rectangle<float> panel (0.0f, 0.0f, 772.0f, (float) pageH);
    g.setColour (col::panel);
    g.fillRoundedRectangle (panel, 10.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (panel.reduced (0.5f), 10.0f, 1.0f);
    const float colw = (760.0f - 12.0f) / 5.0f;
    const auto& infos = macroInfos();
    for (size_t i = 0; i < infos.size(); ++i)
    {
        const auto& m = infos[i];
        const float cx = 12.0f + colw * ((float) i + 0.5f);
        if (i > 0)
        {
            g.setColour (juce::Colour (39, 39, 49));
            g.fillRect (12.0f + colw * (float) i, 22.0f, 1.0f, (float) pageH - 44.0f);
        }
        g.setColour (m.colour);
        spacedText (g, m.title, { cx - 72.0f, 26.0f, 144.0f, 28.0f }, HittLookAndFeel::inter (W::bold, 21.0f), 1.3f,
                    juce::Justification::horizontallyCentred);
        g.setColour (col::dim);
        g.setFont (HittLookAndFeel::font (12.5f));
        g.drawText (m.blurb, juce::Rectangle<float> (cx - 72.0f, 56.0f, 144.0f, 16.0f), juce::Justification::centred);
        g.setColour (juce::Colour (110, 110, 122));
        spacedText (g, "DRIVES", { cx - 40.0f, 322.0f, 80.0f, 12.0f }, HittLookAndFeel::inter (W::bold, 9.0f), 1.4f,
                    juce::Justification::horizontallyCentred);

        // the modules this knob moves, as small chips in their colours
        const auto cf = HittLookAndFeel::inter (W::bold, 9.5f);
        std::vector<std::vector<std::pair<int, float>>> rows (1);
        float rowW = 0.0f;
        for (int k = 0; k < (int) m.drives.size(); ++k)
        {
            const float w = juce::GlyphArrangement::getStringWidth (cf, m.drives[(size_t) k].first) + 22.0f;
            if (! rows.back().empty() && rowW + 5.0f + w > colw - 14.0f) { rows.emplace_back(); rowW = 0.0f; }
            rowW += (rows.back().empty() ? 0.0f : 5.0f) + w;
            rows.back().push_back ({ k, w });
        }
        for (size_t r = 0; r < rows.size(); ++r)
        {
            float total = -5.0f;
            for (auto& c : rows[r]) total += c.second + 5.0f;
            float x = cx - total * 0.5f;
            const float y = 340.0f + 24.0f * (float) r;
            for (auto& [k, w] : rows[r])
            {
                const auto& [name, c] = m.drives[(size_t) k];
                const juce::Rectangle<float> chip (x, y, w, 18.0f);
                g.setColour (col::panel2);
                g.fillRoundedRectangle (chip, 9.0f);
                g.setColour (c.interpolatedWith (col::panel2, 0.55f));
                g.drawRoundedRectangle (chip.reduced (0.5f), 9.0f, 1.0f);
                g.setColour (c);
                g.fillEllipse (x + 7.0f, y + 6.4f, 5.2f, 5.2f);
                g.setColour (c.interpolatedWith (col::text, 0.25f));
                g.setFont (cf);
                g.drawText (name, juce::Rectangle<float> (x + 15.0f, y, w - 15.0f, 18.0f), juce::Justification::centredLeft);
                x += w + 5.0f;
            }
        }
    }

    // ---- MASTER: the whole-plugin MIX
    const juce::Rectangle<float> mp (780.0f, 0.0f, 188.0f, (float) pageH);
    g.setGradientFill (juce::ColourGradient (juce::Colour (34, 28, 20), 0.0f, mp.getY(), juce::Colour (22, 20, 22), 0.0f, mp.getBottom(), false));
    g.fillRoundedRectangle (mp, 10.0f);
    g.setColour (col::gold.withAlpha (0.45f));
    g.drawRoundedRectangle (mp.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (juce::Colour (236, 226, 200));
    g.setFont (HittLookAndFeel::inter (W::extraBold, 10.5f, 2.2f));
    g.drawText ("MASTER", 794, 14, 100, 16, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("after the chain", 860, 14, 94, 16, juce::Justification::centredRight);
    g.drawText ("whole plugin, wet and dry", 780, 300, 188, 14, juce::Justification::centred);
    g.setColour (col::edge);
    g.drawHorizontalLine (332, 792.0f, 956.0f);
    g.setColour (juce::Colour (170, 170, 182));
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.drawText ("INTENSITY and OUTPUT", 780, 352, 188, 14, juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("stay in the top right", 780, 368, 188, 14, juce::Justification::centred);
}
} // namespace hitt::ui
