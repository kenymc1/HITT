#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginEditor.h"
#include "Magic.h"
#include "Presets.h"

using namespace hitt;

static juce::String formatValue (const ParamDef& d, float v)
{
    if (d.id == "eq_locut" && v < 20.5f) return "Off";
    if (d.id == "eq_hicut" && v > 19900.0f) return "Off";
    if (d.unit == "%")  return juce::String (juce::roundToInt (v)) + "%";
    if (d.unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (d.unit == "ms") return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
    if (d.unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    if (d.unit == "st") { const int st = juce::roundToInt (v); return (st > 0 ? "+" : "") + juce::String (st) + " st"; }
    if (d.unit == "ct") { const int ct = juce::roundToInt (v); return (ct > 0 ? "+" : "") + juce::String (ct) + " ct"; }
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
                juce::NormalisableRange<float> range (d.min, d.max, d.step);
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
    for (auto& a : ccMap) a.store (-1);
    for (const auto& d : paramDefs())
    {
        paramIndex[d.id] = (int) rangedParams.size();
        rangedParams.push_back (apvts.getParameter (d.id));
        paramMap[d.id] = apvts.getRawParameterValue (d.id);
        rawByIndex.push_back (paramMap[d.id]);
        apvts.getParameter (d.id)->addListener (this);
    }
    {
        const auto fav = presetFolder().getChildFile ("favourites.txt");
        if (fav.existsAsFile()) favourites.addLines (fav.loadFileAsString());
        favourites.removeEmptyStrings();
        if (! fav.existsAsFile()) favourites.add ("Lo-Fi Tape");
    }
    refreshUserPresets();
    startTimerHz (10);
}

HittAudioProcessor::~HittAudioProcessor()
{
    for (const auto& d : paramDefs()) apvts.getParameter (d.id)->removeListener (this);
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
    groove.prepare (sampleRate);
    const bool lp = p ("quality")->load() > 0.5f;
    lastLinear = lp;
    setLatencySamples (engine.getLatencySamples (lp));

    calLength = (int) (sampleRate * calSeconds);
    calBuffer.setSize (2, calLength);
    calBuffer.clear();
}

/** Every parameter's plain value in, the engine's settings out. v (id) gives a parameter's plain value. */
template <typename Get>
static EngineParams buildParams (Get&& v)
{
    EngineParams e;
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& s = e.slot[(size_t) m];
        s.on = v (pid (m, "on")) > 0.5f;
        s.inputDb = v (pid (m, "in"));
        s.mix = v (pid (m, "mix")) * 0.01f;
        s.mode = (int) std::lround (v (pid (m, "mode")));
        s.focus = v (pid (m, "zone")) * 0.01f;
    }
    e.punch = { v ("punch_weight") * 0.01f, v ("punch_bite") * 0.01f, v ("punch_bloom") * 0.01f, v ("punch_ring") * 0.01f };
    e.comp  = { v ("comp_squeeze") * 0.01f, v ("comp_speed") * 0.01f, v ("comp_breathe") * 0.01f, v ("comp_tilt") * 0.01f,
                v ("comp_lift") * 0.01f };
    e.sat   = { v ("sat_edge") * 0.01f, v ("sat_warmth") * 0.01f, v ("sat_guard") * 0.01f, v ("sat_age") * 0.01f, v ("sat_flutter") * 0.01f };
    e.sub   = { v ("sub_tune"), v ("sub_decay"), v ("sub_color") * 0.01f, v ("sub_lowcut"), v ("sub_duck") * 0.01f, v ("sub_level"), v ("sub_sens") * 0.01f };
    e.air   = { v ("air_amount") * 0.01f, v ("air_focus"), v ("air_smooth") * 0.01f, v ("air_width") * 0.01f };
    e.clip  = { v ("clip_ceiling"), v ("clip_soft") * 0.01f, v ("clip_grit") * 0.01f, v ("clip_sheen") * 0.01f };
    e.bite  = { v ("bite_amount") * 0.01f, v ("bite_length"), v ("bite_tone") * 0.01f, v ("bite_trigger"), v ("bite_width") * 0.01f };
    e.verb  = { v ("verb_size") * 0.01f, v ("verb_decay") * 0.001f, v ("verb_predelay"), v ("verb_tone") * 0.01f, v ("verb_duck") * 0.01f,
                v ("verb_width") * 0.01f };
    e.pitch = { v ("pitch_semis"), v ("pitch_fine"), v ("pitch_body") * 0.01f, v ("pitch_drift") * 0.01f, v ("pitch_glide") };
    {
        const int st = (int) std::lround (v ("master_stack"));
        e.master = { v ("master_mix") * 0.01f, v ("master_density") * 0.01f, v ("eq_locut"), v ("eq_low"), v ("eq_high"), v ("eq_hicut"),
                     st >= 2 ? 4 : (st == 1 ? 2 : 1) };
    }
    e.inputDb = v ("in_gain");
    e.outputDb = v ("out_gain");
    e.linearPhase = v ("quality") > 0.5f;
    e.order = orderFromIndex ((int) std::lround (v ("order")));
    applyMacros (e, { v ("simple_punch") * 0.01f, v ("simple_body") * 0.01f, v ("simple_crunch") * 0.01f,
                      v ("simple_shine") * 0.01f, v ("simple_space") * 0.01f });
    applyIntensity (e, v ("intensity") * 0.01f);
    return e;
}

EngineParams HittAudioProcessor::readParams (const MoveOffsets* moved) const
{
    auto v = [this, moved] (const std::string& id)
    {
        float raw = p (id)->load();
        if (moved != nullptr && moved->count > 0)
        {
            const int idx = paramIndex.at (id);
            for (int k = 0; k < moved->count; ++k)
                if (moved->param[(size_t) k] == idx)
                {
                    auto* rp = rangedParams[(size_t) idx];
                    raw = rp->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rp->convertTo0to1 (raw) + moved->offset[(size_t) k]));
                }
        }
        return raw;
    };
    return buildParams (v);
}

void HittAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    handleMidi (midi);
    midi.clear();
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

    MoveOffsets moved;
    updateMoveSources (buffer, moved);
    auto params = readParams (&moved);
    // MORPH: blend towards the chosen snapshot (prepared on the message thread)
    if (const float morph = p ("morph")->load() * 0.01f; morph > 1.0e-4f)
    {
        {
            const juce::SpinLock::ScopedTryLockType lock (morphLock);
            if (lock.isLocked() && morphSerialRt != morphSerial)
            {
                morphTargetRt = morphTarget;
                morphValidRt = morphValid;
                morphSerialRt = morphSerial;
            }
        }
        if (morphValidRt) params = morphParams (params, morphTargetRt, morph);
    }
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
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    const auto& an = engine.analysis;
    MagicInput in;
    in.hasSignal = an.hasSignal.load();
    in.rmsDb = an.rmsDb.load();
    in.peakDb = an.peakDb.load();
    in.lowRatio = an.lowRatio.load();
    in.highRatio = an.highRatio.load();
    in.onsetsPerSec = an.onsetsPerSec.load();
    in.currentOrder = getOrder();
    applyingBulk = true;
    for (const auto& [id, value] : generateMagic (in, (uint32_t) magicRandom.nextInt()))
    {
        const auto& d = *std::find_if (paramDefs().begin(), paramDefs().end(), [&id] (const ParamDef& x) { return x.id == id; });
        if (d.module >= 0 && isLocked (d.module)) continue;
        if (id == "order" && anyLocked()) continue;
        setParamPlain (id, value);
    }
    applyingBulk = false;
    apvts.state.setProperty ("presetName", "MAGIC", nullptr);
    pushUndo (before, beforeName);
}

//==============================================================================
// Undo and redo keep whole settings, so one step puts back a knob move, a preset, MAGIC or ROLL.
HittAudioProcessor::Values HittAudioProcessor::captureValues() const
{
    Values v;
    v.reserve (paramDefs().size() + 3 * maxMoves);
    for (const auto& d : paramDefs()) v.push_back (p (d.id)->load());
    for (const auto& m : moves) { v.push_back ((float) m.param); v.push_back ((float) m.source); v.push_back (m.depth); }
    return v;
}

void HittAudioProcessor::applyValues (const Values& v, bool respectLocks, bool keepLevels)
{
    const auto& defs = paramDefs();
    if (v.size() != defs.size() && v.size() != defs.size() + 3 * maxMoves) return;
    applyingBulk = true;
    for (size_t i = 0; i < defs.size(); ++i)
    {
        const auto& d = defs[i];
        if (d.id == "quality" || isMorphParam (d.id)) continue;   // MORPH is a performance control, not part of a sound
        if (keepLevels && (d.id == "in_gain" || d.id == "out_gain")) continue;
        if (respectLocks && d.module >= 0 && isLocked (d.module)) continue;
        if (respectLocks && d.id == "order" && anyLocked()) continue;
        if (std::abs (p (d.id)->load() - v[i]) > 1.0e-6f) setParamPlain (d.id, v[i]);
    }
    applyingBulk = false;
    if (v.size() > defs.size())
    {
        std::vector<MoveAssign> incoming;
        for (int k = 0; k < maxMoves; ++k)
        {
            const size_t o = defs.size() + 3 * (size_t) k;
            MoveAssign a { (int) std::lround (v[o]), (int) std::lround (v[o + 1]), v[o + 2] };
            if (a.param >= 0 && a.param < (int) defs.size()) incoming.push_back (a);
        }
        applyMoves (incoming, respectLocks);
    }
}

void HittAudioProcessor::applyMoves (const std::vector<MoveAssign>& incoming, bool respectLocks)
{
    // a locked module keeps its own movement; everything else takes the incoming movement
    auto lockedParam = [this, respectLocks] (int idx)
    {
        if (! respectLocks || idx < 0) return false;
        const int m = paramDefs()[(size_t) idx].module;
        return m >= 0 && isLocked (m);
    };
    std::array<MoveAssign, maxMoves> next {};
    int k = 0;
    for (const auto& m : moves) if (m.param >= 0 && lockedParam (m.param) && k < maxMoves) next[(size_t) k++] = m;
    for (const auto& m : incoming)
    {
        if (k >= maxMoves || lockedParam (m.param)) continue;
        bool dup = false;
        for (int j = 0; j < k; ++j) dup = dup || next[(size_t) j].param == m.param;
        if (! dup) next[(size_t) k++] = m;
    }
    if (next == moves) return;
    moves = next;
    publishMoves();
}

void HittAudioProcessor::applyPresetValues (const std::vector<std::pair<std::string, float>>& values, bool respectLocks)
{
    Values v;
    for (const auto& d : paramDefs())
    {
        float x = d.def;
        for (const auto& [id, val] : values) if (id == d.id) x = val;
        v.push_back (x);
    }
    applyValues (v, respectLocks, true);
}

void HittAudioProcessor::pushUndo (Values before, juce::String beforeName)
{
    if (before == captureValues()) return;
    undoStack.push_back ({ std::move (before), beforeName.isNotEmpty() ? beforeName : getPresetName() });
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void HittAudioProcessor::parameterGestureChanged (int index, bool starting)
{
    if (applyingBulk || ! juce::MessageManager::existsAndIsCurrentThread()) return;
    if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (getParameters()[index]))
        if (isMorphParam (prm->getParameterID())) return;   // riding MORPH is not an undo step
    if (starting)
    {
        if (gestureDepth++ == 0) gestureStart = captureValues();
    }
    else if (gestureDepth > 0 && --gestureDepth == 0)
        pushUndo (std::move (gestureStart));
}

void HittAudioProcessor::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back ({ captureValues(), getPresetName() });
    auto e = std::move (undoStack.back());
    undoStack.pop_back();
    applyValues (e.values, false, false);
    apvts.state.setProperty ("presetName", e.name, nullptr);
}

void HittAudioProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back ({ captureValues(), getPresetName() });
    auto e = std::move (redoStack.back());
    redoStack.pop_back();
    applyValues (e.values, false, false);
    apvts.state.setProperty ("presetName", e.name, nullptr);
}

//==============================================================================
juce::File HittAudioProcessor::presetFolder()
{
   #if JUCE_MAC
    const auto root = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets");
    const auto folder = root.getChildFile ("McEastlandAudio/HITT"), old = root.getChildFile ("McEastland Media Group/HITT");
   #else
    const auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    const auto folder = root.getChildFile ("McEastlandAudio/HITT/Presets"), old = root.getChildFile ("McEastland Media Group/HITT/Presets");
   #endif
    // presets saved before the McEastlandAudio name are copied over once, so nobody loses them
    if (! folder.isDirectory() && old.isDirectory())
        old.copyDirectoryTo (folder);
    return folder;
}

void HittAudioProcessor::refreshUserPresets()
{
    presets.clear();
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        presets.push_back ({ f[(size_t) i].name, f[(size_t) i].category, f[(size_t) i].style, i, {} });
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.hittpreset");
    files.sort();
    for (const auto& file : files)
        if (auto xml = juce::XmlDocument::parse (file))
            presets.push_back ({ xml->getStringAttribute ("name", file.getFileNameWithoutExtension()), "Yours",
                                 xml->getStringAttribute ("style"), -1, file });
}

juce::String HittAudioProcessor::getPresetCategory() const
{
    const auto name = getPresetName();
    for (const auto& pr : presets) if (pr.name == name) return pr.category;
    return {};
}

void HittAudioProcessor::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& pr = presets[(size_t) index];
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    std::vector<MoveAssign> presetMoves;
    if (pr.factoryIndex >= 0)
        applyPresetValues (factoryPresets()[(size_t) pr.factoryIndex].values, true);
    else if (auto xml = juce::XmlDocument::parse (pr.file))
    {
        const bool from03 = xml->getStringAttribute ("version").startsWith ("0.3");
        std::vector<std::pair<std::string, float>> vals;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = e->getStringAttribute ("id").toStdString();
            float val = (float) e->getDoubleAttribute ("value");
            if (id == "order" && from03) val = (float) migrateOrderFrom8 ((int) std::lround (val));
            vals.emplace_back (id, val);
        }
        applyPresetValues (vals, true);
        for (auto* e : xml->getChildWithTagNameIterator ("MOVE"))
        {
            const auto a = moveFromString (e->getStringAttribute ("assign"));
            if (a.param >= 0) presetMoves.push_back (a);
        }
    }
    applyMoves (presetMoves, true);
    apvts.state.setProperty ("presetName", pr.name, nullptr);
    pushUndo (before, beforeName);
}

juce::String HittAudioProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty()) return "Give the preset a name first.";
    const auto folder = presetFolder();
    if (! folder.createDirectory()) return "Couldn't create the preset folder " + folder.getFullPathName();
    juce::XmlElement xml ("HittPreset");
    xml.setAttribute ("name", name);
    xml.setAttribute ("version", JucePlugin_VersionString);
    for (const auto& d : paramDefs())
    {
        if (d.id == "quality" || d.id == "in_gain" || d.id == "out_gain") continue;
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", juce::String (d.id));
        e->setAttribute ("value", (double) p (d.id)->load());
    }
    for (const auto& m : moves)
        if (m.param >= 0) xml.createNewChildElement ("MOVE")->setAttribute ("assign", juce::String (moveToString (m)));
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name) + ".hittpreset");
    if (! xml.writeTo (file)) return "Couldn't write " + file.getFullPathName();
    refreshUserPresets();
    apvts.state.setProperty ("presetName", name, nullptr);
    return {};
}

void HittAudioProcessor::rollPreset()
{
    // a random factory preset as the starting point, then every unlocked knob nudged a little
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    const auto& f = factoryPresets();
    int pick = 1 + magicRandom.nextInt ((int) f.size() - 1);
    if (juce::String (f[(size_t) pick].name) == getPresetName()) pick = 1 + (pick % ((int) f.size() - 1));
    applyPresetValues (f[(size_t) pick].values, true);
    applyMoves ({}, true);
    applyingBulk = true;
    for (const auto& d : paramDefs())
    {
        if (d.kind != ParamDef::Float || d.module < 0 || isLocked (d.module)) continue;
        if (d.id == pid (d.module, "in") || d.id == pid (d.module, "mix") || d.id == "sub_level") continue;
        const float range = d.max - d.min;
        setParamPlain (d.id, juce::jlimit (d.min, d.max, p (d.id)->load() + range * 0.1f * (magicRandom.nextFloat() * 2.0f - 1.0f)));
    }
    applyingBulk = false;
    apvts.state.setProperty ("presetName", juce::String ("ROLL from ") + f[(size_t) pick].name, nullptr);
    pushUndo (before, beforeName);
}

void HittAudioProcessor::toggleFavourite (const juce::String& name)
{
    if (favourites.contains (name)) favourites.removeString (name); else favourites.add (name);
    saveFavourites();
}

void HittAudioProcessor::saveFavourites() const
{
    const auto folder = presetFolder();
    if (folder.createDirectory()) folder.getChildFile ("favourites.txt").replaceWithText (favourites.joinIntoString ("\n"));
}

void HittAudioProcessor::setLocked (int m, bool locked)
{
    int bits = (int) apvts.state.getProperty ("locks", 0);
    bits = locked ? (bits | (1 << m)) : (bits & ~(1 << m));
    apvts.state.setProperty ("locks", bits, nullptr);
}

//==============================================================================
// Snapshots: four complete settings you can flip between. The active one follows your edits.
juce::ValueTree HittAudioProcessor::snapshotTree (int i, bool create)
{
    auto snaps = apvts.state.getChildWithName ("SNAPSHOTS");
    if (! snaps.isValid())
    {
        if (! create) return {};
        snaps = juce::ValueTree ("SNAPSHOTS");
        apvts.state.appendChild (snaps, nullptr);
    }
    for (auto c : snaps) if ((int) c.getProperty ("slot", -1) == i) return c;
    if (! create) return {};
    juce::ValueTree c ("SNAP");
    c.setProperty ("slot", i, nullptr);
    snaps.appendChild (c, nullptr);
    return c;
}

bool HittAudioProcessor::snapshotHasData (int i) const
{
    return const_cast<HittAudioProcessor*> (this)->snapshotTree (i, false).isValid();
}

static void storeSnapshot (juce::ValueTree t, int slot, const std::vector<float>& v, const juce::String& presetName)
{
    t.removeAllProperties (nullptr);
    t.setProperty ("slot", slot, nullptr);
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].id != "quality" && ! HittAudioProcessor::isMorphParam (defs[i].id)) t.setProperty (juce::Identifier (defs[i].id), v[i], nullptr);
    t.setProperty ("presetName", presetName, nullptr);
    if (v.size() >= defs.size() + 3 * HittAudioProcessor::maxMoves)
        for (int k = 0; k < HittAudioProcessor::maxMoves; ++k)
        {
            const size_t o = defs.size() + 3 * (size_t) k;
            const int idx = (int) std::lround (v[o]);
            juce::String txt;
            if (idx >= 0 && idx < (int) defs.size())
                txt = juce::String (defs[(size_t) idx].id) + "|" + juce::String ((int) std::lround (v[o + 1])) + "|" + juce::String (v[o + 2], 4);
            t.setProperty (juce::Identifier ("mv" + juce::String (k)), txt, nullptr);
        }
}

void HittAudioProcessor::selectSnapshot (int i)
{
    i = juce::jlimit (0, 3, i);
    const int cur = getActiveSnapshot();
    if (i == cur) return;
    const auto now = captureValues();
    const auto nowName = getPresetName();
    storeSnapshot (snapshotTree (cur, true), cur, now, getPresetName());
    auto t = snapshotTree (i, false);
    apvts.state.setProperty ("snapshot", i, nullptr);
    if (! t.isValid()) return;   // an empty snapshot starts as a copy of what you have now
    Values v = now;
    const auto& defs = paramDefs();
    for (size_t k = 0; k < defs.size(); ++k)
        if (t.hasProperty (juce::Identifier (defs[k].id))) v[k] = (float) t.getProperty (juce::Identifier (defs[k].id));
    if (t.hasProperty ("mv0"))
        for (int k = 0; k < maxMoves; ++k)
        {
            const auto a = moveFromString (t.getProperty (juce::Identifier ("mv" + juce::String (k))).toString());
            const size_t o = defs.size() + 3 * (size_t) k;
            v[o] = (float) a.param; v[o + 1] = (float) a.source; v[o + 2] = a.depth;
        }
    applyValues (v, false, false);
    apvts.state.setProperty ("presetName", t.getProperty ("presetName", getPresetName()), nullptr);
    pushUndo (now, nowName);
}

void HittAudioProcessor::copySnapshotTo (int i)
{
    i = juce::jlimit (0, 3, i);
    storeSnapshot (snapshotTree (i, true), i, captureValues(), getPresetName());
}

bool HittAudioProcessor::isMorphParam (const juce::String& id)
{
    return id == "morph" || id == "morph_to";
}

int HittAudioProcessor::getMorphTarget() const
{
    return juce::jlimit (0, 3, (int) std::lround (p ("morph_to")->load()));
}

bool HittAudioProcessor::morphTargetReady() const
{
    const int t = getMorphTarget();
    return t != getActiveSnapshot() && snapshotHasData (t);
}

juce::String HittAudioProcessor::getSnapshotName (int i) const
{
    if (i == getActiveSnapshot()) return getPresetName();
    const auto t = const_cast<HittAudioProcessor*> (this)->snapshotTree (i, false);
    return t.isValid() ? t.getProperty ("presetName").toString() : juce::String();
}

void HittAudioProcessor::updateMorphTarget()
{
    // The snapshot MORPH blends towards, turned into engine settings. Parameters the snapshot does not hold
    // (one saved by an older HITT) keep their value from what you have now.
    const int t = getMorphTarget();
    auto tree = t != getActiveSnapshot() ? snapshotTree (t, false) : juce::ValueTree();
    EngineParams target;
    const bool valid = tree.isValid();
    if (valid)
        target = buildParams ([this, &tree] (const std::string& id)
        {
            const juce::Identifier key (id);
            return tree.hasProperty (key) ? (float) tree.getProperty (key) : p (id)->load();
        });
    const juce::SpinLock::ScopedLockType lock (morphLock);
    if (! valid && ! morphValid) return;
    morphTarget = target;
    morphValid = valid;
    ++morphSerial;
}

//==============================================================================
// MOVE: GROOVE follows your drums, the LFO follows the song's tempo. Each one can move up to eight knobs.
bool HittAudioProcessor::canBeMoved (const std::string& id)
{
    for (const auto& d : paramDefs())
        if (d.id == id) return d.kind == ParamDef::Float;
    return false;
}

int HittAudioProcessor::findMove (const std::string& id) const
{
    const auto it = paramIndex.find (id);
    if (it == paramIndex.end()) return -1;
    for (int k = 0; k < maxMoves; ++k) if (moves[(size_t) k].param == it->second) return k;
    return -1;
}

int HittAudioProcessor::countMoves() const
{
    int n = 0;
    for (const auto& m : moves) if (m.param >= 0) ++n;
    return n;
}

juce::String HittAudioProcessor::assignMove (const std::string& id, int source)
{
    if (! canBeMoved (id)) return "That control can't be moved.";
    int k = findMove (id);
    if (k < 0)
        for (int j = 0; j < maxMoves; ++j) if (moves[(size_t) j].param < 0) { k = j; break; }
    if (k < 0) return "MOVE already drives " + juce::String (maxMoves) + " knobs. Right-click one of them to take it off first.";
    const auto before = captureValues();
    moves[(size_t) k] = { paramIndex.at (id), source, source == moveLfo ? 0.25f : 0.35f };
    publishMoves();
    pushUndo (before);
    return {};
}

void HittAudioProcessor::setMoveDepth (const std::string& id, float depth)
{
    const int k = findMove (id);
    if (k < 0) return;
    const auto before = captureValues();
    moves[(size_t) k].depth = juce::jlimit (-1.0f, 1.0f, depth);
    publishMoves();
    pushUndo (before);
}

void HittAudioProcessor::removeMove (const std::string& id)
{
    const int k = findMove (id);
    if (k < 0) return;
    const auto before = captureValues();
    moves[(size_t) k] = {};
    publishMoves();
    pushUndo (before);
}

void HittAudioProcessor::clearMoves()
{
    const auto before = captureValues();
    moves.fill ({});
    publishMoves();
    pushUndo (before);
}

std::string HittAudioProcessor::moveToString (const MoveAssign& a)
{
    if (a.param < 0) return {};
    return paramDefs()[(size_t) a.param].id + "|" + std::to_string (a.source) + "|" + juce::String (a.depth, 4).toStdString();
}

HittAudioProcessor::MoveAssign HittAudioProcessor::moveFromString (const juce::String& str)
{
    MoveAssign a;
    juce::StringArray t; t.addTokens (str, "|", "");
    if (t.size() != 3) return a;
    const auto id = t[0].toStdString();
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        if (defs[i].id == id && defs[i].kind == ParamDef::Float)
            a = { (int) i, juce::jlimit (0, 1, t[1].getIntValue()), juce::jlimit (-1.0f, 1.0f, t[2].getFloatValue()) };
    return a;
}

void HittAudioProcessor::publishMoves()
{
    // the audio thread reads moveRt: switch a slot off, change it, then switch it back on
    for (int k = 0; k < maxMoves; ++k)
    {
        const auto& m = moves[(size_t) k];
        auto& rt = moveRt[(size_t) k];
        rt.param.store (-1);
        rt.source.store (m.source);
        rt.depth.store (m.depth);
        rt.param.store (m.param);
    }
    auto tree = apvts.state.getChildWithName ("MOVE");
    if (! tree.isValid()) { tree = juce::ValueTree ("MOVE"); apvts.state.appendChild (tree, nullptr); }
    tree.removeAllProperties (nullptr);
    for (int k = 0; k < maxMoves; ++k)
        if (moves[(size_t) k].param >= 0)
            tree.setProperty (juce::Identifier ("m" + juce::String (k)), juce::String (moveToString (moves[(size_t) k])), nullptr);
}

void HittAudioProcessor::loadMovesFromState()
{
    moves.fill ({});
    const auto tree = apvts.state.getChildWithName ("MOVE");
    if (tree.isValid())
        for (int k = 0; k < maxMoves; ++k)
            moves[(size_t) k] = moveFromString (tree.getProperty (juce::Identifier ("m" + juce::String (k))).toString());
    publishMoves();
}

void HittAudioProcessor::updateMoveSources (const juce::AudioBuffer<float>& input, MoveOffsets& out)
{
    const int n = input.getNumSamples();
    const int numCh = std::min (2, input.getNumChannels());
    const float* ptrs[2] = { input.getReadPointer (0), input.getReadPointer (std::min (1, numCh - 1)) };
    const float g = groove.process (ptrs, numCh, n, p ("move_groove_smooth")->load() * 0.01f);
    grooveNow.store (g);

    // the LFO: locked to the song position while Live plays, free-running at the song tempo otherwise
    static constexpr double beatsPer[] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
    const int rate = juce::jlimit (0, 7, (int) std::lround (p ("move_lfo_rate")->load()));
    double beats = beatsPer[rate];
    double bpm = 120.0;
    bool synced = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (rate >= 5)
                if (auto ts = pos->getTimeSignature()) beats = beats / 4.0 * ts->numerator * 4.0 / std::max (1, ts->denominator);
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) { lfoPhase = *ppq / beats; synced = true; }
        }
    if (! synced) lfoPhase += (double) n / currentRate * bpm / 60.0 / beats;
    lfoPhase -= std::floor (lfoPhase);
    const float ph = (float) lfoPhase;
    float lfo = 0.0f;
    switch (juce::jlimit (0, 5, (int) std::lround (p ("move_lfo_shape")->load())))
    {
        case 0: lfo = std::sin (hitt::kTwoPi * ph); break;
        case 1: lfo = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph; break;
        case 2: lfo = 2.0f * ph - 1.0f; break;
        case 3: lfo = 1.0f - 2.0f * ph; break;
        case 4: lfo = ph < 0.5f ? 1.0f : -1.0f; break;
        default:
            if (ph < lfoLastPhase) lfoRandomTarget = lfoRng.nextFloat() * 2.0f - 1.0f;
            lfoRandom += (lfoRandomTarget - lfoRandom) * 0.5f;
            lfo = lfoRandom;
            break;
    }
    lfoLastPhase = ph;
    lfoNow.store (lfo);

    out.count = 0;
    for (int k = 0; k < maxMoves; ++k)
    {
        auto& rt = moveRt[(size_t) k];
        const int idx = rt.param.load();
        if (idx < 0 || idx >= (int) rangedParams.size()) continue;
        const float off = rt.depth.load() * (rt.source.load() == moveLfo ? lfo : g);
        out.param[(size_t) out.count] = idx;
        out.offset[(size_t) out.count] = off;
        ++out.count;
        auto* rp = rangedParams[(size_t) idx];
        moveNow[(size_t) k].store (juce::jlimit (0.0f, 1.0f, rp->convertTo0to1 (rawByIndex[(size_t) idx]->load()) + off));
    }
}

//==============================================================================
juce::String HittAudioProcessor::loadBiteSample (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr) return "Couldn't read " + f.getFileName() + ". Use a WAV or AIFF file.";
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 2.0));
    if (len < 16) return f.getFileName() + " is empty.";
    juce::AudioBuffer<float> b ((int) std::max (1u, std::min (2u, reader->numChannels)), len);
    reader->read (&b, 0, len, 0, true, b.getNumChannels() > 1);
    auto s = std::make_unique<BiteSample>();
    s->rate = reader->sampleRate;
    s->data.resize ((size_t) len);
    float pk = 0.0f;
    for (int i = 0; i < len; ++i)
    {
        float x = 0.0f;
        for (int c = 0; c < b.getNumChannels(); ++c) x += b.getSample (c, i);
        s->data[(size_t) i] = x / (float) b.getNumChannels();
        pk = std::max (pk, std::abs (s->data[(size_t) i]));
    }
    if (pk > 1.0e-5f) for (auto& x : s->data) x *= 0.9f / pk;
    static_cast<BiteModule&> (engine.getSlot (kBite).getModule()).setSample (std::move (s));
    apvts.state.setProperty ("biteSample", f.getFullPathName(), nullptr);
    return {};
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
    updateMorphTarget();
    static_cast<BiteModule&> (engine.getSlot (kBite).getModule()).collectGarbage();
    juce::String path;
    { const juce::ScopedLock sl (sampleLock); std::swap (path, pendingSamplePath); }
    if (path.isNotEmpty() && juce::File (path).existsAsFile()) loadBiteSample (juce::File (path));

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
    state.appendChild (midiMapTree(), nullptr);   // your MIDI learn travels with the Live set, not with presets
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void HittAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto midiMap = tree.getChildWithName ("MIDIMAP");
            loadMidiMap (midiMap);
            if (midiMap.isValid()) tree.removeChild (midiMap, nullptr);
            // sessions saved by HITT 0.1 and 0.2 had six modules, 0.3 had eight: keep their order, add the new modules
            const auto ver = tree.getProperty ("pluginVersion", "0.2.0").toString();
            const bool from6 = ver.startsWith ("0.1") || ver.startsWith ("0.2"), from8 = ver.startsWith ("0.3");
            if (from6 || from8)
            {
                auto migrate = [from6] (int idx) { return from6 ? migrateOrderFrom6 (idx) : migrateOrderFrom8 (idx); };
                auto order = tree.getChildWithProperty ("id", "order");
                if (order.isValid()) order.setProperty ("value", migrate ((int) order.getProperty ("value", 0)), nullptr);
                auto snaps = tree.getChildWithName ("SNAPSHOTS");
                for (auto c : snaps)
                    if (c.hasProperty ("order")) c.setProperty ("order", migrate ((int) c.getProperty ("order")), nullptr);
            }
            // sessions from before 0.5 had no SIMPLE view: they open in the FULL view they were made in
            if (! tree.hasProperty ("uiSimple") && (from6 || from8 || ver.startsWith ("0.4")))
                tree.setProperty ("uiSimple", false, nullptr);
            apvts.replaceState (tree);
            undoStack.clear(); redoStack.clear();
            loadMovesFromState();
            const auto sample = apvts.state.getProperty ("biteSample").toString();
            const juce::ScopedLock sl (sampleLock);
            pendingSamplePath = sample;
        }
}

//==============================================================================
// MIDI learn. A learned CC moves its parameter like the host's own automation would.
void HittAudioProcessor::handleMidi (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int slot = (m.getChannel() - 1) * 128 + m.getControllerNumber();
        if (slot < 0 || slot >= numCcSlots) continue;
        const int learning = learnParam.exchange (-1);
        if (learning >= 0 && learning < (int) rangedParams.size())
        {
            for (auto& a : ccMap) { int expected = learning; a.compare_exchange_strong (expected, -1); }
            ccMap[(size_t) slot].store (learning);
            lastLearnedParam.store (learning);
            ++learnSerial;
        }
        const int idx = ccMap[(size_t) slot].load();
        if (idx >= 0 && idx < (int) rangedParams.size())
        {
            auto* prm = rangedParams[(size_t) idx];
            const float v = (float) m.getControllerValue() / 127.0f;
            if (std::abs (prm->getValue() - v) > 1.0e-4f) prm->setValueNotifyingHost (v);
        }
    }
}

void HittAudioProcessor::startMidiLearn (const std::string& id)
{
    const auto it = paramIndex.find (id);
    learnParam.store (it == paramIndex.end() ? -1 : it->second);
}

void HittAudioProcessor::forgetMidi (const std::string& id)
{
    const auto it = paramIndex.find (id);
    if (it == paramIndex.end()) return;
    for (auto& a : ccMap) { int expected = it->second; a.compare_exchange_strong (expected, -1); }
    if (learnParam.load() == it->second) learnParam.store (-1);
}

juce::String HittAudioProcessor::midiLabel (const std::string& id) const
{
    const auto it = paramIndex.find (id);
    if (it == paramIndex.end()) return {};
    for (int s = 0; s < numCcSlots; ++s)
        if (ccMap[(size_t) s].load() == it->second)
            return "CC " + juce::String (s % 128) + ", channel " + juce::String (s / 128 + 1);
    return {};
}

std::string HittAudioProcessor::learningParam() const
{
    const int idx = learnParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

std::string HittAudioProcessor::lastLearned() const
{
    const int idx = lastLearnedParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

juce::ValueTree HittAudioProcessor::midiMapTree() const
{
    juce::ValueTree t ("MIDIMAP");
    for (int s = 0; s < numCcSlots; ++s)
    {
        const int idx = ccMap[(size_t) s].load();
        if (idx < 0 || idx >= (int) paramDefs().size()) continue;
        juce::ValueTree c ("CC");
        c.setProperty ("channel", s / 128 + 1, nullptr);
        c.setProperty ("cc", s % 128, nullptr);
        c.setProperty ("param", juce::String (paramDefs()[(size_t) idx].id), nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void HittAudioProcessor::loadMidiMap (const juce::ValueTree& t)
{
    for (auto& a : ccMap) a.store (-1);
    learnParam.store (-1);
    if (! t.isValid()) return;
    for (const auto& c : t)
    {
        const int ch = (int) c.getProperty ("channel", 0), cc = (int) c.getProperty ("cc", -1);
        const auto it = paramIndex.find (c.getProperty ("param").toString().toStdString());
        if (ch >= 1 && ch <= 16 && cc >= 0 && cc < 128 && it != paramIndex.end())
            ccMap[(size_t) ((ch - 1) * 128 + cc)].store (it->second);
    }
}

juce::AudioProcessorEditor* HittAudioProcessor::createEditor() { return new HittAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HittAudioProcessor(); }
