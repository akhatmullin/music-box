# Contributing to Music Box

Contributions of two kinds are especially welcome:

1. **New tracks** — adding iconic themes as `.mid` files
2. **Engine improvements** — better FM patches, synthesis quality, new features

---

## Adding a new track

Tracks are standard MIDI files. The app discovers them automatically at startup — no code changes needed.

### 1. Obtain a MIDI file

Find or create a `.mid` file for the theme. MIDI files **are** committed to this repository (unlike some projects that gitignore them — they are the track format here).

### 2. Place it in the library

```
midi/
├── Movies/
│   └── <Franchise>/
│       └── <Author> - <Title>.mid
├── TV Shows/
│   └── <Franchise>/
│       └── <Title>.mid
└── Video Games/
    └── <Franchise>/
        └── <Author> - <Title>.mid
```

- The top-level folder (`Movies`, `TV Shows`, `Video Games`) becomes the category.
- The second-level folder becomes the franchise label shown in the menu.
- The filename stem becomes the track entry. Format: `<Author> - <Title>` (space-dash-space). Author is optional — a bare `<Title>.mid` is fine.

### 3. Build and listen

```bash
cmake --build build --parallel
./build/music-box
```

Navigate to your track and listen. If it sounds wrong, see "Tuning patches" below.

### 4. Tuning patches

The FM engine maps General MIDI program numbers to patch templates defined in `src/synth/GMPatches.cpp`. The mapping used at runtime:

| GM program | Family | Patch used |
|-----------|--------|-----------|
| 0–7 | Piano | `kPiano` |
| 8–15 | Chromatic Perc | `kBells` |
| 16–23 | Organ | `kOrgan` |
| 24–31 | Guitar | `kGuitar` |
| 32–39 | Bass | `kBass` |
| 40–47 | Strings | `kStrings` |
| 48–55 | Ensemble | `kChoir` |
| 56–63 | Brass | `kBrass` |
| 64–71 | Reed | `kReed` |
| 72–79 | Pipe | `kFlute` |
| 80–87 | Synth Lead | `kLead` |
| 88–95 | Synth Pad | `kPad` |
| 96+ | FX / Ethnic / SFX | `kEthnic` |
| Channel 9 | Drums | skipped |

To adjust the timbre for a specific program, edit the corresponding `FMPatch` in `GMPatches.cpp`. Key parameters:

| Parameter | Effect |
|-----------|--------|
| `modIndex` | Spectral richness — ~0 = sine, ~1 = soft string, ~3–4 = brass, ~8 = bell |
| `mod.freqRatio` | Modulator frequency relative to note — integer ratios give harmonic tones |
| `mod.level` | Modulation amplitude |
| `car.env.attack` | Carrier attack time in seconds |
| `car.env.release` | Carrier release time in seconds |
| `lfoRate` / `lfoDepth` | Vibrato frequency (Hz) and depth (semitones) |

### 5. Update TRACKLIST.md

Add the track to the appropriate section in `TRACKLIST.md`.

### 6. Validate and update the tracklist

Run the validator to make sure the file parses cleanly:

```bash
python3 tools/check_midi.py midi/<Category>/<Franchise>/<Author>\ -\ <Title>.mid
```

Then regenerate `TRACKLIST.md`:

```bash
python3 tools/update_tracklist.py
```

### 7. Submit a PR

```bash
git checkout -b add-<franchise>-<title>
git add midi/<Category>/<Franchise>/<Author>\ -\ <Title>.mid TRACKLIST.md
git commit -m "Add <Title> from <Franchise>"
```

Open a pull request with a short description. If you tweaked any patches, include what you changed and why.

---

## Improving the FM engine

The synthesis code lives in `src/synth/`:

- `FMSynth.h` — data structures: `Envelope`, `Operator`, `FMPatch`, `Voice`, `FMSynth`
- `FMSynth.cpp` — `Voice::tick()` FM core, `FMSynth::render()` polyphonic mix
- `GMPatches.cpp` — the 15 named patch templates and the GM program → patch mapping

The audio callback path must remain lock-free (no allocations, no mutexes inside `render()`). `FMSynth::noteOn/noteOff/programChange/…` are called from the player thread and protected by a mutex in `MidiPlayer`.

---

## Building

```bash
# First time — fetches PortAudio automatically
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug

# Rebuild after changes
cmake --build build --parallel

./build/music-box
```

Release build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

---

## Code style

- C++17
- 4-space indentation
- No external dependencies beyond PortAudio (which CMake fetches automatically)
- Keep the audio callback lock-free
