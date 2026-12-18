#include <catch2/catch_test_macros.hpp>
#include <cstdlib>

#include "../support/GenreChecks.h"
#include "riffcore/AsciiTab.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
Riff parse (const std::string& text)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText (text, errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (e.line << ": " << e.message);
    REQUIRE (r.has_value());
    return *r;
}

Riff parseStd (const std::string& bars, int bpm = 120)
{
    return parse ("tuning: E2 A2 D3 G3 B3 E4\nbpm: " + std::to_string (bpm) + "\n" + bars + "\n");
}

std::vector<std::string> lines (const std::string& s)
{
    std::vector<std::string> out;
    std::stringstream ss (s);
    for (std::string l; std::getline (ss, l);)
        out.push_back (l);
    return out;
}

/** Every system (block between blank lines after the header) has lines of equal length. */
void checkSystems (const std::string& tab, std::size_t maxWidth = 1000)
{
    const auto ls = lines (tab);
    std::size_t len = 0;
    for (std::size_t i = 2; i < ls.size(); ++i)
    {
        if (ls[i].empty())
        {
            len = 0;
            continue;
        }
        if (len == 0)
            len = ls[i].size();
        REQUIRE (ls[i].size() == len);
        REQUIRE (ls[i].size() <= maxWidth);
    }
}
}

TEST_CASE ("ascii: documented example, character by character", "[ascii]")
{
    const auto riff = parseStd ("4/4 | 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m 8:6/0m 16:6/0m 16:6/0m |", 180);
    const std::string expected =
        "# demo | 180 BPM | Tuning E2 A2 D3 G3 B3 E4\n"
        "\n"
        "PM|M---M-M-M---M-M-M---M-M-M---M-M-|\n"
        "E |--------------------------------|\n"
        "B |--------------------------------|\n"
        "G |--------------------------------|\n"
        "D |--------------------------------|\n"
        "A |--------------------------------|\n"
        "E |0---0-0-0---0-0-0---0-0-0---0-0-|\n"
        "  |E---S-S-E---S-S-E---S-S-E---S-S-|\n";
    CHECK (toAsciiTab (riff, { 100, "demo" }) == expected);
}

TEST_CASE ("ascii: power chord shares a column", "[ascii]")
{
    const auto tab = toAsciiTab (parseStd ("4/4 | 4:5/2+4/4 #20160:r |"), { 100, "t" });
    const auto ls = lines (tab);
    std::string a, d;
    for (const auto& l : ls)
    {
        if (l.rfind ("A |", 0) == 0) a = l;
        if (l.rfind ("D |", 0) == 0) d = l;
    }
    REQUIRE (a.size() > 5);
    CHECK (a.substr (3, 2) == "2-");
    CHECK (d.substr (3, 2) == "4-");
}

TEST_CASE ("ascii: fret 12 widens the system to three characters", "[ascii]")
{
    const auto tab = toAsciiTab (parseStd ("4/4 | 4:6/12 4:6/0 2:r |"), { 100, "t" });
    checkSystems (tab);
    CHECK (tab.find ("|-12") != std::string::npos);
    const auto ls = lines (tab);
    // 4 beats of 6720 -> grid 1680 -> 16 cells of 3 characters
    CHECK (ls[2].size() == 3 + 16 * 3 + 1);
}

TEST_CASE ("ascii: technique marks are shown before and after the fret", "[ascii]")
{
    const auto tab = toAsciiTab (parseStd ("4/4 | 4:6/5 4:6/7h 4:6/7p 4:6/7b |"), { 100, "t" });
    checkSystems (tab);
    CHECK (tab.find ("h7-") != std::string::npos);
    CHECK (tab.find ("p7-") != std::string::npos);
    CHECK (tab.find ("-7b") != std::string::npos);
}

TEST_CASE ("ascii: eight strings give eight string rows", "[ascii]")
{
    const auto riff = parse ("tuning: F#1 B1 E2 A2 D3 G3 B3 E4\nbpm: 120\n4/4 | 4:8/0 4:8/3 2:r |\n");
    const auto ls = lines (toAsciiTab (riff, { 100, "t" }));
    // header, blank, 8 string rows, rhythm row
    REQUIRE (ls.size() == 11);
    CHECK (ls[2].rfind ("E |", 0) == 0);
    CHECK (ls[9].rfind ("F#|", 0) == 0);
}

TEST_CASE ("ascii: triplet eighths use twelve cells", "[ascii]")
{
    const auto tab = toAsciiTab (parseStd ("4/4 | 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 8t:6/0 |"), { 100, "t" });
    const auto ls = lines (tab);
    REQUIRE (ls.size() > 3);
    CHECK (ls[2].size() == 3 + 12 * 2 + 1);
    CHECK (ls.back().find ("E3") != std::string::npos);
}

TEST_CASE ("ascii: eight bars wrap into systems", "[ascii]")
{
    std::string bars;
    for (int i = 0; i < 8; ++i)
        bars += "4/4 | 4:6/0m 4:6/3 4:6/5> 4:6/0 |\n";
    const auto tab = toAsciiTab (parseStd (bars), { 100, "t" });
    checkSystems (tab, 100);
    int systems = 0;
    for (const auto& l : lines (tab))
        if (l.rfind ("PM|", 0) == 0)
            ++systems;
    CHECK (systems >= 2);
}

TEST_CASE ("ascii: generated riffs have equal line lengths per system", "[ascii]")
{
    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = test::loadGenre (id);
        for (std::uint64_t seed = 1; seed <= 50; ++seed)
        {
            const auto r = generate ({ Mode::Coupled, preset.defaults, { seed, seed } }, preset);
            checkSystems (toAsciiTab (r.riff, { 100, id }), 100);
        }
    }
}

TEST_CASE ("ascii: golden files", "[ascii]")
{
    for (const std::string id : { "thrash", "slam", "djent" })
    {
        const auto preset = test::loadGenre (id);
        const auto r = generate ({ Mode::Coupled, preset.defaults, { 1, 1 } }, preset);
        const auto text = toAsciiTab (r.riff, { 100, id + "-coupled-seed1" });
        const auto file = std::filesystem::path (RIFF_TESTS_DIR) / "golden" / "ascii" / (id + "-coupled-seed1.txt");
#pragma warning(suppress : 4996)
        const bool update = std::getenv ("RIFF_UPDATE_GOLDEN") != nullptr;
        if (update)
        {
            std::ofstream (file, std::ios::binary) << text;
            continue;
        }
        std::ifstream in (file, std::ios::binary);
        INFO (file.string() << " missing: run the tests once with RIFF_UPDATE_GOLDEN=1");
        REQUIRE (in.good());
        std::stringstream ss;
        ss << in.rdbuf();
        auto expected = ss.str();
        std::erase (expected, '\r');
        CHECK (text == expected);
    }
}
