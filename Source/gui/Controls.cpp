#include "Controls.h"
#include "Theme.h"
#include "NexGenLookAndFeel.h"
#include "Neon.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"

namespace nexgen
{
using namespace juce;

// ============================================================================================ Knob
Knob::Knob (APVTS& state, const String& paramID_, const String& label, Size s, bool bipolar)
    : paramID (paramID_), text (label.toUpperCase()), size (s)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (degreesToRadians (225.0f), degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (s == Size::Big ? 260 : 200);
    slider.setVelocityBasedMode (false);
    slider.getProperties().set ("big", s == Size::Big);
    slider.getProperties().set ("bipolar", bipolar);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);

    param = state.getParameter (paramID_);
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID_, slider);
    slider.addMouseListener (this, false);
    if (param != nullptr)
    {
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        slider.setTooltip (param->getName (64) + "  (double-click to reset, right-click for MIDI learn)");
    }
}

int Knob::labelH() const { return size == Size::Big ? 20 : (size == Size::Small ? 14 : 16); }
int Knob::valueH() const { return size == Size::Big ? 20 : (size == Size::Small ? 15 : 18); }

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (labelH());
    r.removeFromBottom (valueH());
    slider.setBounds (r);
}

void Knob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        if (auto* host = findParentComponentOfClass<ParamMenuHost>())
            host->showParamMenu (*this, paramID);
}

void Knob::paint (Graphics& g)
{
    const float labelSize = size == Size::Big ? 15.0f : (size == Size::Small ? 11.5f : 13.0f);
    const auto labelArea = getLocalBounds().removeFromTop (labelH());
    auto* host = findParentComponentOfClass<ParamMenuHost>();
    const bool learning = host != nullptr && host->learningParam() == paramID;
    const int cc = host != nullptr ? host->midiCC (paramID) : -1;
    g.setFont (theme::font (labelSize, theme::Weight::Bold));
    if (learning)
    {
        neon::glowText (g, "LEARN...", labelArea.toFloat(), theme::font (labelSize, theme::Weight::Black), theme::amberHot, Justification::centred, 5.0f, 1.2f);
    }
    else
    {
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawFittedText (text, labelArea.translated (0, 1), Justification::centred, 1);
        g.setColour (theme::silk);
        g.drawFittedText (text, labelArea, Justification::centred, 1);
    }
    if (cc >= 0)
    {
        // small "CC 21" tag at the top-right of the knob
        auto tag = Rectangle<float> ((float) getWidth() - 30.0f, (float) labelH(), 28.0f, 12.0f);
        g.setColour (theme::screen);
        g.fillRoundedRectangle (tag, 2.0f);
        g.setColour (theme::amber);
        g.setFont (theme::font (9.5f, theme::Weight::Bold));
        g.drawText ("CC" + String (cc), tag, Justification::centred);
    }

    if (param != nullptr)
    {
        const auto v = param->getText (param->convertTo0to1 ((float) slider.getValue()), 16);
        const auto f = theme::font (size == Size::Big ? 16.0f : (size == Size::Small ? 12.5f : 14.5f), theme::Weight::Bold);
        const auto r = getLocalBounds().removeFromBottom (valueH()).toFloat();
        if (slider.isMouseOverOrDragging())
            neon::glowText (g, v, r, f, theme::amberHot, Justification::centred, 4.0f, 1.0f);
        else
        {
            g.setColour (theme::amber);
            g.setFont (f);
            g.drawText (v, r, Justification::centred, true);
        }
    }
}

// ============================================================================================ ChoiceButtons
ChoiceButtons::ChoiceButtons (APVTS& state, const String& paramID, const StringArray& labels, int cols)
    : columns (cols <= 0 ? labels.size() : cols)
{
    auto* p = state.getParameter (paramID);
    jassert (p != nullptr);
    attachment = std::make_unique<ParameterAttachment> (*p, [this] (float v) { refresh (v); }, nullptr);

    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (labels[i]));
        b->getProperties().set ("led", true);
        b->onClick = [this, i] { attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment->sendInitialUpdate();
}

void ChoiceButtons::refresh (float value)
{
    selected = roundToInt (value);
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == selected, dontSendNotification);
    if (onChange) onChange (selected);
}

void ChoiceButtons::resized()
{
    const int rows = (buttons.size() + columns - 1) / columns;
    const float bw = (float) getWidth() / (float) columns, bh = (float) getHeight() / (float) rows;
    for (int i = 0; i < buttons.size(); ++i)
    {
        const int cx = i % columns, cy = i / columns;
        buttons[i]->setBounds (Rectangle<float> (bw * (float) cx, bh * (float) cy, bw, bh).reduced (2.0f, 2.0f).toNearestInt());
    }
}

// ============================================================================================ DataWheel
void DataWheel::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom (16);
    const float size = jmin (b.getWidth(), b.getHeight()) - 10.0f;
    const auto c = b.getCentre();
    const float r = size * 0.5f;

    // Neon halo ring set into the panel
    {
        Path halo;
        halo.addEllipse (Rectangle<float> (size + 9, size + 9).withCentre (c));
        g.setColour (Colours::black);
        g.strokePath (halo, PathStrokeType (5.0f));
        neon::glowStroke (g, halo, theme::amber, 2.6f, 1.3f);
    }

    // Recess + cast shadow
    g.setColour (theme::edgeDark);
    g.fillEllipse (Rectangle<float> (size + 4, size + 4).withCentre (c));
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.9f), c.translated (2, 5), Colours::transparentBlack, c.translated (r + 8, 5), true));
    g.fillEllipse (Rectangle<float> (size + 6, size + 6).withCentre (c.translated (2, 4)));

    // Rim with knurling
    g.setGradientFill (ColourGradient (Colour (0xff3a3632), c.x - r, c.y - r, Colour (0xff050505), c.x + r, c.y + r, false));
    g.fillEllipse (Rectangle<float> (size, size).withCentre (c));
    for (int i = 0; i < 80; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / 80.0f;
        const float light = 0.5f + 0.5f * std::cos (a + 2.36f);
        g.setColour (Colour (0xff4a4540).withMultipliedBrightness (0.25f + light));
        g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.86f, a), c.getPointOnCircumference (r * 0.995f, a)), 1.1f);
    }

    // Chrome ring + brushed aluminium face
    auto ring = Rectangle<float> (size * 0.82f, size * 0.82f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xffcfc8bb), ring.getX(), ring.getY(), Colour (0xff24211e), ring.getRight(), ring.getBottom(), false));
    g.fillEllipse (ring);
    g.setColour (Colours::black.withAlpha (0.85f));
    g.fillEllipse (ring.reduced (1.5f));
    NexGenLookAndFeel::drawBrushedCap (g, ring.reduced (2.5f));

    // Finger dimple with a lit index
    const auto d = c.getPointOnCircumference (r * 0.5f, angle);
    auto dimple = Rectangle<float> (size * 0.18f, size * 0.18f).withCentre (d);
    g.setGradientFill (ColourGradient (Colour (0xff030303), dimple.getX(), dimple.getY(), Colour (0xff4a4540), dimple.getRight(), dimple.getBottom(), false));
    g.fillEllipse (dimple);
    Path idx;
    idx.startNewSubPath (c.getPointOnCircumference (r * 0.86f, angle));
    idx.lineTo (c.getPointOnCircumference (r * 0.97f, angle));
    neon::glowStroke (g, idx, theme::amber, 2.0f, 1.0f);

    g.setFont (theme::font (11.5f, theme::Weight::Bold));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawText ("DATA", getLocalBounds().removeFromBottom (14).translated (0, 1), Justification::centred);
    g.setColour (theme::silkDim);
    g.drawText ("DATA", getLocalBounds().removeFromBottom (14), Justification::centred);
}

void DataWheel::nudge (float amount)
{
    angle += amount * 0.018f;
    accum += amount;
    while (std::abs (accum) >= 20.0f)
    {
        const int dir = accum > 0 ? 1 : -1;
        accum -= 20.0f * (float) dir;
        if (onStep) onStep (dir);
    }
    repaint();
}

void DataWheel::mouseDown (const MouseEvent& e) { lastY = e.y; accum = 0; }
void DataWheel::mouseDrag (const MouseEvent& e) { nudge ((float) (lastY - e.y)); lastY = e.y; }
void DataWheel::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { nudge (w.deltaY * 70.0f); }

// ============================================================================================ LevelMeter
LevelMeter::LevelMeter (NexGenProcessor& p) : proc (p) { startTimerHz (30); }

void LevelMeter::timerCallback()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        const float db = Decibels::gainToDecibels (proc.getOutputPeak (ch), -60.0f);
        level[ch] = db > level[ch] ? db : level[ch] - 1.2f;
        level[ch] = jmax (-60.0f, level[ch]);
        if (db >= peak[ch]) { peak[ch] = db; peakHold[ch] = 45; }
        else if (--peakHold[ch] <= 0) peak[ch] = jmax (-60.0f, peak[ch] - 0.8f);
    }
    repaint();
}

void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto scale = r.removeFromLeft (26.0f);
    r.removeFromBottom (18.0f);
    scale.removeFromBottom (18.0f);
    const int segs = 26;
    const float gap = 2.0f;

    // The ladder sits behind glass
    auto glassArea = r.expanded (4.0f, 4.0f);
    const auto glass = neon::screenBezel (g, glassArea, 5.0f);
    auto inner = glass.reduced (3.0f, 3.0f);
    const float colW = (inner.getWidth() - 5.0f) / 2.0f;

    auto dbToY = [&] (float db) { return inner.getBottom() - (db + 60.0f) / 63.0f * inner.getHeight(); };
    g.setFont (theme::font (10.5f, theme::Weight::SemiBold));
    g.setColour (theme::silkDim);
    for (int db : { 0, -6, -12, -24, -36, -48 })
        g.drawText (String (db), Rectangle<float> (0, dbToY ((float) db) - 6.0f, 22.0f, 12.0f), Justification::centredRight);

    for (int ch = 0; ch < 2; ++ch)
    {
        auto col = Rectangle<float> (inner.getX() + (float) ch * (colW + 5.0f), inner.getY(), colW, inner.getHeight());
        const float segH = (col.getHeight() - gap * (float) (segs - 1)) / (float) segs;
        for (int s = 0; s < segs; ++s)
        {
            const float segDb = -60.0f + 63.0f * (float) (s + 1) / (float) segs;
            const auto seg = Rectangle<float> (col.getX(), col.getBottom() - (float) (s + 1) * (segH + gap) + gap, col.getWidth(), segH);
            const Colour base = segDb > -1.0f ? theme::ledRed : (segDb > -9.0f ? theme::amberHot : theme::amber);
            const bool lit = segDb <= level[ch] + 0.01f || std::abs (segDb - peak[ch]) < 63.0f / (float) segs * 0.5f;
            if (lit)
            {
                g.setColour (base.withAlpha (0.22f));
                g.fillRoundedRectangle (seg.expanded (2.5f, 1.5f), 2.0f);
                g.setGradientFill (ColourGradient (base.interpolatedWith (Colours::white, 0.45f), seg.getCentreX(), seg.getCentreY(),
                                                   base, seg.getRight(), seg.getCentreY(), true));
                g.fillRoundedRectangle (seg, 1.0f);
            }
            else
            {
                g.setColour (base.withAlpha (0.07f));
                g.fillRoundedRectangle (seg, 1.0f);
            }
        }
        g.setColour (theme::silk);
        g.setFont (theme::font (12.0f, theme::Weight::Bold));
        g.drawText (ch == 0 ? "L" : "R", Rectangle<float> (col.getX(), glassArea.getBottom() + 2.0f, col.getWidth(), 14.0f), Justification::centred);
    }
    neon::glassOverlay (g, glass, 3.0f, false);
}

// ============================================================================================ WaveformDisplay
WaveformDisplay::WaveformDisplay (NexGenProcessor& p, std::function<int()> layer) : proc (p), layerFn (std::move (layer))
{
    setTooltip ("Drag to set where the sample starts");
    startTimerHz (30);
}

Rectangle<float> WaveformDisplay::waveArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (32.0f).withTrimmedBottom (24.0f);
}

void WaveformDisplay::rebuildPeaks (const void*, int layer)
{
    peaksMin.clear();
    peaksMax.clear();
    info = {};
    const auto sample = proc.getLayerSample (layer);
    const auto id = proc.getLayerSoundId (layer);
    const auto* sound = proc.bank->findSound (id);
    if (sample == nullptr || sound == nullptr)
    {
        info = "LAYER " + String (layer == 0 ? "A" : "B") + "  -  EMPTY";
        return;
    }

    const auto& buf = sample->buffer;
    const int cols = jmax (1, (int) waveArea().getWidth());
    peaksMin.assign ((size_t) cols, 0.0f);
    peaksMax.assign ((size_t) cols, 0.0f);
    const int len = buf.getNumSamples();
    for (int c = 0; c < cols; ++c)
    {
        const int s0 = (int) ((int64) c * len / cols), s1 = jmax (s0 + 1, (int) ((int64) (c + 1) * len / cols));
        float lo = 0, hi = 0;
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            auto range = FloatVectorOperations::findMinAndMax (buf.getReadPointer (ch, s0), s1 - s0);
            lo = jmin (lo, range.getStart());
            hi = jmax (hi, range.getEnd());
        }
        peaksMin[(size_t) c] = lo;
        peaksMax[(size_t) c] = hi;
    }

    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const auto root = String (notes[sound->rootNote % 12]) + String (sound->rootNote / 12 - 1);
    info = "LAYER " + String (layer == 0 ? "A" : "B") + "  -  " + sound->name.toUpperCase() + "  -  " + sound->bank + "-" + sound->category.toUpperCase()
         + "  -  " + (proc.getLayerKeytrack (layer) ? "ROOT " + root : String ("FIXED PITCH"))
         + "  -  " + String ((double) len / sample->sampleRate, 2) + " S  -  " + (buf.getNumChannels() > 1 ? "STEREO" : "MONO");
}

void WaveformDisplay::timerCallback()
{
    const int layer = layerFn();
    const auto sample = proc.getLayerSample (layer);
    if (sample.get() != cachedFor || layer != cachedLayer)
    {
        cachedFor = sample.get();
        cachedLayer = layer;
        rebuildPeaks (cachedFor, layer);
    }
    numHeads = proc.getPlayheads (layer, heads, 8);
    repaint();
}

void WaveformDisplay::setStartFromX (float x, bool gestureStart)
{
    auto* p = proc.apvts.getParameter (pid::layer (layerFn(), "Start"));
    if (p == nullptr) return;
    const auto a = waveArea();
    const float v = jlimit (0.0f, 0.9f, (x - a.getX()) / a.getWidth());
    if (gestureStart) p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void WaveformDisplay::mouseDown (const MouseEvent& e) { dragging = true; setStartFromX ((float) e.x, true); }
void WaveformDisplay::mouseDrag (const MouseEvent& e) { setStartFromX ((float) e.x, false); }
void WaveformDisplay::mouseUp (const MouseEvent&)
{
    if (auto* p = proc.apvts.getParameter (pid::layer (layerFn(), "Start")))
        p->endChangeGesture();
    dragging = false;
}

void WaveformDisplay::paint (Graphics& g)
{
    const auto a = waveArea();
    const int layer = layerFn();
    const float start = proc.apvts.getRawParameterValue (pid::layer (layer, "Start"))->load();
    const bool layerOn = proc.apvts.getRawParameterValue (pid::layer (layer, "On"))->load() > 0.5f;
    const float scale = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto bounds = getLocalBounds().toFloat();
    const auto glass = bounds.reduced (4.0f);

    // ---- cached: bezel, graticule, header, glowing waveform
    const auto key = String ((pointer_sized_int) cachedFor) + "|" + String (layer) + "|" + String ((int) layerOn) + "|"
                   + String (scale, 2) + "|" + info + "|" + String ((int) proc.bank->isReady());
    if (key != backKey)
    {
        backKey = key;
        auto render = [&] (Image& img, auto&& fn)
        {
            img = Image (Image::ARGB, roundToInt (bounds.getWidth() * scale), roundToInt (bounds.getHeight() * scale), true, SoftwareImageType());
            Graphics cg (img);
            cg.addTransform (AffineTransform::scale (scale));
            fn (cg);
        };
        render (backCache, [&] (Graphics& cg)
        {
            neon::screenBezel (cg, bounds, 7.0f);
            cg.setColour (theme::amber.withAlpha (0.06f));
            for (int i = 1; i < 20; ++i)
                cg.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 20.0f), a.getY(), a.getBottom());
            for (int i = 1; i < 8; ++i)
                cg.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) i / 8.0f), a.getX(), a.getRight());
            cg.setColour (theme::amber.withAlpha (0.13f));
            for (int i = 1; i < 4; ++i)
                cg.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 4.0f), a.getY(), a.getBottom());
            cg.setColour (theme::amber.withAlpha (0.22f));
            cg.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());

            cg.setColour (theme::amber);
            cg.setFont (theme::font (13.0f, theme::Weight::Bold));
            cg.drawText (info, Rectangle<float> (a.getX(), glass.getY() + 7.0f, a.getWidth(), 18.0f), Justification::centredLeft);

            if (! peaksMin.empty())
            {
                Path wave;
                const float mid = a.getCentreY(), half = a.getHeight() * 0.47f;
                wave.startNewSubPath (a.getX(), mid - peaksMax[0] * half);
                for (size_t i = 1; i < peaksMax.size(); ++i)
                    wave.lineTo (a.getX() + (float) i, mid - peaksMax[i] * half);
                for (size_t i = peaksMin.size(); i-- > 0;)
                    wave.lineTo (a.getX() + (float) i, mid - peaksMin[i] * half);
                wave.closeSubPath();

                const auto col = layerOn ? theme::amber : theme::silkDim;
                ColourGradient fill (col.withAlpha (0.8f), 0, a.getY(), col.withAlpha (0.8f), 0, a.getBottom(), false);
                fill.addColour (0.5, col.withAlpha (0.22f));
                cg.setGradientFill (fill);
                cg.fillPath (wave);
                if (layerOn)
                    neon::blurred (cg, a, 5.0f, 1.2f, [&] (Graphics& lg) { lg.setColour (theme::amberGlow); lg.fillPath (wave); });
                cg.setColour (col.interpolatedWith (Colours::white, 0.25f));
                cg.strokePath (wave, PathStrokeType (1.0f));
            }
            else
            {
                cg.setColour (theme::amber.withAlpha (0.5f));
                cg.setFont (theme::font (16.0f, theme::Weight::Bold));
                cg.drawText (proc.bank->isReady() ? "PICK A SOUND FOR THIS LAYER" : "NO SOUND BANK - COMPILE ONE IN THE BUILDER",
                             a, Justification::centred);
            }
        });
        render (glassCache, [&] (Graphics& cg) { neon::glassOverlay (cg, glass, 5.0f, true); });
    }
    g.setOpacity (1.0f);
    g.drawImage (backCache, bounds);

    // ---- live: start point, playheads, footer
    if (! peaksMin.empty())
    {
        const float sx = a.getX() + a.getWidth() * start;
        g.setColour (theme::screen.withAlpha (0.72f));
        g.fillRect (Rectangle<float> (a.getX(), a.getY(), sx - a.getX(), a.getHeight()));

        g.setColour (theme::silk.withAlpha (0.25f));
        g.fillRect (sx - 2.0f, a.getY(), 4.0f, a.getHeight());
        g.setColour (theme::silk);
        g.fillRect (sx - (dragging ? 1.0f : 0.6f), a.getY(), dragging ? 2.0f : 1.2f, a.getHeight());
        Path flag;
        flag.addTriangle (sx, a.getY(), sx + 10.0f, a.getY(), sx, a.getY() + 10.0f);
        g.fillPath (flag);

        for (int i = 0; i < numHeads; ++i)
        {
            const float hx = a.getX() + a.getWidth() * heads[i];
            g.setGradientFill (ColourGradient (theme::amberHot.withAlpha (0.0f), hx - 16.0f, 0, theme::amberHot.withAlpha (0.3f), hx, 0, false));
            g.fillRect (hx - 16.0f, a.getY(), 16.0f, a.getHeight());
            g.setColour (theme::amberHot.withAlpha (0.45f));
            g.fillRect (hx - 1.5f, a.getY(), 3.0f, a.getHeight());
            g.setColour (Colours::white);
            g.fillRect (hx - 0.5f, a.getY(), 1.0f, a.getHeight());
        }
    }

    g.setColour (theme::amber.withAlpha (0.65f));
    g.setFont (theme::font (11.5f, theme::Weight::SemiBold));
    g.drawText ("START " + String (roundToInt (start * 100.0f)) + "%", Rectangle<float> (a.getX(), a.getBottom() + 4.0f, 120.0f, 16.0f), Justification::centredLeft);
    g.drawText (layerOn ? "DRAG TO SET START" : "LAYER OFF", Rectangle<float> (a.getRight() - 160.0f, a.getBottom() + 4.0f, 160.0f, 16.0f), Justification::centredRight);

    g.setOpacity (1.0f);

    g.drawImage (glassCache, bounds);
}

// ============================================================================================ EnvelopeView
EnvelopeView::EnvelopeView (APVTS& s, std::function<int()> layer) : apvts (s), layerFn (std::move (layer))
{
    startTimerHz (15);
}

void EnvelopeView::timerCallback()
{
    const int l = layerFn();
    const float now[4] = { apvts.getRawParameterValue (pid::layer (l, "Attack"))->load(),
                           apvts.getRawParameterValue (pid::layer (l, "Decay"))->load(),
                           apvts.getRawParameterValue (pid::layer (l, "Sustain"))->load(),
                           apvts.getRawParameterValue (pid::layer (l, "Release"))->load() };
    if (std::memcmp (now, last, sizeof (now)) != 0)
    {
        std::memcpy (last, now, sizeof (now));
        repaint();
    }
}

void EnvelopeView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto glass = neon::screenBezel (g, b, 5.0f);
    auto a = glass.reduced (8.0f, 7.0f);

    g.setColour (theme::amber.withAlpha (0.07f));
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 8.0f), a.getY(), a.getBottom());

    // Each stage gets width proportional to sqrt(time) so short and long times both read well
    auto w = [] (float ms) { return std::sqrt (jmax (1.0f, ms)); };
    const float wa = w (last[0]), wd = w (last[1]), ws = 24.0f, wr = w (last[3]);
    const float total = wa + wd + ws + wr;
    const float sx = a.getWidth() / total;
    const float sus = a.getBottom() - last[2] * a.getHeight();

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
    g.setGradientFill (ColourGradient (theme::amber.withAlpha (0.28f), 0, a.getY(), theme::amber.withAlpha (0.02f), 0, a.getBottom(), false));
    g.fillPath (fill);
    neon::glowStroke (g, p, theme::amber, 1.8f, 1.0f);
    g.setColour (theme::silkDim);
    g.setFont (theme::font (10.5f, theme::Weight::Bold));
    g.drawText ("AMP ENV", glass.reduced (8.0f, 4.0f), Justification::topRight);
    neon::glassOverlay (g, glass, 3.0f, true);
}

// ============================================================================================ NeonKeyboard
NeonKeyboard::NeonKeyboard (MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard)
{
    setColour (keySeparatorLineColourId, Colours::transparentBlack);
    setColour (shadowColourId, Colours::transparentBlack);
    setBlackNoteLengthProportion (0.62f);
}

void NeonKeyboard::drawWhiteNote (int note, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour, Colour)
{
    auto k = area.reduced (0.6f, 0.0f);
    k.removeFromBottom (isDown ? 1.0f : 3.0f);
    // Ivory with a darker front lip
    g.setGradientFill (ColourGradient (Colour (0xffcfc7b3), k.getX(), k.getY(), Colour (0xfff2ecdd), k.getX(), k.getY() + k.getHeight() * 0.85f, false));
    g.fillRoundedRectangle (k.withTrimmedTop (-4.0f), 3.0f);
    if (! isDown)
    {
        g.setGradientFill (ColourGradient (Colour (0xffd9d1bd), 0, k.getBottom() - 6.0f, Colour (0xff9b9382), 0, k.getBottom(), false));
        g.fillRoundedRectangle (k.withTop (k.getBottom() - 6.0f), 3.0f);
    }
    // Edge shading between keys
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (k.getRight() - 0.8f, k.getY(), 0.8f, k.getHeight());
    g.setColour (Colours::white.withAlpha (0.6f));
    g.fillRect (k.getX(), k.getY(), 0.8f, k.getHeight() - 4.0f);

    if (isDown || isOver)
    {
        const auto col = isDown ? theme::amber : theme::amber.withAlpha (0.25f);
        g.setGradientFill (ColourGradient (col.withAlpha (isDown ? 0.25f : 0.05f), 0, k.getY(), col.withAlpha (isDown ? 0.85f : 0.25f), 0, k.getBottom(), false));
        g.fillRoundedRectangle (k, 3.0f);
        if (isDown)
        {
            g.setColour (theme::amberHot);
            g.fillRect (k.getX() + 2.0f, k.getBottom() - 3.0f, k.getWidth() - 4.0f, 2.0f);
        }
    }

    if (note % 12 == 0)
    {
        g.setColour (Colour (0xff6b6457));
        g.setFont (theme::font (11.0f, theme::Weight::Bold));
        g.drawText (getWhiteNoteText (note), k.withTrimmedBottom (8.0f), Justification::centredBottom);
    }
}

void NeonKeyboard::drawBlackNote (int, Graphics& g, Rectangle<float> area, bool isDown, bool isOver, Colour)
{
    // Shadow on the white keys
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (area.translated (2.0f, 2.0f).withTrimmedTop (-2.0f), 2.5f);

    auto k = area.reduced (0.5f, 0.0f);
    g.setGradientFill (ColourGradient (Colour (0xff050505), k.getX(), k.getY(), Colour (0xff2b2825), k.getRight(), k.getY(), false));
    g.fillRoundedRectangle (k.withTrimmedTop (-3.0f), 2.5f);
    // Top face of the key (the bit you hit) is lighter and shorter
    auto top = k.reduced (2.0f, 0.0f).withTrimmedBottom (isDown ? 3.0f : 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1a1816), 0, top.getY(), Colour (0xff3e3a35), 0, top.getBottom(), false));
    g.fillRoundedRectangle (top, 2.0f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.fillRect (top.getX() + 1.5f, top.getY() + 2.0f, 1.0f, top.getHeight() - 6.0f);

    if (isDown || isOver)
    {
        g.setColour (theme::amber.withAlpha (isDown ? 0.75f : 0.2f));
        g.fillRoundedRectangle (top, 2.0f);
        if (isDown)
        {
            g.setColour (theme::amberHot);
            g.fillRect (top.getX() + 1.0f, top.getBottom() - 2.0f, top.getWidth() - 2.0f, 2.0f);
        }
    }
}
}
