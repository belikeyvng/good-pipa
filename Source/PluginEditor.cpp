#include "PluginEditor.h"

namespace
{
constexpr int kW = 1180, kH = 720;
juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
const int kOpen[4] = { 45, 50, 52, 57 };   // A2 D3 E3 A3
juce::String noteName (int midi) { return juce::MidiMessage::getMidiNoteName (midi, true, true, 5); }  // FL Studio naming
}

// ====================================================================== knob look
void PipaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (ui::teal.withAlpha (0.18f));
    g.strokePath (track, juce::PathStrokeType (2.5f));
    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
    g.setColour (ui::teal);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kr = r * 0.74f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd0a06a), c.x - kr * 0.4f, c.y - kr * 0.6f,
                                             juce::Colour (0xff5a3a1e), c.x + kr * 0.6f, c.y + kr * 0.9f, true));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
    g.setColour (juce::Colour (0xff2a1a0e));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);

    juce::Path sq;                                         // square marker in the middle (rotates)
    const float s = kr * 0.34f;
    sq.addRoundedRectangle (-s, -s, s * 2.0f, s * 2.0f, 1.5f);
    g.setColour (juce::Colour (0xff1c110a));
    g.fillPath (sq, juce::AffineTransform::rotation (ang).translated (c.x, c.y));

    const float dx = std::sin (ang), dy = -std::cos (ang);  // pointer dot
    g.setColour (juce::Colour (0xffd8452e));
    g.fillEllipse (c.x + dx * kr * 0.78f - 2.0f, c.y + dy * kr * 0.78f - 2.0f, 4.0f, 4.0f);
}

// ====================================================================== fretboard
void FretboardView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2c17), b.getX(), b.getY(),
                                             juce::Colour (0xff2a170c), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 8.0f);

    const float x0 = b.getX() + 86.0f, x1 = b.getRight() - 46.0f, L = x1 - x0;
    const float top = b.getY() + 44.0f, step = (b.getHeight() - 88.0f) / 3.0f;
    auto laneY = [&] (int lane) { return top + (3 - lane) * step; };

    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (ui::cream.withAlpha (0.45f));
    g.drawText (utf8 ("按 press"), (int) x0, (int) b.getY() + 6, 120, 14, juce::Justification::left);
    g.drawText (utf8 ("拨 pluck"), (int) x1 - 100, (int) b.getY() + 6, 120, 14, juce::Justification::right);

    // frets (semitones from the nut; spacing shrinks toward the bridge like a real neck)
    for (int k = 1; k <= 34; ++k)
    {
        float x = x0 + L * (1.0f - std::pow (2.0f, -(float) k / 12.0f));
        const bool oct = (k % 12 == 0);
        g.setColour (ui::cream.withAlpha (oct ? 0.55f : 0.20f));
        g.drawLine (x, laneY (3) - 16.0f, x, laneY (0) + 16.0f, oct ? 2.0f : 1.0f);
        if (k == 5 || k == 7 || k == 9 || k == 12 || k == 17 || k == 19 || k == 24)
        {
            g.setColour (ui::cream.withAlpha (0.30f));
            g.fillEllipse (x - 2.5f, laneY (3) - 30.0f, 5.0f, 5.0f);
        }
    }
    g.setColour (ui::cream.withAlpha (0.7f));                       // nut and bridge
    g.fillRect (x0 - 4.0f, laneY (3) - 20.0f, 5.0f, laneY (0) - laneY (3) + 40.0f);
    g.setColour (ui::woodLight);
    g.fillRoundedRectangle (x1 + 4.0f, laneY (3) - 22.0f, 10.0f, laneY (0) - laneY (3) + 44.0f, 3.0f);

    // strings: they wiggle with the sound that is actually playing
    for (int lane = 0; lane < 4; ++lane)
    {
        const float y = laneY (lane);
        const float amp = juce::jlimit (0.0f, 1.0f, proc.laneLevel[lane].load() * 5.0f) * 6.0f;
        juce::Path p;
        p.startNewSubPath (x0, y);
        for (int i = 1; i <= 80; ++i)
        {
            float u = (float) i / 80.0f;
            float w = amp * std::sin (juce::MathConstants<float>::pi * u) * std::sin (phase * 1.7f + lane * 1.3f)
                    + amp * 0.35f * std::sin (2.0f * juce::MathConstants<float>::pi * u) * std::sin (phase * 2.9f);
            p.lineTo (x0 + u * L, y + w);
        }
        g.setColour (juce::Colour (0xffeee6d2));
        g.strokePath (p, juce::PathStrokeType (2.6f - 0.4f * (float) lane));
        g.setColour (ui::cream.withAlpha (0.8f));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (noteName (kOpen[lane]), (int) b.getX() + 12, (int) y - 8, 46, 16, juce::Justification::left);
    }

    // notes that are being held
    const uint64_t bits = proc.heldBits.load();
    for (int i = 0; i < 64; ++i)
    {
        if (! (bits & ((uint64_t) 1 << i))) continue;
        const int note = gp::kLowestPlayable + i;
        const int lane = pipa::PipaInstrument::laneFor (note);
        const int semis = note - kOpen[lane];
        if (semis > 34) continue;
        const float x = x0 + L * (1.0f - std::pow (2.0f, -(float) semis / 12.0f));
        const float y = laneY (lane);
        g.setColour (ui::amber.withAlpha (0.25f));
        g.fillEllipse (x - 14.0f, y - 14.0f, 28.0f, 28.0f);
        juce::Path tri;
        tri.addTriangle (x, y - 11.0f, x - 7.0f, y + 4.0f, x + 7.0f, y + 4.0f);
        g.setColour (ui::amber);
        g.fillPath (tri);
        g.setColour (ui::cream);
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.drawText (noteName (note), (int) x - 20, (int) y + 8, 40, 12, juce::Justification::centred);
    }
}

// ====================================================================== articulation button
void ArtButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xff17413a) : ui::woodMid.brighter (down ? 0.2f : (over ? 0.1f : 0.0f)),
                                             b.getX(), b.getY(), on ? juce::Colour (0xff0e2a26) : ui::woodDark, b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (on ? ui::teal : juce::Colour (0xff1a0e06));
    g.drawRoundedRectangle (b, 6.0f, on ? 1.6f : 1.0f);

    g.setColour (ui::cream);
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText (utf8 (gp::kArts[index].zh), b.reduced (8.0f, 4.0f).removeFromTop (20.0f).toNearestInt(), juce::Justification::topLeft);
    g.setColour (ui::teal.withAlpha (0.8f));
    g.setFont (juce::Font (juce::FontOptions (9.0f)));
    g.drawText (noteName (index), b.reduced (6.0f, 5.0f).toNearestInt(), juce::Justification::topRight);
    g.setColour (ui::teal.withAlpha (on ? 1.0f : 0.7f));
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    g.drawText (gp::kArts[index].en, b.reduced (8.0f, 5.0f).toNearestInt(), juce::Justification::bottomLeft);
}

// ====================================================================== knob block
KnobBlock::KnobBlock (juce::AudioProcessorValueTreeState& apvts, const gp::KnobDef& k)
{
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, k.id, slider);

    auto setup = [this] (juce::Label& l, const juce::String& text, float size, juce::Colour col)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, col);
        l.setFont (juce::Font (juce::FontOptions (size)));
        l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
    };
    setup (zh, utf8 (k.zh), 13.0f, ui::cream);
    setup (en, k.en, 8.5f, ui::cream.withAlpha (0.65f));
    setup (val, {}, 10.5f, ui::teal);

    auto* param = apvts.getParameter (k.id);
    auto refresh = [this, param] { val.setText (param->getCurrentValueAsText(), juce::dontSendNotification); };
    slider.onValueChange = refresh;
    refresh();
}

void KnobBlock::resized()
{
    auto r = getLocalBounds();
    slider.setBounds (r.removeFromTop (50).withSizeKeepingCentre (48, 48));
    zh.setBounds (r.removeFromTop (17));
    en.setBounds (r.removeFromTop (12));
    val.setBounds (r.removeFromTop (14));
}

// ====================================================================== keyboard
PipaKeyboard::PipaKeyboard (juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setAvailableRange (0, 83);
    setKeyWidth (22.0f);
    setOctaveForMiddleC (5);                        // FL Studio naming: C0 = MIDI 0, middle C = C5
    setScrollButtonsVisible (false);
    setLowestVisibleKey (0);
}

void PipaKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool, juce::Colour, juce::Colour)
{
    juce::Colour fill = note < gp::NumArts ? juce::Colour (0xff6fcdb2)
                      : (note < gp::kLowestPlayable || note > gp::kHighestPlayable) ? juce::Colour (0xffb9b0a0)
                      : juce::Colour (0xfff3ead6);
    if (isDown) fill = ui::amber;
    g.setColour (fill);
    g.fillRect (a);
    g.setColour (juce::Colour (0xff2a1a0e).withAlpha (0.5f));
    g.drawRect (a, 1.0f);
    if (note % 12 == 0)
    {
        g.setColour (juce::Colour (0xff3a2a1a));
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText (noteName (note), a.toNearestInt().withTrimmedTop ((int) a.getHeight() - 16), juce::Justification::centredLeft);
    }
}

void PipaKeyboard::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool isDown, bool, juce::Colour)
{
    juce::Colour fill = note < gp::NumArts ? juce::Colour (0xff1d5648)
                      : (note < gp::kLowestPlayable || note > gp::kHighestPlayable) ? juce::Colour (0xff4a463f)
                      : juce::Colour (0xff1b1410);
    if (isDown) fill = ui::amber.darker (0.3f);
    g.setColour (fill);
    g.fillRect (a);
}

// ====================================================================== editor content
class GoodPipaEditor::Content : public juce::Component
{
public:
    Content (GoodPipaProcessor& p, PipaLookAndFeel& lnf) : proc (p), fretboard (p), keyboard (p.keyboardState)
    {
        setLookAndFeel (&lnf);
        addAndMakeVisible (fretboard);

        for (int i = 0; i < gp::NumArts; ++i)
        {
            auto* b = artButtons.add (new ArtButton (i));
            b->setClickingTogglesState (false);
            b->onClick = [this, i]
            {
                if (auto* prm = proc.apvts.getParameter (gp::kArtId))
                {
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                    prm->endChangeGesture();
                }
            };
            addAndMakeVisible (b);
        }
        for (int i = 0; i < gp::kNumKnobs; ++i)
            addAndMakeVisible (knobs.add (new KnobBlock (proc.apvts, gp::kKnobs[i])));

        for (int i = 0; i < gp::kNumPresets; ++i) presetBox.addItem (gp::kPresets[i].name, i + 1);
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
        addAndMakeVisible (presetBox);
        for (auto* b : { &prevBtn, &nextBtn })
        {
            b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0e2a26));
            b->setColour (juce::TextButton::textColourOffId, ui::teal);
            addAndMakeVisible (b);
        }
        prevBtn.onClick = [this] { stepPreset (-1); };
        nextBtn.onClick = [this] { stepPreset (+1); };

        tuningBox.addItem ("Standard  A D E A", 1);
        tuningBox.setSelectedId (1, juce::dontSendNotification);
        addAndMakeVisible (tuningBox);

        bendSlider.setSliderStyle (juce::Slider::LinearVertical);
        bendSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        bendSlider.setRange (-1.0, 1.0, 0.0);
        bendSlider.setValue (0.0, juce::dontSendNotification);
        bendSlider.onValueChange = [this] { proc.uiBend.store ((float) bendSlider.getValue()); };
        bendSlider.onDragEnd = [this] { bendSlider.setValue (0.0, juce::sendNotificationSync); };   // springs back
        addAndMakeVisible (bendSlider);
        addAndMakeVisible (keyboard);
        setSize (kW, kH);
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void stepPreset (int d)
    {
        int n = (proc.getCurrentProgram() + d + gp::kNumPresets) % gp::kNumPresets;
        proc.setCurrentProgram (n);
        presetBox.setSelectedId (n + 1, juce::dontSendNotification);
    }

    void refresh()
    {
        const int art = proc.articulationNow.load();
        for (int i = 0; i < artButtons.size(); ++i) artButtons[i]->setToggleState (i == art, juce::dontSendNotification);
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (ui::woodDark);
        // header
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a4224), 0, 0, juce::Colour (0xff3d2415), 0, 56, false));
        g.fillRect (0, 0, kW, 56);
        g.setColour (juce::Colour (0xff160c06));
        g.fillRect (0, 55, kW, 2);
        g.setColour (juce::Colour (0xffc7432f));
        g.fillRoundedRectangle (16.0f, 8.0f, 40.0f, 40.0f, 6.0f);
        g.setColour (ui::cream);
        g.setFont (juce::Font (juce::FontOptions (26.0f)));
        g.drawText (utf8 ("琵"), 16, 8, 40, 40, juce::Justification::centred);
        g.setFont (juce::Font (juce::FontOptions (22.0f).withStyle ("Bold")));
        g.drawText ("Good Pipa", 66, 6, 220, 28, juce::Justification::left);
        g.setColour (ui::cream.withAlpha (0.6f));
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText ("PRESSPRAY AUDIO", 68, 32, 200, 14, juce::Justification::left);

        // fretboard frame
        g.setColour (ui::woodLight.withAlpha (0.8f));
        g.drawRoundedRectangle (14.0f, 66.0f, 1152.0f, 262.0f, 8.0f, 1.5f);

        // knob panel
        g.setColour (ui::panel);
        g.fillRoundedRectangle (14.0f, 404.0f, 1152.0f, 134.0f, 8.0f);
        g.setColour (ui::panelEdge);
        g.drawRoundedRectangle (14.0f, 404.0f, 1152.0f, 134.0f, 8.0f, 1.2f);
        g.setColour (ui::teal.withAlpha (0.55f));
        g.setFont (juce::Font (juce::FontOptions (9.5f)));
        g.drawText ("TONE", 52, 407, 120, 12, juce::Justification::left);
        g.drawText ("BODY", 380, 407, 120, 12, juce::Justification::left);
        g.drawText ("PLAYING", 708, 407, 120, 12, juce::Justification::left);

        // keyboard area
        g.setColour (juce::Colour (0xff1c1008));
        g.fillRect (0, 548, kW, kH - 548);
        g.setColour (ui::cream.withAlpha (0.5f));
        g.setFont (juce::Font (juce::FontOptions (8.5f)));
        g.drawText ("BEND", 14, 704, 40, 12, juce::Justification::centred);
    }

    void resized() override
    {
        presetBox.setBounds (440, 10, 300, 36);
        prevBtn.setBounds (400, 10, 34, 36);
        nextBtn.setBounds (746, 10, 34, 36);
        tuningBox.setBounds (kW - 14 - 210, 14, 210, 28);

        fretboard.setBounds (14, 66, 1152, 262);

        const float bw = (1152.0f - 13.0f * 6.0f) / 14.0f;
        for (int i = 0; i < artButtons.size(); ++i)
            artButtons[i]->setBounds (juce::roundToInt (14.0f + (float) i * (bw + 6.0f)), 340, juce::roundToInt (bw), 52);

        const int groupStart[3] = { 52, 380, 708 };
        int idx[3] = { 0, 0, 0 };
        for (int i = 0; i < knobs.size(); ++i)
        {
            int gI = gp::kKnobs[i].group;
            knobs[i]->setBounds (groupStart[gI] + 60 * idx[gI]++, 420, 60, 114);
        }

        bendSlider.setBounds (22, 556, 34, 146);
        keyboard.setBounds (70, 556, 1090, 148);
    }

private:
    GoodPipaProcessor& proc;
    FretboardView fretboard;
    juce::OwnedArray<ArtButton> artButtons;
    juce::OwnedArray<KnobBlock> knobs;
    juce::ComboBox presetBox, tuningBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    juce::Slider bendSlider;
    PipaKeyboard keyboard;
};

// ====================================================================== editor
GoodPipaEditor::GoodPipaEditor (GoodPipaProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    content = std::make_unique<Content> (proc, lnf);
    addAndMakeVisible (*content);
    setResizeLimits (590, 360, 2360, 1440);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / (double) kH);
    setResizable (true, true);
    setSize (kW, kH);
    startTimerHz (15);
    content->refresh();
}

GoodPipaEditor::~GoodPipaEditor() { stopTimer(); }

void GoodPipaEditor::timerCallback() { content->refresh(); }

void GoodPipaEditor::resized()
{
    content->setBounds (0, 0, kW, kH);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
}
