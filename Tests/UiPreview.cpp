// HITT - opens the built HITT.vst3 in a window and plays a synthetic drum loop through it in real time,
// so the analyser, meters and module ghosts can be checked (and screenshotted) without a DAW.
// Usage: HittUiPreview /path/to/HITT.vst3 [seconds] [width]   (click around the window, or drive it with xdotool)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

static juce::AudioBuffer<float> makeLoop (double sr)
{
    const double beat = 60.0 / 110.0;
    const int len = (int) (sr * beat * 8.0);   // two bars
    juce::AudioBuffer<float> b (2, len);
    b.clear();
    juce::Random rnd (7);
    auto add = [&] (double at, double dur, auto fn)
    {
        const int s0 = (int) (at * sr), n = (int) (dur * sr);
        for (int i = 0; i < n && s0 + i < len; ++i)
        {
            const float v = fn (i / sr);
            b.addSample (0, s0 + i, v); b.addSample (1, s0 + i, v);
        }
    };
    const double kicks[] = { 0, 1.5, 3, 4, 5.5, 7, 7.5 }, snares[] = { 2, 6 };
    for (double k : kicks)
    {
        double ph = 0.0;
        add (k * beat, 0.6, [&] (double t) { ph += 2.0 * 3.14159265 * (48.0 + 110.0 * std::exp (-t / 0.025)) / sr;
                                              return (float) (0.55 * std::sin (ph) * std::exp (-t / 0.28)); });
    }
    float lp = 0.0f;
    for (double s : snares)
        add (s * beat, 0.35, [&] (double t) { lp += 0.35f * ((rnd.nextFloat() * 2 - 1) - lp);   // noise, rolled off above a few kHz
                                              return (float) ((0.5 * lp * std::exp (-t / 0.09))
                                                              + 0.3 * std::sin (2 * 3.14159265 * 190 * t) * std::exp (-t / 0.06)); });
    float hp = 0.0f, prev = 0.0f;
    for (int h = 0; h < 16; ++h)
        add (h * beat * 0.5, 0.08, [&] (double t) { const float x = rnd.nextFloat() * 2 - 1; hp = 0.6f * (hp + x - prev); prev = x;
                                                     return (float) (0.08 * hp * std::exp (-t / 0.02)); });
    return b;
}

class Player final : public juce::Thread
{
public:
    Player (juce::AudioPluginInstance& p, double rate) : juce::Thread ("player"), plug (p), sr (rate), loop (makeLoop (rate)) {}
    void run() override
    {
        const int block = 512;
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        int pos = 0;
        auto next = juce::Time::getMillisecondCounterHiRes();
        while (! threadShouldExit())
        {
            for (int i = 0; i < block; ++i)
            {
                buf.setSample (0, i, loop.getSample (0, pos)); buf.setSample (1, i, loop.getSample (1, pos));
                pos = (pos + 1) % loop.getNumSamples();
            }
            plug.processBlock (buf, midi);
            next += block * 1000.0 / sr;
            const auto wait = next - juce::Time::getMillisecondCounterHiRes();
            if (wait > 0) juce::Thread::sleep ((int) wait);
        }
    }
private:
    juce::AudioPluginInstance& plug;
    double sr;
    juce::AudioBuffer<float> loop;
};

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: HittUiPreview HITT.vst3 [seconds] [width]\n"); return 2; }
    const int seconds = argc > 2 ? std::atoi (argv[2]) : 6, width = argc > 3 ? std::atoi (argv[3]) : 1000;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> types;
    juce::VST3PluginFormat().findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (types.isEmpty()) { std::printf ("could not load the plugin\n"); return 1; }
    const double sr = 48000.0;
    juce::String err;
    auto inst = fm.createPluginInstance (*types[0], sr, 512, err);
    if (! inst) { std::printf ("%s\n", err.toRawUTF8()); return 1; }
    inst->setPlayConfigDetails (2, 2, sr, 512);
    inst->prepareToPlay (sr, 512);

    Player player (*inst, sr);
    player.startThread();
    juce::DocumentWindow win ("HITT", juce::Colours::black, 0, true);
    win.setUsingNativeTitleBar (true);
    auto* ed = inst->createEditorIfNeeded();
    if (width != ed->getWidth()) ed->setSize (width, width * ed->getHeight() / ed->getWidth());
    win.setContentNonOwned (ed, true);
    win.setTopLeftPosition (0, 0);
    win.setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (seconds * 1000);
    std::printf ("READY\n"); std::fflush (stdout);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
    player.stopThread (2000);
    win.clearContentComponent();
    return 0;
}
