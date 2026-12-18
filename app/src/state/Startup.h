#pragma once

#include "state/Session.h"
#include "state/Settings.h"

namespace riffapp
{
/** Folder "presets" next to the EXE. */
juce::File presetsFolder();
std::filesystem::path toPath (const juce::File&);
/** First error with file and path, plus the number of others; empty without errors. */
juce::String loadErrorText (const std::vector<riff::LoadError>&);
/** Loads the presets and creates a first riff with the last preset, else with the first one. Returns a message for the user. */
juce::String startSession (Session&, const juce::File& presetsFolder, AppSettings&);
}
