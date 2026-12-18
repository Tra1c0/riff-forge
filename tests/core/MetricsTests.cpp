#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "riffcore/Metrics.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
Riff withNotes (std::vector<std::vector<int>> chords)
{
    Riff r;
    r.bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    Tick t = 0;
    for (const auto& c : chords)
    {
        Event e;
        e.onset = t;
        e.duration = 240;
        for (int m : c)
            e.notes.push_back ({ m, -1, -1 });
        r.events.push_back (e);
        t += 240;
    }
    return r;
}

Riff gallop()
{
    std::vector<RiffTextError> errors;
    const auto r = parseRiffText ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 180\n"
                                  "4/4 | 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 8:6/0 16:6/0 16:6/0 |\n",
                                  errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    return *r;
}
}

TEST_CASE ("pitch class entropy", "[metrics]")
{
    REQUIRE (pitchClassEntropy (withNotes ({ { 40 }, { 52 }, { 40 } })) == Catch::Approx (0.0).margin (1e-12));
    REQUIRE (pitchClassEntropy (withNotes ({ { 40 }, { 45 }, { 40 }, { 45 } })) == Catch::Approx (1.0));
    // E5 = E B, B5 = B F#: classes E, B, F# in the ratio 1:2:1.
    REQUIRE (pitchClassEntropy (withNotes ({ { 40, 47 }, { 47, 54 } })) == Catch::Approx (1.5));
    REQUIRE (pitchClassEntropy (withNotes ({ {}, {} })) == Catch::Approx (0.0).margin (1e-12));
}

TEST_CASE ("metrics of a gallop bar", "[metrics]")
{
    const Riff r = gallop();
    REQUIRE (patternOf (r).onsets.size() == 12);
    const auto m = computeMetrics (r, Params {}, PlayabilityReport {});
    REQUIRE (m.ioiEntropy == Catch::Approx (0.9183).margin (1e-4));
    REQUIRE (m.lhlPerBar == Catch::Approx (0.0).margin (1e-12));
    REQUIRE (m.pitchClassEntropy == Catch::Approx (0.0).margin (1e-12));
}

TEST_CASE ("judging values against target ranges", "[metrics]")
{
    const Range r { 1.0, 2.0, "PRAXIS-REF", true };
    REQUIRE (judge (2.0, r) == Verdict::Within);
    REQUIRE (judge (1.0, r) == Verdict::Within);
    REQUIRE (judge (2.01, r) == Verdict::Above);
    REQUIRE (judge (0.99, r) == Verdict::Below);
    REQUIRE (judge (5.0, Range {}) == Verdict::NoTarget);
}

TEST_CASE ("metric rows in fixed order", "[metrics]")
{
    MetricTargets t;
    t.wnbd = { 0.0, 1.0, "PRAXIS", true };
    const auto rows = metricRows (Metrics {}, t);
    REQUIRE (rows.size() == 6);
    const char* ids[] { "lhlPerBar", "wnbd", "ioiEntropy", "pitchClassEntropy", "grooveConsistency", "playabilityCostPerNote" };
    for (std::size_t i = 0; i < 6; ++i)
        REQUIRE (rows[i].id == ids[i]);
    REQUIRE (rows[1].verdict == Verdict::Within);
    REQUIRE (rows[0].verdict == Verdict::NoTarget);
}
