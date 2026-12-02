#pragma once
#include <juce_dsp/juce_dsp.h>
#include "DSPUtils.h"

namespace nexgen
{
    // Post chain: CRATE (vinyl + wow/flutter) -> DARKNESS -> tape DRIVE -> CHORUS -> DELAY -> REVERB -> MASTER
    class FXRack
    {
    public:
        struct Settings
        {
            float crate = 0, darkness = 0, drive = 0, chorusMix = 0;
            float delayMix = 0, delayFeedback = 0.35f, reverbMix = 0, reverbSize = 0.5f;
            double delaySeconds = 0.25;
            float masterGain = 1.0f;
        };

        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, int numSamples, const Settings& s);

    private:
        void processCrate (float* l, float* r, int n, float amount);
        void processDelay (float* l, float* r, int n, const Settings& s);

        double sampleRate = 44100.0;

        // Crate
        juce::Random random;
        juce::AudioBuffer<float> wowBuffer;
        int wowWrite = 0;
        double wowPhase = 0.0, flutterPhase = 0.0;
        float crackle[2] {};
        dsp::OnePoleLP hiss[2], crateLP[2];
        dsp::OnePoleHP crateHP[2];

        // Darkness
        dsp::SVF darkL, darkR;
        juce::SmoothedValue<float> darkSmoothed;

        // Chorus / reverb
        juce::dsp::Chorus<float> chorus;
        juce::dsp::Reverb reverb;

        // Delay
        juce::AudioBuffer<float> delayBuffer;
        int delayWrite = 0;
        float delayRead = 0.0f;
        dsp::OnePoleLP delayTone[2];

        juce::SmoothedValue<float> master;
    };
}
