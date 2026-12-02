#include "Parameters.h"

namespace nexgen
{
namespace
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using API = juce::AudioParameterInt;

    juce::ParameterID P (const juce::String& id) { return { id, 1 }; }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    juce::String msText (float v, int)
    {
        return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms"
                           : juce::String (v / 1000.0f, 2) + " s";
    }

    juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
    juce::String hzText  (float v, int) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz"
                                                             : juce::String (v / 1000.0f, 1) + " kHz"; }
    juce::String dbText  (float v, int) { return juce::String (v, 1) + " dB"; }

    std::unique_ptr<APF> floatParam (const juce::String& id, const juce::String& name,
                                     juce::NormalisableRange<float> range, float def,
                                     std::function<juce::String (float, int)> text)
    {
        return std::make_unique<APF> (P (id), name, range, def,
                                      juce::AudioParameterFloatAttributes().withStringFromValueFunction (std::move (text)));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    // ---- Global / play
    p.push_back (floatParam (pid::master, "Master", { -36.0f, 6.0f, 0.01f }, -3.0f, dbText));
    p.push_back (std::make_unique<APC> (P (pid::playMode), "Play Mode", choices::playMode, 0));
    p.push_back (floatParam (pid::glide, "Glide", skewed (0.0f, 2000.0f, 150.0f), 0.0f, msText));
    p.push_back (floatParam (pid::velSens, "Velocity", { 0.0f, 1.0f }, 0.6f, pctText));
    p.push_back (std::make_unique<API> (P (pid::transpose), "Transpose", -24, 24, 0));
    p.push_back (std::make_unique<APB> (P (pid::scaleOn), "Scale Lock", false));
    p.push_back (std::make_unique<APC> (P (pid::scaleRoot), "Scale Root", choices::keys, 0));
    p.push_back (std::make_unique<APC> (P (pid::scaleType), "Scale", choices::scaleType, 0));

    // ---- Layers A + B
    for (int l = 0; l < 2; ++l)
    {
        const juce::String n = (l == 0 ? "A " : "B ");
        p.push_back (std::make_unique<APB> (P (pid::layer (l, "On")), n + "On", l == 0));
        p.push_back (floatParam (pid::layer (l, "Level"), n + "Level", { 0.0f, 1.0f }, 0.8f, pctText));
        p.push_back (floatParam (pid::layer (l, "Pan"), n + "Pan", { -1.0f, 1.0f }, 0.0f,
                                 [] (float v, int) { return std::abs (v) < 0.005f ? juce::String ("C")
                                                       : (v < 0 ? "L" : "R") + juce::String (juce::roundToInt (std::abs (v) * 100)); }));
        p.push_back (std::make_unique<API> (P (pid::layer (l, "Tune")), n + "Tune", -24, 24, 0));
        p.push_back (floatParam (pid::layer (l, "Fine"), n + "Fine", { -100.0f, 100.0f }, 0.0f,
                                 [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; }));
        p.push_back (floatParam (pid::layer (l, "Start"), n + "Start", { 0.0f, 0.9f }, 0.0f, pctText));
        p.push_back (floatParam (pid::layer (l, "Attack"), n + "Attack", skewed (0.0f, 5000.0f, 200.0f), 1.0f, msText));
        p.push_back (floatParam (pid::layer (l, "Decay"), n + "Decay", skewed (1.0f, 8000.0f, 600.0f), 800.0f, msText));
        p.push_back (floatParam (pid::layer (l, "Sustain"), n + "Sustain", { 0.0f, 1.0f }, 1.0f, pctText));
        p.push_back (floatParam (pid::layer (l, "Release"), n + "Release", skewed (5.0f, 8000.0f, 600.0f), 400.0f, msText));
        p.push_back (std::make_unique<APB> (P (pid::layer (l, "Reverse")), n + "Reverse", false));
        p.push_back (std::make_unique<APB> (P (pid::layer (l, "Loop")), n + "Loop", false));
    }

    // ---- Layer mode, pitch envelope
    p.push_back (std::make_unique<APC> (P (pid::layerMode), "Layer Mode", choices::layerMode, 0));
    p.push_back (std::make_unique<API> (P (pid::splitVel), "Velocity Split", 1, 127, 90));
    p.push_back (std::make_unique<API> (P (pid::splitKey), "Key Split", 0, 127, 60,
                                        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                                        { return choices::keys[v % 12] + juce::String (v / 12 - 1); })));
    p.push_back (floatParam (pid::pEnvAmt, "Pitch Env", { -24.0f, 24.0f, 0.01f }, 0.0f,
                             [] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " st"; }));
    p.push_back (floatParam (pid::pEnvTime, "Pitch Env Time", skewed (5.0f, 3000.0f, 200.0f), 150.0f, msText));

    // ---- LFOs
    for (int i = 0; i < 2; ++i)
    {
        const juce::String n = "LFO " + juce::String (i + 1) + " ";
        p.push_back (std::make_unique<APC> (P (pid::lfo (i, "Shape")), n + "Shape", choices::lfoShape, i == 0 ? 0 : 1));
        p.push_back (floatParam (pid::lfo (i, "Rate"), n + "Rate", skewed (0.02f, 20.0f, 2.0f), i == 0 ? 4.0f : 0.5f,
                                 [] (float v, int) { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; }));
        p.push_back (std::make_unique<APB> (P (pid::lfo (i, "Sync")), n + "Sync", false));
        p.push_back (std::make_unique<APC> (P (pid::lfo (i, "Div")), n + "Division", choices::syncDiv, 4));
        p.push_back (std::make_unique<APB> (P (pid::lfo (i, "Retrig")), n + "Retrigger", false));
        p.push_back (floatParam (pid::lfo (i, "Fade"), n + "Fade In", skewed (0.0f, 4000.0f, 500.0f), 0.0f, msText));
    }

    // ---- Mod matrix
    static const int defSrc[] = { 1, 3, 4, 0 }, defDst[] = { 0, 1, 1, 0 };
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n = "Mod " + juce::String (i + 1) + " ";
        p.push_back (std::make_unique<APC> (P (pid::mod (i, "Src")), n + "Source", choices::modSrc, defSrc[i]));
        p.push_back (std::make_unique<APC> (P (pid::mod (i, "Dst")), n + "Destination", choices::modDst, defDst[i]));
        p.push_back (floatParam (pid::mod (i, "Amt"), n + "Amount", { -1.0f, 1.0f }, 0.0f, pctText));
    }

    // ---- Arp + chords
    p.push_back (std::make_unique<APB> (P (pid::arpOn), "Arp", false));
    p.push_back (std::make_unique<APC> (P (pid::arpMode), "Arp Mode", choices::arpMode, 0));
    p.push_back (std::make_unique<APC> (P (pid::arpRate), "Arp Rate", choices::arpRate, 3));
    p.push_back (std::make_unique<API> (P (pid::arpOct), "Arp Octaves", 1, 4, 1));
    p.push_back (floatParam (pid::arpGate, "Arp Gate", { 0.05f, 1.0f }, 0.6f, pctText));
    p.push_back (floatParam (pid::arpSwing, "Arp Swing", { 0.0f, 0.6f }, 0.0f, pctText));
    p.push_back (std::make_unique<APB> (P (pid::arpLatch), "Arp Latch", false));
    p.push_back (std::make_unique<APC> (P (pid::chordType), "Chord", choices::chordType, 0));
    p.push_back (std::make_unique<APC> (P (pid::chordVoice), "Voicing", choices::chordVoice, 0));
    p.push_back (std::make_unique<API> (P (pid::chordInv), "Inversion", 0, 3, 0));
    p.push_back (floatParam (pid::chordStrum, "Strum", skewed (0.0f, 250.0f, 40.0f), 0.0f, msText));

    // ---- Voice: unison + filter drive
    p.push_back (std::make_unique<API> (P (pid::uniVoices), "Unison", 1, 7, 1));
    p.push_back (floatParam (pid::uniDetune, "Unison Detune", { 0.0f, 50.0f }, 12.0f,
                             [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ct"; }));
    p.push_back (floatParam (pid::uniSpread, "Unison Spread", { 0.0f, 1.0f }, 0.6f, pctText));
    p.push_back (floatParam (pid::fDrive, "Filter Drive", { 0.0f, 1.0f }, 0.0f, pctText));

    // ---- Mod envelope (a mod-matrix source)
    p.push_back (floatParam (pid::meAttack, "Mod Env Attack", skewed (0.0f, 5000.0f, 200.0f), 5.0f, msText));
    p.push_back (floatParam (pid::meDecay, "Mod Env Decay", skewed (1.0f, 8000.0f, 600.0f), 500.0f, msText));
    p.push_back (floatParam (pid::meSustain, "Mod Env Sustain", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::meRelease, "Mod Env Release", skewed (5.0f, 8000.0f, 600.0f), 300.0f, msText));

    // ---- Step sequencer (a mod-matrix source)
    p.push_back (std::make_unique<APC> (P (pid::seqRate), "Seq Rate", choices::arpRate, 3));
    p.push_back (std::make_unique<API> (P (pid::seqLen), "Seq Length", 1, 16, 16));
    p.push_back (floatParam (pid::seqSmooth, "Seq Smooth", { 0.0f, 1.0f }, 0.0f, pctText));
    for (int i = 0; i < 16; ++i)
    {
        static const float pattern[] = { 1.0f, 0.25f, 0.6f, 0.1f, 0.85f, 0.3f, 0.5f, 0.0f, 1.0f, 0.4f, 0.7f, 0.15f, 0.9f, 0.2f, 0.55f, 0.05f };
        p.push_back (floatParam (pid::seqStep (i), "Seq Step " + juce::String (i + 1), { 0.0f, 1.0f }, pattern[i], pctText));
    }

    // ---- Mix bus
    auto dbParam = [] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; };
    p.push_back (floatParam (pid::eqLow, "EQ Low", { -12.0f, 12.0f, 0.01f }, 0.0f, dbParam));
    p.push_back (floatParam (pid::eqMid, "EQ Mid", { -12.0f, 12.0f, 0.01f }, 0.0f, dbParam));
    p.push_back (floatParam (pid::eqHigh, "EQ High", { -12.0f, 12.0f, 0.01f }, 0.0f, dbParam));
    p.push_back (floatParam (pid::comp, "Glue Comp", { 0.0f, 1.0f }, 0.0f, pctText));

    // ---- Character FX
    p.push_back (floatParam (pid::wobble, "Tape Wobble", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::vinyl, "Vinyl", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::crush, "Bitcrush", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::width, "Width", { 0.0f, 2.0f }, 1.0f, pctText));
    p.push_back (floatParam (pid::pumpDepth, "Pump", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (std::make_unique<APC> (P (pid::pumpRate), "Pump Rate", choices::pumpRate, 2));
    p.push_back (floatParam (pid::gateDepth, "Gate", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (std::make_unique<APC> (P (pid::gateRate), "Gate Rate", choices::gateRate, 1));
    p.push_back (std::make_unique<APC> (P (pid::gatePat), "Gate Pattern", choices::gatePat, 0));

    // ---- Filter
    p.push_back (std::make_unique<APC> (P (pid::fType), "Filter Type", choices::fType, 0));
    p.push_back (floatParam (pid::fCutoff, "Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 20000.0f, hzText));
    p.push_back (floatParam (pid::fReso, "Resonance", { 0.0f, 1.0f }, 0.1f, pctText));
    p.push_back (floatParam (pid::fEnvAmt, "Filter Env", { -1.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::fKeyTrack, "Key Track", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::fAttack, "F Attack", skewed (0.0f, 5000.0f, 200.0f), 1.0f, msText));
    p.push_back (floatParam (pid::fDecay, "F Decay", skewed (1.0f, 8000.0f, 600.0f), 600.0f, msText));
    p.push_back (floatParam (pid::fSustain, "F Sustain", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::fRelease, "F Release", skewed (5.0f, 8000.0f, 600.0f), 400.0f, msText));

    // ---- Machine (DUST / ROM / COLD)
    p.push_back (std::make_unique<APC> (P (pid::mMode), "Machine", choices::mMode, 2));
    p.push_back (floatParam (pid::mAmount, "Machine Amount", { 0.0f, 1.0f }, 0.4f, pctText));

    // ---- Macros
    p.push_back (floatParam (pid::darkness, "Darkness", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::slowdown, "Slowdown", { 0.0f, 1.0f }, 0.0f,
                             [] (float v, int) { return v < 0.005f ? juce::String ("0 st") : juce::String (-12.0f * v, 1) + " st"; }));
    p.push_back (floatParam (pid::crate, "Crate", { 0.0f, 1.0f }, 0.0f, pctText));

    // ---- FX
    p.push_back (floatParam (pid::drive, "Drive", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::chorusMix, "Chorus", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (floatParam (pid::delayMix, "Delay", { 0.0f, 1.0f }, 0.0f, pctText));
    p.push_back (std::make_unique<APC> (P (pid::delayTime), "Delay Time", choices::delayTime, 1));
    p.push_back (floatParam (pid::delayFb, "Delay Feedback", { 0.0f, 0.9f }, 0.35f, pctText));
    p.push_back (floatParam (pid::reverbMix, "Reverb", { 0.0f, 1.0f }, 0.15f, pctText));
    p.push_back (floatParam (pid::reverbSize, "Reverb Size", { 0.0f, 1.0f }, 0.5f, pctText));

    return { p.begin(), p.end() };
}
}
