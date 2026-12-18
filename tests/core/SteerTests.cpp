#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <vector>

#include "riffcore/MetricWeights.h"
#include "riffcore/Steer.h"

using namespace riff;

namespace
{
const std::vector<Bar>& oneBar()
{
    static const std::vector<Bar> bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    return bars;
}

SteerContext ctx (Tick minIoi = kSixteenth) { return { { oneBar(), {}, kSixteenth }, minIoi }; }

void requireSound (const PatternSpan& p, Tick length, Tick minIoi)
{
    REQUIRE (p.length == length);
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        REQUIRE (p.onsets[i].duration > 0);
        REQUIRE (p.onsets[i].onset + p.onsets[i].duration <= length);
        if (i > 0)
        {
            REQUIRE (p.onsets[i].onset - p.onsets[i - 1].onset >= minIoi);
            REQUIRE (p.onsets[i].onset >= p.onsets[i - 1].onset + p.onsets[i - 1].duration);
        }
    }
}
}

TEST_CASE ("every syncopation move syncopates and has an inverse", "[steer]")
{
    const auto c = ctx();
    const auto base = patternFromSteps ("x...x...x...x...", kSixteenth);
    const auto moves = syncopationMoves (base, c);
    REQUIRE_FALSE (moves.empty());
    for (const auto& m : moves)
    {
        auto p = base;
        const Tick old = p.onsets[static_cast<std::size_t> (m.onsetIndex)].onset;
        applyMove (p, m);
        REQUIRE (p.onsets.size() == base.onsets.size());
        REQUIRE (p.length == base.length);
        REQUIRE (lhlSyncopation (p, c.metric) > 0);
        const auto back = desyncopationMoves (p, c);
        const Move inverse { m.onsetIndex, old };
        REQUIRE (std::find (back.begin(), back.end(), inverse) != back.end());
        applyMove (p, inverse);
        REQUIRE (p == base);
    }
}

TEST_CASE ("moves stay inside one beat (Sioros & Guedes)", "[steer]")
{
    for (const auto& m : syncopationMoves (patternFromSteps ("x...x...x...x...", kSixteenth), ctx()))
        REQUIRE (m.newOnset % kQuarter != 0);
}

TEST_CASE ("all sixteenths have no moves", "[steer]")
{
    const auto p = patternFromSteps ("xxxxxxxxxxxxxxxx", kSixteenth);
    REQUIRE (syncopationMoves (p, ctx()).empty());
    REQUIRE (desyncopationMoves (p, ctx()).empty());
}

TEST_CASE ("steer reaches a syncopation target", "[steer]")
{
    RhythmParams rp;
    rp.syncopationTarget = 3;
    rp.syncopationTolerance = 1;
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        auto p = patternFromSteps ("x...x...x...x...", kSixteenth);
        Rng rng (seed, 0);
        Explanation ex;
        steer (p, ctx(), rp, rng, ex);
        const int l = lhlSyncopation (p, ctx().metric);
        REQUIRE (l >= 2);
        REQUIRE (l <= 4);
        requireSound (p, kWhole, kSixteenth);
    }
}

TEST_CASE ("steer reaches a density target", "[steer]")
{
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        Explanation ex;
        RhythmParams rp;
        rp.densityPermille = 250;
        auto a = patternFromSteps ("xxxxxxxxxxxxxxxx", kSixteenth);
        Rng r1 (seed, 0);
        steer (a, ctx(), rp, r1, ex);
        REQUIRE (a.onsets.size() >= 3);
        REQUIRE (a.onsets.size() <= 5);
        requireSound (a, kWhole, kSixteenth);

        rp.densityPermille = 1000;
        auto b = patternFromSteps ("x.......x.......", kSixteenth);
        Rng r2 (seed, 0);
        steer (b, ctx(), rp, r2, ex);
        REQUIRE (b.onsets.size() >= 15);
        requireSound (b, kWhole, kSixteenth);

        auto c = patternFromSteps ("x.......x.......", kSixteenth);
        Rng r3 (seed, 0);
        steer (c, ctx (kEighth), rp, r3, ex);
        REQUIRE (c.onsets.size() <= 8);
        requireSound (c, kWhole, kEighth);
    }
}

TEST_CASE ("forceOnsetCount", "[steer]")
{
    Explanation ex;
    Rng rng (1, 0);
    auto p = patternFromSteps ("x...x...x...x...", kSixteenth);
    REQUIRE (forceOnsetCount (p, ctx(), 10, rng, ex));
    REQUIRE (p.onsets.size() == 10);
    REQUIRE (forceOnsetCount (p, ctx(), 2, rng, ex));
    REQUIRE (p.onsets.size() == 2);
    REQUIRE (p.onsets.front().onset == 0);
    auto q = patternFromSteps ("x...x...x...x...", kSixteenth);
    REQUIRE_FALSE (forceOnsetCount (q, ctx(), 20, rng, ex));
}

TEST_CASE ("steer without targets changes nothing", "[steer]")
{
    const auto base = patternFromSteps ("x..x..x...x.x...", kSixteenth);
    auto p = base;
    Rng rng (1, 0);
    Explanation ex;
    steer (p, ctx(), RhythmParams {}, rng, ex);
    REQUIRE (p == base);
}
