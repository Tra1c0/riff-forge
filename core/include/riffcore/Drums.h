#pragma once

#include <span>
#include <vector>

#include "riffcore/Form.h"
#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
/** Fixed pattern per time feel that makes the feel audible; not a drum generator.
    The kick/snare rate per feel follows S-GARZA2021; hi-hat, crash and velocities are PRAXIS. */
std::vector<DrumHit> buildDrumGuide (const RhythmLayer&, std::span<const Bar>, const Params&, Explanation&);
}
