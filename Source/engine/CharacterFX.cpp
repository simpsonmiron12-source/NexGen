#include "CharacterFX.h"

namespace nexgen
{
void CharacterFX::prepare (double sr, int)
{
    sampleRate = sr;
    wobbleBuf.setSize (2, (int) (sr * 0.06) + 8);
    for (auto& h : hissLP) h.set (6500.0f, (float) sr);
    rumbleLP.set (60.0f, (float) sr);
    reset();
}

void CharacterFX::reset()
{
    wobbleBuf.clear();
    wobbleWrite = 0;
    holdL = holdR = holdCount = 0.0f;
    crackleEnv = 0.0f;
    freeBeats = 0.0;
    pumpSmooth = gateSmooth = lastPump = 1.0f;
}

void CharacterFX::processPre (juce::AudioBuffer<float>& b, int n, const Settings& s)
{
    auto* l = b.getWritePointer (0);
    auto* r = b.getNumChannels() > 1 ? b.getWritePointer (1) : l;
    const float sr = (float) sampleRate;

    // ---- TAPE WOBBLE: slow wow + a drifting secondary LFO, up to ~ +/-35 cents
    if (s.wobble > 0.001f)
    {
        const int len = wobbleBuf.getNumSamples();
        auto* wl = wobbleBuf.getWritePointer (0);
        auto* wr = wobbleBuf.getWritePointer (1);
        const double inc1 = 0.7 / sampleRate, inc2 = 0.13 / sampleRate;
        const float centre = 0.02f * sr, depth = s.wobble * 0.0065f * sr;
        for (int i = 0; i < n; ++i)
        {
            wl[wobbleWrite] = l[i];
            wr[wobbleWrite] = r[i];
            wobblePhase += inc1; if (wobblePhase >= 1.0) wobblePhase -= 1.0;
            driftPhase += inc2;  if (driftPhase >= 1.0) driftPhase -= 1.0;
            const float mod = 0.7f * std::sin ((float) wobblePhase * (2.0f * dsp::pi)) + 0.3f * std::sin ((float) driftPhase * (2.0f * dsp::pi));
            float rp = (float) wobbleWrite - (centre + depth * mod);
            while (rp < 0) rp += (float) len;
            const int i0 = (int) rp;
            const float t = rp - (float) i0;
            const int i1 = (i0 + 1) % len;
            l[i] = wl[i0] + (wl[i1] - wl[i0]) * t;
            r[i] = wr[i0] + (wr[i1] - wr[i0]) * t;
            if (++wobbleWrite >= len) wobbleWrite = 0;
        }
    }

    // ---- VINYL: hiss + crackle + low rumble
    if (s.vinyl > 0.001f)
    {
        const float hissGain = s.vinyl * 0.012f, crackleProb = s.vinyl * 9.0f / sr, rumble = s.vinyl * 0.02f;
        for (int i = 0; i < n; ++i)
        {
            if (rng.nextFloat() < crackleProb)
                crackleEnv = (0.3f + 0.7f * rng.nextFloat()) * s.vinyl * 0.35f;
            const float crack = crackleEnv * (rng.nextFloat() * 2.0f - 1.0f);
            crackleEnv *= 0.82f;
            const float rmb = rumbleLP.process (rng.nextFloat() * 2.0f - 1.0f) * rumble * 8.0f;
            l[i] += hissLP[0].process ((rng.nextFloat() * 2.0f - 1.0f) * hissGain) + crack + rmb;
            r[i] += hissLP[1].process ((rng.nextFloat() * 2.0f - 1.0f) * hissGain) + crack * 0.8f + rmb;
        }
    }

    // ---- BITCRUSH: bit depth 16 -> 4 and sample-rate reduction up to 1/12, mixed in with the amount
    if (s.crush > 0.001f)
    {
        const float bits = 16.0f - 12.0f * s.crush;
        const float steps = std::exp2 (bits - 1.0f);
        const float hold = 1.0f + 11.0f * s.crush * s.crush;
        const float wet = juce::jmin (1.0f, s.crush * 2.5f);
        for (int i = 0; i < n; ++i)
        {
            if ((holdCount += 1.0f) >= hold)
            {
                holdCount -= hold;
                holdL = std::round (l[i] * steps) / steps;
                holdR = std::round (r[i] * steps) / steps;
            }
            l[i] += (holdL - l[i]) * wet;
            r[i] += (holdR - r[i]) * wet;
        }
    }
}

void CharacterFX::processPost (juce::AudioBuffer<float>& b, int n, const Settings& s)
{
    auto* l = b.getWritePointer (0);
    auto* r = b.getNumChannels() > 1 ? b.getWritePointer (1) : l;

    // ---- WIDTH: mid/side, 0 = mono, 1 = as is, 2 = extra wide
    if (std::abs (s.width - 1.0f) > 0.005f && l != r)
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]), sd = 0.5f * (l[i] - r[i]) * s.width;
            l[i] = m + sd;
            r[i] = m - sd;
        }

    const bool needClock = s.pumpDepth > 0.001f || s.gateDepth > 0.001f;
    const double bps = s.bpm / 60.0 / sampleRate;
    if (! needClock)
    {
        freeBeats += bps * n;
        lastPump = 1.0f;
        return;
    }

    // Gate patterns over 16 steps (1 = open)
    static const uint16_t patterns[] = {
        0xFFFF,                 // Straight: every step, the depth sets how hard it chops
        0b1011011010110110,     // Trance
        0b0101010101010101,     // Offbeat
        0b1111000011001100,     // Stutter
        0b1101101101101101,     // Triplet feel
        0b1111111100000000,     // Half
    };
    const uint16_t pat = patterns[juce::jlimit (0, 5, s.gatePattern)];

    for (int i = 0; i < n; ++i)
    {
        const double beat = (s.playing ? s.ppq : freeBeats) + bps * i;

        // PUMP: sidechain-style duck at the start of every period, curving back up
        float pump = 1.0f;
        if (s.pumpDepth > 0.001f)
        {
            const float ph = (float) std::fmod (beat / s.pumpBeats, 1.0);
            const float shape = ph < 0.04f ? ph / 0.04f * 0.0f : std::pow (juce::jmin (1.0f, (ph - 0.04f) / 0.55f), 0.6f);
            pump = 1.0f - s.pumpDepth * (1.0f - shape);
        }
        pumpSmooth += (pump - pumpSmooth) * 0.02f;

        // GATE: 16-step pattern, each step opens then closes at 60% of its length
        float gate = 1.0f;
        if (s.gateDepth > 0.001f)
        {
            const double stepPos = beat / s.gateBeats;
            const int step = (int) ((long long) std::floor (stepPos) & 15);
            const float within = (float) (stepPos - std::floor (stepPos));
            const bool open = ((pat >> (15 - step)) & 1) != 0 && within < 0.6f;
            gate = open ? 1.0f : 1.0f - s.gateDepth;
        }
        gateSmooth += (gate - gateSmooth) * 0.03f;

        const float g = pumpSmooth * gateSmooth;
        l[i] *= g;
        if (r != l) r[i] *= g;
    }
    lastPump = pumpSmooth;
    if (! s.playing) freeBeats += bps * n;
}
}
