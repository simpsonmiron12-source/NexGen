#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "DSPUtils.h"

namespace nexgen
{
    // The "era engine". Colours the whole instrument like a piece of old hardware.
    //   DUST - 12-bit / 26 kHz sampler grit (boom bap)
    //   ROM  - 16-bit / 32 kHz late-90s workstation sheen (dark trap)
    //   COLD - clean, wide and dark (drill)
    class Machine
    {
    public:
        enum Mode { Off = 0, Dust, Rom, Cold };

        void prepare (double sampleRate);
        void process (juce::AudioBuffer<float>& buffer, int numSamples, int mode, float amount);

    private:
        struct Character { float bits, targetRate, preCut, postCut, drive, width; };
        static Character characterFor (int mode);

        double sampleRate = 44100.0;
        int lastMode = -1;
        float phase = 1.0f, holdL = 0.0f, holdR = 0.0f;
        dsp::OnePoleLP preL, preR, postL, postR;
        juce::SmoothedValue<float> amountSmoothed;
    };
}
