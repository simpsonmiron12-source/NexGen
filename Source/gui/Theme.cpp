#include "Theme.h"
#include "BinaryData.h"

namespace nexgen::theme
{
const char* resource (const char* originalFileName, int& sizeOut)
{
    sizeOut = 0;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (juce::String (BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i])) == originalFileName)
            return BinaryData::getNamedResource (BinaryData::namedResourceList[i], sizeOut);
    return nullptr;
}

Fonts::Fonts()
{
    static const char* files[5] = { "BarlowSemiCondensed-Medium.ttf", "BarlowSemiCondensed-SemiBold.ttf",
                                    "BarlowSemiCondensed-Bold.ttf", "BarlowSemiCondensed-Black.ttf",
                                    "BarlowSemiCondensed-BlackItalic.ttf" };
    for (int i = 0; i < 5; ++i)
    {
        int size = 0;
        if (const auto* data = resource (files[i], size))
            faces[i] = juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
}

juce::Typeface::Ptr typeface (Weight w)
{
    juce::SharedResourcePointer<Fonts> fonts;
    return fonts->faces[(int) w];
}

juce::Font font (float height, Weight w)
{
    if (auto tf = typeface (w))
        return juce::Font (juce::FontOptions (tf).withHeight (height));
    return juce::Font (juce::FontOptions (height, w == Weight::Medium ? juce::Font::plain : juce::Font::bold));
}

juce::Image crown()
{
    int size = 0;
    if (const auto* data = resource ("nexgen_crown_amber.png", size))
        return juce::ImageCache::getFromMemory (data, size);
    return {};
}
}
