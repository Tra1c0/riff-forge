#pragma once

#include <optional>
#include <string>

#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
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
/** Only RhRotate has an inverse of its own; the others are undone via the recipe history. */
std::optional<Op> inverseOf (Op);
/** "rotate", "displace", ... */
std::string opName (OpId);
}
