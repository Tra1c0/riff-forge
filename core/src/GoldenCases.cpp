#include "riffcore/GoldenCases.h"

#include "riffcore/RiffText.h"

namespace riff
{
std::string explanationText (const Explanation& ex)
{
    std::string s;
    for (const auto& e : ex)
    {
        s += e.stage + " " + e.ruleId + " [" + e.source + "] " + std::to_string (e.bar);
        for (const auto& [k, v] : e.args)
            s += " " + k + "=" + v;
        s += "\n";
    }
    return s;
}

std::vector<GoldenFile> goldenFiles (const Preset& preset)
{
    struct Case { Mode mode; const char* name; std::uint64_t seed; };
    std::vector<GoldenFile> out;
    for (const Case c : { Case { Mode::Coupled, "coupled", 1 }, { Mode::Coupled, "coupled", 2 }, { Mode::Coupled, "coupled", 3 },
                          { Mode::RhythmOnly, "rhythm", 1 }, { Mode::PitchOnly, "pitch", 1 } })
    {
        const auto r = generate ({ c.mode, preset.defaults, { c.seed, c.seed } }, preset);
        const auto base = preset.id + "-" + c.name + "-seed" + std::to_string (c.seed);
        out.push_back ({ base + ".rifftext", printRiffText (r.riff) });
        if (c.mode == Mode::Coupled && c.seed == 1)
            out.push_back ({ base + ".explain.txt", explanationText (r.riff.explanation) });
    }
    return out;
}
}
