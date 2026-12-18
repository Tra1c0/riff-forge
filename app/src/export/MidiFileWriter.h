#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "riffcore/Performance.h"

namespace riffapp
{
struct MidiExportOptions
{
    bool includeDrums = true;
    int guitarChannel = 1;          // JUCE counts channels from 1
    int guitarProgram = 30;         // GM 31 Distortion Guitar, zero-based (DEF)
};

/** Format 1: track 0 tempo and time signatures, track 1 guitar, track 2 drum guide (channel 10).
    Resolution riff::kPpq ticks per quarter note. */
juce::MidiFile buildMidiFile (const riff::Performance&, const MidiExportOptions& = {});
/** Overwrites an existing file. On failure returns false and fills error. */
bool writeMidiFile (const riff::Performance&, const juce::File& target, const MidiExportOptions&, juce::String& error);
/** Writes <baseName>.mid into the temp folder "riff-forge" (for dragging the clip into a DAW); invalid File on failure. */
juce::File writeTempMidi (const riff::Performance&, const juce::String& baseName, const MidiExportOptions& = {});
}
