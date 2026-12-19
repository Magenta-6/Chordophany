#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace chordophany {
juce::String detectChordName(const std::vector<int>& notes);

namespace {
const juce::Colour kBgChassis  = juce::Colour::fromRGB(11, 17, 32);
const juce::Colour kBgPanel    = juce::Colour::fromRGB(13, 20, 36);
const juce::Colour kBgControl  = juce::Colour::fromRGB(22, 30, 46);
const juce::Colour kBorder     = juce::Colour::fromRGB(51, 65, 85);
const juce::Colour kCyan       = juce::Colour::fromRGB(56, 189, 248);
const juce::Colour kAmber      = juce::Colour::fromRGB(251, 191, 36);
const juce::Colour kTextMain   = juce::Colour::fromRGB(226, 232, 240);
const juce::Colour kTextMuted  = juce::Colour::fromRGB(148, 163, 184);

juce::String midiToName(int midi) {
    const int pc = ((midi % 12) + 12) % 12;
    const int oct = (midi / 12) - 1;
    return juce::String(NOTE_LABELS[(size_t)pc]) + juce::String(oct);
}
} // namespace
NoteClockComponent::NoteClockComponent()
{
    for (auto* b : { &auditionBtn, &addSeqBtn, &clearBtn }) {
        b->setColour(juce::TextButton::buttonColourId, kBgControl);
        b->setColour(juce::TextButton::textColourOffId, kTextMain);
        addAndMakeVisible(*b);
    }
    addSeqBtn.setColour(juce::TextButton::textColourOffId, kCyan);

    auditionBtn.onClick = [this] { if (onAudition) onAudition(); };
    addSeqBtn.onClick   = [this] { if (onAddToSequence) onAddToSequence(); };
    clearBtn.onClick    = [this] { if (onClear) onClear(); };
}

void NoteClockComponent::setNotes(std::vector<int> newNotes, const juce::String& label)
{
    notes = std::move(newNotes);
    chordLabel = label;
    repaint();
}

void NoteClockComponent::resized()
{
    auto area = getLocalBounds().reduced(8);
    auto btnRow = area.removeFromBottom(26);
    const int w = btnRow.getWidth() / 3;
    auditionBtn.setBounds(btnRow.removeFromLeft(w).reduced(2, 0));
    addSeqBtn.setBounds(btnRow.removeFromLeft(w).reduced(2, 0));
    clearBtn.setBounds(btnRow.reduced(2, 0));

    area.removeFromBottom(20); // note readout strip
    area.removeFromTop(18);    // header strip
    const float side = (float)juce::jmin(area.getWidth(), area.getHeight());
    dialBounds = area.toFloat().withSizeKeepingCentre(side, side);
}

void NoteClockComponent::paint(juce::Graphics& g)
{
    g.setColour(kBgPanel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
    g.setColour(kBorder.withAlpha(0.6f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 8.0f, 1.0f);

    g.setColour(kTextMuted);
    g.setFont(11.0f);
    g.drawText("NOTE CLOCK", 10, 6, 120, 16, juce::Justification::centredLeft);
    g.setColour(kCyan);
    g.drawText(juce::String((int)notes.size()) + "/6 notes",
               getWidth() - 90, 6, 80, 16, juce::Justification::centredRight);

    const auto cx = dialBounds.getCentreX();
    const auto cy = dialBounds.getCentreY();
    const float maxR = dialBounds.getWidth() * 0.43f;

    const float rInner[3] = { maxR * 0.24f, maxR * 0.49f, maxR * 0.76f };
    const float rOuter[3] = { maxR * 0.46f, maxR * 0.73f, maxR * 1.00f };
    const int baseMidi[3] = { 36, 48, 60 };

    std::vector<juce::Point<float>> centers;
    for (int ring = 0; ring < 3; ++ring) {
        for (int pc = 0; pc < 12; ++pc) {
            const int midi = baseMidi[ring] + pc;
            const float aMid = juce::degreesToRadians(-90.0f + pc * 30.0f);
            const float a0 = aMid - juce::degreesToRadians(13.5f);
            const float a1 = aMid + juce::degreesToRadians(13.5f);

            bool active = std::find(notes.begin(), notes.end(), midi) != notes.end();
            bool foldedHigh = false;
            if (ring == 2) {
                for (int n : notes) {
                    if (n >= 72 && (((n % 12) + 12) % 12) == pc) {
                        active = true;
                        foldedHigh = true;
                    }
                }
            }

            juce::Path wedge;
            wedge.addPieSegment(cx - rOuter[ring], cy - rOuter[ring],
                                rOuter[ring] * 2.0f, rOuter[ring] * 2.0f,
                                a0 + juce::MathConstants<float>::halfPi,
                                a1 + juce::MathConstants<float>::halfPi,
                                rInner[ring] / rOuter[ring]);

            juce::Colour fill = kBgControl;
            if (active) fill = (ring == 0) ? kAmber : kCyan;
            g.setColour(fill.withAlpha(active ? 0.88f : 0.95f));
            g.fillPath(wedge);
            g.setColour(active ? kTextMain.withAlpha(0.7f) : kBgChassis);
            g.strokePath(wedge, juce::PathStrokeType(1.0f));

            if (active) {
                const float rMid = (rInner[ring] + rOuter[ring]) * 0.5f;
                centers.push_back({ cx + rMid * std::cos(aMid), cy + rMid * std::sin(aMid) });
            }
            if (foldedHigh) {
                const float rDot = rOuter[ring] - 4.0f;
                g.setColour(kAmber);
                g.fillEllipse(cx + rDot * std::cos(aMid) - 3.0f,
                              cy + rDot * std::sin(aMid) - 3.0f, 6.0f, 6.0f);
            }
        }
    }

    if (centers.size() >= 2) {
        juce::Path poly;
        poly.startNewSubPath(centers.front());
        for (size_t i = 1; i < centers.size(); ++i) poly.lineTo(centers[i]);
        poly.closeSubPath();
        g.setColour(kCyan.withAlpha(0.10f));
        g.fillPath(poly);
        g.setColour(kTextMain.withAlpha(0.45f));
        g.strokePath(poly, juce::PathStrokeType(1.1f));
    }

    g.setColour(kBgChassis);
    g.fillEllipse(cx - rInner[0] + 2.0f, cy - rInner[0] + 2.0f,
                  (rInner[0] - 2.0f) * 2.0f, (rInner[0] - 2.0f) * 2.0f);
    g.setColour(kCyan);
    g.setFont(11.0f);
    g.drawText(chordLabel, (int)(cx - 28), (int)(cy - 8), 56, 16, juce::Justification::centred);

    for (int pc = 0; pc < 12; ++pc) {
        const float aMid = juce::degreesToRadians(-90.0f + pc * 30.0f);
        const float rLbl = maxR + 12.0f;
        const bool lit = std::any_of(notes.begin(), notes.end(),
                                     [pc](int n) { return ((n % 12) + 12) % 12 == pc; });
        g.setColour(lit ? kCyan : kTextMuted);
        g.setFont(10.0f);
        g.drawText(NOTE_LABELS[(size_t)pc],
                   (int)(cx + rLbl * std::cos(aMid) - 12),
                   (int)(cy + rLbl * std::sin(aMid) - 7),
                   24, 14, juce::Justification::centred);
    }

    juce::String readout;
    auto sorted = notes;
    std::sort(sorted.begin(), sorted.end());
    for (size_t i = 0; i < sorted.size(); ++i) {
        if (i > 0) readout += " · ";
        readout += midiToName(sorted[i]);
    }
    g.setColour(kTextMuted);
    g.setFont(10.5f);
    g.drawText(readout.isEmpty() ? "Click rings to build chord" : readout,
               8, getHeight() - 48, getWidth() - 16, 16, juce::Justification::centred);
}

void NoteClockComponent::mouseDown(const juce::MouseEvent& e)
{
    const float dx = e.position.x - dialBounds.getCentreX();
    const float dy = e.position.y - dialBounds.getCentreY();
    const float dist = std::hypot(dx, dy);
    const float maxR = dialBounds.getWidth() * 0.43f;

    int ring = -1;
    if (dist >= maxR * 0.24f && dist <= maxR * 0.46f) ring = 0;
    else if (dist >= maxR * 0.49f && dist <= maxR * 0.73f) ring = 1;
    else if (dist >= maxR * 0.76f && dist <= maxR * 1.00f) ring = 2;
    if (ring < 0) return;

    float deg = juce::radiansToDegrees(std::atan2(dy, dx)) + 90.0f;
    if (deg < 0.0f) deg += 360.0f;
    const int pc = ((int)std::lround(deg / 30.0f)) % 12;
    const int baseMidi[3] = { 36, 48, 60 };
    if (onToggleNote) onToggleNote(baseMidi[ring] + pc, ring);
}

//==============================================================================
// ProgressionCanvas
//==============================================================================
void ProgressionCanvas::updateData(std::vector<ProgressionStep> newSteps,
                                   ProgressionAnalysis newAnalysis,
                                   int playingIdx)
{
    steps = std::move(newSteps);
    analysis = std::move(newAnalysis);
    activePlayIdx = playingIdx;
    setSize(computeRequiredWidth(), juce::jmax(260, getHeight()));
    repaint();
}

void ProgressionCanvas::setPlayingIndex(int playingIdx)
{
    if (activePlayIdx != playingIdx) {
        activePlayIdx = playingIdx;
        repaint();
    }
}

int ProgressionCanvas::computeRequiredWidth() const
{
    int w = 12;
    for (const auto& s : steps) {
        w += juce::jmax(106, (int)std::lround(s.beats * 24.0)) + 6;
    }
    return juce::jmax(560, w);
}

void ProgressionCanvas::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour::fromRGB(8, 13, 24));
    cardRects.clear();

    if (analysis.chords.empty()) {
        g.setColour(kTextMuted);
        g.drawText("Click any chord pad or Note Clock to build a progression.",
                   getLocalBounds(), juce::Justification::centred);
        return;
    }

    int minMidi = 45, maxMidi = 76;
    bool firstNote = true;
    for (const auto& c : analysis.chords) {
        for (int n : c.notes) {
            if (firstNote) { minMidi = maxMidi = n; firstNote = false; }
            else { minMidi = juce::jmin(minMidi, n); maxMidi = juce::jmax(maxMidi, n); }
        }
    }
    minMidi -= 2; maxMidi += 2;
    const float span = (float)juce::jmax(12, maxMidi - minMidi);

    const float cardH = 110.0f;
    const float chartTop = 124.0f;
    const float chartBot = (float)getHeight() - 18.0f;
    float cursorX = 6.0f;
    std::vector<float> centers;

    for (size_t i = 0; i < analysis.chords.size(); ++i) {
        const auto& chord = analysis.chords[i];
        const double beats = (i < steps.size()) ? steps[i].beats : 4.0;
        const float w = (float)juce::jmax(106, (int)std::lround(beats * 24.0));
        juce::Rectangle<float> r(cursorX, 6.0f, w, cardH);
        const bool isPlay = ((int)i == activePlayIdx);

        g.setColour(chord.isRest ? kAmber.withAlpha(isPlay ? 0.25f : 0.12f)
                                 : (isPlay ? kCyan.withAlpha(0.22f) : kBgControl));
        g.fillRoundedRectangle(r, 7.0f);
        g.setColour(chord.isRest ? kAmber.withAlpha(0.6f) : (isPlay ? kCyan : kBorder));
        g.drawRoundedRectangle(r, 7.0f, isPlay ? 1.5f : 1.0f);

        g.setColour(chord.isRest ? kAmber : kTextMain);
        g.setFont(12.0f);
        const juce::String displayLabel = (!chord.isRest && i < steps.size() && !steps[i].customNotes.empty())
            ? detectChordName(chord.notes) : chord.label;
        g.drawText(displayLabel, (int)r.getX() + 6, (int)r.getY() + 4, (int)w - 50, 16,
               juce::Justification::centredLeft);

        juce::Rectangle<float> beatRect(r.getRight() - 46.0f, r.getY() + 5.0f, 26.0f, 15.0f);
        g.setColour(kBgChassis);
        g.fillRoundedRectangle(beatRect, 3.0f);
        g.setColour(chord.isRest ? kAmber : kCyan);
        g.setFont(10.0f);
        g.drawText(juce::String(beats, beats == std::floor(beats) ? 0 : 1) + "b",
                   beatRect.toNearestInt(), juce::Justification::centred);

        juce::Rectangle<float> delRect(r.getRight() - 18.0f, r.getY() + 5.0f, 14.0f, 15.0f);
        g.setColour(kTextMuted);
        g.drawText("x", delRect.toNearestInt(), juce::Justification::centred);
        cardRects.push_back({ r, beatRect, delRect });

        if (chord.isRest) {
            g.setColour(kAmber.withAlpha(0.75f));
            g.setFont(10.5f);
            g.drawText("- silence -", r.toNearestInt(), juce::Justification::centred);
        } else {
            int row = 0;
            for (int v = (int)chord.notes.size() - 1; v >= 0 && row < 6; --v, ++row) {
                const float y = r.getY() + 25.0f + row * 13.0f;
                const auto prefix = (v == 0) ? "B:" : "";
                g.setColour(v == 0 ? kCyan : kTextMain);
                g.setFont(10.0f);
                g.drawText(prefix + midiToName(chord.notes[(size_t)v]),
                           (int)r.getX() + 7, (int)y, 48, 12, juce::Justification::centredLeft);

                const auto d = chord.deltas[(size_t)v];
                juce::String dStr = "-";
                juce::Colour dCol = kTextMuted;
                if (d.has_value()) {
                    if (*d == 0) { dStr = "hold"; dCol = kCyan; }
                    else { dStr = (*d > 0 ? "+" : "") + juce::String(*d); dCol = (std::abs(*d) <= 2) ? kAmber : kTextMuted; }
                }
                g.setColour(dCol);
                g.drawText(dStr, (int)r.getRight() - 36, (int)y, 28, 12, juce::Justification::centredRight);
            }
        }

        const float cx = cursorX + w * 0.5f;
        centers.push_back(cx);
        g.setColour(chord.isRest ? kAmber.withAlpha(0.45f)
                                 : (isPlay ? kCyan.withAlpha(0.65f) : kBorder.withAlpha(0.45f)));
        g.drawLine(cx, chartTop + 14.0f, cx, chartBot - 10.0f, isPlay ? 2.0f : 1.0f);
        g.setColour(chord.isRest ? kAmber.withAlpha(0.45f) : kBorder.withAlpha(0.45f));
        g.drawVerticalLine((int)cx, chartTop + 14.0f, chartBot - 10.0f);
        g.setColour(chord.isRest ? kAmber : (isPlay ? kCyan : kTextMain));
        g.setFont(10.5f);
        g.drawText(displayLabel, (int)(cx - 45),
                   chord.isRest ? (int)(chartBot - 8) : (int)chartTop,
                   90, 14, juce::Justification::centred);

        cursorX += w + 6.0f;
    }

    auto midiToY = [&](int m) {
        return (chartBot - 16.0f) - ((float)(m - minMidi) / span) * (chartBot - chartTop - 36.0f);
    };

    for (size_t i = 0; i < analysis.chords.size(); ++i) {
        const auto& chord = analysis.chords[i];
        if (chord.isRest) continue;

        size_t nextIdx = i + 1;
        while (nextIdx < analysis.chords.size() && analysis.chords[nextIdx].isRest) ++nextIdx;

        if (nextIdx < analysis.chords.size()) {
            const auto& nextChord = analysis.chords[nextIdx];
            for (size_t v = 0; v < chord.notes.size() && v < nextChord.notes.size(); ++v) {
                const bool held = (chord.notes[v] == nextChord.notes[v]);
                g.setColour((held ? kCyan : kAmber).withAlpha(held ? 0.9f : 0.65f));
                g.drawLine(centers[i], midiToY(chord.notes[v]),
                           centers[nextIdx], midiToY(nextChord.notes[v]),
                           held ? 2.2f : 1.5f);
            }
        }

        for (size_t v = 0; v < chord.notes.size(); ++v) {
            const bool held = (v < chord.deltas.size() && chord.deltas[v].has_value() && *chord.deltas[v] == 0);
            g.setColour(held ? kCyan : (v == 0 ? kAmber : kTextMuted));
            const float y = midiToY(chord.notes[v]);
            if ((int)i == activePlayIdx) {
                g.setColour(kCyan);
                g.drawEllipse(centers[i] - 5.5f, y - 5.5f, 11.0f, 11.0f, 1.0f);
            }
            g.fillEllipse(centers[i] - 3.5f, y - 3.5f, 7.0f, 7.0f);
        }
    }
    
    if (dragFromIdx >= 0 && dragFromIdx < (int)cardRects.size()) {
    auto ghost = cardRects[(size_t)dragFromIdx].card.withCentre({ dragX, 61.0f });
    g.setColour(kCyan.withAlpha(0.28f));
    g.fillRoundedRectangle(ghost, 7.0f);
    g.setColour(kCyan);
    g.drawRoundedRectangle(ghost, 7.0f, 1.5f);
    g.setFont(12.0f);
    g.drawText(juce::String(analysis.chords[(size_t)dragFromIdx].label),
               ghost.toNearestInt(), juce::Justification::centred);
    }
}

void ProgressionCanvas::mouseDown(const juce::MouseEvent& e)
{
    for (size_t i = 0; i < cardRects.size(); ++i) {
        if (cardRects[i].removeBtn.contains(e.position)) {
            if (onRemoveStep) onRemoveStep((int)i);
            return;
        }
        if (cardRects[i].beatBadge.contains(e.position)) {
            if (onCycleBeats) onCycleBeats((int)i);
            return;
        }
        if (cardRects[i].card.contains(e.position)) {
         dragFromIdx = (int)i;
         dragToIdx = (int)i;
         if (onAuditionStep) onAuditionStep((int)i);
         return;
     }
    }
}

void ProgressionCanvas::mouseDrag(const juce::MouseEvent& e) {
    if (dragFromIdx < 0) return;
    dragX = e.position.x;
    repaint();
    for (size_t i = 0; i < cardRects.size(); ++i) {
        if (e.position.x >= cardRects[i].card.getX() && e.position.x <= cardRects[i].card.getRight()) {
            if (dragToIdx != (int)i) { dragToIdx = (int)i; repaint(); }
            break;
        }
    }
}

void ProgressionCanvas::mouseUp(const juce::MouseEvent&) {
    if (dragFromIdx >= 0 && dragToIdx >= 0 && dragFromIdx != dragToIdx && onReorderStep)
        onReorderStep(dragFromIdx, dragToIdx);
    dragFromIdx = dragToIdx = -1;
    repaint();
}
//==============================================================================
// ChordophanyAudioProcessorEditor
//==============================================================================
ChordophanyAudioProcessorEditor::ChordophanyAudioProcessorEditor(ChordophanyAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    (1020, 680);

    spreadBox.addItemList({ "Close", "Drop 2", "Open" }, 1);
    modeBox.addItemList({ "Pad", "Strum", "Arp" }, 1);
    presetBox.addItemList({
        "Minor 9th Drone Drift (4/4)",
        "Symphonic Prog Waltz (3/4)",
        "Nocturnal Dub Pocket (4/4)",
        "Suspended Cathedral (4/4)",
        "Minor Line Cliche (4/4)",
        "Jazz ii-V-I Guide-Tone (4/4)",
        "Syncopated & Rests (4/4)",
        "Toccata in Bm (4/4)"
    }, 1);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.onChange = [this] { loadPreset(presetBox.getSelectedId() - 1); };

    for (auto* c : { &spreadBox, &presetBox, &modeBox }) {
        c->setColour(juce::ComboBox::backgroundColourId, kBgControl);
        c->setColour(juce::ComboBox::textColourId, kTextMain);
        c->setColour(juce::ComboBox::outlineColourId, kBorder);
        addAndMakeVisible(*c);
    }

    auto& apvts = processor.getAPVTS();
    spreadAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, ChordophanyAudioProcessor::PARAM_SPREAD, spreadBox);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, ChordophanyAudioProcessor::PARAM_PLAY_MODE, modeBox);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, ChordophanyAudioProcessor::PARAM_LOOP, loopBtn);
    vlAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, ChordophanyAudioProcessor::PARAM_VOICE_LEAD, vlBtn);

    loopBtn.setClickingTogglesState(true);
    vlBtn.setClickingTogglesState(true);

    for (auto* b : { &loopBtn, &vlBtn, &addRestBtn, &clickAddsBtn, &clearSeqBtn, &panicBtn }) {
        addAndMakeVisible(*b);
    }
    styleButton(addRestBtn, true, true);
    styleButton(clickAddsBtn, appendOnClick);
    styleButton(clearSeqBtn, false);
    styleButton(panicBtn, false, true);

    addRestBtn.onClick = [this] {
        auto s = processor.getSteps();
        s.push_back({ 0, "maj", -1, 1.0, true, {}, "" });
        processor.setSteps(std::move(s));
        syncSequenceView();
    };
    clickAddsBtn.onClick = [this] {
        appendOnClick = !appendOnClick;
        clickAddsBtn.setButtonText(appendOnClick ? "Click Adds: ON" : "Click Adds: OFF");
        styleButton(clickAddsBtn, appendOnClick);
    };
    clearSeqBtn.onClick = [this] {
        processor.setSteps({});
        lastSyncedPlayIdx = -1;
        noteClock.setNotes({}, "-");
        syncSequenceView();
    };
    panicBtn.onClick = [this] { processor.triggerPanic(); };
    for (auto* b : { &readmeBtn, &exportMidiBtn, &loadMidiBtn }) {
        styleButton(*b, false);
        addAndMakeVisible(*b);
    }
    styleButton(exportMidiBtn, true);

    readmeBtn.onClick = [this]
    {
        const juce::String title = "Chordophany - Purpose & Quick Guide";

        const juce::String message =
            "PURPOSE: Chordophany is a Chord & Voice-Leading Workshop that outputs MIDI "
            "with minimal voice movement and common-tone retention.\n\n"
            "A. The Purpose of Voice Leading in Chord Design\n"
            "When chords are triggered in raw root position one after another, every note "
            "jumps up or down together in parallel blocks. That creates abrupt register leaps, "
            "muddy low-mid collisions, and a mechanical \"copy-pasted\" feel - especially on "
            "sustained pads, pipe organs, electric pianos, and arpeggiators.\n\n"
            "Voice leading treats each note inside a chord as an independent melodic line "
            "(a \"voice\"). Between adjoining chords, the solver re-orders and octave-folds "
            "the upper voices to maximize two goals:\n\n"
            "- Common-Tone Retention (0 st): Notes shared between consecutive chords stay "
            "locked on the exact same pitch, creating harmonic glue and continuity.\n"
            "- Minimal Stepwise Motion (+/- 1-2 st): Voices that must change move to the "
            "closest available chord tone - often by a single semitone or whole step - "
            "turning static harmony into subtle inner-voice melodies.\n"
            "- Dedicated Bass Anchor: Separating the Bass voice (C2-C#3) from the 4-5 "
            "upper voices lets the bass deliver strong harmonic motion (pedal tones, "
            "chromatic walks, slash chords) while the upper pad floats smoothly overhead.\n"
            "- Spread Control (Close / Drop 2 / Open): Shapes the vertical bandwidth of "
            "the upper structure - tight and punchy for comping (Close), balanced with "
            "midrange breathing room (Drop 2), or wide and transparent (Open) so harmonics "
            "stop colliding.\n\n"
            
            "B. Complete User Guide (VST3)\n\n"
            "1. Top Studio Toolbar & Transport\n"
            "- Spread (Close / Drop 2 / Open): Sets the spacing of Chord 1 and steers the "
            "solver's target width across the sequence.\n"
            "- Preset Progressions: 15 built-in progressions - including 10 classic "
            "voice-leading templates (Line Cliche, Phrygian Fall, Neo-Baroque Bass Chain, "
            "Jazz/Minor ii-V-I, Lydian Pedal, etc.) and a 6-chord Syncopated & Rests groove.\n"
            "- Voice / Audition Synth: Streams MIDI to your DAW track, with internal preview "
            "voices (Synth, Rhodes, Organ, Felt Piano, Pure Sine, Nylon Pluck) for standalone "
            "auditioning and dissonance checks.\n"
            "- Time Signature & Default Length: Pick 4/4, 3/4, 2/4, 5/4, 6/8, or 7/8, and set "
            "default chord lengths from 1 beat up to a full bar.\n"
            "- Play / Stop, Loop & Off (DAW Sync): Host DAW transport and BPM override "
            "standalone Play/BPM when running in a project. Standalone Play/Stop, Loop, and "
            "Off audition the sequence directly, with Stop resetting to Play when finished.\n"
            "- VL: ON / OFF: A/B compare optimal voice-led voicings (ON) against raw stacked "
            "root voicings (OFF) with live total-semitone travel savings.\n"
            "- Pad | Strum | Arp & Variable Rest Control: Pad sustains chords simultaneously, "
            "Strum ripples notes smoothly from low to high, and Arp steps through chord tones. "
            "Use the Rest length selector (0.5b-bar) and + Rest button next to BPM to insert "
            "silent steps into your sequence.\n"
            "- BPM Field, Reset, Panic & Click Adds: Type a standalone tempo (40-240 BPM) "
            "directly when not host-synced. Use Reset to clear the Note Clock and sequence, "
            "Panic to send All Notes Off and silence all ringing MIDI/audio immediately, and "
            "Click Adds: ON/OFF to choose whether bank clicks append or audition only.\n\n"
            "2. Root Note, Bass Override (/) & Chord Banks\n"
            "- Root Note Row: Pick the harmonic root (C through B, including D / Drop D).\n"
            "- Bass Override (/): Click any /note button to create slash chords (e.g. E root "
            "+ /F# bass + m7 = Em7/F#). Click the active /note again or Reset to Root to return "
            "to automatic root bass.\n"
            "- Chord Banks 1 & 2: 24 core chord types across Standard and Complex & Extensions "
            "(while presets, Note Clock identification, and .mid import recognize all 36 types "
            "including Altered, Modal & Quartal). Clicking a pad triggers/auditions it, updates "
            "the Note Clock, and (if Click Adds: ON) appends and selects the new card for "
            "immediate clock tweaking.\n\n"
            "3. 3-Ring Note Clock\n"
            "- 3 Concentric Rings: Chromatic pitch circle with C at 12 o'clock. Inner amber "
            "ring = single-select Bass (C2-B2); middle ring = C3-B3; outer ring = C4-B4.\n"
            "- C5+ Octave Fold: Notes reaching C5+ fold onto the outer ring marked with a gold "
            "dot badge so high extensions stay visible.\n"
            "- Build or Live-Edit Chords: Dial up to 6 notes across the rings, hit Audition to "
            "hear/send them, and + Add Seq to append. When a sequence card is selected "
            "(Editing #N), ring clicks update that card and all path dots live.\n\n"
            "4. Progression Sequence, Rests & Path Chart\n"
            "- Sequence Cards: Drag cards by their grip handle to reorder. Click a card to "
            "audition and load it into the Note Clock. Click its beat badge (4b, 1b, 0.5b) "
            "to cycle duration from 0.5b up to a full bar.\n"
            "- Amber Rest Cards: Selecting a chord card and clicking + Rest drops an amber Rest "
            "card right after it (between chords or at the end) so you can sculpt syncopated "
            "grooves or clean trailing decay tails.\n"
            "- Synced Scroll & Voice-Leading Path Chart: Cards and the beat-proportional Path "
            "Chart scroll together in 1:1 horizontal lockstep - showing chord labels on top, "
            "Rest markers on the bottom, cyan lines for held common tones (0 st), amber lines "
            "for moving voices, and dashed bridges across rests.\n\n"
            "5. MIDI Routing, Import & DAW Export\n"
            "- Live MIDI Out: Outputs voice-led Pad, Strum, or humanized Arp MIDI directly to "
            "your host DAW track or downstream synth, locked to host transport and tempo.\n"
            "- Load .MID: Imports Format 0 or 1 .mid files, extracting tempo, time signature, "
            "0.5b-bar chord durations, Rest gaps, and matching note clusters (including slash "
            "chords) into editable sequence cards.\n"
            "- Arp Pattern Bank (4x3), Humanize & 8th/16th Rate: Below the Note Clock, cycle "
            "Hum: Off / Soft / Loose for micro-timing feel, toggle 8th / 16th rate, and choose "
            "from 12 proportionally mapped patterns across Core, Keys, Guitar, and Banjo rolls "
            "that adapt cleanly to 4-, 5-, and 6-note chords.\n"
            "- Export / Save .MID: Exports a Standard MIDI File named "
            "Chordophany_YYYY-MM-DD_HH.MM_FirstChord_Mode.mid (_Pad, _Strum, or _Arp-Pattern) "
            "with embedded tempo, time signature, Rest spacing (including a silent CC 64 = 0 "
            "tail marker so DAWs preserve trailing Rest bars), velocity contour accents, Arp "
            "micro-timing humanization, and live articulation baked onto the piano roll.";

        struct ReadMeTextComponent : public juce::Component
    {
        explicit ReadMeTextComponent(const juce::String& text)
        {
        const juce::Font bodyFont(juce::FontOptions(13.5f));
        const juce::Font subHeaderFont(juce::FontOptions(14.0f, juce::Font::bold));
        const juce::Font sectionFont(juce::FontOptions(15.0f, juce::Font::bold));
        const juce::Font purposeFont(juce::FontOptions(14.5f, juce::Font::bold));
        const juce::Colour bodyCol(0xffe2e8f0);

        auto lines = juce::StringArray::fromLines(text);
        for (int i = 0; i < lines.size(); ++i)
        {
            const auto& line = lines[i];
            const juce::String withNewline = (i + 1 < lines.size()) ? (line + "\n") : line;

            if (line.startsWith("PURPOSE:"))
                attr.append(withNewline, purposeFont, kCyan);
            else if (line.startsWith("A. ") || line.startsWith("B. "))
                attr.append(withNewline, sectionFont, kAmber);
            else if (line.length() >= 3 && juce::CharacterFunctions::isDigit(line[0])
                     && line[1] == '.' && line[2] == ' ')
                attr.append(withNewline, subHeaderFont, kCyan);
            else
                attr.append(withNewline, bodyFont, bodyCol);
        }

        attr.setLineSpacing(2.5f);
        attr.setWordWrap(juce::AttributedString::WordWrap::byWord);
    }

            void updateLayout(int width)
            {
                if (lastWidth == width)
                    return;
                lastWidth = width;
                layout = juce::TextLayout();
                layout.createLayout(attr, (float) juce::jmax(100, width - 20));
                setSize(width, juce::roundToInt(layout.getHeight()) + 24);
            }

            void paint(juce::Graphics& g) override
            {
                g.fillAll(juce::Colour(0xff101829));
                layout.draw(g, getLocalBounds().reduced(10).toFloat());
            }

            juce::AttributedString attr;
            juce::TextLayout layout;
            int lastWidth = -1;
        };

        struct ReadMeDialogContent : public juce::Component
        {
            explicit ReadMeDialogContent(const juce::String& bodyText)
            {
                textComp = new ReadMeTextComponent(bodyText);
                viewport.setViewedComponent(textComp, true);
                viewport.setScrollBarsShown(true, false);
                addAndMakeVisible(viewport);

                okButton.setButtonText("OK");
                okButton.onClick = [this]
                {
                    if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                        dw->closeButtonPressed();
                };
                addAndMakeVisible(okButton);

                (660, 500);
            }

            void paint(juce::Graphics& g) override
            {
                g.setColour(juce::Colour(0xff334155));
                g.drawRect(viewport.getBounds().expanded(1));
            }

            void resized() override
            {
                auto area = getLocalBounds().reduced(12);
                auto footer = area.removeFromBottom(36);
                okButton.setBounds(footer.withSizeKeepingCentre(90, 28));
                area.removeFromBottom(8);
                viewport.setBounds(area);
                if (textComp != nullptr)
                    textComp->updateLayout(area.getWidth() - viewport.getScrollBarThickness());
            }

            ReadMeTextComponent* textComp = nullptr;
            juce::Viewport viewport;
            juce::TextButton okButton;
        };

        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned(new ReadMeDialogContent(message));
        options.dialogTitle = title;
        options.dialogBackgroundColour = juce::Colour(0xff0b1120);
        options.componentToCentreAround = this;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = false;
        options.resizable = true;
        if (readmeWindow != nullptr)
        {
            readmeWindow->toFront(true);
            return;
        }
        readmeWindow = options.launchAsync();
        if (readmeWindow != nullptr)
        {
            readmeWindow->setResizeLimits(520, 380, 1400, 1000);
            readmeWindow->centreAroundComponent(this, 760, 560);
        }
    };

    exportMidiBtn.onClick = [this] { exportMidiFile(); };
    loadMidiBtn.onClick   = [this] { loadMidiFile(); };

    styleButton(dragMidiBtn, true);
    addAndMakeVisible(dragMidiBtn);
    dragMidiBtn.onCreateTempMidi = [this]() -> juce::File {
        auto snap = processor.getTimeline();
        if (!snap || snap->events.empty()) return {};
        auto f = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Chordophany_Seq.mid");
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote(960);
        juce::MidiMessageSequence seq;
        for (const auto& ev : snap->events) {
            seq.addEvent(juce::MidiMessage::noteOn(1, ev.midiNote, (juce::uint8)ev.velocity), ev.beatOn * 960.0);
            seq.addEvent(juce::MidiMessage::noteOff(1, ev.midiNote), ev.beatOff * 960.0);
     }
        seq.updateMatchedPairs();
        mf.addTrack(seq);
        juce::FileOutputStream out(f);
        if (out.openedOk()) { out.setPosition(0); out.truncate(); mf.writeTo(out); }
        return f;
    };

    styleButton(playStopBtn, false);
    addAndMakeVisible(playStopBtn);
    playStopBtn.onClick = [this] {
        const bool next = !processor.isStandalonePlaying();
        processor.setStandalonePlaying(next);
        playStopBtn.setButtonText(next ? "Stop" : "Play");
        styleButton(playStopBtn, next);
    };

    bpmSlider.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider.setRange(40.0, 220.0, 1.0);
    bpmSlider.setValue(90.0, juce::dontSendNotification);
    bpmSlider.setTextValueSuffix(" BPM");
    bpmSlider.setColour(juce::Slider::trackColourId, kBgControl);
    bpmSlider.setColour(juce::Slider::textBoxTextColourId, kCyan);
    bpmSlider.onValueChange = [this] { processor.setStandaloneBpm(bpmSlider.getValue()); };
    addAndMakeVisible(bpmSlider);

    travelLabel.setColour(juce::Label::textColourId, kCyan);
    addAndMakeVisible(travelLabel);

    for (int pc = 0; pc < 12; ++pc) {
        rootBtns[(size_t)pc].setButtonText(NOTE_LABELS[(size_t)pc]);
        rootBtns[(size_t)pc].onClick = [this, pc] {
            rootPc = pc;
            for (int i = 0; i < 12; ++i) styleButton(rootBtns[(size_t)i], i == rootPc);
        };
        styleButton(rootBtns[(size_t)pc], pc == rootPc);
        addAndMakeVisible(rootBtns[(size_t)pc]);

        bassBtns[(size_t)pc].setButtonText(juce::String("/") + NOTE_LABELS[(size_t)pc]);
        bassBtns[(size_t)pc].onClick = [this, pc] {
            bassOverride = (bassOverride == pc) ? -1 : pc;
            for (int i = 0; i < 12; ++i) styleButton(bassBtns[(size_t)i], i == bassOverride, true);
        };
        styleButton(bassBtns[(size_t)pc], false, true);
        addAndMakeVisible(bassBtns[(size_t)pc]);
    }

    const auto& allChords = getAllChords();
    for (int i = 0; i < 12; ++i) {
        const auto& c1 = allChords[(size_t)i];
        bank1Btns[(size_t)i].setButtonText(c1.label);
        bank1Btns[(size_t)i].onClick = [this, c1] { handleChordPadClick(c1); };
        styleButton(bank1Btns[(size_t)i], false);
        addAndMakeVisible(bank1Btns[(size_t)i]);

        const auto& c2 = allChords[(size_t)(12 + i)];
        bank2Btns[(size_t)i].setButtonText(c2.label);
        bank2Btns[(size_t)i].onClick = [this, c2] { handleChordPadClick(c2); };
        styleButton(bank2Btns[(size_t)i], false);
        addAndMakeVisible(bank2Btns[(size_t)i]);
    }

    seqViewport.setViewedComponent(&progCanvas, false);
    seqViewport.setScrollBarsShown(false, true);
    addAndMakeVisible(seqViewport);

    progCanvas.onAuditionStep = [this](int idx) {
        const auto analysis = processor.getAnalysis();
        progCanvas.setPlayingIndex(idx);
        if (idx >= 0 && idx < (int)analysis.chords.size() && !analysis.chords[(size_t)idx].isRest) {
            const auto& c = analysis.chords[(size_t)idx];
            noteClock.setNotes(c.notes, detectChordName(c.notes));
            processor.triggerAuditionChord(c.notes);
        }
    };
    progCanvas.onRemoveStep = [this](int idx) {
        auto s = processor.getSteps();
        if (idx >= 0 && idx < (int)s.size()) {
            s.erase(s.begin() + idx);
            processor.setSteps(std::move(s));
            syncSequenceView();
        }
    };
    progCanvas.onCycleBeats = [this](int idx) {
        auto s = processor.getSteps();
        if (idx >= 0 && idx < (int)s.size()) {
            const double choices[5] = { 0.5, 1.0, 2.0, 3.0, 4.0 };
            int nextIdx = 0;
            for (int k = 0; k < 5; ++k)
                if (std::abs(s[(size_t)idx].beats - choices[k]) < 0.1) nextIdx = (k + 1) % 5;
            s[(size_t)idx].beats = choices[nextIdx];
            processor.setSteps(std::move(s));
            syncSequenceView();
        }
    };

    progCanvas.onReorderStep = [this](int fromIdx, int toIdx) {
        auto s = processor.getSteps();
        if (fromIdx < 0 || toIdx < 0 || fromIdx >= (int)s.size() || toIdx >= (int)s.size()) return;
        auto moved = s[(size_t)fromIdx];
        s.erase(s.begin() + fromIdx);
        s.insert(s.begin() + toIdx, moved);
        processor.setSteps(std::move(s));
        syncSequenceView();
    };

    noteClock.onToggleNote = [this](int midi, int ring) {
        auto cur = noteClock.getNotes();
        if (ring == 0) {
            const bool had = std::find(cur.begin(), cur.end(), midi) != cur.end();
            cur.erase(std::remove_if(cur.begin(), cur.end(), [](int n) { return n < 48; }), cur.end());
            if (!had) cur.insert(cur.begin(), midi);
        } else {
            auto it = std::find(cur.begin(), cur.end(), midi);
            if (it != cur.end()) cur.erase(it);
            else if (cur.size() < 6) cur.push_back(midi);
        }
        std::sort(cur.begin(), cur.end());
        noteClock.setNotes(cur, detectChordName(cur));
        processor.triggerAuditionChord(cur);
    };
    noteClock.onAudition = [this] { processor.triggerAuditionChord(noteClock.getNotes()); };
    noteClock.onAddToSequence = [this] {
        const auto& cur = noteClock.getNotes();
        if (cur.empty()) return;
        auto s = processor.getSteps();
        s.push_back({ rootPc, "maj", bassOverride, 4.0, false, cur });
        processor.setSteps(std::move(s));
        syncSequenceView();
    };
    noteClock.onClear = [this] { noteClock.setNotes({}, "-"); };
    addAndMakeVisible(noteClock);

    // Arp panel controls
    humBtn.onClick = [this] {
        if (auto* pHum = processor.getAPVTS().getParameter(ChordophanyAudioProcessor::PARAM_ARP_HUMANIZE)) {
            int next = ((int)std::lround(pHum->getValue() * 2.0f) + 1) % 3;
            pHum->setValueNotifyingHost(next / 2.0f);
        }
    };
    rate8Btn.onClick = [this] {
        if (auto* pSub = processor.getAPVTS().getParameter(ChordophanyAudioProcessor::PARAM_ARP_SUBDIV))
            pSub->setValueNotifyingHost(0.0f);
    };
    rate16Btn.onClick = [this] {
        if (auto* pSub = processor.getAPVTS().getParameter(ChordophanyAudioProcessor::PARAM_ARP_SUBDIV))
            pSub->setValueNotifyingHost(1.0f);
    };
    for (auto* b : { &humBtn, &rate8Btn, &rate16Btn }) addAndMakeVisible(*b);

    const auto& pats = getArpPatterns();
    for (int i = 0; i < 12 && i < (int)pats.size(); ++i) {
        arpBtns[(size_t)i].setButtonText(pats[(size_t)i].label);
        arpBtns[(size_t)i].onClick = [this, i] {
            if (auto* pPat = processor.getAPVTS().getParameter(ChordophanyAudioProcessor::PARAM_ARP_PATTERN))
                pPat->setValueNotifyingHost((float)i / 11.0f);
            if (auto* pMode = processor.getAPVTS().getParameter(ChordophanyAudioProcessor::PARAM_PLAY_MODE))
                pMode->setValueNotifyingHost(1.0f); // Switch to Arp
            processor.triggerAuditionChord(noteClock.getNotes());
        };
        addAndMakeVisible(arpBtns[(size_t)i]);
    }
    strumSpeedLabel.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    strumSpeedLabel.setColour(juce::Label::textColourId, juce::Colour(0xff94a3b8));
    strumSpeedLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(strumSpeedLabel);

    const char* speedNames[3] = { "Fast", "Med", "Slow" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = strumSpeedBtns[(size_t)i];
        b.setButtonText(speedNames[i]);
        styleButton(b, i == processor.strumSpeed.load(), false);
        b.onClick = [this, i]
        {
            processor.setStrumSpeed(i);
            for (int j = 0; j < 3; ++j)
                styleButton(strumSpeedBtns[(size_t)j], j == i, false);
        };
        addAndMakeVisible(b);
    }
    syncSequenceView();
    startTimerHz(25);
    setSize(1020, 675);
}

ChordophanyAudioProcessorEditor::~ChordophanyAudioProcessorEditor()// <-- Destructor
{
    if (readmeWindow != nullptr)
        readmeWindow->closeButtonPressed();

    stopTimer();
}

void ChordophanyAudioProcessorEditor::styleButton(juce::TextButton& btn, bool active, bool amber)
{
    const juce::Colour accent = amber ? kAmber : kCyan;
    btn.setColour(juce::TextButton::buttonColourId, active ? accent.withAlpha(0.22f) : kBgControl);
    btn.setColour(juce::TextButton::buttonOnColourId, accent.withAlpha(0.28f));
    btn.setColour(juce::TextButton::textColourOffId, active ? accent : kTextMain);
    btn.setColour(juce::TextButton::textColourOnId, accent);
}

void ChordophanyAudioProcessorEditor::handleChordPadClick(const ChordDef& chord)
{
    activeChordId = chord.id;
    const auto& all = getAllChords();
    for (int i = 0; i < 12; ++i) {
        styleButton(bank1Btns[(size_t)i], all[(size_t)i].id == activeChordId);
        styleButton(bank2Btns[(size_t)i], all[(size_t)(12 + i)].id == activeChordId);
    }

    ProgressionStep nextStep { rootPc, chord.id, bassOverride, 4.0, false, {}, "" };
    auto s = processor.getSteps();
    auto preview = appendOnClick ? s : std::vector<ProgressionStep>{};
    preview.push_back(nextStep);

    const auto spread = static_cast<SpreadMode>(
        (int)processor.getAPVTS().getRawParameterValue(ChordophanyAudioProcessor::PARAM_SPREAD)->load());
    const bool vl = processor.getAPVTS().getRawParameterValue(ChordophanyAudioProcessor::PARAM_VOICE_LEAD)->load() >= 0.5f;
    const auto solved = analyzeProgression(preview, spread, vl, 4);

    if (!solved.chords.empty()) {
        const auto& last = solved.chords.back();
        noteClock.setNotes(last.notes, last.label);
        processor.triggerAuditionChord(last.notes);
    }
    if (appendOnClick) {
        s.push_back(std::move(nextStep));
        processor.setSteps(std::move(s));
        syncSequenceView();
    }
}

void ChordophanyAudioProcessorEditor::loadPreset(int idx)
{
    std::vector<ProgressionStep> preset;
    if (idx == 0) preset = {{0,"m9",-1,4},{8,"maj9",-1,4},{5,"m11",-1,4},{7,"7#9",-1,4}};
    else if (idx == 1) preset = {{2,"m9",-1,3},{10,"maj7",-1,3},{7,"m11",-1,3},{9,"7b9",-1,3}};
    else if (idx == 2) preset = {{4,"m7",-1,4},{9,"m9",-1,4},{0,"maj7",-1,4},{11,"m7b5",-1,4}};
    else if (idx == 3) preset = {{2,"sus2",-1,4},{0,"add9",-1,4},{7,"maj7#5",-1,4},{9,"sus4",-1,4}};
    else if (idx == 4) preset = {{2,"min",-1,4},{2,"mMaj7",-1,4},{2,"m7",-1,4},{2,"m6",-1,4}};
    else if (idx == 5) preset = {{2,"m9",-1,4},{7,"13",-1,4},{0,"maj9",-1,4},{9,"7alt",-1,4}};
    else if (idx == 6) preset = {{0,"m9",-1,1},{0,"maj",-1,0.5,true},{3,"maj7",-1,1},{0,"maj",-1,0.5,true},
                        {8,"maj9",-1,1},{0,"maj",-1,0.5,true},{7,"7#9",-1,1}};
    else preset = { {11,"min",-1,4},{7,"maj7",11,4},{4,"m7",-1,4},{6,"7",-1,4},
                        {11,"min",-1,4},{1,"m7b5",7,4},{6,"sus4",-1,2},{6,"7",-1,2} };               
    processor.setSteps(std::move(preset));
    syncSequenceView();
}

void ChordophanyAudioProcessorEditor::syncSequenceView()
{
    const auto analysis = processor.getAnalysis();
    const int playIdx = processor.getPlayingStepIndex();
    progCanvas.updateData(processor.getSteps(), analysis, playIdx);
    if (playIdx < 0) {
        for (const auto& c : analysis.chords) {
            if (!c.isRest) {
                noteClock.setNotes(c.notes, detectChordName(c.notes));
                break;
            }
        }
    }
    travelLabel.setText("Travel: " + juce::String(analysis.totalTravel) + " st · " +
                        juce::String(analysis.totalRetained) + " held",
                        juce::dontSendNotification);
}

void ChordophanyAudioProcessorEditor::timerCallback()
{
    const int playIdx = processor.getPlayingStepIndex();
    progCanvas.setPlayingIndex(playIdx);
    if (playIdx != lastSyncedPlayIdx) {
        lastSyncedPlayIdx = playIdx;
        const auto analysis = processor.getAnalysis();
        if (playIdx >= 0 && playIdx < (int)analysis.chords.size()
            && !analysis.chords[(size_t)playIdx].isRest) {
            const auto& c = analysis.chords[(size_t)playIdx];
            noteClock.setNotes(c.notes, detectChordName(c.notes));
            const int totalW = progCanvas.computeRequiredWidth();
            if (totalW > seqViewport.getWidth() && !analysis.chords.empty()) {
                const int targetX = juce::jmax(0, (playIdx * totalW) / (int)analysis.chords.size()
                                                  - seqViewport.getWidth() / 3);
                seqViewport.setViewPosition(targetX, 0);
            }
        }
    }

    const auto& apvts = processor.getAPVTS();
    styleButton(loopBtn, apvts.getRawParameterValue(ChordophanyAudioProcessor::PARAM_LOOP)->load() >= 0.5f);
    const bool vlOn = apvts.getRawParameterValue(ChordophanyAudioProcessor::PARAM_VOICE_LEAD)->load() >= 0.5f;
    vlBtn.setButtonText(vlOn ? "VL: ON" : "VL: OFF");
    styleButton(vlBtn, vlOn);

    const int hum = (int)apvts.getRawParameterValue(ChordophanyAudioProcessor::PARAM_ARP_HUMANIZE)->load();
    humBtn.setButtonText(hum == 0 ? "Humanize: Off" : (hum == 1 ? "Humanize: Soft" : "Humanize: Loose"));
    styleButton(humBtn, hum != 0, hum == 2);

    const int sub = (int)apvts.getRawParameterValue(ChordophanyAudioProcessor::PARAM_ARP_SUBDIV)->load();
    styleButton(rate8Btn, sub == 0);
    styleButton(rate16Btn, sub == 1);

     const int patIdx = (int)apvts.getRawParameterValue(ChordophanyAudioProcessor::PARAM_ARP_PATTERN)->load();
    for (int i = 0; i < 12; ++i) styleButton(arpBtns[(size_t)i], i == patIdx);
}

void ChordophanyAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBgChassis);
    g.setColour(kCyan);
    g.setFont(juce::Font(juce::FontOptions(19.0f, juce::Font::bold)));
    g.drawText("Chordophany", 14, 8, 130, 26, juce::Justification::centredLeft);
    g.setColour(kTextMuted);
    g.setFont(12.5f);
    g.drawText("- Chord & Voice Leading Workshop (MIDI Out)", 144, 11, 320, 20,
               juce::Justification::centredLeft);

    g.setColour(kTextMuted);
    g.setFont(10.5f);
    g.drawText("ROOT NOTE (D / DROP D)", 12, 74, 240, 14, juce::Justification::centredLeft);
    g.drawText("BASS OVERRIDE (/) (AUTO = ROOT)", 12, 114, 260, 14, juce::Justification::centredLeft);
    g.drawText("BANK 1: STANDARD CHORDS", 12, 156, 220, 14, juce::Justification::centredLeft);
    g.drawText("BANK 2: COMPLEX & EXTENSIONS", 358, 156, 240, 14, juce::Justification::centredLeft);
    g.drawText("SEQUENCE CARDS & VOICE-LEADING PATH (SYNCED SCROLL)", 12, 272, 420, 14,
               juce::Justification::centredLeft);
    g.setColour(kCyan);
    g.drawText("* COMMON TONE (0 ST)", 440, 272, 130, 14, juce::Justification::centredLeft);
    g.setColour(kAmber);
    g.drawText("* STEPWISE MOTION", 575, 272, 120, 14, juce::Justification::centredLeft);
    g.setColour(kTextMuted);
    g.drawText("ARPEGGIO TYPES", humBtn.getX() - 114, humBtn.getY(), 110, humBtn.getHeight(), juce::Justification::centredLeft);
}

void ChordophanyAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(12);
    auto header = area.removeFromTop(28);
    clearSeqBtn.setBounds(header.removeFromRight(80));
    header.removeFromRight(6);
    panicBtn.setBounds(header.removeFromRight(64));
    header.removeFromRight(6);
    clickAddsBtn.setBounds(header.removeFromRight(108));
    header.removeFromRight(6);
    readmeBtn.setBounds(header.removeFromRight(66));
    header.removeFromRight(6);
    loadMidiBtn.setBounds(header.removeFromRight(78));
    header.removeFromRight(6);
    exportMidiBtn.setBounds(header.removeFromRight(86));
    dragMidiBtn.setBounds(header.removeFromRight(76));
    header.removeFromRight(4);

    area.removeFromTop(6);
    auto toolbar = area.removeFromTop(26);
    spreadBox.setBounds(toolbar.removeFromLeft(86));
    toolbar.removeFromLeft(4);
    presetBox.setBounds(toolbar.removeFromLeft(190));
    toolbar.removeFromLeft(4);
    modeBox.setBounds(toolbar.removeFromLeft(78));
    toolbar.removeFromLeft(6);
    loopBtn.setBounds(toolbar.removeFromLeft(56));
    toolbar.removeFromLeft(4);
    vlBtn.setBounds(toolbar.removeFromLeft(66));
    toolbar.removeFromLeft(4);
    addRestBtn.setBounds(toolbar.removeFromLeft(62));
    toolbar.removeFromLeft(6);
    playStopBtn.setBounds(toolbar.removeFromLeft(56));
    toolbar.removeFromLeft(4);
    bpmSlider.setBounds(toolbar.removeFromLeft(78));
    travelLabel.setBounds(toolbar.reduced(8, 0));

    area.removeFromTop(16);
    auto rootRow = area.removeFromTop(26);
    const int keyW = rootRow.getWidth() / 12;
    for (int i = 0; i < 12; ++i) rootBtns[(size_t)i].setBounds(rootRow.removeFromLeft(keyW).reduced(2, 0));

    area.removeFromTop(14);
    auto bassRow = area.removeFromTop(26);
    for (int i = 0; i < 12; ++i) bassBtns[(size_t)i].setBounds(bassRow.removeFromLeft(keyW).reduced(2, 0));

    area.removeFromTop(16);
    auto rightCol = area.removeFromRight(300);
    area.removeFromRight(10);

    

    noteClock.setBounds(rightCol.removeFromTop(298));
    rightCol.removeFromTop(8);
    auto arpHeader = rightCol.removeFromTop(24);
    rate16Btn.setBounds(arpHeader.removeFromRight(42));
    rate8Btn.setBounds(arpHeader.removeFromRight(38));
    arpHeader.removeFromRight(6);
    humBtn.setBounds(arpHeader.removeFromRight(96));

    rightCol.removeFromTop(4);
    for (int r = 0; r < 4; ++r) {
        auto row = rightCol.removeFromTop(28);
        const int colW = row.getWidth() / 3;
        for (int c = 0; c < 3; ++c)
            arpBtns[(size_t)(r * 3 + c)].setBounds(row.removeFromLeft(colW).reduced(2, 2));
    }

    rightCol.removeFromTop(4);
    auto strumRow = rightCol.removeFromTop(24);
    strumSpeedLabel.setBounds(strumRow.removeFromLeft(96));
    const int sColW = strumRow.getWidth() / 3;
    for (int i = 0; i < 3; ++i)
        strumSpeedBtns[(size_t)i].setBounds(strumRow.removeFromLeft(sColW).reduced(2, 1));

    // Left column: Banks + Synced Sequence Viewport
    auto banksArea = area.removeFromTop(96);
    auto bank1Area = banksArea.removeFromLeft(banksArea.getWidth() / 2 - 4);
    banksArea.removeFromLeft(8);
    for (int r = 0; r < 3; ++r) {
        auto r1 = bank1Area.removeFromTop(30);
        auto r2 = banksArea.removeFromTop(30);
        const int w1 = r1.getWidth() / 4;
        const int w2 = r2.getWidth() / 4;
        for (int c = 0; c < 4; ++c) {
            bank1Btns[(size_t)(r * 4 + c)].setBounds(r1.removeFromLeft(w1).reduced(2, 2));
            bank2Btns[(size_t)(r * 4 + c)].setBounds(r2.removeFromLeft(w2).reduced(2, 2));
        }
    }

    area.removeFromTop(18);
    seqViewport.setBounds(area);
    progCanvas.setSize(progCanvas.computeRequiredWidth(), juce::jmax(260, area.getHeight() - 14));
}
    void ChordophanyAudioProcessorEditor::exportMidiFile()
    {
         const auto nowStr = juce::Time::getCurrentTime().formatted("%Y-%m-%d_%H.%M");
        juce::String firstChord = "Seq";
        for (const auto& c : processor.getAnalysis().chords) {
            if (!c.isRest && !c.label.empty()) { firstChord = juce::String(c.label); break; }
        }
        firstChord = firstChord.replaceCharacter('/', '-');

        const int modeIdx = modeBox.getSelectedId() - 1;
        juce::String modeStr = (modeIdx == 2)
            ? ("Arp-" + getArpPatterns()[(size_t)juce::jlimit(0, 11, (int)std::lround(
              processor.getAPVTS().getRawParameterValue(ChordophanyAudioProcessor::PARAM_ARP_PATTERN)->load()))].label)
        : modeBox.getText();
    modeStr = modeStr.replaceCharacter(' ', '-');

    const juce::String defaultName = "Chordophany_" + nowStr + "_" + firstChord + "_" + modeStr + ".mid";
        
        fileChooser = std::make_unique<juce::FileChooser>(
            "Export Chordophany MIDI",
            lastMidiDir.getChildFile(defaultName), "*.mid");
        const int flags = juce::FileBrowserComponent::saveMode
                        | juce::FileBrowserComponent::canSelectFiles
                        | juce::FileBrowserComponent::warnAboutOverwriting;
        fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
            auto file = fc.getResult();
            if (file == juce::File{}) return;
            lastMidiDir = file.getParentDirectory();
            if (!file.hasFileExtension(".mid")) file = file.withFileExtension(".mid");

            auto snap = processor.getTimeline();
            if (!snap || snap->events.empty()) return;
            juce::MidiMessageSequence seq;
            const double tpqn = 480.0;

            for (const auto& ev : snap->events) {
                seq.addEvent(juce::MidiMessage::noteOn(1, ev.midiNote, (juce::uint8)ev.velocity), ev.beatOn * tpqn);
                seq.addEvent(juce::MidiMessage::noteOff(1, ev.midiNote), ev.beatOff * tpqn);
            }
            seq.updateMatchedPairs();
            juce::MidiFile mf;
            mf.setTicksPerQuarterNote((int)tpqn);
            mf.addTrack(seq);
            if (auto out = file.createOutputStream()) mf.writeTo(*out);
        });
    }

    juce::String detectChordName(const std::vector<int>& notes)
{
    if (notes.empty()) return "Rest";
    std::vector<int> sorted = notes;
    std::sort(sorted.begin(), sorted.end());
    const int bassPc = sorted.front() % 12;
    std::set<int> pcs;
    for (int n : sorted) pcs.insert(n % 12);

    auto has = [&](int root, int iv) { return pcs.count((root + iv) % 12) > 0; };
    for (int r : pcs) {
        juce::String qual;
        if (has(r, 4) && has(r, 7) && has(r, 11) && has(r, 2)) qual = "maj9";
        else if (has(r, 3) && has(r, 7) && has(r, 10) && has(r, 2)) qual = "m9";
        else if (has(r, 4) && has(r, 7) && has(r, 10) && has(r, 2)) qual = "9";
        else if (has(r, 4) && has(r, 7) && has(r, 11)) qual = "maj7";
        else if (has(r, 3) && has(r, 7) && has(r, 10)) qual = "m7";
        else if (has(r, 4) && has(r, 7) && has(r, 10)) qual = "7";
        else if (has(r, 3) && has(r, 6) && has(r, 9))  qual = "dim7";
        else if (has(r, 3) && has(r, 6) && has(r, 10)) qual = "m7b5";
        else if (has(r, 4) && has(r, 7)) qual = "";
        else if (has(r, 3) && has(r, 7) && has(r, 11)) qual = "mMaj7";
        else if (has(r, 3) && has(r, 7) && has(r, 9))  qual = "m6";
        else if (has(r, 3) && has(r, 7)) qual = "m";
        else if (has(r, 5) && has(r, 7)) qual = "sus4";
        else if (has(r, 2) && has(r, 7)) qual = "sus2";
        else if (has(r, 7) && pcs.size() == 2) qual = "5";
        else if (has(r, 4) && has(r, 7) && has(r, 9)) qual = "6";
        else if (has(r, 4) && has(r, 7) && has(r, 2)) qual = "add9";
        else if (has(r, 4) && has(r, 7) && has(r, 11) && has(r, 9)) qual = "maj13";
        else if (has(r, 4) && has(r, 7) && has(r, 10) && has(r, 9)) qual = "13";
        else if (has(r, 3) && has(r, 7) && has(r, 10) && has(r, 5)) qual = "m11";
        else if (has(r, 4) && has(r, 7) && has(r, 10) && has(r, 5)) qual = "11";
        else if (has(r, 4) && has(r, 7) && has(r, 10) && has(r, 3)) qual = "7#9";
        else if (has(r, 4) && has(r, 7) && has(r, 10) && has(r, 1)) qual = "7b9";
        else if (has(r, 4) && has(r, 8) && has(r, 11)) qual = "maj7#5";
        else if (has(r, 3) && has(r, 7) && has(r, 2))  qual = "madd9";
        else continue;

        juce::String name = juce::String(NOTE_LABELS[(size_t)r]) + qual;
        if (bassPc != r) name += "/" + juce::String(NOTE_LABELS[(size_t)bassPc]);
        return name;
    }
    return juce::String(NOTE_LABELS[(size_t)bassPc]) + " (" + juce::String((int)pcs.size()) + ")";
}

    void ChordophanyAudioProcessorEditor::loadMidiFile()
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Load MIDI Progression", lastMidiDir, "*.mid;*.midi");
        const int flags = juce::FileBrowserComponent::openMode
                        | juce::FileBrowserComponent::canSelectFiles;
        fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
            auto file = fc.getResult();
            if (!file.existsAsFile()) return;
            lastMidiDir = file.getParentDirectory();
            juce::FileInputStream in(file);
            juce::MidiFile mf;
            if (!mf.readFrom(in)) return;
            const double tpqn = juce::jmax(1.0, (double)mf.getTimeFormat());

            std::vector<ProgressionStep> loaded;
            for (int t = 0; t < mf.getNumTracks(); ++t) {
                const auto* trk = mf.getTrack(t);
                if (!trk) continue;
                double groupTick = -1.0;
                std::vector<int> groupNotes;
                for (int e = 0; e < trk->getNumEvents(); ++e) 
                {
                    const auto& msg = trk->getEventPointer(e)->message;
                    if (!msg.isNoteOn()) continue;
                    const double ts = msg.getTimeStamp();
                    if (groupTick < 0.0 || (ts - groupTick) <= tpqn * 0.15) {
                        if (groupTick < 0.0) groupTick = ts;
                        if (groupNotes.size() < 6) groupNotes.push_back(msg.getNoteNumber());
                    } else {
                        std::sort(groupNotes.begin(), groupNotes.end());
                        loaded.push_back({ 0, "maj", -1, 4.0, false, groupNotes });
                        groupTick = ts;
                        groupNotes = { msg.getNoteNumber() };
                    }
                }
                if (!groupNotes.empty()) {
                    std::sort(groupNotes.begin(), groupNotes.end());
                    loaded.push_back({ 0, "maj", -1, 4.0, false, groupNotes });
                }
                if (!loaded.empty()) break;
            }
            if (!loaded.empty()) {
                processor.setSteps(std::move(loaded));
                lastSyncedPlayIdx = -1;
                syncSequenceView();
            }
        });
    }
} // namespace chordophany
