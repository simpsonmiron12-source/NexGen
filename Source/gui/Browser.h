#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <set>

class NexGenProcessor;

namespace nexgen
{
    // Favourite sounds and presets, kept in <AppData>/OCR Audio/NexGen/favourites.txt
    class Favourites
    {
    public:
        Favourites();
        bool contains (const juce::String& key) const { return keys.count (key) > 0; }
        void toggle (const juce::String& key);
    private:
        void save() const;
        std::set<juce::String> keys;
    };

    // Full-size browser over the top half of the rack: search, bank/category/type filters, favourites,
    // click to load + audition, arrow keys to step through. Sounds tab and Presets tab.
    class Browser : public juce::Component, private juce::ListBoxModel, private juce::Timer
    {
    public:
        Browser (NexGenProcessor& p, std::function<int()> currentLayer);
        ~Browser() override;

        void paint (juce::Graphics& g) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress& k) override;
        void visibilityChanged() override;

        void refresh();                         // bank reloaded / presets changed
        void showUserBank();                    // after a drag & drop
        std::function<void()> onClose, onLoaded;

    private:
        // ListBoxModel (main list)
        int getNumRows() override;
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent& e) override;
        void selectedRowsChanged (int lastRow) override;
        void timerCallback() override;

        void rebuild();
        void choose (int row, bool audition);
        void audition (int note);
        juce::String favKey (int row) const;

        struct FilterItem { juce::String label, bank, category; int kind; };   // kind: 0 all, 1 favourites, 2 bank, 3 category
        class FilterModel;

        NexGenProcessor& proc;
        std::function<int()> layerFn;
        Favourites favourites;

        juce::TextButton soundsTab { "Sounds" }, presetsTab { "Presets" }, closeButton { "Close" };
        juce::TextButton layerA { "Load to A" }, layerB { "Load to B" };
        juce::TextButton roleButtons[5];
        juce::TextEditor search;
        juce::ListBox filterList, list;
        std::unique_ptr<FilterModel> filterModel;

        std::vector<FilterItem> filters;
        std::vector<int> rows;                 // sound indices or preset indices
        bool presetsMode = false;
        int filterIndex = 0, role = 0, targetLayer = 0;
        int auditionNote = -1;
        bool suppressLoad = false;
    };
}
