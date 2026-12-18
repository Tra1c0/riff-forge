#include "riffcore/Metrics.h"

#include <array>
#include <cmath>

#include "riffcore/MetricWeights.h"
#include "riffcore/RhythmMetrics.h"

namespace riff
{
PatternSpan patternOf (const Riff& riff)
{
    PatternSpan p;
    p.length = riff.length();
    for (const auto& e : riff.events)
        p.onsets.push_back ({ e.onset, e.duration, e.artic, "" });
    return p;
}

double pitchClassEntropy (const Riff& riff)
{
    std::array<int, 12> counts {};
    int total = 0;
    for (const auto& e : riff.events)
        for (const auto& n : e.notes)
            if (n.midi >= 0)
            {
                ++counts[static_cast<std::size_t> (n.midi % 12)];
                ++total;
            }
    double h = 0;
    for (int c : counts)
        if (c > 0)
        {
            const double q = static_cast<double> (c) / total;
            h -= q * std::log2 (q);
        }
    return h;
}

Metrics computeMetrics (const Riff& riff, const Params& params, const PlayabilityReport& report)
{
    Metrics m;
    const PatternSpan pat = patternOf (riff);
    const std::span<const int> grouping (params.global.grouping);
    const Tick beat = riff.bars.empty() ? kPpq : riff.bars.front().sig.beatTicks();
    std::vector<Tick> ticks;
    for (const auto& o : pat.onsets)
    {
        ticks.push_back (o.onset);
        ticks.push_back (o.duration);
    }
    Tick grid = analysisGrid (ticks, beat);
    for (const auto& b : riff.bars)
        if (grid <= 0 || ! gridFitsMeter (makeMeter (b.sig, grouping), grid))
        {
            grid = params.rhythm.grid;
            break;
        }
    const MetricContext ctx { riff.bars, grouping, grid };
    if (! riff.bars.empty())
    {
        m.lhlPerBar = lhlPerBar (pat, ctx);
        m.wnbd = wnbd (pat, ctx);
        m.grooveConsistency = grooveConsistency (pat, ctx);
    }
    m.ioiEntropy = ioiEntropy (pat);
    m.pitchClassEntropy = pitchClassEntropy (riff);
    m.playabilityCostPerNote = report.costPerNote();
    return m;
}

Verdict judge (double value, const Range& r)
{
    if (! r.set)
        return Verdict::NoTarget;
    if (value < r.lo)
        return Verdict::Below;
    if (value > r.hi)
        return Verdict::Above;
    return Verdict::Within;
}

std::vector<MetricRow> metricRows (const Metrics& m, const MetricTargets& t)
{
    const auto row = [] (const char* id, double v, const Range& r) { return MetricRow { id, v, r, judge (v, r) }; };
    return { row ("lhlPerBar", m.lhlPerBar, t.lhlPerBar), row ("wnbd", m.wnbd, t.wnbd),
             row ("ioiEntropy", m.ioiEntropy, t.ioiEntropy), row ("pitchClassEntropy", m.pitchClassEntropy, t.pitchClassEntropy),
             row ("grooveConsistency", m.grooveConsistency, t.grooveConsistency),
             row ("playabilityCostPerNote", m.playabilityCostPerNote, t.playabilityCostPerNote) };
}
}
