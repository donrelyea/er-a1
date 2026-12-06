#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace era {

constexpr int kMaxSteps = 64;
constexpr int kBarsMax = 4;

enum class PlayMode { Midi = 0, Sequencer = 1, Both = 2 };
enum class MidiRoute { Layer = 0, Split = 1 };

constexpr int kDefaultPlayMode = 0;
constexpr int kDefaultRoute = 0;
constexpr int kDefaultLayerChannel = 0; // 0 = every channel

inline bool midiNotesEnabled (int playMode) noexcept
{
    return playMode != static_cast<int> (PlayMode::Sequencer);
}

inline bool sequencerEnabled (int playMode) noexcept
{
    return playMode != static_cast<int> (PlayMode::Midi);
}

struct Step {
    int pitch = 60;
    float gate = 0.8f;
    bool on = false;
    bool accent = false;
    bool glide = false;
};

struct PartSound {
    float portamento = 0.f;
    float balance = 0.f;
    float osc2Pitch = 0.f;
    int wave1 = 0;
    int wave2 = 0;
    int oscMod = 0;
    float cutoff = 68.f;
    float resonance = 18.f;
    float egInt = 48.f;
    float decay = 36.f;
    bool distortion = false;
    float level = 78.f;
    float velocity = 0.f;
    float pan = 0.f;
    int effect = 0;
    float fxDepth = 0.f;
    float fxTime = 28.f;
    int modType = 0;
    int modDest = 0;
    float modSpeed = 30.f;
    float modDepth = 0.f;
    bool modSync = false;
    int motion = 0;
    int motionTarget = 0;
};

struct PartSeq {
    Step steps[kMaxSteps] {};
    float motion[kMaxSteps] {};
};

struct Patch {
    const char* name = "Init";
    PartSound sound[2] {};
    PartSeq seq[2] {};
    int lengthBars = 1;
    float swing = 50.f;
    float tempo = 120.f;
};

struct RouteHit {
    bool part1 = false;
    bool part2 = false;
};

inline RouteHit routeChannel (int route, int layerChannel, int channel) noexcept
{
    if (channel < 1 || channel > 16)
        return {};
    if (route == static_cast<int> (MidiRoute::Split))
        return { channel == 1, channel == 2 };
    const bool match = layerChannel <= 0 || layerChannel == channel;
    return { match, match };
}

inline double wrapPositive (double value, double period) noexcept
{
    if (period <= 0.0)
        return 0.0;
    double y = std::fmod (value, period);
    if (y < 0.0)
        y += period;
    return y;
}

// Even 16ths stay put. Odd 16ths move later as swing rises from 50 to 75.
// A pair is one eighth note (0.5 quarter). At 66 the second 16th lands on a triplet.
inline double stepStartQuarters (int step, float swing) noexcept
{
    if (step < 0)
        step = 0;
    const int pair = step / 2;
    const double sw = std::clamp (swing, 50.f, 75.f) / 100.0;
    if ((step & 1) == 0)
        return pair * 0.5;
    return pair * 0.5 + 0.5 * sw;
}

inline int stepAtQuarters (double posQ, float swing, int nSteps) noexcept
{
    if (nSteps <= 0)
        return 0;
    const double sw = std::clamp (swing, 50.f, 75.f) / 100.0;
    const int pairIndex = static_cast<int> (std::floor (posQ / 0.5));
    const double within = posQ - pairIndex * 0.5;
    int step = pairIndex * 2;
    if (within + 1.0e-9 >= 0.5 * sw)
        ++step;
    if (step < 0)
        step = 0;
    if (step >= nSteps)
        step = nSteps - 1;
    return step;
}

inline int patternSteps (int bars) noexcept
{
    return std::clamp (bars, 1, kBarsMax) * 16;
}

inline double patternQuarters (int bars) noexcept
{
    return std::clamp (bars, 1, kBarsMax) * 4.0;
}

struct MonoResult {
    int note = -1;
    bool gate = false;
    bool legato = false;
    bool changed = false;
};

// Last-note monophonic assigner with per-note counts so the sequencer and
// incoming MIDI can share one voice without cutting each other short.
struct MonoAssign {
    int count[128] {};
    int recent[16] {};
    int nRecent = 0;
    bool sustain = false;
    bool gate = false;
    int current = -1;

    void clear() noexcept { *this = {}; }

    int voices() const noexcept
    {
        int total = 0;
        for (int i = 0; i < nRecent; ++i)
            total += count[recent[i]];
        return total;
    }

    void remember (int note) noexcept
    {
        for (int i = 0; i < nRecent; ++i)
        {
            if (recent[i] != note)
                continue;
            for (int j = i; j < nRecent - 1; ++j)
                recent[j] = recent[j + 1];
            recent[nRecent - 1] = note;
            return;
        }
        if (nRecent < 16)
            recent[nRecent++] = note;
        else
        {
            for (int j = 0; j < 15; ++j)
                recent[j] = recent[j + 1];
            recent[15] = note;
        }
    }

    void forget (int note) noexcept
    {
        for (int i = 0; i < nRecent; ++i)
        {
            if (recent[i] != note)
                continue;
            for (int j = i; j < nRecent - 1; ++j)
                recent[j] = recent[j + 1];
            --nRecent;
            return;
        }
    }

    MonoResult noteOn (int note) noexcept
    {
        MonoResult r;
        if (note < 0 || note > 127)
        {
            r.note = current;
            r.gate = gate;
            return r;
        }
        const bool legato = gate && voices() > 0;
        if (count[note] < 8)
            ++count[note];
        remember (note);
        current = note;
        gate = true;
        r.note = note;
        r.gate = true;
        r.legato = legato;
        r.changed = true;
        return r;
    }

    MonoResult noteOff (int note) noexcept
    {
        MonoResult r;
        if (note < 0 || note > 127)
        {
            r.note = current;
            r.gate = gate;
            return r;
        }
        if (count[note] > 0)
            --count[note];
        if (count[note] == 0)
            forget (note);

        if (nRecent == 0)
        {
            if (sustain)
            {
                r.note = current;
                r.gate = true;
                return r;
            }
            gate = false;
            r.note = -1;
            r.gate = false;
            r.changed = true;
            return r;
        }

        const int fallback = recent[nRecent - 1];
        if (fallback != current)
        {
            current = fallback;
            gate = true;
            r.note = current;
            r.gate = true;
            r.legato = true;
            r.changed = true;
            return r;
        }
        r.note = current;
        r.gate = true;
        return r;
    }

    MonoResult setSustain (bool down) noexcept
    {
        MonoResult r;
        r.note = current;
        r.gate = gate;
        if (down)
        {
            sustain = true;
            return r;
        }
        if (! sustain)
            return r;
        sustain = false;
        if (nRecent == 0 && gate)
        {
            gate = false;
            r.note = -1;
            r.gate = false;
            r.changed = true;
        }
        return r;
    }
};

inline void applyMotionValue (PartSound& sound, int target, float norm) noexcept
{
    norm = std::clamp (norm, 0.f, 1.f);
    switch (target)
    {
        case 0: sound.cutoff = norm * 100.f; break;
        case 1: sound.resonance = norm * 100.f; break;
        case 2: sound.egInt = -100.f + norm * 200.f; break;
        case 3: sound.decay = norm * 100.f; break;
        case 4: sound.osc2Pitch = -12.f + norm * 60.f; break;
        case 5: sound.balance = norm * 100.f; break;
        case 6: sound.level = norm * 100.f; break;
        case 7: sound.fxDepth = norm * 100.f; break;
        case 8: sound.fxTime = norm * 100.f; break;
        case 9: sound.portamento = norm * 100.f; break;
        default: break;
    }
}

inline float motionAt (const float* values, int nSteps, int mode, int step, float frac, int holdStep) noexcept
{
    if (values == nullptr || nSteps <= 0)
        return 0.f;
    if (mode == 2)
    {
        const int i = std::clamp (holdStep, 0, nSteps - 1);
        return values[i];
    }
    const int i0 = std::clamp (step, 0, nSteps - 1);
    const int i1 = (i0 + 1) % nSteps;
    const float t = std::clamp (frac, 0.f, 1.f);
    return values[i0] + (values[i1] - values[i0]) * t;
}

std::string serializeSequence (const PartSeq& a, const PartSeq& b);
bool deserializeSequence (const std::string& text, PartSeq& a, PartSeq& b);

} // namespace era
