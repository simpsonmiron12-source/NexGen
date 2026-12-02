#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

class NexGenProcessor;

namespace nexgen
{
    using APVTS = juce::AudioProcessorValueTreeState;

    // Implemented by the editor: the right-click menu (MIDI learn, reset) and learn state for knobs.
    struct ParamMenuHost
    {
        virtual ~ParamMenuHost() = default;
        virtual void showParamMenu (juce::Component& source, const juce::String& paramID) = 0;
        virtual juce::String learningParam() const = 0;
        virtual int midiCC (const juce::String& paramID) const = 0;
    };

    // Knob with a silkscreen label above and a live value readout below, bound to a parameter.
    class Knob : public juce::Component
    {
    public:
        enum class Size { Small, Normal, Big };
        Knob (APVTS& state, const juce::String& paramID, const juce::String& label, Size size = Size::Normal, bool bipolar = false);
        void resized() override;
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        const juce::String& getParamID() const { return paramID; }

        juce::Slider slider;

    private:
        juce::RangedAudioParameter* param = nullptr;
        juce::String paramID;
        juce::String text;
        Size size;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
        int labelH() const;
        int valueH() const;
    };

    // Radio buttons with LEDs bound to a choice parameter.
    class ChoiceButtons : public juce::Component
    {
    public:
        ChoiceButtons (APVTS& state, const juce::String& paramID, const juce::StringArray& labels, int columns = 0);
        void resized() override;
        int getSelected() const { return selected; }
        std::function<void (int)> onChange;

    private:
        void refresh (float value);
        juce::OwnedArray<juce::TextButton> buttons;
        int columns, selected = 0;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    // Knurled data-entry wheel. Drag or scroll to step.
    class DataWheel : public juce::Component
    {
    public:
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
        std::function<void (int)> onStep;

    private:
        void nudge (float amount);
        float angle = 0.0f, accum = 0.0f;
        int lastY = 0;
    };

    // Stereo LED ladder output meter.
    class LevelMeter : public juce::Component, private juce::Timer
    {
    public:
        explicit LevelMeter (NexGenProcessor& p);
        void paint (juce::Graphics& g) override;

    private:
        void timerCallback() override;
        NexGenProcessor& proc;
        float level[2] {}, peak[2] {};
        int peakHold[2] {};
    };

    // Sample waveform screen for the selected layer: start marker (drag it) + live playheads.
    class WaveformDisplay : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        WaveformDisplay (NexGenProcessor& p, std::function<int()> currentLayer);
        void paint (juce::Graphics& g) override;
        void resized() override  { cachedFor = nullptr; backKey = {}; }
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        juce::MouseCursor getMouseCursor() override { return juce::MouseCursor::LeftRightResizeCursor; }

    private:
        void timerCallback() override;
        void rebuildPeaks (const void* sample, int layer);
        void setStartFromX (float x, bool gestureStart);
        juce::Rectangle<float> waveArea() const;

        NexGenProcessor& proc;
        std::function<int()> layerFn;
        const void* cachedFor = nullptr;
        int cachedLayer = -1;
        std::vector<float> peaksMin, peaksMax;
        juce::String info;
        float heads[8] {};
        int numHeads = 0;
        bool dragging = false;
        // Static layers rendered once per sound / scale: screen + glowing waveform, and the glass on top
        juce::Image backCache, glassCache;
        juce::String backKey;
    };

    // Small ADSR curve for the selected layer's amp envelope.
    class EnvelopeView : public juce::Component, private juce::Timer
    {
    public:
        EnvelopeView (APVTS& state, std::function<int()> currentLayer);
        void paint (juce::Graphics& g) override;

    private:
        void timerCallback() override;
        APVTS& apvts;
        std::function<int()> layerFn;
        float last[4] {};
    };

    // Ivory/ebony keys with depth; held keys light up amber.
    class NeonKeyboard : public juce::MidiKeyboardComponent
    {
    public:
        explicit NeonKeyboard (juce::MidiKeyboardState& s);
        void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour) override;
        void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override;
    };
}
