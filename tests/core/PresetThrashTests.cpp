#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"

using namespace riff;

TEST_CASE ("thrash holds the hard properties", "[genre][thrash]")
{
    test::checkHardProperties (test::loadGenre ("thrash"));
}

TEST_CASE ("thrash shows muted pedals, gallops and dark intervals", "[genre][thrash]")
{
    const auto p = test::loadGenre ("thrash");
    int pedalTone = 0, withGallop = 0, dark = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        INFO ("seed " << seed);
        const auto r = test::coupled (p, seed);
        const int root = p.defaults.global.instrument.openMidi.front();
        bool isDark = false, gallop = false;
        for (const auto& e : r.riff.events)
        {
            if (e.role == Role::Pedal)
                REQUIRE ((e.artic & PalmMute) != 0);
            if (e.role == Role::Break)
                REQUIRE ((e.artic & PalmMute) == 0);
            const int pc = (e.notes.front().midi - root) % 12;
            isDark = isDark || pc == 1 || pc == 6;
        }
        for (const auto& v : r.playability.violations)
            REQUIRE ((v.kind != ViolationKind::DownpickSpeed && v.kind != ViolationKind::AlternateSpeed));

        // Sixteenth pair of every gallop cell: down, up.
        const auto& on = r.layers.rhythm.onsets;
        for (std::size_t i = 0; i + 1 < on.size(); ++i)
            if ((on[i].cellId == "gallop" || on[i].cellId == "revgallop") && on[i + 1].cellId == on[i].cellId
                && on[i].duration == kSixteenth && on[i + 1].duration == kSixteenth && on[i + 1].onset - on[i].onset == kSixteenth
                && (i == 0 || on[i].onset - on[i - 1].onset > kSixteenth))
                REQUIRE ((r.riff.events[i].stroke == Stroke::Down && r.riff.events[i + 1].stroke == Stroke::Up));
        gallop = test::hasEntry (r.riff, "rhythm.cell", "cell", "gallop") || test::hasEntry (r.riff, "rhythm.cell", "cell", "revgallop");
        if (r.layers.rhythm.type == RiffType::PedalTone)
        {
            ++pedalTone;
            withGallop += gallop ? 1 : 0;
        }
        dark += isDark ? 1 : 0;
    }
    REQUIRE (pedalTone > 0);
    REQUIRE (withGallop * 100 >= pedalTone * 30);
    REQUIRE (dark * 100 >= 200 * 50);
}
