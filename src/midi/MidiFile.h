#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mb {

// All MIDI events (channel + meta) collapsed into one flat type for simplicity.
struct MidiEvent {
    enum class Type {
        NoteOn, NoteOff,
        ProgramChange,
        ControlChange,
        PitchBend,
        SetTempo,
        EndOfTrack,
    };

    Type    type;
    int64_t tick;       // absolute tick from start of file
    int     channel;    // 0-15 for channel events; -1 for meta
    int     data1;      // note / program / cc-number / lsb
    int     data2;      // velocity / cc-value / msb
    int     tempo;      // µs per beat (SetTempo only)
};

struct MidiFile {
    int format;         // SMF format 0, 1 or 2
    int division;       // ticks per quarter note (positive) or SMPTE
    std::vector<MidiEvent> events;  // all tracks merged, sorted by tick
};

} // namespace mb
