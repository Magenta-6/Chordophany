#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "ChordData.h"
#include "VoiceLeading.h"

namespace chordophany {

struct ScheduledMidiEvent {
    double beatOn = 0.0;
    double beatOff = 0.0;
    int midiNote = 60;
    int velocity = 96;
    int stepIndex = 0;
};

struct TimelineSnapshot {
    std::vector<ScheduledMidiEvent> events;
    std::vector<double> stepStartBeats;
    std::vector<double> stepEndBeats;
    double totalBeats = 0.0;
    bool loopEnabled = false;
};

struct AuditionEvent {
    int midiNote = 60;
    int velocity = 96;
    double delaySec = 0.0;
    double durationSec = 1.0;
};

class ChordophanyAudioProcessor final : public juce::AudioProcessor,
                                       private juce::AudioProcessorValueTreeState::Listener {
public:
    ChordophanyAudioProcessor();
    ~ChordophanyAudioProcessor() override;

    //==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;
     void setStandalonePlaying(bool shouldPlay) noexcept { standalonePlaying.store(shouldPlay, std::memory_order_relaxed); }
    bool isStandalonePlaying() const noexcept { return standalonePlaying.load(std::memory_order_relaxed); }
    void setStandaloneBpm(double bpm) noexcept { standaloneBpm.store(juce::jlimit(40.0, 220.0, bpm), std::memory_order_relaxed); }

    //==============================================================================
    // Sequence & Editor API (Message Thread)
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    void setSteps(std::vector<ProgressionStep> newSteps);
    std::vector<ProgressionStep> getSteps() const;
    ProgressionAnalysis getAnalysis() const;
    std::shared_ptr<const TimelineSnapshot> getTimeline() const { return std::atomic_load(&activeSnapshot); }

    void triggerAuditionChord(const std::vector<int>& notes);
    void triggerPanic();

    int getPlayingStepIndex() const noexcept { return currentPlayingStepIdx.load(std::memory_order_relaxed); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    std::atomic<int> strumSpeed { 1 }; // 0 = Fast, 1 = Med (default), 2 = Slow
    void setStrumSpeed(int newSpeed) { strumSpeed.store(juce::jlimit(0, 2, newSpeed)); rebuildTimeline(); }
    
    // Parameter IDs
    static constexpr const char* PARAM_SPREAD       = "spread";
    static constexpr const char* PARAM_PLAY_MODE    = "playbackMode";
    static constexpr const char* PARAM_ARP_PATTERN  = "arpPattern";
    static constexpr const char* PARAM_ARP_SUBDIV   = "arpSubdivision";
    static constexpr const char* PARAM_ARP_HUMANIZE = "arpHumanize";
    static constexpr const char* PARAM_VOICE_LEAD   = "voiceLeading";
    static constexpr const char* PARAM_LOOP         = "loopEnabled";

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void rebuildTimeline();
    void flushActiveNotes(juce::MidiBuffer& midiMessages, int samplePos);

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;

    mutable juce::CriticalSection sequenceLock;
    std::vector<ProgressionStep> steps;
    ProgressionAnalysis cachedAnalysis;

    // Double-buffered timeline snapshot swapped cleanly for the audio thread
    juce::SpinLock snapshotLock;
    std::shared_ptr<const TimelineSnapshot> activeSnapshot;

    // Lock-free FIFO for one-shot GUI chord auditions (Pads / Note Clock / Cards)
    static constexpr int kAuditionQueueCapacity = 128;
    juce::AbstractFifo auditionFifo { kAuditionQueueCapacity };
    std::array<AuditionEvent, kAuditionQueueCapacity> auditionBuffer {};

    struct PendingNoteOff {
        bool active = false;
        int midiNote = 0;
        double remainingSec = 0.0;
    };
    std::array<PendingNoteOff, 64> auditionPendingOffs {};

    // Audio-thread playback state
    double currentSampleRate = 44100.0;
    bool wasHostPlaying = false;
    double prevBlockEndBeat = -1.0;
    std::array<bool, 128> activeTimelineNotes {};
    std::atomic<bool> panicRequested { false };
    std::atomic<int> currentPlayingStepIdx { -1 };
    std::atomic<bool> standalonePlaying { false };
    std::atomic<double> standaloneBpm { 90.0 };
    double standaloneBeatPos = 0.0;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChordophanyAudioProcessor)
};

} // namespace chordophany