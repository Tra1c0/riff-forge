#pragma once

#include <string>
#include <vector>

#include "riffcore/Model.h"

namespace riff
{
/** One written note or rest. eventIndex indexes Riff::events, -1 = rest. */
struct Glyph
{
    Tick onset = 0;
    Tick duration = 0;
    int eventIndex = -1;
    bool tieFromPrev = false;
    bool tieToNext = false;
    int type = 4;                   // 1, 2, 4, 8, 16, 32
    int dots = 0;
    bool triplet = false;
    bool irregular = false;         // remainder that fits no note value
    bool operator== (const Glyph&) const = default;
};

struct NotatedBar
{
    TimeSig sig;
    Tick start = 0;
    std::vector<Glyph> glyphs;
};

/** Rhythmic spelling (PRAXIS writing convention): split at bar lines and beats, largest values first,
    ties between the parts of one event, triplet values where the grid is not a multiple of a 32nd note. */
std::vector<NotatedBar> spell (const Riff&);
/** "whole", "half", "quarter", "eighth", "16th", "32nd". */
std::string typeName (int type);
}
