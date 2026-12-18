#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "riffimport/Profile.h"

namespace riff::style
{
/** The whole profile as JSON text (UTF-8, 2-space indent, keys in German where the structs use German names).
    Round-trips exactly through profileFromJson. Contains corpus data: write it only under privat/. */
std::string profileToJson (const StyleProfile&);
std::optional<StyleProfile> profileFromJson (const std::string& text, std::string& error);

/** Readable German report of one band: songs and weights, riff types, markers ("das macht die Band anders"),
    gestures, axes, saturation, unknown groups and notes, each number with its songs. */
std::string bandReport (const StyleProfile&, const GenreProfile&, const BandProfile&);

/** Writes <outDir>/profil.json (the whole profile) and per band <outDir>/<genre>/<band>.txt (bandReport).
    Creates folders; deletes nothing. false and a German message on failure. */
bool writeProfile (const StyleProfile&, const std::filesystem::path& outDir, std::string& error);
}
