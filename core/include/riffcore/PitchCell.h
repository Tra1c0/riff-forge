#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Rng.h"

namespace riff
{
/** Degrees in semitones above the root. */
struct PitchCell
{
    std::vector<int> degrees;
    bool operator== (const PitchCell&) const = default;
};

/** (inScale ? 1000 : outOfScalePermille) * intervalWeights[degree mod 12] / 1000; 0 = forbidden. */
int baseWeight (int degree, const PitchParams&);
/** All degrees of the ambitus with weight > 0 that lie on the instrument up to maxFret, ascending;
    {0} with entry pitch.noCandidates when none. */
std::vector<int> candidateDegrees (const PitchParams&, int rootMidi, const Instrument&, int maxFret, Explanation&);
/** Weighted interval walk with regression to the middle and post-skip reversal (S-HURON). */
PitchCell generatePitchCell (int length, const PitchParams&, std::span<const int> candidates, Rng&, Explanation&);
/** Weights as int for Rng::pick: all divided by 1024 while the sum is >= 2^31; positive weights stay >= 1. */
std::vector<int> toPickWeights (std::span<const std::uint64_t>);
}
