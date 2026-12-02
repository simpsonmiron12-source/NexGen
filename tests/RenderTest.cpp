// Offline test: loads NexGen, plays every factory preset, writes WAVs + a GUI screenshot,
// and reports level / NaN / clipping for each preset.
//   NexGenRenderTest <output folder>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    void addNote (juce::MidiBuffer& m, int note, int on, int off, float vel = 0.9f)
    {
        m.addEvent (juce::MidiMessage::noteOn (1, note, vel), on);
        m.addEvent (juce::MidiMessage::noteOff (1, note), off);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    const double sr = 48000.0;
    const int block = 512;
    auto proc = std::make_unique<NexGenProcessor>();
    proc->setPlayConfigDetails (0, 2, sr, block);
    proc->prepareToPlay (sr, block);

    std::printf ("bank: %s (%s) | presets: %d | license: %s\n", proc->bank->getStatus().toRawUTF8(),
                 proc->bank->getLocation().toRawUTF8(), proc->presets->size(), proc->license.describe().toRawUTF8());
    int failures = 0;

    for (int i = 0; i < proc->presets->size(); ++i)
    {
        proc->presets->load (i);
        const auto* info = proc->presets->get (i);
        const bool bass = info->category == "Bass";
        const bool phrase = info->category == "Arps" || info->category == "Flute Runs";

        const int total = (int) (sr * (phrase ? 7.5 : 4.0));
        juce::MidiBuffer midi;
        if (bass)
        {
            // Overlapping notes = 808 slide in legato mode
            addNote (midi, 36, 0, (int) (sr * 0.9));
            addNote (midi, 43, (int) (sr * 0.6), (int) (sr * 1.4));
            addNote (midi, 39, (int) (sr * 1.6), (int) (sr * 2.4));
        }
        else if (phrase)
            addNote (midi, 60, 0, (int) (sr * 7.0));
        else
            for (int n : { 60, 63, 67 })
                addNote (midi, n, 0, (int) (sr * 1.6));

        juce::AudioBuffer<float> out (2, total);
        juce::AudioBuffer<float> buf (2, block);
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            juce::MidiBuffer chunk;
            for (const auto m : midi)
                if (m.samplePosition >= pos && m.samplePosition < pos + n)
                    chunk.addEvent (m.getMessage(), m.samplePosition - pos);
            buf.setSize (2, n, false, false, true);
            proc->processBlock (buf, chunk);
            for (int c = 0; c < 2; ++c)
                out.copyFrom (c, pos, buf, c, 0, n);
        }

        float peak = 0.0f; double sumSq = 0.0; bool nan = false;
        for (int c = 0; c < 2; ++c)
        {
            const float* d = out.getReadPointer (c);
            for (int s = 0; s < total; ++s)
            {
                if (! std::isfinite (d[s])) nan = true;
                peak = juce::jmax (peak, std::abs (d[s]));
                sumSq += d[s] * d[s];
            }
        }
        const float rmsDb = juce::Decibels::gainToDecibels ((float) std::sqrt (sumSq / (2.0 * total)), -120.0f);
        const float peakDb = juce::Decibels::gainToDecibels (peak, -120.0f);
        const bool bad = nan || peak < 0.001f || peak > 1.5f;
        failures += bad ? 1 : 0;
        std::printf ("%s %-20s A=%-28s B=%-26s peak %6.1f dB  rms %6.1f dB %s\n",
                     info->code().toRawUTF8(), info->name.toRawUTF8(),
                     proc->getLayerSoundId (0).toRawUTF8(), proc->getLayerSoundId (1).toRawUTF8(),
                     peakDb, rmsDb, nan ? "NaN!" : (bad ? "<-- CHECK" : "ok"));

        juce::WavAudioFormat wav;
        const auto file = outDir.getChildFile (info->code() + " " + info->name + ".wav");
        file.deleteFile();
        if (auto stream = file.createOutputStream())
        {
            std::unique_ptr<juce::OutputStream> os (stream.release());
            if (auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions()
                                                         .withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
                writer->writeFromAudioSampleBuffer (out, 0, total);
        }

        proc->releaseResources();
        proc->prepareToPlay (sr, block); // clear tails between presets
    }

    // ---------------------------------------------------------------- phase 2 engine checks
    {
        auto setP = [&] (const juce::String& id, float realValue)
        {
            if (auto* p = proc->apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        };
        // NoteFX unit checks
        {
            nexgen::NoteFX nf;
            nf.prepare (sr);
            nexgen::NoteFX::Settings st;
            st.chordType = 3; // Min 7
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 10);
            nf.process (m, block, st, 120.0, 0.0, false);
            int ons = 0; for (const auto e : m) if (e.getMessage().isNoteOn()) ++ons;
            std::printf ("chord Min 7: %d notes %s\n", ons, ons == 4 ? "ok" : "FAIL");
            if (ons != 4) ++failures;

            nexgen::NoteFX nf2;
            nf2.prepare (sr);
            nexgen::NoteFX::Settings ar;
            ar.arpOn = true; ar.stepBeats = 0.25; ar.gate = 0.5f;
            int arpOns = 0, arpOffs = 0, first = -1, second = -1, total = 0;
            for (int b = 0; b < (int) (sr / block); ++b)   // 1 second at 120 bpm, 1/16 = 8 steps
            {
                juce::MidiBuffer mm;
                if (b == 0) for (int n : { 60, 63, 67 }) mm.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
                nf2.process (mm, block, ar, 120.0, 0.0, false);
                for (const auto e : mm)
                {
                    if (e.getMessage().isNoteOn()) { ++arpOns; if (first < 0) first = total + e.samplePosition; else if (second < 0) second = total + e.samplePosition; }
                    if (e.getMessage().isNoteOff()) ++arpOffs;
                }
                total += block;
            }
            const int expectGap = (int) (sr * 0.125);
            const bool okArp = arpOns >= 8 && arpOns <= 9 && std::abs ((second - first) - expectGap) < 4 && arpOffs >= arpOns - 1;
            std::printf ("arp 1/16 @120: %d notes, %d offs, step %d samples (want %d) %s\n", arpOns, arpOffs, second - first, expectGap, okArp ? "ok" : "FAIL");
            if (! okArp) ++failures;

            nexgen::NoteFX nf3;
            nf3.prepare (sr);
            nexgen::NoteFX::Settings sm; sm.chordType = 1; sm.strumMs = 50.0f;
            std::vector<int> times; int t0 = 0;
            for (int b = 0; b < 20; ++b)
            {
                juce::MidiBuffer mm;
                if (b == 0) mm.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                nf3.process (mm, block, sm, 120.0, 0.0, false);
                for (const auto e : mm) if (e.getMessage().isNoteOn()) times.push_back (t0 + e.samplePosition);
                t0 += block;
            }
            const bool okStrum = times.size() == 3 && std::abs (times[1] - times[0] - 2400) < 2 && std::abs (times[2] - times[1] - 2400) < 2;
            std::printf ("strum 50 ms: %d notes at %d/%d/%d %s\n", (int) times.size(), times.size() > 0 ? times[0] : -1,
                         times.size() > 1 ? times[1] : -1, times.size() > 2 ? times[2] : -1, okStrum ? "ok" : "FAIL");
            if (! okStrum) ++failures;
        }

        struct Feature { const char* name; std::vector<std::pair<juce::String, float>> set; };
        const std::vector<Feature> features = {
            { "reverse A",          { { "aReverse", 1 } } },
            { "loop A (5 s hold)",  { { "aLoop", 1 }, { "aDecay", 8000 }, { "aSustain", 1 } } },
            { "pitch env -12 st",   { { "pEnvAmt", -12 }, { "pEnvTime", 300 } } },
            { "LFO1 -> pitch",      { { "mod1Src", 1 }, { "mod1Dst", 0 }, { "mod1Amt", 0.3f }, { "lfo1Rate", 6 } } },
            { "LFO2 S&H -> cutoff", { { "fCutoff", 2000 }, { "mod2Src", 2 }, { "mod2Dst", 1 }, { "mod2Amt", 0.8f }, { "lfo2Shape", 4 }, { "lfo2Sync", 1 } } },
            { "vel split",          { { "layerMode", 1 }, { "bOn", 1 } } },
            { "alternate",          { { "layerMode", 3 }, { "bOn", 1 } } },
            { "chord Min 9 + strum",{ { "chordType", 5 }, { "chordStrum", 60 } } },
            { "arp up/down 1/16",   { { "arpOn", 1 }, { "arpMode", 2 }, { "arpOct", 2 } } },
            { "tape + vinyl",       { { "wobble", 0.8f }, { "vinyl", 0.7f } } },
            { "bitcrush",           { { "crush", 0.7f } } },
            { "width 0 (mono)",     { { "width", 0 } } },
            { "pump 1/4",           { { "pumpDepth", 0.8f } } },
            { "gate trance",        { { "gateDepth", 1 }, { "gatePat", 1 } } },
            { "unison 7 voices",    { { "uniVoices", 7 }, { "uniDetune", 25 }, { "uniSpread", 1 } } },
            { "unison legato 808",  { { "uniVoices", 3 }, { "playMode", 2 }, { "glide", 150 } } },
            { "LP 24 + drive",      { { "fType", 3 }, { "fCutoff", 1200 }, { "fReso", 0.6f }, { "fDrive", 0.7f } } },
            { "notch",              { { "fType", 4 }, { "fCutoff", 1500 }, { "fReso", 0.3f } } },
            { "step seq -> cutoff", { { "fCutoff", 1500 }, { "mod1Src", 10 }, { "mod1Dst", 1 }, { "mod1Amt", 0.8f } } },
            { "mod env -> pitch",   { { "mod1Src", 9 }, { "mod1Dst", 0 }, { "mod1Amt", 0.5f }, { "meDecay", 200 } } },
            { "random -> start",    { { "mod1Src", 7 }, { "mod1Dst", 8 }, { "mod1Amt", 0.6f } } },
            { "EQ + glue comp",     { { "eqLow", 6 }, { "eqMid", -4 }, { "eqHigh", 5 }, { "comp", 0.8f } } },
        };
        for (const auto& f : features)
        {
            proc->presets->load (0);
            for (auto& [id, v] : f.set) setP (id, v);
            proc->releaseResources();
            proc->prepareToPlay (sr, block);
            const int total = (int) (sr * 5.0);
            juce::AudioBuffer<float> out (2, total), buf (2, block);
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = juce::jmin (block, total - pos);
                juce::MidiBuffer chunk;
                for (int k = 0; k < 6; ++k)   // a few notes so splits/alternate get exercised
                {
                    const int on = (int) (sr * 0.7 * k), off = on + (int) (sr * (juce::String (f.name).startsWith ("loop") ? 4.5 : 0.5));
                    if (on >= pos && on < pos + n) chunk.addEvent (juce::MidiMessage::noteOn (1, 48 + k * 5, (juce::uint8) (40 + k * 17)), on - pos);
                    if (off >= pos && off < pos + n) chunk.addEvent (juce::MidiMessage::noteOff (1, 48 + k * 5), off - pos);
                }
                buf.setSize (2, n, false, false, true);
                proc->processBlock (buf, chunk);
                for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, buf, ch, 0, n);
            }
            bool nan = false;
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < total; ++i) if (! std::isfinite (out.getSample (ch, i))) nan = true;
            const float pk = out.getMagnitude (0, total);
            const float late = out.getRMSLevel (0, (int) (sr * 3.6), (int) (sr * 0.8));
            const bool ok = ! nan && pk > 0.01f && pk < 1.5f;
            std::printf ("  %-22s peak %6.1f dB  rms(3.6-4.4s) %6.1f dB %s\n", f.name, juce::Decibels::gainToDecibels (pk), juce::Decibels::gainToDecibels (late), ok ? "ok" : "FAIL");
            if (! ok) ++failures;
        }
        proc->presets->load (0);

        // MIDI learn: learn the cutoff, send CC 74 = 0, the cutoff must go to its minimum
        {
            proc->startMidiLearn ("fCutoff");
            juce::AudioBuffer<float> b (2, block);
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (1, 74, 0), 0);
            proc->processBlock (b, m);
            const float cut = proc->apvts.getRawParameterValue ("fCutoff")->load();
            const bool okLearn = proc->getMidiCC ("fCutoff") == 74 && cut < 25.0f && proc->getLearningParam().isEmpty();
            // the mapping survives save/restore
            juce::MemoryBlock state;
            proc->getStateInformation (state);
            proc->clearMidiLearn ("fCutoff");
            proc->setStateInformation (state.getData(), (int) state.getSize());
            const bool okRestore = proc->getMidiCC ("fCutoff") == 74;
            std::printf ("MIDI learn: CC %d -> cutoff %.0f Hz, restored %s %s\n", proc->getMidiCC ("fCutoff"), cut, okRestore ? "yes" : "no", okLearn && okRestore ? "ok" : "FAIL");
            if (! (okLearn && okRestore)) ++failures;
            proc->clearMidiLearn ("fCutoff");
            proc->presets->load (0);
        }
    }

    // ---------------------------------------------------------------- bank U (drag & drop folder)
    {
        const auto userDir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                 .getChildFile ("OCR Audio").getChildFile ("NexGen").getChildFile ("User Samples").getChildFile ("Test Drops");
        userDir.createDirectory();
        // a 1 s 220 Hz tone named with its note
        juce::AudioBuffer<float> tone (1, (int) sr);
        for (int i = 0; i < tone.getNumSamples(); ++i) tone.setSample (0, i, 0.5f * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / sr));
        {
            juce::WavAudioFormat wavFmt;
            std::unique_ptr<juce::OutputStream> os (userDir.getChildFile ("My Tone A3.wav").createOutputStream().release());
            if (auto w = wavFmt.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (16)))
                w->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
        }
        proc->reloadBank();
        const auto* u = proc->bank->findSound ("U_Test_Drops_My_Tone_A3");
        const bool okU = u != nullptr && u->rootNote == 57 && u->category == "Test Drops" && proc->bank->getOrLoad (u->id) != nullptr;
        std::printf ("bank U drop: %s (root %d, status %s) %s\n", u ? u->name.toRawUTF8() : "missing", u ? u->rootNote : -1,
                     proc->bank->getStatus().toRawUTF8(), okU ? "ok" : "FAIL");
        if (! okU) ++failures;
        userDir.getParentDirectory().deleteRecursively();
        proc->reloadBank();
        proc->presets->load (0);
    }

    // GUI screenshot
    proc->presets->load (0);
    if (std::unique_ptr<juce::AudioProcessorEditor> ed { proc->createEditor() })
    {
        ed->setSize (NexGenEditor::baseW, NexGenEditor::baseH);
        // let timers/tick-driven text settle by calling the message loop briefly
        // play a held chord while the UI runs, so meters, LCD bars and playheads are live in the shot
        {
            juce::AudioBuffer<float> buf (2, 512);
            for (int i = 0; i < 24; ++i)
            {
                juce::MidiBuffer midi;
                if (i == 0) for (int n : { 48, 55, 60, 63 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 110), 0);
                for (int k = 0; k < 4; ++k) { buf.clear(); proc->processBlock (buf, midi); midi.clear(); }
                juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            }
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
        juce::PNGImageFormat png;
        const auto f = outDir.getChildFile ("NexGen_GUI.png");
        f.deleteFile();
        if (auto os = f.createOutputStream())
            png.writeImageToStream (img, *os);
        std::printf ("GUI screenshot: %s\n", f.getFullPathName().toRawUTF8());
        if (auto* ne = dynamic_cast<NexGenEditor*> (ed.get()))
        {
            for (int pg = 1; pg < 5; ++pg)
            {
                if (pg == 2)   // show a voiced chord on the chord display
                    if (auto* cp = proc->apvts.getParameter ("chordType")) cp->setValueNotifyingHost (cp->convertTo0to1 (5.0f));
                ne->showPage (pg);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                auto pimg = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
                const auto pf = outDir.getChildFile ("NexGen_GUI_page" + juce::String (pg) + ".png");
                pf.deleteFile();
                if (auto os = pf.createOutputStream()) png.writeImageToStream (pimg, *os);
            }
            ne->showPage (0);

            // browser: sounds tab, searching "bell"
            ne->toggleBrowser (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            {
                auto bimg = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
                const auto bf = outDir.getChildFile ("NexGen_GUI_browser.png");
                bf.deleteFile();
                if (auto os = bf.createOutputStream()) png.writeImageToStream (bimg, *os);
            }
            ne->toggleBrowser (false);

            // BANK panel: install a bank file and check NexGen now loads it from the installed place
            {
                const auto installed = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                           .getChildFile ("OCR Audio/NexGen/NexGen.ngbank");
                installed.deleteFile();
                const auto src = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("NexGen.ngbank");
                const auto copyOfSrc = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("NexGen-SoundBank-test.ngbank");
                src.copyFileTo (copyOfSrc);
                ne->toggleBankPanel (true);
                ne->bankPanel->startInstall (copyOfSrc);
                for (int i = 0; i < 600 && ne->bankPanel->isInstalling(); ++i)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
                const bool okInstall = installed.existsAsFile() && proc->bank->getLoadedFile() == installed && proc->bank->isReady()
                                       && installed.getSize() == src.getSize();
                std::printf ("bank install: %s -> loaded from %s (%d sounds) %s\n", copyOfSrc.getFileName().toRawUTF8(),
                             proc->bank->getLoadedFile().getFullPathName().toRawUTF8(), proc->bank->getNumSounds(), okInstall ? "ok" : "FAIL");
                if (! okInstall) ++failures;
                // a file that isn't a bank is refused
                const auto bogus = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("not-a-bank.ngbank");
                bogus.replaceWithText ("hello");
                ne->bankPanel->startInstall (bogus);
                const bool okRefuse = ! ne->bankPanel->isInstalling() && proc->bank->getLoadedFile() == installed;
                std::printf ("bank install refuses a non-bank file: %s\n", okRefuse ? "ok" : "FAIL");
                if (! okRefuse) ++failures;
                juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                auto kimg = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
                const auto kf = outDir.getChildFile ("NexGen_GUI_bank.png");
                kf.deleteFile();
                if (auto os = kf.createOutputStream()) png.writeImageToStream (kimg, *os);
                ne->toggleBankPanel (false);
                bogus.deleteFile();
                copyOfSrc.deleteFile();
                proc->bank->releaseFile();
                installed.deleteFile();
                proc->reloadBank();
            }
        }

        // Paint cost: a full repaint at 2x, and the small repaint the 30 Hz waveform/meters cause
        auto timePaint = [&] (juce::Rectangle<int> clip, float scale, int runs)
        {
            juce::Image target (juce::Image::RGB, juce::roundToInt (ed->getWidth() * scale), juce::roundToInt (ed->getHeight() * scale), true);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < runs; ++i)
            {
                juce::Graphics tg (target);
                tg.addTransform (juce::AffineTransform::scale (scale));
                tg.reduceClipRegion (clip);
                ed->paintEntireComponent (tg, false);
            }
            return (juce::Time::getMillisecondCounterHiRes() - t0) / runs;
        };
        timePaint (ed->getLocalBounds(), 2.0f, 1);   // builds the chassis cache
        std::printf ("paint: full 2x %.1f ms, waveform area 2x %.2f ms, meter area 2x %.2f ms\n",
                     timePaint (ed->getLocalBounds(), 2.0f, 5),
                     timePaint ({ 552, 72, 508, 176 }, 2.0f, 30),
                     timePaint ({ 1068, 72, 116, 176 }, 2.0f, 30));

        // Per-component cost (component alone, no parent), slowest first
        std::vector<std::pair<double, juce::String>> costs;
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
        {
            for (auto* ch : c.getChildren())
            {
                if (! ch->isVisible() || ch->getWidth() <= 0) continue;
                juce::Image target (juce::Image::ARGB, ch->getWidth() * 2, ch->getHeight() * 2, true);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < 5; ++i)
                {
                    juce::Graphics tg (target);
                    tg.addTransform (juce::AffineTransform::scale (2.0f));
                    ch->paintEntireComponent (tg, false);
                }
                costs.push_back ({ (juce::Time::getMillisecondCounterHiRes() - t0) / 5.0,
                                   juce::String (typeid (*ch).name()) + " " + ch->getName() + " " + ch->getBounds().toString() });
                if (ch->getNumChildComponents() > 0 && ch->getParentComponent() == ed.get()) walk (*ch);
            }
        };
        walk (*ed);
        std::sort (costs.begin(), costs.end(), [] (auto& a, auto& b) { return a.first > b.first; });
        for (size_t i = 0; i < juce::jmin ((size_t) 12, costs.size()); ++i)
            std::printf ("  %6.2f ms  %s\n", costs[i].first, costs[i].second.toRawUTF8());
    }

    std::printf ("failures: %d\n", failures);
    return failures == 0 ? 0 : 1;
}
