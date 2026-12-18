#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "riffcore/Cells.h"
#include "riffcore/Json.h"
#include "riffcore/Metrics.h"
#include "riffcore/Params.h"

namespace riff
{
struct SourceInfo { std::string key; std::string citation; std::string url; std::string carries; };

struct SourceRegistry
{
    std::map<std::string, SourceInfo> entries;
    /** Registry key or one of PRAXIS, PRAXIS-REF, DEF. */
    bool known (std::string_view key) const;
};

struct LoadError { std::string path; std::string message; };

std::optional<SourceRegistry> loadSources (const Json&, std::vector<LoadError>&);

struct Preset
{
    std::string id, name;
    Params defaults;
    std::map<std::string, std::string> provenance;    // param path (also "riffTypeWeights.<Feel>.<Type>", "schemaWeights.<Schema>") -> source key of the value
    std::map<std::string, std::string> basis;         // param path -> source key of the underlying rule (optional)
    std::map<std::string, std::string> notes;         // param path -> free text
    int tempoLo = 0, tempoHi = 0;
    std::string tempoSource;
    std::map<Feel, std::map<RiffType, int>> riffTypeWeights;
    std::map<Schema, int> schemaWeights;
    std::vector<CellDef> cells;
    MetricTargets targets;
    /** Preset value's source, or "PRAXIS". */
    std::string sourceOf (std::string_view paramPath) const;
};

/** Never throws. Returns nullopt with at least one error if the file is invalid. */
std::optional<Preset> loadPreset (const Json&, const SourceRegistry&, std::vector<LoadError>&);
}
