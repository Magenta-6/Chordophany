#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace chordophany {

namespace {
double beatToSampleOffset(double eventBeat, double rangeStartBeat, double beatsPerSample, int numSamples) {
    if (beatsPerSample <= 0.0) return 0.0;
    const double offset = (eventBeat - rangeStartBeat) / beatsPerSample;
    return std::clamp(offset, 0.0, (double)std::max(0, numSamples - 1));
}
} // namespace

//==============================================================================
ChordophanyAudioProcessor::ChordophanyAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    apvts.addParameterListener(PARAM_SPREAD, this);
    apvts.addParameterListener(PARAM_PLAY_MODE, this);
    apvts.addParameterListener(PARAM_ARP_PATTERN, this);
    apvts.addParameterListener(PARAM_ARP_SUBDIV, this);
    apvts.addParameterListener(PARAM_ARP_HUMANIZE, this);
    apvts.addParameterListener(PARAM_VOICE_LEAD, this);
    apvts.addParameterListener(PARAM_LOOP, this);

    // Seed with Minor 9th Drone Drift (4/4)
    steps = {
        { 0, "m9",   -1, 4.0, false, {}, "" },
        { 8, "maj9", -1, 4.0, false, {}, "" },
        { 5, "m11",  -1, 4.0, false, {}, "" },
        { 7, "7#9",  -1, 4.0, false, {}, "" }
    };
    rebuildTimeline();
}

ChordophanyAudioProcessor::~ChordophanyAudioProcessor()
{
    apvts.removeParameterListener(PARAM_SPREAD, this);
    apvts.removeParameterListener(PARAM_PLAY_MODE, this);
    apvts.removeParameterListener(PARAM_ARP_PATTERN, this);
    apvts.removeParameterListener(PARAM_ARP_SUBDIV, this);
    apvts.removeParameterListener(PARAM_ARP_HUMANIZE, this);
    apvts.removeParameterListener(PARAM_VOICE_LEAD, this);
    apvts.removeParameterListener(PARAM_LOOP, this);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ChordophanyAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ PARAM_SPREAD, 1 }, "Spread",
        juce::StringArray{ "Close", "Drop 2", "Open" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ PARAM_PLAY_MODE, 1 }, "Playback Mode",
        juce::StringArray{ "Pad", "Strum", "Arp" }, 0));

    juce::StringArray arpNames;
    for (const auto& pat : getArpPatterns())
        arpNames.add(pat.label);

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ PARAM_ARP_PATTERN, 1 }, "Arp Pattern", arpNames, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ PARAM_ARP_SUBDIV, 1 }, "Arp Rate",
        juce::StringArray{ "8th", "16th" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ PARAM_ARP_HUMANIZE, 1 }, "Arp Humanize",
        juce::StringArray{ "Off", "Soft", "Loose" }, 1));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ PARAM_VOICE_LEAD, 1 }, "Voice Leading", true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ PARAM_LOOP, 1 }, "Loop Sequence", true));

    return { params.begin(), params.end() };
}

void ChordophanyAudioProcessor::parameterChanged(const juce::String&, float)
{
    rebuildTimeline();
}

//==============================================================================
void ChordophanyAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    wasHostPlaying = false;
    prevBlockEndBeat = -1.0;
    activeTimelineNotes.fill(false);
    auditionPendingOffs.fill({});
    currentPlayingStepIdx.store(-1, std::memory_order_relaxed);
}

void ChordophanyAudioProcessor::releaseResources()
{
    wasHostPlaying = false;
    activeTimelineNotes.fill(false);
    auditionPendingOffs.fill({});
    currentPlayingStepIdx.store(-1, std::memory_order_relaxed);
}

bool ChordophanyAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::disabled();
}

//==============================================================================
void ChordophanyAudioProcessor::setSteps(std::vector<ProgressionStep> newSteps)
{
    {
        const juce::ScopedLock sl(sequenceLock);
        steps = std::move(newSteps);
    }
    rebuildTimeline();
}

std::vector<ProgressionStep> ChordophanyAudioProcessor::getSteps() const
{
    const juce::ScopedLock sl(sequenceLock);
    return steps;
}

ProgressionAnalysis ChordophanyAudioProcessor::getAnalysis() const
{
    const juce::ScopedLock sl(sequenceLock);
    return cachedAnalysis;
}

void ChordophanyAudioProcessor::rebuildTimeline()
{
    std::vector<ProgressionStep> localSteps;
    {
        const juce::ScopedLock sl(sequenceLock);
        localSteps = steps;
    }

    const auto spread = static_cast<SpreadMode>((int)apvts.getRawParameterValue(PARAM_SPREAD)->load());
    const auto playMode = static_cast<PlaybackMode>((int)apvts.getRawParameterValue(PARAM_PLAY_MODE)->load());
    const int arpPatIdx = (int)apvts.getRawParameterValue(PARAM_ARP_PATTERN)->load();
    const int arpSubdiv = ((int)apvts.getRawParameterValue(PARAM_ARP_SUBDIV)->load() == 1) ? 4 : 2;
    const auto arpHum = static_cast<ArpHumanizeMode>((int)apvts.getRawParameterValue(PARAM_ARP_HUMANIZE)->load());
    const bool vlEnabled = apvts.getRawParameterValue(PARAM_VOICE_LEAD)->load() >= 0.5f;
    const bool loopEnabled = apvts.getRawParameterValue(PARAM_LOOP)->load() >= 0.5f;

    auto analysis = analyzeProgression(localSteps, spread, vlEnabled, 4);

    auto snap = std::make_shared<TimelineSnapshot>();
    snap->loopEnabled = loopEnabled;

    double cursorBeat = 0.0;
    for (size_t cIdx = 0; cIdx < analysis.chords.size(); ++cIdx) {
        const auto& chord = analysis.chords[cIdx];
        const double beats = (cIdx < localSteps.size()) ? std::max(0.25, localSteps[cIdx].beats) : 4.0;
        const double chordStart = cursorBeat;
        const double chordEnd = cursorBeat + beats;

        snap->stepStartBeats.push_back(chordStart);
        snap->stepEndBeats.push_back(chordEnd);

        if (!chord.isRest && !chord.notes.empty()) {
            std::vector<int> sorted = chord.notes;
            std::sort(sorted.begin(), sorted.end());
            sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

            if (playMode == PlaybackMode::Pad) {
                for (int note : sorted) {
                    snap->events.push_back({ chordStart, chordEnd - 0.01, note, 96, (int)cIdx });
                }
            } else if (playMode == PlaybackMode::Strum) {
                const int speed = juce::jlimit(0, 2, strumSpeed.load(std::memory_order_relaxed));
                static constexpr double kMaxStepBeats[3] = { 0.035, 0.09, 0.28 };
                static constexpr double kSpanRatio[3]    = { 0.18,  0.42, 0.80 };
                const double stepBeat = std::min(kMaxStepBeats[speed], (beats * kSpanRatio[speed]) / std::max(1, (int)sorted.size() - 1));
                const double strumOff = chordStart + beats * 0.96;
                for (size_t i = 0; i < sorted.size(); ++i) {
                    const double onBeat = chordStart + (double)i * stepBeat;
                    const int vel = std::clamp((int)std::lround(90.0 + ((double)i / sorted.size()) * 18.0), 1, 127);
                    snap->events.push_back({ onBeat, std::max(onBeat + 0.05, strumOff), sorted[i], vel, (int)cIdx });
                }

            } else {
                auto cycle = resolveArpCycle(sorted, arpPatIdx);
                const int subSteps = std::max(1, (int)std::lround(beats * arpSubdiv));
                const double stepBeats = beats / (double)subSteps;
                const double gateBeats = std::max(0.04, stepBeats * 0.84);

                for (int i = 0; i < subSteps; ++i) {
                    const int note = cycle[i % cycle.size()];
                    const double hum = getArpHumanizeBeats((int)cIdx, i, subSteps, arpSubdiv, stepBeats, arpHum);
                    const double onBeat = std::clamp(chordStart + i * stepBeats + hum, chordStart, chordEnd - 0.05);
                    const double offBeat = std::min(chordEnd - 0.005, onBeat + gateBeats);
                    const int vel = getArpStepVelocity(i, note, sorted, arpSubdiv);
                    snap->events.push_back({ onBeat, offBeat, note, vel, (int)cIdx });
                }
            }
        }

        cursorBeat = chordEnd;
    }

    snap->totalBeats = cursorBeat;

    {
        const juce::ScopedLock sl(sequenceLock);
        cachedAnalysis = std::move(analysis);
    }
    {
        const juce::SpinLock::ScopedLockType sl(snapshotLock);
        activeSnapshot = std::move(snap);
    }
}

//==============================================================================
void ChordophanyAudioProcessor::triggerAuditionChord(const std::vector<int>& notes)
{
    if (notes.empty()) return;

    std::vector<int> sorted = notes;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    const auto playMode = static_cast<PlaybackMode>((int)apvts.getRawParameterValue(PARAM_PLAY_MODE)->load());
    const int arpPatIdx = (int)apvts.getRawParameterValue(PARAM_ARP_PATTERN)->load();
    const int arpSubdiv = ((int)apvts.getRawParameterValue(PARAM_ARP_SUBDIV)->load() == 1) ? 4 : 2;
    const auto arpHum = static_cast<ArpHumanizeMode>((int)apvts.getRawParameterValue(PARAM_ARP_HUMANIZE)->load());

    std::vector<AuditionEvent> batch;
    if (playMode == PlaybackMode::Pad) {
        for (int n : sorted) batch.push_back({ n, 96, 0.0, 1.1 });
    } else if (playMode == PlaybackMode::Strum) {
        const int speed = juce::jlimit(0, 2, strumSpeed.load(std::memory_order_relaxed));
        static constexpr double kMaxStepSec[3] = { 0.020, 0.052, 0.160 };
        static constexpr double kMaxSpanSec[3] = { 0.10,  0.24,  0.75  };
        const double stepSec = std::min(kMaxStepSec[speed], kMaxSpanSec[speed] / std::max(1, (int)sorted.size() - 1));
        const double sustainEnd = (speed == 2) ? 1.8 : 1.2;
        for (size_t i = 0; i < sorted.size(); ++i) {
            const double delay = (double)i * stepSec;
            const int vel = std::clamp((int)std::lround(90.0 + ((double)i / sorted.size()) * 18.0), 1, 127);
            batch.push_back({ sorted[i], vel, delay, std::max(0.4, sustainEnd - delay) });
        }
    
    } else {
        auto cycle = resolveArpCycle(sorted, arpPatIdx);
        const double stepSec = (arpSubdiv == 4) ? 0.105 : 0.16;
        for (size_t i = 0; i < cycle.size(); ++i) {
            const int note = cycle[i];
            const int vel = getArpStepVelocity((int)i, note, sorted, arpSubdiv);
            const double humBeats = getArpHumanizeBeats(0, (int)i, (int)cycle.size(), arpSubdiv, 0.5, arpHum);
            const double delay = std::max(0.0, (double)i * stepSec + humBeats * (stepSec * 2.0));
            batch.push_back({ note, vel, delay, stepSec * 1.15 });
        }
    }

    const auto writer = auditionFifo.write((int)batch.size());
    for (int i = 0; i < writer.blockSize1; ++i)
        auditionBuffer[(size_t)(writer.startIndex1 + i)] = batch[(size_t)i];
    for (int i = 0; i < writer.blockSize2; ++i)
        auditionBuffer[(size_t)(writer.startIndex2 + i)] = batch[(size_t)(writer.blockSize1 + i)];
}

void ChordophanyAudioProcessor::triggerPanic()
{
    panicRequested.store(true, std::memory_order_release);
}

void ChordophanyAudioProcessor::flushActiveNotes(juce::MidiBuffer& midiMessages, int samplePos)
{
    for (int n = 0; n < 128; ++n) {
        if (activeTimelineNotes[(size_t)n]) {
            midiMessages.addEvent(juce::MidiMessage::noteOff(1, n), samplePos);
            activeTimelineNotes[(size_t)n] = false;
        }
    }
}

//==============================================================================
void ChordophanyAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    const double blockSec = (double)numSamples / currentSampleRate;

    // 1. Handle Panic request
    if (panicRequested.exchange(false, std::memory_order_acquire)) {
        flushActiveNotes(midiMessages, 0);
        for (auto& off : auditionPendingOffs) {
            if (off.active) {
                midiMessages.addEvent(juce::MidiMessage::noteOff(1, off.midiNote), 0);
                off.active = false;
            }
        }
        midiMessages.addEvent(juce::MidiMessage::allNotesOff(1), 0);
        midiMessages.addEvent(juce::MidiMessage::allSoundOff(1), 0);
    }

    // 2. Drain GUI one-shot audition queue & advance pending audition note-offs
    for (auto& off : auditionPendingOffs) {
        if (!off.active) continue;
        off.remainingSec -= blockSec;
        if (off.remainingSec <= 0.0) {
            const int samplePos = std::clamp((int)std::lround((off.remainingSec + blockSec) * currentSampleRate),
                                             0, std::max(0, numSamples - 1));
            midiMessages.addEvent(juce::MidiMessage::noteOff(1, off.midiNote), samplePos);
            off.active = false;
        }
    }

    const int ready = auditionFifo.getNumReady();
    if (ready > 0) {
        const auto reader = auditionFifo.read(ready);
        auto pushAudition = [&](const AuditionEvent& ev) {
            const int onSample = std::clamp((int)std::lround(ev.delaySec * currentSampleRate),
                                            0, std::max(0, numSamples - 1));
            midiMessages.addEvent(juce::MidiMessage::noteOn(1, ev.midiNote, (juce::uint8)ev.velocity), onSample);
            for (auto& slot : auditionPendingOffs) {
                if (!slot.active) {
                    slot = { true, ev.midiNote, ev.delaySec + ev.durationSec };
                    break;
                }
            }
        };
        for (int i = 0; i < reader.blockSize1; ++i)
            pushAudition(auditionBuffer[(size_t)(reader.startIndex1 + i)]);
        for (int i = 0; i < reader.blockSize2; ++i)
            pushAudition(auditionBuffer[(size_t)(reader.startIndex2 + i)]);
    }

    // 3. Grab latest TimelineSnapshot non-blockingly
    std::shared_ptr<const TimelineSnapshot> snap;
    {
        const juce::SpinLock::ScopedTryLockType sl(snapshotLock);
        if (sl.isLocked()) snap = activeSnapshot;
    }

    // 4. Host Transport Sync
    bool hostPlaying = false;
    double rawStartBeat = 0.0;
    double bpm = 90.0;

    if (auto* playHead = getPlayHead()) {
        if (auto pos = playHead->getPosition()) {
            hostPlaying = pos->getIsPlaying();
            if (pos->getPpqPosition().hasValue()) rawStartBeat = *pos->getPpqPosition();
            if (pos->getBpm().hasValue() && *pos->getBpm() > 0.0) bpm = *pos->getBpm();
        }
    }
    if (!hostPlaying && standalonePlaying.load(std::memory_order_relaxed)) {
        hostPlaying = true;
        bpm = standaloneBpm.load(std::memory_order_relaxed);
        rawStartBeat = standaloneBeatPos;
        standaloneBeatPos += (numSamples / currentSampleRate) * (bpm / 60.0);
    } else if (hostPlaying) {
        standaloneBeatPos = rawStartBeat;
    }
    
    if (!hostPlaying || !snap || snap->totalBeats <= 0.0) {
        if (wasHostPlaying) {
            flushActiveNotes(midiMessages, 0);
            currentPlayingStepIdx.store(-1, std::memory_order_relaxed);
        }
        wasHostPlaying = false;
        prevBlockEndBeat = -1.0;
        return;
    }

    const double beatsPerSample = bpm / (60.0 * currentSampleRate);
    const double blockBeats = (double)numSamples * beatsPerSample;
    const double rawEndBeat = rawStartBeat + blockBeats;

    // Detect DAW scrub / transport jump
    if (wasHostPlaying && prevBlockEndBeat >= 0.0 && std::abs(rawStartBeat - prevBlockEndBeat) > 0.1) {
        flushActiveNotes(midiMessages, 0);
    }

    auto processWindow = [&](double wStart, double wEnd, double sampleAnchorBeat) {
        for (const auto& ev : snap->events) {
            if (ev.beatOff >= wStart && ev.beatOff < wEnd) {
                const int s = (int)std::lround(beatToSampleOffset(ev.beatOff, sampleAnchorBeat, beatsPerSample, numSamples));
                if (activeTimelineNotes[(size_t)ev.midiNote]) {
                    midiMessages.addEvent(juce::MidiMessage::noteOff(1, ev.midiNote), s);
                    activeTimelineNotes[(size_t)ev.midiNote] = false;
                }
            }
        }
        for (const auto& ev : snap->events) {
            if (ev.beatOn >= wStart && ev.beatOn < wEnd) {
                const int s = (int)std::lround(beatToSampleOffset(ev.beatOn, sampleAnchorBeat, beatsPerSample, numSamples));
                if (activeTimelineNotes[(size_t)ev.midiNote]) {
                    midiMessages.addEvent(juce::MidiMessage::noteOff(1, ev.midiNote), std::max(0, s - 1));
                }
                midiMessages.addEvent(juce::MidiMessage::noteOn(1, ev.midiNote, (juce::uint8)ev.velocity), s);
                activeTimelineNotes[(size_t)ev.midiNote] = true;
            }
        }
    };

    const double total = snap->totalBeats;
    if (snap->loopEnabled) {
        double modStart = std::fmod(rawStartBeat, total);
        if (modStart < 0.0) modStart += total;
        const double modEnd = modStart + blockBeats;

        if (modEnd <= total) {
            processWindow(modStart, modEnd, modStart);
        } else {
            const double firstPartBeats = total - modStart;
            processWindow(modStart, total, modStart);
            flushActiveNotes(midiMessages, std::clamp((int)std::lround(firstPartBeats / beatsPerSample), 0, numSamples - 1));
            processWindow(0.0, modEnd - total, -firstPartBeats);
        }

        int activeIdx = -1;
        for (size_t i = 0; i < snap->stepStartBeats.size(); ++i) {
            if (modStart >= snap->stepStartBeats[i] && modStart < snap->stepEndBeats[i]) {
                activeIdx = (int)i;
                break;
            }
        }
        currentPlayingStepIdx.store(activeIdx, std::memory_order_relaxed);
    } else {
        if (rawStartBeat < total) {
            processWindow(rawStartBeat, std::min(rawEndBeat, total), rawStartBeat);
            if (rawEndBeat >= total) {
                flushActiveNotes(midiMessages, numSamples - 1);
            }
            int activeIdx = -1;
            for (size_t i = 0; i < snap->stepStartBeats.size(); ++i) {
                if (rawStartBeat >= snap->stepStartBeats[i] && rawStartBeat < snap->stepEndBeats[i]) {
                    activeIdx = (int)i;
                    break;
                }
            }
            currentPlayingStepIdx.store(activeIdx, std::memory_order_relaxed);
        } else {
            flushActiveNotes(midiMessages, 0);
            currentPlayingStepIdx.store(-1, std::memory_order_relaxed);
        }
    }

    wasHostPlaying = true;
    prevBlockEndBeat = rawEndBeat;
}

//==============================================================================
void ChordophanyAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    auto xml = state.createXml();
    if (!xml) return;

    auto* stepsXml = xml->createNewChildElement("CHORDOPHANY_STEPS");
    const auto localSteps = getSteps();
    for (const auto& s : localSteps) {
        auto* el = stepsXml->createNewChildElement("STEP");
        el->setAttribute("rootPc", s.rootPc);
        el->setAttribute("chordId", juce::String(s.chordId));
        el->setAttribute("bassPc", s.bassPc);
        el->setAttribute("beats", s.beats);
        el->setAttribute("isRest", s.isRest);
        el->setAttribute("customLabel", juce::String(s.customLabel));
        if (!s.customNotes.empty()) {
            juce::StringArray notesStr;
            for (int n : s.customNotes) notesStr.add(juce::String(n));
            el->setAttribute("customNotes", notesStr.joinIntoString(","));
        }
    }

    copyXmlToBinary(*xml, destData);
}

void ChordophanyAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (!xmlState) return;

    if (xmlState->hasTagName(apvts.state.getType())) {
        if (auto* stepsXml = xmlState->getChildByName("CHORDOPHANY_STEPS")) {
            std::vector<ProgressionStep> loaded;
            for (auto* el : stepsXml->getChildIterator()) {
                if (!el->hasTagName("STEP")) continue;
                ProgressionStep s;
                s.rootPc = el->getIntAttribute("rootPc", 0);
                s.chordId = el->getStringAttribute("chordId", "maj").toStdString();
                s.bassPc = el->getIntAttribute("bassPc", -1);
                s.beats = el->getDoubleAttribute("beats", 4.0);
                s.isRest = el->getBoolAttribute("isRest", false);
                s.customLabel = el->getStringAttribute("customLabel").toStdString();
                const auto notesAttr = el->getStringAttribute("customNotes");
                if (notesAttr.isNotEmpty()) {
                    for (const auto& tok : juce::StringArray::fromTokens(notesAttr, ",", ""))
                        s.customNotes.push_back(tok.getIntValue());
                }
                loaded.push_back(std::move(s));
            }
            xmlState->removeChildElement(stepsXml, true);
            {
                const juce::ScopedLock sl(sequenceLock);
                steps = std::move(loaded);
            }
        }
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
        rebuildTimeline();
    }
}

juce::AudioProcessorEditor* ChordophanyAudioProcessor::createEditor()
{
    return new ChordophanyAudioProcessorEditor(*this);
}

} // namespace chordophany

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new chordophany::ChordophanyAudioProcessor();
}