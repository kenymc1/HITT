#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/Engine.h"
#include "ParamDefs.h"

class HittAudioProcessor final : public juce::AudioProcessor,
                                 private juce::AsyncUpdater,
                                 private juce::Timer
{
public:
    HittAudioProcessor();
    ~HittAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    hitt::Engine& getEngine() { return engine; }

    // ---- module order
    std::array<int, hitt::kNumModules> getOrder() const;
    void setOrder (const std::array<int, hitt::kNumModules>& order);

    // ---- MAGIC
    void runMagic();
    bool canUndoMagic() const { return magicUndo.isValid(); }
    void undoMagic();

    // ---- Auto calibration
    enum class CalState { idle, waiting, listening, analysing, done, applied, failed };
    void startCalibration();
    void cancelCalibration();
    CalState getCalState() const { return (CalState) calState.load(); }
    float getCalProgress() const;
    juce::String getCalMessage() const { const juce::ScopedLock sl (calLock); return calMessage; }

    static constexpr float calSeconds = 5.0f;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    hitt::EngineParams readParams() const;
    void setParamPlain (const juce::String& id, float plain);
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void runCalibrationAnalysis();

    hitt::Engine engine;
    std::vector<std::pair<std::string, std::atomic<float>*>> rawParams;
    std::unordered_map<std::string, std::atomic<float>*> paramMap;
    std::atomic<float>* p (const std::string& id) const { return paramMap.at (id); }

    std::atomic<bool> lastLinear { false };
    double currentRate = 44100.0;
    int currentBlock = 512;

    // calibration
    std::atomic<int> calState { (int) CalState::idle };
    juce::AudioBuffer<float> calBuffer;
    std::atomic<int> calWritePos { 0 };
    int calLength = 0;
    juce::CriticalSection calLock;
    juce::String calMessage;
    float calNewIn = 0.0f, calNewOut = 0.0f;
    juce::ThreadPool calPool { 1 };

    juce::ValueTree magicUndo;
    juce::Random magicRandom;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HittAudioProcessor)
};
