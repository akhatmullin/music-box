#pragma once
#include <functional>
#include <stdexcept>
#include <string>

namespace mb {

struct AudioError : std::runtime_error {
    explicit AudioError(const std::string& m) : std::runtime_error(m) {}
};

// Thin PortAudio wrapper.
// The render callback is called from the audio thread — keep it lock-free.
class AudioOutput {
public:
    static constexpr int    SAMPLE_RATE  = 44100;
    static constexpr int    FRAMES_PER_BUFFER = 512;

    using RenderFn = std::function<void(float* stereo, int frames)>;

    explicit AudioOutput(RenderFn fn);
    ~AudioOutput();

    void start();
    void stop();

    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    // Impl is public so the PortAudio callback (a free function) can cast to it.
    struct Impl;

private:
    Impl* impl_;
};

} // namespace mb
