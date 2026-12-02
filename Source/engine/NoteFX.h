#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include <atomic>

namespace nexgen
{
    // MIDI stage in front of the synth:  keys -> CHORD (one key plays a voiced chord, optionally strummed)
    //                                         -> ARP (tempo-synced, swing, gate, octaves, latch)
    class NoteFX
    {
    public:
        struct Settings
        {
            int chordType = 0, voicing = 0, inversion = 0;
            float strumMs = 0.0f;

            bool arpOn = false, latch = false;
            int arpMode = 0, octaves = 1;
            double stepBeats = 0.25;
            float gate = 0.6f, swing = 0.0f;
        };

        void prepare (double sampleRate);
        void reset();

        // Rewrites `midi` in place. ppq = host position at the block start (if playing).
        void process (juce::MidiBuffer& midi, int numSamples, const Settings& s, double bpm, double ppq, bool hostPlaying);

        // For the UI: which step the arp is on (-1 = idle) and how many notes it's cycling through
        int getArpStep() const noexcept       { return uiStep.load(); }
        int getArpLength() const noexcept     { return uiLength.load(); }

        static std::vector<int> chordIntervals (int type, int voicing, int inversion);

    private:
        struct Pending { int sampleDelay; juce::MidiMessage msg; };

        void keyDown (int note, float vel, int samplePos, const Settings& s, juce::MidiBuffer& out);
        void keyUp (int note, int samplePos, juce::MidiBuffer& out);
        void emitOn (int note, float vel, int samplePos, juce::MidiBuffer& out);
        void emitOff (int note, int samplePos, juce::MidiBuffer& out);
        std::vector<std::pair<int, float>> buildPattern (const Settings& s);
        void stopArpNotes (int samplePos, juce::MidiBuffer& out);

        double sampleRate = 44100.0;

        // chord: source key -> the notes it produced
        std::array<std::vector<int>, 128> chordNotes;
        std::array<int, 128> soundingCount {};      // reference count per output note (overlapping chords)
        std::vector<Pending> pending;                // strummed notes not yet due (delay from the current block start)
        std::vector<int> pendingRelease;             // arp notes whose key just went up

        // arp
        std::vector<std::pair<int, float>> arpHeld; // notes feeding the arp, in the order they were pressed
        std::vector<int> physicallyDown;
        bool latchedSet = false;
        double arpPhaseBeats = 0.0;
        long long lastStepIndex = -1;
        int stepCounter = 0;
        bool pingDown = false;
        struct ArpNote { int note; int samplesLeft; };
        std::vector<ArpNote> arpSounding;
        juce::Random random;
        bool wasArpOn = false;

        std::atomic<int> uiStep { -1 }, uiLength { 0 };
    };
}
