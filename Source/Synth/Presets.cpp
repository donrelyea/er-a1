#include "Presets.h"

#include <cstdlib>
#include <sstream>
#include <vector>

namespace era {
namespace {

void writeSteps (PartSeq& seq, const char* dsl)
{
    std::istringstream in (dsl == nullptr ? "" : dsl);
    std::string tok;
    int i = 0;
    while (in >> tok && i < kMaxSteps)
    {
        Step step;
        step.gate = 0.75f;
        step.pitch = 60;
        if (tok == "." || tok == "-")
        {
            step.on = false;
            seq.steps[i++] = step;
            continue;
        }
        if (tok.empty())
            continue;
        int pc = -1;
        switch (tok[0])
        {
            case 'C': pc = 0; break;
            case 'D': pc = 2; break;
            case 'E': pc = 4; break;
            case 'F': pc = 5; break;
            case 'G': pc = 7; break;
            case 'A': pc = 9; break;
            case 'B': pc = 11; break;
            default: pc = -1; break;
        }
        if (pc < 0)
            continue;
        size_t n = 1;
        if (n < tok.size() && tok[n] == '#')
        {
            ++pc;
            ++n;
        }
        else if (n < tok.size() && tok[n] == 'b')
        {
            --pc;
            ++n;
        }
        if (n >= tok.size() || tok[n] < '0' || tok[n] > '9')
            continue;
        const int oct = tok[n] - '0';
        ++n;
        float gate = 0.75f;
        if (n < tok.size() && tok[n] == '/')
        {
            ++n;
            char* end = nullptr;
            gate = std::strtof (tok.c_str() + static_cast<std::ptrdiff_t> (n), &end);
            if (end != nullptr)
                n = static_cast<size_t> (end - tok.c_str());
        }
        bool accent = false;
        bool glide = false;
        for (; n < tok.size(); ++n)
        {
            if (tok[n] == '^')
                accent = true;
            else if (tok[n] == '~')
                glide = true;
        }
        int note = (oct + 1) * 12 + pc;
        while (note < 0)
            note += 12;
        while (note > 127)
            note -= 12;
        step.on = true;
        step.pitch = note;
        step.gate = std::clamp (gate, 0.08f, 8.f);
        step.accent = accent;
        step.glide = glide;
        seq.steps[i++] = step;
    }
}

void ramp (PartSeq& seq, float a, float b, int n)
{
    n = std::clamp (n, 1, kMaxSteps);
    for (int i = 0; i < n; ++i)
    {
        const float t = n == 1 ? 0.f : static_cast<float> (i) / static_cast<float> (n - 1);
        seq.motion[i] = std::clamp (a + (b - a) * t, 0.f, 1.f);
    }
}

PartSound tone()
{
    PartSound s;
    s.velocity = 0.f;
    s.modType = 0;
    s.modDepth = 0.f;
    s.motion = 0;
    return s;
}

std::vector<Patch> build()
{
    std::vector<Patch> out;

    {
        Patch p;
        p.name = "Init Stack";
        p.tempo = 120.f;
        p.lengthBars = 1;
        p.sound[0] = tone();
        p.sound[0].cutoff = 64.f;
        p.sound[0].resonance = 16.f;
        p.sound[0].egInt = 52.f;
        p.sound[0].decay = 34.f;
        p.sound[0].level = 80.f;
        p.sound[0].pan = -26.f;
        p.sound[0].portamento = 6.f;
        p.sound[1] = tone();
        p.sound[1].wave1 = 1;
        p.sound[1].wave2 = 0;
        p.sound[1].osc2Pitch = 12.f;
        p.sound[1].balance = 38.f;
        p.sound[1].cutoff = 58.f;
        p.sound[1].resonance = 12.f;
        p.sound[1].egInt = 40.f;
        p.sound[1].decay = 40.f;
        p.sound[1].level = 62.f;
        p.sound[1].pan = 26.f;
        writeSteps (p.seq[0], "C2/0.7 C2/0.45 G1/0.5 C2/0.7 D#2/0.55 C2/0.4 F2/0.6 D#2/0.5 C2/0.7 . G1/0.45 . A#1/0.5 C2/0.55 D#2/0.5 C2/0.8");
        writeSteps (p.seq[1], ". . C4/0.4 . . G3/0.35 . . . C4/0.45 . D#4/0.3 . . G3/0.4 .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Saw Bass";
        p.tempo = 124.f;
        p.sound[0] = tone();
        p.sound[0].cutoff = 42.f;
        p.sound[0].resonance = 22.f;
        p.sound[0].egInt = 58.f;
        p.sound[0].decay = 26.f;
        p.sound[0].level = 86.f;
        p.sound[0].pan = -18.f;
        p.sound[1] = tone();
        p.sound[1].wave1 = 2;
        p.sound[1].osc2Pitch = -12.f;
        p.sound[1].balance = 0.f;
        p.sound[1].cutoff = 30.f;
        p.sound[1].resonance = 8.f;
        p.sound[1].egInt = 20.f;
        p.sound[1].decay = 30.f;
        p.sound[1].level = 70.f;
        p.sound[1].pan = 12.f;
        writeSteps (p.seq[0], "C2/0.45 . C2/0.3 G1/0.4 . A#1/0.35 C2/0.5 . D#2/0.4 C2/0.35 . F2/0.3 D#2/0.4 C2/0.5 G1/0.4 C2/0.6 .");
        writeSteps (p.seq[1], "C1/1.6 . . . C1/1.6 . . . G1/1.2 . . . C1/1.4 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Detuned Saws";
        p.tempo = 118.f;
        p.sound[0] = tone();
        p.sound[0].balance = 48.f;
        p.sound[0].osc2Pitch = 0.12f;
        p.sound[0].cutoff = 58.f;
        p.sound[0].resonance = 14.f;
        p.sound[0].egInt = 28.f;
        p.sound[0].decay = 48.f;
        p.sound[0].level = 74.f;
        p.sound[0].pan = -30.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 12.15f;
        p.sound[1].balance = 42.f;
        p.sound[1].level = 60.f;
        p.sound[1].pan = 30.f;
        p.sound[1].cutoff = 52.f;
        writeSteps (p.seq[0], "C3/1.8 . . . A#2/1.5 . . . G2/1.4 . . . A#2/1.6 . . .");
        writeSteps (p.seq[1], "C3/1.8 . . . A#2/1.5 . . . G2/1.4 . . . A#2/1.6 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Sync Lead";
        p.tempo = 128.f;
        p.sound[0] = tone();
        p.sound[0].oscMod = 2;
        p.sound[0].balance = 100.f;
        p.sound[0].osc2Pitch = 12.f;
        p.sound[0].wave2 = 0;
        p.sound[0].cutoff = 62.f;
        p.sound[0].resonance = 28.f;
        p.sound[0].egInt = 48.f;
        p.sound[0].decay = 32.f;
        p.sound[0].level = 76.f;
        p.sound[0].pan = -16.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 19.f;
        p.sound[1].level = 58.f;
        p.sound[1].pan = 20.f;
        p.sound[1].cutoff = 70.f;
        writeSteps (p.seq[0], "C4/0.7 D#4/0.4 F4/0.55 G4/0.8 . D#4/0.4 C4/0.6 A#3/0.7 C4/0.5 . G4/0.45 F4/0.4 D#4/0.7 C4/0.9 . G3/0.6");
        writeSteps (p.seq[1], "C3/1.4 . . . G3/1.2 . . . A#3/1.1 . . . C3/1.5 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Fifths";
        p.tempo = 110.f;
        p.sound[0] = tone();
        p.sound[0].osc2Pitch = 7.f;
        p.sound[0].balance = 52.f;
        p.sound[0].cutoff = 72.f;
        p.sound[0].resonance = 10.f;
        p.sound[0].egInt = -48.f;
        p.sound[0].decay = 58.f;
        p.sound[0].level = 70.f;
        p.sound[0].pan = -22.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 19.f;
        p.sound[1].level = 54.f;
        p.sound[1].pan = 22.f;
        p.sound[1].egInt = -36.f;
        writeSteps (p.seq[0], "C3/3.2 . . . . . . . A#2/3.2 . . . . . . .");
        writeSteps (p.seq[1], "G3/3.2 . . . . . . . F3/3.2 . . . . . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Sub Bass";
        p.tempo = 100.f;
        p.sound[0] = tone();
        p.sound[0].wave1 = 2;
        p.sound[0].cutoff = 28.f;
        p.sound[0].resonance = 6.f;
        p.sound[0].egInt = 18.f;
        p.sound[0].decay = 24.f;
        p.sound[0].level = 90.f;
        p.sound[0].pan = -8.f;
        p.sound[1] = tone();
        p.sound[1].wave1 = 0;
        p.sound[1].osc2Pitch = 12.f;
        p.sound[1].balance = 20.f;
        p.sound[1].cutoff = 36.f;
        p.sound[1].resonance = 10.f;
        p.sound[1].egInt = 30.f;
        p.sound[1].decay = 22.f;
        p.sound[1].level = 48.f;
        p.sound[1].pan = 14.f;
        writeSteps (p.seq[0], "C1/1.2 . . G1/0.8 . C1/1.4 . . A#0/1.1 . . C1/1.3 . G1/0.7 .");
        writeSteps (p.seq[1], "C2/0.4 . . . G2/0.3 . . . A#2/0.35 . . . C2/0.5 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Distortion";
        p.tempo = 132.f;
        p.sound[0] = tone();
        p.sound[0].distortion = true;
        p.sound[0].cutoff = 55.f;
        p.sound[0].resonance = 48.f;
        p.sound[0].egInt = 60.f;
        p.sound[0].decay = 22.f;
        p.sound[0].level = 72.f;
        p.sound[0].pan = -24.f;
        p.sound[1] = p.sound[0];
        p.sound[1].wave1 = 1;
        p.sound[1].osc2Pitch = 12.f;
        p.sound[1].balance = 30.f;
        p.sound[1].level = 58.f;
        p.sound[1].pan = 24.f;
        p.sound[1].resonance = 36.f;
        writeSteps (p.seq[0], "C2/0.35 C2/0.3 F2/0.4 . D#2/0.35 C2/0.4 G1/0.45 . C2/0.3 A#1/0.35 C2/0.4 F2/0.3 . D#2/0.45 C2/0.5 G1^/0.4");
        writeSteps (p.seq[1], ". . C3/0.25 . . F3/0.2 . . . D#3/0.25 . . C3/0.3 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Ring Metal";
        p.tempo = 126.f;
        p.sound[0] = tone();
        p.sound[0].oscMod = 1;
        p.sound[0].balance = 78.f;
        p.sound[0].osc2Pitch = 16.4f;
        p.sound[0].wave2 = 1;
        p.sound[0].cutoff = 74.f;
        p.sound[0].resonance = 24.f;
        p.sound[0].egInt = 36.f;
        p.sound[0].decay = 28.f;
        p.sound[0].level = 70.f;
        p.sound[0].pan = -20.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 27.2f;
        p.sound[1].level = 60.f;
        p.sound[1].pan = 22.f;
        p.sound[1].cutoff = 66.f;
        writeSteps (p.seq[0], "C4/0.2 . G3/0.18 . C4/0.22 A#3/0.16 . D#4/0.2 . G3/0.18 C4/0.24 . F4/0.16 . D#4/0.2 C4/0.3");
        writeSteps (p.seq[1], ". E4/0.16 . B3/0.14 . . G#4/0.18 . . D#4/0.16 . A4/0.14 . . E4/0.2 .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Deep Flange";
        p.tempo = 112.f;
        p.sound[0] = tone();
        p.sound[0].effect = 1;
        p.sound[0].fxDepth = 76.f;
        p.sound[0].fxTime = 18.f;
        p.sound[0].balance = 46.f;
        p.sound[0].osc2Pitch = 0.18f;
        p.sound[0].cutoff = 60.f;
        p.sound[0].resonance = 20.f;
        p.sound[0].egInt = 22.f;
        p.sound[0].decay = 52.f;
        p.sound[0].level = 68.f;
        p.sound[0].pan = -28.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 12.2f;
        p.sound[1].fxTime = 26.f;
        p.sound[1].level = 56.f;
        p.sound[1].pan = 28.f;
        writeSteps (p.seq[0], "C3/3.5 . . . . . . . F3/3.5 . . . . . . .");
        writeSteps (p.seq[1], "G3/3.5 . . . . . . . A#3/3.5 . . . . . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Octave Bass";
        p.tempo = 122.f;
        p.sound[0] = tone();
        p.sound[0].osc2Pitch = 12.f;
        p.sound[0].balance = 44.f;
        p.sound[0].cutoff = 40.f;
        p.sound[0].resonance = 26.f;
        p.sound[0].egInt = 64.f;
        p.sound[0].decay = 24.f;
        p.sound[0].level = 82.f;
        p.sound[0].pan = -14.f;
        p.sound[1] = tone();
        p.sound[1].wave1 = 1;
        p.sound[1].cutoff = 48.f;
        p.sound[1].resonance = 18.f;
        p.sound[1].egInt = 44.f;
        p.sound[1].decay = 20.f;
        p.sound[1].level = 50.f;
        p.sound[1].pan = 18.f;
        writeSteps (p.seq[0], "C2/0.4 C3/0.3 C2/0.45 . G1/0.4 C2/0.35 D#2/0.4 C3/0.28 C2/0.5 . A#1/0.4 C2/0.35 F2/0.3 D#2/0.4 C2/0.55 .");
        writeSteps (p.seq[1], ". . G3/0.2 . . . C4/0.18 . . . D#4/0.16 . . G3/0.22 . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Pulse Stack";
        p.tempo = 120.f;
        p.sound[0] = tone();
        p.sound[0].wave1 = 1;
        p.sound[0].wave2 = 1;
        p.sound[0].osc2Pitch = 0.15f;
        p.sound[0].balance = 50.f;
        p.sound[0].effect = 1;
        p.sound[0].fxDepth = 28.f;
        p.sound[0].fxTime = 34.f;
        p.sound[0].cutoff = 66.f;
        p.sound[0].resonance = 18.f;
        p.sound[0].egInt = 34.f;
        p.sound[0].decay = 30.f;
        p.sound[0].level = 72.f;
        p.sound[0].pan = -20.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 12.1f;
        p.sound[1].level = 58.f;
        p.sound[1].pan = 20.f;
        writeSteps (p.seq[0], "C3/0.6 E3/0.4 G3/0.7 . F3/0.45 E3/0.4 D3/0.55 C3/0.8 A#2/0.5 C3/0.4 . G3/0.45 E3/0.5 D3/0.4 C3/0.9 .");
        writeSteps (p.seq[1], "C4/0.5 . G3/0.4 . E4/0.45 . . D4/0.4 C4/0.6 . B3/0.3 . G3/0.5 . C4/0.7 .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Decimator";
        p.tempo = 116.f;
        p.sound[0] = tone();
        p.sound[0].oscMod = 3;
        p.sound[0].balance = 86.f;
        p.sound[0].osc2Pitch = 7.5f;
        p.sound[0].cutoff = 50.f;
        p.sound[0].resonance = 20.f;
        p.sound[0].egInt = 40.f;
        p.sound[0].decay = 28.f;
        p.sound[0].level = 78.f;
        p.sound[0].pan = -16.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = -5.f;
        p.sound[1].level = 64.f;
        p.sound[1].pan = 16.f;
        p.sound[1].balance = 70.f;
        writeSteps (p.seq[0], "C2/0.55 . G1/0.4 C2/0.6 A#1/0.45 C2/0.5 . D#2/0.4 C2/0.55 F2/0.35 . D#2/0.4 C2/0.6 G1/0.45 C2/0.7 .");
        writeSteps (p.seq[1], ". . C3/0.3 . . G2/0.25 . . A#2/0.3 . . D#3/0.22 . C3/0.4 . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Acid Slide";
        p.tempo = 136.f;
        p.swing = 54.f;
        p.sound[0] = tone();
        p.sound[0].cutoff = 36.f;
        p.sound[0].resonance = 84.f;
        p.sound[0].egInt = 80.f;
        p.sound[0].decay = 18.f;
        p.sound[0].distortion = true;
        p.sound[0].portamento = 34.f;
        p.sound[0].level = 76.f;
        p.sound[0].pan = -12.f;
        p.sound[1] = tone();
        p.sound[1].wave1 = 1;
        p.sound[1].osc2Pitch = 12.f;
        p.sound[1].balance = 18.f;
        p.sound[1].cutoff = 48.f;
        p.sound[1].resonance = 40.f;
        p.sound[1].egInt = 55.f;
        p.sound[1].decay = 16.f;
        p.sound[1].level = 42.f;
        p.sound[1].pan = 18.f;
        p.sound[1].portamento = 20.f;
        writeSteps (p.seq[0], "C2/0.42 C2/0.36 C2/0.4 D#2/0.55~ C2/0.38 . G1/0.4 . A#1/0.36 C2/0.4 D#2/0.5~ F2/0.45 D#2/0.4 C2^/0.5 . G1/0.48");
        writeSteps (p.seq[1], ". . . G3/0.2 . . . . . C4/0.18 . . D#4/0.16 . . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Blips";
        p.tempo = 150.f;
        p.sound[0] = tone();
        p.sound[0].wave1 = 1;
        p.sound[0].cutoff = 78.f;
        p.sound[0].resonance = 22.f;
        p.sound[0].egInt = 30.f;
        p.sound[0].decay = 12.f;
        p.sound[0].level = 68.f;
        p.sound[0].pan = -24.f;
        p.sound[1] = tone();
        p.sound[1].oscMod = 1;
        p.sound[1].balance = 80.f;
        p.sound[1].osc2Pitch = 19.f;
        p.sound[1].cutoff = 80.f;
        p.sound[1].resonance = 16.f;
        p.sound[1].egInt = 24.f;
        p.sound[1].decay = 10.f;
        p.sound[1].level = 60.f;
        p.sound[1].pan = 24.f;
        writeSteps (p.seq[0], "C5/0.14 . G4/0.12 . C5/0.14 . E5/0.12 G4/0.14 . C5/0.16 . A4/0.12 . D5/0.14 G4/0.12 C5/0.18 .");
        writeSteps (p.seq[1], ". E5/0.1 . B4/0.1 . G5/0.12 . . D5/0.1 . A4/0.12 . E5/0.1 . C5/0.14 . B4/0.1");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Cross Mod";
        p.tempo = 130.f;
        p.sound[0] = tone();
        p.sound[0].oscMod = 4;
        p.sound[0].balance = 82.f;
        p.sound[0].osc2Pitch = 10.f;
        p.sound[0].cutoff = 60.f;
        p.sound[0].resonance = 26.f;
        p.sound[0].egInt = 46.f;
        p.sound[0].decay = 30.f;
        p.sound[0].level = 70.f;
        p.sound[0].pan = -18.f;
        p.sound[1] = p.sound[0];
        p.sound[1].osc2Pitch = 22.f;
        p.sound[1].level = 58.f;
        p.sound[1].pan = 18.f;
        p.sound[1].cutoff = 68.f;
        writeSteps (p.seq[0], "C3/0.5 F3/0.4 G3/0.55 C4/0.7 . G3/0.4 F3/0.45 D#3/0.5 C3/0.6 A#2/0.4 C3/0.45 . G3/0.5 F3/0.4 D#3/0.55 C3/0.8");
        writeSteps (p.seq[1], "C4/0.4 . G4/0.3 . . D#4/0.35 . C4/0.5 . F4/0.3 . A#3/0.4 . G4/0.35 . C4/0.6 .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Tempo Echo";
        p.tempo = 118.f;
        p.sound[0] = tone();
        p.sound[0].effect = 0;
        p.sound[0].fxDepth = 58.f;
        p.sound[0].fxTime = 48.f;
        p.sound[0].cutoff = 70.f;
        p.sound[0].resonance = 18.f;
        p.sound[0].egInt = 40.f;
        p.sound[0].decay = 24.f;
        p.sound[0].level = 70.f;
        p.sound[0].pan = -32.f;
        p.sound[1] = p.sound[0];
        p.sound[1].wave1 = 1;
        p.sound[1].fxTime = 62.f;
        p.sound[1].fxDepth = 48.f;
        p.sound[1].level = 58.f;
        p.sound[1].pan = 32.f;
        p.sound[1].osc2Pitch = 12.f;
        p.sound[1].balance = 25.f;
        writeSteps (p.seq[0], "C4/0.35 . . G3/0.3 . . D#4/0.4 . . C4/0.3 . . F4/0.35 . . G3/0.4");
        writeSteps (p.seq[1], ". . C5/0.22 . . . G4/0.2 . . . D#5/0.18 . . C5/0.25 . .");
        out.push_back (p);
    }
    {
        Patch p;
        p.name = "Motion Sweep";
        p.tempo = 126.f;
        p.lengthBars = 2;
        p.sound[0] = tone();
        p.sound[0].motion = 1;
        p.sound[0].motionTarget = 0;
        p.sound[0].cutoff = 30.f;
        p.sound[0].resonance = 46.f;
        p.sound[0].egInt = 20.f;
        p.sound[0].decay = 40.f;
        p.sound[0].level = 74.f;
        p.sound[0].balance = 36.f;
        p.sound[0].osc2Pitch = 0.1f;
        p.sound[0].pan = -20.f;
        p.sound[1] = tone();
        p.sound[1].motion = 1;
        p.sound[1].motionTarget = 4;
        p.sound[1].wave1 = 1;
        p.sound[1].cutoff = 58.f;
        p.sound[1].resonance = 20.f;
        p.sound[1].egInt = 24.f;
        p.sound[1].decay = 36.f;
        p.sound[1].level = 56.f;
        p.sound[1].pan = 20.f;
        writeSteps (p.seq[0], "C3/3.6 . . . . . . . A#2/3.6 . . . . . . . C3/3.6 . . . . . . . G2/3.6 . . . . . . .");
        writeSteps (p.seq[1], "C4/1.5 . . . G3/1.5 . . . A#3/1.5 . . . F3/1.5 . . . C4/1.5 . . . D#4/1.5 . . . G3/1.6 . . . .");
        ramp (p.seq[0], 0.18f, 0.92f, 32);
        ramp (p.seq[1], 0.15f, 0.85f, 32);
        out.push_back (p);
    }

    return out;
}

const std::vector<Patch>& all()
{
    static const std::vector<Patch> patches = build();
    return patches;
}

} // namespace

int patchCount()
{
    return static_cast<int> (all().size());
}

const Patch& patchAt (int index)
{
    const auto& patches = all();
    if (index < 0 || index >= static_cast<int> (patches.size()))
        return patches.front();
    return patches[static_cast<size_t> (index)];
}

} // namespace era
