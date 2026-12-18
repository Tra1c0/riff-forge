#include "state/ExplainText.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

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
    REQUIRE (explainText (e, l.reg) == juce::String (juce::CharPointer_UTF8 ("Rhythmuszelle „Galopp (Achtel, zwei Sechzehntel)“ gewählt (Quelle: Premier Guitar, Thrash-Rhythmen).")));

    riff::ExplainEntry u { "rhythm", "gibt.es.nicht", "PRAXIS", -1, { { "a", "1" } } };
    const auto t = explainText (u, l.reg);
    REQUIRE (t.contains ("gibt.es.nicht"));
    REQUIRE (t.contains ("a"));
    REQUIRE (t.contains ("Praxis-Default"));

    riff::ExplainEntry cell { "pitch", "pitch.cell", "S-HURON", -1, { { "degrees", "8,3,0,14,-1" } } };
    REQUIRE (explainText (cell, l.reg).contains (juce::String (juce::CharPointer_UTF8 (
        "kleine Sexte, kleine Terz, Grundton, große Sekunde + 1 Oktave, große Septime − 1 Oktave (über dem Grundton)"))));
    riff::ExplainEntry oddCell { "pitch", "pitch.cell", "S-HURON", -1, { { "degrees", "x" } } };
    REQUIRE (explainText (oddCell, l.reg).contains ("x"));

    riff::ExplainEntry missingArg { "rhythm", "rhythm.cell", "PRAXIS", -1, {} };
    REQUIRE (explainText (missingArg, l.reg).isNotEmpty());
}

TEST_CASE ("every cell, operator and enumerator of the presets has a German name", "[app][explain]")
{
    const auto l = loadAll();
    for (const auto& preset : l.presets)
        for (const auto& cell : preset.cells)
        {
            INFO (cell.id);
            REQUIRE (cellNameKnown (cell.id));
            REQUIRE (cellNameDe (cell.id) != juce::String (cell.id));
        }
    for (int i = 0; i <= static_cast<int> (riff::OpId::PiFragment); ++i)
    {
        const auto name = riff::opName (static_cast<riff::OpId> (i));
        INFO (name);
        REQUIRE (operatorNameKnown (name));
        REQUIRE (operatorNameDe (name) != juce::String (name));
    }
    const auto sameInGerman = [] (const std::string& n) { return n == "Breakdown" || n == "Tremolo" || n == "Normal" || n == "AAAB" || n == "ABB"; };
    const auto check = [&] (const std::string& n)
    {
        INFO (n);
        REQUIRE (enumNameDe (n).isNotEmpty());
        if (! sameInGerman (n))
            REQUIRE (enumNameDe (n) != juce::String (n));
    };
    for (int i = 0; i <= static_cast<int> (riff::RiffType::Compound); ++i)
        check (riff::enumName (static_cast<riff::RiffType> (i)));
    for (int i = 0; i <= static_cast<int> (riff::Feel::Octuple); ++i)
        check (riff::enumName (static_cast<riff::Feel> (i)));
    for (int i = 0; i <= static_cast<int> (riff::Schema::Loop); ++i)
        check (riff::enumName (static_cast<riff::Schema> (i)));
    for (int i = 0; i <= static_cast<int> (riff::Seam::Blend); ++i)
        check (riff::enumName (static_cast<riff::Seam> (i)));
}

TEST_CASE ("unknown names stay as they are and do not crash", "[app][explain]")
{
    const auto l = loadAll();
    REQUIRE_FALSE (cellNameKnown ("gibt-es-nicht"));
    REQUIRE (cellNameDe ("gibt-es-nicht") == "gibt-es-nicht");
    REQUIRE (operatorNameDe ("nope") == "nope");
    REQUIRE (enumNameDe ("Nope") == "Nope");
    REQUIRE (enumNameDe ("").isEmpty());
    riff::ExplainEntry e { "rhythm", "rhythm.cell", "PRAXIS", -1, { { "cell", "gibt-es-nicht" } } };
    REQUIRE (explainText (e, l.reg).contains ("gibt-es-nicht"));
}

TEST_CASE ("singular and plural, and no empty statements", "[app][explain]")
{
    const auto l = loadAll();
    const auto text = [&] (const char* rule, std::map<std::string, std::string> args)
    { return explainText ({ "rhythm", rule, "PRAXIS", -1, std::move (args) }, l.reg); };
    REQUIRE (text ("rhythm.accents", { { "added", "1" } }).startsWith ("1 Akzent gesetzt"));
    REQUIRE (text ("rhythm.accents", { { "added", "3" } }).startsWith ("3 Akzente gesetzt"));
    REQUIRE_FALSE (text ("rhythm.accents", { { "added", "0" } }).startsWith ("0 "));

    const auto roles = [&] (const char* pedal, const char* breaks)
    { return text ("pitch.roles", { { "pedal", pedal }, { "breaks", breaks }, { "type", "PedalTone" } }); };
    REQUIRE (roles ("1", "1").contains ("1 Pedalton und 1 Break-Note"));
    REQUIRE (roles ("4", "2").contains ("4 Pedaltöne und 2 Break-Noten"));
    REQUIRE (roles ("3", "0").contains ("3 Pedaltöne"));
    REQUIRE_FALSE (roles ("3", "0").contains ("0 Break"));
    REQUIRE_FALSE (roles ("0", "2").contains ("0 Pedal"));
    REQUIRE_FALSE (roles ("0", "0").contains ("0 "));
    REQUIRE_FALSE (text ("rhythm.gridAdjusted", { { "from", std::to_string (riff::kEighth) }, { "to", std::to_string (riff::kSixteenth) } }).contains ("Ticks"));
}
