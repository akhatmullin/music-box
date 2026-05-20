#include "MidiParser.h"
#include <algorithm>
#include <cstring>
#include <fstream>

namespace mb {

// ---------------------------------------------------------------------------
// Raw byte helpers
// ---------------------------------------------------------------------------

static uint16_t readU16(const uint8_t* p) { return (p[0] << 8) | p[1]; }
static uint32_t readU32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t readVarLen(const uint8_t* data, size_t size, size_t& pos) {
    uint32_t value = 0;
    for (int i = 0; i < 4; ++i) {
        if (pos >= size) throw MidiParseError("Truncated variable-length quantity");
        uint8_t byte = data[pos++];
        value = (value << 7) | (byte & 0x7F);
        if (!(byte & 0x80)) return value;
    }
    throw MidiParseError("Variable-length quantity too long");
}

// ---------------------------------------------------------------------------
// Single-track parser → appends to out
// ---------------------------------------------------------------------------

static void parseTrack(const uint8_t* data, size_t size, size_t pos, size_t end,
                       std::vector<MidiEvent>& out) {
    int64_t tick      = 0;
    uint8_t runStatus = 0;

    while (pos < end) {
        uint32_t delta = readVarLen(data, size, pos);
        tick += delta;

        if (pos >= end) break;
        uint8_t byte = data[pos];

        if (byte == 0xFF) {                         // ---- meta event ----
            pos++;
            if (pos >= end) throw MidiParseError("Truncated meta event");
            uint8_t metaType = data[pos++];
            uint32_t metaLen = readVarLen(data, size, pos);
            if (pos + metaLen > end) throw MidiParseError("Meta event overflows track");

            if (metaType == 0x51 && metaLen >= 3) { // Set Tempo
                int us = ((int)data[pos] << 16) | ((int)data[pos+1] << 8) | data[pos+2];
                out.push_back({MidiEvent::Type::SetTempo, tick, -1, 0, 0, us});
            } else if (metaType == 0x2F) {           // End of Track
                out.push_back({MidiEvent::Type::EndOfTrack, tick, -1, 0, 0, 0});
            }
            pos += metaLen;
            continue;
        }

        if (byte == 0xF0 || byte == 0xF7) {         // ---- SysEx ----
            pos++;
            uint32_t slen = readVarLen(data, size, pos);
            pos += slen;
            runStatus = 0;
            continue;
        }

        // ---- channel event ----
        uint8_t status;
        if (byte & 0x80) {
            status    = byte;
            runStatus = byte;
            pos++;
        } else {
            status = runStatus;              // running status
        }

        if (!status) throw MidiParseError("No running status");

        int cmd = (status >> 4) & 0x0F;
        int ch  = status & 0x0F;

        auto rd = [&]() -> int {
            if (pos >= end) throw MidiParseError("Truncated channel event");
            return data[pos++];
        };

        switch (cmd) {
        case 0x8: {   // Note Off
            int note = rd(), vel = rd();
            out.push_back({MidiEvent::Type::NoteOff, tick, ch, note, vel, 0});
            break;
        }
        case 0x9: {   // Note On (vel=0 → note off)
            int note = rd(), vel = rd();
            if (vel == 0)
                out.push_back({MidiEvent::Type::NoteOff, tick, ch, note, 0, 0});
            else
                out.push_back({MidiEvent::Type::NoteOn,  tick, ch, note, vel, 0});
            break;
        }
        case 0xA:     // Aftertouch — skip
            rd(); rd(); break;
        case 0xB: {   // Control Change
            int cc = rd(), val = rd();
            out.push_back({MidiEvent::Type::ControlChange, tick, ch, cc, val, 0});
            break;
        }
        case 0xC: {   // Program Change
            int prog = rd();
            out.push_back({MidiEvent::Type::ProgramChange, tick, ch, prog, 0, 0});
            break;
        }
        case 0xD:     // Channel Pressure — skip
            rd(); break;
        case 0xE: {   // Pitch Bend
            int lsb = rd(), msb = rd();
            int bend = (msb << 7) | lsb;  // 0-16383; centre = 8192
            out.push_back({MidiEvent::Type::PitchBend, tick, ch, bend, 0, 0});
            break;
        }
        default:
            throw MidiParseError("Unknown MIDI command nibble");
        }
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

MidiFile parseMidi(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) throw MidiParseError("Cannot open file: " + path);

    size_t size = (size_t)f.tellg();
    f.seekg(0);
    std::vector<uint8_t> buf(size);
    f.read(reinterpret_cast<char*>(buf.data()), (std::streamsize)size);
    const uint8_t* data = buf.data();

    // RIFF-MIDI (.rmi) files embed a standard MIDI file inside a RIFF container.
    // Structure: "RIFF"(4) + size(4LE) + "RMID"(4) + "data"(4) + size(4LE) = 20 bytes,
    // followed by the MThd chunk.
    size_t midiOffset = 0;
    if (size >= 20 &&
        std::memcmp(data,      "RIFF", 4) == 0 &&
        std::memcmp(data + 8,  "RMID", 4) == 0 &&
        std::memcmp(data + 12, "data", 4) == 0) {
        midiOffset = 20;
    }

    if (midiOffset + 14 > size || std::memcmp(data + midiOffset, "MThd", 4) != 0)
        throw MidiParseError("Not a MIDI file: " + path);

    int format     = readU16(data + midiOffset + 8);
    int numTracks  = readU16(data + midiOffset + 10);
    int division   = readU16(data + midiOffset + 12);

    if (division & 0x8000) throw MidiParseError("SMPTE timecode not supported");

    MidiFile mf;
    mf.format   = format;
    mf.division = division;

    size_t pos = midiOffset + 14;
    for (int t = 0; t < numTracks; ++t) {
        if (pos + 8 > size || std::memcmp(data + pos, "MTrk", 4) != 0)
            throw MidiParseError("Expected MTrk chunk");
        uint32_t tlen = readU32(data + pos + 4);
        size_t tstart = pos + 8;
        size_t tend   = tstart + tlen;
        if (tend > size) throw MidiParseError("Track chunk overflows file");
        parseTrack(data, size, tstart, tend, mf.events);
        pos = tend;
    }

    // Merge-sort all track events by tick, preserving order within same tick.
    std::stable_sort(mf.events.begin(), mf.events.end(),
                     [](const MidiEvent& a, const MidiEvent& b) {
                         return a.tick < b.tick;
                     });

    return mf;
}

} // namespace mb
