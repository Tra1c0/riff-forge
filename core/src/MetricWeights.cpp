#include "riffcore/MetricWeights.h"

#include <numeric>

namespace riff
{
namespace
{
bool allowedStepsPerBeat (Tick s)
{
    for (const Tick v : { 1, 2, 3, 4, 6, 8, 12, 24 })
        if (s == v)
            return true;
    return false;
}

/** Prime factors of the steps per beat, twos first, then threes (S-LHL subdivision levels). */
std::vector<Tick> subdivisionFactors (Tick stepsPerBeat)
{
    std::vector<Tick> f;
    while (stepsPerBeat % 2 == 0) { f.push_back (2); stepsPerBeat /= 2; }
    while (stepsPerBeat % 3 == 0) { f.push_back (3); stepsPerBeat /= 3; }
    return f;
}

bool isGroupStart (const Meter& m, int beat)
{
    int b = 0;
    for (const int g : m.grouping)
    {
        if (b == beat)
            return true;
        b += g;
    }
    return false;
}

/** Weight of an offset inside a bar whose grid fits the meter. */
int weightInBar (const Meter& m, Tick grid, Tick offset)
{
    if (offset == 0)
        return 0;
    const Tick beat = m.sig.beatTicks();
    const Tick stepsPerBeat = beat / grid;
    const auto factors = subdivisionFactors (stepsPerBeat);
    if (offset % grid != 0)
        return -(3 + static_cast<int> (factors.size()));
    if (offset % beat == 0)
        return isGroupStart (m, offset / beat) ? -1 : -2;
    const Tick j = (offset % beat) / grid;
    Tick product = 1;
    for (std::size_t k = 0; k < factors.size(); ++k)
    {
        product *= factors[k];
        if ((j * product) % stepsPerBeat == 0)
            return -(3 + static_cast<int> (k));
    }
    return -(3 + static_cast<int> (factors.size()));
}
}

bool gridFitsMeter (const Meter& m, Tick grid)
{
    if (grid <= 0)
        return false;
    const Tick beat = m.sig.beatTicks();
    return beat % grid == 0 && allowedStepsPerBeat (beat / grid);
}

std::vector<int> metricWeights (const Meter& m, Tick grid)
{
    std::vector<int> w;
    if (! gridFitsMeter (m, grid))
        return w;
    const Tick bar = m.sig.barTicks();
    for (Tick t = 0; t < bar; t += grid)
        w.push_back (weightInBar (m, grid, t));
    return w;
}

int weightAt (std::span<const Bar> bars, std::span<const int> grouping, Tick grid, Tick absoluteTick)
{
    if (bars.empty() || grid <= 0)
        return 0;
    const Tick total = bars.back().start + bars.back().sig.barTicks();
    Tick t = absoluteTick % total;
    if (t < 0)
        t += total;
    for (const auto& b : bars)
    {
        if (t >= b.start && t < b.start + b.sig.barTicks())
        {
            const Meter m = makeMeter (b.sig, grouping);
            const Tick offset = t - b.start;
            if (gridFitsMeter (m, grid))
                return weightInBar (m, grid, offset);
            // PRAXIS: grid does not fit the meter; beats and groups keep their levels, the rest is -3.
            if (offset == 0)
                return 0;
            if (offset % m.sig.beatTicks() == 0)
                return isGroupStart (m, offset / m.sig.beatTicks()) ? -1 : -2;
            return -3;
        }
    }
    return 0;
}

int beatLevelWeight() { return -2; }

Tick analysisGrid (std::span<const Tick> ticks, Tick beatTicks)
{
    Tick g = beatTicks;
    for (const Tick t : ticks)
        g = std::gcd (g, t);
    return g;
}
}
