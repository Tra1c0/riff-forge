#include "state/ParamTable.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <set>
#include <sstream>

#include "riffcore/Json.h"
#include "riffcore/Preset.h"

using namespace riffapp;

namespace
{
riff::Preset loadPresetFile (const char* name, riff::SourceRegistry& reg)
{
    const auto read = [] (const std::string& f)
    {
        std::ifstream in (f, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        return riff::Json::parse (ss.str(), nullptr, false);
    };
    std::vector<riff::LoadError> errors;
    auto r = riff::loadSources (read (std::string (RIFF_PRESETS_DIR) + "/sources.json"), errors);
    REQUIRE (r.has_value());
    reg = *r;
    auto p = riff::loadPreset (read (std::string (RIFF_PRESETS_DIR) + "/genres/" + name), reg, errors);
    REQUIRE (p.has_value());
    return *p;
}
}

TEST_CASE ("the parameter table covers every parameter", "[app][paramtable]")
{
    std::set<std::string> expected;
    for (const auto& [path, value] : riff::flatten (riff::toJson (riff::Params {})))
        if (path != "global.presetId")
            expected.insert (path);
    std::set<std::string> actual;
    for (const auto& d : paramTable())
        REQUIRE (actual.insert (d.path).second);
    REQUIRE (actual == expected);
}

TEST_CASE ("parameter table texts and groups", "[app][paramtable]")
{
    const juce::StringArray order { "Global", "Rhythmus", juce::String (juce::CharPointer_UTF8 ("Tonhöhe")), "Technik", "Form", "Spielbarkeit" };
    std::set<std::pair<std::string, std::string>> labels;
    int lastGroup = 0;
    for (const auto& d : paramTable())
    {
        INFO (d.path);
        REQUIRE (d.label.isNotEmpty());
        REQUIRE (d.help.isNotEmpty());
        REQUIRE (labels.insert ({ d.group.toStdString(), d.label.toStdString() }).second);
        const int g = order.indexOf (d.group);
        REQUIRE (g >= 0);
        REQUIRE (g >= lastGroup);
        lastGroup = g;
        REQUIRE (findParam (d.path) == &d);
    }
    REQUIRE (findParam ("global.presetId") == nullptr);
}

TEST_CASE ("choices match the enumerators", "[app][paramtable]")
{
    const std::map<std::string, int> counts {
        { "global.feel", 8 }, { "rhythm.riffType", 8 }, { "rhythm.compoundA", 8 }, { "rhythm.compoundB", 8 },
        { "rhythm.source", 2 }, { "rhythm.seam", 3 }, { "form.schema", 6 }, { "form.ending", 2 },
        { "pitch.contour", 4 }, { "pitch.chordOn", 4 }, { "technique.palmMute", 4 }, { "technique.picking", 3 },
        { "playability.level", 4 } };
    for (const auto& [path, n] : counts)
    {
        INFO (path);
        const auto* d = findParam (path);
        REQUIRE (d != nullptr);
        REQUIRE (d->kind == ParamKind::Choice);
        REQUIRE (d->choices.size() == n);
        REQUIRE (static_cast<int> (d->values.size()) == n);
    }
    const auto j = riff::flatten (riff::toJson (riff::Params {}));
    for (const auto& d : paramTable())
        if (d.kind == ParamKind::Choice)
        {
            INFO (d.path);
            REQUIRE (d.choices.size() == static_cast<int> (d.values.size()));
            REQUIRE (std::find (d.values.begin(), d.values.end(), j.at (d.path)) != d.values.end());
        }
}

TEST_CASE ("parameter bounds follow validate", "[app][paramtable]")
{
    // Bounds that depend on other values or have no upper limit in validate.
    const std::set<std::string> noUpper { "rhythm.cellLength", "pitch.holdTicks" };
    const std::set<std::string> noLower { "pitch.ambitusHigh" };       // lowest valid value is ambitusLow + 1
    const riff::Params defaults;
    const auto base = riff::toJson (defaults);
    const auto with = [&] (const std::string& path, int v)
    {
        auto j = base;
        std::string p;
        for (const char c : path) p += c == '.' ? '/' : c;
        j[riff::Json::json_pointer ("/" + p)] = v;
        riff::Params out;
        std::vector<riff::JsonError> errors;
        REQUIRE (riff::fromJson (j, out, errors));
        return out;
    };
    for (const auto& d : paramTable())
    {
        if (d.kind != ParamKind::Int)
            continue;
        INFO (d.path);
        REQUIRE (d.min < d.max);
        if (! noUpper.count (d.path))
        {
            const auto over = with (d.path, d.max + 1);
            REQUIRE_FALSE (riff::validate (over).empty());
        }
        if (d.autoValue)
        {
            REQUIRE (riff::validate (with (d.path, *d.autoValue)).empty());
            REQUIRE (*d.autoValue < d.min);
        }
        else
        {
            const auto under = with (d.path, d.min - 1);
            REQUIRE_FALSE (riff::validate (under).empty());
        }
        if (! noLower.count (d.path))
        {
            const auto p = with (d.path, d.min);
            const auto issues = riff::validate (p);
            for (const auto& i : issues)
                REQUIRE (i.path != d.path);
        }
    }
}

TEST_CASE ("source badges and tooltips", "[app][paramtable]")
{
    riff::SourceRegistry reg;
    const auto thrash = loadPresetFile ("thrash.json", reg);
    REQUIRE (sourceBadge (thrash, "global.bpm") == "Praxis-Default");
    REQUIRE (sourceBadge (thrash, "global.instrument.tuning").isNotEmpty());

    // Every source key of every preset has a readable badge and a tooltip with the citation.
    for (const char* name : { "thrash.json", "slam.json", "djent.json" })
    {
        const auto p = loadPresetFile (name, reg);
        for (const auto& [path, key] : p.provenance)
        {
            INFO (path);
            const auto badge = sourceBadge (p, path);
            REQUIRE (badge.isNotEmpty());
            if (reg.entries.count (key))
            {
                REQUIRE (badge != juce::String (key));
                REQUIRE (sourceTooltip (p, reg, path).contains (juce::String (reg.entries.at (key).url)));
            }
        }
    }
    REQUIRE (sourceTooltip (thrash, reg, "global.bpm").isNotEmpty());
}

TEST_CASE ("every source of the registry has a short name", "[app][paramtable]")
{
    riff::SourceRegistry reg;
    loadPresetFile ("thrash.json", reg);
    for (const auto& [key, info] : reg.entries)
    {
        INFO (key);
        REQUIRE (sourceName (key) != juce::String (key));
    }
    REQUIRE (sourceName ("PRAXIS") == "Praxis-Default");
    REQUIRE (sourceName ("PRAXIS-REF") == "aus Referenz-Riffs");
    REQUIRE (sourceName ("DEF") == "Definition");
}
