#pragma once
#include "PluginProcessor.h"
#include "gui/Widgets.h"
#include "gui/TopDisplay.h"
#include "gui/PresetBar.h"
#include "gui/MasterStrip.h"
#include "gui/AboutSplash.h"
#include "gui/SimplePage.h"

class HittAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                       public juce::DragAndDropContainer,
                                       private juce::Timer
{
public:
    explicit HittAudioProcessorEditor (HittAudioProcessor&);
    ~HittAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int designW = 1000, designH = 812;
    static constexpr int infoY = 748;
    static constexpr float badgeY = 792.0f;

private:
    class Content final : public juce::Component
    {
    public:
        explicit Content (HittAudioProcessorEditor& e) : owner (e) {}
        void paint (juce::Graphics&) override;
        void paintLogo (juce::Graphics&);
        void paintBadge (juce::Graphics&);
        HittAudioProcessorEditor& owner;
    };

    void timerCallback() override;
    mcea::AboutInfo makeAboutInfo();
    void selectModule (int m);
    void setSimpleView (bool simple);
    void showMessage (const juce::String& text, double seconds = 6.0);

    HittAudioProcessor& proc;
    hitt::ui::HittLookAndFeel lnf;
    Content content { *this };

    juce::TextButton zeroLatency { "ZERO LATENCY" }, linearPhase { "LINEAR PHASE" };
    std::unique_ptr<juce::ParameterAttachment> qualityAttach;
    juce::TextButton calButton { "AUTO CAL" }, magicButton { "MAGIC" };
    std::unique_ptr<hitt::ui::Knob> intensityKnob, inKnob, outKnob;
    hitt::ui::GhostHistory ghosts;
    hitt::ui::TopDisplay topDisplay;
    hitt::ui::PresetBrowser browser;
    hitt::ui::PresetBar presetBar;
    hitt::ui::ChainStrip chain;
    juce::OwnedArray<hitt::ui::ModulePanel> panels;
    hitt::ui::MasterStrip master;
    hitt::ui::SimplePage simplePage;
    hitt::ui::ViewBar viewBar;
    mcea::LogoHotspot logoHotspot;
    std::unique_ptr<mcea::AboutSplash> about;
    juce::TooltipWindow tooltipWindow { this, 700 };

    int selected = 0;
    juce::String hoverText, statusText;
    int shownLearnCount = 0;
    double statusUntil = 0.0;
    int lastCalState = -1;
    bool sizeReady = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HittAudioProcessorEditor)
};
