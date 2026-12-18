#pragma once

#include <string>

namespace riff
{
/** Bumped whenever a change alters the output for an existing recipe. */
inline constexpr int kEngineVersion = 2;   // 2: kPpq 6720 instead of 960

/** Human-readable version, e.g. "riff-forge 0.1.0 (engine 1)". */
std::string versionString();
}