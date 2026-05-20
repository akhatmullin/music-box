#pragma once
#include "MidiFile.h"
#include <stdexcept>
#include <string>

namespace mb {

struct MidiParseError : std::runtime_error {
    explicit MidiParseError(const std::string& msg) : std::runtime_error(msg) {}
};

// Parse a Standard MIDI File (format 0 or 1).
// Returns a MidiFile with all tracks merged into a single tick-sorted event list.
MidiFile parseMidi(const std::string& path);

} // namespace mb
