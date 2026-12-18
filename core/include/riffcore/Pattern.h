#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Time.h"

namespace riff
{
/** One attack of a rhythm pattern; artic uses the Artic flags of Model.h. */
struct Onset
{
    Tick onset = 0;
    Tick duration = 0;
    std::uint16_t artic = 0;
    std::string cellId;
    bool operator== (const Onset&) const = default;
};

/** Onsets sorted by time; gaps between them are rests. */
struct PatternSpan
{
    std::vector<Onset> onsets;
    Tick length = 0;
    bool operator== (const PatternSpan&) const = default;
};

/** "x..x..x." -> one onset per 'x'; duration = distance to the next onset or to the end. */
PatternSpan patternFromSteps (std::string_view steps, Tick grid);
}
