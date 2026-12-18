#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstdlib>

#include "riffcore/PitchCell.h"
#include "riffcore/Scales.h"

using namespace riff;

namespace
{
const Instrument kGuitar = standardTuning (6);

std::vector<int> cands (const PitchParams& p, int maxFret = 15)
{
    Explanation ex;
    return candidateDegrees (p, 40, kGuitar, maxFret, ex);
}

PitchCell cell (const PitchParams& p, std::uint64_t seed, int length = 4)
{
    Explanation ex;
    Rng rng = substream (seed, Stage::PitchCell);
    const auto c = cands (p);
    return generatePitchCell (length, p, c, rng, ex);
}

bool has (const Explanation& ex, const char* id)
{
    return std::any_of (ex.begin(), ex.end(), [&] (const ExplainEntry& e) { return e.ruleId == id; });
}
}

TEST_CASE ("every degree of a pitch cell is a candidate", "[pcell]")
{
    PitchParams p;
    const auto c = cands (p);
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto pc = cell (p, seed);
        REQUIRE (pc.degrees.size() == 4);
        for (int d : pc.degrees)
            REQUIRE (std::find (c.begin(), c.end(), d) != c.end());
    }
}

TEST_CASE ("without out-of-scale weight all degrees lie in the scale", "[pcell]")
{
    PitchParams p;
    p.scaleId = "aeolian";
    p.outOfScalePermille = 0;
    const Scale* s = findScale ("aeolian");
    REQUIRE (s != nullptr);
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
        for (int d : cell (p, seed).degrees)
            REQUIRE (inScale (*s, d));
}

TEST_CASE ("interval weights restrict the pitch classes", "[pcell]")
{
    PitchParams p;
    p.scaleId = "chromatic";
    p.intervalWeights.fill (0);
    p.intervalWeights[0] = 1000;
    p.intervalWeights[1] = 1000;
    p.intervalWeights[6] = 1000;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
        for (int d : cell (p, seed).degrees)
        {
            const int r = ((d % 12) + 12) % 12;
            REQUIRE ((r == 0 || r == 1 || r == 6));
        }
}

TEST_CASE ("step weights only at 1 give semitone steps", "[pcell]")
{
    PitchParams p;
    p.scaleId = "chromatic";
    p.stepWeights.fill (0);
    p.stepWeights[1] = 1000;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto pc = cell (p, seed);
        for (std::size_t i = 1; i < pc.degrees.size(); ++i)
            REQUIRE (std::abs (pc.degrees[i] - pc.degrees[i - 1]) == 1);
    }
}

TEST_CASE ("ascending contour gives mostly upward steps", "[pcell]")
{
    PitchParams p;
    p.contour = Contour::Ascending;
    p.stepWeights[0] = 0;
    p.ambitusHigh = 24;                 // room above the start so the ambitus ceiling does not force steps down
    p.regressionPermille = 0;           // isolate the contour factor from the S-HURON factors
    p.postSkipReversalPermille = 0;
    int up = 0, total = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto pc = cell (p, seed, 8);
        for (std::size_t i = 1; i < pc.degrees.size(); ++i)
        {
            ++total;
            up += pc.degrees[i] > pc.degrees[i - 1] ? 1 : 0;
        }
    }
    REQUIRE (up * 100 >= total * 65);
}

TEST_CASE ("post-skip reversal raises the share of reversals after skips", "[pcell]")
{
    const auto share = [] (int permille)
    {
        PitchParams p;
        p.postSkipReversalPermille = permille;
        p.regressionPermille = 0;
        int skips = 0, reversals = 0;
        for (std::uint64_t seed = 1; seed <= 2000; ++seed)
        {
            const auto d = cell (p, seed, 8).degrees;
            for (std::size_t i = 2; i < d.size(); ++i)
            {
                const int jump = d[i - 1] - d[i - 2];
                if (std::abs (jump) < p.skipThreshold)
                    continue;
                ++skips;
                const int next = d[i] - d[i - 1];
                reversals += (jump > 0 && next < 0) || (jump < 0 && next > 0) ? 1 : 0;
            }
        }
        REQUIRE (skips > 0);
        return double (reversals) / skips;
    };
    REQUIRE (share (1000) > share (0));
}

TEST_CASE ("candidates stay on the instrument", "[pcell]")
{
    PitchParams p;
    p.ambitusHigh = 36;
    const auto c = cands (p, 5);
    REQUIRE (! c.empty());
    REQUIRE (c.back() <= 29);
    REQUIRE (std::is_sorted (c.begin(), c.end()));
}

TEST_CASE ("no candidate falls back to the root", "[pcell]")
{
    PitchParams p;
    p.intervalWeights.fill (0);
    p.intervalWeights[1] = 1000;
    p.ambitusLow = 0;
    p.ambitusHigh = 0;
    Explanation ex;
    REQUIRE (candidateDegrees (p, 40, kGuitar, 15, ex) == std::vector<int> { 0 });
    REQUIRE (has (ex, "pitch.noCandidates"));
}

TEST_CASE ("the same seed gives the same pitch cell", "[pcell]")
{
    PitchParams p;
    REQUIRE (cell (p, 7, 8) == cell (p, 7, 8));
    Explanation ex;
    Rng rng = substream (7, Stage::PitchCell);
    const auto c = cands (p);
    generatePitchCell (4, p, c, rng, ex);
    REQUIRE (has (ex, "pitch.cell"));
}
