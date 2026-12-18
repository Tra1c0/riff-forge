#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../support/RiffChecks.h"
#include "../support/TestPresets.h"
#include "riffcore/Generate.h"

using namespace riff;

TEST_CASE ("generated riffs hold the hard properties", "[property]")
{
    const auto preset = loadFixturePreset ("rhythm-test.json");
    using Change = std::function<void (Params&)>;
    std::vector<std::pair<std::string, Change>> cases {
        { "default", [] (Params&) {} },
        { "7/8 x4", [] (Params& p) { p.global.barSigs = { { 7, 8 } }; } },
        { "5/4 x2", [] (Params& p) { p.global.barSigs = { { 5, 4 } }; p.global.riffBars = 2; } },
        { "4/4 7/8", [] (Params& p) { p.global.barSigs = { { 4, 4 }, { 7, 8 } }; } },
        { "40 beginner", [] (Params& p) { p.global.bpm = 40; p.playability = playabilityDefaults (SkillLevel::Beginner); } },
        { "300 beginner", [] (Params& p) { p.global.bpm = 300; p.playability = playabilityDefaults (SkillLevel::Beginner); } },
        { "300 beginner alternate", [] (Params& p) { p.global.bpm = 300; p.playability = playabilityDefaults (SkillLevel::Beginner);
                                                     p.technique.picking = PickingModel::Alternate; } },
        { "downpicking", [] (Params& p) { p.technique.picking = PickingModel::Down; } },
        { "8 strings low root", [] (Params& p) { const auto t = parseTuning ("E1 B1 E2 A2 D3 G3 B3 E4"); REQUIRE (t.has_value());
                                                 p.global.instrument = *t; p.pitch.rootMidi = 24; } },
        { "ambitus over neck", [] (Params& p) { p.pitch.ambitusHigh = 36; p.playability.maxFret = 5; } },
        { "polymeter", [] (Params& p) { p.rhythm.polymeter = true; p.rhythm.cycleSteps = 23; p.global.riffBars = 8; } },
    };
    for (int t = static_cast<int> (RiffType::StraightOpen); t <= static_cast<int> (RiffType::Compound); ++t)
        cases.push_back ({ "type " + std::to_string (t), [t] (Params& p) { p.rhythm.riffType = static_cast<RiffType> (t); } });

    constexpr std::size_t kSeeds = 200;
    for (const auto& [name, change] : cases)
    {
        const auto& apply = change;
        const auto defects = test::collectDefects (3 * kSeeds, [&] (std::size_t i) -> std::string
        {
            const auto seed = static_cast<std::uint64_t> (i % kSeeds + 1);
            Request q { static_cast<Mode> (i / kSeeds), preset.defaults, { seed, seed } };
            apply (q.params);
            const auto d = test::propertyDefect (generate (q, preset), q);
            return d.empty() ? d : "mode " + std::to_string (i / kSeeds) + " seed " + std::to_string (seed) + ": " + d;
        });
        INFO (name);
        REQUIRE (test::firstOf (defects) == "");
    }
}
