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
    focusSm.prepare (sampleRate, 30.0f);
    hitFast.setTimes (0.2f, 25.0f, sampleRate);
    hitSlow.setTimes (12.0f, 220.0f, sampleRate);
    hitRel = timeToCoeff (70.0f, sampleRate);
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
    inSm.reset (1.0f); mixSm.reset (1.0f); onSm.reset (1.0f); focusSm.reset (0.0f);
    hitFast.reset(); hitSlow.reset(); hitHold = 0.0f;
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
    focusSm.setTarget (clampf (sp.focus, -1.0f, 1.0f));
    if (snap) { onSm.reset (onSm.target); inSm.reset (inSm.target); mixSm.reset (mixSm.target); focusSm.reset (focusSm.target); snap = false; }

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

    // FOCUS: weight the module towards the hits (attack) or the tails (what rings on between hits)
    if (std::abs (focusSm.target) > 1.0e-3f || std::abs (focusSm.value) > 1.0e-3f)
    {
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < numCh; ++c) a = std::max (a, std::abs (dry.getSample (c, i)));
            const float f = hitFast.process (a), s = hitSlow.process (a);
            const float raw = s > 1.0e-6f ? clampf ((gainToDb (f) - gainToDb (s)) / 5.0f, 0.0f, 1.0f) : 0.0f;
            hitHold = raw > hitHold ? raw : raw + hitRel * (hitHold - raw);
            const float fo = focusSm.next();
            const float w = fo < 0.0f ? 1.0f + fo * (1.0f - hitHold) : 1.0f - fo * hitHold;
            mixArr[(size_t) i] *= w;
        }
    }
    else
    {
        // keep the detector warm so a FOCUS move does not start cold
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < numCh; ++c) a = std::max (a, std::abs (dry.getSample (c, i)));
            hitFast.process (a); hitSlow.process (a);
        }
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
    slots[kBite]  = std::make_unique<ModuleSlot> (std::make_unique<BiteModule>(),  IM::detector);
    slots[kVerb]  = std::make_unique<ModuleSlot> (std::make_unique<VerbModule>(),  IM::drive);
    slots[kPitch] = std::make_unique<ModuleSlot> (std::make_unique<PitchModule>(), IM::drive);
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

    inTrim.prepare (sr, 30.0f); outTrim.prepare (sr, 30.0f); orderFade.prepare (sr, 3.0f); mixSm.prepare (sr, 20.0f);
    master.prepare (sr);
    dryDelay.prepare (latencyLP + 8);
    for (auto& d : dryIn) d.assign ((size_t) maxBlock, 0.0f);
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
    inTrim.reset (1.0f); outTrim.reset (1.0f); orderFade.reset (1.0f); mixSm.reset (1.0f);
    master.reset();
    dryDelay.reset();
    dryDelay.setDelay (linear ? latencyLP : 0);
    mixSnap = true;
    anLow.reset(); anHigh.reset(); onFast.reset(); onSlow.reset();
    eAll = eLow = eHigh = pkHold = 0.0f; onHold = 0; onsetRate = 0.0f;
}

int Engine::getLatencySamples (bool linearPhase) const { return linearPhase ? latencyLP : 0; }

void Engine::setLinearPhase (bool lp)
{
    linear = lp;
    for (auto& s : slots) { s->setLinearPhase (lp); s->reset(); }
    dryDelay.reset();
    dryDelay.setDelay (lp ? latencyLP : 0);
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
    mixSm.setTarget (clampf (p.master.mix, 0.0f, 1.0f));
    if (mixSnap) { mixSm.reset (mixSm.target); mixSnap = false; }

    // keep the untouched input for the whole-plugin MIX, delayed to line up with the processed sound
    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < numCh; ++c) dryIn[(size_t) c][(size_t) i] = dryDelay.process (ch[c][i], c);
        dryDelay.advance();
    }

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

    master.process (ch, numCh, n, p.master);

    float op = 0.0f, opc[2] = { 0.0f, 0.0f }; double ms = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float g = outTrim.next() * orderFade.next();
        const float mix = mixSm.next();
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            const float d = dryIn[(size_t) c][(size_t) i];
            float y = d + mix * (ch[c][i] * g - d);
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

//==============================================================================
namespace hitt
{
void MasterStage::prepare (double sampleRate)
{
    sr = sampleRate;
    density.prepare (sr, 30.0f);
    limRel = timeToCoeff (80.0f, sr);
    last = { -1, -1, -1, -99, -99, -1, 1 };
    reset();
}

void MasterStage::reset()
{
    for (auto* b : { &loCut, &lowShelf, &highShelf, &hiCut }) b->reset();
    density.reset (density.target);
    limEnv.fill (0.0f);
    densityGrDb.store (0.0f);
}

void MasterStage::process (float* const* ch, int numCh, int n, const MasterParams& p)
{
    // vintage EQ: low cut, low shelf at 90 Hz, high shelf at 11 kHz, high cut (coefficients follow the knobs per block)
    if (p.loCutHz != last.loCutHz) { loOn = p.loCutHz > 20.5f; if (loOn) loCut.design (Biquad::Type::highpass, sr, p.loCutHz, 0.75); }
    if (p.hiCutHz != last.hiCutHz) { hiOn = p.hiCutHz < 19900.0f; if (hiOn) hiCut.design (Biquad::Type::lowpass, sr, p.hiCutHz, 0.75); }
    if (p.lowDb != last.lowDb) lowShelf.design (Biquad::Type::lowShelf, sr, 90.0, 0.6, p.lowDb);
    if (p.highDb != last.highDb) highShelf.design (Biquad::Type::highShelf, sr, 11000.0, 0.6, p.highDb);
    const bool lowOn = std::abs (p.lowDb) > 0.01f, highOn = std::abs (p.highDb) > 0.01f;
    if (! loOn && last.loCutHz > 20.5f) loCut.reset();
    if (! hiOn && last.hiCutHz < 19900.0f && last.hiCutHz > 0.0f) hiCut.reset();
    last = p;

    if (loOn || lowOn || highOn || hiOn)
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
            {
                float x = ch[c][i];
                if (loOn) x = loCut.process (x, c);
                if (lowOn) x = lowShelf.process (x, c);
                if (highOn) x = highShelf.process (x, c);
                if (hiOn) x = hiCut.process (x, c);
                ch[c][i] = x;
            }

    // DENSITY: drive into a soft saturator, then a fast limiter, for weight and loudness
    density.setTarget (clampf (p.density, 0.0f, 1.0f));
    if (density.target < 1.0e-4f && density.value < 1.0e-4f) { density.reset (0.0f); densityGrDb.store (0.0f); return; }
    // 1x, 2x or 4x: the same stage run again on its own output, each pass a little gentler
    const int stages = p.stack >= 4 ? 4 : (p.stack >= 2 ? 2 : 1);
    const float stageScale = stages == 1 ? 1.0f : (stages == 2 ? 0.9f : 0.65f);
    float maxGr = 0.0f;
    const float ceiling = 0.97f;
    for (int i = 0; i < n; ++i)
    {
        const float d = density.next();
        const float drive = dbToGain (10.0f * d * stageScale), comp = dbToGain (-5.5f * d * stageScale);
        const float amt = d * std::min (1.0f, d * 4.0f);
        float sampleGr = 0.0f;
        for (int st = 0; st < stages; ++st)
        {
            float pk = 0.0f;
            float y[2] {};
            for (int c = 0; c < numCh; ++c)
            {
                const float x = ch[c][i];
                const float s = std::tanh (x * drive * 0.8f) * 1.25f * comp;
                y[c] = x + amt * (s - x);
                pk = std::max (pk, std::abs (y[c]));
            }
            auto& env = limEnv[(size_t) st];
            env = pk > env ? pk : pk + limRel * (env - pk);
            const float g = env > ceiling ? ceiling / env : 1.0f;
            sampleGr += -gainToDb (g);
            for (int c = 0; c < numCh; ++c) ch[c][i] = kneeClip (y[c] * g / ceiling, 0.05f) * ceiling;
        }
        maxGr = std::max (maxGr, sampleGr);
    }
    densityGrDb.store (maxGr);
}
} // namespace hitt
