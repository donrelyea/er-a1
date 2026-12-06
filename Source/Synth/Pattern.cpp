#include "Patch.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace era {
namespace {

void appendStep (std::string& out, const Step& step, float motion)
{
    char buf[96];
    std::snprintf (buf, sizeof (buf), "%d,%.4f,%d,%.5f;",
                   step.pitch,
                   static_cast<double> (step.gate),
                   (step.on ? 1 : 0) | (step.accent ? 2 : 0) | (step.glide ? 4 : 0),
                   static_cast<double> (motion));
    out += buf;
}

bool readStep (const char*& p, Step& step, float& motion)
{
    if (p == nullptr || *p == '\0' || *p == '|')
        return false;
    char* end = nullptr;
    const long pitch = std::strtol (p, &end, 10);
    if (end == p || *end != ',')
        return false;
    p = end + 1;
    const float gate = std::strtof (p, &end);
    if (end == p || *end != ',')
        return false;
    p = end + 1;
    const long flags = std::strtol (p, &end, 10);
    if (end == p || *end != ',')
        return false;
    p = end + 1;
    motion = std::strtof (p, &end);
    if (end == p)
        return false;
    p = end;
    if (*p == ';')
        ++p;
    step.pitch = static_cast<int> (std::clamp (pitch, 0L, 127L));
    step.gate = std::clamp (gate, 0.05f, 64.f);
    step.on = (flags & 1) != 0;
    step.accent = (flags & 2) != 0;
    step.glide = (flags & 4) != 0;
    motion = std::clamp (motion, 0.f, 1.f);
    return true;
}

} // namespace

std::string serializeSequence (const PartSeq& a, const PartSeq& b)
{
    std::string out;
    out.reserve (64 * 2 * 28);
    for (int i = 0; i < kMaxSteps; ++i)
        appendStep (out, a.steps[i], a.motion[i]);
    out += '|';
    for (int i = 0; i < kMaxSteps; ++i)
        appendStep (out, b.steps[i], b.motion[i]);
    return out;
}

bool deserializeSequence (const std::string& text, PartSeq& a, PartSeq& b)
{
    const char* p = text.c_str();
    PartSeq nextA;
    PartSeq nextB;
    for (int i = 0; i < kMaxSteps; ++i)
        if (! readStep (p, nextA.steps[i], nextA.motion[i]))
            return false;
    if (*p != '|')
        return false;
    ++p;
    for (int i = 0; i < kMaxSteps; ++i)
        if (! readStep (p, nextB.steps[i], nextB.motion[i]))
            return false;
    a = nextA;
    b = nextB;
    return true;
}

} // namespace era
