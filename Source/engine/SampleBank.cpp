#include "SampleBank.h"
#include "BankFormat.h"
#include "../Paths.h"

namespace nexgen
{
SampleBank::SampleBank()
{
    formats.registerBasicFormats();
    reload();
}

juce::Array<juce::File> SampleBank::candidateBankFiles()
{
    juce::Array<juce::File> out;
    // The plugin binary: <bundle>/Contents/<arch>/NexGen(.vst3/.so) or <app>/Contents/MacOS/NexGen or <dir>/NexGen.exe
    // A bank you installed (BANK > Install) wins over one built into the plugin
    out.add (paths::userBankDir().getChildFile (bankformat::fileName));
    out.add (paths::sharedBankDir().getChildFile (bankformat::fileName));
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto dir = exe.getParentDirectory();
    out.add (dir.getParentDirectory().getChildFile ("Resources").getChildFile (bankformat::fileName)); // bundles
    out.add (dir.getChildFile (bankformat::fileName));                                                // next to the .exe
    out.add (dir.getChildFile ("Resources").getChildFile (bankformat::fileName));
    out.add (paths::dataRoot().getChildFile (bankformat::fileName));
    return out;
}

bool SampleBank::reload()
{
    const juce::ScopedLock sl (cacheLock);
    sounds.clear();
    idToIndex.clear();
    categories.clear();
    banks.clear();
    cache.clear();
    packed.reset();
    loadedFile = juce::File();
    status = {};

    banksMeta = juce::var();
    numUser = 0;
    bool ok = false;
    for (const auto& f : candidateBankFiles())
        if (f.existsAsFile() && loadPacked (f)) { ok = true; loadedFile = f; break; }
    if (ok)
    {
        numUser = scanUserSamples();
        finishLoading (banksMeta);
        status = juce::String ((int) sounds.size() - numUser) + " SOUNDS" + (numUser > 0 ? " + " + juce::String (numUser) + " USER" : juce::String());
        return true;
    }

    if (loadFolder (paths::bankIndex(), paths::samplesDir()))
        return true;

    status = "NO SOUND BANK FOUND";
    location = {};
    return false;
}

void SampleBank::addSound (const juce::var& s)
{
    SoundInfo info;
    info.id        = s.getProperty ("id", {}).toString();
    info.name      = s.getProperty ("name", info.id).toString();
    info.category  = s.getProperty ("category", "Misc").toString();
    info.role      = s.getProperty ("role", "instrument").toString();
    info.source    = s.getProperty ("source", {}).toString();
    info.rootNote  = (int) s.getProperty ("root", 60);
    info.tuneCents = (float) (double) s.getProperty ("tune", 0.0);
    info.keytrack  = (bool) s.getProperty ("keytrack", true);
    info.bank      = s.getProperty ("bank", "A").toString().toUpperCase();
    info.offset    = (juce::int64) s.getProperty ("offset", 0);
    info.size      = (juce::int64) s.getProperty ("size", 0);
    if (info.id.isEmpty() || idToIndex.count (info.id) > 0)
        return;

    idToIndex[info.id] = (int) sounds.size();
    sounds.push_back (info);
}

void SampleBank::finishLoading (const juce::var& banksJson)
{
    // Order: bank letter, then categories in the order the bank has them, then names in natural order (2 before 10)
    std::map<juce::String, int> catOrder;
    for (auto& snd : sounds)
        if (catOrder.count (snd.bank + "|" + snd.category) == 0)
            catOrder[snd.bank + "|" + snd.category] = (int) catOrder.size();
    std::stable_sort (sounds.begin(), sounds.end(), [&] (const SoundInfo& a, const SoundInfo& b)
    {
        if (a.bank != b.bank) return (a.bank == "U" ? "~" : a.bank) < (b.bank == "U" ? "~" : b.bank);
        const int ca = catOrder[a.bank + "|" + a.category], cb = catOrder[b.bank + "|" + b.category];
        if (ca != cb) return ca < cb;
        return a.name.compareNatural (b.name) < 0;
    });
    idToIndex.clear();
    categories.clear();
    banks.clear();
    for (int i = 0; i < (int) sounds.size(); ++i)
    {
        const auto& snd = sounds[(size_t) i];
        idToIndex[snd.id] = i;
        categories.addIfNotAlreadyThere (snd.category);
        if (banks.empty() || banks.back().letter != snd.bank)
            banks.push_back ({ snd.bank, "Bank " + snd.bank, 0 });
        ++banks.back().count;
    }
    for (auto& mine : banks)
        if (mine.letter == "U") mine.name = "User (drag & drop)";
    if (auto* arr = banksJson.getArray())
        for (auto& b : *arr)
            for (auto& mine : banks)
                if (mine.letter == b.getProperty ("letter", {}).toString())
                    mine.name = b.getProperty ("name", mine.name).toString();
}

juce::StringArray SampleBank::getCategories (const juce::String& bankLetter) const
{
    juce::StringArray out;
    for (auto& snd : sounds)
        if (snd.bank == bankLetter)
            out.addIfNotAlreadyThere (snd.category);
    return out;
}

juce::String SampleBank::getBankName (const juce::String& letter) const
{
    for (auto& b : banks)
        if (b.letter == letter) return b.name;
    return "Bank " + letter;
}

bool SampleBank::loadPacked (const juce::File& f)
{
    auto mm = std::make_unique<juce::MemoryMappedFile> (f, juce::MemoryMappedFile::readOnly);
    if (mm->getData() == nullptr || mm->getSize() < (size_t) bankformat::headerSize)
        return false;

    const auto* bytes = static_cast<const char*> (mm->getData());
    if (std::memcmp (bytes, bankformat::magic, 8) != 0)
        return false;

    const auto indexLen = (juce::int64) juce::ByteOrder::littleEndianInt (bytes + 8);
    if (indexLen <= 0 || (size_t) (bankformat::headerSize + indexLen) > mm->getSize())
        return false;

    const auto json = juce::JSON::parse (juce::String::fromUTF8 (bytes + bankformat::headerSize, (int) indexLen));
    const auto list = json.getProperty ("sounds", {});
    const auto* arr = list.getArray();
    if (arr == nullptr)
        return false;

    dataStart = bankformat::headerSize + indexLen;
    for (const auto& s : *arr)
        addSound (s);
    banksMeta = json.getProperty ("banks", {});

    // Drop entries that point outside the file (truncated download etc.)
    for (auto& s : sounds)
        if ((size_t) (dataStart + s.offset + s.size) > mm->getSize())
            s.size = 0;

    packed = std::move (mm);
    bankName = json.getProperty ("name", "NexGen").toString();
    location = f.getFullPathName();
    status = juce::String (sounds.size()) + " SOUNDS";
    return ! sounds.empty();
}

bool SampleBank::loadFolder (const juce::File& indexFile, const juce::File& samplesDir)
{
    if (! indexFile.existsAsFile())
        return false;
    const auto json = juce::JSON::parse (indexFile);
    const auto list = json.getProperty ("sounds", {});
    const auto* arr = list.getArray();
    if (arr == nullptr)
        return false;
    for (const auto& s : *arr)
        addSound (s);
    numUser = scanUserSamples();
    finishLoading (json.getProperty ("banks", {}));
    samplesFolder = samplesDir;
    bankName = "NexGen (folder)";
    location = samplesDir.getFullPathName();
    status = juce::String (sounds.size()) + " SOUNDS";
    return ! sounds.empty();
}

const SoundInfo* SampleBank::getSound (int index) const
{
    return juce::isPositiveAndBelow (index, (int) sounds.size()) ? &sounds[(size_t) index] : nullptr;
}

int SampleBank::indexOf (const juce::String& id) const
{
    const auto it = idToIndex.find (id);
    return it != idToIndex.end() ? it->second : -1;
}

const SoundInfo* SampleBank::findSound (const juce::String& id) const
{
    return getSound (indexOf (id));
}

std::shared_ptr<const LoadedSample> SampleBank::getOrLoad (const juce::String& id)
{
    const juce::ScopedLock sl (cacheLock);

    if (auto it = cache.find (id); it != cache.end())
        return it->second;

    const auto* info = findSound (id);
    if (info == nullptr)
        return {};

    std::unique_ptr<juce::AudioFormatReader> reader;
    if (info->file != juce::File())
    {
        reader.reset (formats.createReaderFor (info->file));
    }
    else if (packed != nullptr)
    {
        if (info->size <= 0)
            return {};
        const auto* base = static_cast<const char*> (packed->getData()) + dataStart + info->offset;
        juce::FlacAudioFormat flac;
        reader.reset (flac.createReaderFor (new juce::MemoryInputStream (base, (size_t) info->size, false), true));
    }
    else
    {
        reader.reset (formats.createReaderFor (samplesFolder.getChildFile (id + ".wav")));
    }

    if (reader == nullptr || reader->lengthInSamples <= 0)
        return {};

    auto loaded = std::make_shared<LoadedSample>();
    const int channels = (int) juce::jlimit (1u, 2u, reader->numChannels);
    const int length   = (int) reader->lengthInSamples;
    loaded->buffer.setSize (channels, length);
    reader->read (&loaded->buffer, 0, length, 0, true, channels > 1);
    loaded->sampleRate = reader->sampleRate;

    std::shared_ptr<const LoadedSample> result = loaded;
    cache[id] = result;
    return result;
}
}

namespace nexgen
{
juce::String SampleBank::resolve (const juce::String& id) const
{
    if (id.isEmpty() || idToIndex.count (id) > 0) return id;
    auto squash = [] (const juce::String& t) { return t.toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789"); };
    for (auto& s : sounds)
        if (s.id.equalsIgnoreCase (id) || s.id.endsWithIgnoreCase ("_" + id)) return s.id;

    // "BELL_Lucky_C4" -> "lucky"; "AMB_DeathNote_Fs3" -> "deathnote"
    auto tokens = juce::StringArray::fromTokens (id, "_", "");
    if (tokens.size() >= 2 && tokens[0] == tokens[0].toUpperCase()) tokens.remove (0);
    if (tokens.size() >= 2 && tokens[tokens.size() - 1].length() <= 3
        && juce::String ("ABCDEFG").containsChar (tokens[tokens.size() - 1][0]))
        tokens.remove (tokens.size() - 1);
    const auto want = squash (tokens.joinIntoString (""));
    if (want.isEmpty()) return id;
    for (auto& s : sounds)
        if (squash (s.name) == want) return s.id;
    for (auto& s : sounds)
        if (squash (s.id).contains (want)) return s.id;
    return id;
}
}

namespace nexgen
{
bool SampleBank::isAudioFile (const juce::File& f)
{
    return f.hasFileExtension ("wav;wave;aif;aiff;flac") && ! f.getFileName().startsWithChar ('.');
}

// Bank U: whatever has been dropped onto the plugin (or put in <AppData>/OCR Audio/NexGen/User Samples).
// Subfolders become categories; a note in the file name (C4, F#2, "(C#)") sets the root, otherwise C4.
int SampleBank::scanUserSamples()
{
    const auto dir = paths::userSamplesDir();
    if (! dir.isDirectory()) return 0;
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    int added = 0;
    juce::Array<juce::File> files;
    for (const auto& e : juce::RangedDirectoryIterator (dir, true, "*", juce::File::findFiles))
        if (isAudioFile (e.getFile())) files.add (e.getFile());
    files.sort();
    for (const auto& f : files)
    {
        SoundInfo info;
        const auto rel = f.getRelativePathFrom (dir).replaceCharacter ('\\', '/');
        info.id = "U_" + rel.upToLastOccurrenceOf (".", false, false).replaceCharacter (' ', '_').retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-/").replaceCharacter ('/', '_');
        if (idToIndex.count (info.id) > 0) continue;
        info.name = f.getFileNameWithoutExtension().replaceCharacter ('_', ' ').trim();
        info.category = rel.containsChar ('/') ? rel.upToFirstOccurrenceOf ("/", false, false) : juce::String ("Dropped");
        info.bank = "U";
        info.source = "User";
        info.file = f;
        const auto lower = rel.toLowerCase();
        const bool phrase = lower.contains ("loop") || lower.contains ("bpm") || lower.contains ("arp") || lower.contains ("phrase");
        info.role = phrase ? "phrase" : "instrument";
        info.keytrack = ! phrase;

        // root from the file name: last token that looks like a note (C4, F#2, Eb3, "(C#)")
        info.rootNote = 60;
        auto tokens = juce::StringArray::fromTokens (info.name.replaceCharacters ("()[]-", "     "), " ", "");
        for (int t = tokens.size(); --t >= 0;)
        {
            auto tk = tokens[t].toUpperCase();
            if (tk.isEmpty() || ! juce::String ("CDEFGAB").containsChar (tk[0])) continue;
            int pc = juce::String ("C D EF G A B").indexOfChar (tk[0]);
            int i = 1;
            if (tk.length() > 1 && (tk[1] == '#' || tk[1] == 'S')) { ++pc; ++i; }
            else if (tk.length() > 1 && tk[1] == 'B' && tk.length() <= 3) { --pc; ++i; }
            const auto rest = tk.substring (i);
            if (rest.isEmpty() && tk.length() <= 2) { info.rootNote = 48 + (pc + 12) % 12; break; }
            if (rest.containsOnly ("0123456789-") && rest.isNotEmpty() && rest.length() <= 2)
            {
                info.rootNote = juce::jlimit (0, 127, (rest.getIntValue() + 1) * 12 + (pc + 12) % 12);
                break;
            }
        }
        juce::ignoreUnused (names);
        idToIndex[info.id] = (int) sounds.size();
        sounds.push_back (info);
        ++added;
    }
    return added;
}
}

namespace nexgen
{
bool SampleBank::isBankFile (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk() || in.getTotalLength() < bankformat::headerSize) return false;
    char head[8] {};
    in.read (head, 8);
    return std::memcmp (head, bankformat::magic, 8) == 0;
}

void SampleBank::releaseFile()
{
    const juce::ScopedLock sl (cacheLock);
    packed.reset();   // already-loaded sounds keep playing (they're decoded); new ones wait for the reload
}
}
