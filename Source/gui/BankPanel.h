#pragma once
#include "Pages.h"

class NexGenProcessor;

namespace nexgen
{
    // BANK: install the sound bank (a NexGen .ngbank file you ship separately from the plugin),
    // add a folder of one-shots (bank U), see what's loaded and where it lives.
    class BankPanel : public PageBase, private juce::Timer
    {
    public:
        explicit BankPanel (NexGenProcessor& p);
        ~BankPanel() override;
        void resized() override;
        void paintOverChildren (juce::Graphics& g) override;

        std::function<void()> onClose, onBankChanged;
        std::function<void (const juce::StringArray&)> onAddFolders;   // the editor's drag & drop handler

        void chooseBankFile();
        void startInstall (const juce::File& source);     // public for the test
        bool isInstalling() const { return copier != nullptr; }

    protected:
        void paintPanels (juce::Graphics& g) override;

    private:
        void timerCallback() override;
        void finishInstall();
        void setMessage (const juce::String& m, bool error = false);

        class CopyThread;
        NexGenProcessor& proc;
        juce::TextButton installButton { "Install bank file (.ngbank)..." }, folderButton { "Add one-shots folder..." },
                         showButton { "Show bank folder" }, reloadButton { "Reload" }, closeButton { "Close" };
        std::unique_ptr<juce::FileChooser> chooser;
        std::unique_ptr<CopyThread> copier;
        juce::String message;
        bool messageIsError = false;
        float shownProgress = -1.0f;
    };
}
