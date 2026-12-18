#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <set>
#include <string>

#include "riffcore/Cells.h"
#include "riffcore/Rng.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
const Preset& preset()
{
    static const Preset p = loadFixturePreset ("rhythm-test.json");
    return p;
}

PatternSpan build (std::uint64_t seed, const RhythmParams& rp, PhraseContext ctx, Explanation* ex = nullptr,
                   std::span<const CellDef> cells = {})
{
    Explanation local;
    auto rng = substream (seed, Stage::RhythmCell, 0);
    return buildPhrase (cells.empty() ? std::span<const CellDef> (preset().cells) : cells, ctx, rp, rng,
                        ex != nullptr ? *ex : local);
}

void requireValid (const PatternSpan& p, Tick length, Tick minIoi)
{
    REQUIRE (p.length == length);
    REQUIRE_FALSE (p.onsets.empty());
    Tick sounding = 0;
    for (std::size_t i = 0; i < p.onsets.size(); ++i)
    {
        const auto& o = p.onsets[i];
        REQUIRE (o.onset >= 0);
        REQUIRE (o.duration > 0);
        REQUIRE (o.onset + o.duration <= length);
        sounding += o.duration;
        if (i > 0)
        {
            REQUIRE (o.onset >= p.onsets[i - 1].onset + p.onsets[i - 1].duration);
            REQUIRE (o.onset - p.onsets[i - 1].onset >= minIoi);
        }
    }
    REQUIRE (sounding <= length);
}

const PhraseContext kCtx { RiffType::PedalTone, kWhole, kSixteenth, kSixteenth };
}

TEST_CASE ("phrases are valid and deterministic", "[cells]")
{
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        Explanation a, b;
        const auto p = build (seed, {}, kCtx, &a);
        requireValid (p, kWhole, kSixteenth);
        REQUIRE (build (seed, {}, kCtx, &b) == p);
        REQUIRE (a == b);
        REQUIRE (std::count_if (a.begin(), a.end(), [] (const ExplainEntry& e) { return e.ruleId == "rhythm.cell"; }) > 0);
    }
}

TEST_CASE ("gallopPermille 1000 uses only gallop cells", "[cells]")
{
    RhythmParams rp;
    rp.gallopPermille = 1000;
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
        for (const auto& o : build (seed, rp, kCtx).onsets)
            REQUIRE ((o.cellId == "gallop" || o.cellId == "revgallop"));
}

TEST_CASE ("cellRepeatPermille 1000 repeats the first cell", "[cells]")
{
    RhythmParams rp;
    rp.cellRepeatPermille = 1000;
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        std::set<std::string> ids;
        for (const auto& o : build (seed, rp, kCtx).onsets)
            ids.insert (o.cellId);
        REQUIRE (ids.size() == 1);
    }
}

TEST_CASE ("restPermille 1000 leaves a gap", "[cells]")
{
    RhythmParams rp;
    rp.restPermille = 1000;
    std::vector<CellDef> multi;     // cells with at least two sounding elements
    for (const auto& c : preset().cells)
        if (c.id != "quarter" && c.id != "half")
            multi.push_back (c);
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        const auto p = build (seed, rp, kCtx, nullptr, multi);
        Tick sounding = 0;
        for (const auto& o : p.onsets)
            sounding += o.duration;
        REQUIRE (sounding < p.length);
    }
}

TEST_CASE ("LongDurations uses only long cells and eighths", "[cells]")
{
    PhraseContext ctx = kCtx;
    ctx.type = RiffType::LongDurations;
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
        for (const auto& o : build (seed, {}, ctx).onsets)
            REQUIRE ((o.cellId == "quarter" || o.cellId == "half" || o.cellId == "eighths"));
}

TEST_CASE ("slow minimum IOI still gives a valid phrase", "[cells]")
{
    PhraseContext ctx = kCtx;
    ctx.minIoi = 4200;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
        requireValid (build (seed, {}, ctx), kWhole, 4200);
}

TEST_CASE ("no fitting cell gives one long note", "[cells]")
{
    std::vector<CellDef> cells;
    for (const auto& c : preset().cells)
        if (c.id == "half")
            cells.push_back (c);
    Explanation ex;
    const auto p = build (1, {}, kCtx, &ex, cells);
    REQUIRE (p.onsets.size() == 1);
    REQUIRE (p.onsets[0].duration == kWhole);
    REQUIRE (std::any_of (ex.begin(), ex.end(), [] (const ExplainEntry& e) { return e.ruleId == "rhythm.fill"; }));
}

TEST_CASE ("Euclid source gives k onsets", "[cells]")
{
    RhythmParams rp;
    rp.source = RhythmSource::Euclid;
    rp.euclidK = 5;
    rp.euclidN = 16;
    Explanation ex;
    const auto p = build (1, rp, kCtx, &ex);
    REQUIRE (p.onsets.size() == 5);
    REQUIRE (std::any_of (ex.begin(), ex.end(), [] (const ExplainEntry& e) { return e.ruleId == "rhythm.euclid"; }));
}
