#pragma once

#include <string>
#include <vector>

#include <juce_core/juce_core.h>

#include "riffcore/Model.h"
#include "riffcore/Preset.h"

namespace riffapp
{
/** One German sentence for a decision of the generator, ending in "(Quelle: ...)". Unknown rule ids give
    the id and the arguments as text. */
juce::String explainText (const riff::ExplainEntry&, const riff::SourceRegistry&);
/** German names for what the presets and the generator call by an internal id. Unknown ids come back unchanged. */
bool cellNameKnown (const std::string& id);
juce::String cellNameDe (const std::string& id);
bool operatorNameKnown (const std::string& id);
juce::String operatorNameDe (const std::string& id);
/** Enumerator name as written in preset files ("PedalTone", "Half"); the first letter may be lower case. */
juce::String enumNameDe (const std::string& name);
/** Every rule id that has a sentence of its own. */
const std::vector<std::string>& knownRuleIds();
}
