#include <catch2/catch_test_macros.hpp>

#include "../support/GenreChecks.h"
#include "riffcore/GoldenCases.h"
#include "riffcore/RiffText.h"
#include "riffcore/Spelling.h"

using namespace riff;

namespace
{
Riff parse (const std::string& bars)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText ("tuning: E2 A2 D3 G3 B3 E4\nbpm: 120\n" + bars + "\n", errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.line << ": " << e.message);
    REQUIRE (r.has_value());
    return *r;
}

Tick sum (const NotatedBar& b)
{
    Tick t = 0;
    for (const auto& g : b.glyphs)
        t += g.duration;
    return t;
}
}

TEST_CASE ("spelling: note of 8400 ticks is a quarter tied to a sixteenth", "[spelling]")
{
    const auto bars = spell (parse ("4/4 | #8400:6/0 #18480:r |"));
    REQUIRE (bars.size() == 1);
    const auto& g = bars[0].glyphs;
    REQUIRE (g.size() >= 2);
    CHECK (g[0].type == 4);
    CHECK (g[0].tieToNext);
    CHECK (g[1].type == 16);
    CHECK (g[1].tieFromPrev);
    CHECK_FALSE (g[1].tieToNext);
}

TEST_CASE ("spelling: 5040 ticks on a beat is one dotted eighth", "[spelling]")
{
    const auto bars = spell (parse ("4/4 | #5040:6/0 #1680:r 2:r 4:r |"));
    const auto& g = bars[0].glyphs;
    REQUIRE (g[0].type == 8);
    CHECK (g[0].dots == 1);
    CHECK (g[0].duration == 5040);
    CHECK_FALSE (g[0].tieToNext);
}

TEST_CASE ("spelling: off-beat note is split at the beat", "[spelling]")
{
    const auto bars = spell (parse ("4/4 | 16:r #6720:6/0 #18480:r |"));
    const auto& g = bars[0].glyphs;
    // rest 1680, then note 1680..8400: dotted eighth (to the beat at 6720) tied to a sixteenth
    REQUIRE (g.size() >= 3);
    CHECK (g[0].eventIndex == -1);
    CHECK (g[1].type == 8);
    CHECK (g[1].dots == 1);
    CHECK (g[1].tieToNext);
    CHECK (g[2].type == 16);
    CHECK (g[2].tieFromPrev);
}

TEST_CASE ("spelling: 6720 ticks over the bar line splits into two eighths", "[spelling]")
{
    // note starts at 23520, lasts 6720: 3360 in bar one, 3360 in bar two
    const auto bars = spell (parse ("4/4 | #23520:r 8:6/0 |\n4/4 | 8:~ #23520:r |"));
    REQUIRE (bars.size() == 2);
    const auto& a = bars[0].glyphs.back();
    const auto& b = bars[1].glyphs.front();
    CHECK (a.type == 8);
    CHECK (b.type == 8);
    CHECK (a.tieToNext);
    CHECK (b.tieFromPrev);
    CHECK (a.eventIndex == b.eventIndex);
}

TEST_CASE ("spelling: gap of 13440 from beat 3 is one half rest", "[spelling]")
{
    const auto bars = spell (parse ("4/4 | 2:6/0 2:r |"));
    const auto& g = bars[0].glyphs;
    REQUIRE (g.size() == 2);
    CHECK (g[1].eventIndex == -1);
    CHECK (g[1].type == 2);
    CHECK (g[1].onset == kHalf);
    CHECK_FALSE (g[1].tieFromPrev);
}

TEST_CASE ("spelling: three triplet eighths", "[spelling]")
{
    const auto bars = spell (parse ("4/4 | 8t:6/0 8t:6/0 8t:6/0 #20160:r |"));
    const auto& g = bars[0].glyphs;
    REQUIRE (g.size() >= 3);
    for (int i = 0; i < 3; ++i)
    {
        CHECK (g[static_cast<std::size_t> (i)].type == 8);
        CHECK (g[static_cast<std::size_t> (i)].triplet);
        CHECK (g[static_cast<std::size_t> (i)].duration == kEighthTriplet);
        CHECK_FALSE (g[static_cast<std::size_t> (i)].irregular);
    }
}

TEST_CASE ("spelling: 7/8 bar with one note sums to 23520", "[spelling]")
{
    const auto bars = spell (parse ("7/8 | #23520:6/0 |"));
    REQUIRE (bars.size() == 1);
    CHECK (sum (bars[0]) == 23520);
    for (const auto& g : bars[0].glyphs)
        CHECK_FALSE (g.irregular);
}

TEST_CASE ("spelling: golden cases and seeds 1..100 are complete and regular", "[spelling]")
{
    const std::string genres[] = { "thrash", "slam", "djent" };
    for (const auto& id : genres)
    {
        const auto preset = test::loadGenre (id);
        std::vector<Riff> riffs;
        for (const auto& f : goldenFiles (preset))
            if (f.name.ends_with (".rifftext"))
            {
                std::vector<RiffTextError> errors;
                auto r = parseRiffText (f.content, errors);
                REQUIRE (r.has_value());
                riffs.push_back (*r);
            }
        for (std::uint64_t seed = 1; seed <= 100; ++seed)
            riffs.push_back (generate ({ Mode::Coupled, preset.defaults, { seed, seed } }, preset).riff);

        for (const auto& riff : riffs)
        {
            const auto bars = spell (riff);
            REQUIRE (bars.size() == riff.bars.size());
            std::vector<int> seen (riff.events.size(), 0);
            for (const auto& b : bars)
            {
                REQUIRE (sum (b) == b.sig.barTicks());
                for (const auto& g : b.glyphs)
                {
                    REQUIRE_FALSE (g.irregular);
                    if (g.eventIndex >= 0)
                        ++seen[static_cast<std::size_t> (g.eventIndex)];
                }
            }
            for (const int n : seen)
                REQUIRE (n >= 1);
        }
    }
}
