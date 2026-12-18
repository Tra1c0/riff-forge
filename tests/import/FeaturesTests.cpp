#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "riffcore/RiffText.h"
#include "riffimport/Features.h"

using namespace riff;
using namespace riff::style;
using Catch::Approx;

namespace
{
Riff cycle (const std::string& bars, const std::string& tuning = "E2 A2 D3 G3 B3 E4", int bpm = 120)
{
    std::vector<RiffTextError> errors;
    auto r = parseRiffText ("tuning: " + tuning + "\nbpm: " + std::to_string (bpm) + "\n" + bars, errors);
    REQUIRE (errors.empty());
    REQUIRE (r.has_value());
    return *r;
}

bool hasUnknown (const RiffFeatures& f, const std::string& g)
{
    return std::find (f.unknown.begin(), f.unknown.end(), g) != f.unknown.end();
}

double feature (const RiffFeatures& f, const std::string& name)
{
    const auto& n = featureNames();
    const auto it = std::find (n.begin(), n.end(), name);
    REQUIRE (it != n.end());
    return f.vector[static_cast<std::size_t> (it - n.begin())];
}
}

TEST_CASE ("features: palm-muted eighth chug on the open low string", "[features]")
{
    const auto f = measureRiff (cycle ("4/4 | 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m 8:6/0m |\n"), true, 4, 0);
    const auto& g = f.groups;
    CHECK (g.at ("dauer").p ("8") == Approx (1.0));
    CHECK (g.at ("position").p ("schlag") == Approx (0.5));
    CHECK (g.at ("position").p ("achtel") == Approx (0.5));
    CHECK (g.at ("technik").p ("m") == Approx (1.0));
    CHECK (g.at ("tonklasse").p ("0") == Approx (1.0));
    CHECK (g.at ("akkord").p ("einzel") == Approx (1.0));
    CHECK (g.at ("lage").p ("leer") == Approx (1.0));
    CHECK (g.at ("textur").p ("perkussiv") == Approx (1.0));
    CHECK (g.at ("zyklus").p ("taktgleich") == Approx (1.0));
    CHECK (g.at ("wiederholung").p ("3-4") == Approx (1.0));
    CHECK (g.at ("stimmung").p ("6 Saiten, Standard, E2") == Approx (1.0));
    CHECK (g.at ("jeSchlag").p ("2") == Approx (1.0));
    CHECK (f.tonic == 4);
    // No stroke directions in the tab: unknown, not "none".
    CHECK (hasUnknown (f, "anschlag"));
    CHECK (g.count ("anschlag") == 0);
    CHECK (feature (f, "Anschläge je Viertel") == Approx (2.0));
    CHECK (feature (f, "Palm-Mute-Anteil") == Approx (1.0));
    CHECK (feature (f, "Synkopen (WNBD)") > 0);
    CHECK (feature (f, "Tuplet-Anteil") == Approx (0.0));
    // Every group sums to 1.
    for (const auto& [name, d] : g)
        CHECK (d.total() == Approx (1.0));
    // Sources point to the song.
    CHECK (g.at ("dauer").sources.at ("8").count (0) == 1);
}

TEST_CASE ("features: triplets, steps in the bass and the cycle wrap", "[features]")
{
    const auto f = measureRiff (cycle ("4/4 | 8t:6/0 8t:6/3 8t:6/5 8t:6/0 8t:6/3 8t:6/5 2:6/0 |\n"), true, 2, 0);
    CHECK (f.groups.at ("dauer").p ("8T") == Approx (6.0 / 7));
    CHECK (f.groups.at ("dauer").p ("2") == Approx (1.0 / 7));
    CHECK (f.groups.at ("position").p ("triole") == Approx (4.0 / 7));
    CHECK (f.groups.at ("intervall").p ("+3") == Approx (2.0 / 7));
    CHECK (f.groups.at ("intervall").p ("-5") == Approx (2.0 / 7));
    CHECK (feature (f, "Tuplet-Anteil") == Approx (6.0 / 7));
    REQUIRE (f.tokens.size() == 7);
    // The first stroke steps from the last (fret 0 to fret 0).
    CHECK (f.tokens[0] == "8T:0:einzel:-");
    CHECK (f.tokens[1] == "8T:+3:einzel:-");
}

TEST_CASE ("features: chords are named from the bass, inversions included", "[features]")
{
    // E5, Cadd9 (x32030), Asus2 (x02200), D/F# as a first inversion of D major.
    const auto f = measureRiff (cycle ("4/4 | 4:6/0+5/2+4/2 4:5/3+4/2+3/0+2/3 4:5/0+4/2+3/2+2/0 4:6/2+4/0+3/2+2/3 |\n"), true, 2, 0);
    const auto& a = f.groups.at ("akkord");
    CHECK (a.p ("power") == Approx (0.25));
    CHECK (a.p ("add9") == Approx (0.25));
    CHECK (a.p ("sus2") == Approx (0.25));
    CHECK (a.p ("dur") == Approx (0.25));
    CHECK (f.groups.at ("textur").p ("akkordisch") == Approx (1.0));
    CHECK (feature (f, "Akkord-Anteil") == Approx (1.0));
}

TEST_CASE ("features: a cycle against the bar lines and odd meters", "[features]")
{
    const auto f = measureRiff (cycle ("7/8 | 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 8:6/0 |\n"), false, 3, 0);
    CHECK (f.groups.at ("zyklus").p ("polymeter") == Approx (1.0));
    CHECK (f.groups.at ("taktart").p ("7/8") == Approx (1.0));
    CHECK (feature (f, "gegen die Taktstriche") == Approx (1.0));
}

TEST_CASE ("features: tunings", "[features]")
{
    CHECK (tuningKey (standardTuning (6)) == "6 Saiten, Standard, E2");
    CHECK (tuningKey (standardTuning (7)) == "7 Saiten, Standard, B1");
    CHECK (tuningKey (*parseTuning ("D2 A2 D3 G3 B3 E4")) == "6 Saiten, Drop, D2");
    CHECK (tuningKey (*parseTuning ("D2 A2 D3 F#3 A3 D4")) == "6 Saiten, eigene Stimmung, D2");
}

TEST_CASE ("features: names for the report", "[features]")
{
    CHECK (groupName ("dauer") == "Notenwerte");
    CHECK (keyName ("dauer", "16T") == "Sechzehnteltriole");
    CHECK (keyName ("tonklasse", "3") == "kleine Terz");
    CHECK (keyName ("technik", "m") == "Palm-Mute");
    CHECK (gestureText ("8:-:einzel:m 16:+3:power:m>") == "Achtel, Palm-Mute | Sechzehntel, +3 Halbtöne, Powerchord, Palm-Mute + Akzent");
}
