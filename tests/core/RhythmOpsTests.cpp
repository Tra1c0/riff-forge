#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <vector>

#include "riffcore/Ops.h"
#include "riffcore/Cells.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
const std::vector<Bar>& oneBar()
{
    static const std::vector<Bar> bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    return bars;
}

SteerContext ctx (Tick minIoi = k32nd) { return { { oneBar(), {}, kSixteenth }, minIoi }; }

std::vector<Tick> durations (const PatternSpan& p)
{
    std::vector<Tick> d;
    for (const auto& o : p.onsets)
        d.push_back (o.duration);
    return d;
}

PatternSpan fromDurations (const std::vector<Tick>& ds)
{
    PatternSpan p;
    for (const Tick d : ds)
    {
        p.onsets.push_back ({ p.length, d, 0, {} });
        p.length += d;
    }
    return p;
}

const PatternSpan g = patternFromSteps ("x.xxx.xxx.xxx.xx", kSixteenth);
}

TEST_CASE ("rotate and its inverse", "[rops]")
{
    const auto r = applyRhythmOp (g, { OpId::RhRotate, 1 }, ctx());
    REQUIRE (r.has_value());
    const auto rd = durations (*r);
    REQUIRE (std::vector<Tick> (rd.begin(), rd.begin() + 3) == std::vector<Tick> { kSixteenth, kSixteenth, kEighth });
    const auto back = applyRhythmOp (*r, { OpId::RhRotate, -1 }, ctx());
    REQUIRE (back.has_value());
    REQUIRE (*back == g);
    REQUIRE (inverseOf ({ OpId::RhRotate, 3 }) == Op { OpId::RhRotate, -3 });
    REQUIRE_FALSE (inverseOf ({ OpId::RhAugment, 0 }).has_value());
}

TEST_CASE ("displace, augment, diminish, fragment", "[rops]")
{
    const auto d = applyRhythmOp (g, { OpId::RhDisplace, kSixteenth }, ctx());
    REQUIRE (d.has_value());
    REQUIRE (d->onsets.front().onset == kSixteenth);
    REQUIRE (d->length == kWhole);
    REQUIRE (d->onsets.size() == 11);

    const auto a = applyRhythmOp (g, { OpId::RhAugment, 0 }, ctx());
    REQUIRE (a.has_value());
    REQUIRE (durations (*a) == std::vector<Tick> { kQuarter, kEighth, kEighth, kQuarter, kEighth, kEighth });

    const auto m = applyRhythmOp (g, { OpId::RhDiminish, 0 }, ctx());
    REQUIRE (m.has_value());
    REQUIRE (m->onsets.size() == 24);
    REQUIRE_FALSE (applyRhythmOp (g, { OpId::RhDiminish, 0 }, ctx (kSixteenth)).has_value());

    const auto f = applyRhythmOp (fromDurations ({ kQuarter, kEighth, kEighth, kHalf }), { OpId::RhFragment, 2 }, ctx());
    REQUIRE (f.has_value());
    REQUIRE (durations (*f) == std::vector<Tick> { kQuarter, kEighth, kQuarter, kEighth, kQuarter });
}

TEST_CASE ("Sioros operators syncopate and restore", "[rops]")
{
    const auto c = ctx();
    const auto q = patternFromSteps ("x...x...x...x...", kSixteenth);
    const auto s = applyRhythmOp (q, { OpId::RhSiorosSync, 0 }, c);
    REQUIRE (s.has_value());
    REQUIRE (lhlSyncopation (*s, c.metric) > lhlSyncopation (q, c.metric));
    bool restored = false;
    const auto n = desyncopationMoves (*s, c).size();
    for (int i = 0; i < static_cast<int> (n); ++i)
    {
        const auto back = applyRhythmOp (*s, { OpId::RhSiorosDesync, i }, c);
        REQUIRE (back.has_value());
        restored = restored || *back == q;
    }
    REQUIRE (restored);
    REQUIRE_FALSE (applyRhythmOp (patternFromSteps ("xxxxxxxxxxxxxxxx", kSixteenth), { OpId::RhSiorosSync, 0 }, c).has_value());
}

TEST_CASE ("every applicable operator keeps length, order and minimum IOI", "[rops]")
{
    const auto preset = loadFixturePreset ("rhythm-test.json");
    const OpId ops[] { OpId::RhRotate, OpId::RhDisplace, OpId::RhAugment, OpId::RhDiminish, OpId::RhFragment,
                       OpId::RhSiorosSync, OpId::RhSiorosDesync, OpId::PiInvert };
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        auto rng = substream (seed, Stage::RhythmCell, 0);
        Explanation ex;
        const auto base = buildPhrase (preset.cells, { RiffType::PedalTone, kWhole, kSixteenth, kSixteenth }, RhythmParams {}, rng, ex);
        for (const auto id : ops)
            for (int a = 1; a <= 4; ++a)
            {
                const auto r = applyRhythmOp (base, { id, id == OpId::RhDisplace ? a * kSixteenth : a }, ctx (kSixteenth));
                if (! r)
                    continue;
                REQUIRE (isRhythmOp (id));
                REQUIRE (r->length == kWhole);
                for (std::size_t i = 0; i < r->onsets.size(); ++i)
                {
                    REQUIRE (r->onsets[i].duration > 0);
                    REQUIRE (r->onsets[i].onset + r->onsets[i].duration <= kWhole);
                    if (i > 0)
                    {
                        REQUIRE (r->onsets[i].onset >= r->onsets[i - 1].onset + r->onsets[i - 1].duration);
                        REQUIRE (r->onsets[i].onset - r->onsets[i - 1].onset >= kSixteenth);
                    }
                }
            }
    }
}

TEST_CASE ("operator names", "[rops]")
{
    REQUIRE (opName (OpId::RhRotate) == "rotate");
    REQUIRE (opName (OpId::RhSiorosDesync) == "sioros-desync");
    REQUIRE (opName (OpId::PiAugment) == "pitch-augment");
}
