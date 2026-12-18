#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include "riffcore/Ops.h"

using namespace riff;

namespace
{
const PitchCell kZ { { 0, 3, 5, 7 } };

std::vector<int> chromaticK()
{
    std::vector<int> k;
    for (int i = 0; i <= 12; ++i)
        k.push_back (i);
    return k;
}

PitchCell run (const PitchCell& c, OpId id, int a, const std::vector<int>& k)
{
    return applyPitchOp (c, Op { id, a }, k);
}
}

TEST_CASE ("pitch operators on a chromatic candidate set", "[pops]")
{
    const auto k = chromaticK();
    REQUIRE (run (kZ, OpId::PiSequence, 2, k).degrees == std::vector<int> { 2, 5, 7, 9 });
    REQUIRE (run (kZ, OpId::PiInvert, 3, k).degrees == std::vector<int> { 6, 3, 1, 0 });
    REQUIRE (run (kZ, OpId::PiRetrograde, 0, k).degrees == std::vector<int> { 7, 5, 3, 0 });
    REQUIRE (run (kZ, OpId::PiAugment, 0, k).degrees == std::vector<int> { 0, 0, 3, 3 });
    REQUIRE (run (kZ, OpId::PiFragment, 2, k).degrees == std::vector<int> { 0, 3, 0, 3 });
    REQUIRE (run (run (kZ, OpId::PiRetrograde, 0, k), OpId::PiRetrograde, 0, k) == kZ);
    REQUIRE (run (run (kZ, OpId::PiSequence, 2, k), OpId::PiSequence, -2, k) == kZ);
}

TEST_CASE ("pitch operators snap to the nearest candidate, lower on ties", "[pops]")
{
    const std::vector<int> k { 0, 2, 3, 5, 7, 8, 10, 12 };
    REQUIRE (run (kZ, OpId::PiSequence, 1, k).degrees == std::vector<int> { 0, 3, 5, 8 });
}

TEST_CASE ("pitch operator results keep the length and use only candidates", "[pops]")
{
    const std::vector<int> k { 0, 2, 3, 5, 7, 8, 10, 12 };
    for (OpId id : { OpId::PiSequence, OpId::PiInvert, OpId::PiRetrograde, OpId::PiAugment, OpId::PiFragment })
        for (int a : { -5, 1, 2, 3, 7 })
        {
            const auto r = run (kZ, id, a, k);
            REQUIRE (r.degrees.size() == kZ.degrees.size());
            for (int d : r.degrees)
                REQUIRE (std::find (k.begin(), k.end(), d) != k.end());
        }
}

TEST_CASE ("inverses of pitch operators", "[pops]")
{
    const auto inv = inverseOf (Op { OpId::PiInvert, 3 });
    REQUIRE (inv.has_value());
    REQUIRE (*inv == Op { OpId::PiInvert, 3 });
    const auto seq = inverseOf (Op { OpId::PiSequence, 2 });
    REQUIRE (seq.has_value());
    REQUIRE (*seq == Op { OpId::PiSequence, -2 });
    const auto ret = inverseOf (Op { OpId::PiRetrograde, 0 });
    REQUIRE (ret.has_value());
    REQUIRE (ret->id == OpId::PiRetrograde);
    REQUIRE (! inverseOf (Op { OpId::PiFragment, 2 }).has_value());
    REQUIRE (! inverseOf (Op { OpId::PiAugment, 0 }).has_value());
}
