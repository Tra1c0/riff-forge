#pragma once

#include <span>
#include <string_view>

#include "riffcore/Json.h"
#include "riffcore/Recipe.h"

namespace riff
{
/** Engine 1 counted 960 ticks per quarter note, engine 2 counts kPpq. These helpers scale every tick value
    of an old file by kLegacyTickFactor so that the music stays the same. */

/** Parameters that hold ticks, as paths: rhythm.grid, rhythm.cellLength, rhythm.swingUnit,
    rhythm.humanizeTicks, pitch.holdTicks. */
std::span<const std::string_view> tickParamPaths();

void scaleLegacyTicks (Params&);
/** Bars, events, drums and the tick arguments of the explanation. */
void scaleLegacyTicks (Riff&);
/** Parameters and tick-valued operator arguments (displace). */
void scaleLegacyTicks (Recipe&);
/** Recipe and cached riff. */
void scaleLegacyTicks (ProjectFile&);
/** Preset of version 1: tick parameters and "#n" cell tokens, in place on the JSON. */
void scaleLegacyPresetJson (Json&);
}
