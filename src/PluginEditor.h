// The Diptych Kerf panel (formerly Unofficial Blades). Laid out at 868 x 639 units like the approved mock-up (2 Dec 2026,
// the gold "sections" look of Anamnesis 0.3.1) and scaled to the window by the Zoom menu (75% to 200%).
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, flow lines, notes) is a child component drawn once into a
//     stored picture (redrawn only when the window opens, the zoom changes, or Link is switched, which dims Frequency 2
//     or Offset);
//   - 30 times a second only the value texts under the knobs are redrawn (and only when a text has changed).

#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Controls.h"

class BladesPanel : public juce::Component, private juce::Timer
{
public:
    explicit BladesPanel (UnofficialBladesProcessor&);
    ~BladesPanel() override;

    void paintOverChildren (juce::Graphics&) override;

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }
    // For the check program: the fixed artwork layer, the areas redrawn when a text changes (panel units), the frames,
    // the knobs, and the text under a knob.
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();

    struct Frame { float x, y, w, h; const char* title; };
    static const std::vector<Frame>& frames();
    struct KnobDef { const char* id; const char* name; float cx, cy; };
    static const std::vector<KnobDef>& knobDefs();
    static constexpr float kRing = 31.0f;                 // the gold range arc's radius
    static constexpr float kValueRoom = 94.0f;            // room for a value text (knobs are 98 units apart)

    juce::String valueText (const juce::String& id) const;
    void refreshNow() { tick(); }

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (BladesPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        BladesPanel& owner;
    };

    void timerCallback() override { tick(); }
    void tick();
    BldKnob& knob (const KnobDef&);
    BldSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, BldSegments::Kind kind);
    void paintBackdrop (juce::Graphics&);
    bool isDimmed (const char* id) const;                 // Frequency 2 while Link is on; Offset while it is off

    UnofficialBladesProcessor& proc;
    BldLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<BldKnob>> knobs;
    std::vector<juce::String> texts;
    std::vector<std::unique_ptr<BldSegments>> segments;
    juce::ComboBox zoomMenu;
    bool linkOn = false, linkKnown = false;
};

class BladesEditor : public juce::AudioProcessorEditor
{
public:
    explicit BladesEditor (UnofficialBladesProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    BladesPanel& getPanel() { return panel; }
    void applyZoom (int zoomIndex);

private:
    UnofficialBladesProcessor& proc;
    BladesPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BladesEditor)
};
