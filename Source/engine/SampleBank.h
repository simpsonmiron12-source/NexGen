#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <memory>

namespace nexgen
{
    struct LoadedSample
    {
        juce::AudioBuffer<float> buffer;
        double sampleRate = 44100.0;
    };

    struct SoundInfo
    {
        juce::String id;        // e.g. "BELL_Lucky_C4"
        juce::String name;      // display name, e.g. "Lucky"
        juce::String category;  // e.g. "Bells"
        juce::String role;      // instrument / pad / phrase / kit
        juce::String source;    // where the sound came from (licensing tracking)
        juce::String bank = "A";// bank letter (A, B, C ... = the bank folders)
        int rootNote = 60;      // MIDI note the sample was recorded at
        float tuneCents = 0.0f; // correction to apply so it plays in tune
        bool keytrack = true;   // false = always plays at original pitch (phrases, loops, hits)
        juce::int64 offset = 0, size = 0; // position inside the .ngbank
        juce::File file;                  // user sounds (bank U) load straight from disk
    };

    struct BankInfo
    {
        juce::String letter, name;
        int count = 0;
    };

    // One shared bank for every NexGen instance in the session.
    // Looks for, in order:
    //   1. NexGen.ngbank built into the plugin   (<bundle>/Contents/Resources, or next to the .exe)
    //   2. NexGen.ngbank in <AppData>/OCR Audio/NexGen
    //   3. a loose bank folder (bank.json + samples/) - developer fallback
    // Loading happens on the message thread; the audio thread only ever sees finished buffers.
    class SampleBank
    {
    public:
        SampleBank();

        bool reload();
        bool isReady() const                         { return ! sounds.empty(); }
        juce::File getLoadedFile() const             { return loadedFile; }

        // Installing a bank: check a file is a NexGen bank, and let go of the current one before it's replaced
        static bool isBankFile (const juce::File& f);
        void releaseFile();
        juce::String getStatus() const               { return status; }
        juce::String getLocation() const             { return location; }
        juce::String getBankName() const             { return bankName; }

        int getNumSounds() const                     { return (int) sounds.size(); }
        const SoundInfo* getSound (int index) const;
        const SoundInfo* findSound (const juce::String& id) const;
        // Exact id, else the closest match by name (so presets survive a bank rebuilt from differently named files)
        juce::String resolve (const juce::String& id) const;
        int indexOf (const juce::String& id) const;
        juce::StringArray getCategories() const      { return categories; }
        const std::vector<BankInfo>& getBanks() const { return banks; }
        juce::StringArray getCategories (const juce::String& bankLetter) const;
        juce::String getBankName (const juce::String& letter) const;

        std::shared_ptr<const LoadedSample> getOrLoad (const juce::String& id);

        static juce::Array<juce::File> candidateBankFiles();

    private:
        bool loadPacked (const juce::File& f);
        bool loadFolder (const juce::File& bankJson, const juce::File& samplesDir);
        void addSound (const juce::var& s);
        void finishLoading (const juce::var& banksJson);
        int scanUserSamples();
    public:
        int getNumUserSounds() const noexcept { return numUser; }
        static bool isAudioFile (const juce::File& f);
    private:
        int numUser = 0;
        juce::var banksMeta;

        std::vector<SoundInfo> sounds;
        std::map<juce::String, int> idToIndex;
        juce::StringArray categories;
        std::vector<BankInfo> banks;

        std::unique_ptr<juce::MemoryMappedFile> packed;
        juce::File loadedFile;
        juce::int64 dataStart = 0;
        juce::File samplesFolder;

        juce::AudioFormatManager formats;
        std::map<juce::String, std::shared_ptr<const LoadedSample>> cache; // kept alive for the session
        juce::CriticalSection cacheLock;
        juce::String status, location, bankName;
    };
}
