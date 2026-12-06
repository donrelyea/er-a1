#include "Voice.h"

#include <cmath>

namespace era {
namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

float san (float x) noexcept
{
    return std::isfinite (x) ? x : 0.f;
}

float polyblep (float t, float dt) noexcept
{
    if (dt <= 0.f)
        return 0.f;
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.f;
    }
    if (t > 1.f - dt)
    {
        t = (t - 1.f) / dt;
        return t * t + t + t + 1.f;
    }
    return 0.f;
}

float decaySeconds (float knob) noexcept
{
    const float n = std::clamp (knob, 0.f, 100.f) / 100.f;
    if (n <= 0.0001f)
        return 0.0004f;
    return 0.004f * std::pow (2500.f, n);
}

float cutoffHz (float knob) noexcept
{
    const float n = std::clamp (knob, 0.f, 100.f) / 100.f;
    return 8.f * std::pow (2500.f, n);
}

float coef (float seconds, double sr) noexcept
{
    const float s = std::max (0.00005f, seconds);
    return 1.f - std::exp (-1.f / (s * static_cast<float> (sr)));
}

const float kDelayMults[16] = {
    0.25f, 1.f / 3.f, 0.5f, 2.f / 3.f, 0.75f, 1.f, 4.f / 3.f, 1.5f,
    2.f, 2.5f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f
};

} // namespace

float Voice::nextRand()
{
    rng = rng * 1664525u + 1013904223u;
    return static_cast<float> (static_cast<int> (rng >> 9) & 65535) / 32768.f - 1.f;
}

void Voice::prepare (double sampleRate)
{
    sr = sampleRate > 1000.0 ? sampleRate : 44100.0;
    const int delayN = std::max (64, static_cast<int> (sr * 3.0));
    const int chorusN = std::max (64, static_cast<int> (sr * 0.08));
    delay.assign (static_cast<size_t> (delayN), 0.f);
    chorus.assign (static_cast<size_t> (chorusN), 0.f);
    reset();
}

void Voice::reset()
{
    keys.clear();
    ampGate = false;
    havePitch = false;
    pitchTau = 0.f;
    eg = 0.f;
    blip = 0.f;
    amp = 0.f;
    osc1Phase = 0.f;
    osc2Phase = 0.2f;
    deciPhase = 0.f;
    deciHeld = 0.f;
    lfoPhase = 0.f;
    lfoLast = 0.f;
    shValue = 0.f;
    z1 = z2 = z3 = z4 = 0.f;
    dcIn = dcOut = 0.f;
    delayWrite = 0;
    chorusWrite = 0;
    chorusPhase = 0.f;
    std::fill (delay.begin(), delay.end(), 0.f);
    std::fill (chorus.begin(), chorus.end(), 0.f);
}

void Voice::noteOn (int note, float velocity, bool legato, bool glide, bool accent)
{
    const auto result = keys.noteOn (note);
    if (! result.changed)
        return;
    const bool tie = result.legato || legato;
    pitchTarget = static_cast<float> (result.note);
    const float porta = std::clamp (smPorta, 0.f, 100.f);
    float used = porta;
    if (glide)
        used = std::max (used, 38.f);
    if (! havePitch || used < 0.8f)
    {
        pitchNow = pitchTarget;
        pitchTau = 0.f;
        havePitch = true;
    }
    else
    {
        pitchTau = std::pow (used / 100.f, 1.35f) * 2.7f;
    }
    noteGain = std::clamp (velocity, 0.f, 1.f);
    accentGain = accent ? 1.42f : 1.f;
    ampGate = true;
    if (! tie)
    {
        eg = 1.f;
        blip = 1.f;
    }
}

void Voice::noteOff (int note)
{
    const auto result = keys.noteOff (note);
    if (! result.gate)
    {
        ampGate = false;
        return;
    }
    if (result.changed && result.note >= 0)
    {
        pitchTarget = static_cast<float> (result.note);
        if (smPorta < 0.8f)
        {
            pitchNow = pitchTarget;
            pitchTau = 0.f;
        }
        else if (pitchTau <= 0.f)
            pitchTau = std::pow (std::clamp (smPorta, 0.f, 100.f) / 100.f, 1.35f) * 2.7f;
        ampGate = true;
    }
}

void Voice::allOff()
{
    keys.clear();
    ampGate = false;
    blip = 0.f;
}

void Voice::setSustain (bool down)
{
    const auto result = keys.setSustain (down);
    if (! result.gate)
        ampGate = false;
}

float Voice::renderPair (const PartSound& sound, float semi, float osc2Semi)
{
    const float srF = static_cast<float> (sr);
    auto hz = [&] (float semis) {
        semis = std::clamp (semis, 0.f, 140.f);
        return std::clamp (440.f * std::pow (2.f, (semis - 69.f) / 12.f), 8.f, srF * 0.45f);
    };
    const float f1 = hz (semi);
    const float f2 = hz (semi + osc2Semi);
    const float inc1 = f1 / srF;
    const float inc2 = f2 / srF;
    const int w1 = std::clamp (sound.wave1, 0, 2);
    const int w2 = std::clamp (sound.wave2, 0, 2);

    auto waveAt = [&] (float phase, float inc, int wave, bool advance, float& store) {
        float p = phase;
        float y;
        if (wave == 2)
        {
            // Triangle has little energy above the 5th, so a naive wave plus a
            // gentle droop is enough. Saw and square use polyBLEP.
            y = 2.f * std::fabs (2.f * p - 1.f) - 1.f;
            y += polyblep (p, inc) * (inc * 4.f);
        }
        else if (wave == 1)
        {
            const float width = 0.5f;
            y = p < width ? 1.f : -1.f;
            y += polyblep (p, inc);
            float shifted = p + 1.f - width;
            if (shifted >= 1.f)
                shifted -= 1.f;
            y -= polyblep (shifted, inc);
        }
        else
        {
            y = 2.f * p - 1.f;
            y -= polyblep (p, inc);
        }
        if (advance)
        {
            store = p + inc;
            if (store >= 1.f)
                store -= std::floor (store);
        }
        return y;
    };

    const float raw1 = waveAt (osc1Phase, inc1, w1, false, osc1Phase);
    const float sine1 = std::sin (kTwoPi * osc1Phase);
    const float osc1 = (w1 == 2) ? raw1 : raw1 * 0.84f + 0.22f * sine1;
    float osc2 = waveAt (osc2Phase, inc2, w2, false, osc2Phase);

    float dry = osc1;
    float mod = osc2;
    const int mode = std::clamp (sound.oscMod, 0, 4);

    if (mode == 1)
    {
        mod = std::tanh (osc1 * osc2 * 1.7f);
    }
    else if (mode == 2)
    {
        // Hard sync: OSC1 is the master, OSC2 is the slave. OSC1's wave does not shape OSC2.
        float slave = osc2Phase;
        float master = osc1Phase;
        const float sInc = inc2;
        const float mInc = std::max (inc1, 1.0e-5f);
        float y = 0.f;
        const int slaveWave = w2 == 2 ? 0 : w2;
        auto slaveSample = [&] (float p) {
            if (slaveWave == 1)
            {
                float s = p < 0.5f ? 1.f : -1.f;
                s += polyblep (p, sInc);
                float sh = p + 0.5f;
                if (sh >= 1.f)
                    sh -= 1.f;
                s -= polyblep (sh, sInc);
                return s;
            }
            return (2.f * p - 1.f) - polyblep (p, sInc);
        };
        y = slaveSample (slave);
        slave += sInc;
        master += mInc;
        bool wrapped = false;
        float frac = 0.f;
        if (master >= 1.f)
        {
            wrapped = true;
            frac = std::clamp ((master - 1.f) / mInc, 0.f, 1.f);
            master -= std::floor (master);
        }
        if (slave >= 1.f)
            slave -= std::floor (slave);
        if (wrapped)
        {
            const float yBefore = y;
            slave = std::fmod (sInc * frac, 1.f);
            if (slave < 0.f)
                slave += 1.f;
            const float yAfter = slaveSample (slave);
            y = yBefore + (yAfter - yBefore) * frac;
        }
        osc2Phase = slave;
        osc1Phase = master;
        mod = y;
        dry = osc1;
    }
    else if (mode == 3)
    {
        deciPhase += inc2;
        if (deciPhase >= 1.f)
        {
            deciPhase -= std::floor (deciPhase);
            const float ratio = f2 / std::max (20.f, f1);
            const float bits = std::clamp (6.f + ratio * 1.4f, 6.f, 14.f);
            const float levels = std::pow (2.f, bits);
            deciHeld = std::round (osc1 * levels) / levels;
        }
        mod = deciHeld;
    }
    else if (mode == 4)
    {
        float pm = osc1Phase + osc2 * 0.42f;
        pm -= std::floor (pm);
        if (pm < 0.f)
            pm += 1.f;
        float y;
        if (w1 == 1)
        {
            y = pm < 0.5f ? 1.f : -1.f;
            y += polyblep (pm, inc1);
            float sh = pm + 0.5f;
            if (sh >= 1.f)
                sh -= 1.f;
            y -= polyblep (sh, inc1);
        }
        else if (w1 == 2)
        {
            y = 2.f * std::fabs (2.f * pm - 1.f) - 1.f;
        }
        else
        {
            y = (2.f * pm - 1.f) - polyblep (pm, inc1);
        }
        mod = std::tanh (y);
    }

    if (mode != 2)
    {
        osc1Phase += inc1;
        if (osc1Phase >= 1.f)
            osc1Phase -= std::floor (osc1Phase);
        osc2Phase += inc2;
        if (osc2Phase >= 1.f)
            osc2Phase -= std::floor (osc2Phase);
    }

    const float b = std::clamp (sound.balance, 0.f, 100.f) / 100.f;
    const float a = std::cos (b * kPi * 0.5f);
    const float c = std::sin (b * kPi * 0.5f);
    return san (dry * a + mod * c);
}

float Voice::filterSample (float x, float cutoff, float resonance)
{
    const float srF = static_cast<float> (sr);
    cutoff = std::clamp (cutoff, 5.f, srF * 0.45f);
    const float reso = std::clamp (resonance, 0.f, 1.f);
    float g = std::tan (kPi * cutoff / srF);
    g = std::clamp (g, 0.f, 6.f);
    const float ripple = 0.76f + 0.24f * std::sin (std::log (cutoff) * 1.85f);
    float k = reso * reso * 3.35f * ripple;
    k = std::clamp (k, 0.f, 3.2f);
    const float drive = 1.f + reso * 2.8f;
    x = std::tanh (x * drive);
    const float u = std::tanh (x - k * std::tanh (z4));
    const float G = g / (1.f + g);
    auto pole = [&] (float in, float& z) {
        const float v = (in - z) * G;
        const float y = v + z;
        z = y + v;
        if (! std::isfinite (z) || std::fabs (z) > 6.f)
            z = std::tanh (std::isfinite (z) ? z : 0.f);
        return y;
    };
    const float y1 = pole (u, z1);
    const float y2 = pole (y1, z2);
    const float y3 = pole (y2, z3);
    const float y4 = pole (y3, z4);
    // A little of the first stage keeps the low end from collapsing the way a dry ladder does.
    return san (y4 + y1 * (0.08f + 0.12f * (1.f - reso)));
}

float Voice::effectSample (float x, const PartSound& sound, float bpm)
{
    if (delay.empty() || chorus.empty())
        return x;
    const float depth = std::clamp (smFxDepth, 0.f, 100.f) / 100.f;
    const float time = std::clamp (smFxTime, 0.f, 100.f);
    const float srF = static_cast<float> (sr);

    auto readFrac = [] (const std::vector<float>& buf, int write, float delaySamples) {
        const int n = static_cast<int> (buf.size());
        if (n < 4)
            return 0.f;
        delaySamples = std::clamp (delaySamples, 1.f, static_cast<float> (n - 2));
        float rp = static_cast<float> (write) - delaySamples;
        while (rp < 0.f)
            rp += static_cast<float> (n);
        const int i0 = static_cast<int> (rp) % n;
        const float f = rp - std::floor (rp);
        const int i1 = (i0 + 1) % n;
        return buf[static_cast<size_t> (i0)] * (1.f - f) + buf[static_cast<size_t> (i1)] * f;
    };

    float y = x;
    if (sound.effect == 0)
    {
        float seconds;
        if (time < 8.f)
            seconds = 0.0016f + (time / 8.f) * 0.010f;
        else
        {
            const int idx = std::clamp (static_cast<int> ((time - 8.f) / 92.f * 15.99f), 0, 15);
            const float step = (60.f / std::max (20.f, bpm)) * 0.25f;
            seconds = kDelayMults[idx] * step;
            const float limit = static_cast<float> (delay.size() - 4) / srF;
            int guard = 0;
            while (seconds > limit && seconds > 0.01f && guard < 6)
            {
                seconds *= 0.5f;
                ++guard;
            }
        }
        const float fb = std::clamp (depth * 0.92f, 0.f, 0.92f);
        float d = readFrac (delay, delayWrite, seconds * srF);
        if (depth > 0.72f)
            d = std::tanh (d * (1.f + (depth - 0.72f) * 3.5f));
        delay[static_cast<size_t> (delayWrite)] = san (x + d * fb);
        delayWrite = (delayWrite + 1) % static_cast<int> (delay.size());
        y = x + d * depth * 0.85f;
    }
    else
    {
        const float rate = 0.2f * std::pow (25000.f, time / 100.f);
        chorusPhase += rate / srF;
        if (chorusPhase >= 1.f)
            chorusPhase -= std::floor (chorusPhase);
        const float lfo = std::sin (kTwoPi * chorusPhase);
        const float base = 0.0078f + (0.0013f - 0.0078f) * depth;
        const float mod = 0.0028f * (1.f - 0.45f * depth);
        const float seconds = std::max (0.0004f, base + mod * lfo);
        const float fb = depth * 0.7f;
        float d = readFrac (chorus, chorusWrite, seconds * srF);
        chorus[static_cast<size_t> (chorusWrite)] = san (x + d * fb);
        chorusWrite = (chorusWrite + 1) % static_cast<int> (chorus.size());
        y = x + (d - x * 0.15f) * depth;
    }
    return san (y);
}

float Voice::render (const PartSound& incoming, float bendSemis, float bpm, double ppq,
                     bool motionActive, float motionNorm)
{
    if (sr <= 0.0)
        return 0.f;

    PartSound sound = incoming;
    const float c = coef (0.012f, sr);
    auto smooth = [&] (float& state, float target) {
        state += (target - state) * c;
    };
    smooth (smCutoff, sound.cutoff);
    smooth (smRes, sound.resonance);
    smooth (smEg, sound.egInt);
    smooth (smDecay, sound.decay);
    smooth (smLevel, sound.level);
    smooth (smBalance, sound.balance);
    smooth (smOsc2, sound.osc2Pitch);
    smooth (smPorta, sound.portamento);
    smooth (smFxDepth, sound.fxDepth);
    smooth (smFxTime, sound.fxTime);
    smooth (smModDepth, sound.modDepth);

    if (motionActive && sound.motion != 0)
    {
        PartSound poked = sound;
        applyMotionValue (poked, sound.motionTarget, motionNorm);
        switch (sound.motionTarget)
        {
            case 0: smCutoff = poked.cutoff; break;
            case 1: smRes = poked.resonance; break;
            case 2: smEg = poked.egInt; break;
            case 3: smDecay = poked.decay; break;
            case 4: smOsc2 = poked.osc2Pitch; break;
            case 5: smBalance = poked.balance; break;
            case 6: smLevel = poked.level; break;
            case 7: smFxDepth = poked.fxDepth; break;
            case 8: smFxTime = poked.fxTime; break;
            case 9: smPorta = poked.portamento; break;
            default: break;
        }
    }

    sound.cutoff = smCutoff;
    sound.resonance = smRes;
    sound.egInt = smEg;
    sound.decay = smDecay;
    sound.level = smLevel;
    sound.balance = smBalance;
    sound.osc2Pitch = smOsc2;
    sound.portamento = smPorta;
    sound.fxDepth = smFxDepth;
    sound.fxTime = smFxTime;
    sound.modDepth = smModDepth;

    const float srF = static_cast<float> (sr);
    if (pitchTau <= 0.00008f)
        pitchNow = pitchTarget;
    else
        pitchNow += (pitchTarget - pitchNow) * coef (pitchTau, sr);

    float lfo = 0.f;
    if (sound.modType != 0 && sound.modDepth > 0.4f)
    {
        if (sound.modSync)
        {
            const float divs[7] = { 8.f, 4.f, 2.f, 1.f, 0.5f, 0.25f, 0.125f };
            const int idx = std::clamp (static_cast<int> (sound.modSpeed / 100.f * 6.99f), 0, 6);
            const float quarters = divs[idx];
            const float phase = static_cast<float> (wrapPositive (ppq / quarters, 1.0));
            if (phase < lfoLast)
                shValue = nextRand();
            lfoLast = phase;
            lfoPhase = phase;
        }
        else
        {
            const float rateHz = 0.05f * std::pow (400.f, std::clamp (sound.modSpeed, 0.f, 100.f) / 100.f);
            lfoPhase += rateHz / srF;
            if (lfoPhase >= 1.f)
            {
                lfoPhase -= std::floor (lfoPhase);
                shValue = nextRand();
            }
        }
        const float p = lfoPhase;
        switch (sound.modType)
        {
            case 1: lfo = 4.f * std::fabs (p - 0.5f) - 1.f; break;
            case 2: lfo = 1.f - 2.f * p; break;
            case 3: lfo = p < 0.5f ? 1.f : -1.f; break;
            case 4: lfo = shValue; break;
            case 5: lfo = eg * 2.f - 1.f; break;
            default: lfo = 0.f; break;
        }
        const float depth = std::clamp (sound.modDepth, 0.f, 100.f) / 100.f;
        const float amt = lfo * depth;
        switch (sound.modDest)
        {
            case 0: break; // applied as pitch below
            case 1: sound.cutoff = std::clamp (sound.cutoff + amt * 42.f, 0.f, 100.f); break;
            case 2: sound.osc2Pitch = std::clamp (sound.osc2Pitch + amt * 24.f, -12.f, 48.f); break;
            case 3: sound.level = std::clamp (sound.level * (1.f + amt * 0.85f), 0.f, 100.f); break;
            default: break;
        }
        if (sound.modDest == 0)
            bendSemis += amt * 12.f;
    }

    const float egCoef = std::exp (-1.f / (decaySeconds (sound.decay) * srF));
    eg *= egCoef;
    if (eg < 1.0e-5f)
        eg = 0.f;

    const float atk = coef (0.00035f, sr);
    const float rel = coef (0.0045f, sr);
    const float ampTarget = ampGate ? 1.f : 0.f;
    amp += (ampTarget - amp) * (ampGate ? atk : rel);
    if (! ampGate && amp < 1.0e-4f)
        amp = 0.f;

    const float accentEnv = (accentGain > 1.1f) ? eg : 0.f;
    const float knob = std::clamp (sound.cutoff / 100.f + (sound.egInt / 100.f) * eg + 0.10f * accentEnv, 0.f, 1.f);
    const float hz = cutoffHz (knob * 100.f);

    const float semi = pitchNow + bendSemis;
    float mix = renderPair (sound, semi, sound.osc2Pitch);
    mix = std::tanh (mix * 1.15f);
    float y = filterSample (mix * 0.85f, hz, std::clamp (sound.resonance, 0.f, 100.f) / 100.f);
    if (sound.distortion)
        y = std::tanh (y * 5.2f) * 0.78f;
    else
        y = std::tanh (y * 1.25f);

    const float sens = std::clamp (incoming.velocity, 0.f, 100.f) / 100.f;
    const float velGain = (1.f - sens) + sens * std::clamp (noteGain, 0.f, 1.f);
    const float level = std::clamp (sound.level, 0.f, 100.f) / 100.f;
    y *= amp * level * velGain * accentGain;
    if (blip > 0.001f)
    {
        y += blip * 0.11f;
        blip *= std::exp (-1.f / (0.0011f * srF));
    }
    y = effectSample (y, sound, bpm);

    const float dc = y - dcIn + 0.9955f * dcOut;
    dcIn = y;
    dcOut = san (dc);
    y = std::clamp (dcOut, -1.4f, 1.4f);
    return san (y);
}

} // namespace era
