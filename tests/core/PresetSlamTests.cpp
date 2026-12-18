#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"

using namespace riff;

TEST_CASE ("slam holds the hard properties", "[genre][slam]")
{
    test::checkHardProperties (test::loadGenre ("slam"));
}

TEST_CASE ("slam defaults to breakdowns with rests, staccato and unison kick", "[genre][slam]")
{
    const auto p = test::loadGenre ("slam");
    int breakdowns = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        INFO ("seed " << seed);
        const auto r = test::coupled (p, seed);
        if (r.layers.rhythm.type != RiffType::Breakdown)
            continue;
        ++breakdowns;
        bool rest = false, staccato = false;
        std::size_t muted = 0;
        Tick pos = 0;
        std::vector<Tick> guitar;
        for (const auto& e : r.riff.events)
        {
            rest = rest || e.onset > pos;
            pos = e.onset + e.duration;
            staccato = staccato || (e.artic & Staccato) != 0;
            muted += (e.artic & PalmMute) != 0 ? 1 : 0;
            guitar.push_back (e.onset);
        }
        rest = rest || pos < r.riff.length();
        REQUIRE (rest);
        REQUIRE (staccato);
        REQUIRE (muted * 100 >= r.riff.events.size() * 70);
        REQUIRE (test::drumTimes (r.riff, DrumVoice::Kick) == guitar);
        REQUIRE (test::drumTimes (r.riff, DrumVoice::Snare) == std::vector<Tick> { kHalf, kWhole + kHalf, 2 * kWhole + kHalf, 3 * kWhole + kHalf });
    }
    REQUIRE (breakdowns * 100 >= 200 * 60);
}

TEST_CASE ("slam blast feel gives tremolo, slowed when the level demands it", "[genre][slam]")
{
    const auto p = test::loadGenre ("slam");
    int tremolo = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        INFO ("seed " << seed);
        const auto fast = test::coupled (p, seed, [] (Params& q) { q.global.feel = Feel::Quadruple; q.global.bpm = 200;
                                                                   q.playability = playabilityDefaults (SkillLevel::Advanced); });
        if (fast.layers.rhythm.type == RiffType::Tremolo)
        {
            ++tremolo;
            REQUIRE (fast.riff.events[1].onset == kSixteenth);
        }
        const auto slow = test::coupled (p, seed, [] (Params& q) { q.global.feel = Feel::Quadruple; q.global.bpm = 200; });
        if (slow.layers.rhythm.type == RiffType::Tremolo)
        {
            REQUIRE (slow.riff.events[1].onset == kEighth);
            REQUIRE (test::hasEntry (slow.riff, "type.tremolo.slowed"));
        }
    }
    REQUIRE (tremolo * 100 >= 200 * 60);
}

TEST_CASE ("the breakdown generator overrides the feel", "[genre][slam]")
{
    const auto p = test::loadGenre ("slam");
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
        REQUIRE (test::coupled (p, seed, [] (Params& q) { q.form.breakdown = true; q.global.feel = Feel::Normal; })
                     .layers.rhythm.type == RiffType::Breakdown);
}
