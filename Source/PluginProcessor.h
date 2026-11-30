#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/Engine.h"
#include "ParamDefs.h"

class HittAudioProcessor final : public juce::AudioProcessor,
                                 private juce::AsyncUpdater,
                                 private juce::Timer,
                                 private juce::AudioProcessorParameter::Listener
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
    double getTailLengthSeconds() const override { return 8.0; }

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

    // ---- presets (factory and your own)
    struct PresetInfo { juce::String name, category, style; int factoryIndex = -1; juce::File file; };
    const std::vector<PresetInfo>& getPresets() const { return presets; }
    void refreshUserPresets();
    void loadPreset (int index);
    /** Saves the current settings as one of your presets. Returns an empty string, or what went wrong. */
    juce::String saveUserPreset (const juce::String& name);
    void rollPreset();
    juce::String getPresetName() const { return apvts.state.getProperty ("presetName", "Default").toString(); }
    juce::String getPresetCategory() const;
    bool isFavourite (const juce::String& name) const { return favourites.contains (name); }
    void toggleFavourite (const juce::String& name);
    static juce::File presetFolder();

    // ---- module locks: a locked module keeps its settings while you browse presets, ROLL or MAGIC
    bool isLocked (int m) const { return (((int) apvts.state.getProperty ("locks", 0)) >> m) & 1; }
    void setLocked (int m, bool locked);
    bool anyLocked() const { return (int) apvts.state.getProperty ("locks", 0) != 0; }

    // ---- snapshots A to D
    int getActiveSnapshot() const { return juce::jlimit (0, 3, (int) apvts.state.getProperty ("snapshot", 0)); }
    bool snapshotHasData (int i) const;
    void selectSnapshot (int i);
    void copySnapshotTo (int i);

    // ---- undo and redo
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();

    // ---- BITE: your own sample
    juce::String loadBiteSample (const juce::File& f);   // empty string = ok
    juce::String getBiteSampleName() const { return juce::File (apvts.state.getProperty ("biteSample").toString()).getFileNameWithoutExtension(); }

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

    using Values = std::vector<float>;   // every parameter's plain value, in paramDefs() order
    Values captureValues() const;
    void applyValues (const Values& v, bool respectLocks, bool keepLevels);
    void applyPresetValues (const std::vector<std::pair<std::string, float>>& v, bool respectLocks);
    void pushUndo (Values before, juce::String beforeName = {});
    juce::ValueTree snapshotTree (int i, bool create);
    void saveFavourites() const;

    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override;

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

    juce::Random magicRandom;

    std::vector<PresetInfo> presets;
    juce::StringArray favourites;
    struct UndoEntry { Values values; juce::String name; };
    std::vector<UndoEntry> undoStack, redoStack;
    Values gestureStart;
    int gestureDepth = 0;
    bool applyingBulk = false;
    juce::CriticalSection sampleLock;
    juce::String pendingSamplePath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HittAudioProcessor)
};
