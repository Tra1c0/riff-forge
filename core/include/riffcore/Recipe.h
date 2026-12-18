#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "riffcore/Generate.h"
#include "riffcore/Json.h"
#include "riffcore/Ops.h"

namespace riff
{
struct RegenStep
{
    RegenScope scope;
    std::uint64_t seed = 0;
    bool operator== (const RegenStep&) const = default;
};

/** slot -1 = whole riff (always so with polymeter). */
struct VariationStep
{
    Op op;
    int slot = -1;
    bool operator== (const VariationStep&) const = default;
};

enum class EditKind { TogglePalmMute, ToggleAccent, MakeRest, Transpose };

/** value is used by Transpose only (semitones). */
struct EditStep
{
    EditKind kind = EditKind::TogglePalmMute;
    int eventIndex = 0;
    int value = 0;
    bool operator== (const EditStep&) const = default;
};

using Step = std::variant<RegenStep, VariationStep, EditStep>;

/** State of the app: start request plus named steps. Undo = drop the last step and replay. */
struct Recipe
{
    Request base;
    std::vector<Step> steps;
    bool operator== (const Recipe&) const = default;
};

/** Manual edits always stand last: a regen or variation step removes them first.
    Returns the number of edit steps removed. */
int appendStep (Recipe&, const Step&);
/** Deterministic: the same recipe and preset give the same riff. Steps that do not apply are skipped and named in notices. */
Outcome replay (const Recipe&, const Preset&);
/** Named operator on one slot or the whole riff; notice variation.notApplicable when it does not fit. */
Outcome applyVariation (const Request&, const Result&, const VariationStep&, const Preset&);
/** Edits of the finished riff in order; the layers stay as they are. Steps with an invalid index are skipped. */
Result applyEdits (const Result&, std::span<const EditStep>, const Request&, const Preset&);

struct ProjectFile
{
    std::string presetId;
    int engineVersion = kEngineVersion;
    Recipe recipe;
    std::optional<Riff> cachedRiff;
    /** Set by fromJson when the file held a cachedRiff that failed the checks and was dropped. Not written. */
    bool cachedRiffDropped = false;
    bool operator== (const ProjectFile&) const = default;
};

Json toJson (const ProjectFile&);
/** Errors carry a path; out stays unchanged on errors. Never throws. */
bool fromJson (const Json&, ProjectFile& out, std::vector<JsonError>& errors);
}
