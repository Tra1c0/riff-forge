#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "riffcore/Model.h"

using namespace riff;

namespace
{
/** Two bars of 4/4, standard 6-string tuning, two solved events. */
Riff validRiff()
{
    Riff r;
    r.instrument = standardTuning (6);
    r.bars = { Bar { { 4, 4 }, 0 }, Bar { { 4, 4 }, 26880 } };
    Event a;
    a.onset = 0;
    a.duration = 3360;
    a.notes = { Note { 40, 0, 0 } };
    a.artic = PalmMute;
    Event b;
    b.onset = 3360;
    b.duration = 6720;
    b.notes = { Note { 47, 1, 2 }, Note { 54, 2, 4 } };
    b.artic = Accent;
    r.events = { a, b };
    return r;
}

std::vector<std::string> one (std::string message) { return { std::move (message) }; }
}

TEST_CASE ("standard tunings for 6, 7 and 8 strings", "[model]")
{
    REQUIRE (standardTuning (6).openMidi == std::vector<int> { 40, 45, 50, 55, 59, 64 });
    REQUIRE (standardTuning (7).openMidi == std::vector<int> { 35, 40, 45, 50, 55, 59, 64 });
    REQUIRE (standardTuning (8).openMidi == std::vector<int> { 30, 35, 40, 45, 50, 55, 59, 64 });
    REQUIRE (standardTuning (8).strings() == 8);
    REQUIRE (standardTuning (6).frets == 24);
}

TEST_CASE ("tuning text parses and prints", "[model]")
{
    const auto dropD = parseTuning ("D2 A2 D3 G3 B3 E4");
    REQUIRE (dropD.has_value());
    REQUIRE (dropD->openMidi.front() == 38);
    REQUIRE (dropD->openMidi == std::vector<int> { 38, 45, 50, 55, 59, 64 });
    const auto eight = parseTuning ("F#1 B1 E2 A2 D3 G3 B3 E4");
    REQUIRE (eight.has_value());
    REQUIRE (eight->openMidi.front() == 30);
    const auto flat = parseTuning ("Gb1 B1");
    REQUIRE (flat.has_value());
    REQUIRE (flat->openMidi.front() == 30);
    const auto spaced = parseTuning ("  C2   G2 ");
    REQUIRE (spaced.has_value());
    REQUIRE (spaced->openMidi == std::vector<int> { 36, 43 });
    REQUIRE_FALSE (parseTuning ("H2").has_value());
    REQUIRE_FALSE (parseTuning ("").has_value());
    REQUIRE_FALSE (parseTuning ("E").has_value());
    REQUIRE_FALSE (parseTuning ("E2x").has_value());
    REQUIRE_FALSE (parseTuning ("E99").has_value());
    REQUIRE (tuningText (standardTuning (6)) == "E2 A2 D3 G3 B3 E4");
    REQUIRE (tuningText (standardTuning (8)) == "F#1 B1 E2 A2 D3 G3 B3 E4");
    const auto seven = parseTuning (tuningText (standardTuning (7)));
    REQUIRE (seven.has_value());
    REQUIRE (seven->openMidi == standardTuning (7).openMidi);
}

TEST_CASE ("riff length is the end of the last bar", "[model]")
{
    REQUIRE (Riff {}.length() == 0);
    Riff r;
    r.bars = { Bar { { 4, 4 }, 0 }, Bar { { 7, 8 }, 26880 } };
    REQUIRE (r.length() == 50400);
}

TEST_CASE ("a valid riff has no invariant violations", "[model]")
{
    REQUIRE (checkInvariants (validRiff()).empty());

    Riff rhythmOnly = validRiff();
    for (auto& e : rhythmOnly.events)
        e.notes.clear();
    REQUIRE (checkInvariants (rhythmOnly).empty());

    Riff unsolved = validRiff();
    unsolved.events[0].notes[0] = Note { 40, -1, -1 };
    REQUIRE (checkInvariants (unsolved).empty());
}

TEST_CASE ("each invariant violation is reported on its own", "[model]")
{
    SECTION ("events not sorted by onset")
    {
        Riff r = validRiff();
        r.events[1].onset = 0;
        r.events[0].onset = 7000;
        REQUIRE (checkInvariants (r) == one ("events[1]: onset before previous event"));
    }
    SECTION ("non-positive duration")
    {
        Riff r = validRiff();
        r.events[1].duration = 0;
        REQUIRE (checkInvariants (r) == one ("events[1]: duration must be positive"));
    }
    SECTION ("overlapping events")
    {
        Riff r = validRiff();
        r.events[0].duration = 3361;
        REQUIRE (checkInvariants (r) == one ("events[1]: overlaps previous event"));
    }
    SECTION ("event ends after riff length")
    {
        Riff r = validRiff();
        r.events[1].duration = 50401;         // 3360 + 50401 > 53760
        REQUIRE (checkInvariants (r) == one ("events[1]: ends after riff length"));
    }
    SECTION ("two notes of one event on the same string")
    {
        Riff r = validRiff();
        r.events[1].notes[1] = Note { 49, 1, 4 };
        REQUIRE (checkInvariants (r) == one ("events[1]: two notes on string 1"));
    }
    SECTION ("fret outside the instrument")
    {
        Riff r = validRiff();
        r.events[0].notes[0] = Note { 65, 0, 25 };
        REQUIRE (checkInvariants (r) == one ("events[0].notes[0]: fret outside 0..24"));
    }
    SECTION ("midi does not match string and fret")
    {
        Riff r = validRiff();
        r.events[0].notes[0].midi = 41;
        REQUIRE (checkInvariants (r) == one ("events[0].notes[0]: midi does not match string and fret"));
    }
    SECTION ("string outside the instrument")
    {
        Riff r = validRiff();
        r.events[0].notes[0] = Note { 40, 6, 0 };
        REQUIRE (checkInvariants (r) == one ("events[0].notes[0]: string outside 0..5"));
    }
    SECTION ("fret without string")
    {
        Riff r = validRiff();
        r.events[0].notes[0] = Note { 40, -1, 0 };
        REQUIRE (checkInvariants (r) == one ("events[0].notes[0]: fret set without string"));
    }
    SECTION ("negative onset")
    {
        Riff r = validRiff();
        r.events.erase (r.events.begin() + 1);
        r.events[0].onset = -70;
        REQUIRE (checkInvariants (r) == one ("events[0]: negative onset"));
    }
    SECTION ("bars not contiguous")
    {
        Riff r = validRiff();
        r.bars[1].start = 28000;
        REQUIRE (checkInvariants (r) == one ("bars[1]: does not start where the previous bar ends"));
    }
}

TEST_CASE ("model structs compare by value", "[model]")
{
    REQUIRE (validRiff() == validRiff());
    Riff r = validRiff();
    r.explanation.push_back (ExplainEntry { "rhythm", "rhythm.cell", "S-PG-THRASH", 0, { { "cell", "gallop" } } });
    REQUIRE_FALSE (r == validRiff());
    REQUIRE (Riff {}.engineVersion == kEngineVersion);
}
