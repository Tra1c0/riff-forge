#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include <juce_core/juce_core.h>

#include "riffcore/Json.h"
#include "riffcore/Preset.h"

namespace riffapp
{
enum class ParamKind { Int, Bool, Choice, Text, IntList, Tuning, TimeSigList, OpList, Weights };

/** How an Int that the file stores in ticks (riff::kPpq per quarter note) is shown and typed. */
enum class TickDisplay { None, Quarters, Milliseconds };

/** One editable parameter. path is the JSON dot path ("rhythm.euclidK").
    Int: min/max in the units of the file; unit "%" means the file holds permille (show value / 10).
    Choice: choices are the German names, values the matching JSON values in the same order.
    OpList: choices/values name the operators that may be allowed. */
struct ParamDesc
{
    std::string path;
    juce::String label;
    juce::String group;
    ParamKind kind = ParamKind::Int;
    int min = 0;
    int max = 0;
    juce::StringArray choices;
    std::vector<riff::Json> values;
    std::optional<int> autoValue;       // Int: value that means "decided by the rule" (-1); outside min..max
    juce::String unit;
    TickDisplay ticks = TickDisplay::None;  // Quarters: quarter notes; Milliseconds: ms at the current tempo
    juce::String help;
};

/** One entry for every parameter of riff::Params except global.presetId, in display order. */
const std::vector<ParamDesc>& paramTable();
const ParamDesc* findParam (std::string_view path);

/** Short name of a source key: "Garza 2021", "Praxis-Default", "aus Referenz-Riffs", "Definition". */
juce::String sourceName (const std::string& key);
/** Full citation with address, or what PRAXIS, PRAXIS-REF and DEF mean. */
juce::String sourceDetails (const riff::SourceRegistry&, const std::string& key);
/** Badge next to a parameter: the short name of the preset's source for this value. */
juce::String sourceBadge (const riff::Preset&, std::string_view path);
/** Full citation with address, the basis of the rule if only the rule is cited, and the note, if any. */
juce::String sourceTooltip (const riff::Preset&, const riff::SourceRegistry&, std::string_view path);
}
