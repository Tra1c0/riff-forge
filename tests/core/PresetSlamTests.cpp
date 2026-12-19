#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"

#include <set>
#include <string>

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

namespace
{
std::size_t fretPositions (const Riff& r)
{
    std::set<std::pair<int, int>> pos;
    for (const auto& e : r.events)
        for (const auto& n : e.notes)
            pos.insert ({ n.string, n.fret });
    return pos.size();
}

/** Onsets in one beat are all on sixteenths or all on sixteenth triplets: no 32nd-triplet slivers. */
bool notatable (const Riff& r)
{
    for (const auto& b : r.bars)
        for (Tick beat = b.start; beat < b.start + b.sig.barTicks(); beat += b.sig.beatTicks())
        {
            bool straight = true, triplet = true;
            for (const auto& e : r.events)
                if (e.onset >= beat && e.onset < beat + b.sig.beatTicks())
                {
                    straight = straight && (e.onset - beat) % kSixteenth == 0;
                    triplet = triplet && (e.onset - beat) % kSixteenthTriplet == 0;
                }
            if (! straight && ! triplet)
                return false;
        }
    return true;
}
}

TEST_CASE ("slam breakdowns move and sound their motif", "[genre][slam]")
{
    // Regression: four bars of quarter hit + quarter rest on the open string, the drawn motif never sounding.
    const auto p = test::loadGenre ("slam");
    int static_ = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        INFO ("seed " << seed);
        const auto r = test::coupled (p, seed);
        static_ += fretPositions (r.riff) <= 2 ? 1 : 0;
        CHECK (notatable (r.riff));
        std::string prev;
        for (const auto& e : r.riff.explanation)
            if (e.ruleId == "rhythm.cell" && e.bar >= 0)
            {
                const auto& cell = e.args.at ("cell");
                CHECK_FALSE ((cell == "hold" && prev == "hold"));
                prev = cell;
            }
    }
    CHECK (static_ <= 10);
}

TEST_CASE ("straight cells on a triplet grid leave no slivers in a polymetric cycle", "[genre][djent]")
{
    const auto p = test::loadGenre ("djent");
    for (std::uint64_t seed = 1; seed <= 100; ++seed)
    {
        INFO ("seed " << seed);
        const auto r = test::coupled (p, seed, [] (Params& q) { q.rhythm.grid = kSixteenthTriplet; });
        for (const auto& e : r.riff.events)
            CHECK (e.duration % kSixteenth == 0);
    }
}
