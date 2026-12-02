#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameters.h"
#include "engine/SampleBank.h"
#include "engine/NexGenSynth.h"
#include "engine/Machine.h"
#include "engine/FXRack.h"
#include "engine/NoteFX.h"
#include "engine/CharacterFX.h"
#include "engine/MixBus.h"
#include "presets/PresetManager.h"
#include "ocr_licensing/OCRLicensing.h"

class NexGenProcessor : public juce::AudioProcessor
{
public:
    NexGenProcessor();
    ~NexGenProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }

    const juce::String getName() const override        { return JucePlugin_Name; }
    bool acceptsMidi() const override                  { return true; }
    bool producesMidi() const override                 { return false; }
    bool isMidiEffect() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Used by the editor
    bool setLayerSound (int layer, const juce::String& soundId, int keytrackOverride = -1);
    juce::String getLayerSoundId (int layer) const;
    bool getLayerKeytrack (int layer) const;
    std::shared_ptr<const nexgen::LoadedSample> getLayerSample (int layer) const;
    void reloadBank();

    float getOutputPeak (int channel) const noexcept { return outPeak[channel & 1].load(); }
    int getPlayheads (int layer, float* out, int maxOut) const;
    static constexpr int maxPlayheads = 8;

    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<nexgen::SampleBank> bank;
    ocr::LicenseClient license { makeLicenseConfig() };
    std::unique_ptr<nexgen::PresetManager> presets;
    juce::MidiKeyboardState keyboardState;

private:
    struct LayerSource
    {
        juce::String id;
        std::shared_ptr<const nexgen::LoadedSample> sample;
        int root = 60;
        float tuneCents = 0.0f;
        bool keytrack = true;
    };

    static ocr::LicenseConfig makeLicenseConfig();
    void buildVoiceParams (nexgen::VoiceParams& vp);
    float raw (const juce::String& id) const { return params.at (id)->load(); }

    std::map<juce::String, std::atomic<float>*> params;
    enum LayerParam { lpOn, lpLevel, lpPan, lpTune, lpFine, lpStart, lpAttack, lpDecay, lpSustain, lpRelease, lpReverse, lpLoop, numLayerParams };
    std::atomic<float>* layerParams[2][numLayerParams] {};
    std::atomic<float>* seqStepParams[16] {};
    float lraw (int l, LayerParam p) const { return layerParams[l][p]->load(); }

    LayerSource layerMsg[2];          // message-thread copy
    LayerSource layerAudio[2];        // audio-thread copy
    mutable juce::SpinLock layerLock;
    bool layerDirty = false;

    nexgen::NexGenSynth synth;
    nexgen::Machine machine;
    nexgen::FXRack fx;
    nexgen::CharacterFX character;
    nexgen::MixBus mixBus;
    double currentSampleRate = 44100.0;

public:
    nexgen::NoteFX noteFx;            // public so the editor can show the arp step
    float getLfoValue (int i) const noexcept { return lfoView[i & 1].load(); }
    float getPumpGain() const noexcept       { return pumpView.load(); }
    int getSeqStep() const noexcept          { return seqStepView.load(); }
    float getCompGr() const noexcept         { return compView.load(); }

    // ---- MIDI learn (message thread): right-click a knob -> learn, then move a controller
    void startMidiLearn (const juce::String& paramID);
    void cancelMidiLearn();
    void clearMidiLearn (const juce::String& paramID);
    int getMidiCC (const juce::String& paramID) const;      // -1 = not mapped
    juce::String getLearningParam() const;
private:
    std::atomic<float> lfoView[2] {}, pumpView { 1.0f };
    std::atomic<int> seqStepView { -1 };
    std::atomic<float> compView { 0.0f };

    void handleMidiLearn (const juce::MidiBuffer& midi);
    juce::String midiMapToString() const;
    void midiMapFromString (const juce::String& s);
    mutable juce::SpinLock learnLock;
    std::map<int, juce::String> ccToParam;
    juce::String learnTarget;

    std::atomic<float> outPeak[2] {};
    std::atomic<float> playheads[2][maxPlayheads] {};
    std::atomic<int> playheadCount[2] {};
    float licenseGain = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NexGenProcessor)
};
