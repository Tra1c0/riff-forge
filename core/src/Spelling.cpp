#include "riffcore/Spelling.h"

#include <algorithm>
#include <numeric>

namespace riff
{
namespace
{
struct Value { Tick ticks; int type; int dots; };

// Straight values, largest first (PRAXIS); multiples of 3 are single-dotted.
constexpr Value kStraight[] = { { kWhole, 1, 0 }, { kHalf * 3 / 2, 2, 1 }, { kHalf, 2, 0 }, { kQuarter * 3 / 2, 4, 1 },
                                { kQuarter, 4, 0 }, { kEighth * 3 / 2, 8, 1 }, { kEighth, 8, 0 }, { kSixteenth * 3 / 2, 16, 1 },
                                { kSixteenth, 16, 0 }, { k32nd * 3 / 2, 32, 1 }, { k32nd, 32, 0 } };
// Triplet values: three of them fill the next larger straight value.
constexpr Value kTriplet[] = { { kHalf / 3, 4, 0 }, { kQuarter / 3, 8, 0 }, { kEighth / 3, 16, 0 }, { kSixteenth / 3, 32, 0 } };

void decompose (std::vector<Glyph>& out, Tick on, Tick len, Tick offsetInBeat, int eventIndex)
{
    const bool triplet = len % k32nd != 0 || offsetInBeat % k32nd != 0;
    Tick pos = on;
    Tick left = len;
    const auto table = triplet ? std::span<const Value> (kTriplet) : std::span<const Value> (kStraight);
    for (const auto& v : table)
        while (left >= v.ticks)
        {
            Glyph g;
            g.onset = pos;
            g.duration = v.ticks;
            g.eventIndex = eventIndex;
            g.type = v.type;
            g.dots = v.dots;
            g.triplet = triplet;
            out.push_back (g);
            pos += v.ticks;
            left -= v.ticks;
        }
    if (left > 0)
    {
        Glyph g;                                  // remainder fits no value
        g.onset = pos;
        g.duration = left;
        g.eventIndex = eventIndex;
        g.type = 32;
        g.triplet = triplet;
        g.irregular = true;
        out.push_back (g);
    }
}
}

std::string typeName (int type)
{
    switch (type)
    {
        case 1: return "whole";
        case 2: return "half";
        case 4: return "quarter";
        case 8: return "eighth";
        case 16: return "16th";
        default: return "32nd";
    }
}

std::vector<NotatedBar> spell (const Riff& riff)
{
    std::vector<NotatedBar> bars;
    for (const auto& b : riff.bars)
        bars.push_back ({ b.sig, b.start, {} });
    if (bars.empty())
        return bars;

    std::vector<int> order (riff.events.size());
    std::iota (order.begin(), order.end(), 0);
    std::stable_sort (order.begin(), order.end(), [&] (int a, int b) { return riff.events[static_cast<std::size_t> (a)].onset
                                                                           < riff.events[static_cast<std::size_t> (b)].onset; });

    // Sections: events and the gaps between them.
    struct Section { Tick from, to; int event; };
    std::vector<Section> sections;
    Tick cursor = 0;
    const Tick end = riff.length();
    for (std::size_t k = 0; k < order.size(); ++k)
    {
        const int i = order[k];
        const auto& e = riff.events[static_cast<std::size_t> (i)];
        if (e.onset > cursor)
            sections.push_back ({ cursor, e.onset, -1 });
        Tick to = e.onset + e.duration;
        if (k + 1 < order.size())
            to = std::min (to, riff.events[static_cast<std::size_t> (order[k + 1])].onset);
        if (to > e.onset)
            sections.push_back ({ e.onset, to, i });
        cursor = std::max (cursor, to);
    }
    if (cursor < end)
        sections.push_back ({ cursor, end, -1 });

    for (const auto& s : sections)
        for (auto& bar : bars)
        {
            const Tick barEnd = bar.start + bar.sig.barTicks();
            const Tick from = std::max (s.from, bar.start);
            const Tick to = std::min (s.to, barEnd);
            if (from >= to)
                continue;
            const Tick beat = bar.sig.beatTicks();
            const Tick offset = (from - bar.start) % beat;
            const Tick nextBeat = from + (beat - offset);
            if (offset != 0 && to > nextBeat)
            {
                decompose (bar.glyphs, from, nextBeat - from, offset, s.event);
                decompose (bar.glyphs, nextBeat, to - nextBeat, 0, s.event);
            }
            else
                decompose (bar.glyphs, from, to - from, offset, s.event);
        }

    // Ties between neighbouring glyphs of one event, also across bar lines.
    Glyph* prev = nullptr;
    for (auto& bar : bars)
        for (auto& g : bar.glyphs)
        {
            if (prev != nullptr && g.eventIndex >= 0 && prev->eventIndex == g.eventIndex)
            {
                prev->tieToNext = true;
                g.tieFromPrev = true;
            }
            prev = &g;
        }
    return bars;
}
}
