#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace nexgen
{
    // Parameter IDs. Layer params are "a"/"b" + suffix, e.g. "aLevel", "bRelease".
    namespace pid
    {
        inline const juce::String master    { "master" };
        inline const juce::String playMode  { "playMode" };
        inline const juce::String glide     { "glide" };
        inline const juce::String velSens   { "velSens" };
        inline const juce::String transpose { "transpose" };
        inline const juce::String scaleOn   { "scaleOn" };
        inline const juce::String scaleRoot { "scaleRoot" };
        inline const juce::String scaleType { "scaleType" };

        inline const juce::String fType     { "fType" };
        inline const juce::String fCutoff   { "fCutoff" };
        inline const juce::String fReso     { "fReso" };
        inline const juce::String fEnvAmt   { "fEnvAmt" };
        inline const juce::String fKeyTrack { "fKeyTrack" };
        inline const juce::String fAttack   { "fAttack" };
        inline const juce::String fDecay    { "fDecay" };
        inline const juce::String fSustain  { "fSustain" };
        inline const juce::String fRelease  { "fRelease" };

        inline const juce::String mMode     { "mMode" };
        inline const juce::String mAmount   { "mAmount" };

        inline const juce::String darkness  { "darkness" };
        inline const juce::String slowdown  { "slowdown" };
        inline const juce::String crate     { "crate" };

        inline const juce::String drive     { "drive" };
        inline const juce::String chorusMix { "chorusMix" };
        inline const juce::String delayMix  { "delayMix" };
        inline const juce::String delayTime { "delayTime" };
        inline const juce::String delayFb   { "delayFb" };
        inline const juce::String reverbMix { "reverbMix" };
        inline const juce::String reverbSize{ "reverbSize" };

        // ---- Phase 2: layers, pitch env, LFOs, mod matrix
        inline const juce::String layerMode { "layerMode" };
        inline const juce::String splitVel  { "splitVel" };
        inline const juce::String splitKey  { "splitKey" };
        inline const juce::String pEnvAmt   { "pEnvAmt" };
        inline const juce::String pEnvTime  { "pEnvTime" };
        inline juce::String lfo (int i, const char* suffix) { return "lfo" + juce::String (i + 1) + suffix; }   // lfo1Rate ...
        inline juce::String mod (int i, const char* suffix) { return "mod" + juce::String (i + 1) + suffix; }   // mod1Src ...

        // ---- Arp + chords
        inline const juce::String arpOn     { "arpOn" };
        inline const juce::String arpMode   { "arpMode" };
        inline const juce::String arpRate   { "arpRate" };
        inline const juce::String arpOct    { "arpOct" };
        inline const juce::String arpGate   { "arpGate" };
        inline const juce::String arpSwing  { "arpSwing" };
        inline const juce::String arpLatch  { "arpLatch" };
        inline const juce::String chordType { "chordType" };
        inline const juce::String chordVoice{ "chordVoice" };
        inline const juce::String chordInv  { "chordInv" };
        inline const juce::String chordStrum{ "chordStrum" };

        // ---- Character FX
        inline const juce::String wobble    { "wobble" };
        inline const juce::String vinyl     { "vinyl" };
        inline const juce::String crush     { "crush" };
        inline const juce::String width     { "width" };
        inline const juce::String pumpDepth { "pumpDepth" };
        inline const juce::String pumpRate  { "pumpRate" };
        inline const juce::String gateDepth { "gateDepth" };
        inline const juce::String gateRate  { "gateRate" };
        inline const juce::String gatePat   { "gatePat" };

        // ---- Voice / seq / mix (v2.1)
        inline const juce::String uniVoices { "uniVoices" };
        inline const juce::String uniDetune { "uniDetune" };
        inline const juce::String uniSpread { "uniSpread" };
        inline const juce::String fDrive    { "fDrive" };
        inline const juce::String meAttack  { "meAttack" };
        inline const juce::String meDecay   { "meDecay" };
        inline const juce::String meSustain { "meSustain" };
        inline const juce::String meRelease { "meRelease" };
        inline const juce::String seqRate   { "seqRate" };
        inline const juce::String seqLen    { "seqLen" };
        inline const juce::String seqSmooth { "seqSmooth" };
        inline juce::String seqStep (int i) { return "seqStep" + juce::String (i + 1); }
        inline const juce::String eqLow     { "eqLow" };
        inline const juce::String eqMid     { "eqMid" };
        inline const juce::String eqHigh    { "eqHigh" };
        inline const juce::String comp      { "comp" };

        inline juce::String layer (int layerIndex, const char* suffix)
        {
            return juce::String (layerIndex == 0 ? "a" : "b") + suffix;
        }
    }

    namespace choices
    {
        inline const juce::StringArray playMode  { "Poly", "Mono", "Legato" };
        inline const juce::StringArray keys      { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        inline const juce::StringArray scaleType { "Minor", "Harm Minor", "Phrygian", "Dorian", "Major", "Minor Pent" };
        inline const juce::StringArray fType     { "LP", "BP", "HP", "LP 24", "Notch" };
        inline const juce::StringArray mMode     { "Off", "Dust", "ROM", "Cold" };
        inline const juce::StringArray delayTime { "1/16", "1/8", "1/8 D", "1/4", "1/4 D", "1/2" };

        inline const juce::StringArray layerMode { "Stack", "Vel Split", "Key Split", "Alternate" };
        inline const juce::StringArray lfoShape  { "Sine", "Triangle", "Saw", "Square", "S&H" };
        inline const juce::StringArray syncDiv   { "1/1", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
        inline const juce::StringArray modSrc    { "Off", "LFO 1", "LFO 2", "Mod Wheel", "Velocity", "Aftertouch", "Filter Env", "Random", "Key", "Mod Env", "Step Seq" };
        inline const juce::StringArray modDst    { "Pitch", "Cutoff", "Resonance", "Volume", "Level A", "Level B", "Pan", "A/B Mix", "Start", "Drive" };

        inline const juce::StringArray arpMode   { "Up", "Down", "Up/Down", "Random", "As Played", "Chord" };
        inline const juce::StringArray arpRate   { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
        inline const juce::StringArray chordType { "Off", "Minor", "Major", "Min 7", "Maj 7", "Min 9", "Maj 9", "Min 11",
                                                   "Sus 2", "Sus 4", "Power", "Dim", "Dark (m b9)", "Min 6", "Octaves" };
        inline const juce::StringArray chordVoice{ "Close", "Open", "Drop 2", "Spread" };

        inline const juce::StringArray pumpRate  { "1/1", "1/2", "1/4", "1/8" };
        inline const juce::StringArray gateRate  { "1/8", "1/16", "1/32" };
        inline const juce::StringArray gatePat   { "Straight", "Trance", "Offbeat", "Stutter", "Triplet", "Half" };

        // beats per choice for the sync tables above
        inline double syncBeats (int i)  { static const double b[] = { 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 8, i)]; }
        inline double arpBeats (int i)   { static const double b[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 5, i)]; }
        inline double pumpBeats (int i)  { static const double b[] = { 4.0, 2.0, 1.0, 0.5 }; return b[juce::jlimit (0, 3, i)]; }
        inline double gateBeats (int i)  { static const double b[] = { 0.5, 0.25, 0.125 }; return b[juce::jlimit (0, 2, i)]; }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
