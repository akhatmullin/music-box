# Music Box

A cross-platform CLI music player that synthesizes iconic movie, TV, and video game themes using FM synthesis — no bundled audio files, no system soundfonts. Every note is computed from scratch at runtime.

```
╔════════════════════════════════════════════════════╗
║  ♪  Music Box                                      ║
╠════════════════════════════════════════════════════╣
║                                                    ║
║  Movies                                            ║
║  TV Shows                                          ║
║  Video Games                                       ║
║                                                    ║
╠════════════════════════════════════════════════════╣
║  ↑↓ navigate   Enter open   Q quit                 ║
╚════════════════════════════════════════════════════╝
```

## Features

- **FM synthesis engine** — 2-operator phase modulation, 24-voice polyphony, 16 MIDI channels
- **General MIDI support** — 128 programs mapped to 15 FM patch families (piano, strings, brass, pluck, …)
- **Real-time MIDI playback** — reads standard `.mid` files directly; no pre-rendering step
- **Expressive controllers** — channel volume (CC7), expression dynamics (CC11), pan (CC10), mod-wheel vibrato (CC1), and pitch bend with per-channel RPN range
- **ADSR envelopes** per operator, vibrato LFO for strings and flute
- **Adaptive loudness** — an upward compressor keeps quiet passages audible without flattening accents or crescendos
- **Cross-platform** — macOS, Linux, Windows (PortAudio handles the audio backend)
- **Zero dependencies to install** — PortAudio is fetched and built automatically by CMake

## Requirements

| Platform | Compiler | Notes |
|----------|----------|-------|
| macOS 10.13+ | Xcode / clang | Uses CoreAudio backend |
| Linux | GCC 8+ / clang 7+ | Needs ALSA dev headers (`libasound2-dev`) |
| Windows | MSVC 2019+ | Uses WASAPI/DirectSound backend |

CMake 3.20+ and git must be in `PATH`.

## Build
Clone the repo to get the source code
```bash
git clone https://github.com/alexeykhatmullin/music-box.git
```
then go to the project directory
```bash
cd music-box
```
then build the project
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel
```
and finally run the app
```bash
./build/MusicBox
```

On Linux, install ALSA headers before building:

```bash
sudo apt install libasound2-dev   # Debian/Ubuntu
sudo dnf install alsa-lib-devel   # Fedora
```

## Track library

Tracks live in `midi/` next to the binary, organised as:

```
midi/
├── Movies/
│   ├── Indiana Jones/
│   │   └── John Williams - Raiders March.mid
│   └── Star Wars/
│       ├── John Williams - Duel of Fates.mid
│       └── John Williams - Imperial March.mid
├── TV Shows/
└── Video Games/
```

The menu reflects this folder structure automatically. Filename format: `<Author> - <Title>.mid` (space-dash-space delimiter). Author is optional — a bare `<Title>.mid` works too.

## Controls

| Key | Action |
|-----|--------|
| `↑` / `↓` | Navigate list |
| `→` / `Enter` | Open / play |
| `←` / `Esc` | Go back |
| `Space` | Pause / resume |
| `Q` | Quit |

## Architecture

```
src/
├── midi/
│   ├── MidiFile.h        # MidiEvent / MidiFile data structures
│   └── MidiParser.cpp    # SMF format 0/1 parser, merges tracks, running status
├── synth/
│   ├── FMSynth.h         # Envelope, Operator, FMPatch, Voice, FMSynth
│   ├── FMSynth.cpp       # FM core, 24-voice polyphonic render with pan
│   └── GMPatches.cpp     # 128 GM programs → 15 FMPatch templates
├── audio/
│   ├── AudioOutput.h     # PortAudio wrapper (44100 Hz, stereo float32, 512 frames)
│   └── AudioOutput.cpp   # PortAudio callback → RenderFn dispatch
├── player/
│   ├── MidiPlayer.h      # Playback state machine interface
│   └── MidiPlayer.cpp    # Timeline build, real-time event dispatch, auto-loop
├── cli/
│   ├── ANSI.h            # ANSI escape codes, box-drawing characters
│   ├── Terminal.h/cpp    # Raw mode (POSIX termios / Win32), non-blocking key read
│   └── Menu.h/cpp        # Interactive TUI — categories → franchises → tracks → now playing
├── TrackLibrary.h/cpp    # std::filesystem directory scan, filename parsing
└── main.cpp              # Entry point, locates midi/ dir, runs Menu
```

### Signal path

```
.mid file
  └─ MidiParser::parse()
       └─ MidiFile { events[] }
            └─ MidiPlayer::buildTimeline()     tick → sample position
                 └─ PortAudio callback
                       ├─ dispatch MIDI events → FMSynth
                       └─ FMSynth::render()
                             ├─ Voice::tick() × 24  (× CC7 volume × CC11 expression, panned)
                             ├─ upward compressor   (lift quiet passages)
                             └─ tanh limiter        (soft-clip safety)
                                   └─ float32 stereo PCM → speakers
```

### FM synthesis core

Each voice uses two operators (modulator → carrier):

```
modOut = mod.level × mod_env × sin(2π × mod_phase)
carOut = car.level × car_env × sin(2π × car_phase + modIndex × modOut)
output = carOut × velocity
```

`modIndex` controls spectral richness: ~0 = pure sine, ~1 = soft string, ~3–4 = brass, ~8 = bell.

## Tools

Both scripts live in `tools/` and require only Python 3 (no extra packages).

### `check_midi.py` — MIDI library validator

Parses every `.mid` file in `midi/` and reports channels, GM programs, FM patch mappings, volumes, and any structural errors.

```bash
# Full library report
python3 tools/check_midi.py

# Check specific files
python3 tools/check_midi.py midi/Movies/Star\ Wars/John\ Williams\ -\ Imperial\ March.mid

# Exit 1 on errors (for CI)
python3 tools/check_midi.py --strict
```

### `update_tracklist.py` — TRACKLIST.md generator

Scans the `midi/` folder and rewrites `TRACKLIST.md` to match the current library exactly. Run it after adding or removing any tracks.

```bash
python3 tools/update_tracklist.py          # write TRACKLIST.md
python3 tools/update_tracklist.py --dry-run # preview without writing
```

### Pre-push git hook

Runs `check_midi.py --strict` automatically before every `git push`, blocking the push if any MIDI file has errors. Install once:

```bash
ln -sf ../../tools/pre-push-hook.sh .git/hooks/pre-push
```

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for how to add tracks or improve the synthesis engine.

## MIDI

 - [Mark Headrick's General MIDI Page](https://www.markheadrick.com/midi.php)
 - [Online Sequencer](https://onlinesequencer.net/)

## Author

Aleksei Khatmullin

## License

MIT
