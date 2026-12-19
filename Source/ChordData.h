#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace chordophany {

enum class SpreadMode { Close = 0, Drop2 = 1, Open = 2 };
enum class PlaybackMode { Pad = 0, Strum = 1, Arp = 2 };
enum class ArpHumanizeMode { Off = 0, Soft = 1, Loose = 2 };

struct ChordDef {
    std::string id;
    std::string label;
    std::vector<int> intervals;
};

struct ProgressionStep {
    int rootPc = 0;
    std::string chordId = "maj";
    int bassPc = -1; // -1 = follow rootPc
    double beats = 4.0;
    bool isRest = false;
    std::vector<int> customNotes;
    std::string customLabel;
};

struct ArpPatternDef {
    std::string id;
    std::string label;
    std::vector<int> slots;
};

inline const std::array<const char*, 12> NOTE_LABELS {
    "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"
};

inline const std::vector<ChordDef>& getAllChords() {
    static const std::vector<ChordDef> chords {
        // Bank 1: Standard
        {"maj", "Maj", {0, 4, 7}},           {"min", "min", {0, 3, 7}},
        {"5", "5", {0, 7}},                  {"sus2", "sus2", {0, 2, 7}},
        {"sus4", "sus4", {0, 5, 7}},         {"7", "7", {0, 4, 7, 10}},
        {"maj7", "maj7", {0, 4, 7, 11}},     {"m7", "m7", {0, 3, 7, 10}},
        {"add9", "add9", {0, 4, 7, 14}},     {"madd9", "madd9", {0, 3, 7, 14}},
        {"6", "6", {0, 4, 7, 9}},            {"m6", "m6", {0, 3, 7, 9}},
        // Bank 2: Complex & Extensions
        {"maj9", "maj9", {0, 4, 7, 11, 14}}, {"m9", "m9", {0, 3, 7, 10, 14}},
        {"9", "9", {0, 4, 7, 10, 14}},       {"7#9", "7#9", {0, 4, 7, 10, 15}},
        {"7b9", "7b9", {0, 4, 7, 10, 13}},   {"11", "11", {0, 4, 7, 10, 14, 17}},
        {"m11", "m11", {0, 3, 7, 10, 14, 17}}, {"maj13", "maj13", {0, 4, 7, 11, 14, 21}},
        {"13", "13", {0, 4, 7, 10, 14, 21}}, {"dim7", "dim7", {0, 3, 6, 9}},
        {"m7b5", "m7b5", {0, 3, 6, 10}},     {"maj7#5", "maj7#5", {0, 4, 8, 11}},
        // Bank 3: Altered & Modal
        {"mMaj7", "mMaj7", {0, 3, 7, 11}},   {"mMaj9", "mMaj9", {0, 3, 7, 11, 14}},
        {"6/9", "6/9", {0, 4, 7, 9, 14}},    {"m6/9", "m6/9", {0, 3, 7, 9, 14}},
        {"maj7#11", "maj7#11", {0, 4, 7, 11, 18}}, {"7#11", "7#11", {0, 4, 7, 10, 18}},
        {"7alt", "7alt", {0, 4, 8, 10, 13}}, {"7#5", "7#5", {0, 4, 8, 10}},
        {"9sus4", "9sus4", {0, 5, 7, 10, 14}}, {"4ths", "4ths", {0, 5, 10, 15}},
        {"sus2#4", "sus2#4", {0, 2, 6, 7}},  {"dimM7", "dimM7", {0, 3, 6, 11}}
    };
    return chords;
}

inline const ChordDef& findChordDef(const std::string& id) {
    const auto& all = getAllChords();
    for (const auto& c : all)
        if (c.id == id) return c;
    return all.front();
}

inline std::string getStepLabel(int rootPc, const std::string& chordId, int bassPc = -1) {
    const int r = ((rootPc % 12) + 12) % 12;
    const auto& def = findChordDef(chordId);
    std::string base = std::string(NOTE_LABELS[r]) + def.label;
    if (bassPc >= 0) {
        const int b = ((bassPc % 12) + 12) % 12;
        if (b != r) base += "/" + std::string(NOTE_LABELS[b]);
    }
    return base;
}

inline const std::vector<ArpPatternDef>& getArpPatterns() {
    static const std::vector<ArpPatternDef> patterns {
        {"up", "Up", {}},
        {"down", "Down", {}},
        {"up-down", "Up-Down", {}},
        {"alberti", "Alberti", {0, 5, 2, 5, 1, 5, 3, 5}},
        {"bass-anchor", "Bass Pulse", {0, 3, 4, 5, 0, 4, 3, 5}},
        {"step-cells", "Step Cells", {0, 1, 2, 1, 2, 3, 4, 5}},
        {"gtr-in-out", "Gtr In-Out", {2, 3, 1, 4, 0, 5, 1, 4}},
        {"gtr-out-in", "Gtr Out-In", {0, 5, 1, 4, 2, 3, 1, 4}},
        {"gtr-alt", "Gtr Thumb", {0, 3, 1, 4, 0, 5, 2, 4}},
        {"banjo-fwd", "Banjo Fwd", {0, 2, 5, 0, 2, 5, 1, 5}},
        {"banjo-bwd", "Banjo Bwd", {5, 2, 0, 5, 2, 0, 3, 1}},
        {"banjo-fb", "Banjo F-B", {0, 2, 4, 5, 4, 2, 0, 3}}
    };
    return patterns;
}

inline std::vector<int> resolveArpCycle(std::vector<int> sorted, int patternIdx) {
    std::sort(sorted.begin(), sorted.end());
    if (sorted.size() <= 1) return sorted;
    const auto& patterns = getArpPatterns();
    const auto& pat = patterns[std::clamp(patternIdx, 0, (int)patterns.size() - 1)];

    if (pat.id == "up") return sorted;
    if (pat.id == "down") {
        std::reverse(sorted.begin(), sorted.end());
        return sorted;
    }
    if (pat.id == "up-down") {
        if (sorted.size() <= 2) return sorted;
        auto out = sorted;
        for (int i = (int)sorted.size() - 2; i >= 1; --i) out.push_back(sorted[i]);
        return out;
    }
    std::vector<int> out;
    const int maxIdx = (int)sorted.size() - 1;
    for (int slot : pat.slots) {
        const int idx = std::clamp((int)std::lround((slot / 5.0) * maxIdx), 0, maxIdx);
        out.push_back(sorted[idx]);
    }
    return out;
}

inline int getArpStepVelocity(int stepIdx, int noteMidi, const std::vector<int>& sorted, int subdivision) {
    if (sorted.empty()) return 96;
    int vel = 84;
    if (noteMidi == sorted.front()) vel += 14;
    else if (noteMidi == sorted.back()) vel += 10;
    else vel -= 4;

    if (stepIdx == 0) vel += 4;
    if (stepIdx % subdivision == 0) vel += 10;
    else if (subdivision == 4 && stepIdx % 2 == 0) vel += 4;
    else vel -= 8;

    return std::clamp(vel, 62, 116);
}

inline double getArpHumanizeBeats(int chordIdx, int stepIdx, int totalSteps,
                                  int subdivision, double stepBeats, ArpHumanizeMode mode) {
    if (mode == ArpHumanizeMode::Off) return 0.0;
    const double scale = (mode == ArpHumanizeMode::Loose) ? 1.0 : 0.55;
    const double maxRatio = (mode == ArpHumanizeMode::Loose) ? 0.075 : 0.055;
    const double maxShift = std::min(22.0 / 480.0, stepBeats * maxRatio);
    const int seed = ((chordIdx * 73 + stepIdx * 31 + 17) % 19) - 9;
    double offset = (seed / 9.0) * (maxShift * scale);

    if (stepIdx % subdivision == 0) offset *= (mode == ArpHumanizeMode::Loose) ? 0.35 : 0.25;
    else if (stepIdx % 2 == 1) offset += maxShift * ((mode == ArpHumanizeMode::Loose) ? 0.45 : 0.30);

    if (stepIdx == totalSteps - 1 && totalSteps >= 4)
        offset += maxShift * ((mode == ArpHumanizeMode::Loose) ? 0.35 : 0.22);

    return std::clamp(offset, -maxShift, maxShift);
}

} // namespace chordophany