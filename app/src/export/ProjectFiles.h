#pragma once

#include "state/Session.h"

#include <juce_core/juce_core.h>

namespace riffapp
{
inline constexpr const char* kProjectExtension = ".riffforge";

enum class ExportKind { Midi, MusicXml, AsciiTab };

// All functions return false with a German reason in error and then leave session and target file as they were.

/** Writes the project as JSON and marks the session as saved. Replaces an existing file. */
bool saveProjectTo (Session&, const juce::File&, juce::String& error);
/** The file is not trusted: anything unreadable is refused. */
bool openProjectFrom (Session&, const juce::File&, juce::String& error);
/** Reads a Songsterr PDF export or a .rifftext file and makes it the riff of the session. The file is not trusted. */
bool importTabFrom (Session&, const juce::File&, juce::String& error);
bool exportTo (const Session&, ExportKind, const juce::File&, juce::String& error);

/** "thrash-1-1": preset, seed of the rhythm, seed of the pitches. Safe as a file name. */
juce::String exportName (const Session&);
/** ".mid", ".musicxml", ".txt" */
juce::String exportExtension (ExportKind);
juce::String asciiTabText (const Session&);
}
