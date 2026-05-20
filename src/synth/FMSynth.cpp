#include "FMSynth.h"
#include "GMPatches.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mb {

static constexpr double kTwoPi = 2.0 * M_PI;

// ---------------------------------------------------------------------------
// Voice
// ---------------------------------------------------------------------------

void Voice::noteOn(int ch, int n, int vel, const FMPatch& p, double sampleRate) {
    (void)sampleRate;
    patch    = p;
    channel  = ch;
    note     = n;
    velocity = vel / 127.0;
    active   = true;
    lfoPhase = 0.0;
    noteFreq = 440.0 * std::pow(2.0, (n - 69) / 12.0);

    patch.mod.reset();
    patch.car.reset();
    patch.mod.env.noteOn();
    patch.car.env.noteOn();
}

void Voice::noteOff() {
    patch.mod.env.noteOff();
    patch.car.env.noteOff();
}

bool Voice::isDone() const {
    return !active || (patch.car.env.isDone() && patch.mod.env.isDone());
}

double Voice::tick(double dt) {
    // Advance LFO and compute vibrato pitch multiplier.
    double pitchMult = pitchBend;
    if (patch.lfoRate > 0.0) {
        lfoPhase = std::fmod(lfoPhase + patch.lfoRate * dt, 1.0);
        double lfo = std::sin(kTwoPi * lfoPhase);
        pitchMult *= std::pow(2.0, lfo * patch.lfoDepth / 12.0);
    }

    // Modulator.
    double modFreq = noteFreq * patch.mod.freqRatio * pitchMult;
    double modEnv  = patch.mod.env.tick(dt);
    patch.mod.phase = std::fmod(patch.mod.phase + modFreq * dt, 1.0);
    double modOut  = patch.mod.level * modEnv * std::sin(kTwoPi * patch.mod.phase);

    // Carrier.
    double carFreq = noteFreq * patch.car.freqRatio * pitchMult;
    double carEnv  = patch.car.env.tick(dt);
    patch.car.phase = std::fmod(patch.car.phase + carFreq * dt, 1.0);
    double carOut  = patch.car.level * carEnv *
                     std::sin(kTwoPi * patch.car.phase + patch.modIndex * modOut);

    return carOut * velocity;
}

// ---------------------------------------------------------------------------
// FMSynth
// ---------------------------------------------------------------------------

FMSynth::FMSynth() {
    reset();
}

void FMSynth::reset() {
    for (auto& v : voices_) { v.active = false; v.channel = -1; v.note = -1; }
    for (int i = 0; i < NUM_CHANNELS; ++i) {
        program_[i] = 0;
        volume_ [i] = 1.0;
        pan_    [i] = 0.0;
        bend_   [i] = 1.0;
    }
}

Voice* FMSynth::findVoice(int ch, int note) {
    for (auto& v : voices_)
        if (v.active && v.channel == ch && v.note == note)
            return &v;
    return nullptr;
}

Voice* FMSynth::allocVoice(int ch, int note) {
    // Never retrigger an existing voice — let the old instance tail out naturally
    // so there is no instantaneous amplitude discontinuity (click).
    for (auto& v : voices_)
        if (!v.active || v.isDone()) return &v;
    // Steal: pick the voice furthest into its release.
    Voice* steal = &voices_[0];
    for (auto& v : voices_)
        if (v.patch.car.env.level < steal->patch.car.env.level)
            steal = &v;
    return steal;
}

void FMSynth::noteOn(int ch, int note, int vel) {
    if (ch == 9) return; // skip drums for now
    Voice* v = allocVoice(ch, note);
    FMPatch p = gmPatch(program_[ch]);
    v->pitchBend = bend_[ch];
    v->noteOn(ch, note, vel, p, 44100.0);
}

void FMSynth::noteOff(int ch, int note) {
    // Release every active voice for this ch+note (there may be more than one
    // if the same note was retriggered before the previous instance finished).
    for (auto& v : voices_)
        if (v.active && v.channel == ch && v.note == note)
            v.noteOff();
}

void FMSynth::programChange(int ch, int prog) {
    program_[ch] = prog & 0x7F;
}

void FMSynth::controlChange(int ch, int cc, int val) {
    if (cc == 7)  volume_[ch] = val / 127.0;
    if (cc == 10) pan_[ch]    = (val - 64) / 63.0;
    if (cc == 120 || cc == 123) allNotesOff(ch);
}

void FMSynth::pitchBend(int ch, int bend14) {
    // ±2 semitones standard range
    double semitones = (bend14 - 8192) / 8192.0 * 2.0;
    bend_[ch] = std::pow(2.0, semitones / 12.0);
    for (auto& v : voices_)
        if (v.active && v.channel == ch)
            v.pitchBend = bend_[ch];
}

void FMSynth::allNotesOff(int ch) {
    for (auto& v : voices_)
        if (v.active && v.channel == ch)
            v.noteOff();
}

void FMSynth::render(float* out, int frameCount, double sampleRate) {
    const double dt = 1.0 / sampleRate;

    // Fixed per-voice scale: avoids gain jumps between buffers that caused clicks.
    // Chosen so 6-10 voices at typical amplitudes sum to ~1.0 before the limiter.
    static constexpr double kVoiceScale = 0.25;

    std::memset(out, 0, sizeof(float) * (size_t)frameCount * 2);

    for (auto& v : voices_) {
        if (!v.active) continue;
        if (v.isDone()) { v.active = false; continue; }

        // Channel volume (CC7) now scales the carrier output, not the modulator.
        double scale = volume_[v.channel] * kVoiceScale;
        double panL  = 1.0 - std::max(0.0, pan_[v.channel]);
        double panR  = 1.0 + std::min(0.0, pan_[v.channel]);

        for (int i = 0; i < frameCount; ++i) {
            double s        = v.tick(dt) * scale;
            out[i * 2]     += (float)(s * panL);
            out[i * 2 + 1] += (float)(s * panR);
        }

        if (v.isDone()) v.active = false;
    }

    // Soft-knee limiter (tanh): transparent for small signals, prevents hard
    // clipping and eliminates the distortion spikes that read as clicks.
    for (int i = 0; i < frameCount * 2; ++i)
        out[i] = (float)std::tanh(out[i]);
}

} // namespace mb
