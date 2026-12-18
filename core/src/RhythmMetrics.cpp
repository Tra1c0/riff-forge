#include "riffcore/RhythmMetrics.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "riffcore/MetricWeights.h"

namespace riff
{
PatternSpan patternFromSteps (std::string_view steps, Tick grid)
{
    PatternSpan p;
    p.length = static_cast<Tick> (steps.size()) * grid;
    for (std::size_t i = 0; i < steps.size(); ++i)
        if (steps[i] == 'x')
            p.onsets.push_back ({ static_cast<Tick> (i) * grid, 0, 0, {} });
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const Tick next = i + 1 < p.onsets.size() ? p.onsets[i + 1].onset : p.length;
        p.onsets[i].duration = next - p.onsets[i].onset;
    }
    return p;
}

namespace
{
Tick nextOnsetLooped (const PatternSpan& p, std::size_t i)
{
    return i + 1 < p.onsets.size() ? p.onsets[i + 1].onset : p.onsets.front().onset + p.length;
}

Tick firstGridAfter (Tick t, Tick grid)
{
    const Tick q = t / grid * grid;
    return q > t ? q : q + grid;
}
}

int lhlSyncopation (const PatternSpan& p, const MetricContext& ctx)
{
    int total = 0;
    for (const int v : lhlPerOnset (p, ctx))
        total += v;
    return total;
}

std::vector<int> lhlPerOnset (const PatternSpan& p, const MetricContext& ctx)
{
    // S-LHL (Fitch & Rosenfeld 2007, appendix): every rest R preceded by a sounded note N of lower
    // weight adds R - N. A metrical unit made up only of rests counts as one rest at its start.
    if (p.onsets.empty() || ctx.bars.empty() || ctx.grid <= 0 || p.length <= 0)
        return std::vector<int> (p.onsets.size(), 0);
    const Tick total = ctx.bars.back().start + ctx.bars.back().sig.barTicks();
    std::vector<int> table;                           // weights on the grid, looked up many times below
    for (Tick t = 0; t < total; t += ctx.grid)
        table.push_back (weightAt (ctx.bars, ctx.grouping, ctx.grid, t));
    auto w = [&] (Tick t)
    {
        t %= total;
        return t % ctx.grid == 0 ? table[static_cast<std::size_t> (t / ctx.grid)]
                                 : weightAt (ctx.bars, ctx.grouping, ctx.grid, t);
    };
    std::vector<int> per (p.onsets.size(), 0);
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const Tick n = p.onsets[i].onset;
        const int wn = w (n);
        const Tick next = nextOnsetLooped (p, i);
        Tick absorbedUntil = 0;
        for (Tick r = firstGridAfter (n, ctx.grid); r < next; r += ctx.grid)
        {
            if (r < absorbedUntil)
                continue;
            const int wr = w (r);
            if (wr > wn)
                per[i] += wr - wn;
            // End of the metrical unit starting at r: next position with weight >= wr.
            Tick u = r + ctx.grid;
            while (u < r + p.length && w (u) < wr)
                u += ctx.grid;
            if (u <= next)
                absorbedUntil = u;
        }
    }
    return per;
}

double lhlPerBar (const PatternSpan& p, const MetricContext& ctx)
{
    if (ctx.bars.empty())
        return 0.0;
    return static_cast<double> (lhlSyncopation (p, ctx)) / static_cast<double> (ctx.bars.size());
}

double wnbd (const PatternSpan& p, const MetricContext& ctx)
{
    // S-WNBD2005: strong beats are the pulses (denominator units of each bar); notes end where the next starts.
    if (p.onsets.empty() || ctx.bars.empty() || p.length <= 0)
        return 0.0;
    std::vector<Tick> beats;
    for (int loop = 0; loop < 3; ++loop)
        for (const auto& b : ctx.bars)
            for (Tick t = 0; t < b.sig.barTicks(); t += b.sig.beatTicks())
                beats.push_back (loop * p.length + b.start + t);
    beats.push_back (3 * p.length);
    double sum = 0.0;
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const Tick x = p.onsets[i].onset;
        const Tick end = nextOnsetLooped (p, i);
        const auto it = std::upper_bound (beats.begin(), beats.end(), x);
        const Tick e1 = *it;
        const Tick e0 = *(it - 1);
        if (x == e0)
            continue;
        const Tick e2 = (it + 1 != beats.end()) ? *(it + 1) : e1 + (e1 - e0);
        const double t = static_cast<double> (std::min (x - e0, e1 - x)) / static_cast<double> (e1 - e0);
        if (end <= e1)
            sum += 1.0 / t;
        else if (end <= e2)
            sum += 2.0 / t;
        else
            sum += 1.0 / t;
    }
    return sum / static_cast<double> (p.onsets.size());
}

double ioiEntropy (const PatternSpan& p)
{
    if (p.onsets.empty())
        return 0.0;
    std::map<Tick, int> counts;
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
        ++counts[nextOnsetLooped (p, i) - p.onsets[i].onset];
    const double n = static_cast<double> (p.onsets.size());
    double h = 0.0;
    for (const auto& [ioi, c] : counts)
    {
        const double q = c / n;
        h -= q * std::log2 (q);
    }
    return h + 0.0;
}

double grooveConsistency (const PatternSpan& p, const MetricContext& ctx)
{
    // S-MUSPY: onset vectors per bar on the grid, compared between adjacent bars of equal length.
    if (ctx.bars.size() < 2 || ctx.grid <= 0)
        return 1.0;
    auto vectorOf = [&] (const Bar& b)
    {
        std::vector<bool> v (static_cast<std::size_t> (b.sig.barTicks() / ctx.grid), false);
        for (const auto& o : p.onsets)
            if (o.onset >= b.start && o.onset < b.start + b.sig.barTicks())
                v[static_cast<std::size_t> ((o.onset - b.start) / ctx.grid)] = true;
        return v;
    };
    double sum = 0.0;
    int pairs = 0;
    for (std::size_t i = 0; i + 1 < ctx.bars.size(); ++i)
    {
        if (ctx.bars[i].sig.barTicks() != ctx.bars[i + 1].sig.barTicks())
            continue;
        const auto a = vectorOf (ctx.bars[i]);
        const auto b = vectorOf (ctx.bars[i + 1]);
        int diff = 0;
        for (std::size_t k = 0; k < a.size(); ++k)
            diff += a[k] != b[k] ? 1 : 0;
        sum += static_cast<double> (diff) / static_cast<double> (a.size());
        ++pairs;
    }
    return pairs == 0 ? 1.0 : 1.0 - sum / pairs;
}
}
