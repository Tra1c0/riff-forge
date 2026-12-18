#pragma once

#include <string>
#include <vector>

#include "riffcore/Generate.h"

namespace riff::test
{
/** First violated property of a generated riff (phase 4 plan, P4.1); empty = all hold. */
inline std::string propertyDefect (const Result& r, const Request& request)
{
    const Riff& riff = r.riff;
    if (const auto v = checkInvariants (riff); ! v.empty())
        return v.front();
    if (! r.playability.playable())
        return "not playable";
    Explanation scratch;
    const auto prep = prepare (request, scratch);
    if (riff.bars != prep.bars)
        return "wrong bars";
    for (const auto& e : riff.explanation)
    {
        if (e.ruleId == "pipeline.playabilityDefect")
            return "playability defect";
        if (e.source.empty())
            return "entry without source: " + e.ruleId;
    }
    const bool cyclic = ! r.layers.rhythm.cycleStarts.empty();
    for (std::size_t i = 0; i < riff.events.size(); ++i)
    {
        const auto& e = riff.events[i];
        if (i > 0 && e.onset - riff.events[i - 1].onset < prep.minIoi)
            return "attacks too close at event " + std::to_string (i);
        if (r.layers.hasPitch != ! e.notes.empty())
            return "notes do not match the mode at event " + std::to_string (i);
        for (const auto& n : e.notes)
            if (n.string < 0 || n.fret < 0)
                return "unsolved note at event " + std::to_string (i);
        if (! cyclic)
            for (const auto& b : riff.bars)
                if (e.onset < b.start && e.onset + e.duration > b.start)
                    return "event " + std::to_string (i) + " crosses a bar line";
    }
    return {};
}

/** Runs check (i) for i in [0, n); returns the non-empty messages. One REQUIRE for thousands of riffs. */
template <class Check>
std::vector<std::string> collectDefects (std::size_t n, Check check)
{
    std::vector<std::string> results;
    for (std::size_t i = 0; i < n; ++i)
        if (auto s = check (i); ! s.empty())
            results.push_back (std::move (s));
    return results;
}

/** One string for REQUIRE (firstOf (...) == ""). */
inline std::string firstOf (const std::vector<std::string>& defects)
{
    return defects.empty() ? std::string() : std::to_string (defects.size()) + " defects, first: " + defects.front();
}
}
