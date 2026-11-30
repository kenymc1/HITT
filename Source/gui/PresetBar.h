#pragma once
#include "Widgets.h"

namespace hitt::ui
{
/** The preset browser that opens over the analyser: search, style chips, categories and the list, with favourites. */
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (HittAudioProcessor&);
    void open();
    void close();
    std::function<void (const juce::String&)> onMessage;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void refilter();
    juce::Rectangle<int> panelBounds() const;

    HittAudioProcessor& proc;
    juce::TextEditor search;
    juce::OwnedArray<juce::TextButton> styleChips, categories;
    juce::ListBox list { "presets", this };
    std::vector<int> shown;
    int category = 0;
};

/** The bar under the header: preset name with prev / next, SAVE, ROLL, snapshots A to D with COPY, UNDO and REDO. */
class PresetBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PresetBar (HittAudioProcessor&, PresetBrowser&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void refresh();
    std::function<void (const juce::String&)> onMessage;

    static constexpr int barX = 16, barY = 82, barW = 968, barH = 24;

private:
    void step (int delta);
    void save();
    juce::Rectangle<int> pill() const { return { 26, 0, 276, barH }; }

    HittAudioProcessor& proc;
    PresetBrowser& browser;
    juce::TextButton prev { "<" }, next { ">" }, saveButton { "SAVE" }, roll { "ROLL" }, copy { "COPY" }, undo { "UNDO" }, redo { "REDO" };
    std::array<juce::TextButton, 4> snaps;
    bool pasteMode = false;
    juce::String shownName;
    std::array<bool, 4> shownData {};
};
} // namespace hitt::ui
