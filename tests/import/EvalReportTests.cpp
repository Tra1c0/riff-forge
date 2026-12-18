#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include "riffimport/EvalReport.h"

using namespace riff::style;

namespace
{
EvalReport makeReport (double attributed)
{
    EvalReport r;
    BandEval b;
    b.genre = "Metal";
    b.band = "Testband";
    b.trainSongs = 6;
    b.heldOutSongs = 2;
    b.trainRiffs = 40;
    b.heldOutRiffs = 12;
    b.generatedRiffs = 20;
    b.failedRequests = 1;
    b.features = { { "Anschlagsdichte", 0.80, 0.85, 0.10, 0.08 }, { "Tonhoehe", 0.30, 0.90, 1.20, 0.10 }, { "Dauer", 0.60, 0.70, 0.50, 0.20 } };
    b.groups = { { "technik", 0.050, 0.040 }, { "dauer", 0.300, 0.100 } };
    b.meanOverlapGenerated = 0.57;
    b.meanOverlapTraining = 0.82;
    b.meanJsGenerated = 0.175;
    b.meanJsTraining = 0.07;
    b.diversityGenerated = 1.5;
    b.diversityReal = 1.7;
    b.nearDuplicatePairs = 3;
    b.generatedAttributed = attributed;
    b.heldOutAttributed = attributed < 0 ? -1 : 0.5;
    b.chance = attributed < 0 ? -1 : 0.25;
    b.longestCopy = 4;
    b.overlap = 0.375;
    b.verdict = { "Erste Zeile des Urteils", "Zweite Zeile" };
    r.bands.push_back (b);
    r.warnings = { "Eine Warnung" };
    return r;
}

std::size_t at (const std::string& s, const std::string& what) { return s.find (what); }
}

TEST_CASE ("eval report text: sections, sorting, formatting", "[evalreport]")
{
    const auto text = evalReportText (makeReport (0.65), EvalSettings());
    CHECK (at (text, "Metal / Testband") != std::string::npos);
    CHECK (at (text, "Merkmale") != std::string::npos);
    CHECK (at (text, "Gruppen") != std::string::npos);
    CHECK (at (text, "Urteil") != std::string::npos);
    CHECK (at (text, "Warnungen") != std::string::npos);
    CHECK (at (text, "Eine Warnung") != std::string::npos);
    CHECK (at (text, "Zweite Zeile") != std::string::npos);

    // Features by gap: Tonhoehe (0.60) > Dauer (0.10) > Anschlagsdichte (0.05).
    const auto p1 = at (text, "Tonhoehe"), p2 = at (text, "Dauer"), p3 = at (text, "Anschlagsdichte");
    REQUIRE (p1 != std::string::npos);
    CHECK (p1 < p2);
    CHECK (p2 < p3);
    // Groups by JS gap: dauer (0.2) before technik (0.01).
    CHECK (text.find ("  dauer", at (text, "Gruppen")) < text.find ("  technik", at (text, "Gruppen")));

    CHECK (at (text, "0.30") != std::string::npos);
    CHECK (at (text, "0.300") != std::string::npos);
    CHECK (at (text, "65 %") != std::string::npos);
    CHECK (at (text, "25 %") != std::string::npos);
    CHECK (at (text, "nur eine Band im Genre") == std::string::npos);
}

TEST_CASE ("eval report text: single band genre", "[evalreport]")
{
    const auto text = evalReportText (makeReport (-1), EvalSettings());
    CHECK (at (text, "nur eine Band im Genre") != std::string::npos);
}

TEST_CASE ("eval report json: round trip of key fields", "[evalreport]")
{
    const auto j = nlohmann::json::parse (evalReportJson (makeReport (0.65)));
    REQUIRE (j["bands"].size() == 1);
    const auto& b = j["bands"][0];
    CHECK (b["band"] == "Testband");
    CHECK (b["genre"] == "Metal");
    CHECK (b["generatedRiffs"] == 20);
    CHECK (b["failedRequests"] == 1);
    CHECK (b["generatedAttributed"].get<double>() == 0.65);
    CHECK (b["longestCopy"] == 4);
    REQUIRE (b["features"].size() == 3);
    CHECK (b["features"][1]["name"] == "Tonhoehe");
    CHECK (b["features"][1]["overlapGenerated"].get<double>() == 0.30);
    REQUIRE (b["groups"].size() == 2);
    CHECK (b["verdict"].size() == 2);
    CHECK (j["warnings"][0] == "Eine Warnung");
}
