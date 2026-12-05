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
    bool acceptsMidi() const override { return true; }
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

    // ---- MORPH: blend from the active snapshot to another one
    static bool isMorphParam (const juce::String& id);
    int getMorphTarget() const;
    /** True when the target is another snapshot that holds settings, so MORPH has something to blend to. */
    bool morphTargetReady() const;
    /** The preset name a snapshot was made from, or empty. */
    juce::String getSnapshotName (int i) const;

    // ---- SIMPLE or FULL view (new instances open in SIMPLE, sessions from before 0.5 in FULL)
    bool isSimpleView() const { return (bool) apvts.state.getProperty ("uiSimple", true); }
    void setSimpleView (bool simple) { apvts.state.setProperty ("uiSimple", simple, nullptr); }

    // ---- undo and redo
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();

    // ---- MIDI learn: right-click a knob, move a knob on your controller
    /** The next CC that arrives drives this parameter. */
    void startMidiLearn (const std::string& id);
    void cancelMidiLearn() { learnParam.store (-1); }
    void forgetMidi (const std::string& id);
    /** "CC 21, channel 1", or empty when nothing drives it. */
    juce::String midiLabel (const std::string& id) const;
    /** The parameter waiting for a CC, or empty. */
    std::string learningParam() const;
    /** Goes up by one each time a CC is learned, so the screen can say so. */
    int learnCount() const { return learnSerial.load(); }
    std::string lastLearned() const;
    juce::ValueTree midiMapTree() const;
    void loadMidiMap (const juce::ValueTree&);

    // ---- MOVE: GROOVE and LFO, dragged onto knobs
    static constexpr int maxMoves = 8;
    enum MoveSource { moveGroove = 0, moveLfo = 1 };
    struct MoveAssign
    {
        int param = -1; int source = moveGroove; float depth = 0.0f;
        bool operator== (const MoveAssign& o) const { return param == o.param && source == o.source && depth == o.depth; }
    };
    static bool canBeMoved (const std::string& paramId);
    /** Index of the MOVE slot driving this knob, or -1. */
    int findMove (const std::string& paramId) const;
    const MoveAssign& getMove (int slot) const { return moves[(size_t) juce::jlimit (0, maxMoves - 1, slot)]; }
    /** Assigns a source to a knob. Returns an empty string, or why it could not. */
    juce::String assignMove (const std::string& paramId, int source);
    void setMoveDepth (const std::string& paramId, float depth);
    void removeMove (const std::string& paramId);
    void clearMoves();
    int countMoves() const;
    /** The knob's value right now, including the movement (0..1 of its range). */
    float getMovedValue (int slot) const { return moveNow[(size_t) juce::jlimit (0, maxMoves - 1, slot)].load(); }
    float getSourceValue (int source) const { return source == moveLfo ? lfoNow.load() : grooveNow.load(); }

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
    struct MoveOffsets { std::array<int, maxMoves> param {}; std::array<float, maxMoves> offset {}; int count = 0; };
    hitt::EngineParams readParams (const MoveOffsets* moved = nullptr) const;
    void updateMoveSources (const juce::AudioBuffer<float>& input, MoveOffsets& out);
    void publishMoves();
    void applyMoves (const std::vector<MoveAssign>& incoming, bool respectLocks);
    void loadMovesFromState();
    static std::string moveToString (const MoveAssign& a);
    static MoveAssign moveFromString (const juce::String& s);
    void setParamPlain (const juce::String& id, float plain);
    void updateMorphTarget();
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void runCalibrationAnalysis();
    void handleMidi (const juce::MidiBuffer&);
    static constexpr int numCcSlots = 16 * 128;
    std::array<std::atomic<int>, numCcSlots> ccMap;
    std::atomic<int> learnParam { -1 }, lastLearnedParam { -1 }, learnSerial { 0 };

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
    std::unordered_map<std::string, int> paramIndex;
    std::vector<juce::RangedAudioParameter*> rangedParams;
    std::vector<std::atomic<float>*> rawByIndex;

    // MOVE (moves[] belongs to the message thread, moveRt is what the audio thread reads)
    std::array<MoveAssign, maxMoves> moves {};
    struct MoveRt { std::atomic<int> param { -1 }, source { 0 }; std::atomic<float> depth { 0.0f }; };
    std::array<MoveRt, maxMoves> moveRt;
    std::array<std::atomic<float>, maxMoves> moveNow {};
    std::atomic<float> grooveNow { 0.0f }, lfoNow { 0.0f };
    hitt::GrooveFollower groove;
    double lfoPhase = 0.0;
    float lfoRandom = 0.0f, lfoRandomTarget = 0.0f, lfoLastPhase = 0.0f;
    juce::Random lfoRng { 0x4c464f };
    std::atomic<float>* p (const std::string& id) const { return paramMap.at (id); }

    // MORPH target: written on the message thread under morphLock, copied by the audio thread when it can
    juce::SpinLock morphLock;
    hitt::EngineParams morphTarget, morphTargetRt;
    bool morphValid = false, morphValidRt = false;
    int morphSerial = 0, morphSerialRt = -1;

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
