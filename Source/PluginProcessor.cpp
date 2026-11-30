#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Magic.h"

using namespace hitt;

static juce::String formatValue (const ParamDef& d, float v)
{
    if (d.unit == "%")  return juce::String (juce::roundToInt (v)) + "%";
    if (d.unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (d.unit == "ms") return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
    if (d.unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout HittAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 1 };
        switch (d.kind)
        {
            case ParamDef::Float:
            {
                juce::NormalisableRange<float> range (d.min, d.max);
                if (d.centre > 0.0f) range.setSkewForCentre (d.centre);
                auto def = d;
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, range, d.def,
                    juce::AudioParameterFloatAttributes()
                        .withLabel (d.unit)
                        .withStringFromValueFunction ([def] (float v, int) { return formatValue (def, v); })));
                break;
            }
            case ParamDef::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
                break;
            case ParamDef::Choice:
            {
                juce::StringArray items;
                for (auto& c : d.choices) items.add (c);
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, items, (int) d.def));
                break;
            }
            case ParamDef::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def,
                    juce::AudioParameterIntAttributes().withAutomatable (false)));
                break;
        }
    }
    return layout;
}

HittAudioProcessor::HittAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HITT", createLayout())
{
    for (const auto& d : paramDefs())
        paramMap[d.id] = apvts.getRawParameterValue (d.id);
    startTimerHz (10);
}

HittAudioProcessor::~HittAudioProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    calPool.removeAllJobs (true, 5000);
}

bool HittAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void HittAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    currentBlock = std::max (32, samplesPerBlock);
    engine.prepare (sampleRate, currentBlock, std::max (1, getTotalNumOutputChannels()));
    const bool lp = p ("quality")->load() > 0.5f;
    lastLinear = lp;
    setLatencySamples (engine.getLatencySamples (lp));

    calLength = (int) (sampleRate * calSeconds);
    calBuffer.setSize (2, calLength);
    calBuffer.clear();
}

EngineParams HittAudioProcessor::readParams() const
{
    EngineParams e;
    auto v = [this] (const std::string& id) { return p (id)->load(); };
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& s = e.slot[(size_t) m];
        s.on = v (pid (m, "on")) > 0.5f;
        s.inputDb = v (pid (m, "in"));
        s.mix = v (pid (m, "mix")) * 0.01f;
        s.mode = (int) std::lround (v (pid (m, "mode")));
    }
    e.punch = { v ("punch_weight") * 0.01f, v ("punch_bite") * 0.01f, v ("punch_bloom") * 0.01f, v ("punch_ring") * 0.01f };
    e.comp  = { v ("comp_squeeze") * 0.01f, v ("comp_speed") * 0.01f, v ("comp_breathe") * 0.01f, v ("comp_tilt") * 0.01f };
    e.sat   = { v ("sat_edge") * 0.01f, v ("sat_warmth") * 0.01f, v ("sat_guard") * 0.01f, v ("sat_age") * 0.01f, v ("sat_flutter") * 0.01f };
    e.sub   = { v ("sub_tune"), v ("sub_decay"), v ("sub_color") * 0.01f, v ("sub_lowcut"), v ("sub_duck") * 0.01f, v ("sub_level"), v ("sub_sens") * 0.01f };
    e.air   = { v ("air_amount") * 0.01f, v ("air_focus"), v ("air_smooth") * 0.01f, v ("air_width") * 0.01f };
    e.clip  = { v ("clip_ceiling"), v ("clip_soft") * 0.01f, v ("clip_grit") * 0.01f, v ("clip_sheen") * 0.01f };
    e.inputDb = v ("in_gain");
    e.outputDb = v ("out_gain");
    e.linearPhase = v ("quality") > 0.5f;
    e.order = orderFromIndex ((int) std::lround (v ("order")));
    return e;
}

void HittAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    const int numCh = std::min (2, buffer.getNumChannels());

    // ---- auto calibration: record 5 seconds of the raw input once audio starts
    auto st = (CalState) calState.load();
    if (st == CalState::waiting)
    {
        float pk = 0.0f;
        for (int c = 0; c < numCh; ++c) pk = std::max (pk, buffer.getMagnitude (c, 0, n));
        if (pk > 0.001f) { calWritePos = 0; calState = (int) CalState::listening; st = CalState::listening; }
    }
    if (st == CalState::listening && calLength > 0)
    {
        const int pos = calWritePos.load();
        const int todo = std::min (n, calLength - pos);
        for (int c = 0; c < 2; ++c)
            calBuffer.copyFrom (c, pos, buffer, std::min (c, numCh - 1), 0, todo);
        calWritePos = pos + todo;
        if (pos + todo >= calLength)
        {
            calState = (int) CalState::analysing;
            calPool.addJob ([this] { runCalibrationAnalysis(); });
        }
    }

    const auto params = readParams();
    if (params.linearPhase != lastLinear.load())
    {
        lastLinear = params.linearPhase;
        triggerAsyncUpdate();
    }
    engine.process (buffer, params);
}

void HittAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (engine.getLatencySamples (lastLinear.load()));
}

//==============================================================================
std::array<int, kNumModules> HittAudioProcessor::getOrder() const
{
    return orderFromIndex ((int) std::lround (p ("order")->load()));
}

void HittAudioProcessor::setOrder (const std::array<int, kNumModules>& order)
{
    setParamPlain ("order", (float) indexFromOrder (order));
}

void HittAudioProcessor::setParamPlain (const juce::String& id, float plain)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
        param->endChangeGesture();
    }
}

void HittAudioProcessor::runMagic()
{
    magicUndo = apvts.copyState();
    const auto& an = engine.analysis;
    MagicInput in;
    in.hasSignal = an.hasSignal.load();
    in.rmsDb = an.rmsDb.load();
    in.peakDb = an.peakDb.load();
    in.lowRatio = an.lowRatio.load();
    in.highRatio = an.highRatio.load();
    in.onsetsPerSec = an.onsetsPerSec.load();
    in.currentOrder = getOrder();
    for (const auto& [id, value] : generateMagic (in, (uint32_t) magicRandom.nextInt()))
        setParamPlain (id, value);
}

void HittAudioProcessor::undoMagic()
{
    if (! magicUndo.isValid()) return;
    for (const auto& d : paramDefs())
    {
        auto child = magicUndo.getChildWithProperty ("id", juce::String (d.id));
        if (child.isValid()) setParamPlain (d.id, (float) child.getProperty ("value"));
    }
    magicUndo = {};
}

//==============================================================================
void HittAudioProcessor::startCalibration()
{
    if (calState == (int) CalState::analysing) return;
    calWritePos = 0;
    calState = (int) CalState::waiting;
    const juce::ScopedLock sl (calLock);
    calMessage = "Play your beat. Listening for 5 seconds...";
}

void HittAudioProcessor::cancelCalibration()
{
    if (calState == (int) CalState::analysing) return;
    calState = (int) CalState::idle;
}

float HittAudioProcessor::getCalProgress() const
{
    return calLength > 0 ? (float) calWritePos.load() / (float) calLength : 0.0f;
}

void HittAudioProcessor::runCalibrationAnalysis()
{
    // 1. how loud is the incoming beat?
    const int n = calLength;
    double ms = 0.0; float pk = 0.0f;
    for (int c = 0; c < 2; ++c)
    {
        const float* d = calBuffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) { ms += (double) d[i] * d[i]; pk = std::max (pk, std::abs (d[i])); }
    }
    const float inRms = gainToDb ((float) std::sqrt (ms / (2.0 * n)));
    const float inPk = gainToDb (pk);
    if (inRms < -60.0f)
    {
        const juce::ScopedLock sl (calLock);
        calMessage = "Auto Cal heard almost nothing. Play your beat and try again.";
        calState = (int) CalState::failed;
        return;
    }

    // 2. input: aim the average level at the internal sweet spot (-18 dBFS RMS)
    float newIn = clampf (-18.0f - inRms, -24.0f, 24.0f);
    newIn = std::min (newIn, -3.0f - inPk); // keep peaks off the top going in
    newIn = clampf (newIn, -24.0f, 24.0f);

    // 3. output: render the 5 seconds through a private copy of HITT with the new
    //    input level, then set the output so it plays back as loud as it came in
    Engine offline;
    const int numCh = std::max (1, std::min (2, getTotalNumOutputChannels()));
    offline.prepare (currentRate, 512, numCh);
    auto params = readParams();
    params.inputDb = newIn;
    params.outputDb = 0.0f;
    juce::AudioBuffer<float> work (numCh, n);
    for (int c = 0; c < numCh; ++c) work.copyFrom (c, 0, calBuffer, c, 0, n);
    offline.process (work, params);

    const int lat = offline.getLatencySamples (params.linearPhase);
    const int from = std::min (n - 1, (int) (currentRate * 0.5) + lat);
    double oms = 0.0, ims = 0.0; float opk = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float* o = work.getReadPointer (c);
        const float* d = calBuffer.getReadPointer (c);
        for (int i = from; i < n; ++i)
        {
            oms += (double) o[i] * o[i]; opk = std::max (opk, std::abs (o[i]));
            ims += (double) d[i - lat] * d[i - lat];
        }
    }
    const float outRms = gainToDb ((float) std::sqrt (oms / std::max (1, numCh * (n - from))));
    const float refRms = gainToDb ((float) std::sqrt (ims / std::max (1, numCh * (n - from))));
    float newOut = clampf (refRms - outRms, -24.0f, 24.0f);
    newOut = std::min (newOut, -0.3f - gainToDb (opk));
    newOut = clampf (newOut, -24.0f, 24.0f);

    {
        const juce::ScopedLock sl (calLock);
        calNewIn = newIn; calNewOut = newOut;
        calMessage = "Calibrated: Input " + juce::String (newIn, 1) + " dB, Output " + juce::String (newOut, 1)
                   + " dB. HITT now plays back as loud as your beat came in.";
    }
    calState = (int) CalState::done;
}

void HittAudioProcessor::timerCallback()
{
    // apply a finished calibration from the message thread
    if (calState == (int) CalState::done)
    {
        float in, out;
        { const juce::ScopedLock sl (calLock); in = calNewIn; out = calNewOut; }
        setParamPlain ("in_gain", in);
        setParamPlain ("out_gain", out);
        calState = (int) CalState::applied; // the editor shows the message
    }
}

//==============================================================================
void HittAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void HittAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* HittAudioProcessor::createEditor() { return new HittAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HittAudioProcessor(); }
