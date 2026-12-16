# CLAUDE.md

This file provides guidance to Claude Code when working with code in this repository.

## Project

A cross-platform CLI music player that synthesizes iconic movie, TV, and video game themes
using **FM synthesis** driven directly by MIDI files — entirely in code, no bundled audio
samples. Programmatic synthesis is a core feature, not an implementation detail.

- Language: C++17
- Build system: CMake 3.20+ (PortAudio fetched automatically via FetchContent)
- Audio: PortAudio (cross-platform — CoreAudio / ALSA / WASAPI under the hood)
- Synthesis: 2-operator FM (phase modulation), 24-voice polyphonic, General MIDI patch set
- Platforms: macOS, Linux, Windows (cross-platform from day one)
- Author: Aleksei Khatmullin

## Commands

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel
./build/music-box
```

Debug build:
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build --parallel
```

## Architecture

```
src/
├── main.cpp                 # Entry point — locates midi/ dir, launches Menu
├── TrackLibrary.h/cpp       # Scans midi/ folder tree → vector<Track>
├── midi/
│   ├── MidiFile.h           # MidiEvent + MidiFile structs
│   ├── MidiParser.h         # parseMidi() declaration
│   └── MidiParser.cpp       # SMF format 0/1 parser → merged sorted event list
├── synth/
│   ├── FMSynth.h            # Envelope, Operator, FMPatch, Voice, FMSynth class
│   ├── FMSynth.cpp          # 24-voice polyphonic FM engine
│   ├── GMPatches.h          # gmPatch(program) declaration
│   └── GMPatches.cpp        # 128 GM program → FMPatch definitions
├── audio/
│   ├── AudioOutput.h        # PortAudio wrapper (start/stop, render callback)
│   └── AudioOutput.cpp
├── player/
│   ├── MidiPlayer.h         # Real-time MIDI playback (play/stop/pause/loop)
│   └── MidiPlayer.cpp       # Tick→sample conversion, event dispatch, loop
└── cli/
    ├── ANSI.h               # ANSI escape codes + box-drawing constants
    ├── Terminal.h/cpp       # Raw mode (termios/Win32), non-blocking key read
    ├── Menu.h               # Menu class declaration
    └── Menu.cpp             # 4-screen TUI: Categories → Franchises → Tracks → NowPlaying

install.sh                   # macOS/Linux installer: install / update / --uninstall
install.ps1                  # Windows installer (Start Menu, PATH, Settings > Apps entry)
.github/workflows/build.yml  # CI: build + installer tests on all OSes; on v* tags,
                             # attaches binaries + SHA256SUMS.txt to the GitHub Release

midi/                        # Committed MIDI track library
├── Movies/
│   ├── Indiana Jones/
│   │   └── John Williams - Raiders March.mid
│   └── Star Wars/
│       ├── John Williams - Duel of Fates.mid
│       └── John Williams - Imperial March.mid
├── TV Shows/
└── Video Games/
```

### Data flow

1. `TrackLibrary::loadTracks("midi/")` scans the directory tree and returns a `vector<Track>`.
2. `Menu` shows a 3-level hierarchy: Category → Franchise → Track.
3. On track selection, `MidiPlayer::play(path)`:
   a. `parseMidi(path)` → `MidiFile` (all events merged, sorted by tick).
   b. `buildTimeline()` converts every tick to an absolute sample position using the tempo map.
   c. `AudioOutput` opens a PortAudio stream; the callback fires every 512 frames.
4. Inside the callback, `MidiPlayer::renderCallback()`:
   a. Fires all `TimedEvent`s whose `samplePos` falls in the current block.
   b. Routes events (`NoteOn`, `NoteOff`, `ProgramChange`, `ControlChange`, `PitchBend`) to `FMSynth`.
   c. Calls `FMSynth::render()` to fill the block with stereo PCM.
5. `FMSynth` allocates voices (up to 24), calls `Voice::tick()` per sample.
6. Each `Voice` runs a 2-operator FM pair: modulator → carrier phase offset, both with ADSR envelopes.
7. At end of song, the player loops automatically (resets cursor and clock).

### MIDI track format and file naming

```
midi/<Category>/<Franchise>/<Author> - <Title>.mid
```

- **Category** folder name → menu top level (e.g. `Movies`)
- **Franchise** folder name → menu second level (e.g. `Star Wars`)
- **Filename stem** split on ` - ` (space-dash-space) → Author and Title
  - `John Williams - Imperial March.mid` → author `John Williams`, title `Imperial March`
  - `Main Theme.mid` → author empty, title `Main Theme`

### FM synthesis overview

Each instrument is a `FMPatch` with two operators:

```
modulator oscillator → (scaled by modIndex) → added to carrier phase
carrier   oscillator → audio output
```

Per operator:
- `freqRatio` — frequency multiplier relative to the MIDI note frequency
- `level`     — output amplitude
- ADSR envelope: `attack`, `decay`, `sustain`, `release` (all in seconds / 0–1 level)

`modIndex` (radians of peak phase deviation) controls spectral richness:
- ≈ 0   → near-sine (pad, flute)
- ≈ 1   → soft string / reed
- ≈ 3–4 → brass, trumpet-like
- ≈ 5–8 → bass, synth lead, bells

LFO (`lfoRate` Hz, `lfoDepth` semitones) adds vibrato to strings/flute.

### MIDI controllers

`FMSynth::controlChange` / `pitchBend` apply the controllers the library
actually uses:

- **CC7 Volume × CC11 Expression** — multiplied to set per-channel loudness
  (expression carries the phrase-level crescendos/swells).
- **CC10 Pan** — equal-ish power L/R placement.
- **CC1 Mod wheel** — adds live vibrato (5 Hz default if the patch has no
  intrinsic LFO).
- **Pitch bend** — range comes from RPN (0,0) data entry (CC101/100 + CC6/38);
  defaults to ±2 semitones when the file sets none.

### Adaptive loudness

`FMSynth::render` runs an upward compressor before the tanh limiter: it adds
makeup gain only below a threshold (≈ −14 dBFS), so loud material is untouched
while pianissimo passages are lifted toward audibility. Detection uses a
fast-attack / slow-release envelope and slow gain ballistics (faster down than
up) so it rides over note gaps without pumping; true silence is not amplified.

### Releasing a version

1. Bump `project(music-box VERSION x.y.z)` in `CMakeLists.txt` (the binary's
   `--version` comes from it).
2. Merge to `main`, then tag `vx.y.z` on the merge commit and push the tag.
3. CI builds `music-box-{macos-universal,linux-x86_64,linux-arm64}.tar.gz` and
   `music-box-windows-x64.zip` and attaches them, plus `SHA256SUMS.txt`, to the
   release. The installers download `releases/latest/download/<asset>`, so asset
   names must not change.

The binary finds its library at `<exe dir>/midi`, then
`<exe dir>/../share/music-box/midi`, then `./midi`.

### Adding a track

1. Obtain a `.mid` file.
2. Place it at `midi/<Category>/<Franchise>/<Author> - <Title>.mid`.
3. Rebuild (no code changes needed — the library is scanned at startup).
4. Add the entry to `TRACKLIST.md`.

### GM program → FM patch mapping

| GM range | Family | Patch used |
|----------|--------|------------|
| 0–7 | Piano | `kPiano` (high mod ratio, medium decay) |
| 8–15 | Chromatic Perc | `kBells` (metallic, fast decay) |
| 16–23 | Organ | `kOrgan` (instant attack, full sustain) |
| 24–31 | Guitar | `kGuitar` (pluck-like) |
| 32–39 | Bass | `kBass` (punchy, high modIndex) |
| 40–47 | Strings | `kStrings` (slow attack, vibrato) |
| 48–55 | Ensemble | `kChoir` (slow attack, lush) |
| 56–63 | Brass | `kBrass` (fast attack, bright) |
| 64–71 | Reed | `kReed` (nasal, moderate attack) |
| 72–79 | Pipe/Flute | `kFlute` (breathy, LFO) |
| 80–87 | Synth Lead | `kLead` (sawtooth-character) |
| 88–95 | Synth Pad | `kPad` (slow attack, lush) |
| 96–103 | Synth FX | `kSFX` |
| 104–111 | Ethnic | `kEthnic` |
| 112–119 | Percussive | `kPerc` |
| 120–127 | SFX | `kSFX` |
| Channel 9 | Drums | skipped |

## Code style

- C++17, 4-space indentation
- `namespace mb` for all project code
- No external dependencies beyond PortAudio (fetched via CMake FetchContent)
- No heap allocation in the audio callback (`renderCallback`)
