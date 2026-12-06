#pragma once

#include "Synth/Patch.h"

#include <cstdint>
#include <string>
#include <vector>

namespace era {

struct MidiNote {
    int channel = 0;
    int pitch = 60;
    int velocity = 96;
    double startBeats = 0;
    double lengthBeats = 0.25;
};

std::vector<MidiNote> sequenceNotes (const PartSeq& seq, int nSteps, float swing, int channel);
std::vector<uint8_t> writeMidi (const std::vector<MidiNote>& notes, float bpm, const std::string& name);
std::vector<uint8_t> exportPatternMidi (const PartSeq& a, const PartSeq& b, int which, int bars, float swing, float bpm);

} // namespace era
