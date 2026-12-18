#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"

using namespace riff;

TEST_CASE ("a fourth genre needs a preset file only", "[extensibility]")
{
    const auto p = loadFixturePreset ("test-hardcore.json");
    test::checkHardProperties (p, 100);
    int withDBeat = 0;
    for (std::uint64_t seed = 1; seed <= 100; ++seed)
        withDBeat += test::hasEntry (test::coupled (p, seed).riff, "rhythm.cell", "cell", "d-beat") ? 1 : 0;
    REQUIRE (withDBeat >= 50);
}
