#pragma once

#include <span>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/Preset.h"
#include "riffcore/Rng.h"

namespace riff
{
struct SlotPlan
{
    char label = 'A';
    bool varied = false;
    int transpose = 0;
    Tick start = 0;
    Tick length = 0;
    bool operator== (const SlotPlan&) const = default;
};

struct RhythmLayer
{
    std::vector<Onset> onsets;
    Tick length = 0;
    std::vector<SlotPlan> slots;
    std::vector<int> slotOfOnset;
    std::vector<RiffType> typeOfSlot;
    std::vector<Tick> cycleStarts;
    RiffType type = RiffType::PedalTone;
    Schema schema = Schema::Loop;
    bool operator== (const RhythmLayer&) const = default;
};

/** The pieces of the bars inside [from, to) as bars of their own, rebased to from. A partial bar
    becomes a bar of whole beats of the same denominator (PRAXIS). */
std::vector<Bar> barsWithin (std::span<const Bar>, Tick from, Tick to);
/** Riff schemata AAAB, ABB, AA', sequence (S-EASLEY2015) and Loop (S-LUCAS2018); proportions PRAXIS. */
std::vector<SlotPlan> planForm (const Params&, const Preset&, std::span<const Bar>, Rng&, Explanation&, Schema* chosen);
/** Complete rhythm layer from parameters, preset and the rhythm seed (see the phase 2 plan, P2.9). */
RhythmLayer buildRhythmLayer (const Params&, const Preset&, std::span<const Bar>, Tick minIoi, const SeedSet&,
                              Explanation&);
/** Mode "pitch only": one onset per step s (smallest multiple of grid >= minIoi), one Loop slot. */
RhythmLayer uniformGridLayer (const Params&, std::span<const Bar>, Tick minIoi);
}
