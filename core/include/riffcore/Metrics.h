#pragma once

#include <string>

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
}
