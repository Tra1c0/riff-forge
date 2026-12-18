#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "riffcore/RiffText.h"
#include "riffimport/Extract.h"

using namespace riff;
using namespace riff::import;

namespace
{
const std::string kHead = "tuning: E2 A2 D3 G3 B3 E4\nbpm: 120\n";

Riff song (const std::string& bars)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText (kHead + bars, errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    return *r;
}

std::string times (const std::string& s, int n)
{
    std::string out;
    for (int i = 0; i < n; ++i)
        out += s;
    return out;
}

int plays (const Part& p)
{
    int n = 0;
    for (const auto& o : p.occurrences)
        n += o.repeats;
    return n;
}

const std::string kRiffA = "4/4 | 8:6/0m 8:6/0m 8:6/3 8:6/0m 8:6/0m 8:6/5 8:6/0m 8:6/6 |\n"
                           "4/4 | 8:6/0m 8:6/0m 8:6/3 8:6/0m 4:5/2+4/4 4:5/3+4/5 |\n";
}

TEST_CASE ("extract: a two-bar riff played four times is one riff of two bars", "[import][extract]")
{
    const auto ex = extractParts (song (times (kRiffA, 4)), { { "Verse", 1 } });
    REQUIRE (ex.parts.size() == 1);
    const auto& p = ex.parts[0];
    CHECK (p.kind == PartKind::Riff);
    CHECK (p.length == 2 * kWhole);
    CHECK (p.barAligned);
    CHECK (plays (p) == 4);
    CHECK (p.section == "Verse");
    CHECK (p.riff.bars.size() == 2);
    CHECK (p.riff.events.size() == 14);
    CHECK (ex.families == 1);
}

TEST_CASE ("extract: the riff transposed in another section and a bar played once", "[import][extract]")
{
    // Verse: riff A twice. Chorus: riff A up a whole step, twice, then one bar of something else.
    // Two silent bars in between belong to nothing.
    std::string up = kRiffA;
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>> {
             { "6/0", "6/2" }, { "6/3", "6/5" }, { "6/5 ", "6/7 " }, { "6/6", "6/8" }, { "5/2+4/4", "5/4+4/6" }, { "5/3+4/5", "5/5+4/7" } })
        for (std::size_t at = up.find (from); at != std::string::npos; at = up.find (from, at + to.size()))
            up.replace (at, from.size(), to);
    const std::string fill = "4/4 | 16:3/5 16:3/7 16:2/5 16:2/8 2:1/7 4:r |\n";
    const auto r = song (times (kRiffA, 2) + "4/4 | 1:r |\n4/4 | 1:r |\n" + times (up, 2) + fill);
    const auto ex = extractParts (r, { { "Verse", 1 }, { "Chorus", 5 } });
    REQUIRE (ex.parts.size() == 2);
    const auto& riff = ex.parts[0];
    CHECK (riff.kind == PartKind::Riff);
    REQUIRE (riff.occurrences.size() == 2);
    CHECK (riff.occurrences[1].firstBar == 7);
    CHECK (riff.occurrences[1].transpose == 2);
    CHECK (plays (riff) == 4);
    const auto& once = ex.parts[1];
    CHECK (once.kind == PartKind::Fill);
    CHECK (once.firstBar == 11);
    CHECK (once.family == -1);
    CHECK (ex.families == 1);
}

TEST_CASE ("extract: a cycle of three eighths over 4/4 is found against the bar lines", "[import][extract]")
{
    // 0-0-3 in eighths, 32 eighths over four bars: the cycle runs across the bar lines.
    std::string bars;
    const char* cycle[] = { "6/0", "6/0", "6/3" };
    for (int b = 0; b < 6; ++b)
    {
        bars += "4/4 |";
        for (int e = 0; e < 8; ++e)
            bars += std::string (" 8:") + cycle[(b * 8 + e) % 3];
        bars += " |\n";
    }
    const auto ex = extractParts (song (bars), {});
    REQUIRE_FALSE (ex.parts.empty());
    const auto& p = ex.parts[0];
    CHECK (p.length == 3 * kEighth);
    CHECK_FALSE (p.barAligned);
    CHECK (p.kind == PartKind::Riff);
    CHECK (p.riff.bars.size() == 1);
    CHECK (p.riff.bars[0].sig == TimeSig { 3, 8 });
}

TEST_CASE ("extract: an even pulse is a one-bar riff, not a cycle of one note", "[import][extract]")
{
    const auto ex = extractParts (song (times ("4/4 | 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m |\n", 4)), {});
    REQUIRE (ex.parts.size() == 1);
    CHECK (ex.parts[0].length == kWhole);
    CHECK (ex.parts[0].barAligned);
    CHECK (plays (ex.parts[0]) == 4);
}

TEST_CASE ("extract: legato lines high up are a solo, also under a section without the name", "[import][extract]")
{
    const std::string line = "4/4 | 16:1/12 16:1/15h 16:1/12p 16:2/15 16:2/13p 16:2/12p "
                             "16:1/17 16:1/15p 16:1/12p 16:2/15 16:2/13p 16:2/12p 4:3/14b |\n"
                             "4/4 | 16:1/19 16:1/17p 16:1/15p 16:2/17 16:2/15p 16:2/13p 8:3/14 16:2/12 16:2/13h 16:2/15h 16:1/12 4:1/15b |\n";
    const auto ex = extractParts (song (kRiffA + kRiffA + line), { { "Riff", 1 }, { "Bridge", 5 } });
    REQUIRE (ex.parts.size() == 2);
    CHECK (ex.parts[0].kind == PartKind::Riff);
    CHECK (ex.parts[1].kind == PartKind::Solo);
    CHECK_FALSE (ex.parts[1].reasons.empty());
}

TEST_CASE ("extract: the riff under a solo section stays a riff", "[import][extract]")
{
    const auto ex = extractParts (song (times (kRiffA, 4)), { { "Guitar Solo", 1 } });
    REQUIRE (ex.parts.size() == 1);
    CHECK (ex.parts[0].kind == PartKind::Riff);
}

TEST_CASE ("extract: a short figure played three times inside changing bars is a motif", "[import][extract]")
{
    const std::string motif = "8:6/3 16:4/0 16:3/0 16:2/0 16:3/0 16:4/0 16:3/0";
    const auto ex = extractParts (song ("4/4 | " + motif + " " + motif + " |\n4/4 | " + motif + " 4:5/0 4:4/2 |\n4/4 | 1:6/0 |\n"), {});
    REQUIRE_FALSE (ex.parts.empty());
    CHECK (ex.parts[0].length == kHalf);
    CHECK (plays (ex.parts[0]) == 3);
}
