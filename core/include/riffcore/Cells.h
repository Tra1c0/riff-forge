#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Params.h"
#include "riffcore/Time.h"

namespace riff
{
struct CellElem
{
    Tick duration = 0;
    bool rest = false;
    bool accent = false;
    bool operator== (const CellElem&) const = default;
};

/** Rhythm cell from the preset library. cls is "", "straight", "gallop", "tremolo", "break", "long" or "sync". */
struct CellDef
{
    std::string id;
    std::vector<CellElem> elems;
    std::vector<RiffType> types;
    std::string cls;
    int weight = 1000;
    std::string source;
    /** Sum of all element durations. */
    Tick length() const;
    /** Shortest sounding element; 0 without one. */
    Tick shortestNote() const;
};

/** "8", "16t", "r8", "8>": optional 'r' prefix (rest), optional '>' suffix (accent, not on rests). */
std::optional<CellElem> parseCellToken (std::string_view token);
}
