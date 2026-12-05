#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "HittLookAndFeel.h"

class HittAudioProcessor;

namespace hitt::ui
{
/** The panel at the top of HITT: a spectrum analyser with three looks (HEAT, PRISM, WATERFALL),
    the IN and OUT block meters, and one block meter per module.
    It paints in the editor's design coordinates, so the numbers here match the approved mock-up. */
class TopDisplay final : public juce::Component, public juce::TooltipClient
{
public:
    explicit TopDisplay (HittAudioProcessor&);

    /** Called by the editor about 30 times a second. levels are each module's activity, 0..1. */
    void update (const std::array<float, kNumModules>& levels);
    /** SIMPLE view: the meters on the right follow the five big knobs and the master. */
    void setSimple (bool s) { if (s != simple) { simple = s; repaint(); } }
    static constexpr int numSimpleMeters = 6;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

    enum Mode { heat, prism, waterfall, numModes };
    int getMode() const noexcept { return mode; }
    void setMode (int m);

    static constexpr float originX = 18.0f, originY = 88.0f, width = 964.0f, height = 136.0f;

private:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, numBins = fftSize / 2 + 1;
    static constexpr int heatBars = 56, heatSegs = 26, curvePoints = 220, wfCols = 120, wfRows = 104;

    void analyse();
    float binDb (const std::array<float, numBins>& db, float freq) const;   // interpolated
    float rangeMaxDb (const std::array<float, numBins>& db, float f1, float f2) const;
    float rangeMeanDb (const std::array<float, numBins>& db, float f1, float f2) const;
    int switcherHit (juce::Point<float> designPos) const;

    void paintHeat (juce::Graphics&);
    void paintPrism (juce::Graphics&);
    void paintWaterfall (juce::Graphics&);
    void paintSwitcher (juce::Graphics&);
    void paintMeters (juce::Graphics&);

    HittAudioProcessor& proc;
    int mode = heat;

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> work;
    std::array<float, numBins> postNow {}, preNow {}, postSmooth {}, preSmooth {};
    float sampleRate = 48000.0f;

    std::array<float, heatBars> barLevel {}, barPeak {};
    std::array<int, heatBars> barHold {};
    std::array<float, curvePoints> curvePost {}, curvePre {};
    juce::Image wfImage { juce::Image::RGB, wfCols, wfRows, true };
    std::array<juce::PixelRGB, 256> wfLut {};

    // meters, in dB / 0..1
    std::array<float, 2> inDb { -100.0f, -100.0f }, outDb { -100.0f, -100.0f };
    std::array<float, 2> inPk { -100.0f, -100.0f }, outPk { -100.0f, -100.0f };
    std::array<int, 2> inHold {}, outHold {};
    std::array<float, kNumModules> modLevel {};
    std::array<float, numSimpleMeters> simpleLevel {};
    bool simple = false;

    std::array<juce::Rectangle<float>, numModes> switcherRects;
};
} // namespace hitt::ui
