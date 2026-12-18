#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <vector>

#include "riffcore/RhythmMetrics.h"

using namespace riff;

namespace
{
MetricContext barsOf (const std::vector<TimeSig>& sigs, Tick grid)
{
    static std::vector<std::vector<Bar>> storage;
    storage.push_back (layoutBars (sigs, static_cast<int> (sigs.size())));
    return { storage.back(), {}, grid };
}

MetricContext oneBarOfFourFour (Tick grid) { return barsOf ({ { 4, 4 } }, grid); }
}

TEST_CASE ("patternFromSteps gives durations to the next onset", "[rmetrics]")
{
    const auto p = patternFromSteps ("x..x", 240);
    REQUIRE (p.length == 960);
    REQUIRE (p.onsets.size() == 2);
    REQUIRE (p.onsets[0].duration == 720);
    REQUIRE (p.onsets[1].duration == 240);
}

TEST_CASE ("son clave has LHL 4 and WNBD 2.8", "[rmetrics]")
{
    const auto p = riff::patternFromSteps ("x..x..x...x.x...", 240);
    REQUIRE (riff::lhlSyncopation (p, oneBarOfFourFour (240)) == 4);
    REQUIRE (riff::wnbd (p, oneBarOfFourFour (240)) == Catch::Approx (2.8).margin (1.0e-9));
}

TEST_CASE ("LHL and WNBD of plain and offbeat patterns", "[rmetrics]")
{
    const auto ctx = oneBarOfFourFour (240);
    const auto quarters = patternFromSteps ("x...x...x...x...", 240);
    REQUIRE (lhlSyncopation (quarters, ctx) == 0);
    REQUIRE (wnbd (quarters, ctx) == Catch::Approx (0.0).margin (1.0e-9));
    REQUIRE (lhlSyncopation (patternFromSteps ("xxxxxxxxxxxxxxxx", 240), ctx) == 0);
    const auto off = patternFromSteps ("..x...x...x...x.", 240);
    REQUIRE (lhlSyncopation (off, ctx) == 7);
    REQUIRE (wnbd (off, ctx) == Catch::Approx (4.0).margin (1.0e-9));
    REQUIRE (lhlPerBar (off, ctx) == Catch::Approx (7.0));
}

TEST_CASE ("IOI entropy", "[rmetrics]")
{
    REQUIRE (ioiEntropy (patternFromSteps ("x.xxx.xxx.xxx.xx", 240)) == Catch::Approx (0.9183).margin (1.0e-4));
    REQUIRE (ioiEntropy (patternFromSteps ("x...x...x...x...", 240)) == Catch::Approx (0.0).margin (1.0e-12));
}

TEST_CASE ("groove consistency", "[rmetrics]")
{
    const auto two = barsOf ({ { 4, 4 }, { 4, 4 } }, 240);
    REQUIRE (grooveConsistency (patternFromSteps ("x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 240), two) == Catch::Approx (1.0));
    REQUIRE (grooveConsistency (patternFromSteps ("x.x.x.x.x.x.x.x.xxx.x.x.x.x.x.xx", 240), two) == Catch::Approx (0.875));
    const auto mixed = barsOf ({ { 4, 4 }, { 7, 8 } }, 240);
    REQUIRE (grooveConsistency (patternFromSteps ("x.x.x.x.x.x.x.x.x.x.x.x.x.x.", 240), mixed) == Catch::Approx (1.0));
}

TEST_CASE ("LHL counts every merged rest, not only the strongest (Fitch & Rosenfeld appendix)", "[rmetrics]")
{
    // Onset 3 (-4): rest 4 (-2) adds 2. Onset 6 (-3): rest unit at 8 (-1) adds 2, next bar start (0) adds 3.
    REQUIRE (lhlSyncopation (patternFromSteps ("...x..x.........", 240), oneBarOfFourFour (240)) == 7);
}
