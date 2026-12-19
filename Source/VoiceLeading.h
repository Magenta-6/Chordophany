#pragma once
#include "ChordData.h"
#include <optional>
#include <vector>

namespace chordophany {

struct SolvedChord {
    std::string label;
    std::vector<int> notes;
    std::vector<std::optional<int>> deltas;
    int retainedCount = 0;
    int stepTravel = 0;
    bool isRest = false;
};

struct ProgressionAnalysis {
    std::vector<SolvedChord> chords;
    int totalTravel = 0;
    int totalRetained = 0;
};

ProgressionAnalysis analyzeProgression(
    const std::vector<ProgressionStep>& steps,
    SpreadMode spread,
    bool enableVoiceLeading,
    int voiceCount = 4);

} // namespace chordophany