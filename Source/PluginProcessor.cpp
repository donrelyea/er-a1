#include "PluginProcessor.h"

#include "Midi/MidiFileWriter.h"
#include "ParamIDs.h"
#include "Synth/Presets.h"

#include <algorithm>
#include <cmath>

namespace {

juce::String partId (int part, const char* leaf)
{
    return juce::String (eraid::pid (part, leaf));
}

} // namespace

EraAudioProcessor::EraAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ERA1", createLayout())
{
    const auto& init = era::patchAt (0);
    seq[0] = init.seq[0];
    seq[1] = init.seq[1];
}

EraAudioProcessor::~EraAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout EraAudioProcessor::createLayout()
{
    using namespace eraid;
    const auto& init = era::patchAt (0);
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto addFloat = [&] (const juce::String& id, const juce::String& name, float min, float max, float value) {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (min, max), value,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) {
                    if (std::abs (v - std::round (v)) < 0.05f)
                        return juce::String (std::lround (v));
                    return juce::String (v, 1);
                })
                .withValueFromStringFunction ([] (const juce::String& text) { return text.getFloatValue(); })));
    };
    auto addChoice = [&] (const juce::String& id, const juce::String& name, const juce::StringArray& items, int value) {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, value));
    };
    auto addBool = [&] (const juce::String& id, const juce::String& name, bool value) {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, value));
    };

    const juce::StringArray waves { "Saw", "Square", "Triangle" };
    const juce::StringArray mods { "Off", "Ring", "Sync", "Deci", "Xmod" };
    const juce::StringArray fx { "Delay", "Chorus" };
    const juce::StringArray modTypes { "Off", "Triangle", "Saw", "Square", "S&H", "EG" };
    const juce::StringArray dests { "Pitch", "Cutoff", "OSC2", "Level" };
    const juce::StringArray motionModes { "Off", "Smooth", "Trig Hold" };
    const juce::StringArray targets { "Cutoff", "Resonance", "EG Int", "Decay", "OSC2 Pitch", "Balance", "Level", "FX Depth", "FX Time", "Portamento" };

    for (int part = 0; part < 2; ++part)
    {
        const auto& s = init.sound[part];
        const juce::String label = part == 0 ? "Part 1 " : "Part 2 ";
        addFloat (partId (part, portamento), label + "Portamento", 0.f, 100.f, s.portamento);
        addFloat (partId (part, balance), label + "OSC Balance", 0.f, 100.f, s.balance);
        addFloat (partId (part, osc2), label + "OSC2 Pitch", -12.f, 48.f, s.osc2Pitch);
        addChoice (partId (part, wave1), label + "OSC1 Wave", waves, s.wave1);
        addChoice (partId (part, wave2), label + "OSC2 Wave", waves, s.wave2);
        addChoice (partId (part, oscmod), label + "OSC Mod", mods, s.oscMod);
        addFloat (partId (part, cutoff), label + "Cutoff", 0.f, 100.f, s.cutoff);
        addFloat (partId (part, resonance), label + "Resonance", 0.f, 100.f, s.resonance);
        addFloat (partId (part, eg), label + "EG Int", -100.f, 100.f, s.egInt);
        addFloat (partId (part, decay), label + "Decay", 0.f, 100.f, s.decay);
        addBool (partId (part, distort), label + "Distortion", s.distortion);
        addFloat (partId (part, level), label + "Level", 0.f, 100.f, s.level);
        addFloat (partId (part, vel), label + "Velocity", 0.f, 100.f, s.velocity);
        addFloat (partId (part, pan), label + "Pan", -100.f, 100.f, s.pan);
        addChoice (partId (part, fxtype), label + "Effect", fx, s.effect);
        addFloat (partId (part, fxdepth), label + "FX Depth", 0.f, 100.f, s.fxDepth);
        addFloat (partId (part, fxtime), label + "FX Time", 0.f, 100.f, s.fxTime);
        addChoice (partId (part, modtype), label + "Mod Type", modTypes, s.modType);
        addChoice (partId (part, moddest), label + "Mod Dest", dests, s.modDest);
        addFloat (partId (part, modspeed), label + "Mod Speed", 0.f, 100.f, s.modSpeed);
        addFloat (partId (part, moddepth), label + "Mod Depth", 0.f, 100.f, s.modDepth);
        addBool (partId (part, modsync), label + "Mod Sync", s.modSync);
        addChoice (partId (part, motion), label + "Motion", motionModes, s.motion);
        addChoice (partId (part, motiontarget), label + "Motion Target", targets, s.motionTarget);
    }

    addChoice (playmode, "Play Mode", juce::StringArray { "MIDI", "Sequencer", "Both" }, era::kDefaultPlayMode);
    addChoice (route, "MIDI Route", juce::StringArray { "Layer", "Split" }, era::kDefaultRoute);
    juce::StringArray channels { "All" };
    for (int ch = 1; ch <= 16; ++ch)
        channels.add (juce::String (ch));
    addChoice (layerch, "Layer Channel", channels, era::kDefaultLayerChannel);
    addFloat (master, "Master", 0.f, 100.f, 78.f);
    addFloat (swing, "Swing", 50.f, 75.f, init.swing);
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { length, 1 }, "Length", 1, 4, init.lengthBars));
    addFloat (tempo, "Tempo", 20.f, 300.f, init.tempo);
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { bend, 1 }, "Bend Range", 0, 12, 2));
    addBool (run, "Run", false);
    return layout;
}

juce::RangedAudioParameter* EraAudioProcessor::findParam (const juce::String& id) const
{
    return dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id));
}

void EraAudioProcessor::setPlain (const juce::String& id, float plain)
{
    if (auto* p = findParam (id))
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

float EraAudioProcessor::readPlain (const char* id) const
{
    if (auto* p = findParam (id))
        return p->convertFrom0to1 (p->getValue());
    return 0.f;
}

float EraAudioProcessor::readPart (int part, const char* leaf) const
{
    if (auto* p = findParam (partId (part, leaf)))
        return p->convertFrom0to1 (p->getValue());
    return 0.f;
}

era::PartSound EraAudioProcessor::readSound (int part) const
{
    using namespace eraid;
    era::PartSound s;
    s.portamento = readPart (part, portamento);
    s.balance = readPart (part, balance);
    s.osc2Pitch = readPart (part, osc2);
    s.wave1 = (int) std::lround (readPart (part, wave1));
    s.wave2 = (int) std::lround (readPart (part, wave2));
    s.oscMod = (int) std::lround (readPart (part, oscmod));
    s.cutoff = readPart (part, cutoff);
    s.resonance = readPart (part, resonance);
    s.egInt = readPart (part, eg);
    s.decay = readPart (part, decay);
    s.distortion = readPart (part, distort) > 0.5f;
    s.level = readPart (part, level);
    s.velocity = readPart (part, vel);
    s.pan = readPart (part, pan);
    s.effect = (int) std::lround (readPart (part, fxtype));
    s.fxDepth = readPart (part, fxdepth);
    s.fxTime = readPart (part, fxtime);
    s.modType = (int) std::lround (readPart (part, modtype));
    s.modDest = (int) std::lround (readPart (part, moddest));
    s.modSpeed = readPart (part, modspeed);
    s.modDepth = readPart (part, moddepth);
    s.modSync = readPart (part, modsync) > 0.5f;
    s.motion = (int) std::lround (readPart (part, motion));
    s.motionTarget = (int) std::lround (readPart (part, motiontarget));
    return s;
}

void EraAudioProcessor::applyPatch (int index)
{
    using namespace eraid;
    const auto& patch = era::patchAt (index);
    for (int part = 0; part < 2; ++part)
    {
        const auto& s = patch.sound[part];
        setPlain (partId (part, portamento), s.portamento);
        setPlain (partId (part, balance), s.balance);
        setPlain (partId (part, osc2), s.osc2Pitch);
        setPlain (partId (part, wave1), (float) s.wave1);
        setPlain (partId (part, wave2), (float) s.wave2);
        setPlain (partId (part, oscmod), (float) s.oscMod);
        setPlain (partId (part, cutoff), s.cutoff);
        setPlain (partId (part, resonance), s.resonance);
        setPlain (partId (part, eg), s.egInt);
        setPlain (partId (part, decay), s.decay);
        setPlain (partId (part, distort), s.distortion ? 1.f : 0.f);
        setPlain (partId (part, level), s.level);
        setPlain (partId (part, vel), s.velocity);
        setPlain (partId (part, pan), s.pan);
        setPlain (partId (part, fxtype), (float) s.effect);
        setPlain (partId (part, fxdepth), s.fxDepth);
        setPlain (partId (part, fxtime), s.fxTime);
        setPlain (partId (part, modtype), (float) s.modType);
        setPlain (partId (part, moddest), (float) s.modDest);
        setPlain (partId (part, modspeed), s.modSpeed);
        setPlain (partId (part, moddepth), s.modDepth);
        setPlain (partId (part, modsync), s.modSync ? 1.f : 0.f);
        setPlain (partId (part, motion), (float) s.motion);
        setPlain (partId (part, motiontarget), (float) s.motionTarget);
    }
    setPlain (swing, patch.swing);
    setPlain (length, (float) patch.lengthBars);
    setPlain (tempo, patch.tempo);
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        seq[0] = patch.seq[0];
        seq[1] = patch.seq[1];
    }
}

void EraAudioProcessor::prepareToPlay (double rate, int)
{
    sampleRate = rate > 1000.0 ? rate : 44100.0;
    voices[0].prepare (sampleRate);
    voices[1].prepare (sampleRate);
    silenceVoices();
    prepared = true;
}

void EraAudioProcessor::releaseResources()
{
    prepared = false;
    silenceVoices();
}

bool EraAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled())
        return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void EraAudioProcessor::silenceVoices()
{
    voices[0].allOff();
    voices[1].allOff();
    seqHeld[0] = seqHeld[1] = false;
    lastStep = -1;
    playhead.store (-1);
    bendSemi[0] = bendSemi[1] = 0.f;
    sustainDown[0] = sustainDown[1] = false;
}

void EraAudioProcessor::releaseSequencerNotes()
{
    for (int part = 0; part < 2; ++part)
    {
        if (! seqHeld[part])
            continue;
        voices[part].noteOff (seqNote[part]);
        seqHeld[part] = false;
    }
    lastStep = -1;
    playhead.store (-1);
}

void EraAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chs = buffer.getNumChannels();
    for (int c = 0; c < chs; ++c)
        buffer.clear (c, 0, n);
    if (! prepared || n <= 0 || sampleRate <= 0.0)
        return;

    using namespace eraid;
    const int mode = (int) std::lround (readPlain (playmode));
    const int route = (int) std::lround (readPlain (eraid::route));
    const int layer = (int) std::lround (readPlain (layerch));
    const bool seqOn = era::sequencerEnabled (mode);
    const bool notesOn = era::midiNotesEnabled (mode);
    const bool runOn = readPlain (run) > 0.5f;
    const int bars = (int) std::lround (readPlain (length));
    const float swingAmt = readPlain (swing);
    const int bendRange = (int) std::lround (readPlain (bend));
    float bpm = readPlain (tempo);

    bool host = false;
    double ppq = internalPpq;
    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            host = pos->getIsPlaying();
            if (auto b = pos->getBpm())
                if (*b > 1.0)
                    bpm = (float) *b;
            if (host)
                if (auto q = pos->getPpqPosition())
                    ppq = *q;
        }
    }
    hostPlaying.store (host);
    bpm = std::clamp (bpm, 10.f, 400.f);
    liveBpm.store (bpm);

    if (mode != lastMode)
    {
        silenceVoices();
        lastMode = mode;
    }

    const bool running = seqOn && (host || runOn);
    if (runOn && ! prevRun && ! host)
        internalPpq = 0.0;
    prevRun = runOn;
    if (! host && runOn && seqOn)
        ppq = internalPpq;

    const double ppqPerSample = (static_cast<double> (bpm) / 60.0) / sampleRate;
    if (running && host && std::abs (ppq - expectedPpq) > 0.5 && lastStep >= 0)
        releaseSequencerNotes();
    if (! running)
        releaseSequencerNotes();

    era::PartSeq local[2];
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        local[0] = seq[0];
        local[1] = seq[1];
    }
    const auto sound0 = readSound (0);
    const auto sound1 = readSound (1);
    const era::PartSound sounds[2] = { sound0, sound1 };

    struct Ev
    {
        int sample = 0;
        int part = 0;
        int kind = 0; // 0 off, 1 on, 2 sustain, 3 all off, 4 bend
        int note = 0;
        float value = 0.f;
        bool glide = false;
        bool accent = false;
    };
    Ev events[256];
    int nEv = 0;
    auto push = [&] (Ev e) {
        if (nEv < 256)
            events[nEv++] = e;
    };

    int r = previewRead.load (std::memory_order_relaxed);
    const int w = previewWrite.load (std::memory_order_acquire);
    while (r != w)
    {
        const auto item = preview[r];
        Ev e;
        e.sample = 0;
        e.part = item.part;
        e.kind = item.on ? 1 : 0;
        e.note = item.note;
        e.value = 0.85f;
        push (e);
        r = (r + 1) & 127;
    }
    previewRead.store (r, std::memory_order_release);

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int sample = juce::jlimit (0, n - 1, meta.samplePosition);
        const int channel = msg.getChannel();
        const auto hit = era::routeChannel (route, layer, channel);
        auto each = [&] (auto&& fn) {
            if (hit.part1)
                fn (0);
            if (hit.part2)
                fn (1);
        };
        if (msg.isNoteOn() && notesOn)
        {
            each ([&] (int part) {
                Ev e;
                e.sample = sample;
                e.part = part;
                e.kind = 1;
                e.note = msg.getNoteNumber();
                e.value = msg.getFloatVelocity();
                push (e);
            });
        }
        else if (msg.isNoteOff (true) && notesOn)
        {
            each ([&] (int part) {
                Ev e;
                e.sample = sample;
                e.part = part;
                e.kind = 0;
                e.note = msg.getNoteNumber();
                push (e);
            });
        }
        else if (msg.isPitchWheel())
        {
            const float semi = ((msg.getPitchWheelValue() - 8192) / 8192.f) * (float) bendRange;
            each ([&] (int part) {
                Ev e;
                e.sample = sample;
                e.part = part;
                e.kind = 4;
                e.value = semi;
                push (e);
            });
        }
        else if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            if (cc == 64)
            {
                each ([&] (int part) {
                    Ev e;
                    e.sample = sample;
                    e.part = part;
                    e.kind = 2;
                    e.value = msg.getControllerValue() >= 64 ? 1.f : 0.f;
                    push (e);
                });
            }
            else if (cc == 120 || cc == 123)
            {
                each ([&] (int part) {
                    Ev e;
                    e.sample = sample;
                    e.part = part;
                    e.kind = 3;
                    push (e);
                });
            }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            each ([&] (int part) {
                Ev e;
                e.sample = sample;
                e.part = part;
                e.kind = 3;
                push (e);
            });
        }
    }

    std::sort (events, events + nEv, [] (const Ev& a, const Ev& b) {
        if (a.sample != b.sample)
            return a.sample < b.sample;
        return a.kind < b.kind;
    });

    float* left = buffer.getWritePointer (0);
    float* right = chs > 1 ? buffer.getWritePointer (1) : nullptr;
    const int nSteps = era::patternSteps (bars);
    const double patternQ = era::patternQuarters (bars);
    int evIndex = 0;
    float peak0 = 0.f, peak1 = 0.f;
    const float masterGain = readPlain (master) / 100.f;

    for (int i = 0; i < n; ++i)
    {
        while (evIndex < nEv && events[evIndex].sample <= i)
        {
            const Ev& e = events[evIndex++];
            if (e.part < 0 || e.part > 1)
                continue;
            if (e.kind == 1)
                voices[e.part].noteOn (e.note, e.value, false, e.glide, e.accent);
            else if (e.kind == 0)
                voices[e.part].noteOff (e.note);
            else if (e.kind == 2)
            {
                sustainDown[e.part] = e.value > 0.5f;
                voices[e.part].setSustain (sustainDown[e.part]);
            }
            else if (e.kind == 3)
            {
                voices[e.part].allOff();
                seqHeld[e.part] = false;
            }
            else if (e.kind == 4)
                bendSemi[e.part] = e.value;
        }

        const double q = ppq + i * ppqPerSample;
        if (running)
        {
            const double pos = era::wrapPositive (q, patternQ);
            const int step = era::stepAtQuarters (pos, swingAmt, nSteps);
            if (step != lastStep)
            {
                lastStep = step;
                playhead.store (step);
                for (int part = 0; part < 2; ++part)
                {
                    const auto& st = local[part].steps[step];
                    if (! st.on)
                        continue;
                    const bool overlap = seqHeld[part] && q + 1.0e-5 < gateOffPpq[part];
                    const float vel = st.accent ? 1.f : 0.82f;
                    if (overlap && seqNote[part] == st.pitch)
                    {
                        gateOffPpq[part] = q + std::max (0.05f, st.gate) * 0.25;
                    }
                    else if (overlap)
                    {
                        const int old = seqNote[part];
                        voices[part].noteOn (st.pitch, vel, true, st.glide, st.accent);
                        if (old != st.pitch)
                            voices[part].noteOff (old);
                        seqHeld[part] = true;
                        seqNote[part] = st.pitch;
                        gateOffPpq[part] = q + std::max (0.05f, st.gate) * 0.25;
                        holdStep[part] = step;
                    }
                    else
                    {
                        if (seqHeld[part])
                            voices[part].noteOff (seqNote[part]);
                        voices[part].noteOn (st.pitch, vel, false, st.glide, st.accent);
                        seqHeld[part] = true;
                        seqNote[part] = st.pitch;
                        gateOffPpq[part] = q + std::max (0.05f, st.gate) * 0.25;
                        holdStep[part] = step;
                    }
                }
            }
            for (int part = 0; part < 2; ++part)
            {
                if (seqHeld[part] && q >= gateOffPpq[part])
                {
                    voices[part].noteOff (seqNote[part]);
                    seqHeld[part] = false;
                }
            }
        }

        float mixedL = 0.f;
        float mixedR = 0.f;
        for (int part = 0; part < 2; ++part)
        {
            const double pos = era::wrapPositive (q, patternQ);
            const int straight = juce::jlimit (0, nSteps - 1, (int) std::floor (pos / 0.25));
            const float frac = (float) (pos / 0.25 - std::floor (pos / 0.25));
            const float norm = era::motionAt (local[part].motion, nSteps, sounds[part].motion, straight, frac, holdStep[part]);
            const bool motionOn = running && sounds[part].motion != 0;
            const float y = voices[part].render (sounds[part], bendSemi[part], bpm, q, motionOn, norm);
            const float pan = juce::jlimit (-1.f, 1.f, sounds[part].pan / 100.f);
            const float angle = (pan + 1.f) * 0.5f * juce::MathConstants<float>::halfPi;
            mixedL += y * std::cos (angle);
            mixedR += y * std::sin (angle);
            const float a = std::fabs (y);
            if (part == 0)
                peak0 = std::max (peak0, a);
            else
                peak1 = std::max (peak1, a);
        }
        auto shape = [] (float x) {
            if (! std::isfinite (x))
                return 0.f;
            return std::tanh (x * 1.15f);
        };
        const float l = shape (mixedL * masterGain);
        const float r = shape (mixedR * masterGain);
        if (right != nullptr)
        {
            left[i] = l;
            right[i] = r;
        }
        else
            left[i] = 0.5f * (l + r);
    }

    meters[0].store (peak0);
    meters[1].store (peak1);
    const double end = ppq + n * ppqPerSample;
    expectedPpq = end;
    if (! host && runOn && seqOn)
        internalPpq = end;
    else if (host)
        internalPpq = end;
}

void EraAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    buffer.clear();
    silenceVoices();
}

int EraAudioProcessor::getNumPrograms()
{
    return era::patchCount();
}

int EraAudioProcessor::getCurrentProgram()
{
    return program;
}

void EraAudioProcessor::setCurrentProgram (int index)
{
    if (applying)
        return;
    index = juce::jlimit (0, era::patchCount() - 1, index);
    applying = true;
    program = index;
    applyPatch (index);
    applying = false;
}

const juce::String EraAudioProcessor::getProgramName (int index)
{
    return era::patchAt (index).name;
}

void EraAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = apvts.copyState();
    era::PartSeq a, b;
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        a = seq[0];
        b = seq[1];
    }
    tree.setProperty ("prog", program, nullptr);
    tree.setProperty ("seq", juce::String (era::serializeSequence (a, b)), nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void EraAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid())
        return;
    apvts.replaceState (tree);
    program = juce::jlimit (0, era::patchCount() - 1, (int) tree.getProperty ("prog", program));
    era::PartSeq a, b;
    if (era::deserializeSequence (tree.getProperty ("seq").toString().toStdString(), a, b))
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        seq[0] = a;
        seq[1] = b;
    }
}

era::Step EraAudioProcessor::getStep (int part, int index) const
{
    era::Step step;
    if (part < 0 || part > 1 || index < 0 || index >= era::kMaxSteps)
        return step;
    const juce::SpinLock::ScopedLockType lock (seqLock);
    return seq[part].steps[index];
}

void EraAudioProcessor::setStep (int part, int index, era::Step step)
{
    if (part < 0 || part > 1 || index < 0 || index >= era::kMaxSteps)
        return;
    step.pitch = juce::jlimit (0, 127, step.pitch);
    step.gate = juce::jlimit (0.05f, 8.f, step.gate);
    const juce::SpinLock::ScopedLockType lock (seqLock);
    seq[part].steps[index] = step;
}

bool EraAudioProcessor::atOriginalValue() const
{
    using namespace eraid;
    const auto& patch = era::patchAt (program);
    auto near = [this] (const juce::String& id, float plain) {
        if (auto* p = findParam (id))
            return std::fabs (p->getValue() - p->convertTo0to1 (plain)) < 0.02f;
        return true;
    };
    const char* leaves[] = { portamento, balance, osc2, wave1, wave2, oscmod, cutoff, resonance, eg, decay,
                             distort, level, vel, pan, fxtype, fxdepth, fxtime, modtype, moddest, modspeed,
                             moddepth, modsync, motion, motiontarget };
    for (int part = 0; part < 2; ++part)
    {
        const auto& s = patch.sound[part];
        const float values[] = {
            s.portamento, s.balance, s.osc2Pitch, (float) s.wave1, (float) s.wave2, (float) s.oscMod,
            s.cutoff, s.resonance, s.egInt, s.decay, s.distortion ? 1.f : 0.f, s.level, s.velocity, s.pan,
            (float) s.effect, s.fxDepth, s.fxTime, (float) s.modType, (float) s.modDest, s.modSpeed,
            s.modDepth, s.modSync ? 1.f : 0.f, (float) s.motion, (float) s.motionTarget
        };
        for (size_t i = 0; i < sizeof (leaves) / sizeof (leaves[0]); ++i)
            if (! near (partId (part, leaves[i]), values[i]))
                return false;
    }
    return near (swing, patch.swing) && near (length, (float) patch.lengthBars) && near (tempo, patch.tempo);
}

void EraAudioProcessor::previewNote (int part, int note, bool on)
{
    if (part < 0 || part > 1 || note < 0 || note > 127)
        return;
    const int w = previewWrite.load (std::memory_order_relaxed);
    const int next = (w + 1) & 127;
    if (next == previewRead.load (std::memory_order_acquire))
        return;
    preview[w] = { part, note, on ? 1 : 0 };
    previewWrite.store (next, std::memory_order_release);
}

bool EraAudioProcessor::writeMidiFile (int which, const juce::File& dest)
{
    era::PartSeq a, b;
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        a = seq[0];
        b = seq[1];
    }
    const int bars = (int) std::lround (readPlain (eraid::length));
    const float swingAmt = readPlain (eraid::swing);
    const float bpm = liveBpm.load();
    const auto bytes = era::exportPatternMidi (a, b, which, bars, swingAmt, bpm);
    return dest.replaceWithData (bytes.data(), bytes.size());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EraAudioProcessor();
}
