#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "riffcore/Model.h"
#include "riffcore/Params.h"

namespace riff
{
using Json = nlohmann::ordered_json;

enum class Mode;        // Generate.h
enum class EditKind;    // Recipe.h

Json toJson (const Params&);
Json toJson (const Riff&);

/** path in dot notation with indices, e.g. "rhythm.grid" or "events[2].notes[0].fret". */
struct JsonError
{
    std::string path;
    std::string message;
    bool operator== (const JsonError&) const = default;
};

/** Missing keys keep the values already in out. Unknown keys and wrong types are errors with a path.
    On errors out stays unchanged and false is returned. Never throws. Does not call sanitize. */
bool fromJson (const Json&, Params& out, std::vector<JsonError>& errors);
bool fromJson (const Json&, Riff& out, std::vector<JsonError>& errors);

/** "rhythm.grid" -> 1680. Objects are flattened, arrays and scalars are leaves. */
std::map<std::string, Json> flatten (const Json&);

/** Enumerator name as text, e.g. "PedalTone". */
std::string enumName (Feel);
std::string enumName (RiffType);
std::string enumName (RhythmSource);
std::string enumName (Seam);
std::string enumName (Schema);
std::string enumName (Ending);
std::string enumName (Contour);
std::string enumName (ChordPlacement);
std::string enumName (PalmMuteRule);
std::string enumName (PickingModel);
std::string enumName (SkillLevel);
std::string enumName (OpId);
std::string enumName (Stroke);
std::string enumName (Role);
std::string enumName (DrumVoice);
std::string enumName (Mode);
std::string enumName (EditKind);

template <class E> std::optional<E> enumFromName (std::string_view name);

#define RIFF_DECLARE_ENUM_FROM_NAME(E) template <> std::optional<E> enumFromName<E> (std::string_view)
RIFF_DECLARE_ENUM_FROM_NAME (Feel);
RIFF_DECLARE_ENUM_FROM_NAME (RiffType);
RIFF_DECLARE_ENUM_FROM_NAME (RhythmSource);
RIFF_DECLARE_ENUM_FROM_NAME (Seam);
RIFF_DECLARE_ENUM_FROM_NAME (Schema);
RIFF_DECLARE_ENUM_FROM_NAME (Ending);
RIFF_DECLARE_ENUM_FROM_NAME (Contour);
RIFF_DECLARE_ENUM_FROM_NAME (ChordPlacement);
RIFF_DECLARE_ENUM_FROM_NAME (PalmMuteRule);
RIFF_DECLARE_ENUM_FROM_NAME (PickingModel);
RIFF_DECLARE_ENUM_FROM_NAME (SkillLevel);
RIFF_DECLARE_ENUM_FROM_NAME (OpId);
RIFF_DECLARE_ENUM_FROM_NAME (Stroke);
RIFF_DECLARE_ENUM_FROM_NAME (Role);
RIFF_DECLARE_ENUM_FROM_NAME (DrumVoice);
RIFF_DECLARE_ENUM_FROM_NAME (Mode);
RIFF_DECLARE_ENUM_FROM_NAME (EditKind);
#undef RIFF_DECLARE_ENUM_FROM_NAME
}
