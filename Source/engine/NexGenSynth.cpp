#include "NexGenSynth.h"

namespace nexgen
{
namespace
{
    // Scale intervals: Minor, Harm Minor, Phrygian, Dorian, Major, Minor Pent
    const std::vector<int> scales[] = {
        { 0, 2, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 8, 11 },
        { 0, 1, 3, 5, 7, 8, 10 },
        { 0, 2, 3, 5, 7, 9, 10 },
        { 0, 2, 4, 5, 7, 9, 11 },
        { 0, 3, 5, 7, 10 },
    };
}

void NexGenSynth::prepare (double sr)
{
    sampleRate = sr;
    for (auto& v : voices)
        v.prepare (sr);
    held.clear();
    monoVoices.clear();
    sustained.fill (false);
    sustainDown = false;
}

void NexGenSynth::setParams (const VoiceParams& p, int mode, bool scaleEnabled, int root, int type)
{
    params = p;
    params.globalPitch += pitchBend;
    params.modWheel = modWheel;
    params.aftertouch = aftertouch;
    for (int i = 0; i < 2; ++i) params.lfo[i] = lfoOut[i];
    params.seqValue = seqOut;
    samplesIntoBlock = 0;

    if (mode != playMode)
    {
        allNotesOff();
        playMode = mode;
    }

    scaleOn   = scaleEnabled;
    scaleRoot = root;
    scaleType = juce::jlimit (0, 5, type);
}

int NexGenSynth::quantise (int note) const
{
    if (! scaleOn)
        return note;

    // Snap down to the nearest note in the scale - every key plays in key.
    const auto& sc = scales[scaleType];
    const int rel = ((note - scaleRoot) % 12 + 12) % 12;
    int best = 0;
    for (int interval : sc)
        if (interval <= rel)
            best = interval;
    return note - (rel - best);
}

Voice* NexGenSynth::findVoiceToUse()
{
    for (auto& v : voices)
        if (! v.isActive())
            return &v;

    // Steal: prefer the oldest releasing voice, otherwise the oldest voice.
    Voice* oldest = nullptr;
    for (auto& v : voices)
        if (v.isReleasing() && (oldest == nullptr || v.getOrder() < oldest->getOrder()))
            oldest = &v;
    if (oldest == nullptr)
        for (auto& v : voices)
            if (oldest == nullptr || v.getOrder() < oldest->getOrder())
                oldest = &v;

    oldest->fastRelease();
    return oldest;
}

bool NexGenSynth::monoActive() const
{
    for (auto* v : monoVoices)
        if (v->isActive() && ! v->isReleasing()) return true;
    return false;
}

// Starts one note as a unison stack: N voices spread in pitch (detune) and across the stereo field
void NexGenSynth::startStack (int note, float pitch, float velocity, bool glide, float fromPitch, int mask, std::vector<Voice*>* keep)
{
    const int n = juce::jlimit (1, 7, params.unisonVoices);
    const float gain = 1.0f / std::sqrt ((float) n);
    if (keep != nullptr) keep->clear();
    for (int k = 0; k < n; ++k)
    {
        const float t = n == 1 ? 0.0f : (float) k / (float) (n - 1) * 2.0f - 1.0f;
        if (auto* v = findVoiceToUse())
        {
            v->start (note, pitch, velocity, params, ++orderCounter, glide, fromPitch, mask,
                      t * params.unisonDetuneCents * 0.01f, t * params.unisonSpread, gain);
            if (keep != nullptr) keep->push_back (v);
        }
    }
}

int NexGenSynth::pickLayers (int note, float velocity)
{
    switch (params.layerMode)
    {
        case 1:  return velocity * 127.0f < (float) params.splitVel ? 1 : 2;   // soft = A, hard = B
        case 2:  return note < params.splitKey ? 1 : 2;                         // low keys = A, high = B
        case 3:  return (alternate++ & 1u) == 0 ? 1 : 2;                         // round robin
        default: return 3;
    }
}

void NexGenSynth::noteOn (int note, float velocity)
{
    const float pitch = (float) quantise (note);
    const int mask = pickLayers (note, velocity);

    bool anyHeld = false;
    for (auto& v : voices)
        if (v.isActive() && ! v.isReleasing()) { anyHeld = true; break; }
    if (! anyHeld)
        seqFreeBeats = 0.0;
    if (! anyHeld)
        for (int i = 0; i < 2; ++i)
        {
            lfoFadeElapsed[i] = 0.0f;
            if (params.lfoSet[i].retrig && ! params.lfoSet[i].sync)
                lfoPhase[i] = 0.0;
        }

    if (playMode == 0) // Poly
    {
        // Re-pressing a held/sustained note releases the old one first.
        for (auto& v : voices)
            if (v.isActive() && v.getMidiNote() == note)
                v.release();

        startStack (note, pitch, velocity, false, pitch, mask, nullptr);
        lastPitch = pitch;
        return;
    }

    // Mono / Legato
    held.erase (std::remove_if (held.begin(), held.end(), [note] (auto& h) { return h.first == note; }), held.end());
    held.emplace_back (note, velocity);

    const bool canSlide = playMode == 2 && monoActive() && held.size() > 1;

    if (canSlide)
    {
        for (auto* v : monoVoices) v->glideTo (note, pitch); // 808 slide - no retrigger
    }
    else
    {
        const float from = ! monoVoices.empty() && monoVoices.front()->isActive() ? monoVoices.front()->getPitch() : lastPitch;
        for (auto* v : monoVoices)
            if (v->isActive()) v->fastRelease();
        startStack (note, pitch, velocity, params.glideSeconds > 0.0f, from, mask, &monoVoices);
    }
    lastPitch = pitch;
}

void NexGenSynth::noteOff (int note)
{
    if (playMode == 0)
    {
        if (sustainDown)
        {
            sustained[(size_t) note] = true;
            return;
        }
        for (auto& v : voices)
            if (v.isActive() && v.getMidiNote() == note)
                v.release();
        return;
    }

    const bool wasCurrent = ! held.empty() && held.back().first == note;
    held.erase (std::remove_if (held.begin(), held.end(), [note] (auto& h) { return h.first == note; }), held.end());

    if (monoVoices.empty() || ! monoVoices.front()->isActive())
        return;

    if (held.empty())
    {
        for (auto* v : monoVoices) v->release();
        return;
    }

    if (wasCurrent)
    {
        // Fall back to the previous held note (classic mono-synth behaviour).
        const auto [prevNote, prevVel] = held.back();
        const float pitch = (float) quantise (prevNote);
        if (playMode == 2)
        {
            for (auto* v : monoVoices) v->glideTo (prevNote, pitch);
        }
        else
        {
            const float from = monoVoices.front()->getPitch();
            for (auto* v : monoVoices) v->fastRelease();
            startStack (prevNote, pitch, prevVel, params.glideSeconds > 0.0f, from, 3, &monoVoices);
        }
        lastPitch = pitch;
    }
}

void NexGenSynth::allNotesOff()
{
    for (auto& v : voices)
        v.release();
    held.clear();
    sustained.fill (false);
}

void NexGenSynth::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        noteOff (m.getNoteNumber());
    else if (m.isSustainPedalOn())
        sustainDown = true;
    else if (m.isSustainPedalOff())
    {
        sustainDown = false;
        for (int n = 0; n < 128; ++n)
            if (sustained[(size_t) n])
            {
                sustained[(size_t) n] = false;
                noteOff (n);
            }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        allNotesOff();
    else if (m.isController() && m.getControllerNumber() == 1)
        params.modWheel = modWheel = (float) m.getControllerValue() / 127.0f;
    else if (m.isChannelPressure())
        params.aftertouch = aftertouch = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())
        params.aftertouch = aftertouch = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isPitchWheel())
    {
        const float newBend = ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f * 2.0f;
        params.globalPitch += newBend - pitchBend;
        pitchBend = newBend;
    }
}

void NexGenSynth::advanceLfos (int numSamples)
{
    for (int i = 0; i < 2; ++i)
    {
        const auto& set = params.lfoSet[i];
        double phase;
        if (set.sync)
        {
            // Locked to the host grid when playing, free-running at host tempo otherwise
            const double beatsPerSample = hostBpm / 60.0 / sampleRate;
            if (hostPlaying)
                phase = std::fmod ((hostPpq + beatsPerSample * samplesIntoBlock) / juce::jmax (1.0e-3, set.beats), 1.0);
            else
                phase = std::fmod (lfoPhase[i] + beatsPerSample * numSamples / juce::jmax (1.0e-3, set.beats), 1.0);
        }
        else
            phase = std::fmod (lfoPhase[i] + (double) set.rateHz * numSamples / sampleRate, 1.0);

        if (phase < lfoPhase[i])   // wrapped: new S&H value
            lfoSH[i] = lfoRandom.nextFloat() * 2.0f - 1.0f;
        lfoPhase[i] = phase;

        const float ph = (float) phase;
        float v = 0.0f;
        switch (set.shape)
        {
            case 0:  v = std::sin (ph * juce::MathConstants<float>::twoPi); break;
            case 1:  v = ph < 0.5f ? ph * 4.0f - 1.0f : 3.0f - ph * 4.0f; break;
            case 2:  v = 1.0f - ph * 2.0f; break;
            case 3:  v = ph < 0.5f ? 1.0f : -1.0f; break;
            default: v = lfoSH[i]; break;
        }
        // light smoothing so square/S&H don't click
        lfoOut[i] += (v - lfoOut[i]) * (set.shape >= 3 ? 0.35f : 1.0f);
        params.lfo[i] = lfoOut[i];

        lfoFadeElapsed[i] += (float) numSamples / (float) sampleRate;
        params.lfoFade[i] = set.fadeSeconds > 0.001f ? juce::jlimit (0.0f, 1.0f, lfoFadeElapsed[i] / set.fadeSeconds) : 1.0f;
    }
    // ---- step sequencer: synced to the host grid when playing, otherwise starts on the first note
    {
        const double beatsPerSample = hostBpm / 60.0 / sampleRate;
        const double beat = hostPlaying ? hostPpq + beatsPerSample * samplesIntoBlock : seqFreeBeats;
        if (! hostPlaying) seqFreeBeats += beatsPerSample * numSamples;
        const int len = juce::jlimit (1, 16, params.seqLength);
        const int step = (int) ((long long) std::floor (beat / juce::jmax (1.0e-3, params.seqBeats)) % len);
        seqStepShown = step;
        const float target = params.seqSteps[step];
        if (params.seqSmooth < 0.001f)
            seqOut = target;
        else
        {
            const double stepSamples = params.seqBeats / beatsPerSample;
            const float coef = 1.0f - std::exp (-(float) numSamples / (float) juce::jmax (1.0, params.seqSmooth * stepSamples * 0.6));
            seqOut += (target - seqOut) * coef;
        }
        params.seqValue = seqOut;
    }
    samplesIntoBlock += numSamples;
}

void NexGenSynth::renderVoices (juce::AudioBuffer<float>& out, int start, int num)
{
    // Render in short slices so LFOs move smoothly inside the block
    static constexpr int slice = 32;
    while (num > 0)
    {
        const int n = juce::jmin (slice, num);
        advanceLfos (n);
        auto* l = out.getWritePointer (0, start);
        auto* r = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : l;
        for (auto& v : voices)
            if (v.isActive())
                v.render (l, r == l ? l : r, n, params);
        start += n;
        num -= n;
    }
}

void NexGenSynth::render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples)
{
    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        renderVoices (out, pos, t - pos);
        handleMidi (meta.getMessage());
        pos = t;
    }
    renderVoices (out, pos, numSamples - pos);
}
}
