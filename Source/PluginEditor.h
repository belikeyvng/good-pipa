#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

namespace ui
{
const juce::Colour woodDark  { 0xff2f1c10 }, woodMid { 0xff58361d }, woodLight { 0xff8a5a32 };
const juce::Colour panel     { 0xff0c2420 }, panelEdge { 0xff2b5a4f };
const juce::Colour teal      { 0xff7fd6bf }, cream { 0xffe9dcc4 }, amber { 0xffe3a548 };
}

// ---------------------------------------------------------------- look of the knobs
class PipaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// ---------------------------------------------------------------- pipa fretboard (strings, frets, held notes)
class FretboardView : public juce::Component, private juce::Timer
{
public:
    explicit FretboardView (GoodPipaProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { phase += 0.9f; repaint(); }
    GoodPipaProcessor& proc;
    float phase = 0.0f;
};

// ---------------------------------------------------------------- articulation (keyswitch) button
class ArtButton : public juce::Button
{
public:
    explicit ArtButton (int idx) : juce::Button (gp::kArts[idx].en), index (idx) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    int index;
};

// ---------------------------------------------------------------- one knob with its labels
class KnobBlock : public juce::Component
{
public:
    KnobBlock (juce::AudioProcessorValueTreeState&, const gp::KnobDef&);
    void resized() override;
private:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::Label zh, en, val;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// ---------------------------------------------------------------- keyboard: keyswitch zone green, unplayable grey
class PipaKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit PipaKeyboard (juce::MidiKeyboardState&);
protected:
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;
};

// ---------------------------------------------------------------- the editor
class GoodPipaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GoodPipaEditor (GoodPipaProcessor&);
    ~GoodPipaEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::woodDark); }

private:
    class Content;
    void timerCallback() override;

    GoodPipaProcessor& proc;
    PipaLookAndFeel lnf;
    std::unique_ptr<Content> content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodPipaEditor)
};
