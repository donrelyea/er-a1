#include "PluginProcessor.h"

#include "Synth/Presets.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <iostream>
#include <vector>

namespace {

void setPlain (EraAudioProcessor& proc, const char* id, float plain)
{
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

struct Stats
{
    float peak = 0.f;
    double sum = 0.0;
    int n = 0;
    bool finite = true;
};

void accumulate (Stats& stats, const juce::AudioBuffer<float>& buffer)
{
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const float* d = buffer.getReadPointer (c);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            if (! std::isfinite (d[i]))
                stats.finite = false;
            stats.peak = std::max (stats.peak, std::fabs (d[i]));
            stats.sum += (double) d[i] * d[i];
            ++stats.n;
        }
    }
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double rate)
{
    file.deleteFile();
    juce::WavAudioFormat format;
    auto stream = file.createOutputStream();
    if (stream == nullptr)
        return false;
    std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (stream.release(), rate, (unsigned int) buffer.getNumChannels(), 16, {}, 0));
    if (writer == nullptr)
        return false;
    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

juce::AudioBuffer<float> render (EraAudioProcessor& proc, double seconds, const std::vector<juce::MidiMessage>& notes)
{
    const double rate = 44100.0;
    const int block = 256;
    proc.prepareToPlay (rate, block);
    const int total = (int) std::llround (seconds * rate);
    juce::AudioBuffer<float> mix (2, total);
    mix.clear();
    int pos = 0;
    size_t noteIndex = 0;
    while (pos < total)
    {
        const int n = std::min (block, total - pos);
        juce::MidiBuffer midi;
        while (noteIndex < notes.size())
        {
            const int at = (int) std::llround (notes[noteIndex].getTimeStamp());
            if (at >= pos + n)
                break;
            midi.addEvent (notes[noteIndex], juce::jlimit (0, n - 1, at - pos));
            ++noteIndex;
        }
        juce::AudioBuffer<float> buf (2, n);
        proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            mix.copyFrom (c, pos, buf, c, 0, n);
        pos += n;
    }
    proc.releaseResources();
    return mix;
}

void addNote (std::vector<juce::MidiMessage>& notes, int sample, int channel, int pitch, int velocity, bool on)
{
    auto msg = on ? juce::MidiMessage::noteOn (channel, pitch, (juce::uint8) velocity)
                  : juce::MidiMessage::noteOff (channel, pitch);
    msg.setTimeStamp (sample);
    notes.push_back (msg);
}

std::vector<juce::MidiMessage> riff (int channel, int root, double rate, double bpm)
{
    const int step = (int) std::llround (rate * (60.0 / bpm) / 4.0);
    const int pitches[] = { 0, 0, 7, 0, 3, 0, 5, 10, 0, 0, 3, 7, 0, -2, 0, 7 };
    std::vector<juce::MidiMessage> notes;
    for (int i = 0; i < 32; ++i)
    {
        const int pitch = juce::jlimit (0, 127, root + pitches[i % 16]);
        const int on = i * step;
        addNote (notes, on, channel, pitch, i % 4 == 0 ? 110 : 90, true);
        addNote (notes, on + (int) (step * 0.7), channel, pitch, 0, false);
    }
    return notes;
}

bool renderFile (const juce::File& wav, int program, bool sequencer, bool midi, int channel, int root)
{
    EraAudioProcessor proc;
    proc.setCurrentProgram (program);
    const auto& patch = era::patchAt (program);
    if (sequencer)
    {
        setPlain (proc, "playmode", 1.f);
        setPlain (proc, "run", 1.f);
    }
    else
    {
        setPlain (proc, "playmode", 0.f);
        setPlain (proc, "run", 0.f);
    }
    const double bpm = patch.tempo;
    const double seconds = sequencer ? (patch.lengthBars * 8.0 * 60.0 / bpm) : 8.0;
    auto notes = midi ? riff (channel, root, 44100.0, bpm) : std::vector<juce::MidiMessage> {};
    auto buffer = render (proc, seconds, notes);
    Stats stats;
    accumulate (stats, buffer);
    const float rms = stats.n > 0 ? (float) std::sqrt (stats.sum / stats.n) : 0.f;
    std::cout << wav.getFileName() << " peak " << stats.peak << " rms " << rms << "\n";
    if (! stats.finite || stats.peak < 0.02f || stats.peak > 1.05f)
        return false;
    return writeWav (wav, buffer, 44100.0);
}

} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile ("demos");
    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        if (arg == "--demos" && i + 1 < argc)
            dir = juce::File (argv[++i]);
    }
    dir.createDirectory();

    struct Job { const char* name; int program; bool seq; bool midi; int channel; int root; };
    const Job jobs[] = {
        { "init_stack.wav", 0, false, true, 1, 36 },
        { "saw_bass.wav", 1, false, true, 1, 36 },
        { "sync_lead.wav", 3, true, false, 1, 60 },
        { "ring_metal.wav", 7, true, false, 1, 60 },
        { "acid_slide.wav", 12, true, false, 1, 36 },
        { "blips.wav", 13, true, false, 1, 72 },
        { "decimator.wav", 11, true, false, 1, 36 },
        { "tempo_echo.wav", 15, true, false, 1, 60 },
        { "cross_mod.wav", 14, false, true, 1, 48 },
        { "split_parts.wav", 0, false, true, 1, 36 },
    };

    bool ok = true;
    for (const auto& job : jobs)
        ok = renderFile (dir.getChildFile (job.name), job.program, job.seq, job.midi, job.channel, job.root) && ok;

    // Channel 2 should play part 2 alone in split mode.
    {
        EraAudioProcessor proc;
        proc.setCurrentProgram (3);
        setPlain (proc, "playmode", 0.f);
        setPlain (proc, "route", 1.f);
        auto notes = riff (2, 60, 44100.0, 128.0);
        auto buffer = render (proc, 4.0, notes);
        Stats stats;
        accumulate (stats, buffer);
        std::cout << "split ch2 peak " << stats.peak << "\n";
        ok = ok && stats.finite && stats.peak > 0.02f;
        ok = writeWav (dir.getChildFile ("sync_part2_ch2.wav"), buffer, 44100.0) && ok;
    }

    return ok ? 0 : 1;
}
