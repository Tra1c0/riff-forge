#include "riffcore/Version.h"

namespace riff
{
std::string versionString()
{
    return "riff-forge 0.1.0 (engine " + std::to_string (kEngineVersion) + ")";
}
}