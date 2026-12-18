#include "riffimport/Evaluate.h"

namespace riff::style
{
EvalReport evaluateCorpus (const std::vector<InputSong>&, const EvalSettings&, const ProfileSettings&)
{
    EvalReport r;       // filled in by the evaluation (work in progress)
    r.warnings.push_back ("Bewertung noch nicht fertig");
    return r;
}
}
