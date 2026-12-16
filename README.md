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

## Install

One command in a terminal downloads the latest release for your system, checks it, and installs it. No admin rights needed.

**macOS and Linux**

```bash
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/akhatmullin/music-box/main/install.sh)"
```

**Windows** (PowerShell)

```powershell
irm https://raw.githubusercontent.com/akhatmullin/music-box/main/install.ps1 | iex
```

Then start it with `music-box`. On a Mac you can also double-click **music-box** in *Applications → Music Box* in your home folder, and on Windows use the **Music Box** entry in the Start Menu.

| | macOS / Linux | Windows |
|---|---|---|
| **Update** | run the install command again | run the install command again |
| **Uninstall** | add `-- --uninstall` to the end of the install command | *Settings → Apps → Music Box → Uninstall* |
| **Installed to** | macOS: `~/Applications/Music Box/` (app and tracks), command `~/.local/bin/music-box`<br>Linux: `~/.local/bin/music-box`, tracks in `~/.local/share/music-box/midi/` | `%LOCALAPPDATA%\Programs\Music Box\` |

<details>
<summary><b>Never used a terminal? Step by step</b></summary>

**On a Mac**

1. Press <kbd>⌘ Command</kbd> + <kbd>Space</kbd>, type **Terminal**, and press <kbd>Return</kbd>.
2. Copy the macOS / Linux command above (the copy button is on the right of the box), paste it into the Terminal window with <kbd>⌘ Command</kbd> + <kbd>V</kbd>, and press <kbd>Return</kbd>.
3. When it says **Music Box installed**, open Finder, go to your home folder → **Applications** → **Music Box**, and double-click **music-box**. It opens in a Terminal window.
4. Turn your sound on. Use the arrow keys and <kbd>Return</kbd> to choose a song, and press <kbd>Q</kbd> to quit.

**On Windows**

1. Click **Start**, type **PowerShell**, and open **Windows PowerShell**.
2. Copy the Windows command above, right-click inside the PowerShell window to paste it, and press <kbd>Enter</kbd>.
3. When it says **Music Box installed**, open **Music Box** from the Start Menu.
4. Turn your sound on. Use the arrow keys and <kbd>Enter</kbd> to choose a song, and press <kbd>Q</kbd> to quit.

</details>

<details>
<summary><b>More options</b></summary>

- A specific version: `... install.sh)" -- --version v1.2.0` (Windows: `& ([scriptblock]::Create((irm https://raw.githubusercontent.com/akhatmullin/music-box/main/install.ps1))) -Version v1.2.0`)
- Build from source instead of downloading: `... install.sh)" -- --from-source`
- Install somewhere else: `... install.sh)" -- --prefix /path/to/dir`. This creates `bin/music-box` and `share/music-box/midi/` under that folder, on any system.
- Uninstall on Windows from PowerShell: `& ([scriptblock]::Create((irm https://raw.githubusercontent.com/akhatmullin/music-box/main/install.ps1))) -Uninstall`
- Manual download: every [release](https://github.com/akhatmullin/music-box/releases/latest) has ready-to-run archives for macOS (Apple Silicon and Intel), Linux (x86_64 and arm64) and Windows, plus `SHA256SUMS.txt`. Unpack one and run `music-box` from inside the folder. macOS blocks binaries downloaded with a browser because they aren't notarized, so on a Mac the install command is easier.

</details>

## Build from source

### Requirements

| Platform | Compiler | Notes |
|----------|----------|-------|
| macOS 10.15+ | Xcode / clang | Uses CoreAudio backend |
| Linux | GCC 8+ / clang 7+ | Needs ALSA dev headers (`libasound2-dev`) |
| Windows | MSVC 2019+ | Uses WASAPI/DirectSound backend |

CMake 3.20+ and git must be in `PATH`.

### Build
Clone the repo to get the source code
```bash
git clone https://github.com/akhatmullin/music-box.git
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
./build/music-box
```

On Linux, install ALSA headers before building:

```bash
sudo apt install libasound2-dev   # Debian/Ubuntu
sudo dnf install alsa-lib-devel   # Fedora
```

To install your own build system-wide (binary in `<prefix>/bin`, tracks in `<prefix>/share/music-box/midi`):

```bash
cmake --install build --prefix ~/.local
```

### Releases

Pushing a `v*` tag makes GitHub Actions build all platforms and attach the archives and `SHA256SUMS.txt` to that tag's GitHub Release, creating the release if it doesn't exist yet. Every push and pull request is also built and tested on all platforms, including a full install / update / uninstall run of both installers.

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
│   ├── AudioOutput.h     # PortAudio wrapper (44100 Hz, float32 stereo or mono, 512 frames)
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

Also at the top level: `install.sh` / `install.ps1` (installers) and `.github/workflows/build.yml` (CI and release builds).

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
