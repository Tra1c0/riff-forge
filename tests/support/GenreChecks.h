#pragma once

#include <algorithm>
#include <string>

#include "RiffChecks.h"
#include "TestPresets.h"

namespace riff::test
{
inline Preset loadGenre (const std::string& id)
{
    std::vector<LoadError> errors;
    auto p = loadPreset (readJsonFile (std::filesystem::path (RIFF_PRESETS_DIR) / "genres" / (id + ".json")), loadTestSources(), errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.path << ": " << e.message);
    REQUIRE (p.has_value());
    REQUIRE (errors.empty());
    REQUIRE (p->id == id);
    return *p;
}

/** Properties of P4.1 for seeds 1..seeds in all modes with 6, 7 and 8 strings; every source is known. */
inline void checkHardProperties (const Preset& preset, std::size_t seeds = 200)
{
    const auto sources = loadTestSources();
    const auto defects = collectDefects (9 * seeds, [&] (std::size_t i) -> std::string
    {
        const auto seed = static_cast<std::uint64_t> (i % seeds + 1);
        const auto variant = i / seeds;
        Request q { static_cast<Mode> (variant % 3), preset.defaults, { seed, seed } };
        const int strings = 6 + static_cast<int> (variant / 3);
        if (q.params.global.instrument.strings() != strings)
            q.params.global.instrument = standardTuning (strings);
        const auto r = generate (q, preset);
        auto d = propertyDefect (r, q);
        for (const auto& e : r.riff.explanation)
            if (d.empty() && ! sources.known (e.source))
                d = "unknown source " + e.source + " in " + e.ruleId;
        return d.empty() ? d : "variant " + std::to_string (variant) + " seed " + std::to_string (seed) + ": " + d;
    });
    REQUIRE (firstOf (defects) == "");
}

inline Result coupled (const Preset& p, std::uint64_t seed, void (*change) (Params&) = nullptr)
{
    Request q { Mode::Coupled, p.defaults, { seed, seed } };
    if (change != nullptr)
        change (q.params);
    return generate (q, p);
}

inline bool hasEntry (const Riff& r, const std::string& rule, const std::string& arg = {}, const std::string& value = {})
{
    return std::any_of (r.explanation.begin(), r.explanation.end(), [&] (const ExplainEntry& e)
                        { return e.ruleId == rule && (arg.empty() || (e.args.count (arg) != 0 && e.args.at (arg) == value)); });
}

inline std::vector<Tick> drumTimes (const Riff& r, DrumVoice v)
{
    std::vector<Tick> t;
    for (const auto& h : r.drums)
        if (h.voice == v)
            t.push_back (h.onset);
    return t;
}
}
