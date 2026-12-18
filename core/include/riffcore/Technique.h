#pragma once

#include <span>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Rng.h"

namespace riff
{
/** Rule-based slides, legato, bends, pinch harmonics, dead notes and tapping on solved events (all PRAXIS).
    Draws only for rules that apply and have a probability above 0. bars give the bar number of the
    explanation entries (-1 without bars). */
void decorateTechnique (std::vector<Event>&, const TechniqueParams&, Rng&, Explanation&,
                        std::span<const Bar> bars = {});
}
