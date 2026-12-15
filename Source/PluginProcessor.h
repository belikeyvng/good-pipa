#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include "Params.h"
#include "PipaEngine.h"

class GoodPipaProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater
{
public:
    GoodPipaProcessor();
    ~GoodPipaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Good Pipa"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return gp::kNumPresets; }
    int getCurrentProgram() override { return currentProgram_; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- shared with the editor
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::atomic<float>    uiBend { 0.0f };          // pitch-bend strip on the UI (-1..1)
    std::atomic<uint64_t> heldBits { 0 };           // bit i = note (45 + i) is down
    std::atomic<float>    laneLevel[4];             // how loud each string is (for the fretboard animation)
    std::atomic<int>      articulationNow { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;

    // ---- performance logic
    struct NoteState { bool down = false, pendingRelease = false; int ch = -1; int64_t minHoldUntil = 0; };
    struct Event { int64_t t = 0; int note = 0; double thump = 0.0; pipa::Pluck p; bool on = false; int kind = 0; };  // kind 0 = pluck, 1 = release
    struct Trem  { int note = -1; double next = 0.0, t0 = 0.0, drift = 0.0; int k = 0; float vel = 0.7f; };

    pipa::SoundParams readSound() const;
    pipa::Pluck makePluck (int note, float vel);
    void handleMidi (const juce::MidiMessage&);
    void startNote (int note, float vel01);
    void stopNote (int note);
    void releaseNote (int note);
    void requestRelease (int note);
    void scheduleRelease (int note, double delaySamples);
    void schedule (int note, const pipa::Pluck&, double delaySamples, double thump);
    void runEvents();
    void fire (Event&);
    void tremStart (int note, float vel, double delaySamples);
    void tremStop (int note);
    void tremRun();
    int  prevHeld (int note) const;
    void pushHeld (int note);
    void removeHeld (int note);

    std::unique_ptr<pipa::PipaInstrument> engine_;
    juce::Reverb reverb_;
    pipa::Rng rng_ { 99u };
    pipa::SoundParams snap_;
    bool haveSnap_ = false;

    std::array<std::atomic<float>*, gp::kNumKnobs> knobPtr_ {};
    std::atomic<float>* artPtr_ = nullptr;
    std::atomic<int> pendingArt_ { 0 };

    std::array<NoteState, 128> ns_ {};
    std::array<Event, 64> events_ {};
    std::array<Trem, 16> trem_ {};
    std::array<int, 32> heldStack_ {};
    int nHeld_ = 0;

    double sr_ = 48000.0;
    int64_t now_ = 0;
    int artEff_ = 0, lastParamArt_ = 0, currentProgram_ = 0;
    int sweepIdx_ = 0;
    int64_t lastSweepT_ = -1000000;
    float modWheel_ = 0.0f, bendMidi_ = 0.0f;
    bool pedal_ = false;
    std::vector<float> mono_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoodPipaProcessor)
};
