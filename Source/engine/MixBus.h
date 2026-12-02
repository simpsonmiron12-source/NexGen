#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace nexgen
{
    // Last stage before the output: 3-band EQ (low shelf 110 Hz, bell 1 kHz, high shelf 7.5 kHz)
    // and a one-knob glue compressor (threshold, ratio and makeup all follow the amount).
    class MixBus
    {
    public:
        void prepare (double sampleRate);
        void reset();
        void process (juce::AudioBuffer<float>& b, int n, float lowDb, float midDb, float highDb, float comp);
        float getGainReductionDb() const noexcept { return grView; }

    private:
        void updateEq (float lowDb, float midDb, float highDb);
        double sampleRate = 44100.0;
        juce::IIRFilter low[2], mid[2], high[2];
        float lastLow = 1000.0f, lastMid = 1000.0f, lastHigh = 1000.0f;
        float env = 0.0f, grView = 0.0f, makeupSmooth = 1.0f;
    };
}
