#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/Rng.h"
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

struct PhraseContext
{
    RiffType type = RiffType::PedalTone;
    Tick length = 0;
    Tick grid = kSixteenth;
    Tick minIoi = 0;
    int bar = -1;
};

/** Phrase of exactly ctx.length ticks from weighted cells (motif logic "cell -> repetition", research section 2)
    or from E(k,n) (S-TOUSSAINT2005). Every inter-onset interval is >= minIoi. */
PatternSpan buildPhrase (std::span<const CellDef> cells, const PhraseContext&, const RhythmParams&, Rng&, Explanation&);
}
