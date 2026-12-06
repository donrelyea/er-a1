#include "MidiFileWriter.h"

#include <algorithm>
#include <cmath>

namespace era {
namespace {

void write16 (std::vector<uint8_t>& o, uint16_t v)
{
    o.push_back (static_cast<uint8_t> ((v >> 8) & 0xff));
    o.push_back (static_cast<uint8_t> (v & 0xff));
}

void write32 (std::vector<uint8_t>& o, uint32_t v)
{
    o.push_back (static_cast<uint8_t> ((v >> 24) & 0xff));
    o.push_back (static_cast<uint8_t> ((v >> 16) & 0xff));
    o.push_back (static_cast<uint8_t> ((v >> 8) & 0xff));
    o.push_back (static_cast<uint8_t> (v & 0xff));
}

void writeVLQ (std::vector<uint8_t>& o, uint32_t value)
{
    uint32_t buffer = value & 0x7fu;
    while ((value >>= 7) != 0)
    {
        buffer <<= 8;
        buffer |= (value & 0x7fu) | 0x80u;
    }
    while (true)
    {
        o.push_back (static_cast<uint8_t> (buffer & 0xffu));
        if ((buffer & 0x80u) != 0)
            buffer >>= 8;
        else
            break;
    }
}

struct Event {
    uint32_t tick = 0;
    int order = 1;
    std::vector<uint8_t> bytes;
};

void addBytes (Event& e, std::initializer_list<uint8_t> b)
{
    e.bytes.insert (e.bytes.end(), b.begin(), b.end());
}

Event metaText (uint32_t tick, uint8_t type, const std::string& text, int order)
{
    Event e;
    e.tick = tick;
    e.order = order;
    e.bytes.push_back (0xff);
    e.bytes.push_back (type);
    writeVLQ (e.bytes, static_cast<uint32_t> (text.size()));
    e.bytes.insert (e.bytes.end(), text.begin(), text.end());
    return e;
}

uint32_t toTick (double beat)
{
    if (beat <= 0)
        return 0;
    return static_cast<uint32_t> (std::llround (beat * 960.0));
}

void addNotes (std::vector<Event>& ev, const std::vector<MidiNote>& notes)
{
    for (const auto& n : notes)
    {
        const int pitch = std::clamp (n.pitch, 0, 127);
        const int vel = std::clamp (n.velocity, 1, 127);
        const int channel = std::clamp (n.channel, 0, 15);
        const uint32_t on = toTick (n.startBeats);
        uint32_t off = toTick (n.startBeats + std::max (0.03, n.lengthBeats));
        if (off <= on)
            off = on + 1;
        Event a;
        a.tick = on;
        a.order = 2;
        addBytes (a, { static_cast<uint8_t> (0x90 | channel), static_cast<uint8_t> (pitch), static_cast<uint8_t> (vel) });
        ev.push_back (std::move (a));
        Event b;
        b.tick = off;
        b.order = 0;
        addBytes (b, { static_cast<uint8_t> (0x80 | channel), static_cast<uint8_t> (pitch), 0 });
        ev.push_back (std::move (b));
    }
}

std::vector<uint8_t> encodeTrack (std::vector<Event> ev)
{
    std::sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) {
        if (a.tick != b.tick)
            return a.tick < b.tick;
        return a.order < b.order;
    });
    std::vector<uint8_t> data;
    uint32_t last = 0;
    for (const auto& e : ev)
    {
        const uint32_t delta = e.tick >= last ? e.tick - last : 0;
        writeVLQ (data, delta);
        last = std::max (last, e.tick);
        data.insert (data.end(), e.bytes.begin(), e.bytes.end());
    }
    writeVLQ (data, 0);
    data.push_back (0xff);
    data.push_back (0x2f);
    data.push_back (0x00);

    std::vector<uint8_t> chunk;
    chunk.push_back ('M');
    chunk.push_back ('T');
    chunk.push_back ('r');
    chunk.push_back ('k');
    write32 (chunk, static_cast<uint32_t> (data.size()));
    chunk.insert (chunk.end(), data.begin(), data.end());
    return chunk;
}

std::vector<Event> tempoTrack (float bpm, const std::string& name)
{
    std::vector<Event> ev;
    const float clamped = std::clamp (bpm, 20.f, 300.f);
    const uint32_t us = static_cast<uint32_t> (std::llround (60000000.0 / static_cast<double> (clamped)));
    Event tempo;
    tempo.tick = 0;
    tempo.order = 0;
    tempo.bytes = { 0xff, 0x51, 0x03,
                    static_cast<uint8_t> ((us >> 16) & 0xff),
                    static_cast<uint8_t> ((us >> 8) & 0xff),
                    static_cast<uint8_t> (us & 0xff) };
    ev.push_back (std::move (tempo));
    Event sig;
    sig.tick = 0;
    sig.order = 1;
    sig.bytes = { 0xff, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08 };
    ev.push_back (std::move (sig));
    ev.push_back (metaText (0, 0x03, name, 2));
    return ev;
}

} // namespace

std::vector<MidiNote> sequenceNotes (const PartSeq& seq, int nSteps, float swing, int channel)
{
    std::vector<MidiNote> notes;
    nSteps = std::clamp (nSteps, 1, kMaxSteps);
    for (int i = 0; i < nSteps; ++i)
    {
        const Step& step = seq.steps[i];
        if (! step.on)
            continue;
        MidiNote n;
        n.channel = channel;
        n.pitch = std::clamp (step.pitch, 0, 127);
        n.velocity = step.accent ? 112 : 96;
        n.startBeats = stepStartQuarters (i, swing);
        n.lengthBeats = std::max (0.03, static_cast<double> (step.gate) * 0.25);
        if (step.glide)
            n.lengthBeats += 0.04;
        notes.push_back (n);
    }
    return notes;
}

std::vector<uint8_t> writeMidi (const std::vector<MidiNote>& notes, float bpm, const std::string& name)
{
    bool multi = false;
    int firstChannel = notes.empty() ? 0 : notes.front().channel;
    for (const auto& n : notes)
        if (n.channel != firstChannel)
            multi = true;

    std::vector<std::vector<uint8_t>> tracks;
    if (! multi)
    {
        auto ev = tempoTrack (bpm, name.empty() ? "ER-A1" : name);
        addNotes (ev, notes);
        tracks.push_back (encodeTrack (std::move (ev)));
    }
    else
    {
        tracks.push_back (encodeTrack (tempoTrack (bpm, name.empty() ? "ER-A1" : name)));
        for (int ch = 0; ch < 16; ++ch)
        {
            std::vector<MidiNote> part;
            for (const auto& n : notes)
                if (n.channel == ch)
                    part.push_back (n);
            if (part.empty())
                continue;
            std::vector<Event> ev;
            ev.push_back (metaText (0, 0x03, ch == 0 ? "Part 1" : "Part 2", 0));
            addNotes (ev, part);
            tracks.push_back (encodeTrack (std::move (ev)));
        }
    }

    std::vector<uint8_t> file;
    file.push_back ('M');
    file.push_back ('T');
    file.push_back ('h');
    file.push_back ('d');
    write32 (file, 6);
    write16 (file, static_cast<uint16_t> (multi ? 1 : 0));
    write16 (file, static_cast<uint16_t> (tracks.size()));
    write16 (file, 960);
    for (const auto& t : tracks)
        file.insert (file.end(), t.begin(), t.end());
    return file;
}

std::vector<uint8_t> exportPatternMidi (const PartSeq& a, const PartSeq& b, int which, int bars, float swing, float bpm)
{
    const int n = patternSteps (bars);
    std::vector<MidiNote> notes;
    std::string name = "ER-A1";
    if (which == 0)
    {
        notes = sequenceNotes (a, n, swing, 0);
        name = "ER-A1 Part 1";
    }
    else if (which == 1)
    {
        notes = sequenceNotes (b, n, swing, 1);
        name = "ER-A1 Part 2";
    }
    else
    {
        notes = sequenceNotes (a, n, swing, 0);
        auto second = sequenceNotes (b, n, swing, 1);
        notes.insert (notes.end(), second.begin(), second.end());
        name = "ER-A1 Both";
    }
    return writeMidi (notes, bpm, name);
}

} // namespace era
