#include "riffcore/Ops.h"

#include <algorithm>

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

std::optional<Op> inverseOf (Op op)
{
    if (op.id == OpId::RhRotate)
        return Op { OpId::RhRotate, -op.a };
    return std::nullopt;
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
