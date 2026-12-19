# Chordophany

**Chord & Voice-Leading Workshop (VST3 & Standalone)**

Chordophany is a C++ / JUCE MIDI chord workstation and voice-leading workshop designed for smooth harmonic transitions, common-tone retention, and expressive DAW MIDI output.

## Key Features

- **Minimal-Step Voice Leading:** Re-orders and octave-folds upper voices between consecutive chords to retain shared pitches (`0 st`) and favor stepwise voice motion, with live `VL: ON / OFF` A/B comparison and total semitone travel readouts.
- **Voicing Spreads:** Switch between `Close`, `Drop 2`, and `Open` upper-structure spreads.
- **Root, Slash Bass & Chord Banks:** 12-note Root selector (`C`–`B`, including `D / Drop D`), `/Bass` override row for slash chords, and 24 core chord pads across **Bank 1 (Standard)** and **Bank 2 (Complex & Extensions)** (with 36 total chord types recognized across presets, Note Clock identification, and `.mid` import).
- **3-Ring Note Clock:** Interactive chromatic pitch wheel (`Bass C2–B2`, `Mid C3–B3`, `High C4–B4`, plus `C5+` octave-fold badges) supporting up to 6-note custom voicings and live sequence-card editing.

![Chordophany Main UI](docs/Chordophany-00_ClearState.jpg)
- **Progression Sequence & Path Chart:** Synced horizontal sequence cards and beat-proportional voice-leading graph with drag-to-reorder, per-step beat lengths (`0.5b`–bar), amber `Rest` steps, and 15 built-in preset progressions.

![Chordophany Getting Started](docs/Chordophany-03_Setting-a-chord.jpg)
- **Play Modes & Articulation:**
  - **Pad:** Simultaneous sustained chord voicing.
 
![Chordophany Main UI](docs/Chordophany-04_Setting-a-chord.jpg)
![Chordophany Main UI](docs/Chordophany-05_Setting-a-chord-3.jpg)
  - **Strum:** Low-to-high note roll with selectable **Strum Speed (`Fast` / `Med` / `Slow`)**.
  - **Arp:** 12 proportionally mapped patterns (`Core`, `Keys`, `Guitar`, `Banjo`), `8th / 16th` subdivision, and `Off / Soft / Loose` micro-timing humanization.
- **DAW & MIDI Workflow:** Streams real-time MIDI out synced to host transport and BPM (e.g., MuLab 10), plus standalone auditioning, one-click **Drag MIDI**, **Export MIDI** (`.mid`), **Load MIDI** (`.mid`), **Panic** (`All Notes Off`), and a built-in scrollable **ReadMe**.

## Repository Structure

- `Source/` — C++ plugin processor, editor, voice-leading solver, chord/arp definitions, and MIDI utilities.
- `CMakeLists.txt` — CMake + JUCE build configuration (`Chordophany_VST3` and `Chordophany_Standalone`).

## Building from Source (Windows / CMake + Visual Studio)

1. Open `E:\_AUDIO\VSTs\Chordophany` in Visual Studio (CMake folder mode) or configure via CMake:

```bash
cmake -B out/build/x64-Debug -G "Ninja"
cmake --build out/build/x64-Debug --target Chordophany_All
```

2. Outputs are generated under `out/build/<config>/Chordophany_artefacts/`:
   - **Standalone:** `Standalone/Chordophany.exe`
   - **VST3:** `VST3/Chordophany.vst3`
