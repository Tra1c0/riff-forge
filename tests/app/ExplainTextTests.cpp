#include "state/ExplainText.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>
#include <set>
#include <sstream>

#include "riffcore/Generate.h"
#include "riffcore/Recipe.h"

using namespace riffapp;

namespace
{
struct Loaded
{
    riff::SourceRegistry reg;
    std::vector<riff::Preset> presets;
};

Loaded loadAll()
{
    const auto read = [] (const std::string& f)
    {
        std::ifstream in (f, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        return riff::Json::parse (ss.str(), nullptr, false);
    };
    Loaded l;
    std::vector<riff::LoadError> errors;
    l.reg = *riff::loadSources (read (std::string (RIFF_PRESETS_DIR) + "/sources.json"), errors);
    for (const char* n : { "thrash.json", "slam.json", "djent.json" })
        l.presets.push_back (*riff::loadPreset (read (std::string (RIFF_PRESETS_DIR) + "/genres/" + n), l.reg, errors));
    return l;
}

void check (const riff::Riff& r, const Loaded& l, std::set<std::string>& unknown, std::set<std::string>& seen)
{
    const auto& known = knownRuleIds();
    for (const auto& e : r.explanation)
    {
        seen.insert (e.ruleId);
        if (std::find (known.begin(), known.end(), e.ruleId) == known.end())
            unknown.insert (e.ruleId);
        const auto text = explainText (e, l.reg);
        REQUIRE (text.isNotEmpty());
        REQUIRE (text.endsWith (")."));
        REQUIRE (text.contains ("(Quelle: "));
    }
}
}

TEST_CASE ("every rule id the generator writes has a German sentence", "[app][explain]")
{
    const auto l = loadAll();
    std::set<std::string> unknown, seen;
    double slowest = 0;
    for (const auto& preset : l.presets)
        for (const auto mode : { riff::Mode::RhythmOnly, riff::Mode::PitchOnly, riff::Mode::Coupled })
            for (std::uint64_t seed = 1; seed <= 100; ++seed)
            {
                riff::Request rq { mode, preset.defaults, { seed, seed + 7 } };
                const auto t0 = std::chrono::steady_clock::now();
                const auto res = riff::generate (rq, preset);
                slowest = std::max (slowest, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
                check (res.riff, l, unknown, seen);
            }

    // Recipes with regeneration, variation and edit steps.
    for (const auto& preset : l.presets)
        for (std::uint64_t i = 1; i <= 20; ++i)
        {
            riff::Recipe rc { { riff::Mode::Coupled, preset.defaults, { i, i } }, {} };
            riff::appendStep (rc, riff::RegenStep { { i % 2 == 0, i % 3 != 0, -1 }, i + 50 });
            riff::appendStep (rc, riff::RegenStep { { true, true, static_cast<int> (i % 4) }, i + 80 });
            for (const auto id : { riff::OpId::RhRotate, riff::OpId::RhDisplace, riff::OpId::RhAugment, riff::OpId::RhDiminish,
                                   riff::OpId::RhFragment, riff::OpId::RhSiorosSync, riff::OpId::RhSiorosDesync, riff::OpId::PiSequence,
                                   riff::OpId::PiInvert, riff::OpId::PiRetrograde, riff::OpId::PiAugment, riff::OpId::PiFragment })
                riff::appendStep (rc, riff::VariationStep { { id, static_cast<int> (i % 3) + 1 }, -1 });
            for (const auto kind : { riff::EditKind::TogglePalmMute, riff::EditKind::ToggleAccent, riff::EditKind::Transpose, riff::EditKind::MakeRest })
                riff::appendStep (rc, riff::EditStep { kind, static_cast<int> (i % 5), 2 });
            const auto t0 = std::chrono::steady_clock::now();
            const auto o = riff::replay (rc, preset);
            slowest = std::max (slowest, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
            check (o.result.riff, l, unknown, seen);
        }

    for (const auto& u : unknown)
        UNSCOPED_INFO ("no sentence for " << u);
    REQUIRE (unknown.empty());
    REQUIRE (seen.size() > 15);
    UNSCOPED_INFO ("slowest call " << slowest << " ms");
    WARN ("slowest generate/replay call: " << slowest << " ms");
}

TEST_CASE ("explanation sentences", "[app][explain]")
{
    const auto l = loadAll();
    riff::ExplainEntry e { "rhythm", "rhythm.cell", "S-PG-THRASH", 0, { { "cell", "gallop" } } };
    REQUIRE (explainText (e, l.reg) == juce::String (juce::CharPointer_UTF8 ("Rhythmuszelle „gallop“ gewählt (Quelle: Premier Guitar, Thrash-Rhythmen).")));

    riff::ExplainEntry u { "rhythm", "gibt.es.nicht", "PRAXIS", -1, { { "a", "1" } } };
    const auto t = explainText (u, l.reg);
    REQUIRE (t.contains ("gibt.es.nicht"));
    REQUIRE (t.contains ("a"));
    REQUIRE (t.contains ("Praxis-Default"));

    riff::ExplainEntry missingArg { "rhythm", "rhythm.cell", "PRAXIS", -1, {} };
    REQUIRE (explainText (missingArg, l.reg).isNotEmpty());
}
