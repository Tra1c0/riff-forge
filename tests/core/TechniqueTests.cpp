#include <catch2/catch_test_macros.hpp>
#include <bit>

#include "riffcore/Fretboard.h"
#include "riffcore/PitchAssign.h"
#include "riffcore/Technique.h"

using namespace riff;

namespace
{
Event note (Tick onset, Tick dur, int string, int fret, Role role = Role::Break, std::uint16_t artic = 0)
{
    Event e;
    e.onset = onset;
    e.duration = dur;
    e.role = role;
    e.artic = artic;
    e.notes = { { standardTuning (6).openMidi[static_cast<std::size_t> (string)] + fret, string, fret } };
    return e;
}

std::vector<Event> run (std::vector<Event> v, const TechniqueParams& t, std::uint64_t seed = 1)
{
    Rng rng (seed, 3);
    Explanation ex;
    decorateTechnique (v, t, rng, ex);
    return v;
}

TechniqueParams all (int permille)
{
    TechniqueParams t;
    t.slidePermille = t.legatoPermille = t.bendPermille = t.pinchPermille = t.deadPermille = t.tapPermille = permille;
    return t;
}
}

TEST_CASE ("zero probabilities change nothing and draw nothing", "[technique]")
{
    const std::vector<Event> v { note (0, kQuarter, 0, 3), note (kQuarter, kQuarter, 0, 5, Role::Break, Accent),
                                 note (kHalf, kSixteenth, 0, 0, Role::Pedal, PalmMute) };
    auto w = v;
    Rng rng (5, 3), ref (5, 3);
    Explanation ex;
    decorateTechnique (w, all (0), rng, ex);
    REQUIRE (w == v);
    REQUIRE (ex.empty());
    REQUIRE (rng.next() == ref.next());
}

TEST_CASE ("slide: fret distance 1..5 and a long enough gap", "[technique]")
{
    TechniqueParams t;
    t.slidePermille = 1000;
    REQUIRE ((run ({ note (0, kEighth, 1, 2), note (kEighth, kEighth, 1, 7) }, t)[1].artic & SlideIn));
    REQUIRE (! (run ({ note (0, kEighth, 1, 2), note (kEighth, kEighth, 1, 8) }, t)[1].artic & SlideIn));
}

TEST_CASE ("legato: hammer-on up, pull-off down, never with palm mute", "[technique]")
{
    TechniqueParams t;
    t.legatoPermille = 1000;
    REQUIRE ((run ({ note (0, kSixteenth, 0, 3), note (kSixteenth, kSixteenth, 0, 5) }, t)[1].artic & HammerOn));
    REQUIRE ((run ({ note (0, kSixteenth, 0, 5), note (kSixteenth, kSixteenth, 0, 3) }, t)[1].artic & PullOff));
    const auto pm = run ({ note (0, kSixteenth, 0, 3, Role::Break, PalmMute), note (kSixteenth, kSixteenth, 0, 5) }, t);
    REQUIRE (! (pm[1].artic & (HammerOn | PullOff)));
}

TEST_CASE ("bend: break note from fret 3 held long", "[technique]")
{
    TechniqueParams t;
    t.bendPermille = 1000;
    REQUIRE ((run ({ note (0, kQuarter, 2, 3) }, t)[0].artic & Bend));
    REQUIRE (! (run ({ note (0, kQuarter, 2, 2) }, t)[0].artic & Bend));
}

TEST_CASE ("pinch: accented break note without palm mute", "[technique]")
{
    TechniqueParams t;
    t.pinchPermille = 1000;
    REQUIRE ((run ({ note (0, kEighth, 2, 5, Role::Break, Accent) }, t)[0].artic & Pinch));
    REQUIRE (! (run ({ note (0, kEighth, 2, 5, Role::Break, Accent | PalmMute) }, t)[0].artic & Pinch));
}

TEST_CASE ("dead: muted pedal notes", "[technique]")
{
    TechniqueParams t;
    t.deadPermille = 1000;
    REQUIRE ((run ({ note (0, kSixteenth, 0, 0, Role::Pedal, PalmMute) }, t)[0].artic & Dead));
    REQUIRE (! (run ({ note (0, kSixteenth, 0, 0, Role::Pedal) }, t)[0].artic & Dead));
}

TEST_CASE ("tap replaces a hammer-on from fret 12", "[technique]")
{
    TechniqueParams t;
    t.legatoPermille = 1000;
    t.tapPermille = 1000;
    const auto hi = run ({ note (0, kSixteenth, 3, 10), note (kSixteenth, kSixteenth, 3, 12) }, t)[1].artic;
    REQUIRE ((hi & Tap));
    REQUIRE (! (hi & (HammerOn | PullOff)));
    const auto lo = run ({ note (0, kSixteenth, 3, 9), note (kSixteenth, kSixteenth, 3, 11) }, t)[1].artic;
    REQUIRE (! (lo & Tap));
    REQUIRE ((lo & HammerOn));
}

TEST_CASE ("exclusive techniques never combine and decoration is deterministic", "[technique]")
{
    const auto bars = layoutBars (std::vector<TimeSig> { { 4, 4 } }, 1);
    const RiffType types[] { RiffType::PedalTone, RiffType::Tremolo, RiffType::LongDurations, RiffType::StraightOpen };
    for (int r = 0; r < 100; ++r)
    {
        RhythmLayer l;
        l.length = kWhole;
        l.slots = { { 'A', false, 0, 0, kWhole } };
        const Tick step = r % 2 ? kSixteenth : kEighth;
        for (Tick tk = 0; tk < kWhole; tk += step)
        {
            l.onsets.push_back ({ tk, step, static_cast<std::uint16_t> (tk % kQuarter == 0 ? Accent : 0), "" });
            l.slotOfOnset.push_back (0);
        }
        l.typeOfSlot = { types[r % 4] };
        Params p;
        p.pitch.chordOn = ChordPlacement::None;
        p.pitch.ambitusHigh = 24;
        Explanation ex;
        const auto pl = assignPitches (l, bars, p, SeedSet { 1, static_cast<std::uint64_t> (r + 1) }, ex);
        auto ev = realizeEvents (l, &pl, p, ex);
        solveFretboard (ev, p.global.instrument, p.playability, p.pitch, p.technique, {}, ex);
        auto a = ev, b = ev;
        Rng r1 (static_cast<std::uint64_t> (r), 3), r2 (static_cast<std::uint64_t> (r), 3);
        decorateTechnique (a, all (1000), r1, ex, bars);
        decorateTechnique (b, all (1000), r2, ex, bars);
        REQUIRE (a == b);
        for (const auto& e : a)
        {
            const unsigned ex1 = e.artic & (SlideIn | Bend | Pinch | Tap);
            const unsigned legato = (e.artic & (HammerOn | PullOff)) ? 1u : 0u;
            REQUIRE (std::popcount (ex1) + legato <= 1);
            REQUIRE ((e.artic & (HammerOn | PullOff)) != (HammerOn | PullOff));
        }
    }
}
