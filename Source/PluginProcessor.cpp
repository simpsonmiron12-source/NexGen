#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace nexgen;

NexGenProcessor::NexGenProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NexGen", createParameterLayout())
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            params[rp->getParameterID()] = apvts.getRawParameterValue (rp->getParameterID());

    static const char* layerSuffix[] = { "On", "Level", "Pan", "Tune", "Fine", "Start", "Attack", "Decay", "Sustain", "Release", "Reverse", "Loop" };
    for (int l = 0; l < 2; ++l)
        for (int i = 0; i < numLayerParams; ++i)
            layerParams[l][i] = apvts.getRawParameterValue (pid::layer (l, layerSuffix[i]));

    for (int i = 0; i < 16; ++i)
        seqStepParams[i] = apvts.getRawParameterValue (pid::seqStep (i));

    PresetManager::LayerHooks hooks;
    hooks.set         = [this] (int l, const juce::String& id, int kt) { setLayerSound (l, id, kt); };
    hooks.getId       = [this] (int l) { return getLayerSoundId (l); };
    hooks.getKeytrack = [this] (int l) { return getLayerKeytrack (l); };
    presets = std::make_unique<PresetManager> (apvts, hooks);

    // Start on the first factory preset if there is one.
    if (presets->size() > 0)
        presets->load (0);
}

ocr::LicenseConfig NexGenProcessor::makeLicenseConfig()
{
    ocr::LicenseConfig c;
    c.productId   = "nexgen";
    c.productName = "NexGen";
    c.trialDays   = 30;
    return c;
}

bool NexGenProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NexGenProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    synth.prepare (sampleRate);
    machine.prepare (sampleRate);
    fx.prepare (sampleRate, samplesPerBlock);
    character.prepare (sampleRate, samplesPerBlock);
    mixBus.prepare (sampleRate);
    noteFx.prepare (sampleRate);
}

// ------------------------------------------------------------------------------------ layers
bool NexGenProcessor::setLayerSound (int layer, const juce::String& requestedId, int keytrackOverride)
{
    if (! juce::isPositiveAndBelow (layer, 2))
        return false;
    const auto soundId = bank->resolve (requestedId);

    LayerSource src;
    src.id = soundId;

    if (soundId.isNotEmpty())
    {
        if (const auto* info = bank->findSound (soundId))
        {
            src.sample    = bank->getOrLoad (soundId);
            src.root      = info->rootNote;
            src.tuneCents = info->tuneCents;
            src.keytrack  = keytrackOverride < 0 ? info->keytrack : keytrackOverride == 1;
        }
    }

    {
        const juce::SpinLock::ScopedLockType sl (layerLock);
        layerMsg[layer] = src;
        layerDirty = true;
    }

    const juce::String key = layer == 0 ? "layerA" : "layerB";
    apvts.state.setProperty (key, soundId, nullptr);
    apvts.state.setProperty (key + "Keytrack", keytrackOverride, nullptr);
    return src.sample != nullptr || soundId.isEmpty();
}

std::shared_ptr<const LoadedSample> NexGenProcessor::getLayerSample (int layer) const
{
    const juce::SpinLock::ScopedLockType sl (layerLock);
    return layerMsg[layer & 1].sample;
}

int NexGenProcessor::getPlayheads (int layer, float* out, int maxOut) const
{
    const int n = juce::jmin (maxOut, playheadCount[layer & 1].load());
    for (int i = 0; i < n; ++i)
        out[i] = playheads[layer & 1][i].load();
    return n;
}

juce::String NexGenProcessor::getLayerSoundId (int layer) const
{
    return apvts.state.getProperty (layer == 0 ? "layerA" : "layerB", {}).toString();
}

bool NexGenProcessor::getLayerKeytrack (int layer) const
{
    const auto id = getLayerSoundId (layer);
    const int kt = (int) apvts.state.getProperty (layer == 0 ? "layerAKeytrack" : "layerBKeytrack", -1);
    if (kt >= 0)
        return kt == 1;
    if (const auto* info = bank->findSound (id))
        return info->keytrack;
    return true;
}

void NexGenProcessor::reloadBank()
{
    bank->reload();
    presets->rescan();
    for (int l = 0; l < 2; ++l)
        setLayerSound (l, getLayerSoundId (l),
                       (int) apvts.state.getProperty (l == 0 ? "layerAKeytrack" : "layerBKeytrack", -1));
}

// ------------------------------------------------------------------------------------ audio
void NexGenProcessor::buildVoiceParams (VoiceParams& vp)
{
    for (int l = 0; l < 2; ++l)
    {
        auto& lp = vp.layer[l];
        const auto& src = layerAudio[l];
        lp.on            = lraw (l, lpOn) > 0.5f && src.sample != nullptr;
        lp.level         = lraw (l, lpLevel);
        lp.pan           = lraw (l, lpPan);
        lp.tuneSemis     = lraw (l, lpTune) + lraw (l, lpFine) * 0.01f;
        lp.start         = lraw (l, lpStart);
        lp.env.attack    = lraw (l, lpAttack) * 0.001f;
        lp.env.decay     = lraw (l, lpDecay) * 0.001f;
        lp.env.sustain   = lraw (l, lpSustain);
        lp.env.release   = lraw (l, lpRelease) * 0.001f;
        lp.sample        = src.sample;
        lp.rootNote      = src.root;
        lp.rootTuneCents = src.tuneCents;
        lp.keytrack      = src.keytrack;
        lp.reverse       = lraw (l, lpReverse) > 0.5f;
        lp.loop          = lraw (l, lpLoop) > 0.5f;
    }

    vp.layerMode       = (int) raw (pid::layerMode);
    vp.splitVel        = (int) raw (pid::splitVel);
    vp.splitKey        = (int) raw (pid::splitKey);
    vp.pitchEnvAmt     = raw (pid::pEnvAmt);
    vp.pitchEnvSeconds = raw (pid::pEnvTime) * 0.001f;
    for (int i = 0; i < 2; ++i)
    {
        auto& ls = vp.lfoSet[i];
        ls.shape       = (int) raw (pid::lfo (i, "Shape"));
        ls.rateHz      = raw (pid::lfo (i, "Rate"));
        ls.sync        = raw (pid::lfo (i, "Sync")) > 0.5f;
        ls.beats       = choices::syncBeats ((int) raw (pid::lfo (i, "Div")));
        ls.retrig      = raw (pid::lfo (i, "Retrig")) > 0.5f;
        ls.fadeSeconds = raw (pid::lfo (i, "Fade")) * 0.001f;
    }
    vp.unisonVoices      = (int) raw (pid::uniVoices);
    vp.unisonDetuneCents = raw (pid::uniDetune);
    vp.unisonSpread      = raw (pid::uniSpread);
    vp.filterDrive       = raw (pid::fDrive);
    vp.modEnv.attack     = raw (pid::meAttack) * 0.001f;
    vp.modEnv.decay      = raw (pid::meDecay) * 0.001f;
    vp.modEnv.sustain    = raw (pid::meSustain);
    vp.modEnv.release    = raw (pid::meRelease) * 0.001f;
    vp.seqLength         = (int) raw (pid::seqLen);
    vp.seqBeats          = choices::arpBeats ((int) raw (pid::seqRate));
    vp.seqSmooth         = raw (pid::seqSmooth);
    for (int i = 0; i < 16; ++i)
        vp.seqSteps[i] = seqStepParams[i]->load();
    for (int i = 0; i < 4; ++i)
    {
        vp.mods[i].src    = (int) raw (pid::mod (i, "Src"));
        vp.mods[i].dst    = (int) raw (pid::mod (i, "Dst"));
        vp.mods[i].amount = raw (pid::mod (i, "Amt"));
    }

    vp.filterType        = (int) raw (pid::fType);
    vp.cutoff            = raw (pid::fCutoff);
    vp.reso              = raw (pid::fReso);
    vp.envAmt            = raw (pid::fEnvAmt);
    vp.keyTrack          = raw (pid::fKeyTrack);
    vp.filterEnv.attack  = raw (pid::fAttack) * 0.001f;
    vp.filterEnv.decay   = raw (pid::fDecay) * 0.001f;
    vp.filterEnv.sustain = raw (pid::fSustain);
    vp.filterEnv.release = raw (pid::fRelease) * 0.001f;
    vp.velSens           = raw (pid::velSens);
    vp.glideSeconds      = raw (pid::glide) * 0.001f;
    vp.globalPitch       = raw (pid::transpose) - 12.0f * raw (pid::slowdown);
}

void NexGenProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // Transport (tempo-synced arp, LFOs, pump, gate)
    double bpm = 140.0, ppq = 0.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (40.0, 300.0, *b);
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }

    handleMidiLearn (midi);

    // Chords + arp rewrite the incoming notes
    {
        NoteFX::Settings ns;
        ns.chordType = (int) raw (pid::chordType);
        ns.voicing   = (int) raw (pid::chordVoice);
        ns.inversion = (int) raw (pid::chordInv);
        ns.strumMs   = raw (pid::chordStrum);
        ns.arpOn     = raw (pid::arpOn) > 0.5f;
        ns.latch     = raw (pid::arpLatch) > 0.5f;
        ns.arpMode   = (int) raw (pid::arpMode);
        ns.octaves   = (int) raw (pid::arpOct);
        ns.stepBeats = choices::arpBeats ((int) raw (pid::arpRate));
        ns.gate      = raw (pid::arpGate);
        ns.swing     = raw (pid::arpSwing);
        noteFx.process (midi, n, ns, bpm, ppq, playing);
    }
    synth.setTransport (bpm, ppq, playing);

    {
        const juce::SpinLock::ScopedTryLockType tl (layerLock);
        if (tl.isLocked() && layerDirty)
        {
            layerAudio[0] = layerMsg[0];
            layerAudio[1] = layerMsg[1];
            layerDirty = false;
        }
    }

    VoiceParams vp;
    buildVoiceParams (vp);
    synth.setParams (vp, (int) raw (pid::playMode), raw (pid::scaleOn) > 0.5f,
                     (int) raw (pid::scaleRoot), (int) raw (pid::scaleType));
    synth.render (buffer, midi, n);

    machine.process (buffer, n, (int) raw (pid::mMode), raw (pid::mAmount));

    CharacterFX::Settings cs;
    cs.wobble     = raw (pid::wobble);
    cs.vinyl      = raw (pid::vinyl);
    cs.crush      = raw (pid::crush);
    cs.width      = raw (pid::width);
    cs.pumpDepth  = raw (pid::pumpDepth);
    cs.pumpBeats  = choices::pumpBeats ((int) raw (pid::pumpRate));
    cs.gateDepth  = raw (pid::gateDepth);
    cs.gateBeats  = choices::gateBeats ((int) raw (pid::gateRate));
    cs.gatePattern = (int) raw (pid::gatePat);
    cs.bpm = bpm; cs.ppq = ppq; cs.playing = playing;
    character.processPre (buffer, n, cs);

    static constexpr double beatsPerChoice[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    FXRack::Settings fs;
    fs.crate         = raw (pid::crate);
    fs.darkness      = raw (pid::darkness);
    fs.drive         = raw (pid::drive);
    fs.chorusMix     = raw (pid::chorusMix);
    fs.delayMix      = raw (pid::delayMix);
    fs.delayFeedback = raw (pid::delayFb);
    fs.delaySeconds  = beatsPerChoice[juce::jlimit (0, 5, (int) raw (pid::delayTime))] * 60.0 / bpm;
    fs.reverbMix     = raw (pid::reverbMix);
    fs.reverbSize    = raw (pid::reverbSize);
    fs.masterGain    = juce::Decibels::decibelsToGain (raw (pid::master));
    fx.process (buffer, n, fs);
    character.processPost (buffer, n, cs);
    mixBus.process (buffer, n, raw (pid::eqLow), raw (pid::eqMid), raw (pid::eqHigh), raw (pid::comp));
    compView.store (mixBus.getGainReductionDb());
    lfoView[0].store (synth.getLfoValue (0));
    lfoView[1].store (synth.getLfoValue (1));
    pumpView.store (character.getPumpGain());
    seqStepView.store (synth.getSeqStep());

    // Trial over and not activated: fade to silence (20 ms) and stay silent until a license is entered.
    {
        const float target = license.shouldSilence() ? 0.0f : 1.0f;
        if (target < 0.5f || licenseGain < 1.0f)
        {
            const float step = 1.0f / (0.02f * (float) currentSampleRate);
            for (int i = 0; i < n; ++i)
            {
                licenseGain = target > licenseGain ? juce::jmin (target, licenseGain + step) : juce::jmax (target, licenseGain - step);
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.setSample (ch, i, buffer.getSample (ch, i) * licenseGain);
            }
        }
    }

    // Meters + playheads for the editor
    for (int ch = 0; ch < 2; ++ch)
    {
        const float pk = buffer.getMagnitude (juce::jmin (ch, buffer.getNumChannels() - 1), 0, n);
        outPeak[ch].store (juce::jmax (pk, outPeak[ch].load() * 0.9f));
    }
    for (int l = 0; l < 2; ++l)
    {
        float tmp[maxPlayheads];
        const int count = synth.getPlayheads (l, tmp, maxPlayheads);
        for (int i = 0; i < count; ++i)
            playheads[l][i].store (tmp[i]);
        playheadCount[l].store (count);
    }
}

// ------------------------------------------------------------------------------------ MIDI learn
void NexGenProcessor::startMidiLearn (const juce::String& id)  { const juce::SpinLock::ScopedLockType sl (learnLock); learnTarget = id; }
void NexGenProcessor::cancelMidiLearn()                         { const juce::SpinLock::ScopedLockType sl (learnLock); learnTarget = {}; }

void NexGenProcessor::clearMidiLearn (const juce::String& id)
{
    const juce::SpinLock::ScopedLockType sl (learnLock);
    for (auto it = ccToParam.begin(); it != ccToParam.end();)
        it = it->second == id ? ccToParam.erase (it) : std::next (it);
}

int NexGenProcessor::getMidiCC (const juce::String& id) const
{
    const juce::SpinLock::ScopedLockType sl (learnLock);
    for (auto& [cc, p] : ccToParam)
        if (p == id) return cc;
    return -1;
}

juce::String NexGenProcessor::getLearningParam() const
{
    const juce::SpinLock::ScopedLockType sl (learnLock);
    return learnTarget;
}

void NexGenProcessor::handleMidiLearn (const juce::MidiBuffer& midi)
{
    const juce::SpinLock::ScopedTryLockType tl (learnLock);
    if (! tl.isLocked()) return;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber();
        if (cc == 64 || cc >= 120) continue;              // sustain + channel mode messages stay what they are
        if (learnTarget.isNotEmpty())
        {
            for (auto it = ccToParam.begin(); it != ccToParam.end();)
                it = it->second == learnTarget ? ccToParam.erase (it) : std::next (it);
            ccToParam[cc] = learnTarget;
            learnTarget = {};
        }
        if (auto it = ccToParam.find (cc); it != ccToParam.end())
            if (auto* p = apvts.getParameter (it->second))
                p->setValueNotifyingHost ((float) m.getControllerValue() / 127.0f);
    }
}

juce::String NexGenProcessor::midiMapToString() const
{
    const juce::SpinLock::ScopedLockType sl (learnLock);
    juce::StringArray parts;
    for (auto& [cc, p] : ccToParam) parts.add (juce::String (cc) + "=" + p);
    return parts.joinIntoString (";");
}

void NexGenProcessor::midiMapFromString (const juce::String& text)
{
    const juce::SpinLock::ScopedLockType sl (learnLock);
    ccToParam.clear();
    for (auto& part : juce::StringArray::fromTokens (text, ";", ""))
        if (part.containsChar ('='))
            ccToParam[part.upToFirstOccurrenceOf ("=", false, false).getIntValue()] = part.fromFirstOccurrenceOf ("=", false, false);
}

// ------------------------------------------------------------------------------------ programs
int NexGenProcessor::getNumPrograms()                 { return juce::jmax (1, presets->size()); }
int NexGenProcessor::getCurrentProgram()              { return juce::jmax (0, presets->getCurrentIndex()); }
void NexGenProcessor::setCurrentProgram (int index)  { presets->load (index); }

const juce::String NexGenProcessor::getProgramName (int index)
{
    if (const auto* p = presets->get (index))
        return p->code() + " " + p->name;
    return "INIT";
}

// ------------------------------------------------------------------------------------ state
void NexGenProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("midiMap", midiMapToString(), nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NexGenProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    midiMapFromString (apvts.state.getProperty ("midiMap", {}).toString());

    for (int l = 0; l < 2; ++l)
    {
        const juce::String key = l == 0 ? "layerA" : "layerB";
        setLayerSound (l, apvts.state.getProperty (key, {}).toString(),
                       (int) apvts.state.getProperty (key + "Keytrack", -1));
    }
    presets->restoreCurrent (apvts.state.getProperty ("presetCode", "--").toString(),
                             apvts.state.getProperty ("presetName", "INIT").toString());
}

juce::AudioProcessorEditor* NexGenProcessor::createEditor()
{
    return new NexGenEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NexGenProcessor();
}
