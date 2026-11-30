#include "Engine.h"

namespace hitt
{
static void storeMax (std::atomic<float>& a, float v) noexcept
{
    float old = a.load (std::memory_order_relaxed);
    while (v > old && ! a.compare_exchange_weak (old, v, std::memory_order_relaxed)) {}
}

//==============================================================================
void ModuleSlot::prepare (double sampleRate, int maxBlock, int numChannels)
{
    module->prepare (sampleRate, maxBlock, numChannels);
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, (juce::uint32) numChannels });
    dryDelay.setMaximumDelayInSamples (4096);
    dry.setSize (numChannels, maxBlock);
    gainArr.assign ((size_t) maxBlock, 1.0f);
    mixArr.assign ((size_t) maxBlock, 1.0f);
    inSm.prepare (sampleRate, 20.0f);
    mixSm.prepare (sampleRate, 20.0f);
    onSm.prepare (sampleRate, 8.0f);
    reset();
}

void ModuleSlot::setLinearPhase (bool lp)
{
    linearMode = lp;
    module->setLinearPhase (lp);
    dryDelay.reset();
    dryDelay.setDelay (module->latency());
}

void ModuleSlot::reset()
{
    module->reset();
    dryDelay.reset();
    dryDelay.setDelay (module->latency());
    inSm.reset (1.0f); mixSm.reset (1.0f); onSm.reset (1.0f);
    needsReset = false;
    snap = true;
    activityState = 0.0f;
    activity.store (0.0f);
}

void ModuleSlot::process (float* const* ch, int numCh, int n, const EngineParams& p, int index)
{
    const auto& sp = p.slot[(size_t) index];
    onSm.setTarget (sp.on ? 1.0f : 0.0f);
    inSm.setTarget (dbToGain (sp.inputDb));
    mixSm.setTarget (clampf (sp.mix, 0.0f, 1.0f));
    if (snap) { onSm.reset (onSm.target); inSm.reset (inSm.target); mixSm.reset (mixSm.target); snap = false; }

    // keep the delayed dry path fed every block, even while bypassed
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
        {
            dryDelay.pushSample (c, ch[c][i]);
            dry.setSample (c, i, dryDelay.popSample (c));
        }

    const bool fullyOff = ! sp.on && onSm.value < 1.0e-4f;
    if (fullyOff)
    {
        onSm.reset (0.0f);
        // Linear Phase: a bypassed module still delays by its latency so the total
        // latency never jumps. Zero Latency: a bypassed module adds no delay at all.
        if (linearMode)
            for (int c = 0; c < numCh; ++c)
                juce::FloatVectorOperations::copy (ch[c], dry.getReadPointer (c), n);
        needsReset = true;
        activityState *= 0.9f;
        activity.store (activityState);
        return;
    }
    if (needsReset) { module->reset(); needsReset = false; }

    for (int i = 0; i < n; ++i)
    {
        gainArr[(size_t) i] = inSm.next();
        mixArr[(size_t) i] = mixSm.next() * onSm.next();
    }

    if (inputMode == InputMode::detector)
        module->detectorGain = inSm.value;
    else
        for (int c = 0; c < numCh; ++c)
            juce::FloatVectorOperations::multiply (ch[c], gainArr.data(), n);

    module->process (ch, numCh, n, p, sp.mode);

    if (inputMode == InputMode::drive)
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i) ch[c][i] /= gainArr[(size_t) i];

    double diff = 0.0, ref = 0.0;
    for (int c = 0; c < numCh; ++c)
    {
        const float* d = dry.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float w = ch[c][i];
            const float y = d[i] + mixArr[(size_t) i] * (w - d[i]);
            ch[c][i] = y;
            diff += (double) (y - d[i]) * (y - d[i]);
            ref += (double) d[i] * d[i];
        }
    }
    const float a = ref > 1.0e-9 ? clampf ((float) std::sqrt (diff / ref), 0.0f, 1.0f) : 0.0f;
    activityState = a > activityState ? a : activityState * 0.92f + a * 0.08f;
    activity.store (activityState);
}

//==============================================================================
Engine::Engine()
{
    using IM = ModuleSlot::InputMode;
    slots[kPunch] = std::make_unique<ModuleSlot> (std::make_unique<PunchModule>(), IM::drive);
    slots[kComp]  = std::make_unique<ModuleSlot> (std::make_unique<CompModule>(),  IM::drive);
    slots[kSat]   = std::make_unique<ModuleSlot> (std::make_unique<SatModule>(),   IM::drive);
    slots[kSub]   = std::make_unique<ModuleSlot> (std::make_unique<SubModule>(),   IM::detector);
    slots[kAir]   = std::make_unique<ModuleSlot> (std::make_unique<AirModule>(),   IM::drive);
    slots[kClip]  = std::make_unique<ModuleSlot> (std::make_unique<ClipModule>(),  IM::push);
}

void Engine::prepare (double sampleRate, int maximumBlock, int numChannels)
{
    sr = sampleRate;
    maxBlock = std::max (16, maximumBlock);
    nch = std::clamp (numChannels, 1, 2);
    for (auto& s : slots) s->prepare (sr, maxBlock, nch);

    // latency of linear-phase mode, measured from the modules themselves
    latencyLP = 0;
    {
        float total = 0.0f;
        for (auto& s : slots) { s->setLinearPhase (true); total += s->latency(); }
        latencyLP = (int) std::lround (total);
        for (auto& s : slots) s->setLinearPhase (linear);
    }

    inTrim.prepare (sr, 30.0f); outTrim.prepare (sr, 30.0f); orderFade.prepare (sr, 3.0f);
    anLow.design (Biquad::Type::lowpass, sr, 150.0, 0.707);
    anHigh.design (Biquad::Type::highpass, sr, 5000.0, 0.707);
    anC = timeToCoeff (2000.0f, sr);
    pkC = timeToCoeff (3000.0f, sr);
    onFast.setTimes (0.5f, 20.0f, sr); onSlow.setTimes (25.0f, 150.0f, sr);
    onsetC = timeToCoeff (4000.0f, sr);
    prepared = true;
    reset();
}

void Engine::reset()
{
    for (auto& s : slots) s->reset();
    inTrim.reset (1.0f); outTrim.reset (1.0f); orderFade.reset (1.0f);
    anLow.reset(); anHigh.reset(); onFast.reset(); onSlow.reset();
    eAll = eLow = eHigh = pkHold = 0.0f; onHold = 0; onsetRate = 0.0f;
}

int Engine::getLatencySamples (bool linearPhase) const { return linearPhase ? latencyLP : 0; }

void Engine::setLinearPhase (bool lp)
{
    linear = lp;
    for (auto& s : slots) { s->setLinearPhase (lp); s->reset(); }
}

void Engine::process (juce::AudioBuffer<float>& buffer, const EngineParams& p)
{
    juce::ScopedNoDenormals noDenormals;
    if (! prepared) return;
    if (p.linearPhase != linear) setLinearPhase (p.linearPhase);

    const int numCh = std::min (buffer.getNumChannels(), nch);
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = std::min (maxBlock, total - start);
        float* ptrs[2] = { buffer.getWritePointer (0, start), numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };
        processChunk (ptrs, numCh, n, p);
    }
}

void Engine::processChunk (float* const* ch, int numCh, int n, const EngineParams& p)
{
    inTrim.setTarget (dbToGain (p.inputDb));
    outTrim.setTarget (dbToGain (p.outputDb));

    float ip = 0.0f, ipc[2] = { 0.0f, 0.0f };
    const int scopeStart = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const float g = inTrim.next();
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            ch[c][i] *= g;
            const float a = std::abs (ch[c][i]);
            ip = std::max (ip, a); ipc[c] = std::max (ipc[c], a);
            mono += ch[c][i];
        }
        scopePre[(size_t) ((scopeStart + i) & (scopeSize - 1))].store (mono / (float) numCh, std::memory_order_relaxed);
    }
    inPeak.store (ip);
    for (int c = 0; c < 2; ++c) storeMax (inPeakCh[(size_t) c], ipc[std::min (c, numCh - 1)]);
    analyse (ch, numCh, n);

    // a new module order fades out, swaps, and fades back in (a few milliseconds)
    if (p.order != pendingOrder) pendingOrder = p.order;
    const bool swapping = pendingOrder != currentOrder;
    orderFade.setTarget (swapping ? 0.0f : 1.0f);
    if (swapping && orderFade.value < 0.01f) { currentOrder = pendingOrder; orderFade.setTarget (1.0f); }

    for (int idx : currentOrder)
        slots[(size_t) idx]->process (ch, numCh, n, p, idx);

    float op = 0.0f, opc[2] = { 0.0f, 0.0f }; double ms = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float g = outTrim.next() * orderFade.next();
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            float y = ch[c][i] * g;
            if (! std::isfinite (y)) y = 0.0f;
            ch[c][i] = y;
            op = std::max (op, std::abs (y)); opc[c] = std::max (opc[c], std::abs (y));
            ms += (double) y * y;
            mono += y;
        }
        scopePost[(size_t) ((scopeStart + i) & (scopeSize - 1))].store (mono / (float) numCh, std::memory_order_relaxed);
    }
    scopePos.store ((scopeStart + n) & (scopeSize - 1), std::memory_order_release);
    outPeak.store (op);
    for (int c = 0; c < 2; ++c) storeMax (outPeakCh[(size_t) c], opc[std::min (c, numCh - 1)]);
    outRms.store ((float) std::sqrt (ms / std::max (1, n * numCh)));
}

void Engine::analyse (float* const* ch, int numCh, int n)
{
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        for (int c = 0; c < numCh; ++c) m += ch[c][i];
        m /= (float) numCh;
        const float l = anLow.process (m, 0), h = anHigh.process (m, 0);
        eAll = m * m + anC * (eAll - m * m);
        eLow = l * l + anC * (eLow - l * l);
        eHigh = h * h + anC * (eHigh - h * h);
        const float a = std::abs (m);
        pkHold = a > pkHold ? a : pkHold * pkC;

        const float f = onFast.process (a), s = onSlow.process (a);
        float hit = 0.0f;
        if (onHold > 0) --onHold;
        else if (f > 0.01f && f > s * 1.8f) { hit = 1.0f; onHold = (int) (0.06 * sr); }
        onsetRate = hit * (float) sr + onsetC * (onsetRate - hit * (float) sr) ; // leaky impulse average
    }
    const bool sig = eAll > 1.0e-7f;
    analysis.hasSignal.store (sig);
    analysis.rmsDb.store (gainToDb (std::sqrt (eAll)));
    analysis.peakDb.store (gainToDb (pkHold));
    analysis.lowRatio.store (sig ? clampf (eLow / eAll, 0.0f, 1.0f) : 0.0f);
    analysis.highRatio.store (sig ? clampf (eHigh / eAll, 0.0f, 1.0f) : 0.0f);
    analysis.onsetsPerSec.store (onsetRate);
}
} // namespace hitt
