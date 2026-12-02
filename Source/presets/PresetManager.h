#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace nexgen
{
    struct PresetInfo
    {
        juce::String name, bank, slot, category;
        juce::File file;          // user presets
        juce::String embedded;    // factory presets (compiled into the plugin)
        bool factory = true;
        juce::String code() const { return bank + "-" + slot; }   // e.g. "A-11"
    };

    // Presets are small JSON files: two layer sound IDs + parameter values.
    // Factory presets live in <data>/Presets/Factory, user presets in <data>/Presets/User.
    class PresetManager
    {
    public:
        struct LayerHooks
        {
            std::function<void (int layer, const juce::String& soundId, int keytrackOverride)> set;
            std::function<juce::String (int layer)> getId;
            std::function<bool (int layer)> getKeytrack;
        };

        PresetManager (juce::AudioProcessorValueTreeState& state, LayerHooks hooks);

        void rescan();
        int size() const                         { return (int) presets.size(); }
        const PresetInfo* get (int index) const;
        int getCurrentIndex() const              { return current; }
        juce::String getCurrentName() const;
        juce::String getCurrentCode() const;

        bool load (int index);
        void step (int delta);
        juce::Result saveUser (const juce::String& name);
        void restoreCurrent (const juce::String& code, const juce::String& name);

        std::function<void()> onChange;

    private:
        static bool readHeader (const juce::var& json, PresetInfo& info);
        juce::var loadJson (const PresetInfo& info) const;
        void setParam (const juce::String& id, const juce::var& value);
        void markCurrent (const juce::String& code, const juce::String& name);

        juce::AudioProcessorValueTreeState& apvts;
        LayerHooks layers;
        std::vector<PresetInfo> presets;
        int current = -1;
    };
}
