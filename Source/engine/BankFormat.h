#pragma once
#include <juce_core/juce_core.h>

// NexGen bank file (.ngbank) - the sound bank compiled into the plugin.
//
//   [8]  magic "NGBANK1\0"
//   [4]  index length (uint32, little endian)
//   [n]  index: UTF-8 JSON  { version, name, created, sounds: [ { id, name, category, role, root, tune,
//                                                                keytrack, source, offset, size, ... } ] }
//   [..] audio: one lossless FLAC stream per sound; "offset" counts from the end of the index.
namespace nexgen::bankformat
{
    inline constexpr char magic[8] = { 'N', 'G', 'B', 'A', 'N', 'K', '1', '\0' };
    inline constexpr int headerSize = 12;
    inline constexpr const char* fileName = "NexGen.ngbank";
}
