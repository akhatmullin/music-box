#include "AudioOutput.h"
#include <portaudio.h>
#include <cstring>

namespace mb {

struct AudioOutput::Impl {
    PaStream* stream = nullptr;
    RenderFn  render;
};

static int paCallback(const void*, void* output,
                      unsigned long frameCount,
                      const PaStreamCallbackTimeInfo*,
                      PaStreamCallbackFlags,
                      void* userData) {
    auto* impl = static_cast<AudioOutput::Impl*>(userData);
    float* out = static_cast<float*>(output);
    std::memset(out, 0, sizeof(float) * frameCount * 2);
    impl->render(out, (int)frameCount);
    return paContinue;
}

AudioOutput::AudioOutput(RenderFn fn) : impl_(new Impl{nullptr, std::move(fn)}) {
    PaError err = Pa_Initialize();
    if (err != paNoError)
        throw AudioError(std::string("PortAudio init failed: ") + Pa_GetErrorText(err));

    err = Pa_OpenDefaultStream(
        &impl_->stream,
        0, 2,                         // no input, stereo output
        paFloat32,
        SAMPLE_RATE,
        FRAMES_PER_BUFFER,
        paCallback,
        impl_
    );
    if (err != paNoError) {
        Pa_Terminate();
        throw AudioError(std::string("Pa_OpenDefaultStream failed: ") + Pa_GetErrorText(err));
    }
}

AudioOutput::~AudioOutput() {
    if (impl_->stream) {
        Pa_StopStream(impl_->stream);
        Pa_CloseStream(impl_->stream);
    }
    Pa_Terminate();
    delete impl_;
}

void AudioOutput::start() {
    PaError err = Pa_StartStream(impl_->stream);
    if (err != paNoError)
        throw AudioError(std::string("Pa_StartStream failed: ") + Pa_GetErrorText(err));
}

void AudioOutput::stop() {
    Pa_StopStream(impl_->stream);
}

} // namespace mb
