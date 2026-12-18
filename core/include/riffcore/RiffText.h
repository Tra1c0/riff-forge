#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Model.h"

namespace riff
{
/** line is 1-based; 0 = the text as a whole (missing header, failed invariant). */
struct RiffTextError
{
    int line = 0;
    std::string message;
};

/** Parses the RiffText format (see the phase 1 plan, P1.5). Returns nullopt and fills errors if anything is wrong.
    A returned riff always passes checkInvariants. Never throws on bad input. */
std::optional<Riff> parseRiffText (std::string_view text, std::vector<RiffTextError>& errors);

/** Normal form of the format, one bar per line. role, slot and explanation are not written. */
std::string printRiffText (const Riff&, bool includeDrums = true);
}
