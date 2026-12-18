#include "riffcore/Ops.h"

#include <algorithm>
#include <cstdlib>

namespace riff
{
namespace
{
struct Segment
{
    Tick duration = 0;
    bool rest = true;
    std::uint16_t artic = 0;
    std::string cellId;
};

std::vector<Segment> toSegments (const PatternSpan& p)
{
    std::vector<Segment> s;
    Tick pos = 0;
    for (const auto& o : p.onsets)
    {
        if (o.onset > pos)
            s.push_back ({ o.onset - pos, true, 0, {} });
        s.push_back ({ o.duration, false, o.artic, o.cellId });
        pos = o.onset + o.duration;
    }
    if (p.length > pos)
        s.push_back ({ p.length - pos, true, 0, {} });
    return s;
}

/** Lays the segments out from 0, cuts at length; a cut note shorter than minKeep becomes a rest. */
PatternSpan fromSegments (const std::vector<Segment>& segs, Tick length, Tick minKeep)
{
    PatternSpan p;
    p.length = length;
    Tick pos = 0;
    for (const auto& s : segs)
    {
        if (pos >= length)
            break;
        const Tick d = std::min (s.duration, length - pos);
        const bool cut = d < s.duration;
        if (! s.rest && ! (cut && d < minKeep))
            p.onsets.push_back ({ pos, d, s.artic, s.cellId });
        pos += s.duration;
    }
    return p;
}

bool valid (const PatternSpan& p, Tick minIoi)
{
    for (std::size_t i = 1; i < p.onsets.size(); ++i)
        if (p.onsets[i].onset - p.onsets[i - 1].onset < minIoi)
            return false;
    return ! p.onsets.empty();
}
}

std::optional<PatternSpan> applyRhythmOp (const PatternSpan& in, Op op, const SteerContext& c)
{
    if (! isRhythmOp (op.id) || in.onsets.empty() || in.length <= 0)
        return std::nullopt;
    const Tick grid = c.metric.grid;
    const Tick minKeep = std::max (grid, c.minIoi);
    auto segs = toSegments (in);
    const int n = static_cast<int> (segs.size());
    std::optional<PatternSpan> out;
    switch (op.id)
    {
        case OpId::RhRotate:        // S-LUCAS2018
        {
            const int r = ((op.a % n) + n) % n;
            std::rotate (segs.begin(), segs.begin() + r, segs.end());
            out = fromSegments (segs, in.length, 0);
            break;
        }
        case OpId::RhDisplace:      // S-LUCAS2018, S-GARZA2021
        {
            if (op.a <= 0 || grid <= 0 || op.a % grid != 0 || op.a >= in.length)
                return std::nullopt;
            segs.insert (segs.begin(), Segment { op.a, true, 0, {} });
            out = fromSegments (segs, in.length, minKeep);
            break;
        }
        case OpId::RhAugment:       // PRAXIS
        {
            for (auto& s : segs)
                s.duration *= 2;
            out = fromSegments (segs, in.length, minKeep);
            break;
        }
        case OpId::RhDiminish:      // PRAXIS
        {
            if (in.length % 2 != 0)
                return std::nullopt;
            for (auto& s : segs)
            {
                if (s.duration % 2 != 0)
                    return std::nullopt;
                s.duration /= 2;
            }
            auto twice = segs;
            twice.insert (twice.end(), segs.begin(), segs.end());
            out = fromSegments (twice, in.length, 0);
            break;
        }
        case OpId::RhFragment:      // PRAXIS
        {
            if (op.a < 1 || op.a > n)
                return std::nullopt;
            std::vector<Segment> frag (segs.begin(), segs.begin() + op.a);
            Tick fragLen = 0;
            for (const auto& s : frag)
                fragLen += s.duration;
            std::vector<Segment> rep;
            for (Tick t = 0; t < in.length; t += fragLen)
                rep.insert (rep.end(), frag.begin(), frag.end());
            out = fromSegments (rep, in.length, minKeep);
            break;
        }
        case OpId::RhSiorosSync:    // S-SIOROS2014
        case OpId::RhSiorosDesync:
        {
            const auto moves = op.id == OpId::RhSiorosSync ? syncopationMoves (in, c) : desyncopationMoves (in, c);
            if (moves.empty())
                return std::nullopt;
            const int count = static_cast<int> (moves.size());
            PatternSpan p = in;
            applyMove (p, moves[static_cast<std::size_t> (((op.a % count) + count) % count)]);
            out = p;
            break;
        }
        default:
            return std::nullopt;
    }
    if (! out || ! valid (*out, c.minIoi))
        return std::nullopt;
    return out;
}

namespace
{
int snap (int d, std::span<const int> candidates)
{
    if (candidates.empty())
        return d;
    int best = candidates.front();
    for (int c : candidates)
    {
        const int dist = std::abs (c - d);
        const int bestDist = std::abs (best - d);
        if (dist < bestDist || (dist == bestDist && c < best))
            best = c;
    }
    return best;
}
}

PitchCell applyPitchOp (const PitchCell& cell, Op op, std::span<const int> candidates)
{
    const auto& in = cell.degrees;
    const std::size_t n = in.size();
    PitchCell out;
    out.degrees.reserve (n);
    switch (op.id)
    {
        case OpId::PiSequence:
            for (int d : in)
                out.degrees.push_back (snap (d + op.a, candidates));
            break;
        case OpId::PiInvert:
            for (int d : in)
                out.degrees.push_back (snap (2 * op.a - d, candidates));
            break;
        case OpId::PiRetrograde:
            out.degrees.assign (in.rbegin(), in.rend());
            break;
        case OpId::PiAugment:
            for (std::size_t i = 0; i < n; ++i)
                out.degrees.push_back (in[i / 2]);
            break;
        case OpId::PiFragment:
        {
            const std::size_t k = std::clamp<std::size_t> (static_cast<std::size_t> (std::max (1, op.a)), 1, std::max<std::size_t> (1, n));
            for (std::size_t i = 0; i < n; ++i)
                out.degrees.push_back (in[i % k]);
            break;
        }
        default:
            return cell;
    }
    return out;
}

std::optional<Op> inverseOf (Op op)
{
    switch (op.id)
    {
        case OpId::RhRotate: return Op { OpId::RhRotate, -op.a };
        case OpId::PiSequence: return Op { OpId::PiSequence, -op.a };
        case OpId::PiInvert: return op;
        case OpId::PiRetrograde: return op;
        default: return std::nullopt;
    }
}

std::string opName (OpId id)
{
    switch (id)
    {
        case OpId::RhRotate: return "rotate";
        case OpId::RhDisplace: return "displace";
        case OpId::RhAugment: return "augment";
        case OpId::RhDiminish: return "diminish";
        case OpId::RhFragment: return "fragment";
        case OpId::RhSiorosSync: return "sioros-sync";
        case OpId::RhSiorosDesync: return "sioros-desync";
        case OpId::PiSequence: return "sequence";
        case OpId::PiInvert: return "invert";
        case OpId::PiRetrograde: return "retrograde";
        case OpId::PiAugment: return "pitch-augment";
        case OpId::PiFragment: return "pitch-fragment";
    }
    return "unknown";
}
}
