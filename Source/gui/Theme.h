#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace nexgen::theme
{
    // ---- Palette: graphite hardware, amber neon, cream silkscreen
    inline const juce::Colour bg         { 0xff0b0a09 };
    inline const juce::Colour face       { 0xff262626 };   // panel top
    inline const juce::Colour faceDark   { 0xff171717 };   // panel bottom
    inline const juce::Colour edgeDark   { 0xff050404 };
    inline const juce::Colour edgeLight  { 0xff45403a };
    inline const juce::Colour silk       { 0xfff0ece4 };   // printed labels
    inline const juce::Colour silkDim    { 0xff9a968e };
    inline const juce::Colour amber      { 0xffffa920 };   // neon body
    inline const juce::Colour amberHot   { 0xffffe0a0 };   // white-hot neon core
    inline const juce::Colour amberGlow  { 0xffff8a12 };   // bloom (slightly redder, like real neon)
    inline const juce::Colour amberDim   { 0xff3d2a0a };
    inline const juce::Colour screen     { 0xff070605 };
    inline const juce::Colour screenTop  { 0xff120f0a };
    inline const juce::Colour ledRed     { 0xffff3b22 };
    inline const juce::Colour ledOff     { 0xff3a0e08 };
    inline const juce::Colour green      { 0xff7dffb0 };
    inline const juce::Colour pink       { 0xffff7a9a };

    enum class Weight { Medium, SemiBold, Bold, Black, BlackItalic };

    // The embedded typefaces. Shared and reference-counted: the look-and-feel holds one, so the fonts
    // live exactly as long as an editor is open (never in a static, which would outlive JUCE on unload).
    struct Fonts
    {
        Fonts();
        juce::Typeface::Ptr faces[5];
    };

    juce::Typeface::Ptr typeface (Weight w);
    juce::Font font (float height, Weight w = Weight::SemiBold);
    juce::Image crown();

    // Binary resource by its original file name (e.g. "nexgen_crown_amber.png")
    const char* resource (const char* originalFileName, int& sizeOut);
}
