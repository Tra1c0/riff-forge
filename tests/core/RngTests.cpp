#include <catch2/catch_test_macros.hpp>
#include <array>

#include "riffcore/Rng.h"

TEST_CASE ("pcg32 matches the reference output for seed 42 stream 54", "[rng]")
{
    riff::Rng r (42u, 54u);
    REQUIRE (r.next() == 0xa15c02b7u);
    REQUIRE (r.next() == 0x7b47f409u);
    REQUIRE (r.next() == 0xba1d3330u);
    REQUIRE (r.next() == 0x83d2f293u);
    REQUIRE (r.next() == 0xbfa4784bu);
}

TEST_CASE ("below stays in range and covers every value", "[rng]")
{
    riff::Rng r (1u, 1u);
    std::array<int, 7> counts {};
    for (int i = 0; i < 10000; ++i)
    {
        const auto v = r.below (7);
        REQUIRE (v < 7u);
        ++counts[v];
    }
    for (const int c : counts)
        REQUIRE (c >= 1000);
}

TEST_CASE ("range is inclusive", "[rng]")
{
    riff::Rng r (3u, 4u);
    bool lo = false, hi = false;
    for (int i = 0; i < 1000; ++i)
    {
        const int v = r.range (-2, 2);
        REQUIRE (v >= -2);
        REQUIRE (v <= 2);
        lo = lo || v == -2;
        hi = hi || v == 2;
    }
    REQUIRE (lo);
    REQUIRE (hi);
}

TEST_CASE ("pick honours weights", "[rng]")
{
    riff::Rng r (5u, 5u);
    const std::array<int, 3> w { 0, 5, 0 };
    for (int i = 0; i < 100; ++i)
        REQUIRE (r.pick (w) == 1);

    const std::array<int, 2> zero { 0, 0 };
    REQUIRE (r.pick (zero) == 0);

    const std::array<int, 3> neg { -4, 0, 3 };
    for (int i = 0; i < 100; ++i)
        REQUIRE (r.pick (neg) == 2);
}

TEST_CASE ("chance bounds", "[rng]")
{
    riff::Rng r (7u, 7u);
    for (int i = 0; i < 1000; ++i)
    {
        REQUIRE_FALSE (r.chance (0));
        REQUIRE (r.chance (1000));
    }
}

TEST_CASE ("substreams are reproducible and distinct", "[rng]")
{
    auto a = riff::substream (9, riff::Stage::PitchCell, 3);
    auto b = riff::substream (9, riff::Stage::PitchCell, 3);
    auto c = riff::substream (9, riff::Stage::PitchCell, 4);
    bool differs = false;
    for (int i = 0; i < 4; ++i)
    {
        const auto x = a.next();
        REQUIRE (x == b.next());
        differs = differs || x != c.next();
    }
    REQUIRE (differs);
}
