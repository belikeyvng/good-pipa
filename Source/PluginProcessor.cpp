#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String formatKnob (gp::Fmt f, float v)
{
    switch (f)
    {
        case gp::Percent:  return juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case gp::Times:    return juce::String (v, 2) + "x";
        case gp::Seconds:  return juce::String (v, 2) + " s";
        case gp::Hertz:    return juce::String (v, 1) + " Hz";
        case gp::Millis:   return juce::String (juce::roundToInt (v)) + " ms";
        case gp::Decibels: return juce::String (v, 1) + " dB";
        case gp::Position: return v < 0.15f ? "Bridge" : v < 0.4f ? "Near bridge" : v < 0.7f ? "Middle" : "Neck";
    }
    return {};
}

// the five-finger roll cycle: stroke 1 strongest; every finger differs a little
constexpr float kRollVel[5]  = { 1.00f, 0.66f, 0.72f, 0.80f, 0.68f };
constexpr float kRollHard[5] = { 0.70f, 0.80f, 0.78f, 0.74f, 0.82f };   // relative to the PICK knob
constexpr float kRollPos[5]  = { 0.150f, 0.118f, 0.128f, 0.138f, 0.114f };
constexpr float kRollSec[5]  = { 0.20f, 0.50f, 0.32f, 0.46f, 0.36f };
}

// ====================================================================== setup
juce::AudioProcessorValueTreeState::ParameterLayout GoodPipaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    juce::StringArray artNames;
    for (int i = 0; i < gp::NumArts; ++i) artNames.add (gp::kArts[i].en);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { gp::kArtId, 1 }, "Articulation", artNames, 0));

    for (const auto& k : gp::kKnobs)
    {
        juce::NormalisableRange<float> range (k.lo, k.hi);
        if (k.skewMid > 0.0f) range.setSkewForCentre (k.skewMid);
        auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [fmt = k.fmt] (float v, int) { return formatKnob (fmt, v); });
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { k.id, 1 }, k.en, range, k.def, attrs));
    }
    return layout;
}

GoodPipaProcessor::GoodPipaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GoodPipa", createLayout())
{
    for (int i = 0; i < gp::kNumKnobs; ++i) knobPtr_[(size_t) i] = apvts.getRawParameterValue (gp::kKnobs[i].id);
    artPtr_ = apvts.getRawParameterValue (gp::kArtId);
    for (auto& l : laneLevel) l.store (0.0f);
    engine_ = std::make_unique<pipa::PipaInstrument>();
}

GoodPipaProcessor::~GoodPipaProcessor() { cancelPendingUpdate(); }

bool GoodPipaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void GoodPipaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr_ = sampleRate;
    engine_->prepare (sampleRate);
    reverb_.setSampleRate (sampleRate);
    reverb_.reset();
    mono_.assign ((size_t) std::max (samplesPerBlock, 1), 0.0f);
    haveSnap_ = false;
    now_ = 0; nHeld_ = 0; sweepIdx_ = 0; lastSweepT_ = -1000000; pedal_ = false;
    for (auto& n : ns_) n = NoteState();
    for (auto& e : events_) e.on = false;
    for (auto& t : trem_) t.note = -1;
    lastParamArt_ = artEff_ = (int) (artPtr_->load() + 0.5f);
    articulationNow.store (artEff_);
}

// ====================================================================== presets + state
const juce::String GoodPipaProcessor::getProgramName (int i)
{
    return (i >= 0 && i < gp::kNumPresets) ? juce::String (gp::kPresets[i].name) : juce::String();
}

void GoodPipaProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= gp::kNumPresets) return;
    currentProgram_ = index;
    for (int i = 0; i < gp::kNumKnobs; ++i)
        if (auto* p = apvts.getParameter (gp::kKnobs[i].id))
            p->setValueNotifyingHost (p->convertTo0to1 (gp::kPresets[index].v[i]));
}

void GoodPipaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram_, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void GoodPipaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto t = juce::ValueTree::fromXml (*xml);
            currentProgram_ = juce::jlimit (0, gp::kNumPresets - 1, (int) t.getProperty ("program", 0));
            apvts.replaceState (t);
        }
}

void GoodPipaProcessor::handleAsyncUpdate()   // keyswitch -> tell the host the articulation changed
{
    if (auto* p = apvts.getParameter (gp::kArtId))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) pendingArt_.load()));
}

juce::AudioProcessorEditor* GoodPipaProcessor::createEditor() { return new GoodPipaEditor (*this); }

// ====================================================================== performance logic
pipa::SoundParams GoodPipaProcessor::readSound() const
{
    auto v = [this] (int i) { return knobPtr_[(size_t) i]->load(); };
    pipa::SoundParams s;
    s.brightness = v (0);  s.twang = v (1);  s.metal = v (2);  s.pick = v (3);  s.strike = v (4);
    s.thin = v (5);  s.resonance = v (6);  s.soundboard = v (7);  s.sympathetic = v (8);  s.hall = v (9);
    s.sustain = v (10);  s.pluckPos = 0.05f + 0.30f * v (11);  s.release = v (12);
    s.tremRate = v (13);  s.slideMs = v (14);  s.human = v (15);  s.outputDb = v (16);
    return s;
}

pipa::Pluck GoodPipaProcessor::makePluck (int note, float vel)
{
    const float h = snap_.human;
    auto jit = [&] (float amount) { return amount * 2.0f * h * rng_.gauss(); };   // std = amount at HUMAN 50 %
    pipa::Pluck p;
    p.freq = pipa::midiToHz (note) * std::pow (2.0, (double) jit (1.5f) / 1200.0);
    p.velocity = pipa::clampd (vel * (1.0f + jit (0.06f)), 0.03, 1.0);
    p.pluckPos = pipa::clampd (snap_.pluckPos * (1.0f + jit (0.05f)), 0.05, 0.45);
    p.nailHardness = pipa::clampd (snap_.pick + jit (0.05f), 0.05, 1.0);
    p.edge = pipa::clampd (0.2 + 0.75 * p.nailHardness, 0.0, 1.0);
    p.brightness = snap_.brightness;
    p.strike = snap_.strike * 0.8 * (1.0f + jit (0.15f));
    p.secondGain = pipa::clampd (0.28f + jit (0.08f), 0.05, 0.7);
    p.squeak = 0.008 * (0.4 + 1.2 * h);
    return p;
}

void GoodPipaProcessor::pushHeld (int note)
{
    removeHeld (note);
    if (nHeld_ < (int) heldStack_.size()) heldStack_[(size_t) nHeld_++] = note;
}

void GoodPipaProcessor::removeHeld (int note)
{
    for (int i = 0; i < nHeld_; ++i)
        if (heldStack_[(size_t) i] == note)
        {
            for (int j = i; j + 1 < nHeld_; ++j) heldStack_[(size_t) j] = heldStack_[(size_t) j + 1];
            --nHeld_;
            return;
        }
}

int GoodPipaProcessor::prevHeld (int note) const
{
    for (int i = nHeld_ - 1; i >= 0; --i)
    {
        int n = heldStack_[(size_t) i];
        if (n != note && ns_[(size_t) n].ch >= 0) return n;
    }
    return -1;
}

void GoodPipaProcessor::schedule (int note, const pipa::Pluck& p, double delaySamples, double thump)
{
    for (auto& e : events_)
        if (! e.on)
        {
            e.on = true; e.kind = 0; e.t = now_ + (int64_t) delaySamples; e.note = note; e.p = p; e.thump = thump;
            return;
        }
    Event tmp; tmp.note = note; tmp.p = p; tmp.thump = thump; tmp.kind = 0;   // queue full: play immediately
    fire (tmp);
}

void GoodPipaProcessor::fire (Event& e)
{
    if (e.kind == 1)                                            // delayed release (gesture finished)
    {
        if (! ns_[(size_t) e.note].down) requestRelease (e.note);
        return;
    }
    int ch = engine_->trigger (e.note, e.p);
    ns_[(size_t) e.note].ch = ch;
    if (e.thump > 0.0) engine_->thump (e.thump);
    if (! ns_[(size_t) e.note].down) requestRelease (e.note);   // note was already let go
}

void GoodPipaProcessor::scheduleRelease (int note, double delaySamples)
{
    for (auto& e : events_)
        if (! e.on)
        {
            e.on = true; e.kind = 1; e.t = now_ + (int64_t) delaySamples; e.note = note; e.thump = 0.0;
            return;
        }
}

// key-up: slides and bends always finish their gesture before the string is damped
void GoodPipaProcessor::requestRelease (int note)
{
    auto& n = ns_[(size_t) note];
    if (pedal_) { n.pendingRelease = true; return; }
    if (now_ < n.minHoldUntil) { scheduleRelease (note, (double) (n.minHoldUntil - now_)); return; }
    releaseNote (note);
}

void GoodPipaProcessor::runEvents()
{
    for (auto& e : events_)
        if (e.on && e.t <= now_) { e.on = false; fire (e); }
}

void GoodPipaProcessor::startNote (int note, float vel01)
{
    const int art = artEff_;
    const float h = snap_.human;
    ns_[(size_t) note].down = true;
    ns_[(size_t) note].pendingRelease = false;

    const float vel = std::pow (vel01, 0.85f);
    pipa::Pluck p = makePluck (note, vel);
    double delay = (double) rng_.uniform() * h * 0.010 * sr_;      // a human is never exactly on the grid
    const bool fretted = ! pipa::PipaInstrument::isOpen (note);
    const double thump = fretted ? 0.02 * (0.5 + vel) * (0.3 + 1.4 * h) : 0.0;
    const float dur = snap_.slideMs * 0.001f;
    const float interval = 2.0f + std::round (modWheel_ * 10.0f);   // mod wheel: slide size 2..12 semitones

    // legato-type articulations act on a string that is already sounding
    if ((art == gp::Gliss || art == gp::Legato))
    {
        int prev = prevHeld (note);
        if (prev >= 0)
        {
            int ch = ns_[(size_t) prev].ch;
            pipa::Pluck tap = p;
            tap.velocity = vel * (note > prev ? 0.55f : 0.30f);   // pull-offs are quieter than hammer-ons
            tap.edge = 0.2;
            engine_->changePitch (ch, note, p.freq, art == gp::Gliss ? (double) dur : 0.008,
                                  art == gp::Legato ? &tap : nullptr);
            ns_[(size_t) note].ch = ch;
            ns_[(size_t) prev].ch = -1;
            pushHeld (note);
            return;
        }
    }
    pushHeld (note);
    ns_[(size_t) note].minHoldUntil = 0;

    switch (art)
    {
        case gp::Muted:     p.t60Scale = 0.07; p.fcScale = 0.4; p.strike *= 0.5; break;
        case gp::Harmonic:  p.t60Scale = 0.6; p.fcScale = 0.22; p.nailHardness = 0.15; p.edge = 0.05;
                            p.strike = 0.08; p.pluckPos = 0.5; break;
        case gp::Soft:      p.nailHardness = 0.1; p.edge = 0.1; p.strike *= 0.2; p.brightness *= 0.6; p.velocity *= 0.55; break;
        case gp::Slap:      p.strike = 1.3; p.edge = 1.0; p.nailHardness = 1.0; p.t60Scale = 0.25;
                            p.velocity = std::min (1.0, p.velocity * 1.1); break;
        case gp::Sweep:
            if (now_ - lastSweepT_ > (int64_t) (0.040 * sr_)) sweepIdx_ = 0;
            delay += sweepIdx_ * 0.016 * sr_;
            p.velocity *= 1.0 - 0.05 * sweepIdx_;
            lastSweepT_ = now_; ++sweepIdx_;
            break;
        case gp::SlideUp:   p.addPath (0.f, 0.f); p.addPath (0.30f, 0.f); p.addPath (0.30f + dur, interval); break;
        case gp::SlideDown: p.addPath (0.f, 0.f); p.addPath (0.30f, 0.f); p.addPath (0.30f + dur, -interval); break;
        case gp::BendBack:  p.addPath (0.f, 0.f); p.addPath (0.30f, 0.f); p.addPath (0.30f + dur, interval);
                            p.addPath (0.30f + dur + 0.7f, interval); p.addPath (0.30f + dur + 1.2f, 0.f); break;
        case gp::PushBend:
        {
            float s = dur / 0.4f, b = 1.0f + modWheel_ * 3.0f;
            p.addPath (0.f, 0.f); p.addPath (0.15f * s, 0.f); p.addPath (0.45f * s, b);
            p.addPath (0.90f * s, b); p.addPath (1.30f * s, 0.f);
            break;
        }
        case gp::Vibrato:   p.vibDepth = 0.22 + 0.5 * modWheel_; p.vibRate = 5.5 + 0.4 * h * rng_.gauss(); p.vibStart = 0.2; break;
        case gp::Tremolo:   tremStart (note, vel, delay); return;
        default: break;
    }
    // gesture articulations always play their full movement, even if the key is released early
    double hold = 0.0;
    if (p.pathCount > 0) hold = (double) p.pathT[p.pathCount - 1] + 0.15;
    ns_[(size_t) note].minHoldUntil = now_ + (int64_t) (delay + hold * sr_);
    schedule (note, p, delay, thump);
}

void GoodPipaProcessor::releaseNote (int note)
{
    auto& n = ns_[(size_t) note];
    if (n.ch >= 0) { engine_->noteOff (n.ch, snap_.release); n.ch = -1; }
    n.pendingRelease = false;
}

void GoodPipaProcessor::stopNote (int note)
{
    auto& n = ns_[(size_t) note];
    n.down = false;
    removeHeld (note);
    tremStop (note);
    requestRelease (note);
}

// ---------------------------------------------------------------- tremolo (five-finger roll)
void GoodPipaProcessor::tremStart (int note, float vel, double delaySamples)
{
    for (auto& t : trem_)
        if (t.note < 0)
        {
            t.note = note; t.vel = vel; t.k = 0; t.drift = 0.0;
            t.t0 = (double) now_ + delaySamples; t.next = t.t0;
            return;
        }
}

void GoodPipaProcessor::tremStop (int note)
{
    for (auto& t : trem_) if (t.note == note) t.note = -1;
}

void GoodPipaProcessor::tremRun()
{
    const float h = snap_.human;
    for (auto& t : trem_)
    {
        if (t.note < 0) continue;
        int guard = 0;
        while ((double) now_ >= t.next && guard++ < 4)
        {
            const int c = t.k % 5;
            const double age = ((double) now_ - t.t0) / sr_;
            const double env = std::min (1.0, 0.45 + 0.55 * age / 0.35);          // fade in
            pipa::Pluck p = makePluck (t.note, t.vel);
            p.velocity = pipa::clampd (t.vel * kRollVel[c] * env * (1.0 + 0.05 * 2.0 * h * rng_.gauss()), 0.05, 1.0);
            if (rng_.uniform() < 0.10f * h) p.velocity *= 0.5;                    // occasional ghost stroke
            p.pluckPos = pipa::clampd (kRollPos[c] * (snap_.pluckPos / 0.13) * (1.0 + 0.04 * 2.0 * h * rng_.gauss()), 0.05, 0.45);
            p.nailHardness = pipa::clampd (kRollHard[c] * (snap_.pick / 0.75f) + 0.03 * 2.0 * h * rng_.gauss(), 0.1, 1.0);
            p.edge = pipa::clampd (0.2 + 0.75 * p.nailHardness, 0.0, 1.0);
            p.secondGain = pipa::clampd (kRollSec[c] + 0.04 * 2.0 * h * rng_.gauss(), 0.05, 0.8);
            p.strike *= 0.8;

            int ch = engine_->trigger (t.note, p);
            ns_[(size_t) t.note].ch = ch;
            if (t.k == 0 && ! pipa::PipaInstrument::isOpen (t.note))
                engine_->thump (0.02 * (0.5 + t.vel) * (0.3 + 1.4 * h));

            const double base = sr_ / std::max (1.0f, snap_.tremRate);
            const double a = std::min (1.0, age / 0.5);
            const double interval = (base * 1.4 + a * (base - base * 1.4));      // slightly slower at the start
            t.drift = 0.85 * t.drift + 0.035 * (0.3 + 1.4 * h) * std::sqrt (1.0 - 0.85 * 0.85) * rng_.gauss();  // slow wander
            t.next += interval * (1.0 + t.drift);
            ++t.k;
        }
    }
}

// ---------------------------------------------------------------- MIDI
void GoodPipaProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        if (n < gp::NumArts)                       // keyswitch zone C0..C#1
        {
            artEff_ = n;
            articulationNow.store (n);
            pendingArt_.store (n);
            triggerAsyncUpdate();
        }
        else if (n >= gp::kLowestPlayable && n <= gp::kHighestPlayable)
            startNote (n, m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        if (n >= gp::kLowestPlayable && n <= gp::kHighestPlayable) stopNote (n);
    }
    else if (m.isPitchWheel())
        bendMidi_ = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) modWheel_ = (float) v / 127.0f;
        else if (cc == 64)
        {
            bool down = v >= 64;
            if (pedal_ && ! down)
                for (int i = 0; i < 128; ++i) if (ns_[(size_t) i].pendingRelease) releaseNote (i);
            pedal_ = down;
        }
        else if (cc == 123 || cc == 120)
        {
            for (int i = 0; i < 128; ++i) if (ns_[(size_t) i].ch >= 0 || ns_[(size_t) i].down) { ns_[(size_t) i].down = false; releaseNote (i); }
            nHeld_ = 0;
            for (auto& t : trem_) t.note = -1;
        }
    }
}

// ====================================================================== audio
void GoodPipaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // knobs
    pipa::SoundParams s = readSound();
    if (! haveSnap_ || std::memcmp (&s, &snap_, sizeof (s)) != 0)
    {
        snap_ = s;
        engine_->setSound (snap_);
        haveSnap_ = true;
    }
    int pa = (int) (artPtr_->load() + 0.5f);
    if (pa != lastParamArt_) { lastParamArt_ = pa; artEff_ = pa; articulationNow.store (pa); }
    engine_->setBend ((double) bendMidi_ + 2.0 * (double) uiBend.load());

    if ((int) mono_.size() < n) mono_.assign ((size_t) n, 0.0f);

    auto it = midi.begin();
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            handleMidi ((*it).getMessage());
            ++it;
        }
        runEvents();
        tremRun();
        mono_[(size_t) i] = engine_->tick();
        ++now_;
    }

    // output: mono -> stereo, hall, level
    const float gain = 0.5f * juce::Decibels::decibelsToGain (snap_.outputDb);
    const int numCh = buffer.getNumChannels();
    for (int c = 0; c < numCh; ++c)
    {
        float* dst = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) dst[i] = mono_[(size_t) i] * gain;
    }
    if (snap_.hall > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.65f; rp.damping = 0.45f; rp.wetLevel = snap_.hall * 0.4f; rp.dryLevel = 1.0f;
        rp.width = 1.0f; rp.freezeMode = 0.0f;
        reverb_.setParameters (rp);
        if (numCh > 1) reverb_.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
        else           reverb_.processMono (buffer.getWritePointer (0), n);
    }
    for (int c = 0; c < numCh; ++c)                       // safety: never exceed full scale
    {
        float* dst = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) dst[i] = juce::jlimit (-1.0f, 1.0f, dst[i]);
    }

    // numbers for the editor's animation
    uint64_t bits = 0;
    for (int i = 0; i < 64; ++i) if (ns_[(size_t) (gp::kLowestPlayable + i)].down) bits |= (uint64_t) 1 << i;
    heldBits.store (bits);
    for (int l = 0; l < 4; ++l) laneLevel[l].store (engine_->laneLevel (l));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GoodPipaProcessor(); }
