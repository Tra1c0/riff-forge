#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "../support/RiffChecks.h"
#include "../support/TestPresets.h"
#include "riffcore/Generate.h"

using namespace riff;

namespace
{
Request requestFor (const Preset& p, Mode m, std::uint64_t rhythm = 1, std::uint64_t pitch = 1)
{
    return { m, p.defaults, { rhythm, pitch } };
}

const ExplainEntry* find (const Riff& r, const std::string& rule)
{
    const auto it = std::find_if (r.explanation.begin(), r.explanation.end(), [&] (const auto& e) { return e.ruleId == rule; });
    return it == r.explanation.end() ? nullptr : &*it;
}
}

TEST_CASE ("coupled mode gives solved notes on every event", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto r = generate (requestFor (p, Mode::Coupled), p);
    REQUIRE_FALSE (r.riff.events.empty());
    REQUIRE (r.layers.hasPitch);
    for (const auto& e : r.riff.events)
    {
        REQUIRE_FALSE (e.notes.empty());
        for (const auto& n : e.notes)
            REQUIRE ((n.string >= 0 && n.fret >= 0));
    }
    REQUIRE (r.riff.bpm == p.defaults.global.bpm);
    REQUIRE (r.riff.engineVersion == kEngineVersion);
}

TEST_CASE ("rhythm-only mode has no notes", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto r = generate (requestFor (p, Mode::RhythmOnly), p);
    REQUIRE_FALSE (r.riff.events.empty());
    REQUIRE_FALSE (r.layers.hasPitch);
    for (const auto& e : r.riff.events)
        REQUIRE (e.notes.empty());
}

TEST_CASE ("pitch-only mode has evenly spaced attacks", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto r = generate (requestFor (p, Mode::PitchOnly), p);
    REQUIRE (r.riff.events.size() >= 2);
    const Tick step = r.riff.events[1].onset - r.riff.events[0].onset;
    for (std::size_t i = 1; i < r.riff.events.size(); ++i)
        REQUIRE (r.riff.events[i].onset - r.riff.events[i - 1].onset == step);
}

TEST_CASE ("the same request gives the same result", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    for (const auto m : { Mode::Coupled, Mode::RhythmOnly, Mode::PitchOnly })
    {
        const auto a = generate (requestFor (p, m, 7, 8), p);
        const auto b = generate (requestFor (p, m, 7, 8), p);
        REQUIRE (a.riff == b.riff);
        REQUIRE (a.layers.rhythm == b.layers.rhythm);
        REQUIRE (a.layers.pitch == b.layers.pitch);
        REQUIRE (a.metrics.lhlPerBar == b.metrics.lhlPerBar);
        REQUIRE (a.metrics.pitchClassEntropy == b.metrics.pitchClassEntropy);
        REQUIRE (a.playability.cost == b.playability.cost);
        REQUIRE (sameMusic (a.riff, b.riff));
    }
}

TEST_CASE ("the pitch seed leaves the rhythm alone", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto base = generate (requestFor (p, Mode::Coupled), p);
    bool differs = false;
    for (std::uint64_t s = 1; s <= 20; ++s)
    {
        const auto r = generate (requestFor (p, Mode::Coupled, 1, s), p);
        REQUIRE (r.riff.events.size() == base.riff.events.size());
        for (std::size_t i = 0; i < r.riff.events.size(); ++i)
        {
            const auto& a = r.riff.events[i];
            const auto& b = base.riff.events[i];
            REQUIRE ((a.onset == b.onset && a.duration == b.duration && (a.artic & Accent) == (b.artic & Accent)));
            differs = differs || a.notes != b.notes;
        }
    }
    REQUIRE (differs);
}

TEST_CASE ("the rhythm seed leaves the interval walk alone", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto base = generate (requestFor (p, Mode::Coupled), p);
    const auto* cell = find (base.riff, "pitch.cell");
    REQUIRE (cell != nullptr);
    for (std::uint64_t s = 2; s <= 20; ++s)
    {
        const auto r = generate (requestFor (p, Mode::Coupled, s, 1), p);
        const auto* c = find (r.riff, "pitch.cell");
        REQUIRE (c != nullptr);
        REQUIRE (c->args == cell->args);
    }
}

TEST_CASE ("the explanation names every stage with a source", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto r = generate (requestFor (p, Mode::Coupled), p);
    for (const char* rule : { "form.schema", "type.chosen", "rhythm.cell", "pitch.cell", "fretboard.solved" })
    {
        INFO (rule);
        REQUIRE (find (r.riff, rule) != nullptr);
    }
    for (const auto& e : r.riff.explanation)
        REQUIRE_FALSE (e.source.empty());
}

TEST_CASE ("dirty parameters still give a valid riff", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    auto q = requestFor (p, Mode::Coupled);
    q.params.global.bpm = 9000;
    q.params.rhythm.grid = 49;
    const auto r = generate (q, p);
    REQUIRE_FALSE (r.riff.events.empty());
    REQUIRE (test::propertyDefect (r, q) == "");
}

TEST_CASE ("prepare adjusts the grid to the meter and slows pure downpicking", "[generate]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    auto q = requestFor (p, Mode::Coupled);
    q.params.global.barSigs = { { 7, 8 } };
    q.params.rhythm.grid = kEighthTriplet;
    q.params.technique.picking = PickingModel::Down;
    Explanation ex;
    const auto prep = prepare (q, ex);
    REQUIRE (prep.params.rhythm.grid == kSixteenth);
    REQUIRE (prep.minIoi == minIoiTicks (prep.params.global.bpm, prep.params.playability.maxDownpickNpsX10));
    REQUIRE (ex.size() == 2);
    REQUIRE (ex[0].ruleId == "rhythm.gridAdjusted");
    REQUIRE (ex[1].ruleId == "rhythm.downpickLimit");
}
