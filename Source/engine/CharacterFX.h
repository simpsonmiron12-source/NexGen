#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "DSPUtils.h"

namespace nexgen
{
    // Character stage after the machine:  TAPE WOBBLE -> VINYL -> BITCRUSH  ...(FX rack)...  WIDTH -> PUMP -> GATE
    class CharacterFX
    {
    public:
        struct Settings
        {
            float wobble = 0, vinyl = 0, crush = 0;
            float width = 1.0f;
            float pumpDepth = 0; double pumpBeats = 1.0;
            float gateDepth = 0; double gateBeats = 0.25; int gatePattern = 0;
            double bpm = 140.0, ppq = 0.0; bool playing = false;
        };

        void prepare (double sampleRate, int maxBlock);
        void reset();
        void processPre (juce::AudioBuffer<float>& b, int n, const Settings& s);
        void processPost (juce::AudioBuffer<float>& b, int n, const Settings& s);

        float getPumpGain() const noexcept { return lastPump; }

    private:
        double sampleRate = 44100.0;

        // wobble: modulated delay line
        juce::AudioBuffer<float> wobbleBuf;
        int wobbleWrite = 0;
        double wobblePhase = 0.0, driftPhase = 0.0;

        // vinyl
        juce::Random rng;
        dsp::OnePoleLP hissLP[2], rumbleLP;
        float crackleEnv = 0.0f;

        // bitcrush
        float holdL = 0.0f, holdR = 0.0f, holdCount = 0.0f;

        // pump / gate clock when the host isn't playing
        double freeBeats = 0.0;
        float pumpSmooth = 1.0f, gateSmooth = 1.0f, lastPump = 1.0f;
    };
}
