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
    return buildCycle (preset().cells, RiffType::PedalTone, rp, kSixteenth, rng, ex);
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
        REQUIRE (c.length == 38640);
        REQUIRE_FALSE (c.onsets.empty());
        REQUIRE (c.onsets.front().onset == 0);
        requireSound (c, kSixteenth);
    }
}

TEST_CASE ("seam modes over an 8-bar hypermeter", "[polymeter]")
{
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto c = cycle (seed);
        Explanation ex;
        const auto cut = unrollCycle (c, 215040, Seam::Cut, kSixteenth, kSixteenth, ex);
        REQUIRE (cut.cycleStarts == std::vector<Tick> { 0, 38640, 77280, 115920, 154560, 193200 });
        REQUIRE (cut.span.length == 215040);
        for (const auto& o : cut.span.onsets)
            REQUIRE (o.onset + o.duration <= 215040);
        requireSound (cut.span, kSixteenth);
        for (const Tick s : cut.cycleStarts)
            REQUIRE (accentAt (cut.span, s));

        const auto pad = unrollCycle (c, 215040, Seam::Pad, kSixteenth, kSixteenth, ex);
        REQUIRE (pad.cycleStarts.size() == 5);
        for (const auto& o : pad.span.onsets)
            REQUIRE (o.onset < 193200);
        requireSound (pad.span, kSixteenth);

        const auto blend = unrollCycle (c, 215040, Seam::Blend, kSixteenth, kSixteenth, ex);
        REQUIRE (blend.cycleStarts.size() == 5);
        requireSound (blend.span, kSixteenth);
        std::vector<Tick> tail, expected;
        for (const auto& o : blend.span.onsets)
            if (o.onset > 193200)
                tail.push_back (o.onset);
        for (const auto& o : c.onsets)
            if (o.onset > 16800)
                expected.push_back (o.onset + 176400);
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
    const auto a = unrollCycle (c, 107520, Seam::Cut, kSixteenth, kSixteenth, ex);
    REQUIRE (a.cycleStarts.size() == 4);
    REQUIRE (unrollCycle (c, 107520, Seam::Pad, kSixteenth, kSixteenth, ex).span == a.span);
    REQUIRE (unrollCycle (c, 107520, Seam::Blend, kSixteenth, kSixteenth, ex).span == a.span);
}
