#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>

#include "riffimport/Corpus.h"
#include "riffimport/Profile.h"
#include "riffimport/ProfileIo.h"
#include "SyntheticCorpus.h"

using namespace riff;
using namespace riff::style;
namespace fs = std::filesystem;
using namespace riff::test;

namespace
{
const BandProfile* findBand (const StyleProfile& p, const std::string& band)
{
    for (const auto& g : p.genres)
        for (const auto& b : g.bands)
            if (b.band == band)
                return &b;
    return nullptr;
}

bool hasMarker (const BandProfile& b, const std::string& group, const std::string& key, bool more)
{
    return std::any_of (b.markers.begin(), b.markers.end(),
                        [&] (const Marker& m) { return m.group == group && m.key == key && (m.z > 0) == more; });
}
}

TEST_CASE ("profile: two bands of a genre are told apart, and the excluded songs stay out", "[profile]")
{
    TempCorpus c;
    for (int i = 0; i < 6; ++i)
    {
        c.song ("Metal", "Chug", "Song " + std::to_string (i), chug (i + 2));
        c.song ("Metal", "Hell", "Song " + std::to_string (i), chords (i + 5));
    }
    c.song ("Metal", "Chug", "Solo", chords (9), R"({ "spur": "lead" })");
    c.song ("Metal", "Chug", "Fremd", chords (10), R"({ "cover": true })");
    c.song ("Metal", "Chug", "Song 0 live", chug (2));
    REQUIRE (import::importCorpus (c.path).errors.empty());

    const auto p = buildProfile (c.path);
    REQUIRE (p.genres.size() == 1);
    const auto& genre = p.genres[0];
    REQUIRE (genre.bands.size() == 2);
    const auto* a = findBand (p, "Chug");
    const auto* b = findBand (p, "Hell");
    REQUIRE (a != nullptr);
    REQUIRE (b != nullptr);

    // Lead track, cover and duplicate are not counted, and the notes say so.
    CHECK (a->songs.size() == 6);
    const auto noted = [&] (const std::string& what) {
        return std::any_of (a->notes.begin(), a->notes.end(), [&] (const std::string& n) { return n.find (what) != std::string::npos; });
    };
    CHECK (noted ("Lead-Spur"));
    CHECK (noted ("Cover"));
    CHECK (noted ("Duplikat"));

    // Two riff families per song.
    CHECK (a->riffs.size() == 12);
    CHECK (b->riffs.size() == 12);
    for (const auto& s : a->songs)
        CHECK (s.riffs == 2);

    // What sets the bands apart, both ways.
    CHECK (hasMarker (*a, "technik", "m", true));
    CHECK (hasMarker (*b, "technik", "m", false));
    CHECK (hasMarker (*a, "textur", "perkussiv", true));
    for (const auto& m : a->markers)
    {
        CHECK (std::isfinite (m.z));
        CHECK (! m.text.empty());
        if (m.z > 0)
            CHECK (! m.songs.empty());
    }

    // Axes: the chug band is heavier on energy and darker, the chord band brighter.
    CHECK (a->axes.energie > b->axes.energie);
    CHECK (b->axes.hell > a->axes.hell);

    // Smoothing keeps shares between band and genre, with the band weight n / (n + k).
    CHECK (a->bandWeight.at ("technik") == Catch::Approx (12.0 / 22.0));
    const double own = a->raw.at ("technik").p ("m"), pooled = genre.pooled.at ("technik").p ("m");
    const double sm = a->smoothed.at ("technik").p ("m");
    CHECK (sm < own);
    CHECK (sm > pooled);

    // Every song of each band is found again by its features.
    CHECK (genre.separability == Catch::Approx (1.0));
    CHECK (genre.chance == Catch::Approx (0.5));

    // Gestures recur across songs.
    REQUIRE (! a->gestures.empty());
    for (const auto& g : a->gestures)
    {
        CHECK (g.songs.size() >= 2);
        CHECK (g.length >= 2);
        CHECK (g.length <= 6);
    }

    // Saturation steps over the songs.
    REQUIRE (! a->saturation.empty());
    CHECK (a->saturation.back().songs == 6);

    // Under 16 riffs: one type.
    CHECK (a->types.size() == 1);
}

TEST_CASE ("profile: deterministic, and the hash follows input and settings", "[profile]")
{
    TempCorpus c;
    c.song ("Metal", "Chug", "Eins", chug (3));
    c.song ("Metal", "Chug", "Zwei", chug (5));
    REQUIRE (import::importCorpus (c.path).errors.empty());
    const auto p1 = buildProfile (c.path);
    const auto p2 = buildProfile (c.path);
    CHECK (profileToJson (p1) == profileToJson (p2));
    CHECK (! p1.hash.empty());

    ProfileSettings other;
    other.shrinkK = 5;
    CHECK (buildProfile (c.path, other).hash != p1.hash);

    c.song ("Metal", "Chug", "Drei", chug (7));
    REQUIRE (import::importCorpus (c.path).errors.empty());
    CHECK (buildProfile (c.path).hash != p1.hash);
}

TEST_CASE ("profile: missing index is a warning, a single band gets no markers", "[profile]")
{
    TempCorpus c;
    const auto empty = buildProfile (c.path);
    REQUIRE (empty.warnings.size() == 1);
    CHECK (empty.genres.empty());

    c.song ("Indie", "Allein", "Eins", chords (3));
    REQUIRE (import::importCorpus (c.path).errors.empty());
    const auto p = buildProfile (c.path);
    const auto* b = findBand (p, "Allein");
    REQUIRE (b != nullptr);
    CHECK (b->markers.empty());
    CHECK (std::any_of (b->notes.begin(), b->notes.end(),
                        [] (const std::string& n) { return n.find ("Einzige Band") != std::string::npos; }));
    CHECK (p.genres[0].separability == -1);
}
