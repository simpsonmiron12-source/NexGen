// NexGen Bank Compiler
// Packs a folder of sounds into NexGen.ngbank (lossless FLAC + index) so the bank is built into the plugin.
//
//   NexGenBankCompiler --in <bank folder> --out <NexGen.ngbank> [--meta <bank.json>] [--name "Bank name"] [--force]
//
// Layout of the bank folder (BankSource):
//   BankSource/A/<category folders>/...   -> Bank A      (folders named A, B, C ... are banks)
//   BankSource/B/<category folders>/...   -> Bank B
//   BankSource/banks.json                 -> display names for the banks (written by the builder)
// A bank folder's subfolders are its categories, kept as named ("BASS [15]" shows as "Bass";
// a nested "Accents" folder becomes "Brass Accents"). A BankSource without letter folders is one bank, A.
//
// Sounds that are in Bank/bank.json (matched by their path inside the bank, or by file name) keep the ID,
// name, root and tuning from there - that's what the factory presets point at. Anything else gets its
// root from the file name (C4, F#2, "(C#)") or pitch detection.
// Every sound gets the same clean-up: DC removal, silence trimmed (not loops), click-free fade, peak -1 dB.
// Re-runs are instant when nothing changed.
#include <juce_audio_formats/juce_audio_formats.h>
#include "../../Source/engine/BankFormat.h"
#include <map>
#include <set>

using namespace juce;

namespace
{
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    struct Sound
    {
        File file;
        String id, name, category, role, source, bank;
        int root = 60;
        float tune = 0.0f;
        bool keytrack = true;
        String rootFrom;
    };

    // ------------------------------------------------------------------ pitch detection (YIN)
    float yin (const float* x, int n, double sr, float& confidence)
    {
        const int tauMax = jmin ((int) (sr / 40.0), n / 2), tauMin = (int) (sr / 2000.0);
        std::vector<float> d ((size_t) tauMax + 1, 0.0f);
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0;
            for (int j = 0; j < n - tauMax; ++j) { const float v = x[j] - x[j + tau]; s += v * v; }
            d[(size_t) tau] = (float) s;
        }
        float running = 0;
        std::vector<float> cm ((size_t) tauMax + 1, 1.0f);
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            cm[(size_t) tau] = running > 0 ? d[(size_t) tau] * (float) tau / running : 1.0f;
        }
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cm[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
                const float a = cm[(size_t) tau - 1], b = cm[(size_t) tau], c = cm[(size_t) tau + 1];
                const float den = a - 2 * b + c;
                const float t = (float) tau + (std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f);
                confidence = 1.0f - b;
                return (float) (sr / t);
            }
        }
        confidence = 0;
        return 0;
    }

    // Median MIDI pitch of the first ~3 s. Returns <0 if no stable pitch.
    float detectPitch (const AudioBuffer<float>& buf, double sr, float& stability)
    {
        const int len = jmin (buf.getNumSamples(), (int) (sr * 3.0));
        std::vector<float> mono ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            float s = 0;
            for (int c = 0; c < buf.getNumChannels(); ++c) s += buf.getSample (c, i);
            mono[(size_t) i] = s / (float) buf.getNumChannels();
        }
        const int frame = sr > 60000 ? 4096 : 2048, hop = frame / 2;
        std::vector<float> pitches;
        for (int pos = 0; pos + frame < len; pos += hop)
        {
            double e = 0;
            for (int i = 0; i < frame; ++i) e += mono[(size_t) (pos + i)] * mono[(size_t) (pos + i)];
            if (std::sqrt (e / frame) < 0.0056) continue; // -45 dB
            float conf = 0;
            const float f = yin (mono.data() + pos, frame, sr, conf);
            if (f > 0) pitches.push_back (69.0f + 12.0f * std::log2 (f / 440.0f));
        }
        if (pitches.size() < 3) { stability = 0; return -1; }
        auto sorted = pitches;
        std::nth_element (sorted.begin(), sorted.begin() + (long) sorted.size() / 2, sorted.end());
        const float med = sorted[sorted.size() / 2];
        int near = 0;
        for (float p : pitches) if (std::abs (p - med) < 0.75f) ++near;
        stability = (float) near / (float) pitches.size();
        return med;
    }

    // ------------------------------------------------------------------ naming helpers
    int noteFromName (const String& pc)
    {
        for (int i = 0; i < 12; ++i)
            if (pc.equalsIgnoreCase (noteNames[i])) return i;
        if (pc.length() == 2 && (pc[1] == 's' || pc[1] == 'S'))
            return noteFromName (pc.substring (0, 1) + "#");
        return -1;
    }

    // "BELL_Lucky_C4" / "Bass Guitar (C#)" / "Violin Pizzicato (E)" -> root info
    bool rootFromFileName (const String& stem, int& midiOut, int& pitchClassOut)
    {
        midiOut = -1; pitchClassOut = -1;
        // _C4 / _Fs3 / _Gs1 at the end
        const auto lastUnderscore = stem.lastIndexOfChar ('_');
        if (lastUnderscore > 0)
        {
            const auto tail = stem.substring (lastUnderscore + 1);
            if (tail.length() >= 2 && tail.length() <= 4 && String ("ABCDEFG").containsChar (tail[0]))
            {
                const bool sharp = tail.length() > 2 && (tail[1] == 's' || tail[1] == '#');
                const auto octStr = tail.substring (sharp ? 2 : 1);
                if (octStr.containsOnly ("-0123456789") && octStr.isNotEmpty())
                {
                    const int pc = noteFromName (tail.substring (0, sharp ? 2 : 1).replace ("s", "#"));
                    if (pc >= 0) { midiOut = (octStr.getIntValue() + 1) * 12 + pc; return true; }
                }
            }
        }
        // "(C#)" anywhere
        const int open = stem.lastIndexOfChar ('('), close = stem.lastIndexOfChar (')');
        if (open >= 0 && (close == open + 2 || close == open + 3))
        {
            const int pc = noteFromName (stem.substring (open + 1, close));
            if (pc >= 0) { pitchClassOut = pc; return true; }
        }
        return false;
    }

    String titleCase (String s)
    {
        s = s.toLowerCase();
        String out;
        bool up = true;
        for (auto ch : s)
        {
            out += up ? CharacterFunctions::toUpperCase (ch) : ch;
            up = ch == ' ' || ch == '&' || ch == '-';
        }
        return out;
    }

    String cleanFolder (String f)
    {
        // Keep the folder's own name, just tidy it: "BASS [15]" -> "Bass", "SYNTH PAD [11]" -> "Synth Pad"
        f = f.upToFirstOccurrenceOf ("[", false, false).trim();
        return f == f.toUpperCase() || f == f.toLowerCase() ? titleCase (f) : f;
    }

    // ------------------------------------------------------------------ clean-up (same as the cleaned factory bank)
    void cleanAudio (AudioBuffer<float>& buf, double sr, bool isLoop, int& length)
    {
        const int ch = buf.getNumChannels();
        // DC offset
        for (int c = 0; c < ch; ++c)
        {
            double mean = 0;
            auto* d = buf.getWritePointer (c);
            for (int i = 0; i < length; ++i) mean += d[i];
            mean /= jmax (1, length);
            if (std::abs (mean) > 0.002)
                for (int i = 0; i < length; ++i) d[i] -= (float) mean;
        }
        auto frameAbs = [&] (int i) { float m = 0; for (int c = 0; c < ch; ++c) m = jmax (m, std::abs (buf.getSample (c, i))); return m; };

        if (! isLoop)
        {
            // silence at the start (> 3 ms under -60 dB), keep 1 ms
            const float t60 = Decibels::decibelsToGain (-60.0f);
            int first = 0;
            while (first < length && frameAbs (first) <= t60) ++first;
            if (first < length && first > (int) (0.003 * sr))
            {
                const int from = jmax (0, first - (int) (0.001 * sr));
                for (int c = 0; c < ch; ++c)
                    FloatVectorOperations::copy (buf.getWritePointer (c), buf.getReadPointer (c, from), length - from);
                length -= from;
            }
            // silent tail (> 250 ms under -80 dB), keep 20 ms
            const float t80 = Decibels::decibelsToGain (-80.0f);
            int last = length - 1;
            while (last > 0 && frameAbs (last) <= t80) --last;
            if ((double) (length - last) / sr > 0.25)
                length = jmin (length, last + (int) (0.02 * sr));
            // click-free ending
            const int n20 = jmin (length, (int) (0.02 * sr));
            double e = 0;
            for (int i = length - n20; i < length; ++i) for (int c = 0; c < ch; ++c) e += (double) buf.getSample (c, i) * buf.getSample (c, i);
            const float tailDb = (float) Decibels::gainToDecibels (std::sqrt (e / jmax (1, n20 * ch)), -200.0);
            if (tailDb > -60.0f)
            {
                const int n = jmin (length, (int) ((tailDb > -30.0f ? 0.05 : 0.01) * sr));
                for (int i = 0; i < n; ++i)
                {
                    const float gain = std::pow (1.0f - (float) i / (float) n, 2.0f);
                    for (int c = 0; c < ch; ++c) buf.setSample (c, length - n + i, buf.getSample (c, length - n + i) * gain);
                }
            }
        }
        // peak to -1 dBFS (brings quiet samples up, clipping ones down)
        float peak = 0;
        for (int c = 0; c < ch; ++c) peak = jmax (peak, buf.findMinMax (c, 0, length).getLength() > 0 ? jmax (std::abs (buf.findMinMax (c, 0, length).getStart()), std::abs (buf.findMinMax (c, 0, length).getEnd())) : 0.0f);
        if (peak > 1.0e-5f)
            buf.applyGain (0, length, Decibels::decibelsToGain (-1.0f) / peak);
    }

    bool sameChannels (const AudioBuffer<float>& b, int length)
    {
        if (b.getNumChannels() < 2) return false;
        for (int i = 0; i < length; ++i)
            if (std::abs (b.getSample (0, i) - b.getSample (1, i)) > 1.0e-4f) return false;
        return true;
    }

    String pathKey (String rel)
    {
        rel = rel.replaceCharacter ('\\', '/').toLowerCase();
        return rel.upToLastOccurrenceOf (".", false, false);
    }

    String categoryFromPrefix (const String& stem)
    {
        static const std::map<String, String> prefixes {
            { "BELL", "Bells" }, { "KEYS", "Keys" }, { "GTR", "Guitars" }, { "FLUTE", "Flutes" }, { "AMB", "Pads" },
            { "PAD", "Pads" }, { "FLRUN", "Flute Runs" }, { "FOLEY", "Perc & Foley" }, { "PERC", "Perc & Foley" },
            { "BASS", "Bass" }, { "BRASS", "Brass" }, { "BRASSFX", "Brass Accents" }, { "MALLET", "Mallets" },
            { "ORGAN", "Organs" }, { "PLUCK", "Plucks" }, { "STR", "Strings" }, { "STRFX", "String Phrases" },
            { "WIND", "Winds" }, { "WINDFX", "Wind Accents" }, { "GTRFX", "Guitar Accents" },
            { "FLUTEFX", "Flute Accents" }, { "ARP", "Arps" } };
        if (auto it = prefixes.find (stem.upToFirstOccurrenceOf ("_", false, false).toUpperCase()); it != prefixes.end())
            return it->second;
        return {};
    }

    String niceName (String stem)
    {
        // Remove [135bpm]-style tags
        while (stem.containsChar ('[') && stem.containsChar (']'))
            stem = stem.upToFirstOccurrenceOf ("[", false, false) + stem.fromFirstOccurrenceOf ("]", false, false);
        if (categoryFromPrefix (stem).isNotEmpty() && stem.containsChar ('_'))
        {
            // BELL_Lucky_C4 -> Lucky
            auto parts = StringArray::fromTokens (stem, "_", "");
            parts.remove (0);
            int midi, pc;
            if (parts.size() > 1 && rootFromFileName ("_" + parts[parts.size() - 1], midi, pc)) parts.remove (parts.size() - 1);
            String out;
            for (auto& p : parts)
            {
                // split CamelCase
                for (int i = 0; i < p.length(); ++i)
                {
                    if (i > 0 && CharacterFunctions::isUpperCase (p[i]) && CharacterFunctions::isLowerCase (p[i - 1])) out << ' ';
                    out << p[i];
                }
                out << ' ';
            }
            return out.trim();
        }
        auto parts = StringArray::fromTokens (stem, "-", "");
        for (auto& p : parts) p = p.trim();
        parts.removeEmptyStrings();
        if (parts.size() >= 3) parts.remove (0);                                     // "Jay Cactus - ..."
        for (int i = parts.size(); --i >= 0;)
            if (parts.size() > 1 && parts[i] == parts[i].toUpperCase() && parts[i].containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZ") && parts[i].length() > 2)
                parts.remove (i);                                                    // "ARP", "BRASS" tags
        return parts.joinIntoString (" ").trim();
    }

    String uniqueId (String base, std::map<String, int>& used)
    {
        base = base.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
        if (base.isEmpty()) base = "Sound";
        auto id = base;
        for (int n = 2; used.count (id) > 0; ++n) id = base + "_" + String (n);
        used[id] = 1;
        return id;
    }

    int64 newestInput (const Array<File>& files, const File& meta)
    {
        int64 t = meta.existsAsFile() ? meta.getLastModificationTime().toMilliseconds() : 0;
        for (auto& f : files) t = jmax (t, f.getLastModificationTime().toMilliseconds());
        return t;
    }
}

int main (int argc, char* argv[])
{
    StringArray args;
    for (int i = 1; i < argc; ++i) args.add (String::fromUTF8 (argv[i]));
    auto opt = [&] (const String& key) { const int i = args.indexOf (key); return i >= 0 && i + 1 < args.size() ? args[i + 1] : String(); };

    const File inDir (File::getCurrentWorkingDirectory().getChildFile (opt ("--in")));
    const File outFile (File::getCurrentWorkingDirectory().getChildFile (opt ("--out")));
    const File metaFile = opt ("--meta").isNotEmpty() ? File::getCurrentWorkingDirectory().getChildFile (opt ("--meta")) : File();
    const auto bankName = opt ("--name").isNotEmpty() ? opt ("--name") : String ("NexGen Factory");
    const bool force = args.contains ("--force");
    const bool noClean = args.contains ("--no-clean");

    if (opt ("--in").isEmpty() || opt ("--out").isEmpty())
    {
        std::printf ("usage: NexGenBankCompiler --in <bank folder> --out <NexGen.ngbank> [--meta bank.json] [--name name] [--force]\n");
        return 2;
    }
    if (! inDir.isDirectory())
    {
        std::printf ("[X] Bank folder not found: %s\n", inDir.getFullPathName().toRawUTF8());
        return 1;
    }

    // ---- banks: letter folders (A, B, C ...) are banks; otherwise the whole folder is bank A
    struct BankDef { String letter, name; File dir; int count = 0; };
    std::vector<BankDef> banks;
    {
        Array<File> dirs = inDir.findChildFiles (File::findDirectories, false);
        dirs.sort();
        for (auto& d : dirs)
        {
            const auto n = d.getFileName();
            if (n.length() == 1 && CharacterFunctions::isLetter (n[0]))
                banks.push_back ({ n.toUpperCase(), n.toUpperCase(), d });
        }
        if (banks.empty())
        {
            // No letter folders. If most top-level folders have category subfolders of their own, each of them
            // is a bank (e.g. BankSource/My Bank/Bells, BankSource/BoomBap/BASS); otherwise the whole folder is bank A.
            auto hasAudio = [] (const File& d, bool recursive)
            {
                for (const auto& e : RangedDirectoryIterator (d, recursive, "*.wav;*.wave;*.aif;*.aiff;*.flac", File::findFiles))
                { (void) e; return true; }
                return false;
            };
            Array<File> withAudio;
            int bankLike = 0;
            for (auto& d : dirs)
            {
                if (! hasAudio (d, true)) continue;
                withAudio.add (d);
                for (auto& sub : d.findChildFiles (File::findDirectories, false))
                    if (hasAudio (sub, true)) { ++bankLike; break; }
            }
            if (withAudio.size() > 1 && bankLike * 2 > withAudio.size() && ! hasAudio (inDir, false))
            {
                for (int i = 0; i < withAudio.size() && i < 26; ++i)
                    banks.push_back ({ String::charToString ((juce_wchar) ('A' + i)), withAudio[i].getFileName(), withAudio[i] });
            }
            else
                banks.push_back ({ "A", bankName, inDir });
        }
        // display names from banks.json { "A": "My Bank", "B": "BoomBap and dark shit" }
        const auto names = JSON::parse (inDir.getChildFile ("banks.json"));
        for (auto& b : banks)
        {
            if (names.hasProperty (Identifier (b.letter)))
                b.name = names.getProperty (Identifier (b.letter), b.letter).toString();
            else if (const auto src = b.dir.getChildFile (".source.txt"); b.dir != inDir && src.existsAsFile())
                b.name = src.loadFileAsString().trim().replaceCharacter ('\\', '/').trimCharactersAtEnd ("/").fromLastOccurrenceOf ("/", false, false);
        }
    }

    // ---- collect files
    struct Entry { File file; size_t bank; };
    std::vector<Entry> entries;
    Array<File> files;
    for (size_t bi = 0; bi < banks.size(); ++bi)
    {
        Array<File> found;
        for (const auto& entry : RangedDirectoryIterator (banks[bi].dir, true, "*.wav;*.wave;*.aif;*.aiff;*.flac", File::findFiles))
        {
            const auto f = entry.getFile();
            if (f.getFileName().startsWithChar ('.') || f.getFullPathName().contains ("__MACOSX")) continue;
            found.add (f);
        }
        found.sort();
        for (auto& f : found) { entries.push_back ({ f, bi }); files.add (f); }
    }
    if (files.isEmpty())
    {
        std::printf ("[X] No audio files (.wav/.aif/.flac) in %s\n", inDir.getFullPathName().toRawUTF8());
        return 1;
    }
    const auto banksJson = inDir.getChildFile ("banks.json");

    if (! force && outFile.existsAsFile()
        && outFile.getLastModificationTime().toMilliseconds() > jmax (newestInput (files, metaFile), banksJson.getLastModificationTime().toMilliseconds())
        && outFile.getLastModificationTime() > File::getSpecialLocation (File::currentExecutableFile).getLastModificationTime())
    {
        std::printf ("[OK] Bank is up to date: %s (%d sounds)\n", outFile.getFullPathName().toRawUTF8(), files.size());
        return 0;
    }

    // ---- metadata from bank.json (cleaned NexGen banks)
    std::map<String, var> meta, metaBySrc;
    std::vector<var> keepAlive;
    for (auto mf : { metaFile, inDir.getChildFile ("bank.json") })
        if (mf.existsAsFile())
        {
            keepAlive.push_back (JSON::parse (mf));
            const auto list = keepAlive.back().getProperty ("sounds", {});
            if (auto* arr = list.getArray())
                for (auto& s : *arr)
                {
                    meta[s.getProperty ("id", {}).toString()] = s;
                    if (s.hasProperty ("src"))
                        metaBySrc[pathKey (s.getProperty ("src", {}).toString())] = s;
                }
        }

    AudioFormatManager formats;
    formats.registerBasicFormats();
    FlacAudioFormat flac;

    std::printf ("NexGen Bank Compiler\n  in:  %s\n  out: %s\n  %d audio files\n\n",
                 inDir.getFullPathName().toRawUTF8(), outFile.getFullPathName().toRawUTF8(), files.size());

    std::map<String, int> usedIds;
    Array<var> index;
    MemoryOutputStream data;
    int ok = 0, failed = 0, fromMeta = 0, detected = 0;
    int64 rawBytes = 0;

    for (const auto& en : entries)
    {
        const auto& f = en.file;
        auto& bank = banks[en.bank];
        const auto bankRel = f.getRelativePathFrom (bank.dir).replaceCharacter ('\\', '/');
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (f));
        if (reader == nullptr || reader->lengthInSamples < 8)
        {
            std::printf ("  [!] skipped (can't read): %s\n", f.getFileName().toRawUTF8());
            ++failed;
            continue;
        }
        int channels = (int) jlimit (1u, 2u, reader->numChannels);
        int length = (int) reader->lengthInSamples;
        AudioBuffer<float> buf (channels, length);
        reader->read (&buf, 0, length, 0, true, channels > 1);
        rawBytes += f.getSize();

        Sound s;
        s.file = f;
        s.bank = bank.letter;
        const auto stem = f.getFileNameWithoutExtension();

        // Category = the folder(s) inside the bank, kept as named
        String folderCat;
        {
            auto folders = StringArray::fromTokens (bankRel, "/", "");
            folders.remove (folders.size() - 1);
            folders.removeString ("samples", true);
            if (folders.size() > 0)
            {
                folderCat = cleanFolder (folders[0]);
                for (int i = 1; i < folders.size(); ++i)
                {
                    auto sub = cleanFolder (folders[i]);
                    if (sub.equalsIgnoreCase ("accent")) sub = "Accents";
                    folderCat << " " << sub;
                }
            }
        }

        const var* found = nullptr;
        {
            // match the path inside the bank, dropping leading folders until it fits ("Pack/BASS [15]/x" -> "BASS [15]/x")
            auto key = pathKey (bankRel);
            while (found == nullptr)
            {
                if (auto it = metaBySrc.find (key); it != metaBySrc.end()) { found = &it->second; break; }
                if (! key.containsChar ('/')) break;
                key = key.fromFirstOccurrenceOf ("/", false, false);
            }
        }
        if (found == nullptr)
            if (auto it2 = meta.find (stem); it2 != meta.end()) found = &it2->second;
        if (found != nullptr)
        {
            const auto& m = *found;
            const auto canonical = m.getProperty ("id", stem).toString();
            s.id = uniqueId (canonical, usedIds);
            s.name = m.getProperty ("name", stem).toString();
            s.category = folderCat.isNotEmpty() ? folderCat : m.getProperty ("category", "Misc").toString();
            s.role = m.getProperty ("role", "instrument").toString();
            s.source = m.getProperty ("source", {}).toString();
            s.root = (int) m.getProperty ("root", 60);
            s.tune = (float) (double) m.getProperty ("tune", 0.0);
            s.keytrack = (bool) m.getProperty ("keytrack", true);
            s.rootFrom = "bank.json";
            ++fromMeta;
        }
        else
        {
            s.id = uniqueId (bank.letter + "_" + stem, usedIds);
            s.name = niceName (stem);
            if (s.name.isEmpty()) s.name = stem;

            const auto rel = bankRel;
            String cat = folderCat;
            if (cat.isEmpty()) cat = categoryFromPrefix (stem);
            if (cat.isEmpty())
            {
                // Loose files: guess from words in the name
                static const std::pair<const char*, const char*> words[] = {
                    { "808", "Bass" }, { "bass", "Bass" }, { "sub", "Bass" }, { "violin", "Strings" }, { "viola", "Strings" },
                    { "cello", "Strings" }, { "string", "Strings" }, { "pizz", "Strings" }, { "piano", "Keys" }, { "rhodes", "Keys" },
                    { "wurli", "Keys" }, { "keys", "Keys" }, { "organ", "Organs" }, { "bell", "Bells" }, { "flute", "Flutes" },
                    { "guitar", "Guitars" }, { "brass", "Brass" }, { "horn", "Brass" }, { "trumpet", "Brass" }, { "sax", "Winds" },
                    { "clarinet", "Winds" }, { "choir", "Choirs" }, { "vox", "Vocals" }, { "vocal", "Vocals" }, { "pad", "Pads" },
                    { "pluck", "Plucks" }, { "mallet", "Mallets" }, { "marimba", "Mallets" }, { "kick", "Drums" }, { "snare", "Drums" },
                    { "hat", "Drums" }, { "clap", "Drums" }, { "perc", "Perc & Foley" } };
                const auto lowerStem = stem.toLowerCase();
                for (auto& [w, c] : words)
                    if (lowerStem.contains (w)) { cat = c; break; }
            }
            if (cat.isEmpty()) cat = "Misc";
            s.category = cat.trim();

            const auto lower = rel.toLowerCase();
            auto has = [&lower] (std::initializer_list<const char*> words) { for (auto w : words) if (lower.contains (w)) return true; return false; };
            if (has ({ "loop", "arp", "bpm", "run", "phrase", "accent", "fx_", "fx/" }))   s.role = "phrase";
            else if (has ({ "perc", "foley", "drum", "kick", "snare", "hat", "clap" }))    s.role = "kit";
            else if (has ({ "pad", "amb", "drone" }))                                      s.role = "pad";
            else                                                                           s.role = "instrument";
            s.keytrack = s.role == "instrument" || s.role == "pad";
            s.source = "Bank folder";

            // Root note
            int nameMidi = -1, namePc = -1;
            rootFromFileName (stem, nameMidi, namePc);
            float stability = 0;
            const float pitch = detectPitch (buf, reader->sampleRate, stability);
            if (nameMidi >= 0)
            {
                s.root = nameMidi; s.rootFrom = "file name";
                if (pitch > 0 && stability > 0.6f && std::abs (pitch - (float) nameMidi) < 0.6f)
                    s.tune = -std::round ((pitch - (float) nameMidi) * 100.0f);
            }
            else if (namePc >= 0)
            {
                const float ref = pitch > 0 ? pitch : 48.0f;
                int best = namePc;
                for (int m = namePc; m < 128; m += 12)
                    if (std::abs ((float) m - ref) < std::abs ((float) best - ref)) best = m;
                s.root = best; s.rootFrom = "file name + detection";
            }
            else if (pitch > 0 && stability >= 0.6f && s.keytrack)
            {
                s.root = roundToInt (pitch);
                s.tune = -std::round ((pitch - (float) s.root) * 100.0f);
                s.rootFrom = "pitch detection";
                ++detected;
            }
            else
            {
                s.root = 60; s.rootFrom = s.keytrack ? "default C4 (check by ear)" : "plays as recorded";
            }
        }

        // ---- clean-up, then encode FLAC (lossless)
        {
            const auto lowerRel = bankRel.toLowerCase();
            const bool isLoop = lowerRel.contains ("bpm") || lowerRel.contains ("loop") || lowerRel.startsWith ("arp")
                                || s.id.startsWith ("ARP_");
            if (! noClean)
            {
                if (sameChannels (buf, length)) { buf.setSize (1, length, true); channels = 1; }
                cleanAudio (buf, reader->sampleRate, isLoop, length);
            }
        }
        ++bank.count;
        MemoryBlock encoded;
        {
            std::unique_ptr<OutputStream> os = std::make_unique<MemoryOutputStream> (encoded, false);
            const int bits = reader->bitsPerSample > 16 || reader->usesFloatingPointData ? 24 : 16;
            auto writer = flac.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (reader->sampleRate)
                                                                              .withNumChannels (channels)
                                                                              .withBitsPerSample (bits));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buf, 0, length))
            {
                std::printf ("  [!] skipped (can't encode): %s\n", f.getFileName().toRawUTF8());
                ++failed;
                continue;
            }
        }

        auto* o = new DynamicObject();
        o->setProperty ("id", s.id);
        o->setProperty ("name", s.name);
        o->setProperty ("category", s.category);
        o->setProperty ("role", s.role);
        o->setProperty ("root", s.root);
        o->setProperty ("tune", s.tune);
        o->setProperty ("keytrack", s.keytrack);
        o->setProperty ("source", s.source);
        o->setProperty ("bank", s.bank);
        o->setProperty ("rate", reader->sampleRate);
        o->setProperty ("frames", length);
        o->setProperty ("channels", channels);
        o->setProperty ("offset", (int64) data.getPosition());
        o->setProperty ("size", (int64) encoded.getSize());
        index.add (var (o));
        data.write (encoded.getData(), encoded.getSize());
        ++ok;

        if (s.rootFrom != "bank.json")
            std::printf ("  + %s %-32s %-16s %-4s (%s)\n", s.bank.toRawUTF8(), s.name.substring (0, 34).toRawUTF8(), s.category.substring (0, 16).toRawUTF8(),
                         (String (noteNames[s.root % 12]) + String (s.root / 12 - 1)).toRawUTF8(), s.rootFrom.toRawUTF8());
    }

    if (ok == 0)
    {
        std::printf ("[X] Nothing could be packed.\n");
        return 1;
    }

    auto* root = new DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("name", bankName);
    root->setProperty ("created", Time (newestInput (files, metaFile)).toISO8601 (true));   // date of the newest sound, so the same sounds give a byte-identical bank
    root->setProperty ("sounds", index);
    Array<var> bankList;
    for (auto& b : banks)
    {
        if (b.count == 0) continue;
        auto* bo = new DynamicObject();
        bo->setProperty ("letter", b.letter);
        bo->setProperty ("name", b.name);
        bo->setProperty ("count", b.count);
        bankList.add (var (bo));
    }
    root->setProperty ("banks", bankList);
    const auto json = JSON::toString (var (root), true);

    outFile.getParentDirectory().createDirectory();
    const auto tmp = outFile.getSiblingFile (outFile.getFileName() + ".tmp");
    tmp.deleteFile();
    {
        FileOutputStream out (tmp);
        if (! out.openedOk()) { std::printf ("[X] Can't write %s\n", tmp.getFullPathName().toRawUTF8()); return 1; }
        out.write (nexgen::bankformat::magic, 8);
        out.writeInt ((int) json.getNumBytesAsUTF8());
        out.write (json.toRawUTF8(), json.getNumBytesAsUTF8());
        out.write (data.getData(), data.getDataSize());
        out.flush();
        if (out.getStatus().failed()) { std::printf ("[X] Write failed\n"); return 1; }
    }
    if (! tmp.moveFileTo (outFile)) { std::printf ("[X] Couldn't replace %s (is a DAW using it?)\n", outFile.getFullPathName().toRawUTF8()); return 1; }

    for (auto& b : banks)
        if (b.count > 0)
            std::printf ("  Bank %s  %-34s %d sounds\n", b.letter.toRawUTF8(), b.name.substring (0, 34).toRawUTF8(), b.count);

    // ---- do the factory presets find their sounds in this bank?
    if (const auto presetDir = opt ("--presets"); presetDir.isNotEmpty())
    {
        int refs = 0, missing = 0;
        std::set<String> have;
        for (auto& v : index) have.insert (v.getProperty ("id", {}).toString());
        for (const auto& e : RangedDirectoryIterator (File::getCurrentWorkingDirectory().getChildFile (presetDir), true, "*.json"))
        {
            const auto pj = JSON::parse (e.getFile());
            const auto layers = pj.getProperty ("layers", {});
            for (int li = 0; li < layers.size(); ++li)
            {
                const auto id = layers[li].getProperty ("sound", {}).toString();
                if (id.isEmpty()) continue;
                ++refs;
                if (have.count (id) == 0)
                {
                    ++missing;
                    if (missing <= 12) std::printf ("  [!] preset %s needs a sound that isn't in this bank: %s\n", e.getFile().getFileName().toRawUTF8(), id.toRawUTF8());
                }
            }
        }
        if (refs > 0)
            std::printf (missing == 0 ? "  Presets: all %d preset sounds found\n" : "  Presets: %d of %d preset sounds missing (those presets will be silent)\n",
                         missing == 0 ? refs : missing, refs);
    }

    std::printf ("\n[OK] Bank compiled: %d sounds (%d from bank.json, %d new, %d pitch-detected), %d skipped\n",
                 ok, fromMeta, ok - fromMeta, detected, failed);
    std::printf ("     %s -> %.1f MB (lossless, was %.1f MB)\n", outFile.getFileName().toRawUTF8(),
                 (double) outFile.getSize() / 1048576.0, (double) rawBytes / 1048576.0);
    return 0;
}
