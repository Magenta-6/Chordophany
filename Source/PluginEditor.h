#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>
#include <vector>

#include "PluginProcessor.h"

namespace chordophany {

//==============================================================================
class NoteClockComponent final : public juce::Component {
public:
    NoteClockComponent();

    void setNotes(std::vector<int> newNotes, const juce::String& label);
    const std::vector<int>& getNotes() const noexcept { return notes; }

    std::function<void(int midi, int ringIndex)> onToggleNote;
    std::function<void()> onAudition;
    std::function<void()> onAddToSequence;
    std::function<void()> onClear;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    std::vector<int> notes { 36, 51, 55, 58, 62 };
    juce::String chordLabel { "Cm9" };

    juce::TextButton auditionBtn { "Audition" };
    juce::TextButton addSeqBtn   { "+ Add Seq" };
    juce::TextButton clearBtn    { "Clear" };

    juce::Rectangle<float> dialBounds;
};

//==============================================================================
class ProgressionCanvas final : public juce::Component {
public:
    void updateData(std::vector<ProgressionStep> newSteps,
                    ProgressionAnalysis newAnalysis,
                    int playingIdx);
    void setPlayingIndex(int playingIdx);

    std::function<void(int index)> onAuditionStep;
    std::function<void(int index)> onRemoveStep;
    std::function<void(int index)> onCycleBeats;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    std::function<void(int fromIdx, int toIdx)> onReorderStep;

    int computeRequiredWidth() const;

private:
    struct CardRect {
        juce::Rectangle<float> card;
        juce::Rectangle<float> beatBadge;
        juce::Rectangle<float> removeBtn;
    };

    std::vector<ProgressionStep> steps;
    ProgressionAnalysis analysis;
    std::vector<CardRect> cardRects;
    int activePlayIdx = -1;
    int dragFromIdx = -1;
    int dragToIdx = -1;
    float dragX = 0.0f;
};

//==============================================================================
struct MidiDragButton : public juce::TextButton {
    MidiDragButton() : juce::TextButton("Drag MIDI") {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    std::function<juce::File()> onCreateTempMidi;
    bool dragging = false;
    void mouseDown(const juce::MouseEvent& e) override {
        dragging = false;
        juce::TextButton::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (!dragging && e.getDistanceFromDragStart() > 4 && onCreateTempMidi) {
            dragging = true;
            auto f = onCreateTempMidi();
            if (f.existsAsFile())
                juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
        }
    }
};

class ChordophanyAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer {
public:
    explicit ChordophanyAudioProcessorEditor(ChordophanyAudioProcessor&);
    ~ChordophanyAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncSequenceView();
    void handleChordPadClick(const ChordDef& chord);
    void loadPreset(int presetIdx);
    void styleButton(juce::TextButton& btn, bool active, bool amber = false);
    void exportMidiFile();
    void loadMidiFile();

    ChordophanyAudioProcessor& processor;

    // Top Toolbar
    juce::ComboBox spreadBox, presetBox, modeBox;
    juce::TextButton loopBtn { "Loop" };
    juce::TextButton vlBtn { "VL: ON" };
    juce::TextButton addRestBtn { "+ Rest" };
    juce::TextButton clickAddsBtn { "Click Adds: ON" };
    juce::TextButton clearSeqBtn { "Clear Seq" };
    juce::TextButton panicBtn { "Panic" };
    juce::TextButton readmeBtn     { "ReadMe" };
    juce::TextButton exportMidiBtn { "Export MIDI" }; 
    MidiDragButton dragMidiBtn;
    juce::TextButton loadMidiBtn   { "Load MIDI" };
    juce::Label travelLabel;
    juce::TextButton playStopBtn { "Play" };
    juce::Slider bpmSlider;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::File lastMidiDir { juce::File::getSpecialLocation(juce::File::userDocumentsDirectory) };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> spreadAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> vlAtt;
    juce::Component::SafePointer<juce::DialogWindow> readmeWindow;

    // Root & Bass Rows
    std::array<juce::TextButton, 12> rootBtns;
    std::array<juce::TextButton, 12> bassBtns;
    int rootPc = 2;      // D (Drop D)
    int bassOverride = -1;
    bool appendOnClick = true;

    // Chord Banks (12 + 12)
    std::array<juce::TextButton, 12> bank1Btns;
    std::array<juce::TextButton, 12> bank2Btns;
    juce::String activeChordId;
    int lastSyncedPlayIdx = -1;

    // Sequence + Path Viewport
    juce::Viewport seqViewport;
    ProgressionCanvas progCanvas;

    // Right Column: Note Clock + Arp Panel
    NoteClockComponent noteClock;
    juce::TextButton humBtn { "Humanize" };
    juce::TextButton rate8Btn { "8th" };
    juce::TextButton rate16Btn { "16th" };
    std::array<juce::TextButton, 12> arpBtns;
    juce::Label strumSpeedLabel { {}, "STRUM SPEED" };
    std::array<juce::TextButton, 3> strumSpeedBtns;
   
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChordophanyAudioProcessorEditor)
};

} // namespace chordophany
