#include "riffcore/Polymeter.h"

#include <algorithm>
#include <numeric>

#include "riffcore/Json.h"
#include "riffcore/Ops.h"

namespace riff
{
PatternSpan buildCycle (std::span<const CellDef> cells, RiffType type, const RhythmParams& rp, Tick minIoi, Rng& rng,
                        Explanation& ex)
{
    // S-LUCAS2018: a cycle of its own length, rotated.
    Tick length = rp.cycleSteps * rp.grid;
    // The cells must fill the cycle: where they leave a remainder too short for a note (straight cells on a triplet
    // grid), the length is rounded to the nearest multiple of their common unit, else each pass would end in a sliver
    // that no player reads (PRAXIS). A remainder long enough for a note stays, so odd cycles keep their length.
    Tick unit = 0;
    for (const auto& c : cells)
        if (c.weight > 0 && c.length() > 0 && c.shortestNote() >= minIoi
            && std::find (c.types.begin(), c.types.end(), type) != c.types.end())
            unit = std::gcd (unit, c.length());
    if (unit > 0 && length % unit != 0 && length % unit < minIoi)
    {
        const Tick rounded = std::max (unit, (length + unit / 2) / unit * unit);
        ExplainEntry e;
        e.stage = "rhythm";
        e.ruleId = "rhythm.cycleRounded";
        e.source = "PRAXIS";
        e.args["from"] = std::to_string (length);
        e.args["to"] = std::to_string (rounded);
        ex.push_back (std::move (e));
        length = rounded;
    }
    const PhraseContext pc { type, length, rp.grid, minIoi };
    auto p = buildPhrase (cells, pc, rp, rng, ex);
    const SteerContext sc { { {}, {}, rp.grid }, minIoi };
    if (rp.cycleRotation != 0)
        if (auto r = applyRhythmOp (p, { OpId::RhRotate, rp.cycleRotation }, sc))
            p = std::move (*r);
    // A leading rest is one segment: one more left turn puts an onset at 0.
    if (! p.onsets.empty() && p.onsets.front().onset > 0)
        if (auto r = applyRhythmOp (p, { OpId::RhRotate, 1 }, sc))
            p = std::move (*r);
    return p;
}

CycleResult unrollCycle (const PatternSpan& cycle, Tick hyperLength, Seam seam, Tick grid, Tick minIoi,
                         Explanation& ex)
{
    CycleResult res;
    res.span.length = hyperLength;
    const Tick len = cycle.length;
    if (len <= 0 || hyperLength <= 0)
        return res;
    const Tick minKeep = std::max (grid, minIoi);
    const int full = hyperLength / len;
    const Tick r = hyperLength % len;
    auto& out = res.span.onsets;

    // S-LUCAS2018: the cycle runs over the hypermeter and starts again at its boundary.
    for (int k = 0; k < full; ++k)
    {
        res.cycleStarts.push_back (k * len);
        for (auto o : cycle.onsets)
        {
            o.onset += k * len;
            out.push_back (std::move (o));
        }
    }

    if (r > 0)
    {
        const Tick base = full * len;
        switch (seam)
        {
            case Seam::Cut:     // S-LUCAS2018: cut off wherever the cycle happens to be
                res.cycleStarts.push_back (base);
                for (auto o : cycle.onsets)
                {
                    if (o.onset >= r)
                        break;
                    o.duration = std::min (o.duration, r - o.onset);
                    if (o.duration < minKeep)
                        continue;
                    o.onset += base;
                    out.push_back (std::move (o));
                }
                break;
            case Seam::Pad:     // PRAXIS
                if (! out.empty() && out.back().onset + out.back().duration == base)
                    out.back().duration = hyperLength - out.back().onset;
                break;
            case Seam::Blend:   // PRAXIS: the last r ticks of the cycle
            {
                const Tick from = len - r;
                for (auto o : cycle.onsets)
                {
                    const Tick end = o.onset + o.duration;
                    if (end <= from)
                        continue;
                    if (o.onset < from)
                    {
                        o.duration = end - from;
                        o.onset = from;
                        o.artic = static_cast<std::uint16_t> (o.artic & ~Accent);
                        if (o.duration < minKeep)
                            continue;
                    }
                    o.onset += base - from;
                    out.push_back (std::move (o));
                }
                break;
            }
        }
    }

    // PRAXIS (Lucas does not tie cycle starts to an accent): the onset at every cycle start is accented.
    for (auto& o : out)
        if (std::binary_search (res.cycleStarts.begin(), res.cycleStarts.end(), o.onset))
            o.artic = static_cast<std::uint16_t> (o.artic | Accent);

    ExplainEntry e { "rhythm", "polymeter.cycle", seam == Seam::Cut ? "S-LUCAS2018" : "PRAXIS", -1, {} };
    e.args["steps"] = std::to_string (grid > 0 ? len / grid : 0);
    e.args["copies"] = std::to_string (full);
    e.args["remainder"] = std::to_string (r);
    e.args["seam"] = enumName (seam);
    ex.push_back (std::move (e));
    return res;
}
}
