#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include <array>

class NexGenProcessor;

namespace nexgen
{
    // A switchable page in the lower half of the rack. Its panels are rendered once into a cached image
    // (per display scale), so turning a knob only repaints the knob.
    class PageBase : public juce::Component
    {
    public:
        void paint (juce::Graphics& g) override;
        void resized() override { cache = {}; }
        void invalidate() { cache = {}; repaint(); }

    protected:
        virtual void paintPanels (juce::Graphics& g) = 0;
        // panel helper (page coordinates)
        static void panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title);
        static void label (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centred);

    private:
        juce::Image cache;
        float cacheScale = 0.0f;
    };

    // The original page: filter / play / macros / effects (controls are owned by the editor)
    class MainPage : public PageBase
    {
    public:
        std::function<void (juce::Graphics&)> painter;
    protected:
        void paintPanels (juce::Graphics& g) override { if (painter) painter (g); }
    };

    // Shared bits for the new pages
    class ParamPage : public PageBase
    {
    protected:
        explicit ParamPage (NexGenProcessor& p);
        Knob& knob (const juce::String& id, const juce::String& label, Knob::Size size = Knob::Size::Small, bool bipolar = false);
        juce::ComboBox& combo (const juce::String& id);
        juce::ToggleButton& toggle (const juce::String& id, const juce::String& text);
        juce::TextButton& ledButton (const juce::String& id, const juce::String& text);   // bool param as a lit keycap
        ChoiceButtons& choices (const juce::String& id, const juce::StringArray& labels, int columns = 0);

        NexGenProcessor& proc;
        juce::OwnedArray<Knob> knobs;
        juce::OwnedArray<juce::ComboBox> combos;
        juce::OwnedArray<juce::ToggleButton> toggles;
        juce::OwnedArray<juce::TextButton> buttons;
        juce::OwnedArray<ChoiceButtons> choiceSets;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
    };

    class ModPage : public ParamPage, private juce::Timer
    {
    public:
        explicit ModPage (NexGenProcessor& p);
        void resized() override;
        void paintOverChildren (juce::Graphics& g) override;
    protected:
        void paintPanels (juce::Graphics& g) override;
    private:
        void timerCallback() override;
        float shownLfo[2] {};
    };

    class ArpPage : public ParamPage, private juce::Timer
    {
    public:
        explicit ArpPage (NexGenProcessor& p);
        void resized() override;
        void paintOverChildren (juce::Graphics& g) override;
    protected:
        void paintPanels (juce::Graphics& g) override;
    private:
        void timerCallback() override;
        int shownStep = -1, shownLen = 0;
        juce::String shownChord;
    };

    class CharacterPage : public ParamPage, private juce::Timer
    {
    public:
        explicit CharacterPage (NexGenProcessor& p);
        void resized() override;
        void paintOverChildren (juce::Graphics& g) override;
    protected:
        void paintPanels (juce::Graphics& g) override;
    private:
        void timerCallback() override;
        float shownPump = 1.0f;
        int shownPattern = -1;
    };

    // 16 bars you draw with the mouse; each one is a parameter (seqStep1..16)
    class StepEditor : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit StepEditor (NexGenProcessor& p);
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        int shownStep = -1;
    private:
        void setFrom (juce::Point<int> pos);
        NexGenProcessor& proc;
        int lastStep = -1;
        std::array<bool, 16> inGesture {};
    };

    class VoiceSeqPage : public ParamPage, private juce::Timer
    {
    public:
        explicit VoiceSeqPage (NexGenProcessor& p);
        void resized() override;
        void paintOverChildren (juce::Graphics& g) override;
    protected:
        void paintPanels (juce::Graphics& g) override;
    private:
        void timerCallback() override;
        StepEditor steps;
        float shownGr = 0.0f;
        juce::String envKey;
    };
}
