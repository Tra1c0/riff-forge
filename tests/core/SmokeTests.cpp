#include "riffcore/Version.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE ("engine version is exposed", "[smoke]")
{
    REQUIRE (riff::kEngineVersion == 1);
    REQUIRE (riff::versionString() == "riff-forge 0.1.0 (engine 1)");
}