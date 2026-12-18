#pragma once

#include <span>
#include <vector>

#include "riffcore/Form.h"
#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
/** Pitch of one onset: degree above root + rootOffset; chord adds the intervals of pitch.chordId. */
struct PitchSlot
{
    Role role = Role::Pedal;
    int degree = 0;
    int rootOffset = 0;
    bool chord = false;
    bool operator== (const PitchSlot&) const = default;
};

/** One entry per onset of the rhythm layer. */
struct PitchLayer
{
    std::vector<PitchSlot> perOnset;
    bool operator== (const PitchLayer&) const = default;
};

/** Roles and degrees per onset; the metric weight steers the choice (research section 7, numbers PRAXIS),
    riff types after S-GARZA2021. Draws only from seeds.pitch. */
PitchLayer assignPitches (const RhythmLayer&, std::span<const Bar>, const Params&, const SeedSet&, Explanation&);
/** One event per onset; nullptr gives events without notes. string and fret stay -1. */
std::vector<Event> realizeEvents (const RhythmLayer&, const PitchLayer*, const Params&, Explanation&);
}
