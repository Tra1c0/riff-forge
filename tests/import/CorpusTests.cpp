#include <catch2/catch_test_macros.hpp>

#include <random>

#include <cstdio>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "riffcore/RiffText.h"
#include "riffimport/Corpus.h"

using namespace riff;
namespace fs = std::filesystem;
using json = nlohmann::json;

namespace
{
std::string num (double v)
{
    char b[32];
    std::snprintf (b, sizeof b, "%.2f", v);
    return b;
}

/** A self-made page in the layout of a Songsterr export (no real tab): six string lines 8 pt apart,
    bar lines, zeros centred on the lowest line, stems below. Coordinates are PDF user space (y up). */
std::string tabPage (const std::vector<std::pair<double, int>>& notes, const std::vector<double>& barXs, const std::string& extra = {})
{
    const double top = 700, gap = 8, x0 = 40, x1 = 400;
    std::string c;
    for (int k = 0; k < 6; ++k)
        c += num (x0) + " " + num (top - k * gap) + " m " + num (x1) + " " + num (top - k * gap) + " l\n";
    for (const double x : barXs)
        c += num (x) + " " + num (top) + " m " + num (x) + " " + num (top - 5 * gap) + " l\n";
    c += "S\n";
    const double low = top - 5 * gap;
    for (const auto& [x, stem] : notes)
    {
        // "0": outer and inner ellipse, as the tab font draws it.
        auto ellipse = [&] (double cx, double cy, double rx, double ry) {
            const double k = 0.5523;
            c += num (cx + rx) + " " + num (cy) + " m ";
            c += num (cx + rx) + " " + num (cy + k * ry) + " " + num (cx + k * rx) + " " + num (cy + ry) + " " + num (cx) + " " + num (cy + ry) + " c ";
            c += num (cx - k * rx) + " " + num (cy + ry) + " " + num (cx - rx) + " " + num (cy + k * ry) + " " + num (cx - rx) + " " + num (cy) + " c ";
            c += num (cx - rx) + " " + num (cy - k * ry) + " " + num (cx - k * rx) + " " + num (cy - ry) + " " + num (cx) + " " + num (cy - ry) + " c ";
            c += num (cx + k * rx) + " " + num (cy - ry) + " " + num (cx + rx) + " " + num (cy - k * ry) + " " + num (cx + rx) + " " + num (cy) + " c h\n";
        };
        ellipse (x, low, 2.15, 3.35);
        ellipse (x, low, 0.85, 2.3);
        c += "f\n";
        if (stem > 0)
            c += num (x) + " " + num (low - 1.5 * gap) + " m " + num (x) + " " + num (low - (stem == 2 ? 2.25 : 3.0) * gap) + " l S\n";
    }
    c += extra;
    // A font whose codes 1..4 read f, u, l, T, for marks written as text.
    const std::string cmap = "/CIDInit /ProcSet findresource begin 12 dict begin begincmap\n"
                             "4 beginbfchar\n<0001> <0066>\n<0002> <0075>\n<0003> <006C>\n<0004> <0054>\nendbfchar\nendcmap end end\n";
    std::vector<std::string> objs { "<</Type /Catalog /Pages 2 0 R>>", "<</Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 595 842]>>",
                                    "<</Type /Page /Parent 2 0 R /Contents 4 0 R /Resources <</Font <</F1 5 0 R>>>>>>",
                                    "<</Length " + std::to_string (c.size()) + ">> stream\n" + c + "\nendstream",
                                    "<</Type /Font /Subtype /Type0 /BaseFont /AAAAAA+Test /Encoding /Identity-H /ToUnicode 6 0 R"
                                    " /DescendantFonts [7 0 R]>>",
                                    "<</Length " + std::to_string (cmap.size()) + ">> stream\n" + cmap + "\nendstream",
                                    "<</Type /Font /Subtype /CIDFontType2 /DW 500>>" };
    std::string out = "%PDF-1.4\n";
    for (std::size_t i = 0; i < objs.size(); ++i)
        out += std::to_string (i + 1) + " 0 obj\n" + objs[i] + "\nendobj\n";
    return out + "trailer\n<</Root 1 0 R>>\n%%EOF\n";
}

struct TempRoot
{
    fs::path path;
    TempRoot()
    {
        // Unique across parallel test processes (ctest -j): rand() is unseeded and the same in each.
        static int counter = 0;
        std::random_device rd;
        path = fs::temp_directory_path() / ("riffforge-korpus-test-" + std::to_string (++counter) + "-" + std::to_string (rd()) + std::to_string (rd()));
        fs::remove_all (path);
        fs::create_directories (path);
    }
    ~TempRoot()
    {
        std::error_code ec;
        fs::remove_all (path, ec);
    }
};

/** Four quarter notes per bar on the low string, two bars; shift transposes everything. */
Riff makeRiff (int shift, int mid = 40)
{
    Riff r;
    r.instrument = standardTuning (6);
    const TimeSig pattern[] = { { 4, 4 } };
    r.bars = layoutBars (pattern, 2);
    const int frets[] = { 0, 0, 3, 5, 0, 0, 7, 3 };
    for (int i = 0; i < 8; ++i)
    {
        Event e;
        e.onset = i * kQuarter;
        e.duration = kQuarter;
        e.notes.push_back ({ mid + frets[i] + shift, 0, frets[i] + shift });
        r.events.push_back (e);
    }
    return r;
}

fs::path put (const fs::path& dir, const std::string& name, const std::string& content)
{
    fs::create_directories (dir);
    const auto p = dir / import::pathFromUtf8 (name);
    std::ofstream (p, std::ios::binary) << content;
    return p;
}

std::string slurp (const fs::path& p)
{
    std::ifstream in (p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

json loadJson (const fs::path& p)
{
    return json::parse (slurp (p));
}

const import::CorpusSong* find (const import::CorpusResult& r, const std::string& path)
{
    for (const auto& s : r.songs)
        if (s.path == path)
            return &s;
    return nullptr;
}
}

TEST_CASE ("corpus: rifftext source gets a meta file with defaults", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "Deathcore" / "Band A";
    put (dir, "Song One.rifftext", printRiffText (makeRiff (0), false));
    const auto result = import::importCorpus (t.path);
    REQUIRE (result.errors.empty());
    REQUIRE (result.songs.size() == 1);
    const auto& s = result.songs[0];
    CHECK (s.path == "Deathcore/Band A/Song One.rifftext");
    CHECK (s.takte == 2);
    CHECK (s.anschlaege == 8);
    const auto meta = loadJson (dir / "Song One.meta.json");
    CHECK (meta["titel"] == "Song One");
    CHECK (meta["genre"] == "Deathcore");
    CHECK (meta["band"] == "Band A");
    CHECK (meta["quelle"] == "rifftext");
    CHECK (meta["qualitaet"] == "unbekannt");
    CHECK (meta["cover"] == false);
    CHECK (meta["spur"] == "rhythmus");
    CHECK (meta["album"] == "");
    CHECK (meta["abschnitte"].is_array());
    CHECK (meta["bearbeitet"] == false);
    CHECK (meta["takte"] == 2);
    CHECK (meta["anschlaege"] == 8);
}

TEST_CASE ("corpus: re-import keeps user fields and stored sections", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "g" / "b";
    put (dir, "s.rifftext", printRiffText (makeRiff (0), false));
    import::importCorpus (t.path);
    auto meta = loadJson (dir / "s.meta.json");
    meta["qualitaet"] = "geprueft";
    meta["cover"] = true;
    meta["spur"] = "lead";
    meta["album"] = "Album X";
    meta["abschnitte"] = json::array ({ { { "takt", 2 }, { "name", "Chorus" } } });
    put (dir, "s.meta.json", meta.dump());
    const auto result = import::importCorpus (t.path);
    REQUIRE (result.songs.size() == 1);
    const auto after = loadJson (dir / "s.meta.json");
    CHECK (after["qualitaet"] == "geprueft");
    CHECK (after["cover"] == true);
    CHECK (after["spur"] == "lead");
    CHECK (after["album"] == "Album X");
    CHECK (after["abschnitte"][0]["name"] == "Chorus");
    CHECK (result.songs[0].abschnitte.size() == 1);
}

TEST_CASE ("corpus: invalid meta json is reported and left alone", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "g" / "b";
    put (dir, "s.rifftext", printRiffText (makeRiff (0), false));
    put (dir, "s.meta.json", "{ not json");
    const auto result = import::importCorpus (t.path);
    CHECK (result.errors.size() == 1);
    CHECK (result.songs.empty());
    CHECK (slurp (dir / "s.meta.json") == "{ not json");
}

TEST_CASE ("corpus: a pdf is imported and an edited rifftext is never overwritten", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "Metal" / import::pathFromUtf8 ("Bänd Ü");
    const auto pdfV1 = tabPage ({ { 60, 1 }, { 100, 1 }, { 140, 1 }, { 180, 1 }, { 240, 2 }, { 320, 1 }, { 360, 1 } }, { 40, 220, 400 });
    put (dir, "Track Eins.pdf", pdfV1);
    auto result = import::importCorpus (t.path);
    REQUIRE (result.errors.empty());
    REQUIRE (result.songs.size() == 1);
    CHECK (result.songs[0].quelle == "songsterr-pdf");
    CHECK (result.songs[0].takte == 2);
    CHECK (result.songs[0].anschlaege == 7);
    CHECK (! result.songs[0].bearbeitet);
    CHECK (fs::exists (dir / "Track Eins.rifftext"));
    CHECK (fs::exists (dir / "Track Eins.pruefen.txt"));
    const auto written = slurp (dir / "Track Eins.rifftext");
    {
        const auto meta = loadJson (dir / "Track Eins.meta.json");
        CHECK (meta["importHash"] == import::hashHex (written));
        CHECK (meta["pdfHash"] == import::hashHex (pdfV1));
    }

    // Unchanged re-import leaves everything alone.
    result = import::importCorpus (t.path);
    CHECK (result.warnings.empty());
    CHECK (slurp (dir / "Track Eins.rifftext") == written);

    // The author edits the rifftext: kept, flagged.
    const std::string edited = written + "\n";
    put (dir, "Track Eins.rifftext", edited);
    result = import::importCorpus (t.path);
    REQUIRE (result.songs.size() == 1);
    CHECK (result.songs[0].bearbeitet);
    CHECK (slurp (dir / "Track Eins.rifftext") == edited);
    CHECK (loadJson (dir / "Track Eins.meta.json")["bearbeitet"] == true);
    CHECK (result.warnings.empty());

    // The pdf changes as well: still kept, with a warning.
    put (dir, "Track Eins.pdf", tabPage ({ { 60, 1 }, { 100, 1 }, { 140, 1 }, { 180, 1 } }, { 40, 220 }));
    result = import::importCorpus (t.path);
    CHECK (slurp (dir / "Track Eins.rifftext") == edited);
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].text == "PDF neuer als deine Korrektur");
    CHECK (result.songs[0].bearbeitet);
}

TEST_CASE ("corpus: duplicates by fingerprint and by title", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "g" / "b";
    put (dir, "1 a.rifftext", printRiffText (makeRiff (0), false));
    put (dir, "2 b copy.rifftext", printRiffText (makeRiff (2), false));     // transposed copy
    put (dir, "3 Other Song.rifftext", printRiffText (makeRiff (0, 41), false)); // same notes shifted: also a copy
    // Different rhythm, so only the title can match.
    auto other = makeRiff (0);
    other.events[1].duration = kQuarter / 2;
    put (dir, "4 Riff (Remastered).rifftext", printRiffText (other, false));
    put (dir, "5 Riff Live.rifftext", printRiffText (other, false));
    // The same song in another band is no duplicate.
    put (t.path / "g" / "c", "a.rifftext", printRiffText (makeRiff (0), false));
    const auto result = import::importCorpus (t.path);
    REQUIRE (result.errors.empty());
    CHECK (find (result, "g/b/1 a.rifftext")->duplikatVon.empty());
    CHECK (find (result, "g/b/2 b copy.rifftext")->duplikatVon == "g/b/1 a.rifftext");
    CHECK (find (result, "g/b/3 Other Song.rifftext")->duplikatVon == "g/b/1 a.rifftext");
    CHECK (find (result, "g/b/4 Riff (Remastered).rifftext")->duplikatVon.empty());
    CHECK (find (result, "g/b/5 Riff Live.rifftext")->duplikatVon == "g/b/4 Riff (Remastered).rifftext");
    CHECK (find (result, "g/c/a.rifftext")->duplikatVon.empty());
    CHECK (import::normalisedTitle ("4 Riff (Remastered 2011)") == "4riff");
    CHECK (import::normalisedTitle ("Dämon - Live!") == "dämon");
    CHECK (import::fingerprint (makeRiff (0)) == import::fingerprint (makeRiff (5)));
}

TEST_CASE ("corpus: index lists songs and band totals, umlauts and spaces work", "[import]")
{
    TempRoot t;
    // UTF-8 to path explicitly: a narrow string would go through the ANSI code page on Windows.
    const auto band = t.path / "Prog Rock" / import::pathFromUtf8 ("Mötley Bänd");
    put (band, "Über Allem.rifftext", printRiffText (makeRiff (0), false));
    put (band, "Zweiter.rifftext", printRiffText (makeRiff (3), false));
    put (t.path / "Alpha" / "Z", "x.rifftext", printRiffText (makeRiff (0), false));
    const auto result = import::importCorpus (t.path);
    REQUIRE (result.errors.empty());
    REQUIRE (result.songs.size() == 3);
    CHECK (result.songs[0].genre == "Alpha");      // sorted by path
    const auto index = loadJson (t.path / "index.json");
    REQUIRE (index["songs"].size() == 3);
    const auto& s = index["songs"][2];      // byte order: "Zweiter" before "Über"
    CHECK (s["pfad"] == "Prog Rock/Mötley Bänd/Über Allem.rifftext");
    CHECK (s["duplikatVon"] == "Prog Rock/Mötley Bänd/Zweiter.rifftext");
    CHECK (s["takte"] == 2);
    REQUIRE (index["baender"].size() == 2);
    CHECK (index["baender"][1]["band"] == "Mötley Bänd");
    CHECK (index["baender"][1]["songs"] == 2);
    CHECK (index["baender"][1]["duplikate"] == 1);
    CHECK (index["baender"][1]["takte"] == 4);
    CHECK (fs::exists (band / import::pathFromUtf8 ("Über Allem.meta.json")));
}

TEST_CASE ("corpus: missing root is reported", "[import]")
{
    TempRoot t;
    const auto result = import::importCorpus (t.path / "gibt es nicht");
    CHECK (result.rootMissing);
    CHECK (result.errors.size() == 1);
}

TEST_CASE ("corpus: riff parts are listed beside the song and counted, a lead track counts none", "[import]")
{
    TempRoot t;
    const auto dir = t.path / "Metal" / "Band";
    // One two-bar figure played four times.
    Riff r;
    r.instrument = standardTuning (6);
    const TimeSig pattern[] = { { 4, 4 } };
    r.bars = layoutBars (pattern, 8);
    const int frets[] = { 0, 0, 3, 5, 0, 0, 7, 3 };
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < 8; ++i)
        {
            Event e;
            e.onset = (k * 8 + i) * kQuarter;
            e.duration = kQuarter;
            e.notes.push_back ({ 40 + frets[i], 0, frets[i] });
            r.events.push_back (e);
        }
    put (dir, "Riffsong.rifftext", printRiffText (r, false));
    // Same notes under another band, so the duplicate check (per band) leaves both alone.
    const auto leadDir = t.path / "Metal" / "Lead Band";
    put (leadDir, "Leadsong.rifftext", printRiffText (r, false));
    put (leadDir, "Leadsong.meta.json", R"({ "spur": "lead" })");

    const auto result = import::importCorpus (t.path);
    REQUIRE (result.errors.empty());
    REQUIRE (result.songs.size() == 2);
    const auto& lead = result.songs[1];
    const auto& rhythm = result.songs[0];
    CHECK (rhythm.teile == 1);
    CHECK (rhythm.riffFamilien == 1);
    CHECK (lead.teile == 1);
    CHECK (lead.riffFamilien == 0);
    CHECK (loadJson (dir / "Riffsong.meta.json")["riffFamilien"] == 1);

    std::ifstream in (dir / "Riffsong.teile.txt");
    std::stringstream text;
    text << in.rdbuf();
    CHECK (text.str().find ("Takt 1-2: Riff, Familie 1, 4x gespielt") != std::string::npos);
    CHECK (text.str().find ("Riff-Familien: 1") != std::string::npos);

    // Band totals: the rhythm song counts, the lead song adds nothing.
    REQUIRE (result.baender.size() == 2);
    CHECK (result.baender[0].band == "Band");
    CHECK (result.baender[0].riffFamilien == 1);
    CHECK (result.baender[1].riffFamilien == 0);
}
