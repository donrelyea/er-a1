#include "Midi/MidiFileWriter.h"
#include "Synth/Presets.h"
#include "Synth/Voice.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>

namespace {

int fails = 0;

void expect (bool cond, const char* msg)
{
    if (! cond)
    {
        std::cerr << "FAIL " << msg << "\n";
        ++fails;
    }
}

void testRouting()
{
    using namespace era;
    expect (kDefaultPlayMode == 0, "default play mode is MIDI");
    expect (kDefaultRoute == 0, "default route is layer");
    expect (midiNotesEnabled (0) && ! sequencerEnabled (0), "MIDI mode");
    expect (! midiNotesEnabled (1) && sequencerEnabled (1), "sequencer mode");
    expect (midiNotesEnabled (2) && sequencerEnabled (2), "both mode");

    const auto layer = routeChannel (0, 0, 1);
    expect (layer.part1 && layer.part2, "layer all channels plays both parts");
    const auto layer2 = routeChannel (0, 0, 7);
    expect (layer2.part1 && layer2.part2, "layer ignores channel");
    const auto only2 = routeChannel (0, 2, 2);
    expect (only2.part1 && only2.part2, "layer on channel 2");
    const auto miss = routeChannel (0, 2, 1);
    expect (! miss.part1 && ! miss.part2, "layer channel filter");

    const auto split1 = routeChannel (1, 0, 1);
    const auto split2 = routeChannel (1, 0, 2);
    const auto split3 = routeChannel (1, 0, 3);
    expect (split1.part1 && ! split1.part2, "split ch1");
    expect (! split2.part1 && split2.part2, "split ch2");
    expect (! split3.part1 && ! split3.part2, "split other");
}

void testSwing()
{
    using namespace era;
    expect (stepAtQuarters (0.0, 50.f, 16) == 0, "step 0");
    expect (stepAtQuarters (0.24, 50.f, 16) == 0, "still step 0");
    expect (stepAtQuarters (0.25, 50.f, 16) == 1, "straight 16th");
    expect (stepAtQuarters (0.50, 50.f, 16) == 2, "step 2");
    expect (stepAtQuarters (0.30, 75.f, 16) == 0, "swing holds the even step");
    expect (stepAtQuarters (0.40, 75.f, 16) == 1, "swing releases the odd step");
    const double swung = stepStartQuarters (1, 66.f);
    expect (std::fabs (swung - 0.33) < 0.02, "66% swing is a triplet");
}

void testMono()
{
    using namespace era;
    MonoAssign keys;
    auto a = keys.noteOn (60);
    expect (a.gate && ! a.legato && a.note == 60, "first note retriggers");
    auto b = keys.noteOn (64);
    expect (b.legato && b.note == 64, "overlap is legato");
    auto c = keys.noteOff (64);
    expect (c.legato && c.note == 60 && c.gate, "release returns to the held note");
    auto d = keys.noteOff (60);
    expect (! d.gate, "last note off");

    MonoAssign sus;
    sus.noteOn (48);
    sus.setSustain (true);
    auto held = sus.noteOff (48);
    expect (held.gate, "sustain holds");
    auto up = sus.setSustain (false);
    expect (! up.gate, "sustain release");

    MonoAssign share;
    share.noteOn (60);
    share.noteOn (60);
    share.noteOff (60);
    expect (share.gate, "second holder keeps the note");
    share.noteOff (60);
    expect (! share.gate, "both holders released");
}

void testPresets()
{
    using namespace era;
    expect (patchCount() >= 17, "at least 16 factory sounds plus init");
    expect (std::string (patchAt (0).name) == "Init Stack", "init name");
    const auto& acid = patchAt (12);
    expect (std::string (acid.name) == "Acid Slide", "acid preset");
    expect (acid.sound[0].resonance > 70.f, "acid resonance");
    expect (acid.seq[0].steps[0].on && acid.seq[0].steps[0].pitch == 36, "acid starts on C2");
    expect (acid.seq[0].steps[3].glide, "acid glide step");
    bool any = false;
    for (int i = 0; i < patchCount(); ++i)
    {
        const auto& p = patchAt (i);
        for (int s = 0; s < patternSteps (p.lengthBars); ++s)
            any = any || p.seq[0].steps[s].on || p.seq[1].steps[s].on;
        expect (p.sound[0].level > 1.f && p.sound[1].level > 1.f, "both parts have level");
    }
    expect (any, "patterns contain notes");

    PartSeq a = patchAt (0).seq[0];
    PartSeq b = patchAt (0).seq[1];
    PartSeq ra, rb;
    const auto text = serializeSequence (a, b);
    expect (deserializeSequence (text, ra, rb), "sequence roundtrip");
    expect (ra.steps[0].pitch == a.steps[0].pitch && ra.steps[0].on, "pitch restored");
    expect (! deserializeSequence ("nope", ra, rb), "bad sequence rejected");
}

void testMidi()
{
    using namespace era;
    const auto& acid = patchAt (12);
    const auto bytes = exportPatternMidi (acid.seq[0], acid.seq[1], 2, acid.lengthBars, acid.swing, acid.tempo);
    expect (bytes.size() > 32, "midi bytes");
    expect (bytes[0] == 'M' && bytes[1] == 'T' && bytes[2] == 'h' && bytes[3] == 'd', "MThd");
    const int tracks = (bytes[10] << 8) | bytes[11];
    expect (tracks >= 2, "both parts make a multi-track file");
    bool noteOn = false;
    for (size_t i = 0; i + 2 < bytes.size(); ++i)
        if ((bytes[i] & 0xf0) == 0x90 && bytes[i + 2] > 0)
            noteOn = true;
    expect (noteOn, "midi contains note ons");
}

float rms (const std::vector<float>& x)
{
    double s = 0;
    for (float v : x)
        s += static_cast<double> (v) * v;
    return static_cast<float> (std::sqrt (s / std::max<size_t> (1, x.size())));
}

std::vector<float> renderVoice (era::Voice& voice, const era::PartSound& sound, int note, int samples, bool noteOffAt = false, int offAt = 0)
{
    std::vector<float> out (static_cast<size_t> (samples));
    voice.noteOn (note, 0.8f, false, false, false);
    for (int i = 0; i < samples; ++i)
    {
        if (noteOffAt && i == offAt)
            voice.noteOff (note);
        out[static_cast<size_t> (i)] = voice.render (sound, 0.f, 120.f, i / 44100.0, false, 0.f);
    }
    return out;
}

void testVoice()
{
    using namespace era;
    Voice voice;
    voice.prepare (44100.0);
    PartSound silent = patchAt (0).sound[0];
    std::vector<float> rest (2048);
    for (int i = 0; i < 2048; ++i)
        rest[static_cast<size_t> (i)] = voice.render (silent, 0.f, 120.f, 0.0, false, 0.f);
    expect (rms (rest) < 1.0e-4f, "no note is silent");

    voice.reset();
    auto tone = renderVoice (voice, silent, 48, 12000);
    expect (rms (tone) > 0.02f, "a note is audible");
    bool finite = true;
    float peak = 0.f;
    for (float v : tone)
    {
        if (! std::isfinite (v))
            finite = false;
        peak = std::max (peak, std::fabs (v));
    }
    expect (finite && peak < 1.45f, "init note is finite");

    voice.reset();
    voice.prepare (44100.0);
    PartSound slow = silent;
    slow.decay = 32.f;
    slow.egInt = 80.f;
    voice.noteOn (60, 1.f, false, false, false);
    for (int i = 0; i < 5000; ++i)
        voice.render (slow, 0.f, 120.f, 0, false, 0);
    const float before = voice.envelope();
    voice.noteOn (67, 1.f, false, false, false);
    const float after = voice.envelope();
    expect (before > 0.02f && before < 0.75f, "EG decays during a held note");
    expect (std::fabs (after - before) < 0.08f, "legato does not restart the EG");

    voice.allOff();
    for (int i = 0; i < 800; ++i)
        voice.render (slow, 0.f, 120.f, 0, false, 0);
    voice.noteOn (60, 1.f, false, false, false);
    expect (voice.envelope() > 0.9f, "a fresh note restarts the EG");

    voice.allOff();
    auto tail = renderVoice (voice, silent, 40, 8000, true, 2000);
    float tailRms = 0;
    double acc = 0;
    for (int i = 6000; i < 8000; ++i)
        acc += static_cast<double> (tail[static_cast<size_t> (i)]) * tail[static_cast<size_t> (i)];
    tailRms = static_cast<float> (std::sqrt (acc / 2000.0));
    expect (tailRms < 0.01f, "note off decays");

    std::mt19937 rng (1234);
    std::uniform_real_distribution<float> unit (0.f, 1.f);
    std::uniform_int_distribution<int> small (0, 4);
    bool wildOk = true;
    for (int n = 0; n < 40 && wildOk; ++n)
    {
        Voice wild;
        wild.prepare (n % 2 == 0 ? 44100.0 : 96000.0);
        PartSound s;
        s.portamento = unit (rng) * 100.f;
        s.balance = unit (rng) * 100.f;
        s.osc2Pitch = -12.f + unit (rng) * 60.f;
        s.wave1 = small (rng) % 3;
        s.wave2 = small (rng) % 3;
        s.oscMod = small (rng);
        s.cutoff = unit (rng) * 100.f;
        s.resonance = unit (rng) * 100.f;
        s.egInt = -100.f + unit (rng) * 200.f;
        s.decay = unit (rng) * 100.f;
        s.distortion = unit (rng) > 0.5f;
        s.level = 40.f + unit (rng) * 60.f;
        s.effect = small (rng) & 1;
        s.fxDepth = unit (rng) * 100.f;
        s.fxTime = unit (rng) * 100.f;
        s.modType = small (rng) % 6;
        s.modDest = small (rng) % 4;
        s.modSpeed = unit (rng) * 100.f;
        s.modDepth = unit (rng) * 100.f;
        s.modSync = unit (rng) > 0.7f;
        wild.noteOn (36 + small (rng) * 6, unit (rng), false, unit (rng) > 0.5f, unit (rng) > 0.7f);
        for (int i = 0; i < 256; ++i)
        {
            const float y = wild.render (s, 0.f, 80.f + unit (rng) * 120.f, i / 200.0, false, 0.f);
            if (! std::isfinite (y) || std::fabs (y) > 1.45f)
                wildOk = false;
        }
    }
    expect (wildOk, "random patches stay finite");
}

} // namespace

int main()
{
    testRouting();
    testSwing();
    testMono();
    testPresets();
    testMidi();
    testVoice();
    if (fails != 0)
    {
        std::cerr << fails << " failed\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
