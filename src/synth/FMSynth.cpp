#include "FMSynth.h"
#include "GMPatches.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mb {

// Spelled out: M_PI is not standard C++ (MSVC only defines it with _USE_MATH_DEFINES).
static constexpr double kTwoPi = 6.283185307179586476925286766559;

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
    // Advance LFO and compute vibrato pitch multiplier. Vibrato comes from the
    // patch's intrinsic LFO (strings/flute) plus any mod-wheel (CC1) the player
    // is holding, which adds up to a semitone of depth at a default 5 Hz rate.
    double vibRate  = patch.lfoRate;
    double vibDepth = patch.lfoDepth;
    if (modWheel > 0.0) {
        if (vibRate <= 0.0) vibRate = 5.0;
        vibDepth += modWheel;
    }

    double pitchMult = pitchBend;
    if (vibRate > 0.0 && vibDepth > 0.0) {
        lfoPhase = std::fmod(lfoPhase + vibRate * dt, 1.0);
        double lfo = std::sin(kTwoPi * lfoPhase);
        pitchMult *= std::pow(2.0, lfo * vibDepth / 12.0);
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
        program_   [i] = 0;
        volume_    [i] = 1.0;
        expression_[i] = 1.0;
        pan_       [i] = 0.0;
        modWheel_  [i] = 0.0;
        bend_      [i] = 1.0;
        bendRange_ [i] = 2.0;   // GM default ±2 semitones
        rpnMsb_    [i] = 0x7F;  // no RPN selected
        rpnLsb_    [i] = 0x7F;
    }
    agcEnv_  = 0.0;
    agcGain_ = 1.0;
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
    v->modWheel  = modWheel_[ch];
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
    switch (cc) {
    case 1:   // Mod wheel → vibrato depth (in semitones; full wheel ≈ 1 semitone)
        modWheel_[ch] = val / 127.0;
        for (auto& v : voices_)
            if (v.active && v.channel == ch)
                v.modWheel = modWheel_[ch];
        break;
    case 7:   volume_[ch]     = val / 127.0;         break;  // channel volume
    case 11:  expression_[ch] = val / 127.0;         break;  // expression
    case 10:  pan_[ch]        = (val - 64) / 63.0;   break;  // pan

    // --- Registered Parameter Number: only RPN (0,0) pitch-bend range is used ---
    case 101: rpnMsb_[ch] = val; break;              // RPN MSB
    case 100: rpnLsb_[ch] = val; break;              // RPN LSB
    case 6:                                          // Data Entry MSB → semitones
        if (rpnMsb_[ch] == 0 && rpnLsb_[ch] == 0)
            bendRange_[ch] = val + std::fmod(bendRange_[ch], 1.0);
        break;
    case 38:                                         // Data Entry LSB → cents
        if (rpnMsb_[ch] == 0 && rpnLsb_[ch] == 0)
            bendRange_[ch] = std::floor(bendRange_[ch]) + val / 100.0;
        break;

    case 120: case 123: allNotesOff(ch); break;      // all sound / notes off
    default: break;
    }
}

void FMSynth::pitchBend(int ch, int bend14) {
    double semitones = (bend14 - 8192) / 8192.0 * bendRange_[ch];
    bend_[ch] = std::pow(2.0, semitones / 12.0);
    applyBend(ch);
}

void FMSynth::applyBend(int ch) {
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

        // Loudness = channel volume (CC7) × expression (CC11). Expression carries
        // the per-phrase dynamics (crescendos/swells) in orchestral tracks.
        double scale = volume_[v.channel] * expression_[v.channel] * kVoiceScale;
        double panL  = 1.0 - std::max(0.0, pan_[v.channel]);
        double panR  = 1.0 + std::min(0.0, pan_[v.channel]);

        for (int i = 0; i < frameCount; ++i) {
            double s        = v.tick(dt) * scale;
            out[i * 2]     += (float)(s * panL);
            out[i * 2 + 1] += (float)(s * panR);
        }

        if (v.isDone()) v.active = false;
    }

    // -----------------------------------------------------------------------
    // Adaptive loudness — upward compressor.
    //
    // Quiet passages (a pianissimo intro, a lone sustained pad) can sit 10+ dB
    // below the loud sections and effectively vanish on small speakers. This
    // stage applies *makeup gain only below a threshold*: anything already loud
    // passes through untouched, so accents and crescendos keep their full
    // dynamic range, while soft material is lifted toward audibility.
    //
    //   gain = (threshold / level) ^ (1 - 1/ratio)   for level < threshold
    //   gain = 1                                       otherwise
    //
    // Detection rides a fast-attack / slow-release envelope so the gain reacts
    // promptly to a swell but does not chatter; the gain itself moves slowly
    // (faster down than up) so it glides over the silence between notes instead
    // of pumping each one back up.
    constexpr double kThreshold = 0.20;          // ≈ -14 dBFS: above → untouched
    constexpr double kRatio     = 3.0;           // upward-compression ratio
    constexpr double kMaxGain   = 4.0;           // +12 dB makeup ceiling
    const double kGainExp = 1.0 - 1.0 / kRatio;  // = 0.667

    const double envAtk = 1.0 - std::exp(-1.0 / (0.005 * sampleRate)); // 5 ms
    const double envRel = 1.0 - std::exp(-1.0 / (0.150 * sampleRate)); // 150 ms
    const double gainDn = 1.0 - std::exp(-1.0 / (0.080 * sampleRate)); // 80 ms
    const double gainUp = 1.0 - std::exp(-1.0 / (0.400 * sampleRate)); // 400 ms

    for (int i = 0; i < frameCount; ++i) {
        double l = out[i * 2], r = out[i * 2 + 1];

        double m = std::max(std::fabs(l), std::fabs(r));
        agcEnv_ += (m > agcEnv_ ? envAtk : envRel) * (m - agcEnv_);

        double desired = 1.0;
        if (agcEnv_ > 1e-5 && agcEnv_ < kThreshold)
            desired = std::min(kMaxGain, std::pow(kThreshold / agcEnv_, kGainExp));
        agcGain_ += (desired < agcGain_ ? gainDn : gainUp) * (desired - agcGain_);

        out[i * 2]     = (float)(l * agcGain_);
        out[i * 2 + 1] = (float)(r * agcGain_);
    }

    // Soft-knee limiter (tanh): transparent for small signals, prevents hard
    // clipping and eliminates the distortion spikes that read as clicks.
    for (int i = 0; i < frameCount * 2; ++i)
        out[i] = (float)std::tanh(out[i]);
}

} // namespace mb
