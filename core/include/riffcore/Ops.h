#pragma once

#include <optional>
#include <span>
#include <string>

#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/PitchCell.h"
#include "riffcore/Steer.h"

namespace riff
{
/** Named variation operator with its argument (meaning per operator, see the phase 2 plan, P2.6).
    isRhythmOp is declared in Params.h. */
struct Op
{
    OpId id = OpId::RhRotate;
    int a = 0;
    bool operator== (const Op&) const = default;
};

/** nullopt = not applicable. Results keep the length; every inter-onset interval stays >= minIoi. */
std::optional<PatternSpan> applyRhythmOp (const PatternSpan&, Op, const SteerContext&);
/** Motif operators on a pitch cell (research section 3); results keep the length. Degrees that are no
    candidate snap to the nearest candidate (lower on ties); empty candidates mean no snapping. */
PitchCell applyPitchOp (const PitchCell&, Op, std::span<const int> candidates);
/** RhRotate, PiSequence, PiInvert and PiRetrograde have an inverse of their own; the others are undone
    via the recipe history. */
std::optional<Op> inverseOf (Op);
/** "rotate", "displace", ... */
std::string opName (OpId);
}
