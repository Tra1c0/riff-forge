#pragma once

#include <span>
#include <vector>

#include "riffcore/Time.h"

namespace riff
{
/** beatTicks % grid == 0 and steps per beat in {1,2,3,4,6,8,12,24}. */
bool gridFitsMeter (const Meter&, Tick grid);

/** Metric weight per grid step of one bar (S-LHL hierarchy; odd-meter grouping PRAXIS).
    Weight = minus the depth of the coarsest level the position lies on: 0 bar start, -1 group start,
    -2 beat, then one level per prime factor of the steps per beat (twos first, then threes).
    Empty if !gridFitsMeter. */
std::vector<int> metricWeights (const Meter&, Tick grid);

/** Weight of an absolute tick over a sequence of bars; the tick wraps at the end of the last bar.
    grouping applies to every bar whose numerator it sums to, else the default grouping.
    Ticks off the grid get one level below the finest grid level. */
int weightAt (std::span<const Bar> bars, std::span<const int> grouping, Tick grid, Tick absoluteTick);

/** Weight of a beat position: -2. */
int beatLevelWeight();

/** gcd of all values and beatTicks. */
Tick analysisGrid (std::span<const Tick> ticks, Tick beatTicks);
}
