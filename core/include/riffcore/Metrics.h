#pragma once

#include <string>
#include <vector>

#include "riffcore/Model.h"
#include "riffcore/Params.h"
#include "riffcore/Pattern.h"
#include "riffcore/Playability.h"

namespace riff
{
/** Target range of a metric; source is a registry key or PRAXIS/PRAXIS-REF/DEF. */
struct Range
{
    double lo = 0;
    double hi = 0;
    std::string source;
    bool set = false;
};

struct MetricTargets
{
    Range lhlPerBar, wnbd, ioiEntropy, pitchClassEntropy, grooveConsistency, playabilityCostPerNote;
};

/** Measured values of a riff; compared against the target ranges of the preset. */
struct Metrics
{
    double lhlPerBar = 0, wnbd = 0, ioiEntropy = 0, pitchClassEntropy = 0, grooveConsistency = 1,
           playabilityCostPerNote = 0;
};

/** Onsets, durations and articulations of the events; length = riff length. */
PatternSpan patternOf (const Riff&);
/** Shannon entropy (bits) of the pitch classes of all notes, chord notes included (S-MUSPY); 0 without notes. */
double pitchClassEntropy (const Riff&);
/** Grid for LHL and groove consistency: analysisGrid of all onsets, durations and the beat; rhythm.grid if
    that grid does not fit a meter of the riff. */
Metrics computeMetrics (const Riff&, const Params&, const PlayabilityReport&);

enum class Verdict { NoTarget, Below, Within, Above };
/** Without set: NoTarget; the bounds count as Within. */
Verdict judge (double value, const Range&);

struct MetricRow
{
    std::string id;
    double value;
    Range target;
    Verdict verdict;
};

/** Fixed order: lhlPerBar, wnbd, ioiEntropy, pitchClassEntropy, grooveConsistency, playabilityCostPerNote. */
std::vector<MetricRow> metricRows (const Metrics&, const MetricTargets&);
}
