#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"

using namespace riff;

TEST_CASE ("djent holds the hard properties", "[genre][djent]")
{
    test::checkHardProperties (test::loadGenre ("djent"));
}

TEST_CASE ("djent runs a 23-step cycle over an audible 4/4", "[genre][djent]")
{
    const auto p = test::loadGenre ("djent");
    constexpr Tick kCycle = 23 * kSixteenth;
    for (std::uint64_t seed = 1; seed <= 100; ++seed)
    {
        INFO ("seed " << seed);
        const auto r = test::coupled (p, seed);
        REQUIRE (r.layers.rhythm.cycleStarts == std::vector<Tick> { 0, kCycle, 2 * kCycle, 3 * kCycle, 4 * kCycle, 5 * kCycle });
        std::vector<Tick> first, second;
        for (const auto& e : r.riff.events)
        {
            if (e.onset % kCycle == 0)
                REQUIRE ((e.artic & Accent) != 0);
            if (e.onset < kCycle)
                first.push_back (e.onset);
            else if (e.onset < 2 * kCycle)
                second.push_back (e.onset - kCycle);
        }
        REQUIRE (first == second);
        REQUIRE (test::drumTimes (r.riff, DrumVoice::Crash) == std::vector<Tick> { 0 });
        const auto hats = test::drumTimes (r.riff, DrumVoice::HatClosed);
        REQUIRE (hats.size() == 31);
        for (std::size_t i = 0; i < hats.size(); ++i)
            REQUIRE (hats[i] == static_cast<Tick> (i + 1) * kQuarter);
        const auto snare = test::drumTimes (r.riff, DrumVoice::Snare);
        REQUIRE (snare.size() == 8);
        for (std::size_t b = 0; b < 8; ++b)
            REQUIRE (snare[b] == static_cast<Tick> (b) * kWhole + kHalf);
    }
}

TEST_CASE ("djent variants stay valid", "[genre][djent]")
{
    const auto p = test::loadGenre ("djent");
    using Change = void (*) (Params&);
    const std::vector<std::pair<const char*, Change>> cases {
        { "16 bars", [] (Params& q) { q.global.riffBars = 16; } },
        { "32 bars", [] (Params& q) { q.global.riffBars = 32; } },
        { "cycle 7", [] (Params& q) { q.rhythm.cycleSteps = 7; } },
        { "cycle 9", [] (Params& q) { q.rhythm.cycleSteps = 9; } },
        { "cycle 17", [] (Params& q) { q.rhythm.cycleSteps = 17; } },
        { "cycle 29", [] (Params& q) { q.rhythm.cycleSteps = 29; } },
        { "pad", [] (Params& q) { q.rhythm.seam = Seam::Pad; } },
        { "blend", [] (Params& q) { q.rhythm.seam = Seam::Blend; } },
        { "no polymeter", [] (Params& q) { q.rhythm.polymeter = false; } },
        { "no polymeter 7/8", [] (Params& q) { q.rhythm.polymeter = false; q.global.barSigs = { { 7, 8 } }; } },
        { "8 strings", [] (Params& q) { q.global.instrument = standardTuning (8); } },
    };
    for (const auto& [name, change] : cases)
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            INFO (name << " seed " << seed);
            Request q { Mode::Coupled, p.defaults, { seed, seed } };
            change (q.params);
            const auto r = generate (q, p);
            REQUIRE (test::propertyDefect (r, q) == "");
            if (! q.params.rhythm.polymeter)
                REQUIRE (p.schemaWeights.count (r.layers.rhythm.schema) == 1);
            if (q.params.global.instrument.strings() == 8)
                for (const auto& e : r.riff.events)
                    if (e.role == Role::Pedal)
                        REQUIRE (e.notes[0].string == 0);
        }
}

TEST_CASE ("djent pitch cycle runs apart from the rhythm cycle", "[genre][djent]")
{
    const auto p = test::loadGenre ("djent");
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto r = test::coupled (p, seed, [] (Params& q) { q.pitch.pitchCycleLength = 5; });
        auto midi = [&] (std::size_t i)
        {
            std::vector<int> v;
            for (const auto& n : r.riff.events[i].notes)
                v.push_back (n.midi);
            return v;
        };
        for (std::size_t i = 0; i + 5 < r.riff.events.size(); ++i)
            REQUIRE (midi (i) == midi (i + 5));
    }
}
