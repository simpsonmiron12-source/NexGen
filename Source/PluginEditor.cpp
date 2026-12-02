#include "PluginEditor.h"
#include "gui/Theme.h"
#include "gui/Neon.h"
#include "Paths.h"

using namespace nexgen;
using State = ocr::LicenseClient::State;

namespace layout
{
    using R = juce::Rectangle<int>;
    const R layerInfo  {  292, 424, 514, 58 };
    const R machineInfo{  840, 380, 198, 96 };
    const R lcdPanel   {   16,  72, 392, 176 };
    const R wheelPanel {  416,  72, 128, 176 };
    const R wavePanel  {  552,  72, 508, 176 };
    const R meterPanel { 1068,  72, 116, 176 };
    const R layer      {   16, 256, 804, 236 };
    const R machine    {  828, 256, 356, 236 };
    const R pageBar    {   16, 500, 1168, 34 };
    const R lower      {   16, 540, 1168, 216 };   // the switchable page area
    const R filter     {   16, 540, 376, 216 };
    const R play       {  400, 540, 240, 216 };
    const R macros     {  648, 540, 256, 216 };
    const R fx         {  912, 540, 272, 216 };
    const R keys       {   16, 764, 1168, 80 };
    inline R inPage (R r) { return r - lower.getPosition(); }
}

// ============================================================================================ LayerControls
LayerControls::LayerControls (NexGenProcessor& p, int l)
{
    struct Def { const char* suffix; const char* label; bool bipolar; };
    const Def defs[] = { { "Level", "Level", false }, { "Pan", "Pan", true }, { "Tune", "Tune", true },
                         { "Fine", "Fine", true }, { "Start", "Start", false }, { "Attack", "Attack", false },
                         { "Decay", "Decay", false }, { "Sustain", "Sustain", false }, { "Release", "Release", false } };
    for (auto& d : defs)
        addAndMakeVisible (knobs.add (new Knob (p.apvts, pid::layer (l, d.suffix), d.label, Knob::Size::Normal, d.bipolar)));
}

void LayerControls::resized()
{
    const float w = (float) getWidth() / 9.0f;
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (juce::Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (3.0f, 0).toNearestInt());
}

// ============================================================================================ TrialOverlay
TrialOverlay::TrialOverlay()
{
    addAndMakeVisible (activate);
    addAndMakeVisible (getKey);
    activate.setToggleState (true, juce::dontSendNotification);
}

void TrialOverlay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (theme::bg.withAlpha (0.96f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (theme::amber);
    g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 1.5f);
    auto t = r.reduced (20.0f).withTrimmedBottom (64.0f);
    g.setColour (theme::silk);
    g.setFont (theme::font (32.0f, theme::Weight::Black));
    g.drawText ("YOUR 30-DAY TRIAL HAS ENDED", t.removeFromTop (t.getHeight() * 0.6f), juce::Justification::centredBottom);
    g.setColour (theme::amber);
    g.setFont (theme::font (16.0f, theme::Weight::SemiBold));
    g.drawFittedText ("NexGen is muted. Enter your free OCR Audio license key to unlock it forever on this computer.",
                      t.toNearestInt(), juce::Justification::centredTop, 2);
}

void TrialOverlay::resized()
{
    auto r = getLocalBounds().reduced (20).removeFromBottom (48).withSizeKeepingCentre (500, 40);
    activate.setBounds (r.removeFromLeft (240));
    r.removeFromLeft (20);
    getKey.setBounds (r);
}

// ============================================================================================ Editor
NexGenEditor::NexGenEditor (NexGenProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (rack);
    crownImage = theme::crown();

    // ---- Header
    for (auto* b : { &prevPreset, &nextPreset, &presetButton, &saveButton, &licenseBadge })
        rack.addAndMakeVisible (b);
    prevPreset.onClick   = [this] { proc.presets->step (-1); };
    nextPreset.onClick   = [this] { proc.presets->step (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    saveButton.onClick   = [this] { showSaveDialog(); };
    licenseBadge.onClick = [this] { showLicenseDialog(); };
    presetButton.setTooltip ("Browse presets");
    presetButton.getProperties().set ("screen", true);
    licenseBadge.getProperties().set ("screen", true);
    licenseBadge.setTooltip ("License / activation");

    // ---- Displays
    rack.addAndMakeVisible (lcd);
    lcd.onClick = [this] { showPresetMenu(); };
    lcd.levelSource = [this] { return juce::jmax (proc.getOutputPeak (0), proc.getOutputPeak (1)); };
    rack.addAndMakeVisible (wheel);
    wheel.onStep = [this] (int d) { proc.presets->step (d); };
    waveform = std::make_unique<WaveformDisplay> (proc, [this] { return currentLayer; });
    rack.addAndMakeVisible (*waveform);
    meter = std::make_unique<LevelMeter> (proc);
    rack.addAndMakeVisible (*meter);

    // ---- Layers
    for (auto* b : { &tabA, &tabB })
    {
        rack.addAndMakeVisible (b);
        b->setClickingTogglesState (false);
    }
    tabA.onClick = [this] { selectLayer (0); };
    tabB.onClick = [this] { selectLayer (1); };
    rack.addAndMakeVisible (onA);
    rack.addAndMakeVisible (onB);
    onAAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::layer (0, "On"), onA);
    onBAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::layer (1, "On"), onB);

    rack.addAndMakeVisible (bankBox);
    rack.addAndMakeVisible (categoryBox);
    rack.addAndMakeVisible (soundBox);
    bankBox.setTextWhenNothingSelected ("BANK");
    bankBox.setTooltip ("Sound bank - each bank folder (A, B, C ...) you add in the builder");
    categoryBox.setTextWhenNothingSelected ("CATEGORY");
    soundBox.setTextWhenNothingSelected ("PICK A SOUND");
    bankBox.onChange = [this]
    {
        const auto& banks = proc.bank->getBanks();
        const int i = bankBox.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (i, (int) banks.size())) return;
        browseBank = banks[(size_t) i].letter;
        fillCategoryBox (browseBank);
        categoryBox.setSelectedId (1, juce::sendNotificationSync);
    };
    categoryBox.onChange = [this] { fillSoundBox (browseBank, categoryBox.getText()); };
    soundBox.onChange = [this]
    {
        if (const auto* s = proc.bank->getSound (soundBox.getSelectedId() - 1))
            if (s->id != proc.getLayerSoundId (currentLayer))
            {
                proc.setLayerSound (currentLayer, s->id);
                refreshBrowser (true);
            }
    };
    for (auto* b : { &soundPrev, &soundNext, &keyButton })
        rack.addAndMakeVisible (b);
    soundPrev.onClick = [this] { stepSound (-1); };
    soundNext.onClick = [this] { stepSound (1); };
    keyButton.getProperties().set ("led", true);
    keyButton.getProperties().set ("ledAmber", true);
    keyButton.setTooltip ("Key tracking - on: plays chromatically. Off: plays at the original pitch (loops, phrases, hits).");
    keyButton.onClick = [this]
    {
        proc.setLayerSound (currentLayer, proc.getLayerSoundId (currentLayer), proc.getLayerKeytrack (currentLayer) ? 0 : 1);
        refreshBrowser (true);
    };

    for (int l = 0; l < 2; ++l)
    {
        layerControls[l] = std::make_unique<LayerControls> (proc, l);
        rack.addChildComponent (*layerControls[l]);
    }
    envelope = std::make_unique<EnvelopeView> (proc.apvts, [this] { return currentLayer; });
    rack.addAndMakeVisible (*envelope);

    // ---- Machine
    machineButtons = std::make_unique<ChoiceButtons> (proc.apvts, pid::mMode, juce::StringArray { "Off", "Dust", "ROM", "Cold" }, 2);
    machineButtons->onChange = [this] (int) { rack.repaint (layout::machine); };
    rack.addAndMakeVisible (*machineButtons);
    machineAmount = std::make_unique<Knob> (proc.apvts, pid::mAmount, "Amount", Knob::Size::Big);
    rack.addAndMakeVisible (*machineAmount);

    // ---- Filter
    filterType.addItemList (choices::fType, 1);
    filterType.setTooltip ("Filter type: LP 12, BP, HP, LP 24, Notch");
    mainPage.addAndMakeVisible (filterType);
    filterTypeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::fType, filterType);
    const std::tuple<juce::String, const char*, bool> fdefs[] = {
        { pid::fCutoff, "Cutoff", false }, { pid::fReso, "Reso", false }, { pid::fEnvAmt, "Env Amt", true }, { pid::fKeyTrack, "Key Trk", false },
        { pid::fAttack, "F Attack", false }, { pid::fDecay, "F Decay", false }, { pid::fSustain, "F Sustain", false }, { pid::fRelease, "F Release", false } };
    int fi = 0;
    for (auto& [id, label, bi] : fdefs)
        mainPage.addAndMakeVisible (filterKnobs.add (new Knob (proc.apvts, id, label, fi++ < 4 ? Knob::Size::Normal : Knob::Size::Small, bi)));

    // ---- Play / 808
    playMode = std::make_unique<ChoiceButtons> (proc.apvts, pid::playMode, choices::playMode);
    mainPage.addAndMakeVisible (*playMode);
    mainPage.addAndMakeVisible (playKnobs.add (new Knob (proc.apvts, pid::glide, "Glide")));
    mainPage.addAndMakeVisible (playKnobs.add (new Knob (proc.apvts, pid::velSens, "Velocity")));
    mainPage.addAndMakeVisible (playKnobs.add (new Knob (proc.apvts, pid::transpose, "Transpose", Knob::Size::Normal, true)));
    mainPage.addAndMakeVisible (scaleButton);
    scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::scaleOn, scaleButton);
    scaleRoot.addItemList (choices::keys, 1);
    scaleType.addItemList (choices::scaleType, 1);
    mainPage.addAndMakeVisible (scaleRoot);
    mainPage.addAndMakeVisible (scaleType);
    rootAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::scaleRoot, scaleRoot);
    typeAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::scaleType, scaleType);

    // ---- Macros
    mainPage.addAndMakeVisible (macroKnobs.add (new Knob (proc.apvts, pid::darkness, "Darkness", Knob::Size::Big)));
    mainPage.addAndMakeVisible (macroKnobs.add (new Knob (proc.apvts, pid::slowdown, "Slowdown", Knob::Size::Big)));
    mainPage.addAndMakeVisible (macroKnobs.add (new Knob (proc.apvts, pid::crate, "Crate", Knob::Size::Big)));

    // ---- FX
    const std::pair<juce::String, const char*> xdefs[] = {
        { pid::drive, "Drive" }, { pid::chorusMix, "Chorus" }, { pid::delayMix, "Delay" }, { pid::delayFb, "Feedback" },
        { pid::reverbMix, "Reverb" }, { pid::reverbSize, "Size" }, { pid::master, "Master" } };
    for (auto& [id, label] : xdefs)
        mainPage.addAndMakeVisible (fxKnobs.add (new Knob (proc.apvts, id, label, Knob::Size::Small)));
    delayTime.addItemList (choices::delayTime, 1);
    mainPage.addAndMakeVisible (delayTime);
    delayAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::delayTime, delayTime);

    // ---- Keyboard
    keyboard = std::make_unique<NeonKeyboard> (proc.keyboardState);
    keyboard->setAvailableRange (24, 96);
    keyboard->setOctaveForMiddleC (4);
    rack.addAndMakeVisible (*keyboard);

    // ---- Pages
    mainPage.painter = [] (juce::Graphics& g)
    {
        NexGenLookAndFeel::drawPanel (g, layout::inPage (layout::filter).toFloat(), "Filter");
        NexGenLookAndFeel::drawPanel (g, layout::inPage (layout::play).toFloat(), "Play / 808");
        NexGenLookAndFeel::drawPanel (g, layout::inPage (layout::macros).toFloat(), "Macros");
        NexGenLookAndFeel::drawPanel (g, layout::inPage (layout::fx).toFloat(), "Effects");
        const auto t = layout::inPage (juce::Rectangle<int> (layout::fx.getX() + 12, layout::fx.getY() + 128, 58, 14));
        g.setFont (theme::font (11.5f, theme::Weight::Bold));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawText ("TIME", t.translated (0, 1), juce::Justification::centred);
        g.setColour (theme::silk);
        g.drawText ("TIME", t, juce::Justification::centred);
    };
    modPage  = std::make_unique<ModPage> (proc);
    arpPage  = std::make_unique<ArpPage> (proc);
    charPage = std::make_unique<CharacterPage> (proc);
    voicePage = std::make_unique<VoiceSeqPage> (proc);
    rack.addAndMakeVisible (mainPage);
    rack.addChildComponent (*modPage);
    rack.addChildComponent (*arpPage);
    rack.addChildComponent (*charPage);
    rack.addChildComponent (*voicePage);
    static const char* tabNames[] = { "Main", "Mod / LFO", "Arp / Chords", "Character FX", "Voice / Seq" };
    for (int i = 0; i < numPages; ++i)
    {
        pageTabs[i].setButtonText (tabNames[i]);
        pageTabs[i].onClick = [this, i] { showPage (i); };
        rack.addAndMakeVisible (pageTabs[i]);
    }
    rack.addAndMakeVisible (browseButton);
    browseButton.setTooltip ("Search and audition every sound and preset");
    browseButton.onClick = [this] { toggleBrowser (! browser->isVisible()); };
    browser = std::make_unique<Browser> (proc, [this] { return currentLayer; });
    browser->onClose  = [this] { toggleBrowser (false); };
    browser->onLoaded = [this] { refreshBrowser (true); updateLCD(); };
    rack.addChildComponent (*browser);

    // BANK: install the separately shipped sound bank, add one-shot folders
    rack.addAndMakeVisible (bankButton);
    bankButton.setTooltip ("Install the sound bank (.ngbank) or add a folder of one-shots");
    bankButton.onClick = [this] { toggleBankPanel (! bankPanel->isVisible()); };
    bankPanel = std::make_unique<BankPanel> (proc);
    bankPanel->onClose = [this] { toggleBankPanel (false); };
    bankPanel->onBankChanged = [this] { refreshBrowser (true); updateLCD(); rack.repaint(); };
    bankPanel->onAddFolders = [this] (const juce::StringArray& folders) { filesDropped (folders, 0, 0); };
    rack.addChildComponent (*bankPanel);
    rack.addChildComponent (dropOverlay);
    dropOverlay.setInterceptsMouseClicks (false, false);
    showPage (0);
    if (! proc.bank->isReady())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<NexGenEditor> (this)]
        {
            if (safe != nullptr) safe->toggleBankPanel (true);
        });

    // ---- Trial overlay
    rack.addChildComponent (trialOverlay);
    trialOverlay.activate.onClick = [this] { showLicenseDialog(); };
    trialOverlay.getKey.onClick = [this] { juce::URL (proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); };

    proc.presets->onChange = [safe = juce::Component::SafePointer<NexGenEditor> (this)]
    {
        if (safe != nullptr) { safe->refreshBrowser (true); safe->updateLCD(); }
    };

    selectLayer (0);
    layoutRack();
    setResizable (true, true);
    setResizeLimits (baseW * 55 / 100, baseH * 55 / 100, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setSize (baseW, baseH);

    updateLCD();
    updateBadge();
    startTimerHz (12);
}

NexGenEditor::~NexGenEditor()
{
    proc.presets->onChange = nullptr;
    setLookAndFeel (nullptr);
}

void NexGenEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colours::black); }

void NexGenEditor::resized()
{
    rack.setBounds (0, 0, baseW, baseH);
    rack.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseW));
}

// -------------------------------------------------------------------------------------------- layout
void NexGenEditor::layoutRack()
{
    using R = juce::Rectangle<int>;

    // Header
    prevPreset.setBounds (430, 16, 34, 34);
    presetButton.setBounds (468, 16, 300, 34);
    nextPreset.setBounds (772, 16, 34, 34);
    saveButton.setBounds (812, 16, 76, 34);
    licenseBadge.setBounds (928, 16, 256, 34);

    // Displays
    lcd.setBounds (layout::lcdPanel.getX() + 12, layout::lcdPanel.getY() + 12, layout::lcdPanel.getWidth() - 24, 118);
    wheel.setBounds (layout::wheelPanel.reduced (8, 10));
    waveform->setBounds (layout::wavePanel.reduced (11));
    meter->setBounds (layout::meterPanel.getX() + 10, layout::meterPanel.getY() + 32, layout::meterPanel.getWidth() - 22, layout::meterPanel.getHeight() - 42);

    // Layer section
    const auto L = layout::layer;
    tabA.setBounds (L.getX() + 14, L.getY() + 10, 84, 30);
    onA.setBounds (L.getX() + 102, L.getY() + 10, 48, 30);
    tabB.setBounds (L.getX() + 154, L.getY() + 10, 84, 30);
    onB.setBounds (L.getX() + 242, L.getY() + 10, 48, 30);
    bankBox.setBounds (L.getX() + 296, L.getY() + 10, 96, 30);
    categoryBox.setBounds (L.getX() + 396, L.getY() + 10, 128, 30);
    soundBox.setBounds (L.getX() + 528, L.getY() + 10, 142, 30);
    soundPrev.setBounds (L.getX() + 674, L.getY() + 10, 28, 30);
    soundNext.setBounds (L.getX() + 704, L.getY() + 10, 28, 30);
    keyButton.setBounds (L.getX() + 736, L.getY() + 10, L.getWidth() - 748, 30);
    for (auto& lc : layerControls)
        lc->setBounds (L.getX() + 8, L.getY() + 48, L.getWidth() - 16, 112);
    envelope->setBounds (L.getX() + 12, L.getY() + 166, 250, 60);

    // Machine
    const auto M = layout::machine;
    machineButtons->setBounds (M.getX() + 10, M.getY() + 30, 200, 84);
    machineAmount->setBounds (M.getRight() - 136, M.getY() + 28, 126, 150);

    // Page bar + pages
    {
        const auto B = layout::pageBar;
        for (int i = 0; i < numPages; ++i)
            pageTabs[i].setBounds (B.getX() + 8 + i * 150, B.getY() + 3, 144, 28);
        browseButton.setBounds (B.getRight() - 160, B.getY() + 3, 152, 28);
        bankButton.setBounds (B.getRight() - 290, B.getY() + 3, 124, 28);
        mainPage.setBounds (layout::lower);
        for (auto* pg : { (juce::Component*) modPage.get(), (juce::Component*) arpPage.get(), (juce::Component*) charPage.get(), (juce::Component*) voicePage.get() })
            pg->setBounds (layout::lower);
    }

    // ---- MAIN page controls (page coordinates)
    using layout::inPage;
    // Filter
    const auto F = layout::filter;
    filterType.setBounds (inPage (R (F.getRight() - 140, F.getY() + 7, 122, 26)));
    for (int i = 0; i < 4; ++i)
        filterKnobs[i]->setBounds (inPage (R (F.getX() + 8 + i * 90, F.getY() + 34, 90, 94).reduced (3, 0)));
    for (int i = 0; i < 4; ++i)
        filterKnobs[4 + i]->setBounds (inPage (R (F.getX() + 8 + i * 90, F.getY() + 136, 90, 76).reduced (8, 0)));

    // Play
    const auto P = layout::play;
    playMode->setBounds (inPage (R (P.getX() + 8, P.getY() + 30, P.getWidth() - 16, 28)));
    for (int i = 0; i < 3; ++i)
        playKnobs[i]->setBounds (inPage (R (P.getX() + 8 + i * 75, P.getY() + 62, 75, 96).reduced (2, 0)));
    scaleButton.setBounds (inPage (R (P.getX() + 10, P.getY() + 172, 70, 30)));
    scaleRoot.setBounds (inPage (R (P.getX() + 82, P.getY() + 172, 56, 30)));
    scaleType.setBounds (inPage (R (P.getX() + 142, P.getY() + 172, P.getWidth() - 152, 30)));

    // Macros
    const auto Mc = layout::macros;
    for (int i = 0; i < 3; ++i)
        macroKnobs[i]->setBounds (inPage (R (Mc.getX() + 8 + i * 80, Mc.getY() + 34, 80, 172)));

    // FX
    const auto X = layout::fx;
    for (int i = 0; i < 4; ++i)
        fxKnobs[i]->setBounds (inPage (R (X.getX() + 8 + i * 64, X.getY() + 30, 64, 84)));
    delayTime.setBounds (inPage (R (X.getX() + 12, X.getY() + 150, 58, 28)));
    for (int i = 0; i < 3; ++i)
        fxKnobs[4 + i]->setBounds (inPage (R (X.getX() + 8 + (i + 1) * 64, X.getY() + 122, 64, 84)));

    keyboard->setBounds (layout::keys.reduced (16, 8));
    keyboard->setKeyWidth ((float) keyboard->getWidth() / 43.0f);

    trialOverlay.setBounds (16, 72, 1168, 176);
    browser->setBounds (16, 72, 1168, 420);
    bankPanel->setBounds (16, 72, 1168, 420);
    dropOverlay.setBounds (0, 0, baseW, baseH);
}

// -------------------------------------------------------------------------------------------- painting
void NexGenEditor::paintRack (juce::Graphics& g)
{
    const float s = juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! chassis.isValid() || std::abs (s - chassisScale) > 0.01f)
    {
        chassisScale = s;
        chassis = juce::Image (juce::Image::RGB, juce::roundToInt (baseW * s), juce::roundToInt (baseH * s), true, juce::SoftwareImageType());
        juce::Graphics cg (chassis);
        cg.addTransform (juce::AffineTransform::scale (s));
        paintChassis (cg);
    }
    g.setOpacity (1.0f);
    g.drawImage (chassis, juce::Rectangle<float> (0, 0, (float) baseW, (float) baseH));

    // Under the LCD: bank info
    {
        const auto x = layout::lcdPanel.getX() + 16, w = layout::lcdPanel.getWidth() - 32;
        const auto bankLine = proc.bank->isReady() ? "BANK  " + proc.bank->getBankName().toUpperCase() + "  -  " + proc.bank->getStatus()
                                                   : juce::String ("NO SOUND BANK  -  CLICK  BANK  (PAGE BAR, RIGHT) TO INSTALL IT");
        g.setFont (theme::font (12.5f, theme::Weight::SemiBold));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawText (bankLine, x, layout::lcdPanel.getY() + 141, w, 16, juce::Justification::centredLeft);
        g.setColour (theme::silk);
        g.drawText (bankLine, x, layout::lcdPanel.getY() + 140, w, 16, juce::Justification::centredLeft);
        g.setColour (theme::silkDim);
        g.drawText ("CLICK SCREEN TO BROWSE  -  WHEEL STEPS PRESETS", x, layout::lcdPanel.getY() + 156, w, 14, juce::Justification::centredLeft);
    }

    // Layer info screen
    {
        const auto glass = layout::layerInfo.toFloat().reduced (4.0f);
        const auto id = proc.getLayerSoundId (currentLayer);
        auto r = glass.reduced (12.0f, 7.0f);
        if (const auto* snd = proc.bank->findSound (id))
        {
            static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            neon::glowText (g, snd->bank + "-" + snd->category.toUpperCase() + "  /  " + snd->name.toUpperCase(), r.removeFromTop (22.0f),
                            theme::font (17.0f, theme::Weight::Black), theme::amber, juce::Justification::centredLeft, 6.0f, 1.0f);
            g.setColour (theme::amber.withAlpha (0.6f));
            g.setFont (theme::font (12.5f, theme::Weight::SemiBold));
            g.drawText ("LAYER " + juce::String (currentLayer == 0 ? "A" : "B") + "   -   BANK " + snd->bank + " " + proc.bank->getBankName (snd->bank).toUpperCase() + "   -   " + (proc.getLayerKeytrack (currentLayer)
                            ? "ROOT " + juce::String (notes[snd->rootNote % 12]) + juce::String (snd->rootNote / 12 - 1) : juce::String ("FIXED PITCH"))
                        + "   -   " + snd->role.toUpperCase() + (snd->source.isNotEmpty() ? "   -   " + snd->source.toUpperCase() : juce::String()),
                        r, juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (theme::amber.withAlpha (0.5f));
            g.setFont (theme::font (14.0f, theme::Weight::Bold));
            g.drawText ("NO SOUND ON THIS LAYER - PICK ONE ABOVE", r, juce::Justification::centredLeft);
        }
        neon::glassOverlay (g, glass, 4.0f, true);
    }

    // Machine description screen
    {
        static const char* names[] = { "BYPASS", "DUST", "ROM", "COLD" };
        static const char* lines[] = { "Clean signal path",
                                       "12-bit / 26 kHz sampler grit - boom bap",
                                       "16-bit / 32 kHz 90s workstation sheen - dark trap",
                                       "Clean, wide and dark - drill" };
        const int m = juce::jlimit (0, 3, machineButtons->getSelected());
        const auto glass = layout::machineInfo.toFloat().reduced (4.0f);
        auto r = glass.reduced (10.0f, 7.0f);
        neon::glowText (g, names[m], r.removeFromTop (28.0f), theme::font (24.0f, theme::Weight::Black), theme::amber,
                        juce::Justification::centredLeft, 8.0f, 1.3f);
        g.setColour (theme::amber.withAlpha (0.75f));
        g.setFont (theme::font (13.0f, theme::Weight::SemiBold));
        g.drawFittedText (juce::String (lines[m]).toUpperCase(), r.toNearestInt(), juce::Justification::topLeft, 3);
        neon::glassOverlay (g, glass, 4.0f, true);
    }
}

void NexGenEditor::paintChassis (juce::Graphics& g)
{
    using namespace juce;
    const float W = (float) baseW, H = (float) baseH;

    // ---- Chassis: dark gunmetal, brushed, vignetted
    g.setGradientFill (ColourGradient (Colour (0xff1c1a17), 0, 0, Colour (0xff0a0908), 0, H, false));
    g.fillAll();
    {
        Random rnd (1996);
        for (int y = 0; y < baseH; ++y)
        {
            g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (rnd.nextFloat() * 0.03f));
            g.fillRect (0.0f, (float) y, W, 1.0f);
        }
    }
    g.setGradientFill (ColourGradient (Colours::transparentBlack, W * 0.5f, H * 0.45f, Colours::black.withAlpha (0.55f), 0, 0, true));
    g.fillAll();

    // ---- Header: black glass slab
    {
        auto hdr = Rectangle<float> (0, 0, W, 64);
        g.setGradientFill (ColourGradient (Colour (0xff1e1b18), 0, 0, Colour (0xff060505), 0, 64, false));
        g.fillRect (hdr);
        // glossy reflection band on the top half
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.08f), 0, 0, Colours::white.withAlpha (0.0f), 0, 30, false));
        g.fillRect (hdr.withHeight (30));
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillRect (0.0f, 0.0f, W, 1.0f);
        // shadow the header throws onto the rack
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.8f), 0, 64, Colours::transparentBlack, 0, 78, false));
        g.fillRect (0.0f, 64.0f, W, 14.0f);
        // neon tube along the bottom edge, with its light washing down onto the modules

        g.setColour (Colours::black);
        g.fillRect (0.0f, 63.0f, W, 2.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillRect (0.0f, 65.0f, W, 1.0f);

        // Crown with a halo
        const auto crownR = Rectangle<float> (16, 8, 48, 48);
        if (crownImage.isValid())
        {
            neon::blurred (g, crownR, 6.0f, 0.45f, [&] (Graphics& lg)
            {
                lg.drawImage (crownImage, crownR, RectanglePlacement::centred);
            });
            g.setOpacity (1.0f);
            g.drawImage (crownImage, crownR, RectanglePlacement::centred);
        }

        // NEXGEN in chrome, with amber neon spill behind it
        GlyphArrangement ga;
        ga.addLineOfText (theme::font (42.0f, theme::Weight::BlackItalic), "NEXGEN", 72.0f, 40.0f);
        Path logo;
        ga.createPath (logo);

        g.setColour (Colours::black.withAlpha (0.8f));
        g.fillPath (logo, AffineTransform::translation (1.5f, 2.0f));
        const auto lb = logo.getBounds();
        ColourGradient chrome (Colour (0xfffffbf2), 0, lb.getY(), Colour (0xff6d665c), 0, lb.getBottom(), false);
        chrome.addColour (0.48, Colour (0xffd8d0c0));
        chrome.addColour (0.52, Colour (0xff8a8274));
        chrome.addColour (0.8, Colour (0xffc9c0ae));
        g.setGradientFill (chrome);
        g.fillPath (logo);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.strokePath (logo, PathStrokeType (0.6f));

        g.setFont (theme::font (13.0f, theme::Weight::Bold));
        g.setColour (theme::silk);
        g.drawText (String ("OCR AUDIO  -  PCM SOUND MODULE  -  v") + JucePlugin_VersionString, 74, 43, 340, 16, Justification::centredLeft);

        // Recessed well behind the preset controls
        auto well = Rectangle<float> (422, 9, 474, 48);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (well.translated (0, 1), 7.0f);
        g.setColour (Colour (0xff050404));
        g.fillRoundedRectangle (well, 7.0f);
        neon::innerShadow (g, well, 7.0f, 4.0f);
    }

    // ---- Modules
    NexGenLookAndFeel::drawPanel (g, layout::lcdPanel.toFloat(), {});
    NexGenLookAndFeel::drawPanel (g, layout::wheelPanel.toFloat(), {});
    NexGenLookAndFeel::drawPanel (g, layout::wavePanel.toFloat(), {});
    NexGenLookAndFeel::drawPanel (g, layout::meterPanel.toFloat(), "Output");
    NexGenLookAndFeel::drawPanel (g, layout::layer.toFloat(), {});
    NexGenLookAndFeel::drawPanel (g, layout::machine.toFloat(), "Machine");
    NexGenLookAndFeel::drawPanel (g, layout::keys.toFloat(), {});

    // Page bar: a recessed rail the page keys sit in
    {
        const auto B = layout::pageBar.toFloat();
        g.setColour (Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (B.translated (0, 1), 6.0f);
        g.setColour (Colour (0xff060606));
        g.fillRoundedRectangle (B, 6.0f);
        neon::innerShadow (g, B, 6.0f, 4.0f);
    }

    // Static screens drawn in the rack (text + glass go on top every repaint)
    neon::screenBezel (g, layout::layerInfo.toFloat(), 6.0f);
    neon::screenBezel (g, layout::machineInfo.toFloat(), 6.0f);

    // Divider under the layer tab row
    {
        const auto L = layout::layer.toFloat();
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRect (L.getX() + 12, L.getY() + 46, L.getWidth() - 24, 1.0f);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.fillRect (L.getX() + 12, L.getY() + 47, L.getWidth() - 24, 1.0f);
    }

    // Rack screws
    for (auto pt : { Point<float> (8, 76), Point<float> (1192, 76), Point<float> (8, 840), Point<float> (1192, 840) })
        NexGenLookAndFeel::drawScrew (g, pt, 4.5f, pt.x * 0.01f);
}

void NexGenEditor::toggleBrowser (bool show)
{
    if (show) toggleBankPanel (false);
    browser->setVisible (show);
    browseButton.setToggleState (show, juce::dontSendNotification);
    if (show) browser->toFront (true);
}

void NexGenEditor::toggleBankPanel (bool show)
{
    if (show && browser->isVisible()) toggleBrowser (false);
    bankPanel->setVisible (show);
    bankButton.setToggleState (show, juce::dontSendNotification);
    if (show) bankPanel->toFront (true);
}

static bool isDroppable (const juce::File& f)
{
    return f.isDirectory() || SampleBank::isAudioFile (f);
}

bool NexGenEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (isDroppable (juce::File (f))) return true;
    return false;
}

void NexGenEditor::fileDragEnter (const juce::StringArray&, int, int) { dropOverlay.setVisible (true); dropOverlay.toFront (false); }
void NexGenEditor::fileDragExit (const juce::StringArray&)            { dropOverlay.setVisible (false); }

void NexGenEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropOverlay.setVisible (false);
    const auto dest = paths::userSamplesDir();
    int copied = 0;
    auto copyOne = [&] (const juce::File& src, const juce::File& target)
    {
        target.getParentDirectory().createDirectory();
        if (target.existsAsFile() || src.copyFileTo (target)) ++copied;
    };
    for (auto& path : files)
    {
        const juce::File f (path);
        if (f.isDirectory())
        {
            // a dropped folder keeps its name (category) and its subfolders
            for (const auto& e : juce::RangedDirectoryIterator (f, true, "*", juce::File::findFiles))
                if (SampleBank::isAudioFile (e.getFile()))
                {
                    auto rel = e.getFile().getRelativePathFrom (f);
                    const auto sub = rel.containsChar (juce::File::getSeparatorChar())
                                       ? f.getFileName() + " " + rel.upToFirstOccurrenceOf (juce::File::getSeparatorString(), false, false)
                                       : f.getFileName();
                    copyOne (e.getFile(), dest.getChildFile (juce::File::createLegalFileName (sub)).getChildFile (e.getFile().getFileName()));
                }
        }
        else if (SampleBank::isAudioFile (f))
            copyOne (f, dest.getChildFile ("Dropped").getChildFile (f.getFileName()));
    }
    if (copied == 0) return;
    proc.reloadBank();
    refreshBrowser (true);
    updateLCD();
    toggleBrowser (true);
    browser->showUserBank();
}

void NexGenEditor::DropOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto r = getLocalBounds().toFloat().reduced (60.0f, 200.0f);
    g.setColour (theme::amber.withAlpha (0.8f));
    const float dash[] = { 12.0f, 8.0f };
    juce::Path border;
    border.addRoundedRectangle (r, 18.0f);
    juce::PathStrokeType (3.0f).createDashedStroke (border, border, dash, 2);
    g.fillPath (border);
    neon::glowText (g, "DROP TO ADD AS BANK U", r.withHeight (r.getHeight() * 0.6f), theme::font (44.0f, theme::Weight::Black),
                    theme::amber, juce::Justification::centredBottom, 10.0f, 1.2f);
    g.setColour (theme::silk);
    g.setFont (theme::font (17.0f, theme::Weight::SemiBold));
    g.drawText ("WAV / AIFF / FLAC files or whole folders  -  folders become categories  -  a note in the name (C4, F#2) sets the root",
                r.withTrimmedTop (r.getHeight() * 0.62f).withHeight (30.0f), juce::Justification::centredTop);
}

void NexGenEditor::showParamMenu (juce::Component& source, const juce::String& paramID)
{
    auto* param = proc.apvts.getParameter (paramID);
    if (param == nullptr) return;
    const int cc = proc.getMidiCC (paramID);
    juce::PopupMenu m;
    m.addSectionHeader (param->getName (40).toUpperCase());
    m.addItem (1, proc.getLearningParam() == paramID ? "Cancel MIDI learn" : "MIDI learn  (move a knob on your controller)");
    m.addItem (2, cc >= 0 ? "Forget MIDI CC " + juce::String (cc) : "No MIDI CC assigned", cc >= 0);
    m.addSeparator();
    m.addItem (3, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&source),
        [this, paramID, safe = juce::Component::SafePointer<NexGenEditor> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1)
            {
                if (proc.getLearningParam() == paramID) proc.cancelMidiLearn();
                else proc.startMidiLearn (paramID);
            }
            else if (r == 2) proc.clearMidiLearn (paramID);
            else if (r == 3)
                if (auto* p = proc.apvts.getParameter (paramID))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->getDefaultValue());
                    p->endChangeGesture();
                }
            rack.repaint();
        });
}

void NexGenEditor::showPage (int page)
{
    currentPage = juce::jlimit (0, numPages - 1, page);
    mainPage.setVisible (currentPage == 0);
    modPage->setVisible (currentPage == 1);
    arpPage->setVisible (currentPage == 2);
    charPage->setVisible (currentPage == 3);
    voicePage->setVisible (currentPage == 4);
    for (int i = 0; i < numPages; ++i)
        pageTabs[i].setToggleState (i == currentPage, juce::dontSendNotification);
    proc.apvts.state.setProperty ("page", currentPage, nullptr);
}

// -------------------------------------------------------------------------------------------- state sync
void NexGenEditor::selectLayer (int layer)
{
    currentLayer = layer;
    tabA.setToggleState (layer == 0, juce::dontSendNotification);
    tabB.setToggleState (layer == 1, juce::dontSendNotification);
    layerControls[0]->setVisible (layer == 0);
    layerControls[1]->setVisible (layer == 1);
    refreshBrowser (true);
    rack.repaint();
}

void NexGenEditor::fillCategoryBox (const juce::String& bank)
{
    categoryBox.clear (juce::dontSendNotification);
    categoryBox.addItemList (proc.bank->getCategories (bank), 1);
    soundBox.clear (juce::dontSendNotification);
}

void NexGenEditor::fillSoundBox (const juce::String& bank, const juce::String& category)
{
    soundBox.clear (juce::dontSendNotification);
    const auto current = proc.getLayerSoundId (currentLayer);
    for (int i = 0; i < proc.bank->getNumSounds(); ++i)
        if (const auto* s = proc.bank->getSound (i); s->bank == bank && s->category == category)
        {
            soundBox.addItem (s->name, i + 1);
            if (s->id == current)
                soundBox.setSelectedId (i + 1, juce::dontSendNotification);
        }
}

void NexGenEditor::refreshBrowser (bool force)
{
    const auto id = proc.getLayerSoundId (currentLayer);
    if (! force && id == shownSoundId && currentLayer == shownLayer)
        return;
    shownSoundId = id;
    shownLayer = currentLayer;

    const auto& banks = proc.bank->getBanks();
    if (bankBox.getNumItems() != (int) banks.size() || force)
    {
        bankBox.clear (juce::dontSendNotification);
        for (size_t i = 0; i < banks.size(); ++i)
            bankBox.addItem (banks[i].letter + "  " + banks[i].name.toUpperCase(), (int) i + 1);
    }
    auto bankIndex = [&banks] (const juce::String& letter)
    {
        for (size_t i = 0; i < banks.size(); ++i) if (banks[i].letter == letter) return (int) i;
        return -1;
    };

    if (const auto* s = proc.bank->findSound (id))
    {
        browseBank = s->bank;
        bankBox.setSelectedId (bankIndex (s->bank) + 1, juce::dontSendNotification);
        fillCategoryBox (s->bank);
        categoryBox.setSelectedId (proc.bank->getCategories (s->bank).indexOf (s->category) + 1, juce::dontSendNotification);
        fillSoundBox (s->bank, s->category);
    }
    else
    {
        if (browseBank.isEmpty() && ! banks.empty()) browseBank = banks.front().letter;
        bankBox.setSelectedId (bankIndex (browseBank) + 1, juce::dontSendNotification);
        fillCategoryBox (browseBank);
        categoryBox.setSelectedId (0, juce::dontSendNotification);
    }
    keyButton.setToggleState (proc.getLayerKeytrack (currentLayer), juce::dontSendNotification);
    rack.repaint (layout::layer);
}

void NexGenEditor::stepSound (int delta)
{
    const int n = proc.bank->getNumSounds();
    if (n == 0) return;
    const int cur = proc.bank->indexOf (proc.getLayerSoundId (currentLayer));
    const int next = cur < 0 ? 0 : ((cur + delta) % n + n) % n;
    proc.setLayerSound (currentLayer, proc.bank->getSound (next)->id);
    refreshBrowser (true);
}

void NexGenEditor::updateLCD()
{
    lcd.setLine (0, proc.presets->getCurrentCode() + " " + proc.presets->getCurrentName());

    auto nameOf = [this] (int l)
    {
        if (proc.apvts.getRawParameterValue (pid::layer (l, "On"))->load() < 0.5f) return juce::String();
        if (const auto* s = proc.bank->findSound (proc.getLayerSoundId (l))) return s->name;
        return juce::String();
    };
    const auto a = nameOf (0), b = nameOf (1);
    const int room = 20 - LCDDisplay::barCols - 1;   // keep clear of the bar graph
    lcd.setLine (1, (a.isNotEmpty() && b.isNotEmpty() ? a.substring (0, (room - 1) / 2) + "+" + b.substring (0, room - 1 - (room - 1) / 2)
                                                      : (a.isNotEmpty() ? a : b)).substring (0, room));

    const int mode = (int) proc.apvts.getRawParameterValue (pid::mMode)->load();
    const int amt = juce::roundToInt (proc.apvts.getRawParameterValue (pid::mAmount)->load() * 100.0f);
    auto line3 = choices::mMode[mode].toUpperCase() + (mode > 0 ? " " + juce::String (amt) + "%" : juce::String());
    if (proc.apvts.getRawParameterValue (pid::scaleOn)->load() > 0.5f)
        line3 += " " + choices::keys[(int) proc.apvts.getRawParameterValue (pid::scaleRoot)->load()]
               + (proc.apvts.getRawParameterValue (pid::scaleType)->load() < 0.5f ? "M" : "m");
    else
        line3 += " " + choices::playMode[(int) proc.apvts.getRawParameterValue (pid::playMode)->load()].toUpperCase().substring (0, 4);
    if (! proc.bank->isReady())
        line3 = "NO BANK";
    lcd.setLine (2, line3.substring (0, room));
}

void NexGenEditor::updateBadge()
{
    const auto st = proc.license.getState();
    licenseBadge.setButtonText (proc.license.describe());
    const auto col = st == State::Licensed ? theme::green : (st == State::TrialExpired ? theme::pink : theme::amber);
    licenseBadge.getProperties().set ("textColour", (juce::int64) col.getARGB());
    licenseBadge.repaint();
    trialOverlay.setVisible (st == State::TrialExpired);
}

void NexGenEditor::timerCallback()
{
    ++tick;
    updateLCD();
    refreshBrowser (false);
    if (tick % 12 == 0)
        updateBadge();

    const auto title = proc.presets->getCurrentCode() + "   " + proc.presets->getCurrentName();
    if (presetButton.getButtonText() != title)
        presetButton.setButtonText (title);

    // MIDI learn: knobs show LEARN... / their CC, so repaint when that changes
    const auto learn = proc.getLearningParam();
    if (learn != shownLearn)
    {
        shownLearn = learn;
        rack.repaint();
    }
}

// -------------------------------------------------------------------------------------------- dialogs
void NexGenEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    std::map<juce::String, juce::PopupMenu> banks;
    for (int i = 0; i < proc.presets->size(); ++i)
    {
        const auto* info = proc.presets->get (i);
        banks[info->bank].addItem (i + 1, info->code() + "   " + info->name, true, i == proc.presets->getCurrentIndex());
    }
    for (auto& [bankName, sub] : banks)
        menu.addSubMenu (bankName == "U" ? "USER" : "BANK " + bankName, sub);
    menu.addSeparator();
    menu.addItem (100000, "Reload sound bank + presets");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
                        [safe = juce::Component::SafePointer<NexGenEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 100000) { safe->proc.reloadBank(); safe->refreshBrowser (true); safe->rack.repaint(); return; }
        safe->proc.presets->load (r - 1);
    });
}

void NexGenEditor::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your sound. It goes in the USER bank.", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("name", proc.presets->getCurrentName(), {});
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<NexGenEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto res = safe->proc.presets->saveUser (w->getTextEditorContents ("name"));
        if (res.failed())
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Save").withMessage (res.getErrorMessage()).withButton ("OK", 0), nullptr);
    }), true);
}

void NexGenEditor::showLicenseDialog()
{
    auto& lic = proc.license;
    juce::Component::SafePointer<NexGenEditor> safeThis (this);

    if (lic.getState() == State::DeveloperBuild)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Developer build")
            .withMessage ("This is a developer build: everything works with no limits, forever.\n\n"
                          "Release builds (NexGen Builder > Build RELEASE) use the OCR Audio license: a 30-day trial, "
                          "then the free OCRA license key.")
            .withButton ("OK", 0).withAssociatedComponent (this), nullptr);
        return;
    }

    if (lic.getState() == State::Licensed)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("NexGen is activated")
            .withMessage ("Licensed to " + lic.getLicensedTo() + "\nKey: " + lic.getLicenseKey()
                          + "\n\nUnlocked forever on this computer - and so is every other OCR Audio plugin. Thank you for supporting OCR Audio!"
                          + "\n\n(Moving to a new computer? Contact OCR Audio support and we'll free your key.)")
            .withButton ("Remove from this computer", 1).withButton ("OK", 0).withAssociatedComponent (this),
            [safeThis] (int r) { if (r == 1 && safeThis != nullptr) { safeThis->proc.license.removeFromThisComputer(); safeThis->updateBadge(); } });
        return;
    }

    const auto intro = lic.getState() == State::TrialExpired
        ? juce::String ("Your 30-day trial has ended and NexGen is muted.\nPaste your free license key to unlock it forever on this computer.")
        : "Trial: " + juce::String (lic.trialDaysLeft()) + " days left, everything unlocked.\nPaste your free license key to unlock NexGen forever on this computer.";
    auto* w = new juce::AlertWindow ("Activate NexGen", intro, juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    w->addTextEditor ("key", "", "License key (OCRA-XXXX-XXXX-XXXX)");
    w->addButton ("Activate", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Get a free key", 2);
    w->addButton ("Later", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, w] (int result)
    {
        if (safeThis == nullptr) return;
        if (result == 2) { juce::URL (safeThis->proc.license.getConfig().websiteUrl).launchInDefaultBrowser(); return; }
        if (result == 1) safeThis->startActivation (w->getTextEditorContents ("key"));
    }), true);
}

void NexGenEditor::startActivation (const juce::String& key)
{
    juce::Component::SafePointer<NexGenEditor> safeThis (this);
    if (! ocr::LicenseClient::looksLikeKey (key))
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("That doesn't look like a key")
            .withMessage ("License keys look like  OCRA-XXXX-XXXX-XXXX.  Copy it from your download email or the download page.")
            .withButton ("Try again", 0).withAssociatedComponent (this),
            [safeThis] (int) { if (safeThis != nullptr) safeThis->showLicenseDialog(); });
        return;
    }

    auto* busy = new juce::AlertWindow ("Activating NexGen", "Contacting the OCR Audio license server...", juce::MessageBoxIconType::NoIcon, this);
    busy->setLookAndFeel (&lnf);
    busy->enterModalState (true, nullptr, true);
    juce::Component::SafePointer<juce::AlertWindow> busySafe (busy);

    proc.license.activateAsync (key, [safeThis, busySafe] (ocr::LicenseClient::ActivationResult r)
    {
        if (busySafe != nullptr) busySafe->exitModalState (0);
        if (safeThis == nullptr) return;
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
            .withTitle (r.ok ? "Activated - thank you!" : "Activation didn't work")
            .withMessage (r.ok ? juce::String ("NexGen - and every OCR Audio plugin - is now unlocked forever on this computer.") : r.message)
            .withButton ("OK", 0).withAssociatedComponent (safeThis.getComponent()), nullptr);
        safeThis->updateBadge();
    });
}
