#pragma once
#include "FMSynth.h"

namespace mb {

// Return the FM patch for a General MIDI program number (0-127).
FMPatch gmPatch(int program);

} // namespace mb
