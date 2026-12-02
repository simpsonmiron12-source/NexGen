#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "SampleBank.h"
#include "DSPUtils.h"

namespace nexgen
{
    struct LayerParams
    {
        bool on = false;
        float level = 0.8f, pan = 0.0f;
        float tuneSemis = 0.0f;           // layer tune + fine, in semitones
        float start = 0.0f;               // 0..0.9 of the sample length
        bool reverse = false, loop = false;
        juce::ADSR::Parameters env { 0.001f, 0.8f, 1.0f, 0.4f };

        // Sound data (set from the bank)
        std::shared_ptr<const LoadedSample> sample;
        int rootNote = 60;
        float rootTuneCents = 0.0f;
        bool keytrack = true;
    };

    struct VoiceParams
    {
        LayerParams layer[2];
        int filterType = 0;                // 0 LP, 1 BP, 2 HP
        float cutoff = 20000.0f, reso = 0.1f, envAmt = 0.0f, keyTrack = 0.0f;
        juce::ADSR::Parameters filterEnv { 0.001f, 0.6f, 0.0f, 0.4f };
        float velSens = 0.6f;
        float globalPitch = 0.0f;          // transpose + slowdown + pitch bend, semitones
        float glideSeconds = 0.0f;

        // Phase 2
        int layerMode = 0;                 // 0 stack, 1 velocity split, 2 key split, 3 alternate
        int splitVel = 90, splitKey = 60;
        float pitchEnvAmt = 0.0f, pitchEnvSeconds = 0.15f;

        enum Src { srcOff, srcLfo1, srcLfo2, srcModWheel, srcVelocity, srcAftertouch, srcFilterEnv, srcRandom, srcKey, srcModEnv, srcStepSeq };
        enum Dst { dstPitch, dstCutoff, dstReso, dstVolume, dstLevelA, dstLevelB, dstPan, dstMix, dstStart, dstDrive, numDst };
        struct ModSlot { int src = 0, dst = 0; float amount = 0.0f; };
        ModSlot mods[4];
        // Global modulation values, updated by the synth every control period
        float lfo[2] {}, lfoFade[2] { 1.0f, 1.0f }, modWheel = 0.0f, aftertouch = 0.0f, seqValue = 0.0f;
        float filterDrive = 0.0f;
        int unisonVoices = 1;
        float unisonDetuneCents = 12.0f, unisonSpread = 0.6f;
        float seqSteps[16] {};
        int seqLength = 16;
        double seqBeats = 0.25;
        float seqSmooth = 0.0f;
        juce::ADSR::Parameters modEnv { 0.005f, 0.5f, 0.0f, 0.3f };

        struct LfoSettings { int shape = 0; float rateHz = 1.0f; bool sync = false; double beats = 1.0; bool retrig = false; float fadeSeconds = 0.0f; };
        LfoSettings lfoSet[2];
    };

    class Voice
    {
    public:
        void prepare (double sampleRate);

        void start (int midiNote, float pitch, float velocity, const VoiceParams& p, uint64_t order,
                    bool glide, float fromPitch, int layerMask = 3,
                    float unisonSemis = 0.0f, float unisonPan = 0.0f, float unisonGain = 1.0f);
        void glideTo (int midiNote, float pitch);   // legato: no retrigger
        void release();
        void fastRelease();                         // used when stealing

        bool isActive() const noexcept     { return active; }
        bool isReleasing() const noexcept  { return releasing; }
        int getMidiNote() const noexcept   { return midiNote; }
        uint64_t getOrder() const noexcept { return order; }
        float getPitch() const noexcept    { return currentPitch; }
        float getLayerProgress (int layer) const noexcept   // 0..1 position in the sample, -1 if silent
        {
            const auto& l = layers[layer];
            if (! active || ! l.active || l.sample == nullptr) return -1.0f;
            return (float) (l.pos / (double) juce::jmax (1, l.sample->buffer.getNumSamples()));
        }

        void render (float* left, float* right, int numSamples, const VoiceParams& p);

    private:
        struct LayerState
        {
            std::shared_ptr<const LoadedSample> sample;
            int rootNote = 60;
            float rootTuneCents = 0.0f;
            bool keytrack = true;
            double pos = 0.0, increment = 1.0;
            double loopStart = 0.0;
            bool reverse = false, loop = false;
            juce::ADSR env;
            bool active = false;
        };

        void updateIncrements (const VoiceParams& p);
        float readSample (const LayerState& l, int channel) const noexcept;

        LayerState layers[2];
        juce::ADSR filterEnv;
        dsp::SVF filterL, filterR;

        double sampleRate = 44100.0;
        int midiNote = -1;
        float velocity = 1.0f, velGain = 1.0f;
        float currentPitch = 60.0f, targetPitch = 60.0f, glideCoef = 0.0f;
        bool active = false, releasing = false;
        uint64_t order = 0;
        int controlCounter = 0;
        float filterEnvValue = 0.0f;

        // Phase 2
        float pitchEnv = 0.0f, pitchEnvCoef = 0.0f;
        float uniSemis = 0.0f, uniPan = 0.0f, uniGain = 1.0f;
        juce::ADSR modEnv;
        float modEnvValue = 0.0f;
        dsp::SVF filterL2, filterR2;   // second stage for LP 24
        float randomValue = 0.0f;
        float mod[VoiceParams::numDst] {};
        float gainA = 1.0f, gainB = 1.0f, gainAT = 1.0f, gainBT = 1.0f, panMod = 0.0f;
        void computeMods (const VoiceParams& p);
    };
}
