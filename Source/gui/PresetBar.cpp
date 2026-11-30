#include "PresetBar.h"
#include "PluginProcessor.h"
#include "Presets.h"

namespace hitt::ui
{
//==============================================================================
PresetBrowser::PresetBrowser (HittAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    search.setTextToShowWhenEmpty ("Search presets", col::dim);
    search.setFont (HittLookAndFeel::font (13.0f));
    search.setColour (juce::TextEditor::backgroundColourId, col::panel2);
    search.setColour (juce::TextEditor::outlineColourId, col::edge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, col::gold.withAlpha (0.7f));
    search.setColour (juce::TextEditor::textColourId, col::text);
    search.setIndents (10, 5);
    search.onTextChange = [this] { refilter(); };
    search.onEscapeKey = [this] { close(); };
    addAndMakeVisible (search);

    for (auto* name : presetStyles())
    {
        auto* b = styleChips.add (new juce::TextButton (name));
        b->setClickingTogglesState (true);
        b->setColour (juce::TextButton::buttonOnColourId, col::gold.withAlpha (0.25f));
        b->setColour (juce::TextButton::textColourOnId, col::gold);
        b->setTooltip ("Show only presets with this style. Pick more than one to see them together.");
        b->onClick = [this] { refilter(); };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < (int) presetCategories().size(); ++i)
    {
        auto* b = categories.add (new juce::TextButton (presetCategories()[(size_t) i]));
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::buttonOnColourId, col::gold.withAlpha (0.22f));
        b->setColour (juce::TextButton::textColourOffId, col::text.withAlpha (0.85f));
        b->setColour (juce::TextButton::textColourOnId, col::gold);
        b->onClick = [this, i] { category = i; refilter(); };
        addAndMakeVisible (b);
    }
    list.setRowHeight (26);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, col::edge.brighter (0.3f));
    addAndMakeVisible (list);
}

juce::Rectangle<int> PresetBrowser::panelBounds() const { return { 42, 110, 460, 336 }; }

void PresetBrowser::open()
{
    proc.refreshUserPresets();
    refilter();
    setVisible (true);
    toFront (true);
    // start on the list, at the preset that is loaded now
    const auto current = proc.getPresetName();
    for (int i = 0; i < (int) shown.size(); ++i)
        if (proc.getPresets()[(size_t) shown[(size_t) i]].name == current) { list.scrollToEnsureRowIsOnscreen (i); break; }
    grabKeyboardFocus();
}

void PresetBrowser::close()
{
    setVisible (false);
}

void PresetBrowser::refilter()
{
    shown.clear();
    const auto text = search.getText().trim();
    juce::StringArray styles;
    for (auto* b : styleChips) if (b->getToggleState()) styles.add (b->getButtonText());
    const juce::String cat = presetCategories()[(size_t) category];
    const auto& all = proc.getPresets();
    for (int i = 0; i < (int) all.size(); ++i)
    {
        const auto& pr = all[(size_t) i];
        if (text.isNotEmpty() && ! pr.name.containsIgnoreCase (text)) continue;
        if (! styles.isEmpty() && ! styles.contains (pr.style)) continue;
        if (cat == "Favourites" && ! proc.isFavourite (pr.name)) continue;
        if (cat != "All" && cat != "Favourites" && pr.category != cat) continue;
        shown.push_back (i);
    }
    for (int i = 0; i < categories.size(); ++i) categories[i]->setToggleState (i == category, juce::dontSendNotification);
    list.updateContent();
    repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    auto p = panelBounds().toFloat();
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 24, { 0, 8 }).drawForRectangle (g, p.toNearestInt());
    g.setColour (juce::Colour (24, 23, 28));
    g.fillRoundedRectangle (p, 8.0f);
    g.setColour (col::edge.brighter (0.15f));
    g.drawRoundedRectangle (p.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (10.5f, true));
    g.drawText ("STYLE", (int) p.getX() + 12, (int) p.getY() + 46, 44, 22, juce::Justification::centredLeft);

    g.setColour (col::edge);
    g.drawVerticalLine ((int) p.getX() + 132, p.getY() + 80.0f, p.getBottom() - 36.0f);
    g.drawHorizontalLine ((int) p.getBottom() - 32, p.getX() + 10.0f, p.getRight() - 10.0f);

    g.setFont (HittLookAndFeel::font (11.5f));
    juce::String note;
    juce::StringArray locked;
    for (int m = 0; m < kNumModules; ++m) if (proc.isLocked (m)) locked.add (moduleTitle (m));
    if (! locked.isEmpty())
        note = locked.joinIntoString (", ") + (locked.size() == 1 ? " is" : " are") + " locked, so presets change everything else.";
    else if (shown.empty())
        note = "No presets match. Clear the search or pick another style.";
    else
        note = "Click a preset to hear it. Click the star to keep it in Favourites.";
    g.setColour (locked.isEmpty() ? col::dim : col::gold);
    g.drawText (note, juce::Rectangle<float> (p.getX() + 14.0f, p.getBottom() - 30.0f, p.getWidth() - 28.0f, 28.0f), juce::Justification::centredLeft);
}

void PresetBrowser::resized()
{
    auto p = panelBounds();
    search.setBounds (p.getX() + 12, p.getY() + 12, p.getWidth() - 24, 26);
    int x = p.getX() + 56;
    for (auto* b : styleChips)
    {
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (HittLookAndFeel::font (11.0f, true), b->getButtonText())) + 22;
        b->setBounds (x, p.getY() + 46, w, 22);
        x += w + 5;
    }
    int y = p.getY() + 80;
    for (auto* b : categories) { b->setBounds (p.getX() + 8, y, 118, 24); y += 25; }
    list.setBounds (p.getX() + 140, p.getY() + 80, p.getWidth() - 150, p.getHeight() - 80 - 36);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (! panelBounds().contains (e.getPosition())) close();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= (int) shown.size()) return;
    const auto& pr = proc.getPresets()[(size_t) shown[(size_t) row]];
    const bool current = pr.name == proc.getPresetName();
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (2.0f, 1.0f);
    if (current)
    {
        g.setColour (col::gold.withAlpha (0.14f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (col::gold.withAlpha (0.5f));  g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
    g.setColour (current ? col::text : col::text.withAlpha (0.85f));
    g.setFont (HittLookAndFeel::font (13.0f, current));
    g.drawText (pr.name, r.withTrimmedLeft (10.0f).withTrimmedRight (110.0f), juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (9.5f, true));
    g.drawText ((pr.factoryIndex < 0 ? juce::String ("YOURS") : pr.style.toUpperCase()), r.withTrimmedRight (30.0f).withLeft (r.getRight() - 110.0f),
                juce::Justification::centredRight);

    // star
    const bool fav = proc.isFavourite (pr.name);
    juce::Path star;
    star.addStar ({ r.getRight() - 14.0f, r.getCentreY() }, 5, 3.0f, 7.0f, 0.0f);
    g.setColour (fav ? col::gold : col::dim.withAlpha (0.6f));
    if (fav) g.fillPath (star); else g.strokePath (star, juce::PathStrokeType (1.0f));
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) shown.size()) return;
    const int index = shown[(size_t) row];
    const auto name = proc.getPresets()[(size_t) index].name;
    if (e.x > list.getVisibleRowWidth() - 30)
    {
        proc.toggleFavourite (name);
        if (juce::String (presetCategories()[(size_t) category]) == "Favourites") refilter();
        else list.repaintRow (row);
        return;
    }
    proc.loadPreset (index);
    list.repaint();
    if (onMessage) onMessage ("Loaded " + name + ". UNDO takes you back.");
}

//==============================================================================
PresetBar::PresetBar (HittAudioProcessor& p, PresetBrowser& b) : proc (p), browser (b)
{
    setTooltip ("Click the preset name to browse presets by style and category, search them and star your favourites.");
    prev.setTooltip ("Previous preset.");
    next.setTooltip ("Next preset.");
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    saveButton.setTooltip ("Saves the current settings as one of your presets. They show up under Yours.");
    saveButton.onClick = [this] { save(); };
    roll.setTooltip ("ROLL: picks a random preset and nudges its knobs, for a fresh idea. Locked modules stay as they are. UNDO takes it back.");
    roll.onClick = [this]
    {
        proc.rollPreset();
        if (onMessage) onMessage ("Rolled a new idea from " + proc.getPresetName().fromFirstOccurrenceOf ("ROLL from ", false, false) + ". UNDO takes it back.");
    };
    copy.setTooltip ("COPY: copies the snapshot you are on, then click A, B, C or D to paste it there.");
    copy.setClickingTogglesState (false);
    copy.onClick = [this]
    {
        pasteMode = ! pasteMode;
        copy.setToggleState (pasteMode, juce::dontSendNotification);
        if (onMessage) onMessage (pasteMode ? "Now click A, B, C or D to paste these settings there." : "Copy cancelled.");
        repaint();
    };
    undo.setTooltip ("Undo the last change: a knob, a preset, ROLL or MAGIC.");
    redo.setTooltip ("Redo what you just undid.");
    undo.onClick = [this] { proc.undo(); };
    redo.onClick = [this] { proc.redo(); };
    for (int i = 0; i < 4; ++i)
    {
        auto& s = snaps[(size_t) i];
        s.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        s.setColour (juce::TextButton::buttonOnColourId, col::gold);
        s.setTooltip ("Snapshots: four sets of settings to flip between while the beat plays. "
                      "Every change is saved to the one you are on.");
        s.onClick = [this, i]
        {
            if (pasteMode)
            {
                proc.copySnapshotTo (i);
                pasteMode = false;
                copy.setToggleState (false, juce::dontSendNotification);
                if (onMessage) onMessage ("Pasted into snapshot " + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + ".");
            }
            else proc.selectSnapshot (i);
            refresh();
        };
        addAndMakeVisible (s);
    }
    for (auto* c : { &prev, &next, &saveButton, &roll, &copy, &undo, &redo }) addAndMakeVisible (*c);
    copy.setColour (juce::TextButton::buttonOnColourId, col::gold.withAlpha (0.3f));
    copy.setColour (juce::TextButton::textColourOnId, col::gold);
    refresh();
}

void PresetBar::refresh()
{
    const auto name = proc.getPresetName();
    if (name != shownName) { shownName = name; repaint(); }
    const int active = proc.getActiveSnapshot();
    for (int i = 0; i < 4; ++i)
    {
        snaps[(size_t) i].setToggleState (i == active, juce::dontSendNotification);
        const bool d = proc.snapshotHasData (i);
        if (d != shownData[(size_t) i]) { shownData[(size_t) i] = d; repaint(); }
    }
    undo.setEnabled (proc.canUndo());
    redo.setEnabled (proc.canRedo());
}

void PresetBar::step (int delta)
{
    proc.refreshUserPresets();
    const auto& all = proc.getPresets();
    if (all.empty()) return;
    int idx = -1;
    for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].name == proc.getPresetName()) { idx = i; break; }
    idx = idx < 0 ? 0 : (idx + delta + (int) all.size()) % (int) all.size();
    proc.loadPreset (idx);
    refresh();
}

void PresetBar::save()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It will show up under Yours.", juce::MessageBoxIconType::NoIcon);
    w->setLookAndFeel (&getLookAndFeel());
    auto start = proc.getPresetName();
    if (start.startsWith ("ROLL from ") || start == "MAGIC") start = "My Preset";
    w->addTextEditor ("name", start);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto name = w->getTextEditorContents ("name").trim();
        const auto err = safe->proc.saveUserPreset (name);
        if (safe->onMessage) safe->onMessage (err.isEmpty() ? "Saved " + name + " to your presets." : err);
        safe->refresh();
    }), true);
}

void PresetBar::paint (juce::Graphics& g)
{
    auto p = pill().toFloat().reduced (0.5f);
    g.setColour (col::panel2);
    g.fillRoundedRectangle (p, 5.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (p, 5.0f, 1.0f);

    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (9.5f, true));
    g.drawText ("PRESET", (int) p.getX() + 10, 0, 50, barH, juce::Justification::centredLeft);
    g.setColour (col::text);
    g.setFont (HittLookAndFeel::font (13.5f, true));
    const auto name = proc.getPresetName();
    const auto nameW = std::min (150, juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name)) + 2);
    g.drawText (name, (int) p.getX() + 58, 0, nameW, barH, juce::Justification::centredLeft, true);
    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (9.5f, true));
    g.drawText (proc.getPresetCategory().toUpperCase(), (int) p.getX() + 66 + nameW, 0, 80, barH, juce::Justification::centredLeft);

    juce::Path tri;
    const float cx = p.getRight() - 16.0f, cy = p.getCentreY();
    tri.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour (col::text.withAlpha (0.8f));
    g.fillPath (tri);

    g.setColour (col::dim);
    g.setFont (HittLookAndFeel::font (9.5f, true));
    g.drawText ("SNAPSHOTS", 480, 0, 104, barH, juce::Justification::centredRight);
}

void PresetBar::paintOverChildren (juce::Graphics& g)
{
    // a small gold dot on each snapshot that holds settings
    for (int i = 0; i < 4; ++i)
        if (shownData[(size_t) i] && i != proc.getActiveSnapshot())
        {
            const auto b = snaps[(size_t) i].getBounds().toFloat();
            g.setColour (col::gold);
            g.fillEllipse (b.getRight() - 7.0f, b.getY() + 3.0f, 4.0f, 4.0f);
        }
}

void PresetBar::resized()
{
    prev.setBounds (0, 0, 22, barH);
    next.setBounds (306, 0, 22, barH);
    saveButton.setBounds (334, 0, 48, barH);
    roll.setBounds (388, 0, 66, barH);
    for (int i = 0; i < 4; ++i) snaps[(size_t) i].setBounds (592 + i * 32, 0, 28, barH);
    copy.setBounds (722, 0, 46, barH);
    undo.setBounds (864, 0, 50, barH);
    redo.setBounds (918, 0, 50, barH);
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (pill().contains (e.getPosition())) { if (browser.isVisible()) browser.close(); else browser.open(); }
}

void PresetBar::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (pill().contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
} // namespace hitt::ui
