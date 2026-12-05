// HITT - loads the built HITT.vst3 the way a DAW does and exercises it.
// Usage: HittHostTest /path/to/HITT.vst3
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static void fillDrums (juce::AudioBuffer<float>& b, double sr, int offset)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = std::fmod ((offset + i) / sr, 0.5);
        const float s = (float) (0.6 * std::sin (2.0 * 3.14159265 * 55.0 * (1.0 + 2.0 * std::exp (-t / 0.03)) * t) * std::exp (-t / 0.15));
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, s);
    }
}

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// The host wraps HITT's own state (base64, under IComponent); this opens that wrapper to reach it.
static std::unique_ptr<juce::XmlElement> innerOf (const juce::MemoryBlock& hostState, juce::MemoryBlock* tail)
{
    auto host = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    auto* comp = host ? host->getChildByName ("IComponent") : nullptr;
    if (comp == nullptr) return {};
    juce::MemoryBlock cb; cb.fromBase64Encoding (comp->getAllSubText());
    if (cb.getSize() < 8) return {};
    const size_t used = 8 + (size_t) juce::ByteOrder::littleEndianInt (static_cast<const char*> (cb.getData()) + 4);
    if (tail != nullptr && used < cb.getSize()) tail->append (static_cast<const char*> (cb.getData()) + used, cb.getSize() - used);
    return juce::AudioProcessor::getXmlFromBinary (cb.getData(), (int) cb.getSize());
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: HittHostTest HITT.vst3\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> types;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    CHECK (types.size() == 1, "VST3 bundle scanned (%d plugin found)", types.size());
    if (types.isEmpty()) return 1;
    std::printf ("  plugin: %s by %s, category %s\n", types[0]->name.toRawUTF8(), types[0]->manufacturerName.toRawUTF8(), types[0]->category.toRawUTF8());

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fm.createPluginInstance (*types[0], sr, 512, err);
        CHECK (inst != nullptr, "instantiated at %.0f Hz %s", sr, err.toRawUTF8());
        if (! inst) return 1;

        auto& params = inst->getParameters();
        if (sr == 44100.0)
        {
            CHECK (params.size() >= 106, "%d parameters exposed to the host", params.size());
            int automatable = 0;
            for (auto* p : params) automatable += p->isAutomatable() ? 1 : 0;
            std::printf ("  %d automatable in Live\n", automatable);
            CHECK (inst->getName() == "HITT", "name is HITT");
            // the first eight land on a controller's eight knobs in Live (an S49's knobs)
            const char* const firstEight[] = { "Intensity", "Mix", "Density", "PUNCH Weight", "PUNCH Bite", "COMP Squeeze", "SATURATE Warmth", "AIR Amount" };
            bool order = params.size() >= 8;
            for (int i = 0; i < 8 && order; ++i) order = params[i]->getName (64) == firstEight[i];
            juce::String names; for (int i = 0; i < 8 && i < params.size(); ++i) names << params[i]->getName (64) << (i < 7 ? ", " : "");
            CHECK (order, "first eight parameters: %s", names.toRawUTF8());
            CHECK (inst->acceptsMidi(), "takes MIDI in, for MIDI learn");
        }

        for (int block : { 32, 441, 1024 })
        {
            inst->setPlayConfigDetails (2, 2, sr, block);
            inst->prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            float peak = 0.0f; bool ok = true;
            std::mt19937 rng (block);
            for (int k = 0; k < (int) (sr * 3) / block; ++k)
            {
                fillDrums (buf, sr, k * block);
                if (k % 7 == 0) // host-style automation of a random parameter
                {
                    auto* p = params[(int) (rng() % (unsigned) params.size())];
                    const auto nm = p->getName (64);
                    // level controls are left alone so the peak check measures stability, not gain
                    const bool level = nm == "Input" || nm == "Output" || nm.endsWith (" Input") || nm.endsWith (" Level") || nm.endsWith (" On") || nm == "Bypass";
                    if (p->isAutomatable() && ! level) p->setValue (std::uniform_real_distribution<float> (0, 1) (rng));
                }
                inst->processBlock (buf, midi);
                ok = ok && finite (buf);
                peak = std::max (peak, buf.getMagnitude (0, block));
            }
            CHECK (ok && peak > 0.001f && peak < 4.0f, "%.0f Hz / %d-sample blocks with automation: finite, peak %.3f", sr, block, peak);
            inst->releaseResources();
        }

        if (sr == 48000.0)
        {
            // latency follows the phase mode
            juce::AudioProcessorParameter* quality = nullptr;
            for (auto* p : params) if (p->getName (64) == "Phase Mode") quality = p;
            CHECK (quality != nullptr, "Phase Mode parameter found");
            inst->prepareToPlay (sr, 512);
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
            quality->setValueNotifyingHost (0.0f); fillDrums (buf, sr, 0); inst->processBlock (buf, midi); pump (200);
            const int l0 = inst->getLatencySamples();
            quality->setValueNotifyingHost (1.0f); fillDrums (buf, sr, 0); inst->processBlock (buf, midi); pump (300);
            const int l1 = inst->getLatencySamples();
            CHECK (l0 == 0 && l1 > 0, "latency reported to host: Zero Latency %d, Linear Phase %d samples", l0, l1);

            // state round trip (what Live saves in a set or preset)
            // Set everything to an odd value, let the change reach the plugin, then save.
            // Switches and choices snap to their nearest step inside the plugin, so the
            // reference values are read back after one restore of the saved state.
            // switches go to exact on/off values: the host only hears about a switch when it really flips
            for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 1.0f : 0.37f);
            pump (200);
            { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; inst->processBlock (b, m); }
            juce::MemoryBlock state; inst->getStateInformation (state);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            std::vector<float> saved; for (auto* p : params) saved.push_back (p->getValue());
            for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 0.0f : 0.9f);
            pump (200);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            int changedFromDefault = 0;
            for (int i = 0; i < params.size(); ++i) if (std::abs (saved[(size_t) i] - 0.9f) > 1.0e-3f) ++changedFromDefault;
            float maxDiff = 0;
            for (int i = 0; i < params.size(); ++i)
            {
                const float d = std::abs (params[i]->getValue() - saved[(size_t) i]);
                if (d > 1.0e-3f) std::printf ("    differs: %s (%g vs %g)\n", params[i]->getName (64).toRawUTF8(), params[i]->getValue(), saved[(size_t) i]);
                if (params[i]->getName (64) != "Bypass") maxDiff = std::max (maxDiff, d);
            }
            CHECK (maxDiff < 1.0e-3f && changedFromDefault > 40, "save and reload restores every parameter (max diff %g, %d params checked, %zu bytes)", maxDiff, changedFromDefault, state.getSize());

            // a session saved by an older HITT (values written by name) loads into this one
            if (auto* oldState = std::getenv ("HITT_OLD_STATE"))
            {
                juce::MemoryBlock ob; juce::File (oldState).loadFileAsData (ob);
                juce::StringArray lines; lines.addLines (juce::File (juce::String (oldState) + ".values").loadFileAsString());
                inst->setStateInformation (ob.getData(), (int) ob.getSize());
                pump (200);
                int matched = 0, wrong = 0;
                for (auto& l : lines)
                {
                    const auto nm = l.upToLastOccurrenceOf ("=", false, false);
                    const float v = l.fromLastOccurrenceOf ("=", false, false).getFloatValue();
                    for (auto* p : params)
                        if (p->getName (64) == nm)
                        {
                            ++matched;
                            if (std::abs (p->getValue() - v) > 1.0e-3f) { ++wrong; std::printf ("    differs: %s (%g, saved %g)\n", nm.toRawUTF8(), p->getValue(), v); }
                        }
                }
                CHECK (matched > 100 && wrong == 0, "a session from the older HITT loads with every value (%d matched, %d off)", matched, wrong);
                // the new SIMPLE knobs and MORPH stay at 0 so the old session sounds the same, and it opens in the full view
                bool newAtZero = true; int found = 0;
                for (auto* p : params)
                {
                    const auto nm = p->getName (64);
                    if (nm == "Morph" || nm.startsWith ("Simple ")) { ++found; newAtZero = newAtZero && p->getValue() < 1.0e-4f; }
                }
                CHECK (found == 6 && newAtZero, "older session: SIMPLE knobs and MORPH stay at 0 (%d found)", found);
                juce::MemoryBlock os; inst->getStateInformation (os);
                auto ox = innerOf (os, nullptr);
                CHECK (ox != nullptr && ox->getStringAttribute ("uiSimple") == "0", "older session opens in the full view");
            }
            if (auto* saveTo = std::getenv ("HITT_SAVE_STATE"))
            {
                // every knob gets its own value, so a mixed-up parameter order would show
                for (int i = 0; i < params.size(); ++i)
                    if (params[i]->isAutomatable() && ! params[i]->isBoolean() && params[i]->getNumSteps() != 2)
                        params[i]->setValueNotifyingHost (0.1f + 0.8f * std::fmod ((float) i * 0.618034f, 1.0f));
                pump (200);
                { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; inst->processBlock (b, m); }
                juce::MemoryBlock own; inst->getStateInformation (own);
                inst->setStateInformation (own.getData(), (int) own.getSize());
                pump (200);
                juce::File (saveTo).replaceWithData (own.getData(), own.getSize());
                juce::String vals;
                for (int i = 0; i < params.size(); ++i) vals << params[i]->getName (64) << "=" << juce::String (params[i]->getValue(), 6) << "\n";
                juce::File (juce::String (saveTo) + ".values").replaceWithText (vals);
            }

            // MIDI learn is saved with the set and a learned CC moves its knob.
            // The host wraps HITT's own state (base64, under IComponent), so the test opens that wrapper to reach it.
            {
                juce::MemoryBlock st; inst->getStateInformation (st);
                juce::MemoryBlock tail;
                auto xml = innerOf (st, &tail);
                CHECK (xml != nullptr, "HITT's own state reads back as XML");
                if (xml)
                {
                    for (auto* old = xml->getChildByName ("MIDIMAP"); old != nullptr; old = xml->getChildByName ("MIDIMAP")) xml->removeChildElement (old, true);
                    auto* mm = xml->createNewChildElement ("MIDIMAP");
                    auto* cc = mm->createNewChildElement ("CC");
                    cc->setAttribute ("channel", 1); cc->setAttribute ("cc", 21); cc->setAttribute ("param", "intensity");
                    juce::MemoryBlock inner; juce::AudioProcessor::copyXmlToBinary (*xml, inner);
                    inner.append (tail.getData(), tail.getSize());
                    auto host = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize());
                    auto* comp = host->getChildByName ("IComponent");
                    comp->deleteAllTextElements();
                    comp->addTextElement (inner.toBase64Encoding());
                    juce::MemoryBlock withMap; juce::AudioProcessor::copyXmlToBinary (*host, withMap);
                    inst->setStateInformation (withMap.getData(), (int) withMap.getSize());
                    pump (200);

                    juce::MemoryBlock again; inst->getStateInformation (again);
                    auto x2 = innerOf (again, nullptr);
                    auto* mm2 = x2 ? x2->getChildByName ("MIDIMAP") : nullptr;
                    auto* cc2 = mm2 ? mm2->getChildByName ("CC") : nullptr;
                    CHECK (cc2 != nullptr && cc2->getIntAttribute ("cc") == 21 && cc2->getStringAttribute ("param") == "intensity",
                           "a learned CC is saved with the set and loads back");

                    // (moving a knob from a CC is checked in HittMidiTest, which drives the processor directly)
                    inst->setStateInformation (state.getData(), (int) state.getSize());   // a set without MIDI learn clears it
                    pump (100);
                    juce::MemoryBlock cleared; inst->getStateInformation (cleared);
                    auto x3 = innerOf (cleared, nullptr);
                    auto* mm3 = x3 ? x3->getChildByName ("MIDIMAP") : nullptr;
                    CHECK (mm3 != nullptr && mm3->getNumChildElements() == 0, "loading a set without MIDI learn clears it");
                }
            }

            // editor opens and closes
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            CHECK (ed != nullptr && ed->getWidth() > 300, "editor opens (%d x %d)", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
            if (ed) { ed->setSize (800, 621); pump (300); ed.reset(); }
            inst->releaseResources();
        }
        inst.reset();
        pump (50);
    }
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
