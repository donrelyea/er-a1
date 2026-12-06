#pragma once

#include "Patch.h"

#include <vector>

namespace era {

class Voice {
public:
    void prepare (double sampleRate);
    void reset();

    void noteOn (int note, float velocity, bool legato, bool glide, bool accent);
    void noteOff (int note);
    void allOff();
    void setSustain (bool down);

    // One sample. motionNorm is used only when sound.motion != 0 and motionActive.
    float render (const PartSound& sound, float bendSemis, float bpm, double ppq,
                  bool motionActive, float motionNorm);

    bool gateOpen() const noexcept { return ampGate; }
    float envelope() const noexcept { return eg; }
    int currentNote() const noexcept { return keys.current; }

private:
    float renderPair (const PartSound& sound, float semi, float osc2Semi);
    float filterSample (float x, float cutoffHz, float resonance);
    float effectSample (float x, const PartSound& sound, float bpm);

    double sr = 44100.0;
    MonoAssign keys;
    bool ampGate = false;
    bool havePitch = false;
    float pitchNow = 60.f;
    float pitchTarget = 60.f;
    float pitchTau = 0.f;
    float noteGain = 1.f;
    float accentGain = 1.f;
    float eg = 0.f;
    float blip = 0.f;
    float amp = 0.f;

    float osc1Phase = 0.f;
    float osc2Phase = 0.f;
    float deciPhase = 0.f;
    float deciHeld = 0.f;
    float lfoPhase = 0.f;
    float lfoLast = 0.f;
    float shValue = 0.f;
    uint32_t rng = 0x1234567u;

    float smCutoff = 68.f;
    float smRes = 18.f;
    float smEg = 48.f;
    float smDecay = 36.f;
    float smLevel = 78.f;
    float smBalance = 0.f;
    float smOsc2 = 0.f;
    float smPorta = 0.f;
    float smFxDepth = 0.f;
    float smFxTime = 28.f;
    float smModDepth = 0.f;

    float z1 = 0, z2 = 0, z3 = 0, z4 = 0;
    float dcIn = 0, dcOut = 0;

    std::vector<float> delay;
    std::vector<float> chorus;
    int delayWrite = 0;
    int chorusWrite = 0;
    float chorusPhase = 0.f;

    float nextRand();
};

} // namespace era
