#pragma once

#include <optional>
#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffimport/Pdf.h"

namespace riff::import
{
/** A finding of the import that the author should look at. bar is 1-based (0 = the file as a whole),
    string 1-based from the highest string as in the tab (0 = not tied to a string). */
struct Issue
{
    int bar = 0;
    int string = 0;
    std::string message;
};

struct Section
{
    std::string name;
    int firstBar = 1;           // 1-based
};

struct Song
{
    std::string title;
    Riff riff;                  // whole song, one Bar per tab bar
    std::vector<Section> sections;
    /** Bar numbers printed in the tab, per bar; 0 where none was found. */
    std::vector<int> printedNumbers;
    std::vector<Issue> issues;
};

/** Reads a tab exported as PDF by Songsterr: staves of 4 to 8 string lines, fret numbers centred on the lines,
    stems and beams below the staff for the note values. Unsure readings become issues, never silent guesses.
    nullopt if no tab staff was found. */
std::optional<Song> readSongsterr (const pdf::Document&, std::vector<Issue>& fatal);

/** Classifies a glyph outline as a digit '0'..'9'; '?' if none fits well enough. Exposed for tests. */
char classifyDigit (const std::vector<pdf::Subpath>& outline);
}
