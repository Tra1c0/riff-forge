#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <vector>

#include "riffcore/Polymeter.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
const Preset& preset()
{
    static const Preset p = loadFixturePreset ("rhythm-test.json");
    return p;
}

PatternSpan cycle (std::uint64_t seed, int steps = 23)
{
    RhythmParams rp;
    rp.cycleSteps = steps;
    auto rng = substream (seed, Stage::Polymeter, 0);
    Explanation ex;
    return buildCycle (preset().cells, RiffType::PedalTone, rp, 240, rng, ex);
}

void requireSound (const PatternSpan& p, Tick minIoi)
{
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        REQUIRE (p.onsets[i].duration > 0);
        REQUIRE (p.onsets[i].onset + p.onsets[i].duration <= p.length);
        if (i > 0)
        {
            REQUIRE (p.onsets[i].onset >= p.onsets[i - 1].onset + p.onsets[i - 1].duration);
            REQUIRE (p.onsets[i].onset - p.onsets[i - 1].onset >= minIoi);
        }
    }
}

bool accentAt (const PatternSpan& p, Tick t)
{
    for (const auto& o : p.onsets)
        if (o.onset == t)
            return (o.artic & Accent) != 0;
    return false;
}
}

TEST_CASE ("buildCycle starts with an onset and has the cycle length", "[polymeter]")
{
    for (std::uint64_t seed = 1; seed <= 100; ++seed)
    {
        const auto c = cycle (seed);
        REQUIRE (c.length == 5520);
        REQUIRE_FALSE (c.onsets.empty());
        REQUIRE (c.onsets.front().onset == 0);
        requireSound (c, 240);
    }
}

TEST_CASE ("seam modes over an 8-bar hypermeter", "[polymeter]")
{
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto c = cycle (seed);
        Explanation ex;
        const auto cut = unrollCycle (c, 30720, Seam::Cut, 240, 240, ex);
        REQUIRE (cut.cycleStarts == std::vector<Tick> { 0, 5520, 11040, 16560, 22080, 27600 });
        REQUIRE (cut.span.length == 30720);
        for (const auto& o : cut.span.onsets)
            REQUIRE (o.onset + o.duration <= 30720);
        requireSound (cut.span, 240);
        for (const Tick s : cut.cycleStarts)
            REQUIRE (accentAt (cut.span, s));

        const auto pad = unrollCycle (c, 30720, Seam::Pad, 240, 240, ex);
        REQUIRE (pad.cycleStarts.size() == 5);
        for (const auto& o : pad.span.onsets)
            REQUIRE (o.onset < 27600);
        requireSound (pad.span, 240);

        const auto blend = unrollCycle (c, 30720, Seam::Blend, 240, 240, ex);
        REQUIRE (blend.cycleStarts.size() == 5);
        requireSound (blend.span, 240);
        std::vector<Tick> tail, expected;
        for (const auto& o : blend.span.onsets)
            if (o.onset > 27600)
                tail.push_back (o.onset);
        for (const auto& o : c.onsets)
            if (o.onset > 2400)
                expected.push_back (o.onset + 25200);
        REQUIRE (tail == expected);
        for (const Tick s : blend.cycleStarts)
            REQUIRE (accentAt (blend.span, s));
        REQUIRE (std::any_of (ex.begin(), ex.end(), [] (const ExplainEntry& e) { return e.ruleId == "polymeter.cycle"; }));
    }
}

TEST_CASE ("without remainder all seams are equal", "[polymeter]")
{
    const auto c = cycle (7, 16);
    Explanation ex;
    const auto a = unrollCycle (c, 15360, Seam::Cut, 240, 240, ex);
    REQUIRE (a.cycleStarts.size() == 4);
    REQUIRE (unrollCycle (c, 15360, Seam::Pad, 240, 240, ex).span == a.span);
    REQUIRE (unrollCycle (c, 15360, Seam::Blend, 240, 240, ex).span == a.span);
}
