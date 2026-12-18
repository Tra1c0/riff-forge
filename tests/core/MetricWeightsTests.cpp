#include <catch2/catch_test_macros.hpp>
#include <array>
#include <vector>

#include "riffcore/MetricWeights.h"

using namespace riff;

TEST_CASE ("4/4 on a sixteenth grid has the standard LHL weights", "[weights]")
{
    const auto w = riff::metricWeights (riff::makeMeter ({ 4, 4 }), 240);
    REQUIRE (w == std::vector<int> { 0,-4,-3,-4,-2,-4,-3,-4,-1,-4,-3,-4,-2,-4,-3,-4 });
}

TEST_CASE ("weights for other meters and grids", "[weights]")
{
    REQUIRE (metricWeights (makeMeter ({ 4, 4 }), 480) == std::vector<int> { 0,-3,-2,-3,-1,-3,-2,-3 });
    const std::array<int, 3> g223 { 2, 2, 3 };
    REQUIRE (metricWeights (makeMeter ({ 7, 8 }, g223), 240)
             == std::vector<int> { 0,-3,-2,-3,-1,-3,-2,-3,-1,-3,-2,-3,-2,-3 });
    REQUIRE (metricWeights (makeMeter ({ 3, 4 }), 480) == std::vector<int> { 0,-3,-2,-3,-2,-3 });
    REQUIRE (metricWeights (makeMeter ({ 4, 4 }), 320) == std::vector<int> { 0,-3,-3,-2,-3,-3,-1,-3,-3,-2,-3,-3 });
    const auto w160 = metricWeights (makeMeter ({ 4, 4 }), 160);
    REQUIRE (w160.size() == 24);
    REQUIRE (std::vector<int> (w160.begin(), w160.begin() + 6) == std::vector<int> { 0,-4,-4,-3,-4,-4 });
}

TEST_CASE ("grid that does not fit the meter gives no weights", "[weights]")
{
    REQUIRE_FALSE (gridFitsMeter (makeMeter ({ 7, 8 }), 320));
    REQUIRE (metricWeights (makeMeter ({ 7, 8 }), 320).empty());
    REQUIRE (gridFitsMeter (makeMeter ({ 4, 4 }), 240));
}

TEST_CASE ("weightAt walks over mixed bars and wraps", "[weights]")
{
    const std::array<TimeSig, 2> sigs { TimeSig { 4, 4 }, TimeSig { 7, 8 } };
    const auto bars = layoutBars (sigs, 2);
    REQUIRE (weightAt (bars, {}, 240, 3840) == 0);
    REQUIRE (weightAt (bars, {}, 240, 3840 + 960) == -1);
    REQUIRE (weightAt (bars, {}, 240, 3840 + 3360) == 0);      // wraps to tick 0
    REQUIRE (weightAt (bars, {}, 240, 3840 + 3360 + 240) == -4);
    REQUIRE (beatLevelWeight() == -2);
}

TEST_CASE ("analysis grid is the gcd of ticks and beat", "[weights]")
{
    const std::array<Tick, 2> t { 240, 160 };
    REQUIRE (analysisGrid (t, 960) == 80);
}
