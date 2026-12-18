#pragma once

#include <cstdint>
#include <span>
#include <string>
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
struct Measured
{
    Metrics metrics;
    PlayabilityReport playability;
};

/** Metrics of a riff that did not come from generate (reference riffs). Strokes are assigned
    when the riff has none. */
Measured measureRiff (Riff, const Params&);
/** Everything equal except the explanation. */
bool sameMusic (const Riff&, const Riff&);

/** What to draw again; everything not named stays locked. bar -1 = whole riff. */
struct RegenScope
{
    bool rhythm = false;
    bool pitch = false;
    int bar = -1;
    bool operator== (const RegenScope&) const = default;
};

/** request describes the new state; notices name steps that could not be applied. */
struct Outcome
{
    Request request;
    Result result;
    std::vector<std::string> notices;
};

/** One of the 16 rhythms tried for locked tones, with the tones already laid on it. */
struct RhythmCandidate
{
    Layers layers;
    Explanation explanation;
    std::uint64_t seed = 0;
    bool valid = false;
    long long score = 0;
};

/** Rhythms for locked tones: same onset count per bar, scored by how well metric weight and role agree
    (research section 7, numbers PRAXIS). With polymeter the tones run cyclically (S-LUCAS2018). */
std::vector<RhythmCandidate> rhythmCandidates (const Layers& current, const Request&, std::uint64_t newSeed, const Preset&);
/** Locking in both directions: new tones for a kept rhythm, a new rhythm for kept tones, or a single bar. */
Outcome regenerate (const Request&, const Result& current, RegenScope, std::uint64_t newSeed, const Preset&);
}
