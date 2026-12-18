#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <set>

#include "riffcore/Fretboard.h"
#include "riffcore/PitchAssign.h"

using namespace riff;

namespace
{
Event ev (std::vector<int> midi, Role role = Role::Break, Tick onset = 0)
{
    Event e;
    e.onset = onset;
    e.duration = kSixteenth;
    e.role = role;
    for (int m : midi)
        e.notes.push_back ({ m, -1, -1 });
    return e;
}

struct Setup
{
    Instrument inst = standardTuning (6);
    PlayabilityParams play;
    PitchParams pitch;
    TechniqueParams tech;
};

SolveResult solve (std::vector<Event>& events, const Setup& s, Explanation* exOut = nullptr,
                   std::vector<std::uint8_t> frozen = {})
{
    Explanation ex;
    auto r = solveFretboard (events, s.inst, s.play, s.pitch, s.tech, frozen, ex);
    if (exOut)
        *exOut = ex;
    return r;
}

bool has (const Explanation& ex, const char* id)
{
    return std::any_of (ex.begin(), ex.end(), [&] (const ExplainEntry& e) { return e.ruleId == id; });
}

RhythmLayer sixteenths (RiffType type)
{
    RhythmLayer l;
    l.length = kWhole;
    l.slots = { { 'A', false, 0, 0, kWhole } };
    for (Tick t = 0; t < kWhole; t += kSixteenth)
    {
        l.onsets.push_back ({ t, kSixteenth, 0, "" });
        l.slotOfOnset.push_back (0);
    }
    l.typeOfSlot = { type };
    l.type = type;
    return l;
}
}

TEST_CASE ("an open pedal lies on the lowest string", "[fretboard]")
{
    Setup s;
    std::vector<Event> e { ev ({ 40 }, Role::Pedal) };
    solve (e, s);
    REQUIRE (e[0].notes[0].string == 0);
    REQUIRE (e[0].notes[0].fret == 0);
}

TEST_CASE ("a power chord after a pedal sits low on strings 1 and 2", "[fretboard]")
{
    Setup s;
    std::vector<Event> e { ev ({ 40 }, Role::Pedal, 0), ev ({ 47, 54 }, Role::Chord, kSixteenth) };
    solve (e, s);
    REQUIRE (e[1].notes[0].string == 1);
    REQUIRE (e[1].notes[0].fret == 2);
    REQUIRE (e[1].notes[1].string == 2);
    REQUIRE (e[1].notes[1].fret == 4);
}

TEST_CASE ("eight strings: open pedal and octave folding", "[fretboard]")
{
    Setup s;
    s.inst = standardTuning (8);
    std::vector<Event> e { ev ({ 30 }, Role::Pedal) };
    solve (e, s);
    REQUIRE (e[0].notes[0].string == 0);
    REQUIRE (e[0].notes[0].fret == 0);

    std::vector<Event> low { ev ({ 28 }) };
    Explanation ex;
    const auto r = solve (low, s, &ex);
    REQUIRE (low[0].notes[0].midi == 40);
    REQUIRE (r.foldedNotes == 1);
    REQUIRE (has (ex, "fretboard.octaveFold"));
}

TEST_CASE ("a tone above the instrument folds down and is playable", "[fretboard]")
{
    Setup s;
    std::vector<Event> e { ev ({ 100 }) };
    const auto r = solve (e, s);
    REQUIRE (r.foldedNotes == 1);
    const auto& n = e[0].notes[0];
    REQUIRE (n.string >= 0);
    REQUIRE (n.fret <= s.play.maxFret);
    REQUIRE (n.midi == s.inst.openMidi[static_cast<std::size_t> (n.string)] + n.fret);
}

TEST_CASE ("an ungrippable chord is reduced", "[fretboard]")
{
    Setup s;
    s.play.maxSpan = 2;
    std::vector<Event> e { ev ({ 45, 46 }) };
    Explanation ex;
    const auto r = solve (e, s, &ex);
    REQUIRE (e[0].notes.size() == 1);
    REQUIRE (e[0].notes[0].midi == 45);
    REQUIRE (r.reducedChords == 1);
    REQUIRE (has (ex, "fretboard.chordReduced"));
}

TEST_CASE ("free tunings use their open strings", "[fretboard]")
{
    Setup s;
    const auto t = parseTuning ("C2 G2 C3 F3 A3 D4");
    REQUIRE (t.has_value());
    s.inst = *t;
    std::vector<Event> e { ev ({ 36, 43 }) };
    solve (e, s);
    REQUIRE (e[0].notes[0].string == 0);
    REQUIRE (e[0].notes[1].string == 1);
    REQUIRE (e[0].notes[0].fret == 0);
    REQUIRE (e[0].notes[1].fret == 0);
}

TEST_CASE ("without open strings tones are fretted unless forced", "[fretboard]")
{
    Setup s;
    s.tech.openStrings = false;
    std::vector<Event> e { ev ({ 45 }) };
    solve (e, s);
    REQUIRE (e[0].notes[0].string == 0);
    REQUIRE (e[0].notes[0].fret == 5);

    std::vector<Event> f { ev ({ 40 }) };
    Explanation ex;
    solve (f, s, &ex);
    REQUIRE (f[0].notes[0].fret == 0);
    REQUIRE (has (ex, "fretboard.openForced"));
}

TEST_CASE ("a frozen event keeps string and fret", "[fretboard]")
{
    Setup s;
    std::vector<Event> e { ev ({ 40 }, Role::Pedal), ev ({ 45 }, Role::Break, kSixteenth) };
    e[1].notes[0] = { 45, 0, 5 };
    solve (e, s, nullptr, { 0, 1 });
    REQUIRE (e[1].notes[0].string == 0);
    REQUIRE (e[1].notes[0].fret == 5);
}

TEST_CASE ("a preferred position moves the grip", "[fretboard]")
{
    Setup s;
    s.pitch.positionFret = 7;
    std::vector<Event> e { ev ({ 52 }) };
    solve (e, s);
    REQUIRE (e[0].notes[0].string == 1);
    REQUIRE (e[0].notes[0].fret == 7);
}

TEST_CASE ("random realised riffs are always playable", "[fretboard]")
{
    const RiffType types[] { RiffType::PedalTone, RiffType::Tremolo, RiffType::Breakdown, RiffType::StraightOpen,
                             RiffType::LongDurations, RiffType::WeakBeatSyncopation };
    const auto bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    for (int run = 0; run < 200; ++run)
    {
        Params p;
        p.global.instrument = standardTuning (6 + run % 3);
        p.pitch.chordId = run % 2 ? "power58" : "power5";
        p.pitch.ambitusHigh = 12 + run % 13;
        p.pitch.rootMidi = run % 5 == 0 ? 33 : -1;
        p.pitch.chordOn = run % 4 == 0 ? ChordPlacement::All : ChordPlacement::Breaks;
        const auto l = sixteenths (types[run % 6]);
        Explanation ex;
        const auto pl = assignPitches (l, bars, p, SeedSet { 1, static_cast<std::uint64_t> (run + 1) }, ex);
        auto events = realizeEvents (l, &pl, p, ex);
        const auto r = solveFretboard (events, p.global.instrument, p.playability, p.pitch, p.technique, {}, ex);
        for (const auto& e : events)
        {
            REQUIRE (! e.notes.empty());
            std::set<int> strings;
            int lo = 99, hi = 0;
            for (const auto& n : e.notes)
            {
                REQUIRE (n.string >= 0);
                REQUIRE (n.midi == p.global.instrument.openMidi[static_cast<std::size_t> (n.string)] + n.fret);
                REQUIRE (n.fret <= p.playability.maxFret);
                REQUIRE (strings.insert (n.string).second);
                if (n.fret > 0)
                {
                    lo = std::min (lo, n.fret);
                    hi = std::max (hi, n.fret);
                }
            }
            if (hi > 0)
                REQUIRE (hi - lo <= p.playability.maxSpan);
        }
        Riff riff;
        riff.bars = bars;
        riff.events = events;
        riff.instrument = p.global.instrument;
        REQUIRE (checkInvariants (riff).empty());
        REQUIRE (fingeringCost (events, p.pitch) == r.cost);

        auto again = realizeEvents (l, &pl, p, ex);
        solveFretboard (again, p.global.instrument, p.playability, p.pitch, p.technique, {}, ex);
        REQUIRE (again == events);
    }
}
