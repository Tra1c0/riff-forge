#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

#include "riffimport/Corpus.h"
#include "riffimport/ProfileIo.h"

using namespace riff::style;
namespace fs = std::filesystem;

namespace
{
Distribution dist (double a, double b)
{
    Distribution d;
    d.add ("8tel", a, 0);
    d.add ("Saite+2", b, 1);
    d.add ("8tel", 0.1 / 3, 1);
    return d;
}

StyleProfile filled()
{
    StyleProfile p;
    p.hash = "0123456789abcdef";
    p.settings = { 7.5, 0.25, 3, 5, 12.25, 2.5, 33, 123456789012345ull };
    p.featureNames = { "dichte", "höhe" };
    GenreProfile g;
    g.genre = "Thrash Ätsch";
    g.pooled["rhythmus"] = dist (2, 3.3);
    g.separability = 0.8125;
    g.chance = 0.5;
    BandProfile b;
    b.genre = g.genre;
    b.band = "Mötley Süß";
    b.songs = { { "a/Größe.rifftext", "Größe", "Älbum", "geprueft", 0.7, 2 }, { "a/b.rifftext", "", "", "ki", 1.0 / 3, 1 } };
    b.riffs = { { 0, 3, 4, "Strophe", 2, 0, { 0.1, 1.0 / 3, -2 }, "riff text\nzeile 2 ü" }, { 1, 1, 1, "", 1, -1, {}, "" } };
    b.raw["rhythmus"] = dist (1, 2);
    b.smoothed["rhythmus"] = dist (1.5, 0.25);
    b.bandWeight["rhythmus"] = 0.3;
    b.unknown = { "anschlag" };
    b.markers = { { "rhythmus", "8tel", 2.345, 0.4, 0.2, { 0, 1 }, "spielt öfter Achtel" } };
    b.gestures = { { "a b", "Abschlag Aufschlag", 2, 5, { 0 }, 0.5 } };
    b.types = { { "Art 1", 0, { 0 }, 0.6, true }, { "Art 2", 1, { 1 }, -0.1, false } };
    b.typeStability = 0.77;
    b.axes = { 0.1, 0.2, 0.3, 0.4 };
    b.saturation = { { 1, 0.5, 4 }, { 2, 0.123456, 1 } };
    b.notes = { "nur 2 Songs" };
    g.bands.push_back (b);
    p.genres.push_back (g);
    p.warnings = { "Warnung ü" };
    return p;
}

fs::path tempDir()
{
    std::random_device rd;
    std::ostringstream n;
    n << "riffprofil-tä-" << rd() << rd();
    return fs::temp_directory_path() / riff::import::pathFromUtf8 (n.str());
}
}

TEST_CASE ("profile json round trip is exact", "[profileio]")
{
    const auto p = filled();
    const auto text = profileToJson (p);
    std::string err;
    const auto q = profileFromJson (text, err);
    REQUIRE (q.has_value());
    CHECK (profileToJson (*q) == text);
    const auto& b = q->genres[0].bands[0];
    CHECK (b.songs[1].weight == 1.0 / 3);
    CHECK (b.riffs[0].vector[1] == 1.0 / 3);
    CHECK (b.riffs[0].rifftext == "riff text\nzeile 2 ü");
    CHECK (b.raw.at ("rhythmus").sources.at ("Saite+2").at (1) == 2);
    CHECK (b.types[0].templateOnly);
    CHECK (q->settings.seed == 123456789012345ull);
    CHECK (q->genres[0].separability == 0.8125);
    CHECK (b.band == "Mötley Süß");
}

TEST_CASE ("missing keys keep defaults", "[profileio]")
{
    std::string err;
    const auto q = profileFromJson ("{\"genres\":[{\"genre\":\"X\",\"bands\":[{\"band\":\"Y\"}]}]}", err);
    REQUIRE (q.has_value());
    CHECK (q->settings.shrinkK == 10);
    CHECK (q->genres[0].separability == -1);
    CHECK (q->genres[0].bands[0].axes.hell == -1);
    CHECK (q->genres[0].bands[0].songs.empty());
}

TEST_CASE ("profile json errors", "[profileio]")
{
    std::string err;
    CHECK (! profileFromJson ("{ kaputt", err));
    CHECK (! err.empty());
    err.clear();
    CHECK (! profileFromJson ("{\"hash\": 5}", err));
    CHECK (err.find ("Text erwartet") != std::string::npos);
    err.clear();
    CHECK (! profileFromJson ("{\"genres\":[{\"bands\":[{\"songs\":[{\"weight\":\"x\"}]}]}]}", err));
    CHECK (err.find ("Zahl erwartet") != std::string::npos);
    err.clear();
    CHECK (! profileFromJson ("{\"version\": 999}", err));
    CHECK (err == "Profil stammt aus neuerer Programmversion");
}

TEST_CASE ("band report sections", "[profileio]")
{
    auto p = filled();
    auto r = bandReport (p, p.genres[0], p.genres[0].bands[0]);
    for (const char* h : { "Songs", "Riff-Arten", "Kennzeichen gegenüber Thrash Ätsch", "Gesten", "Achsen", "Sättigung",
                           "Unbekannt (steht nicht in den Tabs)", "Hinweise", "nur Vorlage", "z 2.3", "Gewicht 0.70",
                           "0.123", "Größe" })
        CHECK (r.find (h) != std::string::npos);

    BandProfile empty;
    empty.band = "Leer";
    GenreProfile g;
    g.genre = "G";
    r = bandReport (p, g, empty);
    CHECK (r.find ("hell: unbekannt") != std::string::npos);
    CHECK (r.find ("verschachtelt: unbekannt") != std::string::npos);
    CHECK (r.find ("Riff-Arten\n----------\nkeine") != std::string::npos);
    CHECK (r.find ("Hinweise\n--------\nkeine") != std::string::npos);
}

TEST_CASE ("writeProfile creates files and deletes nothing", "[profileio]")
{
    const auto dir = tempDir();
    const auto keep = dir / "bleibt.txt";
    fs::create_directories (dir);
    std::ofstream (keep) << "x";
    std::string err;
    REQUIRE (writeProfile (filled(), dir, err));
    CHECK (fs::exists (dir / "profil.json"));
    CHECK (fs::exists (dir / riff::import::pathFromUtf8 ("Thrash Ätsch") / riff::import::pathFromUtf8 ("Mötley Süß.txt")));
    CHECK (fs::exists (keep));
    std::stringstream ss;
    {
        // Closed before the clean-up: Windows cannot remove an open file.
        std::ifstream in (dir / "profil.json", std::ios::binary);
        ss << in.rdbuf();
    }
    CHECK (profileFromJson (ss.str(), err).has_value());
    std::error_code ec;
    fs::remove_all (dir, ec);
}
