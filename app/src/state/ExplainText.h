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
/** Every rule id that has a sentence of its own. */
const std::vector<std::string>& knownRuleIds();
}
