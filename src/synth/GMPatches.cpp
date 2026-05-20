#include "GMPatches.h"

// 2-operator FM patch definitions for all 128 General MIDI programs.
//
// Anatomy:
//   mod  — modulator operator (shapes the timbre via phase modulation)
//   car  — carrier operator   (produces the audible output)
//   modIndex — peak phase deviation in radians; higher = richer/brighter spectrum
//   lfoRate  — vibrato speed in Hz (0 = off)
//   lfoDepth — vibrato depth in semitones
//
// Tuning reference (Bessel spectrum):
//   modIndex ≈ 0   → near-sine (flute, pad)
//   modIndex ≈ 1   → one strong sideband (soft string)
//   modIndex ≈ 3   → rich, trumpet-like
//   modIndex ≈ 5   → buzzy bass / synth lead
//   modIndex ≈ 10  → metallic / bell

namespace mb {

static FMPatch makePatch(
    double modRatio, double modLevel, double modA, double modD, double modS, double modR,
    double carRatio, double carLevel, double carA, double carD, double carS, double carR,
    double modIdx, double lfoHz = 0.0, double lfoDepth = 0.0)
{
    FMPatch p;
    p.mod.freqRatio = modRatio;  p.mod.level = modLevel;
    p.mod.env = {modA, modD, modS, modR};
    p.car.freqRatio = carRatio;  p.car.level = carLevel;
    p.car.env = {carA, carD, carS, carR};
    p.modIndex  = modIdx;
    p.lfoRate   = lfoHz;
    p.lfoDepth  = lfoDepth;
    return p;
}

// Shared named patches
static const FMPatch kPiano   = makePatch(14.0, 0.60, 0.001, 0.6,  0.00, 0.8,   1.0, 1.0, 0.001, 2.0,  0.00, 0.8,   2.5);
static const FMPatch kBells   = makePatch(14.0, 0.90, 0.001, 0.3,  0.00, 0.6,   1.0, 1.0, 0.001, 1.8,  0.00, 2.0,   8.0);
static const FMPatch kOrgan   = makePatch( 2.0, 1.00, 0.002, 0.002,1.00, 0.02,  1.0, 1.0, 0.002, 0.002,1.00, 0.02,  1.2);
static const FMPatch kGuitar  = makePatch( 1.0, 0.80, 0.001, 0.35, 0.05, 0.4,   1.0, 1.0, 0.001, 0.8,  0.10, 0.5,   3.5);
static const FMPatch kBass    = makePatch( 1.0, 1.00, 0.002, 0.25, 0.05, 0.08,  1.0, 1.0, 0.002, 0.18, 0.50, 0.10,  5.5);
static const FMPatch kStrings = makePatch( 1.0, 0.60, 0.08,  0.10, 0.80, 0.25,  1.0, 1.0, 0.08,  0.10, 0.85, 0.30,  1.0,  5.5, 0.12);
static const FMPatch kChoir   = makePatch( 1.0, 0.45, 0.15,  0.10, 0.70, 0.35,  1.0, 1.0, 0.12,  0.10, 0.80, 0.40,  0.8,  4.5, 0.08);
static const FMPatch kBrass   = makePatch( 1.0, 0.85, 0.008, 0.05, 0.90, 0.06,  1.0, 1.0, 0.012, 0.05, 0.90, 0.07,  3.8);
static const FMPatch kReed    = makePatch( 1.0, 0.80, 0.02,  0.08, 0.80, 0.10,  1.0, 1.0, 0.02,  0.08, 0.85, 0.10,  2.5);
static const FMPatch kFlute   = makePatch( 1.0, 0.30, 0.05,  0.05, 0.70, 0.18,  1.0, 1.0, 0.05,  0.05, 0.80, 0.20,  0.7,  6.0, 0.18);
static const FMPatch kLead    = makePatch( 1.0, 0.80, 0.005, 0.08, 0.85, 0.08,  1.0, 1.0, 0.005, 0.08, 0.90, 0.08,  4.5);
static const FMPatch kPad     = makePatch( 0.5, 0.55, 0.30,  0.20, 0.70, 0.50,  1.0, 1.0, 0.25,  0.20, 0.80, 0.60,  1.5,  3.5, 0.06);
static const FMPatch kEthnic  = makePatch( 1.0, 0.70, 0.001, 0.4,  0.10, 0.5,   1.0, 1.0, 0.001, 1.0,  0.10, 0.6,   4.0);
static const FMPatch kPerc    = makePatch(14.0, 0.80, 0.001, 0.15, 0.00, 0.3,   1.0, 1.0, 0.001, 0.4,  0.00, 0.5,   6.0);
static const FMPatch kSFX     = makePatch( 2.0, 0.60, 0.03,  0.10, 0.50, 0.20,  1.0, 1.0, 0.03,  0.10, 0.60, 0.25,  2.0);

FMPatch gmPatch(int program) {
    // clamp to 0-127
    if (program < 0) program = 0;
    if (program > 127) program = 127;

    if (program <   8) return kPiano;    // 0-7   Acoustic / Electric Piano
    if (program <  16) return kBells;    // 8-15  Chromatic Percussion
    if (program <  24) return kOrgan;    // 16-23 Organ
    if (program <  32) return kGuitar;   // 24-31 Guitar
    if (program <  40) return kBass;     // 32-39 Bass
    if (program <  48) return kStrings;  // 40-47 Strings
    if (program <  56) return kChoir;    // 48-55 Ensemble / Choir
    if (program <  64) return kBrass;    // 56-63 Brass
    if (program <  72) return kReed;     // 64-71 Reed / Woodwind
    if (program <  80) return kFlute;    // 72-79 Pipe / Flute
    if (program <  88) return kLead;     // 80-87 Synth Lead
    if (program <  96) return kPad;      // 88-95 Synth Pad
    if (program < 104) return kSFX;      // 96-103 Synth FX
    if (program < 112) return kEthnic;   // 104-111 Ethnic
    if (program < 120) return kPerc;     // 112-119 Percussive
    return kSFX;                         // 120-127 Sound Effects
}

} // namespace mb
