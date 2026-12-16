#include "AudioOutput.h"
#include <portaudio.h>
#include <algorithm>
#include <cstring>
#include <vector>

namespace mb {

struct AudioOutput::Impl {
    PaStream*          stream   = nullptr;
    RenderFn           render;
    int                channels = 2;   // device channel count actually opened (1 or 2)
    std::vector<float> scratch;        // stereo scratch for mono devices (preallocated)
};

static int paCallback(const void*, void* output,
                      unsigned long frameCount,
                      const PaStreamCallbackTimeInfo*,
                      PaStreamCallbackFlags,
                      void* userData) {
    auto* impl = static_cast<AudioOutput::Impl*>(userData);
    float* out = static_cast<float*>(output);

    if (impl->channels == 2) {
        std::memset(out, 0, sizeof(float) * frameCount * 2);
        impl->render(out, (int)frameCount);
        return paContinue;
    }

    // Mono device (e.g. a Bluetooth speaker in hands-free mode):
    // render stereo into the scratch buffer in chunks, then downmix.
    const unsigned long chunkMax = impl->scratch.size() / 2;
    unsigned long done = 0;
    while (done < frameCount) {
        unsigned long n = std::min(chunkMax, frameCount - done);
        float* s = impl->scratch.data();
        std::memset(s, 0, sizeof(float) * n * 2);
        impl->render(s, (int)n);
        for (unsigned long i = 0; i < n; ++i)
            out[done + i] = 0.5f * (s[2 * i] + s[2 * i + 1]);
        done += n;
    }
    return paContinue;
}

AudioOutput::AudioOutput(RenderFn fn) : impl_(new Impl{}) {
    impl_->render = std::move(fn);

    PaError err = Pa_Initialize();
    if (err != paNoError) {
        delete impl_;
        throw AudioError(std::string("PortAudio init failed: ") + Pa_GetErrorText(err));
    }

    auto fail = [this](const std::string& msg) {
        Pa_Terminate();
        delete impl_;
        throw AudioError(msg);
    };

    PaDeviceIndex dev = Pa_GetDefaultOutputDevice();
    const PaDeviceInfo* info = (dev == paNoDevice) ? nullptr : Pa_GetDeviceInfo(dev);
    if (!info || info->maxOutputChannels < 1)
        fail("No audio output device available - connect speakers or headphones "
             "and select an output in your system sound settings.");

    impl_->channels = std::min(2, info->maxOutputChannels);
    impl_->scratch.assign(FRAMES_PER_BUFFER * 2, 0.0f);

    PaStreamParameters params{};
    params.device                    = dev;
    params.channelCount              = impl_->channels;
    params.sampleFormat              = paFloat32;
    params.suggestedLatency          = info->defaultLowOutputLatency;
    params.hostApiSpecificStreamInfo = nullptr;

    err = Pa_OpenStream(&impl_->stream, nullptr, &params,
                        SAMPLE_RATE, FRAMES_PER_BUFFER, paNoFlag,
                        paCallback, impl_);
    if (err != paNoError)
        fail(std::string("Cannot open audio output \"") + info->name + "\": " +
             Pa_GetErrorText(err));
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
