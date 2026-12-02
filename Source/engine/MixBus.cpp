#include "MixBus.h"

namespace nexgen
{
void MixBus::prepare (double sr)
{
    sampleRate = sr;
    lastLow = lastMid = lastHigh = 1000.0f;   // force coefficient update
    reset();
}

void MixBus::reset()
{
    for (int c = 0; c < 2; ++c) { low[c].reset(); mid[c].reset(); high[c].reset(); }
    env = 0.0f;
    grView = 0.0f;
}

void MixBus::updateEq (float lowDb, float midDb, float highDb)
{
    if (lowDb != lastLow)
    {
        lastLow = lowDb;
        const auto c = juce::IIRCoefficients::makeLowShelf (sampleRate, 110.0, 0.7, juce::Decibels::decibelsToGain (lowDb));
        for (auto& f : low) f.setCoefficients (c);
    }
    if (midDb != lastMid)
    {
        lastMid = midDb;
        const auto c = juce::IIRCoefficients::makePeakFilter (sampleRate, 1000.0, 0.7, juce::Decibels::decibelsToGain (midDb));
        for (auto& f : mid) f.setCoefficients (c);
    }
    if (highDb != lastHigh)
    {
        lastHigh = highDb;
        const auto c = juce::IIRCoefficients::makeHighShelf (sampleRate, 7500.0, 0.7, juce::Decibels::decibelsToGain (highDb));
        for (auto& f : high) f.setCoefficients (c);
    }
}

void MixBus::process (juce::AudioBuffer<float>& b, int n, float lowDb, float midDb, float highDb, float comp)
{
    const int chans = juce::jmin (2, b.getNumChannels());
    if (std::abs (lowDb) > 0.05f || std::abs (midDb) > 0.05f || std::abs (highDb) > 0.05f)
    {
        updateEq (lowDb, midDb, highDb);
        for (int c = 0; c < chans; ++c)
        {
            auto* d = b.getWritePointer (c);
            if (std::abs (lowDb) > 0.05f)  low[c].processSamples (d, n);
            if (std::abs (midDb) > 0.05f)  mid[c].processSamples (d, n);
            if (std::abs (highDb) > 0.05f) high[c].processSamples (d, n);
        }
    }

    if (comp < 0.005f) { grView = 0.0f; return; }

    // Glue: threshold -6 -> -30 dB, ratio 1.5 -> 6, 10 ms attack, 160 ms release, auto makeup
    const float thresh = -6.0f - 24.0f * comp, ratio = 1.5f + 4.5f * comp;
    const float atk = std::exp (-1.0f / (0.010f * (float) sampleRate)), rel = std::exp (-1.0f / (0.160f * (float) sampleRate));
    const float makeup = juce::Decibels::decibelsToGain (-thresh * (1.0f - 1.0f / ratio) * 0.45f);
    auto* l = b.getWritePointer (0);
    auto* r = chans > 1 ? b.getWritePointer (1) : l;
    float maxGr = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float level = juce::jmax (std::abs (l[i]), std::abs (r[i]));
        env = level > env ? atk * env + (1.0f - atk) * level : rel * env + (1.0f - rel) * level;
        const float db = juce::Decibels::gainToDecibels (env, -100.0f);
        const float over = db - thresh;
        const float grDb = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
        maxGr = juce::jmax (maxGr, grDb);
        makeupSmooth += (makeup - makeupSmooth) * 0.001f;
        const float g = juce::Decibels::decibelsToGain (-grDb) * makeupSmooth;
        l[i] *= g;
        if (r != l) r[i] *= g;
    }
    grView = maxGr;
}
}
