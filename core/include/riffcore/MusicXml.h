#pragma once

#include <string>

#include "riffcore/Model.h"

namespace riff
{
struct MusicXmlOptions
{
    std::string title = "Riff";
    int repeats = 1;                // > 1 writes repeat signs with times
};

/** MusicXML 4.0 (score-partwise), one guitar part with a TAB clef. Reads the model only. */
std::string toMusicXml (const Riff&, const MusicXmlOptions& = {});
}
