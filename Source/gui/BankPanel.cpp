#include "BankPanel.h"
#include "Theme.h"
#include "Neon.h"
#include "NexGenLookAndFeel.h"
#include "../PluginProcessor.h"
#include "../Paths.h"

namespace nexgen
{
using namespace juce;
using R = Rectangle<int>;

namespace banklayout
{
    const R info    { 0, 0, 760, 420 };
    const R actions { 768, 0, 400, 420 };
}

// Copies the chosen bank next to the installed one (".part"), in the background, with progress
class BankPanel::CopyThread : public Thread
{
public:
    CopyThread (File src, File dst) : Thread ("NexGen bank install"), source (std::move (src)), target (std::move (dst)) {}
    void run() override
    {
        target.getParentDirectory().createDirectory();
        target.deleteFile();
        FileInputStream in (source);
        std::unique_ptr<FileOutputStream> out (target.createOutputStream (1 << 20));
        if (! in.openedOk() || out == nullptr || ! out->openedOk()) { error = "Couldn't write to " + target.getParentDirectory().getFullPathName(); return; }
        const auto total = jmax ((int64) 1, in.getTotalLength());
        HeapBlock<char> buf (1 << 20);
        int64 done = 0;
        while (! threadShouldExit())
        {
            const int n = in.read (buf.get(), 1 << 20);
            if (n <= 0) break;
            if (! out->write (buf.get(), (size_t) n)) { error = "The disk is full or not writable."; return; }
            done += n;
            progress = (float) ((double) done / (double) total);
        }
        out->flush();
        if (threadShouldExit()) { error = "Cancelled."; return; }
        if (done != total) error = "The copy stopped early.";
        finished = true;
    }
    File source, target;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> finished { false };
    String error;
};

BankPanel::BankPanel (NexGenProcessor& p) : proc (p)
{
    for (auto* b : { &installButton, &folderButton, &showButton, &reloadButton, &closeButton })
        addAndMakeVisible (b);
    installButton.setToggleState (true, dontSendNotification);   // lit: the main action
    installButton.setTooltip ("Pick the NexGen sound bank file (NexGen-SoundBank-x.x.x.ngbank) - it's copied into place and loaded");
    folderButton.setTooltip ("Pick a folder of WAV/AIFF/FLAC one-shots - they show up as bank U (its subfolders become categories)");
    installButton.onClick = [this] { chooseBankFile(); };
    folderButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Pick a folder of one-shots (WAV / AIFF / FLAC)", File(), "*");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
            [this] (const FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == File() || ! f.isDirectory()) return;
                if (onAddFolders) onAddFolders (StringArray (f.getFullPathName()));
                setMessage ("Added " + f.getFileName() + " as bank U.");
            });
    };
    showButton.onClick = [this]
    {
        auto f = proc.bank->getLoadedFile();
        if (f.existsAsFile()) f.revealToUser();
        else { paths::userBankDir().createDirectory(); paths::userBankDir().startAsProcess(); }
    };
    reloadButton.onClick = [this]
    {
        proc.reloadBank();
        if (onBankChanged) onBankChanged();
        setMessage (proc.bank->isReady() ? "Reloaded." : "Still no bank - install one.", ! proc.bank->isReady());
    };
    closeButton.onClick = [this] { if (onClose) onClose(); };
}

BankPanel::~BankPanel()
{
    if (copier) copier->stopThread (4000);
}

void BankPanel::setMessage (const String& m, bool error)
{
    message = m;
    messageIsError = error;
    repaint();
}

void BankPanel::chooseBankFile()
{
    chooser = std::make_unique<FileChooser> ("Pick the NexGen sound bank (.ngbank)", File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Downloads"), "*.ngbank");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
        [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) startInstall (f);
        });
}

void BankPanel::startInstall (const File& source)
{
    if (copier) return;
    if (! SampleBank::isBankFile (source))
    {
        setMessage (source.getFileName() + " isn't a NexGen sound bank. Pick the .ngbank file that came with NexGen.", true);
        return;
    }
    const auto target = paths::userBankDir().getChildFile ("NexGen.ngbank");
    if (source == target) { proc.reloadBank(); if (onBankChanged) onBankChanged(); setMessage ("That bank is already installed - reloaded it."); return; }
    paths::userBankDir().createDirectory();
    if (paths::userBankDir().getBytesFreeOnVolume() < source.getSize() + (64 << 20))
    {
        setMessage ("Not enough free disk space: the bank needs " + File::descriptionOfSizeInBytes (source.getSize()) + ".", true);
        return;
    }
    copier = std::make_unique<CopyThread> (source, target.withFileExtension ("ngbank.part"));
    copier->startThread();
    for (auto* b : { &installButton, &folderButton, &reloadButton }) b->setEnabled (false);
    setMessage ("Installing " + source.getFileName() + " (" + File::descriptionOfSizeInBytes (source.getSize()) + ") ...");
    startTimerHz (15);
}

void BankPanel::finishInstall()
{
    const auto part = copier->target;
    const auto err = copier->error;
    copier.reset();
    stopTimer();
    shownProgress = -1.0f;
    for (auto* b : { &installButton, &folderButton, &reloadButton }) b->setEnabled (true);
    if (err.isNotEmpty()) { part.deleteFile(); setMessage ("Install failed: " + err, true); return; }

    const auto target = part.getSiblingFile ("NexGen.ngbank");
    proc.bank->releaseFile();                       // let go of the old file first (Windows can't replace a mapped file)
    target.deleteFile();
    if (! part.moveFileTo (target)) { setMessage ("Couldn't put the bank in place - close other apps using NexGen and try again.", true); return; }
    proc.reloadBank();
    if (onBankChanged) onBankChanged();
    if (proc.bank->isReady())
        setMessage ("Installed - " + String (proc.bank->getNumSounds()) + " sounds ready. Every NexGen (VST3, AU, app) on this computer uses it.");
    else
        setMessage ("The file was copied but didn't load - it may be damaged. Download it again.", true);
}

void BankPanel::timerCallback()
{
    if (! copier) return;
    shownProgress = copier->progress.load();
    repaint (banklayout::info);
    if (! copier->isThreadRunning())
        finishInstall();
}

void BankPanel::resized()
{
    PageBase::resized();
    const auto A = banklayout::actions;
    int y = A.getY() + 40;
    for (auto* b : { &installButton, &folderButton, &showButton, &reloadButton })
    {
        b->setBounds (A.getX() + 20, y, A.getWidth() - 40, b == &installButton ? 44 : 34);
        y += b == &installButton ? 56 : 44;
    }
    closeButton.setBounds (A.getX() + 20, A.getBottom() - 54, A.getWidth() - 40, 34);
}

void BankPanel::paintPanels (Graphics& g)
{
    g.setColour (Colour (0xff0b0a09));   // solid backing: nothing behind shows through between the two modules
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    NexGenLookAndFeel::drawPanel (g, banklayout::info.toFloat(), "Sound Bank");
    NexGenLookAndFeel::drawPanel (g, banklayout::actions.toFloat(), "Install");
    neon::screenBezel (g, banklayout::info.reduced (16).withTrimmedTop (22).toFloat(), 7.0f);

    // how-to under the buttons
    const auto A = banklayout::actions;
    g.setFont (theme::font (12.0f, theme::Weight::SemiBold));
    g.setColour (theme::silkDim);
    g.drawFittedText ("The sound bank is one file (NexGen-SoundBank-x.x.x.ngbank).\n"
                      "Install it once: every NexGen on this computer - VST3, AU and the app - uses it.\n\n"
                      "One-shots: pick any folder of WAVs and they show up as bank U. You can also drag files onto NexGen.",
                      R (A.getX() + 22, A.getY() + 236, A.getWidth() - 44, 110), Justification::topLeft, 8);
}

void BankPanel::paintOverChildren (Graphics& g)
{
    const auto glass = banklayout::info.reduced (16).withTrimmedTop (22).toFloat().reduced (4.0f);
    auto r = glass.reduced (18.0f, 14.0f);
    auto line = [&] (const String& t, float size, Colour c, bool glow = false)
    {
        auto row = r.removeFromTop (size + 9.0f);
        if (glow) neon::glowText (g, t, row, theme::font (size, theme::Weight::Black), c, Justification::centredLeft, 6.0f, 1.0f);
        else { g.setFont (theme::font (size, theme::Weight::Bold)); g.setColour (c); g.drawText (t, row, Justification::centredLeft, true); }
    };

    const bool ready = proc.bank->isReady();
    const auto file = proc.bank->getLoadedFile();
    if (ready)
    {
        line (String (proc.bank->getNumSounds()) + " SOUNDS LOADED", 24.0f, theme::amber, true);
        line (file.existsAsFile() ? file.getFullPathName() : String ("(sound folder)"), 12.5f, theme::amber.withAlpha (0.7f));
        if (file.existsAsFile())
            line (File::descriptionOfSizeInBytes (file.getSize()).toUpperCase() + "   -   "
                  + (file.isAChildOf (paths::userBankDir()) || file.getParentDirectory() == paths::userBankDir() ? String ("INSTALLED WITH THE BANK BUTTON")
                     : file.getParentDirectory() == paths::sharedBankDir() ? String ("INSTALLED BY THE INSTALLER") : String ("BUILT INTO THIS PLUGIN")),
                  12.5f, theme::amber.withAlpha (0.7f));
        r.removeFromTop (8.0f);
        for (const auto& b : proc.bank->getBanks())
        {
            if (r.getHeight() < 40.0f) break;
            line ("BANK " + b.letter + "   " + b.name.toUpperCase() + "   -   " + String (b.count) + " SOUNDS", 15.0f, theme::amber);
        }
    }
    else
    {
        line ("NO SOUND BANK INSTALLED", 24.0f, theme::ledRed, true);
        line ("Click  INSTALL BANK FILE  and pick NexGen-SoundBank-x.x.x.ngbank", 15.0f, theme::amber);
        line ("(it comes as a separate download next to the NexGen installer)", 13.0f, theme::amber.withAlpha (0.7f));
    }

    // install progress + messages at the bottom of the screen
    auto bottom = glass.reduced (18.0f, 14.0f).removeFromBottom (54.0f);
    if (shownProgress >= 0.0f)
    {
        auto bar = bottom.removeFromTop (20.0f);
        g.setColour (theme::amberDim.withAlpha (0.6f));
        g.fillRoundedRectangle (bar, 3.0f);
        auto lit = bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, shownProgress));
        g.setColour (theme::amberGlow.withAlpha (0.35f));
        g.fillRoundedRectangle (lit.expanded (2.0f), 4.0f);
        g.setColour (theme::amber);
        g.fillRoundedRectangle (lit, 3.0f);
        g.setColour (Colours::black);
        g.setFont (theme::font (12.0f, theme::Weight::Black));
        g.drawText (String (roundToInt (shownProgress * 100.0f)) + "%", bar, Justification::centred);
        bottom.removeFromTop (6.0f);
    }
    if (message.isNotEmpty())
    {
        g.setFont (theme::font (13.5f, theme::Weight::Bold));
        g.setColour (messageIsError ? theme::ledRed : theme::green);
        g.drawFittedText (message, bottom.toNearestInt(), Justification::topLeft, 2);
    }
    neon::glassOverlay (g, glass, 5.0f, true);
}
}
