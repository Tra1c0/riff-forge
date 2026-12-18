#include <catch2/catch_test_macros.hpp>

#include "riffimport/Evaluate.h"
#include "riffimport/Features.h"
#include "SyntheticCorpus.h"

using namespace riff;
using namespace riff::style;
using namespace riff::test;

namespace
{
InputSong song (const std::string& band, int i, const std::string& body)
{
    InputSong s;
    s.genre = "Metal";
    s.band = band;
    s.path = "Metal/" + band + "/Song " + std::to_string (i) + ".rifftext";
    s.titel = "Song " + std::to_string (i);
    s.qualitaet = "geprueft";
    s.rifftext = "tuning: E2 A2 D3 G3 B3 E4\nbpm: 160\n" + body;
    return s;
}

std::vector<InputSong> corpus (int songsPerBand)
{
    std::vector<InputSong> in;
    for (int i = 0; i < songsPerBand; ++i)
    {
        in.push_back (song ("Chug", i, chug (i + 2)));
        in.push_back (song ("Hell", i, chords (i + 5)));
    }
    return in;
}

const BandEval* find (const EvalReport& r, const std::string& band)
{
    for (const auto& b : r.bands)
        if (b.band == band)
            return &b;
    return nullptr;
}

EvalSettings settings()
{
    EvalSettings s;
    s.generated = 6;
    return s;
}
}

TEST_CASE ("evaluate: held-back songs, generated riffs and attribution per band", "[evaluate]")
{
    const auto rep = evaluateCorpus (corpus (6), settings());
    REQUIRE (rep.bands.size() == 2);
    const auto* chugBand = find (rep, "Chug");
    REQUIRE (chugBand != nullptr);
    const auto& b = *chugBand;
    // Six songs, every fourth held back with seed 1: one song held back, five for training.
    CHECK (b.heldOutSongs == 1);
    CHECK (b.trainSongs == 5);
    CHECK (b.heldOutRiffs == 2);
    CHECK (b.trainRiffs == 10);
    CHECK (b.generatedRiffs + b.failedRequests == 6);
    REQUIRE (b.generatedRiffs > 0);
    REQUIRE (b.features.size() == featureNames().size());
    for (const auto& f : b.features)
    {
        CHECK (f.overlapGenerated >= 0);
        CHECK (f.overlapGenerated <= 1.0001);
        CHECK (f.overlapTraining >= 0);
        CHECK (f.klGenerated >= 0);
    }
    CHECK (! b.groups.empty());
    // Two clearly different bands: real and generated chug riffs are recognised as the chug band.
    CHECK (b.chance == 0.5);
    CHECK (b.heldOutAttributed == 1.0);
    CHECK (b.generatedAttributed >= 0.8);
    CHECK (b.longestCopy <= 5);
    CHECK (! b.verdict.empty());
}

TEST_CASE ("evaluate: deterministic", "[evaluate]")
{
    const auto a = evaluateCorpus (corpus (4), settings());
    const auto b = evaluateCorpus (corpus (4), settings());
    REQUIRE (a.bands.size() == b.bands.size());
    for (std::size_t i = 0; i < a.bands.size(); ++i)
    {
        CHECK (a.bands[i].meanOverlapGenerated == b.bands[i].meanOverlapGenerated);
        CHECK (a.bands[i].verdict == b.bands[i].verdict);
    }
}

TEST_CASE ("evaluate: too few songs to hold back are said, not hidden", "[evaluate]")
{
    const auto rep = evaluateCorpus (corpus (2), settings());
    const auto* b = find (rep, "Hell");
    REQUIRE (b != nullptr);
    CHECK (b->heldOutSongs == 0);
    CHECK (b->meanOverlapTraining == -1);
    bool said = false;
    for (const auto& v : b->verdict)
        said = said || v.find ("Zu wenige Songs zum Zurückhalten") != std::string::npos;
    CHECK (said);
}
