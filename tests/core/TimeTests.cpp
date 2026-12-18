#include <catch2/catch_test_macros.hpp>
#include <array>
#include <vector>

#include "riffcore/Time.h"

using namespace riff;

TEST_CASE ("bar and beat ticks", "[time]")
{
    REQUIRE (TimeSig { 7, 8 }.barTicks() == 23520);
    REQUIRE (TimeSig { 4, 4 }.barTicks() == kWhole);
    REQUIRE (TimeSig { 7, 8 }.beatTicks() == kEighth);
}

TEST_CASE ("duration tokens", "[time]")
{
    REQUIRE (parseDuration ("1") == kWhole);
    REQUIRE (parseDuration ("2") == kHalf);
    REQUIRE (parseDuration ("4") == kQuarter);
    REQUIRE (parseDuration ("8") == kEighth);
    REQUIRE (parseDuration ("16") == kSixteenth);
    REQUIRE (parseDuration ("32") == k32nd);
    REQUIRE (parseDuration ("8d") == 5040);
    REQUIRE (parseDuration ("8t") == kEighthTriplet);
    REQUIRE (parseDuration ("16t") == kSixteenthTriplet);
    REQUIRE (parseDuration ("#4200") == 4200);
    REQUIRE_FALSE (parseDuration ("7").has_value());
    REQUIRE_FALSE (parseDuration ("").has_value());
    REQUIRE_FALSE (parseDuration ("#").has_value());
    REQUIRE_FALSE (parseDuration ("#x").has_value());
    REQUIRE_FALSE (parseDuration ("d").has_value());

    REQUIRE (durationToken (5040) == "8d");
    REQUIRE (durationToken (4200) == "#4200");
    REQUIRE (durationToken (kEighthTriplet) == "8t");
    for (const char* t : { "1", "2", "4", "8", "16", "32", "8d", "8t", "16t", "4d", "4t" })
        REQUIRE (durationToken (*parseDuration (t)) == t);
}

TEST_CASE ("default and custom groupings", "[time]")
{
    REQUIRE (makeMeter ({ 7, 8 }).grouping == std::vector<int> { 2, 2, 3 });
    const std::array<int, 3> g { 3, 2, 2 };
    REQUIRE (makeMeter ({ 7, 8 }, g).grouping == std::vector<int> { 3, 2, 2 });
    const std::array<int, 2> bad { 4, 4 };
    REQUIRE (makeMeter ({ 7, 8 }, bad).grouping == std::vector<int> { 2, 2, 3 });
    REQUIRE (makeMeter ({ 4, 4 }).grouping == std::vector<int> { 2, 2 });
    REQUIRE (makeMeter ({ 5, 4 }).grouping == std::vector<int> { 3, 2 });
    REQUIRE (makeMeter ({ 13, 8 }).grouping == std::vector<int> { 3, 3, 3, 2, 2 });
    REQUIRE (makeMeter ({ 15, 8 }).grouping == std::vector<int> { 2, 2, 2, 2, 2, 2, 3 });
    REQUIRE (makeMeter ({ 1, 4 }).grouping == std::vector<int> { 1 });
}

TEST_CASE ("layoutBars repeats the pattern", "[time]")
{
    const std::array<TimeSig, 2> p { TimeSig { 4, 4 }, TimeSig { 7, 8 } };
    const auto bars = layoutBars (p, 3);
    REQUIRE (bars.size() == 3);
    REQUIRE (bars[0].start == 0);
    REQUIRE (bars[1].start == kWhole);
    REQUIRE (bars[2].start == 50400);
    REQUIRE (bars[2].sig == TimeSig { 4, 4 });
}
