// BladesCheck: runs the plugin layer of Diptych Kerf (formerly Unofficial Blades) without a host.
//
//   1. The list of controls is exactly the one that shipped in 0.1.0 (same ids, order, ranges, defaults, menu lists), so
//      saved projects and automation keep working. Anything added later must be at the end, with a version above 1.
//   2. Saved projects: this version's state comes back exactly (with the zoom); a project saved by 0.1.0 (written by the
//      0.1.0 code itself, kept in check/golden) loads with every control as saved and the panel at 100%.
//   3. The plugin layer runs sound through, finite and bounded, stereo and mono, with controls moving.
//   4. The panel: opens at every zoom size with the right window size; "DIPTYCH KERF" fits its title area at every size
//      (measured, and checked in the drawn pixels); every control of the plugin is on the panel, live (Offset waits while
//      Link is off, Frequency 2 while it is on), inside one frame; frame titles, knob names, value texts at their widest,
//      the Routing and Link texts, the menu and the notes all fit their places; the three Routing lines sit in the middle
//      of their frame (measured in the drawn pixels); the Zoom menu works.
//   5. The 30-times-a-second update (the value texts only) is much lighter than drawing the whole panel.
//
// The build workflow runs it on every push and fails if any check fails. "--snapshot <folder>" writes pictures of the panel.

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <vector>

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static constexpr double kPi = 3.14159265358979323846;

static std::vector<juce::RangedAudioParameter*> allParams (UnofficialBladesProcessor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            v.push_back (p);
    return v;
}
static juce::RangedAudioParameter* param (UnofficialBladesProcessor& proc, const char* id)
{
    return dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
}
static float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }
static void set (UnofficialBladesProcessor& proc, const char* id, float v) { setReal (param (proc, id), v); }

// Plays a sound through the whole plugin, block by block, like a host would.
struct Runner
{
    UnofficialBladesProcessor proc;
    double rate;
    int channels;
    long done = 0;
    explicit Runner (double sr = 48000.0, int ch = 2) : rate (sr), channels (ch)
    {
        proc.setPlayConfigDetails (ch, ch, sr, 512);
        proc.prepareToPlay (sr, 512);
    }
    ~Runner() { proc.releaseResources(); }
    // returns the peak; sets bad if any sample is not finite
    float run (double seconds, const std::function<float (long)>& in, bool& bad, const std::function<void()>& each = {})
    {
        juce::AudioBuffer<float> buf (channels, 512);
        juce::MidiBuffer midi;
        float peak = 0.0f;
        const long total = (long) (seconds * rate);
        for (long n = 0; n < total; n += 512)
        {
            if (each) each();
            for (int i = 0; i < 512; ++i)
                for (int c = 0; c < channels; ++c) buf.setSample (c, i, in (done + n + i));
            midi.clear();
            proc.processBlock (buf, midi);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < 512; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (! std::isfinite (v)) bad = true;
                    peak = std::max (peak, std::fabs (v));
                }
        }
        done += total;
        return peak;
    }
};
static float tone (double sr, long i)
{
    const double t = (double) i / sr;
    return (float) (0.5 * std::sin (2.0 * kPi * 220.0 * t));
}

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (UnofficialBladesProcessor& proc)
{
    juce::StringArray lines;
    int i = 0;
    for (auto* p : allParams (proc))
    {
        const auto& r = p->getNormalisableRange();
        // rounded to 4 places (a default such as 0 can come out as -0.000001 from the float conversion on another machine)
        auto num = [] (float v, int places) { const double r = std::round ((double) v * 10000.0) / 10000.0; return juce::String (r == 0.0 ? 0.0 : r, places); };
        juce::String line;
        line << i++ << " " << p->paramID << " v" << p->getVersionHint() << " | " << p->getName (100)
             << " | range " << num (r.start, 4) << ".." << num (r.end, 4) << " step " << num (r.interval, 4)
             << " | default " << num (p->convertFrom0to1 (p->getDefaultValue()), 4);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) line << " | choices " << c->choices.joinIntoString (";");
        if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr) line << " | switch";
        lines.add (line);
    }
    return lines;
}

static void testControlList (UnofficialBladesProcessor& proc, const juce::File& goldenDir, bool writeGolden)
{
    const auto now = dumpLayout (proc);
    const juce::File first = goldenDir.getChildFile ("layout-0.1.0.txt");
    if (writeGolden)
    {
        first.replaceWithText (now.joinIntoString ("\n") + "\n");
        std::printf ("wrote %s (%d controls)\n", first.getFullPathName().toRawUTF8(), now.size());
        return;
    }
    CHECK (first.existsAsFile(), "the shipped control list is stored");
    for (const auto& f : goldenDir.findChildFiles (juce::File::findFiles, false, "layout-*.txt"))
    {
        juce::StringArray old;
        old.addLines (f.loadFileAsString());
        old.removeEmptyStrings();
        CHECK (now.size() >= old.size(), "%s: control count %d is smaller than the shipped %d", f.getFileName().toRawUTF8(), now.size(), old.size());
        int same = 0;
        for (int i = 0; i < old.size() && i < now.size(); ++i)
        {
            if (old[i] == now[i]) ++same;
            else std::printf ("control %d differs from %s:\n   shipped: %s\n   now:     %s\n", i, f.getFileName().toRawUTF8(), old[i].toRawUTF8(), now[i].toRawUTF8());
        }
        CHECK (same == old.size(), "%s: %d of %d controls identical (ids, order, version, range, default, menus)", f.getFileName().toRawUTF8(), same, old.size());
        for (int i = old.size(); i < now.size(); ++i)
            CHECK (! now[i].contains (" v1 "), "control added after %s must be version 2 or later: %s", f.getFileName().toRawUTF8(), now[i].toRawUTF8());
        std::printf ("control list: %d controls, first %d identical to %s\n", now.size(), same, f.getFileName().toRawUTF8());
    }
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void testSavedProjects (const juce::File& goldenDir)
{
    UnofficialBladesProcessor a;
    std::mt19937 rng (7);
    for (auto* p : allParams (a)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (rng));
    a.setZoom (3);
    juce::MemoryBlock saved;
    a.getStateInformation (saved);

    UnofficialBladesProcessor b;
    b.setStateInformation (saved.getData(), (int) saved.getSize());
    int same = 0, total = 0;
    for (auto* p : allParams (a)) { ++total; same += realValue (p) == realValue (param (b, p->paramID.toRawUTF8())) ? 1 : 0; }
    CHECK (same == total, "state round trip: %d of %d controls equal", same, total);
    CHECK (b.getZoom() == 3, "the zoom comes back with the project (%d)", b.getZoom());
    juce::MemoryBlock again;
    b.getStateInformation (again);
    CHECK (again == saved, "saving the loaded project gives the same bytes");

    // a project without a zoom in it loads with every control as saved; the panel stays at 100%
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
    CHECK (xml != nullptr && xml->hasAttribute ("zoom"), "the saved state carries the zoom");
    if (xml != nullptr)
    {
        xml->removeAttribute ("zoom");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        UnofficialBladesProcessor c;
        c.setStateInformation (old.getData(), (int) old.getSize());
        int sameOld = 0;
        for (auto* p : allParams (a)) sameOld += realValue (p) == realValue (param (c, p->paramID.toRawUTF8())) ? 1 : 0;
        CHECK (sameOld == total, "a project without zoom loads: %d of %d controls as saved", sameOld, total);
        CHECK (c.getZoom() == UnofficialBladesProcessor::kDefaultZoom, "it opens at 100%% (%d)", c.getZoom());
    }

    // a project written by the real 0.1.0 code (check/golden/state-0.1.0.xml) loads with every control as saved
    const auto goldFile = goldenDir.getChildFile ("state-0.1.0.xml");
    CHECK (goldFile.existsAsFile(), "a state written by 0.1.0 is stored");
    if (auto g = juce::parseXML (goldFile))
    {
        juce::MemoryBlock blob;
        juce::AudioProcessor::copyXmlToBinary (*g, blob);
        UnofficialBladesProcessor d;
        d.setStateInformation (blob.getData(), (int) blob.getSize());
        int n = 0, ok = 0;
        for (auto* e : g->getChildIterator())
        {
            if (! e->hasTagName ("PARAM")) continue;
            ++n;
            auto* p = param (d, e->getStringAttribute ("id").toRawUTF8());
            const double want = e->getDoubleAttribute ("value");
            if (p != nullptr && std::fabs ((double) realValue (p) - want) <= 1e-5 * std::max (1.0, std::fabs (want))) ++ok;
            else std::printf ("0.1.0 state: %s expected %g\n", e->getStringAttribute ("id").toRawUTF8(), want);
        }
        CHECK (n == (int) allParams (d).size() && ok == n, "a project saved by 0.1.0 loads: %d of %d controls as saved (the file lists %d)", ok, n, n);
        CHECK (d.getZoom() == UnofficialBladesProcessor::kDefaultZoom, "a project saved by 0.1.0 opens at 100%% (%d)", d.getZoom());
        std::printf ("saved projects: %d controls round trip, zoom, project without zoom, project written by 0.1.0 (%d controls)\n", total, n);
    }
}

// ------------------------------------------------------------------------------------------------ 3. the plugin layer runs

static void testHosting()
{
    for (int ch : { 2, 1 })
    {
        Runner r (48000.0, ch);
        bool bad = false;
        const float peak = r.run (1.0, [&] (long i) { return tone (48000.0, i); }, bad);
        CHECK (! bad && peak > 0.05f && peak < 20.0f, "%d channel(s), defaults: finite, peak %.3f", ch, peak);
    }
    // every control moved at random, block by block: finite and bounded
    {
        Runner r (44100.0, 2);
        std::mt19937 rng (11);
        bool bad = false;
        const float peak = r.run (6.0, [&] (long i) { return tone (44100.0, i); }, bad, [&]
        {
            for (auto* p : allParams (r.proc)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (rng));
        });
        CHECK (! bad && peak < 200.0f, "controls moved at random for 6 s: finite, peak %.2f", peak);
    }
    std::printf ("hosting: stereo and mono pass sound, random moves stay finite\n");
}

// ------------------------------------------------------------------------------------------------ 4. the panel

static juce::Component* findById (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren())
        if (auto* f = findById (*child, id)) return f;
    return nullptr;
}

static void testPanel()
{
    using namespace BldStyle;
    const float w = titleWidth();
    CHECK (w > 100.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"DIPTYCH KERF\": %.1f of %.0f panel units\n", w, titleRight - titleLeft);

    for (int z = 0; z < UnofficialBladesProcessor::kNumZooms; ++z)
    {
        UnofficialBladesProcessor proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const float s = UnofficialBladesProcessor::kZooms[z];
        CHECK (ed != nullptr && ed->getWidth() == juce::roundToInt (panelW * s) && ed->getHeight() == juce::roundToInt (panelH * s),
               "zoom %.0f%%: window %d x %d", s * 100.0f, ed->getWidth(), ed->getHeight());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        CHECK (img.isValid() && img.getWidth() == ed->getWidth(), "zoom %.0f%%: the panel draws", s * 100.0f);
        // in the drawn pixels: the title's gold stays inside its area, and nothing bright sits in the gaps between the
        // title area and the two ornament lines
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 100 && spill == 0, "zoom %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
    }

    UnofficialBladesProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
    auto* ed = dynamic_cast<BladesEditor*> (edBase.get());
    CHECK (ed != nullptr, "the panel opens");
    if (ed == nullptr) return;
    auto& panel = ed->getPanel();

    // every control of the plugin is on the panel, inside the panel; live except Offset (it waits while Link is off)
    int found = 0, total = 0;
    for (auto* p : allParams (proc))
    {
        ++total;
        auto* c = findById (panel, p->paramID);
        const bool waits = p->paramID == "offset";
        const bool ok = c != nullptr && c->isEnabled() == ! waits && c->isVisible() && panel.getLocalBounds().contains (c->getBounds());
        found += ok ? 1 : 0;
        CHECK (ok, "control %s is on the panel (and live unless it waits for Link)", p->paramID.toRawUTF8());
    }
    std::printf ("panel: %d of %d controls found on the panel\n", found, total);
    CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");
    CHECK (BladesPanel::knobDefs().size() == 16, "16 knobs");

    // Link on: Frequency 2 waits, Offset is live; Link off: back again
    {
        auto live = [&] (const char* id) { auto* c = findById (panel, id); return c != nullptr && c->isEnabled() && c->getAlpha() > 0.99f; };
        auto waiting = [&] (const char* id) { auto* c = findById (panel, id); return c != nullptr && ! c->isEnabled() && c->getAlpha() < 0.5f; };
        CHECK (live ("freq2") && live ("freq1") && waiting ("offset"), "Link off: Frequency 2 live, Offset waits");
        set (proc, "link", 1.0f);
        panel.refreshNow();
        CHECK (waiting ("freq2") && live ("freq1") && live ("offset"), "Link on: Frequency 2 waits, Offset live");
        set (proc, "link", 0.0f);
        panel.refreshNow();
        CHECK (live ("freq2") && waiting ("offset"), "Link off again");
    }

    // frames: inside the panel, none on top of another; every control lies inside exactly one frame; titles fit their frame
    {
        const auto& fr = BladesPanel::frames();
        int overlaps = 0;
        for (size_t i = 0; i < fr.size(); ++i)
        {
            const auto ri = juce::Rectangle<float> (fr[i].x, fr[i].y, fr[i].w, fr[i].h);
            CHECK (juce::Rectangle<float> (0, 0, (float) panelW, (float) panelH).contains (ri), "frame %s is inside the panel", fr[i].title);
            const float tw = widthOf (fr[i].title, font (11.0f, false, 2.0f));
            CHECK (18.0f + tw + 6.0f <= fr[i].w - 10.0f, "frame title %s (%.1f) fits its frame (%.1f): its gap in the top line must not reach the rounded corner", fr[i].title, tw, fr[i].w);
            for (size_t j = i + 1; j < fr.size(); ++j)
                if (ri.intersects (juce::Rectangle<float> (fr[j].x, fr[j].y, fr[j].w, fr[j].h))) ++overlaps;
        }
        CHECK (overlaps == 0, "no two frames overlap (%d)", overlaps);
        for (auto* c : panel.getChildren())
        {
            if (c->getComponentID().isEmpty() || c->getComponentID() == "zoom") continue;
            int in = 0;
            for (const auto& f : fr)
                if (juce::Rectangle<float> (f.x + 6.0f, f.y + 6.0f, f.w - 12.0f, f.h - 12.0f).contains (c->getBounds().toFloat())) ++in;
            CHECK (in == 1, "%s lies inside one frame (%d)", c->getComponentID().toRawUTF8(), in);
        }
        // a knob's value text sits inside the frame of its knob
        for (const auto& k : BladesPanel::knobDefs())
        {
            int in = 0;
            const juce::Rectangle<float> v (k.cx - 47.0f, k.cy + 56.0f, 94.0f, 17.0f);
            for (const auto& f : fr)
                if (juce::Rectangle<float> (f.x, f.y, f.w, f.h).contains (v)) ++in;
            CHECK (in == 1, "value text of %s lies inside one frame", k.id);
        }
    }

    // texts fit their places (panel units)
    {
        float worst = 0.0f;
        auto fits = [&] (const juce::String& s, float room, const char* what, float size = 11.0f, float spacing = 1.0f)
        {
            const float tw = textWidth (s, size, false, spacing);
            worst = std::max (worst, tw / room);
            CHECK (tw <= room, "%s \"%s\" is %.1f wide, room %.1f", what, s.toRawUTF8(), tw, room);
        };
        for (const auto& k : BladesPanel::knobDefs())
            fits (k.name, BladesPanel::kValueRoom, "knob name", 11.0f, 2.0f);
        // value texts at their widest: every knob at several settings, and at the special words
        for (const auto& k : BladesPanel::knobDefs())
        {
            auto* p = param (proc, k.id);
            for (float n : { 0.0f, 0.02f, 0.25f, 0.5f, 0.6f, 0.75f, 0.98f, 1.0f })
            {
                p->setValueNotifyingHost (n);
                panel.refreshNow();
                fits (panel.valueText (k.id), BladesPanel::kValueRoom, (juce::String ("value of ") + k.id).toRawUTF8(), 11.0f, 0.0f);
            }
            p->setValueNotifyingHost (p->getDefaultValue());
            panel.refreshNow();
        }
        // Routing: the longest choice fits the list's room; Link's label fits its button
        if (auto* io = dynamic_cast<BldSegments*> (findById (panel, "io")))
            for (const auto& l : io->getLabels())
                fits (l, (float) io->getWidth() - 18.0f, "routing choice", 11.0f, 1.2f);
        if (auto* lk = dynamic_cast<BldSegments*> (findById (panel, "link")))
            for (const auto& l : lk->getLabels())
                fits (l, (float) lk->getWidth() - (20.0f + BldDraw::roundR + BldDraw::roundTextGap), "link label", BldDraw::labelSize, BldDraw::labelSpacing);
        // the Zoom menu's entries
        if (auto* cb = dynamic_cast<juce::ComboBox*> (findById (panel, "zoom")))
            for (int i = 0; i < cb->getNumItems(); ++i)
                fits (cb->getItemText (i), ((float) cb->getWidth() - 14.0f) / 0.93f, "zoom entry", 11.0f, 1.0f);
        // the notes: inside their frame, and inside the 600-unit text box the panel draws them in
        for (const char* n : { "Dual multimode filter, modelled from a published circuit.",
                               "FM: send a track to this plug-in's sidechain input and turn up FM 1 / FM 2 (negative values invert).",
                               "LINK: filter 2 follows filter 1 and its frequency knob becomes OFFSET.",
                               "TOPOLOGY (mix output only): 0 = filter 1 into filter 2, middle = parallel, 100 = filter 1 alone.",
                               "DRIVE: 0 = clean; turning it up folds the signal back on itself." })
            fits (n, 600.0f, "note", 11.0f, 0.0f);
        std::printf ("panel texts: the tightest text uses %.0f%% of its room\n", worst * 100.0f);
    }

    // the three Routing lines sit in the middle of their frame, measured in the drawn pixels (100%)
    {
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        const juce::Rectangle<float> f (547.5f, 372.5f, 306.0f, 144.0f);
        int x0 = 100000, x1 = -1, y0 = 100000, y1 = -1;
        for (int y = (int) f.getY() + 12; y < (int) (f.getBottom() - 6); ++y)
            for (int x = (int) f.getX() + 8; x < (int) (f.getRight() - 8); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.3f) { x0 = std::min (x0, x); x1 = std::max (x1, x); y0 = std::min (y0, y); y1 = std::max (y1, y); }
        const float left = (float) x0 - f.getX(), right = f.getRight() - (float) (x1 + 1);
        const float top = (float) y0 - f.getY(), bottom = f.getBottom() - (float) (y1 + 1);
        std::printf ("routing lines: margins left %.1f right %.1f top %.1f bottom %.1f (pixels at 100%%)\n", left, right, top, bottom);
        CHECK (x1 > x0 && y1 > y0, "the Routing lines are drawn");
        CHECK (std::fabs (left - right) <= 1.5f && std::fabs (top - bottom) <= 1.5f,
               "the Routing lines are centred in their frame (left %.1f right %.1f top %.1f bottom %.1f)", left, right, top, bottom);
    }

    // Zoom menu
    auto& zoom = panel.getZoomMenu();
    CHECK (zoom.getNumItems() == 5 && zoom.getItemText (1) == "ZOOM 100%", "Zoom menu: %d entries", zoom.getNumItems());
    zoom.setSelectedId (4, juce::sendNotificationSync);
    CHECK (proc.getZoom() == 3 && ed->getWidth() == juce::roundToInt (panelW * 1.5f), "choosing Zoom 150%% resizes the window (%d)", ed->getWidth());
}

// ------------------------------------------------------------------------------------------------ 5. drawing cost

static void testDrawingCost()
{
    for (int z : { 1, 4 })
    {
        UnofficialBladesProcessor proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<BladesEditor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        const float s = UnofficialBladesProcessor::kZooms[z];
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::RectangleList<int> live;
        for (const auto& a : BladesPanel::liveAreas())
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = ed->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at zoom %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "zoom %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 10.0, "zoom %.0f%%: the live update takes %.2f ms (limit 10 ms; 30 updates a second)", s * 100.0f, tick);
    }
}

// ------------------------------------------------------------------------------------------------ pictures of the panel

static void shoot (UnofficialBladesProcessor& proc, const juce::File& dir, const char* name)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    if (auto* e = dynamic_cast<BladesEditor*> (editor.get())) e->getPanel().refreshNow();
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat png;
    juce::FileOutputStream out (dir.getChildFile (name));
    out.setPosition (0);
    out.truncate();
    png.writeImageToStream (image, out);
}

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    {
        UnofficialBladesProcessor p;
        shoot (p, dir, "panel-first-load-100.png");
        p.setZoom (0); shoot (p, dir, "panel-zoom-75.png");
        p.setZoom (4); shoot (p, dir, "panel-zoom-200.png");
    }
    {
        UnofficialBladesProcessor p;                       // Link on, stereo routing, settings spread about
        set (p, "link", 1.0f); set (p, "io", 1.0f);
        set (p, "freq1", 220.0f); set (p, "reso1", 0.8f); set (p, "morph1", 0.5f); set (p, "level1", 0.9f); set (p, "drive1", 0.35f);
        set (p, "freq2", 5000.0f); set (p, "reso2", 0.45f); set (p, "morph2", 1.0f); set (p, "level2", 0.3f); set (p, "drive2", 1.0f);
        set (p, "topo", 0.5f); set (p, "offset", 1.25f); set (p, "fm1", 0.6f); set (p, "fm2", -1.0f); set (p, "ingain", -6.0f); set (p, "outgain", 12.0f);
        p.setZoom (1);
        shoot (p, dir, "panel-link-on-stereo-100.png");
    }
    {
        UnofficialBladesProcessor p;                       // the widest texts: top of the range, split output
        set (p, "io", 2.0f);
        set (p, "freq1", 24000.0f); set (p, "freq2", 5.0f); set (p, "topo", 1.0f); set (p, "offset", -5.0f);
        set (p, "fm1", -1.0f); set (p, "fm2", 1.0f); set (p, "ingain", -24.0f); set (p, "outgain", -24.0f);
        shoot (p, dir, "panel-widest-texts-100.png");
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    bool writeGolden = false;
    juce::File goldenDir (BLADES_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") writeGolden = true;
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
    }

    {
        UnofficialBladesProcessor proc;
        testControlList (proc, goldenDir, writeGolden);
    }
    if (writeGolden) return 0;

    testSavedProjects (goldenDir);
    testHosting();
    testPanel();
    testDrawingCost();

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
