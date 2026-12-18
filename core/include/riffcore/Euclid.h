#pragma once

#include <vector>

#include "riffcore/Pattern.h"

namespace riff
{
/** E(k,n) after Toussaint (S-TOUSSAINT2005): base[i] = (i*k) % n < k, result[i] = base[(i + rotation) mod n].
    Requires 1 <= k <= n; rotation may be negative. */
std::vector<bool> euclid (int k, int n, int rotation = 0);

/** One onset per true step; length n * grid; durations to the next onset or to the end. */
PatternSpan euclidPattern (int k, int n, int rotation, Tick grid);
}
