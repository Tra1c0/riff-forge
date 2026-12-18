#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"
#include "riffcore/GoldenCases.h"

using namespace riff;

namespace
{
std::string readNormalized (const std::filesystem::path& file)
{
    std::ifstream in (file, std::ios::binary);
    INFO (file.string() << " missing: run riffcli golden --dir tests/golden --update");
    REQUIRE (in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    auto s = ss.str();
    std::erase (s, '\r');
    return s;
}
}

TEST_CASE ("generated riffs equal the golden files", "[golden]")
{
    int files = 0;
    for (const std::string id : { "thrash", "slam", "djent" })
        for (const auto& f : goldenFiles (test::loadGenre (id)))
        {
            INFO (f.name << " differs: bump kEngineVersion, then run riffcli golden --dir tests/golden --update");
            REQUIRE (f.content == readNormalized (std::filesystem::path (RIFF_TESTS_DIR) / "golden" / f.name));
            ++files;
        }
    REQUIRE (files == 18);
}
