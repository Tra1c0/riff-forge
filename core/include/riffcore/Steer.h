#pragma once

#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/RhythmMetrics.h"
#include "riffcore/Rng.h"

namespace riff
{
struct SteerContext
{
    MetricContext metric;
    Tick minIoi = 0;
};

/** Shift of one onset to a new position. */
struct Move
{
    int onsetIndex = 0;
    Tick newOnset = 0;
    bool operator== (const Move&) const = default;
};

/** Sioros & Guedes 2014 (S-SIOROS2014): an onset at p is anticipated to the immediately preceding pulse q
    of a faster metrical level within the same beat (p - q < beat) and bar; no onset in [q, p);
    the new inter-onset intervals stay >= minIoi. Sorted by onsetIndex, then newOnset. */
std::vector<Move> syncopationMoves (const PatternSpan&, const SteerContext&);
/** Inverse: an onset at q moves forward to the next stronger pulse p of the same beat and bar,
    no onset in (q, p], remaining duration >= max (grid, minIoi). */
std::vector<Move> desyncopationMoves (const PatternSpan&, const SteerContext&);
/** Moves the onset, keeps its end. A predecessor reaching past the new onset ends there;
    a predecessor ending exactly at the old onset of a forward move is lengthened to the new one. */
void applyMove (PatternSpan&, Move);

/** Removes the onset of lowest weight (never the first). False if not possible. PRAXIS */
bool thin (PatternSpan&, const SteerContext&, Rng&, Explanation&);
/** Splits the longest splittable note at its strongest inner grid position. False if not possible. PRAXIS */
bool fill (PatternSpan&, const SteerContext&, Rng&, Explanation&);
/** thin/fill until the onset count is reached; false if a step is not possible. */
bool forceOnsetCount (PatternSpan&, const SteerContext&, int count, Rng&, Explanation&);
/** Density, then syncopation steering (see the phase 2 plan, P2.5). */
void steer (PatternSpan&, const SteerContext&, const RhythmParams&, Rng&, Explanation&);
}
