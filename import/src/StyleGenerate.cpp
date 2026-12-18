#include "riffimport/StyleGenerate.h"

namespace riff::style
{
StyleResult generateFromProfile (const StyleProfile&, const StyleRequest&)
{
    StyleResult r;      // filled in by the generator (work in progress)
    r.problems.push_back ("Erzeugen aus Profil noch nicht fertig");
    return r;
}
}
