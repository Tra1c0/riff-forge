#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "../support/RiffChecks.h"
#include "../support/TestPresets.h"
#include "riffcore/Recipe.h"
#include "riffcore/Rng.h"

using namespace riff;

namespace
{
Request startRequest (const Preset& p, Mode m = Mode::Coupled, std::uint64_t seed = 1) { return { m, p.defaults, { seed, seed } }; }

/** Applies the steps one by one like the app does. */
Outcome live (const Recipe& r, const Preset& p)
{
    Outcome o { r.base, generate (r.base, p), {} };
    for (const auto& step : r.steps)
    {
        if (const auto* g = std::get_if<RegenStep> (&step))
            o = regenerate (o.request, o.result, g->scope, g->seed, p);
        else if (const auto* v = std::get_if<VariationStep> (&step))
            o = applyVariation (o.request, o.result, *v, p);
        else
            o.result = applyEdits (o.result, std::span (&std::get<EditStep> (step), 1), o.request, p);
    }
    return o;
}

Recipe sampleRecipe (const Preset& p)
{
    return { startRequest (p),
             { RegenStep { { false, true, -1 }, 5 }, VariationStep { { OpId::RhRotate, 1 }, 0 }, RegenStep { { true, true, 2 }, 9 },
               VariationStep { { OpId::PiRetrograde, 0 }, -1 }, EditStep { EditKind::TogglePalmMute, 0, 0 } } };
}

bool hasNotice (const Outcome& o, const std::string& n)
{
    return std::find (o.notices.begin(), o.notices.end(), n) != o.notices.end();
}

ProjectFile sampleProject (const Preset& p)
{
    ProjectFile f;
    f.presetId = p.id;
    f.recipe = sampleRecipe (p);
    f.recipe.base.seeds.rhythm = 0xFFFFFFFFFFFFFFFFull;
    f.cachedRiff = replay (f.recipe, p).result.riff;
    return f;
}
}

TEST_CASE ("a recipe without steps is the start request", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto q = startRequest (p);
    REQUIRE (replay ({ q, {} }, p).result.riff == generate (q, p).riff);
}

TEST_CASE ("replay equals the live steps and undo is dropping the last one", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    auto r = sampleRecipe (p);
    while (true)
    {
        INFO (r.steps.size());
        const auto a = live (r, p);
        const auto b = replay (r, p);
        REQUIRE (a.result.riff == b.result.riff);
        REQUIRE (a.request == b.request);
        REQUIRE (b.notices.empty());
        if (r.steps.empty())
            break;
        r.steps.pop_back();
    }
}

TEST_CASE ("rotating back restores attacks and tones", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    int applied = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto q = startRequest (p, Mode::Coupled, seed);
        const auto start = generate (q, p);
        const auto there = applyVariation (q, start, { { OpId::RhRotate, 1 }, 0 }, p);
        if (! there.notices.empty())
            continue;
        const auto back = applyVariation (there.request, there.result, { { OpId::RhRotate, -1 }, 0 }, p);
        REQUIRE (back.notices.empty());
        REQUIRE (back.result.riff.events == start.riff.events);
        ++applied;
    }
    REQUIRE (applied >= 10);
}

TEST_CASE ("new material removes manual edits", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    Recipe r { startRequest (p), {} };
    REQUIRE (appendStep (r, EditStep { EditKind::ToggleAccent, 1, 0 }) == 0);
    REQUIRE (appendStep (r, EditStep { EditKind::MakeRest, 2, 0 }) == 0);
    REQUIRE (appendStep (r, RegenStep { { false, true, -1 }, 3 }) == 2);
    REQUIRE (r.steps.size() == 1);
    REQUIRE (std::holds_alternative<RegenStep> (r.steps[0]));
}

TEST_CASE ("manual edits change one event", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto q = startRequest (p);
    const auto start = generate (q, p);
    REQUIRE (start.riff.events.size() > 4);

    const EditStep up { EditKind::Transpose, 3, 1 };
    const auto t = applyEdits (start, std::span (&up, 1), q, p);
    REQUIRE (t.riff.events.size() == start.riff.events.size());
    for (std::size_t i = 0; i < t.riff.events.size(); ++i)
        REQUIRE ((t.riff.events[i].notes == start.riff.events[i].notes) == (i != 3));
    REQUIRE (t.riff.events[3].notes[0].midi == start.riff.events[3].notes[0].midi + 1);
    REQUIRE (test::propertyDefect (t, q) == "");

    const EditStep rest { EditKind::MakeRest, 2, 0 };
    REQUIRE (applyEdits (start, std::span (&rest, 1), q, p).riff.events.size() == start.riff.events.size() - 1);

    const EditStep accent { EditKind::ToggleAccent, 1, 0 };
    REQUIRE (applyEdits (start, std::span (&accent, 1), q, p).riff.events[1].artic == (start.riff.events[1].artic ^ Accent));

    const EditStep bad { EditKind::MakeRest, 9999, 0 };
    REQUIRE (applyEdits (start, std::span (&bad, 1), q, p).riff == start.riff);
    REQUIRE (hasNotice (replay ({ q, { bad } }, p), "edit.skipped"));
}

TEST_CASE ("an operator that does not apply leaves the result alone", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto q = startRequest (p, Mode::RhythmOnly);
    const auto start = generate (q, p);
    const auto o = applyVariation (q, start, { { OpId::PiRetrograde, 0 }, -1 }, p);
    REQUIRE (hasNotice (o, "variation.notApplicable"));
    REQUIRE (o.result.riff == start.riff);
    REQUIRE (hasNotice (applyVariation (q, start, { { OpId::RhRotate, 1 }, 99 }, p), "variation.notApplicable"));
    REQUIRE (hasNotice (replay ({ q, { VariationStep { { OpId::PiRetrograde, 0 }, -1 } } }, p), "variation.notApplicable"));
}

TEST_CASE ("random recipes keep the hard properties", "[recipe][property]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    Rng rng (3, 3);
    for (int n = 0; n < 50; ++n)
    {
        Recipe r { startRequest (p, static_cast<Mode> (rng.below (3)), rng.next()), {} };
        r.base.params.rhythm.polymeter = rng.chance (200);
        r.base.params.technique.legatoPermille = 500;
        r.base.params.technique.slidePermille = 300;
        for (int s = 0; s < 6; ++s)
            switch (s < 4 ? rng.below (2) : 2)
            {
                case 0: appendStep (r, RegenStep { { rng.chance (600), rng.chance (600), rng.range (-1, 3) }, rng.next() }); break;
                case 1: appendStep (r, VariationStep { { static_cast<OpId> (rng.below (12)), rng.range (-2, 4) * (rng.chance (300) ? kSixteenth : 1) },
                                                       rng.range (-1, 3) }); break;
                default: appendStep (r, EditStep { static_cast<EditKind> (rng.below (4)), rng.range (0, 20), rng.range (-14, 14) }); break;
            }
        const auto o = replay (r, p);
        INFO ("recipe " << n);
        REQUIRE (test::propertyDefect (o.result, o.request) == "");
        REQUIRE (o.result.riff == live (r, p).result.riff);
    }
}

TEST_CASE ("a project survives the round trip", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto f = sampleProject (p);
    const auto text = toJson (f).dump();
    ProjectFile g;
    std::vector<JsonError> errors;
    const bool ok = fromJson (Json::parse (text), g, errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.path << ": " << e.message);
    REQUIRE (ok);
    REQUIRE (g == f);
}

TEST_CASE ("foreign and damaged project files give errors", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    ProjectFile out;
    out.presetId = "kept";
    auto failsAt = [&] (const Json& j)
    {
        std::vector<JsonError> errors;
        REQUIRE_FALSE (fromJson (j, out, errors));
        REQUIRE_FALSE (errors.empty());
        REQUIRE (out.presetId == "kept");
        return errors.front().path;
    };
    REQUIRE (failsAt (Json { { "format", "etwas-anderes" } }) == "format");
    auto j = toJson (sampleProject (p));
    auto v3 = j;
    v3["version"] = 3;
    REQUIRE (failsAt (v3) == "version");
    auto noRecipe = j;
    noRecipe.erase ("recipe");
    REQUIRE (failsAt (noRecipe) == "recipe");
    auto badStep = j;
    badStep["recipe"]["steps"][0]["type"] = "magic";
    REQUIRE (failsAt (badStep) == "recipe.steps[0].type");
    const auto text = j.dump();
    for (std::size_t cut = 0; cut < text.size(); cut += 997)
        failsAt (Json::parse (text.substr (0, cut), nullptr, false));
}

TEST_CASE ("an invalid cached riff is dropped, the rest of the project loads", "[recipe]")
{
    const auto p = loadFixturePreset ("rhythm-test.json");
    const auto f = sampleProject (p);
    const auto good = toJson (f);
    std::size_t withNotes = 0;
    while (withNotes < f.cachedRiff->events.size() && f.cachedRiff->events[withNotes].notes.empty())
        ++withNotes;
    REQUIRE (withNotes < f.cachedRiff->events.size());

    const auto check = [&] (const char* what, const auto& damage)
    {
        INFO (what);
        auto j = good;
        damage (j["cachedRiff"]);
        ProjectFile g;
        std::vector<JsonError> errors;
        REQUIRE (fromJson (j, g, errors));
        REQUIRE_FALSE (g.cachedRiff.has_value());
        REQUIRE (g.cachedRiffDropped);
        REQUIRE (g.recipe == f.recipe);
    };
    check ("string outside the instrument", [&] (Json& r) { r["events"][withNotes]["notes"][0]["string"] = 99; });
    check ("no bars", [] (Json& r) { r["bars"] = Json::array(); r["events"] = Json::array(); r["drums"] = Json::array(); });
    check ("bpm 0", [] (Json& r) { r["bpm"] = 0; });
    check ("bpm huge", [] (Json& r) { r["bpm"] = 100000; });
    check ("event outside the riff", [&] (Json& r) { r["events"][withNotes]["onset"] = 700000000; });
    check ("drum outside the riff", [] (Json& r) { r["drums"].push_back ({ { "onset", 700000000 }, { "voice", "Kick" }, { "velocity", 100 } }); });
    check ("instrument without strings", [] (Json& r) { r["instrument"]["tuning"] = ""; });
    check ("bar signature 0/0", [] (Json& r) { r["bars"][0]["sig"] = "0/0"; });
    check ("wrong type inside", [] (Json& r) { r["bpm"] = "schnell"; });

    ProjectFile ok;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (good, ok, errors));
    REQUIRE (ok.cachedRiff.has_value());
    REQUIRE_FALSE (ok.cachedRiffDropped);
}
