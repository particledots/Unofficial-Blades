#include "PluginEditor.h"

using namespace BldStyle;
using Kind = BldSegments::Kind;

namespace
{
    // Layout (panel units). Columns: A = Sidechain FM, B = the two filters, C = Gain. Rows: 1 = Filter 1, 2 = Filter 2,
    // 3 = Link, Topology, Routing; then the notes.
    constexpr float AX = 14.5f, AW = 134.0f, BX = 160.5f, BW = 520.0f, CX = 696.5f, CW = 157.0f;
    constexpr float R1 = 48.5f, R2 = 208.5f, R3 = 372.5f, RH = 144.0f;
    constexpr float kNotesY = 532.5f, kNotesH = 92.0f;
    constexpr float kKnobCentreInFrame = 53.5f;       // a knob's centre below its frame's top line
    constexpr float kFilterX0 = BX + 64.0f, kFilterDx = 98.0f;
    constexpr float kTopologyX = BX + 64.0f + 2.0f * kFilterDx;     // under Morph
    constexpr float kLinkFrameW = 279.0f;
    constexpr float kRoutingX = 547.5f, kRoutingW = 306.0f;

    const juce::Font& capsFont() { static const juce::Font f = font (11.0f, false, 2.0f); return f; }

    void stroke (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, float w = 0.9f)
    {
        g.setColour (gold());
        juce::Path p;
        p.startNewSubPath (a);
        p.lineTo (b);
        g.strokePath (p, juce::PathStrokeType (w));
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    juce::String hzText (double v)  { return v < 1000.0 ? juce::String (v, v < 100.0 ? 1 : 0) + " Hz" : juce::String (v / 1000.0, 2) + " kHz"; }
    juce::String pct (double v)     { return juce::String ((int) std::lround (v * 100.0)) + " %"; }
    juce::String signedPct (double v) { return (v > 0 ? "+" : "") + juce::String ((int) std::lround (v * 100.0)) + " %"; }
    juce::String morphText (double v)
    {
        return v < 0.03 ? juce::String ("LP") : std::fabs (v - 0.5) < 0.03 ? juce::String ("BP") : v > 0.97 ? juce::String ("HP") : pct (v);
    }
    juce::String topologyText (double v)
    {
        return v < 0.03 ? juce::String ("serial 1 > 2") : std::fabs (v - 0.5) < 0.03 ? juce::String ("parallel") : v > 0.97 ? juce::String ("1 only") : pct (v);
    }
    juce::String offsetText (double v) { return (v >= 0 ? "+" : "") + juce::String (v, 2) + " oct"; }
    juce::String dbText (double v)     { return juce::String (v, 1) + " dB"; }
    double pctValue (const juce::String& s) { return s.getDoubleValue() / 100.0; }
}

const std::vector<BladesPanel::Frame>& BladesPanel::frames()
{
    static const std::vector<Frame> f = {
        { AX, R1, AW, R2 + RH - R1, "SIDECHAIN FM" },
        { BX, R1, BW, RH, "FILTER 1" },
        { BX, R2, BW, RH, "FILTER 2" },
        { CX, R1, CW, R2 + RH - R1, "GAIN" },
        { AX, R3, kLinkFrameW, RH, "LINK" },
        { kTopologyX - 111.0f, R3, 222.0f, RH, "TOPOLOGY" },
        { kRoutingX, R3, kRoutingW, RH, "ROUTING" },
        { AX, kNotesY, 839.0f, kNotesH, "NOTES" } };
    return f;
}

const std::vector<BladesPanel::KnobDef>& BladesPanel::knobDefs()
{
    const float y1 = R1 + kKnobCentreInFrame, y2 = R2 + kKnobCentreInFrame, y3 = R3 + kKnobCentreInFrame;
    auto fx = [] (int i) { return kFilterX0 + kFilterDx * (float) i; };
    static const std::vector<KnobDef> k = {
        { "freq1", "FREQUENCY", fx (0), y1 }, { "reso1", "RESONANCE", fx (1), y1 }, { "morph1", "MORPH", fx (2), y1 },
        { "level1", "LEVEL", fx (3), y1 },    { "drive1", "DRIVE", fx (4), y1 },
        { "freq2", "FREQUENCY", fx (0), y2 }, { "reso2", "RESONANCE", fx (1), y2 }, { "morph2", "MORPH", fx (2), y2 },
        { "level2", "LEVEL", fx (3), y2 },    { "drive2", "DRIVE", fx (4), y2 },
        { "fm1", "FM 1", AX + AW * 0.5f, y1 }, { "fm2", "FM 2", AX + AW * 0.5f, y2 },
        { "ingain", "INPUT", CX + 78.5f, y1 }, { "outgain", "OUTPUT", CX + 78.5f, y2 },
        { "topo", "TOPOLOGY", kTopologyX, y3 }, { "offset", "OFFSET", fx (0), y3 } };
    return k;
}

juce::Array<juce::Rectangle<int>> BladesPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& k : knobDefs())
        a.add ({ juce::roundToInt (k.cx - 49.0f), juce::roundToInt (k.cy + 56.0f), 98, 17 });       // the value under each knob
    return a;
}

// ================================================================================================ panel

BladesPanel::BladesPanel (UnofficialBladesProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header: Zoom
    for (int i = 0; i < UnofficialBladesProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("ZOOM " + juce::String (juce::roundToInt (UnofficialBladesProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (752, 14, 96, 22);
    zoomMenu.setName ("Zoom");
    zoomMenu.setComponentID ("zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    // The knobs, with the texts the old panel showed under them
    for (const auto& k : knobDefs())
        knob (k);
    for (auto& kn : knobs)
    {
        const auto id = kn->getComponentID();
        if (id.startsWith ("freq"))        kn->textFromValueFunction = hzText;
        else if (id.startsWith ("reso") || id.startsWith ("level") || id.startsWith ("drive")) kn->textFromValueFunction = pct;
        else if (id.startsWith ("morph"))  kn->textFromValueFunction = morphText;
        else if (id == "topo")             kn->textFromValueFunction = topologyText;
        else if (id == "offset")           kn->textFromValueFunction = offsetText;
        else if (id.startsWith ("fm"))     kn->textFromValueFunction = signedPct;
        else                               kn->textFromValueFunction = dbText;      // ingain, outgain
        kn->valueFromTextFunction = pctValue;
    }

    // Link: a round button, centred in the room left of Offset
    {
        const float w = BldSegments::naturalWidth ("LINK 2 TO 1", Kind::Round);
        const float room = (AX + (kFilterX0 - kRing)) * 0.5f;                   // middle of the space between the frame's left and the knob's arc
        segs ("link", { "LINK 2 TO 1" }, { juce::roundToInt (room - w * 0.5f), juce::roundToInt (R3 + kKnobCentreInFrame - 17.0f), juce::roundToInt (w), 34 }, Kind::Round);
    }

    // Routing: three choices, the block of lamps and texts centred in the frame (both ways)
    {
        const juce::StringArray labels { "MONO IN > MIX OUT", "STEREO: L > 1, R > 2", "MONO IN > SPLIT OUT" };
        float widest = 0.0f;
        for (const auto& l : labels) widest = std::max (widest, textWidth (l, 11.0f, false, 1.2f));
        const float blockW = 18.0f + widest - 5.8f;                              // from the lamp's left edge to the longest text's end
        const float x0 = kRoutingX + kRoutingW * 0.5f - blockW * 0.5f - 5.8f + 1.0f;   // (+1: measured in the drawn pixels by BladesCheck)    // the lamp's left edge sits 5.8 inside the bounds
        const int h = 67;                                                         // three rows; centred on the frame's middle
        const float top = R3 + RH * 0.5f - (float) h * 0.5f;
        segs ("io", labels, { juce::roundToInt (x0), juce::roundToInt (top), juce::roundToInt (18.0f + widest + 4.0f), h }, Kind::List);
    }

    texts.assign (knobs.size(), juce::String());
    tick();
    startTimerHz (30);
}

BladesPanel::~BladesPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

BldKnob& BladesPanel::knob (const KnobDef& d)
{
    knobs.push_back (std::make_unique<BldKnob> (proc.apvts, d.id));
    auto& k = *knobs.back();
    k.setBounds (juce::roundToInt (d.cx - kRing), juce::roundToInt (d.cy - kRing), 62, 62);
    k.setComponentID (d.id);
    addAndMakeVisible (k);
    return k;
}

BldSegments& BladesPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, Kind kind)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
    jassert (prm != nullptr);
    segments.push_back (std::make_unique<BldSegments> (*prm, std::move (labels), kind));
    auto& s = *segments.back();
    s.setBounds (r);
    s.setComponentID (id);
    addAndMakeVisible (s);
    return s;
}

bool BladesPanel::isDimmed (const char* id) const
{
    const juce::String s (id);
    if (s == "freq2") return linkOn;
    if (s == "offset") return ! linkOn;
    return false;
}

juce::String BladesPanel::valueText (const juce::String& id) const
{
    for (size_t i = 0; i < knobs.size(); ++i)
        if (knobs[i]->getComponentID() == id) return texts[i];
    return {};
}

void BladesPanel::tick()
{
    // Link on: Frequency 2 follows Frequency 1, so its knob waits and Offset takes over (as before the restyle)
    const bool link = proc.apvts.getRawParameterValue ("link")->load() > 0.5f;
    if (link != linkOn || ! linkKnown)
    {
        linkKnown = true;
        linkOn = link;
        for (auto& k : knobs)
        {
            const bool dim = isDimmed (k->getComponentID().toRawUTF8());
            k->setEnabled (! dim);
            k->setAlpha (dim ? dimAlpha : 1.0f);
        }
        backdrop.repaint();
        repaint();
    }
    if (texts.size() != knobs.size()) texts.assign (knobs.size(), juce::String());
    const auto areas = liveAreas();
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const auto s = knobs[i]->getTextFromValue (knobs[i]->getValue());
        if (s != texts[i])
        {
            texts[i] = s;
            repaint (areas[(int) i]);
        }
    }
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void BladesPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header: the title between two gold ornament lines
    textIn (g, "DIPTYCH KERF", titleFont(), titleCentre, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (ornamentLeftEnd - 78.0f, 24.6f, 78.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 78.0f, 0.8f);
    g.fillEllipse (ornamentLeftEnd - 78.0f - 1.8f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (ornamentRightStart + 78.0f - 1.8f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);

    // Section frames, each with its title set into the top line
    for (const auto& f : frames())
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String t (f.title);
        const float tw = widthOf (t, capsFont());
        const float tx = f.x + 18.0f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // The flow lines: FM 1 and FM 2 run to the Frequency knob of their filter; Offset runs up to Filter 2 (its Frequency column)
    const float y1 = R1 + kKnobCentreInFrame, y2 = R2 + kKnobCentreInFrame;
    for (float y : { y1, y2 })
    {
        stroke (g, { AX + AW * 0.5f + kRing, y }, { kFilterX0 - kRing, y });
        node (g, AX + AW, y);
        node (g, BX, y);
    }
    stroke (g, { kFilterX0, R3 + kKnobCentreInFrame - kRing }, { kFilterX0, R2 + RH });
    node (g, kFilterX0, R3);
    node (g, kFilterX0, R2 + RH);

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end, and their labels
    for (const auto& k : knobDefs())
    {
        const float a = isDimmed (k.id) ? dimAlpha : 1.0f;
        juce::Path arc;
        arc.addCentredArc (k.cx, k.cy, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold().withMultipliedAlpha (a));
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.cx - d - 1.8f, k.cy + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.cx + d - 1.8f, k.cy + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.name, capsFont(), k.cx, k.cy + 52.0f, text().withMultipliedAlpha (a), juce::Justification::centred);
    }

    // Notes: what the old panel said at its foot, one line each
    static const char* notes[5] = {
        "Dual multimode filter, modelled from a published circuit.",
        "FM: send a track to this plug-in's sidechain input and turn up FM 1 / FM 2 (negative values invert).",
        "LINK: filter 2 follows filter 1 and its frequency knob becomes OFFSET.",
        "TOPOLOGY (mix output only): 0 = filter 1 into filter 2, middle = parallel, 100 = filter 1 alone.",
        "DRIVE: 0 = clean; turning it up folds the signal back on itself." };
    for (int i = 0; i < 5; ++i)
        textAt (g, notes[i], 36.0f, 559.0f + 14.0f * (float) i, muted(), 11.0f, juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------ live drawing

void BladesPanel::paintOverChildren (juce::Graphics& g)
{
    const auto& defs = knobDefs();
    for (size_t i = 0; i < defs.size() && i < texts.size(); ++i)
    {
        const float a = isDimmed (defs[i].id) ? dimAlpha : 1.0f;
        textAt (g, texts[i], defs[i].cx, defs[i].cy + 67.0f, muted().withMultipliedAlpha (a), 11.0f);
    }
}

// ================================================================================================ editor

BladesEditor::BladesEditor (UnofficialBladesProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void BladesEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = UnofficialBladesProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void BladesEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void BladesEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
