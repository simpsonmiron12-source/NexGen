#include "NoteFX.h"

namespace nexgen
{
std::vector<int> NoteFX::chordIntervals (int type, int voicing, int inversion)
{
    static const std::vector<int> table[] = {
        { 0 },                    // Off
        { 0, 3, 7 },              // Minor
        { 0, 4, 7 },              // Major
        { 0, 3, 7, 10 },          // Min 7
        { 0, 4, 7, 11 },          // Maj 7
        { 0, 3, 7, 10, 14 },      // Min 9
        { 0, 4, 7, 11, 14 },      // Maj 9
        { 0, 3, 7, 10, 14, 17 },  // Min 11
        { 0, 2, 7 },              // Sus 2
        { 0, 5, 7 },              // Sus 4
        { 0, 7, 12 },             // Power
        { 0, 3, 6 },              // Dim
        { 0, 3, 7, 13 },          // Dark (m b9)
        { 0, 3, 7, 9 },           // Min 6
        { 0, 12 },                // Octaves
    };
    auto notes = table[juce::jlimit (0, (int) std::size (table) - 1, type)];
    if (notes.size() < 2)
        return notes;

    // Inversion: lowest notes move up an octave
    for (int i = 0; i < inversion % (int) notes.size(); ++i)
    {
        notes.push_back (notes.front() + 12);
        notes.erase (notes.begin());
    }
    std::sort (notes.begin(), notes.end());

    switch (voicing)
    {
        case 1: if (notes.size() >= 3) notes[1] += 12; break;                         // Open: middle voice up
        case 2: if (notes.size() >= 3) notes[notes.size() - 2] -= 12; break;          // Drop 2
        case 3: for (size_t i = 1; i < notes.size(); i += 2) notes[i] += 12; break;   // Spread
        default: break;
    }
    std::sort (notes.begin(), notes.end());
    return notes;
}

void NoteFX::prepare (double sr)
{
    sampleRate = sr;
    reset();
}

void NoteFX::reset()
{
    for (auto& c : chordNotes) c.clear();
    soundingCount.fill (0);
    pending.clear();
    arpHeld.clear();
    physicallyDown.clear();
    arpSounding.clear();
    latchedSet = false;
    lastStepIndex = -1;
    stepCounter = 0;
    arpPhaseBeats = 0.0;
    uiStep = -1;
    uiLength = 0;
}

void NoteFX::emitOn (int note, float vel, int pos, juce::MidiBuffer& out)
{
    if (! juce::isPositiveAndBelow (note, 128)) return;
    ++soundingCount[(size_t) note];
    out.addEvent (juce::MidiMessage::noteOn (1, note, juce::jlimit (0.01f, 1.0f, vel)), pos);
}

void NoteFX::emitOff (int note, int pos, juce::MidiBuffer& out)
{
    if (! juce::isPositiveAndBelow (note, 128) || soundingCount[(size_t) note] <= 0) return;
    if (--soundingCount[(size_t) note] == 0)
        out.addEvent (juce::MidiMessage::noteOff (1, note), pos);
}

void NoteFX::keyDown (int note, float vel, int pos, const Settings& s, juce::MidiBuffer& out)
{
    std::vector<int> notes;
    for (int iv : chordIntervals (s.chordType, s.voicing, s.inversion))
        if (juce::isPositiveAndBelow (note + iv, 128))
            notes.push_back (note + iv);
    chordNotes[(size_t) note] = notes;

    if (s.arpOn)
    {
        // Latch: the first key after letting go of everything starts a new set
        if (s.latch && latchedSet && physicallyDown.empty())
        {
            arpHeld.clear();
            latchedSet = false;
        }
        if (arpHeld.empty())
        {
            arpPhaseBeats = 0.0;
            lastStepIndex = -1;
            stepCounter = 0;
        }
        physicallyDown.push_back (note);
        for (int n : notes)
            if (std::none_of (arpHeld.begin(), arpHeld.end(), [n] (auto& h) { return h.first == n; }))
                arpHeld.emplace_back (n, vel);
        return;
    }

    const int strum = juce::roundToInt (s.strumMs * 0.001 * sampleRate);
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const int delay = (int) i * strum;
        if (delay == 0)
            emitOn (notes[i], vel * (1.0f - 0.04f * (float) i), pos, out);
        else
            pending.push_back ({ pos + delay, juce::MidiMessage::noteOn (1, notes[i], juce::jlimit (0.01f, 1.0f, vel * (1.0f - 0.04f * (float) i))) });
    }
}

void NoteFX::keyUp (int note, int pos, juce::MidiBuffer& out)
{
    const auto notes = chordNotes[(size_t) note];
    chordNotes[(size_t) note].clear();

    physicallyDown.erase (std::remove (physicallyDown.begin(), physicallyDown.end(), note), physicallyDown.end());
    if (wasArpOn)
    {
        if (physicallyDown.empty() && ! arpHeld.empty())
            latchedSet = true;
    }

    // Arp set: remove this key's notes unless latched
    if (! arpHeld.empty())
    {
        // (the latch decision is made in process(), which knows the settings)
        for (int n : notes)
            pendingRelease.push_back (n);
    }

    if (wasArpOn) return;   // arp notes are switched off by the arp itself

    // Strummed notes that never started: drop them instead of sending stray note-offs
    for (int n : notes)
    {
        const auto before = pending.size();
        pending.erase (std::remove_if (pending.begin(), pending.end(), [n] (const Pending& p) { return p.msg.getNoteNumber() == n; }), pending.end());
        if (pending.size() == before)
            emitOff (n, pos, out);
    }
}

std::vector<std::pair<int, float>> NoteFX::buildPattern (const Settings& s)
{
    std::vector<std::pair<int, float>> base = arpHeld;
    if (s.arpMode != 4)   // everything but "As Played" runs low to high
        std::sort (base.begin(), base.end(), [] (auto& a, auto& b) { return a.first < b.first; });

    std::vector<std::pair<int, float>> pattern;
    for (int o = 0; o < juce::jlimit (1, 4, s.octaves); ++o)
        for (auto& [n, v] : base)
            if (n + 12 * o < 128)
                pattern.emplace_back (n + 12 * o, v);
    return pattern;
}

void NoteFX::stopArpNotes (int pos, juce::MidiBuffer& out)
{
    for (auto& a : arpSounding)
        emitOff (a.note, pos, out);
    arpSounding.clear();
}

void NoteFX::process (juce::MidiBuffer& midi, int numSamples, const Settings& s, double bpm, double ppq, bool hostPlaying)
{
    juce::MidiBuffer out;
    pendingRelease.clear();

    if (wasArpOn && ! s.arpOn)
    {
        stopArpNotes (0, out);
        arpHeld.clear();
        physicallyDown.clear();
        latchedSet = false;
        uiStep = -1;
    }
    wasArpOn = s.arpOn;

    const double beatsPerSample = juce::jmax (20.0, bpm) / 60.0 / sampleRate;
    const double stepBeats = juce::jmax (1.0 / 64.0, s.stepBeats);

    // Runs the arp clock over [from, to) samples of this block
    auto runArp = [&] (int from, int to)
    {
        if (! s.arpOn || to <= from) return;

        // gate: note-offs due in this slice
        for (auto it = arpSounding.begin(); it != arpSounding.end();)
        {
            if (it->samplesLeft < to - from)
            {
                emitOff (it->note, from + juce::jmax (0, it->samplesLeft), out);
                it = arpSounding.erase (it);
            }
            else
            {
                it->samplesLeft -= to - from;
                ++it;
            }
        }

        if (arpHeld.empty())
        {
            uiStep = -1;
            return;
        }

        const double beatStart = hostPlaying ? ppq + beatsPerSample * from : arpPhaseBeats;
        const double beatEnd = beatStart + beatsPerSample * (to - from);
        if (! hostPlaying)
            arpPhaseBeats = beatEnd;

        const long long firstK = juce::jmax (lastStepIndex + 1, (long long) std::floor (beatStart / stepBeats) - 1);
        for (long long k = firstK; ; ++k)
        {
            const double stepStart = (double) k * stepBeats + ((k & 1) ? s.swing * stepBeats : 0.0);
            if (stepStart >= beatEnd) break;
            if (stepStart < beatStart - 1.0e-9) continue;

            const int at = from + juce::jlimit (0, to - from - 1, (int) ((stepStart - beatStart) / beatsPerSample));
            lastStepIndex = k;

            auto pattern = buildPattern (s);
            if (pattern.empty()) break;

            // a new step cuts whatever the last step left ringing
            for (auto& a : arpSounding) emitOff (a.note, at, out);
            arpSounding.clear();

            const int gateSamples = juce::jmax ((int) (0.01 * sampleRate), (int) (s.gate * stepBeats / beatsPerSample));
            const int n = (int) pattern.size();
            auto play = [&] (int idx)
            {
                emitOn (pattern[(size_t) idx].first, pattern[(size_t) idx].second, at, out);
                arpSounding.push_back ({ pattern[(size_t) idx].first, gateSamples + (at - from) });
            };

            int shown = 0;
            switch (s.arpMode)
            {
                case 0: case 4: shown = stepCounter % n; play (shown); break;                          // Up / As played
                case 1: shown = n - 1 - stepCounter % n; play (shown); break;                          // Down
                case 2:                                                                                  // Up/Down
                {
                    const int cycle = juce::jmax (1, 2 * n - 2);
                    const int c = stepCounter % cycle;
                    shown = c < n ? c : cycle - c;
                    play (shown);
                    break;
                }
                case 3: shown = random.nextInt (n); play (shown); break;                               // Random
                default:                                                                                 // Chord: whole set, octave by octave
                {
                    const int baseCount = juce::jmax (1, n / juce::jlimit (1, 4, s.octaves));
                    const int oct = stepCounter % juce::jmax (1, n / baseCount);
                    for (int i = 0; i < baseCount && oct * baseCount + i < n; ++i) play (oct * baseCount + i);
                    shown = oct;
                    break;
                }
            }
            uiStep = shown;
            uiLength = n;
            ++stepCounter;
        }
    };

    int cursor = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, juce::jmax (0, numSamples - 1), meta.samplePosition);
        runArp (cursor, pos);
        cursor = pos;

        if (m.isNoteOn())
            keyDown (m.getNoteNumber(), m.getFloatVelocity(), pos, s, out);
        else if (m.isNoteOff())
        {
            keyUp (m.getNoteNumber(), pos, out);
            if (! s.latch || ! s.arpOn)
                for (int n : pendingRelease)
                    arpHeld.erase (std::remove_if (arpHeld.begin(), arpHeld.end(), [n] (auto& h) { return h.first == n; }), arpHeld.end());
            pendingRelease.clear();
            if (arpHeld.empty())
                stopArpNotes (pos, out);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            for (int n = 0; n < 128; ++n)
                while (soundingCount[(size_t) n] > 0) emitOff (n, pos, out);
            reset();
            out.addEvent (m, pos);
        }
        else
            out.addEvent (m, pos);
    }
    runArp (cursor, numSamples);

    // strummed notes due in this block (delays are relative to this block's start)
    for (auto it = pending.begin(); it != pending.end();)
    {
        if (it->sampleDelay < numSamples)
        {
            emitOn (it->msg.getNoteNumber(), it->msg.getFloatVelocity(), it->sampleDelay, out);
            it = pending.erase (it);
        }
        else
            ++it;
    }
    // what's still pending is relative to this block's start: shift it
    for (auto& p : pending)
        p.sampleDelay -= numSamples;

    midi.swapWith (out);
}
}
