#include "Machine.h"

namespace nexgen
{
Machine::Character Machine::characterFor (int mode)
{
    switch (mode)
    {
        case Dust: return { 12.0f, 26040.0f, 12000.0f, 10500.0f, 1.6f,  1.0f  };
        case Rom:  return { 16.0f, 32000.0f, 15000.0f, 14500.0f, 1.15f, 1.08f };
        case Cold: return {  0.0f,     0.0f, 20000.0f,  8500.0f, 1.0f,  1.35f };
        default:   return {  0.0f,     0.0f, 20000.0f, 20000.0f, 1.0f,  1.0f  };
    }
}

void Machine::prepare (double sr)
{
    sampleRate = sr;
    amountSmoothed.reset (sr, 0.05);
    preL.reset(); preR.reset(); postL.reset(); postR.reset();
    lastMode = -1;
}

void Machine::process (juce::AudioBuffer<float>& buffer, int numSamples, int mode, float amount)
{
    amountSmoothed.setTargetValue (mode == Off ? 0.0f : amount);
    if (mode == Off && ! amountSmoothed.isSmoothing())
        return;

    const auto c = characterFor (mode == Off ? lastMode : mode);
    if (mode != lastMode && mode != Off)
    {
        const float sr = (float) sampleRate;
        preL.set (c.preCut, sr);  preR.set (c.preCut, sr);
        postL.set (c.postCut, sr); postR.set (c.postCut, sr);
        lastMode = mode;
    }

    const float step   = c.targetRate > 0.0f ? (float) (c.targetRate / sampleRate) : 1.0f;
    const float levels = c.bits > 0.0f ? std::exp2 (c.bits - 1.0f) : 0.0f;
    const bool decimate = c.targetRate > 0.0f && c.targetRate < sampleRate;

    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float amt = amountSmoothed.getNextValue();
        const float dryL = l[i], dryR = r[i];

        float wl = dsp::saturate (dryL, c.drive);
        float wr = dsp::saturate (dryR, c.drive);
        wl = preL.process (wl);
        wr = preR.process (wr);

        if (decimate)
        {
            phase += step;
            if (phase >= 1.0f)
            {
                phase -= 1.0f;
                holdL = levels > 0 ? std::round (wl * levels) / levels : wl;
                holdR = levels > 0 ? std::round (wr * levels) / levels : wr;
            }
            wl = holdL;
            wr = holdR;
        }
        else if (levels > 0)
        {
            wl = std::round (wl * levels) / levels;
            wr = std::round (wr * levels) / levels;
        }

        wl = postL.process (wl);
        wr = postR.process (wr);

        if (std::abs (c.width - 1.0f) > 0.001f)
        {
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * c.width;
            wl = mid + side;
            wr = mid - side;
        }

        l[i] = dryL + amt * (wl - dryL);
        r[i] = dryR + amt * (wr - dryR);
    }
}
}
