#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <vector>

#include "riffcore/Json.h"
#include "riffcore/Preset.h"
#include "riffcore/Recipe.h"
#include "../support/TestPresets.h"

using namespace riff;

namespace
{
/** The project as engine 2 holds it: grid a sixteenth, hold a quarter, displace by an eighth, two bars of 4/4,
    one event on the second eighth for a sixteenth, a kick on beat 2. */
ProjectFile modernProject()
{
    ProjectFile f;
    f.presetId = "legacy";
    f.engineVersion = 1;
    f.recipe.base.params.rhythm.grid = kSixteenth;
    f.recipe.base.params.rhythm.swingUnit = kEighth;
    f.recipe.base.params.pitch.holdTicks = kQuarter;
    f.recipe.steps = { VariationStep { { OpId::RhDisplace, kEighth }, 0 } };

    Riff r;
    r.engineVersion = 1;
    r.instrument = standardTuning (6);
    r.bpm = 120;
    r.bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 2);
    Event e;
    e.onset = kEighth;
    e.duration = kSixteenth;
    e.notes = { Note { 40, 0, 0 } };
    e.role = Role::Pedal;
    r.events = { e };
    r.drums = { DrumHit { kQuarter, DrumVoice::Kick, 100 } };
    f.cachedRiff = r;
    return f;
}

/** The same project as engine 1 wrote it: version 1, 960 ticks per quarter note. */
Json legacyProjectJson()
{
    Json j = toJson (modernProject());
    j["version"] = 1;
    auto& params = j["recipe"]["base"]["params"];
    params["rhythm"]["grid"] = 240;
    params["rhythm"]["swingUnit"] = 480;
    params["pitch"]["holdTicks"] = 960;
    j["recipe"]["steps"][0]["a"] = 480;
    auto& cached = j["cachedRiff"];
    cached["bars"][0]["start"] = 0;
    cached["bars"][1]["start"] = 3840;
    cached["events"][0]["onset"] = 480;
    cached["events"][0]["duration"] = 240;
    cached["drums"][0]["onset"] = 960;
    return j;
}

Json minimalPresetJson()
{
    return test::readJsonFile (std::filesystem::path (RIFF_TESTS_DIR) / "fixtures" / "presets" / "minimal.json");
}
}

TEST_CASE ("a version-1 project file loads with its ticks scaled by 7", "[legacy][json]")
{
    ProjectFile g;
    std::vector<JsonError> errors;
    const bool ok = fromJson (legacyProjectJson(), g, errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.path << ": " << e.message);
    REQUIRE (ok);
    REQUIRE (errors.empty());

    const auto& params = g.recipe.base.params;
    REQUIRE (params.rhythm.grid == 1680);
    REQUIRE (params.rhythm.swingUnit == 3360);
    REQUIRE (params.pitch.holdTicks == 6720);
    REQUIRE (g.recipe.steps.size() == 1);
    const auto* step = std::get_if<VariationStep> (&g.recipe.steps[0]);
    REQUIRE (step != nullptr);
    REQUIRE (step->op.id == OpId::RhDisplace);
    REQUIRE (step->op.a == 3360);

    REQUIRE_FALSE (g.cachedRiffDropped);
    REQUIRE (g.cachedRiff.has_value());
    const auto& r = *g.cachedRiff;
    REQUIRE (r.bars.size() == 2);
    REQUIRE (r.bars[0].start == 0);
    REQUIRE (r.bars[1].start == 26880);
    REQUIRE (r.events.size() == 1);
    REQUIRE (r.events[0].onset == 3360);
    REQUIRE (r.events[0].duration == 1680);
    REQUIRE (r.drums.size() == 1);
    REQUIRE (r.drums[0].onset == 6720);

    REQUIRE (g == modernProject());
}

TEST_CASE ("projects are written as version 2 and read back unscaled", "[legacy][json]")
{
    const auto f = modernProject();
    const Json j = toJson (f);
    REQUIRE (j["version"] == 2);
    ProjectFile g;
    std::vector<JsonError> errors;
    REQUIRE (fromJson (j, g, errors));
    REQUIRE (g == f);
}

TEST_CASE ("a version-1 preset loads with its ticks scaled by 7", "[legacy][preset]")
{
    auto j = minimalPresetJson();
    REQUIRE (j["version"] == 1);
    REQUIRE (j["params"]["rhythm.grid"]["value"] == 240);
    j["cells"][0]["tokens"] = Json::array ({ "#600" });
    std::vector<LoadError> errors;
    const auto p = loadPreset (j, loadTestSources(), errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.path << ": " << e.message);
    REQUIRE (errors.empty());
    REQUIRE (p.has_value());
    REQUIRE (p->defaults.rhythm.grid == 1680);
    REQUIRE (p->cells.size() == 1);
    REQUIRE (p->cells[0].elems.size() == 1);
    REQUIRE (p->cells[0].elems[0].duration == 4200);
    REQUIRE (p->cells[0].length() == 4200);
}

TEST_CASE ("a version-2 preset is taken as it is", "[legacy][preset]")
{
    auto j = minimalPresetJson();
    j["version"] = 2;
    j["params"]["rhythm.grid"]["value"] = 1680;
    j["cells"][0]["tokens"] = Json::array ({ "#4200" });
    std::vector<LoadError> errors;
    const auto p = loadPreset (j, loadTestSources(), errors);
    REQUIRE (errors.empty());
    REQUIRE (p.has_value());
    REQUIRE (p->defaults.rhythm.grid == 1680);
    REQUIRE (p->cells[0].length() == 4200);
}
