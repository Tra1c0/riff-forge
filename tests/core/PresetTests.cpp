#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "riffcore/Preset.h"

using namespace riff;

namespace
{
Json readJson (const std::filesystem::path& file)
{
    std::ifstream in (file, std::ios::binary);
    REQUIRE (in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    return Json::parse (ss.str(), nullptr, false);
}

SourceRegistry registry()
{
    std::vector<LoadError> errors;
    auto reg = loadSources (readJson (std::filesystem::path (RIFF_PRESETS_DIR) / "sources.json"), errors);
    REQUIRE (reg.has_value());
    REQUIRE (errors.empty());
    return *reg;
}

std::vector<LoadError> loadFixture (const std::string& name, std::optional<Preset>& out)
{
    std::vector<LoadError> errors;
    out = loadPreset (readJson (std::filesystem::path (RIFF_TESTS_DIR) / "fixtures" / "presets" / name),
                      registry(), errors);
    return errors;
}

void expectError (const std::string& file, const std::string& path, const std::string& message)
{
    std::optional<Preset> p;
    const auto errors = loadFixture (file, p);
    REQUIRE_FALSE (p.has_value());
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].path == path);
    REQUIRE (errors[0].message.find (message) != std::string::npos);
}
}

TEST_CASE ("source registry has every key of the plan table", "[preset]")
{
    const auto reg = registry();
    for (const char* k : { "S-GARZA2021", "S-LUCAS2018", "S-EASLEY2015", "S-HUDSON2021", "S-TOUSSAINT2005",
                           "S-LHL", "S-WITEK2014", "S-WNBD2005", "S-SIOROS2014", "S-HURON", "S-TABSOLVER",
                           "S-MUSPY", "S-WIKI-THRASH", "S-PG-THRASH", "S-WIKI-DEATH", "S-WIKI-DEATHCORE",
                           "S-PG-MORT", "S-WIKI-SLAM", "S-RIFFHARD", "S-WIKI-DJENT", "S-WIKI-FUNK", "S-LILJA" })
        REQUIRE (reg.known (k));
    REQUIRE (reg.entries.size() == 22);
    REQUIRE (reg.known ("PRAXIS"));
    REQUIRE (reg.known ("PRAXIS-REF"));
    REQUIRE (reg.known ("DEF"));
    REQUIRE_FALSE (reg.known ("S-ERFUNDEN"));
    REQUIRE (reg.entries.at ("S-GARZA2021").url.find ("mtosmt.org") != std::string::npos);
}

TEST_CASE ("minimal preset loads", "[preset]")
{
    std::optional<Preset> p;
    REQUIRE (loadFixture ("minimal.json", p).empty());
    REQUIRE (p.has_value());
    REQUIRE (p->id == "minimal");
    REQUIRE (p->defaults.global.bpm == 120);
    REQUIRE (p->sourceOf ("global.bpm") == "PRAXIS");
    REQUIRE (p->sourceOf ("pitch.pedalPermille") == "PRAXIS");
    REQUIRE (p->notes.at ("global.bpm") == "frei gewählt");
    REQUIRE (p->tempoLo == 100);
    REQUIRE (p->tempoHi == 140);
    REQUIRE (p->riffTypeWeights.at (Feel::Normal).at (RiffType::PedalTone) == 1000);
    REQUIRE (p->schemaWeights.at (Schema::AAPrime) == 1000);
    REQUIRE (p->cells.size() == 1);
    REQUIRE (p->cells[0].length() == kQuarter);
    REQUIRE (p->defaults.rhythm.grid == kSixteenth);        // version 1 file: 240 scaled
    REQUIRE (p->targets.lhlPerBar.set);
    REQUIRE (p->targets.lhlPerBar.hi == 4);
    REQUIRE_FALSE (p->targets.wnbd.set);
}

TEST_CASE ("broken presets give one error with path", "[preset]")
{
    expectError ("broken-no-source.json", "params.global.bpm", "missing or unknown source");
    expectError ("broken-unknown-source.json", "params.global.bpm", "missing or unknown source");
    expectError ("broken-unknown-path.json", "params.global.nope", "unknown parameter path");
    expectError ("broken-out-of-range.json", "params.global.bpm", "");
    expectError ("broken-cell-no-sound.json", "cells[0].tokens", "sounding");
    expectError ("broken-zero-weights.json", "riffTypeWeights", "> 0");
    expectError ("broken-not-object.json", "", "not a JSON object");
}

TEST_CASE ("basis must be a known source", "[preset]")
{
    auto j = readJson (std::filesystem::path (RIFF_TESTS_DIR) / "fixtures" / "presets" / "minimal.json");
    j["params"]["rhythm.grid"]["basis"] = "S-ERFUNDEN";
    std::vector<LoadError> errors;
    REQUIRE_FALSE (loadPreset (j, registry(), errors).has_value());
    REQUIRE (errors.size() == 1);
    REQUIRE (errors[0].path == "params.rhythm.grid");
    j["params"]["rhythm.grid"]["basis"] = "S-GARZA2021";
    errors.clear();
    const auto p = loadPreset (j, registry(), errors);
    REQUIRE (p.has_value());
    REQUIRE (p->basis.at ("rhythm.grid") == "S-GARZA2021");
}

TEST_CASE ("cell tokens", "[preset]")
{
    const auto rest = parseCellToken ("r8");
    REQUIRE (rest.has_value());
    REQUIRE (rest->rest);
    REQUIRE (rest->duration == kEighth);
    const auto acc = parseCellToken ("16>");
    REQUIRE (acc.has_value());
    REQUIRE (acc->accent);
    REQUIRE (acc->duration == kSixteenth);
    REQUIRE (parseCellToken ("16t").has_value());
    REQUIRE_FALSE (parseCellToken ("").has_value());
    REQUIRE_FALSE (parseCellToken ("r").has_value());
    REQUIRE_FALSE (parseCellToken ("r8>").has_value());
    REQUIRE_FALSE (parseCellToken ("x").has_value());
}

TEST_CASE ("all shipped genre presets load", "[preset]")
{
    const auto reg = registry();
    const std::filesystem::path dir = std::filesystem::path (RIFF_PRESETS_DIR) / "genres";
    if (! std::filesystem::exists (dir))
        return;
    for (const auto& entry : std::filesystem::directory_iterator (dir))
    {
        if (entry.path().extension() != ".json")
            continue;
        INFO (entry.path().string());
        std::vector<LoadError> errors;
        const auto p = loadPreset (readJson (entry.path()), reg, errors);
        for (const auto& e : errors)
            INFO (e.path << ": " << e.message);
        REQUIRE (errors.empty());
        REQUIRE (p.has_value());
    }
}
