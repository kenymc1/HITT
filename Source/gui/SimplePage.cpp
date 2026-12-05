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
    const float x0 = inset, x1 = (float) getWidth() - inset, w = x1 - x0;
    const float a = ready ? 1.0f : 0.4f;
    // ticks and their labels
    for (int k = 0; k < 5; ++k)
    {
        const float x = x0 + w * (float) k / 4.0f;
        g.setColour (juce::Colour (70, 70, 82));
        g.fillRect (x - 0.5f, trackY + 10.0f, 1.0f, 5.0f);
    }
    g.setColour (juce::Colour (110, 110, 122));
    g.setFont (HittLookAndFeel::inter (W::medium, 9.0f));
    const char* labels[] = { "", "25", "50", "75", "" };
    for (int k = 1; k < 4; ++k)
        g.drawText (labels[k], juce::Rectangle<float> (x0 + w * (float) k / 4.0f - 20.0f, trackY + 16.0f, 40.0f, 12.0f), juce::Justification::centred);

    // track and the gold fill up to the thumb
    const juce::Rectangle<float> track (x0, trackY - 3.0f, w, 6.0f);
    g.setColour (col::edge);
    g.fillRoundedRectangle (track, 3.0f);
    const float xt = x0 + w * value;
    if (value > 0.0f)
    {
        g.setGradientFill (juce::ColourGradient (col::gold.withMultipliedAlpha (a), x0, 0.0f,
                                                 juce::Colour (255, 214, 120).withMultipliedAlpha (a), xt, 0.0f, false));
        g.fillRoundedRectangle (track.withWidth (std::max (6.0f, xt - x0)), 3.0f);
    }
    g.setColour (col::text.withMultipliedAlpha (ready ? 1.0f : 0.6f));
    g.fillEllipse (xt - 9.0f, trackY - 9.0f, 18.0f, 18.0f);
    g.setColour (col::gold.withMultipliedAlpha (a));
    g.drawEllipse (xt - 8.0f, trackY - 8.0f, 16.0f, 16.0f, 2.5f);
    g.setFont (HittLookAndFeel::inter (W::bold, 10.5f));
    g.drawText (juce::String (juce::roundToInt (value * 100.0f)) + "%",
                juce::Rectangle<float> (xt - 30.0f, 0.0f, 60.0f, 12.0f), juce::Justification::centred);
}

//==============================================================================
SimplePage::SimplePage (HittAudioProcessor& p)
    : proc (p), morph (p),
      targetAttach (*p.apvts.getParameter ("morph_to"), [this] (float) { shownTarget = -1; refresh(); })
{
    for (auto* b : { &simpleButton, &fullButton })
    {
        b->setColour (juce::TextButton::buttonOnColourId, col::gold);
        b->setColour (juce::TextButton::textColourOnId, juce::Colour (20, 16, 8));
        addAndMakeVisible (*b);
    }
    simpleButton.setToggleState (true, juce::dontSendNotification);
    simpleButton.setTooltip ("SIMPLE: five big knobs, each one moves several modules at once.");
    fullButton.setTooltip ("FULL: every module and every setting. Nothing you set in SIMPLE is lost.");
    fullButton.onClick = [this] { if (onShowFull) onShowFull(); };

    for (const auto& m : macroInfos())
    {
        auto* k = macros.add (new Knob (p.apvts, m.id, m.colour, false, " "));
        k->enableMove (p);
        k->onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
        addAndMakeVisible (k);
    }
    mix = std::make_unique<Knob> (p.apvts, "master_mix", col::gold, false, "MIX", 14.0f);
    mix->enableMove (p);
    mix->onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    addAndMakeVisible (*mix);

    morph.onMessage = [this] (const juce::String& t) { if (onMessage) onMessage (t); };
    addAndMakeVisible (morph);
    targetButton.setTooltip (def ("morph_to").tip);
    targetButton.onClick = [this] { showTargetMenu(); };
    addAndMakeVisible (targetButton);
    targetAttach.sendInitialUpdate();
}

void SimplePage::showTargetMenu()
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
    juce::Component::SafePointer<SimplePage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&targetButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        safe->targetAttach.setValueAsCompleteGesture ((float) (r - 1));
        if (! safe->proc.snapshotHasData (r - 1) && safe->onMessage)
            safe->onMessage ("That snapshot is empty. Pick it with the snapshot buttons and set a sound, or press COPY, then come back.");
    });
}

void SimplePage::refresh()
{
    for (auto* k : macros) k->refreshMove();
    mix->refreshMove();
    const int active = proc.getActiveSnapshot(), target = proc.getMorphTarget();
    const bool ready = proc.morphTargetReady();
    const auto activeName = proc.getPresetName();
    const auto targetName = target == active ? juce::String ("you are on it")
                          : proc.snapshotHasData (target) ? proc.getSnapshotName (target) : juce::String ("empty");
    if (active == shownActive && target == shownTarget && ready == shownReady && activeName == shownActiveName && targetName == shownTargetName)
        return;
    shownActive = active; shownTarget = target; shownReady = ready; shownActiveName = activeName; shownTargetName = targetName;
    const char* letters[] = { "A", "B", "C", "D" };
    targetButton.setButtonText (letters[juce::jlimit (0, 3, target)]);
    morph.setReady (ready);
    morph.setTooltip (ready ? def ("morph").tip + " Double-click for 0%. Right-click to MIDI learn it."
                            : juce::String ("MORPH needs a second snapshot to blend to. Pick another letter on the right, "
                                            "or fill one with COPY in the snapshot buttons above."));
    repaint();
}

void SimplePage::resized()
{
    simpleButton.setBounds (0, 0, 88, 30);
    fullButton.setBounds (92, 0, 88, 30);
    const float colw = (760.0f - 12.0f) / 5.0f;
    for (int i = 0; i < macros.size(); ++i)
    {
        const int cx = juce::roundToInt (12.0f + colw * ((float) i + 0.5f));
        macros[i]->setBounds (cx - 70, 85, 140, 152);
    }
    mix->setBounds (874 - 70, 85, 140, 152);
    morph.setBounds (306, 364, 576, 52);
    targetButton.setBounds (896, 362, 58, 46);
}

void SimplePage::paint (juce::Graphics& g)
{
    // helper line next to the SIMPLE / FULL switch
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (12.5f));
    g.drawText ("Five big knobs. Each one moves several modules at once.", 196, 0, 560, 30, juce::Justification::centredLeft);

    // ---- the five big knobs
    const juce::Rectangle<float> panel (0.0f, 40.0f, 772.0f, 300.0f);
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
            g.fillRect (12.0f + colw * (float) i, 58.0f, 1.0f, 264.0f);
        }
        g.setColour (m.colour);
        spacedText (g, m.title, { cx - 70.0f, 54.0f, 140.0f, 24.0f }, HittLookAndFeel::inter (W::bold, 18.0f), 1.2f,
                    juce::Justification::horizontallyCentred);
        g.setColour (col::dim);
        g.setFont (HittLookAndFeel::font (12.0f));
        g.drawText (m.blurb, juce::Rectangle<float> (cx - 72.0f, 78.0f, 144.0f, 16.0f), juce::Justification::centred);
        g.setColour (juce::Colour (110, 110, 122));
        spacedText (g, "DRIVES", { cx - 40.0f, 254.0f, 80.0f, 12.0f }, HittLookAndFeel::inter (W::bold, 8.5f), 1.4f,
                    juce::Justification::horizontallyCentred);

        // the modules this knob moves, as small chips in their colours
        const auto cf = HittLookAndFeel::inter (W::bold, 9.0f);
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
            const float y = 265.0f + 22.0f * (float) r;
            for (auto& [k, w] : rows[r])
            {
                const auto& [name, c] = m.drives[(size_t) k];
                const juce::Rectangle<float> chip (x, y, w, 17.0f);
                g.setColour (col::panel2);
                g.fillRoundedRectangle (chip, 8.5f);
                g.setColour (c.interpolatedWith (col::panel2, 0.55f));
                g.drawRoundedRectangle (chip.reduced (0.5f), 8.5f, 1.0f);
                g.setColour (c);
                g.fillEllipse (x + 7.0f, y + 5.9f, 5.2f, 5.2f);
                g.setColour (c.interpolatedWith (col::text, 0.25f));
                g.setFont (cf);
                g.drawText (name, juce::Rectangle<float> (x + 15.0f, y, w - 15.0f, 17.0f), juce::Justification::centredLeft);
                x += w + 5.0f;
            }
        }
    }

    // ---- MASTER: the whole-plugin MIX
    const juce::Rectangle<float> mp (780.0f, 40.0f, 188.0f, 300.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (34, 28, 20), 0.0f, mp.getY(), juce::Colour (22, 20, 22), 0.0f, mp.getBottom(), false));
    g.fillRoundedRectangle (mp, 10.0f);
    g.setColour (col::gold.withAlpha (0.45f));
    g.drawRoundedRectangle (mp.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (juce::Colour (236, 226, 200));
    g.setFont (HittLookAndFeel::inter (W::extraBold, 10.5f, 2.2f));
    g.drawText ("MASTER", 794, 48, 100, 16, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("after the chain", 860, 48, 94, 16, juce::Justification::centredRight);
    g.drawText ("whole plugin, wet and dry", 780, 244, 188, 14, juce::Justification::centred);
    g.setColour (col::edge);
    g.drawHorizontalLine (270, 792.0f, 956.0f);
    g.setColour (juce::Colour (170, 170, 182));
    g.setFont (HittLookAndFeel::font (11.0f, true));
    g.drawText ("INTENSITY and OUTPUT", 780, 284, 188, 14, juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f));
    g.drawText ("stay in the top right", 780, 300, 188, 14, juce::Justification::centred);

    // ---- MORPH
    const juce::Rectangle<float> mb (0.0f, 348.0f, 968.0f, 86.0f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (mb, 10.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (mb.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (col::text);
    spacedText (g, "MORPH", { 18.0f, 366.0f, 120.0f, 16.0f }, HittLookAndFeel::inter (W::bold, 13.0f), 1.6f, juce::Justification::left);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (12.0f));
    g.drawText ("Blend two snapshots.", 18, 384, 200, 16, juce::Justification::centredLeft);
    g.drawText ("Ride it, record it in Live.", 18, 400, 200, 16, juce::Justification::centredLeft);

    // the snapshot you are on (pick it with the snapshot buttons above)
    const char* letters[] = { "A", "B", "C", "D" };
    const juce::Rectangle<float> ac (230.0f, 362.0f, 58.0f, 46.0f);
    g.setColour (col::gold.interpolatedWith (col::panel2, 0.82f));
    g.fillRoundedRectangle (ac, 6.0f);
    g.setColour (col::gold.interpolatedWith (col::edge, 0.35f));
    g.drawRoundedRectangle (ac.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (col::gold);
    g.setFont (HittLookAndFeel::inter (W::bold, 18.0f));
    g.drawText (letters[juce::jlimit (0, 3, shownActive)], ac, juce::Justification::centred);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::inter (W::medium, 9.5f));
    g.drawFittedText (shownActiveName, juce::Rectangle<int> (214, 412, 90, 14), juce::Justification::centred, 1, 0.8f);
    g.drawFittedText (shownTargetName, juce::Rectangle<int> (880, 412, 90, 14), juce::Justification::centred, 1, 0.8f);
}
} // namespace hitt::ui
