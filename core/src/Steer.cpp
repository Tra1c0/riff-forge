#include "riffcore/Steer.h"

#include <algorithm>
#include <cstdlib>

#include "riffcore/MetricWeights.h"

namespace riff
{
namespace
{
int weight (const SteerContext& c, Tick t)
{
    return weightAt (c.metric.bars, c.metric.grouping, c.metric.grid, t);
}

const Bar* barOf (const SteerContext& c, Tick t)
{
    for (const auto& b : c.metric.bars)
        if (t >= b.start && t < b.start + b.sig.barTicks())
            return &b;
    return nullptr;
}

/** q is the immediately preceding pulse of its metrical level before p: every position between is weaker. */
bool immediatelyPrecedes (const SteerContext& c, Tick q, Tick p)
{
    const int wq = weight (c, q);
    for (Tick r = q + c.metric.grid; r < p; r += c.metric.grid)
        if (weight (c, r) >= wq)
            return false;
    return true;
}

ExplainEntry entry (std::string ruleId, std::string source)
{
    return { "rhythm", std::move (ruleId), std::move (source), -1, {} };
}
}

/** After moving onset `index` to `to`, the beat that receives it holds only straight (sixteenth) or only triplet
    (sixteenth-triplet) positions. On a mixed grid a shift could otherwise put a straight onset among triplets and leave
    a 32nd-triplet remainder that no player reads (PRAXIS). */
bool notatable (const PatternSpan& p, std::size_t index, Tick to, const Bar& bar)
{
    const Tick beat = bar.sig.beatTicks();
    const Tick beatStart = bar.start + (to - bar.start) / beat * beat;
    bool straight = true, triplet = true;
    for (std::size_t j = 0; j < p.onsets.size(); ++j)
    {
        const Tick at = j == index ? to : p.onsets[j].onset;
        if (at < beatStart || at >= beatStart + beat)
            continue;
        straight = straight && (at - beatStart) % kSixteenth == 0;
        triplet = triplet && (at - beatStart) % kSixteenthTriplet == 0;
    }
    return straight || triplet;
}

std::vector<Move> syncopationMoves (const PatternSpan& p, const SteerContext& c)
{
    // S-SIOROS2014: anticipation to a preceding pulse of a faster metrical level, within one beat;
    // onsets never pass each other.
    std::vector<Move> moves;
    const Tick grid = c.metric.grid;
    if (grid <= 0)
        return moves;
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const Tick at = p.onsets[i].onset;
        const Bar* bar = barOf (c, at);
        if (bar == nullptr)
            continue;
        const int wp = weight (c, at);
        for (Tick d = grid; d < bar->sig.beatTicks(); d += grid)
        {
            const Tick q = at - d;
            if (q < bar->start)
                break;
            if (i > 0 && p.onsets[i - 1].onset >= q)
                break;                                                    // blocked
            if (weight (c, q) >= wp || ! immediatelyPrecedes (c, q, at) || ! notatable (p, i, q, *bar))
                continue;
            if (i > 0 && q - p.onsets[i - 1].onset < c.minIoi)
                continue;
            moves.push_back ({ static_cast<int> (i), q });
        }
    }
    std::sort (moves.begin(), moves.end(), [] (const Move& a, const Move& b)
               { return a.onsetIndex != b.onsetIndex ? a.onsetIndex < b.onsetIndex : a.newOnset < b.newOnset; });
    return moves;
}

std::vector<Move> desyncopationMoves (const PatternSpan& p, const SteerContext& c)
{
    // S-SIOROS2014: inverse of the syncopation shift.
    std::vector<Move> moves;
    const Tick grid = c.metric.grid;
    if (grid <= 0)
        return moves;
    const Tick minRest = std::max (grid, c.minIoi);
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const Tick q = p.onsets[i].onset;
        const Bar* bar = barOf (c, q);
        if (bar == nullptr)
            continue;
        const int wq = weight (c, q);
        for (Tick d = grid; d < bar->sig.beatTicks(); d += grid)
        {
            const Tick at = q + d;
            if (at >= bar->start + bar->sig.barTicks())
                break;
            if (i + 1 < p.onsets.size() && p.onsets[i + 1].onset <= at)
                break;                                                    // blocked
            if (p.onsets[i].duration - d < minRest)
                break;
            if (weight (c, at) <= wq || ! immediatelyPrecedes (c, q, at) || ! notatable (p, i, at, *bar))
                continue;
            moves.push_back ({ static_cast<int> (i), at });
        }
    }
    return moves;
}

void applyMove (PatternSpan& p, Move m)
{
    if (m.onsetIndex < 0 || static_cast<std::size_t> (m.onsetIndex) >= p.onsets.size())
        return;
    const auto i = static_cast<std::size_t> (m.onsetIndex);
    auto& o = p.onsets[i];
    const Tick old = o.onset;
    const Tick end = o.onset + o.duration;
    o.onset = m.newOnset;
    o.duration = end - m.newOnset;
    if (i == 0)
        return;
    auto& pred = p.onsets[i - 1];
    if (m.newOnset < old && pred.onset + pred.duration > m.newOnset)
        pred.duration = m.newOnset - pred.onset;
    else if (m.newOnset > old && pred.onset + pred.duration == old)
        pred.duration = m.newOnset - pred.onset;
}

bool thin (PatternSpan& p, const SteerContext& c, Rng& rng, Explanation& ex)
{
    // PRAXIS: the weakest onset goes first; the first onset stays.
    if (p.onsets.size() < 2)
        return false;
    int lowest = 1;
    std::vector<std::size_t> tied;
    for (std::size_t i = 1; i < p.onsets.size(); ++i)
    {
        const int w = weight (c, p.onsets[i].onset);
        if (tied.empty() || w < lowest)
        {
            lowest = w;
            tied.assign (1, i);
        }
        else if (w == lowest)
            tied.push_back (i);
    }
    const std::size_t idx = tied.size() > 1 ? tied[rng.below (static_cast<std::uint32_t> (tied.size()))] : tied[0];
    const auto removed = p.onsets[idx];
    auto& pred = p.onsets[idx - 1];
    if (pred.onset + pred.duration == removed.onset)
        pred.duration = removed.onset + removed.duration - pred.onset;
    p.onsets.erase (p.onsets.begin() + static_cast<std::ptrdiff_t> (idx));
    auto e = entry ("rhythm.thin", "PRAXIS");
    e.args["tick"] = std::to_string (removed.onset);
    ex.push_back (std::move (e));
    return true;
}

bool fill (PatternSpan& p, const SteerContext& c, Rng& rng, Explanation& ex)
{
    // PRAXIS: split the longest note at its strongest inner grid position.
    const Tick grid = c.metric.grid;
    if (grid <= 0)
        return false;
    const Tick m = std::max (grid, c.minIoi);
    auto splitPoint = [&] (const Onset& o) -> Tick
    {
        Tick best = -1;
        int bestW = 0;
        const Tick end = o.onset + o.duration;
        for (Tick t = (o.onset / grid + 1) * grid; t < end; t += grid)
        {
            if (t - o.onset < m || end - t < m)
                continue;
            const int w = weight (c, t);
            if (best < 0 || w > bestW)
            {
                best = t;
                bestW = w;
            }
        }
        return best;
    };
    Tick longest = 0;
    std::vector<std::size_t> tied;
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const auto& o = p.onsets[i];
        if (o.duration < 2 * m || splitPoint (o) < 0)
            continue;
        if (o.duration > longest)
        {
            longest = o.duration;
            tied.assign (1, i);
        }
        else if (o.duration == longest)
            tied.push_back (i);
    }
    if (tied.empty())
        return false;
    const std::size_t idx = tied.size() > 1 ? tied[rng.below (static_cast<std::uint32_t> (tied.size()))] : tied[0];
    auto o = p.onsets[idx];
    const Tick t = splitPoint (o);
    const Tick end = o.onset + o.duration;
    p.onsets[idx].duration = t - o.onset;
    p.onsets.insert (p.onsets.begin() + static_cast<std::ptrdiff_t> (idx + 1), Onset { t, end - t, 0, o.cellId });
    auto e = entry ("rhythm.fill.split", "PRAXIS");
    e.args["tick"] = std::to_string (t);
    ex.push_back (std::move (e));
    return true;
}

bool forceOnsetCount (PatternSpan& p, const SteerContext& c, int count, Rng& rng, Explanation& ex)
{
    while (static_cast<int> (p.onsets.size()) != count)
    {
        const bool ok = static_cast<int> (p.onsets.size()) > count ? thin (p, c, rng, ex) : fill (p, c, rng, ex);
        if (! ok)
            return false;
    }
    return true;
}

void steer (PatternSpan& p, const SteerContext& c, const RhythmParams& rp, Rng& rng, Explanation& ex)
{
    constexpr int kMaxSteps = 64;   // PRAXIS
    if (rp.densityPermille >= 0 && c.metric.grid > 0)
    {
        const int steps = p.length / c.metric.grid;
        const int target = (steps * rp.densityPermille + 500) / 1000;
        const int tol = std::max (1, steps / 20);
        for (int s = 0; s < kMaxSteps; ++s)
        {
            const int n = static_cast<int> (p.onsets.size());
            if (std::abs (n - target) <= tol)
                break;
            if (! (n > target ? thin (p, c, rng, ex) : fill (p, c, rng, ex)))
                break;
        }
    }
    if (rp.syncopationTarget >= 0)
    {
        // S-LHL target per bar; a medium target in presets follows S-WITEK2014.
        const int bars = static_cast<int> (c.metric.bars.size());
        const int target = rp.syncopationTarget * bars;
        const int tol = rp.syncopationTolerance * bars;
        int l = lhlSyncopation (p, c.metric);
        for (int s = 0; s < kMaxSteps && std::abs (l - target) > tol; ++s)
        {
            const bool up = l < target;
            const auto moves = up ? syncopationMoves (p, c) : desyncopationMoves (p, c);
            if (moves.empty())
                break;
            const auto mv = moves[rng.below (static_cast<std::uint32_t> (moves.size()))];
            auto trial = p;
            applyMove (trial, mv);
            const int nl = lhlSyncopation (trial, c.metric);
            if (up ? nl <= l : nl >= l)
                continue;                                                  // no progress: undone, counts as a step
            p = std::move (trial);
            l = nl;
            auto e = entry (up ? "rhythm.sioros.sync" : "rhythm.sioros.desync", "S-SIOROS2014");
            e.args["tick"] = std::to_string (mv.newOnset);
            ex.push_back (std::move (e));
        }
        if (std::abs (l - target) > tol)
        {
            auto e = entry ("rhythm.steer.partial", "PRAXIS");
            e.args["lhl"] = std::to_string (l);
            ex.push_back (std::move (e));
        }
    }
}
}
