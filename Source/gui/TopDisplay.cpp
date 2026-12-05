#include "TopDisplay.h"
#include "SimplePage.h"
#include "PluginProcessor.h"

namespace hitt::ui
{
namespace
{
using W = HittLookAndFeel::Weight;
struct Stop { float pos; juce::Colour c; };

juce::Colour rgb (int r, int g, int b, float a = 1.0f) { return juce::Colour ((juce::uint8) r, (juce::uint8) g, (juce::uint8) b, a); }

juce::Colour ramp (std::initializer_list<Stop> stops, float t)
{
    t = juce::jlimit (0.0f, 1.0f, t);
    const Stop* prev = stops.begin();
    for (auto* s = stops.begin(); s != stops.end(); ++s)
    {
        if (t <= s->pos)
        {
            if (s == stops.begin()) return s->c;
            return prev->c.interpolatedWith (s->c, (t - prev->pos) / std::max (1.0e-6f, s->pos - prev->pos));
        }
        prev = s;
    }
    return (stops.end() - 1)->c;
}

const std::initializer_list<Stop>& heatRamp()
{
    static const std::initializer_list<Stop> r { { 0.0f, rgb (90, 10, 40) }, { 0.3f, rgb (200, 30, 40) }, { 0.55f, rgb (250, 110, 20) },
                                                 { 0.78f, rgb (255, 190, 30) }, { 1.0f, rgb (255, 244, 200) } };
    return r;
}
const std::initializer_list<Stop>& amberRamp()
{
    static const std::initializer_list<Stop> r { { 0.0f, rgb (120, 60, 0) }, { 0.6f, rgb (255, 160, 20) }, { 0.85f, rgb (255, 200, 60) },
                                                 { 0.86f, rgb (255, 90, 30) }, { 1.0f, rgb (255, 40, 30) } };
    return r;
}

const juce::Colour panelFill = rgb (20, 19, 24), panelEdge = rgb (39, 39, 49), unlit = rgb (34, 30, 34), labelCol = rgb (110, 104, 112);

constexpr float ax = 32.0f, ay = 104.0f, aw = 640.0f, ah = 104.0f;     // analyser area
constexpr float dbLo = -60.0f;

float freqX (float f, float x0, float w) { return x0 + w * std::log10 (f / 20.0f) / 3.0f; }
float dbY (float db, float y0, float h) { return y0 + h * (1.0f - (juce::jlimit (dbLo, 0.0f, db) - dbLo) / -dbLo); }

/** Draws text whose top (ascender line) sits at y. align: -1 left of x, 0 centred on x, 1 right of x. */
float label (juce::Graphics& g, float x, float y, const juce::String& text, juce::Colour c, float size, W w, int align = -1, float tracking = 0.0f)
{
    const auto f = HittLookAndFeel::inter (w, size, tracking);
    const float tw = juce::GlyphArrangement::getStringWidth (f, text);
    const float left = align < 0 ? x : (align == 0 ? x - tw * 0.5f : x - tw);
    g.setColour (c);
    g.setFont (f);
    g.drawSingleLineText (text, juce::roundToInt (left), juce::roundToInt (y + f.getAscent()));
    return left + tw;
}

/** Classic segmented meter, bottom up. level and peak are 0..1. */
void segMeter (juce::Graphics& g, float x, float y, float w, float h, float level, int n, const std::initializer_list<Stop>& stops,
               float gap, float peak = -1.0f)
{
    const float seg = (h - gap * (float) (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float t = ((float) i + 0.5f) / (float) n;
        const bool lit = t <= level || (peak >= 0.0f && std::abs (t - peak) < 0.5f / (float) n);
        g.setColour (lit ? ramp (stops, t) : unlit);
        g.fillRoundedRectangle (x, y + h - (float) (i + 1) * seg - (float) i * gap, w, seg, 0.8f);
    }
}

/** Meter scale used by IN / OUT: 0 dB at the top, -6 at 85 %, -12 at 70 %, -24 at 45 %, -48 at 5 %. */
float meterPos (float db)
{
    static const float pts[][2] = { { -51.0f, 0.0f }, { -48.0f, 0.05f }, { -24.0f, 0.45f }, { -12.0f, 0.7f }, { -6.0f, 0.85f }, { 0.0f, 1.0f } };
    if (db <= pts[0][0]) return 0.0f;
    for (int i = 1; i < 6; ++i)
        if (db <= pts[i][0])
            return juce::jmap (db, pts[i - 1][0], pts[i][0], pts[i - 1][1], pts[i][1]);
    return 1.0f;
}

const char* modeName (int m) { return m == 0 ? "HEAT" : (m == 1 ? "PRISM" : "WATERFALL"); }
} // namespace

//==============================================================================
TopDisplay::TopDisplay (HittAudioProcessor& p) : proc (p)
{
    work.resize ((size_t) fftSize * 2, 0.0f);
    postSmooth.fill (-120.0f); preSmooth.fill (-120.0f);
    curvePost.fill (-120.0f); curvePre.fill (-120.0f);
    wfImage.clear (wfImage.getBounds(), panelFill);
    for (int i = 0; i < 256; ++i)
    {
        const auto c = ramp ({ { 0.0f, rgb (20, 19, 24) }, { 0.22f, rgb (40, 14, 30) }, { 0.42f, rgb (150, 20, 40) },
                               { 0.62f, rgb (250, 110, 20) }, { 0.8f, rgb (255, 200, 50) }, { 1.0f, rgb (255, 250, 230) } }, (float) i / 255.0f);
        wfLut[(size_t) i] = juce::PixelRGB();
        wfLut[(size_t) i].setARGB (255, c.getRed(), c.getGreen(), c.getBlue());
    }
    mode = juce::jlimit (0, (int) numModes - 1, (int) p.apvts.state.getProperty ("uiAnalyzer", 0));
}

void TopDisplay::setMode (int m)
{
    mode = juce::jlimit (0, (int) numModes - 1, m);
    proc.apvts.state.setProperty ("uiAnalyzer", mode, nullptr);
    repaint();
}

juce::String TopDisplay::getTooltip()
{
    return "Analyser: shows your drums across the frequency range, low on the left, high on the right. "
           "Pick HEAT, PRISM (before and after) or WATERFALL (the last 4 seconds) at the top left. "
           "On the right are the IN and OUT levels and how hard each module is working.";
}

int TopDisplay::switcherHit (juce::Point<float> pos) const
{
    for (int i = 0; i < numModes; ++i)
        if (switcherRects[(size_t) i].expanded (0.0f, 3.0f).contains (pos)) return i;
    return -1;
}

void TopDisplay::mouseDown (const juce::MouseEvent& e)
{
    const int hit = switcherHit (e.position + juce::Point<float> (originX, originY));
    if (hit >= 0 && hit != mode) setMode (hit);
}

void TopDisplay::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (switcherHit (e.position + juce::Point<float> (originX, originY)) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                                                           : juce::MouseCursor::NormalCursor);
}

//==============================================================================
float TopDisplay::binDb (const std::array<float, numBins>& db, float freq) const
{
    const float b = freq * (float) fftSize / sampleRate;
    const int i = juce::jlimit (0, numBins - 2, (int) b);
    const float fr = juce::jlimit (0.0f, 1.0f, b - (float) i);
    return db[(size_t) i] + (db[(size_t) i + 1] - db[(size_t) i]) * fr;
}

float TopDisplay::rangeMaxDb (const std::array<float, numBins>& db, float f1, float f2) const
{
    float v = binDb (db, std::sqrt (f1 * f2));
    const int k1 = (int) std::ceil (f1 * (float) fftSize / sampleRate), k2 = (int) std::floor (f2 * (float) fftSize / sampleRate);
    for (int k = std::max (1, k1); k <= std::min (numBins - 1, k2); ++k) v = std::max (v, db[(size_t) k]);
    return v;
}

float TopDisplay::rangeMeanDb (const std::array<float, numBins>& db, float f1, float f2) const
{
    const int k1 = (int) std::ceil (f1 * (float) fftSize / sampleRate), k2 = (int) std::floor (f2 * (float) fftSize / sampleRate);
    if (k2 - k1 < 1) return binDb (db, std::sqrt (f1 * f2));
    double p = 0.0; int n = 0;
    for (int k = std::max (1, k1); k <= std::min (numBins - 1, k2); ++k) { p += std::pow (10.0, db[(size_t) k] / 10.0); ++n; }
    return n > 0 ? (float) (10.0 * std::log10 (p / n + 1.0e-12)) : binDb (db, std::sqrt (f1 * f2));
}

void TopDisplay::analyse()
{
    auto& eng = proc.getEngine();
    sampleRate = (float) (proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0);
    const int end = eng.scopePos.load (std::memory_order_acquire);

    auto spectrum = [&] (std::array<std::atomic<float>, hitt::Engine::scopeSize>& ring, std::array<float, numBins>& out)
    {
        for (int i = 0; i < fftSize; ++i)
            work[(size_t) i] = ring[(size_t) ((end - fftSize + i) & (hitt::Engine::scopeSize - 1))].load (std::memory_order_relaxed);
        std::fill (work.begin() + fftSize, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const float norm = 4.0f / (float) fftSize;   // a full scale sine reads 0 dB
        for (int k = 0; k < numBins; ++k)
        {
            const float f = std::max (10.0f, (float) k * sampleRate / (float) fftSize);
            const float tilt = 2.0f * std::log2 (f / 1000.0f) + 4.0f;   // gentle +2 dB per octave tilt, so drums read evenly from kick to hats
            out[(size_t) k] = juce::Decibels::gainToDecibels (work[(size_t) k] * norm, -140.0f) + tilt;
        }
    };
    spectrum (eng.scopePost, postNow);
    spectrum (eng.scopePre, preNow);

    for (int k = 0; k < numBins; ++k)   // quick rise, smooth fall
    {
        auto& s = postSmooth[(size_t) k]; s = postNow[(size_t) k] > s ? postNow[(size_t) k] : std::max (postNow[(size_t) k], s - 1.4f);
        auto& r = preSmooth[(size_t) k];  r = preNow[(size_t) k] > r ? preNow[(size_t) k] : std::max (preNow[(size_t) k], r - 1.4f);
    }

    // HEAT bars and their falling peak caps
    for (int b = 0; b < heatBars; ++b)
    {
        const float f1 = 20.0f * std::pow (1000.0f, (float) b / heatBars), f2 = 20.0f * std::pow (1000.0f, (float) (b + 1) / heatBars);
        const float lv = juce::jlimit (0.0f, 1.0f, (rangeMaxDb (postSmooth, f1, f2) - dbLo) / -dbLo);
        barLevel[(size_t) b] = lv;
        if (lv >= barPeak[(size_t) b]) { barPeak[(size_t) b] = lv; barHold[(size_t) b] = 18; }
        else if (barHold[(size_t) b] > 0) --barHold[(size_t) b];
        else barPeak[(size_t) b] = std::max (lv, barPeak[(size_t) b] - 0.012f);
    }

    // PRISM curves, smoothed across 1/6 octave
    for (int i = 0; i < curvePoints; ++i)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) i / (curvePoints - 1));
        const float lo = f / 1.06f, hi = f * 1.06f;
        curvePost[(size_t) i] = rangeMeanDb (postSmooth, lo, hi);
        curvePre[(size_t) i] = rangeMeanDb (preSmooth, lo, hi);
    }

    // WATERFALL: scroll one column left, draw the newest column on the right
    wfImage.moveImageSection (0, 0, 1, 0, wfCols - 1, wfRows);
    {
        juce::Image::BitmapData bd (wfImage, wfCols - 1, 0, 1, wfRows, juce::Image::BitmapData::writeOnly);
        for (int r = 0; r < wfRows; ++r)
        {
            const float t = 1.0f - ((float) r + 0.5f) / wfRows;
            const float f = 20.0f * std::pow (1000.0f, t);
            const float e = juce::jlimit (0.0f, 1.0f, (rangeMaxDb (postNow, f / 1.03f, f * 1.03f) + 64.0f) / 58.0f);
            const auto& px = wfLut[(size_t) juce::jlimit (0, 255, (int) (std::pow (e, 1.6f) * 255.0f))];
            bd.setPixelColour (0, r, juce::Colour (px.getRed(), px.getGreen(), px.getBlue()));
        }
    }
}

void TopDisplay::update (const std::array<float, kNumModules>& levels)
{
    analyse();
    auto& eng = proc.getEngine();
    auto meter = [] (float peakGain, float& db, float& pk, int& hold)
    {
        const float v = juce::Decibels::gainToDecibels (peakGain, -100.0f);
        db = v > db ? v : std::max (v, db - 0.9f);
        if (v >= pk) { pk = v; hold = 45; } else if (hold > 0) --hold; else pk = std::max (db, pk - 0.6f);
    };
    for (int c = 0; c < 2; ++c)
    {
        meter (eng.inPeakCh[(size_t) c].exchange (0.0f), inDb[(size_t) c], inPk[(size_t) c], inHold[(size_t) c]);
        meter (eng.outPeakCh[(size_t) c].exchange (0.0f), outDb[(size_t) c], outPk[(size_t) c], outHold[(size_t) c]);
    }
    for (int m = 0; m < kNumModules; ++m)
    {
        auto& l = modLevel[(size_t) m];
        const float v = juce::jlimit (0.0f, 1.0f, levels[(size_t) m]);
        l = v > l ? v : std::max (v, l - 0.035f);
    }
    // SIMPLE: each big knob's meter shows the busiest of the modules it moves (the main one counts most),
    // MASTER shows the whole chain at the MIX it is heard at, and DENSITY's grip.
    {
        std::array<float, numSimpleMeters> target {};
        const auto& infos = macroInfos();
        for (size_t i = 0; i < infos.size() && i < 5; ++i)
            for (size_t k = 0; k < infos[i].modules.size(); ++k)
                target[i] = std::max (target[i], juce::jlimit (0.0f, 1.0f, levels[(size_t) infos[i].modules[k]]) * (k == 0 ? 1.0f : 0.7f));
        float all = 0.0f;
        for (auto v : levels) all = std::max (all, juce::jlimit (0.0f, 1.0f, v));
        const float mixAmt = proc.apvts.getRawParameterValue ("master_mix")->load() * 0.01f;
        const float grip = juce::jlimit (0.0f, 1.0f, eng.getMaster().densityGrDb.load() / 6.0f);
        target[5] = std::max (all * mixAmt, grip);
        for (size_t i = 0; i < target.size(); ++i)
        {
            auto& l = simpleLevel[i];
            l = target[i] > l ? target[i] : std::max (target[i], l - 0.035f);
        }
    }
    repaint();
}

//==============================================================================
void TopDisplay::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation (-originX, -originY));
    const juce::Rectangle<float> box (originX, originY, width, height);
    g.setColour (panelFill); g.fillRoundedRectangle (box, 6.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (box.reduced (0.5f), 6.0f, 1.0f);

    {
        juce::Graphics::ScopedSaveState s (g);
        switch (mode)
        {
            case prism:     paintPrism (g); break;
            case waterfall: paintWaterfall (g); break;
            default:        paintHeat (g); break;
        }
    }
    paintSwitcher (g);
    paintMeters (g);
}

void TopDisplay::paintHeat (juce::Graphics& g)
{
    const float bw = aw / heatBars, gap = 1.4f, sh = (ah - gap * (heatSegs - 1)) / heatSegs;
    for (int b = 0; b < heatBars; ++b)
    {
        const float bx = ax + (float) b * bw, lv = barLevel[(size_t) b];
        const int litSegs = (int) std::floor (lv * heatSegs + 0.5f);
        if (litSegs > 0)   // soft glow behind the lit part
        {
            const float top = ay + ah - (float) litSegs * (sh + gap);
            g.setColour (ramp (heatRamp(), lv).withAlpha (0.13f));
            g.fillRoundedRectangle (bx - 1.2f, top - 1.5f, bw + 2.4f, ay + ah - top + 1.5f, 2.0f);
        }
        for (int i = 0; i < heatSegs; ++i)
        {
            const float t = ((float) i + 0.5f) / heatSegs;
            const float yy = ay + ah - (float) (i + 1) * sh - (float) i * gap;
            g.setColour (t <= lv ? ramp (heatRamp(), t) : rgb (31, 29, 36));
            g.fillRect (bx + 0.8f, yy, bw - 1.6f, sh);
        }
        const int pi = std::min ((int) (barPeak[(size_t) b] * heatSegs), heatSegs - 1);
        if (barPeak[(size_t) b] > 0.02f)
        {
            const float yy = ay + ah - (float) (pi + 1) * sh - (float) pi * gap;
            g.setColour (rgb (255, 250, 235));
            g.fillRect (bx + 0.8f, yy, bw - 1.6f, sh * 0.6f);
        }
    }
    for (auto [f, t] : { std::pair { 30.0f, "30" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                         { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } })
        label (g, freqX (f, ax, aw), ay + ah + 3.0f, t, labelCol, 7.5f, W::medium, 0);
}

void TopDisplay::paintPrism (juce::Graphics& g)
{
    const auto grid = rgb (34, 32, 40);
    g.setColour (grid);
    for (float f : { 30.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        g.fillRect (freqX (f, ax, aw), ay, 1.0f, ah);
    for (float db : { -12.0f, -24.0f, -36.0f, -48.0f })
        g.fillRect (ax, dbY (db, ay, ah), aw, 1.0f);

    auto curve = [&] (const std::array<float, curvePoints>& v)
    {
        juce::Path p;
        for (int i = 0; i < curvePoints; ++i)
        {
            const float x = ax + aw * (float) i / (curvePoints - 1), y = dbY (v[(size_t) i], ay, ah);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    const auto before = curve (curvePre), after = curve (curvePost);
    g.setColour (rgb (150, 150, 165, 0.47f));
    g.strokePath (before, juce::PathStrokeType (1.1f));

    auto fill = after;
    fill.lineTo (ax + aw, ay + ah); fill.lineTo (ax, ay + ah); fill.closeSubPath();
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (fill);
        juce::ColourGradient hz (rgb (235, 40, 80), ax, 0.0f, rgb (150, 90, 255), ax + aw, 0.0f, false);
        hz.addColour (0.18, rgb (255, 110, 40)); hz.addColour (0.38, rgb (245, 183, 0));
        hz.addColour (0.58, rgb (120, 220, 90)); hz.addColour (0.78, rgb (40, 200, 230));
        g.setGradientFill (hz);
        g.fillRect (ax, ay, aw, ah);
        // fade towards the bottom (alpha 235 at the top, 140 in the middle, 10 at the bottom)
        juce::ColourGradient vt (panelFill.withAlpha (1.0f - 235.0f / 255.0f), 0.0f, ay, panelFill.withAlpha (1.0f - 10.0f / 255.0f), 0.0f, ay + ah, false);
        vt.addColour (0.55, panelFill.withAlpha (1.0f - 140.0f / 255.0f));
        g.setGradientFill (vt);
        g.fillRect (ax, ay, aw, ah);
    }
    const auto lineCol = rgb (255, 250, 235);
    g.setColour (lineCol.withAlpha (0.10f)); g.strokePath (after, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (lineCol.withAlpha (0.22f)); g.strokePath (after, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (lineCol); g.strokePath (after, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    for (auto [f, t] : { std::pair { 30.0f, "30" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                         { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } })
        label (g, freqX (f, ax, aw), ay + ah + 3.0f, t, labelCol, 7.5f, W::medium, 0);
    label (g, ax + aw - 4.0f, 93.0f, "AFTER", rgb (255, 240, 210), 7.5f, W::bold, 1);
    label (g, ax + aw - 40.0f, 93.0f, "BEFORE", rgb (130, 130, 145), 7.5f, W::bold, 1);
}

void TopDisplay::paintWaterfall (juce::Graphics& g)
{
    const float x0 = 58.0f, w = 614.0f;
    const juce::Rectangle<float> area (x0, ay, w, ah);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (area, 3.0f);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (wfImage, area);
        g.setGradientFill (juce::ColourGradient (panelFill, x0, 0.0f, panelFill.withAlpha (0.0f), x0 + 30.0f, 0.0f, false));
        g.fillRect (x0, ay, 30.0f, ah);
    }
    g.setColour (rgb (255, 240, 210, 170.0f / 255.0f));
    g.fillRect (x0 + w - 1.5f, ay, 1.0f, ah);
    for (auto [f, t] : { std::pair { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                         { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } })
        label (g, x0 - 5.0f, ay + ah * (1.0f - std::log10 (f / 20.0f) / 3.0f) - 4.0f, t, labelCol, 7.0f, W::medium, 1);
    label (g, x0 + w - 2.0f, 93.0f, "NOW", rgb (220, 205, 180), 7.5f, W::bold, 1);
    label (g, x0, ay + ah + 3.0f, "last 4 seconds", labelCol, 7.5f, W::medium, -1);
}

void TopDisplay::paintSwitcher (juce::Graphics& g)
{
    const float x = 32.0f, y = 89.5f, h = 12.0f;
    const auto f = HittLookAndFeel::inter (W::bold, 7.5f);
    float total = 0.0f;
    std::array<float, numModes> pads {};
    for (int i = 0; i < numModes; ++i) { pads[(size_t) i] = juce::GlyphArrangement::getStringWidth (f, modeName (i)) + 14.0f; total += pads[(size_t) i]; }
    g.setColour (rgb (30, 28, 34)); g.fillRoundedRectangle (x, y, total, h, 6.0f);
    g.setColour (rgb (52, 48, 58)); g.drawRoundedRectangle (x + 0.5f, y + 0.5f, total - 1.0f, h - 1.0f, 5.5f, 1.0f);
    float cx = x;
    g.setFont (f);
    for (int i = 0; i < numModes; ++i)
    {
        const juce::Rectangle<float> r (cx, y, pads[(size_t) i], h);
        switcherRects[(size_t) i] = r;
        if (i == mode)
        {
            g.setGradientFill (juce::ColourGradient (rgb (255, 214, 90), r.getX(), 0.0f, rgb (240, 150, 10), r.getRight(), 0.0f, false));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (rgb (30, 20, 10));
        }
        else g.setColour (rgb (150, 142, 150));
        g.drawText (modeName (i), r.translated (0.0f, 0.3f), juce::Justification::centred, false);
        cx += pads[(size_t) i];
    }
}

void TopDisplay::paintMeters (juce::Graphics& g)
{
    const float mx = 690.0f;
    const char* names[] = { "IN", "OUT" };
    for (int i = 0; i < 2; ++i)
    {
        const float bx = mx + (float) i * 50.0f;
        const auto& lv = i == 0 ? inDb : outDb;
        const auto& pk = i == 0 ? inPk : outPk;
        for (int c = 0; c < 2; ++c)
            segMeter (g, bx + (float) c * 14.0f, 100.0f, 11.0f, 100.0f, meterPos (lv[(size_t) c]), 20, amberRamp(), 1.6f,
                      pk[(size_t) c] > -50.0f ? meterPos (pk[(size_t) c]) : -1.0f);
        label (g, bx + 12.5f, 206.0f, names[i], rgb (170, 160, 150), 8.0f, W::bold, 0);
    }
    for (auto [db, t] : { std::pair { "0", 1.0f }, { "-6", 0.85f }, { "-12", 0.7f }, { "-24", 0.45f }, { "-48", 0.05f } })
        label (g, mx + 39.0f, 100.0f + 100.0f * (1.0f - t) - 4.0f, db, labelCol, 6.5f, W::medium, 0);

    g.setColour (panelEdge);
    g.fillRect (mx + 98.0f, 98.0f, 1.0f, 116.0f);

    if (simple)
    {
        // the five big knobs and the master, each in its own colour
        const auto& infos = macroInfos();
        const float step = 184.5f / (float) numSimpleMeters;
        for (int i = 0; i < numSimpleMeters; ++i)
        {
            const bool master = i == numSimpleMeters - 1;
            const auto c = master ? col::gold : infos[(size_t) i].colour;
            const juce::String name = master ? "MASTER" : infos[(size_t) i].title;
            const float cx = mx + 105.0f + step * ((float) i + 0.5f) - 3.0f;
            const float lv = simpleLevel[(size_t) i];
            segMeter (g, cx - 9.0f, 100.0f, 18.0f, 100.0f, lv, 12, { { 0.0f, c.interpolatedWith (juce::Colours::black, 0.5f) },
                                                                     { 1.0f, c.interpolatedWith (juce::Colours::white, 0.3f) } }, 2.0f);
            g.setColour (lv > 0.02f ? c : rgb (50, 48, 56));
            g.fillEllipse (cx - 2.0f, 203.0f, 4.0f, 4.0f);
            label (g, cx, 209.0f, name, rgb (150, 144, 150), 5.6f, W::bold, 0);
        }
        return;
    }
    static const int shown[kNumModules] = { kPitch, kPunch, kComp, kSat, kSub, kAir, kClip, kBite, kVerb };
    for (int i = 0; i < kNumModules; ++i)
    {
        const int m = shown[i];
        static const char* shortNames[kNumModules] = { "PUN", "COM", "SAT", "SUB", "AIR", "CLI", "BIT", "VRB", "PIT" };
        const float bx = mx + 105.0f + (float) i * 20.5f;
        const auto c = col::module (m);
        const float lv = modLevel[(size_t) m];
        segMeter (g, bx, 100.0f, 14.0f, 100.0f, lv, 12, { { 0.0f, c.interpolatedWith (juce::Colours::black, 0.5f) },
                                                          { 1.0f, c.interpolatedWith (juce::Colours::white, 0.3f) } }, 2.0f);
        g.setColour (lv > 0.02f ? c : rgb (50, 48, 56));
        g.fillEllipse (bx + 5.0f, 203.0f, 4.0f, 4.0f);
        label (g, bx + 7.0f, 209.0f, shortNames[m], rgb (150, 144, 150), 6.3f, W::bold, 0);
    }
}
} // namespace hitt::ui
