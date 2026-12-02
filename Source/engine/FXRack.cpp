#include "FXRack.h"

namespace nexgen
{
void FXRack::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr;
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };

    chorus.prepare (spec);
    chorus.setRate (0.6f);
    chorus.setDepth (0.22f);
    chorus.setCentreDelay (8.0f);
    chorus.setFeedback (0.0f);

    reverb.prepare (spec);

    wowBuffer.setSize (2, (int) (sr * 0.05) + 8);
    delayBuffer.setSize (2, (int) (sr * 4.0) + 8);

    for (int c = 0; c < 2; ++c)
    {
        hiss[c].set (5000.0f, (float) sr);
        delayTone[c].set (6000.0f, (float) sr);
    }

    darkSmoothed.reset (sr, 0.05);
    master.reset (sr, 0.02);
    reset();
}

void FXRack::reset()
{
    wowBuffer.clear();
    delayBuffer.clear();
    wowWrite = delayWrite = 0;
    delayRead = 0.0f;
    chorus.reset();
    reverb.reset();
    darkL.reset();
    darkR.reset();
}

void FXRack::processCrate (float* l, float* r, int n, float amount)
{
    const float sr = (float) sampleRate;
    const int wowLen = wowBuffer.getNumSamples();
    auto* wl = wowBuffer.getWritePointer (0);
    auto* wr = wowBuffer.getWritePointer (1);

    for (int c = 0; c < 2; ++c)
    {
        crateHP[c].set (30.0f + 140.0f * amount, sr);
        crateLP[c].set (20000.0f * std::pow (0.35f, amount), sr);
    }

    const double wowInc = 0.55 / sampleRate, flutInc = 6.5 / sampleRate;
    const float baseDelay = 0.006f * sr;
    const float wowDepth = amount * 0.0022f * sr, flutDepth = amount * 0.00025f * sr;

    for (int i = 0; i < n; ++i)
    {
        // Wow & flutter: modulated short delay
        wl[wowWrite] = l[i];
        wr[wowWrite] = r[i];
        wowPhase += wowInc;     if (wowPhase >= 1.0) wowPhase -= 1.0;
        flutterPhase += flutInc; if (flutterPhase >= 1.0) flutterPhase -= 1.0;

        const float d = baseDelay + wowDepth * std::sin ((float) wowPhase * 2.0f * dsp::pi)
                                  + flutDepth * std::sin ((float) flutterPhase * 2.0f * dsp::pi);
        float readPos = (float) wowWrite - d;
        while (readPos < 0) readPos += (float) wowLen;
        const int i0 = (int) readPos % wowLen, i1 = (i0 + 1) % wowLen;
        const float frac = readPos - std::floor (readPos);
        float xl = wl[i0] + frac * (wl[i1] - wl[i0]);
        float xr = wr[i0] + frac * (wr[i1] - wr[i0]);
        wowWrite = (wowWrite + 1) % wowLen;

        // Band-limit like an old record
        xl = crateLP[0].process (crateHP[0].process (xl));
        xr = crateLP[1].process (crateHP[1].process (xr));

        // Hiss + crackle
        for (int c = 0; c < 2; ++c)
        {
            if (random.nextFloat() < 0.00012f * amount)
                crackle[c] = (random.nextFloat() * 2.0f - 1.0f) * 0.35f * amount;
            crackle[c] *= 0.55f;
        }
        const float hl = hiss[0].process (random.nextFloat() * 2.0f - 1.0f) * 0.006f * amount;
        const float hr = hiss[1].process (random.nextFloat() * 2.0f - 1.0f) * 0.006f * amount;

        l[i] = xl + hl + crackle[0];
        r[i] = xr + hr + crackle[1];
    }
}

void FXRack::processDelay (float* l, float* r, int n, const Settings& s)
{
    const int len = delayBuffer.getNumSamples();
    auto* dl = delayBuffer.getWritePointer (0);
    auto* dr = delayBuffer.getWritePointer (1);
    const float target = (float) juce::jlimit (10.0, (double) len - 4.0, s.delaySeconds * sampleRate);
    if (delayRead <= 0.0f)
        delayRead = target;

    for (int i = 0; i < n; ++i)
    {
        delayRead += 0.0008f * (target - delayRead); // smooth time changes (tape-style)
        float pos = (float) delayWrite - delayRead;
        while (pos < 0) pos += (float) len;
        const int i0 = (int) pos % len, i1 = (i0 + 1) % len;
        const float frac = pos - std::floor (pos);
        const float yl = dl[i0] + frac * (dl[i1] - dl[i0]);
        const float yr = dr[i0] + frac * (dr[i1] - dr[i0]);

        // Ping-pong with darkened repeats
        dl[delayWrite] = l[i] + delayTone[0].process (yr) * s.delayFeedback;
        dr[delayWrite] = r[i] + delayTone[1].process (yl) * s.delayFeedback;
        delayWrite = (delayWrite + 1) % len;

        l[i] += yl * s.delayMix;
        r[i] += yr * s.delayMix;
    }
}

void FXRack::process (juce::AudioBuffer<float>& buffer, int n, const Settings& s)
{
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    const float sr = (float) sampleRate;

    if (s.crate > 0.001f)
        processCrate (l, r, n, s.crate);

    darkSmoothed.setTargetValue (s.darkness);
    if (s.darkness > 0.001f || darkSmoothed.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            if ((i & 15) == 0)
            {
                const float d = darkSmoothed.getNextValue();
                const float fc = 20000.0f * std::pow (0.1f, d);
                darkL.set (fc, 0.12f + 0.3f * d, sr);
                darkR.set (fc, 0.12f + 0.3f * d, sr);
            }
            l[i] = darkL.process (l[i], 0);
            r[i] = darkR.process (r[i], 0);
        }
    }

    if (s.drive > 0.001f)
    {
        const float g = 1.0f + s.drive * 5.0f;
        for (int i = 0; i < n; ++i)
        {
            l[i] = dsp::saturate (l[i], g);
            r[i] = dsp::saturate (r[i], g);
        }
    }

    juce::dsp::AudioBlock<float> block (buffer);
    auto sub = block.getSubBlock (0, (size_t) n);

    if (s.chorusMix > 0.001f)
    {
        chorus.setMix (s.chorusMix);
        chorus.process (juce::dsp::ProcessContextReplacing<float> (sub));
    }

    if (s.delayMix > 0.001f)
        processDelay (l, r, n, s);

    if (s.reverbMix > 0.001f)
    {
        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = 0.35f + 0.6f * s.reverbSize;
        rp.damping  = 0.55f;
        rp.width    = 1.0f;
        rp.wetLevel = s.reverbMix * 0.6f;
        rp.dryLevel = 1.0f - s.reverbMix * 0.35f;
        reverb.setParameters (rp);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (sub));
    }

    // Master + analogue-style output stage: linear up to -3 dB, then a soft knee into 0 dBFS.
    auto outputStage = [] (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.7f) return x;
        return std::copysign (0.7f + 0.3f * std::tanh ((a - 0.7f) / 0.3f), x);
    };
    master.setTargetValue (s.masterGain);
    for (int i = 0; i < n; ++i)
    {
        const float g = master.getNextValue();
        l[i] = outputStage (l[i] * g);
        r[i] = outputStage (r[i] * g);
    }
}
}
