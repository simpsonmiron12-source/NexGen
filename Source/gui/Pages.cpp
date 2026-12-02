#include "Pages.h"
#include "Theme.h"
#include "Neon.h"
#include "NexGenLookAndFeel.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"
#include "../engine/NoteFX.h"

namespace nexgen
{
using namespace juce;
using R = Rectangle<int>;

// ============================================================================================ PageBase
void PageBase::paint (Graphics& g)
{
    const float s = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! cache.isValid() || std::abs (s - cacheScale) > 0.01f)
    {
        cacheScale = s;
        cache = Image (Image::ARGB, jmax (1, roundToInt ((float) getWidth() * s)), jmax (1, roundToInt ((float) getHeight() * s)), true, SoftwareImageType());
        Graphics cg (cache);
        cg.addTransform (AffineTransform::scale (s));
        paintPanels (cg);
    }
    g.setOpacity (1.0f);
    g.drawImage (cache, getLocalBounds().toFloat());
}

void PageBase::panel (Graphics& g, R r, const String& title)
{
    NexGenLookAndFeel::drawPanel (g, r.toFloat(), title);
}

void PageBase::label (Graphics& g, const String& text, R r, Justification j)
{
    g.setFont (theme::font (11.5f, theme::Weight::Bold));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawText (text.toUpperCase(), r.translated (0, 1), j);
    g.setColour (theme::silk);
    g.drawText (text.toUpperCase(), r, j);
}

// ============================================================================================ ParamPage
ParamPage::ParamPage (NexGenProcessor& p) : proc (p) {}

Knob& ParamPage::knob (const String& id, const String& text, Knob::Size size, bool bipolar)
{
    auto* k = knobs.add (new Knob (proc.apvts, id, text, size, bipolar));
    addAndMakeVisible (k);
    return *k;
}

ComboBox& ParamPage::combo (const String& id)
{
    auto* c = combos.add (new ComboBox());
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->addItemList (p->choices, 1);
    if (auto* p = proc.apvts.getParameter (id))
        c->setTooltip (p->getName (64));
    addAndMakeVisible (c);
    comboAtt.add (new AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *c));
    return *c;
}

ToggleButton& ParamPage::toggle (const String& id, const String& text)
{
    auto* t = toggles.add (new ToggleButton (text));
    addAndMakeVisible (t);
    buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, id, *t));
    return *t;
}

TextButton& ParamPage::ledButton (const String& id, const String& text)
{
    auto* b = buttons.add (new TextButton (text));
    b->setClickingTogglesState (true);
    b->getProperties().set ("led", true);
    b->getProperties().set ("ledAmber", true);
    if (auto* p = proc.apvts.getParameter (id))
        b->setTooltip (p->getName (64));
    addAndMakeVisible (b);
    buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, id, *b));
    return *b;
}

ChoiceButtons& ParamPage::choices (const String& id, const StringArray& labels, int columns)
{
    auto* c = choiceSets.add (new ChoiceButtons (proc.apvts, id, labels, columns));
    addAndMakeVisible (c);
    return *c;
}

// ============================================================================================ MOD page
namespace modlayout
{
    const R lfo[2] { { 0, 0, 232, 216 }, { 240, 0, 232, 216 } };
    const R matrix { 480, 0, 380, 216 };
    const R pitch  { 868, 0, 300, 216 };
}

ModPage::ModPage (NexGenProcessor& p) : ParamPage (p)
{
    for (int i = 0; i < 2; ++i)
    {
        combo (pid::lfo (i, "Shape"));
        ledButton (pid::lfo (i, "Sync"), "Sync");
        knob (pid::lfo (i, "Rate"), "Rate", Knob::Size::Normal);
        knob (pid::lfo (i, "Fade"), "Fade In");
        combo (pid::lfo (i, "Div"));
        ledButton (pid::lfo (i, "Retrig"), "Retrig");
    }
    for (int i = 0; i < 4; ++i)
    {
        combo (pid::mod (i, "Src"));
        combo (pid::mod (i, "Dst"));
        knob (pid::mod (i, "Amt"), "Amount", Knob::Size::Small, true);
    }
    knob (pid::pEnvAmt, "Pitch Env", Knob::Size::Normal, true);
    knob (pid::pEnvTime, "Time");
    ledButton (pid::layer (0, "Reverse"), "Reverse A");
    ledButton (pid::layer (0, "Loop"), "Loop A");
    ledButton (pid::layer (1, "Reverse"), "Reverse B");
    ledButton (pid::layer (1, "Loop"), "Loop B");
    combo (pid::layerMode);
    knob (pid::splitVel, "Vel Split");
    knob (pid::splitKey, "Key Split");
    startTimerHz (30);
}

void ModPage::resized()
{
    PageBase::resized();
    int c = 0, b = 0, k = 0;
    for (int i = 0; i < 2; ++i)
    {
        const auto L = modlayout::lfo[i];
        combos[c++]->setBounds (L.getX() + 18, L.getY() + 36, 116, 26);
        buttons[b++]->setBounds (L.getX() + 140, L.getY() + 36, 76, 26);
        knobs[k++]->setBounds (L.getX() + 12, L.getY() + 68, 104, 100);
        knobs[k++]->setBounds (L.getX() + 128, L.getY() + 74, 84, 88);
        combos[c++]->setBounds (L.getX() + 18, L.getY() + 176, 116, 26);
        buttons[b++]->setBounds (L.getX() + 140, L.getY() + 176, 76, 26);
    }
    const auto M = modlayout::matrix;
    for (int i = 0; i < 4; ++i)
    {
        const int cx = M.getX() + 30 + (i % 2) * 176, cy = M.getY() + 34 + (i / 2) * 90;
        combos[c++]->setBounds (cx, cy + 6, 104, 26);
        combos[c++]->setBounds (cx, cy + 46, 104, 26);
        knobs[k++]->setBounds (cx + 106, cy, 62, 82);
    }
    const auto P = modlayout::pitch;
    knobs[k++]->setBounds (P.getX() + 8, P.getY() + 30, 90, 100);
    knobs[k++]->setBounds (P.getX() + 98, P.getY() + 38, 70, 86);
    for (int i = 0; i < 4; ++i)
        buttons[b++]->setBounds (P.getX() + 174, P.getY() + 34 + i * 25, 112, 23);
    combos[c++]->setBounds (P.getX() + 14, P.getY() + 166, 140, 28);
    knobs[k++]->setBounds (P.getX() + 162, P.getY() + 132, 64, 76);
    knobs[k++]->setBounds (P.getX() + 228, P.getY() + 132, 64, 76);
}

void ModPage::paintPanels (Graphics& g)
{
    panel (g, modlayout::lfo[0], "LFO 1");
    panel (g, modlayout::lfo[1], "LFO 2");
    panel (g, modlayout::matrix, "Mod Matrix");
    panel (g, modlayout::pitch, "Pitch / Layers");
    const auto M = modlayout::matrix;
    for (int i = 0; i < 4; ++i)
    {
        const int cx = M.getX() + 30 + (i % 2) * 176, cy = M.getY() + 34 + (i / 2) * 90;
        neon::glowText (g, String (i + 1), Rectangle<float> ((float) cx - 18, (float) cy + 6, 14, 26), theme::font (16.0f, theme::Weight::Black),
                        theme::amber, Justification::centred, 4.0f, 0.8f);
        // little "routes to" arrow between source and destination
        Path arrow;
        arrow.addTriangle ((float) cx + 48, (float) cy + 36, (float) cx + 56, (float) cy + 36, (float) cx + 52, (float) cy + 42);
        g.setColour (theme::silkDim);
        g.fillPath (arrow);
    }
    label (g, "Layer Mode", R (modlayout::pitch.getX() + 14, modlayout::pitch.getY() + 146, 140, 16), Justification::centredLeft);
}

void ModPage::timerCallback()
{
    for (int i = 0; i < 2; ++i)
    {
        const float v = proc.getLfoValue (i);
        if (std::abs (v - shownLfo[i]) > 0.01f)
        {
            shownLfo[i] = v;
            repaint (modlayout::lfo[i].withHeight (34));
        }
    }
}

void ModPage::paintOverChildren (Graphics& g)
{
    // LFO activity: a lamp that breathes with the LFO
    for (int i = 0; i < 2; ++i)
    {
        const auto L = modlayout::lfo[i];
        const float v = 0.5f + 0.5f * shownLfo[i];
        NexGenLookAndFeel::drawLED (g, { (float) L.getRight() - 24.0f, (float) L.getY() + 17.0f }, 3.6f, v > 0.08f,
                                    theme::amber.withMultipliedBrightness (0.35f + 0.65f * v));
    }
}

// ============================================================================================ ARP page
namespace arplayout
{
    const R chord { 0, 0, 420, 216 };
    const R arp   { 428, 0, 740, 216 };
}

ArpPage::ArpPage (NexGenProcessor& p) : ParamPage (p)
{
    combo (pid::chordType);
    choices (pid::chordVoice, choices::chordVoice);
    knob (pid::chordInv, "Inversion");
    knob (pid::chordStrum, "Strum");

    ledButton (pid::arpOn, "Arp On");
    ledButton (pid::arpLatch, "Latch");
    choices (pid::arpMode, choices::arpMode);
    choices (pid::arpRate, choices::arpRate);
    knob (pid::arpOct, "Octaves", Knob::Size::Normal);
    knob (pid::arpGate, "Gate", Knob::Size::Normal);
    knob (pid::arpSwing, "Swing", Knob::Size::Normal);
    startTimerHz (30);
}

void ArpPage::resized()
{
    PageBase::resized();
    const auto C = arplayout::chord, A = arplayout::arp;
    combos[0]->setBounds (C.getX() + 18, C.getY() + 36, 190, 30);
    choiceSets[0]->setBounds (C.getX() + 16, C.getY() + 74, 262, 30);
    knobs[0]->setBounds (C.getX() + 282, C.getY() + 30, 64, 84);
    knobs[1]->setBounds (C.getX() + 346, C.getY() + 30, 64, 84);

    buttons[0]->setBounds (A.getX() + 18, A.getY() + 34, 92, 30);
    buttons[1]->setBounds (A.getX() + 114, A.getY() + 34, 82, 30);
    choiceSets[1]->setBounds (A.getX() + 206, A.getY() + 34, 520, 30);
    choiceSets[2]->setBounds (A.getX() + 16, A.getY() + 76, 400, 30);
    knobs[2]->setBounds (A.getX() + 432, A.getY() + 70, 92, 104);
    knobs[3]->setBounds (A.getX() + 528, A.getY() + 70, 92, 104);
    knobs[4]->setBounds (A.getX() + 624, A.getY() + 70, 92, 104);
}

void ArpPage::paintPanels (Graphics& g)
{
    panel (g, arplayout::chord, "Chord Memory");
    panel (g, arplayout::arp, "Arpeggiator");
    const auto C = arplayout::chord, A = arplayout::arp;
    neon::screenBezel (g, R (C.getX() + 14, C.getY() + 116, C.getWidth() - 28, 88).toFloat(), 6.0f);
    neon::screenBezel (g, R (A.getX() + 14, A.getY() + 116, 404, 88).toFloat(), 6.0f);
}

void ArpPage::timerCallback()
{
    const int st = proc.noteFx.getArpStep(), len = proc.noteFx.getArpLength();
    const auto chordKey = String ((int) proc.apvts.getRawParameterValue (pid::chordType)->load()) + "|"
                        + String ((int) proc.apvts.getRawParameterValue (pid::chordVoice)->load()) + "|"
                        + String ((int) proc.apvts.getRawParameterValue (pid::chordInv)->load());
    if (st != shownStep || len != shownLen || chordKey != shownChord)
    {
        shownStep = st;
        shownLen = len;
        shownChord = chordKey;
        repaint (R (0, 116, getWidth(), 92));
    }
}

void ArpPage::paintOverChildren (Graphics& g)
{
    const auto C = arplayout::chord, A = arplayout::arp;

    // ---- chord display: two octaves of keys, chord tones lit
    {
        const auto glass = R (C.getX() + 18, C.getY() + 120, C.getWidth() - 36, 80).toFloat();
        const auto notes = NoteFX::chordIntervals ((int) proc.apvts.getRawParameterValue (pid::chordType)->load(),
                                                   (int) proc.apvts.getRawParameterValue (pid::chordVoice)->load(),
                                                   (int) proc.apvts.getRawParameterValue (pid::chordInv)->load());
        int lo = 0;
        for (int n : notes) lo = jmin (lo, n);
        const int base = lo < 0 ? -12 : 0;
        auto isOn = [&] (int semi) { for (int n : notes) if (n - base == semi) return true; return false; };
        static const int whiteSemis[] = { 0, 2, 4, 5, 7, 9, 11 };
        static const int blackAfterWhite[] = { 1, 3, -1, 6, 8, 10, -1 };   // black key to the right of each white key
        const int octaves = 3, whiteCount = 7 * octaves;
        const auto keys = glass.reduced (10.0f, 6.0f).withTrimmedTop (18.0f);
        const float kw = keys.getWidth() / (float) whiteCount;
        for (int w = 0; w < whiteCount; ++w)
        {
            const int semi = (w / 7) * 12 + whiteSemis[w % 7];
            auto k = Rectangle<float> (keys.getX() + kw * (float) w + 0.5f, keys.getY(), kw - 1.5f, keys.getHeight());
            if (isOn (semi))
            {
                g.setColour (theme::amberGlow.withAlpha (0.35f));
                g.fillRoundedRectangle (k.expanded (1.5f), 2.0f);
                g.setColour (theme::amber);
            }
            else
                g.setColour (theme::silk.withAlpha (0.13f));
            g.fillRoundedRectangle (k, 1.5f);
        }
        for (int w = 0; w < whiteCount; ++w)
        {
            const int b = blackAfterWhite[w % 7];
            if (b < 0 || w == whiteCount - 1) continue;
            const int semi = (w / 7) * 12 + b;
            auto k = Rectangle<float> (keys.getX() + kw * ((float) w + 0.66f), keys.getY(), kw * 0.68f, keys.getHeight() * 0.6f);
            g.setColour (theme::screen);
            g.fillRoundedRectangle (k.expanded (1.2f, 0.0f), 1.5f);
            g.setColour (isOn (semi) ? theme::amberHot : Colour (0xff2a2520));
            g.fillRoundedRectangle (k, 1.5f);
        }
        const auto chordName = choices::chordType[(int) proc.apvts.getRawParameterValue (pid::chordType)->load()];
        g.setColour (theme::amber);
        g.setFont (theme::font (12.0f, theme::Weight::Bold));
        g.drawText (chordName.toUpperCase() + "  -  " + String ((int) notes.size()) + (notes.size() == 1 ? " NOTE (OFF)" : " NOTES PER KEY"),
                    glass.reduced (10.0f, 4.0f).withHeight (14.0f), Justification::centredLeft);
        neon::glassOverlay (g, glass.expanded (0.0f), 4.0f, true);
    }

    // ---- arp step lamps
    {
        const auto glass = R (A.getX() + 18, A.getY() + 120, 396, 80).toFloat();
        const bool on = proc.apvts.getRawParameterValue (pid::arpOn)->load() > 0.5f;
        g.setColour (theme::amber);
        g.setFont (theme::font (12.0f, theme::Weight::Bold));
        g.drawText (! on ? "ARP OFF" : (shownLen > 0 ? "PLAYING  -  " + String (shownLen) + " NOTES IN THE PATTERN" : "HOLD SOME KEYS"),
                    glass.reduced (10.0f, 4.0f).withHeight (14.0f), Justification::centredLeft);
        const int n = jlimit (1, 16, shownLen > 0 ? shownLen : 8);
        const float w = (glass.getWidth() - 20.0f) / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            auto cell = Rectangle<float> (glass.getX() + 10.0f + w * (float) i, glass.getY() + 30.0f, w - 4.0f, 38.0f);
            const bool exists = i < n;
            const bool lit = on && shownStep >= 0 && i == shownStep % 16;
            if (lit)
            {
                g.setColour (theme::amberGlow.withAlpha (0.35f));
                g.fillRoundedRectangle (cell.expanded (3.0f), 3.0f);
            }
            g.setColour (lit ? theme::amberHot : (exists ? theme::amber.withAlpha (on ? 0.35f : 0.15f) : theme::amberDim.withAlpha (0.3f)));
            g.fillRoundedRectangle (cell, 2.0f);
        }
        neon::glassOverlay (g, glass, 4.0f, true);
    }
}

// ============================================================================================ CHARACTER page
namespace chrlayout
{
    const R tape   { 0, 0, 250, 216 };
    const R crush  { 258, 0, 150, 216 };
    const R stereo { 416, 0, 150, 216 };
    const R pump   { 574, 0, 290, 216 };
    const R gate   { 872, 0, 296, 216 };
}

CharacterPage::CharacterPage (NexGenProcessor& p) : ParamPage (p)
{
    knob (pid::wobble, "Wobble", Knob::Size::Big);
    knob (pid::vinyl, "Vinyl", Knob::Size::Big);
    knob (pid::crush, "Crush", Knob::Size::Big);
    knob (pid::width, "Width", Knob::Size::Big);
    knob (pid::pumpDepth, "Pump", Knob::Size::Big);
    choices (pid::pumpRate, choices::pumpRate, 2);
    knob (pid::gateDepth, "Gate", Knob::Size::Big);
    choices (pid::gateRate, choices::gateRate);
    combo (pid::gatePat);
    startTimerHz (30);
}

void CharacterPage::resized()
{
    PageBase::resized();
    using namespace chrlayout;
    knobs[0]->setBounds (tape.getX() + 10, tape.getY() + 40, 114, 150);
    knobs[1]->setBounds (tape.getX() + 126, tape.getY() + 40, 114, 150);
    knobs[2]->setBounds (crush.getX() + 18, crush.getY() + 40, 114, 150);
    knobs[3]->setBounds (stereo.getX() + 18, stereo.getY() + 40, 114, 150);
    knobs[4]->setBounds (pump.getX() + 12, pump.getY() + 40, 114, 150);
    choiceSets[0]->setBounds (pump.getX() + 136, pump.getY() + 40, 140, 64);
    knobs[5]->setBounds (gate.getX() + 12, gate.getY() + 40, 114, 150);
    choiceSets[1]->setBounds (gate.getX() + 134, gate.getY() + 40, 150, 30);
    combos[0]->setBounds (gate.getX() + 136, gate.getY() + 80, 146, 28);
}

void CharacterPage::paintPanels (Graphics& g)
{
    using namespace chrlayout;
    panel (g, tape, "Tape / Vinyl");
    panel (g, crush, "Bitcrush");
    panel (g, stereo, "Stereo");
    panel (g, pump, "Pump");
    panel (g, gate, "Gate");
    neon::screenBezel (g, R (pump.getX() + 136, pump.getY() + 116, 140, 84).toFloat(), 6.0f);
    neon::screenBezel (g, R (gate.getX() + 136, gate.getY() + 116, 146, 84).toFloat(), 6.0f);
}

void CharacterPage::timerCallback()
{
    const float pg = proc.getPumpGain();
    if (std::abs (pg - shownPump) > 0.004f)
    {
        shownPump = pg;
        repaint (chrlayout::pump);
    }
    const int pat = (int) proc.apvts.getRawParameterValue (pid::gatePat)->load();
    if (pat != shownPattern) { shownPattern = pat; repaint (chrlayout::gate); }
}

void CharacterPage::paintOverChildren (Graphics& g)
{
    using namespace chrlayout;
    // pump: live gain bar
    {
        const auto glass = R (pump.getX() + 140, pump.getY() + 120, 132, 76).toFloat();
        g.setColour (theme::amber);
        g.setFont (theme::font (12.0f, theme::Weight::Bold));
        g.drawText ("DUCK " + String (roundToInt ((1.0f - shownPump) * 100.0f)) + "%", glass.reduced (8.0f, 4.0f).withHeight (14.0f), Justification::centredLeft);
        auto bar = glass.reduced (10.0f, 0.0f).withTrimmedTop (28.0f).withHeight (30.0f);
        g.setColour (theme::amberDim.withAlpha (0.5f));
        g.fillRoundedRectangle (bar, 2.0f);
        auto lit = bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, shownPump));
        g.setColour (theme::amberGlow.withAlpha (0.3f));
        g.fillRoundedRectangle (lit.expanded (2.0f), 3.0f);
        g.setColour (theme::amber);
        g.fillRoundedRectangle (lit, 2.0f);
        neon::glassOverlay (g, glass.expanded (4.0f), 4.0f, true);
    }
    // gate: the 16-step pattern
    {
        static const uint16_t patterns[] = { 0xFFFF, 0b1011011010110110, 0b0101010101010101, 0b1111000011001100, 0b1101101101101101, 0b1111111100000000 };
        const int pat = jlimit (0, 5, (int) proc.apvts.getRawParameterValue (pid::gatePat)->load());
        const auto glass = R (gate.getX() + 140, gate.getY() + 120, 138, 76).toFloat();
        g.setColour (theme::amber);
        g.setFont (theme::font (12.0f, theme::Weight::Bold));
        g.drawText ("PATTERN", glass.reduced (8.0f, 4.0f).withHeight (14.0f), Justification::centredLeft);
        const float w = (glass.getWidth() - 16.0f) / 8.0f;
        for (int i = 0; i < 16; ++i)
        {
            auto cell = Rectangle<float> (glass.getX() + 8.0f + w * (float) (i % 8), glass.getY() + 26.0f + (float) (i / 8) * 22.0f, w - 3.0f, 18.0f);
            const bool open = ((patterns[pat] >> (15 - i)) & 1) != 0;
            g.setColour (open ? theme::amber : theme::amberDim.withAlpha (0.45f));
            g.fillRoundedRectangle (cell, 2.0f);
        }
        neon::glassOverlay (g, glass.expanded (4.0f), 4.0f, true);
    }
}

// ============================================================================================ STEP EDITOR
StepEditor::StepEditor (NexGenProcessor& p) : proc (p)
{
}

void StepEditor::paint (Graphics& g)
{
    const auto glass = neon::screenBezel (g, getLocalBounds().toFloat(), 6.0f);
    const int len = (int) proc.apvts.getRawParameterValue (pid::seqLen)->load();
    auto area = glass.reduced (8.0f, 8.0f);
    const float w = area.getWidth() / 16.0f;
    g.setColour (theme::amber.withAlpha (0.08f));
    for (int i = 1; i < 4; ++i)
        g.fillRect (area.getX(), area.getY() + area.getHeight() * (float) i / 4.0f, area.getWidth(), 1.0f);
    for (int i = 0; i < 16; ++i)
    {
        const float v = proc.apvts.getRawParameterValue (pid::seqStep (i))->load();
        const bool active = i < len, current = active && i == shownStep;
        auto col = Rectangle<float> (area.getX() + w * (float) i + 1.5f, area.getY(), w - 3.0f, area.getHeight());
        g.setColour (Colours::white.withAlpha (i % 4 == 0 ? 0.05f : 0.025f));
        g.fillRect (col);
        auto bar = col.withTop (col.getBottom() - jmax (2.0f, col.getHeight() * v));
        if (current)
        {
            g.setColour (theme::amberGlow.withAlpha (0.35f));
            g.fillRoundedRectangle (bar.expanded (2.5f), 3.0f);
        }
        g.setGradientFill (ColourGradient ((current ? theme::amberHot : theme::amber).withAlpha (active ? 1.0f : 0.25f), 0, bar.getY(),
                                           theme::amberGlow.withAlpha (active ? 0.6f : 0.12f), 0, bar.getBottom(), false));
        g.fillRoundedRectangle (bar, 1.5f);
    }
    neon::glassOverlay (g, glass, 4.0f, true);
}

void StepEditor::setFrom (Point<int> pos)
{
    auto area = getLocalBounds().toFloat().reduced (12.0f, 12.0f);
    const int step = jlimit (0, 15, (int) (((float) pos.x - area.getX()) / (area.getWidth() / 16.0f)));
    const float v = jlimit (0.0f, 1.0f, (area.getBottom() - (float) pos.y) / area.getHeight());
    // fill in steps skipped by a fast drag
    const int from = lastStep < 0 ? step : jmin (lastStep, step), to = lastStep < 0 ? step : jmax (lastStep, step);
    for (int i = from; i <= to; ++i)
        if (auto* p = proc.apvts.getParameter (pid::seqStep (i)))
        {
            if (! inGesture[(size_t) i]) { p->beginChangeGesture(); inGesture[(size_t) i] = true; }
            p->setValueNotifyingHost (p->convertTo0to1 (v));
        }
    lastStep = step;
    repaint();
}

void StepEditor::mouseDown (const MouseEvent& e) { lastStep = -1; setFrom (e.getPosition()); }
void StepEditor::mouseDrag (const MouseEvent& e) { setFrom (e.getPosition()); }
void StepEditor::mouseUp (const MouseEvent&)
{
    for (int i = 0; i < 16; ++i)
        if (inGesture[(size_t) i])
            if (auto* p = proc.apvts.getParameter (pid::seqStep (i))) { p->endChangeGesture(); inGesture[(size_t) i] = false; }
    lastStep = -1;
}

// ============================================================================================ VOICE / SEQ page
namespace vslayout
{
    const R voice  { 0, 0, 200, 216 };
    const R modEnv { 208, 0, 300, 216 };
    const R seq    { 516, 0, 420, 216 };
    const R mix    { 944, 0, 224, 216 };
}

VoiceSeqPage::VoiceSeqPage (NexGenProcessor& p) : ParamPage (p), steps (p)
{
    knob (pid::uniVoices, "Unison");
    knob (pid::uniDetune, "Detune");
    knob (pid::uniSpread, "Spread");
    knob (pid::fDrive, "F Drive");
    knob (pid::meAttack, "Attack");
    knob (pid::meDecay, "Decay");
    knob (pid::meSustain, "Sustain");
    knob (pid::meRelease, "Release");
    knob (pid::seqLen, "Length");
    knob (pid::seqSmooth, "Smooth");
    combo (pid::seqRate);
    knob (pid::eqLow, "Low", Knob::Size::Small, true);
    knob (pid::eqMid, "Mid", Knob::Size::Small, true);
    knob (pid::eqHigh, "High", Knob::Size::Small, true);
    knob (pid::comp, "Glue");
    addAndMakeVisible (steps);
    steps.setTooltip ("Draw the steps. Route STEP SEQ to anything in the mod matrix (MOD / LFO page).");
    startTimerHz (30);
}

void VoiceSeqPage::resized()
{
    PageBase::resized();
    using namespace vslayout;
    knobs[0]->setBounds (voice.getX() + 12, voice.getY() + 30, 86, 88);
    knobs[1]->setBounds (voice.getX() + 102, voice.getY() + 30, 86, 88);
    knobs[2]->setBounds (voice.getX() + 12, voice.getY() + 120, 86, 88);
    knobs[3]->setBounds (voice.getX() + 102, voice.getY() + 120, 86, 88);
    for (int i = 0; i < 4; ++i)
        knobs[4 + i]->setBounds (modEnv.getX() + 12 + i * 70, modEnv.getY() + 30, 68, 86);
    steps.setBounds (seq.getX() + 14, seq.getY() + 32, 306, 132);
    knobs[8]->setBounds (seq.getX() + 328, seq.getY() + 30, 80, 88);
    knobs[9]->setBounds (seq.getX() + 328, seq.getY() + 120, 80, 88);
    combos[0]->setBounds (seq.getX() + 14, seq.getY() + 174, 120, 28);
    for (int i = 0; i < 3; ++i)
        knobs[10 + i]->setBounds (mix.getX() + 10 + i * 70, mix.getY() + 30, 68, 86);
    knobs[13]->setBounds (mix.getX() + 10, mix.getY() + 120, 80, 88);
}

void VoiceSeqPage::paintPanels (Graphics& g)
{
    using namespace vslayout;
    panel (g, voice, "Voice");
    panel (g, modEnv, "Mod Env");
    panel (g, seq, "Step Seq");
    panel (g, mix, "Mix Bus");
    neon::screenBezel (g, R (modEnv.getX() + 14, modEnv.getY() + 124, modEnv.getWidth() - 28, 80).toFloat(), 6.0f);
    neon::screenBezel (g, R (mix.getX() + 98, mix.getY() + 132, 112, 64).toFloat(), 6.0f);
    label (g, "Rate", R (seq.getX() + 142, seq.getY() + 174, 60, 28), Justification::centredLeft);
}

void VoiceSeqPage::timerCallback()
{
    const int st = proc.getSeqStep();
    if (st != steps.shownStep) { steps.shownStep = st; steps.repaint(); }
    const float gr = proc.getCompGr();
    if (std::abs (gr - shownGr) > 0.1f) { shownGr = gr; repaint (vslayout::mix); }
    const auto key = String (proc.apvts.getRawParameterValue (pid::meAttack)->load()) + "|" + String (proc.apvts.getRawParameterValue (pid::meDecay)->load())
                   + "|" + String (proc.apvts.getRawParameterValue (pid::meSustain)->load()) + "|" + String (proc.apvts.getRawParameterValue (pid::meRelease)->load());
    if (key != envKey) { envKey = key; repaint (vslayout::modEnv); }
}

void VoiceSeqPage::paintOverChildren (Graphics& g)
{
    using namespace vslayout;
    // mod envelope shape
    {
        const auto glass = R (modEnv.getX() + 18, modEnv.getY() + 128, modEnv.getWidth() - 36, 72).toFloat();
        auto a = glass.reduced (8.0f, 8.0f);
        auto w = [] (float ms) { return std::sqrt (jmax (1.0f, ms)); };
        const float at = proc.apvts.getRawParameterValue (pid::meAttack)->load(), de = proc.apvts.getRawParameterValue (pid::meDecay)->load();
        const float su = proc.apvts.getRawParameterValue (pid::meSustain)->load(), re = proc.apvts.getRawParameterValue (pid::meRelease)->load();
        const float wa = w (at), wd = w (de), ws = 24.0f, wr = w (re), sx = a.getWidth() / (wa + wd + ws + wr);
        const float sus = a.getBottom() - su * a.getHeight();
        Path p;
        float x = a.getX();
        p.startNewSubPath (x, a.getBottom());
        x += wa * sx; p.lineTo (x, a.getY());
        x += wd * sx; p.quadraticTo (x - wd * sx * 0.7f, sus, x, sus);
        x += ws * sx; p.lineTo (x, sus);
        x += wr * sx; p.quadraticTo (x - wr * sx * 0.7f, a.getBottom(), x, a.getBottom());
        Path fill (p);
        fill.lineTo (a.getX(), a.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (theme::amber.withAlpha (0.25f), 0, a.getY(), theme::amber.withAlpha (0.02f), 0, a.getBottom(), false));
        g.fillPath (fill);
        neon::glowStroke (g, p, theme::amber, 1.8f, 1.0f);
        g.setColour (theme::silkDim);
        g.setFont (theme::font (10.5f, theme::Weight::Bold));
        g.drawText ("SOURCE: MOD ENV", glass.reduced (8.0f, 3.0f), Justification::topRight);
        neon::glassOverlay (g, glass, 3.0f, true);
    }
    // compressor gain reduction
    {
        const auto glass = R (mix.getX() + 102, mix.getY() + 136, 104, 56).toFloat();
        g.setColour (theme::amber);
        g.setFont (theme::font (11.5f, theme::Weight::Bold));
        g.drawText ("GR -" + String (shownGr, 1) + " dB", glass.reduced (7.0f, 3.0f).withHeight (14.0f), Justification::centredLeft);
        auto bar = glass.reduced (8.0f, 0.0f).withTrimmedTop (24.0f).withHeight (20.0f);
        g.setColour (theme::amberDim.withAlpha (0.5f));
        g.fillRoundedRectangle (bar, 2.0f);
        auto lit = bar.withLeft (bar.getRight() - bar.getWidth() * jlimit (0.0f, 1.0f, shownGr / 12.0f));
        g.setColour (theme::amber);
        g.fillRoundedRectangle (lit, 2.0f);
        neon::glassOverlay (g, glass, 3.0f, false);
    }
}
}
