#pragma once

#include <string>
#include <vector>

#include "riffcore/Generate.h"

namespace riff
{
/** One line per entry: "stage ruleId [source] bar key=value ...". */
std::string explanationText (const Explanation&);

struct GoldenFile
{
    std::string name;
    std::string content;
};

/** Golden files of a preset: coupled seeds 1..3, rhythm and pitch seed 1, explanation of coupled seed 1.
    Shared by riffcli golden and the golden test. */
std::vector<GoldenFile> goldenFiles (const Preset&);
}
