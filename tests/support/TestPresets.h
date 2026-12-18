#pragma once

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Preset.h"

namespace riff::test
{
inline Json readJsonFile (const std::filesystem::path& file)
{
    std::ifstream in (file, std::ios::binary);
    REQUIRE (in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    return Json::parse (ss.str(), nullptr, false);
}
}

namespace riff
{
inline SourceRegistry loadTestSources()
{
    std::vector<LoadError> errors;
    auto reg = loadSources (test::readJsonFile (std::filesystem::path (RIFF_PRESETS_DIR) / "sources.json"), errors);
    REQUIRE (reg.has_value());
    return *reg;
}

inline Preset loadFixturePreset (std::string_view fileName)
{
    std::vector<LoadError> errors;
    auto p = loadPreset (test::readJsonFile (std::filesystem::path (RIFF_TESTS_DIR) / "fixtures" / "presets"
                                             / std::string (fileName)),
                         loadTestSources(), errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.path << ": " << e.message);
    REQUIRE (p.has_value());
    return *p;
}
}
