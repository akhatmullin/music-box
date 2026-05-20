#include "MidiPlayer.h"
#include "midi/MidiParser.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mb {

// ---------------------------------------------------------------------------
// Tick → sample conversion using the tempo map embedded in the event list.
// ---------------------------------------------------------------------------

static std::vector<std::pair<int64_t,int>> buildTempoMap(const std::vector<MidiEvent>& evs) {
    std::vector<std::pair<int64_t,int>> map;
    map.push_back({0, 500'000}); // default 120 BPM
    for (auto& e : evs)
        if (e.type == MidiEvent::Type::SetTempo)
            map.push_back({e.tick, e.tempo});
    std::sort(map.begin(), map.end(),
              [](auto& a, auto& b){ return a.first < b.first; });
    return map;
}

static double ticksToSeconds(int64_t tick,
                              const std::vector<std::pair<int64_t,int>>& tempoMap,
                              int division) {
    double t = 0.0;
    int64_t prevTick  = 0;
    int     prevTempo = 500'000;
    for (auto& [tmTick, tmTempo] : tempoMap) {
        if (tmTick >= tick) break;
        int64_t seg = std::min(tmTick, tick) - prevTick;
        t += (double)seg * prevTempo / (division * 1'000'000.0);
        prevTick  = tmTick;
        prevTempo = tmTempo;
    }
    t += (double)(tick - prevTick) * prevTempo / (division * 1'000'000.0);
    return t;
}

// ---------------------------------------------------------------------------
// MidiPlayer
// ---------------------------------------------------------------------------

MidiPlayer::MidiPlayer() {
    audio_ = std::make_unique<AudioOutput>(
        [this](float* out, int frames){ renderCallback(out, frames); }
    );
}

MidiPlayer::~MidiPlayer() {
    stop();
}

void MidiPlayer::play(const std::string& path) {
    stop();

    MidiFile mf = parseMidi(path);
    buildTimeline(mf);

    {
        std::lock_guard<std::mutex> lk(synthMutex_);
        synth_.reset();
        cursor_      = 0;
        sampleClock_ = 0;
    }

    playing_.store(true);
    paused_.store(false);
    audio_->start();
}

void MidiPlayer::stop() {
    if (!playing_.load()) return;
    playing_.store(false);
    paused_.store(false);
    audio_->stop();
    std::lock_guard<std::mutex> lk(synthMutex_);
    synth_.reset();
}

void MidiPlayer::togglePause() {
    paused_.store(!paused_.load());
    if (!paused_.load()) {
        // On unpause, reopen the stream (it was stopped on pause).
    }
}

double MidiPlayer::positionSeconds() const {
    return (double)sampleClock_ / AudioOutput::SAMPLE_RATE;
}

double MidiPlayer::durationSeconds() const {
    return duration_;
}

// ---------------------------------------------------------------------------
// Build timeline: convert every MIDI event to an absolute sample position.
// ---------------------------------------------------------------------------

void MidiPlayer::buildTimeline(const MidiFile& mf) {
    auto tempoMap = buildTempoMap(mf.events);
    timeline_.clear();
    timeline_.reserve(mf.events.size());

    double maxSec = 0.0;
    for (auto& ev : mf.events) {
        if (ev.type == MidiEvent::Type::SetTempo ||
            ev.type == MidiEvent::Type::EndOfTrack) continue;

        double sec = ticksToSeconds(ev.tick, tempoMap, mf.division);
        int64_t sp = (int64_t)(sec * AudioOutput::SAMPLE_RATE);
        timeline_.push_back({sp, ev});
        maxSec = std::max(maxSec, sec);
    }

    std::stable_sort(timeline_.begin(), timeline_.end(),
                     [](auto& a, auto& b){ return a.samplePos < b.samplePos; });
    duration_ = maxSec + 2.0; // add 2 s tail for release
}

// ---------------------------------------------------------------------------
// Audio callback — called from PortAudio thread.
// ---------------------------------------------------------------------------

void MidiPlayer::renderCallback(float* out, int frames) {
    if (!playing_.load() || paused_.load()) {
        std::fill(out, out + frames * 2, 0.0f);
        return;
    }

    std::lock_guard<std::mutex> lk(synthMutex_);

    int64_t blockEnd = sampleClock_ + frames;

    // Fire all events whose sample position falls within this block.
    while (cursor_ < timeline_.size() && timeline_[cursor_].samplePos < blockEnd) {
        const MidiEvent& ev = timeline_[cursor_].event;
        switch (ev.type) {
        case MidiEvent::Type::NoteOn:
            synth_.noteOn(ev.channel, ev.data1, ev.data2); break;
        case MidiEvent::Type::NoteOff:
            synth_.noteOff(ev.channel, ev.data1); break;
        case MidiEvent::Type::ProgramChange:
            synth_.programChange(ev.channel, ev.data1); break;
        case MidiEvent::Type::ControlChange:
            synth_.controlChange(ev.channel, ev.data1, ev.data2); break;
        case MidiEvent::Type::PitchBend:
            synth_.pitchBend(ev.channel, ev.data1); break;
        default: break;
        }
        ++cursor_;
    }

    synth_.render(out, frames, AudioOutput::SAMPLE_RATE);
    sampleClock_ = blockEnd;

    // Loop: restart when we reach the end.
    if (cursor_ >= timeline_.size() &&
        sampleClock_ >= (int64_t)(duration_ * AudioOutput::SAMPLE_RATE)) {
        synth_.reset();
        cursor_      = 0;
        sampleClock_ = 0;
    }
}

} // namespace mb
