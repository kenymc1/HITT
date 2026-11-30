#pragma once
// HITT - the processing engine: six module slots in a user-defined order.
// It has no dependency on the plugin wrapper, so it can be unit tested and
// run offline (auto-calibration renders a copy of it on a background thread).
#include "Modules.h"
#include <memory>
#include <array>
#include <atomic>

namespace hitt
{
/** Wraps one module with input drive, dry/wet, bypass and latency-aligned dry path. */
class ModuleSlot
{
public:
    enum class InputMode { drive, push, detector };

    ModuleSlot (std::unique_ptr<ModuleBase> m, InputMode im) : module (std::move (m)), inputMode (im) {}

    void prepare (double sampleRate, int maxBlock, int numChannels);
    void setLinearPhase (bool lp);
    void reset();
    float latency() const { return module->latency(); }
    void process (float* const* ch, int numCh, int n, const EngineParams& p, int index);

    ModuleBase& getModule() { return *module; }
    std::atomic<float> activity { 0.0f }; // how much this module is changing the sound (0..1)

private:
    std::unique_ptr<ModuleBase> module;
    InputMode inputMode;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> dryDelay { 4096 };
    juce::AudioBuffer<float> dry;
    std::vector<float> gainArr, mixArr;
    Smoother inSm, mixSm, onSm;
    bool needsReset = false, linearMode = false, snap = true;
    float activityState = 0.0f;
};

/** Running statistics of the incoming audio, used by MAGIC. */
struct AudioAnalysis
{
    std::atomic<float> rmsDb { -100.0f }, peakDb { -100.0f };
    std::atomic<float> lowRatio { 0.0f }, highRatio { 0.0f }, onsetsPerSec { 0.0f };
    std::atomic<bool> hasSignal { false };
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int maxBlock, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& params);

    /** Latency reported to the host for a phase mode. Zero Latency mode reports 0. */
    int getLatencySamples (bool linearPhase) const;
    bool isLinearPhase() const noexcept { return linear; }

    ModuleSlot& getSlot (int index) { return *slots[(size_t) index]; }

    // Meters, safe to read from the UI thread.
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, outRms { 0 };
    AudioAnalysis analysis;

    /** Per-channel peaks since the UI last read them (the UI takes them with exchange (0)). */
    std::array<std::atomic<float>, 2> inPeakCh {}, outPeakCh {};

    /** Recent mono audio before and after the modules, for the spectrum analyser. */
    static constexpr int scopeSize = 8192;
    std::array<std::atomic<float>, scopeSize> scopePre {}, scopePost {};
    std::atomic<int> scopePos { 0 };

private:
    void processChunk (float* const* ch, int numCh, int n, const EngineParams& p);
    void setLinearPhase (bool lp);
    void analyse (float* const* ch, int numCh, int n);

    std::array<std::unique_ptr<ModuleSlot>, kNumModules> slots;
    std::array<int, kNumModules> currentOrder { 0, 1, 2, 3, 4, 5 }, pendingOrder { 0, 1, 2, 3, 4, 5 };
    double sr = 44100.0;
    int maxBlock = 512, nch = 2;
    bool linear = false, prepared = false;
    Smoother inTrim, outTrim, orderFade;
    int latencyLP = 0;

    // analysis state
    Biquad anLow, anHigh;
    float eAll = 0, eLow = 0, eHigh = 0, pkHold = 0, anC = 0, pkC = 0;
    EnvFollower onFast, onSlow;
    int onHold = 0; float onsetRate = 0, onsetC = 0;
};
} // namespace hitt
