#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "gui/NexGenLookAndFeel.h"
#include "gui/LCDDisplay.h"
#include "gui/Controls.h"
#include "gui/Pages.h"
#include "gui/Browser.h"
#include "gui/BankPanel.h"

// The 9 knobs of one layer (A or B). Both exist; the layer tabs show one at a time.
class LayerControls : public juce::Component
{
public:
    LayerControls (NexGenProcessor& p, int layerIndex);
    void resized() override;

private:
    juce::OwnedArray<nexgen::Knob> knobs;
};

// Shown over the displays when the 30-day trial has ended (release builds only).
class TrialOverlay : public juce::Component
{
public:
    TrialOverlay();
    void paint (juce::Graphics& g) override;
    void resized() override;
    juce::TextButton activate { "Enter license key" }, getKey { "Get a free key" };
};

class NexGenEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget,
                     public nexgen::ParamMenuHost, private juce::Timer
{
public:
    explicit NexGenEditor (NexGenProcessor&);
    ~NexGenEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Drop WAVs (or folders of them) anywhere on NexGen: they become bank U
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void toggleBrowser (bool show);   // public for the render test
    void toggleBankPanel (bool show);

    // ParamMenuHost: right-click a knob
    void showParamMenu (juce::Component& source, const juce::String& paramID) override;
    juce::String learningParam() const override { return proc.getLearningParam(); }
    int midiCC (const juce::String& paramID) const override { return proc.getMidiCC (paramID); }

    static constexpr int baseW = 1200, baseH = 852;

private:
    class Rack : public juce::Component
    {
    public:
        explicit Rack (NexGenEditor& e) : owner (e) { setOpaque (true); }
        void paint (juce::Graphics& g) override { owner.paintRack (g); }
    private:
        NexGenEditor& owner;
    };

    void paintRack (juce::Graphics& g);
    void paintChassis (juce::Graphics& g);   // everything static, rendered once per display scale
    void layoutRack();
    void timerCallback() override;

    void selectLayer (int layer);
    void refreshBrowser (bool force);
    void fillCategoryBox (const juce::String& bank);
    void fillSoundBox (const juce::String& bank, const juce::String& category);
    void stepSound (int delta);
    void updateLCD();
    void updateBadge();

    void showPresetMenu();
    void showSaveDialog();
    void showLicenseDialog();
    void startActivation (const juce::String& key);

    NexGenProcessor& proc;
    nexgen::NexGenLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 700 };
    Rack rack { *this };
    juce::Image chassis, crownImage;
    float chassisScale = 0.0f;
    int currentLayer = 0;
    juce::String shownSoundId;
    int shownLayer = -1;
    int tick = 0;

    // Header
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, presetButton, saveButton { "Save" }, licenseBadge;

    // Displays
    nexgen::LCDDisplay lcd { 3, 20 };
    nexgen::DataWheel wheel;
    std::unique_ptr<nexgen::WaveformDisplay> waveform;
    std::unique_ptr<nexgen::LevelMeter> meter;

    // Layer section
    juce::TextButton tabA { "Layer A" }, tabB { "Layer B" };
    juce::ToggleButton onA { "On" }, onB { "On" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAAttach, onBAttach;
    juce::ComboBox bankBox, categoryBox, soundBox;
    juce::String browseBank;   // bank letter shown in the browser
    juce::TextButton soundPrev { "<" }, soundNext { ">" }, keyButton { "Key" };
    std::unique_ptr<LayerControls> layerControls[2];
    std::unique_ptr<nexgen::EnvelopeView> envelope;

    // Machine
    std::unique_ptr<nexgen::ChoiceButtons> machineButtons;
    std::unique_ptr<nexgen::Knob> machineAmount;

    // Filter / play / macros / fx
    std::unique_ptr<nexgen::ChoiceButtons> playMode;
    juce::ComboBox filterType;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttach;
    juce::OwnedArray<nexgen::Knob> filterKnobs, playKnobs, macroKnobs, fxKnobs;
    juce::ToggleButton scaleButton { "Scale" };
    juce::ComboBox scaleRoot, scaleType, delayTime;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> scaleAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rootAttach, typeAttach, delayAttach;

    // Keyboard
    std::unique_ptr<nexgen::NeonKeyboard> keyboard;

    // Pages (lower half): MAIN / MOD / ARP & CHORDS / CHARACTER
    nexgen::MainPage mainPage;
    std::unique_ptr<nexgen::ModPage> modPage;
    std::unique_ptr<nexgen::ArpPage> arpPage;
    std::unique_ptr<nexgen::CharacterPage> charPage;
    std::unique_ptr<nexgen::VoiceSeqPage> voicePage;
    static constexpr int numPages = 5;
    juce::TextButton pageTabs[numPages], browseButton { "Browser" }, bankButton { "Bank" };
public:
    std::unique_ptr<nexgen::BankPanel> bankPanel;   // public for the render test
private:
    juce::String shownLearn;
    int currentPage = 0;
public:
    void showPage (int page);
private:

    TrialOverlay trialOverlay;

    std::unique_ptr<nexgen::Browser> browser;
    struct DropOverlay : public juce::Component
    {
        void paint (juce::Graphics& g) override;
    } dropOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NexGenEditor)
};
