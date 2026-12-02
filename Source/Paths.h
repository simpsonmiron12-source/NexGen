#pragma once
#include <juce_core/juce_core.h>

// Where NexGen keeps user presets (and an optional installed bank), next to the other OCR Audio plugins.
//   Windows: %APPDATA%\OCR Audio\NexGen
//   macOS:   ~/Library/OCR Audio/NexGen
namespace nexgen::paths
{
    inline juce::File dataRoot()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OCR Audio").getChildFile ("NexGen");
    }

    inline juce::File bankDir()          { return dataRoot().getChildFile ("Bank"); }
    inline juce::File samplesDir()       { return bankDir().getChildFile ("samples"); }
    inline juce::File bankIndex()        { return bankDir().getChildFile ("bank.json"); }
    inline juce::File factoryPresetDir() { return dataRoot().getChildFile ("Presets").getChildFile ("Factory"); }
    inline juce::File userPresetDir()    { return dataRoot().getChildFile ("Presets").getChildFile ("User"); }
    // Where the installers put the one shared copy of the sound bank (all users):
    //   Windows  C:\ProgramData\OCR Audio\NexGen\NexGen.ngbank
    //   macOS    /Library/Application Support/OCR Audio/NexGen/NexGen.ngbank
    inline juce::File sharedBankDir()
    {
       #if JUCE_MAC
        return juce::File ("/Library/Application Support/OCR Audio/NexGen");
       #else
        return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("OCR Audio").getChildFile ("NexGen");
       #endif
    }
    // Per-user copy (manual installs without admin rights)
    inline juce::File userBankDir()
    {
       #if JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Application Support/OCR Audio/NexGen");
       #else
        return dataRoot();
       #endif
    }
    inline juce::File userSamplesDir()   { return dataRoot().getChildFile ("User Samples"); }   // bank U (drag & drop)
    inline juce::File favouritesFile()   { return dataRoot().getChildFile ("favourites.txt"); }
}
