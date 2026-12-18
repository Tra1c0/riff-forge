#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "riffcore/Form.h"
#include "riffcore/Metrics.h"
#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/PitchAssign.h"
#include "riffcore/Playability.h"
#include "riffcore/Preset.h"

namespace riff
{
enum class Mode { RhythmOnly, PitchOnly, Coupled };

struct Request
{
    Mode mode = Mode::Coupled;
    Params params;
    SeedSet seeds;
    bool operator== (const Request&) const = default;
};

struct Layers
{
    RhythmLayer rhythm;
    PitchLayer pitch;
    bool hasPitch = false;
    bool operator== (const Layers&) const = default;
};

struct Result
{
    Riff riff;
    Layers layers;
    Metrics metrics;
    PlayabilityReport playability;
};

/** Sanitized parameters, bar layout and the shortest allowed inter-onset interval. */
struct Prepared
{
    Params params;
    std::vector<Bar> bars;
    Tick minIoi = 0;
};

Prepared prepare (const Request&, Explanation&);
/** Full pipeline: form, riff type, rhythm, pitch, fretboard, technique, metrics. Never throws on odd parameters. */
Result generate (const Request&, const Preset&);
/** Turns layers into a riff. Events with frozen[i] != 0 keep notes, fingering and decorations of event i of
    keepFingeringFrom. explanation holds the entries of the earlier stages. */
Result finish (const Layers&, const Request&, const Preset&, Explanation explanation,
               const Riff* keepFingeringFrom = nullptr, std::span<const std::uint8_t> frozen = {});
/** Everything equal except the explanation. */
bool sameMusic (const Riff&, const Riff&);
}
