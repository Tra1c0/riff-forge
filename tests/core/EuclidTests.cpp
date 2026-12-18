#include <catch2/catch_test_macros.hpp>
#include <string>

#include "riffcore/Euclid.h"

using namespace riff;

namespace
{
std::string text (const std::vector<bool>& v)
{
    std::string s;
    for (const bool b : v)
        s += b ? 'x' : '.';
    return s;
}
}

TEST_CASE ("known Euclidean rhythms", "[euclid]")
{
    REQUIRE (text (euclid (3, 8)) == "x..x..x.");
    REQUIRE (text (euclid (5, 8)) == "x.x.xx.x");
    REQUIRE (text (euclid (2, 5)) == "x..x.");
    REQUIRE (text (euclid (4, 16)) == "x...x...x...x...");
    REQUIRE (text (euclid (3, 8, 3)) == "x..x.x..");
}

TEST_CASE ("Euclidean rhythms are maximally even and rotation is cyclic", "[euclid]")
{
    for (int n = 1; n <= 32; ++n)
        for (int k = 1; k <= n; ++k)
        {
            const auto v = euclid (k, n);
            std::vector<int> pos;
            for (int i = 0; i < n; ++i)
                if (v[static_cast<std::size_t> (i)])
                    pos.push_back (i);
            REQUIRE (static_cast<int> (pos.size()) == k);
            int lo = n, hi = 0;
            for (std::size_t i = 0; i < pos.size(); ++i)
            {
                const int d = i + 1 < pos.size() ? pos[i + 1] - pos[i] : pos.front() + n - pos[i];
                lo = std::min (lo, d);
                hi = std::max (hi, d);
            }
            REQUIRE (hi - lo <= 1);
            for (int r = -3; r <= 3; ++r)
                REQUIRE (euclid (k, n, r) == euclid (k, n, r + n));
        }
}

TEST_CASE ("euclidPattern has length and durations", "[euclid]")
{
    const auto p = euclidPattern (3, 8, 0, kSixteenth);
    REQUIRE (p.length == kHalf);
    REQUIRE (p.onsets.size() == 3);
    REQUIRE (p.onsets[0].duration == 3 * kSixteenth);
    REQUIRE (p.onsets[1].duration == 3 * kSixteenth);
    REQUIRE (p.onsets[2].duration == kEighth);
}
