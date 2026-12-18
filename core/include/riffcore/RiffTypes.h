#pragma once

#include <span>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/Preset.h"
#include "riffcore/Rng.h"
#include "riffcore/Steer.h"

namespace riff
{
/** form.breakdown, then a fixed rhythm.riffType, then weighted choice from preset.riffTypeWeights[feel]
    (S-GARZA2021). Never returns Auto. */
RiffType chooseRiffType (const Preset&, const Params&, Rng&, Explanation&);

struct TypeRules
{
    bool open = false;
    bool staccatoBeforeGap = false;
    bool kickUnison = false;
    bool everyGridStep = false;
    Tick minDuration = 0;
};

/** Type to feature mapping S-GARZA2021 (research section 1); numbers PRAXIS. */
TypeRules rulesFor (RiffType);
void applyTypeRules (PatternSpan&, RiffType, const SteerContext&, Rng&, Explanation&);
void applyAccents (PatternSpan&, RiffType, const SteerContext&, const RhythmParams&, Rng&, Explanation&);
/** Runs at the end of the pipeline, after pitch assignment. typeOfSlot is indexed by Event::slot. */
void applyArticulation (std::vector<Event>&, std::span<const RiffType> typeOfSlot, const TechniqueParams&);
}
