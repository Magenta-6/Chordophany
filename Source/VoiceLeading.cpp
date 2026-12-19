#include "VoiceLeading.h"
#include <limits>
#include <numeric>

namespace chordophany {

namespace {

std::vector<int> applySpreadToStack(std::vector<int> notes, SpreadMode spread, int minFloor = 48) {
    std::sort(notes.begin(), notes.end());
    if (notes.size() < 2 || spread == SpreadMode::Close) return notes;

    if (spread == SpreadMode::Drop2) {
        if (notes.size() >= 4) notes[notes.size() - 2] -= 12;
        else if (notes.size() == 3) notes[1] -= 12;
    } else if (spread == SpreadMode::Open) {
        if (notes.size() >= 4) {
            notes[notes.size() - 2] -= 12;
            notes[notes.size() - 4] -= 12;
        } else if (notes.size() == 3) {
            notes[0] -= 12;
            notes[2] += 12;
        } else {
            notes[1] += 12;
        }
    }
    std::sort(notes.begin(), notes.end());
    while (!notes.empty() && notes.front() < minFloor) {
        for (int& n : notes) n += 12;
    }
    return notes;
}

std::vector<int> buildChordMidi(int rootPc, const std::vector<int>& intervals, SpreadMode spread, int baseOct = 3) {
    const int baseMidi = (baseOct + 1) * 12 + rootPc;
    std::vector<int> raw;
    raw.reserve(intervals.size());
    for (int iv : intervals) raw.push_back(baseMidi + iv + (spread == SpreadMode::Close ? 0 : 12));
    return spread == SpreadMode::Close ? applySpreadToStack(raw, spread, 36) : applySpreadToStack(raw, spread, 48);
}

std::vector<int> normalizeUpperVoices(int rootPc, const std::vector<int>& intervals, int voiceCount) {
    std::vector<int> pcs;
    for (int iv : intervals) pcs.push_back(((rootPc + iv) % 12 + 12) % 12);
    if ((int)pcs.size() == voiceCount) return pcs;

    if ((int)pcs.size() < voiceCount) {
        std::vector<int> res = pcs;
        const int prio[4] = {0, 2, 1, 3};
        int p = 0;
        while ((int)res.size() < voiceCount) {
            res.push_back(pcs[prio[p % 4] % pcs.size()]);
            ++p;
        }
        return res;
    }

    std::vector<int> kept;
    for (size_t i = 0; i < pcs.size(); ++i) {
        bool droppedFifth = false, droppedRoot = false;
        const int iv = intervals[i] % 12;
        const bool canDrop = (int)(pcs.size() - (i - kept.size())) > voiceCount;
        if (iv == 7 && !droppedFifth && canDrop) { droppedFifth = true; continue; }
        if (iv == 0 && i == 0 && (int)pcs.size() > voiceCount && !droppedRoot &&
            (droppedFifth || (int)pcs.size() - 1 >= voiceCount)) { droppedRoot = true; continue; }
        kept.push_back(pcs[i]);
    }
    while ((int)kept.size() > voiceCount) kept.erase(kept.begin() + std::min<size_t>(1, kept.size() - 1));
    return kept;
}

int pickBassMidi(int rootPc, std::optional<int> prevBass, int minBass = 36, int maxBass = 49) {
    std::vector<int> cands;
    for (int oct = 2; oct <= 4; ++oct) {
        int m = oct * 12 + rootPc;
        if (m >= minBass && m <= maxBass) cands.push_back(m);
    }
    if (cands.empty()) return 36 + rootPc;
    if (!prevBass) return cands.front();
    return *std::min_element(cands.begin(), cands.end(), [&](int a, int b) {
        return std::abs(a - *prevBass) < std::abs(b - *prevBass);
    });
}

int nearestMidiForPc(int prevMidi, int targetPc, int minMidi, int maxMidi) {
    std::vector<int> cands;
    for (int oct = 1; oct <= 7; ++oct) {
        int m = oct * 12 + targetPc;
        if (m >= minMidi && m <= maxMidi) cands.push_back(m);
    }
    if (cands.empty()) return ((minMidi + maxMidi) / 24) * 12 + targetPc;
    return *std::min_element(cands.begin(), cands.end(), [&](int a, int b) {
        return std::abs(a - prevMidi) < std::abs(b - prevMidi);
    });
}

} // namespace

ProgressionAnalysis analyzeProgression(
    const std::vector<ProgressionStep>& steps,
    SpreadMode spread,
    bool enableVoiceLeading,
    int voiceCount)
{
    ProgressionAnalysis out;
    if (steps.empty()) return out;

    if (!enableVoiceLeading) {
        std::vector<int> prevNotes;
        bool hasPrev = false;
        for (const auto& step : steps) {
            if (step.isRest) {
                out.chords.push_back({"Rest", {}, {}, 0, 0, true});
                continue;
            }
            std::vector<int> notes;
            std::string label;
            if (!step.customNotes.empty()) {
                notes = step.customNotes;
                std::sort(notes.begin(), notes.end());
                label = step.customLabel.empty() ? getStepLabel(step.rootPc, step.chordId, step.bassPc) : step.customLabel;
            } else {
                const auto& def = findChordDef(step.chordId);
                const int effBass = (step.bassPc >= 0) ? step.bassPc : step.rootPc;
                notes.push_back(36 + effBass);
                auto upper = buildChordMidi(step.rootPc, def.intervals, spread, 3);
                notes.insert(notes.end(), upper.begin(), upper.end());
                label = getStepLabel(step.rootPc, step.chordId, step.bassPc);
            }
            SolvedChord sc{label, notes, {}, 0, 0, false};
            for (size_t i = 0; i < notes.size(); ++i) {
                if (hasPrev && i < prevNotes.size()) {
                    int d = notes[i] - prevNotes[i];
                    sc.deltas.push_back(d);
                    if (d == 0) ++sc.retainedCount;
                    sc.stepTravel += std::abs(d);
                } else sc.deltas.push_back(std::nullopt);
            }
            out.totalTravel += sc.stepTravel;
            out.totalRetained += sc.retainedCount;
            out.chords.push_back(std::move(sc));
            prevNotes = notes;
            hasPrev = true;
        }
        return out;
    }

    int requiredUpper = voiceCount;
    for (const auto& s : steps) {
        if (!s.isRest && !s.customNotes.empty()) {
            auto sorted = s.customNotes;
            std::sort(sorted.begin(), sorted.end());
            int u = (sorted.front() < 48) ? (int)sorted.size() - 1 : (int)sorted.size();
            requiredUpper = std::max(requiredUpper, u);
        }
    }

    const int minM = 48;
    const int maxM = (spread == SpreadMode::Open) ? 84 : (spread == SpreadMode::Drop2 ? 80 : 74);
    const int center = (spread == SpreadMode::Open) ? 66 : (spread == SpreadMode::Drop2 ? 64 : 60);
    const int targetSpan = (spread == SpreadMode::Open) ? 22 : (spread == SpreadMode::Drop2 ? 16 : 11);

    std::optional<int> prevBass;
    std::vector<int> prevUpper;
    bool hasPrev = false;

    for (const auto& step : steps) {
        if (step.isRest) {
            out.chords.push_back({"Rest", {}, {}, 0, 0, true});
            continue;
        }

        const auto& def = findChordDef(step.chordId);
        const std::string label = !step.customLabel.empty()
            ? step.customLabel : getStepLabel(step.rootPc, step.chordId, step.bassPc);

        if (!hasPrev) {
            if (!step.customNotes.empty()) {
                auto sorted = step.customNotes;
                std::sort(sorted.begin(), sorted.end());
                if (sorted.front() < 48) { prevBass = sorted.front(); prevUpper.assign(sorted.begin() + 1, sorted.end()); }
                else { prevBass = std::nullopt; prevUpper = sorted; }
                while ((int)prevUpper.size() < requiredUpper && !prevUpper.empty())
                    prevUpper.push_back(prevUpper[prevUpper.size() % prevUpper.size()] + 12);
            } else {
                const int effBass = (step.bassPc >= 0) ? step.bassPc : step.rootPc;
                prevBass = pickBassMidi(effBass, std::nullopt);
                auto pcs = normalizeUpperVoices(step.rootPc, def.intervals, requiredUpper);
                int cursor = (spread == SpreadMode::Close ? 48 : 60) + ((pcs[0] + 12) % 12);
                std::vector<int> stack{cursor};
                for (size_t i = 1; i < pcs.size(); ++i) {
                    int next = cursor + ((pcs[i] - (cursor % 12) + 12) % 12);
                    if (next == cursor) next += 12;
                    stack.push_back(next);
                    cursor = next;
                }
                prevUpper = applySpreadToStack(stack, spread, minM);
            }
            SolvedChord sc{label, {}, {}, 0, 0, false};
            if (prevBass) sc.notes.push_back(*prevBass);
            sc.notes.insert(sc.notes.end(), prevUpper.begin(), prevUpper.end());
            sc.deltas.assign(sc.notes.size(), std::nullopt);
            out.chords.push_back(std::move(sc));
            hasPrev = true;
            continue;
        }

        if (!step.customNotes.empty()) {
            auto sorted = step.customNotes;
            std::sort(sorted.begin(), sorted.end());
            std::vector<int> prevAll;
            if (prevBass) prevAll.push_back(*prevBass);
            prevAll.insert(prevAll.end(), prevUpper.begin(), prevUpper.end());

            SolvedChord sc{label, sorted, {}, 0, 0, false};
            for (size_t i = 0; i < sorted.size(); ++i) {
                if (i < prevAll.size()) {
                    int d = sorted[i] - prevAll[i];
                    sc.deltas.push_back(d);
                    if (d == 0) ++sc.retainedCount;
                    sc.stepTravel += std::abs(d);
                } else sc.deltas.push_back(std::nullopt);
            }
            out.totalTravel += sc.stepTravel;
            out.totalRetained += sc.retainedCount;
            out.chords.push_back(std::move(sc));

            if (sorted.front() < 48) {
                prevBass = sorted.front();
                if (sorted.size() > 1) prevUpper.assign(sorted.begin() + 1, sorted.end());
            } else {
                prevBass = std::nullopt;
                prevUpper = sorted;
            }
            continue;
        }

        const int effBass = (step.bassPc >= 0) ? step.bassPc : step.rootPc;
        const int nextBass = pickBassMidi(effBass, prevBass);
        auto targetPcs = normalizeUpperVoices(step.rootPc, def.intervals, (int)prevUpper.size());

        std::vector<int> idx(targetPcs.size());
        std::iota(idx.begin(), idx.end(), 0);
        std::vector<int> bestUpper = prevUpper;
        double bestCost = std::numeric_limits<double>::infinity();

        do {
            std::vector<int> cand;
            cand.reserve(prevUpper.size());
            double cost = 0.0;
            for (size_t v = 0; v < prevUpper.size(); ++v) {
                int m = nearestMidiForPc(prevUpper[v], targetPcs[idx[v]], minM, maxM);
                cand.push_back(m);
                int diff = std::abs(m - prevUpper[v]);
                cost += (diff == 0) ? -1.5 : (diff + (diff > 4 ? (diff - 4) * 0.6 : 0.0));
                cost += std::abs(m - center) * 0.04;
            }
            auto [mn, mx] = std::minmax_element(cand.begin(), cand.end());
            cost += std::abs((*mx - *mn) - targetSpan) * 0.25;
            for (size_t v = 0; v + 1 < cand.size(); ++v) {
                if (cand[v] > cand[v + 1]) cost += 6.0;
                else if (spread == SpreadMode::Open && cand[v + 1] - cand[v] < 3) cost += 1.2;
            }
            if (cost < bestCost) { bestCost = cost; bestUpper = std::move(cand); }
        } while (std::next_permutation(idx.begin(), idx.end()));

        std::vector<int> prevAll, nextAll{nextBass};
        if (prevBass) prevAll.push_back(*prevBass);
        prevAll.insert(prevAll.end(), prevUpper.begin(), prevUpper.end());
        nextAll.insert(nextAll.end(), bestUpper.begin(), bestUpper.end());

        SolvedChord sc{label, nextAll, {}, 0, 0, false};
        for (size_t i = 0; i < nextAll.size(); ++i) {
            if (i < prevAll.size()) {
                int d = nextAll[i] - prevAll[i];
                sc.deltas.push_back(d);
                if (d == 0) ++sc.retainedCount;
                sc.stepTravel += std::abs(d);
            } else sc.deltas.push_back(std::nullopt);
        }
        out.totalTravel += sc.stepTravel;
        out.totalRetained += sc.retainedCount;
        out.chords.push_back(std::move(sc));
        prevBass = nextBass;
        prevUpper = std::move(bestUpper);
    }
    return out;
}

} // namespace chordophany