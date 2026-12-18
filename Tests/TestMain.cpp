#include "Midi/MidiFileWriter.h"
#include "Synth/Presets.h"
#include "Synth/Voice.h"
#include "WindowFit.h"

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

void expectRect (era::ScreenRect got, era::ScreenRect want, const char* msg)
{
    if (got == want)
        return;
    std::cerr << "FAIL " << msg
              << " got " << got.x << "," << got.y << " " << got.w << "x" << got.h
              << " want " << want.x << "," << want.y << " " << want.w << "x" << want.h << "\n";
    ++fails;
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

era::FitWindowRequest windowOn (era::ScreenRect frame, int chromeTop, const era::ScreenRect* areas, int count, int primary = 0)
{
    era::FitWindowRequest request;
    request.frame = frame;
    request.content = { frame.x, frame.y + chromeTop, frame.w, frame.h - chromeTop };
    request.minContentW = 980;
    request.minContentH = 680;
    request.maxContentW = 2000;
    request.maxContentH = 1360;
    request.workAreas = areas;
    request.workAreaCount = count;
    request.primaryIndex = primary;
    request.grabWidth = 64;
    return request;
}

void testWindowFit()
{
    using era::ScreenRect;

    const ScreenRect laptop { 0, 25, 1920, 1055 };
    const ScreenRect offRight = windowOn ({ 3000, 100, 1200, 848 }, 28, &laptop, 1).frame;
    {
        const auto request = windowOn (offRight, 28, &laptop, 1);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.moved && ! fitted.resized && ! fitted.relaxedMinimum, "off-screen window is moved, not resized");
        expectRect (fitted.frame, { 720, 100, 1200, 848 }, "off-screen window slides onto the display");
        expectRect (fitted.content, { 720, 128, 1200, 820 }, "content keeps its chrome offset");
    }

    const ScreenRect desktop { 0, 0, 1920, 1080 };
    const ScreenRect secondary { 1920, 0, 1920, 1080 };
    const ScreenRect pair[] = { desktop, secondary };
    {
        const auto request = windowOn ({ 2100, 80, 900, 640 }, 28, pair, 2, 0);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (! fitted.moved && ! fitted.resized, "window on a secondary display stays there");
        expectRect (fitted.frame, request.frame, "secondary frame unchanged");
    }

    {
        const ScreenRect upper { 80, -1400, 1600, 1300 };
        const ScreenRect stacked[] = { desktop, upper };
        const auto request = windowOn ({ 150, -1000, 700, 500 }, 24, stacked, 2, 0);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (! fitted.moved && ! fitted.resized, "window on a display above the primary stays there");
    }

    {
        // 320px of the title bar is on the desktop; the body hangs off the right. Leave it.
        const auto request = windowOn ({ 1600, 100, 500, 400 }, 22, &desktop, 1);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (! fitted.moved && ! fitted.resized, "a grabbable title bar that hangs off is left alone");
    }

    {
        const auto request = windowOn ({ 1900, 100, 500, 400 }, 22, &desktop, 1);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.moved && ! fitted.resized, "a few pixels of title bar is not grabbable");
        expectRect (fitted.frame, { 1420, 100, 500, 400 }, "tiny edge is pulled fully on screen");
    }

    {
        const ScreenRect work { 0, 40, 1440, 800 };
        const auto request = windowOn ({ 100, 36, 800, 500 }, 30, &work, 1);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.moved && ! fitted.resized, "title bar clipped by the menu bar is recovered");
        expectRect (fitted.frame, { 100, 40, 800, 500 }, "title bar sits inside the work area");
    }

    {
        const ScreenRect small { 0, 0, 1000, 700 };
        auto request = windowOn ({ 50, 40, 1200, 848 }, 28, &small, 1);
        request.minContentW = 980;
        request.minContentH = 680;
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.resized && fitted.relaxedMinimum, "window shrinks below the minimum when the display cannot hold it");
        expectRect (fitted.frame, { 17, 0, 983, 700 }, "shrunk frame is inside the small display");
        expectRect (fitted.content, { 17, 28, 983, 672 }, "shrunk content keeps aspect and chrome");
    }

    {
        const ScreenRect wide { 0, 0, 2000, 900 };
        auto request = windowOn ({ 100, 50, 1200, 1000 }, 20, &wide, 1);
        request.minContentW = 100;
        request.minContentH = 100;
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.resized, "reachable window taller than the display shrinks");
        expectRect (fitted.frame, { 100, 0, 1078, 900 }, "shrink keeps the left edge and clears the bottom");
    }

    {
        const auto request = windowOn ({ 5000, 100, 400, 300 }, 20, pair, 2, 0);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.moved, "window past the last display uses the nearest one");
        expectRect (fitted.frame, { 3440, 100, 400, 300 }, "nearest display is the secondary");
    }

    {
        const auto request = windowOn ({ 100, -800, 400, 300 }, 20, &laptop, 1);
        const auto fitted = era::fitWindowToWorkAreas (request);
        expectRect (fitted.frame, { 100, 25, 400, 300 }, "window above the work area moves down");
    }

    {
        era::FitWindowRequest request;
        request.frame = { 10, 10, 100, 100 };
        request.content = { 10, 30, 100, 80 };
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (! fitted.moved && ! fitted.resized, "no displays leaves the window alone");
    }

    const ScreenRect big { 0, 0, 2560, 1440 };
    const ScreenRect little { 0, 40, 1280, 720 };
    {
        const ScreenRect both[] = { little, big };
        era::FitSizeRequest size;
        size.width = 1200;
        size.height = 820;
        size.minWidth = 980;
        size.minHeight = 680;
        size.maxWidth = 2000;
        size.maxHeight = 1360;
        size.chromeTop = 32;
        size.aspect = 1200.0 / 820.0;
        size.workAreas = both;
        size.workAreaCount = 2;
        const auto fitted = era::fitContentToWorkAreas (size);
        expect (! fitted.resized && fitted.width == 1200 && fitted.height == 820,
                "design size stays when any display can show it");
    }

    {
        era::FitSizeRequest size;
        size.width = 1200;
        size.height = 820;
        size.minWidth = 980;
        size.minHeight = 680;
        size.maxWidth = 2000;
        size.maxHeight = 1360;
        size.chromeTop = 32;
        size.aspect = 1200.0 / 820.0;
        size.workAreas = &little;
        size.workAreaCount = 1;
        const auto fitted = era::fitContentToWorkAreas (size);
        expect (fitted.resized && ! fitted.relaxedMinimum, "design size shrinks on a smaller display");
        expect (fitted.width == 1007 && fitted.height == 688, "small-display fit keeps aspect above the minimum");
    }

    {
        // Aspect-fit would drop below the minimum, but the minimum itself fits.
        const ScreenRect area { 0, 0, 1000, 760 };
        era::FitWindowRequest request;
        request.frame = { 0, 0, 2000, 820 };
        request.content = request.frame;
        request.minContentW = 980;
        request.minContentH = 680;
        request.maxContentW = 2000;
        request.maxContentH = 1360;
        request.workAreas = &area;
        request.workAreaCount = 1;
        const auto fitted = era::fitWindowToWorkAreas (request);
        expect (fitted.resized && ! fitted.relaxedMinimum, "minimum size wins when it fits");
        expectRect (fitted.content, { 0, 0, 980, 680 }, "content becomes the minimum that fits");
    }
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
    testWindowFit();
    if (fails != 0)
    {
        std::cerr << fails << " failed\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}
