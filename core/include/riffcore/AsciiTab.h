#pragma once

#include <string>

#include "riffcore/Model.h"

namespace riff
{
struct AsciiOptions
{
    int maxWidth = 100;
    std::string title;
};

/** Plain-text tablature (DEF format of this project, see the phase 5 plan). Reads the model only. */
std::string toAsciiTab (const Riff&, const AsciiOptions& = {});
}
