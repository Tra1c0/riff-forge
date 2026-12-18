#pragma once

#include <span>
#include <vector>

#include "riffcore/Cells.h"
#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/Rng.h"

namespace riff
{
struct CycleResult
{
    PatternSpan span;
    std::vector<Tick> cycleStarts;
};

/** Cycle of cycleSteps * grid ticks (S-LUCAS2018), rotated by cycleRotation segments; always starts with an onset. */
PatternSpan buildCycle (std::span<const CellDef>, RiffType, const RhythmParams&, Tick minIoi, Rng&, Explanation&);

/** Copies of the cycle from 0 over hyperLength; seam handling of the remainder: Cut (S-LUCAS2018),
    Pad and Blend (PRAXIS). The onset at every cycle start gets Accent (PRAXIS). */
CycleResult unrollCycle (const PatternSpan& cycle, Tick hyperLength, Seam, Tick grid, Tick minIoi, Explanation&);
}
