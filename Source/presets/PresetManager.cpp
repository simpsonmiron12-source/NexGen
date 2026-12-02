#include "PresetManager.h"
#include "../Paths.h"
#include "BinaryData.h"

namespace nexgen
{
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, LayerHooks h)
    : apvts (s), layers (std::move (h))
{
    rescan();
}

bool PresetManager::readHeader (const juce::var& json, PresetInfo& info)
{
    if (! json.isObject())
        return false;
    info.name     = json.getProperty ("name", "UNTITLED").toString();
    info.bank     = json.getProperty ("bank", "U").toString();
    info.slot     = json.getProperty ("slot", "00").toString();
    info.category = json.getProperty ("category", "").toString();
    return true;
}

juce::var PresetManager::loadJson (const PresetInfo& info) const
{
    return info.factory ? juce::JSON::parse (info.embedded) : juce::JSON::parse (info.file);
}

void PresetManager::rescan()
{
    const auto currentCode = (current >= 0 && current < size()) ? presets[(size_t) current].code() : juce::String();
    presets.clear();

    // Factory presets are compiled into the plugin (BinaryData)
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const auto* resName = BinaryData::namedResourceList[i];
        const juce::String original (BinaryData::getNamedResourceOriginalFilename (resName));
        if (! original.endsWithIgnoreCase (".json"))
            continue;
        int bytes = 0;
        const auto* data = BinaryData::getNamedResource (resName, bytes);
        PresetInfo info;
        info.factory = true;
        info.embedded = juce::String::fromUTF8 (data, bytes);
        if (readHeader (juce::JSON::parse (info.embedded), info))
            presets.push_back (info);
    }

    // User presets on disk
    for (const auto& f : paths::userPresetDir().findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        PresetInfo info;
        info.factory = false;
        info.file = f;
        if (readHeader (juce::JSON::parse (f), info))
            presets.push_back (info);
    }

    std::sort (presets.begin(), presets.end(), [] (const PresetInfo& a, const PresetInfo& b)
    {
        if (a.factory != b.factory) return a.factory;
        if (a.bank != b.bank)       return a.bank < b.bank;
        return a.slot < b.slot;
    });

    current = -1;
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].code() == currentCode)
            current = (int) i;
}

const PresetInfo* PresetManager::get (int index) const
{
    return juce::isPositiveAndBelow (index, size()) ? &presets[(size_t) index] : nullptr;
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty ("presetName", "INIT").toString();
}

juce::String PresetManager::getCurrentCode() const
{
    return apvts.state.getProperty ("presetCode", "--").toString();
}

void PresetManager::markCurrent (const juce::String& code, const juce::String& name)
{
    apvts.state.setProperty ("presetCode", code, nullptr);
    apvts.state.setProperty ("presetName", name, nullptr);
}

void PresetManager::restoreCurrent (const juce::String& code, const juce::String& name)
{
    markCurrent (code, name);
    current = -1;
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].code() == code && presets[i].name == name)
            current = (int) i;
}

void PresetManager::setParam (const juce::String& id, const juce::var& value)
{
    auto* p = apvts.getParameter (id);
    if (p == nullptr)
        return;

    float real = 0.0f;
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p); choice != nullptr && value.isString())
        real = (float) juce::jmax (0, choice->choices.indexOf (value.toString(), true));
    else if (value.isBool())
        real = (bool) value ? 1.0f : 0.0f;
    else
        real = (float) (double) value;

    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (real));
    p->endChangeGesture();
}

bool PresetManager::load (int index)
{
    const auto* info = get (index);
    if (info == nullptr)
        return false;

    const auto json = loadJson (*info);
    if (! json.isObject())
        return false;

    // Start from defaults so presets only need to list what they change.
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }

    if (auto* params = json.getProperty ("params", {}).getDynamicObject())
        for (const auto& prop : params->getProperties())
            setParam (prop.name.toString(), prop.value);

    const auto layerList = json.getProperty ("layers", {});
    const auto* layerArr = layerList.getArray();
    for (int l = 0; l < 2; ++l)
    {
        juce::String id;
        int keytrack = -1;
        if (layerArr != nullptr && l < layerArr->size())
        {
            const auto& lv = layerArr->getReference (l);
            id = lv.getProperty ("sound", {}).toString();
            if (lv.hasProperty ("keytrack"))
                keytrack = (bool) lv.getProperty ("keytrack", true) ? 1 : 0;
        }
        layers.set (l, id, keytrack);
    }

    current = index;
    markCurrent (info->code(), info->name);
    if (onChange) onChange();
    return true;
}

void PresetManager::step (int delta)
{
    if (presets.empty())
        return;
    const int n = size();
    const int next = current < 0 ? (delta > 0 ? 0 : n - 1) : ((current + delta) % n + n) % n;
    load (next);
}

juce::Result PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = rawName.trim().toUpperCase().substring (0, 20);
    if (name.isEmpty())
        return juce::Result::fail ("Give the preset a name.");

    auto dir = paths::userPresetDir();
    dir.createDirectory();

    int userCount = 0;
    for (auto& p : presets)
        if (! p.factory) ++userCount;
    const auto slot = juce::String (userCount + 1).paddedLeft ('0', 2);

    auto* root = new juce::DynamicObject();
    root->setProperty ("name", name);
    root->setProperty ("bank", "U");
    root->setProperty ("slot", slot);
    root->setProperty ("category", "User");

    juce::Array<juce::var> layerArr;
    for (int l = 0; l < 2; ++l)
    {
        auto* lo = new juce::DynamicObject();
        lo->setProperty ("sound", layers.getId (l));
        lo->setProperty ("keytrack", layers.getKeytrack (l));
        layerArr.add (juce::var (lo));
    }
    root->setProperty ("layers", layerArr);

    auto* params = new juce::DynamicObject();
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const float real = rp->convertFrom0to1 (rp->getValue());
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (rp))
                params->setProperty (rp->getParameterID(), choice->getCurrentChoiceName());
            else if (dynamic_cast<juce::AudioParameterBool*> (rp) != nullptr)
                params->setProperty (rp->getParameterID(), real > 0.5f);
            else
                params->setProperty (rp->getParameterID(), real);
        }
    root->setProperty ("params", juce::var (params));

    const auto file = dir.getNonexistentChildFile (juce::File::createLegalFileName (name), ".json", false);
    if (! file.replaceWithText (juce::JSON::toString (juce::var (root))))
        return juce::Result::fail ("Couldn't write " + file.getFullPathName());

    rescan();
    for (size_t i = 0; i < presets.size(); ++i)
        if (! presets[i].factory && presets[i].file == file)
            current = (int) i;
    markCurrent ("U-" + slot, name);
    if (onChange) onChange();
    return juce::Result::ok();
}
}
