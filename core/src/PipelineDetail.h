#pragma once

// Helpers shared by the pipeline, regeneration and recipes; not part of the public interface.

#include <cstdint>
#include <span>
#include <vector>

#include "riffcore/Form.h"
#include "riffcore/Model.h"

namespace riff::detail
{
inline constexpr std::uint16_t kLegato = SlideIn | HammerOn | PullOff;
inline constexpr std::uint16_t kDecorations = kLegato | Bend | Pinch | Tap | Dead;

inline int barIndexAt (std::span<const Bar> bars, Tick t)
{
    int idx = 0;
    for (std::size_t i = 0; i < bars.size(); ++i)
        if (bars[i].start <= t)
            idx = static_cast<int> (i);
    return idx;
}

/** A slide, hammer-on or pull-off needs a matching predecessor on the same string. */
inline void dropBrokenLegato (std::vector<Event>& events)
{
    for (std::size_t i = 0; i < events.size(); ++i)
    {
        auto& e = events[i];
        if ((e.artic & (kLegato | Tap)) == 0)
            continue;
        const Event* p = i > 0 ? &events[i - 1] : nullptr;
        const bool pair = p != nullptr && p->notes.size() == 1 && e.notes.size() == 1
                          && p->notes[0].string == e.notes[0].string;
        const int diff = pair ? e.notes[0].fret - p->notes[0].fret : 0;
        const bool ok = pair && diff != 0 && ! ((e.artic & HammerOn) && diff < 0) && ! ((e.artic & PullOff) && diff > 0);
        if (! ok)
            e.artic = static_cast<std::uint16_t> (e.artic & ~(kLegato | Tap));
    }
}

/** Entries that stay when finish runs again: it writes fretboard, technique and drums anew. */
template <class Keep> Explanation keepEntries (const Explanation& ex, Keep keep)
{
    Explanation out;
    for (const auto& e : ex)
        if (e.stage != "fretboard" && e.stage != "technique" && e.stage != "drums"
            && e.ruleId != "pitch.pedal.openString" && keep (e))
            out.push_back (e);
    return out;
}

inline void append (Explanation& dst, const Explanation& src) { dst.insert (dst.end(), src.begin(), src.end()); }

inline void assignSlots (RhythmLayer& r)
{
    r.slotOfOnset.clear();
    for (const auto& o : r.onsets)
    {
        int slot = 0;
        for (std::size_t s = 0; s < r.slots.size(); ++s)
            if (o.onset >= r.slots[s].start)
                slot = static_cast<int> (s);
        r.slotOfOnset.push_back (slot);
    }
}
}
