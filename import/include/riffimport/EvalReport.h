#pragma once

#include <string>

#include "riffimport/Evaluate.h"

namespace riff::style
{
/** Readable German plain text: explanation, one section per band, then warnings. */
std::string evalReportText (const EvalReport&, const EvalSettings&);

/** Every field as JSON (pretty printed), for comparing runs later. */
std::string evalReportJson (const EvalReport&);
}
