#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mb {

// ---------------------------------------------------------------------------
// ADSR envelope
// ---------------------------------------------------------------------------

struct Envelope {
    double attack  = 0.01;
    double decay   = 0.05;
    double sustain = 0.8;
    double release = 0.1;

    enum class Stage { Off, Attack, Decay, Sustain, Release } stage = Stage::Off;
    double level      = 0.0;
    double releaseFrom = 0.0;

    void noteOn()  { stage = Stage::Attack; }
    void noteOff() { releaseFrom = level; stage = Stage::Release; }
    bool isDone()  const { return stage == Stage::Off; }

    double tick(double dt) {
        switch (stage) {
        case Stage::Attack:
            level += dt / std::max(attack, 1e-6);
            if (level >= 1.0) { level = 1.0; stage = Stage::Decay; }
            break;
        case Stage::Decay:
            level -= dt * (1.0 - sustain) / std::max(decay, 1e-6);
            if (level <= sustain) { level = sustain; stage = Stage::Sustain; }
            break;
        case Stage::Sustain:
            level = sustain;
            break;
        case Stage::Release:
            level -= dt * releaseFrom / std::max(release, 1e-6);
            if (level <= 0.0) { level = 0.0; stage = Stage::Off; }
            break;
        case Stage::Off:
            level = 0.0;
            break;
        }
        return level;
    }
};

// ---------------------------------------------------------------------------
// One FM operator (oscillator + envelope)
// ---------------------------------------------------------------------------

struct Operator {
    double freqRatio = 1.0;   // multiplier applied to the voice's note frequency
    double level     = 1.0;   // output amplitude scale
    Envelope env;
    double phase = 0.0;

    void reset() { phase = 0.0; env.stage = Envelope::Stage::Off; env.level = 0.0; }
};

// ---------------------------------------------------------------------------
// Instrument patch: 2-operator FM (modulator → carrier)
// ---------------------------------------------------------------------------

struct FMPatch {
    Operator mod, car;
    double modIndex = 2.0;   // peak phase deviation in radians
    double lfoRate  = 0.0;   // vibrato LFO frequency in Hz (0 = off)
    double lfoDepth = 0.0;   // vibrato depth as fraction of semitone (cents / 100)
};

// ---------------------------------------------------------------------------
// Polyphonic voice
// ---------------------------------------------------------------------------

struct Voice {
    FMPatch patch;
    double  noteFreq  = 440.0;
    double  velocity  = 1.0;
    double  pitchBend = 1.0;   // frequency multiplier from pitch bend
    double  modWheel  = 0.0;   // CC1 0-1: extra vibrato depth
    int     channel   = -1;
    int     note      = -1;
    bool    active    = false;
    double  lfoPhase  = 0.0;

    void noteOn(int ch, int n, int vel, const FMPatch& p, double sampleRate);
    void noteOff();
    bool isDone() const;
    double tick(double dt);   // renders one sample, returns amplitude
};

// ---------------------------------------------------------------------------
// FM synthesizer: 24-voice polyphonic GM synth
// ---------------------------------------------------------------------------

class FMSynth {
public:
    static constexpr int MAX_VOICES  = 24;
    static constexpr int NUM_CHANNELS = 16;

    FMSynth();

    // MIDI event handlers (call from player thread — not from audio callback)
    void noteOn        (int ch, int note, int vel);
    void noteOff       (int ch, int note);
    void programChange (int ch, int program);
    void controlChange (int ch, int cc, int val);
    void pitchBend     (int ch, int bend14);  // 0-16383, centre=8192
    void allNotesOff   (int ch);
    void reset();

    // Render frameCount stereo pairs into out[] (interleaved L,R,L,R,...).
    void render(float* out, int frameCount, double sampleRate);

private:
    Voice  voices_[MAX_VOICES];
    int    program_   [NUM_CHANNELS];
    double volume_    [NUM_CHANNELS];   // CC7  channel volume   0-1
    double expression_[NUM_CHANNELS];   // CC11 expression       0-1
    double pan_       [NUM_CHANNELS];   // -1 left … +1 right
    double modWheel_  [NUM_CHANNELS];   // CC1  mod wheel         0-1
    double bend_      [NUM_CHANNELS];   // pitch-bend multiplier
    double bendRange_ [NUM_CHANNELS];   // pitch-bend range in semitones (RPN 0,0)
    int    rpnMsb_    [NUM_CHANNELS];   // selected RPN, 0x7F = none
    int    rpnLsb_    [NUM_CHANNELS];

    // Adaptive-loudness (upward compressor) state, persists across blocks.
    double agcEnv_  = 0.0;   // signal-level detector (linear amplitude)
    double agcGain_ = 1.0;   // smoothed makeup gain currently applied

    Voice* allocVoice(int ch, int note);
    Voice* findVoice (int ch, int note);
    void   applyBend (int ch);
};

} // namespace mb
