#pragma once

#include "riffimport/Songsterr.h"

#include <optional>
#include <string>
#include <string_view>

namespace riffapp
{
inline constexpr const char* kRiffTextExtension = ".rifftext";

/** Song or a German reason why there is none. Never throws. */
struct TabImport
{
    std::optional<riff::import::Song> song;
    std::string error;
};

/** Songsterr PDF export, as the bytes of the file. */
TabImport importTabPdf (const std::string& bytes);
/** RiffText; errors are listed with their line numbers. title is used if the text names none. */
TabImport importTabRiffText (std::string_view text, const std::string& title);

/** One line of the check list: "Takt 12, Saite 3: Meldung". */
std::string issueText (const riff::import::Issue&);
}
