#include "Browser.h"
#include "Theme.h"
#include "Neon.h"
#include "NexGenLookAndFeel.h"
#include "../PluginProcessor.h"
#include "../Paths.h"

namespace nexgen
{
using namespace juce;

// ============================================================================================ Favourites
Favourites::Favourites()
{
    StringArray lines;
    lines.addLines (paths::favouritesFile().loadFileAsString());
    for (auto& l : lines)
        if (l.trim().isNotEmpty()) keys.insert (l.trim());
}

void Favourites::toggle (const String& key)
{
    if (keys.count (key) > 0) keys.erase (key); else keys.insert (key);
    save();
}

void Favourites::save() const
{
    String text;
    for (auto& k : keys) text << k << "\n";
    paths::favouritesFile().getParentDirectory().createDirectory();
    paths::favouritesFile().replaceWithText (text);
}

// ============================================================================================ filter column
class Browser::FilterModel : public ListBoxModel
{
public:
    explicit FilterModel (Browser& b) : owner (b) {}
    int getNumRows() override { return (int) owner.filters.size(); }
    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, (int) owner.filters.size())) return;
        const auto& f = owner.filters[(size_t) row];
        auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (3.0f, 1.0f);
        if (selected)
        {
            g.setColour (theme::amber.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (theme::amber);
            g.fillRect (r.getX(), r.getY() + 3.0f, 2.0f, r.getHeight() - 6.0f);
        }
        const bool header = f.kind <= 2;
        g.setFont (theme::font (header ? 13.5f : 12.5f, header ? theme::Weight::Bold : theme::Weight::SemiBold));
        g.setColour (selected ? theme::amberHot : (header ? theme::amber : theme::silk.withAlpha (0.8f)));
        g.drawText (f.label, r.withTrimmedLeft (f.kind == 3 ? 20.0f : 8.0f), Justification::centredLeft);
    }
    void selectedRowsChanged (int row) override
    {
        if (row >= 0) { owner.filterIndex = row; owner.rebuild(); }
    }
private:
    Browser& owner;
};

// ============================================================================================ Browser
Browser::Browser (NexGenProcessor& p, std::function<int()> currentLayer)
    : proc (p), layerFn (std::move (currentLayer)), filterModel (std::make_unique<FilterModel> (*this))
{
    setWantsKeyboardFocus (true);
    for (auto* b : { &soundsTab, &presetsTab })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (false);
    }
    soundsTab.onClick  = [this] { presetsMode = false; filterIndex = 0; refresh(); };
    presetsTab.onClick = [this] { presetsMode = true; filterIndex = 0; refresh(); };

    addAndMakeVisible (closeButton);
    closeButton.onClick = [this] { if (onClose) onClose(); };

    for (auto* b : { &layerA, &layerB })
    {
        addAndMakeVisible (b);
        b->getProperties().set ("led", true);
        b->getProperties().set ("ledAmber", true);
    }
    layerA.onClick = [this] { targetLayer = 0; layerA.setToggleState (true, dontSendNotification); layerB.setToggleState (false, dontSendNotification); };
    layerB.onClick = [this] { targetLayer = 1; layerB.setToggleState (true, dontSendNotification); layerA.setToggleState (false, dontSendNotification); };

    static const char* roles[] = { "All types", "Instrument", "Pad", "Phrase", "Kit" };
    for (int i = 0; i < 5; ++i)
    {
        roleButtons[i].setButtonText (roles[i]);
        roleButtons[i].onClick = [this, i]
        {
            role = i;
            for (int j = 0; j < 5; ++j) roleButtons[j].setToggleState (j == role, dontSendNotification);
            rebuild();
        };
        addAndMakeVisible (roleButtons[i]);
    }
    roleButtons[0].setToggleState (true, dontSendNotification);

    addAndMakeVisible (search);
    search.setTextToShowWhenEmpty ("SEARCH  (name, category, bank)", theme::amber.withAlpha (0.4f));
    search.setFont (theme::font (15.0f, theme::Weight::Bold));
    search.setColour (TextEditor::backgroundColourId, theme::screen);
    search.setColour (TextEditor::outlineColourId, theme::edgeLight);
    search.setColour (TextEditor::textColourId, theme::amberHot);
    search.setIndents (10, 7);
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) { if (onClose) onClose(); } else search.clear(); };
    search.onReturnKey = [this] { if (! rows.empty()) { list.selectRow (0); list.grabKeyboardFocus(); } };

    for (auto* lb : { &filterList, &list })
    {
        lb->setColour (ListBox::backgroundColourId, Colours::transparentBlack);
        lb->setColour (ListBox::outlineColourId, Colours::transparentBlack);
        lb->getVerticalScrollBar().setColour (ScrollBar::thumbColourId, theme::amber.withAlpha (0.45f));
        addAndMakeVisible (lb);
    }
    filterList.setModel (filterModel.get());
    filterList.setRowHeight (24);
    list.setModel (this);
    list.setRowHeight (26);
    list.setWantsKeyboardFocus (true);
}

Browser::~Browser()
{
    list.setModel (nullptr);
    filterList.setModel (nullptr);
}

void Browser::visibilityChanged()
{
    if (isVisible())
    {
        targetLayer = layerFn();
        layerA.setToggleState (targetLayer == 0, dontSendNotification);
        layerB.setToggleState (targetLayer == 1, dontSendNotification);
        refresh();
        search.grabKeyboardFocus();
    }
    else
        stopTimer();
}

void Browser::refresh()
{
    soundsTab.setToggleState (! presetsMode, dontSendNotification);
    presetsTab.setToggleState (presetsMode, dontSendNotification);
    layerA.setVisible (! presetsMode);
    layerB.setVisible (! presetsMode);
    for (auto& b : roleButtons) b.setVisible (! presetsMode);

    filters.clear();
    filters.push_back ({ presetsMode ? "ALL PRESETS" : "ALL SOUNDS", {}, {}, 0 });
    filters.push_back ({ "FAVOURITES", {}, {}, 1 });
    if (presetsMode)
    {
        StringArray cats;
        for (int i = 0; i < proc.presets->size(); ++i)
            if (const auto* pi = proc.presets->get (i)) cats.addIfNotAlreadyThere (pi->category);
        for (auto& c : cats) filters.push_back ({ c.toUpperCase(), {}, c, 3 });
    }
    else
        for (const auto& b : proc.bank->getBanks())
        {
            filters.push_back ({ "BANK " + b.letter + "  " + b.name.toUpperCase(), b.letter, {}, 2 });
            for (const auto& c : proc.bank->getCategories (b.letter))
                filters.push_back ({ c, b.letter, c, 3 });
        }
    filterIndex = jlimit (0, (int) filters.size() - 1, filterIndex);
    filterList.updateContent();
    filterList.selectRow (filterIndex, false, true);
    rebuild();
    repaint();
}

void Browser::showUserBank()
{
    presetsMode = false;
    refresh();
    for (size_t i = 0; i < filters.size(); ++i)
        if (filters[i].kind == 2 && filters[i].bank == "U")
        {
            filterIndex = (int) i;
            filterList.selectRow (filterIndex);
            break;
        }
    rebuild();
}

void Browser::rebuild()
{
    rows.clear();
    const auto q = search.getText().trim().toLowerCase();
    const auto& f = filters.empty() ? FilterItem { {}, {}, {}, 0 } : filters[(size_t) filterIndex];
    auto matches = [&q] (const String& text) { return q.isEmpty() || text.toLowerCase().contains (q); };

    if (presetsMode)
    {
        for (int i = 0; i < proc.presets->size(); ++i)
        {
            const auto* pi = proc.presets->get (i);
            if (pi == nullptr) continue;
            if (f.kind == 1 && ! favourites.contains ("preset:" + pi->code() + " " + pi->name)) continue;
            if (f.kind == 3 && pi->category != f.category) continue;
            if (! matches (pi->code() + " " + pi->name + " " + pi->category)) continue;
            rows.push_back (i);
        }
    }
    else
    {
        static const char* roleNames[] = { "", "instrument", "pad", "phrase", "kit" };
        for (int i = 0; i < proc.bank->getNumSounds(); ++i)
        {
            const auto* s = proc.bank->getSound (i);
            if (f.kind == 1 && ! favourites.contains ("sound:" + s->id)) continue;
            if (f.kind >= 2 && s->bank != f.bank) continue;
            if (f.kind == 3 && s->category != f.category) continue;
            if (role > 0 && ! s->role.equalsIgnoreCase (roleNames[role])) continue;
            if (! matches (s->name + " " + s->category + " " + s->bank + " " + proc.bank->getBankName (s->bank) + " " + s->role)) continue;
            rows.push_back (i);
        }
    }

    suppressLoad = true;
    list.updateContent();
    list.deselectAllRows();
    // keep the current sound/preset highlighted
    const auto current = presetsMode ? String (proc.presets->getCurrentIndex()) : proc.getLayerSoundId (targetLayer);
    for (size_t r = 0; r < rows.size(); ++r)
        if ((presetsMode && String (rows[r]) == current) || (! presetsMode && proc.bank->getSound (rows[r])->id == current))
        {
            list.selectRow ((int) r, false, true);
            break;
        }
    suppressLoad = false;
    list.repaint();
    repaint (getLocalBounds().removeFromBottom (30));
}

int Browser::getNumRows() { return (int) rows.size(); }

String Browser::favKey (int row) const
{
    if (! isPositiveAndBelow (row, (int) rows.size())) return {};
    if (presetsMode)
    {
        const auto* pi = proc.presets->get (rows[(size_t) row]);
        return pi != nullptr ? "preset:" + pi->code() + " " + pi->name : String();
    }
    return "sound:" + proc.bank->getSound (rows[(size_t) row])->id;
}

void Browser::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (! isPositiveAndBelow (row, (int) rows.size())) return;
    auto r = Rectangle<float> (0, 0, (float) w, (float) h);
    if (selected)
    {
        g.setGradientFill (ColourGradient (theme::amber.withAlpha (0.32f), 0, 0, theme::amber.withAlpha (0.12f), (float) w, 0, false));
        g.fillRect (r.reduced (2.0f, 1.0f));
        g.setColour (theme::amber);
        g.fillRect (2.0f, 3.0f, 3.0f, (float) h - 6.0f);
    }
    else if (row % 2 == 1)
    {
        g.setColour (Colours::white.withAlpha (0.025f));
        g.fillRect (r);
    }

    // favourite star
    {
        const bool fav = favourites.contains (favKey (row));
        Path star;
        star.addStar ({ 18.0f, (float) h * 0.5f }, 5, 3.2f, 7.5f, -MathConstants<float>::halfPi * 0.0f);
        g.setColour (fav ? theme::amber : theme::silkDim.withAlpha (0.35f));
        if (fav) g.fillPath (star); else g.strokePath (star, PathStrokeType (1.0f));
    }

    const auto main = selected ? theme::amberHot : theme::silk;
    const auto dim = selected ? theme::amber : theme::silkDim;
    if (presetsMode)
    {
        const auto* pi = proc.presets->get (rows[(size_t) row]);
        if (pi == nullptr) return;
        g.setFont (theme::font (14.0f, theme::Weight::Bold));
        g.setColour (theme::amber);
        g.drawText (pi->code(), 36, 0, 54, h, Justification::centredLeft);
        g.setColour (main);
        g.drawText (pi->name, 92, 0, w - 330, h, Justification::centredLeft);
        g.setFont (theme::font (12.5f, theme::Weight::SemiBold));
        g.setColour (dim);
        g.drawText (pi->category.toUpperCase(), w - 236, 0, 140, h, Justification::centredLeft);
        g.drawText (pi->factory ? "FACTORY" : "USER", w - 92, 0, 84, h, Justification::centredRight);
        return;
    }

    const auto* s = proc.bank->getSound (rows[(size_t) row]);
    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    g.setFont (theme::font (14.0f, theme::Weight::Bold));
    g.setColour (main);
    g.drawText (s->name, 36, 0, w - 380, h, Justification::centredLeft);
    g.setFont (theme::font (12.5f, theme::Weight::SemiBold));
    g.setColour (dim);
    g.drawText (s->bank + "  " + s->category.toUpperCase(), w - 340, 0, 170, h, Justification::centredLeft);
    g.drawText (s->role.toUpperCase(), w - 166, 0, 90, h, Justification::centredLeft);
    g.drawText (s->keytrack ? String (notes[s->rootNote % 12]) + String (s->rootNote / 12 - 1) : String ("FIXED"), w - 76, 0, 68, h, Justification::centredRight);
}

void Browser::listBoxItemClicked (int row, const MouseEvent& e)
{
    if (e.x < 32)   // the star column toggles the favourite
    {
        favourites.toggle (favKey (row));
        list.repaintRow (row);
        return;
    }
    choose (row, true);
}

void Browser::selectedRowsChanged (int lastRow)
{
    if (! suppressLoad && lastRow >= 0 && list.hasKeyboardFocus (true))
        choose (lastRow, true);   // arrow keys: step through and hear each one
}

void Browser::choose (int row, bool doAudition)
{
    if (! isPositiveAndBelow (row, (int) rows.size())) return;
    if (presetsMode)
    {
        proc.presets->load (rows[(size_t) row]);
        if (doAudition) audition (60);
    }
    else
    {
        const auto* s = proc.bank->getSound (rows[(size_t) row]);
        // make sure the target layer is switched on, so the sound is actually heard
        if (auto* on = proc.apvts.getParameter (targetLayer == 0 ? "aOn" : "bOn"))
            if (on->getValue() < 0.5f) on->setValueNotifyingHost (1.0f);
        proc.setLayerSound (targetLayer, s->id);
        if (doAudition) audition (s->keytrack ? 60 : 60);
    }
    if (onLoaded) onLoaded();
}

void Browser::audition (int note)
{
    if (auditionNote >= 0)
        proc.keyboardState.noteOff (1, auditionNote, 0.0f);
    auditionNote = note;
    proc.keyboardState.noteOn (1, note, 0.8f);
    startTimer (presetsMode ? 1400 : 900);
}

void Browser::timerCallback()
{
    stopTimer();
    if (auditionNote >= 0)
        proc.keyboardState.noteOff (1, auditionNote, 0.0f);
    auditionNote = -1;
}

bool Browser::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k.getTextCharacter() == ' ' && list.getSelectedRow() >= 0) { choose (list.getSelectedRow(), true); return true; }
    return false;
}

void Browser::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (34);
    soundsTab.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (6);
    presetsTab.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (16);
    closeButton.setBounds (top.removeFromRight (96));
    top.removeFromRight (12);
    layerB.setBounds (top.removeFromRight (112));
    top.removeFromRight (6);
    layerA.setBounds (top.removeFromRight (112));
    top.removeFromRight (16);
    search.setBounds (top);

    r.removeFromTop (10);
    auto left = r.removeFromLeft (230);
    filterList.setBounds (left.reduced (6, 8));
    r.removeFromLeft (10);
    auto chips = r.removeFromTop (30);
    for (int i = 0; i < 5; ++i)
        roleButtons[i].setBounds (chips.removeFromLeft (112).reduced (2, 0));
    r.removeFromTop (8);
    r.removeFromBottom (22);
    list.setBounds (r.reduced (6, 6));
}

void Browser::paint (Graphics& g)
{
    // A solid module over the displays, with two screens: filters and the list
    NexGenLookAndFeel::drawPanel (g, getLocalBounds().toFloat(), {});
    auto glassL = filterList.getBounds().expanded (6, 8).toFloat();
    auto glassR = list.getBounds().expanded (6, 6).toFloat();
    neon::screenBezel (g, glassL.expanded (4.0f), 6.0f);
    neon::screenBezel (g, glassR.expanded (4.0f), 6.0f);

    g.setFont (theme::font (12.0f, theme::Weight::SemiBold));
    g.setColour (theme::silkDim);
    const auto foot = Rectangle<int> (glassR.getX() + 4, (int) glassR.getBottom() + 6, (int) glassR.getWidth() - 8, 16);
    g.drawText (String ((int) rows.size()) + (presetsMode ? " PRESETS" : " SOUNDS")
                + "   -   CLICK TO LOAD + HEAR   -   ARROW KEYS STEP THROUGH   -   STAR = FAVOURITE"
                + (presetsMode ? String() : "   -   DROP WAVS ON NEXGEN TO ADD THEM (BANK U)"),
                foot, Justification::centredLeft);
}
}
