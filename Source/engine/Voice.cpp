#include "Voice.h"

namespace nexgen
{
static constexpr int controlRate = 16;     // recompute pitch/filter coefficients every N samples
static constexpr float voiceHeadroom = 0.5f; // -6 dB per voice so chords don't overload the mix bus

void Voice::prepare (double sr)
{
    sampleRate = sr;
    for (auto& l : layers)
        l.env.setSampleRate (sr);
    filterEnv.setSampleRate (sr);
    modEnv.setSampleRate (sr);
    filterL.reset();
    filterR.reset();
    active = false;
}

void Voice::start (int note, float pitch, float vel, const VoiceParams& p, uint64_t newOrder,
                   bool glide, float fromPitch, int layerMask, float unisonSemis, float unisonPan, float unisonGain)
{
    uniSemis = unisonSemis;
    uniPan = unisonPan;
    uniGain = unisonGain;
    midiNote = note;
    velocity = vel;
    velGain  = 1.0f - p.velSens + p.velSens * std::pow (vel, 1.5f);
    targetPitch  = pitch;
    currentPitch = glide ? fromPitch : pitch;
    order = newOrder;
    releasing = false;
    controlCounter = 0;

    bool any = false;
    for (int i = 0; i < 2; ++i)
    {
        const auto& lp = p.layer[i];
        auto& ls = layers[i];
        ls.active = lp.on && lp.sample != nullptr && lp.sample->buffer.getNumSamples() > 4 && (layerMask & (1 << i)) != 0;
        if (! ls.active)
            continue;

        ls.sample        = lp.sample;
        ls.rootNote      = lp.rootNote;
        ls.rootTuneCents = lp.rootTuneCents;
        ls.keytrack      = lp.keytrack;
        ls.reverse       = lp.reverse;
        ls.loop          = lp.loop;
        ls.pos           = lp.start * (double) (ls.sample->buffer.getNumSamples() - 4);
        ls.loopStart     = ls.pos;
        ls.env.reset();
        ls.env.setParameters (lp.env);
        ls.env.noteOn();
        any = true;
    }

    filterEnv.reset();
    filterEnv.setParameters (p.filterEnv);
    filterEnv.noteOn();
    modEnv.reset();
    modEnv.setParameters (p.modEnv);
    modEnv.noteOn();
    modEnvValue = 0.0f;
    filterL.reset();
    filterR.reset();
    filterL2.reset();
    filterR2.reset();

    // Pitch envelope: starts at the full amount and falls back to 0 (808 drops / risers)
    pitchEnv = 1.0f;
    pitchEnvCoef = std::exp (-1.0f / juce::jmax (1.0f, p.pitchEnvSeconds * (float) sampleRate / (float) controlRate * 0.3f));
    randomValue = juce::Random::getSystemRandom().nextFloat() * 2.0f - 1.0f;
    filterEnvValue = 0.0f;

    active = any;
    computeMods (p);
    gainA = gainAT; gainB = gainBT;

    // Start modulation (velocity, random, key ... -> sample start) is decided once, at the note-on
    if (std::abs (mod[VoiceParams::dstStart]) > 1.0e-4f)
        for (int i = 0; i < 2; ++i)
            if (layers[i].active)
            {
                auto& ls = layers[i];
                const float st = juce::jlimit (0.0f, 0.95f, p.layer[i].start + mod[VoiceParams::dstStart] * 0.5f);
                ls.pos = st * (double) (ls.sample->buffer.getNumSamples() - 4);
                ls.loopStart = ls.pos;
            }
    updateIncrements (p);
}

void Voice::computeMods (const VoiceParams& p)
{
    for (auto& m : mod) m = 0.0f;
    for (const auto& slot : p.mods)
    {
        if (slot.src == VoiceParams::srcOff || std::abs (slot.amount) < 1.0e-4f) continue;
        float v = 0.0f;
        switch (slot.src)
        {
            case VoiceParams::srcLfo1:       v = p.lfo[0] * p.lfoFade[0]; break;
            case VoiceParams::srcLfo2:       v = p.lfo[1] * p.lfoFade[1]; break;
            case VoiceParams::srcModWheel:   v = p.modWheel; break;
            case VoiceParams::srcVelocity:   v = velocity; break;
            case VoiceParams::srcAftertouch: v = p.aftertouch; break;
            case VoiceParams::srcFilterEnv:  v = filterEnvValue; break;
            case VoiceParams::srcRandom:     v = randomValue; break;
            case VoiceParams::srcKey:        v = ((float) midiNote - 60.0f) / 36.0f; break;
            case VoiceParams::srcModEnv:     v = modEnvValue; break;
            case VoiceParams::srcStepSeq:    v = p.seqValue; break;
            default: break;
        }
        mod[juce::jlimit (0, VoiceParams::numDst - 1, slot.dst)] += v * slot.amount;
    }
    // Gains: volume and A/B levels scale (0..2), A/B mix pans between the layers
    const float vol = juce::jlimit (0.0f, 2.0f, 1.0f + mod[VoiceParams::dstVolume]);
    const float mix = juce::jlimit (-1.0f, 1.0f, mod[VoiceParams::dstMix]);
    gainAT = vol * juce::jlimit (0.0f, 2.0f, 1.0f + mod[VoiceParams::dstLevelA]) * juce::jmin (1.0f, 1.0f - mix);
    gainBT = vol * juce::jlimit (0.0f, 2.0f, 1.0f + mod[VoiceParams::dstLevelB]) * juce::jmin (1.0f, 1.0f + mix);
    panMod = mod[VoiceParams::dstPan] + uniPan;
}

void Voice::glideTo (int note, float pitch)
{
    midiNote = note;
    targetPitch = pitch;
}

void Voice::release()
{
    if (! active || releasing)
        return;
    releasing = true;
    for (auto& l : layers)
        if (l.active)
            l.env.noteOff();
    filterEnv.noteOff();
    modEnv.noteOff();
}

void Voice::fastRelease()
{
    if (! active)
        return;
    for (auto& l : layers)
    {
        if (! l.active) continue;
        auto params = l.env.getParameters();
        params.release = 0.008f;
        l.env.setParameters (params);
        l.env.noteOff();
    }
    releasing = true;
    midiNote = -1;
}

void Voice::updateIncrements (const VoiceParams& p)
{
    // Glide: one-pole slide toward the target pitch.
    if (p.glideSeconds > 0.0005f)
        glideCoef = std::exp (-1.0f / (float) (p.glideSeconds * sampleRate / controlRate * 0.25));
    else
        glideCoef = 0.0f;

    for (int i = 0; i < 2; ++i)
    {
        auto& ls = layers[i];
        if (! ls.active)
            continue;

        float semis = p.layer[i].tuneSemis + p.globalPitch + ls.rootTuneCents * 0.01f
                    + p.pitchEnvAmt * pitchEnv + mod[VoiceParams::dstPitch] * 12.0f + uniSemis;
        if (ls.keytrack)
            semis += currentPitch - (float) ls.rootNote;

        ls.increment = (double) dsp::semitonesToRatio (semis) * ls.sample->sampleRate / sampleRate;
    }
}

float Voice::readSample (const LayerState& l, int channel) const noexcept
{
    const auto& buf = l.sample->buffer;
    const int len = buf.getNumSamples();
    const float* d = buf.getReadPointer (juce::jmin (channel, buf.getNumChannels() - 1));

    auto at = [&] (int idx) { return (idx >= 0 && idx < len) ? d[l.reverse ? len - 1 - idx : idx] : 0.0f; };
    auto read = [&] (double pos)
    {
        const int i = (int) pos;
        const float t = (float) (pos - (double) i);
        return dsp::hermite (at (i - 1), at (i), at (i + 1), at (i + 2), t);
    };

    if (l.loop)
    {
        // Crossfade the last few ms into the loop start so the loop point never clicks
        const double loopEnd = (double) (len - 2);
        const double loopLen = loopEnd - l.loopStart;
        const double xf = juce::jmin (0.012 * l.sample->sampleRate, loopLen * 0.25);
        if (xf > 8.0 && l.pos > loopEnd - xf)
        {
            const float t = (float) ((l.pos - (loopEnd - xf)) / xf);
            return read (l.pos) * std::sqrt (1.0f - t) + read (l.pos - loopLen) * std::sqrt (t);
        }
    }
    return read (l.pos);
}

void Voice::render (float* left, float* right, int numSamples, const VoiceParams& p)
{
    if (! active)
        return;

    // Live-update envelope shapes so knob moves are heard on held notes.
    for (int i = 0; i < 2; ++i)
        if (layers[i].active && ! releasing)
            layers[i].env.setParameters (p.layer[i].env);

    bool cutoffModded = false;
    for (const auto& slot : p.mods)
        if (slot.src != VoiceParams::srcOff && std::abs (slot.amount) > 1.0e-4f
            && (slot.dst == VoiceParams::dstCutoff || slot.dst == VoiceParams::dstReso))
            cutoffModded = true;
    const bool filterOn = cutoffModded || ! (p.filterType == 0 && p.cutoff >= 19500.0f && p.envAmt <= 0.0f);
    const float gainSmooth = 0.0045f;
    float drive = p.filterDrive;

    for (int s = 0; s < numSamples; ++s)
    {
        if (controlCounter-- <= 0)
        {
            controlCounter = controlRate - 1;
            currentPitch = targetPitch + (currentPitch - targetPitch) * glideCoef;
            pitchEnv *= pitchEnvCoef;
            computeMods (p);
            drive = juce::jlimit (0.0f, 1.0f, p.filterDrive + mod[VoiceParams::dstDrive]);
            updateIncrements (p);

            if (filterOn || std::abs (mod[VoiceParams::dstCutoff]) > 1.0e-4f || std::abs (mod[VoiceParams::dstReso]) > 1.0e-4f)
            {
                const float octaves = p.envAmt * filterEnvValue * 7.0f
                                    + p.keyTrack * (currentPitch - 60.0f) / 12.0f
                                    + mod[VoiceParams::dstCutoff] * 5.0f;
                const float fc = juce::jlimit (20.0f, 20000.0f, p.cutoff * std::exp2 (octaves));
                const float q = juce::jlimit (0.0f, 1.0f, p.reso + mod[VoiceParams::dstReso] * 0.6f);
                filterL.set (fc, q, (float) sampleRate);
                filterR.set (fc, q, (float) sampleRate);
                if (p.filterType == 3)
                {
                    filterL2.set (fc, q * 0.6f, (float) sampleRate);
                    filterR2.set (fc, q * 0.6f, (float) sampleRate);
                }
            }
        }

        float outL = 0.0f, outR = 0.0f;
        bool anyAlive = false;

        for (int i = 0; i < 2; ++i)
        {
            auto& ls = layers[i];
            if (! ls.active)
                continue;

            const int len = ls.sample->buffer.getNumSamples();
            if (ls.loop && ls.pos >= (double) (len - 2))
                ls.pos -= (double) (len - 2) - ls.loopStart;
            if (ls.pos >= (double) (len - 1) || ! ls.env.isActive())
            {
                ls.active = false;
                continue;
            }

            const float e = ls.env.getNextSample();
            const auto& lp = p.layer[i];
            float& lg = i == 0 ? gainA : gainB;
            lg += ((i == 0 ? gainAT : gainBT) - lg) * gainSmooth;
            const float g = e * lp.level * velGain * voiceHeadroom * lg * uniGain;
            const float panAngle = (juce::jlimit (-1.0f, 1.0f, lp.pan + panMod) + 1.0f) * 0.25f * dsp::pi;
            const float gl = g * std::cos (panAngle) * 1.41421356f;
            const float gr = g * std::sin (panAngle) * 1.41421356f;

            const float sl = readSample (ls, 0);
            const float sr = ls.sample->buffer.getNumChannels() > 1 ? readSample (ls, 1) : sl;

            outL += sl * gl;
            outR += sr * gr;
            ls.pos += ls.increment;
            anyAlive = true;
        }

        filterEnvValue = filterEnv.getNextSample();
        modEnvValue = modEnv.getNextSample();

        if (drive > 0.001f)
        {
            // pre-filter saturation, level-compensated
            const float dg = 1.0f + drive * 9.0f, comp = 1.0f / std::pow (dg, 0.72f);
            outL = std::tanh (outL * dg) * comp;
            outR = std::tanh (outR * dg) * comp;
        }
        if (filterOn)
        {
            const int mode = p.filterType == 4 ? 3 : (p.filterType == 3 ? 0 : p.filterType);
            outL = filterL.process (outL, mode);
            outR = filterR.process (outR, mode);
            if (p.filterType == 3)
            {
                outL = filterL2.process (outL, 0);
                outR = filterR2.process (outR, 0);
            }
        }

        left[s]  += outL;
        right[s] += outR;

        if (! anyAlive)
        {
            active = false;
            midiNote = -1;
            break;
        }
    }
}
}
