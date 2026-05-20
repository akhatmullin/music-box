#pragma once
#include "audio/AudioOutput.h"
#include "midi/MidiFile.h"
#include "synth/FMSynth.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mb {

// Plays a MIDI file through the FM synthesizer in real time.
// Thread model:
//   • Main thread calls play() / stop() / seek*()
//   • PortAudio audio thread calls the render callback
//   • A std::mutex guards synth_ and cursor_.
class MidiPlayer {
public:
    MidiPlayer();
    ~MidiPlayer();

    void play(const std::string& midiPath);
    void stop();
    void togglePause();

    bool isPlaying()  const { return playing_.load(); }
    bool isPaused()   const { return paused_.load();  }

    // Position in seconds (approximate — based on samples rendered).
    double positionSeconds() const;
    double durationSeconds() const;

    MidiPlayer(const MidiPlayer&) = delete;
    MidiPlayer& operator=(const MidiPlayer&) = delete;

private:
    struct TimedEvent {
        int64_t samplePos;
        MidiEvent event;
    };

    void buildTimeline(const MidiFile& mf);
    void renderCallback(float* out, int frames);

    std::unique_ptr<AudioOutput> audio_;
    FMSynth   synth_;
    std::mutex synthMutex_;

    std::vector<TimedEvent> timeline_;
    size_t   cursor_     = 0;
    int64_t  sampleClock_= 0;
    double   duration_   = 0.0;

    std::atomic<bool> playing_{false};
    std::atomic<bool> paused_ {false};
};

} // namespace mb
