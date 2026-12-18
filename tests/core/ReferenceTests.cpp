#include <catch2/catch_test_macros.hpp>

#include <map>

#include "../support/GenreChecks.h"
#include "riffcore/RiffText.h"

using namespace riff;

namespace
{
const char* const kGenres[] { "thrash", "slam", "djent" };

Riff loadReference (const std::string& genre, int n)
{
    std::ifstream in (std::filesystem::path (RIFF_TESTS_DIR) / "reference" / genre / ("ref-" + std::to_string (n) + ".rifftext"),
                      std::ios::binary);
    REQUIRE (in.good());
    std::stringstream ss;
    ss << in.rdbuf();
    std::vector<RiffTextError> errors;
    auto r = parseRiffText (ss.str(), errors);
    for (const auto& e : errors)
        UNSCOPED_INFO (genre << " " << n << " line " << e.line << ": " << e.message);
    REQUIRE (r.has_value());
    return *r;
}
}

TEST_CASE ("reference riffs are valid, playable and inside their own targets", "[reference]")
{
    for (const std::string genre : kGenres)
    {
        const auto p = test::loadGenre (genre);
        for (int n = 1; n <= 6; ++n)
        {
            INFO (genre << " ref-" << n);
            const auto r = loadReference (genre, n);
            REQUIRE (checkInvariants (r).empty());
            REQUIRE (static_cast<int> (r.bars.size()) == p.defaults.global.riffBars);
            REQUIRE (r.bpm == p.defaults.global.bpm);
            REQUIRE (r.instrument.openMidi == p.defaults.global.instrument.openMidi);
            const auto m = measureRiff (r, p.defaults);
            REQUIRE (m.playability.playable());
            for (const auto& row : metricRows (m.metrics, p.targets))
            {
                INFO (row.id << " " << row.value << " in " << row.target.lo << ".." << row.target.hi);
                REQUIRE (row.verdict == Verdict::Within);
            }
        }
    }
}

TEST_CASE ("generated riffs lie in the target ranges", "[reference]")
{
    // PRAXIS threshold: at least 80 % of the seeds per metric.
    for (const std::string genre : kGenres)
    {
        const auto p = test::loadGenre (genre);
        std::map<std::string, int> within, below;
        for (std::uint64_t seed = 1; seed <= 200; ++seed)
            for (const auto& row : metricRows (test::coupled (p, seed).metrics, p.targets))
            {
                within[row.id] += row.verdict == Verdict::Within ? 1 : 0;
                below[row.id] += row.verdict == Verdict::Below ? 1 : 0;
            }
        REQUIRE (within.size() == 6);
        for (const auto& [id, n] : within)
        {
            INFO (genre << " " << id << ": within " << n << ", below " << below[id] << ", above " << 200 - n - below[id]);
            CHECK (n * 100 >= 200 * 80);
        }
    }
}
