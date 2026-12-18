#include <catch2/catch_test_macros.hpp>
#include <algorithm>

#include "riffcore/Scales.h"

using namespace riff;

TEST_CASE ("every scale has its semitones", "[scales]")
{
    const std::vector<std::pair<const char*, std::vector<int>>> expected {
        { "ionian", { 0, 2, 4, 5, 7, 9, 11 } }, { "dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "phrygian", { 0, 1, 3, 5, 7, 8, 10 } }, { "lydian", { 0, 2, 4, 6, 7, 9, 11 } },
        { "mixolydian", { 0, 2, 4, 5, 7, 9, 10 } }, { "aeolian", { 0, 2, 3, 5, 7, 8, 10 } },
        { "locrian", { 0, 1, 3, 5, 6, 8, 10 } }, { "harmonic-minor", { 0, 2, 3, 5, 7, 8, 11 } },
        { "phrygian-dominant", { 0, 1, 4, 5, 7, 8, 10 } }, { "minor-pentatonic", { 0, 3, 5, 7, 10 } },
        { "blues", { 0, 3, 5, 6, 7, 10 } }, { "diminished-hw", { 0, 1, 3, 4, 6, 7, 9, 10 } },
        { "diminished-wh", { 0, 2, 3, 5, 6, 8, 9, 11 } }, { "whole-tone", { 0, 2, 4, 6, 8, 10 } },
        { "chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    REQUIRE (allScales().size() == expected.size());
    for (const auto& [id, pcs] : expected)
    {
        const Scale* s = findScale (id);
        REQUIRE (s != nullptr);
        REQUIRE (s->pcs == pcs);
        REQUIRE (! s->nameDe.empty());
    }
}

TEST_CASE ("every chord shape has its intervals", "[scales]")
{
    const std::vector<std::pair<const char*, std::vector<int>>> expected {
        { "single", { 0 } }, { "power5", { 0, 7 } }, { "power58", { 0, 7, 12 } },
        { "power4", { 0, 5 } }, { "octave", { 0, 12 } }, { "tritone", { 0, 6 } },
    };
    REQUIRE (allChords().size() == expected.size());
    for (const auto& [id, iv] : expected)
    {
        const ChordShape* c = findChord (id);
        REQUIRE (c != nullptr);
        REQUIRE (c->intervals == iv);
    }
}

TEST_CASE ("unknown ids give nullptr", "[scales]")
{
    REQUIRE (findScale ("gibtsnicht") == nullptr);
    REQUIRE (findChord ("gibtsnicht") == nullptr);
}

TEST_CASE ("inScale works for negative degrees", "[scales]")
{
    const Scale* a = findScale ("aeolian");
    REQUIRE (a != nullptr);
    REQUIRE (inScale (*a, -2));
    REQUIRE (! inScale (*a, -1));
    REQUIRE (inScale (*a, 15));
}

TEST_CASE ("resolveRoot uses the lowest open string by default", "[scales]")
{
    Params p;
    REQUIRE (resolveRoot (p) == 40);
    p.pitch.rootMidi = 38;
    REQUIRE (resolveRoot (p) == 38);
}

TEST_CASE ("validate reports unknown scale and chord ids and bad roots", "[scales]")
{
    const auto hasPath = [] (const std::vector<ParamIssue>& v, const char* path)
    {
        return std::any_of (v.begin(), v.end(), [&] (const ParamIssue& i) { return i.path == path; });
    };
    Params p;
    p.pitch.scaleId = "x";
    p.pitch.chordId = "y";
    p.pitch.rootMidi = 90;
    const auto issues = validate (p);
    REQUIRE (hasPath (issues, "pitch.scaleId"));
    REQUIRE (hasPath (issues, "pitch.chordId"));
    REQUIRE (hasPath (issues, "pitch.rootMidi"));
    const Params s = sanitize (p);
    REQUIRE (s.pitch.scaleId == "aeolian");
    REQUIRE (s.pitch.chordId == "power5");
    REQUIRE (s.pitch.rootMidi == -1);
    p = Params {};
    p.pitch.rootMidi = 12;
    REQUIRE (validate (p).empty());
    p.pitch.rootMidi = 11;
    REQUIRE (hasPath (validate (p), "pitch.rootMidi"));
}
