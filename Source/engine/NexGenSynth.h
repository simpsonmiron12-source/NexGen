#pragma once
#include <array>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Voice.h"

namespace nexgen
{
    // Voice management: poly, mono (retrigger) and legato (808 slide) modes, scale lock,
    // sustain pedal and pitch bend.
    class NexGenSynth
    {
    public:
        static constexpr int maxVoices = 48;

        void prepare (double sampleRate);
        void setParams (const VoiceParams& p, int playMode, bool scaleOn, int scaleRoot, int scaleType);
        // Host tempo + position, for tempo-synced LFOs (call once per block before render)
        void setTransport (double bpm, double ppqAtBlockStart, bool playing) noexcept { hostBpm = bpm; hostPpq = ppqAtBlockStart; hostPlaying = playing; }
        float getLfoValue (int i) const noexcept { return lfoOut[i & 1]; }
        int getSeqStep() const noexcept          { return seqStepShown; }
        float getSeqValue() const noexcept       { return seqOut; }
        void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples);
        void allNotesOff();

        float getPitchBendSemis() const noexcept { return pitchBend; }

        // Up to maxOut playhead positions (0..1) for a layer, for the waveform display. Returns the count.
        int getPlayheads (int layer, float* out, int maxOut) const noexcept
        {
            int n = 0;
            for (const auto& v : voices)
                if (n < maxOut)
                    if (const float p = v.getLayerProgress (layer); p >= 0.0f)
                        out[n++] = p;
            return n;
        }

    private:
        void handleMidi (const juce::MidiMessage& m);
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void renderVoices (juce::AudioBuffer<float>& out, int start, int num);
        int quantise (int note) const;
        Voice* findVoiceToUse();

        std::array<Voice, maxVoices> voices;
        VoiceParams params;
        int playMode = 0, scaleRoot = 0, scaleType = 0;
        bool scaleOn = false;

        // Mono/legato note stack
        std::vector<std::pair<int, float>> held;
        std::vector<Voice*> monoVoices;   // the unison stack of the mono/legato voice
        bool monoActive() const;
        void startStack (int note, float pitch, float velocity, bool glide, float fromPitch, int mask, std::vector<Voice*>* keep);
        float lastPitch = 60.0f;

        void advanceLfos (int numSamples);
        int pickLayers (int note, float velocity);

        // LFOs (global, shared by all voices)
        double lfoPhase[2] {};
        float lfoOut[2] {}, lfoSH[2] {}, lfoFadeElapsed[2] { 1.0e9f, 1.0e9f };
        juce::Random lfoRandom;
        double sampleRate = 44100.0, hostBpm = 140.0, hostPpq = 0.0;
        bool hostPlaying = false;
        int samplesIntoBlock = 0;
        float modWheel = 0.0f, aftertouch = 0.0f;
        double seqFreeBeats = 0.0;
        float seqOut = 0.0f;
        int seqStepShown = -1;
        uint32_t alternate = 0;

        bool sustainDown = false;
        std::array<bool, 128> sustained {};
        float pitchBend = 0.0f;
        uint64_t orderCounter = 0;
    };
}
